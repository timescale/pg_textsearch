/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * query.c - bm25query data type implementation
 */
#include <postgres.h>

#include <access/genam.h>
#include <access/htup_details.h>
#include <access/relation.h>
#include <access/table.h>
#include <access/xact.h>
#include <catalog/index.h>
#include <catalog/indexing.h>
#include <catalog/namespace.h>
#include <catalog/partition.h>
#include <catalog/pg_am.h>
#include <catalog/pg_class.h>
#include <catalog/pg_index.h>
#include <catalog/pg_inherits.h>
#include <commands/defrem.h>
#include <fmgr.h>
#include <lib/stringinfo.h>
#include <libpq/pqformat.h>
#include <limits.h>
#include <math.h>
#include <miscadmin.h>
#include <nodes/pg_list.h>
#include <nodes/value.h>
#include <tsearch/ts_type.h>
#include <utils/builtins.h>
#include <utils/fmgroids.h>
#include <utils/hsearch.h>
#include <utils/lsyscache.h>
#include <utils/regproc.h>
#include <utils/rel.h>
#include <utils/syscache.h>
#include <varatt.h>

#include "access/am.h"
#include "constants.h"
#include "index/metapage.h"
#include "index/resolve.h"
#include "index/source.h"
#include "index/state.h"
#include "memtable/cache_source.h"
#include "memtable/chain_source.h"
#include "planner/hooks.h"
#include "scoring/bm25.h"
#include "scoring/snapshot.h"
#include "segment/fieldnorm.h"
#include "segment/graph_snapshot.h"
#include "segment/io.h"
#include "segment/segment.h"
#include "types/array.h"
#include "types/query.h"
#include "types/vector.h"

/*
 * Cache for per-query IDF values to avoid repeated segment lookups.
 *
 * When the <@> operator is called per-row (e.g., ORDER BY text <@> query),
 * we need to calculate IDF for each query term. Without caching, this
 * requires opening all segments for EVERY row, which is catastrophically
 * slow with 1.86M rows and multiple segments.
 *
 * The cache is stored in fn_extra and persists for the duration of the
 * query. IDF values are computed once on first call and reused.  Rows
 * scored through a partitioned index keep one cache per leaf.
 *
 * Cached terms are capped: the cache is keyed by index state, not by
 * query text, so a per-row query value would otherwise accumulate the
 * whole corpus vocabulary for the life of the statement.  Terms past
 * the cap are simply recomputed.
 */
#define TP_MAX_CACHED_IDF_TERMS 1024

typedef struct TermIdfEntry
{
	char  *term;	 /* null-terminated term string */
	uint32 doc_freq; /* unified doc frequency (memtable + segments) */
	float4 idf;		 /* cached IDF value */
} TermIdfEntry;

typedef struct QueryScoreCache
{
	Oid			  index_oid; /* index this cache is for */
	uint64		  snapshot_serial;
	int32		  total_docs;  /* total docs at cache time */
	float4		  avg_doc_len; /* avg doc length at cache time */
	int			  num_terms;   /* number of cached terms */
	int			  terms_capacity;
	MemoryContext context;
	TermIdfEntry *terms;
} QueryScoreCache;

/*
 * A partitioned index's leaf for a scored row's table.  Resolving it
 * scans catalogs, so a call site does that once per table, and rows
 * from alternating leaves do not evict each other's IDF caches.
 */
typedef struct LeafScoreKey
{
	Oid parent_index_oid;
	Oid table_oid;
} LeafScoreKey;

typedef struct LeafScore
{
	LeafScoreKey	 key;
	Oid				 index_oid;
	QueryScoreCache *cache;
} LeafScore;

/* fn_extra of a scoring call site */
typedef struct ScoreCallState
{
	QueryScoreCache *cache; /* for an index that is not partitioned */
	HTAB			*leaves;
} ScoreCallState;

/* Local helper functions */

static float4 find_term_frequency_in_arrays(
		char **doc_terms,
		int32 *doc_frequencies,
		int	   doc_term_count,
		char  *query_lexeme);

/*
 * Look up cached IDF for a term. Returns -1.0 if not found in cache.
 */
static float4
lookup_cached_idf(QueryScoreCache *cache, const char *term, uint32 *doc_freq)
{
	int i;

	if (!cache)
		return -1.0f;

	for (i = 0; i < cache->num_terms; i++)
	{
		if (strcmp(cache->terms[i].term, term) == 0)
		{
			if (doc_freq)
				*doc_freq = cache->terms[i].doc_freq;
			return cache->terms[i].idf;
		}
	}
	return -1.0f;
}

/*
 * Add a term's IDF to the cache.
 */
static void
cache_term_idf(
		QueryScoreCache *cache, const char *term, uint32 doc_freq, float4 idf)
{
	int new_capacity;

	if (!cache)
		return;

	if (cache->num_terms >= TP_MAX_CACHED_IDF_TERMS)
		return;

	if (cache->num_terms == cache->terms_capacity)
	{
		new_capacity = cache->terms_capacity == 0 ? 16
												  : cache->terms_capacity * 2;
		if (new_capacity > TP_MAX_CACHED_IDF_TERMS)
			new_capacity = TP_MAX_CACHED_IDF_TERMS;
		if (cache->terms == NULL)
			cache->terms = MemoryContextAlloc(
					cache->context, sizeof(TermIdfEntry) * new_capacity);
		else
			cache->terms = repalloc(
					cache->terms, sizeof(TermIdfEntry) * new_capacity);
		cache->terms_capacity = new_capacity;
	}

	cache->terms[cache->num_terms].term =
			MemoryContextStrdup(cache->context, term);
	cache->terms[cache->num_terms].doc_freq = doc_freq;
	cache->terms[cache->num_terms].idf		= idf;
	cache->num_terms++;
}

/*
 * Check if the cache is valid for the current index state.
 */
