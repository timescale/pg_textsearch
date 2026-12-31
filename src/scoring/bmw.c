/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * bmw.c - Block-Max WAND query optimization implementation
 */
#include <postgres.h>

#include <access/xlog.h>
#include <float.h>
#include <math.h>
#include <miscadmin.h>
#include <utils/hsearch.h>
#include <utils/memutils.h>

#include "access/boolean.h"
#include "constants.h"
#include "index/metapage.h"
#include "index/source.h"
#include "memtable/cache_source.h"
#include "memtable/chain_source.h"
#include "scoring/bm25.h"
#include "scoring/bmw.h"
#include "scoring/snapshot.h"
#include "segment/alive_bitset.h"
#include "segment/compression.h"
#include "segment/fieldnorm.h"
#include "segment/io.h"

/*
 * Prepared exact Boolean filters for one search.
 *
 * `count == 0` (or a NULL set) means "no filtering", which is what
 * every legacy unweighted caller passes, so their behaviour is
 * unchanged.  Filters are only ever consulted to accept or reject an
 * already-scored candidate; no upper bound is derived from them.
 */
typedef struct TpFilterSet
{
	TpBooleanFilter **filters;
	int				  count;
} TpFilterSet;

static bool
filters_accept_source(const TpFilterSet *set, ItemPointer ctid)
{
	if (set == NULL)
		return true;

	for (int i = 0; i < set->count; i++)
	{
		if (!tp_boolean_filter_source_matches(set->filters[i], ctid))
			return false;
	}

	return true;
}

static bool
filters_accept_segment(const TpFilterSet *set, uint32 doc_id)
{
	if (set == NULL)
		return true;

	for (int i = 0; i < set->count; i++)
	{
		if (!tp_boolean_filter_segment_matches(set->filters[i], doc_id))
			return false;
	}

	return true;
}

/*
 * ------------------------------------------------------------
 * Top-K Min-Heap Implementation
 * ------------------------------------------------------------
 */

void
tp_topk_init(TpTopKHeap *heap, int k, MemoryContext ctx)
{
	MemoryContext old_ctx = MemoryContextSwitchTo(ctx);

	heap->ctids		 = palloc(k * sizeof(ItemPointerData));
	heap->seg_blocks = palloc(k * sizeof(BlockNumber));
	heap->doc_ids	 = palloc(k * sizeof(uint32));
	heap->scores	 = palloc(k * sizeof(float8));
	heap->capacity	 = k;
	heap->size		 = 0;

	MemoryContextSwitchTo(old_ctx);
}

void
tp_topk_free(TpTopKHeap *heap)
{
	if (heap->ctids)
	{
		pfree(heap->ctids);
		heap->ctids = NULL;
	}
	if (heap->seg_blocks)
	{
		pfree(heap->seg_blocks);
		heap->seg_blocks = NULL;
	}
	if (heap->doc_ids)
	{
		pfree(heap->doc_ids);
		heap->doc_ids = NULL;
	}
	if (heap->scores)
	{
		pfree(heap->scores);
		heap->scores = NULL;
	}
	heap->capacity = 0;
	heap->size	   = 0;
}

/*
 * Swap two heap entries.
 */
static inline void
heap_swap(TpTopKHeap *heap, int i, int j)
{
	ItemPointerData tmp_ctid	  = heap->ctids[i];
	BlockNumber		tmp_seg_block = heap->seg_blocks[i];
	uint32			tmp_doc_id	  = heap->doc_ids[i];
	float8			tmp_score	  = heap->scores[i];

	heap->ctids[i]		= heap->ctids[j];
	heap->seg_blocks[i] = heap->seg_blocks[j];
	heap->doc_ids[i]	= heap->doc_ids[j];
	heap->scores[i]		= heap->scores[j];

	heap->ctids[j]		= tmp_ctid;
	heap->seg_blocks[j] = tmp_seg_block;
	heap->doc_ids[j]	= tmp_doc_id;
	heap->scores[j]		= tmp_score;
}

/*
 * Compare two heap entries for min-heap ordering.
 * Returns true if entry at position a should be closer to the root
 * (i.e., is a weaker result that should be evicted first).
 *
 * Primary: lower score = weaker = closer to root.
 * Secondary: among equal scores, higher CTID = weaker (lower CTID wins
 * ties in the final output).
 *
 * The doc_id/seg_block fallback below only applies to entries added by
 * tp_topk_add_segment(), whose CTIDs are still unresolved.  A
 * segment-local doc ID orders documents only within one segment, so it
 * is a proxy, not an ordering: scorers that must be exact on ties
 * resolve CTIDs before insertion (tp_topk_add_resolved) and never reach
 * these branches.
 */
static inline bool
heap_less(TpTopKHeap *heap, int a, int b)
{
	if (heap->scores[a] < heap->scores[b])
		return true;
	if (heap->scores[a] > heap->scores[b])
		return false;

	/* Equal scores: higher CTID is weaker (closer to root) */
	if (ItemPointerIsValid(&heap->ctids[a]) &&
		ItemPointerIsValid(&heap->ctids[b]))
		return ItemPointerCompare(&heap->ctids[a], &heap->ctids[b]) > 0;

	/* Segment entries: doc_id proxy (higher doc_id = weaker) */
	if (heap->doc_ids[a] != heap->doc_ids[b])
		return heap->doc_ids[a] > heap->doc_ids[b];
	return heap->seg_blocks[a] > heap->seg_blocks[b];
}

/*
 * Sift up: restore heap property after insertion at position i.
 * For min-heap: parent <= children (using heap_less for comparison).
 */
static void
heap_sift_up(TpTopKHeap *heap, int i)
{
	while (i > 0)
	{
		int parent = (i - 1) / 2;
		if (!heap_less(heap, i, parent))
			break;
		heap_swap(heap, i, parent);
		i = parent;
	}
}

/*
 * Sift down: restore heap property after replacement at position i.
 * For min-heap: parent <= children (using heap_less for comparison).
 */
static void
heap_sift_down(TpTopKHeap *heap, int i)
{
	while (true)
	{
		int left	 = 2 * i + 1;
		int right	 = 2 * i + 2;
		int smallest = i;

		if (left < heap->size && heap_less(heap, left, smallest))
			smallest = left;
		if (right < heap->size && heap_less(heap, right, smallest))
			smallest = right;

		if (smallest == i)
			break;

		heap_swap(heap, i, smallest);
		i = smallest;
	}
}

/*
 * Check if a candidate entry should replace the heap root.
 *
 * Higher score always wins. For equal scores, lower CTID wins
 * (matching the extraction sort order). The doc_id proxy and the
 * "don't evict" fallback below are only reachable for entries added
 * with deferred CTID resolution; see heap_less().
 */
static inline bool
heap_beats_root(
		TpTopKHeap *heap, float8 score, ItemPointerData *ctid, uint32 doc_id)
{
	if (score > heap->scores[0])
		return true;
	if (score < heap->scores[0])
		return false;

	/* Equal score: lower CTID beats higher CTID */
	if (ctid && ItemPointerIsValid(ctid) &&
		ItemPointerIsValid(&heap->ctids[0]))
		return ItemPointerCompare(ctid, &heap->ctids[0]) < 0;

	/* Both segment entries: lower doc_id proxy */
	if (ctid == NULL && !ItemPointerIsValid(&heap->ctids[0]))
		return doc_id < heap->doc_ids[0];

	/* Mixed memtable/segment: can't compare, don't evict */
	return false;
}

/*
 * True when a segment document whose doc_id is at least first_doc_id cannot
 * enter a full heap by tying the root's score. Mirrors heap_beats_root for
 * a deferred-CTID candidate: a tie never evicts a resolved root, and evicts
 * another deferred-CTID entry only with a lower doc_id.
 */
static inline bool
heap_ties_lose_from(TpTopKHeap *heap, uint32 first_doc_id)
{
	if (heap->size < heap->capacity)
		return false;
	if (ItemPointerIsValid(&heap->ctids[0]))
		return true;
	return first_doc_id >= heap->doc_ids[0];
}

/*
 * Add a result whose CTID is already known (memtable postings, or a
 * segment document resolved while its reader was open).
 */
void
tp_topk_add_resolved(TpTopKHeap *heap, ItemPointerData ctid, float8 score)
{
	if (heap->size < heap->capacity)
	{
		/* Heap not full - just add */
		int i				= heap->size++;
		heap->ctids[i]		= ctid;
		heap->seg_blocks[i] = InvalidBlockNumber; /* Nothing to resolve */
		heap->doc_ids[i]	= 0;
		heap->scores[i]		= score;
		heap_sift_up(heap, i);
	}
	else if (heap_beats_root(heap, score, &ctid, 0))
	{
		/* Heap full but new entry beats root */
		heap->ctids[0]		= ctid;
		heap->seg_blocks[0] = InvalidBlockNumber;
		heap->doc_ids[0]	= 0;
		heap->scores[0]		= score;
		heap_sift_down(heap, 0);
	}
	/* else: doesn't qualify for top-k, ignore */
}

/*
 * Add a segment result to the top-k heap.
 * CTID resolution is deferred until extraction.
 */
void
tp_topk_add_segment(
		TpTopKHeap *heap, BlockNumber seg_block, uint32 doc_id, float8 score)
{
	if (heap->size < heap->capacity)
	{
		/* Heap not full - just add */
		int i = heap->size++;
		ItemPointerSetInvalid(&heap->ctids[i]); /* Will be resolved later */
		heap->seg_blocks[i] = seg_block;
		heap->doc_ids[i]	= doc_id;
		heap->scores[i]		= score;
		heap_sift_up(heap, i);
	}
	else if (heap_beats_root(heap, score, NULL, doc_id))
	{
		/* Heap full but new entry beats root */
		ItemPointerSetInvalid(&heap->ctids[0]);
		heap->seg_blocks[0] = seg_block;
		heap->doc_ids[0]	= doc_id;
		heap->scores[0]		= score;
		heap_sift_down(heap, 0);
	}
	/* else: doesn't qualify for top-k, ignore */
}

/*
 * Resolve CTIDs for segment results in the heap.
 * Batches lookups by segment - opens each unique segment once, resolves all
 * CTIDs from that segment, then closes it. This avoids O(k) segment opens.
 */
void
tp_topk_resolve_ctids(TpTopKHeap *heap, Relation index)
{
	int i, j;

	for (i = 0; i < heap->size; i++)
	{
		TpSegmentReader *reader;
		BlockNumber		 seg_block;

		/* Skip memtable entries and already-resolved entries */
		if (heap->seg_blocks[i] == InvalidBlockNumber)
			continue;

		seg_block = heap->seg_blocks[i];

		/* Open segment once for all entries from this segment */
		reader = tp_segment_open_ex(index, seg_block, false);
		if (reader == NULL)
			continue;

		/* Resolve all CTIDs from this segment */
		for (j = i; j < heap->size; j++)
		{
			if (heap->seg_blocks[j] == seg_block)
			{
				tp_segment_lookup_ctid(
						reader, heap->doc_ids[j], &heap->ctids[j]);
				/* Mark as resolved by setting seg_block to invalid */
				heap->seg_blocks[j] = InvalidBlockNumber;
			}
		}

		tp_segment_close(reader);
	}
}

/*
 * Compare function for qsort: sort by (score DESC, CTID ASC).
 * This matches the exhaustive path's tie-breaking for deterministic results.
 */
static int
compare_heap_entries(const void *a, const void *b, void *arg)
{
	int			i	 = *(const int *)a;
	int			j	 = *(const int *)b;
	TpTopKHeap *heap = (TpTopKHeap *)arg;
	int			cmp;

	/* Primary: higher score first (descending) */
	if (heap->scores[i] > heap->scores[j])
		return -1;
	if (heap->scores[i] < heap->scores[j])
		return 1;

	/* Secondary: lower CTID first (ascending) for deterministic tie-breaking
	 */
	cmp = ItemPointerCompare(&heap->ctids[i], &heap->ctids[j]);
	return cmp;
}

/*
 * Extract sorted results (descending by score, CTID tie-breaking).
 *
 * Note: Call tp_topk_resolve_ctids first if heap contains segment results.
 * This ensures CTIDs are available for tie-breaking to match exhaustive path.
 */
