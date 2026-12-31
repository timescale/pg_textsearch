/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * build_context.c - Arena-based build context for CREATE INDEX
 *
 * See build_context.h for design overview.
 */
#include <postgres.h>

#include <access/generic_xlog.h>
#include <common/hashfn.h>
#include <inttypes.h>
#include <storage/buffile.h>
#include <storage/bufmgr.h>
#include <storage/shmem.h>
#include <utils/memutils.h>

#include "access/build_context.h"
#include "constants.h"
#include "memtable/arena.h"
#include "memtable/expull.h"
#include "segment/alive_bitset.h"
#include "segment/compression.h"
#include "segment/fieldnorm.h"
#include "segment/io.h"
#include "segment/pagemapper.h"
#include "segment/segment.h"

/* Forward declarations for hash table support */
static uint32 build_term_hash(const void *key, Size keysize);
static int build_term_match(const void *key1, const void *key2, Size keysize);

/* Comparison function for sorting terms */
static int build_term_info_cmp(const void *a, const void *b);

/* GUC: compression for segments */
extern bool tp_compress_segments;

typedef struct TpBuildTermBlockInfo
{
	uint64 posting_offset;
	uint32 skip_entry_start;
	uint32 block_count;
	uint32 doc_freq;
} TpBuildTermBlockInfo;

static void
build_context_initialize(TpBuildContext *ctx)
{
	HASHCTL info;

	Assert(CurrentMemoryContext == ctx->memory_context);

	ctx->arena = tp_arena_create();

	memset(&info, 0, sizeof(info));
	info.keysize   = sizeof(TpTermKey);
	info.entrysize = sizeof(TpBuildTermEntry);
	info.hash	   = build_term_hash;
	info.match	   = build_term_match;
	info.hcxt	   = ctx->memory_context;
	ctx->terms_ht  = hash_create(
			 "build_terms",
			 16384,
			 &info,
			 HASH_ELEM | HASH_FUNCTION | HASH_COMPARE | HASH_CONTEXT);

	ctx->docs_capacity = TP_BUILD_INITIAL_DOCS;
	ctx->fieldnorms	   = palloc0(
			   tp_docmap_matrix_size(ctx->field_count, ctx->docs_capacity));
	ctx->field_stats = palloc0(ctx->field_count * sizeof(*ctx->field_stats));
	ctx->ctids		 = palloc(ctx->docs_capacity * sizeof(ItemPointerData));
	ctx->num_docs	 = 0;
	ctx->num_terms	 = 0;
	ctx->posting_blocks = 0;
	ctx->total_len		= 0;
}

/*
 * Create a new build context.
 */
TpBuildContext *
tp_build_context_create(Size budget, uint16 field_count)
{
	TpBuildContext *ctx;
	MemoryContext	oldctx;

	if (field_count == 0 || field_count > INDEX_MAX_KEYS)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("invalid bm25 field count %u", field_count)));

	ctx					= palloc0(sizeof(TpBuildContext));
	ctx->budget			= budget;
	ctx->field_count	= field_count;
	ctx->memory_context = AllocSetContextCreate(
			CurrentMemoryContext, "build batch", ALLOCSET_DEFAULT_SIZES);

	oldctx = MemoryContextSwitchTo(ctx->memory_context);
	PG_TRY();
	{
		build_context_initialize(ctx);
	}
	PG_CATCH();
	{
		MemoryContextSwitchTo(oldctx);
		MemoryContextDelete(ctx->memory_context);
		pfree(ctx);
		PG_RE_THROW();
	}
	PG_END_TRY();
	MemoryContextSwitchTo(oldctx);

	return ctx;
}

/*
 * Hash function: hash the string content pointed to by the key.
 */
static uint32
build_term_hash(const void *key, Size keysize)
{
	const TpTermKey *term_key = (const TpTermKey *)key;
	uint32			 hash;

	(void)keysize;
	hash = DatumGetUInt32(hash_any(
			(const unsigned char *)term_key->lexeme, term_key->lexeme_len));
	return hash ^ (((uint32)term_key->field_id << 16) | term_key->field_id);
}

/*
 * Match function: compare the string content pointed to by keys.
 */
static int
build_term_match(const void *key1, const void *key2, Size keysize)
{
	const TpTermKey *t1 = (const TpTermKey *)key1;
	const TpTermKey *t2 = (const TpTermKey *)key2;

	(void)keysize;
	return tp_term_key_compare(t1, t2);
}

/*
 * Grow the flat document arrays when capacity is exceeded.
 */
static void
build_context_grow_docs(TpBuildContext *ctx)
{
	uint32 new_capacity = tp_grow_capacity(
			ctx->docs_capacity, TP_BUILD_INITIAL_DOCS, "documents");

	ctx->fieldnorms = tp_docmap_matrix_grow(
			ctx->fieldnorms,
			ctx->field_count,
			ctx->docs_capacity,
			new_capacity);
	ctx->ctids = repalloc_huge(
			ctx->ctids, mul_size((Size)new_capacity, sizeof(ItemPointerData)));
	ctx->docs_capacity = new_capacity;
}

/*
 * Add a single document's terms to the build context.
 */
