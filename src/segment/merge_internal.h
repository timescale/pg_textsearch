/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * merge_internal.h - Internal merge types and helpers
 *
 * Exposes merge internals needed by build_parallel.c for BufFile
 * merge. These types and functions are not part of the public API.
 */
#pragma once

#include <postgres.h>

#include <storage/buffile.h>

#include "segment/io.h"
#include "segment/segment.h"

/*
 * Merge source state - tracks current position in each source segment
 */
typedef struct TpMergeSource
{
	TpSegmentReader *reader;		 /* Segment reader */
	uint32			 current_idx;	 /* Current term index in dictionary */
	uint32			 num_terms;		 /* Total terms in this segment */
	TpFieldId		 field_id;		 /* Field ID of current_term */
	char			*current_term;	 /* Current term text (palloc'd) */
	TpDictEntry		 current_entry;	 /* dictionary entry */
	bool			 exhausted;		 /* True if no more terms */
	uint32			*string_offsets; /* Cached string offsets array */
	uint32			 string_offsets_start;
	uint32			 string_offsets_count;
} TpMergeSource;

/*
 * Reference to a segment that contains a particular term.
 */
typedef struct TpTermSegmentRef
{
	int			segment_idx; /* Index into sources array */
	TpDictEntry entry;		 /* dict entry from that segment */
} TpTermSegmentRef;

/*
 * Merged term info - tracks which segments have this term.
 */
typedef struct TpMergedTerm
{
	char			 *term;				/* Term text */
	uint32			  term_len;			/* Term length */
	TpFieldId		  field_id;			/* Field ID this term belongs to */
	TpTermSegmentRef *segment_refs;		/* Which segments have this term */
	uint32			  num_segment_refs; /* Number of segment refs */
	uint32			  segment_refs_capacity; /* Allocated capacity */
	uint64			  posting_offset;		 /* Offset where postings start */
	uint32			  posting_count;		 /* Number of postings written */
} TpMergedTerm;

/*
 * Posting merge source - tracks position in one segment's posting
 * list for streaming N-way merge.
 */
typedef struct TpPostingMergeSource
{
	TpSegmentReader *reader;	/* Segment reader */
	bool			 exhausted; /* No more postings */

	/* block iteration state */
	uint64			skip_index_offset; /* Offset to skip entries */
	uint32			block_count;	   /* Total blocks */
	uint32			current_block;	   /* Current block index */
	uint32			current_in_block;  /* Position within current block */
	TpSkipEntry		skip_entry;		   /* Current block's skip entry */
	TpBlockPosting *block_postings;	   /* Cached postings for block */
	uint32			block_capacity;	   /* Allocated size */
} TpPostingMergeSource;

/*
 * Token accounting for one field of one source segment, kept until the
 * posting merge has seen the postings of the source's dead documents.
 */
typedef struct TpMergeFieldTokens
{
	uint64 total_tokens;   /* The source's total_tokens for the field */
	uint64 dead_norms;	   /* Decoded fieldnorms of its dead docs */
	uint64 dead_postings;  /* Frequencies of its dead docs' postings */
	uint32 live_populated; /* Its live docs with a nonzero norm */
} TpMergeFieldTokens;

/*
 * Mapping from (source_idx, old_doc_id) -> new_doc_id.
 */
typedef struct TpMergeDocMapping
{
	uint32 **old_to_new; /* old_to_new[src_idx][old_doc_id] = new */
	int		 num_sources;
	uint16	 field_count;
	/* field_tokens[src_idx * field_count + field_id] */
	TpMergeFieldTokens *field_tokens;
} TpMergeDocMapping;

/*
 * Per-term block info for merge output.
 */
typedef struct MergeTermBlockInfo
{
	uint64 posting_offset;	 /* Offset where postings were written */
	uint32 block_count;		 /* Number of blocks for this term */
	uint32 doc_freq;		 /* Document frequency */
	uint32 skip_entry_start; /* Index into skip entries array */
} MergeTermBlockInfo;

/* Forward declaration */
struct TpDocMapBuilder;

/*
 * Merge source operations
 */
extern bool merge_source_advance(TpMergeSource *source);
extern bool
merge_source_init(TpMergeSource *source, Relation index, BlockNumber root);
extern bool
merge_source_init_from_reader(TpMergeSource *source, TpSegmentReader *reader);
extern void merge_source_close(TpMergeSource *source);

/*
 * Term merge operations
 */
extern int	merge_find_min_source(TpMergeSource *sources, int num_sources);
extern void merged_term_add_segment_ref(
		TpMergedTerm *term, int segment_idx, TpDictEntry *entry);
extern void tp_validate_merged_terms(TpMergedTerm *terms, uint32 num_terms);

/*
 * Posting merge operations
 */
extern void posting_source_init(
		TpPostingMergeSource *ps, TpSegmentReader *reader, TpDictEntry *entry);
extern void posting_source_free(TpPostingMergeSource *ps);
extern bool posting_source_advance(TpPostingMergeSource *ps);

/*
 * Docmap merge operations
 */
extern struct TpDocMapBuilder *build_merged_docmap(
		TpMergeSource	  *sources,
		int				   num_sources,
		TpMergeDocMapping *mapping,
		bool			   disjoint_sources);
extern void free_merge_doc_mapping(TpMergeDocMapping *mapping);
