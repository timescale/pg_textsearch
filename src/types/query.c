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
#include <catalog/pg_proc.h>
#include <commands/defrem.h>
#include <common/int.h>
#include <common/shortest_dec.h>
#include <executor/spi.h>
#include <fmgr.h>
#include <funcapi.h>
#include <lib/stringinfo.h>
#include <libpq/pqformat.h>
#include <limits.h>
#include <math.h>
#include <mb/pg_wchar.h>
#include <miscadmin.h>
#include <nodes/makefuncs.h>
#include <nodes/nodeFuncs.h>
#include <nodes/pg_list.h>
#include <nodes/value.h>
#include <optimizer/clauses.h>
#include <optimizer/optimizer.h>
#include <parser/parse_coerce.h>
#include <parser/parse_collate.h>
#include <parser/scansup.h>
#include <tsearch/ts_type.h>
#include <utils/array.h>
#include <utils/builtins.h>
#include <utils/fmgroids.h>
#include <utils/hsearch.h>
#include <utils/lsyscache.h>
#include <utils/regproc.h>
#include <utils/rel.h>
#include <utils/syscache.h>
#include <utils/typcache.h>
#include <varatt.h>

#include "access/am.h"
#include "constants.h"
#include "debug/injection.h"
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
	TpFieldId	  field_id;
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
	Oid				 anchor_index; /* last anchor validated at this site */
	int64			 anchor_desc;
	int32			 anchor_field; /* 1 + typed clause field, or 0 */
	int				 anchor_attr; /* attribute in the planner's field record */
	bool			 anchor_array;
} ScoreCallState;

typedef struct TpFieldInput
{
	char  *field_name;
	int32  position; /* one-based, once field_name is resolved */
	char  *query_text;
	float8 weight;
} TpFieldInput;

typedef struct TpTextSpan
{
	uint32 begin;
	uint32 end;
} TpTextSpan;

/* Local helper functions */
static float4 find_term_frequency_in_arrays(
		char	  **doc_terms,
		int32	   *doc_frequencies,
		int			doc_term_count,
		const char *query_lexeme);
static TpQuery *create_tpquery_versioned(
		const char *query_text,
		Oid			index_oid,
		bool		explicit_index,
		uint8		version);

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
		char		   **query_terms,
		int				 query_term_count,
		char		   **doc_terms,
		int32			*doc_frequencies,
		int				 doc_term_count)
{
	for (int i = 0; i < query_term_count; i++)
	{
		float4 idf;
		uint32 doc_freq;

		idf = lookup_cached_idf(cache, query_terms[i], &doc_freq);
		if (idf >= 0.0f)
		{
			/*
			 * A cached term cannot force the full sources open, so its
			 * frequency in the document does not matter here.  Checking
			 * the cache first keeps the common all-cached row off the
			 * O(doc_term_count) scan that scoring repeats anyway.
			 */
			continue;
		}
		if (find_term_frequency_in_arrays(
					doc_terms,
					doc_frequencies,
					doc_term_count,
					query_terms[i]) != 0.0f)
			return true;
	}

	return false;
}

static void
tpquery_invalid_v3_binary(const char *detail)
{
	ereport(ERROR,
			(errcode(ERRCODE_INVALID_BINARY_REPRESENTATION),
			 errmsg("invalid binary representation for bm25query"),
			 errdetail_internal("%s", detail)));
}

static int32
tpquery_legacy_text_len(TpQuery *tpquery)
{
	int32 len;

	memcpy(&len, tpquery->data, sizeof(len));
	return len;
}

static char *
tpquery_legacy_text_ptr(TpQuery *tpquery)
{
	return tpquery->data + sizeof(int32);
}

static void
tpquery_validate_legacy(TpQuery *tpquery)
{
	Size  total_size = VARSIZE_ANY(tpquery);
	Size  min_size	 = offsetof(TpQuery, data) + sizeof(int32) + 1;
	int32 query_text_len;
	Size  expected_size;

	if (total_size < min_size)
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("invalid bm25query structure")));

	query_text_len = tpquery_legacy_text_len(tpquery);
	if (query_text_len < 0)
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("invalid bm25query query text length: %d",
						query_text_len)));

	expected_size = offsetof(TpQuery, data) + sizeof(int32) +
					(Size)query_text_len + 1;
	if (total_size !=
		expected_size + ((tpquery->flags & TPQUERY_FLAG_SEED_HINT)
								 ? sizeof(TpQuerySeedHint)
								 : 0))
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("invalid bm25query structure")));

	if (tpquery_legacy_text_ptr(tpquery)[query_text_len] != '\0')
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("invalid bm25query structure")));
}

static uint16
tpquery_v3_clause_count_raw(TpQuery *tpquery)
{
	uint16 clause_count;

	memcpy(&clause_count, tpquery->data, sizeof(clause_count));
	return clause_count;
}

static uint32
tpquery_v3_text_bytes_raw(TpQuery *tpquery)
{
	uint32 text_bytes;

	memcpy(&text_bytes,
		   tpquery->data + 2 * sizeof(uint16),
		   sizeof(text_bytes));
	return text_bytes;
}

static char *
tpquery_v3_clause_ptr(TpQuery *tpquery, uint16 clause_index)
{
	return tpquery->data + 2 * sizeof(uint16) + sizeof(uint32) +
		   ((Size)clause_index * sizeof(TpQueryClause));
}

static char *
tpquery_v3_text_ptr(TpQuery *tpquery)
{
	return tpquery_v3_clause_ptr(
			tpquery, tpquery_v3_clause_count_raw(tpquery));
}

static int
tpquery_span_compare(const void *left, const void *right)
{
	const TpTextSpan *a = left;
	const TpTextSpan *b = right;

	return a->begin != b->begin ? pg_cmp_u32(a->begin, b->begin)
								: pg_cmp_u32(a->end, b->end);
}

static void
tpquery_validate_v3(TpQuery *tpquery)
{
	uint16		clause_count;
	uint16		reserved;
	uint32		text_bytes;
	Size		header_size;
	uint64		clause_bytes;
	uint64		expected_size;
	char	   *text_base;
	TpTextSpan *spans;

	header_size = offsetof(TpQuery, data) + 2 * sizeof(uint16) +
				  sizeof(uint32);
	/* Check the size before reading the header, as legacy does. */
	if (VARSIZE_ANY(tpquery) < header_size)
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("invalid bm25query structure")));

	clause_count = tpquery_v3_clause_count_raw(tpquery);
	memcpy(&reserved, tpquery->data + sizeof(uint16), sizeof(reserved));
	text_bytes = tpquery_v3_text_bytes_raw(tpquery);

	if (clause_count == 0)
		tpquery_invalid_v3_binary("typed bm25query has no clauses");

	if (reserved != 0)
		tpquery_invalid_v3_binary(
				"typed bm25query reserved bytes must be zero");

	if (pg_mul_u64_overflow(
				(uint64)clause_count,
				(uint64)sizeof(TpQueryClause),
				&clause_bytes) ||
		pg_add_u64_overflow(
				(uint64)header_size, clause_bytes, &expected_size) ||
		pg_add_u64_overflow(
				expected_size, (uint64)text_bytes, &expected_size) ||
		expected_size + ((tpquery->flags & TPQUERY_FLAG_SEED_HINT)
								 ? sizeof(TpQuerySeedHint)
								 : 0) !=
				(uint64)VARSIZE_ANY(tpquery))
		tpquery_invalid_v3_binary("typed bm25query length is inconsistent");

	text_base = tpquery_v3_text_ptr(tpquery);
	spans	  = palloc_array(TpTextSpan, clause_count);

	for (uint16 i = 0; i < clause_count; i++)
	{
		TpQueryClause clause;
		uint32		  text_end;
		uint32		  span_end = 0;

		memcpy(&clause, tpquery_v3_clause_ptr(tpquery, i), sizeof(clause));

		if (clause.field_id == TP_FIELD_ID_INVALID)
			tpquery_invalid_v3_binary("typed bm25query field ID is invalid");

		if (isnan(clause.weight) || isinf(clause.weight) ||
			clause.weight < 0.0)
			tpquery_invalid_v3_binary(
					"typed bm25query weight must be finite and nonnegative");

		if (pg_add_u32_overflow(
					clause.text_offset, clause.text_len, &text_end) ||
			pg_add_u32_overflow(text_end, 1U, &span_end) ||
			span_end > text_bytes)
			tpquery_invalid_v3_binary(
					"typed bm25query text range exceeds payload bounds");

		spans[i].begin = clause.text_offset;
		spans[i].end   = span_end;
		if ((i & 0x3f) == 0)
			CHECK_FOR_INTERRUPTS();
	}

	qsort(spans, clause_count, sizeof(*spans), tpquery_span_compare);
	for (uint16 i = 1; i < clause_count; i++)
	{
		if (spans[i - 1].end > spans[i].begin)
			tpquery_invalid_v3_binary(
					"typed bm25query clause text ranges overlap");
	}

	for (uint16 i = 0; i < clause_count; i++)
	{
		TpQueryClause clause;
		uint32		  text_end;

		memcpy(&clause, tpquery_v3_clause_ptr(tpquery, i), sizeof(clause));
		text_end = clause.text_offset + clause.text_len;
		if ((i & 0x3f) == 0)
			CHECK_FOR_INTERRUPTS();
		if (text_base[text_end] != '\0')
			tpquery_invalid_v3_binary(
					"typed bm25query clause text is not NUL-terminated");
		if (memchr(text_base + clause.text_offset, '\0', clause.text_len))
			tpquery_invalid_v3_binary(
					"typed bm25query clause text contains an interior NUL");
		pg_verify_mbstr(
				GetDatabaseEncoding(),
				text_base + clause.text_offset,
				clause.text_len,
				false);
	}
	pfree(spans);
}