int
tp_topk_extract(TpTopKHeap *heap, ItemPointerData *ctids, float8 *scores)
{
	int	 count = heap->size;
	int *indices;
	int	 i;

	if (count == 0)
		return 0;

	/* Create index array for sorting */
	indices = palloc(count * sizeof(int));
	for (i = 0; i < count; i++)
		indices[i] = i;

	/* Sort indices by (score DESC, CTID ASC) */
	qsort_arg(indices, count, sizeof(int), compare_heap_entries, heap);

	/* Copy to output in sorted order */
	for (i = 0; i < count; i++)
	{
		int idx	  = indices[i];
		ctids[i]  = heap->ctids[idx];
		scores[i] = heap->scores[idx];
	}

	pfree(indices);
	heap->size = 0;

	return count;
}

/*
 * Extract sorted results into a float4 score array.
 *
 * The unweighted single-field entry points below still report float4
 * scores.  They only ever insert float4-valued scores into the heap, so
 * narrowing the heap's float8 slots back down is exact.
 */
static int
topk_extract_float4(TpTopKHeap *heap, ItemPointerData *ctids, float4 *scores)
{
	float8 *wide;
	int		count;
	int		i;

	if (heap->size == 0)
		return 0;

	wide  = palloc(heap->size * sizeof(float8));
	count = tp_topk_extract(heap, ctids, wide);
	for (i = 0; i < count; i++)
		scores[i] = (float4)wide[i];
	pfree(wide);

	return count;
}

/*
 * ------------------------------------------------------------
 * Block Max Score Computation
 * ------------------------------------------------------------
 */

float4
tp_compute_block_max_score(
		TpSkipEntry *skip, float4 idf, float4 k1, float4 b, float4 avg_doc_len)
{
	float4 tf = (float4)skip->block_max_tf;
	float4 dl = (float4)decode_fieldnorm(skip->block_max_norm);

	/* BM25 formula with max TF and min doc length in block */
	float4 len_norm		= 1.0f - b + b * (dl / avg_doc_len);
	float4 tf_component = (tf * (k1 + 1.0f)) / (tf + k1 * len_norm);

	return idf * tf_component;
}

static inline float4
compute_bm25_score_from_norm(float4 idf, int32 tf, float4 len_norm, float4 k1)
{
	float4 tf_component = ((float4)tf * (k1 + 1.0f)) /
						  ((float4)tf + k1 * len_norm);

	return idf * tf_component;
}

static inline float4
compute_len_norm(int32 doc_len, float4 b, float4 avg_doc_len)
{
	return 1.0f - b + b * ((float4)doc_len / avg_doc_len);
}

/* Normalize all fieldnorm buckets once, not every scored posting. */
static void
fill_len_norms(float4 *len_norms, float4 b, float4 avg_doc_len)
{
	for (int i = 0; i < (int)lengthof(FIELDNORM_DECODE_TABLE); i++)
		len_norms[i] = compute_len_norm(
				(int32)decode_fieldnorm((uint8)i), b, avg_doc_len);
}

/*
 * Filter-only documents scored 0.0, streamed after the positive results.
 *
 * BMW visits ranking postings only.  When every positive-score candidate
 * fits in the batch, all of them are known, and the remaining matches are
 * the filter's other documents, which tie at 0.0 and need no ranking.
 * Instead of re-scoring ever larger batches to reach them, the scan pulls
 * them from this cursor, which keeps its position across batches.
 *
 * The memtable is bounded, so its candidates are collected right after
 * the memtable phase and its source is released before segments.
 * Segments are read lazily from the scoring snapshot; between batches an
 * open reader keeps only its header pin, never a content lock or the
 * per-index LWLock.  Memory is bounded by the positive results plus the
 * memtable's candidates.
 */
struct TpZeroTail
{
	Relation				index;
	TpSegmentGraphSnapshot *snapshot;
	TpBMWFilter			   *filter;
	HTAB				   *excluded;
	ItemPointerData		   *memtable_ctids;
	bool				   *memtable_recheck;
	int						memtable_count;
	int						memtable_capacity;
	int						memtable_pos;
	uint32					level;
	uint32					root_idx;
	TpSegmentReader		   *reader;
	uint32					minimum;
	uint8				   *returned_docs; /* repeatable candidates only */
};

typedef struct TpZeroTailMemtable
{
	TpZeroTail	 *tail;
	TpDataSource *source;
} TpZeroTailMemtable;

static bool
zero_tail_memtable_document(ItemPointer ctid, void *arg)
{
	TpZeroTailMemtable *walk = arg;
	TpZeroTail		   *tail = walk->tail;
	bool				found;

	CHECK_FOR_INTERRUPTS();
	if (!tail->filter
				 ->memtable_matches(tail->filter->state, walk->source, ctid))
		return true;
	hash_search(tail->excluded, ctid, HASH_ENTER, &found);
	if (found)
		return true;
	if (tail->memtable_count == tail->memtable_capacity)
	{
		tail->memtable_capacity *= 2;
		tail->memtable_ctids = repalloc(
				tail->memtable_ctids,
				tail->memtable_capacity * sizeof(ItemPointerData));
		tail->memtable_recheck = repalloc(
				tail->memtable_recheck,
				tail->memtable_capacity * sizeof(bool));
	}
	tail->memtable_ctids[tail->memtable_count++] = *ctid;
	return true;
}

/*
 * Start the tail after the memtable phase, while the heap holds only
 * memtable results.  If they already fill it, no zero score can place.
 * Capture the pass's roots so the caller can release the memtable source
 * before scoring segments; zero_tail_finish() collects memtable candidates
 * only if the segments leave room.
 */
static TpZeroTail *
zero_tail_begin(
		Relation					  index,
		const TpSegmentGraphSnapshot *snapshot,
		TpBMWFilter					 *filter,
		const TpTopKHeap			 *heap)
{
	HASHCTL		  hash_ctl = {0};
	TpZeroTail	 *tail;
	MemoryContext old;

	if (filter == NULL || !filter->include_zero_scores ||
		heap->size >= heap->capacity)
		return NULL;

	/* The cursor lives exactly as long as the filter it drives. */
	old			 = MemoryContextSwitchTo(GetMemoryChunkContext(filter));
	tail		 = palloc0(sizeof(*tail));
	tail->index	 = index;
	tail->filter = filter;

	/* Keep this pass's roots even if the statement snapshot goes away. */
	tail->snapshot	= palloc(sizeof(*snapshot));
	*tail->snapshot = *snapshot;
	if (snapshot->root_count > 0)
	{
		tail->snapshot->roots = palloc(
				snapshot->root_count * sizeof(BlockNumber));
		memcpy(tail->snapshot->roots,
			   snapshot->roots,
			   snapshot->root_count * sizeof(BlockNumber));
	}

	hash_ctl.keysize   = sizeof(ItemPointerData);
	hash_ctl.entrysize = sizeof(ItemPointerData);
	hash_ctl.hcxt	   = CurrentMemoryContext;
	tail->excluded	   = hash_create(
			"BM25 zero-score tail",
			Max(heap->size, 128),
			&hash_ctl,
			HASH_ELEM | HASH_BLOBS | HASH_CONTEXT);
	for (int i = 0; i < heap->size; i++)
		hash_search(tail->excluded, &heap->ctids[i], HASH_ENTER, NULL);

	tail->memtable_capacity = 64;
	tail->memtable_ctids	= palloc(
			   tail->memtable_capacity * sizeof(ItemPointerData));
	tail->memtable_recheck = palloc(tail->memtable_capacity * sizeof(bool));
	MemoryContextSwitchTo(old);
	return tail;
}

/* Done with the current segment: release its reader and dedupe state. */
static void
zero_tail_release_segment(TpZeroTail *tail)
{
	if (tail->reader != NULL)
	{
		tail->filter->reset(tail->filter->state);
		tp_segment_close(tail->reader);
		tail->reader = NULL;
	}
	if (tail->returned_docs != NULL)
	{
		pfree(tail->returned_docs);
		tail->returned_docs = NULL;
	}
}

/*
 * After the segment phase, with CTIDs resolved: keep the tail only if the
 * positive results still leave room.  The heap never filled, so it holds
 * every positive; the filter's other memtable documents are exactly the
 * memtable's zero-score candidates.  Reopen the captured memtable endpoint
 * to collect them.  A discarded tail is released with the filter's context.
 */
static TpZeroTail *
zero_tail_finish(
		TpZeroTail		  *tail,
		const TpTopKHeap  *heap,
		TpLocalIndexState *local_state)
{
	TpDataSource *memtable_src;
	MemoryContext old;

	if (tail == NULL || heap->size >= heap->capacity)
		return NULL;
	for (int i = 0; i < heap->size; i++)
		hash_search(tail->excluded, &heap->ctids[i], HASH_ENTER, NULL);

	memtable_src = tp_memtable_source_create_for_snapshot(
			local_state,
			tail->index,
			&tail->snapshot->memtable,
			RecoveryInProgress(),
			tail->filter->terms,
			tail->filter->term_count);
	if (memtable_src != NULL)
	{
		TpZeroTailMemtable walk = {.tail = tail, .source = memtable_src};

		old = MemoryContextSwitchTo(GetMemoryChunkContext(tail));
		tp_source_foreach_document(
				memtable_src, zero_tail_memtable_document, &walk);
		MemoryContextSwitchTo(old);
		tail->filter->reset(tail->filter->state);

		/*
		 * Look lengths up only after the walk: the cache source walks its
		 * length table under a partition lock that a lookup would retake.
		 * -1 (no length recorded) also defers to the heap.
		 */
		for (int i = 0; i < tail->memtable_count; i++)
			tail->memtable_recheck[i] = tail->filter->recheck_empty_field &&
										tp_source_get_doc_length(
												memtable_src,
												0,
												&tail->memtable_ctids[i]) <= 0;
		tp_source_close(memtable_src);
	}
	return tail;
}

/*
 * Fill `ctids` with up to `max` further zero-score results, and `recheck`
 * with whether the heap must decide each one; 0 means the tail is
 * exhausted.
 */
int
tp_zero_tail_next(
		TpZeroTail *tail, ItemPointerData *ctids, bool *recheck, int max)
{
	TpBMWFilter *filter = tail->filter;
	int			 count	= 0;

	while (count < max && tail->memtable_pos < tail->memtable_count)
	{
		recheck[count] = tail->memtable_recheck[tail->memtable_pos];
		ctids[count++] = tail->memtable_ctids[tail->memtable_pos++];
	}

	while (count < max && tail->level < TP_MAX_LEVELS)
	{
		uint32			doc_id;
		ItemPointerData ctid;
		bool			found;

		if (tail->reader == NULL)
		{
			uint32			   root_count;
			const BlockNumber *roots = tp_segment_graph_snapshot_level(
					tail->snapshot, tail->level, &root_count);

			if (tail->root_idx >= root_count)
			{
				tail->level++;
				tail->root_idx = 0;
				continue;
			}
			tail->reader = tp_segment_open(tail->index, roots[tail->root_idx]);
			if (filter->candidates_may_repeat)
				tail->returned_docs = palloc0(
						(tail->reader->header->num_docs + 7) / 8);
		}

		CHECK_FOR_INTERRUPTS();
		if (!filter->segment_next(
					filter->state,
					tail->reader,
					tail->minimum,
					&doc_id,
					false))
			elog(ERROR, "BM25 Boolean candidate traversal declined");
		if (doc_id == UINT32_MAX)
		{
			zero_tail_release_segment(tail);
			tail->root_idx++;
			tail->minimum = 0;
			continue;
		}
		tail->minimum = doc_id + 1;
		if (tail->returned_docs != NULL)
		{
			uint8 bit = (uint8)(1 << (doc_id % 8));

			if (tail->returned_docs[doc_id / 8] & bit)
				continue;
			tail->returned_docs[doc_id / 8] |= bit;
		}
		if (!tp_segment_is_alive(tail->reader, doc_id))
			continue;
		tp_segment_lookup_ctid(tail->reader, doc_id, &ctid);
		if (!ItemPointerIsValid(&ctid))
			continue;
		hash_search(tail->excluded, &ctid, HASH_FIND, &found);
		if (found)
			continue;
		recheck[count] = filter->recheck_empty_field &&
						 tp_segment_field_is_empty(tail->reader, 0, doc_id);
		ctids[count++] = ctid;
	}

	/* Between batches the open reader keeps only its header pin. */
	if (tail->reader != NULL)
		tp_segment_release_page_pins(tail->reader);
	return count;
}

