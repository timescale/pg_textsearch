/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * resolve.c - Index name resolution and query validation
 */
#include <postgres.h>

#include <access/attmap.h>
#include <access/genam.h>
#include <access/htup_details.h>
#include <access/sysattr.h>
#include <access/table.h>
#include <access/transam.h>
#include <catalog/index.h>
#include <catalog/namespace.h>
#include <catalog/objectaddress.h>
#include <catalog/pg_am.h>
#include <catalog/pg_index.h>
#include <catalog/pg_inherits.h>
#include <catalog/pg_namespace.h>
#include <catalog/pg_ts_config.h>
#include <commands/defrem.h>
#include <miscadmin.h>
#include <nodes/bitmapset.h>
#include <nodes/miscnodes.h>
#include <optimizer/optimizer.h>
#include <rewrite/rewriteManip.h>
#include <storage/bufmgr.h>
#include <utils/acl.h>
#include <utils/builtins.h>
#include <utils/fmgroids.h>
#include <utils/lsyscache.h>
#include <utils/regproc.h>
#include <utils/rel.h>
#include <utils/syscache.h>

#include "access/am.h"
#include "index/metapage.h"
#include "index/resolve.h"

/*
 * Get the appropriate index name for the given index relation.
 * Returns a qualified name (schema.index) if the index is not visible
 * in the search path, otherwise returns just the index name.
 */
char *
tp_get_qualified_index_name(Relation indexRelation)
{
	Oid index_namespace = RelationGetNamespace(indexRelation);

	/*
	 * If the index is not visible in the search path, use a qualified name
	 */
	if (!RelationIsVisible(RelationGetRelid(indexRelation)))
	{
		char *namespace_name = get_namespace_name(index_namespace);
		char *relation_name	 = RelationGetRelationName(indexRelation);
		return quote_qualified_identifier(namespace_name, relation_name);
	}
	else
	{
		return RelationGetRelationName(indexRelation);
	}
}

/*
 * Check whether the given OID refers to a BM25 index or a partitioned
 * BM25 index. Rejects regular tables, views, sequences, and non-BM25
 * indexes (such as B-tree, GIN, GiST, or BRIN) to prevent type confusion.
 */
bool
tp_is_bm25_index(Oid index_oid)
{
	Oid		  bm25_am_oid;
	HeapTuple classTuple;
	bool	  result = false;

	if (!OidIsValid(index_oid))
		return false;

	bm25_am_oid = get_am_oid("bm25", true);
	if (!OidIsValid(bm25_am_oid))
		return false;

	classTuple = SearchSysCache1(RELOID, ObjectIdGetDatum(index_oid));
	if (HeapTupleIsValid(classTuple))
	{
		Form_pg_class classForm = (Form_pg_class)GETSTRUCT(classTuple);

		result =
				((classForm->relkind == RELKIND_INDEX ||
				  classForm->relkind == RELKIND_PARTITIONED_INDEX) &&
				 classForm->relam == bm25_am_oid);
		ReleaseSysCache(classTuple);
	}

	return result;
}

/*
 * Resolve index name to OID with schema support.
 * Returns the index OID, or InvalidOid if no relation has that name.
 * Errors if the name resolves to a relation that is not a BM25 index.
 * Handles both schema-qualified names (schema.index) and unqualified names.
 */
Oid
tp_resolve_index_name_shared(const char *index_name)
{
	Oid index_oid;

	if (strchr(index_name, '.') != NULL)
	{
		/* Contains a dot - try to parse as schema.relation */
		List *namelist = stringToQualifiedNameList(index_name, NULL);
		if (list_length(namelist) == 2)
		{
			char *schemaname = strVal(linitial(namelist));
			char *relname	 = strVal(lsecond(namelist));

			/* Validate that schema name is not empty */
			if (schemaname == NULL || strlen(schemaname) == 0)
			{
				index_oid = InvalidOid;
			}
			else
			{
				Oid namespace_oid = get_namespace_oid(schemaname, true);

				if (OidIsValid(namespace_oid))
					index_oid = get_relname_relid(relname, namespace_oid);
				else
					index_oid = InvalidOid;
			}
		}
		else
		{
			index_oid = InvalidOid;
		}
		list_free_deep(namelist);
	}
	else
	{
		/* No schema specified - use search path */
		index_oid = RelnameGetRelid(index_name);
	}

	if (OidIsValid(index_oid) && !tp_is_bm25_index(index_oid))
		ereport(ERROR,
				(errcode(ERRCODE_WRONG_OBJECT_TYPE),
				 errmsg("\"%s\" is not a bm25 index", index_name)));

	return index_oid;
}