/* Reject a non-finite or negative clause weight and normalize -0 to +0. */
void
tpquery_validate_weight(float8 *weight)
{
	if (isnan(*weight) || isinf(*weight) || *weight < 0.0)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("bm25 clause weight must be finite and nonnegative")));
	/* -0 would otherwise keep its sign through some score paths. */
	if (*weight == 0.0)
		*weight = 0.0;
}

/* Validate tpquery's layout; true for a typed (V3) value, false for legacy. */
static bool
tpquery_validated_is_v3(TpQuery *tpquery)
{
	if (VARSIZE_ANY(tpquery) < offsetof(TpQuery, data))
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("invalid bm25query structure")));

	switch (tpquery->version)
	{
	case TPQUERY_VERSION_1:
	case TPQUERY_VERSION_2:
		tpquery_validate_legacy(tpquery);
		return false;
	case TPQUERY_VERSION_3:
		tpquery_validate_v3(tpquery);
		return true;
	default:
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("unsupported bm25query in-memory format version %u",
						tpquery->version)));
	}
	pg_unreachable();
}

/* The index's key count, or 0 when it cannot be opened (checks skip it). */
static uint16
tpquery_index_field_count(Oid index_oid)
{
	Relation index_rel = try_index_open(index_oid, AccessShareLock);
	uint16	 field_count;

	if (!RelationIsValid(index_rel))
		return 0;
	field_count = tp_index_field_count(index_rel);
	index_close(index_rel, AccessShareLock);
	return field_count;
}

/* Bind each clause's field name to that field's position in the index. */
static void
tpquery_resolve_field_names(Oid index_oid, TpFieldInput *clauses, int nclauses)
{
	Relation index = try_index_open(index_oid, AccessShareLock);

	if (!RelationIsValid(index))
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("the BM25 index this bm25query names no longer "
						"exists")));
	for (int i = 0; i < nclauses; i++)
		clauses[i].position =
				tp_index_field_by_name(index, clauses[i].field_name) + 1;
	index_close(index, AccessShareLock);
}

static void
tpquery_maybe_validate_resolved_fields(TpQuery *tpquery)
{
	uint16 field_count;
	uint16 clause_count;

	if (!OidIsValid(tpquery->index_oid) ||
		tpquery->version != TPQUERY_VERSION_3)
		return;

	field_count = tpquery_index_field_count(tpquery->index_oid);
	if (field_count == 0)
		return;

	clause_count = tpquery_clause_count(tpquery);
	for (uint16 i = 0; i < clause_count; i++)
	{
		if (tpquery_get_validated_clause(tpquery, i).field_id >= field_count)
			tpquery_invalid_v3_binary(
					"typed bm25query field exceeds the "
					"referenced index field count");
	}
}

/*
 * Allocate a V3 query and fill its header, or return NULL when it would
 * exceed MaxAllocSize so the caller can raise its own error.
 */
static TpQuery *
tpquery_v3_alloc(
		uint8  flags,
		Oid	   index_oid,
		uint16 clause_count,
		uint16 reserved,
		uint32 text_bytes)
{
	uint64 size = (uint64)offsetof(TpQuery, data) + 2 * sizeof(uint16) +
				  sizeof(uint32) +
				  ((uint64)clause_count * sizeof(TpQueryClause)) + text_bytes;
	TpQuery *result;

	if (size > MaxAllocSize)
		return NULL;

	result = (TpQuery *)palloc0((Size)size);
	SET_VARSIZE(result, (Size)size);
	result->version	  = TPQUERY_VERSION_3;
	result->flags	  = flags;
	result->index_oid = index_oid;
	memcpy(result->data, &clause_count, sizeof(clause_count));
	memcpy(result->data + sizeof(uint16), &reserved, sizeof(reserved));
	memcpy(result->data + 2 * sizeof(uint16), &text_bytes, sizeof(text_bytes));
	return result;
}

static TpQuery *
create_typed_tpquery(
		Oid					index_oid,
		bool				explicit_index,
		uint16				clause_count,
		const TpFieldInput *clauses)
{
	uint32		  text_bytes = 0;
	Size		  clause_offset;
	Size		  text_base_offset;
	Size		  text_offset;
	TpQuery		 *result;
	TpQueryClause encoded;

	if (clause_count == 0)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("bm25_query requires at least one bm25_field "
						"clause")));

	for (uint16 i = 0; i < clause_count; i++)
	{
		uint32 len = (uint32)strlen(clauses[i].query_text);

		if (pg_add_u32_overflow(text_bytes, len + 1, &text_bytes))
			ereport(ERROR,
					(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
					 errmsg("typed bm25query text payload is too large")));
	}

	result = tpquery_v3_alloc(
			explicit_index ? TPQUERY_FLAG_EXPLICIT_INDEX : 0,
			index_oid,
			clause_count,
			0,
			text_bytes);
	if (result == NULL)
		ereport(ERROR,
				(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
				 errmsg("typed bm25query is too large")));

	clause_offset	 = 2 * sizeof(uint16) + sizeof(uint32);
	text_base_offset = clause_offset +
					   ((Size)clause_count * sizeof(TpQueryClause));
	text_offset = text_base_offset;

	for (uint16 i = 0; i < clause_count; i++)
	{
		Size   len			   = strlen(clauses[i].query_text);
		uint32 public_position = (uint32)clauses[i].position;
		char  *text_ptr		   = result->data + text_offset;

		/*
		 * The whole struct is copied into the value, so its ABI padding
		 * is part of the representation.  Zero it before assigning any
		 * member: otherwise two identical queries built through
		 * different paths differ byte for byte, and PostgreSQL compares
		 * Const datums byte-wise.
		 */
		memset(&encoded, 0, sizeof(encoded));
		encoded.field_id	= (TpFieldId)(public_position - 1);
		encoded.weight		= clauses[i].weight;
		encoded.text_offset = (uint32)(text_offset - text_base_offset);
		encoded.text_len	= (uint32)len;
		memcpy(result->data + clause_offset, &encoded, sizeof(encoded));
		memcpy(text_ptr, clauses[i].query_text, len);
		text_ptr[len] = '\0';

		clause_offset += sizeof(TpQueryClause);
		text_offset += len + 1;
	}

	tpquery_validate_v3(result);
	return result;
}

static char *
tpquery_next_token(char **rest, char delim)
{
	char *start = *rest;
	char *sep;

	if (start == NULL)
		return NULL;

	sep = strchr(start, delim);
	if (sep == NULL)
		*rest = NULL;
	else
	{
		*sep  = '\0';
		*rest = sep + 1;
	}

	return start;
}

static bool
tpquery_is_escape_sequence(char ch)
{
	return ch == '\\' || ch == ';';
}

static char *
tpquery_next_escaped_token(char **rest, char delim)
{
	char *start = *rest;
	char *ptr;

	if (start == NULL)
		return NULL;

	for (ptr = start; *ptr != '\0'; ptr++)
	{
		if (*ptr == '\\' && ptr[1] != '\0' &&
			tpquery_is_escape_sequence(ptr[1]))
		{
			ptr++;
			continue;
		}

		if (*ptr == delim)
		{
			*ptr  = '\0';
			*rest = ptr + 1;
			return start;
		}
	}

	*rest = NULL;
	return start;
}

static void
tpquery_unescape_clause_text(char *text)
{
	char *src = text;
	char *dst = text;

	while (*src != '\0')
	{
		if (*src == '\\' && src[1] != '\0' &&
			tpquery_is_escape_sequence(src[1]))
			src++;

		*dst++ = *src++;
	}

	*dst = '\0';
}

static void
tpquery_append_escaped_clause_text(
		StringInfo str, const char *text, uint32 text_len)
{
	for (uint32 i = 0; i < text_len; i++)
	{
		if (tpquery_is_escape_sequence(text[i]))
			appendStringInfoChar(str, '\\');

		appendStringInfoChar(str, text[i]);
	}
}

/*
 * The old input resolver rejects three-component names, independently of
 * catalog contents. These prefixes therefore cannot claim a successful
 * legacy input. Binary and in-memory versions are unaffected.
 */
#define TPQUERY_TEXT_LEGACY "pg_textsearch.query.v2:"
#define TPQUERY_TEXT_TYPED	"pg_textsearch.query.v3:"

/* Find the payload separator outside SQL-quoted identifier components. */
static const char *
tpquery_text_separator(const char *str)
{
	bool quoted = false;

	for (const char *ptr = str; *ptr != '\0'; ptr++)
	{
		if (*ptr == '"')
		{
			if (quoted && ptr[1] == '"')
				ptr++;
			else
				quoted = !quoted;
		}
		else if (*ptr == ':' && !quoted)
			return ptr;
	}

	ereport(ERROR,
			(errcode(ERRCODE_INVALID_TEXT_REPRESENTATION),
			 errmsg("invalid input syntax for bm25query envelope")));
	return NULL;
}

/*
 * Split a clause's field name, written as an SQL identifier, off the front of
 * *rest.  Clause escapes apply to it as they do to the query text.
 */