static bool
cache_is_valid(QueryScoreCache *cache, Oid index_oid, uint64 snapshot_serial)
{
	if (!cache)
		return false;
	if (cache->index_oid != index_oid)
		return false;
	if (cache->snapshot_serial != snapshot_serial)
		return false;
	return true;
}

static bool
query_cache_misses_document_term(
		QueryScoreCache *cache,
		TSVector		 query,
		char		   **doc_terms,
		int32			*doc_frequencies,
		int				 doc_term_count)
{
	WordEntry *entries;
	char	  *lexemes;

	entries = ARRPTR(query);
	lexemes = STRPTR(query);
	for (int i = 0; i < query->size; i++)
	{
		char  *term;
		float4 idf;
		uint32 doc_freq;
		float4 tf;

		term = pnstrdup(lexemes + entries[i].pos, entries[i].len);
		idf	 = lookup_cached_idf(cache, term, &doc_freq);
		if (idf >= 0.0f)
		{
			/*
			 * A cached term cannot force the full sources open, so its
			 * frequency in the document does not matter here.  Checking
			 * the cache first keeps the common all-cached row off the
			 * O(doc_term_count) scan that scoring repeats anyway.
			 */
			pfree(term);
			continue;
		}
		tf = find_term_frequency_in_arrays(
				doc_terms, doc_frequencies, doc_term_count, term);
		pfree(term);
		if (tf != 0.0f)
			return true;
	}

	return false;
}

PG_FUNCTION_INFO_V1(tpquery_in);
PG_FUNCTION_INFO_V1(tpquery_out);
PG_FUNCTION_INFO_V1(tpquery_recv);
PG_FUNCTION_INFO_V1(tpquery_send);
PG_FUNCTION_INFO_V1(to_tpquery_text);
PG_FUNCTION_INFO_V1(to_tpquery_text_index);
PG_FUNCTION_INFO_V1(bm25_text_bm25query_score);
PG_FUNCTION_INFO_V1(bm25_text_text_score);
PG_FUNCTION_INFO_V1(bm25_textarray_bm25query_score);
PG_FUNCTION_INFO_V1(bm25_textarray_text_score);
PG_FUNCTION_INFO_V1(tpquery_eq);
PG_FUNCTION_INFO_V1(bm25_get_current_score);

/*
 * bm25_get_current_score - stub function for ORDER BY optimization
 *
 * The planner-injected call reads the identified scan's ORDER BY value.
 * Direct SQL calls are rejected because the last scanned score may belong
 * to a tuple filtered by heap visibility or row-level security.
 */
Datum
bm25_get_current_score(PG_FUNCTION_ARGS)
{
	if (PG_NARGS() != 1)
		ereport(ERROR,
				(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
				 errmsg("bm25_get_current_score() is planner-only")));
	PG_RETURN_FLOAT8(tp_get_scan_score(fcinfo));
}

/*
 * tpquery input function
 * Formats:
 *   "query_text" - simple query without index (InvalidOid)
 *   "index_name:query_text" - query with index name (resolved to OID)
 * Note: If query_text contains a colon, use to_tpquery() instead
 */
Datum
tpquery_in(PG_FUNCTION_ARGS)
{
	char	*str = PG_GETARG_CSTRING(0);
	char	*colon;
	TpQuery *result;

	/* Check for index name prefix (format: "index_name:query") */
	colon = strchr(str, ':');
	if (colon && colon != str)
	{
		/* Found colon and it's not at the start - extract index name */
		int	  index_name_len = colon - str;
		char *index_name	 = palloc(index_name_len + 1);
		char *query_text	 = colon + 1; /* Skip past : */

		/* Copy the index name */
		memcpy(index_name, str, index_name_len);
		index_name[index_name_len] = '\0';

		/* Create query with index name (resolves to OID) */
		result = create_tpquery_from_name(query_text, index_name);
		pfree(index_name);
	}
	else
	{
		/* No index name prefix - create without index */
		result = create_tpquery(str, InvalidOid);
	}

	PG_RETURN_POINTER(result);
}

/*
 * tpquery output function
 * Converts OID back to index name for display
 */
Datum
tpquery_out(PG_FUNCTION_ARGS)
{
	TpQuery	  *tpquery = (TpQuery *)PG_DETOAST_DATUM(PG_GETARG_DATUM(0));
	StringInfo str	   = makeStringInfo();

	if (OidIsValid(tpquery->index_oid))
	{
		/* Format with index name: "index_name:query_text" */
		char *index_name = get_rel_name(tpquery->index_oid);
		char *query_text = get_tpquery_text(tpquery);

		/*
		 * Qualify an index the search path does not reach, as regclass
		 * does, so that the text reads back as the same index.  A name
		 * with a dot is qualified too: the input reads it as schema.name.
		 */
		if (index_name && (!RelationIsVisible(tpquery->index_oid) ||
						   strchr(index_name, '.') != NULL))
			index_name = quote_qualified_identifier(
					get_namespace_name(get_rel_namespace(tpquery->index_oid)),
					index_name);

		if (index_name)
			appendStringInfo(str, "%s:%s", index_name, query_text);
		else
			/* Index was dropped - show OID for debugging */
			appendStringInfo(
					str, "[oid=%u]:%s", tpquery->index_oid, query_text);
	}
	else
	{
		/* Format without index: just the query text */
		char *query_text = get_tpquery_text(tpquery);

		appendStringInfo(str, "%s", query_text);
	}

	PG_RETURN_CSTRING(str->data);
}

/*
 * tpquery receive function (binary input)
 * Binary format v1: version (1 byte) + index_oid (4 bytes) + query_text_len
 *                   (4 bytes) + query_text
 * Binary format v2: version (1 byte) + flags (1 byte) + index_oid (4 bytes) +
 *                   query_text_len (4 bytes) + query_text
 */
