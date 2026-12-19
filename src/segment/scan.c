/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * scan.c - Zero-copy scan execution for segments
 */
#include <postgres.h>

#include <miscadmin.h>
#include <utils/memutils.h>

#include "segment/compression.h"
#include "segment/dictionary.h"
#include "segment/fieldnorm.h"
#include "segment/io.h"
#include "segment/segment.h"

static void
tp_segment_posting_iterator_init_at(
		TpSegmentPostingIterator *iter,
		TpSegmentReader			 *reader,
		const char				 *term,
		uint32					  dict_entry_idx,
		bool					  force_copy)
{
	memset(iter, 0, sizeof(*iter));
	iter->reader		 = reader;
	iter->term			 = term;
	iter->dict_entry_idx = dict_entry_idx;
	iter->force_copy	 = force_copy;
	tp_segment_read_dict_entry(
			reader, reader->header, dict_entry_idx, &iter->dict_entry);
	iter->initialized = true;
	iter->finished	  = (iter->dict_entry.block_count == 0);
}

/*
 * Read a skip entry by block index.
 * Used by BMW scoring to pre-compute block max scores.
 */
void
tp_segment_read_skip_entry(
		TpSegmentReader *reader,
		uint64			 skip_index_offset,
		uint32			 block_idx,
		TpSkipEntry		*skip)
{
	uint64 skip_offset;

	if (reader->segment_version <= TP_SEGMENT_FORMAT_VERSION_3)
	{
		TpSkipEntryV3 v3;

		skip_offset = skip_index_offset +
					  (uint64)block_idx * sizeof(TpSkipEntryV3);
		tp_segment_read(reader, skip_offset, &v3, sizeof(TpSkipEntryV3));

		/* Widen V3 fields to V4 */
		skip->last_doc_id	 = v3.last_doc_id;
		skip->doc_count		 = v3.doc_count;
		skip->block_max_tf	 = v3.block_max_tf;
		skip->block_max_norm = v3.block_max_norm;
		skip->posting_offset = (uint64)v3.posting_offset;
		skip->flags			 = v3.flags;
		memcpy(skip->reserved, v3.reserved, sizeof(v3.reserved));
	}
	else
	{
		skip_offset = skip_index_offset +
					  (uint64)block_idx * sizeof(TpSkipEntry);
		tp_segment_read(reader, skip_offset, skip, sizeof(TpSkipEntry));
	}
}

/*
 * Initialize iterator for a specific term in a segment.
 * Returns true if term found, false otherwise.
 */
bool
tp_segment_posting_iterator_init(
		TpSegmentPostingIterator *iter,
		TpSegmentReader			 *reader,
		const char				 *term)
{
	TpSegmentHeader *header;
	TpDictionary	 dict_header;
	int				 left, right, mid;
	char			*term_buffer = NULL;
	uint32			 buffer_size = 0;

	if (!reader || !reader->header)
		return false;

	header = reader->header;

	memset(iter, 0, sizeof(*iter));
	iter->reader   = reader;
	iter->term	   = term;
	iter->finished = true;

	if (header->num_terms == 0 || header->dictionary_offset == 0)
		return false;

	/* Read dictionary header */
	tp_segment_read(
			reader,
			header->dictionary_offset,
			&dict_header,
			sizeof(dict_header.num_terms));

	/* Binary search for the term */
	left  = 0;
	right = dict_header.num_terms - 1;

	while (left <= right)
	{
		TpStringEntry string_entry;
		int			  cmp;
		uint32		  string_offset_value;
		uint64		  string_offset;

		mid = left + (right - left) / 2;

		/* Read string offset */
		tp_segment_read(
				reader,
				header->dictionary_offset + sizeof(dict_header.num_terms) +
						(mid * sizeof(uint32)),
				&string_offset_value,
				sizeof(uint32));

		string_offset = header->strings_offset + string_offset_value;

		/* Read string length */
		tp_segment_read(
				reader, string_offset, &string_entry.length, sizeof(uint32));

		if (string_entry.length > TP_MAX_TERM_LENGTH)
			ereport(ERROR,
					(errcode(ERRCODE_DATA_CORRUPTED),
					 errmsg("corrupt segment: term length %u exceeds "
							"maximum",
							string_entry.length)));

		/* Reallocate buffer if needed */
		if (string_entry.length + 1 > buffer_size)
		{
			if (term_buffer)
				pfree(term_buffer);
			buffer_size = string_entry.length + 1;
			term_buffer = palloc(buffer_size);
		}

		/* Read term text */
		tp_segment_read(
				reader,
				string_offset + sizeof(uint32),
				term_buffer,
				string_entry.length);
		term_buffer[string_entry.length] = '\0';

		/* Compare terms */
		cmp = strcmp(term, term_buffer);

		if (cmp == 0)
		{
			tp_segment_posting_iterator_init_at(
					iter, reader, term, mid, false);
			pfree(term_buffer);
			return true;
		}
		else if (cmp < 0)
		{
			right = mid - 1;
		}
		else
		{
			left = mid + 1;
		}
	}

	pfree(term_buffer);
	return false;
}