uint32
tp_build_context_add_document(
		TpBuildContext		  *ctx,
		ItemPointer			   ctid,
		const TpAnalyzedField *fields,
		uint16				   field_count)
{
	uint32		  doc_id;
	TpFieldId	  field_id;
	MemoryContext oldctx;

	Assert(ctx != NULL);
	Assert(ctid != NULL);
	Assert(fields != NULL);

	oldctx = MemoryContextSwitchTo(ctx->memory_context);
	PG_TRY();
	{
		/* Assign sequential doc_id (UINT32_MAX reserved as sentinel) */
		if (ctx->num_docs >= UINT32_MAX - 1)
			ereport(ERROR,
					(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
					 errmsg("too many documents in segment (max %u)",
							UINT32_MAX - 1)));

		if (ctx->num_docs >= ctx->docs_capacity)
			build_context_grow_docs(ctx);

		if (field_count != ctx->field_count)
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 errmsg("bm25 analyzed field count %u does not match "
							"build "
							"context field count %u",
							field_count,
							ctx->field_count)));

		doc_id = ctx->num_docs;

		ctx->ctids[doc_id] = *ctid;
		ctx->num_docs++;

		for (field_id = 0; field_id < field_count; field_id++)
		{
			const TpAnalyzedField *field = &fields[field_id];
			uint8				   norm = encode_fieldnorm(field->token_count);
			uint32				   i;

			if (field->field_id != field_id)
				ereport(ERROR,
						(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
						 errmsg("bm25 analyzed field ID %u does not match "
								"ordinal "
								"%u",
								field->field_id,
								field_id)));

			ctx->fieldnorms[tp_field_major_offset(
					field_id, doc_id, ctx->docs_capacity)] = norm;
			if (field->token_count > 0)
				ctx->field_stats[field_id].populated_docs++;
			ctx->field_stats[field_id].total_tokens += field->token_count;
			ctx->total_len += field->token_count;

			for (i = 0; i < field->term_count; i++)
			{
				TpBuildTermEntry *entry;
				bool			  found;
				TpTermKey		  term_key;

				term_key = tp_term_key_make(
						field_id, field->terms[i], strlen(field->terms[i]));
				entry = hash_search(
						ctx->terms_ht, &term_key, HASH_ENTER, &found);

				if (!found)
				{
					ArenaAddr str_addr;
					char	 *arena_str;
					uint32	  len = term_key.lexeme_len;

					str_addr  = tp_arena_alloc(ctx->arena, len + 1);
					arena_str = tp_arena_get_ptr(ctx->arena, str_addr);
					memcpy(arena_str, field->terms[i], len + 1);

					entry->key = tp_term_key_make(field_id, arena_str, len);
					tp_expull_init(&entry->expull);
					ctx->num_terms++;
				}

				if (entry->expull.num_entries % TP_BLOCK_SIZE == 0)
					ctx->posting_blocks++;

				tp_expull_append(
						ctx->arena,
						&entry->expull,
						doc_id,
						tp_posting_frequency(field->frequencies[i]),
						norm);
			}
		}
	}
	PG_CATCH();
	{
		MemoryContextSwitchTo(oldctx);
		PG_RE_THROW();
	}
	PG_END_TRY();
	MemoryContextSwitchTo(oldctx);

	return doc_id;
}

static Size
build_scratch_allocation(Size bytes)
{
	if (bytes == 0)
		return 0;

	return add_size(MAXALIGN(bytes), MAXALIGN(sizeof(void *)));
}

static Size
build_context_serialization_scratch(TpBuildContext *ctx)
{
	Size   scratch;
	Size   doc_capacity;
	uint32 skip_capacity;

	scratch = ALLOCSET_DEFAULT_INITSIZE;

	scratch = add_size(
			scratch,
			build_scratch_allocation(
					mul_size(ctx->num_terms, sizeof(TpBuildTermInfo))));
	scratch = add_size(
			scratch,
			build_scratch_allocation(
					mul_size(ctx->num_terms, sizeof(uint32))));
	scratch = add_size(
			scratch,
			build_scratch_allocation(
					mul_size(ctx->num_terms, sizeof(TpBuildTermBlockInfo))));
	scratch = add_size(
			scratch,
			build_scratch_allocation(tp_dictionary_size(ctx->num_terms)));

	skip_capacity = 1024;
	while ((uint64)skip_capacity < ctx->posting_blocks)
		skip_capacity =
				tp_grow_capacity(skip_capacity, 1024, "posting blocks");
	scratch = add_size(
			scratch,
			build_scratch_allocation(
					mul_size((Size)skip_capacity, sizeof(TpSkipEntry))));

	doc_capacity = ctx->docs_capacity;
	scratch		 = add_size(
			 scratch,
			 build_scratch_allocation(mul_size(doc_capacity, sizeof(uint32))));
	scratch = add_size(
			scratch,
			build_scratch_allocation(mul_size(doc_capacity, sizeof(uint16))));
	scratch = add_size(
			scratch,
			build_scratch_allocation(tp_alive_bitset_size(doc_capacity)));

	return scratch;
}

bool
tp_build_context_should_flush(TpBuildContext *ctx)
{
	Size docs_usage;
	Size live_bytes;
	Size required_bytes;
	Size scratch_bytes;

	Assert(ctx != NULL);

	if (ctx->budget == 0)
		return false;

	if (!ctx->account_full_allocation)
	{
		docs_usage = add_size(
				tp_docmap_matrix_size(ctx->field_count, ctx->docs_capacity),
				mul_size(ctx->docs_capacity, sizeof(*ctx->ctids)));
		required_bytes = add_size(tp_arena_mem_usage(ctx->arena), docs_usage);
		return required_bytes >= ctx->budget;
	}

	live_bytes	   = MemoryContextMemAllocated(ctx->memory_context, true);
	scratch_bytes  = build_context_serialization_scratch(ctx);
	required_bytes = add_size(live_bytes, scratch_bytes);

	return required_bytes >= ctx->budget;
}

Size
tp_build_context_minimum_budget(TpBuildContext *ctx)
{
	Size live_bytes;
	Size required_bytes;

	Assert(ctx != NULL);

	live_bytes = MemoryContextMemAllocated(ctx->memory_context, true);
	required_bytes =
			add_size(live_bytes, build_context_serialization_scratch(ctx));

	return required_bytes;
}