void
tp_zero_tail_close(TpZeroTail *tail)
{
	zero_tail_release_segment(tail);
}

/*
 * ------------------------------------------------------------
 * Single-Term BMW Scoring
 * ------------------------------------------------------------
 */

/*
 * Score memtable postings for a single term.
 * Memtable has no skip index, so we score all postings exhaustively.
 *
 * Caller owns `source` (a TpMemtableChainSource over the index's
 * on-disk chain) and is responsible for closing it.  If `source`
 * is NULL we skip memtable scoring entirely.
 */
static void
score_memtable_single_term(
		TpTopKHeap	 *heap,
		TpDataSource *source,
		const char	 *term,
		float4		  idf,
		float4		  k1,
		float4		  b,
		float4		  avg_doc_len,
		TpBMWStats	 *stats,
		TpBMWFilter	 *filter)
{
	TpPostingData *postings;
	int			   i;

	if (!source)
		return;

	/* Get postings for this term */
	postings = tp_source_get_postings(source, 0, term);
	if (!postings || postings->count == 0)
	{
		if (postings)
			tp_source_free_postings(source, postings);
		return;
	}

	/* Score each posting */
	for (i = 0; i < postings->count; i++)
	{
		ItemPointerData *ctid = &postings->ctids[i];
		int32			 tf	  = postings->frequencies[i];
		int32			 doc_len;
		float4			 score;

		if ((i & 0xFFF) == 0)
			CHECK_FOR_INTERRUPTS();

		/* Get document length */
		doc_len = tp_source_get_doc_length(source, 0, ctid);
		if (doc_len <= 0)
			doc_len = 1; /* Fallback for missing entries */

		/* Quantize like segments so scores do not change on spill */
		doc_len = (int32)tp_quantize_doc_length(doc_len);

		score = tp_bm25_term_score(idf, tf, doc_len, k1, b, avg_doc_len);

		if (!tp_topk_dominated(heap, score) &&
			(filter == NULL ||
			 filter->memtable_matches(filter->state, source, ctid)))
			tp_topk_add_resolved(heap, *ctid, score);

		if (stats)
			stats->memtable_docs++;
	}

	tp_source_free_postings(source, postings);
}

/*
 * Score segment postings for a single term using BMW.
 */
static void
score_segment_single_term_bmw(
		TpTopKHeap		*heap,
		TpSegmentReader *reader,
		const char		*term,
		float4			 idf,
		float4			 k1,
		float4			 b,
		float4			 avg_doc_len,
		TpBMWStats		*stats,
		TpBMWFilter		*filter)
{
	TpSegmentPostingIterator iter;
	TpSegmentPosting		*posting;
	TpDictEntry				*dict_entry;
	uint32					 block_count;
	float4					*block_max_scores;
	uint32					*block_last_doc_ids;
	uint32					 i;
	bool drive_candidates = filter != NULL && filter->segment_next != NULL;

	/* Initialize iterator for this term */
	if (!tp_segment_posting_iterator_init(&iter, reader, term))
		return; /* Term not found in segment */
	iter.force_copy = true;

	if (drive_candidates)
	{
		uint32 candidate;
		drive_candidates = filter->segment_next(
				filter->state, reader, 0, &candidate, true);
		if (drive_candidates && candidate == UINT32_MAX)
		{
			tp_segment_posting_iterator_free(&iter);
			return;
		}
	}

	/* Get dictionary entry for block count and skip index */
	dict_entry	= &iter.dict_entry;
	block_count = dict_entry->block_count;

	/* Pre-compute block max scores */
	block_max_scores   = palloc(block_count * sizeof(float4));
	block_last_doc_ids = palloc(block_count * sizeof(uint32));
	for (i = 0; i < block_count; i++)
	{
		TpSkipEntry skip;
		tp_segment_read_skip_entry(
				reader, dict_entry->skip_index_offset, i, &skip);
		block_max_scores[i] =
				tp_compute_block_max_score(&skip, idf, k1, b, avg_doc_len);
		block_last_doc_ids[i] = skip.last_doc_id;
	}

	/* Process blocks with BMW */
	for (i = 0; i < block_count; i++)
	{
		float4 threshold = tp_topk_threshold(heap);
		float4 block_max = block_max_scores[i];

		CHECK_FOR_INTERRUPTS();

		/*
		 * Skip block if it can't beat threshold. Postings ascend by doc_id,
		 * so every document in block i is above block i - 1's last doc_id.
		 * A block that can only tie the threshold is skipped too when every
		 * document in it would lose the tie to the root.
		 *
		 * Two limits. In float4 a lower TF can round above the block maximum
		 * (see score_bound), so a skipped block can hold a score one rounding
		 * step above the threshold. That needs a TF so high, or k1 and b so
		 * extreme, that one more occurrence no longer changes the score. A
		 * misordered segment that predates #666 and was not reindexed can
		 * lose a tie it would have won.
		 */
		if (block_max < threshold ||
			(block_max == threshold &&
			 heap_ties_lose_from(
					 heap, i == 0 ? 0 : block_last_doc_ids[i - 1] + 1)))
		{
			if (stats)
				stats->blocks_skipped++;
			continue;
		}

		if (stats)
			stats->blocks_scanned++;

		/* Load and score this block */
		iter.current_block = i;
		iter.finished	   = false; /* Reset so we can process this block */
		tp_segment_posting_iterator_load_block(&iter);

		while (tp_segment_posting_iterator_next(&iter, &posting))
		{
			float4 score;

			/*
			 * Break if iterator auto-advanced to next block.
			 * This ensures we only process block i, allowing the outer
			 * for loop to apply threshold checks to subsequent blocks.
			 */
			if (iter.current_block != i)
				break;

			while (drive_candidates)
			{
				uint32 candidate;
				CHECK_FOR_INTERRUPTS();
				if (!filter->segment_next(
							filter->state,
							reader,
							posting->doc_id,
							&candidate,
							true))
				{
					drive_candidates = false;
					break;
				}
				if (candidate == UINT32_MAX)
					goto done;
				if (candidate <= posting->doc_id)
					break;
				if (candidate <= iter.skip_entry.last_doc_id)
				{
					do
					{
						if (!tp_segment_posting_iterator_next(&iter, &posting))
							goto done;
					} while (posting->doc_id < candidate);
					continue;
				}
				{
					uint32 target_block = i + 1;
					uint32 end			= block_count;

					while (target_block < end)
					{
						uint32 mid = target_block + (end - target_block) / 2;
						if (block_last_doc_ids[mid] < candidate)
							target_block = mid + 1;
						else
							end = mid;
					}
					if (stats)
						stats->blocks_skipped += target_block - i - 1;
					if (target_block == block_count)
						goto done;
					/* Apply the BMW gate before loading the target block. */
					if (block_max_scores[target_block] <
						tp_topk_threshold(heap))
					{
						i = target_block - 1;
						goto next_block;
					}
				}
				if (!tp_segment_posting_iterator_seek(
							&iter, candidate, &posting))
					goto done;
				/* Consume it unless seek's next-block fallback already did. */
				if (iter.current_in_block < iter.skip_entry.doc_count &&
					iter.block_postings[iter.current_in_block].doc_id ==
							posting->doc_id)
					iter.current_in_block++;
				i = iter.current_block;
				if (stats)
				{
					stats->blocks_scanned++;
					stats->seeks_performed++;
				}
			}

			/* Skip dead docs */
			if (!tp_segment_is_alive(reader, posting->doc_id))
			{
				if (stats)
					stats->dead_docs_skipped++;
				continue;
			}

			score = tp_bm25_term_score(
					idf,
					posting->frequency,
					posting->doc_length,
					k1,
					b,
					avg_doc_len);

			if (!tp_topk_dominated(heap, score) &&
				(filter == NULL ||
				 filter->segment_matches(
						 filter->state, reader, posting->doc_id)))
			{
				tp_topk_add_segment(
						heap, reader->root_block, posting->doc_id, score);
			}

			if (stats)
				stats->segment_docs_scored++;
		}
	next_block:;
	}

done:
	pfree(block_last_doc_ids);
	pfree(block_max_scores);
	tp_segment_posting_iterator_free(&iter);
}

int
tp_score_single_term_bmw(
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
		TpBMWFilter					 *filter,
		TpZeroTail					**zero_tail)
{
	TpTopKHeap	heap;
	int			result_count;
	TpZeroTail *tail;

	/* Initialize stats */
	if (stats)
		memset(stats, 0, sizeof(TpBMWStats));

	/* Initialize top-k heap */
	tp_topk_init(&heap, max_results, CurrentMemoryContext);

	/* Score memtable (exhaustive - no skip index) */
	score_memtable_single_term(
			&heap, memtable_src, term, idf, k1, b, avg_doc_len, stats, filter);
	if (filter != NULL)
		filter->reset(filter->state);
	tail = zero_tail_begin(index, snapshot, filter, &heap);

	/* A cache-backed source holds LWLocks; release them before segments. */
	if (memtable_src != NULL)
		tp_source_close(memtable_src);

	/* Score each segment level with BMW */
	for (uint32 level = 0; level < TP_MAX_LEVELS; level++)
	{
		uint32			   root_count;
		const BlockNumber *roots =
				tp_segment_graph_snapshot_level(snapshot, level, &root_count);

		for (uint32 root_idx = 0; root_idx < root_count; root_idx++)
		{
			TpSegmentReader *reader = tp_segment_open(index, roots[root_idx]);

			CHECK_FOR_INTERRUPTS();

			score_segment_single_term_bmw(
					&heap,
					reader,
					term,
					idf,
					k1,
					b,
					avg_doc_len,
					stats,
					filter);
			if (filter != NULL)
				filter->reset(filter->state);

			tp_segment_close(reader);
		}
	}

	/* Resolve CTIDs for segment results before extraction */
	tp_topk_resolve_ctids(&heap, index);
	*zero_tail = zero_tail_finish(tail, &heap, local_state);

	/* Extract sorted results */
	result_count = topk_extract_float4(&heap, result_ctids, result_scores);

	if (stats)
		stats->docs_in_results = result_count;

	return result_count;
}

/*
 * ------------------------------------------------------------
 * Multi-Term BMW Scoring
 * ------------------------------------------------------------
 */

/*
 * Per-term state for multi-term BMW scoring.
 *
 * `field_id` is the durable zero-based index key ordinal the term was
 * resolved against, `avg_doc_len` is that field's average document
 * length, and `weight` is the clause weight multiplying every score and
 * every upper bound derived from this term.  The unweighted single-field
 * entry points use field zero and weight 1.0.
 */
typedef struct TpTermState
{
	const char	 *term;
	TpFieldId	  field_id;
	float4		  idf;
	float4		  avg_doc_len;
	float8		  weight;
	int32		  query_freq; /* Query term frequency (for boosting) */
	bool		  required;	  /* Required by the Boolean predicate */
	const float4 *len_norms;  /* Cached normalization for this term's field */

	/* Global maximum weighted score across all blocks (for WAND pivot) */
	float8 max_score;

	/* Segment-specific state (reset per segment) */
	bool					 found; /* Term found in current segment */
	TpSegmentPostingIterator iter;	/* Iterator (contains dict_entry) */
	float4 *block_max_scores;		/* Pre-computed block max scores */
	uint32 *block_last_doc_ids;		/* Cached last_doc_id per block */
	uint32	cur_doc_id; /* Posting ID, or a pending seek lower bound */
	uint32	bound_block;
	bool	seek_pending;
} TpTermState;