static List *
tp_read_index_definition(Relation index, AttrNumber attrnum)
{
	bool  isnull;
	Datum value = SysCacheGetAttr(
			INDEXRELID, index->rd_indextuple, attrnum, &isnull);
	char *serialized;
	List *definition;

	if (isnull)
		return NIL;
	serialized = TextDatumGetCString(value);
	definition = (List *)stringToNode(serialized);
	pfree(serialized);
	return definition;
}

/*
 * Use the stored trees for privilege checks. The relcache's planned trees
 * can evaluate functions during simplification and omit referenced columns.
 */
Bitmapset *
tp_index_field_attnos(
		Relation index, const Bitmapset *fields, bool with_predicate)
{
	List	  *exprs = tp_read_index_definition(index, Anum_pg_index_indexprs);
	ListCell  *expr	 = list_head(exprs);
	Bitmapset *attnos = NULL;

	for (int i = 0; i < index->rd_index->indnkeyatts; i++)
	{
		AttrNumber attno = index->rd_index->indkey.values[i];
		Node	  *key	 = NULL;

		if (attno == 0)
		{
			key	 = lfirst(expr);
			expr = lnext(exprs, expr);
		}
		if (fields != NULL && !bms_is_member(i, fields))
			continue;
		if (key != NULL)
			pull_varattnos(key, 1, &attnos);
		else
			attnos = bms_add_member(
					attnos, attno - FirstLowInvalidHeapAttributeNumber);
	}
	if (with_predicate)
		pull_varattnos(
				(Node *)tp_read_index_definition(index, Anum_pg_index_indpred),
				1,
				&attnos);
	return attnos;
}

static void
tp_require_column_in_relation(
		Oid heap_oid, AttrNumber attno, Oid relid, ObjectType objtype)
{
	char *name = get_attname(heap_oid, attno, false);

	if (get_attnum(relid, name) == InvalidAttrNumber)
		aclcheck_error_col(
				ACLCHECK_NO_PRIV, objtype, get_rel_name(relid), name);
}

static void
tp_require_columns_in_relation(Oid heap_oid, Oid relid, ObjectType objtype)
{
	Relation  heap = table_open(heap_oid, AccessShareLock);
	TupleDesc desc = RelationGetDescr(heap);

	for (int i = 0; i < desc->natts; i++)
	{
		Form_pg_attribute attr = TupleDescAttr(desc, i);

		if (!attr->attisdropped)
			tp_require_column_in_relation(
					heap_oid, attr->attnum, relid, objtype);
	}
	table_close(heap, AccessShareLock);
}

/*
 * Require userid's SELECT on relid, or else on each column in attnos (offsets
 * of heap_oid's attributes, mapped to relid by name).  A whole-row reference
 * needs every column, as in core's ExecCheckOneRelPerms(); an empty set fails
 * closed.
 */
void
tp_check_heap_column_privileges(
		Oid relid, Oid userid, Oid heap_oid, const Bitmapset *attnos)
{
	AclResult  result = pg_class_aclcheck(relid, userid, ACL_SELECT);
	ObjectType objtype;
	bool	   wholerow = false;
	int		   i		= -1;

	objtype = get_relkind_objtype(get_rel_relkind(relid));

	/*
	 * SELECT on relid covers only relid's own columns.  When heap_oid is a
	 * child with extra columns, those must exist in relid before any
	 * privilege, table-level or column-level, can apply to them.
	 */
	if (relid != heap_oid)
	{
		while ((i = bms_next_member(attnos, i)) >= 0)
		{
			AttrNumber attno = i + FirstLowInvalidHeapAttributeNumber;

			if (attno <= InvalidAttrNumber)
				tp_require_columns_in_relation(heap_oid, relid, objtype);
			else
				tp_require_column_in_relation(heap_oid, attno, relid, objtype);
		}
		i = -1;
	}
	if (result == ACLCHECK_OK)
		return;
	if (bms_is_empty(attnos))
		aclcheck_error(result, objtype, get_rel_name(relid));
	while ((i = bms_next_member(attnos, i)) >= 0)
	{
		AttrNumber attno = i + FirstLowInvalidHeapAttributeNumber;
		char	  *name;

		if (attno <= InvalidAttrNumber)
		{
			wholerow = true;
			continue;
		}
		name   = get_attname(heap_oid, attno, false);
		attno  = get_attnum(relid, name);
		result = attno == InvalidAttrNumber
					   ? ACLCHECK_NO_PRIV
					   : pg_attribute_aclcheck(
								 relid, attno, userid, ACL_SELECT);
		if (result != ACLCHECK_OK)
			aclcheck_error_col(result, objtype, get_rel_name(relid), name);
	}
	if (wholerow)
	{
		result = pg_attribute_aclcheck_all(
				relid, userid, ACL_SELECT, ACLMASK_ALL);
		if (result != ACLCHECK_OK)
			aclcheck_error(result, objtype, get_rel_name(relid));
	}
}