Datum
tpquery_recv(PG_FUNCTION_ARGS)
{
	StringInfo buf = (StringInfo)PG_GETARG_POINTER(0);
	TpQuery	  *result;
	uint8	   version;
	uint8	   flags = 0;
	Oid		   index_oid;
	int32	   query_text_len;
	char	  *query_text;
	bool	   explicit_index;

	/* Read and validate version */
	version = pq_getmsgbyte(buf);
	if (version != 1 && version != 2)
		ereport(ERROR,
				(errcode(ERRCODE_DATA_EXCEPTION),
				 errmsg("unsupported bm25query binary format version %u",
						version),
				 errhint("Expected version 1 or 2. This may indicate data "
						 "from "
						 "an incompatible pg_textsearch version.")));

	/* Read flags for v2+ */
	if (version >= 2)
		flags = pq_getmsgbyte(buf);

	index_oid	   = pq_getmsgint(buf, sizeof(Oid));
	query_text_len = pq_getmsgint(buf, sizeof(int32));

	/* Validate length to prevent unbounded memory allocation */
	if (query_text_len < 0 || query_text_len > 1000000) /* 1MB limit */
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("invalid query text length: %d", query_text_len)));

	query_text = palloc(query_text_len + 1);
	pq_copymsgbytes(buf, query_text, query_text_len);
	query_text[query_text_len] = '\0';

	explicit_index = (flags & TPQUERY_FLAG_EXPLICIT_INDEX) != 0;
	result = create_tpquery_explicit(query_text, index_oid, explicit_index);
	pfree(query_text);

	PG_RETURN_POINTER(result);
}

/*
 * tpquery send function (binary output)
 * Binary format v2: version (1 byte) + flags (1 byte) + index_oid (4 bytes) +
 *                   query_text_len (4 bytes) + query_text
 */
Datum
tpquery_send(PG_FUNCTION_ARGS)
{
	TpQuery		  *tpquery = (TpQuery *)PG_DETOAST_DATUM(PG_GETARG_DATUM(0));
	StringInfoData buf;
	char		  *query_text;

	pq_begintypsend(&buf);
	pq_sendint8(&buf, TPQUERY_VERSION);
	/* Planner-only hints never cross the type's binary I/O boundary. */
	pq_sendint8(&buf, tpquery->flags & TPQUERY_FLAG_EXPLICIT_INDEX);
	pq_sendint32(&buf, tpquery->index_oid);
	pq_sendint32(&buf, tpquery->query_text_len);

	query_text = get_tpquery_text(tpquery);
	pq_sendbytes(&buf, query_text, tpquery->query_text_len);

	PG_RETURN_BYTEA_P(pq_endtypsend(&buf));
}

/*
 * Create a tpquery from text (no index - InvalidOid)
 */
Datum
to_tpquery_text(PG_FUNCTION_ARGS)
{
	text	*input_text = PG_GETARG_TEXT_PP(0);
	char	*query_text = text_to_cstring(input_text);
	TpQuery *result		= create_tpquery(query_text, InvalidOid);

	pfree(query_text);
	PG_RETURN_POINTER(result);
}

/*
 * Create a tpquery from text with index name (resolves to OID)
 */
Datum
to_tpquery_text_index(PG_FUNCTION_ARGS)
{
	text	*input_text = PG_GETARG_TEXT_PP(0);
	text	*index_text = PG_GETARG_TEXT_PP(1);
	char	*query_text = text_to_cstring(input_text);
	char	*index_name = text_to_cstring(index_text);
	TpQuery *result		= create_tpquery_from_name(query_text, index_name);

	pfree(query_text);
	pfree(index_name);
	PG_RETURN_POINTER(result);
}

/*
 * Resolve a parent index through the scored row's table ancestry. Never
 * substitute an arbitrary sibling's statistics.
 */
static Oid
find_partition_index(Oid parent_index_oid, Oid table_oid)
{
	Oid	  parent_table = IndexGetRelation(parent_index_oid, false);
	Oid	  index_oid	   = parent_index_oid;
	List *ancestors;
	bool  found_parent = false;

	if (!OidIsValid(table_oid))
	{
		if (!tp_partition_scoring_available())
			ereport(ERROR,
					(errcode(ERRCODE_OBJECT_NOT_IN_PREREQUISITE_STATE),
					 errmsg("partitioned BM25 scoring requires updating the "
							"pg_textsearch extension"),
					 errhint("Run ALTER EXTENSION pg_textsearch UPDATE.")));
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("partitioned BM25 scoring requires a row's partition"),
				 errhint("Score rows where the partitioned table is "
						 "scanned, before grouping or set operations, or "
						 "name a leaf partition's index.")));
	}

	ancestors = lcons_oid(table_oid, get_partition_ancestors(table_oid));
	for (int i = list_length(ancestors) - 1; i >= 0; i--)
	{
		Oid		 child_table_oid = list_nth_oid(ancestors, i);
		Relation child_table;

		if (!found_parent)
		{
			found_parent = (child_table_oid == parent_table);
			continue;
		}

		child_table = table_open(child_table_oid, AccessShareLock);
		index_oid	= index_get_partition(child_table, index_oid);
		table_close(child_table, AccessShareLock);
		if (!OidIsValid(index_oid))
			break;
	}
	list_free(ancestors);

	if (!found_parent || !OidIsValid(index_oid) ||
		get_rel_relkind(index_oid) != RELKIND_INDEX)
		ereport(ERROR,
				(errcode(ERRCODE_WRONG_OBJECT_TYPE),
				 errmsg("table is not a leaf partition of the BM25 index"),
				 errdetail(
						 "Index \"%s\" cannot score rows from table \"%s\".",
						 get_rel_name(parent_index_oid),
						 get_rel_name(table_oid))));

	return index_oid;
}

/*
 * Find the first child BM25 index for an inheritance parent index.
 * This handles hypertables where child indexes don't have pg_inherits
 * relationship to the parent index - we find via the table hierarchy.
 *
 * Returns InvalidOid if no matching child index found.
 */