/*
 * Weighted BM25 contribution of one posting for one term.
 *
 * The unweighted part is computed in float4 exactly like
 * tp_bm25_term_score() times the query frequency, and only then widened
 * and scaled by the float8 clause weight -- the same order the
 * exhaustive oracle and typed standalone scoring use, so all three agree
 * numerically per term.  A field with no populated document has no
 * defined average length and contributes zero.
 */
static inline float8
term_weighted_score(
		const TpTermState *ts, int32 tf, int32 doc_len, float4 k1, float4 b)
{
	float4 unweighted;

	if (tf <= 0 || ts->avg_doc_len <= 0.0f)
		return 0.0;

	unweighted =
			tp_bm25_term_score(ts->idf, tf, doc_len, k1, b, ts->avg_doc_len) *
			ts->query_freq;

	return (float8)unweighted * ts->weight;
}

/*
 * Legacy scans rounded every addition, including WAND bounds, to float4.
 * Narrow before heap selection, not just when extracting the final results.
 */
static inline float8
score_sum(float8 sum, float8 contribution, bool legacy_float4)
{
	return legacy_float4 ? (float8)(float4)(sum + contribution)
						 : sum + contribution;
}

/*
 * A lower TF can round above the block maximum. Allow for five float4
 * roundings on each side (numerator, denominator, division, IDF, query
 * frequency), then for the two float8 summation orders. Tiny weights can
 * make the sum subnormal, where a relative allowance alone isn't enough.
 */
static inline float8
score_bound(float8 sum, int term_count, bool legacy_float4)
{
	double roundoff = 8.0 * FLT_EPSILON + 4.0 * term_count * DBL_EPSILON;

	if (legacy_float4)
		return sum;
	return nextafter(Max(sum, DBL_MIN) / (1.0 - roundoff), INFINITY);
}

/*
 * Refresh cached doc ID from iterator state.
 */
static inline void
refresh_cur_doc_id(TpTermState *ts)
{
	if (!ts->found || ts->iter.finished)
		ts->cur_doc_id = UINT32_MAX;
	else
		ts->cur_doc_id = tp_segment_posting_iterator_current_doc_id(&ts->iter);
}

/*
 * Get current doc ID for a term, or UINT32_MAX if exhausted.
 * Uses cached value maintained by advance/seek/init functions.
 */
static inline uint32
term_current_doc_id(TpTermState *ts)
{
	return ts->cur_doc_id;
}

/*
 * Score memtable postings for multiple terms.
 * Memtable has no skip index, so we score all postings exhaustively.
 *
 * Each term reads its own field's postings, document lengths and average
 * length, and contributes its clause's weight.  A term whose weight (or
 * whose field average) is zero still registers its documents as
 * candidates with a zero contribution, exactly like the exhaustive
 * scorer.
 *
 * `filters` (may be NULL) rejects accumulated candidates before they
 * reach the heap.  Accumulation is unaffected, so a rejected document
 * costs exactly what it cost before, and no bound depends on it.
 */
static void
score_memtable_multi_term(
		TpTopKHeap		  *heap,
		TpDataSource	  *source,
		TpTermState		 **terms,
		int				   term_count,
		float4			   k1,
		float4			   b,
		bool			   legacy_float4,
		const TpFilterSet *filters,
		TpBMWStats		  *stats,
		TpBMWFilter		  *filter)
{
	HTAB   *doc_accum;
	HASHCTL hash_ctl;
	int		term_idx;

	if (!source)
		return;

	/* Create hash table for document score accumulation */
	memset(&hash_ctl, 0, sizeof(hash_ctl));
	hash_ctl.keysize   = sizeof(ItemPointerData);
	hash_ctl.entrysize = sizeof(DocumentScoreEntry);
	hash_ctl.hcxt	   = CurrentMemoryContext;
	doc_accum		   = hash_create(
			 "Memtable Doc Accum", 1024, &hash_ctl, HASH_ELEM | HASH_BLOBS);

	/* Process each term */
	for (term_idx = 0; term_idx < term_count; term_idx++)
	{
		TpTermState	  *ts = terms[term_idx];
		TpPostingData *postings;
		int			   i;

		postings = tp_source_get_postings(source, ts->field_id, ts->term);
		if (!postings || postings->count == 0)
		{
			if (postings)
				tp_source_free_postings(source, postings);
			continue;
		}

		/* Score each posting for this term */
		for (i = 0; i < postings->count; i++)
		{
			ItemPointerData	   *ctid = &postings->ctids[i];
			int32				tf	 = postings->frequencies[i];
			int32				doc_len;
			float8				term_score;
			DocumentScoreEntry *entry;
			bool				found;

			/* CHECK every 4096 postings; this loop can be very long
			 * when the memtable holds millions of postings -- gating
			 * amortizes the overhead. */
			if ((i & 0xFFF) == 0)
				CHECK_FOR_INTERRUPTS();

			/* Get document length */
			doc_len = tp_source_get_doc_length(source, ts->field_id, ctid);
			if (doc_len <= 0)
				doc_len = 1;

			/* Quantize like segments so scores do not change on spill */
			doc_len = (int32)tp_quantize_doc_length(doc_len);

			/* Compute the weighted BM25 term contribution */
			term_score = term_weighted_score(ts, tf, doc_len, k1, b);

			/* Accumulate in hash table */
			entry = (DocumentScoreEntry *)
					hash_search(doc_accum, ctid, HASH_ENTER, &found);

			if (!found)
			{
				entry->ctid		  = *ctid;
				entry->score	  = term_score;
				entry->doc_length = (float4)doc_len;
			}
			else
			{
				entry->score =
						score_sum(entry->score, term_score, legacy_float4);
			}
		}

		tp_source_free_postings(source, postings);
	}

	/* Add accumulated documents to heap */
	{
		HASH_SEQ_STATUS		seq;
		DocumentScoreEntry *entry;

		hash_seq_init(&seq, doc_accum);
		while ((entry = hash_seq_search(&seq)) != NULL)
		{
			if (stats)
				stats->memtable_docs++;

			if (!filters_accept_source(filters, &entry->ctid) ||
				(filter != NULL &&
				 !filter->memtable_matches(
						 filter->state, source, &entry->ctid)))
				continue;

			if (!tp_topk_dominated(heap, entry->score))
				tp_topk_add_resolved(heap, entry->ctid, entry->score);
		}
	}

	hash_destroy(doc_accum);
}

/*
 * Advance a term iterator to the next document.
 * Returns true if iterator is still active, false if exhausted.
 */
static bool
advance_term_iterator(TpTermState *ts)
{
	Assert(!ts->seek_pending);
	ts->iter.current_in_block++;

	if (ts->iter.current_in_block >= ts->iter.skip_entry.doc_count)
	{
		ts->iter.current_block++;
		if (ts->iter.current_block >= ts->iter.dict_entry.block_count)
		{
			ts->iter.finished = true;
			ts->cur_doc_id	  = UINT32_MAX;
			return false;
		}
		ts->iter.current_in_block = 0;
		if (!tp_segment_posting_iterator_load_block(&ts->iter))
		{
			ts->iter.finished = true;
			ts->cur_doc_id	  = UINT32_MAX;
			return false;
		}
	}
	ts->cur_doc_id = ts->iter.block_postings[ts->iter.current_in_block].doc_id;
	return true;
}

/*
 * Seek a term iterator to target doc ID using binary search on cached skip
 * data. Returns true if iterator is still active (positioned at doc >=
 * target), false if exhausted.
 *
 * Uses pre-loaded block_last_doc_ids for O(log blocks) in-memory binary
 * search, avoiding I/O during the search. Only loads the target block from
 * disk.
 *
 * Post-condition on `return true`: ts->cur_doc_id >= target_doc_id.
 *
 * Both the in-block linear scan and the binary-search-selected block can
 * exhaust without finding doc >= target if the cached skip data
 * (skip_entry.last_doc_id, block_last_doc_ids[]) is inconsistent with
 * on-disk block_postings -- a condition observed on MS MARCO under
 * concurrent-insert segment topology. In that case we keep loading
 * subsequent blocks until we find one whose linear scan succeeds, or we
 * exhaust the iterator. Without this guarantee, callers like seek_to_pivot
 * spin forever (gdb stack on the production hang showed
 * seek_to_pivot:1329 with cur_doc_id < pivot_doc_id after a `return true`
 * from this function).
 */
static bool
seek_term_to_doc(TpTermState *ts, uint32 target_doc_id)
{
	uint32 block_count;
	uint32 left, right, mid;
	uint32 target_block;

	if (!ts->found || ts->iter.finished)
		return false;
	Assert(target_doc_id >= ts->cur_doc_id);
	ts->seek_pending = false;

	/*
	 * Fast path: target is in (or before) the current block, per the
	 * cached last_doc_id. Linear-scan from current_in_block.
	 *
	 * If the cached last_doc_id is accurate, the loop below will find a
	 * doc >= target before exhausting the block. If it is *not* accurate
	 * (i.e., last_doc_id >= target but no posting in the block is >=
	 * target), the loop falls through and the block-advancing loop below
	 * picks up where we left off.
	 */
	if (target_doc_id <= ts->iter.skip_entry.last_doc_id)
	{
		while (ts->iter.current_in_block < ts->iter.skip_entry.doc_count)
		{
			uint32 doc_id =
					ts->iter.block_postings[ts->iter.current_in_block].doc_id;
			if (doc_id >= target_doc_id)
			{
				ts->cur_doc_id = doc_id;
				return true;
			}
			ts->iter.current_in_block++;
		}
		/* Fall through: advance past current block. */
	}
	else
	{
		/*
		 * Target is past current block's cached last_doc_id. Binary
		 * search the per-term skip cache to find the first block whose
		 * last_doc_id >= target.
		 */
		block_count = ts->iter.dict_entry.block_count;
		left		= ts->iter.current_block + 1;
		right		= left;
		if (left < block_count && ts->block_last_doc_ids[left] < target_doc_id)
			right = block_count - 1;

		while (left < right)
		{
			mid = left + (right - left) / 2;
			if (ts->block_last_doc_ids[mid] < target_doc_id)
				left = mid + 1;
			else
				right = mid;
		}
		target_block = left;

		if (target_block >= block_count)
		{
			ts->iter.finished = true;
			ts->cur_doc_id	  = UINT32_MAX;
			return false;
		}

		/* Position at the start of the binary-search-selected block. */
		ts->iter.current_block	  = target_block;
		ts->iter.current_in_block = 0;
		if (!tp_segment_posting_iterator_load_block(&ts->iter))
		{
			ts->iter.finished = true;
			ts->cur_doc_id	  = UINT32_MAX;
			return false;
		}
	}

	/*
	 * Block-advancing scan loop. Keep loading subsequent blocks until
	 * we find a posting >= target_doc_id or exhaust the iterator.
	 *
	 * This loop is the durable post-condition guarantor: it terminates
	 * only by finding doc >= target (and returning true) or by
	 * exhausting all blocks (and returning false). It does not rely on
	 * cached skip data being consistent with block_postings -- if a
	 * block's actual postings are all < target despite a cached
	 * last_doc_id >= target, we simply move on to the next block.
	 *
	 * Termination: each iteration of the outer loop strictly increments
	 * current_block, bounded by dict_entry.block_count. The inner
	 * while-loop scans a single block, bounded by skip_entry.doc_count.
	 */
	for (;;)
	{
		/*
		 * Cancelability: each iteration of the outer loop calls
		 * tp_segment_posting_iterator_load_block, which performs disk
		 * I/O and possibly block decompression. Under the cache-
		 * inconsistency scenario this function defends against, the
		 * loop can iterate across many blocks. Without this CHECK,
		 * statement_timeout / pg_cancel_backend cannot abort the
		 * scan, and seek_to_pivot's CHECK_FOR_INTERRUPTS one level up
		 * never fires because we never return from this function.
		 */
		CHECK_FOR_INTERRUPTS();

		while (ts->iter.current_in_block < ts->iter.skip_entry.doc_count)
		{
			uint32 doc_id =
					ts->iter.block_postings[ts->iter.current_in_block].doc_id;
			if (doc_id >= target_doc_id)
			{
				ts->cur_doc_id = doc_id;
				return true;
			}
			ts->iter.current_in_block++;
		}

		ts->iter.current_block++;
		if (ts->iter.current_block >= ts->iter.dict_entry.block_count)
		{
			ts->iter.finished = true;
			ts->cur_doc_id	  = UINT32_MAX;
			return false;
		}
		ts->iter.current_in_block = 0;
		if (!tp_segment_posting_iterator_load_block(&ts->iter))
		{
			ts->iter.finished = true;
			ts->cur_doc_id	  = UINT32_MAX;
			return false;
		}
	}
}

