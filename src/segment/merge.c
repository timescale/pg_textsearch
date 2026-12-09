/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * merge.c - Segment merge for LSM-style compaction
 */
#include <postgres.h>

#include <access/generic_xlog.h>
#include <access/relation.h>
#include <common/int.h>
#include <miscadmin.h>
#include <storage/bufmgr.h>
#include <storage/indexfsm.h>
#include <storage/shmem.h>
#include <utils/memutils.h>
#include <utils/timestamp.h>

#include "constants.h"
#include "segment/alive_bitset.h"
#include "segment/compression.h"
#include "segment/dictionary.h"
#include "segment/docmap.h"
#include "segment/fieldnorm.h"
#include "segment/io.h"
#include "segment/merge.h"
#include "segment/merge_internal.h"
#include "segment/pagemapper.h"
#include "segment/segment.h"

/* Sentinel for dead docs in old_to_new mapping */
#define TP_MERGE_DOC_DEAD UINT32_MAX

/* GUC variable for segment compression */
extern bool tp_compress_segments;

/*
 * Types TpMergeSource, TpTermSegmentRef, TpMergedTerm,
 * TpMergePostingInfo, TpPostingMergeSource, TpMergeDocMapping,
 * and MergeTermBlockInfo are defined in merge_internal.h.
 */

/* ----------------------------------------------------------------
 * Merge sink: paged I/O abstraction
 * ----------------------------------------------------------------
 */

void
merge_sink_init_pages(TpMergeSink *sink, Relation index)
{
	memset(sink, 0, sizeof(TpMergeSink));
	sink->index = index;
	tp_segment_writer_init(&sink->writer, index);
	sink->current_offset = sink->writer.current_offset;
}

void
tp_discard_unpublished_segment(Relation index, BlockNumber root)
{
	TpSegmentReader *reader;
	BlockNumber		*pages;
	uint32			 num_pages;

	if (!BlockNumberIsValid(root))
		return;

	reader = tp_segment_open(index, root);
	if (reader == NULL)
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("could not open unpublished segment at block %u",
						root)));
	tp_segment_close(reader);

	num_pages = tp_segment_collect_pages(index, root, &pages);
	if (num_pages == 0)
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("unpublished segment at block %u has no pages",
						root)));

	tp_segment_free_pages(index, pages, num_pages);
	pfree(pages);
	IndexFreeSpaceMapVacuum(index);
}

static void
tp_discard_unpublished_pages(
		Relation index, BlockNumber *pages, uint32 num_pages)
{
	if (num_pages == 0)
		return;

	Assert(pages != NULL);
	tp_segment_free_pages(index, pages, num_pages);
	IndexFreeSpaceMapVacuum(index);
}

/*
 * Sequential append to sink.
 */
void
merge_sink_write(TpMergeSink *sink, const void *data, Size size)
{
	tp_segment_writer_write(&sink->writer, data, size);
	sink->current_offset = sink->writer.current_offset;
}

/*
 * Positioned write for backpatching (dict entries, header).
 *
 * Each per-page chunk is logged as a small GenericXLog delta against the
 * page that the writer flush already wrote.  This keeps backpatch WAL
 * traffic proportional to the number of bytes actually changed (a few
 * dict entries or the segment header struct), rather than emitting a
 * full-page image for every visited page.
 */
void
merge_sink_write_at(
		TpMergeSink *sink, uint64 offset, const void *data, uint64 size)
{
	const char *src		  = (const char *)data;
	uint64		remaining = size;
	uint64		pos		  = offset;

	while (remaining > 0)
	{
		uint32			  logical_pg = tp_logical_page(pos);
		uint32			  pg_off	 = tp_page_offset(pos);
		uint32			  avail		 = SEGMENT_DATA_PER_PAGE - pg_off;
		uint32			  chunk		 = (uint32)Min(remaining, (uint64)avail);
		BlockNumber		  physical_block;
		Buffer			  buf;
		Page			  page;
		GenericXLogState *xlog_state;

		Assert(logical_pg < sink->writer.pages_allocated);
		physical_block = sink->writer.pages[logical_pg];

		buf = ReadBuffer(sink->index, physical_block);
		LockBuffer(buf, BUFFER_LOCK_EXCLUSIVE);
		xlog_state = GenericXLogStart(sink->index);
		page	   = GenericXLogRegisterBuffer(xlog_state, buf, 0);
		memcpy((char *)page + SizeOfPageHeaderData + pg_off, src, chunk);
		GenericXLogFinish(xlog_state);
		UnlockReleaseBuffer(buf);

		src += chunk;
		pos += chunk;
		remaining -= chunk;
	}
}

void
merge_sink_finish(TpMergeSink *sink, TpSegmentHeader *header)
{
	BlockNumber page_index_root;

	Assert(sink->writer.buffer_pos == SizeOfPageHeaderData);

	page_index_root = write_page_index_tracked(
			sink->index,
			sink->writer.pages,
			sink->writer.pages_allocated,
			&sink->page_index_pages,
			&sink->page_index_pages_allocated);
	header->page_index = page_index_root;
	header->num_pages  = sink->writer.pages_allocated;

	merge_sink_write_at(sink, 0, header, sizeof(TpSegmentHeader));
	tp_segment_writer_finish(&sink->writer);
}

TpSkipEntry
merge_sink_write_posting_block(
		TpMergeSink *sink, TpBlockPosting *block, uint32 count)
{
	TpSkipEntry skip;
	uint16		max_tf	 = 0;
	uint8		min_norm = 255;
	uint32		last_did = 0;
	uint32		i;

	Assert(count > 0 && count <= TP_BLOCK_SIZE);

	for (i = 0; i < count; i++)
	{
		if (block[i].doc_id > last_did)
			last_did = block[i].doc_id;
		if (block[i].frequency > max_tf)
			max_tf = block[i].frequency;
		if (block[i].fieldnorm < min_norm)
			min_norm = block[i].fieldnorm;
	}

	skip.last_doc_id	= last_did;
	skip.doc_count		= (uint8)count;
	skip.block_max_tf	= max_tf;
	skip.block_max_norm = min_norm;
	skip.posting_offset = sink->current_offset;
	memset(skip.reserved, 0, sizeof(skip.reserved));

	if (tp_compress_segments)
	{
		uint8  compressed[TP_MAX_COMPRESSED_BLOCK_SIZE];
		uint32 compressed_size;

		compressed_size = tp_compress_block(block, count, compressed);
		skip.flags		= TP_BLOCK_FLAG_DELTA;
		merge_sink_write(sink, compressed, compressed_size);
	}
	else
	{
		skip.flags = TP_BLOCK_FLAG_UNCOMPRESSED;
		merge_sink_write(sink, block, count * sizeof(TpBlockPosting));
	}

	return skip;
}

/* ----------------------------------------------------------------
 * Merge source operations
 * ----------------------------------------------------------------
 */

#define TP_MERGE_STRING_OFFSETS_WINDOW 1024

static void
merge_source_refill_string_offsets(TpMergeSource *source)
{
	TpSegmentHeader *header = source->reader->header;
	uint32			 count;

	Assert(source->reader->buffile != NULL);
	Assert(source->current_idx < source->num_terms);

	count =
			Min(TP_MERGE_STRING_OFFSETS_WINDOW,
				source->num_terms - source->current_idx);
	tp_segment_read(
			source->reader,
			header->dictionary_offset + sizeof(uint32) +
					(uint64)source->current_idx * sizeof(uint32),
			source->string_offsets,
			count * sizeof(uint32));
	source->string_offsets_start = source->current_idx;
	source->string_offsets_count = count;
}

/*
 * Advance a merge source to its next term.
 * Returns false if source is exhausted.
 */
