/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * bmw.h - Block-Max WAND query optimization
 *
 * Implements early termination for top-k queries by computing upper bounds
 * on block scores and skipping blocks that cannot contribute to results.
 */
#pragma once

#include <postgres.h>

#include <storage/itemptr.h>
#include <tsearch/ts_type.h>
#include <utils/memutils.h>

#include "index/source.h"
#include "index/state.h"
#include "scoring/bm25.h"
#include "segment/graph_snapshot.h"
#include "segment/io.h"
#include "segment/segment.h"

/*
 * Top-K min-heap for maintaining threshold during scoring.
 *
 * Heap property: parent score <= child scores (minimum at root).
 * This allows O(1) threshold access and O(log k) updates.
 * When heap is full, threshold = root score (minimum in top-k).
 *
 * Supports deferred CTID resolution: segment results store (seg_block, doc_id)
 * and resolve CTIDs only at extraction time. Memtable results have CTIDs
 * immediately (seg_block = InvalidBlockNumber).
 *
 * Scores are float8 because a weighted multi-field query sums float4
 * per-term contributions scaled by float8 clause weights.  Unweighted
 * single-field scoring stores float4-valued scores here unchanged.
 */
typedef struct TpTopKHeap
{
	ItemPointerData *ctids; /* Array of k CTIDs (resolved at extraction) */
	BlockNumber		*seg_blocks; /* Segment root block (InvalidBlockNumber =
									memtable) */
	uint32 *doc_ids;			 /* Segment-local doc IDs */
	float8 *scores;				 /* Parallel array of scores */
	int		capacity;			 /* k - maximum results */
	int		size;				 /* Current entries (0 to k) */
} TpTopKHeap;

/*
 * Initialize a top-k heap.
 * Allocates arrays in the given memory context.
 */
extern void tp_topk_init(TpTopKHeap *heap, int k, MemoryContext ctx);

/*
 * Free a top-k heap's allocated memory.
 */
extern void tp_topk_free(TpTopKHeap *heap);

/*
 * Get current threshold (minimum score to enter top-k).
 * Returns 0 if heap not yet full.
 */
static inline float8
tp_topk_threshold(TpTopKHeap *heap)
{
	return (heap->size >= heap->capacity) ? heap->scores[0] : 0.0;
}

/*
 * Check if a score is definitely dominated (cannot enter top-k).
 * Quick check to avoid heap operations for non-competitive docs.
 * Returns false for equal scores since they may qualify via CTID tie-breaking.
 */
static inline bool
tp_topk_dominated(TpTopKHeap *heap, float8 score)
{
	return heap->size >= heap->capacity && score < heap->scores[0];
}

/*
 * Add a result whose heap-tuple CTID is already known.
 *
 * Memtable postings carry their CTID directly, and the weighted
 * multi-field scorer resolves each segment document's CTID while the
 * segment reader is still open.  Entries added this way compare by
 * (score DESC, CTID ASC) against every other resolved entry, which is
 * the only tie-break that is valid across sources.
 */
extern void
tp_topk_add_resolved(TpTopKHeap *heap, ItemPointerData ctid, float8 score);

/*
 * Add a segment result whose CTID resolution is deferred until
 * extraction (see tp_topk_resolve_ctids).
 *
 * Only the unweighted single-field entry points use this: it saves a
 * CTID lookup per scored document, at the cost of comparing equal
 * scores by segment-local doc ID, which is not ordered across segments.
 * Paths that must be exact on ties resolve first and use
 * tp_topk_add_resolved() instead.
 */
extern void tp_topk_add_segment(
		TpTopKHeap *heap, BlockNumber seg_block, uint32 doc_id, float8 score);

/*
 * Resolve CTIDs for segment results in the heap.
 * Must be called before tp_topk_extract when entries were added with
 * tp_topk_add_segment().  Opens segments as needed to look up CTIDs.
 */
extern void tp_topk_resolve_ctids(TpTopKHeap *heap, Relation index);

