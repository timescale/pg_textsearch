/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * merge.h - Segment merge for LSM-style compaction
 */
#pragma once

#include "postgres.h"
#include "segment/io.h"
#include "segment/segment.h"
#include "storage/block.h"
#include "utils/rel.h"

/* Forward declarations */
struct TpLocalIndexState;
struct TpMergeSource;
struct TpMergedTerm;

typedef struct TpMergedSegmentResult
{
	BlockNumber root;
	uint32		num_pages;
	uint32		num_docs;
	uint64		total_tokens;
	uint64		data_size;

	/*
	 * Authoritative per-field statistics of the merged output segment,
	 * exactly as written to it.  field_count is
	 * the output segment's field count; entries [0, field_count) are
	 * valid.  Compaction uses these to keep the metapage's per-field
	 * counters in step with the scalar totals when a merge drops dead
	 * documents.
	 */
	uint16				field_count;
	TpSegmentFieldStats field_stats[INDEX_MAX_KEYS];
} TpMergedSegmentResult;

/*
 * Merge sink: writes merged segment data to index pages.
 */
typedef struct TpMergeSink
{
	uint64			current_offset;
	TpSegmentWriter writer;
	Relation		index;
	/* Exact page-index allocations owned until publication succeeds. */
	BlockNumber *page_index_pages;
	uint32		 page_index_pages_allocated;
} TpMergeSink;

/* Sink initialization */
extern void merge_sink_init_pages(TpMergeSink *sink, Relation index);
extern void merge_sink_write(TpMergeSink *sink, const void *data, Size size);
extern void merge_sink_dict_write(void *sink, const void *data, Size size);
extern void merge_sink_write_at(
		TpMergeSink *sink, uint64 offset, const void *data, uint64 size);
extern void merge_sink_finish(TpMergeSink *sink, TpSegmentHeader *header);
extern TpSkipEntry merge_sink_write_posting_block(
		TpMergeSink *sink, TpBlockPosting *block, uint32 count);

/*
 * Write a merged segment to sink (pages or BufFile).
 * Unified function that replaces both write_merged_segment() and
 * write_merged_segment_to_buffile().
 */
extern void write_merged_segment_to_sink(
		TpMergeSink			 *sink,
		struct TpMergedTerm	 *terms,
		uint32				  num_terms,
		struct TpMergeSource *sources,
		int					  num_sources,
		uint32				  target_level,
		uint64				  total_tokens,
		bool				  disjoint_sources,
		BlockNumber			  next_segment,
		TpSegmentFieldStats	 *field_stats_out);

/*
 * Merge exactly the supplied immutable segments into one unpublished
 * current-format segment.  The caller publishes or discards the result.
 *
 * index_field_count is the authoritative field count read from the
 * index's own metapage (not merely re-derived from the sources
 * themselves).  Sources that mutually agree on a field_count which
 * still disagrees with index_field_count are rejected with
 * ERRCODE_DATA_CORRUPTED before any output page is allocated; a
 * preflight that only checks sources against each other would let such
 * a batch through and force downstream statistics to be silently
 * truncated to the smaller count.
 */
extern bool tp_merge_segment_batch(
		Relation			   index,
		const BlockNumber	  *source_roots,
		uint32				   num_sources,
		uint32				   output_level,
		BlockNumber			   next_segment,
		uint16				   index_field_count,
		TpMergedSegmentResult *result);

/*
 * Return exactly one complete, unpublished merge output to the FSM.
 * Published segments must instead go through standby-safe deferred reclaim.
 */
extern void tp_discard_unpublished_segment(Relation index, BlockNumber root);