bool
merge_source_advance(TpMergeSource *source)
{
	TpSegmentHeader *header;
	TpTermKey		 key;

	if (source->exhausted)
		return false;

	/* Free previous term if any */
	if (source->current_term)
	{
		pfree(source->current_term);
		source->current_term = NULL;
	}

	source->current_idx++;

	if (source->current_idx >= source->num_terms)
	{
		source->exhausted = true;
		return false;
	}

	header = source->reader->header;

	if (source->current_idx < source->string_offsets_start ||
		source->current_idx >=
				source->string_offsets_start + source->string_offsets_count)
		merge_source_refill_string_offsets(source);

	/* Read the term at current index */
	source->current_term = tp_segment_read_term_key_at_index(
			source->reader,
			source->reader->header,
			source->string_offsets,
			source->current_idx - source->string_offsets_start,
			&key);
	source->field_id = key.field_id;

	/* Read the dictionary entry (version-aware) */
	tp_segment_read_dict_entry(
			source->reader,
			header,
			source->current_idx,
			&source->current_entry);

	return true;
}

/*
 * Initialize a merge source for a segment.
 * Returns false if the segment is invalid. A segment without terms remains a
 * valid exhausted source because its document map must survive the merge.
 */
bool
merge_source_init(TpMergeSource *source, Relation index, BlockNumber root)
{
	TpSegmentHeader *header;
	TpDictionary	 dict_header;

	memset(source, 0, sizeof(TpMergeSource));
	source->exhausted = true; /* Assume failure */

	source->reader = tp_segment_open(index, root);
	if (!source->reader)
		return false;

	header = source->reader->header;

	if (header->num_terms == 0)
	{
		return true;
	}

	source->num_terms = header->num_terms;

	/* Read dictionary header */
	tp_segment_read(
			source->reader,
			header->dictionary_offset,
			&dict_header,
			sizeof(dict_header.num_terms));

	/* Cache all string offsets for this segment */
	source->string_offsets = palloc_extended(
			sizeof(uint32) * source->num_terms, MCXT_ALLOC_HUGE);
	tp_segment_read(
			source->reader,
			header->dictionary_offset + sizeof(dict_header.num_terms),
			source->string_offsets,
			sizeof(uint32) * source->num_terms);
	source->string_offsets_start = 0;
	source->string_offsets_count = source->num_terms;

	/* Position before first term (advance will move to index 0) */
	source->current_idx	 = UINT32_MAX; /* Will wrap to 0 on advance */
	source->exhausted	 = false;
	source->current_term = NULL;

	/* Advance to first term */
	if (!merge_source_advance(source))
	{
		tp_segment_close(source->reader);
		source->reader = NULL;
		pfree(source->string_offsets);
		source->string_offsets = NULL;
		return false;
	}

	return true;
}

/*
 * Initialize a merge source from a pre-opened reader.
 * Same as merge_source_init but takes a TpSegmentReader directly.
 * Does NOT close the reader on failure (caller owns it).
 */
bool
merge_source_init_from_reader(TpMergeSource *source, TpSegmentReader *reader)
{
	TpSegmentHeader *header;
	TpDictionary	 dict_header;

	memset(source, 0, sizeof(TpMergeSource));
	source->exhausted = true; /* Assume failure */

	if (!reader)
		return false;

	source->reader = reader;
	header		   = reader->header;

	if (header->num_terms == 0)
		return true;

	source->num_terms = header->num_terms;

	/* Read dictionary header */
	tp_segment_read(
			source->reader,
			header->dictionary_offset,
			&dict_header,
			sizeof(dict_header.num_terms));

	/* Cache a bounded string-offset window for the BufFile source. */
	source->string_offsets = palloc_extended(
			sizeof(uint32) *
					Min(TP_MERGE_STRING_OFFSETS_WINDOW, source->num_terms),
			MCXT_ALLOC_HUGE);
	source->string_offsets_start = 0;
	source->string_offsets_count = 0;

	/* Position before first term */
	source->current_idx	 = UINT32_MAX;
	source->exhausted	 = false;
	source->current_term = NULL;

	/* Advance to first term */
	if (!merge_source_advance(source))
	{
		pfree(source->string_offsets);
		source->string_offsets = NULL;
		source->reader		   = NULL; /* Don't close, caller owns it */
		return false;
	}

	return true;
}

/*
 * Close and cleanup a merge source.
 */
void
merge_source_close(TpMergeSource *source)
{
	if (source->current_term)
	{
		pfree(source->current_term);
		source->current_term = NULL;
	}
	if (source->string_offsets)
	{
		pfree(source->string_offsets);
		source->string_offsets = NULL;
	}
	if (source->reader)
	{
		tp_segment_close(source->reader);
		source->reader = NULL;
	}
}

/*
 * Find the source with the smallest current (field_id, term) key.
 * Returns -1 if all sources are exhausted.
 */
int
merge_find_min_source(TpMergeSource *sources, int num_sources)
{
	int		  min_idx = -1;
	TpTermKey min_key;
	int		  i;

	memset(&min_key, 0, sizeof(min_key));

	for (i = 0; i < num_sources; i++)
	{
		TpTermKey cur_key;

		if (sources[i].exhausted)
			continue;

		cur_key = tp_term_key_make(
				sources[i].field_id,
				sources[i].current_term,
				strlen(sources[i].current_term));

		if (min_idx < 0 || tp_term_key_compare(&cur_key, &min_key) < 0)
		{
			min_idx = i;
			min_key = cur_key;
		}
	}

	return min_idx;
}

/*
 * Add a segment reference to a merged term.
 * This records which segment has this term, without loading postings.
 */
void
merged_term_add_segment_ref(
		TpMergedTerm *term, int segment_idx, TpDictEntry *entry)
{
	/* Grow array if needed */
	if (term->num_segment_refs >= term->segment_refs_capacity)
	{
		uint32 new_capacity = term->segment_refs_capacity == 0
									? 8
									: term->segment_refs_capacity * 2;
		if (term->segment_refs == NULL)
			term->segment_refs = palloc(
					new_capacity * sizeof(TpTermSegmentRef));
		else
			term->segment_refs = repalloc(
					term->segment_refs,
					new_capacity * sizeof(TpTermSegmentRef));
		term->segment_refs_capacity = new_capacity;
	}

	term->segment_refs[term->num_segment_refs].segment_idx = segment_idx;
	term->segment_refs[term->num_segment_refs].entry	   = *entry;
	term->num_segment_refs++;
}

/*
 * Load the next block of postings for merge source.
 * Returns true if a block was loaded, false if no more blocks remain.
 */
static bool
posting_source_load_block(TpPostingMergeSource *ps)
{
	if (ps->current_block >= ps->block_count)
		return false;

	/* Read skip entry for current block (version-aware) */
	tp_segment_read_skip_entry(
			ps->reader,
			ps->skip_index_offset,
			ps->current_block,
			&ps->skip_entry);

	/*
	 * Ensure we have enough buffer space. We reuse the buffer between blocks,
	 * only reallocating when a larger block is encountered. Old block data is
	 * no longer needed since we process blocks sequentially.
	 *
	 * The NULL check ensures allocation on first call (when block_postings is
	 * uninitialized) even if doc_count happens to equal block_capacity.
	 */
	if (ps->block_postings == NULL ||
		ps->skip_entry.doc_count > ps->block_capacity)
	{
		if (ps->block_postings)
			pfree(ps->block_postings);
		ps->block_postings = palloc(
				ps->skip_entry.doc_count * sizeof(TpBlockPosting));
		ps->block_capacity = ps->skip_entry.doc_count;
	}

	/* Read posting data for this block (handle compression) */
	if (ps->skip_entry.flags == TP_BLOCK_FLAG_DELTA)
	{
		/* Compressed block - read and decompress */
		uint8 compressed_buf[TP_MAX_COMPRESSED_BLOCK_SIZE];

		tp_segment_read_compressed_block(
				ps->reader,
				ps->skip_entry.posting_offset,
				ps->skip_entry.doc_count,
				compressed_buf);

		tp_decompress_block(
				compressed_buf,
				ps->skip_entry.doc_count,
				0, /* first_doc_id - deltas are relative within block */
				ps->block_postings);
	}
	else
	{
		/* Uncompressed block - read directly */
		tp_segment_read(
				ps->reader,
				ps->skip_entry.posting_offset,
				ps->block_postings,
				ps->skip_entry.doc_count * sizeof(TpBlockPosting));
	}

	ps->current_in_block = 0;
	return true;
}