static Oid
find_first_child_bm25_index(Oid parent_index_oid, const char *indexed_colname)
{
	Relation	  inhrel;
	SysScanDesc	  scan;
	HeapTuple	  tuple;
	ScanKeyData	  skey;
	HeapTuple	  idx_tuple;
	Form_pg_index idx_form;
	Oid			  parent_table_oid;
	Oid			  bm25_am_oid;
	Oid			  result = InvalidOid;

	if (!indexed_colname)
		return InvalidOid;

	/* Look up BM25 access method OID */
	bm25_am_oid = get_am_oid("bm25", true);
	if (!OidIsValid(bm25_am_oid))
		return InvalidOid;

	/* Get the table this index is on */
	idx_tuple =
			SearchSysCache1(INDEXRELID, ObjectIdGetDatum(parent_index_oid));
	if (!HeapTupleIsValid(idx_tuple))
		return InvalidOid;
	idx_form		 = (Form_pg_index)GETSTRUCT(idx_tuple);
	parent_table_oid = idx_form->indrelid;
	ReleaseSysCache(idx_tuple);

	/* Find first child table */
	inhrel = table_open(InheritsRelationId, AccessShareLock);

	ScanKeyInit(
			&skey,
			Anum_pg_inherits_inhparent,
			BTEqualStrategyNumber,
			F_OIDEQ,
			ObjectIdGetDatum(parent_table_oid));

	scan = systable_beginscan(
			inhrel, InheritsParentIndexId, true, NULL, 1, &skey);

	while ((tuple = systable_getnext(scan)) != NULL && result == InvalidOid)
	{
		Form_pg_inherits inhform		 = (Form_pg_inherits)GETSTRUCT(tuple);
		Oid				 child_table_oid = inhform->inhrelid;
		Relation		 child_table;
		List			*child_indexes;
		ListCell		*lc;

		child_table	  = table_open(child_table_oid, AccessShareLock);
		child_indexes = RelationGetIndexList(child_table);

		foreach (lc, child_indexes)
		{
			Oid			  child_idx_oid = lfirst_oid(lc);
			HeapTuple	  child_idx_tuple;
			HeapTuple	  child_class_tuple;
			Form_pg_index child_idx_form;
			Form_pg_class child_class_form;
			AttrNumber	  child_attnum;
			char		 *child_colname;

			child_idx_tuple = SearchSysCache1(
					INDEXRELID, ObjectIdGetDatum(child_idx_oid));
			if (!HeapTupleIsValid(child_idx_tuple))
				continue;

			child_idx_form = (Form_pg_index)GETSTRUCT(child_idx_tuple);

			/*
			 * Match by column name instead of raw attnum.
			 * Dropped columns can cause attnum drift between
			 * parent and child tables.
			 */
			if (child_idx_form->indnatts < 1)
			{
				ReleaseSysCache(child_idx_tuple);
				continue;
			}

			child_attnum  = child_idx_form->indkey.values[0];
			child_colname = get_attname(child_table_oid, child_attnum, true);

			if (!child_colname || strcmp(child_colname, indexed_colname) != 0)
			{
				ReleaseSysCache(child_idx_tuple);
				continue;
			}

			/* Check it's a BM25 index */
			child_class_tuple =
					SearchSysCache1(RELOID, ObjectIdGetDatum(child_idx_oid));
			if (!HeapTupleIsValid(child_class_tuple))
			{
				ReleaseSysCache(child_idx_tuple);
				continue;
			}

			child_class_form = (Form_pg_class)GETSTRUCT(child_class_tuple);

			if (child_class_form->relam == bm25_am_oid)
			{
				result = child_idx_oid;
				ReleaseSysCache(child_class_tuple);
				ReleaseSysCache(child_idx_tuple);
				break;
			}

			ReleaseSysCache(child_class_tuple);
			ReleaseSysCache(child_idx_tuple);
		}

		list_free(child_indexes);
		table_close(child_table, AccessShareLock);
	}

	systable_endscan(scan);
	table_close(inhrel, AccessShareLock);

	return result;
}

/*
 * Find the scored table's leaf of a partitioned index, resolving it only
 * on the call site's first row from that table.
 */
static LeafScore *
lookup_leaf_score(
		ScoreCallState *state,
		MemoryContext	context,
		Oid				parent_index_oid,
		Oid				table_oid)
{
	LeafScoreKey key;
	LeafScore	*leaf;
	Oid			 index_oid;

	if (state->leaves == NULL)
	{
		HASHCTL ctl;

		ctl.keysize	  = sizeof(LeafScoreKey);
		ctl.entrysize = sizeof(LeafScore);
		ctl.hcxt	  = context;
		state->leaves = hash_create(
				"pg_textsearch leaf scores",
				16,
				&ctl,
				HASH_ELEM | HASH_BLOBS | HASH_CONTEXT);
	}

	key.parent_index_oid = parent_index_oid;
	key.table_oid		 = table_oid;
	leaf				 = hash_search(state->leaves, &key, HASH_FIND, NULL);
	if (leaf != NULL)
		return leaf;

	/* Resolve first, so a failed lookup leaves no entry behind. */
	index_oid		= find_partition_index(parent_index_oid, table_oid);
	leaf			= hash_search(state->leaves, &key, HASH_ENTER, NULL);
	leaf->index_oid = index_oid;
	leaf->cache		= NULL;
	return leaf;
}

/*
 * Helper: Validate query and get index
 * Returns opened index relation, sets index_oid_out if provided, and
 * points cache_slot_out at the IDF cache for the returned index.
 *
 * For partitioned indexes, use the row's leaf index for both configuration
 * and statistics, but authorize access through the caller-named parent.
 */