static char *
tpquery_next_field_name(char **rest)
{
	char *start = *rest;
	char *ptr	= start;
	char *name;

	if (*ptr == '"')
	{
		for (ptr++; *ptr != '\0'; ptr++)
		{
			if (*ptr == '"' && ptr[1] == '"')
				ptr++;
			else if (*ptr == '"')
				break;
		}
		if (*ptr == '"')
			ptr++;
	}
	else
		while (*ptr != '\0' && *ptr != ':')
			ptr++;
	if (*ptr != ':' || ptr == start)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_TEXT_REPRESENTATION),
				 errmsg("invalid input syntax for bm25query")));

	name  = pnstrdup(start, ptr - start);
	*rest = ptr + 1;
	tpquery_unescape_clause_text(name);
	if (name[0] != '"')
		return downcase_identifier(name, strlen(name), false, false);

	/* Strip the quotes and undouble the embedded ones. */
	{
		char *src = name + 1;
		char *dst = name;

		for (; src[1] != '\0'; src++)
		{
			*dst++ = *src;
			if (*src == '"')
				src++;
		}
		*dst = '\0';
	}
	if (name[0] == '\0')
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_TEXT_REPRESENTATION),
				 errmsg("invalid input syntax for bm25query")));
	return name;
}

static TpQuery *
tpquery_parse_v3_text(const char *body, Oid index_oid)
{
	const char	 *body_end;
	Size		  body_len = strlen(body);
	char		 *spec;
	char		 *rest;
	TpFieldInput *clauses  = NULL;
	int			  capacity = 4;
	int			  count	   = 0;

	if (body_len < 2 || body[0] != '{' || body[body_len - 1] != '}')
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_TEXT_REPRESENTATION),
				 errmsg("invalid input syntax for bm25query envelope")));
	if (!OidIsValid(index_oid))
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_TEXT_REPRESENTATION),
				 errmsg("a bm25query with field clauses must name its "
						"index")));
	body_end = body + body_len - 1;

	spec	= pnstrdup(body + 1, body_end - body - 1);
	rest	= spec;
	clauses = palloc_array(TpFieldInput, capacity);

	while (rest != NULL)
	{
		char		 *clause_text;
		char		 *clause_rest;
		char		 *field_name;
		char		 *weight_text;
		char		 *query_text;
		float8		  weight;
		TpFieldInput *clause;

		clause_text = tpquery_next_escaped_token(&rest, ';');
		clause_rest = clause_text;
		field_name	= tpquery_next_field_name(&clause_rest);
		weight_text = tpquery_next_token(&clause_rest, ':');
		query_text	= clause_rest;

		if (weight_text == NULL || query_text == NULL)
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_TEXT_REPRESENTATION),
					 errmsg("invalid input syntax for bm25query")));

		weight = DatumGetFloat8(
				DirectFunctionCall1(float8in, CStringGetDatum(weight_text)));
		tpquery_unescape_clause_text(query_text);
		tpquery_validate_weight(&weight);

		if (count == UINT16_MAX)
			ereport(ERROR,
					(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
					 errmsg("bm25_query supports at most %u clauses",
							UINT16_MAX)));
		if (count == capacity)
		{
			capacity *= 2;
			clauses = repalloc_array(clauses, TpFieldInput, capacity);
		}

		clause			   = &clauses[count++];
		clause->field_name = field_name;
		clause->query_text = query_text;
		clause->weight	   = weight;
	}

	tpquery_resolve_field_names(index_oid, clauses, count);
	return create_typed_tpquery(index_oid, true, (uint16)count, clauses);
}

PG_FUNCTION_INFO_V1(tpquery_in);
PG_FUNCTION_INFO_V1(tpquery_row_in);
PG_FUNCTION_INFO_V1(tpquery_out);
PG_FUNCTION_INFO_V1(tpquery_versioned_out);
PG_FUNCTION_INFO_V1(tpquery_recv);
PG_FUNCTION_INFO_V1(tpquery_row_recv);
PG_FUNCTION_INFO_V1(tpquery_send);
PG_FUNCTION_INFO_V1(bm25_field);
PG_FUNCTION_INFO_V1(bm25_query);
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
	float8 score;

	if (PG_NARGS() != 1)
		ereport(ERROR,
				(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
				 errmsg("bm25_get_current_score() is planner-only")));
	if (!tp_get_scan_score(fcinfo, &score))
		PG_RETURN_NULL();
	PG_RETURN_FLOAT8(score);
}

/*
 * tpquery input function
 * Formats:
 *   "query_text" - simple query without index (InvalidOid)
 *   "index_name:query_text" - query with index name (resolved to OID)
 * Versioned output envelopes have a prefix rejected by the legacy resolver.
 * Unmarked input retains the exact legacy delimiter and payload semantics.
 */