/*
 * Convert current block posting to output format.
 */
static void
posting_source_convert_current(TpPostingMergeSource *ps)
{
	TpBlockPosting *bp = &ps->block_postings[ps->current_in_block];
	BlockNumber		page;
	OffsetNumber	offset;

	/*
	 * Look up CTID from split arrays (needed for N-way merge ordering).
	 * Use cached arrays if available, otherwise read from segment.
	 */
	if (ps->reader->cached_ctid_pages != NULL &&
		bp->doc_id < ps->reader->cached_num_docs)
	{
		page   = ps->reader->cached_ctid_pages[bp->doc_id];
		offset = ps->reader->cached_ctid_offsets[bp->doc_id];
	}
	else
	{
		TpSegmentHeader *header = ps->reader->header;

		tp_segment_read(
				ps->reader,
				header->ctid_pages_offset + (bp->doc_id * sizeof(BlockNumber)),
				&page,
				sizeof(BlockNumber));
		tp_segment_read(
				ps->reader,
				header->ctid_offsets_offset +
						(bp->doc_id * sizeof(OffsetNumber)),
				&offset,
				sizeof(OffsetNumber));
	}

	/* Build output posting info */
	ItemPointerSet(&ps->current.ctid, page, offset);
	ps->current.old_doc_id = bp->doc_id;
	ps->current.frequency  = bp->frequency;
	ps->current.fieldnorm  = bp->fieldnorm;
}

/*
 * Initialize a posting merge source for streaming.
 */
void
posting_source_init(
		TpPostingMergeSource *ps, TpSegmentReader *reader, TpDictEntry *entry)
{
	memset(ps, 0, sizeof(TpPostingMergeSource));
	ps->reader			  = reader;
	ps->skip_index_offset = entry->skip_index_offset;
	ps->block_count		  = entry->block_count;
	ps->current_block	  = 0;
	ps->current_in_block  = 0;
	ps->block_postings	  = NULL;
	ps->block_capacity	  = 0;
	ps->exhausted		  = (entry->block_count == 0);

	if (!ps->exhausted)
	{
		if (posting_source_load_block(ps))
		{
			posting_source_convert_current(ps);
		}
		else
		{
			ps->exhausted = true;
		}
	}
}

/*
 * Initialize a posting merge source for fast streaming (disjoint mode).
 * Skips posting_source_convert_current since CTID lookups are not needed.
 */
void
posting_source_init_fast(
		TpPostingMergeSource *ps, TpSegmentReader *reader, TpDictEntry *entry)
{
	memset(ps, 0, sizeof(TpPostingMergeSource));
	ps->reader			  = reader;
	ps->skip_index_offset = entry->skip_index_offset;
	ps->block_count		  = entry->block_count;
	ps->current_block	  = 0;
	ps->current_in_block  = 0;
	ps->block_postings	  = NULL;
	ps->block_capacity	  = 0;
	ps->exhausted		  = (entry->block_count == 0);

	if (!ps->exhausted)
	{
		if (!posting_source_load_block(ps))
			ps->exhausted = true;
	}
}

/*
 * Free posting merge source resources.
 */
void
posting_source_free(TpPostingMergeSource *ps)
{
	if (ps->block_postings)
	{
		pfree(ps->block_postings);
		ps->block_postings = NULL;
	}
}

/*
 * Advance a posting merge source to the next posting.
 */
bool
posting_source_advance(TpPostingMergeSource *ps)
{
	if (ps->exhausted)
		return false;

	ps->current_in_block++;

	/* Move to next block if current exhausted */
	while (ps->current_in_block >= ps->skip_entry.doc_count)
	{
		ps->current_block++;
		if (ps->current_block >= ps->block_count)
		{
			ps->exhausted = true;
			return false;
		}
		if (!posting_source_load_block(ps))
		{
			ps->exhausted = true;
			return false;
		}
	}

	posting_source_convert_current(ps);
	return true;
}

/*
 * Advance a posting merge source without CTID conversion (disjoint mode).
 * Reads doc_id, frequency, fieldnorm directly from the block posting
 * array, skipping the expensive CTID lookups in convert_current.
 */
bool
posting_source_advance_fast(TpPostingMergeSource *ps)
{
	if (ps->exhausted)
		return false;

	ps->current_in_block++;

	/* Move to next block if current exhausted */
	while (ps->current_in_block >= ps->skip_entry.doc_count)
	{
		ps->current_block++;
		if (ps->current_block >= ps->block_count)
		{
			ps->exhausted = true;
			return false;
		}
		if (!posting_source_load_block(ps))
		{
			ps->exhausted = true;
			return false;
		}
	}

	return true;
}

/*
 * Find the posting source with the smallest current CTID.
 * Returns -1 if all sources are exhausted.
 */
int
find_min_posting_source(TpPostingMergeSource *sources, int num_sources)
{
	int				min_idx = -1;
	ItemPointerData min_ctid;
	int				i;

	for (i = 0; i < num_sources; i++)
	{
		ItemPointerData ctid;

		if (sources[i].exhausted)
			continue;

		/* Copy to avoid unaligned access from packed struct */
		memcpy(&ctid, &sources[i].current.ctid, sizeof(ItemPointerData));

		if (min_idx < 0 || ItemPointerCompare(&ctid, &min_ctid) < 0)
		{
			min_idx = i;
			memcpy(&min_ctid, &ctid, sizeof(ItemPointerData));
		}
	}

	return min_idx;
}

/* TpMergeDocMapping is defined in merge_internal.h */

/*
 * Per-source state for the streaming N-way merge of docmaps.
 */
typedef struct TpDocmapMergeSource
{
	BlockNumber	 *ctid_pages;	/* CTID page numbers (4 bytes/doc) */
	OffsetNumber *ctid_offsets; /* CTID tuple offsets (2 bytes/doc) */
	uint8		 *fieldnorms;	/* Encoded fieldnorms (1 byte/doc) */
	uint32		  num_docs;		/* Total docs in this source */
	uint32		  cursor;		/* Current position in arrays */
	bool		  owns_arrays;	/* True if we allocated the arrays */
} TpDocmapMergeSource;

/*
 * Build merged docmap using streaming N-way merge of sorted CTID arrays.
 * Also builds direct mapping arrays for fast old->new doc_id lookup.
 *
 * Each source segment maintains the invariant that doc_ids are in CTID
 * order. An N-way merge of these sorted streams produces the global
 * CTID order without needing a hash table, reducing memory from ~5.5GB
 * to ~2.5GB for 138M documents across 24 segments.
 */