/*
 * Reject relations whose storage is not a BM25 metapage before opening
 * index state: other access methods would surface as metapage corruption,
 * and partitioned parents have no storage at all.
 */
void
tp_require_physical_bm25_index(Oid index_oid, const char *index_name)
{
	if (!tp_is_bm25_index(index_oid))
		ereport(ERROR,
				(errcode(ERRCODE_WRONG_OBJECT_TYPE),
				 errmsg("\"%s\" is not a bm25 index", index_name)));
	if (get_rel_relkind(index_oid) == RELKIND_PARTITIONED_INDEX)
		ereport(ERROR,
				(errcode(ERRCODE_WRONG_OBJECT_TYPE),
				 errmsg("\"%s\" is a partitioned bm25 index", index_name),
				 errhint("Use a physical partition index instead.")));
}

/*
 * Like tp_resolve_index_name_shared(), for callers that read the index's
 * own storage.
 */
Oid
tp_resolve_physical_index_name(const char *index_name)
{
	Oid index_oid = tp_resolve_index_name_shared(index_name);

	if (OidIsValid(index_oid))
		tp_require_physical_bm25_index(index_oid, index_name);

	return index_oid;
}

/*
 * Enforce that the current user may read the scored fields of the given BM25
 * index before any index-derived data is returned.
 *
 * Standalone scoring (text <@> bm25query) and related helpers open a
 * caller-named index relation directly via index_open(). That path
 * bypasses the executor's range-table permission checks, so without this
 * guard a role could obtain BM25 scores - and therefore infer term
 * membership and corpus statistics - for an index whose underlying table
 * or column it is not permitted to read.
 *
 * The check mirrors PostgreSQL's index-scan authorization: the invoking
 * role must hold USAGE on the schema containing the indexed table, and
 * either SELECT on the table itself or SELECT on every heap column the
 * requested fields read (a plain key column, or the columns of an
 * expression key) plus any columns of a partial-index predicate.  Fields
 * the query does not request are neither authorized nor read, as with an
 * ordered index scan.
 */
void
tp_check_index_read_privilege(Relation index, const Bitmapset *fields)
{
	Oid		   heap_oid = index->rd_index->indrelid;
	Oid		   heap_nsp = get_rel_namespace(heap_oid);
	Oid		   userid	= GetUserId();
	AclResult  aclresult;
	Bitmapset *attnos;

	/*
	 * Reading through the index requires USAGE on the schema containing the
	 * indexed table, exactly as a direct index scan would. Enforce it before
	 * any table- or column-level decision so a withheld schema cannot be
	 * probed via scoring.
	 */
	aclresult =
			object_aclcheck(NamespaceRelationId, heap_nsp, userid, ACL_USAGE);
	if (aclresult != ACLCHECK_OK)
		aclcheck_error(aclresult, OBJECT_SCHEMA, get_namespace_name(heap_nsp));

	/* Table-level SELECT is sufficient. */
	if (pg_class_aclcheck(heap_oid, userid, ACL_SELECT) == ACLCHECK_OK)
		return;

	attnos = tp_index_field_attnos(index, fields, true);
	tp_check_heap_column_privileges(heap_oid, userid, heap_oid, attnos);
	bms_free(attnos);
}

/* Include relid and all its ancestors, visiting shared ancestors once. */
static List *
relation_ancestors(Oid relid)
{
	Relation  inhrel	= table_open(InheritsRelationId, AccessShareLock);
	List	 *relations = list_make1_oid(relid);
	ListCell *lc;

	foreach (lc, relations)
	{
		ScanKeyData key;
		SysScanDesc scan;
		HeapTuple	tuple;

		ScanKeyInit(
				&key,
				Anum_pg_inherits_inhrelid,
				BTEqualStrategyNumber,
				F_OIDEQ,
				ObjectIdGetDatum(lfirst_oid(lc)));
		scan = systable_beginscan(
				inhrel, InheritsRelidSeqnoIndexId, true, NULL, 1, &key);
		while (HeapTupleIsValid(tuple = systable_getnext(scan)))
			relations = list_append_unique_oid(
					relations,
					((Form_pg_inherits)GETSTRUCT(tuple))->inhparent);
		systable_endscan(scan);
	}
	table_close(inhrel, AccessShareLock);
	return relations;
}

/*
 * Check if child_oid inherits from ancestor_oid via pg_inherits.
 * Walks up the inheritance chain to handle multi-level partitions.
 */