static Datum
tpquery_in_internal(FunctionCallInfo fcinfo, bool allow_field_query)
{
	char	*str = PG_GETARG_CSTRING(0);
	char	*colon;
	TpQuery *result;
	bool	 typed = strncmp(str,
						 TPQUERY_TEXT_TYPED,
						 strlen(TPQUERY_TEXT_TYPED)) == 0;

	if (typed && !allow_field_query)
		ereport(ERROR,
				(errcode(ERRCODE_DATATYPE_MISMATCH),
				 errmsg("typed field queries have type bm25rowquery"),
				 errhint("Use bm25rowquery instead of bm25query.")));
	if (allow_field_query && !typed)
		ereport(ERROR,
				(errcode(ERRCODE_DATATYPE_MISMATCH),
				 errmsg("bm25rowquery input must use the typed field-query "
						"format")));

	if (typed ||
		strncmp(str, TPQUERY_TEXT_LEGACY, strlen(TPQUERY_TEXT_LEGACY)) == 0)
	{
		const char *name	  = str + (typed ? strlen(TPQUERY_TEXT_TYPED)
											 : strlen(TPQUERY_TEXT_LEGACY));
		const char *separator = tpquery_text_separator(name);
		Oid			index_oid = InvalidOid;

		if (separator != name)
		{
			char *index_name = pnstrdup(name, separator - name);

			index_oid = tp_resolve_index_name_shared(index_name);
			if (!OidIsValid(index_oid))
				ereport(ERROR,
						(errcode(ERRCODE_UNDEFINED_OBJECT),
						 errmsg("index \"%s\" does not exist", index_name)));
			pfree(index_name);
		}
		result = typed ? tpquery_parse_v3_text(separator + 1, index_oid)
					   : create_tpquery_explicit(
								 separator + 1,
								 index_oid,
								 OidIsValid(index_oid));
		PG_RETURN_POINTER(result);
	}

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

Datum
tpquery_in(PG_FUNCTION_ARGS)
{
	return tpquery_in_internal(fcinfo, false);
}

Datum
tpquery_row_in(PG_FUNCTION_ARGS)
{
	return tpquery_in_internal(fcinfo, true);
}

/* Released catalogs keep their scalar output until ALTER EXTENSION. */
Datum
tpquery_out(PG_FUNCTION_ARGS)
{
	TpQuery *query = (TpQuery *)PG_DETOAST_DATUM(PG_GETARG_DATUM(0));
	char	*text  = get_tpquery_text(query);
	char	*name;

	if (!OidIsValid(query->index_oid))
		PG_RETURN_CSTRING(pstrdup(text));
	name = get_rel_name(query->index_oid);
	if (name != NULL)
	{
		/*
		 * Qualify names outside the search path and names with dots, which
		 * the unversioned input otherwise treats as schema separators.
		 */
		if (!RelationIsVisible(query->index_oid) || strchr(name, '.') != NULL)
		{
			char *namespace_name = get_namespace_name(
					get_rel_namespace(query->index_oid));
			char *qualified_name =
					quote_qualified_identifier(namespace_name, name);

			pfree(name);
			if (namespace_name)
				pfree(namespace_name);
			name = qualified_name;
		}
		PG_RETURN_CSTRING(psprintf("%s:%s", name, text));
	}
	PG_RETURN_CSTRING(psprintf("[oid=%u]:%s", query->index_oid, text));
}

Datum
tpquery_versioned_out(PG_FUNCTION_ARGS)
{
	TpQuery	  *tpquery	  = (TpQuery *)PG_DETOAST_DATUM(PG_GETARG_DATUM(0));
	bool	   typed	  = tpquery_validated_is_v3(tpquery);
	StringInfo str		  = makeStringInfo();
	char	  *index_name = NULL;

	if (OidIsValid(tpquery->index_oid))
	{
		char *relname = get_rel_name(tpquery->index_oid);

		if (relname)
		{
			char *namespace_name = get_namespace_name(
					get_rel_namespace(tpquery->index_oid));

			index_name = quote_qualified_identifier(namespace_name, relname);
			pfree(relname);
			if (namespace_name)
				pfree(namespace_name);
		}
	}

	appendStringInfoString(
			str, typed ? TPQUERY_TEXT_TYPED : TPQUERY_TEXT_LEGACY);
	if (OidIsValid(tpquery->index_oid))
	{
		if (index_name)
			appendStringInfoString(str, index_name);
		else
			appendStringInfo(str, "[oid=%u]", tpquery->index_oid);
	}
	appendStringInfoChar(str, ':');

	if (!typed)
	{
		char *query_text = get_tpquery_text(tpquery);

		appendStringInfoString(str, query_text);
	}
	else
	{
		char	*text_base;
		uint16	 clause_count;
		Relation index =
				OidIsValid(tpquery->index_oid)
						? try_index_open(tpquery->index_oid, AccessShareLock)
						: NULL;

		tpquery_maybe_validate_resolved_fields(tpquery);
		text_base	 = get_tpquery_text(tpquery);
		clause_count = tpquery_clause_count(tpquery);
		appendStringInfoChar(str, '{');

		for (uint16 i = 0; i < clause_count; i++)
		{
			TpQueryClause clause = tpquery_get_validated_clause(tpquery, i);
			char		  weight_text[DOUBLE_SHORTEST_DECIMAL_LEN];

			if (i > 0)
				appendStringInfoChar(str, ';');

			double_to_shortest_decimal_buf(clause.weight, weight_text);
			if (RelationIsValid(index))
			{
				const char *field = quote_identifier(
						tp_index_field_name(index, clause.field_id));

				tpquery_append_escaped_clause_text(
						str, field, (uint32)strlen(field));
			}
			else
				appendStringInfo(
						str, "[field=%u]", (unsigned int)clause.field_id + 1);
			appendStringInfo(str, ":%s:", weight_text);
			tpquery_append_escaped_clause_text(
					str, text_base + clause.text_offset, clause.text_len);
		}

		appendStringInfoChar(str, '}');
		if (RelationIsValid(index))
			index_close(index, AccessShareLock);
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
static Datum
tpquery_recv_internal(FunctionCallInfo fcinfo, bool allow_field_query)
{
	StringInfo buf	  = (StringInfo)PG_GETARG_POINTER(0);
	TpQuery	  *result = NULL;
	uint8	   version;

	version = pq_getmsgbyte(buf);
	if (allow_field_query && version != TPQUERY_VERSION_3)
		ereport(ERROR,
				(errcode(ERRCODE_DATATYPE_MISMATCH),
				 errmsg("bm25rowquery binary input must use the typed "
						"field-query format")));
	if (!allow_field_query && version == TPQUERY_VERSION_3)
		ereport(ERROR,
				(errcode(ERRCODE_DATATYPE_MISMATCH),
				 errmsg("typed field queries have type bm25rowquery"),
				 errhint("Use bm25rowquery instead of bm25query.")));

	switch (version)
	{
	case TPQUERY_VERSION_1:
	case TPQUERY_VERSION_2:
	{
		uint8 flags = 0;
		Oid	  index_oid;
		int32 query_text_len;
		char *query_text;
		bool  explicit_index;

		if (version >= TPQUERY_VERSION_2)
			flags = pq_getmsgbyte(buf);

		index_oid	   = pq_getmsgint(buf, sizeof(Oid));
		query_text_len = pq_getmsgint(buf, sizeof(int32));
		if (query_text_len < 0 || query_text_len > 1000000)
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 errmsg("invalid query text length: %d", query_text_len)));

		query_text = palloc(query_text_len + 1);
		pq_copymsgbytes(buf, query_text, query_text_len);
		query_text[query_text_len] = '\0';
		pq_getmsgend(buf);

		explicit_index = (flags & TPQUERY_FLAG_EXPLICIT_INDEX) != 0;
		result		   = create_tpquery_versioned(
				query_text, index_oid, explicit_index, version);
		pfree(query_text);
		break;
	}
	case TPQUERY_VERSION_3:
	{
		uint8  flags;
		Oid	   index_oid;
		uint16 clause_count;
		uint16 reserved;
		uint32 text_bytes;
		uint64 packed_clause_bytes;
		uint64 expected_remaining;
		Size   internal_clause_offset;
		Size   internal_text_offset;

		flags = pq_getmsgbyte(buf);
		/* Seed-hint and field-input bits are planner-owned, never wire. */
		if (flags & ~TPQUERY_FLAG_EXPLICIT_INDEX)
			tpquery_invalid_v3_binary("typed bm25query flags are invalid");
		index_oid = pq_getmsgint(buf, sizeof(Oid));
		/* Field clauses are bound to the index that named them. */
		if (!OidIsValid(index_oid))
			tpquery_invalid_v3_binary("typed bm25query must name its index");
		clause_count = (uint16)pq_getmsgint(buf, sizeof(uint16));
		reserved	 = (uint16)pq_getmsgint(buf, sizeof(uint16));
		text_bytes	 = (uint32)pq_getmsgint(buf, sizeof(uint32));

		if (pg_mul_u64_overflow(
					(uint64)clause_count,
					(uint64)(sizeof(uint16) + sizeof(float8) +
							 2 * sizeof(uint32)),
					&packed_clause_bytes) ||
			pg_add_u64_overflow(
					packed_clause_bytes,
					(uint64)text_bytes,
					&expected_remaining) ||
			expected_remaining != (uint64)(buf->len - buf->cursor))
			tpquery_invalid_v3_binary(
					"typed bm25query length is inconsistent");

		result = tpquery_v3_alloc(
				flags, index_oid, clause_count, reserved, text_bytes);
		if (result == NULL)
			tpquery_invalid_v3_binary("typed bm25query is too large");

		internal_clause_offset = 2 * sizeof(uint16) + sizeof(uint32);
		internal_text_offset   = internal_clause_offset +
							   ((Size)clause_count * sizeof(TpQueryClause));

		for (uint16 i = 0; i < clause_count; i++)
		{
			TpQueryClause clause;

			/* Zero the ABI padding this struct is copied with. */
			memset(&clause, 0, sizeof(clause));
			clause.field_id	   = (TpFieldId)pq_getmsgint(buf, sizeof(uint16));
			clause.weight	   = pq_getmsgfloat8(buf);
			clause.text_offset = (uint32)pq_getmsgint(buf, sizeof(uint32));
			clause.text_len	   = (uint32)pq_getmsgint(buf, sizeof(uint32));
			if (clause.weight == 0.0)
				clause.weight = 0.0;
			memcpy(result->data + internal_clause_offset,
				   &clause,
				   sizeof(clause));
			internal_clause_offset += sizeof(TpQueryClause);
		}

		pq_copymsgbytes(buf, result->data + internal_text_offset, text_bytes);
		pq_getmsgend(buf);
		tpquery_validate_v3(result);
		tpquery_maybe_validate_resolved_fields(result);
		break;
	}
	default:
		ereport(ERROR,
				(errcode(ERRCODE_DATA_EXCEPTION),
				 errmsg("unsupported bm25query binary format version %u",
						version),
				 errhint("Expected version 1, 2, or 3. This may indicate data "
						 "from "
						 "an incompatible pg_textsearch version.")));
	}

	PG_RETURN_POINTER(result);
}

Datum
tpquery_recv(PG_FUNCTION_ARGS)
{
	return tpquery_recv_internal(fcinfo, false);
}

Datum
tpquery_row_recv(PG_FUNCTION_ARGS)
{
	return tpquery_recv_internal(fcinfo, true);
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

	pq_begintypsend(&buf);
	if (!tpquery_validated_is_v3(tpquery))
	{
		pq_sendint8(&buf, tpquery->version);
		if (tpquery->version == TPQUERY_VERSION_2)
			pq_sendint8(&buf, tpquery->flags & TPQUERY_FLAG_EXPLICIT_INDEX);
		pq_sendint32(&buf, tpquery->index_oid);
		pq_sendint32(&buf, tpquery_legacy_text_len(tpquery));
		pq_sendbytes(
				&buf,
				tpquery_legacy_text_ptr(tpquery),
				tpquery_legacy_text_len(tpquery));
	}
	else
	{
		char  *text_base;
		uint16 clause_count;
		uint32 text_bytes;

		tpquery_maybe_validate_resolved_fields(tpquery);
		text_base	 = get_tpquery_text(tpquery);
		clause_count = tpquery_clause_count(tpquery);
		text_bytes	 = tpquery_v3_text_bytes_raw(tpquery);

		pq_sendint8(&buf, TPQUERY_VERSION_3);
		pq_sendint8(&buf, tpquery->flags & TPQUERY_FLAG_EXPLICIT_INDEX);
		pq_sendint32(&buf, tpquery->index_oid);
		pq_sendint16(&buf, clause_count);
		pq_sendint16(&buf, 0);
		pq_sendint32(&buf, text_bytes);
		for (uint16 i = 0; i < clause_count; i++)
		{
			TpQueryClause clause = tpquery_get_validated_clause(tpquery, i);

			pq_sendint16(&buf, clause.field_id);
			pq_sendfloat8(&buf, clause.weight);
			pq_sendint32(&buf, clause.text_offset);
			pq_sendint32(&buf, clause.text_len);
		}
		pq_sendbytes(&buf, text_base, text_bytes);
	}

	PG_RETURN_BYTEA_P(pq_endtypsend(&buf));
}

/*
 * The weight is any value that casts explicitly to double precision, as
 * weight::double precision would, NULL included: a non-STRICT cast can map
 * NULL to a weight.  bm25_field() casts it here rather than in a SQL
 * wrapper, whose body would name the extension schema and break when that
 * schema is renamed.  bm25_field() is IMMUTABLE and PARALLEL SAFE, which the
 * planner trusts to fold it and run it in workers, so a cast it runs out of
 * the planner's sight must be both; any other cast must be written
 * explicitly.  Returns false when the cast yields NULL.
 */
static bool
bm25_field_weight(FunctionCallInfo fcinfo, float8 *weight)
{
	FuncExpr *call = (FuncExpr *)fcinfo->flinfo->fn_expr;
	Oid		  type = get_fn_expr_argtype(fcinfo->flinfo, 2);
	Node	 *arg;
	bool	  isnull = PG_ARGISNULL(2);
	Node	 *expr;
	Query	 *query;
	Const	 *result;

	if (!OidIsValid(type) || !IsA(call, FuncExpr))
		elog(ERROR, "could not determine the bm25_field weight type");
	if (getBaseType(type) == FLOAT8OID)
	{
		if (!isnull)
			*weight = PG_GETARG_FLOAT8(2);
		return !isnull;
	}

	/* Preserve the input domain for polymorphic casts. PG_GET_COLLATION()
	 * can reflect the query text, not the weight. */
	arg	 = lthird(call->args);
	expr = coerce_to_target_type(
			NULL,
			(Node *)makeConst(
					type,
					exprTypmod(arg),
					exprCollation(arg),
					get_typlen(type),
					isnull ? (Datum)0 : PG_GETARG_DATUM(2),
					isnull,
					get_typbyval(type)),
			type,
			FLOAT8OID,
			-1,
			COERCION_EXPLICIT,
			COERCE_EXPLICIT_CAST,
			-1);
	if (expr == NULL)
		ereport(ERROR,
				(errcode(ERRCODE_CANNOT_COERCE),
				 errmsg("cannot cast type %s to %s",
						format_type_be(type),
						format_type_be(FLOAT8OID))));
	assign_expr_collations(NULL, expr);
	query			   = makeNode(Query);
	query->commandType = CMD_SELECT;
	query->targetList  = list_make1(
			 makeTargetEntry((Expr *)expr, 1, NULL, false));
	if (contain_mutable_functions(expr) ||
		max_parallel_hazard(query) != PROPARALLEL_SAFE)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("cast from type %s to %s is not immutable and "
						"parallel safe",
						format_type_be(type),
						format_type_be(FLOAT8OID)),
				 errdetail(
						 "bm25_field is immutable and parallel safe, so "
						 "the casts it applies must be too."),
				 errhint("Cast the weight explicitly, as weight::double "
						 "precision.")));
	/* The query planner exposes collatable function casts before folding.
	 * A stored expression bypasses that hook; even a plain Var here can
	 * be the surviving arm of a CASE with a different collation. */
	if (IsA(expr, FuncExpr) && OidIsValid(get_typcollation(type)))
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("cannot determine the original collation of a "
						"bm25_field weight"),
				 errhint("Cast the weight explicitly to double precision.")));
	/* The executor checks EXECUTE on a cast function, as SQL would. */
	result = (Const *)evaluate_expr((Expr *)expr, FLOAT8OID, -1, InvalidOid);
	if (!result->constisnull)
		*weight = DatumGetFloat8(result->constvalue);
	return !result->constisnull;
}

