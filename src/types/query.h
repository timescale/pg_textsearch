/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * query.h - bm25query data type interface
 */
#pragma once

#include <postgres.h>

#include <access/attnum.h>
#include <fmgr.h>

#include "index/fields.h"

/*
 * bm25query binary format version
 *
 * Version history:
 *   0: Pre-0.0.6 format with index_name string (no longer supported)
 *   1: 0.0.6+ format with index_oid
 *   2: 0.5.0+ adds explicit_index flag
 *   3: typed clause payload with field positions and weights
 */
#define TPQUERY_VERSION_1 1
#define TPQUERY_VERSION_2 2
#define TPQUERY_VERSION_3 3
#define TPQUERY_VERSION	  TPQUERY_VERSION_3

/*
 * Flags for TpQuery
 */
#define TPQUERY_FLAG_EXPLICIT_INDEX 0x01 /* Index was explicitly specified */
#define TPQUERY_FLAG_SEED_HINT		0x02 /* Planner-only filtered-seed hint */
#define TPQUERY_FLAG_FIELD_INPUT	0x04 /* Planner-only ranked field binding */
#define TPQUERY_SEED_HINT_MAGIC		0x54505348U /* "TPSH" */

/*
 * Planner anchor descriptor handed to the scorer: relid << 32 | attno << 16
 * | flags. An anchor that is no table column has an invalid relid.
 */
#define TP_ANCHOR_LEGACY_ONLY 2
#define TP_ANCHOR_MIXED		  4 /* both bare and computed set inputs */
#define TP_ANCHOR_FIELD_BOUND 8 /* input is already the requested field */

static inline int64
tp_anchor_desc_make(Oid relid, AttrNumber attno, bool ranked)
{
	return (int64)(((uint64)relid << 32) | ((uint64)(uint16)attno << 16) |
				   (ranked ? 1 : 0));
}

static inline Oid
tp_anchor_desc_relid(int64 desc)
{
	return (Oid)((uint64)desc >> 32);
}

static inline AttrNumber
tp_anchor_desc_attno(int64 desc)
{
	return (AttrNumber)(((uint64)desc >> 16) & 0xFFFF);
}

static inline bool
tp_anchor_desc_ranked(int64 desc)
{
	return (desc & 1) != 0;
}

typedef struct TpQuerySeedHint
{
	uint32 magic;
	int64  k;
	double selectivity;
} TpQuerySeedHint;

/*
 * tpquery data type structure
 * Represents a query for BM25 scoring with optional index reference
 *
 * The index can be specified by OID (resolved at creation time) or left
 * unresolved (InvalidOid) for later resolution by planner hooks.
 */
typedef struct TpQuery
{
	int32 vl_len_;					  /* varlena header (must be first) */
	uint8 version;					  /* binary format version */
	uint8 flags;					  /* flags (TPQUERY_FLAG_*) */
	Oid	  index_oid;				  /* resolved index OID (InvalidOid if
									   * unresolved) */
	char data[FLEXIBLE_ARRAY_MEMBER]; /* versioned payload */
} TpQuery;

typedef struct TpQueryClause
{
	TpFieldId field_id;
	float8	  weight;
	uint32	  text_offset;
	uint32	  text_len;
} TpQueryClause;

/* Function declarations */
PGDLLEXPORT Datum tpquery_in(PG_FUNCTION_ARGS);
PGDLLEXPORT Datum tpquery_out(PG_FUNCTION_ARGS);
PGDLLEXPORT Datum tpquery_recv(PG_FUNCTION_ARGS);
PGDLLEXPORT Datum tpquery_send(PG_FUNCTION_ARGS);
PGDLLEXPORT Datum bm25_field(PG_FUNCTION_ARGS);
PGDLLEXPORT Datum bm25_query(PG_FUNCTION_ARGS);

/* Constructor functions */
PGDLLEXPORT Datum to_tpquery_text(PG_FUNCTION_ARGS);
PGDLLEXPORT Datum to_tpquery_text_index(PG_FUNCTION_ARGS);

/* Operator functions */
PGDLLEXPORT Datum bm25_text_bm25query_score(PG_FUNCTION_ARGS);
PGDLLEXPORT Datum bm25_text_text_score(PG_FUNCTION_ARGS);
PGDLLEXPORT Datum bm25_textarray_bm25query_score(PG_FUNCTION_ARGS);
PGDLLEXPORT Datum bm25_textarray_text_score(PG_FUNCTION_ARGS);
PGDLLEXPORT Datum tpquery_eq(PG_FUNCTION_ARGS);

/* Utility functions */
TpQuery *create_tpquery(const char *query_text, Oid index_oid);
TpQuery *create_tpquery_explicit(
		const char *query_text, Oid index_oid, bool explicit_index);
TpQuery		  *
create_tpquery_from_name(const char *query_text, const char *index_name);
Oid	  get_tpquery_index_oid(TpQuery *tpquery);
char *get_tpquery_text(TpQuery *tpquery);
bool  tpquery_has_index(TpQuery *tpquery);
bool  tpquery_is_explicit_index(TpQuery *tpquery);
TpQuery *
tpquery_copy_with_seed_hint(TpQuery *tpquery, int64 k, double selectivity);
bool   tpquery_get_seed_hint(TpQuery *tpquery, int64 *k, double *selectivity);
uint16 tpquery_clause_count(TpQuery *tpquery);
TpQueryClause tpquery_get_clause(TpQuery *tpquery, uint16 clause_index);
/* Only after tpquery_clause_count() or get_tpquery_text() validated the value.
 */
TpQueryClause
	 tpquery_get_validated_clause(TpQuery *tpquery, uint16 clause_index);
bool tpquery_is_multifield(TpQuery *tpquery);
void tpquery_validate_weight(float8 *weight);
/* query_text and clause must come from the same validated query value. */
int tpquery_analyze_clause(
		const char	 *query_text,
		TpQueryClause clause,
		Oid			  text_config_oid,
		char	   ***terms_out,
		int32		**frequencies_out,
		int			 *term_count_out);
