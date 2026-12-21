/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * resolve.c - Index name resolution and query validation
 */
#include <postgres.h>

#include <access/genam.h>
#include <access/htup_details.h>
#include <access/sysattr.h>
#include <access/table.h>
#include <access/transam.h>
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
#include <utils/acl.h>
#include <utils/builtins.h>
#include <utils/fmgroids.h>
#include <utils/lsyscache.h>
#include <utils/regproc.h>
#include <utils/rel.h>
#include <utils/syscache.h>

#include "access/am.h"
#include "index/resolve.h"

/*
 * Maximum depth for walking inheritance hierarchies.
 * Prevents infinite loops in case of catalog corruption.
 */
#define MAX_INHERITANCE_DEPTH 32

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
 * Enforce that the current user may read the contents of the given BM25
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
 * index reads (plain key columns plus any columns referenced by an
 * expression index or a partial-index predicate).
 */
void
tp_check_index_read_privilege(Oid index_oid)
{
	HeapTuple	  indtup;
	Form_pg_index indform;
	Oid			  heap_oid;
	Oid			  heap_nsp;
	Oid			  userid = GetUserId();
	AclResult	  aclresult;
	Bitmapset	 *attnos   = NULL;
	bool		  wholerow = false;
	int			  i;
	int			  nkeycols;
	Datum		  datum;
	bool		  isnull;

	indtup = SearchSysCache1(INDEXRELID, ObjectIdGetDatum(index_oid));
	if (!HeapTupleIsValid(indtup))
		return; /* not an index; nothing to check */

	indform	 = (Form_pg_index)GETSTRUCT(indtup);
	heap_oid = indform->indrelid;

	/*
	 * Reading through the index requires USAGE on the schema containing the
	 * indexed table, exactly as a direct index scan would. Enforce it before
	 * any table- or column-level decision so a withheld schema cannot be
	 * probed via scoring.
	 */
	heap_nsp = get_rel_namespace(heap_oid);
	aclresult =
			object_aclcheck(NamespaceRelationId, heap_nsp, userid, ACL_USAGE);
	if (aclresult != ACLCHECK_OK)
	{
		ReleaseSysCache(indtup);
		aclcheck_error(aclresult, OBJECT_SCHEMA, get_namespace_name(heap_nsp));
	}

	/* Table-level SELECT is sufficient. */
	aclresult = pg_class_aclcheck(heap_oid, userid, ACL_SELECT);
	if (aclresult == ACLCHECK_OK)
	{
		ReleaseSysCache(indtup);
		return;
	}

	/*
	 * No table-level SELECT: fall back to per-column checks. Collect every
	 * heap attribute the index reads - plain key columns, plus any columns
	 * referenced by an expression index or a partial-index predicate -
	 * offsetting by FirstLowInvalidHeapAttributeNumber to match
	 * pull_varattnos().
	 */
	nkeycols = indform->indnkeyatts;
	for (i = 0; i < nkeycols; i++)
	{
		AttrNumber attno = indform->indkey.values[i];

		if (attno != 0)
			attnos = bms_add_member(
					attnos, attno - FirstLowInvalidHeapAttributeNumber);
	}

	/* Expression-index columns, if any. */
	datum = SysCacheGetAttr(
			INDEXRELID, indtup, Anum_pg_index_indexprs, &isnull);
	if (!isnull)
	{
		char *str  = TextDatumGetCString(datum);
		Node *node = stringToNode(str);

		pull_varattnos(node, 1, &attnos);
		pfree(str);
	}

	/* Partial-index predicate columns, if any. */
	datum = SysCacheGetAttr(
			INDEXRELID, indtup, Anum_pg_index_indpred, &isnull);
	if (!isnull)
	{
		char *str  = TextDatumGetCString(datum);
		Node *node = stringToNode(str);

		pull_varattnos(node, 1, &attnos);
		pfree(str);
	}

	ReleaseSysCache(indtup);

	/*
	 * If we could not pin down any concrete column, fail closed using the
	 * table-level result.
	 */
	if (bms_is_empty(attnos))
		aclcheck_error(
				aclresult,
				get_relkind_objtype(get_rel_relkind(heap_oid)),
				get_rel_name(heap_oid));

	i = -1;
	while ((i = bms_next_member(attnos, i)) >= 0)
	{
		AttrNumber attno = i + FirstLowInvalidHeapAttributeNumber;

		/*
		 * A whole-row (attno == 0) or system-column (attno < 0) reference
		 * cannot be resolved to a single named column; defer it and require
		 * SELECT on every column below, matching core's whole-row handling
		 * in ExecCheckOneRelPerms().
		 */
		if (attno <= InvalidAttrNumber)
		{
			wholerow = true;
			continue;
		}

		aclresult = pg_attribute_aclcheck(heap_oid, attno, userid, ACL_SELECT);
		if (aclresult != ACLCHECK_OK)
			aclcheck_error_col(
					aclresult,
					get_relkind_objtype(get_rel_relkind(heap_oid)),
					get_rel_name(heap_oid),
					get_attname(heap_oid, attno, false));
	}

	if (wholerow)
	{
		aclresult = pg_attribute_aclcheck_all(
				heap_oid, userid, ACL_SELECT, ACLMASK_ALL);
		if (aclresult != ACLCHECK_OK)
			aclcheck_error(
					aclresult,
					get_relkind_objtype(get_rel_relkind(heap_oid)),
					get_rel_name(heap_oid));
	}

	bms_free(attnos);
}