static bool
oid_inherits_from(Oid child_oid, Oid ancestor_oid)
{
	List *relations;
	bool  found;

	if (child_oid == ancestor_oid)
		return true;

	relations = relation_ancestors(child_oid);
	found	  = list_member_oid(relations, ancestor_oid);
	list_free(relations);
	return found;
}

/*
 * Return the attnos of relid holding the later key columns of every BM25
 * index on relid, an ancestor or a partition, led by column attno of relid.
 * Columns match by name, as inherited attribute numbers can differ.  These
 * are the clause fields a run-time typed query anchored on attno can rank.
 */
List *
tp_anchor_field_attnos(Oid relid, AttrNumber attno)
{
	char	 *anchor = get_attname(relid, attno, true);
	List	 *result = NIL;
	List	 *relations;
	ListCell *parent;

	if (anchor == NULL)
		return NIL;
	relations = relation_ancestors(relid);
	/* A run-time query may name a leaf with no matching parent index. */
	if (get_rel_relkind(relid) == RELKIND_PARTITIONED_TABLE)
	{
		List *parts = find_all_inheritors(relid, AccessShareLock, NULL);

		/* find_all_inheritors starts with relid itself. */
		parts	  = list_delete_first(parts);
		relations = list_concat(relations, parts);
		list_free(parts);
	}
	foreach (parent, relations)
	{
		Oid		  current = lfirst_oid(parent);
		Relation  rel	  = table_open(current, AccessShareLock);
		List	 *indexes = RelationGetIndexList(rel);
		ListCell *lc;

		foreach (lc, indexes)
		{
			HeapTuple	  tuple;
			Form_pg_index form;
			char		 *first;

			if (!tp_is_bm25_index(lfirst_oid(lc)))
				continue;
			tuple = SearchSysCache1(INDEXRELID, lfirst_oid(lc));
			if (!HeapTupleIsValid(tuple))
				continue;
			form  = (Form_pg_index)GETSTRUCT(tuple);
			first = form->indkey.values[0] > 0
						  ? get_attname(current, form->indkey.values[0], true)
						  : NULL;
			for (int i = 1; first != NULL && strcmp(first, anchor) == 0 &&
							i < form->indnkeyatts;
				 i++)
			{
				char	  *name	 = form->indkey.values[i] > 0
										 ? get_attname(
											   current,
											   form->indkey.values[i],
											   true)
										 : NULL;
				AttrNumber field = name ? get_attnum(relid, name)
										: InvalidAttrNumber;

				if (field > 0)
					result = list_append_unique_int(result, field);
			}
			ReleaseSysCache(tuple);
		}
		list_free(indexes);
		table_close(rel, AccessShareLock);
	}
	list_free(relations);
	return result;
}

/*
 * Check if two BM25 indexes match by attribute (for hypertables).
 *
 * This handles cases where chunk indexes don't have pg_inherits relationships
 * to the parent index (e.g., TimescaleDB hypertables). Instead we check:
 * 1. Both indexes use the BM25 access method
 * 2. The scan index's table inherits from the query index's table
 * 3. Every ordered key, expression and the predicate match after translating
 *    inherited columns
 * 4. Both are scored alike: the same persisted per-key analyzers, k1 and b.
 *    A partitioned query index is compared through its leaf on the scan's
 *    table.
 */
