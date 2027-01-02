/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * score.h - BM25 scoring operator interface
 */
#pragma once

#include <postgres.h>

#include <storage/itemptr.h>

#include "index/fields.h"
#include "index/metapage.h"
#include "index/source.h"
#include "segment/graph_snapshot.h"

typedef struct TpLocalIndexState TpLocalIndexState;
struct TpBMWFilter;
struct TpZeroTail;

/*
 * Document score entry for query result accumulation.
 * Used by bmw.c for BM25 scoring.
 *
 * `score` is float8 because a weighted multi-field query accumulates
 * float4 per-term contributions scaled by float8 clause weights.
 */
typedef struct DocumentScoreEntry
{
	ItemPointerData ctid;
	float8			score;
	float4			doc_length;
} DocumentScoreEntry;

extern int tp_score_documents(
		TpLocalIndexState  *local_state,
		Relation			index_relation,
		char			  **query_terms,
		int32			   *query_frequencies,
		int					query_term_count,
		int					max_results,
		ItemPointer			result_ctids,
		float4			   *result_scores,
		struct TpBMWFilter *filter,
		struct TpZeroTail **zero_tail);

/* IDF calculation */
extern float4 tp_calculate_idf(int32 doc_freq, int32 total_docs);

/*
 * Unweighted BM25 score of one posting, in float4.  Shared by the index
 * scan and typed standalone scoring so both round every step alike.
 */
static inline float4
tp_bm25_term_score(
		float4 idf,
		int32  tf,
		int32  doc_len,
		float4 k1,
		float4 b,
		float4 avg_doc_len)
{
	float4 len_norm		= 1.0f - b + b * ((float4)doc_len / avg_doc_len);
	float4 tf_component = ((float4)tf * (k1 + 1.0f)) /
						  ((float4)tf + k1 * len_norm);

	return idf * tf_component;
}

/* Average length a field's BM25 normalization divides by; see bm25.c. */
extern void tp_collect_field_stats(
		const TpIndexMetaPageData *metap,
		TpDataSource			  *memtable_src,
		TpFieldId				   field_id,
		float4					  *avg_doc_len);

/*
 * Batch unified doc_freq lookup for several terms of one field
 * (memtable + all segment levels), opening each segment once.
 */
extern void tp_batch_get_unified_doc_freq(
		TpDataSource				 *memtable_src,
		Relation					  index,
		TpFieldId					  field_id,
		char						**terms,
		int							  term_count,
		const TpSegmentGraphSnapshot *snapshot,
		uint32						 *doc_freqs);

/*
 * One ranked field of a weighted multi-field query.
 *
 * `field_id` is the durable zero-based index key ordinal, `terms` holds
 * already-analyzed lexemes for that ordinal's analyzer, and
 * `query_frequencies` holds each term's query-side frequency (parallel to
 * `terms`, NULL means every frequency is one).  `weight` multiplies the
 * whole field contribution and may be zero: the clause's postings still
 * enter the candidate union, they simply contribute nothing.
 */
typedef struct TpScoringClause
{
	TpFieldId field_id;
	float8	  weight;
	char	**terms;
	int32	 *query_frequencies;
	int		  term_count;
} TpScoringClause;

/*
 * A weighted multi-field scoring query.  `index_oid` identifies the index
 * the clauses were resolved against; it must match the scored relation
 * (InvalidOid skips the check).
 */
typedef struct TpScoringQuery
{
	Oid				 index_oid;
	TpScoringClause *clauses;
	uint16			 clause_count;
} TpScoringQuery;

/* GUC variable for BMW stats logging - defined in mod.c */
extern bool tp_log_bmw_stats;