static Relation
validate_and_open_index(
		FmgrInfo		  *flinfo,
		TpQuery			  *query,
		Oid				   table_oid,
		Oid				  *index_oid_out,
		QueryScoreCache ***cache_slot_out)
{
	ScoreCallState *state;
	Oid				index_oid = get_tpquery_index_oid(query);
	Relation		index_rel;
	char			relkind;

	if (!OidIsValid(index_oid))
	{
		/* No index resolved - return ERROR */
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("text <@> tpquery operator requires index"),
				 errhint("Use to_tpquery(text, index_name) for standalone "
						 "scoring")));
	}

	/* Stored OIDs are untrusted; validate under lock before reading data. */
	index_rel = relation_open(index_oid, AccessShareLock);
	if (!tp_is_bm25_index(index_oid))
		ereport(ERROR,
				(errcode(ERRCODE_WRONG_OBJECT_TYPE),
				 errmsg("\"%s\" is not a bm25 index",
						RelationGetRelationName(index_rel))));

	/*
	 * Enforce the invoking role's SELECT privilege on the indexed relation
	 * and column before reading any index-derived data. Standalone scoring
	 * opens the index directly, bypassing the executor's range-table
	 * permission checks.
	 */
	tp_check_index_read_privilege(index_oid);

	state = flinfo->fn_extra;
	if (state == NULL)
	{
		state = MemoryContextAllocZero(flinfo->fn_mcxt, sizeof(*state));
		flinfo->fn_extra = state;
	}
	*cache_slot_out = &state->cache;

	/*
	 * Check if this is a partitioned index. Partitioned indexes don't have
	 * storage - they're just templates.
	 */
	relkind = index_rel->rd_rel->relkind;
	if (relkind == RELKIND_PARTITIONED_INDEX)
	{
		Relation   parent_rel = index_rel;
		LeafScore *leaf		  = lookup_leaf_score(
				  state, flinfo->fn_mcxt, index_oid, table_oid);

		index_oid		= leaf->index_oid;
		*cache_slot_out = &leaf->cache;
		index_rel		= index_open(index_oid, AccessShareLock);
		relation_close(parent_rel, AccessShareLock);
	}

	if (index_oid_out)
		*index_oid_out = index_oid;

	return index_rel;
}

/*
 * Helper: Find term frequency in document by linear scan of the
 * (terms, frequencies) arrays returned by tp_tokenize_text.
 */
static float4
find_term_frequency_in_arrays(
		char **doc_terms,
		int32 *doc_frequencies,
		int	   doc_term_count,
		char  *query_lexeme)
{
	int i;

	for (i = 0; i < doc_term_count; i++)
	{
		if (strcmp(doc_terms[i], query_lexeme) == 0)
			return (float4)doc_frequencies[i];
	}

	return 0.0f; /* Term not found */
}

/*
 * Helper: Calculate BM25 score for a single term
 */
static float4
calculate_term_score(
		float4 tf,
		float4 idf,
		float4 doc_length,
		float4 avg_doc_len,
		float4 k1,
		float4 b,
		int	   query_freq)
{
	double numerator_d;
	double denominator_d;
	float4 term_score;

	/* BM25 formula: IDF * tf*(k1+1) / (tf + k1*(1-b+b*dl/avgdl)) */
	numerator_d = (double)tf * ((double)k1 + 1.0);

	if (avg_doc_len > 0.0f)
	{
		denominator_d = (double)tf +
						(double)k1 * (1.0 - (double)b +
									  (double)b * ((double)doc_length /
												   (double)avg_doc_len));
	}
	else
	{
		denominator_d = (double)tf + (double)k1;
	}

	term_score = (float4)((double)idf * (numerator_d / denominator_d) *
						  (double)query_freq);

	return term_score;
}

static QueryScoreCache *
tp_standalone_prepare_cache(
		QueryScoreCache	 **slot,
		MemoryContext	   parent_context,
		Oid				   index_oid,
		Relation		   index_rel,
		TpScoringSnapshot *snapshot,
		TpIndexMetaPage	  *metap_out,
		Oid				  *text_config_oid,
		int32			  *total_docs,
		float4			  *avg_doc_len)
{
	TpIndexMetaPage	 metap;
	QueryScoreCache *cache;

	Assert(slot != NULL);
	Assert(snapshot != NULL);
	Assert(metap_out != NULL);
	Assert(text_config_oid != NULL);
	Assert(total_docs != NULL);
	Assert(avg_doc_len != NULL);

	metap			 = &snapshot->graph->metapage;
	*metap_out		 = metap;
	*text_config_oid = tp_resolve_index_text_config(index_rel, metap, false);
	*total_docs		 = snapshot->total_docs;
	*avg_doc_len	 = snapshot->avg_doc_len;

	cache = *slot;
	if (!cache_is_valid(cache, index_oid, snapshot->serial))
	{
		MemoryContext cache_context;

		if (cache != NULL)
			MemoryContextDelete(cache->context);
		/* Small blocks: a call site may keep one cache per leaf. */
		cache_context = AllocSetContextCreate(
				parent_context,
				"pg_textsearch standalone score cache",
				ALLOCSET_SMALL_SIZES);
		cache = (QueryScoreCache *)
				MemoryContextAllocZero(cache_context, sizeof(QueryScoreCache));
		cache->index_oid	   = index_oid;
		cache->snapshot_serial = snapshot->serial;
		cache->total_docs	   = *total_docs;
		cache->avg_doc_len	   = *avg_doc_len;
		cache->num_terms	   = 0;
		cache->context		   = cache_context;
		*slot				   = cache;
	}

	return cache;
}

/*
 * BM25 scoring function for text <@> bm25query operations
 *
 * This operator is called per-row when scoring documents, so we use fn_extra
 * to cache IDF values across rows. Without caching, each row would require
 * opening all segments for each query term - catastrophic for large indexes.
 */