/*
 * Initialize term states for a segment.
 * Returns count of active iterators (terms found in segment).
 * Terms array is sorted by doc ID after initialization.  Iterators copy
 * their blocks rather than each retaining a buffer lock, bounding the locks
 * held by queries whose clause count is not limited by distinct lexemes.
 */
static int
init_segment_term_states(
		TpTermState	   **terms,
		int				 term_count,
		TpSegmentReader *reader,
		float4			 k1,
		float4			 b)
{
	int active_count = 0;
	int term_idx;

	for (term_idx = 0; term_idx < term_count; term_idx++)
	{
		TpTermState *ts = terms[term_idx];

		ts->found			   = false;
		ts->max_score		   = 0.0;
		ts->cur_doc_id		   = UINT32_MAX;
		ts->block_max_scores   = NULL;
		ts->block_last_doc_ids = NULL;
		ts->bound_block		   = 0;
		ts->seek_pending	   = false;

		if (!tp_segment_posting_iterator_init_field(
					&ts->iter, reader, ts->field_id, ts->term))
			continue;

		ts->found			= true;
		ts->iter.force_copy = true;

		/* Pre-load skip entries for BMW threshold checks and fast seeking */
		if (ts->iter.dict_entry.block_count > 0)
		{
			uint32		 block_idx;
			uint32		 block_count = ts->iter.dict_entry.block_count;
			TpSkipEntry *skip_cache;
			float4		 best_block_max = 0.0f;

			ts->block_max_scores   = palloc(block_count * sizeof(float4));
			ts->block_last_doc_ids = palloc(block_count * sizeof(uint32));

			/* Allocate and populate skip entry cache for the iterator */
			skip_cache = palloc(block_count * sizeof(TpSkipEntry));

			for (block_idx = 0; block_idx < block_count; block_idx++)
			{
				tp_segment_read_skip_entry(
						reader,
						ts->iter.dict_entry.skip_index_offset,
						block_idx,
						&skip_cache[block_idx]);
				ts->block_max_scores[block_idx] = tp_compute_block_max_score(
						&skip_cache[block_idx],
						ts->idf,
						k1,
						b,
						ts->avg_doc_len);
				ts->block_last_doc_ids[block_idx] =
						skip_cache[block_idx].last_doc_id;

				if (ts->block_max_scores[block_idx] > best_block_max)
					best_block_max = ts->block_max_scores[block_idx];
			}

			/*
			 * Weight the global upper bound exactly like the exact
			 * scores are weighted, so it stays an upper bound and WAND
			 * pruning stays exact.  A zero weight bounds to zero.
			 */
			ts->max_score = (float8)(best_block_max * ts->query_freq) *
							ts->weight;

			/* Set caches on iterator for load_block to use */
			ts->iter.cached_skip_entries  = skip_cache;
			ts->iter.compressed_buf_cache = palloc(
					TP_MAX_COMPRESSED_BLOCK_SIZE);
		}

		if (tp_segment_posting_iterator_load_block(&ts->iter))
		{
			refresh_cur_doc_id(ts);
			active_count++;
		}
	}

	return active_count;
}

/*
 * Free term state resources for a segment.
 */
static void
cleanup_segment_term_states(TpTermState **terms, int term_count)
{
	int term_idx;

	for (term_idx = 0; term_idx < term_count; term_idx++)
	{
		TpTermState *ts = terms[term_idx];

		/*
		 * Free BMW-owned caches before iterator_free (which NULLs
		 * the borrowed pointers but doesn't free them).
		 */
		if (ts->iter.cached_skip_entries)
			pfree(ts->iter.cached_skip_entries);
		if (ts->iter.compressed_buf_cache)
			pfree(ts->iter.compressed_buf_cache);

		if (ts->found)
			tp_segment_posting_iterator_free(&ts->iter);
		if (ts->block_max_scores)
			pfree(ts->block_max_scores);
		if (ts->block_last_doc_ids)
			pfree(ts->block_last_doc_ids);
	}
}

/*
 * Compare terms by current doc_id for initial sort.
 * Exhausted terms (UINT32_MAX) sort to the end.
 */
static int
compare_term_doc_id(const void *a, const void *b)
{
	TpTermState *const *pa = (TpTermState *const *)a;
	TpTermState *const *pb = (TpTermState *const *)b;
	uint32				da = term_current_doc_id(*pa);
	uint32				db = term_current_doc_id(*pb);

	if (da < db)
		return -1;
	if (da > db)
		return 1;
	return 0;
}

/*
 * Sort term states by current doc_id.
 * Used once after init_segment_term_states.
 */
static void
sort_terms_by_doc_id(TpTermState **terms, int term_count)
{
	qsort(terms, term_count, sizeof(TpTermState *), compare_term_doc_id);
}

/*
 * Restore sorted order after term at position 'ord' advanced.
 * The term's doc_id increased, so it may need to move right.
 * Uses linear insertion -- O(1) typical, O(T) worst case.
 */
static void
restore_ordering(TpTermState **terms, int term_count, int ord)
{
	TpTermState *tmp;
	uint32		 doc_id = term_current_doc_id(terms[ord]);
	int			 i;

	for (i = ord + 1; i < term_count; i++)
	{
		if (term_current_doc_id(terms[i]) >= doc_id)
			break;
	}

	/* Term needs to move from ord to i-1 */
	if (i > ord + 1)
	{
		tmp = terms[ord];
		memmove(&terms[ord],
				&terms[ord + 1],
				(i - ord - 1) * sizeof(TpTermState *));
		terms[i - 1] = tmp;
	}
}

/*
 * WAND pivot selection.
 *
 * Given terms sorted by current doc_id, walk from lowest doc_id
 * accumulating each term's max_score. When the sum exceeds
 * threshold, we've found the pivot.
 *
 * Returns true if a pivot was found, false if no term combination
 * can beat threshold. Sets *pivot_len_out to the number of terms
 * participating (terms[0..pivot_len-1]) and *pivot_doc_id_out to
 * the pivot document.
 *
 * The typed scorer includes equal bounds so CTID ties remain exact; the
 * legacy scorer keeps strict comparisons.
 */
static bool
find_wand_pivot(
		TpTermState **terms,
		int			  term_count,
		int			  required_count,
		float8		  threshold,
		bool		  legacy_float4,
		int			 *pivot_len_out,
		uint32		 *pivot_doc_id_out)
{
	float8 accumulated = 0.0;
	int	   i;

	for (i = 0; i < term_count; i++)
	{
		uint32 doc_id = term_current_doc_id(terms[i]);
		if (doc_id == UINT32_MAX)
			break; /* No more active terms */

		accumulated =
				score_sum(accumulated, terms[i]->max_score, legacy_float4);
		if (terms[i]->required)
			required_count--;
		if (required_count == 0 &&
			(!legacy_float4
					 ? (score_bound(accumulated, term_count, legacy_float4) >=
						threshold)
					 : (score_bound(accumulated, term_count, legacy_float4) >
						threshold)))
		{
			/*
			 * Found pivot: terms[i] is the pivot term.
			 * Include any subsequent terms at the same doc_id.
			 */
			uint32 pivot_doc = doc_id;
			int	   pivot_len = i + 1;

			while (pivot_len < term_count &&
				   term_current_doc_id(terms[pivot_len]) == pivot_doc)
				pivot_len++;

			*pivot_len_out	  = pivot_len;
			*pivot_doc_id_out = pivot_doc;
			return true;
		}
	}

	return false; /* Can't beat threshold */
}

static uint32
shallow_seek_block(TpTermState *ts, uint32 target)
{
	uint32 left	 = Max(ts->bound_block, ts->iter.current_block);
	uint32 right = ts->iter.dict_entry.block_count;

	if (left < right && ts->block_last_doc_ids[left] >= target)
		return ts->bound_block = left;
	if (left < right)
		left++;
	while (left < right)
	{
		uint32 mid = left + (right - left) / 2;
		if (ts->block_last_doc_ids[mid] < target)
			left = mid + 1;
		else
			right = mid;
	}
	ts->bound_block = left;
	return left;
}

/*
 * Bound the complete weighted score over [pivot_doc_id, min_block_end]
 * before loading postings. Every term, including non-pivot terms (#365),
 * has a cached block covering that range, or starts beyond it. WAND already
 * excluded documents before the pivot.
 *
 * A rejected range advances every term's lower bound past its end. Posting
 * iterators catch up only when a competitive pivot needs them. Advancing
 * the earliest-ending block guarantees progress (#355).
 */
static bool
shallow_skip(
		TpTermState **terms,
		int			  term_count,
		int			  pivot_len,
		uint32		  pivot_doc_id,
		float8		  threshold,
		bool		  legacy_float4,
		int			 *active_count,
		uint32		 *bound_end,
		float8		 *bound_score,
		TpBMWStats	 *stats)
{
	uint32 min_block_end = UINT32_MAX;
	uint32 range_end	 = pivot_len < *active_count
								 ? term_current_doc_id(terms[pivot_len]) - 1
								 : UINT32_MAX;
	float8 upper_bound	 = 0.0;
	float8 loaded_bound	 = 0.0;
	uint32 loaded_end	 = UINT32_MAX;
	bool   exhausted	 = false;
	int	   i;

	if (threshold <= 0.0 || term_count * FLT_EPSILON >= 0.5)
		return false;
	min_block_end = range_end;

	/* Loaded pivot blocks may already prove that no shallow skip is useful. */
	for (i = 0; i < pivot_len; i++)
	{
		TpTermState *ts = terms[i];
		if (ts->block_max_scores == NULL)
			return false;
		if (ts->iter.skip_entry.last_doc_id < pivot_doc_id)
			continue;
		loaded_bound = score_sum(
				loaded_bound,
				(float8)(ts->block_max_scores[ts->iter.current_block] *
						 ts->query_freq) *
						ts->weight,
				legacy_float4);
		loaded_end = Min(loaded_end, ts->iter.skip_entry.last_doc_id);
		if (!legacy_float4
					? score_bound(loaded_bound, term_count, false) >= threshold
					: loaded_bound >= threshold)
		{
			*bound_end = Min(loaded_end, range_end);
			*bound_score =
					score_bound(loaded_bound, term_count, legacy_float4);
			return false;
		}
	}

	for (i = 0; i < pivot_len; i++)
	{
		TpTermState *ts = terms[i];
		uint32		 block;

		if (!ts->found || ts->iter.finished)
			continue;
		if (term_current_doc_id(ts) > range_end)
			continue;
		if (ts->block_last_doc_ids == NULL || ts->block_max_scores == NULL)
			return false;
		block = shallow_seek_block(
				ts, Max(pivot_doc_id, term_current_doc_id(ts)));
		if (block >= ts->iter.dict_entry.block_count)
		{
			ts->iter.finished = true;
			ts->seek_pending  = false;
			ts->cur_doc_id	  = UINT32_MAX;
			(*active_count)--;
			restore_ordering(terms, term_count, i);
			return true;
		}
		if (ts->block_last_doc_ids[block] < min_block_end)
			min_block_end = ts->block_last_doc_ids[block];
	}

	if (min_block_end == UINT32_MAX)
		return false;
	for (i = 0; i < pivot_len; i++)
	{
		TpTermState *ts = terms[i];
		if (!ts->found || ts->iter.finished ||
			term_current_doc_id(ts) > min_block_end)
			continue;
		upper_bound = score_sum(
				upper_bound,
				(float8)(ts->block_max_scores[ts->bound_block] *
						 ts->query_freq) *
						ts->weight,
				legacy_float4);
	}
	/* Allow roundoff and retain equal scores for the CTID tie-break. */
	upper_bound	 = legacy_float4
						 ? upper_bound * (1.0 + 2.0 * term_count * FLT_EPSILON)
						 : score_bound(upper_bound, term_count, false);
	*bound_end	 = min_block_end;
	*bound_score = upper_bound;
	if (upper_bound >= threshold)
		return false;

	for (i = 0;
		 i < term_count && term_current_doc_id(terms[i]) <= min_block_end;
		 i++)
	{
		TpTermState *ts = terms[i];
		if (ts->bound_block + 1 >= ts->iter.dict_entry.block_count &&
			ts->block_last_doc_ids[ts->bound_block] <= min_block_end)
		{
			ts->iter.finished = true;
			ts->seek_pending  = false;
			ts->cur_doc_id	  = UINT32_MAX;
			(*active_count)--;
			exhausted = true;
		}
		else
		{
			ts->cur_doc_id	 = min_block_end + 1;
			ts->seek_pending = true;
		}
	}
	if (stats != NULL)
		stats->blocks_skipped++;
	if (exhausted)
		sort_terms_by_doc_id(terms, term_count);
	return true;
}

