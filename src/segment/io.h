/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * segment_io.h - Segment reader/writer I/O interface
 *
 * Defines TpSegmentReader, TpSegmentWriter, TpSegmentDirectAccess,
 * and TpSegmentPostingIterator types along with all I/O function
 * declarations for reading, writing, and iterating segment data.
 *
 * Requires segment.h for on-disk format types (TpSegmentHeader,
 * TpDictEntry, TpSkipEntry, TpBlockPosting, etc.).
 */
#pragma once

#include "segment/segment.h"

/* Shared overflow guards for segment writers. */

/* uint32 length, term bytes, and uint32 dictionary offset. */
static inline uint64
tp_string_pool_entry_size(uint32 term_len)
{
	return (uint64)sizeof(TpStringEntry) + term_len + sizeof(uint32);
}

/* Fill skipped fields at the same ordinal as the next nonempty field. */
typedef struct TpFieldTermStarts
{
	uint32 start[INDEX_MAX_KEYS];
	uint16 next;
} TpFieldTermStarts;

static inline void
tp_record_field_start(
		TpFieldTermStarts *fields, TpFieldId field, uint32 ordinal)
{
	if (field >= INDEX_MAX_KEYS || field + 1 < fields->next)
		elog(ERROR,
			 "invalid segment dictionary field order at term %u",
			 ordinal);
	while (fields->next <= field)
		fields->start[fields->next++] = ordinal;
}

static inline uint32 *
tp_finish_field_starts(
		TpFieldTermStarts *fields, const TpSegmentHeader *header)
{
	/* Trailing empty fields, including a completely empty dictionary. */
	tp_record_field_start(fields, header->field_count - 1, header->num_terms);
	return fields->start;
}

#define TP_MAX_STRING_POOL_BYTES ((uint64)PG_UINT32_MAX + 1)

/* uint32 offsets can address every byte in a 4 GiB string pool. */
static inline bool
tp_string_pool_offset_overflows(uint64 string_pos, uint64 entry_size)
{
	return string_pos > (uint64)PG_UINT32_MAX ||
		   entry_size > TP_MAX_STRING_POOL_BYTES - string_pos;
}

#define TP_MAX_DICTIONARY_TERMS \
	((uint32)((uint64)PG_UINT32_MAX / sizeof(TpDictEntry) + 1))
#define TP_MAX_GROWABLE_CAPACITY (PG_UINT32_MAX - 1)

/* Bound simultaneously open readers and their shared-buffer pins. */
#define TP_MAX_MERGE_SOURCES 64

static inline bool
tp_dictionary_offsets_fit(uint32 num_terms)
{
	return num_terms <= TP_MAX_DICTIONARY_TERMS;
}

static inline uint64
tp_dictionary_size(uint32 num_terms)
{
	return (uint64)num_terms * sizeof(TpDictEntry);
}

static inline bool
tp_document_count_fits(uint64 num_docs)
{
	return num_docs <= TP_MAX_GROWABLE_CAPACITY;
}

static inline uint64
tp_posting_block_count(uint64 postings)
{
	return postings / TP_BLOCK_SIZE + (postings % TP_BLOCK_SIZE != 0);
}

/*
 * Double a uint32 capacity without wrapping, stopping at
 * PG_UINT32_MAX - 1.
 */
static inline uint32
tp_grow_capacity(uint32 capacity, uint32 initial, const char *what)
{
	if (capacity == 0)
		return initial;

	if (capacity >= TP_MAX_GROWABLE_CAPACITY)
		ereport(ERROR,
				(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
				 errmsg("pg_textsearch: too many %s in segment (max %u)",
						what,
						TP_MAX_GROWABLE_CAPACITY)));

	if (capacity > TP_MAX_GROWABLE_CAPACITY / 2)
		return TP_MAX_GROWABLE_CAPACITY;

	return capacity * 2;
}

/*
 * Segment reader context
 */

typedef struct TpSegmentReader
{
	Relation	index;
	BlockNumber root_block;
	uint32		segment_version; /* On-disk format version */

	/* Cached header */
	TpSegmentHeader *header;
	Buffer			 header_buffer;
	uint32			 field_term_start[INDEX_MAX_KEYS + 1]; /* incl. end */

	/* Cached page map loaded from page index */
	BlockNumber *page_map;
	uint32		 num_pages;
	BlockNumber	 nblocks; /* Relation size for validation */

	/* Current data page */
	Buffer current_buffer;
	uint32 current_logical_page;

	/*
	 * CTID arrays for result lookup (loaded at segment open).
	 * Split storage for better packing and cache locality during scoring.
	 */
	BlockNumber	 *cached_ctid_pages;   /* Page numbers (4 bytes/doc) */
	OffsetNumber *cached_ctid_offsets; /* Tuple offsets (2 bytes/doc) */
	uint32		  cached_num_docs;	   /* Number of docs cached */

	/* Bounded window for repeated ordered CTID lookups. */
	BlockNumber	 *lookup_ctid_pages;
	OffsetNumber *lookup_ctid_offsets;
	uint32		  lookup_ctid_start;
	uint32		  lookup_ctid_count;
	uint32		  lookup_ctid_capacity;

	/* Independent page pins for sparse lookups in the split CTID arrays. */
	Buffer ctid_pages_buffer;
	uint32 ctid_pages_logical_page;
	Buffer ctid_offsets_buffer;
	uint32 ctid_offsets_logical_page;

	/* BufFile-backed reading (for temp file segments, NULL for normal) */
	BufFile *buffile;
	uint64	 buffile_base; /* Base byte offset of segment in BufFile */
} TpSegmentReader;