static uint32
tp_segment_prefix_lower_bound(TpSegmentReader *reader, const char *prefix)
{
	TpSegmentHeader *header = reader->header;
	TpDictionary	 dict_header;
	uint32			 left;
	uint32			 right;

	if (header->num_terms == 0 || header->dictionary_offset == 0)
		return header->num_terms;

	tp_segment_read(
			reader,
			header->dictionary_offset,
			&dict_header,
			sizeof(dict_header.num_terms));

	if (dict_header.num_terms != header->num_terms)
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("corrupt segment: dictionary term count %u "
						"does not match segment term count %u",
						dict_header.num_terms,
						header->num_terms)));

	left  = 0;
	right = dict_header.num_terms;
	while (left < right)
	{
		uint32 mid	= left + (right - left) / 2;
		char  *term = tp_segment_read_term_at_index(reader, header, NULL, mid);
		int	   cmp	= strcmp(term, prefix);

		pfree(term);
		if (cmp < 0)
			left = mid + 1;
		else
			right = mid;
	}

	return left;
}

static uint32
tp_segment_prefix_upper_bound(
		TpSegmentReader *reader, const char *prefix, int prefix_length)
{
	uint32 left	 = 0;
	uint32 right = reader->header->num_terms;

	while (left < right)
	{
		uint32 mid	= left + (right - left) / 2;
		char  *term = tp_segment_read_term_at_index(
				 reader, reader->header, NULL, mid);
		int cmp = strncmp(term, prefix, prefix_length);

		pfree(term);
		if (cmp <= 0)
			left = mid + 1;
		else
			right = mid;
	}

	return left;
}

void
tp_segment_prefix_iterator_init(
		TpSegmentPrefixIterator *iter,
		TpSegmentReader			*reader,
		const char				*prefix,
		int						 prefix_length)
{
	memset(iter, 0, sizeof(*iter));
	if (!reader || !reader->header || prefix_length <= 0)
		return;

	iter->reader		= reader;
	iter->prefix		= pnstrdup(prefix, prefix_length);
	iter->prefix_length = prefix_length;
	iter->next_term		= tp_segment_prefix_lower_bound(reader, iter->prefix);
}