Datum
bm25_field(PG_FUNCTION_ARGS)
{
	text	 *field_name_arg;
	text	 *query_text_arg;
	float8	  weight = 0;
	bool	  has_weight;
	TupleDesc tupdesc;
	HeapTuple tuple;
	Datum	  values[3];
	bool	  nulls[3] = {false};

	/* The cast precedes the argument checks, as it would in SQL. */
	has_weight = bm25_field_weight(fcinfo, &weight);
	if (PG_ARGISNULL(0))
		ereport(ERROR,
				(errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
				 errmsg("bm25 field name must not be null")));
	if (PG_ARGISNULL(1))
		ereport(ERROR,
				(errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
				 errmsg("bm25 field query text must not be null")));
	if (!has_weight)
		ereport(ERROR,
				(errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
				 errmsg("bm25 clause weight must not be null")));

	field_name_arg = PG_GETARG_TEXT_PP(0);
	query_text_arg = PG_GETARG_TEXT_PP(1);
	tpquery_validate_weight(&weight);

	if (get_call_result_type(fcinfo, NULL, &tupdesc) != TYPEFUNC_COMPOSITE)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("bm25_field must be called in a context expecting "
						"bm25field")));

	tupdesc	  = BlessTupleDesc(tupdesc);
	values[0] = PointerGetDatum(field_name_arg);
	values[1] = PointerGetDatum(query_text_arg);
	values[2] = Float8GetDatum(weight);
	tuple	  = heap_form_tuple(tupdesc, values, nulls);

	PG_RETURN_DATUM(HeapTupleGetDatum(tuple));
}

Datum
bm25_query(PG_FUNCTION_ARGS)
{
	char		 *index_name;
	Oid			  index_oid;
	ArrayType	 *clauses_array;
	Oid			  elem_type;
	int16		  typlen;
	bool		  typbyval;
	char		  typalign;
	Datum		 *elements;
	bool		 *nulls;
	int			  nelems;
	TpFieldInput *clauses;

	if (PG_ARGISNULL(0))
		ereport(ERROR,
				(errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
				 errmsg("bm25_query index name must not be null")));
	if (PG_ARGISNULL(1))
		ereport(ERROR,
				(errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
				 errmsg("bm25_query clauses must not be null")));

	index_name = text_to_cstring(PG_GETARG_TEXT_PP(0));
	index_oid  = tp_resolve_index_name_shared(index_name);
	if (!OidIsValid(index_oid))
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("index \"%s\" does not exist", index_name)));

	clauses_array = PG_GETARG_ARRAYTYPE_P(1);
	if (ARR_NDIM(clauses_array) > 1)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("bm25_query requires a one-dimensional bm25field "
						"array")));

	elem_type = ARR_ELEMTYPE(clauses_array);
	get_typlenbyvalalign(elem_type, &typlen, &typbyval, &typalign);
	deconstruct_array(
			clauses_array,
			elem_type,
			typlen,
			typbyval,
			typalign,
			&elements,
			&nulls,
			&nelems);

	if (nelems == 0)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("bm25_query requires at least one bm25_field "
						"clause")));
	if (nelems > UINT16_MAX)
		ereport(ERROR,
				(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
				 errmsg("bm25_query supports at most %u clauses",
						UINT16_MAX)));

	clauses = palloc_array(TpFieldInput, nelems);
	for (int i = 0; i < nelems; i++)
	{
		HeapTupleHeader record;
		bool			isnull;
		Datum			value;

		if (nulls[i])
			ereport(ERROR,
					(errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
					 errmsg("bm25_query clauses must not contain null "
							"entries")));

		record = DatumGetHeapTupleHeader(elements[i]);

		value = GetAttributeByNum(record, 1, &isnull);
		if (isnull)
			ereport(ERROR,
					(errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
					 errmsg("bm25 field name must not be null")));
		clauses[i].field_name = TextDatumGetCString(value);

		value = GetAttributeByNum(record, 2, &isnull);
		if (isnull)
			ereport(ERROR,
					(errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
					 errmsg("bm25 field query text must not be null")));
		clauses[i].query_text = text_to_cstring(DatumGetTextPP(value));

		value = GetAttributeByNum(record, 3, &isnull);
		if (isnull)
			ereport(ERROR,
					(errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
					 errmsg("bm25 clause weight must not be null")));
		clauses[i].weight = DatumGetFloat8(value);

		tpquery_validate_weight(&clauses[i].weight);
	}

	tpquery_resolve_field_names(index_oid, clauses, nelems);

	PG_RETURN_POINTER(
			create_typed_tpquery(index_oid, true, (uint16)nelems, clauses));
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

	if (!OidIsValid(table_oid) ||
		get_rel_relkind(table_oid) == RELKIND_PARTITIONED_TABLE)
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
	{
		tp_report_incomplete_index_error(parent_index_oid, table_oid);
		ereport(ERROR,
				(errcode(ERRCODE_WRONG_OBJECT_TYPE),
				 errmsg("table is not a leaf partition of the BM25 index"),
				 errdetail(
						 "Index \"%s\" cannot score rows from table \"%s\".",
						 get_rel_name(parent_index_oid),
						 get_rel_name(table_oid))));
	}

	return index_oid;
}

/*
 * Ordinary inheritance has no parent/child index link. Resolve the matching
 * index on this row's table, never an index on a sibling.
 */
static Oid
find_inherited_row_index(Relation parent, Oid table_oid)
{
	Oid			parent_index_oid = RelationGetRelid(parent);
	Oid			parent_heap		 = parent->rd_index->indrelid;
	List	   *descendants = find_all_inheritors(parent_heap, NoLock, NULL);
	bool		inherited	= list_member_oid(descendants, table_oid);
	Relation	child;
	List	   *indexes;
	ListCell   *lc;
	Oid			result		 = InvalidOid;
	Oid			incompatible = InvalidOid;
	const char *anchor =
			get_attname(parent_heap, parent->rd_index->indkey.values[0], true);

	list_free(descendants);
	/* An unrelated value is handled by the scorer's normal anchor check. */
	if (!inherited)
		return parent_index_oid;

	/* A later parent row must see the generation named by the first row,
	 * even when that row scores against a child's own statistics. */
	tp_scoring_snapshot_get(parent, NULL, 0, NULL);
	child	= table_open(table_oid, AccessShareLock);
	indexes = RelationGetIndexList(child);
	foreach (lc, indexes)
	{
		Oid			candidate = lfirst_oid(lc);
		const char *child_anchor;

		if (!tp_is_bm25_index(candidate))
			continue;
		if (tp_indexes_match_by_attribute(candidate, parent_index_oid))
		{
			result = candidate;
			break;
		}
		child_anchor = get_attname(
				table_oid, tp_index_key_attno(candidate, 1, NULL), true);
		if (!OidIsValid(incompatible) && anchor && child_anchor &&
			strcmp(child_anchor, anchor) == 0)
			incompatible = candidate;
	}
	list_free(indexes);
	table_close(child, AccessShareLock);

	if (!OidIsValid(result) && OidIsValid(incompatible))
		ereport(ERROR,
				(errcode(ERRCODE_WRONG_OBJECT_TYPE),
				 errmsg("BM25 index \"%s\" on inheritance child \"%s\" does "
						"not match the keys or scoring options of index "
						"\"%s\"",
						get_rel_name(incompatible),
						get_rel_name(IndexGetRelation(incompatible, false)),
						get_rel_name(parent_index_oid)),
				 errhint("Create or REINDEX the child index with the same key "
						 "columns, WHERE predicate, text search "
						 "configurations, k1 and b as the parent index.")));

	if (!OidIsValid(result))
		ereport(ERROR,
				(errcode(ERRCODE_WRONG_OBJECT_TYPE),
				 errmsg("no matching BM25 index on inheritance child "
						"\"%s\" for index \"%s\"",
						get_rel_name(table_oid),
						get_rel_name(parent_index_oid))));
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
		Relation		parent,
		Oid				table_oid)
{
	Oid			 parent_index_oid = RelationGetRelid(parent);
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
	if (parent->rd_rel->relkind == RELKIND_PARTITIONED_INDEX)
		index_oid = find_partition_index(parent_index_oid, table_oid);
	else
		index_oid = find_inherited_row_index(parent, table_oid);
	leaf			= hash_search(state->leaves, &key, HASH_ENTER, NULL);
	leaf->index_oid = index_oid;
	leaf->cache		= NULL;
	return leaf;
}