bool
tp_indexes_match_by_attribute(Oid scan_index_oid, Oid query_index_oid)
{
	Relation scan_index;
	Relation query_index;
	Relation scan_heap;
	Relation query_heap;
	Relation leaf = NULL;
	AttrMap *map;
	bool	 result	   = true;
	bool	 whole_row = false;
	Node	*query_exprs;
	int		 key_count;

	if (!tp_is_bm25_index(scan_index_oid) ||
		!tp_is_bm25_index(query_index_oid))
		return false;
	scan_index	= index_open(scan_index_oid, AccessShareLock);
	query_index = index_open(query_index_oid, AccessShareLock);
	key_count	= query_index->rd_index->indnkeyatts;
	if (scan_index->rd_index->indnkeyatts != key_count ||
		!oid_inherits_from(
				scan_index->rd_index->indrelid,
				query_index->rd_index->indrelid))
	{
		index_close(query_index, AccessShareLock);
		index_close(scan_index, AccessShareLock);
		return false;
	}
	scan_heap  = table_open(scan_index->rd_index->indrelid, AccessShareLock);
	query_heap = table_open(query_index->rd_index->indrelid, AccessShareLock);
	map		   = build_attrmap_by_name(
			   RelationGetDescr(scan_heap), RelationGetDescr(query_heap), false);
	for (int i = 0; i < key_count; i++)
	{
		AttrNumber query_att = query_index->rd_index->indkey.values[i];
		AttrNumber scan_att	 = scan_index->rd_index->indkey.values[i];

		if ((query_att > 0 ? map->attnums[query_att - 1] : query_att) !=
					scan_att ||
			query_index->rd_opfamily[i] != scan_index->rd_opfamily[i] ||
			query_index->rd_opcintype[i] != scan_index->rd_opcintype[i] ||
			query_index->rd_indcollation[i] != scan_index->rd_indcollation[i])
		{
			result = false;
			break;
		}
	}
	query_exprs = map_variable_attnos(
			(Node *)list_make2(
					RelationGetIndexExpressions(query_index),
					RelationGetIndexPredicate(query_index)),
			1,
			0,
			map,
			scan_heap->rd_rel->reltype,
			&whole_row);
	result = result && !whole_row &&
			 equal(query_exprs,
				   list_make2(
						   RelationGetIndexExpressions(scan_index),
						   RelationGetIndexPredicate(scan_index)));
	if (query_index->rd_rel->relkind != RELKIND_PARTITIONED_INDEX)
		leaf = query_index;
	else if (result)
	{
		List	 *indexes = RelationGetIndexList(scan_heap);
		ListCell *lc;

		foreach (lc, indexes)
		{
			if (oid_inherits_from(lfirst_oid(lc), query_index_oid))
			{
				leaf = index_open(lfirst_oid(lc), AccessShareLock);
				break;
			}
		}
		list_free(indexes);
	}
	result = result && leaf != NULL &&
			 leaf->rd_rel->relkind == RELKIND_INDEX &&
			 scan_index->rd_rel->relkind == RELKIND_INDEX &&
			 leaf->rd_index->indisvalid && scan_index->rd_index->indisvalid &&
			 RelationGetNumberOfBlocks(leaf) > 0 &&
			 RelationGetNumberOfBlocks(scan_index) > 0;
	if (result)
	{
		TpIndexMetaPage qm = tp_get_metapage(leaf);
		TpIndexMetaPage sm = tp_get_metapage(scan_index);

		for (int i = 0; result && i < key_count; i++)
		{
			Oid config = tp_resolve_index_text_config(leaf, qm, i, true);

			result = OidIsValid(config) &&
					 config == tp_resolve_index_text_config(
									   scan_index, sm, i, true);
		}
		result = result && qm->k1 == sm->k1 && qm->b == sm->b;
		pfree(qm);
		pfree(sm);
	}
	if (leaf != NULL && leaf != query_index)
		index_close(leaf, AccessShareLock);
	free_attrmap(map);
	table_close(query_heap, AccessShareLock);
	table_close(scan_heap, AccessShareLock);
	index_close(query_index, AccessShareLock);
	index_close(scan_index, AccessShareLock);

	return result;
}

/*
 * Look up the table AttrNumber of the 1-based index key position keypos on
 * index_oid, and (optionally) the index's table OID.  Returns
 * InvalidAttrNumber if the position is out of range or the index is not found.
 */
AttrNumber
tp_index_key_attno(Oid index_oid, int keypos, Oid *relid)
{
	HeapTuple	  idx_tuple;
	Form_pg_index idx_form;
	AttrNumber	  attno = InvalidAttrNumber;

	if (relid)
		*relid = InvalidOid;

	idx_tuple = SearchSysCache1(INDEXRELID, ObjectIdGetDatum(index_oid));
	if (!HeapTupleIsValid(idx_tuple))
		return InvalidAttrNumber;

	idx_form = (Form_pg_index)GETSTRUCT(idx_tuple);
	if (relid)
		*relid = idx_form->indrelid;
	if (keypos >= 1 && keypos <= idx_form->indnatts)
		attno = idx_form->indkey.values[keypos - 1];

	ReleaseSysCache(idx_tuple);
	return attno;
}

/*
 * A bm25query ranks relative to its index's first key: a typed query's field
 * positions are defined from it, and a legacy query always scores field zero.
 * Report a query anchored on used_attno, another column of the index's table.
 */
void
tp_report_first_key_error(Oid index_oid, AttrNumber used_attno, bool typed)
{
	Oid		   relid	   = InvalidOid;
	AttrNumber first_attno = tp_index_key_attno(index_oid, 1, &relid);
	char	  *index_name  = get_rel_name(index_oid);
	char	  *first_col   = OidIsValid(relid) && first_attno > 0
								   ? get_attname(relid, first_attno, true)
								   : NULL;
	char	  *used_col	   = OidIsValid(relid) && used_attno > 0
								   ? get_attname(relid, used_attno, true)
								   : NULL;

	if (!typed)
		ereport(ERROR,
				(errcode(ERRCODE_WRONG_OBJECT_TYPE),
				 errmsg("bm25query on index \"%s\" must reference its first "
						"key column \"%s\"",
						index_name ? index_name : "(unknown)",
						first_col ? first_col : "(unknown)"),
				 errdetail(
						 "Column \"%s\" is a later key of the index, but an "
						 "untyped bm25query always scores the first key.",
						 used_col ? used_col : "(unknown)"),
				 errhint("Use bm25_query() with bm25_field() to rank a later "
						 "key column.")));

	ereport(ERROR,
			(errcode(ERRCODE_WRONG_OBJECT_TYPE),
			 errmsg("cannot bind the BM25 row ranking to index \"%s\"",
					index_name ? index_name : "(unknown)"),
			 errhint("Score the indexed table row in its own query, before "
					 "grouping or projecting it.")));
}