uint64
tp_segment_prefix_estimate(
		TpSegmentReader *reader, const char *prefix, int prefix_length)
{
	uint64 sampled_doc_freq = 0;
	char  *prefix_string;
	uint32 first;
	uint32 term_count;
	uint32 sample_count;
	uint64 average_doc_freq;

	if (!reader || !reader->header || prefix_length <= 0)
		return 0;

	prefix_string = pnstrdup(prefix, prefix_length);
	first		  = tp_segment_prefix_lower_bound(reader, prefix_string);
	term_count	  = tp_segment_prefix_upper_bound(
							reader, prefix_string, prefix_length) -
				 first;
	pfree(prefix_string);
	if (term_count == 0)
		return 0;

	/* Keep broad-prefix planning estimates bounded by sampling lexemes. */
	sample_count = Min(term_count, 16);
	for (uint32 i = 0; i < sample_count; i++)
	{
		TpDictEntry dict_entry;
		uint32		term_offset = sample_count == 1 ? term_count / 2
													: (uint64)i * (term_count - 1) /
														  (sample_count - 1);

		tp_segment_read_dict_entry(
				reader, reader->header, first + term_offset, &dict_entry);
		sampled_doc_freq += dict_entry.doc_freq;
	}

	average_doc_freq = (sampled_doc_freq + sample_count - 1) / sample_count;
	return Min(
			(uint64)reader->header->num_docs, average_doc_freq * term_count);
}

bool
tp_segment_prefix_iterator_next(
		TpSegmentPrefixIterator *iter, TpSegmentPosting **posting)
{
	if (iter->prefix == NULL)
		return false;

	for (;;)
	{
		char *term;
		bool  matches;

		CHECK_FOR_INTERRUPTS();
		if (iter->active)
		{
			if (tp_segment_posting_iterator_next(&iter->posting, posting))
				return true;
			tp_segment_posting_iterator_free(&iter->posting);
			iter->active = false;
		}
		if (iter->next_term >= iter->reader->header->num_terms)
			return false;

		term = tp_segment_read_term_at_index(
				iter->reader, iter->reader->header, NULL, iter->next_term);
		matches = strncmp(term, iter->prefix, iter->prefix_length) == 0;
		pfree(term);
		if (!matches)
		{
			iter->next_term = iter->reader->header->num_terms;
			return false;
		}
		tp_segment_posting_iterator_init_at(
				&iter->posting, iter->reader, NULL, iter->next_term++, true);
		iter->active = true;
	}
}

void
tp_segment_prefix_iterator_free(TpSegmentPrefixIterator *iter)
{
	if (iter->active)
	{
		tp_segment_posting_iterator_free(&iter->posting);
		iter->active = false;
	}
	if (iter->prefix != NULL)
	{
		pfree(iter->prefix);
		iter->prefix = NULL;
	}
}

/*
 * Build candidates for dictionary terms with the prefix. Small expansions
 * return one iterator per term for ordered merging. Broad expansions consume
 * one iterator at a time into a document bitmap, bounding simultaneous pins.
 */
void
tp_segment_prefix_candidates_init(
		TpSegmentReader			  *reader,
		const char				  *prefix,
		int						   prefix_length,
		uint32					   max_iterators,
		TpSegmentPrefixCandidates *candidates)
{
	TpSegmentHeader *header;
	char			*prefix_string;
	uint32			 first;
	uint32			 end;
	uint32			 postings_since_interrupt = 0;

	memset(candidates, 0, sizeof(*candidates));
	if (!reader || !reader->header || prefix_length <= 0)
		return;

	header		  = reader->header;
	prefix_string = pnstrdup(prefix, prefix_length);
	first		  = tp_segment_prefix_lower_bound(reader, prefix_string);
	end			  = first;
	while (end < header->num_terms)
	{
		char *term = tp_segment_read_term_at_index(reader, header, NULL, end);

		if (strncmp(term, prefix_string, prefix_length) != 0)
		{
			pfree(term);
			break;
		}
		pfree(term);
		end++;
	}
	pfree(prefix_string);

	if (end - first <= max_iterators)
	{
		candidates->iterator_count = end - first;
		if (candidates->iterator_count == 0)
			return;

		candidates->iterators = palloc_array(
				TpSegmentPostingIterator, candidates->iterator_count);
		for (uint32 i = 0; i < candidates->iterator_count; i++)
		{
			TpSegmentPostingIterator *iter = &candidates->iterators[i];

			tp_segment_posting_iterator_init_at(
					iter, reader, NULL, first + i, true);
			candidates->estimate =
					Min((uint64)header->num_docs,
						candidates->estimate + iter->dict_entry.doc_freq);
		}
		return;
	}

	candidates->doc_bitmap = palloc0(((Size)header->num_docs + 7) / 8);
	for (uint32 i = first; i < end; i++)
	{
		TpSegmentPostingIterator iter;
		TpSegmentPosting		*posting;

		CHECK_FOR_INTERRUPTS();
		tp_segment_posting_iterator_init_at(&iter, reader, NULL, i, false);
		while (tp_segment_posting_iterator_next(&iter, &posting))
		{
			uint8 *byte;
			uint8  mask;

			if (posting->doc_id >= header->num_docs)
				ereport(ERROR,
						(errcode(ERRCODE_DATA_CORRUPTED),
						 errmsg("corrupt segment: posting document ID %u "
								"exceeds document count %u",
								posting->doc_id,
								header->num_docs)));

			if (++postings_since_interrupt == 4096)
			{
				CHECK_FOR_INTERRUPTS();
				postings_since_interrupt = 0;
			}

			byte = &candidates->doc_bitmap[posting->doc_id >> 3];
			mask = (uint8)(1 << (posting->doc_id & 7));

			if ((*byte & mask) == 0)
			{
				*byte |= mask;
				candidates->estimate++;
			}
		}
		tp_segment_posting_iterator_free(&iter);
	}
}