Datum
bm25_text_bm25query_score(PG_FUNCTION_ARGS)
{
	text	*text_arg	= PG_GETARG_TEXT_PP(0);
	TpQuery *query		= (TpQuery *)PG_DETOAST_DATUM(PG_GETARG_DATUM(1));
	char	*query_text = get_tpquery_text(query);
	Oid		 index_oid;

	/*
	 * Reassigned inside PG_TRY and read by PG_CATCH, so they must survive
	 * the longjmp.
	 */
	Relation volatile index_rel	  = NULL;
	TpIndexMetaPage			metap = NULL;
	TpScoringSnapshot	   *scoring;
	TpSegmentGraphSnapshot *segment_snapshot;
	Oid						text_config_oid;
	char				  **doc_terms		= NULL;
	int32				   *doc_frequencies = NULL;
	int						doc_term_count	= 0;
	int						raw_doc_length;
	Datum					query_tsvector_datum;
	TSVector				query_tsvector;
	WordEntry			   *query_entries;
	char				   *query_lexemes_start;
	TpLocalIndexState	   *index_state;
	TpDataSource *volatile memtable_src = NULL;
	float4			  avg_doc_len;
	int32			  total_docs;
	float8			  result = 0.0;
	int				  q_i;
	float4			  doc_length;
	int				  query_term_count;
	QueryScoreCache	 *cache;
	QueryScoreCache **cache_slot;
	bool			  is_partitioned;
	char			 *indexed_colname = NULL;

	is_partitioned =
			(get_rel_relkind(get_tpquery_index_oid(query)) ==
			 RELKIND_PARTITIONED_INDEX);
	/* The planner passes the row's tableoid as an opaque internal Datum. */
	index_rel = validate_and_open_index(
			fcinfo->flinfo,
			query,
			PG_NARGS() == 3 ? PG_GETARG_OID(2) : InvalidOid,
			&index_oid,
			&cache_slot);

	/*
	 * Get the indexed column name for child index matching.
	 * We use the column name rather than the raw attnum because
	 * dropped columns can cause attnum drift between parent and
	 * child tables (e.g., TimescaleDB hypertables).
	 */
	{
		HeapTuple	  idx_tuple;
		Form_pg_index idx_form;
		Oid			  lookup_oid;

		lookup_oid = index_oid;
		idx_tuple  = SearchSysCache1(INDEXRELID, ObjectIdGetDatum(lookup_oid));
		if (HeapTupleIsValid(idx_tuple))
		{
			idx_form = (Form_pg_index)GETSTRUCT(idx_tuple);
			if (idx_form->indnatts >= 1)
			{
				AttrNumber attnum = idx_form->indkey.values[0];
				indexed_colname =
						get_attname(idx_form->indrelid, attnum, true);
			}
			ReleaseSysCache(idx_tuple);
		}
	}

	PG_TRY();
	{
		/*
		 * Surface the pre-v1.3 upgrade data-loss marker to standalone
		 * scoring callers too.  This path does not go through
		 * tp_beginscan, so without this the WARNING would only reach
		 * index-scan (ORDER BY ... LIMIT) workloads.  The per-session
		 * throttle is shared, so at most one warning per index fires.
		 */
		tp_warn_if_pending_docid(index_rel);

		index_state = tp_get_local_index_state(index_oid);
		if (!index_state)
			ereport(ERROR,
					(errcode(ERRCODE_INTERNAL_ERROR),
					 errmsg("could not get index state for index OID %u",
							RelationGetRelid(index_rel))));

		scoring			 = tp_scoring_snapshot_get(index_rel, NULL, 0, NULL);
		segment_snapshot = scoring->graph;

		/*
		 * If a storage-less inheritance parent was selected, switch to its
		 * first physical child and use its scoring snapshot.
		 */
		if (!is_partitioned && scoring->total_docs == 0 &&
			indexed_colname != NULL)
		{
			Oid first_child_idx =
					find_first_child_bm25_index(index_oid, indexed_colname);

			if (OidIsValid(first_child_idx))
			{
				TpLocalIndexState *child_state = tp_get_local_index_state(
						first_child_idx);

				if (child_state && child_state->shared)
				{
					Relation old_rel = index_rel;

					metap = NULL;

					index_rel = index_open(first_child_idx, AccessShareLock);
					index_close(old_rel, AccessShareLock);
					index_state = child_state;

					scoring =
							tp_scoring_snapshot_get(index_rel, NULL, 0, NULL);
					segment_snapshot = scoring->graph;
				}
			}
		}
		cache = tp_standalone_prepare_cache(
				cache_slot,
				fcinfo->flinfo->fn_mcxt,
				index_oid,
				index_rel,
				scoring,
				&metap,
				&text_config_oid,
				&total_docs,
				&avg_doc_len);

		/* Tokenize the query text to get query terms (always small) */
		query_tsvector_datum = DirectFunctionCall2Coll(
				to_tsvector_byid,
				InvalidOid,
				ObjectIdGetDatum(text_config_oid),
				PointerGetDatum(cstring_to_text(query_text)));

		query_tsvector		= DatumGetTSVector(query_tsvector_datum);
		query_entries		= ARRPTR(query_tsvector);
		query_lexemes_start = STRPTR(query_tsvector);

		/* Cache-hit rows need no memtable source or dictionary lookups. */
		raw_doc_length = tp_tokenize_text(
				text_arg,
				text_config_oid,
				&doc_terms,
				&doc_frequencies,
				&doc_term_count);

		if (query_cache_misses_document_term(
					cache,
					query_tsvector,
					doc_terms,
					doc_frequencies,
					doc_term_count))
		{
			memtable_src = tp_memtable_source_create_for_snapshot(
					index_state,
					index_rel,
					&segment_snapshot->memtable,
					scoring->recovery,
					NULL,
					0);
		}

		/*
		 * Calculate document length with fieldnorm quantization.
		 * We use the same encode/decode as segments to ensure the operator
		 * produces identical scores to index scans. This quantization is
		 * a deliberate approximation following Lucene's SmallFloat scheme.
		 */
		doc_length = (float4)decode_fieldnorm(
				encode_fieldnorm(raw_doc_length));
		query_term_count = query_tsvector->size;

		/* Calculate BM25 score for each query term */
		for (q_i = 0; q_i < query_term_count; q_i++)
		{
			char *query_lexeme_raw = query_lexemes_start +
									 query_entries[q_i].pos;
			int	   lexeme_len = query_entries[q_i].len;
			char  *query_lexeme;
			float4 idf;
			float4 tf; /* term frequency in document */
			float4 term_score;
			int	   query_freq;

			/* Create properly null-terminated string from tsvector lexeme */
			query_lexeme = palloc(lexeme_len + 1);
			memcpy(query_lexeme, query_lexeme_raw, lexeme_len);
			query_lexeme[lexeme_len] = '\0';

			if (query_entries[q_i].haspos)
				query_freq = (int32)
						POSDATALEN(query_tsvector, &query_entries[q_i]);
			else
				query_freq = 1;

			/* Find term frequency in the document */
			tf = find_term_frequency_in_arrays(
					doc_terms, doc_frequencies, doc_term_count, query_lexeme);

			if (tf == 0.0f)
			{
				pfree(query_lexeme);
				continue; /* Query term not in document */
			}

			/*
			 * Get IDF from cache if available. The cache avoids repeated
			 * segment opens which was causing catastrophic performance
			 * (opening all segments for each term for each row).
			 */
			{
				uint32 cached_doc_freq = 0;
				idf = lookup_cached_idf(cache, query_lexeme, &cached_doc_freq);

				if (idf < 0.0f)
				{
					/* Cache miss - calculate IDF and cache it */
					uint32 unified_doc_freq	 = 0;
					uint32 memtable_doc_freq = 0;
					uint32 segment_doc_freq	 = 0;

					/*
					 * Phase 4 of issue #374: query the memtable via the
					 * chain source built above (DSA posting lists are dead
					 * code in the live path).
					 */
					if (memtable_src != NULL)
					{
						TpPostingData *postings = tp_source_get_postings(
								memtable_src, query_lexeme);

						if (postings != NULL)
						{
							memtable_doc_freq = (uint32)postings->count;
							tp_source_free_postings(memtable_src, postings);
						}
					}

					Assert(segment_snapshot->roots_captured);

					segment_doc_freq = tp_segment_roots_get_doc_freq(
							index_rel,
							segment_snapshot->roots,
							segment_snapshot->root_count,
							query_lexeme);

					unified_doc_freq = memtable_doc_freq + segment_doc_freq;
					if (unified_doc_freq == 0)
					{
						pfree(query_lexeme);
						continue;
					}

					/* Calculate IDF and cache it */
					idf = tp_calculate_idf(unified_doc_freq, total_docs);
					cache_term_idf(cache, query_lexeme, unified_doc_freq, idf);
				}
			}

			/* Calculate BM25 term score */
			term_score = calculate_term_score(
					tf,
					idf,
					doc_length,
					avg_doc_len,
					metap->k1,
					metap->b,
					query_freq);

			/* Accumulate the score */
			result += term_score;

			/* Free the null-terminated string copy */
			pfree(query_lexeme);
		}

		/* Clean up */
		if (memtable_src != NULL)
		{
			tp_source_close(memtable_src);
			memtable_src = NULL;
		}
		metap = NULL;
		index_close(index_rel, AccessShareLock);
		index_rel = NULL;
	}
	PG_CATCH();
	{
		if (memtable_src != NULL)
			tp_source_close(memtable_src);
		if (index_rel)
			index_close(index_rel, AccessShareLock);
		PG_RE_THROW();
	}
	PG_END_TRY();

	/* Return negative score for PostgreSQL ASC ordering compatibility */
	PG_RETURN_FLOAT8((result > 0) ? -result : result);
}