/*
 * The optional relation/attribute pairs a set operation passes as an
 * oidvector, or NULL when the call carries none.
 */
static oidvector *
score_extra_pairs(FunctionCallInfo fcinfo)
{
	oidvector *extra;

	if (PG_NARGS() != 5 || PG_ARGISNULL(4) ||
		get_fn_expr_argtype(fcinfo->flinfo, 4) != OIDVECTOROID)
		return NULL;
	extra = (oidvector *)PG_GETARG_POINTER(4);
	if (extra->dim1 % 2 != 0)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("invalid BM25 scoring source list")));
	return extra;
}

/* A computed set arm supplies scalar text. Only relax the named-leaf
 * check if no bare input could have supplied this physical partition. */
static bool
score_row_bound(FunctionCallInfo fcinfo, int64 desc, Oid table_oid)
{
	Oid relid = tp_anchor_desc_relid(desc);

	if (!(desc & TP_ANCHOR_MIXED) || !OidIsValid(table_oid))
		return PG_NARGS() == 3 || OidIsValid(relid);
	if (relid == table_oid)
		return true;
	{
		oidvector *extra = score_extra_pairs(fcinfo);

		for (int i = 0; extra != NULL && i < extra->dim1; i += 2)
			if (extra->values[i] == table_oid)
				return true;
	}
	return false;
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
		FunctionCallInfo   fcinfo,
		TpQuery			  *query,
		Oid				   table_oid,
		bool			   null_extended,
		int64			   anchor_desc,
		TpFieldId		   field,
		Oid				  *index_oid_out,
		QueryScoreCache ***cache_slot_out)
{
	FmgrInfo	   *flinfo = fcinfo->flinfo;
	ScoreCallState *state;
	Oid				index_oid = get_tpquery_index_oid(query);
	Relation		index_rel;
	Bitmapset	   *fields;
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
	 * Enforce the invoking role's SELECT privilege on the indexed relation,
	 * or on the scored field's columns, before reading any index-derived
	 * data. Standalone scoring opens the index directly, bypassing the
	 * executor's range-table permission checks.
	 */
	fields = bms_make_singleton(field);
	tp_check_index_read_privilege(index_rel, fields);
	bms_free(fields);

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
	if (relkind == RELKIND_INDEX && OidIsValid(table_oid) &&
		table_oid != index_rel->rd_index->indrelid &&
		tpquery_is_explicit_index(query) &&
		get_rel_relispartition(index_rel->rd_index->indrelid) &&
		score_row_bound(fcinfo, anchor_desc, table_oid))
		tp_report_wrong_leaf_error(index_oid, table_oid);
	if (!null_extended && (relkind == RELKIND_PARTITIONED_INDEX ||
						   (OidIsValid(table_oid) &&
							table_oid != index_rel->rd_index->indrelid &&
							has_subclass(index_rel->rd_index->indrelid))))
	{
		Relation   parent_rel = index_rel;
		LeafScore *leaf		  = lookup_leaf_score(
				  state, flinfo->fn_mcxt, index_rel, table_oid);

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
 * The arrays returned by tp_tokenize_text retain tsvector lexical order.
 */
static float4
find_term_frequency_in_arrays(
		char	  **doc_terms,
		int32	   *doc_frequencies,
		int			doc_term_count,
		const char *query_lexeme)
{
	int lo = 0;
	int hi = doc_term_count;

	while (lo < hi)
	{
		int mid = lo + (hi - lo) / 2;
		int cmp = strcmp(doc_terms[mid], query_lexeme);

		if (cmp < 0)
			lo = mid + 1;
		else
			hi = mid;
	}

	if (lo < doc_term_count && strcmp(doc_terms[lo], query_lexeme) == 0)
		return (float4)doc_frequencies[lo];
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
		TpFieldId		   field_id,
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

	metap	   = &snapshot->graph->metapage;
	*metap_out = metap;
	if (field_id >= metap->field_count)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("bm25query field position out of range for index")));
	*text_config_oid =
			tp_resolve_index_text_config(index_rel, metap, field_id, false);
	*total_docs	 = snapshot->total_docs;
	*avg_doc_len = snapshot->field_avg_doc_lens[field_id];

	cache = *slot;
	if (!cache_is_valid(cache, index_oid, snapshot->serial) ||
		cache->field_id != field_id)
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
		cache->field_id		   = field_id;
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
	text		 *text_arg = NULL;
	TpQuery		 *query;
	char		 *query_text;
	Oid			  index_oid;
	ResourceOwner owner = CurrentResourceOwner;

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
	char				  **query_terms		   = NULL;
	int32				   *query_frequencies  = NULL;
	float4				   *query_tfs		   = NULL;
	float4				   *query_idfs		   = NULL;
	uint32				   *memtable_doc_freqs = NULL;
	bool				   *needs_doc_freq	   = NULL;
	TpLocalIndexState	   *index_state;
	TpDataSource *volatile memtable_src = NULL;
	float4			  avg_doc_len;
	int32			  total_docs;
	float8			  result = 0.0;
	int				  q_i;
	float4			  doc_length;
	int				  query_term_count;
	TpQueryClause	  clause = {0};
	QueryScoreCache	 *cache;
	QueryScoreCache **cache_slot;
	TpFieldId		  score_field_id = 0;
	float8			  score_weight	 = 1.0;
	bool			  typed;
	bool			  binding	  = false;
	int64			  anchor_desc = 0;
	Oid table_oid = PG_NARGS() >= 3 && !PG_ARGISNULL(2) ? PG_GETARG_OID(2)
														: InvalidOid;
	/* A missing joined row can still supply text through COALESCE. */
	bool null_extended = PG_NARGS() >= 4 && PG_ARGISNULL(2) && PG_ARGISNULL(0);

	/* The anchor overload is not STRICT, so a bound field can be scored. */
	if (PG_NARGS() >= 4 && (PG_ARGISNULL(1) || PG_ARGISNULL(3)))
		PG_RETURN_NULL();
	query	   = (TpQuery *)PG_DETOAST_DATUM(PG_GETARG_DATUM(1));
	typed	   = tpquery_validated_is_v3(query);
	query_text = typed ? tpquery_v3_text_ptr(query)
					   : tpquery_legacy_text_ptr(query);

	if (typed)
	{
		uint16 clause_count = tpquery_v3_clause_count_raw(query);

		if (clause_count != 1)
			ereport(ERROR,
					(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
					 errmsg("standalone scoring with a bm25rowquery "
							"requires exactly one field clause"),
					 errdetail(
							 "The supplied bm25rowquery has %u clauses.",
							 clause_count),
					 errhint("Use a single bm25_field() clause.  A "
							 "multi-clause query can only order a BM25 "
							 "index scan, repeated unchanged in the select "
							 "list if at all, and not under FOR UPDATE, FOR "
							 "SHARE, UPDATE, DELETE or MERGE.")));
		clause		   = tpquery_get_validated_clause(query, 0);
		score_field_id = clause.field_id;
		score_weight   = clause.weight;
	}

	if (PG_NARGS() >= 4)
		anchor_desc = PG_GETARG_INT64(3);
	if (typed && (anchor_desc & TP_ANCHOR_LEGACY_ONLY))
		tp_report_cannot_bind_error();
	/* A ranked later field is read from the row's own column of it. */
	binding = tp_anchor_desc_ranked(anchor_desc) && score_field_id != 0 &&
			  !(anchor_desc & TP_ANCHOR_FIELD_BOUND);
	/*
	 * A typed anchor, or a ranked one on a real column, is validated even
	 * when this row's operand is NULL; any other untyped score stays NULL.
	 */
	if (PG_ARGISNULL(0) &&
		!(PG_NARGS() >= 4 &&
		  (typed || (tp_anchor_desc_ranked(anchor_desc) &&
					 OidIsValid(tp_anchor_desc_relid(anchor_desc))))))
		PG_RETURN_NULL();

	/* The planner passes the row's tableoid as an opaque internal Datum. */
	index_rel = validate_and_open_index(
			fcinfo,
			query,
			table_oid,
			null_extended,
			anchor_desc,
			score_field_id,
			&index_oid,
			&cache_slot);

	/*
	 * A planner-supplied anchor (relid << 32 | attno << 16 | ordering) lets
	 * a heap fallback validate a run-time query value like an index scan.
	 * One optional record carries the other indexed columns by name,
	 * without one function argument per candidate column. A set
	 * operation can instead supply additional relation/attribute pairs.
	 */
	if (PG_NARGS() >= 4)
	{
		ScoreCallState *state = fcinfo->flinfo->fn_extra;
		int64			desc  = anchor_desc;
		Oid				named = get_tpquery_index_oid(query);
		int32			field = typed ? score_field_id + 1 : 0;
		Oid				relid = tp_anchor_desc_relid(desc);
		oidvector	   *extra = score_extra_pairs(fcinfo);

		if (state->anchor_index != named || state->anchor_desc != desc ||
			state->anchor_field != field)
		{
			int slot = 0;

			tp_validate_anchor(
					named,
					relid,
					tp_anchor_desc_attno(desc),
					typed,
					tp_anchor_desc_ranked(desc));
			if (extra != NULL)
			{
				if (binding)
					tp_report_cannot_bind_error();
				for (int i = 0; i < extra->dim1; i += 2)
				{
					if (extra->values[i + 1] == InvalidAttrNumber)
						continue; /* physical source, not a logical column */
					tp_validate_anchor(
							named,
							extra->values[i],
							extra->values[i + 1],
							typed,
							tp_anchor_desc_ranked(desc));
				}
			}
			if (binding)
			{
				Oid		   index_table;
				AttrNumber attno = tp_index_key_attno(
						named, score_field_id + 1, &index_table);
				HeapTupleHeader row;
				TupleDesc		fields;

				if (attno <= 0 || PG_NARGS() != 5 || PG_ARGISNULL(4))
					tp_report_cannot_bind_error();
				row	   = PG_GETARG_HEAPTUPLEHEADER(4);
				fields = lookup_rowtype_tupdesc(
						HeapTupleHeaderGetTypeId(row),
						HeapTupleHeaderGetTypMod(row));
				slot = SPI_fnumber(
						fields, get_attname(index_table, attno, false));
				if (slot > 0)
					state->anchor_array =
							TupleDescAttr(fields, slot - 1)->atttypid ==
							TEXTARRAYOID;
				ReleaseTupleDesc(fields);
				if (slot <= 0)
					tp_report_cannot_bind_error();
			}
			state->anchor_attr	= slot;
			state->anchor_index = named;
			state->anchor_desc	= desc;
			state->anchor_field = field;
		}
		/* A null-extended row has no physical leaf. Check the logical
		 * anchor and permissions above, but never read parent statistics. */
		if (null_extended && typed && tp_anchor_desc_ranked(desc))
		{
			index_close(index_rel, AccessShareLock);
			PG_RETURN_FLOAT8(0);
		}
		if (state->anchor_attr > 0)
		{
			bool  isnull;
			Datum field;

			/* The binding was resolved on an earlier row; recheck this one. */
			if (PG_NARGS() != 5 || PG_ARGISNULL(4))
				tp_report_cannot_bind_error();
			field = GetAttributeByNum(
					PG_GETARG_HEAPTUPLEHEADER(4), state->anchor_attr, &isnull);

			if (isnull)
				text_arg = cstring_to_text("");
			else if (state->anchor_array)
				text_arg = tp_flatten_text_array(field);
			else
				text_arg = DatumGetTextPP(field);
		}
	}
	if (text_arg == NULL)
	{
		/* A ranked typed clause scores a NULL row as the empty field. */
		if (!PG_ARGISNULL(0))
			text_arg = PG_GETARG_TEXT_PP(0);
		else if (typed && tp_anchor_desc_ranked(anchor_desc))
			text_arg = cstring_to_text("");
		else
		{
			index_close(index_rel, AccessShareLock);
			PG_RETURN_NULL();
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
		 * Legacy scalar expressions can lack a row source. An empty
		 * inheritance parent with just one descendant has one possible
		 * physical index, even in that case.
		 */
		if (scoring->total_docs == 0 &&
			index_oid == get_tpquery_index_oid(query) &&
			table_oid != index_rel->rd_index->indrelid &&
			has_subclass(index_rel->rd_index->indrelid))
		{
			List *tables = find_all_inheritors(
					index_rel->rd_index->indrelid, NoLock, NULL);

			if (list_length(tables) == 2)
			{
				LeafScore *leaf = lookup_leaf_score(
						fcinfo->flinfo->fn_extra,
						fcinfo->flinfo->fn_mcxt,
						index_rel,
						lsecond_oid(tables));
				Relation child = index_open(leaf->index_oid, AccessShareLock);

				index_close(index_rel, AccessShareLock);
				index_rel	= child;
				index_oid	= leaf->index_oid;
				cache_slot	= &leaf->cache;
				index_state = tp_get_local_index_state(index_oid);
				scoring = tp_scoring_snapshot_get(index_rel, NULL, 0, NULL);
				segment_snapshot = scoring->graph;
			}
			else if (list_length(tables) > 2)
				ereport(ERROR,
						(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
						 errmsg("cannot determine which inheritance child "
								"to use for standalone BM25 scoring"),
						 errhint("Name the physical table's BM25 index.")));
			list_free(tables);
		}
		cache = tp_standalone_prepare_cache(
				cache_slot,
				fcinfo->flinfo->fn_mcxt,
				index_oid,
				score_field_id,
				index_rel,
				scoring,
				&metap,
				&text_config_oid,
				&total_docs,
				&avg_doc_len);

		/* A typed clause is analyzed exactly as the ordered scan does. */
		if (typed)
			(void)tpquery_analyze_clause(
					query_text,
					clause,
					text_config_oid,
					&query_terms,
					&query_frequencies,
					&query_term_count);
		else
			(void)tp_extract_terms_from_tsvector(
					DatumGetTSVector(DirectFunctionCall2Coll(
							to_tsvector_byid,
							InvalidOid,
							ObjectIdGetDatum(text_config_oid),
							PointerGetDatum(cstring_to_text(query_text)))),
					&query_terms,
					&query_frequencies,
					&query_term_count);

		/* Cache-hit rows need no memtable source or dictionary lookups. */
		raw_doc_length = tp_tokenize_text(
				text_arg,
				text_config_oid,
				&doc_terms,
				&doc_frequencies,
				&doc_term_count);

		query_tfs		   = palloc0(sizeof(*query_tfs) * query_term_count);
		query_idfs		   = palloc(sizeof(*query_idfs) * query_term_count);
		memtable_doc_freqs = palloc0(
				sizeof(*memtable_doc_freqs) * query_term_count);
		needs_doc_freq = palloc0(sizeof(*needs_doc_freq) * query_term_count);
		for (q_i = 0; q_i < query_term_count; q_i++)
		{
			uint32 cached_doc_freq;

			query_tfs[q_i] = find_term_frequency_in_arrays(
					doc_terms,
					doc_frequencies,
					doc_term_count,
					query_terms[q_i]);
			query_idfs[q_i] = lookup_cached_idf(
					cache, query_terms[q_i], &cached_doc_freq);
			needs_doc_freq[q_i] = query_tfs[q_i] != 0.0f &&
								  query_idfs[q_i] < 0.0f;
			if ((q_i & 0x3ff) == 0)
				CHECK_FOR_INTERRUPTS();
		}

		if (query_cache_misses_document_term(
					cache,
					query_terms,
					query_term_count,
					doc_terms,
					doc_frequencies,
					doc_term_count))
		{
			CHECK_FOR_INTERRUPTS();
			memtable_src = tp_memtable_source_create_for_snapshot(
					index_state,
					index_rel,
					&segment_snapshot->memtable,
					scoring->recovery,
					NULL,
					0);
			for (q_i = 0; q_i < query_term_count; q_i++)
			{
				TpPostingData *postings;

				if (!needs_doc_freq[q_i] || memtable_src == NULL)
					continue;
				TP_INJECTION_POINT(TP_INJECTION_STANDALONE_SCORE_SOURCE);
				postings = tp_source_get_postings(
						memtable_src, score_field_id, query_terms[q_i]);
				if (postings != NULL)
				{
					memtable_doc_freqs[q_i] = (uint32)postings->count;
					tp_source_free_postings(memtable_src, postings);
				}
			}
			if (memtable_src != NULL)
			{
				tp_source_close(memtable_src);
				memtable_src = NULL;
			}
			CHECK_FOR_INTERRUPTS();
		}

		Assert(segment_snapshot->roots_captured);
		for (q_i = 0; q_i < query_term_count; q_i++)
		{
			uint32 segment_doc_freq;
			uint32 unified_doc_freq;

			if (!needs_doc_freq[q_i])
				continue;
			segment_doc_freq = tp_segment_roots_get_doc_freq(
					index_rel,
					segment_snapshot->roots,
					segment_snapshot->root_count,
					score_field_id,
					query_terms[q_i]);
			unified_doc_freq = memtable_doc_freqs[q_i] + segment_doc_freq;
			if (unified_doc_freq != 0)
			{
				query_idfs[q_i] =
						tp_calculate_idf(unified_doc_freq, total_docs);
				cache_term_idf(
						cache,
						query_terms[q_i],
						unified_doc_freq,
						query_idfs[q_i]);
			}
			if ((q_i & 0x3f) == 0)
				CHECK_FOR_INTERRUPTS();
		}

		/*
		 * Calculate document length with fieldnorm quantization.
		 * We use the same encode/decode as segments to ensure the operator
		 * produces identical scores to index scans. This quantization is
		 * a deliberate approximation following Lucene's SmallFloat scheme.
		 */
		doc_length = (float4)tp_quantize_doc_length(raw_doc_length);

		/* Calculate BM25 score for each query term */
		for (q_i = 0; q_i < query_term_count; q_i++)
		{
			int	   query_freq = query_frequencies[q_i];
			float4 idf;
			float4 tf; /* term frequency in document */
			float4 term_score;

			tf = query_tfs[q_i];

			if (tf == 0.0f)
				continue; /* Query term not in document */

			/*
			 * Get IDF from cache if available. The cache avoids repeated
			 * segment opens which was causing catastrophic performance
			 * (opening all segments for each term for each row).
			 */
			idf = query_idfs[q_i];
			if (idf < 0.0f)
				continue;

			/*
			 * A typed clause rounds each term in float4 like the index
			 * scan's term_weighted_score(); legacy keeps its double path.
			 */
			if (!typed)
				term_score = calculate_term_score(
						tf,
						idf,
						doc_length,
						avg_doc_len,
						metap->k1,
						metap->b,
						query_freq);
			else if (avg_doc_len > 0.0f)
				term_score = tp_bm25_term_score(
									 idf,
									 (int32)tf,
									 (int32)doc_length,
									 metap->k1,
									 metap->b,
									 avg_doc_len) *
							 query_freq;
			else
				term_score = 0.0f;

			/*
			 * Weight each term before summing, as the index scan does.
			 * The legacy weight is 1.0, which leaves its sum unchanged.
			 */
			result += (float8)term_score * score_weight;
			if ((q_i & 0x3ff) == 0)
				CHECK_FOR_INTERRUPTS();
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
		/*
		 * dsa.c leaves CurrentResourceOwner NULL when it fails to create
		 * or map a segment of our pinned area.
		 */
		CurrentResourceOwner = owner;
		if (memtable_src != NULL)
			tp_source_close(memtable_src);
		if (index_rel)
			index_close(index_rel, AccessShareLock);
		PG_RE_THROW();
	}
	PG_END_TRY();

	/* Return negative score for PostgreSQL ASC ordering compatibility */
	PG_RETURN_FLOAT8(result == 0 ? 0.0 : -fabs(result));
}

/*
 * tpquery equality function
 */
Datum
tpquery_eq(PG_FUNCTION_ARGS)
{
	TpQuery *a	   = (TpQuery *)PG_DETOAST_DATUM(PG_GETARG_DATUM(0));
	TpQuery *b	   = (TpQuery *)PG_DETOAST_DATUM(PG_GETARG_DATUM(1));
	bool	 typed = tpquery_validated_is_v3(a);

	/* Validate both values before reading either header's fields. */
	if (tpquery_validated_is_v3(b) != typed || a->index_oid != b->index_oid)
		PG_RETURN_BOOL(false);

	if (!typed)
	{
		char *query_text_a = get_tpquery_text(a);
		char *query_text_b = get_tpquery_text(b);

		if (strcmp(query_text_a, query_text_b) != 0)
			PG_RETURN_BOOL(false);
	}
	else
	{
		char  *text_a		= get_tpquery_text(a);
		char  *text_b		= get_tpquery_text(b);
		uint16 clause_count = tpquery_clause_count(a);

		if (clause_count != tpquery_clause_count(b))
			PG_RETURN_BOOL(false);

		for (uint16 i = 0; i < clause_count; i++)
		{
			TpQueryClause clause_a = tpquery_get_validated_clause(a, i);
			TpQueryClause clause_b = tpquery_get_validated_clause(b, i);

			if (clause_a.field_id != clause_b.field_id ||
				clause_a.weight != clause_b.weight ||
				clause_a.text_len != clause_b.text_len ||
				memcmp(text_a + clause_a.text_offset,
					   text_b + clause_b.text_offset,
					   clause_a.text_len) != 0)
				PG_RETURN_BOOL(false);
		}
	}

	PG_RETURN_BOOL(true);
}

/*
 * Create a legacy (V1 or V2) tpquery with resolved index OID and flags.
 */
static TpQuery *
create_tpquery_versioned(
		const char *query_text,
		Oid			index_oid,
		bool		explicit_index,
		uint8		version)
{
	TpQuery *result;
	int32	 query_text_len = strlen(query_text);
	Size	 total_size;

	total_size = offsetof(TpQuery, data) + sizeof(int32) + query_text_len + 1;

	result = (TpQuery *)palloc0(total_size);
	SET_VARSIZE(result, total_size);
	result->version	  = version;
	result->flags	  = (version >= TPQUERY_VERSION_2 && explicit_index)
							  ? TPQUERY_FLAG_EXPLICIT_INDEX
							  : 0;
	result->index_oid = index_oid;
	memcpy(result->data, &query_text_len, sizeof(query_text_len));

	/* Copy query text */
	memcpy(result->data + sizeof(int32), query_text, query_text_len);
	result->data[sizeof(int32) + query_text_len] = '\0';

	return result;
}

TpQuery *
create_tpquery_explicit(
		const char *query_text, Oid index_oid, bool explicit_index)
{
	return create_tpquery_versioned(
			query_text, index_oid, explicit_index, TPQUERY_VERSION_2);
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
	return tpquery_validated_is_v3(tpquery) ? tpquery_v3_text_ptr(tpquery)
											: tpquery_legacy_text_ptr(tpquery);
}

uint16
tpquery_clause_count(TpQuery *tpquery)
{
	return tpquery_validated_is_v3(tpquery)
				 ? tpquery_v3_clause_count_raw(tpquery)
				 : 1;
}

/*
 * Analyze one typed clause into (term, query frequency) arrays.  Ordered
 * scans and standalone scoring both use this, so a clause too long for a
 * single tsvector is chunked and counted identically on every plan.
 */
int
tpquery_analyze_clause(
		const char	 *query_text,
		TpQueryClause clause,
		Oid			  text_config_oid,
		char	   ***terms_out,
		int32		**frequencies_out,
		int			 *term_count_out)
{
	text *clause_text = cstring_to_text_with_len(
			query_text + clause.text_offset, clause.text_len);
	int length = tp_tokenize_text(
			clause_text,
			text_config_oid,
			terms_out,
			frequencies_out,
			term_count_out);

	pfree(clause_text);
	return length;
}

TpQueryClause
tpquery_get_clause(TpQuery *tpquery, uint16 clause_index)
{
	/* Validate the whole value once before a caller traverses its clauses. */
	(void)tpquery_clause_count(tpquery);
	return tpquery_get_validated_clause(tpquery, clause_index);
}

TpQueryClause
tpquery_get_validated_clause(TpQuery *tpquery, uint16 clause_index)
{
	TpQueryClause clause;

	/*
	 * Callers may copy the returned struct verbatim, so its ABI padding
	 * must be defined even on the synthesised legacy path below.
	 */
	memset(&clause, 0, sizeof(clause));

	switch (tpquery->version)
	{
	case TPQUERY_VERSION_1:
	case TPQUERY_VERSION_2:
		if (clause_index != 0)
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 errmsg("bm25query clause index %u is out of bounds",
							(unsigned int)clause_index)));
		clause.field_id	   = 0;
		clause.weight	   = 1.0;
		clause.text_offset = 0;
		clause.text_len	   = (uint32)tpquery_legacy_text_len(tpquery);
		return clause;
	case TPQUERY_VERSION_3:
		if (clause_index >= tpquery_v3_clause_count_raw(tpquery))
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 errmsg("bm25query clause index %u is out of bounds",
							(unsigned int)clause_index)));
		memcpy(&clause,
			   tpquery_v3_clause_ptr(tpquery, clause_index),
			   sizeof(clause));
		return clause;
	default:
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("unsupported bm25query in-memory format version %u",
						tpquery->version)));
	}
	pg_unreachable();
}