/*
 * Comparison function for sorting TpBuildTermInfo by term key.
 */
static int
build_term_info_cmp(const void *a, const void *b)
{
	const TpBuildTermInfo *ta = (const TpBuildTermInfo *)a;
	const TpBuildTermInfo *tb = (const TpBuildTermInfo *)b;

	return tp_term_key_compare(&ta->key, &tb->key);
}

/*
 * Build a sorted term array from the build context.
 */
TpBuildTermInfo *
tp_build_context_get_sorted_terms(TpBuildContext *ctx, uint32 *num_terms)
{
	HASH_SEQ_STATUS	  status;
	TpBuildTermEntry *entry;
	TpBuildTermInfo	 *terms;
	uint32			  count;
	uint32			  i;

	count = hash_get_num_entries(ctx->terms_ht);
	if (count == 0)
	{
		*num_terms = 0;
		return NULL;
	}

	terms = palloc_extended(count * sizeof(TpBuildTermInfo), MCXT_ALLOC_HUGE);
	i	  = 0;

	hash_seq_init(&status, ctx->terms_ht);
	while ((entry = hash_seq_search(&status)) != NULL)
	{
		Assert(i < count);
		terms[i].key	  = entry->key;
		terms[i].expull	  = &entry->expull;
		terms[i].doc_freq = entry->expull.num_entries;
		i++;
	}

	Assert(i == count);

	/* Sort lexicographically */
	qsort(terms, count, sizeof(TpBuildTermInfo), build_term_info_cmp);

	*num_terms = count;
	return terms;
}

static void
validate_build_terms(TpBuildTermInfo *terms, uint32 num_terms)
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
		uint64 entry_size = tp_string_pool_entry_size(terms[i].key.lexeme_len);
		uint64 blocks	  = tp_posting_block_count(terms[i].doc_freq);

		if (tp_string_pool_offset_overflows(string_pos, entry_size))
			ereport(ERROR,
					(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
					 errmsg("pg_textsearch: segment string pool exceeds the "
							"4 GiB format limit")));
		string_pos += entry_size;

		if (blocks > TP_MAX_GROWABLE_CAPACITY - skip_entries)
			ereport(ERROR,
					(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
					 errmsg("pg_textsearch: segment exceeds %u posting blocks",
							TP_MAX_GROWABLE_CAPACITY)));
		skip_entries += blocks;
	}
}

/*
 * Write a segment from the build context.
 *
 * This mirrors tp_write_segment() but reads from the arena/EXPULL
 * instead of DSA/dshash. Doc IDs are already sequential (assigned
 * during add_document), so no docmap hash lookup is needed.
 */