/*
 * tpquery equality function
 */
Datum
tpquery_eq(PG_FUNCTION_ARGS)
{
	TpQuery *a = (TpQuery *)PG_DETOAST_DATUM(PG_GETARG_DATUM(0));
	TpQuery *b = (TpQuery *)PG_DETOAST_DATUM(PG_GETARG_DATUM(1));

	/* Compare index OIDs */
	if (a->index_oid != b->index_oid)
		PG_RETURN_BOOL(false);

	/* Compare query text lengths */
	if (a->query_text_len != b->query_text_len)
		PG_RETURN_BOOL(false);

	/* Compare query texts */
	{
		char *query_text_a = get_tpquery_text(a);
		char *query_text_b = get_tpquery_text(b);

		if (strcmp(query_text_a, query_text_b) != 0)
			PG_RETURN_BOOL(false);
	}

	PG_RETURN_BOOL(true);
}

/*
 * Utility function to create a tpquery with resolved index OID and flags.
 */
TpQuery *
create_tpquery_explicit(
		const char *query_text, Oid index_oid, bool explicit_index)
{
	TpQuery *result;
	int		 query_text_len = strlen(query_text);
	int		 total_size;

	/* Calculate total size */
	total_size = offsetof(TpQuery, data) + query_text_len + 1;

	result = (TpQuery *)palloc0(total_size);
	SET_VARSIZE(result, total_size);
	result->version		   = TPQUERY_VERSION;
	result->flags		   = explicit_index ? TPQUERY_FLAG_EXPLICIT_INDEX : 0;
	result->index_oid	   = index_oid;
	result->query_text_len = query_text_len;

	/* Copy query text */
	memcpy(result->data, query_text, query_text_len);
	result->data[query_text_len] = '\0';

	return result;
}

/*
 * Utility function to create a tpquery with resolved index OID.
 * Index is marked as NOT explicit (for implicit resolution).
 */