/*
 * Segment writer context
 */
typedef struct TpSegmentWriter
{
	Relation	 index;
	BlockNumber *pages; /* Dynamically allocated array of page blocks */
	uint32		 pages_allocated; /* Number of pages allocated so far */
	uint32		 pages_capacity;  /* Capacity of the pages array */
	uint64		 current_offset;  /* Current write position in logical file */
	char		*buffer;		  /* Write buffer (one page) */
	uint32		 buffer_page;	  /* Which logical page is in buffer */
	uint32		 buffer_pos;	  /* Position within buffer */

	/* Reusable buffer for posting list conversion */
	TpSegmentPosting *posting_buffer;	   /* Reusable posting buffer */
	uint32			  posting_buffer_size; /* Current size of buffer */
} TpSegmentWriter;

/* Forward declarations */
struct TermInfo;
struct TpDocMapBuilder;

/*
 * Function declarations
 */

/* Writer functions */
extern BlockNumber tp_write_segment(
		Relation				index,
		struct TermInfo		   *terms,
		uint32					num_terms,
		struct TpDocMapBuilder *docmap);
extern void tp_segment_writer_init(TpSegmentWriter *writer, Relation index);
extern void
tp_segment_writer_write(TpSegmentWriter *writer, const void *data, Size len);
extern void tp_segment_writer_flush(TpSegmentWriter *writer);
extern void tp_segment_writer_finish(TpSegmentWriter *writer);

/* Reader functions */
/* Metadata-only reader; close with tp_segment_close, do not read data. */
extern TpSegmentReader *
tp_segment_open_header(Relation index, BlockNumber root);
extern TpSegmentReader *
tp_segment_open_ex(Relation index, BlockNumber root, bool load_ctids);
extern TpSegmentReader *tp_segment_open(Relation index, BlockNumber root);
extern bool
tp_segment_read_next(Relation index, BlockNumber root, BlockNumber *next);
extern TpSegmentReader			   *
tp_segment_open_from_buffile(BufFile *file, uint64 base_offset);
extern void tp_segment_read(
		TpSegmentReader *reader,
		uint64			 logical_offset,
		void			*dest,
		uint64			 len);
/* dest must have TP_MAX_COMPRESSED_BLOCK_SIZE accessible bytes. */
extern void tp_segment_read_compressed_block(
		TpSegmentReader *reader,
		uint64			 logical_offset,
		uint32			 count,
		uint8			*dest);
extern void tp_segment_close(TpSegmentReader *reader);
extern void tp_segment_release_page_pins(TpSegmentReader *reader);
extern bool tp_segment_field_is_empty(
		TpSegmentReader *reader, TpFieldId field_id, uint32 doc_id);

/* Lazy CTID lookup for deferred resolution */
extern void tp_segment_lookup_ctid(
		TpSegmentReader *reader, uint32 doc_id, ItemPointerData *ctid_out);
extern void tp_segment_enable_ctid_lookup_cache(TpSegmentReader *reader);

/* Zero-copy reader functions */
typedef struct TpSegmentDirectAccess
{
	Buffer buffer;	  /* Pinned buffer */
	Page   page;	  /* Page pointer */
	void  *data;	  /* Pointer to data in page */
	uint32 available; /* Bytes available from this position */
} TpSegmentDirectAccess;

extern bool tp_segment_get_direct(
		TpSegmentReader		  *reader,
		uint64				   logical_offset,
		uint32				   len,
		TpSegmentDirectAccess *access);
extern void tp_segment_release_direct(TpSegmentDirectAccess *access);

/* Version-aware dictionary entry reader */
extern void tp_segment_read_dict_entry(
		TpSegmentReader *reader,
		TpSegmentHeader *header,
		uint32			 index,
		TpDictEntry		*entry);

/* Debug functions */
struct DumpOutput; /* Forward declaration */
extern void tp_dump_segment_to_output(
		Relation index, BlockNumber segment_root, struct DumpOutput *out);