/*
 * Load a block's postings for iteration.
 * Uses zero-copy access when block data fits within a single page and is
 * uncompressed. Compressed blocks are always decompressed into the fallback
 * buffer. CTIDs are looked up from segment-level cached arrays during
 * iteration.
 */
bool
tp_segment_posting_iterator_load_block(TpSegmentPostingIterator *iter)
{
	uint32 block_size;
	uint32 block_bytes;

	if (iter->current_block >= iter->dict_entry.block_count)
		return false;

	/* Release previous block access if any */
	if (iter->has_block_access)
	{
		tp_segment_release_direct(&iter->block_access);
		iter->has_block_access = false;
		iter->block_postings   = NULL;
	}

	/* Read skip entry: use cache if available, else read from disk */
	if (iter->cached_skip_entries)
		iter->skip_entry = iter->cached_skip_entries[iter->current_block];
	else
		tp_segment_read_skip_entry(
				iter->reader,
				iter->dict_entry.skip_index_offset,
				iter->current_block,
				&iter->skip_entry);

	block_size	= iter->skip_entry.doc_count;
	block_bytes = block_size * sizeof(TpBlockPosting);

	/* Handle compressed blocks */
	if (iter->skip_entry.flags == TP_BLOCK_FLAG_DELTA)
	{
		uint8 *compressed_buf;
		bool   free_compressed = false;

		/* Use cached buffer if available, else palloc */
		if (iter->compressed_buf_cache)
			compressed_buf = iter->compressed_buf_cache;
		else
		{
			compressed_buf	= palloc(TP_MAX_COMPRESSED_BLOCK_SIZE);
			free_compressed = true;
		}

		tp_segment_read_compressed_block(
				iter->reader,
				iter->skip_entry.posting_offset,
				block_size,
				compressed_buf);

		/* Ensure fallback buffer is large enough */
		if (block_size > iter->fallback_block_size)
		{
			if (iter->fallback_block)
				pfree(iter->fallback_block);
			iter->fallback_block	  = palloc(block_bytes);
			iter->fallback_block_size = block_size;
		}

		/* Decompress into fallback buffer */
		tp_decompress_block(
				compressed_buf, block_size, 0, iter->fallback_block);

		if (free_compressed)
			pfree(compressed_buf);
		iter->block_postings = iter->fallback_block;
	}
	else
	{
		/*
		 * Uncompressed block: try zero-copy direct access.
		 * TpBlockPosting requires 4-byte alignment (due to uint32 doc_id).
		 * If the data address is misaligned, fall back to copying.
		 */
		if (!iter->force_copy &&
			tp_segment_get_direct(
					iter->reader,
					iter->skip_entry.posting_offset,
					block_bytes,
					&iter->block_access) &&
			((uintptr_t)iter->block_access.data % sizeof(uint32)) == 0)
		{
			/* Zero-copy: point directly into the page buffer */
			iter->block_postings   = (TpBlockPosting *)iter->block_access.data;
			iter->has_block_access = true;
		}
		else
		{
			/* Release direct access if we got it but it's misaligned */
			if (iter->block_access.data != NULL)
				tp_segment_release_direct(&iter->block_access);
			/* Fallback: block spans page boundary, must copy */
			if (block_size > iter->fallback_block_size)
			{
				if (iter->fallback_block)
					pfree(iter->fallback_block);
				iter->fallback_block	  = palloc(block_bytes);
				iter->fallback_block_size = block_size;
			}

			tp_segment_read(
					iter->reader,
					iter->skip_entry.posting_offset,
					iter->fallback_block,
					block_bytes);

			iter->block_postings = iter->fallback_block;
		}
	}

	iter->current_in_block = 0;
	return true;
}