TpQuery *
create_tpquery(const char *query_text, Oid index_oid)
{
	return create_tpquery_explicit(query_text, index_oid, false);
}

/*
 * Create a tpquery from index name (resolves name to OID).
 * Index is marked as EXPLICIT since user provided the name.
 *
 * Partitioned indexes are allowed - they will be resolved to the
 * appropriate partition index at scan time.
 */
TpQuery *
create_tpquery_from_name(const char *query_text, const char *index_name)
{
	Oid	 index_oid		= InvalidOid;
	bool explicit_index = false;

	if (index_name != NULL)
	{
		index_oid = tp_resolve_index_name_shared(index_name);
		if (!OidIsValid(index_oid))
		{
			ereport(ERROR,
					(errcode(ERRCODE_UNDEFINED_OBJECT),
					 errmsg("index \"%s\" does not exist", index_name)));
		}
		explicit_index = true;
	}

	return create_tpquery_explicit(query_text, index_oid, explicit_index);
}

/*
 * Get index OID from tpquery (returns InvalidOid if unresolved)
 */
Oid
get_tpquery_index_oid(TpQuery *tpquery)
{
	return tpquery->index_oid;
}

/*
 * Get query text from tpquery
 */
char *
get_tpquery_text(TpQuery *tpquery)
{
	return TPQUERY_TEXT_PTR(tpquery);
}

/*
 * Check if tpquery has a resolved index
 */
bool
tpquery_has_index(TpQuery *tpquery)
{
	return OidIsValid(tpquery->index_oid);
}

/*
 * Check if tpquery has an explicitly specified index.
 * Returns true if the user specified an index via to_bm25query(text,
 * index_name) or bm25query('index_name:text').
 * Returns false for implicitly resolved indexes.
 */
bool
tpquery_is_explicit_index(TpQuery *tpquery)
{
	/* Version 1 didn't have flags, treat as non-explicit */
	if (tpquery->version < 2)
		return false;
	return (tpquery->flags & TPQUERY_FLAG_EXPLICIT_INDEX) != 0;
}

/*
 * Make a private planner copy carrying scan-local LIMIT information.  The
 * hint is an optional trailer after the existing query string, so values
 * produced by older versions remain valid and their textual/binary form is
 * unchanged.  It is deliberately ignored by output, equality, and scoring.
 */
TpQuery *
tpquery_copy_with_seed_hint(TpQuery *tpquery, int64 k, double selectivity)
{
	Size			old_size = VARSIZE_ANY(tpquery);
	Size			new_size = old_size + sizeof(TpQuerySeedHint);
	TpQuerySeedHint hint;
	TpQuery		   *copy = (TpQuery *)palloc(new_size);

	memcpy(copy, tpquery, old_size);
	SET_VARSIZE(copy, new_size);
	copy->flags |= TPQUERY_FLAG_SEED_HINT;

	memset(&hint, 0, sizeof(hint));
	hint.magic		 = TPQUERY_SEED_HINT_MAGIC;
	hint.k			 = k;
	hint.selectivity = selectivity;

	memcpy((char *)copy + old_size, &hint, sizeof(hint));
	return copy;
}

bool
tpquery_get_seed_hint(TpQuery *tpquery, int64 *k, double *selectivity)
{
	Size base = offsetof(TpQuery, data) + tpquery->query_text_len + 1;
	TpQuerySeedHint hint;

	if ((tpquery->flags & TPQUERY_FLAG_SEED_HINT) == 0 ||
		VARSIZE_ANY(tpquery) < base + sizeof(hint))
		return false;

	memcpy(&hint, (char *)tpquery + base, sizeof(hint));
	if (hint.magic != TPQUERY_SEED_HINT_MAGIC || hint.k <= 0 ||
		hint.k > INT_MAX || !isfinite(hint.selectivity))
		return false;
	*k			 = hint.k;
	*selectivity = hint.selectivity;
	return true;
}

/*
 * Scoring function for text <@> text operations.
 *
 * This function should never actually be called because the planner hook
 * transforms all `text <@> text` expressions to `text <@> bm25query`.
 * We keep this as a fallback that errors with a helpful message.
 */
Datum
bm25_text_text_score(PG_FUNCTION_ARGS)
{
	ereport(ERROR,
			(errcode(ERRCODE_UNDEFINED_OBJECT),
			 errmsg("no BM25 index found for text <@> text expression"),
			 errdetail("Create a BM25 index on the column or use ORDER BY."),
			 errhint("SELECT col <@> to_bm25query('q', 'idx') AS score")));

	PG_RETURN_NULL(); /* never reached */
}

/*
 * Standalone scoring for text[] <@> bm25query.
 *
 * Flattens the array elements into a single space-separated text
 * value, then delegates to bm25_text_bm25query_score().
 */
Datum
bm25_textarray_bm25query_score(PG_FUNCTION_ARGS)
{
	Datum array_datum = PG_GETARG_DATUM(0);
	text *flattened	  = tp_flatten_text_array(array_datum);

	/*
	 * Replace the first argument with the flattened text,
	 * then delegate to the scalar scoring function.
	 */
	fcinfo->args[0].value  = PointerGetDatum(flattened);
	fcinfo->args[0].isnull = false;

	return bm25_text_bm25query_score(fcinfo);
}

/*
 * Error stub for text[] <@> text when planner rewrite fails.
 */
Datum
bm25_textarray_text_score(PG_FUNCTION_ARGS)
{
	ereport(ERROR,
			(errcode(ERRCODE_UNDEFINED_OBJECT),
			 errmsg("no BM25 index found for text[] <@> text "
					"expression"),
			 errdetail(
					 "Create a BM25 index on the column or "
					 "use ORDER BY."),
			 errhint("SELECT col <@> to_bm25query('q', 'idx') "
					 "AS score")));

	PG_RETURN_NULL(); /* never reached */
}