TpDocMapBuilder *
build_merged_docmap(
		TpMergeSource	  *sources,
		int				   num_sources,
		TpMergeDocMapping *mapping,
		bool			   disjoint_sources)
{
	TpDocMapBuilder		*docmap;
	TpDocmapMergeSource *msources;
	uint32				 total_docs	 = 0;
	uint16				 field_count = 1;
	BlockNumber			*out_pages;
	OffsetNumber		*out_offsets;
	uint8				*out_fieldnorms;
	uint32				 new_doc_id = 0;
	int					 i;

	/* Initialize mapping arrays */
	mapping->num_sources = num_sources;
	mapping->old_to_new	 = (uint32 **)palloc0(num_sources * sizeof(uint32 *));

	/*
	 * Every source segment merged together must share the same
	 * field_count; tp_merge_segment_batch() rejects a mismatch before
	 * any output page exists.
	 */
	if (num_sources > 0)
		field_count = sources[0].reader->header->field_count;

	/*
	 * Step 1: Load source CTID and fieldnorm arrays.
	 * Reuse the reader's cached arrays when available to avoid
	 * redundant copies.
	 */
	msources = palloc0(num_sources * sizeof(TpDocmapMergeSource));
	for (i = 0; i < num_sources; i++)
	{
		TpSegmentHeader		*header = sources[i].reader->header;
		TpDocmapMergeSource *ms		= &msources[i];

		ms->num_docs = header->num_docs;
		ms->cursor	 = 0;

		if (ms->num_docs == 0 || header->ctid_pages_offset == 0)
		{
			ms->num_docs = 0; /* Exclude from N-way merge */
			continue;
		}

		if (!tp_document_count_fits((uint64)total_docs + ms->num_docs))
			ereport(ERROR,
					(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
					 errmsg("pg_textsearch: segment exceeds %u documents",
							TP_MAX_GROWABLE_CAPACITY)));
		total_docs += ms->num_docs;
		mapping->old_to_new[i] = palloc_extended(
				ms->num_docs * sizeof(uint32), MCXT_ALLOC_HUGE);

		/* CTID arrays: use cached if available, else bulk-read */
		if (sources[i].reader->cached_ctid_pages != NULL)
		{
			ms->ctid_pages	 = sources[i].reader->cached_ctid_pages;
			ms->ctid_offsets = sources[i].reader->cached_ctid_offsets;
			ms->owns_arrays	 = false;
		}
		else
		{
			ms->ctid_pages = palloc_extended(
					ms->num_docs * sizeof(BlockNumber), MCXT_ALLOC_HUGE);
			tp_segment_read(
					sources[i].reader,
					header->ctid_pages_offset,
					ms->ctid_pages,
					ms->num_docs * sizeof(BlockNumber));

			ms->ctid_offsets = palloc_extended(
					ms->num_docs * sizeof(OffsetNumber), MCXT_ALLOC_HUGE);
			tp_segment_read(
					sources[i].reader,
					header->ctid_offsets_offset,
					ms->ctid_offsets,
					ms->num_docs * sizeof(OffsetNumber));
			ms->owns_arrays = true;
		}

		/*
		 * Fieldnorms: always bulk-read (not cached by reader). Each
		 * source's on-disk fieldnorm table is field-major
		 * (field_count blocks of ms->num_docs bytes each), so one
		 * contiguous read loads every field's norms for this source.
		 */
		ms->fieldnorms = palloc_extended(
				tp_docmap_matrix_size(field_count, ms->num_docs),
				MCXT_ALLOC_HUGE);
		tp_segment_read(
				sources[i].reader,
				header->fieldnorm_offset,
				ms->fieldnorms,
				tp_docmap_matrix_size(field_count, ms->num_docs));
	}

	/* Step 2: Allocate output arrays (palloc(0) is valid in PG) */
	out_pages =
			palloc_extended(total_docs * sizeof(BlockNumber), MCXT_ALLOC_HUGE);
	out_offsets = palloc_extended(
			total_docs * sizeof(OffsetNumber), MCXT_ALLOC_HUGE);
	out_fieldnorms = palloc_extended(
			tp_docmap_matrix_size(field_count, total_docs), MCXT_ALLOC_HUGE);

	/*
	 * Step 3: Merge docmaps.
	 *
	 * When disjoint_sources is true, sources have non-overlapping
	 * CTID ranges in source order, so we concatenate sequentially
	 * instead of doing an N-way comparison. This eliminates the
	 * per-doc CTID comparison overhead.
	 */
	if (disjoint_sources)
	{
		for (i = 0; i < num_sources; i++)
		{
			TpDocmapMergeSource *ms = &msources[i];
			uint32				 j;

			for (j = 0; j < ms->num_docs; j++)
			{
				uint16 f;

				if (!tp_segment_is_alive(sources[i].reader, j))
				{
					mapping->old_to_new[i][j] = TP_MERGE_DOC_DEAD;
					continue;
				}
				mapping->old_to_new[i][j] = new_doc_id;
				out_pages[new_doc_id]	  = ms->ctid_pages[j];
				out_offsets[new_doc_id]	  = ms->ctid_offsets[j];
				for (f = 0; f < field_count; f++)
					out_fieldnorms[tp_field_major_offset(
							f, new_doc_id, total_docs)] =
							ms->fieldnorms[tp_field_major_offset(
									f, j, ms->num_docs)];
				new_doc_id++;
			}
		}
	}
	else
	{
		/*
		 * N-way merge: each source's docs are already in CTID
		 * order. Find the source with smallest current CTID via
		 * linear scan (N is small, typically <= 24).
		 */
		while (new_doc_id < total_docs)
		{
			int			 min_src	= -1;
			BlockNumber	 min_page	= 0;
			OffsetNumber min_offset = 0;

			for (i = 0; i < num_sources; i++)
			{
				TpDocmapMergeSource *ms = &msources[i];
				BlockNumber			 pg;
				OffsetNumber		 off;

				/* Skip past dead docs */
				while (ms->cursor < ms->num_docs &&
					   !tp_segment_is_alive(sources[i].reader, ms->cursor))
				{
					mapping->old_to_new[i][ms->cursor] = TP_MERGE_DOC_DEAD;
					ms->cursor++;
				}

				if (ms->cursor >= ms->num_docs)
					continue;

				pg	= ms->ctid_pages[ms->cursor];
				off = ms->ctid_offsets[ms->cursor];

				if (min_src < 0 || pg < min_page ||
					(pg == min_page && off < min_offset))
				{
					min_src	   = i;
					min_page   = pg;
					min_offset = off;
				}
			}

			if (min_src < 0)
				break; /* All sources exhausted */

			{
				TpDocmapMergeSource *ms	 = &msources[min_src];
				uint32				 pos = ms->cursor;
				uint16				 f;

				mapping->old_to_new[min_src][pos] = new_doc_id;
				out_pages[new_doc_id]			  = ms->ctid_pages[pos];
				out_offsets[new_doc_id]			  = ms->ctid_offsets[pos];
				for (f = 0; f < field_count; f++)
					out_fieldnorms[tp_field_major_offset(
							f, new_doc_id, total_docs)] =
							ms->fieldnorms[tp_field_major_offset(
									f, pos, ms->num_docs)];
				ms->cursor++;
			}
			new_doc_id++;
		}
	}

	/* Step 4: Package into a TpDocMapBuilder (finalized, no hash table) */
	docmap				= palloc0(sizeof(TpDocMapBuilder));
	docmap->ctid_to_id	= NULL; /* No hash table needed */
	docmap->field_count = field_count;
	docmap->num_docs	= new_doc_id;
	/*
	 * capacity temporarily stays at the pre-trim allocation stride
	 * (total_docs) while the per-field stats below are computed:
	 * out_fieldnorms was written with that stride, and dead-doc
	 * exclusion means new_doc_id (num_docs) can be smaller than
	 * total_docs. It is repacked to num_docs below, right before
	 * finalization, so that finalized docmaps always satisfy the
	 * tp_docmap_get_fieldnorm() stride invariant (stride == num_docs).
	 */
	docmap->capacity	 = total_docs;
	docmap->ctid_pages	 = out_pages;
	docmap->ctid_offsets = out_offsets;
	docmap->fieldnorms	 = out_fieldnorms;
	docmap->field_stats	 = palloc0(field_count * sizeof(TpSegmentFieldStats));

	/*
	 * Compute merged per-field total_tokens as Σ source per-field
	 * total_tokens minus a fieldnorm-decoded approximation of
	 * dead-doc tokens for that field. For all-live sources the
	 * result is exact (matches the raw sum maintained by the spill
	 * and build-context paths); for sources with some dead docs the
	 * quantization error is bounded by the dead contribution only,
	 * not by the whole segment. populated_docs is computed exactly
	 * from the final live fieldnorm matrix (no estimation needed).
	 *
	 * When field_count == 1, a source's per-field total is simply
	 * its whole-segment total_tokens; this keeps the single-field
	 * merge path numerically identical to before this change.
	 */
	{
		uint64 merged_total_tokens = 0;
		uint16 f;

		for (f = 0; f < field_count; f++)
		{
			uint64 field_total_tokens = 0;
			uint64 field_populated	  = 0;

			for (i = 0; i < num_sources; i++)
			{
				TpDocmapMergeSource *ms			= &msources[i];
				TpSegmentHeader		*src_header = sources[i].reader->header;
				uint64				 src_field_total;
				uint64				 dead_tokens = 0;
				uint32				 d;

				if (field_count == 1)
					src_field_total = src_header->total_tokens;
				else
				{
					TpSegmentFieldStats src_stats;

					tp_segment_read_field_stats(
							sources[i].reader, f, &src_stats);
					src_field_total = src_stats.total_tokens;
				}

				for (d = 0; d < ms->num_docs; d++)
				{
					if (!tp_segment_is_alive(sources[i].reader, d))
						dead_tokens += decode_fieldnorm(
								ms->fieldnorms[tp_field_major_offset(
										f, d, ms->num_docs)]);
				}
				field_total_tokens += (src_field_total > dead_tokens)
											? (src_field_total - dead_tokens)
											: 0;
			}

			for (uint32 d = 0; d < new_doc_id; d++)
			{
				if (out_fieldnorms[tp_field_major_offset(f, d, total_docs)] !=
					0)
					field_populated++;
			}

			docmap->field_stats[f].total_tokens	  = field_total_tokens;
			docmap->field_stats[f].populated_docs = field_populated;
			merged_total_tokens += field_total_tokens;
		}

		docmap->total_tokens = merged_total_tokens;
	}

	/*
	 * Repack the field-major norm matrix from the pre-trim stride
	 * (total_docs) down to num_docs (new_doc_id) now that all
	 * total_docs-strided reads above are done. tp_docmap_get_fieldnorm()
	 * assumes a finalized docmap's stride equals num_docs, so the
	 * matrix must match that before we mark the docmap finalized.
	 *
	 * Each field's live-document bytes already occupy a contiguous
	 * prefix (offset [field_id * total_docs, field_id * total_docs +
	 * new_doc_id)) of that field's total_docs-wide block, because the
	 * merge loops above wrote doc data in strictly increasing
	 * new_doc_id order. Compacting fields in ascending order with
	 * memmove() is therefore sufficient and overlap-safe: each
	 * field's target start (field_id * new_doc_id) never exceeds its
	 * source start (field_id * total_docs).
	 */
	if (new_doc_id != total_docs)
	{
		uint16 f;

		for (f = 0; f < field_count; f++)
			memmove(out_fieldnorms + tp_field_major_offset(f, 0, new_doc_id),
					out_fieldnorms + tp_field_major_offset(f, 0, total_docs),
					new_doc_id);
	}
	docmap->capacity  = new_doc_id;
	docmap->finalized = true;

	/* Free per-source arrays we allocated */
	for (i = 0; i < num_sources; i++)
	{
		if (msources[i].owns_arrays)
		{
			pfree(msources[i].ctid_pages);
			pfree(msources[i].ctid_offsets);
		}
		if (msources[i].fieldnorms)
			pfree(msources[i].fieldnorms);
	}
	pfree(msources);

	return docmap;
}