/* Page index writing (used by segment_merge.c) */
extern BlockNumber
write_page_index(Relation index, BlockNumber *pages, uint32 num_pages);
extern BlockNumber write_page_index_tracked(
		Relation	  index,
		BlockNumber	 *pages,
		uint32		  num_pages,
		BlockNumber **owned_pages,
		uint32		 *owned_count);

/* Page reclamation for segment compaction */
extern uint32 tp_segment_collect_pages(
		Relation index, BlockNumber root_block, BlockNumber **pages_out);
extern void
tp_segment_free_pages(Relation index, BlockNumber *pages, uint32 num_pages);

/*
 * Segment posting iterator for block-based traversal.
 * Used by BMW scoring to access individual blocks and skip entries.
 */
typedef struct TpSegmentPostingIterator
{
	TpSegmentReader *reader;
	const char		*term;
	uint32			 dict_entry_idx;
	TpDictEntry		 dict_entry;
	bool			 initialized;
	bool			 finished;

	/* Block iteration state */
	uint32		current_block; /* Current block index (0 to block_count-1) */
	uint32		current_in_block; /* Position within current block */
	TpSkipEntry skip_entry;		  /* Current block's skip entry */

	/* Zero-copy block access (preferred path) */
	TpSegmentDirectAccess block_access;
	bool				  has_block_access;
	bool force_copy; /* Avoid retained pins across many iterators */

	/* Block postings pointer - points to either direct data or fallback buf */
	TpBlockPosting *block_postings;

	/* Fallback buffer for when block spans page boundaries */
	TpBlockPosting *fallback_block;
	uint32			fallback_block_size;

	/*
	 * BMW optimization: cached skip entries and reusable compressed buffer.
	 * When non-NULL, load_block uses these instead of reading skip entries
	 * from disk or palloc/pfree-ing per block.  Set by BMW init code.
	 */
	TpSkipEntry *cached_skip_entries;  /* Pre-loaded skip entries array */
	uint8		*compressed_buf_cache; /* Reusable decompression buffer */

	/* Output posting (converted for scoring compatibility) */
	TpSegmentPosting output_posting;
} TpSegmentPostingIterator;

typedef struct TpSegmentPrefixCandidates
{
	TpSegmentPostingIterator *iterators;
	uint8					 *doc_bitmap;
	uint32					  iterator_count;
	uint64					  estimate;
} TpSegmentPrefixCandidates;

/* Unordered prefix traversal retaining only one term's posting iterator. */
typedef struct TpSegmentPrefixIterator
{
	TpSegmentReader			*reader;
	uint32					 next_term;
	uint32					 end_term;
	bool					 active;
	TpSegmentPostingIterator posting;
} TpSegmentPrefixIterator;

/* Segment posting iterator functions */
extern bool tp_segment_posting_iterator_init(
		TpSegmentPostingIterator *iter,
		TpSegmentReader			 *reader,
		const char				 *term);
extern bool tp_segment_posting_iterator_init_field(
		TpSegmentPostingIterator *iter,
		TpSegmentReader			 *reader,
		TpFieldId				  field_id,
		const char				 *term);
extern void tp_segment_prefix_candidates_init(
		TpSegmentReader			  *reader,
		TpFieldId				   field_id,
		const char				  *prefix,
		int						   prefix_length,
		uint32					   max_iterators,
		TpSegmentPrefixCandidates *candidates);
extern void tp_segment_prefix_iterator_init(
		TpSegmentPrefixIterator *iter,
		TpSegmentReader			*reader,
		TpFieldId				 field_id,
		const char				*prefix,
		int						 prefix_length);
extern uint64 tp_segment_prefix_estimate(const TpSegmentPrefixIterator *iter);
extern bool	  tp_segment_prefix_iterator_next(
		  TpSegmentPrefixIterator *iter, TpSegmentPosting **posting);
extern void tp_segment_prefix_iterator_free(TpSegmentPrefixIterator *iter);
extern bool
tp_segment_posting_iterator_load_block(TpSegmentPostingIterator *iter);
extern bool tp_segment_posting_iterator_next(
		TpSegmentPostingIterator *iter, TpSegmentPosting **posting);
extern void tp_segment_posting_iterator_free(TpSegmentPostingIterator *iter);

/* Read a skip entry by block index */
extern void tp_segment_read_skip_entry(
		TpSegmentReader *reader,
		uint64			 skip_index_offset,
		uint32			 block_idx,
		TpSkipEntry		*skip);

/* Seek iterator to target doc ID (for WAND algorithm) */
extern bool tp_segment_posting_iterator_seek(
		TpSegmentPostingIterator *iter,
		uint32					  target_doc_id,
		TpSegmentPosting		**posting);

/* Get current doc ID from iterator (for WAND pivot selection) */
extern uint32
tp_segment_posting_iterator_current_doc_id(TpSegmentPostingIterator *iter);