/*
 * Report a query whose explicitly named index does not cover the searched
 * column attno of relid.
 */
void
tp_report_not_on_column_error(Oid index_oid, Oid relid, AttrNumber attno)
{
	char *index_name = get_rel_name(index_oid);
	char *col_name	 = get_attname(relid, attno, false);
	char *table_name = get_rel_name(relid);

	ereport(ERROR,
			(errcode(ERRCODE_WRONG_OBJECT_TYPE),
			 errmsg("index \"%s\" is not on column \"%s\"",
					index_name ? index_name : "(unknown)",
					col_name ? col_name : "(unknown)"),
			 errdetail(
					 "The explicitly specified index is not built on the "
					 "column being searched."),
			 errhint("Use an index that is built on column \"%s\" of table "
					 "\"%s\", or omit the index name to use automatic index "
					 "resolution.",
					 col_name ? col_name : "(unknown)",
					 table_name ? table_name : "(unknown)")));
}

/*
 * If index_oid is a partitioned index left invalid by CREATE INDEX ON ONLY
 * and relid descends from its table, report the missing attachment rather
 * than the caller's less specific error.
 */
void
tp_report_incomplete_index_error(Oid index_oid, Oid relid)
{
	Oid table_oid;

	if (get_rel_relkind(index_oid) != RELKIND_PARTITIONED_INDEX ||
		get_index_isvalid(index_oid))
		return;
	table_oid = IndexGetRelation(index_oid, false);
	if (!oid_inherits_from(relid, table_oid))
		return;
	ereport(ERROR,
			(errcode(ERRCODE_OBJECT_NOT_IN_PREREQUISITE_STATE),
			 errmsg("BM25 index \"%s\" is not valid", get_rel_name(index_oid)),
			 errdetail(
					 "Not every partition of table \"%s\" has an index "
					 "attached to it.",
					 get_rel_name(table_oid)),
			 errhint("Attach an index of each remaining partition with "
					 "ALTER INDEX ... ATTACH PARTITION.")));
}

void
tp_report_wrong_leaf_error(Oid index_oid, Oid table_oid)
{
	ereport(ERROR,
			(errcode(ERRCODE_WRONG_OBJECT_TYPE),
			 errmsg("index \"%s\" cannot score rows from table \"%s\"",
					get_rel_name(index_oid),
					get_rel_name(table_oid)),
			 errdetail(
					 "An explicitly named leaf index can only score rows "
					 "from its own partition."),
			 errhint("Restrict the query to that partition, or name the "
					 "parent index.")));
}

void
tp_report_cannot_bind_error(void)
{
	ereport(ERROR,
			(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
			 errmsg("ranked BM25 fallback cannot bind the requested field"),
			 errhint("Rank in a query level that reads the indexed table "
					 "itself, not a view or subquery that hides its "
					 "columns.")));
}

/*
 * Return the 1-based key position on index_oid of column attno of relid, 0
 * when the index does not cover it, or -1 when relid is unrelated: neither
 * the index's table, a descendant of it, nor, for an index on a partition,
 * one of its ancestors.
 */
int
tp_anchor_key_position(Oid index_oid, Oid relid, AttrNumber attno)
{
	Oid			  table_oid;
	HeapTuple	  tuple;
	Form_pg_index form;
	int			  keypos = 0;

	tp_index_key_attno(index_oid, 0, &table_oid);
	if (!OidIsValid(table_oid) || !(oid_inherits_from(relid, table_oid) ||
									(get_rel_relispartition(table_oid) &&
									 oid_inherits_from(table_oid, relid))))
		return -1;
	if (relid != table_oid)
	{
		/* Inherited tables can have different attribute numbers. */
		char *column = get_attname(relid, attno, true);

		attno = column ? get_attnum(table_oid, column) : InvalidAttrNumber;
	}
	tuple = SearchSysCache1(INDEXRELID, ObjectIdGetDatum(index_oid));
	if (!HeapTupleIsValid(tuple))
		return 0;
	form = (Form_pg_index)GETSTRUCT(tuple);
	for (int i = 0; attno > 0 && keypos == 0 && i < form->indnkeyatts; i++)
		if (form->indkey.values[i] == attno)
			keypos = i + 1;
	ReleaseSysCache(tuple);
	return keypos;
}