BlockNumber
tp_write_segment_from_build_ctx(TpBuildContext *ctx, Relation index)
{
	TpBuildTermInfo	 *terms;
	uint32			  num_terms;
	BlockNumber		  header_block;
	BlockNumber		  page_index_root;
	TpSegmentWriter	  writer;
	TpSegmentHeader	  header;
	TpDictionary	  dict;
	TpFieldTermStarts fields = {0};

	uint32 *string_offsets;
	uint64	string_pos;
	uint32	i;
	Buffer	header_buf;
	Page	header_page;

	/* Per-term block tracking (same as tp_write_segment). */
	TpBuildTermBlockInfo *term_blocks;

	/* Accumulated skip entries */
	TpSkipEntry *all_skip_entries;
	uint32		 skip_entries_count;
	uint32		 skip_entries_capacity;

	/* Get sorted terms */
	terms = tp_build_context_get_sorted_terms(ctx, &num_terms);
	validate_build_terms(terms, num_terms);

	/* Initialize writer */
	tp_segment_writer_init(&writer, index);

	if (writer.pages_allocated == 0)
		elog(ERROR,
			 "tp_write_segment_from_build_ctx: "
			 "Failed to allocate first page");

	header_block = writer.pages[0];

	/* Initialize header */
	memset(&header, 0, sizeof(TpSegmentHeader));
	header.magic			  = TP_SEGMENT_MAGIC;
	header.version			  = TP_SEGMENT_FORMAT_VERSION;
	header.created_at		  = GetCurrentTimestamp();
	header.num_pages		  = 0;
	header.num_terms		  = num_terms;
	header.level			  = 0;
	header.next_segment		  = InvalidBlockNumber;
	header.num_docs			  = ctx->num_docs;
	header.total_tokens		  = ctx->total_len;
	header.field_count		  = ctx->field_count;
	header._field_padding	  = 0;
	header.field_stats_offset = 0;

	/* Dictionary immediately follows header */
	header.dictionary_offset = sizeof(TpSegmentHeader);

	/* Write placeholder header */
	tp_segment_writer_write(&writer, &header, sizeof(TpSegmentHeader));

	/* Write dictionary section */
	dict.num_terms = num_terms;
	tp_segment_writer_write(
			&writer, &dict, offsetof(TpDictionary, string_offsets));

	/* Build string offsets */
	string_offsets = palloc_extended(
			num_terms * sizeof(uint32), MCXT_ALLOC_HUGE | MCXT_ALLOC_ZERO);
	string_pos = 0;
	for (i = 0; i < num_terms; i++)
	{
		uint64 entry_size = tp_string_pool_entry_size(terms[i].key.lexeme_len);

		if (tp_string_pool_offset_overflows(string_pos, entry_size))
			ereport(ERROR,
					(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
					 errmsg("pg_textsearch: segment string pool exceeds the "
							"4 GiB format limit"),
					 errhint("The corpus vocabulary is too large for a "
							 "single segment.")));

		string_offsets[i] = (uint32)string_pos;
		string_pos += entry_size;
	}

	/* Write string offsets array */
	tp_segment_writer_write(
			&writer, string_offsets, num_terms * sizeof(uint32));

	/* Write string pool */
	header.strings_offset = writer.current_offset;
	for (i = 0; i < num_terms; i++)
	{
		uint32 length	   = terms[i].key.lexeme_len;
		uint32 dict_offset = (uint32)((uint64)i * sizeof(TpDictEntry));

		tp_record_field_start(&fields, terms[i].key.field_id, i);
		tp_segment_writer_write(&writer, &length, sizeof(uint32));
		tp_segment_writer_write(&writer, terms[i].key.lexeme, length);
		tp_segment_writer_write(&writer, &dict_offset, sizeof(uint32));
	}

	/* Record entries offset */
	header.entries_offset = writer.current_offset;

	/* Write placeholder dict entries */
	{
		TpDictEntry placeholder;

		memset(&placeholder, 0, sizeof(TpDictEntry));
		for (i = 0; i < num_terms; i++)
			tp_segment_writer_write(
					&writer, &placeholder, sizeof(TpDictEntry));
	}

	/* Postings start here */
	header.postings_offset = writer.current_offset;

	/* Initialize per-term tracking and skip entry accumulator */
	term_blocks = palloc_extended(
			num_terms * sizeof(TpBuildTermBlockInfo),
			MCXT_ALLOC_HUGE | MCXT_ALLOC_ZERO);

	skip_entries_capacity = 1024;
	skip_entries_count	  = 0;
	all_skip_entries = palloc(skip_entries_capacity * sizeof(TpSkipEntry));

	/*
	 * Streaming pass: for each term, read postings from EXPULL
	 * and write compressed blocks.
	 */
	for (i = 0; i < num_terms; i++)
	{
		TpExpullReader reader;
		uint32		   doc_count;
		uint32		   block_idx;
		uint32		   num_blocks;

		/* Record where this term's postings start */
		term_blocks[i].posting_offset	= writer.current_offset;
		term_blocks[i].skip_entry_start = skip_entries_count;

		doc_count				= terms[i].expull->num_entries;
		term_blocks[i].doc_freq = terms[i].doc_freq;

		if (doc_count == 0)
		{
			term_blocks[i].block_count = 0;
			continue;
		}

		num_blocks				   = (uint32)tp_posting_block_count(doc_count);
		term_blocks[i].block_count = num_blocks;

		/* Initialize EXPULL reader for this term */
		tp_expull_reader_init(&reader, ctx->arena, terms[i].expull);

		/* Process posting blocks */
		for (block_idx = 0; block_idx < num_blocks; block_idx++)
		{
			TpExpullEntry  entries[TP_BLOCK_SIZE];
			TpBlockPosting block_postings[TP_BLOCK_SIZE];
			TpSkipEntry	   skip;
			uint32		   nread;
			uint32		   j;
			uint16		   max_tf	  = 0;
			uint8		   min_norm	  = 255;
			uint32		   last_docid = 0;

			/* Read a block of entries from EXPULL */
			nread = tp_expull_reader_read(&reader, entries, TP_BLOCK_SIZE);
			Assert(nread > 0);

			/* Convert to TpBlockPosting format */
			for (j = 0; j < nread; j++)
			{
				block_postings[j].doc_id	= entries[j].doc_id;
				block_postings[j].frequency = entries[j].frequency;
				block_postings[j].fieldnorm = entries[j].fieldnorm;
				block_postings[j].reserved	= 0;

				/* Track block stats */
				if (entries[j].doc_id > last_docid)
					last_docid = entries[j].doc_id;
				if (entries[j].frequency > max_tf)
					max_tf = entries[j].frequency;
				if (entries[j].fieldnorm < min_norm)
					min_norm = entries[j].fieldnorm;
			}

			/* Build skip entry */
			skip.last_doc_id	= last_docid;
			skip.doc_count		= (uint8)nread;
			skip.block_max_tf	= max_tf;
			skip.block_max_norm = min_norm;
			skip.posting_offset = writer.current_offset;
			memset(skip.reserved, 0, sizeof(skip.reserved));

			/* Write posting block */
			if (tp_compress_segments)
			{
				uint8  compressed[TP_MAX_COMPRESSED_BLOCK_SIZE];
				uint32 compressed_size;

				compressed_size =
						tp_compress_block(block_postings, nread, compressed);
				skip.flags = TP_BLOCK_FLAG_DELTA;
				tp_segment_writer_write(&writer, compressed, compressed_size);
			}
			else
			{
				skip.flags = TP_BLOCK_FLAG_UNCOMPRESSED;
				tp_segment_writer_write(
						&writer,
						block_postings,
						nread * sizeof(TpBlockPosting));
			}

			/* Accumulate skip entry */
			if (skip_entries_count >= skip_entries_capacity)
			{
				skip_entries_capacity = tp_grow_capacity(
						skip_entries_capacity, 1024, "posting blocks");
				all_skip_entries = repalloc_huge(
						all_skip_entries,
						mul_size(
								(Size)skip_entries_capacity,
								sizeof(TpSkipEntry)));
			}
			all_skip_entries[skip_entries_count++] = skip;
		}
	}

	/* Write skip index */
	header.skip_index_offset = writer.current_offset;
	if (skip_entries_count > 0)
		tp_segment_writer_write(
				&writer,
				all_skip_entries,
				skip_entries_count * sizeof(TpSkipEntry));

	/* Write per-field statistics */
	header.field_stats_offset = writer.current_offset;
	tp_segment_writer_write(
			&writer,
			ctx->field_stats,
			ctx->field_count * sizeof(TpSegmentFieldStats));
	tp_segment_writer_write(
			&writer,
			tp_finish_field_starts(&fields, &header),
			ctx->field_count * sizeof(uint32));

	/* Write fieldnorm table */
	header.fieldnorm_offset = writer.current_offset;
	if (ctx->num_docs > 0)
	{
		for (uint16 field_id = 0; field_id < ctx->field_count; field_id++)
			tp_segment_writer_write(
					&writer,
					ctx->fieldnorms + tp_field_major_offset(
											  field_id, 0, ctx->docs_capacity),
					ctx->num_docs);
	}

	/* Write CTID pages array (BlockNumber per doc) */
	header.ctid_pages_offset = writer.current_offset;
	{
		uint32 *ctid_pages = palloc_extended(
				ctx->num_docs * sizeof(uint32), MCXT_ALLOC_HUGE);

		for (i = 0; i < ctx->num_docs; i++)
			ctid_pages[i] = ItemPointerGetBlockNumber(&ctx->ctids[i]);
		tp_segment_writer_write(
				&writer, ctid_pages, ctx->num_docs * sizeof(uint32));
		pfree(ctid_pages);
	}

	/* Write CTID offsets array (OffsetNumber per doc) */
	header.ctid_offsets_offset = writer.current_offset;
	{
		uint16 *ctid_offsets = palloc_extended(
				ctx->num_docs * sizeof(uint16), MCXT_ALLOC_HUGE);

		for (i = 0; i < ctx->num_docs; i++)
			ctid_offsets[i] = ItemPointerGetOffsetNumber(&ctx->ctids[i]);
		tp_segment_writer_write(
				&writer, ctid_offsets, ctx->num_docs * sizeof(uint16));
		pfree(ctid_offsets);
	}

	/* Write alive bitset (all alive) */
	header.alive_bitset_offset = writer.current_offset;
	header.alive_count		   = ctx->num_docs;
	if (ctx->num_docs > 0)
	{
		uint32 bitset_size = tp_alive_bitset_size(ctx->num_docs);
		uint8 *bitset_data = palloc(bitset_size);

		tp_alive_bitset_init_data(bitset_data, ctx->num_docs);
		tp_segment_writer_write(&writer, bitset_data, bitset_size);
		pfree(bitset_data);
	}

	/* Flush remaining buffered data */
	tp_segment_writer_flush(&writer);

	/*
	 * Prevent tp_segment_writer_finish from flushing again
	 * (matches existing tp_write_segment pattern).
	 */
	writer.buffer_pos = SizeOfPageHeaderData;

	/* Write page index */
	page_index_root =
			write_page_index(index, writer.pages, writer.pages_allocated);

	/* Finalize header */
	header.page_index = page_index_root;
	header.data_size  = writer.current_offset;
	header.num_pages  = writer.pages_allocated;

	/*
	 * Write dictionary entries with real skip_index_offset
	 * values. This must happen BEFORE tp_segment_writer_finish
	 * so writer.pages is still valid.
	 *
	 * Logged as GenericXLog deltas (not full-page images) since
	 * each batch only mutates a handful of 16-byte dict entries
	 * in pages that the writer flush already WAL-logged in full.
	 */
	{
		Buffer			  dict_buf	   = InvalidBuffer;
		Page			  dict_page	   = NULL;
		GenericXLogState *xlog_state   = NULL;
		uint32			  current_page = UINT32_MAX;

		for (i = 0; i < num_terms; i++)
		{
			TpDictEntry entry;
			uint64		entry_offset;
			uint32		logical_page;
			uint32		page_offset;
			BlockNumber physical_block;

			entry.skip_index_offset =
					header.skip_index_offset +
					((uint64)term_blocks[i].skip_entry_start *
					 sizeof(TpSkipEntry));
			entry.block_count = term_blocks[i].block_count;
			entry.doc_freq	  = term_blocks[i].doc_freq;

			/* Locate this entry in the segment */
			entry_offset = header.entries_offset +
						   ((uint64)i * sizeof(TpDictEntry));
			logical_page = (uint32)(entry_offset / SEGMENT_DATA_PER_PAGE);
			page_offset	 = (uint32)(entry_offset % SEGMENT_DATA_PER_PAGE);

			if (logical_page >= writer.pages_allocated)
				elog(ERROR,
					 "dict entry %u: logical page %u >= "
					 "pages %u",
					 i,
					 logical_page,
					 writer.pages_allocated);

			/* Read page if different from current */
			if (logical_page != current_page)
			{
				if (current_page != UINT32_MAX)
				{
					GenericXLogFinish(xlog_state);
					UnlockReleaseBuffer(dict_buf);
				}
				physical_block = writer.pages[logical_page];
				dict_buf	   = ReadBuffer(index, physical_block);
				LockBuffer(dict_buf, BUFFER_LOCK_EXCLUSIVE);
				xlog_state = GenericXLogStart(index);
				dict_page = GenericXLogRegisterBuffer(xlog_state, dict_buf, 0);
				current_page = logical_page;
			}

			/* Write entry to working copy - handle page boundary spanning */
			{
				uint32 bytes_remaining = SEGMENT_DATA_PER_PAGE - page_offset;

				if (bytes_remaining >= sizeof(TpDictEntry))
				{
					char *dest = (char *)dict_page + SizeOfPageHeaderData +
								 page_offset;
					memcpy(dest, &entry, sizeof(TpDictEntry));
				}
				else
				{
					char *dest = (char *)dict_page + SizeOfPageHeaderData +
								 page_offset;
					char *src = (char *)&entry;

					memcpy(dest, src, bytes_remaining);
					GenericXLogFinish(xlog_state);
					UnlockReleaseBuffer(dict_buf);

					logical_page++;
					if (logical_page >= writer.pages_allocated)
						elog(ERROR,
							 "dict entry spans beyond "
							 "allocated pages");

					physical_block = writer.pages[logical_page];
					dict_buf	   = ReadBuffer(index, physical_block);
					LockBuffer(dict_buf, BUFFER_LOCK_EXCLUSIVE);
					xlog_state = GenericXLogStart(index);
					dict_page =
							GenericXLogRegisterBuffer(xlog_state, dict_buf, 0);
					current_page = logical_page;

					dest = (char *)dict_page + SizeOfPageHeaderData;
					memcpy(dest,
						   src + bytes_remaining,
						   sizeof(TpDictEntry) - bytes_remaining);
				}
			}
		}

		if (current_page != UINT32_MAX)
		{
			GenericXLogFinish(xlog_state);
			UnlockReleaseBuffer(dict_buf);
		}
	}

	tp_segment_writer_finish(&writer);

	/* Flush all pages to disk */
	FlushRelationBuffers(index);

	/*
	 * Write final header.  The header page already received a full-page
	 * WAL image during the writer flush, so this final patch is logged
	 * as a small GenericXLog delta.
	 */
	{
		GenericXLogState *xlog_state;

		header_buf = ReadBuffer(index, header_block);
		LockBuffer(header_buf, BUFFER_LOCK_EXCLUSIVE);

		xlog_state	= GenericXLogStart(index);
		header_page = GenericXLogRegisterBuffer(xlog_state, header_buf, 0);
		{
			TpSegmentHeader *hdr = (TpSegmentHeader *)PageGetContents(
					header_page);
			hdr->strings_offset		 = header.strings_offset;
			hdr->entries_offset		 = header.entries_offset;
			hdr->postings_offset	 = header.postings_offset;
			hdr->skip_index_offset	 = header.skip_index_offset;
			hdr->field_stats_offset	 = header.field_stats_offset;
			hdr->fieldnorm_offset	 = header.fieldnorm_offset;
			hdr->ctid_pages_offset	 = header.ctid_pages_offset;
			hdr->ctid_offsets_offset = header.ctid_offsets_offset;
			hdr->alive_bitset_offset = header.alive_bitset_offset;
			hdr->alive_count		 = header.alive_count;
			hdr->field_count		 = header.field_count;
			hdr->_field_padding		 = 0;
			hdr->num_docs			 = header.num_docs;
			hdr->data_size			 = header.data_size;
			hdr->num_pages			 = header.num_pages;
			hdr->page_index			 = header.page_index;
		}
		GenericXLogFinish(xlog_state);
		UnlockReleaseBuffer(header_buf);
	}

	FlushRelationBuffers(index);

	/* Cleanup */
	if (term_blocks)
		pfree(term_blocks);
	pfree(all_skip_entries);
	if (string_offsets)
		pfree(string_offsets);
	if (terms)
		pfree(terms);
	if (writer.pages)
		pfree(writer.pages);

	return header_block;
}