/*
 * Free merge doc mapping arrays.
 */
void
free_merge_doc_mapping(TpMergeDocMapping *mapping)
{
	int i;

	for (i = 0; i < mapping->num_sources; i++)
	{
		if (mapping->old_to_new[i])
			pfree(mapping->old_to_new[i]);
	}
	pfree((void *)mapping->old_to_new);
}

/*
 * Initialize N-way merge posting sources for a term.
 * Returns the number of sources initialized.
 */
TpPostingMergeSource *
init_term_posting_sources(
		TpMergedTerm *term, TpMergeSource *sources, int *num_psources)
{
	TpPostingMergeSource *psources;
	uint32				  i;

	*num_psources = term->num_segment_refs;
	psources = palloc(sizeof(TpPostingMergeSource) * term->num_segment_refs);

	for (i = 0; i < term->num_segment_refs; i++)
	{
		TpTermSegmentRef *ref	 = &term->segment_refs[i];
		TpMergeSource	 *source = &sources[ref->segment_idx];

		posting_source_init(&psources[i], source->reader, &ref->entry);
	}

	return psources;
}

/*
 * Initialize posting sources in fast/disjoint mode (no CTID conversion).
 */
TpPostingMergeSource *
init_term_posting_sources_fast(
		TpMergedTerm *term, TpMergeSource *sources, int *num_psources)
{
	TpPostingMergeSource *psources;
	uint32				  i;

	*num_psources = term->num_segment_refs;
	psources = palloc(sizeof(TpPostingMergeSource) * term->num_segment_refs);

	for (i = 0; i < term->num_segment_refs; i++)
	{
		TpTermSegmentRef *ref	 = &term->segment_refs[i];
		TpMergeSource	 *source = &sources[ref->segment_idx];

		posting_source_init_fast(&psources[i], source->reader, &ref->entry);
	}

	return psources;
}

/*
 * Free N-way merge posting sources for a term.
 */
static void
free_term_posting_sources(TpPostingMergeSource *psources, int num_psources)
{
	int i;

	for (i = 0; i < num_psources; i++)
		posting_source_free(&psources[i]);
	pfree(psources);
}

/* MergeTermBlockInfo is defined in merge_internal.h */

/* ----------------------------------------------------------------
 * Unified merged segment writer
 * ----------------------------------------------------------------
 */

void
tp_validate_merged_terms(TpMergedTerm *terms, uint32 num_terms)
{
	uint64 string_pos	= 0;
	uint64 skip_entries = 0;
	uint32 i;

	if (!tp_dictionary_offsets_fit(num_terms))
		ereport(ERROR,
				(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
				 errmsg("pg_textsearch: segment dictionary exceeds %u terms",
						TP_MAX_DICTIONARY_TERMS)));

	for (i = 0; i < num_terms; i++)
	{
		uint64 entry_size	 = tp_string_pool_entry_size(terms[i].term_len);
		uint64 term_postings = 0;
		uint64 blocks;
		uint32 ref;

		if (tp_string_pool_offset_overflows(string_pos, entry_size))
			ereport(ERROR,
					(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
					 errmsg("pg_textsearch: merged string pool exceeds 4 "
							"GiB")));
		string_pos += entry_size;

		for (ref = 0; ref < terms[i].num_segment_refs; ref++)
		{
			if (pg_add_u64_overflow(
						term_postings,
						terms[i].segment_refs[ref].entry.doc_freq,
						&term_postings))
				ereport(ERROR,
						(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
						 errmsg("pg_textsearch: posting count overflow")));
		}
		if (!tp_document_count_fits(term_postings))
			ereport(ERROR,
					(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
					 errmsg("pg_textsearch: term exceeds %u postings",
							TP_MAX_GROWABLE_CAPACITY)));

		blocks = tp_posting_block_count(term_postings);
		if (blocks > TP_MAX_GROWABLE_CAPACITY - skip_entries)
			ereport(ERROR,
					(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
					 errmsg("pg_textsearch: segment exceeds %u posting blocks",
							TP_MAX_GROWABLE_CAPACITY)));
		skip_entries += blocks;
	}
}