/*
 * Check if tpquery has a resolved index
 */
bool
tpquery_has_index(TpQuery *tpquery)
{
	return OidIsValid(tpquery->index_oid);
}

bool
tpquery_is_multifield(TpQuery *tpquery)
{
	return tpquery_validated_is_v3(tpquery);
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
	Size old_size = VARSIZE_ANY(tpquery) -
					((tpquery->flags & TPQUERY_FLAG_SEED_HINT)
							 ? sizeof(TpQuerySeedHint)
							 : 0);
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
	Size			base;
	TpQuerySeedHint hint;

	if ((tpquery->flags & TPQUERY_FLAG_SEED_HINT) == 0 ||
		VARSIZE_ANY(tpquery) < offsetof(TpQuery, data) + sizeof(hint))
		return false;

	base = VARSIZE_ANY(tpquery) - sizeof(hint);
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
	FunctionCallInfo text_fcinfo;
	Datum			 result;

	/*
	 * Delegate through a private copy of the call frame with the flattened
	 * text as the first argument; the executor's frame stays as received.
	 * The scalar scoring function decides what a NULL first argument means.
	 */
	text_fcinfo = palloc(SizeForFunctionCallInfo(PG_NARGS()));
	memcpy(text_fcinfo, fcinfo, SizeForFunctionCallInfo(PG_NARGS()));
	if (!PG_ARGISNULL(0))
		text_fcinfo->args[0].value = PointerGetDatum(
				tp_flatten_text_array(PG_GETARG_DATUM(0)));

	result		   = bm25_text_bm25query_score(text_fcinfo);
	fcinfo->isnull = text_fcinfo->isnull;
	pfree(text_fcinfo);
	return result;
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