/*
 * Seek pre-pivot terms to pivot_doc_id.
 * Returns true if all terms are still active, false if a term
 * was exhausted (caller should re-pivot).
 */
static bool
seek_to_pivot(
		TpTermState **terms,
		int			  term_count,
		int			  pivot_len,
		uint32		  pivot_doc_id,
		int			 *active_count)
{
	int i;

	for (i = 0; i < pivot_len; i++)
	{
		uint32 doc_id;

		/*
		 * Cancelability: the for loop's `i--; continue;` re-entry
		 * pattern, combined with restore_ordering rotating terms
		 * through slot `i`, was the gdb-observed spin site for the
		 * MS MARCO bucket-8 hang. The underlying cause (seek_term_to_doc
		 * returning true without advancing past target) is now fixed at
		 * the source, but keep this CHECK so any future regression in
		 * BMW invariants is interruptible from SQL rather than
		 * requiring SIGKILL. (The outer WAND loop's CFI is too coarse:
		 * if seek_to_pivot fails to terminate it never returns there.)
		 */
		CHECK_FOR_INTERRUPTS();

		doc_id = term_current_doc_id(terms[i]);

		if (doc_id == UINT32_MAX)
		{
			(*active_count)--;
			return false;
		}

		if (doc_id < pivot_doc_id ||
			(doc_id == pivot_doc_id && terms[i]->seek_pending))
		{
			if (!seek_term_to_doc(terms[i], pivot_doc_id))
			{
				(*active_count)--;
				restore_ordering(terms, term_count, i);
				return false;
			}
			restore_ordering(terms, term_count, i);
			i--; /* Re-check: a new term slid into position i */
			continue;
		}
	}

	return true;
}

/*
 * Verify all pivot terms are aligned at pivot_doc_id.
 * Seeks may have overshot; if any term is past pivot, return false
 * so the caller can re-pivot.
 */
static bool
verify_pivot_alignment(TpTermState **terms, int pivot_len, uint32 pivot_doc_id)
{
	int i;

	for (i = 0; i < pivot_len; i++)
	{
		if (term_current_doc_id(terms[i]) != pivot_doc_id)
			return false;
	}
	return true;
}

/*
 * Score pivot document by accumulating BM25 contributions from
 * all confirmed pivot terms.
 *
 * Only called after verify_pivot_alignment confirms all pivot
 * terms are positioned at pivot_doc_id, so each term's current
 * posting is guaranteed to be the pivot document.
 */
static float8
score_pivot_document(
		TpTermState **terms,
		int			  pivot_len,
		uint32		  pivot_doc_id,
		float4		  k1,
		bool		  legacy_float4)
{
	float8 doc_score = 0.0;
	int	   i;

	for (i = 0; i < pivot_len; i++)
	{
		TpTermState	   *ts = terms[i];
		TpBlockPosting *bp;

		if (!ts->found || ts->iter.finished ||
			term_current_doc_id(ts) != pivot_doc_id)
			continue;

		bp = &ts->iter.block_postings[ts->iter.current_in_block];
		if (ts->len_norms == NULL)
			continue;
		doc_score = score_sum(
				doc_score,
				(float8)(compute_bm25_score_from_norm(
								 ts->idf,
								 bp->frequency,
								 ts->len_norms[bp->fieldnorm],
								 k1) *
						 ts->query_freq) *
						ts->weight,
				legacy_float4);
	}

	return doc_score;
}

/*
 * Insert one live segment document into the top-K heap.
 *
 * `exact_ties` resolves the document's CTID from the still-open reader
 * so every heap comparison (and the final sort) can use the only
 * ordering that is valid across sources.  A document whose CTID does
 * not resolve has no heap identity and cannot be a result, exactly like
 * in the exhaustive scorer.  Without `exact_ties` the entry keeps the
 * classic deferred resolution.
 */
static void
topk_add_segment_doc(
		TpTopKHeap		*heap,
		TpSegmentReader *reader,
		uint32			 doc_id,
		float8			 score,
		bool			 exact_ties)
{
	if (exact_ties)
	{
		ItemPointerData ctid;

		tp_segment_lookup_ctid(reader, doc_id, &ctid);
		if (!ItemPointerIsValid(&ctid))
			return;

		tp_topk_add_resolved(heap, ctid, score);
	}
	else
	{
		tp_topk_add_segment(heap, reader->root_block, doc_id, score);
	}
}

/*
 * Score segment postings for multiple terms using WAND traversal.
 *
 * Classic WAND: terms are sorted by current doc_id. We walk from
 * lowest doc_id, accumulating max_scores until the threshold is
 * exceeded to find the "pivot" document. This skips large doc_id
 * ranges that can't contribute to top-k results.
 *
 * Shallow block bounds reject noncompetitive intervals before seeking
 * the real posting iterators to the pivot.
 *
 * Every multi-term path resolves CTIDs before insertion, so segment order
 * cannot change an equal-score winner. The typed path additionally uses
 * inclusive bounds, making its order exact on (score DESC, CTID ASC).
 *
 * When `scored_docs` is non-NULL, every live pivot document this pass
 * scores is recorded there (keyed by segment-local doc ID), so a
 * following zero-contribution candidate pass can skip documents that
 * already carry a score.
 *
 * `filters` (may be NULL) rejects scored documents before they reach
 * the heap.  Rejected documents are still recorded in `scored_docs`:
 * they are not candidates for the zero-contribution pass either.  No
 * upper bound, pivot decision or block skip consults the filters, so
 * pruning is exactly what it would be without them.
 */
static void
score_segment_multi_term_bmw(
		TpTopKHeap		  *heap,
		TpSegmentReader	  *reader,
		TpTermState		 **terms,
		int				   term_count,
		float4			   k1,
		float4			   b,
		bool			   legacy_float4,
		HTAB			  *scored_docs,
		const TpFilterSet *filters,
		TpBMWStats		  *stats,
		TpBMWFilter		  *filter)
{
	int	   active_count;
	int	   required_count	   = 0;
	uint32 shallow_bound_end   = 0;
	float8 shallow_bound_score = 0.0;
	bool   drive_candidates	  = filter != NULL && filter->segment_next != NULL;
	TpTermState **query_order = terms;

	for (int i = 0; i < term_count; i++)
		required_count += terms[i]->required;

	if (drive_candidates)
	{
		uint32 candidate;
		drive_candidates = filter->segment_next(
				filter->state, reader, 0, &candidate, true);
		if (drive_candidates && candidate == UINT32_MAX)
			return;
	}

	active_count = init_segment_term_states(terms, term_count, reader, k1, b);

	if (active_count == 0)
	{
		cleanup_segment_term_states(terms, term_count);
		return;
	}

	/* Keep typed contributions in query order while WAND reorders pointers. */
	if (!legacy_float4)
	{
		terms = palloc_array(TpTermState *, term_count);
		memcpy(terms, query_order, sizeof(*terms) * term_count);
	}

	/* Sort terms by current doc_id for WAND traversal */
	sort_terms_by_doc_id(terms, term_count);

	/* WAND main loop */
	while (active_count > 0)
	{
		int	   pivot_len;
		uint32 pivot_doc_id;
		float8 threshold;
		float8 doc_score;
		int	   i;

		CHECK_FOR_INTERRUPTS();

		if (drive_candidates)
		{
			uint32 minimum = term_current_doc_id(terms[0]);
			uint32 candidate;
			if (!filter->segment_next(
						filter->state, reader, minimum, &candidate, true))
				drive_candidates = false;
			else if (candidate == UINT32_MAX)
				break;
			else if (candidate > minimum)
			{
				for (i = 0; i < term_count; i++)
				{
					if (term_current_doc_id(terms[i]) < candidate)
					{
						if (!seek_term_to_doc(terms[i], candidate))
							active_count--;
						if (stats)
							stats->seeks_performed++;
					}
				}
				sort_terms_by_doc_id(terms, term_count);
				continue;
			}
		}

		threshold = tp_topk_threshold(heap);

		/* Step 1: Find WAND pivot */
		if (!find_wand_pivot(
					terms,
					term_count,
					required_count,
					threshold,
					legacy_float4,
					&pivot_len,
					&pivot_doc_id))
			break; /* No term combination can beat threshold */

		/*
		 * Defer redundant pruning checks within a competitive block range.
		 * This cache only bypasses pruning; it never rejects a document.
		 */
		if (threshold > 0.0 &&
			(pivot_doc_id > shallow_bound_end ||
			 threshold > shallow_bound_score) &&
			shallow_skip(
					terms,
					term_count,
					pivot_len,
					pivot_doc_id,
					threshold,
					legacy_float4,
					&active_count,
					&shallow_bound_end,
					&shallow_bound_score,
					stats))
			continue;

		/* Step 2: Seek pre-pivot terms to pivot_doc_id */
		if (!seek_to_pivot(
					terms, term_count, pivot_len, pivot_doc_id, &active_count))
			continue; /* Re-pivot with updated positions */

		/* A required term may have sought beyond the proposed pivot. */
		if (!verify_pivot_alignment(terms, pivot_len, pivot_doc_id))
			continue; /* Re-pivot with new positions */

		if (stats)
			stats->blocks_scanned++;

		/* Skip dead docs */
		if (!tp_segment_is_alive(reader, pivot_doc_id))
		{
			if (stats)
				stats->dead_docs_skipped++;
		}
		else
		{
			/* Step 5: Score the pivot document */
			doc_score = score_pivot_document(
					legacy_float4 ? terms : query_order,
					legacy_float4 ? pivot_len : term_count,
					pivot_doc_id,
					k1,
					legacy_float4);

			if ((!legacy_float4 || doc_score > 0.0f) &&
				!tp_topk_dominated(heap, doc_score) &&
				filters_accept_segment(filters, pivot_doc_id) &&
				(filter == NULL ||
				 filter->segment_matches(filter->state, reader, pivot_doc_id)))
				topk_add_segment_doc(
						heap, reader, pivot_doc_id, doc_score, true);

			/*
			 * Record the document even when it lost the threshold
			 * comparison: a zero-contribution candidate pass must not
			 * re-add it with score zero.
			 */
			if (scored_docs != NULL)
				hash_search(scored_docs, &pivot_doc_id, HASH_ENTER, NULL);

			if (stats)
				stats->segment_docs_scored++;
		}

		/*
		 * Step 6: Advance all pivot terms past pivot_doc_id.
		 * Iterate backward so restore_ordering shifts don't
		 * skip any terms.
		 */
		for (i = pivot_len - 1; i >= 0; i--)
		{
			if (term_current_doc_id(terms[i]) == pivot_doc_id)
			{
				if (!advance_term_iterator(terms[i]))
					active_count--;
				restore_ordering(terms, term_count, i);
			}
		}
	}

	cleanup_segment_term_states(terms, term_count);
	if (!legacy_float4)
		pfree(terms);
}

/*
 * Score documents using multi-term Block-Max WAND.
 */