/*
 * Get next posting from iterator.
 * Converts block posting to TpSegmentPosting for scoring compatibility.
 * Returns false when no more postings.
 */
bool
tp_segment_posting_iterator_next(
		TpSegmentPostingIterator *iter, TpSegmentPosting **posting)
{
	TpBlockPosting *bp;
	uint32			doc_id;

	if (iter->finished || !iter->initialized)
		return false;

	/* Load first block if needed */
	if (iter->block_postings == NULL)
	{
		if (!tp_segment_posting_iterator_load_block(iter))
		{
			/* load_block only fails on corrupted segment data */
			if (iter->has_block_access)
			{
				tp_segment_release_direct(&iter->block_access);
				iter->has_block_access = false;
			}
			iter->finished = true;
			return false;
		}
	}

	/* Move to next block if current is exhausted */
	while (iter->current_in_block >= iter->skip_entry.doc_count)
	{
		iter->current_block++;
		if (iter->current_block >= iter->dict_entry.block_count)
		{
			/* Release block access before finishing */
			if (iter->has_block_access)
			{
				tp_segment_release_direct(&iter->block_access);
				iter->has_block_access = false;
			}
			iter->finished = true;
			return false;
		}
		if (!tp_segment_posting_iterator_load_block(iter))
		{
			/* load_block only fails on corrupted segment data */
			if (iter->has_block_access)
			{
				tp_segment_release_direct(&iter->block_access);
				iter->has_block_access = false;
			}
			iter->finished = true;
			return false;
		}
	}

	/* Get current posting from block */
	bp	   = &iter->block_postings[iter->current_in_block];
	doc_id = bp->doc_id;

	/* Always store doc_id for deferred CTID resolution */
	iter->output_posting.doc_id = doc_id;

	/*
	 * Look up CTID from segment-level cached arrays if available.
	 * By default, CTIDs are not pre-loaded and will be resolved later
	 * via tp_segment_lookup_ctid.
	 */
	if (iter->reader->cached_ctid_pages != NULL &&
		doc_id < iter->reader->cached_num_docs)
	{
		ItemPointerData tmp;
		ItemPointerSet(
				&tmp,
				iter->reader->cached_ctid_pages[doc_id],
				iter->reader->cached_ctid_offsets[doc_id]);
		memcpy(&iter->output_posting.ctid, &tmp, sizeof(ItemPointerData));
	}
	else
	{
		/* Mark CTID invalid - will be resolved later */
		ItemPointerData tmp;
		ItemPointerSetInvalid(&tmp);
		memcpy(&iter->output_posting.ctid, &tmp, sizeof(ItemPointerData));
	}

	/* Build output posting (fieldnorm is inline in bp) */
	iter->output_posting.frequency	= bp->frequency;
	iter->output_posting.doc_length = decode_fieldnorm(bp->fieldnorm);

	*posting = &iter->output_posting;
	iter->current_in_block++;
	return true;
}

/*
 * Free iterator resources.
 */