/*
 * Write a merged segment to pages via sink.
 *
 * Layout: [header] -> [dictionary] -> [postings] -> [skip index] ->
 *         [fieldnorm] -> [ctid map]
 *
 * Also writes page index and backpatches header with
 * num_pages/page_index. Caller reads sink->writer.pages[0] for root.
 * field_stats_out receives the field_count per-field statistics written.
 */
void
write_merged_segment_to_sink(
		TpMergeSink			*sink,
		TpMergedTerm		*terms,
		uint32				 num_terms,
		TpMergeSource		*sources,
		int					 num_sources,
		uint32				 target_level,
		uint64				 total_tokens,
		bool				 disjoint_sources,
		BlockNumber			 next_segment,
		TpSegmentFieldStats *field_stats_out)
{
	TpSegmentHeader		header;
	TpDictionary		dict;
	TpDocMapBuilder	   *docmap;
	TpMergeDocMapping	doc_mapping;
	MergeTermBlockInfo *term_blocks;
	uint32			   *string_offsets;
	uint64				string_pos;
	uint32				i;

	/* Accumulated skip entries for all terms */
	TpSkipEntry *all_skip_entries;
	uint32		 skip_entries_count;
	uint32		 skip_entries_capacity;

	if (!tp_dictionary_offsets_fit(num_terms))
		ereport(ERROR,
				(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
				 errmsg("pg_textsearch: segment dictionary exceeds %u terms",
						TP_MAX_DICTIONARY_TERMS)));

	/* Build docmap and direct mapping arrays from source segments */
	docmap = build_merged_docmap(
			sources, num_sources, &doc_mapping, disjoint_sources);

	/*
	 * build_merged_docmap sets docmap->total_tokens from source
	 * header.total_tokens minus dead-doc fieldnorm approximations;
	 * see its comment for the exact-vs-approximate trade-off.  The
	 * caller's total_tokens parameter is ignored.
	 */
	total_tokens = docmap->total_tokens;

	/* Prepare header placeholder */
	memset(&header, 0, sizeof(TpSegmentHeader));
	header.magic			  = TP_SEGMENT_MAGIC;
	header.version			  = TP_SEGMENT_FORMAT_VERSION;
	header.created_at		  = GetCurrentTimestamp();
	header.num_pages		  = 0;
	header.num_terms		  = num_terms;
	header.level			  = target_level;
	header.next_segment		  = next_segment;
	header.num_docs			  = docmap->num_docs;
	header.total_tokens		  = total_tokens;
	header.page_index		  = InvalidBlockNumber;
	header.field_count		  = docmap->field_count;
	header._field_padding	  = 0;
	header.field_stats_offset = 0;

	/* Write placeholder header */
	merge_sink_write(sink, &header, sizeof(TpSegmentHeader));

	/* Dictionary immediately follows header */
	header.dictionary_offset = sink->current_offset;

	/* Write dictionary header */
	memset(&dict, 0, sizeof(dict));
	dict.num_terms = num_terms;
	merge_sink_write(sink, &dict, offsetof(TpDictionary, string_offsets));

	/* Calculate string offsets */
	string_offsets = palloc_extended(
			num_terms * sizeof(uint32), MCXT_ALLOC_HUGE | MCXT_ALLOC_ZERO);
	string_pos = 0;
	for (i = 0; i < num_terms; i++)
	{
		uint64 entry_size = tp_string_pool_entry_size(terms[i].term_len);

		if (tp_string_pool_offset_overflows(string_pos, entry_size))
			ereport(ERROR,
					(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
					 errmsg("pg_textsearch: merged segment string pool "
							"exceeds the 4 GiB format limit"),
					 errhint("The corpus vocabulary is too large for a "
							 "single segment.")));

		string_offsets[i] = (uint32)string_pos;
		string_pos += entry_size;
	}

	/* Write string offsets array */
	merge_sink_write(sink, string_offsets, num_terms * sizeof(uint32));

	/* Write string pool */
	header.strings_offset = sink->current_offset;
	for (i = 0; i < num_terms; i++)
	{
		TpFieldId field_id	  = terms[i].field_id;
		uint16	  padding	  = 0;
		uint32	  length	  = terms[i].term_len;
		uint32	  dict_offset = (uint32)((uint64)i * sizeof(TpDictEntry));

		merge_sink_write(sink, &field_id, sizeof(field_id));
		merge_sink_write(sink, &padding, sizeof(padding));
		merge_sink_write(sink, &length, sizeof(uint32));
		merge_sink_write(sink, terms[i].term, length);
		merge_sink_write(sink, &dict_offset, sizeof(uint32));
	}

	/* Record entries offset - dict entries written after postings */
	header.entries_offset = sink->current_offset;

	/* Write placeholder dict entries */
	{
		TpDictEntry placeholder;
		memset(&placeholder, 0, sizeof(TpDictEntry));
		for (i = 0; i < num_terms; i++)
			merge_sink_write(sink, &placeholder, sizeof(TpDictEntry));
	}

	/* Postings start here */
	header.postings_offset = sink->current_offset;

	/* Initialize per-term tracking and skip entry accumulator */
	term_blocks = palloc_extended(
			num_terms * sizeof(MergeTermBlockInfo),
			MCXT_ALLOC_HUGE | MCXT_ALLOC_ZERO);

	skip_entries_capacity = 1024;
	skip_entries_count	  = 0;
	all_skip_entries = palloc(skip_entries_capacity * sizeof(TpSkipEntry));

	/*
	 * Helper macro: flush a full or partial block_buf to the sink.
	 * Computes skip entry, optionally compresses, writes data,
	 * and accumulates the skip entry.
	 */
#define FLUSH_BLOCK(block_buf, block_count, num_blocks)             \
	do                                                              \
	{                                                               \
		TpSkipEntry skip_ = merge_sink_write_posting_block(         \
				sink, (block_buf), (block_count));                  \
                                                                    \
		if (skip_entries_count >= skip_entries_capacity)            \
		{                                                           \
			skip_entries_capacity = tp_grow_capacity(               \
					skip_entries_capacity, 1024, "posting blocks"); \
			all_skip_entries = repalloc_huge(                       \
					all_skip_entries,                               \
					mul_size(                                       \
							(Size)skip_entries_capacity,            \
							sizeof(TpSkipEntry)));                  \
		}                                                           \
		all_skip_entries[skip_entries_count++] = skip_;             \
		(num_blocks)++;                                             \
	} while (0)

	/*
	 * Streaming pass: for each term, stream postings one block at a
	 * time and write immediately.
	 *
	 * When disjoint_sources is true, drain sources sequentially
	 * (source 0 fully, then source 1, etc.) without CTID lookups.
	 * Otherwise, use N-way CTID-comparison merge.
	 */
	for (i = 0; i < num_terms; i++)
	{
		TpPostingMergeSource *psources;
		int					  num_psources;
		TpBlockPosting		  block_buf[TP_BLOCK_SIZE];
		uint32				  block_count = 0;
		uint32				  doc_count	  = 0;
		uint32				  num_blocks  = 0;

		/* Record where this term's postings start */
		term_blocks[i].posting_offset	= sink->current_offset;
		term_blocks[i].skip_entry_start = skip_entries_count;

		if (terms[i].num_segment_refs == 0)
		{
			term_blocks[i].doc_freq	   = 0;
			term_blocks[i].block_count = 0;
			continue;
		}

		if (disjoint_sources)
		{
			/*
			 * Fast path: sequential drain. Sources have disjoint
			 * CTID ranges, so drain source 0, then 1, etc.
			 * Reads doc_id/frequency/fieldnorm directly from
			 * the block posting array, skipping CTID lookups.
			 */
			psources = init_term_posting_sources_fast(
					&terms[i], sources, &num_psources);

			for (int src = 0; src < num_psources; src++)
			{
				while (!psources[src].exhausted)
				{
					TpBlockPosting *bp =
							&psources[src].block_postings
									 [psources[src].current_in_block];
					int	   seg_idx = terms[i].segment_refs[src].segment_idx;
					uint32 new_id =
							doc_mapping.old_to_new[seg_idx][bp->doc_id];

					if (new_id == TP_MERGE_DOC_DEAD)
					{
						posting_source_advance_fast(&psources[src]);
						continue;
					}

					block_buf[block_count].doc_id	 = new_id;
					block_buf[block_count].frequency = bp->frequency;
					block_buf[block_count].fieldnorm = bp->fieldnorm;
					block_buf[block_count].reserved	 = 0;
					block_count++;
					doc_count++;

					posting_source_advance_fast(&psources[src]);

					if (block_count == TP_BLOCK_SIZE)
					{
						FLUSH_BLOCK(block_buf, block_count, num_blocks);
						block_count = 0;
					}
				}
			}
		}
		else
		{
			/*
			 * Standard N-way merge: compare CTIDs across sources.
			 */
			psources = init_term_posting_sources(
					&terms[i], sources, &num_psources);

			while (true)
			{
				int min_idx = find_min_posting_source(psources, num_psources);
				if (min_idx < 0)
					break;

				{
					int src_idx = terms[i].segment_refs[min_idx].segment_idx;
					uint32 old_doc_id = psources[min_idx].current.old_doc_id;
					uint32 new_id =
							doc_mapping.old_to_new[src_idx][old_doc_id];

					if (new_id == TP_MERGE_DOC_DEAD)
					{
						posting_source_advance(&psources[min_idx]);
						continue;
					}

					block_buf[block_count].doc_id = new_id;
					block_buf[block_count].frequency =
							psources[min_idx].current.frequency;
					block_buf[block_count].fieldnorm =
							psources[min_idx].current.fieldnorm;
					block_buf[block_count].reserved = 0;
				}
				block_count++;
				doc_count++;

				posting_source_advance(&psources[min_idx]);

				if (block_count == TP_BLOCK_SIZE)
				{
					FLUSH_BLOCK(block_buf, block_count, num_blocks);
					block_count = 0;
				}
			}
		}

		/* Write final partial block if any */
		if (block_count > 0)
			FLUSH_BLOCK(block_buf, block_count, num_blocks);

		term_blocks[i].doc_freq	   = doc_count;
		term_blocks[i].block_count = num_blocks;

		free_term_posting_sources(psources, num_psources);

		/* Check for interrupt during long merges */
		if ((i % 1000) == 0)
			CHECK_FOR_INTERRUPTS();
	}

#undef FLUSH_BLOCK

	/* Skip index starts here - after all postings */
	header.skip_index_offset = sink->current_offset;

	/* Write all accumulated skip entries */
	if (skip_entries_count > 0)
	{
		merge_sink_write(
				sink,
				all_skip_entries,
				skip_entries_count * sizeof(TpSkipEntry));
	}

	pfree(all_skip_entries);

	/* Write per-field statistics (one entry per field, field-major order) */
	header.field_stats_offset = sink->current_offset;
	merge_sink_write(
			sink,
			docmap->field_stats,
			docmap->field_count * sizeof(TpSegmentFieldStats));

	/* Write fieldnorm table (field-major: one num_docs-byte block/field) */
	header.fieldnorm_offset = sink->current_offset;
	if (docmap->num_docs > 0)
	{
		for (uint16 f = 0; f < docmap->field_count; f++)
			merge_sink_write(
					sink,
					docmap->fieldnorms +
							tp_field_major_offset(f, 0, docmap->num_docs),
					docmap->num_docs * sizeof(uint8));
	}

	/* Write CTID pages array */
	header.ctid_pages_offset = sink->current_offset;
	if (docmap->num_docs > 0)
	{
		merge_sink_write(
				sink,
				docmap->ctid_pages,
				docmap->num_docs * sizeof(BlockNumber));
	}

	/* Write CTID offsets array */
	header.ctid_offsets_offset = sink->current_offset;
	if (docmap->num_docs > 0)
	{
		merge_sink_write(
				sink,
				docmap->ctid_offsets,
				docmap->num_docs * sizeof(OffsetNumber));
	}

	/* Write alive bitset (all alive — dead docs already excluded) */
	header.alive_bitset_offset = sink->current_offset;
	header.alive_count		   = docmap->num_docs;
	if (docmap->num_docs > 0)
	{
		uint32 bitset_size = tp_alive_bitset_size(docmap->num_docs);
		uint8 *bitset_data = palloc(bitset_size);

		tp_alive_bitset_init_data(bitset_data, docmap->num_docs);
		merge_sink_write(sink, bitset_data, bitset_size);
		pfree(bitset_data);
	}

	/* Finalize data_size */
	header.data_size = sink->current_offset;

	/* Flush writer before dictionary and header backpatching. */
	tp_segment_writer_flush(&sink->writer);
	sink->writer.buffer_pos = SizeOfPageHeaderData;

	/* Backpatch dict entries */
	{
		TpDictEntry *dict_entries;

		dict_entries = palloc_extended(
				tp_dictionary_size(num_terms), MCXT_ALLOC_HUGE);
		for (i = 0; i < num_terms; i++)
		{
			dict_entries[i].skip_index_offset =
					header.skip_index_offset +
					((uint64)term_blocks[i].skip_entry_start *
					 sizeof(TpSkipEntry));
			dict_entries[i].block_count = term_blocks[i].block_count;
			dict_entries[i].doc_freq	= term_blocks[i].doc_freq;
		}

		merge_sink_write_at(
				sink,
				header.entries_offset,
				dict_entries,
				tp_dictionary_size(num_terms));
		if (dict_entries)
			pfree(dict_entries);
	}

	merge_sink_finish(sink, &header);

	memcpy(field_stats_out,
		   docmap->field_stats,
		   docmap->field_count * sizeof(TpSegmentFieldStats));

	/* Cleanup */
	if (string_offsets)
		pfree(string_offsets);
	if (term_blocks)
		pfree(term_blocks);
	free_merge_doc_mapping(&doc_mapping);
	tp_docmap_destroy(docmap);
}