int
tp_score_multi_term_bmw(
		TpLocalIndexState			 *local_state,
		Relation					  index,
		const TpSegmentGraphSnapshot *snapshot,
		TpDataSource				 *memtable_src,
		char						**query_terms,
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
		TpBMWFilter					 *filter,
		TpZeroTail					**zero_tail)
{
	TpTopKHeap	  heap;
	TpZeroTail	 *tail;
	TpTermState **terms;
	float4		  len_norms[lengthof(FIELDNORM_DECODE_TABLE)];
	int			  result_count;
	int			  i;

	/* Initialize stats */
	if (stats)
		memset(stats, 0, sizeof(TpBMWStats));

	/* Initialize top-k heap */
	tp_topk_init(&heap, max_results, CurrentMemoryContext);
	fill_len_norms(len_norms, b, avg_doc_len);

	/*
	 * Initialize term states.  An unweighted scan addresses key ordinal
	 * zero with weight 1.0. Shared scorers also round every addition to
	 * float4 to preserve pre-multi-field accumulation and selection.
	 */
	terms = palloc(term_count * sizeof(TpTermState *));
	for (i = 0; i < term_count; i++)
	{
		terms[i]			  = palloc(sizeof(TpTermState));
		terms[i]->term		  = query_terms[i];
		terms[i]->field_id	  = 0;
		terms[i]->idf		  = idfs[i];
		terms[i]->avg_doc_len = avg_doc_len;
		terms[i]->weight	  = 1.0;
		terms[i]->query_freq  = query_freqs[i];
		terms[i]->required	  = false;
		terms[i]->len_norms	  = len_norms;
		if (filter != NULL)
		{
			for (int j = 0; j < filter->term_count; j++)
			{
				if (filter->required[j] &&
					strcmp(query_terms[i], filter->terms[j]) == 0)
				{
					terms[i]->required = true;
					break;
				}
			}
		}
	}

	/* Score memtable (exhaustive - no skip index) */
	score_memtable_multi_term(
			&heap,
			memtable_src,
			terms,
			term_count,
			k1,
			b,
			true,
			NULL,
			stats,
			filter);
	if (filter != NULL)
		filter->reset(filter->state);
	tail = zero_tail_begin(index, snapshot, filter, &heap);

	/* A cache-backed source holds LWLocks; release them before segments. */
	if (memtable_src != NULL)
		tp_source_close(memtable_src);

	/* Score each segment with block-based BMW */
	for (uint32 level = 0; level < TP_MAX_LEVELS; level++)
	{
		uint32			   root_count;
		const BlockNumber *roots =
				tp_segment_graph_snapshot_level(snapshot, level, &root_count);

		for (uint32 root_idx = 0; root_idx < root_count; root_idx++)
		{
			TpSegmentReader *reader = tp_segment_open(index, roots[root_idx]);

			CHECK_FOR_INTERRUPTS();

			score_segment_multi_term_bmw(
					&heap,
					reader,
					terms,
					term_count,
					k1,
					b,
					true,
					NULL,
					NULL,
					stats,
					filter);
			if (filter != NULL)
				filter->reset(filter->state);

			tp_segment_close(reader);
		}
	}

	for (i = 0; i < term_count; i++)
		pfree(terms[i]);
	pfree(terms);

	/* Resolve CTIDs for segment results before extraction */
	tp_topk_resolve_ctids(&heap, index);
	*zero_tail = zero_tail_finish(tail, &heap, local_state);

	/* Extract sorted results */
	result_count = topk_extract_float4(&heap, result_ctids, result_scores);

	if (stats)
		stats->docs_in_results = result_count;

	return result_count;
}

/*
 * ------------------------------------------------------------
 * Optimized field-aware weighted scoring
 * ------------------------------------------------------------
 *
 * Same answer as the exhaustive scorer in bm25.c restricted to the
 * documents every Boolean filter accepts, plus the filter-only documents
 * at score 0 (see bmw.h), with less work: WAND pivots and block-max
 * bounds prune documents that cannot enter the top-K.  Every bound is
 * scaled by the same clause weight as the exact score, so it stays an
 * upper bound and the pruning stays exact.
 */

/*
 * Register a zero-contribution clause's documents as score-zero
 * candidates.
 *
 * A clause whose weight is zero (or whose field never populated a
 * document, leaving its average length undefined) contributes exactly
 * nothing, so it cannot drive a WAND pivot -- yet its documents are
 * still part of the candidate union.  This pass walks those postings
 * directly and inserts the documents the scoring pass did not already
 * score, which `scored_docs` records.
 *
 * The caller runs this whenever the heap threshold is still zero, which
 * is exactly the condition under which the scoring pass pruned nothing
 * and a score-zero candidate can still take a slot (either because the
 * heap has room, or because it can evict an equal-scoring entry with a
 * higher CTID).
 *
 * `filters` (may be NULL) rejects candidates before they reach the
 * heap, exactly like in the scoring pass.
 */
static void
fill_segment_zero_candidates(
		TpTopKHeap		  *heap,
		TpSegmentReader	  *reader,
		TpTermState		 **terms,
		int				   term_count,
		HTAB			  *scored_docs,
		const TpFilterSet *filters)
{
	int i;

	for (i = 0; i < term_count; i++)
	{
		TpTermState				*ts = terms[i];
		TpSegmentPostingIterator iter;
		TpSegmentPosting		*posting;
		uint32					 visited = 0;

		if (!tp_segment_posting_iterator_init_field(
					&iter, reader, ts->field_id, ts->term))
			continue;
		/* The lookups below read pages; hold no block lock. */
		iter.force_copy = true;

		while (tp_segment_posting_iterator_next(&iter, &posting))
		{
			uint32 doc_id = posting->doc_id;
			bool   found;

			if ((++visited & 0xFFF) == 0)
				CHECK_FOR_INTERRUPTS();

			/* Documents removed by VACUUM never become candidates. */
			if (!tp_segment_is_alive(reader, doc_id))
				continue;

			hash_search(scored_docs, &doc_id, HASH_ENTER, &found);
			if (found)
				continue; /* already scored, or already a candidate */

			if (!filters_accept_segment(filters, doc_id))
				continue;

			if (!tp_topk_dominated(heap, 0.0))
				topk_add_segment_doc(heap, reader, doc_id, 0.0, true);
		}

		tp_segment_posting_iterator_free(&iter);
	}
}

/*
 * Record every CTID currently in the top-K heap.
 *
 * The Boolean tail must not offer a document the ranked pass already
 * placed, which would duplicate it in the result.  Every weighted-path
 * heap entry carries a resolved CTID, so one snapshot covers memtable
 * and segment entries alike.
 */
static HTAB *
collect_heap_ctids(TpTopKHeap *heap)
{
	HASHCTL hash_ctl;
	HTAB   *seen;

	memset(&hash_ctl, 0, sizeof(hash_ctl));
	hash_ctl.keysize   = sizeof(ItemPointerData);
	hash_ctl.entrysize = sizeof(ItemPointerData);
	hash_ctl.hcxt	   = CurrentMemoryContext;
	seen			   = hash_create(
			  "BMW Boolean Tail Seen",
			  Max(heap->size, 1),
			  &hash_ctl,
			  HASH_ELEM | HASH_BLOBS | HASH_CONTEXT);

	for (int i = 0; i < heap->size; i++)
	{
		if (ItemPointerIsValid(&heap->ctids[i]))
			hash_search(seen, &heap->ctids[i], HASH_ENTER, NULL);
	}

	return seen;
}

/* Index of the filter with the cheapest candidate stream in `set`. */
static int
cheapest_filter(const TpFilterSet *set, bool segment)
{
	int	   best		 = 0;
	uint64 best_cost = 0;

	for (int i = 0; i < set->count; i++)
	{
		uint64 cost =
				segment ? tp_boolean_filter_segment_estimate(set->filters[i])
						: tp_boolean_filter_source_estimate(set->filters[i]);

		if (i == 0 || cost < best_cost)
		{
			best	  = i;
			best_cost = cost;
		}
	}

	return best;
}

/*
 * Add the exact zero-score Boolean tail.
 *
 * A document can satisfy every filter and still carry no ranked
 * contribution -- no ranked term at all, or only zero-weight ones.  Such
 * a document scores exactly 0.0 and belongs in the result whenever the
 * ranked pass did not already fill the heap with positive scores.
 *
 * The intersection is enumerated per source from the cheapest filter's
 * own candidate stream and verified against every filter, which is the
 * same drive-the-smallest-stream strategy the Boolean-only scan uses.
 * Every filter requires at least one term match (enforced at filter
 * creation), so its stream is a superset of its matches and the
 * enumeration is complete.
 *
 * The caller runs this only while the heap threshold is 0.0.  That is
 * precisely when a zero-score row can still take a slot: with a
 * positive threshold every score-zero document is dominated.  It is
 * also what makes the pass exact -- while the threshold is zero nothing
 * was pruned, so `seen` really does hold every already-placed document.
 */
static void
fill_boolean_tail(
		TpTopKHeap					 *heap,
		Relation					  index,
		TpDataSource				 *memtable_source,
		const TpSegmentGraphSnapshot *snapshot,
		const TpFilterSet			 *filters)
{
	HTAB  *seen = collect_heap_ctids(heap);
	uint32 root;

	if (memtable_source != NULL)
	{
		int				driver = cheapest_filter(filters, false);
		ItemPointerData ctid;

		tp_boolean_filter_source_rescan(filters->filters[driver]);
		while (tp_boolean_filter_source_next(filters->filters[driver], &ctid))
		{
			bool found;

			CHECK_FOR_INTERRUPTS();

			if (!filters_accept_source(filters, &ctid))
				continue;

			hash_search(seen, &ctid, HASH_ENTER, &found);
			if (found)
				continue;

			if (!tp_topk_dominated(heap, 0.0))
				tp_topk_add_resolved(heap, ctid, 0.0);
		}
	}

	for (root = 0; root < snapshot->root_count; root++)
	{
		TpSegmentReader *reader;
		int				 driver;
		uint32			 doc_id;

		CHECK_FOR_INTERRUPTS();

		reader = tp_segment_open(index, snapshot->roots[root]);
		if (reader == NULL)
			break;

		tp_segment_enable_ctid_lookup_cache(reader);
		for (int i = 0; i < filters->count; i++)
			tp_boolean_filter_open_segment(filters->filters[i], reader);

		driver = cheapest_filter(filters, true);
		while (tp_boolean_filter_segment_next(
				filters->filters[driver], &doc_id))
		{
			ItemPointerData ctid;
			bool			found;

			CHECK_FOR_INTERRUPTS();

			if (!tp_segment_is_alive(reader, doc_id))
				continue;

			if (!filters_accept_segment(filters, doc_id))
				continue;

			tp_segment_lookup_ctid(reader, doc_id, &ctid);
			if (!ItemPointerIsValid(&ctid))
				continue;

			hash_search(seen, &ctid, HASH_ENTER, &found);
			if (found)
				continue;

			if (!tp_topk_dominated(heap, 0.0))
				tp_topk_add_resolved(heap, ctid, 0.0);
		}

		for (int i = 0; i < filters->count; i++)
			tp_boolean_filter_close_segment(filters->filters[i]);

		tp_segment_close(reader);
	}

	hash_destroy(seen);
}