void
tp_segment_posting_iterator_free(TpSegmentPostingIterator *iter)
{
	/* Release direct block access if active */
	if (iter->has_block_access)
	{
		tp_segment_release_direct(&iter->block_access);
		iter->has_block_access = false;
	}

	/* Free fallback buffer if allocated */
	if (iter->fallback_block)
	{
		pfree(iter->fallback_block);
		iter->fallback_block = NULL;
	}

	/*
	 * Note: cached_skip_entries and compressed_buf_cache are borrowed
	 * pointers owned by the BMW caller.  Do NOT free them here.
	 */
	iter->cached_skip_entries  = NULL;
	iter->compressed_buf_cache = NULL;
	iter->block_postings	   = NULL;
}

/*
 * Get current doc ID from iterator.
 * Returns UINT32_MAX if iterator is finished or not positioned.
 */
uint32
tp_segment_posting_iterator_current_doc_id(TpSegmentPostingIterator *iter)
{
	if (iter->finished || !iter->initialized || iter->block_postings == NULL)
		return UINT32_MAX;

	if (iter->current_in_block >= iter->skip_entry.doc_count)
		return UINT32_MAX;

	return iter->block_postings[iter->current_in_block].doc_id;
}

/*
 * Seek iterator to target doc ID or the first doc ID >= target.
 * Returns true if a posting was found, false if exhausted.
 *
 * Uses binary search on skip entries (each has last_doc_id) to find
 * the right block, then linear scan within the block. This is the
 * core operation for WAND-style doc-ID ordered traversal.
 */
bool
tp_segment_posting_iterator_seek(
		TpSegmentPostingIterator *iter,
		uint32					  target_doc_id,
		TpSegmentPosting		**posting)
{
	uint32		block_count;
	int			left, right, mid;
	uint32		target_block;
	uint32		step;
	TpSkipEntry skip;

	if (!iter->initialized || iter->finished)
		return false;

	block_count = iter->dict_entry.block_count;

	/*
	 * Binary search skip entries to find block containing target_doc_id.
	 * Each skip entry has last_doc_id = maximum doc ID in that block.
	 * We want the first block where last_doc_id >= target_doc_id.
	 */
	left  = 0;
	right = block_count - 1;

	/*
	 * A target beyond the loaded block cannot occur in an earlier block.
	 * Probe nearby blocks first because Boolean intersections seek
	 * monotonically and usually advance only a few posting blocks.
	 */
	if (iter->block_postings != NULL &&
		target_doc_id > iter->skip_entry.last_doc_id)
	{
		if (iter->current_block + 1 >= block_count)
		{
			iter->finished = true;
			return false;
		}

		left  = iter->current_block + 1;
		right = left;
		step  = 1;

		for (;;)
		{
			tp_segment_read_skip_entry(
					iter->reader,
					iter->dict_entry.skip_index_offset,
					right,
					&skip);

			if (skip.last_doc_id >= target_doc_id ||
				right == (int)block_count - 1)
				break;

			left = right + 1;
			if (step >= block_count - 1 - right)
				right = block_count - 1;
			else
				right += step;
			step *= 2;
		}
	}

	while (left < right)
	{
		mid = left + (right - left) / 2;

		/* Read skip entry to get last_doc_id */
		tp_segment_read_skip_entry(
				iter->reader, iter->dict_entry.skip_index_offset, mid, &skip);

		if (skip.last_doc_id < target_doc_id)
		{
			/* Target is past this block */
			left = mid + 1;
		}
		else
		{
			/* Target might be in this block or earlier */
			right = mid;
		}
	}

	target_block = left;

	/* Check if target is past all blocks */
	if (target_block >= block_count)
	{
		iter->finished = true;
		return false;
	}

	/* Load the target block */
	iter->current_block	   = target_block;
	iter->current_in_block = 0;
	iter->finished		   = false;

	if (!tp_segment_posting_iterator_load_block(iter))
	{
		iter->finished = true;
		return false;
	}

	/* Linear scan within block to find target or first doc >= target */
	while (iter->current_in_block < iter->skip_entry.doc_count)
	{
		TpBlockPosting *bp = &iter->block_postings[iter->current_in_block];

		if (bp->doc_id >= target_doc_id)
		{
			/* Found it - convert to output posting */
			iter->output_posting.doc_id = bp->doc_id;

			/* Resolve CTID if cached, otherwise leave invalid for later */
			if (iter->reader->cached_ctid_pages != NULL &&
				bp->doc_id < iter->reader->cached_num_docs)
			{
				ItemPointerData tmp;
				ItemPointerSet(
						&tmp,
						iter->reader->cached_ctid_pages[bp->doc_id],
						iter->reader->cached_ctid_offsets[bp->doc_id]);
				memcpy(&iter->output_posting.ctid,
					   &tmp,
					   sizeof(ItemPointerData));
			}
			else
			{
				ItemPointerData tmp;
				ItemPointerSetInvalid(&tmp);
				memcpy(&iter->output_posting.ctid,
					   &tmp,
					   sizeof(ItemPointerData));
			}

			iter->output_posting.frequency	= bp->frequency;
			iter->output_posting.doc_length = decode_fieldnorm(bp->fieldnorm);

			*posting = &iter->output_posting;
			return true;
		}

		iter->current_in_block++;
	}

	/*
	 * Exhausted this block without finding target.
	 * This shouldn't happen if last_doc_id was correct, but handle it
	 * by moving to next block and trying next().
	 */
	iter->current_block++;
	if (iter->current_block >= block_count)
	{
		iter->finished = true;
		return false;
	}

	/* Load next block and return first posting */
	iter->current_in_block = 0;
	return tp_segment_posting_iterator_next(iter, posting);
}