bool
tp_merge_segment_batch(
		Relation			   index,
		const BlockNumber	  *source_roots,
		uint32				   num_sources,
		uint32				   output_level,
		BlockNumber			   next_segment,
		uint16				   index_field_count,
		TpMergedSegmentResult *result)
{
	TpMergeSource *sources;
	TpMergedTerm  *merged_terms		 = NULL;
	uint32		   num_merged_terms	 = 0;
	uint32		   merged_capacity	 = 0;
	uint64		   total_tokens		 = 0;
	bool		   has_live_docs	 = false;
	uint16		   batch_field_count = 0;
	MemoryContext  merge_ctx;
	MemoryContext  old_ctx;
	uint32		   i;

	Assert(num_sources > 0);
	Assert(result != NULL);

	memset(result, 0, sizeof(*result));
	result->root = InvalidBlockNumber;

	if (num_sources > PG_INT32_MAX)
		ereport(ERROR,
				(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
				 errmsg("cannot merge %u segments in one batch",
						num_sources)));

	merge_ctx = AllocSetContextCreate(
			CurrentMemoryContext,
			"Segment Merge Batch",
			ALLOCSET_DEFAULT_SIZES);
	old_ctx = MemoryContextSwitchTo(merge_ctx);
	sources = palloc0(sizeof(TpMergeSource) * num_sources);

	for (i = 0; i < num_sources; i++)
	{
		uint64 source_tokens;

		if (!merge_source_init(&sources[i], index, source_roots[i]))
			ereport(ERROR,
					(errcode(ERRCODE_DATA_CORRUPTED),
					 errmsg("could not open segment at block %u for merge",
							source_roots[i])));

		/*
		 * Multi-field segments merge through the same field-aware path
		 * as single-field segments, but every source must agree on
		 * field_count.  Reject a mismatch here, while only source
		 * segments are open and before merge_sink_init_pages() has
		 * allocated a single output page.
		 *
		 * Sources that agree with each other are not automatically
		 * trustworthy: they must also agree with index_field_count, the
		 * authoritative count from the index's own metapage.  Checking
		 * only mutual agreement would accept a batch of sources that are
		 * all internally consistent but collectively wrong for this
		 * index, forcing the caller to silently truncate per-field
		 * statistics to the smaller of the two counts.
		 */
		if (i == 0)
		{
			batch_field_count = sources[i].reader->header->field_count;
			if (batch_field_count != index_field_count)
				ereport(ERROR,
						(errcode(ERRCODE_DATA_CORRUPTED),
						 errmsg("pg_textsearch: cannot merge segments "
								"whose field_count disagrees with the "
								"index"),
						 errdetail(
								 "segment at block %u has field_count %u, "
								 "index has field_count %u",
								 source_roots[i],
								 batch_field_count,
								 index_field_count)));
		}
		else if (sources[i].reader->header->field_count != batch_field_count)
			ereport(ERROR,
					(errcode(ERRCODE_DATA_CORRUPTED),
					 errmsg("pg_textsearch: cannot merge segments with "
							"mismatched field counts"),
					 errdetail(
							 "segment at block %u has field_count %u, "
							 "expected %u",
							 source_roots[i],
							 sources[i].reader->header->field_count,
							 batch_field_count)));

		source_tokens = sources[i].reader->header->total_tokens;
		if (pg_add_u64_overflow(total_tokens, source_tokens, &total_tokens))
			ereport(ERROR,
					(errcode(ERRCODE_DATA_CORRUPTED),
					 errmsg("segment token count overflow while merging "
							"index \"%s\"",
							RelationGetRelationName(index))));

		if (sources[i].reader->header->alive_count > 0)
			has_live_docs = true;
	}

	if (!has_live_docs)
	{
		for (i = 0; i < num_sources; i++)
			merge_source_close(&sources[i]);

		MemoryContextSwitchTo(old_ctx);
		MemoryContextDelete(merge_ctx);
		return false;
	}

	while (true)
	{
		int			  min_idx;
		const char	 *min_term;
		TpFieldId	  min_field_id;
		TpMergedTerm *current_merged;

		min_idx = merge_find_min_source(sources, (int)num_sources);
		if (min_idx < 0)
			break;

		min_term	 = sources[min_idx].current_term;
		min_field_id = sources[min_idx].field_id;
		if (num_merged_terms >= TP_MAX_DICTIONARY_TERMS)
			ereport(ERROR,
					(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
					 errmsg("pg_textsearch: segment dictionary exceeds %u "
							"terms",
							TP_MAX_DICTIONARY_TERMS)));

		if (num_merged_terms >= merged_capacity)
		{
			merged_capacity = tp_grow_capacity(merged_capacity, 1024, "terms");
			if (merged_terms == NULL)
				merged_terms = palloc_extended(
						mul_size((Size)merged_capacity, sizeof(TpMergedTerm)),
						MCXT_ALLOC_HUGE);
			else
				merged_terms = repalloc_huge(
						merged_terms,
						mul_size((Size)merged_capacity, sizeof(TpMergedTerm)));
		}

		current_merged					 = &merged_terms[num_merged_terms];
		current_merged->term_len		 = strlen(min_term);
		current_merged->term			 = pstrdup(min_term);
		current_merged->field_id		 = min_field_id;
		current_merged->segment_refs	 = NULL;
		current_merged->num_segment_refs = 0;
		current_merged->segment_refs_capacity = 0;
		current_merged->posting_offset		  = 0;
		current_merged->posting_count		  = 0;
		num_merged_terms++;

		for (i = 0; i < num_sources; i++)
		{
			if (sources[i].exhausted)
				continue;

			if (sources[i].field_id == min_field_id &&
				strcmp(sources[i].current_term, current_merged->term) == 0)
			{
				merged_term_add_segment_ref(
						current_merged, (int)i, &sources[i].current_entry);
				merge_source_advance(&sources[i]);
			}
		}

		CHECK_FOR_INTERRUPTS();
	}

	tp_validate_merged_terms(merged_terms, num_merged_terms);

	{
		volatile TpMergeSink sink;

		memset((TpMergeSink *)&sink, 0, sizeof(TpMergeSink));
		PG_TRY();
		{
			BlockNumber		 new_segment;
			Buffer			 header_buf;
			Page			 header_page;
			TpSegmentHeader *header;

			merge_sink_init_pages((TpMergeSink *)&sink, index);
			if (sink.writer.pages_allocated == 0)
				elog(ERROR, "merge: failed to allocate segment pages");
			new_segment = sink.writer.pages[0];

			write_merged_segment_to_sink(
					(TpMergeSink *)&sink,
					merged_terms,
					num_merged_terms,
					sources,
					(int)num_sources,
					output_level,
					total_tokens,
					false,
					next_segment,
					result->field_stats);

			header_buf = ReadBuffer(index, new_segment);
			LockBuffer(header_buf, BUFFER_LOCK_SHARE);
			header_page = BufferGetPage(header_buf);
			header		= (TpSegmentHeader *)PageGetContents(header_page);

			if (header->magic != TP_SEGMENT_MAGIC ||
				header->version != TP_SEGMENT_FORMAT_VERSION ||
				header->level != output_level ||
				header->next_segment != next_segment)
			{
				UnlockReleaseBuffer(header_buf);
				ereport(ERROR,
						(errcode(ERRCODE_INTERNAL_ERROR),
						 errmsg("merged segment header was not finalized "
								"before publication")));
			}

			result->root		 = new_segment;
			result->num_pages	 = header->num_pages;
			result->num_docs	 = header->num_docs;
			result->total_tokens = header->total_tokens;
			result->data_size	 = header->data_size;
			result->field_count	 = header->field_count;
			UnlockReleaseBuffer(header_buf);
		}
		PG_CATCH();
		{
			tp_discard_unpublished_pages(
					index, sink.writer.pages, sink.writer.pages_allocated);
			tp_discard_unpublished_pages(
					index,
					sink.page_index_pages,
					sink.page_index_pages_allocated);
			PG_RE_THROW();
		}
		PG_END_TRY();
	}

	for (i = 0; i < num_sources; i++)
		merge_source_close(&sources[i]);

	MemoryContextSwitchTo(old_ctx);
	MemoryContextDelete(merge_ctx);
	return true;
}