/*
 * Check if child_oid inherits from ancestor_oid via pg_inherits.
 * Walks up the inheritance chain to handle multi-level partitions.
 */
static bool
oid_inherits_from(Oid child_oid, Oid ancestor_oid)
{
	Relation inhrel;
	Oid		 current_oid = child_oid;
	bool	 found		 = false;
	int		 depth		 = MAX_INHERITANCE_DEPTH;

	if (child_oid == ancestor_oid)
		return true;

	inhrel = table_open(InheritsRelationId, AccessShareLock);

	while (depth-- > 0)
	{
		SysScanDesc scan;
		ScanKeyData key;
		HeapTuple	tuple;
		Oid			parent_oid = InvalidOid;

		ScanKeyInit(
				&key,
				Anum_pg_inherits_inhrelid,
				BTEqualStrategyNumber,
				F_OIDEQ,
				ObjectIdGetDatum(current_oid));

		scan = systable_beginscan(
				inhrel, InheritsRelidSeqnoIndexId, true, NULL, 1, &key);

		tuple = systable_getnext(scan);
		if (HeapTupleIsValid(tuple))
		{
			Form_pg_inherits inhform = (Form_pg_inherits)GETSTRUCT(tuple);
			parent_oid				 = inhform->inhparent;
		}

		systable_endscan(scan);

		if (!OidIsValid(parent_oid))
			break; /* Reached top of hierarchy */

		if (parent_oid == ancestor_oid)
		{
			found = true;
			break;
		}

		current_oid = parent_oid;
	}

	table_close(inhrel, AccessShareLock);

	return found;
}

/*
 * Check if two BM25 indexes match by attribute (for hypertables).
 *
 * This handles cases where chunk indexes don't have pg_inherits relationships
 * to the parent index (e.g., TimescaleDB hypertables). Instead we check:
 * 1. Both indexes use the BM25 access method
 * 2. The scan index's table inherits from the query index's table
 * 3. Both indexes are on the same column attribute number
 */