/*
 * Extract sorted results from heap (descending by score).
 * Returns number of results extracted.
 * After extraction, heap is empty.
 * Note: Call tp_topk_resolve_ctids first if heap contains segment results.
 */
extern int
tp_topk_extract(TpTopKHeap *heap, ItemPointerData *ctids, float8 *scores);

/*
 * BMW statistics for debugging/EXPLAIN ANALYZE
 */
typedef struct TpBMWStats
{
	uint64 blocks_scanned; /* Segment blocks actually scored */
	uint64 blocks_skipped; /* Segment blocks skipped by BMW */
	uint64 memtable_docs;  /* Documents scored from memtable (exhaustive) */
	uint64 segment_docs_scored; /* Documents scored from segments */
	uint64 docs_in_results;		/* Documents in final results */

	uint64 seeks_performed;	  /* Binary search seeks executed */
	uint64 dead_docs_skipped; /* Dead docs filtered by alive bitset */
} TpBMWStats;

/*
 * Candidate predicate evaluated before top-k admission.  Rejected documents
 * must never raise the pruning threshold.  reset releases source-local state
 * before a segment reader or memtable source is closed.
 */
typedef struct TpBMWFilter
{
	const char *const *terms;
	const bool		  *required;
	int				   term_count;
	bool			   include_zero_scores;
	/* segment_next may return a document again (unordered prefixes). */
	bool  candidates_may_repeat;
	void *state;
	bool (*memtable_matches)(
			void *state, TpDataSource *source, ItemPointer ctid);
	bool (*segment_matches)(
			void *state, TpSegmentReader *reader, uint32 doc_id);
	/* selective may decline in favor of BMW; UINT32_MAX means exhausted. */
	bool (*segment_next)(
			void			*state,
			TpSegmentReader *reader,
			uint32			 minimum,
			uint32			*doc_id,
			bool			 selective);
	void (*reset)(void *state);
} TpBMWFilter;

/*
 * Cursor over a filter's documents that score 0.0 (see bmw.c).  Created
 * after a scoring pass whose positive results did not fill the batch.
 */
typedef struct TpZeroTail TpZeroTail;

extern TpZeroTail *tp_zero_tail_create(
		Relation					  index,
		const TpSegmentGraphSnapshot *snapshot,
		TpDataSource				 *memtable_src,
		TpBMWFilter					 *filter,
		const ItemPointerData		 *positives,
		int							  positive_count);
extern int
tp_zero_tail_next(TpZeroTail *tail, ItemPointerData *ctids, int max);
extern void tp_zero_tail_close(TpZeroTail *tail);

/*
 * Score documents using single-term Block-Max WAND.
 *
 * For single-term queries, uses block-level upper bounds to skip
 * blocks that cannot contribute to top-k results.
 *
 * `memtable_src` is the already-built chain source over the on-disk
 * memtable chain (may be NULL when the chain is empty).  The caller
 * retains ownership and is responsible for closing it after BMW
 * returns.  Threading the source in (instead of re-creating it
 * here) avoids a second full chain walk on every query.
 *
 * Returns number of results (up to max_results).
 */
extern int tp_score_single_term_bmw(
		TpLocalIndexState			 *local_state,
		Relation					  index,
		const TpSegmentGraphSnapshot *snapshot,
		TpDataSource				 *memtable_src,
		const char					 *term,
		float4						  idf,
		float4						  k1,
		float4						  b,
		float4						  avg_doc_len,
		int							  max_results,
		ItemPointerData				 *result_ctids,
		float4						 *result_scores,
		TpBMWStats					 *stats,
		TpBMWFilter					 *filter);

/*
 * Score documents using multi-term Block-Max WAND.
 *
 * For multi-term queries, uses the WAND algorithm with block-level
 * upper bounds to find top-k documents efficiently.
 *
 * `memtable_src` is the already-built chain source over the on-disk
 * memtable chain (may be NULL when the chain is empty).  The caller
 * retains ownership.
 *
 * Returns number of results (up to max_results).
 */