static int
score_filtered_bmw(
		TpLocalIndexState			 *local_state,
		Relation					  index,
		const TpSegmentGraphSnapshot *snapshot,
		TpDataSource				 *memtable_source,
		const TpSearchQuery			 *query,
		int							  max_results,
		ItemPointer					  result_ctids,
		float8						 *result_scores)
{
	const TpScoringQuery	  *ranking;
	TpTopKHeap				   heap;
	const TpIndexMetaPageData *metap;
	float4					   avg_doc_lens[INDEX_MAX_KEYS];
	float4					  *field_len_norms;
	TpTermState				  *states;
	TpTermState				 **all_terms;
	TpTermState				 **scoring_terms;
	TpTermState				 **candidate_terms;
	TpFilterSet				   filter_set = {0};
	float4					   k1;
	float4					   b;
	int64					   total_docs64;
	int32					   total_docs;
	int						   term_capacity   = 0;
	int						   term_count	   = 0;
	int						   scoring_count   = 0;
	int						   candidate_count = 0;
	int						   filter_operands = 0;
	int						   result_count;
	uint32					   root;
	int						   i;
	uint16					   field_count;
	uint16					   c;

	Assert(local_state != NULL);
	Assert(query != NULL);
	Assert(result_ctids != NULL);
	Assert(result_scores != NULL);

	ranking = &query->ranking;
	if (ranking->clause_count == 0 || max_results <= 0)
		return 0;

	if (!local_state->shared)
		elog(ERROR, "tp_score_filtered_bmw: shared state is NULL!");

	if (OidIsValid(ranking->index_oid) &&
		ranking->index_oid != RelationGetRelid(index))
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("bm25 scoring query targets index %u, not \"%s\"",
						ranking->index_oid,
						RelationGetRelationName(index))));

	metap		 = &snapshot->metapage;
	k1			 = metap->k1;
	b			 = metap->b;
	total_docs64 = (int64)metap->total_docs;

	/*
	 * field_count comes from the metapage, so bound it by the array the
	 * page itself carries before indexing anything with it.
	 */
	field_count = Min(metap->field_count, (uint16)INDEX_MAX_KEYS);

	for (c = 0; c < ranking->clause_count; c++)
	{
		const TpScoringClause *clause = &ranking->clauses[c];

		if (clause->field_id >= field_count)
		{
			TpFieldId requested = clause->field_id;
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 errmsg("bm25 field ID %u exceeds index field count %u",
							requested,
							field_count)));
		}

		/*
		 * Block-max pruning multiplies an upper bound by the weight, so
		 * only a finite nonnegative weight keeps that bound an upper
		 * bound.  Reject anything else instead of silently returning a
		 * wrong ranking.
		 */
		if (isnan(clause->weight) || isinf(clause->weight) ||
			clause->weight < 0.0)
		{
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 errmsg("bm25 clause weight must be finite and "
							"nonnegative")));
		}

		if (clause->term_count > 0)
			term_capacity += clause->term_count;
	}

	/*
	 * Filters address key ordinals exactly like ranking clauses do, and
	 * are prepared before any scoring so an unsupported shape is
	 * rejected before work starts.
	 */
	for (c = 0; c < query->filter_count; c++)
	{
		if (query->filters[c].field_id >= field_count)
		{
			TpFieldId requested = query->filters[c].field_id;
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 errmsg("bm25 field ID %u exceeds index field count %u",
							requested,
							field_count)));
		}
	}

	if (term_capacity == 0 && query->filter_count == 0)
	{
		return 0;
	}

	if (query->filter_count > 0)
	{
		filter_set.filters =
				palloc_array(TpBooleanFilter *, query->filter_count);
		for (c = 0; c < query->filter_count; c++)
		{
			TpBooleanFilter *filter = tp_boolean_filter_create(
					query->filters[c].field_id, query->filters[c].query);

			filter_set.filters[filter_set.count++] = filter;

			/*
			 * Every exact operand of every filter can retain one
			 * segment iterator, so the documented LWLock budget is a
			 * budget for the whole search, not per clause.
			 */
			filter_operands += tp_boolean_filter_exact_operand_count(filter);
			if (filter_operands > TP_BOOLEAN_MAX_EXACT_OPERANDS)
				ereport(ERROR,
						(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
						 errmsg("BM25 Boolean queries support at most %d "
								"exact term operands",
								TP_BOOLEAN_MAX_EXACT_OPERANDS),
						 errdetail(
								 "The filters of this query contain %d "
								 "exact term operands.",
								 filter_operands)));
		}
	}

	if (memtable_source != NULL)
		total_docs64 += memtable_source->total_docs;
	total_docs = (total_docs64 > PG_INT32_MAX) ? PG_INT32_MAX
											   : (int32)total_docs64;
	if (total_docs <= 0)
	{
		for (i = 0; i < filter_set.count; i++)
			tp_boolean_filter_free(filter_set.filters[i]);
		if (filter_set.filters != NULL)
			pfree(filter_set.filters);
		return 0;
	}

	for (i = 0; i < (int)field_count; i++)
	{
		tp_collect_field_stats(
				metap, memtable_source, (TpFieldId)i, &avg_doc_lens[i]);
	}

	field_len_norms = palloc_array(
			float4, field_count * lengthof(FIELDNORM_DECODE_TABLE));
	for (i = 0; i < (int)field_count; i++)
	{
		float4 *len_norms =
				&field_len_norms[i * lengthof(FIELDNORM_DECODE_TABLE)];

		if (avg_doc_lens[i] > 0.0f)
			fill_len_norms(len_norms, b, avg_doc_lens[i]);
	}

	for (i = 0; i < filter_set.count; i++)
		tp_boolean_filter_open_source(filter_set.filters[i], memtable_source);

	/*
	 * Resolve every (field, term) pair before scoring anything: document
	 * frequencies are corpus-wide, so they must combine the memtable and
	 * all segments before the first posting is weighted.
	 */
	states			= palloc_array(TpTermState, term_capacity);
	all_terms		= palloc_array(TpTermState *, term_capacity);
	scoring_terms	= palloc_array(TpTermState *, term_capacity);
	candidate_terms = palloc_array(TpTermState *, term_capacity);

	for (c = 0; c < ranking->clause_count; c++)
	{
		const TpScoringClause *clause = &ranking->clauses[c];
		uint32				  *doc_freqs;

		if (clause->term_count <= 0)
			continue;

		doc_freqs = palloc_array(uint32, clause->term_count);
		tp_batch_get_unified_doc_freq(
				memtable_source,
				index,
				clause->field_id,
				clause->terms,
				clause->term_count,
				snapshot,
				doc_freqs);

		for (i = 0; i < clause->term_count; i++)
		{
			TpTermState *ts;

			/* No posting anywhere: no candidate and no contribution. */
			if (doc_freqs[i] == 0)
				continue;

			ts			 = &states[term_count];
			ts->term	 = clause->terms[i];
			ts->field_id = clause->field_id;
			ts->idf		 = tp_calculate_idf((int32)doc_freqs[i], total_docs);
			ts->avg_doc_len = avg_doc_lens[clause->field_id];
			ts->weight		= clause->weight;
			ts->query_freq	= (clause->query_frequencies != NULL)
									? clause->query_frequencies[i]
									: 1;
			ts->required	= false;
			ts->len_norms	= ts->avg_doc_len > 0.0f
									? &field_len_norms
											  [clause->field_id *
											   lengthof(FIELDNORM_DECODE_TABLE)]
									: NULL;

			all_terms[term_count++] = ts;

			/*
			 * A zero weight, or a field no document ever populated,
			 * contributes exactly zero.  Such a term can never drive a
			 * WAND pivot, so it is enumerated separately as a
			 * candidate-only term.
			 */
			if (ts->weight > 0.0 && ts->avg_doc_len > 0.0f)
				scoring_terms[scoring_count++] = ts;
			else
				candidate_terms[candidate_count++] = ts;
		}

		pfree(doc_freqs);
	}

	tp_topk_init(&heap, max_results, CurrentMemoryContext);

	/* Memtable postings: no skip index, so every posting is visited. */
	if (term_count > 0)
		score_memtable_multi_term(
				&heap,
				memtable_source,
				all_terms,
				term_count,
				k1,
				b,
				false,
				&filter_set,
				NULL,
				NULL);

	/* Immutable segments: WAND per segment, then zero candidates. */
	for (root = 0; term_count > 0 && root < snapshot->root_count; root++)
	{
		TpSegmentReader *reader;
		HTAB			*scored_docs = NULL;

		CHECK_FOR_INTERRUPTS();

		reader = tp_segment_open(index, snapshot->roots[root]);
		if (reader == NULL)
			break;

		/*
		 * Every scored document's CTID is resolved before it enters
		 * the heap, so give the reader the sliding CTID-map window
		 * the exhaustive scorer uses.  WAND visits doc IDs in
		 * ascending order within a segment, so the window advances
		 * monotonically and costs a couple of page reads per
		 * thousand documents.
		 */
		tp_segment_enable_ctid_lookup_cache(reader);

		for (i = 0; i < filter_set.count; i++)
			tp_boolean_filter_open_segment(filter_set.filters[i], reader);

		if (candidate_count > 0)
		{
			HASHCTL hash_ctl;

			memset(&hash_ctl, 0, sizeof(hash_ctl));
			hash_ctl.keysize   = sizeof(uint32);
			hash_ctl.entrysize = sizeof(uint32);
			hash_ctl.hcxt	   = CurrentMemoryContext;
			scored_docs		   = hash_create(
					   "BMW Scored Segment Docs",
					   256,
					   &hash_ctl,
					   HASH_ELEM | HASH_BLOBS | HASH_CONTEXT);
		}

		if (scoring_count > 0)
			score_segment_multi_term_bmw(
					&heap,
					reader,
					scoring_terms,
					scoring_count,
					k1,
					b,
					false,
					scored_docs,
					&filter_set,
					NULL,
					NULL);

		/*
		 * Zero-contribution clauses can only take a slot while the
		 * heap threshold is still zero: either the heap has room, or
		 * it is full of score-zero entries one of which a lower CTID
		 * can evict.  A positive threshold dominates every
		 * score-zero candidate, so the pass is pure waste then.
		 *
		 * A zero threshold is also exactly the condition under which
		 * the scoring pass above pruned nothing (every positive
		 * bound beats a zero threshold, and the block-max skip needs
		 * a bound below it), so `scored_docs` holds every document
		 * the scoring terms could have scored and this pass adds
		 * only genuinely score-zero documents.
		 */
		if (candidate_count > 0 && tp_topk_threshold(&heap) == 0.0)
			fill_segment_zero_candidates(
					&heap,
					reader,
					candidate_terms,
					candidate_count,
					scored_docs,
					&filter_set);

		if (scored_docs != NULL)
			hash_destroy(scored_docs);

		for (i = 0; i < filter_set.count; i++)
			tp_boolean_filter_close_segment(filter_set.filters[i]);

		tp_segment_close(reader);
	}

	/*
	 * Exact zero-score tail: a document every filter accepts is a
	 * result even when nothing ranked it.  Only reachable while the
	 * threshold is zero, which is also what makes it exact -- see
	 * fill_boolean_tail().
	 */
	if (filter_set.count > 0 && tp_topk_threshold(&heap) == 0.0)
		fill_boolean_tail(
				&heap, index, memtable_source, snapshot, &filter_set);

	for (i = 0; i < filter_set.count; i++)
		tp_boolean_filter_free(filter_set.filters[i]);
	if (filter_set.filters != NULL)
		pfree(filter_set.filters);

	/*
	 * No deferred CTIDs to resolve: every entry was inserted with its
	 * heap-tuple CTID already known, which is what makes the
	 * (score DESC, CTID ASC) ordering exact across sources.  The caller's
	 * context can outlive many rescans, so release this pass's scratch.
	 */
	result_count = tp_topk_extract(&heap, result_ctids, result_scores);
	tp_topk_free(&heap);
	pfree(states);
	pfree(all_terms);
	pfree(scoring_terms);
	pfree(candidate_terms);
	pfree(field_len_norms);
	return result_count;
}

int
tp_score_filtered_bmw(
		TpLocalIndexState	*local_state,
		Relation			 index,
		const TpSearchQuery *query,
		int					 max_results,
		ItemPointer			 result_ctids,
		float8				*result_scores)
{
	TpScoringSnapshot *scoring;
	TpDataSource	  *memtable_src;
	int				   count;

	/* Every ranked and filter term is read, so build no term filter. */
	scoring = tp_scoring_snapshot_get(index, NULL, 0, &memtable_src);
	if (memtable_src == NULL)
		memtable_src = tp_memtable_source_create_for_snapshot(
				local_state,
				index,
				&scoring->graph->memtable,
				scoring->recovery,
				NULL,
				0);
	count = score_filtered_bmw(
			local_state,
			index,
			scoring->graph,
			memtable_src,
			query,
			max_results,
			result_ctids,
			result_scores);
	if (memtable_src != NULL)
		tp_source_close(memtable_src);
	return count;
}