/*
 * Sum doc_freq for a term across all segments.
 */
uint32
tp_segment_roots_get_doc_freq(
		Relation		   index,
		const BlockNumber *roots,
		uint32			   root_count,
		const char		  *term)
{
	TpSegmentReader *reader		 = NULL;
	uint32			 doc_freq	 = 0;
	char			*term_buffer = NULL;
	uint32			 buffer_size = 0;

	for (uint32 root_idx = 0; root_idx < root_count; root_idx++)
	{
		TpSegmentHeader *header;
		TpDictionary	 dict_header;
		int				 left, right;

		reader = tp_segment_open(index, roots[root_idx]);
		if (!reader)
			ereport(ERROR,
					(errcode(ERRCODE_INDEX_CORRUPTED),
					 errmsg("could not open BM25 segment %u",
							roots[root_idx])));

		header = reader->header;
		if (header->num_terms == 0 || header->dictionary_offset == 0)
		{
			tp_segment_close(reader);
			continue;
		}

		tp_segment_read(
				reader,
				header->dictionary_offset,
				&dict_header,
				sizeof(dict_header.num_terms));

		left  = 0;
		right = dict_header.num_terms - 1;

		while (left <= right)
		{
			TpStringEntry string_entry;
			int			  cmp;
			uint32		  string_offset_value;
			uint64		  string_offset;
			int			  mid = left + (right - left) / 2;

			tp_segment_read(
					reader,
					header->dictionary_offset + sizeof(dict_header.num_terms) +
							(mid * sizeof(uint32)),
					&string_offset_value,
					sizeof(uint32));

			string_offset = header->strings_offset + string_offset_value;

			tp_segment_read(
					reader,
					string_offset,
					&string_entry.length,
					sizeof(uint32));

			if (string_entry.length > TP_MAX_TERM_LENGTH)
				ereport(ERROR,
						(errcode(ERRCODE_DATA_CORRUPTED),
						 errmsg("corrupt segment: term length %u "
								"exceeds maximum",
								string_entry.length)));

			if (string_entry.length + 1 > buffer_size)
			{
				if (term_buffer)
					pfree(term_buffer);
				buffer_size = string_entry.length + 1;
				term_buffer = palloc(buffer_size);
			}

			tp_segment_read(
					reader,
					string_offset + sizeof(uint32),
					term_buffer,
					string_entry.length);
			term_buffer[string_entry.length] = '\0';

			cmp = strcmp(term, term_buffer);

			if (cmp == 0)
			{
				TpDictEntry dict_entry;
				tp_segment_read_dict_entry(reader, header, mid, &dict_entry);
				doc_freq += dict_entry.doc_freq;
				break;
			}
			else if (cmp < 0)
			{
				right = mid - 1;
			}
			else
			{
				left = mid + 1;
			}
		}

		tp_segment_close(reader);
	}

	if (term_buffer)
		pfree(term_buffer);

	return doc_freq;
}