extern int tp_score_multi_term_bmw(
		TpLocalIndexState			 *local_state,
		Relation					  index,
		const TpSegmentGraphSnapshot *snapshot,
		TpDataSource				 *memtable_src,
		char						**terms,
		int							  term_count,
		int32						 *query_freqs,
		float4						 *idfs,
		float4						  k1,
		float4						  b,
		float4						  avg_doc_len,
		int							  max_results,
		ItemPointerData				 *result_ctids,
		float4						 *result_scores,
		TpBMWStats					 *stats,
		TpBMWFilter					 *filter);

/*
 * Compute block maximum BM25 score from skip entry metadata.
 *
 * Uses block_max_tf and block_max_norm to compute upper bound on
 * any document's score in the block.
 */
extern float4 tp_compute_block_max_score(
		TpSkipEntry *skip,
		float4		 idf,
		float4		 k1,
		float4		 b,
		float4		 avg_doc_len);

/*
 * One exact field-qualified Boolean filter clause.
 *
 * `query` is evaluated against `field_id`'s indexed terms only, with
 * PostgreSQL's own ternary truth evaluation (src/access/boolean.c) as
 * the authority.  Every clause must hold, so several clauses are a
 * cross-field AND.  Only shapes the Boolean evaluator answers exactly
 * are accepted; lossy shapes are rejected rather than filtered
 * approximately.
 */
typedef struct TpBooleanFieldClause
{
	TpFieldId field_id;
	TSQuery	  query;
} TpBooleanFieldClause;

/*
 * One executor search request.
 *
 * `ranking` carries the weighted field clauses whose union forms the
 * candidate set and whose weighted BM25 sum is the score.  `filters`
 * carries `filter_count` exact Boolean clauses that every result must
 * satisfy: filtering can only remove candidates and never changes a
 * pruning bound.  A document that satisfies every filter but has no
 * ranked contribution is still a result, with score 0.0.
 */
typedef struct TpSearchQuery
{
	TpScoringQuery		  ranking;
	TpBooleanFieldClause *filters;
	uint16				  filter_count;
} TpSearchQuery;

/*
 * Optimized field-aware weighted BM25 scorer.
 *
 * Returns the same answer as tp_score_documents_exhaustive() restricted
 * to the documents every Boolean filter accepts, plus the filter-only
 * documents described below -- same documents, same nonnegative float8
 * scores, same (score DESC, CTID ASC) order -- but prunes with WAND
 * pivots and block-max upper bounds instead of visiting every posting.
 * Every clause's exact scores, global maxima
 * and block maxima are multiplied by that clause's finite nonnegative
 * weight, so the bounds stay upper bounds and pruning stays exact.  A
 * zero-weight clause therefore bounds to zero: its documents remain
 * candidates contributing exactly nothing.
 *
 * Filters are applied to each ranked candidate before it enters the
 * top-K heap, and never to a bound, so pruning is unchanged by them.
 * Once the ranked pass leaves room in the heap, the Boolean AND
 * intersection is enumerated and every accepted document that carried
 * no ranked contribution is added with score 0.0.
 *
 * Ties are exact: each segment document's CTID is resolved while its
 * reader is open, before the document enters the top-K heap, and a
 * document whose upper bound merely equals the current threshold is
 * still scored, because an equal score can win the CTID tie-break.
 *
 * The caller holds the per-index lock at LW_SHARED.  The scorer takes
 * one scoring snapshot and opens its memtable source without a term
 * filter, since every ranked and filter term is read, and closes it
 * before returning.
 *
 * Writes up to `max_results` results into `result_ctids` /
 * `result_scores` (both caller-allocated) and returns their count.
 */
extern int tp_score_filtered_bmw(
		TpLocalIndexState	*local_state,
		Relation			 index,
		const TpSearchQuery *query,
		int					 max_results,
		ItemPointer			 result_ctids,
		float8				*result_scores);