/*
 * Validate a score anchored on column attno of relid against the query's
 * index the way an index scan does: an untyped query and a typed ordering
 * must use the first key, and a typed value must name a column of the
 * index's table.  A typed projection on a later key scores the supplied
 * scalar.  An untyped projection on a column the index does not cover,
 * including one of an unrelated table, keeps its single-column behavior:
 * the first key's statistics score it.
 */
void
tp_validate_anchor(
		Oid index_oid, Oid relid, AttrNumber attno, bool typed, bool ordering)
{
	int keypos;

	/*
	 * An expression, a hidden subquery column or an INSTEAD OF trigger's row
	 * has no table provenance to validate.
	 */
	if (!OidIsValid(relid) || get_rel_relkind(relid) == RELKIND_VIEW)
		return;
	keypos = tp_anchor_key_position(index_oid, relid, attno);
	if (!ordering && !typed && keypos <= 0)
		return;
	if (keypos <= 0)
		tp_report_not_on_column_error(index_oid, relid, attno);
	if (keypos > 1 && (!typed || ordering))
		tp_report_first_key_error(
				index_oid, tp_index_key_attno(index_oid, keypos, NULL), typed);
}

/*
 * Validate that the query index OID matches the scan index.
 * Allows partitioned index queries to run on partition indexes.
 */
void
tp_validate_query_index(Oid query_index_oid, Relation indexRelation)
{
	Oid scan_index_oid = RelationGetRelid(indexRelation);

	/* Direct match - OK */
	if (query_index_oid == scan_index_oid)
		return;

	/*
	 * Check if query references a partitioned index and scan is on a
	 * partition index (child of the partitioned index).
	 */
	if (get_rel_relkind(query_index_oid) == RELKIND_PARTITIONED_INDEX &&
		oid_inherits_from(scan_index_oid, query_index_oid))
		return;

	/*
	 * Attribute-based matching for TimescaleDB hypertables and other cases
	 * where chunk indexes don't have pg_inherits relationships to the parent.
	 */
	if (tp_indexes_match_by_attribute(scan_index_oid, query_index_oid))
		return;

	tp_report_incomplete_index_error(
			query_index_oid, indexRelation->rd_index->indrelid);
	ereport(ERROR,
			(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
			 errmsg("tpquery index mismatch"),
			 errhint("Query specifies index OID %u but scan is on "
					 "index \"%s\" (OID %u)",
					 query_index_oid,
					 RelationGetRelationName(indexRelation),
					 scan_index_oid)));
}

void
tp_text_config_qualified_name(Oid config_oid, NameData *schema, NameData *name)
{
	HeapTuple		  tuple;
	Form_pg_ts_config config;
	char			 *schema_name;

	tuple = SearchSysCache1(TSCONFIGOID, ObjectIdGetDatum(config_oid));
	if (!HeapTupleIsValid(tuple))
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("cache lookup failed for text search configuration %u",
						config_oid)));

	config		= (Form_pg_ts_config)GETSTRUCT(tuple);
	schema_name = get_namespace_name(config->cfgnamespace);
	if (schema_name == NULL)
	{
		ReleaseSysCache(tuple);
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_SCHEMA),
				 errmsg("schema for text search configuration %u does not "
						"exist",
						config_oid)));
	}

	memset(schema, 0, sizeof(*schema));
	memset(name, 0, sizeof(*name));
	namestrcpy(schema, schema_name);
	*name = config->cfgname;
	pfree(schema_name);
	ReleaseSysCache(tuple);
}

static bool
tp_text_config_names_valid(const TpTextConfigIdentity *identity)
{
	return memchr(identity->schema.data, '\0', NAMEDATALEN) != NULL &&
		   memchr(identity->name.data, '\0', NAMEDATALEN) != NULL;
}

static bool
tp_legacy_text_config_matches(const char *reloption, Form_pg_ts_config config)
{
	ErrorSaveContext escontext = {.type = T_ErrorSaveContext};
	List			*names;
	char			*schema_name = NULL;
	bool			 matches	 = false;

	names = stringToQualifiedNameList(reloption, (Node *)&escontext);
	if (SOFT_ERROR_OCCURRED(&escontext) || names == NIL ||
		list_length(names) > 2)
		goto done;

	if (strcmp(strVal(llast(names)), NameStr(config->cfgname)) != 0)
		goto done;

	if (list_length(names) == 2)
	{
		schema_name = get_namespace_name(config->cfgnamespace);
		matches		= schema_name != NULL &&
				  strcmp(strVal(linitial(names)), schema_name) == 0;
	}
	else
		matches = true;

done:
	if (schema_name != NULL)
		pfree(schema_name);
	if (names != NIL)
		list_free_deep(names);
	return matches;
}