static bool
indexes_match_by_attribute(Oid scan_index_oid, Oid query_index_oid)
{
	HeapTuple  scan_idx_tuple;
	HeapTuple  query_idx_tuple;
	HeapTuple  scan_class_tuple;
	HeapTuple  query_class_tuple;
	Oid		   scan_heap_oid;
	Oid		   query_heap_oid;
	Oid		   bm25_am_oid;
	bool	   result = false;
	AttrNumber scan_attnum;
	AttrNumber query_attnum;
	HeapTuple  am_tuple;

	/* Look up bm25 access method OID */
	am_tuple = SearchSysCache1(AMNAME, CStringGetDatum("bm25"));
	if (!HeapTupleIsValid(am_tuple))
		return false;
	bm25_am_oid = ((Form_pg_am)GETSTRUCT(am_tuple))->oid;
	ReleaseSysCache(am_tuple);

	/* Get pg_index entries for both indexes */
	scan_idx_tuple =
			SearchSysCache1(INDEXRELID, ObjectIdGetDatum(scan_index_oid));
	if (!HeapTupleIsValid(scan_idx_tuple))
		return false;

	query_idx_tuple =
			SearchSysCache1(INDEXRELID, ObjectIdGetDatum(query_index_oid));
	if (!HeapTupleIsValid(query_idx_tuple))
	{
		ReleaseSysCache(scan_idx_tuple);
		return false;
	}

	/* Get heap OIDs from pg_index */
	scan_heap_oid  = ((Form_pg_index)GETSTRUCT(scan_idx_tuple))->indrelid;
	query_heap_oid = ((Form_pg_index)GETSTRUCT(query_idx_tuple))->indrelid;

	/* Get attribute numbers (assume single-column BM25 indexes) */
	scan_attnum = ((Form_pg_index)GETSTRUCT(scan_idx_tuple))->indkey.values[0];
	query_attnum =
			((Form_pg_index)GETSTRUCT(query_idx_tuple))->indkey.values[0];

	/* Check if both indexes use BM25 access method */
	scan_class_tuple =
			SearchSysCache1(RELOID, ObjectIdGetDatum(scan_index_oid));
	query_class_tuple =
			SearchSysCache1(RELOID, ObjectIdGetDatum(query_index_oid));

	if (HeapTupleIsValid(scan_class_tuple) &&
		HeapTupleIsValid(query_class_tuple))
	{
		Oid scan_am	 = ((Form_pg_class)GETSTRUCT(scan_class_tuple))->relam;
		Oid query_am = ((Form_pg_class)GETSTRUCT(query_class_tuple))->relam;

		if (scan_am == bm25_am_oid && query_am == bm25_am_oid &&
			oid_inherits_from(scan_heap_oid, query_heap_oid))
		{
			if (scan_attnum != 0 && query_attnum != 0)
			{
				/*
				 * Plain column: compare by column name rather
				 * than raw attnum.  Dropped columns can cause
				 * parent and child tables to have different
				 * physical attnums for the same logical column
				 * (e.g., TimescaleDB hypertables or inheritance
				 * after ALTER TABLE DROP COLUMN).
				 */
				char *scan_colname =
						get_attname(scan_heap_oid, scan_attnum, true);
				char *query_colname =
						get_attname(query_heap_oid, query_attnum, true);

				if (scan_colname && query_colname &&
					strcmp(scan_colname, query_colname) == 0)
				{
					result = true;
				}
			}
			else if (scan_attnum == 0 && query_attnum == 0)
			{
				/*
				 * Expression indexes: compare stored
				 * expression trees from pg_index.
				 */
				Datum scan_expr_d, query_expr_d;
				bool  scan_null, query_null;

				scan_expr_d = SysCacheGetAttr(
						INDEXRELID,
						scan_idx_tuple,
						Anum_pg_index_indexprs,
						&scan_null);
				query_expr_d = SysCacheGetAttr(
						INDEXRELID,
						query_idx_tuple,
						Anum_pg_index_indexprs,
						&query_null);

				if (!scan_null && !query_null)
				{
					char *scan_str	  = TextDatumGetCString(scan_expr_d);
					char *query_str	  = TextDatumGetCString(query_expr_d);
					List *scan_exprs  = (List *)stringToNode(scan_str);
					List *query_exprs = (List *)stringToNode(query_str);

					pfree(scan_str);
					pfree(query_str);

					if (equal(scan_exprs, query_exprs))
						result = true;
				}
			}
		}
	}

	/* Cleanup */
	if (HeapTupleIsValid(scan_class_tuple))
		ReleaseSysCache(scan_class_tuple);
	if (HeapTupleIsValid(query_class_tuple))
		ReleaseSysCache(query_class_tuple);
	ReleaseSysCache(scan_idx_tuple);
	ReleaseSysCache(query_idx_tuple);

	return result;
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
	if (indexes_match_by_attribute(scan_index_oid, query_index_oid))
		return;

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
tp_text_config_names_valid(TpIndexMetaPage metap)
{
	return memchr(metap->text_config_schema.data, '\0', NAMEDATALEN) != NULL &&
		   memchr(metap->text_config_name.data, '\0', NAMEDATALEN) != NULL;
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
tp_missing_index_text_config(Relation index, TpIndexMetaPage metap)
{
	char *index_name = tp_get_qualified_index_name(index);

	if (metap->text_config_name.data[0] != '\0' &&
		tp_text_config_names_valid(metap))
	{
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("text search configuration \"%s.%s\" used by index "
						"\"%s\" does not exist",
						NameStr(metap->text_config_schema),
						NameStr(metap->text_config_name),
						RelationGetRelationName(index)),
				 errhint("REINDEX INDEX %s. If the configuration was "
						 "renamed or dropped, first point text_config at an "
						 "existing configuration: ALTER INDEX %s SET "
						 "(text_config = '<schema>.<configuration>').",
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
		Relation index, TpIndexMetaPage metap, bool missing_ok)
{
	HeapTuple		  tuple;
	Form_pg_ts_config config;
	Oid				  config_oid = InvalidOid;
	bool			  named;
	bool			  matches;
	char			 *reloption = NULL;

	named = metap->text_config_name.data[0] != '\0';

	/*
	 * Custom OIDs are stable within a cluster. Built-in OIDs are not stable
	 * across pg_upgrade, so named indexes resolve those by their saved name.
	 */
	if (metap->text_config_oid >= FirstNormalObjectId)
	{
		tuple = SearchSysCache1(
				TSCONFIGOID, ObjectIdGetDatum(metap->text_config_oid));
		if (HeapTupleIsValid(tuple))
		{
			ReleaseSysCache(tuple);
			return metap->text_config_oid;
		}
	}

	if (named && tp_text_config_names_valid(metap))
	{
		Oid namespace_oid =
				get_namespace_oid(NameStr(metap->text_config_schema), true);

		if (OidIsValid(namespace_oid))
		{
			tuple = SearchSysCache2(
					TSCONFIGNAMENSP,
					NameGetDatum(&metap->text_config_name),
					ObjectIdGetDatum(namespace_oid));
			if (HeapTupleIsValid(tuple))
			{
				config_oid = ((Form_pg_ts_config)GETSTRUCT(tuple))->oid;
				ReleaseSysCache(tuple);
				return config_oid;
			}
		}
	}
	else if (!named && metap->text_config_oid < FirstNormalObjectId)
	{
		TpOptions *options = (TpOptions *)index->rd_options;

		if (options != NULL && options->text_config_offset > 0)
			reloption = pstrdup((char *)options + options->text_config_offset);

		tuple = SearchSysCache1(
				TSCONFIGOID, ObjectIdGetDatum(metap->text_config_oid));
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
			return metap->text_config_oid;
	}

	if (missing_ok)
		return InvalidOid;

	tp_missing_index_text_config(index, metap);
	pg_unreachable();
}