/*
 * Write a segment from the build context to a BufFile as a flat
 * byte stream. No page boundaries, no page index. Used by parallel
 * build workers to write to SharedFileSet temp files.
 *
 * Returns the data_size (total bytes written for this segment).
 */
uint64
tp_write_segment_to_buffile(TpBuildContext *ctx, BufFile *file)
{
	TpBuildTermInfo	 *terms;
	uint32			  num_terms;
	TpSegmentHeader	  header;
	TpDictionary	  dict;
	TpFieldTermStarts fields = {0};

	/*
	 * BufFile position tracking. BufFile uses (fileno, offset)
	 * pairs where fileno is the 1GB file segment index. We save
	 * the starting position and end position to handle seek-back
	 * for header/dict entry updates.
	 */
	int				base_fileno;
	TpBufFileOffset base_file_offset;

	uint32 *string_offsets;
	uint64	string_pos;
	uint32	i;

	/* Current write position in the flat stream */
	uint64 current_offset;

	/* Per-term block tracking */
	TpBuildTermBlockInfo *term_blocks;

	/* Accumulated skip entries */
	TpSkipEntry *all_skip_entries;
	uint32		 skip_entries_count;
	uint32		 skip_entries_capacity;

	/* Get sorted terms */
	terms = tp_build_context_get_sorted_terms(ctx, &num_terms);
	validate_build_terms(terms, num_terms);

	/* Record starting position for later seek-back */
	BufFileTell(file, &base_fileno, &base_file_offset);

	current_offset = 0;

	/* Initialize header */
	memset(&header, 0, sizeof(TpSegmentHeader));
	header.magic			  = TP_SEGMENT_MAGIC;
	header.version			  = TP_SEGMENT_FORMAT_VERSION;
	header.created_at		  = GetCurrentTimestamp();
	header.num_pages		  = 0; /* No pages in flat format */
	header.num_terms		  = num_terms;
	header.level			  = 0;
	header.next_segment		  = InvalidBlockNumber;
	header.num_docs			  = ctx->num_docs;
	header.total_tokens		  = ctx->total_len;
	header.page_index		  = InvalidBlockNumber;
	header.field_count		  = ctx->field_count;
	header._field_padding	  = 0;
	header.field_stats_offset = 0;

	/* Dictionary immediately follows header */
	header.dictionary_offset = sizeof(TpSegmentHeader);

	/* Write placeholder header */
	BufFileWrite(file, &header, sizeof(TpSegmentHeader));
	current_offset += sizeof(TpSegmentHeader);

	/* Write dictionary section */
	dict.num_terms = num_terms;
	BufFileWrite(file, &dict, offsetof(TpDictionary, string_offsets));
	current_offset += offsetof(TpDictionary, string_offsets);

	/* Build string offsets */
	string_offsets = palloc_extended(
			num_terms * sizeof(uint32), MCXT_ALLOC_HUGE | MCXT_ALLOC_ZERO);
	string_pos = 0;
	for (i = 0; i < num_terms; i++)
	{
		uint64 entry_size = tp_string_pool_entry_size(terms[i].key.lexeme_len);

		if (tp_string_pool_offset_overflows(string_pos, entry_size))
			ereport(ERROR,
					(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
					 errmsg("pg_textsearch: segment string pool exceeds the "
							"4 GiB format limit"),
					 errhint("The corpus vocabulary is too large for a "
							 "single segment.")));

		string_offsets[i] = (uint32)string_pos;
		string_pos += entry_size;
	}

	/* Write string offsets array */
	BufFileWrite(file, string_offsets, num_terms * sizeof(uint32));
	current_offset += num_terms * sizeof(uint32);

	/* Write string pool */
	header.strings_offset = current_offset;
	for (i = 0; i < num_terms; i++)
	{
		uint32 length	   = terms[i].key.lexeme_len;
		uint32 dict_offset = (uint32)((uint64)i * sizeof(TpDictEntry));

		tp_record_field_start(&fields, terms[i].key.field_id, i);
		BufFileWrite(file, &length, sizeof(uint32));
		BufFileWrite(file, terms[i].key.lexeme, length);
		BufFileWrite(file, &dict_offset, sizeof(uint32));
		current_offset += tp_string_pool_entry_size(length);
	}

	/* Record entries offset */
	header.entries_offset = current_offset;

	/* Write placeholder dict entries */
	{
		TpDictEntry placeholder;

		memset(&placeholder, 0, sizeof(TpDictEntry));
		for (i = 0; i < num_terms; i++)
		{
			BufFileWrite(file, &placeholder, sizeof(TpDictEntry));
			current_offset += sizeof(TpDictEntry);
		}
	}

	/* Postings start here */
	header.postings_offset = current_offset;

	/* Initialize per-term tracking and skip entry accumulator */
	term_blocks = palloc_extended(
			num_terms * sizeof(TpBuildTermBlockInfo),
			MCXT_ALLOC_HUGE | MCXT_ALLOC_ZERO);

	skip_entries_capacity = 1024;
	skip_entries_count	  = 0;
	all_skip_entries = palloc(skip_entries_capacity * sizeof(TpSkipEntry));

	/* Streaming pass: write posting blocks */
	for (i = 0; i < num_terms; i++)
	{
		TpExpullReader reader;
		uint32		   doc_count;
		uint32		   block_idx;
		uint32		   num_blocks;

		term_blocks[i].posting_offset	= current_offset;
		term_blocks[i].skip_entry_start = skip_entries_count;

		doc_count				= terms[i].expull->num_entries;
		term_blocks[i].doc_freq = terms[i].doc_freq;

		if (doc_count == 0)
		{
			term_blocks[i].block_count = 0;
			continue;
		}

		num_blocks				   = (uint32)tp_posting_block_count(doc_count);
		term_blocks[i].block_count = num_blocks;

		tp_expull_reader_init(&reader, ctx->arena, terms[i].expull);

		for (block_idx = 0; block_idx < num_blocks; block_idx++)
		{
			TpExpullEntry  entries[TP_BLOCK_SIZE];
			TpBlockPosting block_postings[TP_BLOCK_SIZE];
			TpSkipEntry	   skip;
			uint32		   nread;
			uint32		   j;
			uint16		   max_tf	  = 0;
			uint8		   min_norm	  = 255;
			uint32		   last_docid = 0;

			nread = tp_expull_reader_read(&reader, entries, TP_BLOCK_SIZE);
			Assert(nread > 0);

			for (j = 0; j < nread; j++)
			{
				block_postings[j].doc_id	= entries[j].doc_id;
				block_postings[j].frequency = entries[j].frequency;
				block_postings[j].fieldnorm = entries[j].fieldnorm;
				block_postings[j].reserved	= 0;

				if (entries[j].doc_id > last_docid)
					last_docid = entries[j].doc_id;
				if (entries[j].frequency > max_tf)
					max_tf = entries[j].frequency;
				if (entries[j].fieldnorm < min_norm)
					min_norm = entries[j].fieldnorm;
			}

			skip.last_doc_id	= last_docid;
			skip.doc_count		= (uint8)nread;
			skip.block_max_tf	= max_tf;
			skip.block_max_norm = min_norm;
			skip.posting_offset = current_offset;
			memset(skip.reserved, 0, sizeof(skip.reserved));

			if (tp_compress_segments)
			{
				uint8  compressed[TP_MAX_COMPRESSED_BLOCK_SIZE];
				uint32 compressed_size;

				compressed_size =
						tp_compress_block(block_postings, nread, compressed);
				skip.flags = TP_BLOCK_FLAG_DELTA;
				BufFileWrite(file, compressed, compressed_size);
				current_offset += compressed_size;
			}
			else
			{
				skip.flags = TP_BLOCK_FLAG_UNCOMPRESSED;
				BufFileWrite(
						file, block_postings, nread * sizeof(TpBlockPosting));
				current_offset += nread * sizeof(TpBlockPosting);
			}

			if (skip_entries_count >= skip_entries_capacity)
			{
				skip_entries_capacity = tp_grow_capacity(
						skip_entries_capacity, 1024, "posting blocks");
				all_skip_entries = repalloc_huge(
						all_skip_entries,
						mul_size(
								(Size)skip_entries_capacity,
								sizeof(TpSkipEntry)));
			}
			all_skip_entries[skip_entries_count++] = skip;
		}
	}

	/* Write skip index */
	header.skip_index_offset = current_offset;
	if (skip_entries_count > 0)
	{
		BufFileWrite(
				file,
				all_skip_entries,
				skip_entries_count * sizeof(TpSkipEntry));
		current_offset += skip_entries_count * sizeof(TpSkipEntry);
	}

	/* Write per-field statistics */
	header.field_stats_offset = current_offset;
	BufFileWrite(
			file,
			ctx->field_stats,
			ctx->field_count * sizeof(TpSegmentFieldStats));
	BufFileWrite(
			file,
			tp_finish_field_starts(&fields, &header),
			ctx->field_count * sizeof(uint32));
	current_offset += ctx->field_count *
					  (sizeof(TpSegmentFieldStats) + sizeof(uint32));

	/* Write fieldnorm table */
	header.fieldnorm_offset = current_offset;
	if (ctx->num_docs > 0)
	{
		for (uint16 field_id = 0; field_id < ctx->field_count; field_id++)
		{
			BufFileWrite(
					file,
					ctx->fieldnorms + tp_field_major_offset(
											  field_id, 0, ctx->docs_capacity),
					ctx->num_docs);
			current_offset += ctx->num_docs;
		}
	}

	/* Write CTID pages array */
	header.ctid_pages_offset = current_offset;
	{
		uint32 *ctid_pages = palloc_extended(
				ctx->num_docs * sizeof(uint32), MCXT_ALLOC_HUGE);

		for (i = 0; i < ctx->num_docs; i++)
			ctid_pages[i] = ItemPointerGetBlockNumber(&ctx->ctids[i]);
		BufFileWrite(file, ctid_pages, ctx->num_docs * sizeof(uint32));
		current_offset += ctx->num_docs * sizeof(uint32);
		pfree(ctid_pages);
	}

	/* Write CTID offsets array */
	header.ctid_offsets_offset = current_offset;
	{
		uint16 *ctid_offsets = palloc_extended(
				ctx->num_docs * sizeof(uint16), MCXT_ALLOC_HUGE);

		for (i = 0; i < ctx->num_docs; i++)
			ctid_offsets[i] = ItemPointerGetOffsetNumber(&ctx->ctids[i]);
		BufFileWrite(file, ctid_offsets, ctx->num_docs * sizeof(uint16));
		current_offset += ctx->num_docs * sizeof(uint16);
		pfree(ctid_offsets);
	}

	header.alive_bitset_offset = current_offset;
	header.alive_count		   = ctx->num_docs;
	if (ctx->num_docs > 0)
	{
		uint32 bitset_size = tp_alive_bitset_size(ctx->num_docs);
		uint8 *bitset_data = palloc(bitset_size);

		tp_alive_bitset_init_data(bitset_data, ctx->num_docs);
		BufFileWrite(file, bitset_data, bitset_size);
		current_offset += bitset_size;
		pfree(bitset_data);
	}

	/* Final data_size */
	header.data_size = current_offset;

	/*
	 * Seek back to write dict entries and header with real offsets.
	 *
	 * Save the end position first (BufFileWrite may have crossed a
	 * 1GB file segment boundary), then seek back to early positions
	 * within this segment (guaranteed to be in the same 1GB segment
	 * since the header/dict entries are near the start), then
	 * restore the end position.
	 */
	{
		TpDictEntry	   *dict_entries;
		int				end_fileno;
		TpBufFileOffset end_file_offset;

		/* Save end position */
		BufFileTell(file, &end_fileno, &end_file_offset);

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

		/* Seek back to dict entries position */
		{
			uint64 base_abs =
					tp_buffile_composite_offset(base_fileno, base_file_offset);
			int				dict_fileno;
			TpBufFileOffset dict_offset;

			tp_buffile_decompose_offset(
					base_abs + header.entries_offset,
					&dict_fileno,
					&dict_offset);
			BufFileSeek(file, dict_fileno, dict_offset, SEEK_SET);
		}
		BufFileWrite(file, dict_entries, tp_dictionary_size(num_terms));
		if (dict_entries)
			pfree(dict_entries);

		/* Seek back to header position */
		BufFileSeek(file, base_fileno, base_file_offset, SEEK_SET);
		BufFileWrite(file, &header, sizeof(TpSegmentHeader));

		/* Restore end position for caller's next write */
		BufFileSeek(file, end_fileno, end_file_offset, SEEK_SET);
	}

	/* Cleanup */
	if (term_blocks)
		pfree(term_blocks);
	pfree(all_skip_entries);
	if (string_offsets)
		pfree(string_offsets);
	if (terms)
		pfree(terms);

	return current_offset;
}

/*
 * Reset the build context for reuse.
 */
void
tp_build_context_reset(TpBuildContext *ctx)
{
	MemoryContext oldctx;

	if (ctx == NULL)
		return;

	MemoryContextReset(ctx->memory_context);
	oldctx = MemoryContextSwitchTo(ctx->memory_context);
	PG_TRY();
	{
		build_context_initialize(ctx);
	}
	PG_CATCH();
	{
		MemoryContextSwitchTo(oldctx);
		PG_RE_THROW();
	}
	PG_END_TRY();
	MemoryContextSwitchTo(oldctx);
}

/*
 * Destroy the build context.
 */
void
tp_build_context_destroy(TpBuildContext *ctx)
{
	if (ctx == NULL)
		return;

	MemoryContextDelete(ctx->memory_context);
	pfree(ctx);
}