static void
tp_missing_index_text_config(
		Relation					index,
		const TpTextConfigIdentity *identity,
		TpFieldId					field_id)
{
	char *index_name = tp_get_qualified_index_name(index);

	if (identity->name.data[0] != '\0' && tp_text_config_names_valid(identity))
	{
		TpOpclassOptions *options =
				index->rd_opcoptions == NULL
						? NULL
						: (TpOpclassOptions *)index->rd_opcoptions[field_id];

		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("text search configuration \"%s.%s\" used by index "
						"\"%s\" does not exist",
						NameStr(identity->schema),
						NameStr(identity->name),
						RelationGetRelationName(index)),
				 options && options->text_config_offset > 0
						 ? errhint("Recreate index %s with an existing "
								   "text_config "
								   "for key %u.",
								   index_name,
								   field_id + 1)
						 : errhint("REINDEX INDEX %s. If the configuration "
								   "was "
								   "renamed or dropped, first point "
								   "text_config at an "
								   "existing configuration: ALTER INDEX %s "
								   "SET "
								   "(text_config = "
								   "'<schema>.<configuration>').",
								   index_name,
								   index_name)));
	}

	ereport(ERROR,
			(errcode(ERRCODE_UNDEFINED_OBJECT),
			 errmsg("index \"%s\" was built with a text search "
					"configuration that no longer matches its text_config "
					"setting",
					RelationGetRelationName(index)),
			 errdetail(
					 "Indexes built before pg_textsearch 1.7.0 must be "
					 "rebuilt after pg_upgrade."),
			 errhint("REINDEX INDEX %s", index_name)));
}

Oid
tp_resolve_index_text_config(
		Relation		index,
		TpIndexMetaPage metap,
		TpFieldId		field_id,
		bool			missing_ok)
{
	TpTextConfigIdentity *identity;
	Oid					  saved;
	HeapTuple			  tuple;
	Form_pg_ts_config	  config;
	Oid					  config_oid = InvalidOid;
	bool				  named;
	bool				  matches;
	char				 *reloption = NULL;

	if (field_id >= metap->field_count)
		ereport(ERROR,
				(errcode(ERRCODE_INDEX_CORRUPTED),
				 errmsg("bm25 index field count does not match metapage")));
	identity = &metap->configs[field_id];
	saved	 = metap->fields[field_id].text_config_oid;
	named	 = identity->name.data[0] != '\0';

	/*
	 * Custom OIDs are stable within a cluster. Built-in OIDs are not stable
	 * across pg_upgrade, so named indexes resolve those by their saved name.
	 */
	if (saved >= FirstNormalObjectId)
	{
		tuple = SearchSysCache1(TSCONFIGOID, ObjectIdGetDatum(saved));
		if (HeapTupleIsValid(tuple))
		{
			ReleaseSysCache(tuple);
			return saved;
		}
	}

	if (named && tp_text_config_names_valid(identity))
	{
		Oid namespace_oid = get_namespace_oid(NameStr(identity->schema), true);

		if (OidIsValid(namespace_oid))
		{
			tuple = SearchSysCache2(
					TSCONFIGNAMENSP,
					NameGetDatum(&identity->name),
					ObjectIdGetDatum(namespace_oid));
			if (HeapTupleIsValid(tuple))
			{
				config_oid = ((Form_pg_ts_config)GETSTRUCT(tuple))->oid;
				ReleaseSysCache(tuple);
				return config_oid;
			}
		}
	}
	else if (!named && saved < FirstNormalObjectId && metap->field_count == 1)
	{
		TpOptions *options = (TpOptions *)index->rd_options;

		if (options != NULL && options->text_config_offset > 0)
			reloption = pstrdup((char *)options + options->text_config_offset);

		tuple = SearchSysCache1(TSCONFIGOID, ObjectIdGetDatum(saved));
		if (HeapTupleIsValid(tuple))
		{
			config	= (Form_pg_ts_config)GETSTRUCT(tuple);
			matches = reloption != NULL &&
					  tp_legacy_text_config_matches(reloption, config);
			ReleaseSysCache(tuple);
		}
		else
			matches = false;

		if (reloption != NULL)
			pfree(reloption);
		if (matches)
			return saved;
	}

	if (missing_ok)
		return InvalidOid;

	tp_missing_index_text_config(index, identity, field_id);
	pg_unreachable();
}