/*
 * Batch lookup doc_freq for multiple terms across explicit segment roots.
 * Opens each segment ONCE and looks up all terms, avoiding
 * O(terms * segments) segment opens.
 *
 * doc_freqs array should be pre-initialized (typically to 0 or memtable
 * counts). This function ADDS segment doc_freqs to existing values.
 */
void
tp_batch_get_segment_roots_doc_freq(
		Relation		   index,
		const BlockNumber *roots,
		uint32			   root_count,
		char			 **terms,
		int				   term_count,
		uint32			  *doc_freqs)
{
	char  *term_buffer = NULL;
	uint32 buffer_size = 0;

	for (uint32 root_idx = 0; root_idx < root_count; root_idx++)
	{
		TpSegmentReader *reader;
		TpSegmentHeader *header;
		TpDictionary	 dict_header;
		int				 term_idx;

		/* Open segment ONCE for all terms */
		reader = tp_segment_open(index, roots[root_idx]);
		if (!reader)
			ereport(ERROR,
					(errcode(ERRCODE_INDEX_CORRUPTED),
					 errmsg("could not open BM25 segment %u",
							roots[root_idx])));

		header = reader->header;

		if (header->num_terms == 0 || header->dictionary_offset == 0)
		{
			tp_segment_close(reader);
			continue;
		}

		/* Read dictionary header once per segment */
		tp_segment_read(
				reader,
				header->dictionary_offset,
				&dict_header,
				sizeof(dict_header.num_terms));

		/* Look up each term in this segment */
		for (term_idx = 0; term_idx < term_count; term_idx++)
		{
			const char *term  = terms[term_idx];
			int			left  = 0;
			int			right = dict_header.num_terms - 1;

			/* Binary search for term in dictionary */
			while (left <= right)
			{
				int	   mid = left + (right - left) / 2;
				uint32 string_offset_value;
				uint64 string_offset;
				uint32 string_length;
				int	   cmp;

				tp_segment_read(
						reader,
						header->dictionary_offset +
								sizeof(dict_header.num_terms) +
								(mid * sizeof(uint32)),
						&string_offset_value,
						sizeof(uint32));

				string_offset = header->strings_offset + string_offset_value;

				tp_segment_read(
						reader, string_offset, &string_length, sizeof(uint32));

				if (string_length > TP_MAX_TERM_LENGTH)
					ereport(ERROR,
							(errcode(ERRCODE_DATA_CORRUPTED),
							 errmsg("corrupt segment: term length %u "
									"exceeds maximum",
									string_length)));

				if (string_length + 1 > buffer_size)
				{
					if (term_buffer)
						pfree(term_buffer);
					buffer_size = string_length + 1;
					term_buffer = palloc(buffer_size);
				}

				tp_segment_read(
						reader,
						string_offset + sizeof(uint32),
						term_buffer,
						string_length);
				term_buffer[string_length] = '\0';

				cmp = strcmp(term, term_buffer);

				if (cmp == 0)
				{
					/* Found - read dict entry and add doc_freq */
					TpDictEntry dict_entry;
					tp_segment_read_dict_entry(
							reader, header, mid, &dict_entry);
					doc_freqs[term_idx] += dict_entry.doc_freq;
					break;
				}
				else if (cmp < 0)
				{
					right = mid - 1;
				}
				else
				{
					left = mid + 1;
				}
			}
		}

		tp_segment_close(reader);
	}

	if (term_buffer)
		pfree(term_buffer);
}
