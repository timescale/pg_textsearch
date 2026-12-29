/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * segment.c - Disk-based segment implementation
 */
#include <postgres.h>

#include <access/am.h>
#include <access/genam.h>
#include <access/generic_xlog.h>
#include <access/hash.h>
#include <access/table.h>
#include <access/xact.h>
#include <access/xloginsert.h>
#include <catalog/namespace.h>
#include <catalog/storage.h>
#include <common/int.h>
#include <fmgr.h>
#include <inttypes.h>
#include <lib/dshash.h>
#include <miscadmin.h>
#include <stdio.h>
#include <storage/bufmgr.h>
#include <storage/bufpage.h>
#include <storage/indexfsm.h>
#include <storage/lock.h>
#include <unistd.h>
#include <utils/builtins.h>
#include <utils/lsyscache.h>
#include <utils/memutils.h>
#include <utils/rel.h>
#include <utils/resowner.h>
#include <utils/timestamp.h>

#include "debug/dump.h"
#include "debug/injection.h"
#include "index/freepage.h"
#include "index/metapage.h"
#include "index/resolve.h"
#include "index/state.h"
#include "segment/alive_bitset.h"
#include "segment/compaction.h"
#include "segment/compression.h"
#include "segment/dictionary.h"
#include "segment/docmap.h"
#include "segment/fieldnorm.h"
#include "segment/io.h"
#include "segment/merge.h"
#include "segment/pagemapper.h"
#include "segment/segment.h"
#include "types/vector.h"
#include "varint.h"

/* External: compression GUC from mod.c */
extern bool tp_compress_segments;

static void
tp_segment_init_legacy_field_metadata(TpSegmentHeader *header)
{
	header->field_count		   = 1;
	header->_field_padding	   = 0;
	header->field_stats_offset = 0;
}

/* V3 and V4 headers differ only in the width of their size and offsets */
#define TP_SEGMENT_WIDEN_HEADER(out, src)                       \
	do                                                          \
	{                                                           \
		(out)->magic			   = (src).magic;               \
		(out)->version			   = (src).version;             \
		(out)->created_at		   = (src).created_at;          \
		(out)->num_pages		   = (src).num_pages;           \
		(out)->data_size		   = (src).data_size;           \
		(out)->level			   = (src).level;               \
		(out)->next_segment		   = (src).next_segment;        \
		(out)->dictionary_offset   = (src).dictionary_offset;   \
		(out)->strings_offset	   = (src).strings_offset;      \
		(out)->entries_offset	   = (src).entries_offset;      \
		(out)->postings_offset	   = (src).postings_offset;     \
		(out)->skip_index_offset   = (src).skip_index_offset;   \
		(out)->fieldnorm_offset	   = (src).fieldnorm_offset;    \
		(out)->ctid_pages_offset   = (src).ctid_pages_offset;   \
		(out)->ctid_offsets_offset = (src).ctid_offsets_offset; \
		(out)->num_terms		   = (src).num_terms;           \
		(out)->num_docs			   = (src).num_docs;            \
		(out)->total_tokens		   = (src).total_tokens;        \
		(out)->page_index		   = (src).page_index;          \
	} while (0)

/*
 * Widen a raw V3 or V4 header to the in-memory V6 shape.  Neither version
 * has an alive bitset or per-field statistics.
 */
static void
tp_segment_widen_legacy_header(
		const char *raw, uint32 version, TpSegmentHeader *out)
{
	if (version <= TP_SEGMENT_FORMAT_VERSION_3)
	{
		TpSegmentHeaderV3 v3;

		memcpy(&v3, raw, sizeof(v3));
		TP_SEGMENT_WIDEN_HEADER(out, v3);
	}
	else
	{
		TpSegmentHeaderV4 v4;

		memcpy(&v4, raw, sizeof(v4));
		TP_SEGMENT_WIDEN_HEADER(out, v4);
	}
	out->alive_bitset_offset = 0;
	out->alive_count		 = out->num_docs;
	tp_segment_init_legacy_field_metadata(out);
}

void
tp_segment_error_corrupted(const char *detail)
{
	ereport(ERROR,
			(errcode(ERRCODE_INDEX_CORRUPTED),
			 errmsg("corrupt segment: %s", detail),
			 errhint("Run REINDEX INDEX to rebuild the affected index.")));
}

static void
tp_segment_validate_v6_layout(TpSegmentHeader *header)
{
	uint64 end_offset;
	uint64 fieldnorm_bytes;
	uint64 ctid_pages_bytes;
	uint64 ctid_offsets_bytes;

	if (header->field_count == 0 || header->field_count > INDEX_MAX_KEYS)
		ereport(ERROR,
				(errcode(ERRCODE_INDEX_CORRUPTED),
				 errmsg("corrupt segment: field count %u is invalid",
						header->field_count)));

	tp_dict_validate_layout(header);

	if (header->skip_index_offset < sizeof(TpSegmentHeader))
		tp_segment_error_corrupted(
				"skip index starts inside the segment header");

	if (header->field_stats_offset < header->skip_index_offset ||
		header->field_stats_offset > header->fieldnorm_offset)
		tp_segment_error_corrupted(
				"field statistics offset is outside the v6 metadata range");

	if (pg_add_u64_overflow(
				header->field_stats_offset,
				(uint64)header->field_count * sizeof(TpSegmentFieldStats),
				&end_offset) ||
		end_offset > header->fieldnorm_offset)
		tp_segment_error_corrupted(
				"field metadata overruns the fieldnorm matrix");

	if (!tp_fieldnorm_matrix_bytes(
				header->field_count, header->num_docs, &fieldnorm_bytes) ||
		pg_add_u64_overflow(
				header->fieldnorm_offset, fieldnorm_bytes, &end_offset) ||
		end_offset > header->ctid_pages_offset)
		tp_segment_error_corrupted(
				"fieldnorm matrix overruns the CTID page array");

	ctid_pages_bytes = (uint64)header->num_docs * sizeof(BlockNumber);
	if (pg_add_u64_overflow(
				header->ctid_pages_offset, ctid_pages_bytes, &end_offset) ||
		end_offset > header->ctid_offsets_offset)
		tp_segment_error_corrupted(
				"CTID page array overruns the CTID offset array");

	if (header->ctid_offsets_offset > header->alive_bitset_offset)
		tp_segment_error_corrupted(
				"CTID offset array starts after the alive bitset");

	ctid_offsets_bytes = (uint64)header->num_docs * sizeof(OffsetNumber);
	if (pg_add_u64_overflow(
				header->ctid_offsets_offset,
				ctid_offsets_bytes,
				&end_offset) ||
		end_offset > header->alive_bitset_offset)
		tp_segment_error_corrupted(
				"CTID offset array overruns the alive bitset");

	if (pg_add_u64_overflow(
				header->alive_bitset_offset,
				(uint64)tp_alive_bitset_size(header->num_docs),
				&end_offset) ||
		end_offset > header->data_size)
		tp_segment_error_corrupted("alive bitset overruns segment data");
}

/* On-disk header size for a segment version, or 0 if unsupported */
static Size
tp_segment_header_raw_size(uint32 version)
{
	if (version <= TP_SEGMENT_FORMAT_VERSION_3)
		return sizeof(TpSegmentHeaderV3);
	if (version <= TP_SEGMENT_FORMAT_VERSION_4)
		return sizeof(TpSegmentHeaderV4);
	if (version <= TP_SEGMENT_FORMAT_VERSION_5)
		return sizeof(TpSegmentHeaderV5);
	if (version <= TP_SEGMENT_FORMAT_VERSION)
		return sizeof(TpSegmentHeader);
	return 0;
}

/* Decode a supported raw header into the in-memory V6 shape */
static void
tp_segment_decode_header(const char *raw, uint32 version, TpSegmentHeader *out)
{
	if (version <= TP_SEGMENT_FORMAT_VERSION_4)
		tp_segment_widen_legacy_header(raw, version, out);
	else if (version <= TP_SEGMENT_FORMAT_VERSION_5)
	{
		memcpy(out, raw, TP_SEGMENT_V5_PREFIX_SIZE);
		tp_segment_init_legacy_field_metadata(out);
	}
	else
	{
		memcpy(out, raw, sizeof(*out));
		tp_segment_validate_v6_layout(out);
	}
}

void
tp_segment_log_dirty_buffer(Relation index, Buffer buffer)
{
	START_CRIT_SECTION();
	MarkBufferDirty(buffer);
	if (RelationNeedsWAL(index))
		log_newpage_buffer(buffer, false);
	END_CRIT_SECTION();
}

/*
 * Note: We previously had a global page map cache here, but it was removed
 * due to race conditions when multiple backends accessed it concurrently.
 * Since segments are small and page maps are not frequently re-read in the
 * same backend, the performance impact of removing the cache is minimal.
 */

/*
 * Version-aware dictionary entry reader.
 * V3 segments have 12-byte TpDictEntryV3; V4 have 16-byte TpDictEntry.
 */
void
tp_segment_read_dict_entry(
		TpSegmentReader *reader,
		TpSegmentHeader *header,
		uint32			 index,
		TpDictEntry		*entry)
{
	uint64 entry_offset;

	if (reader->segment_version >= TP_SEGMENT_FORMAT_VERSION_6)
	{
		tp_dict_entry_at(reader, index, entry);
		return;
	}

	if (reader->segment_version <= TP_SEGMENT_FORMAT_VERSION_3)
	{
		TpDictEntryV3 v3;

		entry_offset = header->entries_offset +
					   (uint64)index * sizeof(TpDictEntryV3);
		tp_segment_read(reader, entry_offset, &v3, sizeof(TpDictEntryV3));

		/* Widen V3 fields to V4 */
		entry->skip_index_offset = (uint64)v3.skip_index_offset;
		entry->block_count		 = v3.block_count;
		entry->doc_freq			 = v3.doc_freq;
	}
	else
	{
		entry_offset = header->entries_offset +
					   (uint64)index * sizeof(TpDictEntry);
		tp_segment_read(reader, entry_offset, entry, sizeof(TpDictEntry));
	}
}

bool
tp_segment_read_next(Relation index, BlockNumber root, BlockNumber *next)
{
	BlockNumber nblocks = RelationGetNumberOfBlocks(index);
	Buffer		buffer;
	Page		page;
	uint32		magic;
	uint32		version;

	Assert(next != NULL);
	if (root >= nblocks)
		return false;

	buffer = ReadBuffer(index, root);
	LockBuffer(buffer, BUFFER_LOCK_SHARE);
	page = BufferGetPage(buffer);
	memcpy(&magic, PageGetContents(page), sizeof(magic));
	memcpy(&version,
		   (char *)PageGetContents(page) + sizeof(magic),
		   sizeof(version));

	if (magic != TP_SEGMENT_MAGIC || version < TP_SEGMENT_FORMAT_VERSION_3 ||
		version > TP_SEGMENT_FORMAT_VERSION)
	{
		UnlockReleaseBuffer(buffer);
		ereport(ERROR,
				(errcode(ERRCODE_INDEX_CORRUPTED),
				 errmsg("invalid segment header at block %u", root)));
	}

	if (version <= TP_SEGMENT_FORMAT_VERSION_3)
		*next = ((TpSegmentHeaderV3 *)PageGetContents(page))->next_segment;
	else if (version == TP_SEGMENT_FORMAT_VERSION_4)
		*next = ((TpSegmentHeaderV4 *)PageGetContents(page))->next_segment;
	else
		*next = ((TpSegmentHeader *)PageGetContents(page))->next_segment;

	UnlockReleaseBuffer(buffer);
	return true;
}

/*
 * Open segment for reading.
 * If load_ctids is true, preloads all CTID arrays into memory (expensive).
 * If load_ctids is false, skips CTID preloading - use tp_segment_lookup_ctid
 * for deferred resolution.
 */
static TpSegmentReader *
tp_segment_open_internal(
		Relation	index,
		BlockNumber root_block,
		bool		load_ctids,
		bool		header_only)
{
	TpSegmentReader	   *reader;
	Buffer				header_buf;
	Page				header_page;
	TpSegmentHeader	   *header;
	BlockNumber			page_index_block;
	Buffer				index_buf;
	Page				index_page;
	TpPageIndexSpecial *special;
	BlockNumber		   *page_entries;
	uint32				pages_loaded = 0;
	uint32				i;
	BlockNumber			nblocks;

	/*
	 * Validate root_block is within the relation. In Postgres, blocks are
	 * allocated sequentially from 0 to nblocks-1, so any valid block number
	 * must be < nblocks. This is the standard way to validate block numbers.
	 */
	nblocks = RelationGetNumberOfBlocks(index);
	if (root_block >= nblocks)
		return NULL;

	/* Allocate reader structure */
	reader							  = palloc0(sizeof(TpSegmentReader));
	reader->index					  = index;
	reader->root_block				  = root_block;
	reader->current_buffer			  = InvalidBuffer;
	reader->current_logical_page	  = UINT32_MAX;
	reader->ctid_pages_buffer		  = InvalidBuffer;
	reader->ctid_pages_logical_page	  = UINT32_MAX;
	reader->ctid_offsets_buffer		  = InvalidBuffer;
	reader->ctid_offsets_logical_page = UINT32_MAX;

	/* Read header from root block */
	header_buf = ReadBuffer(index, root_block);
	LockBuffer(header_buf, BUFFER_LOCK_SHARE);
	header_page = BufferGetPage(header_buf);

	/*
	 * Read raw magic and version first to determine format, then
	 * read the correct header struct and widen to the in-memory V6
	 * shape for legacy segments.
	 */
	{
		uint32 raw_magic;
		uint32 raw_version;

		memcpy(&raw_magic, PageGetContents(header_page), sizeof(uint32));
		memcpy(&raw_version,
			   (char *)PageGetContents(header_page) + sizeof(uint32),
			   sizeof(uint32));

		/* Validate magic before version dispatch */
		if (raw_magic != TP_SEGMENT_MAGIC)
		{
			UnlockReleaseBuffer(header_buf);
			pfree(reader);
			ereport(ERROR,
					(errcode(ERRCODE_DATA_CORRUPTED),
					 errmsg("invalid segment header at block %u", root_block),
					 errdetail(
							 "magic=0x%08X, expected 0x%08X",
							 raw_magic,
							 TP_SEGMENT_MAGIC)));
		}

		reader->segment_version = raw_version;
		if (tp_segment_header_raw_size(raw_version) == 0)
		{
			UnlockReleaseBuffer(header_buf);
			pfree(reader);
			ereport(ERROR,
					(errcode(ERRCODE_DATA_CORRUPTED),
					 errmsg("unsupported segment format version %u "
							"at block %u",
							raw_version,
							root_block)));
		}
		reader->header = palloc(sizeof(TpSegmentHeader));
		header		   = reader->header;
		tp_segment_decode_header(
				PageGetContents(header_page), raw_version, header);
	}

	reader->num_pages = header->num_pages;
	reader->nblocks	  = nblocks;

	/* Get page index location from header */
	page_index_block = header->page_index;

	/* Keep header buffer for later use */
	reader->header_buffer = header_buf;
	LockBuffer(
			header_buf, BUFFER_LOCK_UNLOCK); /* Just unlock, don't release */

	if (header_only)
		return reader;

	/* Always load page map from disk - no caching due to concurrency issues */
	reader->page_map = palloc(sizeof(BlockNumber) * reader->num_pages);

	/* Read page index chain to build page map */
	while (page_index_block != InvalidBlockNumber &&
		   pages_loaded < reader->num_pages)
	{
		index_buf = ReadBuffer(index, page_index_block);
		LockBuffer(index_buf, BUFFER_LOCK_SHARE);
		index_page = BufferGetPage(index_buf);

		/* Get special area with page index metadata */
		special = (TpPageIndexSpecial *)PageGetSpecialPointer(index_page);

		/* Validate magic number and page type */
		if (special->magic != TP_PAGE_INDEX_MAGIC ||
			special->page_type != TP_PAGE_FILE_INDEX)
		{
			/* Copy the reported fields before releasing their page. */
			uint32 magic	 = special->magic;
			uint16 page_type = special->page_type;

			UnlockReleaseBuffer(index_buf);
			ReleaseBuffer(reader->header_buffer);
			pfree(reader->page_map);
			pfree(reader->header);
			pfree(reader);
			ereport(ERROR,
					(errcode(ERRCODE_DATA_CORRUPTED),
					 errmsg("invalid page index at block %u",
							page_index_block),
					 errdetail(
							 "magic=0x%08X (expected 0x%08X), "
							 "page_type=%u (expected %u)",
							 magic,
							 TP_PAGE_INDEX_MAGIC,
							 page_type,
							 TP_PAGE_FILE_INDEX)));
		}

		/* Get pointer to page entries array */
		page_entries = (BlockNumber *)((char *)index_page +
									   SizeOfPageHeaderData);

		/* Copy page entries to our map with validation */
		for (i = 0;
			 i < special->num_entries && pages_loaded < reader->num_pages;
			 i++)
		{
			BlockNumber page_block = page_entries[i];

			/* Validate block number is within relation bounds */
			if (page_block >= nblocks)
			{
				UnlockReleaseBuffer(index_buf);
				ReleaseBuffer(reader->header_buffer);
				pfree(reader->page_map);
				pfree(reader->header);
				pfree(reader);
				ereport(ERROR,
						(errcode(ERRCODE_DATA_CORRUPTED),
						 errmsg("invalid page block in segment page_map"),
						 errdetail(
								 "block %u at entry %u >= nblocks %u",
								 page_block,
								 pages_loaded,
								 nblocks)));
			}
			reader->page_map[pages_loaded++] = page_block;
		}

		/* Move to next page in chain */
		page_index_block = special->next_page;

		UnlockReleaseBuffer(index_buf);
	}

	if (pages_loaded != reader->num_pages)
	{
		/* Copy the expected count before freeing reader. */
		uint32 num_pages = reader->num_pages;

		if (reader->page_map)
			pfree(reader->page_map);
		pfree(reader);

		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("segment page index is incomplete"),
				 errdetail(
						 "Expected %u pages but only loaded %u pages",
						 num_pages,
						 pages_loaded),
				 errhint("The index may be corrupted and should be rebuilt")));
	}

	/*
	 * Optionally preload CTID arrays into memory for result lookup.
	 * When load_ctids is false, callers should use tp_segment_lookup_ctid
	 * for deferred resolution of individual CTIDs.
	 */
	reader->cached_ctid_pages	= NULL;
	reader->cached_ctid_offsets = NULL;
	reader->cached_num_docs		= 0;

	if (load_ctids && header->num_docs > 0 && header->ctid_pages_offset > 0)
	{
		reader->cached_num_docs = header->num_docs;

		/* Load CTID pages array (4 bytes per doc) */
		reader->cached_ctid_pages = palloc(
				header->num_docs * sizeof(BlockNumber));
		tp_segment_read(
				reader,
				header->ctid_pages_offset,
				reader->cached_ctid_pages,
				header->num_docs * sizeof(BlockNumber));

		/* Load CTID offsets array (2 bytes per doc) */
		reader->cached_ctid_offsets = palloc(
				header->num_docs * sizeof(OffsetNumber));
		tp_segment_read(
				reader,
				header->ctid_offsets_offset,
				reader->cached_ctid_offsets,
				header->num_docs * sizeof(OffsetNumber));
	}

	return reader;
}

/* Open only the version-normalized header, without loading the page map. */
TpSegmentReader *
tp_segment_open_header(Relation index, BlockNumber root_block)
{
	return tp_segment_open_internal(index, root_block, false, true);
}

TpSegmentReader *
tp_segment_open_ex(Relation index, BlockNumber root_block, bool load_ctids)
{
	return tp_segment_open_internal(index, root_block, load_ctids, false);
}

/*
 * Open segment for reading (default: skip CTID preloading).
 * This is the standard entry point for query execution.
 */
TpSegmentReader *
tp_segment_open(Relation index, BlockNumber root_block)
{
	return tp_segment_open_ex(index, root_block, false);
}

/*
 * Open segment from a BufFile temp file.
 * Used by parallel build leader to read worker segments.
 *
 * The BufFile contains a flat byte stream (no page boundaries).
 * The segment header starts at base_offset in the file.
 * Caller manages BufFile lifecycle (do not close in reader).
 */
TpSegmentReader *
tp_segment_open_from_buffile(BufFile *file, uint64 base_offset)
{
	TpSegmentReader *reader;
	TpSegmentHeader *header;
	uint32			 raw_magic;
	uint32			 raw_version;
	Size			 raw_size;

	union
	{
		TpSegmentHeaderV3 v3;
		TpSegmentHeaderV4 v4;
		TpSegmentHeaderV5 v5;
		TpSegmentHeader	  v6;
	} raw;

	reader							  = palloc0(sizeof(TpSegmentReader));
	reader->index					  = NULL;
	reader->root_block				  = InvalidBlockNumber;
	reader->current_buffer			  = InvalidBuffer;
	reader->current_logical_page	  = UINT32_MAX;
	reader->ctid_pages_buffer		  = InvalidBuffer;
	reader->ctid_pages_logical_page	  = UINT32_MAX;
	reader->ctid_offsets_buffer		  = InvalidBuffer;
	reader->ctid_offsets_logical_page = UINT32_MAX;
	reader->header_buffer			  = InvalidBuffer;
	reader->page_map				  = NULL;
	reader->num_pages				  = 0;
	reader->nblocks					  = 0;

	/* Set BufFile fields */
	reader->buffile		 = file;
	reader->buffile_base = base_offset;

	header = palloc0(sizeof(TpSegmentHeader));
	{
		int				fileno;
		TpBufFileOffset offset;

		tp_buffile_decompose_offset(base_offset, &fileno, &offset);
		BufFileSeek(file, fileno, offset, SEEK_SET);
	}
	BufFileReadExact(file, &raw, 2 * sizeof(uint32));
	memcpy(&raw_magic, &raw, sizeof(uint32));
	memcpy(&raw_version, (char *)&raw + sizeof(uint32), sizeof(uint32));

	if (raw_magic != TP_SEGMENT_MAGIC)
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("invalid segment header in temp file "
						"at offset %" PRIu64,
						base_offset),
				 errdetail(
						 "magic=0x%08X, expected 0x%08X",
						 raw_magic,
						 TP_SEGMENT_MAGIC)));

	raw_size = tp_segment_header_raw_size(raw_version);
	if (raw_size == 0)
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("unsupported segment format version %u in temp file",
						raw_version)));

	BufFileReadExact(
			file,
			(char *)&raw + 2 * sizeof(uint32),
			raw_size - 2 * sizeof(uint32));
	tp_segment_decode_header((char *)&raw, raw_version, header);

	reader->header			= header;
	reader->segment_version = raw_version;

	/* No CTID caches for temp file segments */
	reader->cached_ctid_pages	= NULL;
	reader->cached_ctid_offsets = NULL;
	reader->cached_num_docs		= 0;

	return reader;
}

/*
 * Opening validated the header: a pre-V6 segment has field_count 1, and a
 * V6 fieldnorm matrix fits inside the segment, so a field-major offset for
 * an in-range field and document always stays inside the matrix.
 */
static uint8
tp_segment_get_fieldnorm(
		TpSegmentReader *reader, TpFieldId field_id, uint32 doc_id)
{
	uint8 fieldnorm = 0;

	Assert(reader != NULL);

	if (doc_id >= reader->header->num_docs)
		return 0;
	tp_segment_check_field_id(reader->header, field_id);

	tp_segment_read(
			reader,
			reader->header->fieldnorm_offset +
					tp_field_major_offset(
							field_id, doc_id, reader->header->num_docs),
			&fieldnorm,
			sizeof(fieldnorm));
	return fieldnorm;
}

void
tp_segment_read_field_stats(
		TpSegmentReader		*reader,
		TpFieldId			 field_id,
		TpSegmentFieldStats *stats)
{
	Assert(reader != NULL);
	Assert(stats != NULL);

	tp_segment_check_field_id(reader->header, field_id);

	if (reader->segment_version <= TP_SEGMENT_FORMAT_VERSION_5)
	{
		stats->populated_docs = reader->header->num_docs;
		stats->total_tokens	  = reader->header->total_tokens;
		return;
	}

	tp_segment_read(
			reader,
			reader->header->field_stats_offset +
					(uint64)field_id * sizeof(*stats),
			stats,
			sizeof(*stats));
}

static Relation
tp_test_open_index(const char *index_name)
{
	Oid oid = tp_resolve_physical_index_name(index_name);

	if (!OidIsValid(oid))
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("pg_textsearch index \"%s\" not found", index_name)));

	return index_open(oid, RowExclusiveLock);
}

TpSegmentReader *
tp_test_open_segment_bytes(const char *bytes, uint64 size, BufFile **file_out)
{
	BufFile *file = BufFileCreateTemp(false);

	BufFileWrite(file, bytes, size);
	if (file_out != NULL)
		*file_out = file;
	return tp_segment_open_from_buffile(file, 0);
}

/*
 * Run fn in a subtransaction and check that it raises sqlerrcode and, when
 * message_prefix is given, a message starting with it.
 */
static char *
tp_test_expect_error(
		void (*fn)(void *),
		void	   *arg,
		int			sqlerrcode,
		const char *message_prefix)
{
	ErrorData	 *edata	   = NULL;
	MemoryContext oldcxt   = CurrentMemoryContext;
	ResourceOwner oldowner = CurrentResourceOwner;
	char		 *result;

	BeginInternalSubTransaction(NULL);
	PG_TRY();
	{
		fn(arg);
		ReleaseCurrentSubTransaction();
		MemoryContextSwitchTo(oldcxt);
		CurrentResourceOwner = oldowner;
		result				 = pstrdup("FAIL: no error was raised");
	}
	PG_CATCH();
	{
		MemoryContextSwitchTo(oldcxt);
		edata = CopyErrorData();
		FlushErrorState();
		RollbackAndReleaseCurrentSubTransaction();
		MemoryContextSwitchTo(oldcxt);
		CurrentResourceOwner = oldowner;
		if (edata->sqlerrcode != sqlerrcode)
			result = psprintf(
					"FAIL: unexpected SQLSTATE %s",
					unpack_sql_state(edata->sqlerrcode));
		else if (
				message_prefix != NULL && strncmp(edata->message,
												  message_prefix,
												  strlen(message_prefix)) != 0)
			result = psprintf("FAIL: unexpected message: %s", edata->message);
		else
			result = pstrdup("OK");
	}
	PG_END_TRY();

	if (edata != NULL)
		FreeErrorData(edata);
	return result;
}

char *
tp_test_expect_sqlstate(void (*fn)(void *), void *arg, int sqlerrcode)
{
	return tp_test_expect_error(fn, arg, sqlerrcode, NULL);
}

static BlockNumber
tp_test_write_sample_segment(Relation index)
{
	ItemPointerData ctid_alpha[1];
	ItemPointerData ctid_title_shared[2];
	ItemPointerData ctid_beta[1];
	ItemPointerData ctid_body_shared[1];
	ItemPointerData ctid_docs[4];
	int32			freq_alpha[1]		 = {1};
	int32			freq_title_shared[2] = {1, 1};
	int32			freq_beta[1]		 = {1};
	int32			freq_body_shared[1]	 = {1};
	TermInfo		terms[]				 = {
			{.key	   = {0, 0, "alpha", 5},
								 .ctids	   = ctid_alpha,
								 .freqs	   = freq_alpha,
								 .count	   = 1,
								 .doc_freq = 1},
			{.key	   = {0, 0, "shared", 6},
								 .ctids	   = ctid_title_shared,
								 .freqs	   = freq_title_shared,
								 .count	   = 2,
								 .doc_freq = 2},
			{.key	   = {1, 0, "beta", 4},
								 .ctids	   = ctid_beta,
								 .freqs	   = freq_beta,
								 .count	   = 1,
								 .doc_freq = 1},
			{.key	   = {1, 0, "shared", 6},
								 .ctids	   = ctid_body_shared,
								 .freqs	   = freq_body_shared,
								 .count	   = 1,
								 .doc_freq = 1},
	};
	TpDocMapBuilder *docmap;
	BlockNumber		 root;
	uint32			 doc_id;

	ItemPointerSet(&ctid_alpha[0], 101, 1);
	ItemPointerSet(&ctid_title_shared[0], 101, 1);
	ItemPointerSet(&ctid_title_shared[1], 102, 2);
	ItemPointerSet(&ctid_beta[0], 101, 1);
	ItemPointerSet(&ctid_body_shared[0], 101, 1);
	ItemPointerSet(&ctid_docs[0], 101, 1);
	ItemPointerSet(&ctid_docs[1], 102, 2);
	ItemPointerSet(&ctid_docs[2], 103, 3);
	ItemPointerSet(&ctid_docs[3], 104, 4);

	docmap = tp_docmap_create(2);
	doc_id = tp_docmap_add(docmap, &ctid_docs[0]);
	tp_docmap_set_fieldnorm(docmap, doc_id, 0, 2);
	tp_docmap_set_fieldnorm(docmap, doc_id, 1, 2);
	doc_id = tp_docmap_add(docmap, &ctid_docs[1]);
	tp_docmap_set_fieldnorm(docmap, doc_id, 0, 1);
	doc_id = tp_docmap_add(docmap, &ctid_docs[2]);
	doc_id = tp_docmap_add(docmap, &ctid_docs[3]);
	(void)doc_id;
	tp_docmap_finalize(docmap);

	root = tp_write_segment(index, terms, lengthof(terms), docmap);
	tp_docmap_destroy(docmap);
	return root;
}

static char *
tp_test_copy_segment_bytes(Relation index, BlockNumber root, uint64 *size_out)
{
	TpSegmentReader *reader;
	char			*bytes;

	reader = tp_segment_open(index, root);
	if (reader == NULL)
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("could not open test segment at block %u", root)));

	bytes = palloc(reader->header->data_size);
	tp_segment_read(reader, 0, bytes, reader->header->data_size);
	*size_out = reader->header->data_size;
	tp_segment_close(reader);
	return bytes;
}

static void
tp_test_free_prefix_candidates(TpSegmentPrefixCandidates *candidates)
{
	uint32 i;

	if (candidates->iterators != NULL)
	{
		for (i = 0; i < candidates->iterator_count; i++)
			tp_segment_posting_iterator_free(&candidates->iterators[i]);
		pfree(candidates->iterators);
	}
	if (candidates->doc_bitmap != NULL)
		pfree(candidates->doc_bitmap);
}

static char *
tp_test_verify_sample_segment(
		Relation	index,
		BlockNumber root,
		bool		check_prefix,
		bool		require_compressed)
{
	TpSegmentReader	   *reader;
	TpSegmentFieldStats stats;
	TpDictEntry			entry;
	ItemPointerData		ctid;
	char			   *result = NULL;

	reader = tp_segment_open(index, root);
	if (reader == NULL)
		return psprintf("FAIL: could not open segment at block %u", root);

	if (reader->header->field_count != 2)
		result = psprintf(
				"FAIL: field_count=%u, expected 2",
				reader->header->field_count);
	else if (tp_segment_roots_get_doc_freq(index, &root, 1, 0, "shared") != 2)
		result = pstrdup("FAIL: title/shared DF was not 2");
	else if (tp_segment_roots_get_doc_freq(index, &root, 1, 1, "shared") != 1)
		result = pstrdup("FAIL: body/shared DF was not 1");
	else if (
			decode_fieldnorm(tp_segment_get_fieldnorm(reader, 1, 1)) != 0 ||
			decode_fieldnorm(tp_segment_get_fieldnorm(reader, 1, 2)) != 0 ||
			decode_fieldnorm(tp_segment_get_fieldnorm(reader, 0, 3)) != 0)
		result = pstrdup("FAIL: missing fieldnorms did not decode to zero");

	if (result == NULL)
	{
		tp_segment_read_field_stats(reader, 0, &stats);
		if (stats.populated_docs != 2 || stats.total_tokens != 3)
			result = pstrdup("FAIL: title field stats mismatch");
		else
		{
			tp_segment_read_field_stats(reader, 1, &stats);
			if (stats.populated_docs != 1 || stats.total_tokens != 2)
				result = pstrdup("FAIL: body field stats mismatch");
		}
	}

	if (result == NULL && check_prefix)
	{
		TpSegmentPrefixCandidates title_candidates = {0};
		TpSegmentPrefixCandidates body_candidates  = {0};

		tp_segment_prefix_candidates_init(
				reader, 0, "sh", 2, 1, &title_candidates);
		tp_segment_prefix_candidates_init(
				reader, 1, "sh", 2, 1, &body_candidates);
		if (title_candidates.iterator_count != 1 ||
			title_candidates.iterators[0].dict_entry.doc_freq != 2)
			result = pstrdup("FAIL: title prefix lookup mismatch");
		else if (
				body_candidates.iterator_count != 1 ||
				body_candidates.iterators[0].dict_entry.doc_freq != 1)
			result = pstrdup("FAIL: body prefix lookup mismatch");
		tp_test_free_prefix_candidates(&title_candidates);
		tp_test_free_prefix_candidates(&body_candidates);
	}

	if (result == NULL)
	{
		uint32 doc_id;

		for (doc_id = 0; result == NULL && doc_id < 4; doc_id++)
		{
			tp_segment_lookup_ctid(reader, doc_id, &ctid);
			if (ItemPointerGetBlockNumber(&ctid) != 101 + doc_id ||
				ItemPointerGetOffsetNumber(&ctid) != doc_id + 1)
				result = psprintf("FAIL: doc_id %u CTID mismatch", doc_id);
		}
	}

	if (result == NULL && require_compressed)
	{
		TpSkipEntry skip;

		if (!tp_dict_lookup(
					reader, 0, "shared", strlen("shared"), NULL, &entry))
			result = pstrdup("FAIL: compressed title/shared lookup failed");
		else
		{
			tp_segment_read_skip_entry(
					reader, entry.skip_index_offset, 0, &skip);
			if (skip.flags != TP_BLOCK_FLAG_DELTA)
				result = pstrdup("FAIL: expected compressed skip flag");
		}
	}

	tp_segment_close(reader);
	if (result == NULL)
		result = pstrdup("OK");
	return result;
}

/*
 * Fill a legacy header for a one-term, one-document image: a dictionary
 * and string, then the dictionary entry, then the document's fieldnorm, CTID
 * page and CTID offset.
 */
#define TP_TEST_FILL_LEGACY(h, e)                                            \
	do                                                                       \
	{                                                                        \
		memset(&(h), 0, sizeof(h));                                          \
		(h).magic				= TP_SEGMENT_MAGIC;                          \
		(h).version				= version;                                   \
		(h).data_size			= data_size;                                 \
		(h).next_segment		= InvalidBlockNumber;                        \
		(h).dictionary_offset	= header_size;                               \
		(h).strings_offset		= header_size + 2 * sizeof(uint32);          \
		(h).entries_offset		= (h).strings_offset + string_bytes;         \
		(h).postings_offset		= (h).entries_offset + sizeof(e);            \
		(h).skip_index_offset	= (h).postings_offset;                       \
		(h).fieldnorm_offset	= (h).postings_offset;                       \
		(h).ctid_pages_offset	= (h).fieldnorm_offset + sizeof(fieldnorm);  \
		(h).ctid_offsets_offset = (h).ctid_pages_offset + sizeof(ctid_page); \
		(h).num_terms			= 1;                                         \
		(h).num_docs			= 1;                                         \
		(h).total_tokens		= 3;                                         \
		(h).page_index			= InvalidBlockNumber;                        \
		memset(&(e), 0, sizeof(e));                                          \
		(e).block_count = 1;                                                 \
		(e).doc_freq	= 1;                                                 \
		memcpy(bytes, &(h), sizeof(h));                                      \
		memcpy(bytes + (h).entries_offset, &(e), sizeof(e));                 \
		doc_offset = (h).fieldnorm_offset;                                   \
	} while (0)

void
tp_test_build_legacy_segment(
		uint32 version, char **bytes_out, uint64 *size_out)
{
	const uint32 dict[]		  = {1, 0}; /* One term at string offset zero. */
	const uint32 length		  = 1;
	const uint32 string_bytes = 9;
	BlockNumber	 ctid_page	  = 42;
	OffsetNumber ctid_offset  = 7;
	uint8		 fieldnorm	  = encode_fieldnorm(3);
	uint8		 alive_bits[1];
	uint64		 header_size;
	uint64		 data_size;
	uint64		 doc_offset;
	char		*bytes;

	if (version == TP_SEGMENT_FORMAT_VERSION_3)
		header_size = sizeof(TpSegmentHeaderV3);
	else if (version == TP_SEGMENT_FORMAT_VERSION_4)
		header_size = sizeof(TpSegmentHeaderV4);
	else
		header_size = sizeof(TpSegmentHeaderV5);

	data_size = header_size + 2 * sizeof(uint32) + string_bytes +
				((version == TP_SEGMENT_FORMAT_VERSION_3)
						 ? sizeof(TpDictEntryV3)
						 : sizeof(TpDictEntry)) +
				sizeof(fieldnorm) + sizeof(ctid_page) + sizeof(ctid_offset) +
				((version >= TP_SEGMENT_FORMAT_VERSION_5) ? sizeof(alive_bits)
														  : 0);
	bytes = palloc0(data_size);
	/* One offset and a valid one-byte legacy term, not just header bytes. */
	{
		uint32 one = 1;

		memcpy(bytes + header_size, &one, sizeof(one));
		memcpy(bytes + header_size + 2 * sizeof(uint32), &one, sizeof(one));
		bytes[header_size + 3 * sizeof(uint32)] = 'x';
	}

	if (version == TP_SEGMENT_FORMAT_VERSION_3)
	{
		TpSegmentHeaderV3 header;
		TpDictEntryV3	  entry;

		TP_TEST_FILL_LEGACY(header, entry);
	}
	else if (version == TP_SEGMENT_FORMAT_VERSION_4)
	{
		TpSegmentHeaderV4 header;
		TpDictEntry		  entry;

		TP_TEST_FILL_LEGACY(header, entry);
	}
	else
	{
		TpSegmentHeaderV5 header;
		TpDictEntry		  entry;

		TP_TEST_FILL_LEGACY(header, entry);
		header.alive_bitset_offset = header.ctid_offsets_offset +
									 sizeof(ctid_offset);
		header.alive_count = 1;
		memcpy(bytes, &header, sizeof(header));
	}

	memcpy(bytes + header_size, dict, sizeof(dict));
	memcpy(bytes + header_size + sizeof(dict), &length, sizeof(length));
	bytes[header_size + sizeof(dict) + sizeof(length)] = 'x';
	memcpy(bytes + doc_offset, &fieldnorm, sizeof(fieldnorm));
	memcpy(bytes + doc_offset + sizeof(fieldnorm),
		   &ctid_page,
		   sizeof(ctid_page));
	memcpy(bytes + doc_offset + sizeof(fieldnorm) + sizeof(ctid_page),
		   &ctid_offset,
		   sizeof(ctid_offset));
	if (version >= TP_SEGMENT_FORMAT_VERSION_5)
	{
		tp_alive_bitset_init_data(alive_bits, 1);
		memcpy(bytes + doc_offset + sizeof(fieldnorm) + sizeof(ctid_page) +
					   sizeof(ctid_offset),
			   alive_bits,
			   sizeof(alive_bits));
	}

	*bytes_out = bytes;
	*size_out  = data_size;
}

#undef TP_TEST_FILL_LEGACY

static char *
tp_test_legacy_v3_v5_normalization(void)
{
	uint32 version;

	for (version = TP_SEGMENT_FORMAT_VERSION_3;
		 version <= TP_SEGMENT_FORMAT_VERSION_5;
		 version++)
	{
		BufFile			   *file   = NULL;
		TpSegmentReader	   *reader = NULL;
		TpSegmentFieldStats stats;
		ItemPointerData		ctid;
		char			   *bytes;
		uint64				size;
		char			   *failure = NULL;

		tp_test_build_legacy_segment(version, &bytes, &size);
		reader = tp_test_open_segment_bytes(bytes, size, &file);
		if (reader->header->field_count != 1)
			failure = psprintf(
					"FAIL: legacy v%u field_count=%u, expected 1",
					version,
					reader->header->field_count);
		else if (!tp_dict_lookup(reader, 0, "x", 1, NULL, NULL))
			failure = psprintf("FAIL: legacy v%u term not found", version);
		if (failure == NULL)
			tp_segment_read_field_stats(reader, 0, &stats);
		if (failure == NULL &&
			(stats.populated_docs != 1 || stats.total_tokens != 3))
			failure = psprintf(
					"FAIL: legacy v%u stats=(%llu,%llu), expected (1,3)",
					version,
					(unsigned long long)stats.populated_docs,
					(unsigned long long)stats.total_tokens);
		if (failure == NULL &&
			decode_fieldnorm(tp_segment_get_fieldnorm(reader, 0, 0)) != 3)
			failure = psprintf(
					"FAIL: legacy v%u fieldnorm did not decode to 3", version);
		tp_segment_lookup_ctid(reader, 0, &ctid);
		if (failure == NULL && (ItemPointerGetBlockNumber(&ctid) != 42 ||
								ItemPointerGetOffsetNumber(&ctid) != 7))
			failure = psprintf("FAIL: legacy v%u CTID mismatch", version);
		if (failure == NULL)
		{
			TpDictCursor *cursor = tp_dict_cursor_open(reader, 0);
			TpTermKey	  key;
			TpDictEntry	  entry;

			if (!tp_dict_cursor_next(cursor, &key, &entry))
				failure = psprintf("FAIL: legacy v%u empty cursor", version);
			else
			{
				if (strcmp(key.lexeme, "x") != 0 || key.field_id != 0 ||
					entry.doc_freq != 1 ||
					tp_dict_cursor_ordinal(cursor) != 0 ||
					!tp_dict_lookup(reader, 0, "x", 1, NULL, NULL) ||
					tp_dict_lower_bound(reader, 0, "y", 1) != 1)
					failure = psprintf(
							"FAIL: legacy v%u dictionary API", version);
				pfree((char *)key.lexeme);
			}
			tp_dict_cursor_close(cursor);
		}
		tp_segment_close(reader);
		BufFileClose(file);
		pfree(bytes);
		if (failure != NULL)
			return failure;
	}

	return pstrdup("OK");
}

typedef struct TpTestCorruptSegment
{
	const char *bytes;
	uint64		size;
	bool		read_term;
} TpTestCorruptSegment;

static void
tp_test_open_corrupt_segment(void *arg)
{
	TpTestCorruptSegment *corrupt = arg;
	BufFile				 *file	  = NULL;
	TpSegmentReader		 *reader;

	reader = tp_test_open_segment_bytes(corrupt->bytes, corrupt->size, &file);
	if (corrupt->read_term)
	{
		TpTermKey key;

		tp_dict_key_at(reader, 0, &key);
		pfree((char *)key.lexeme);
	}
	tp_segment_close(reader);
	BufFileClose(file);
}

static BlockNumber tp_test_write_one_term_segment(
		Relation	index,
		uint16		field_count,
		BlockNumber block,
		const char *lexeme);

static char *
tp_test_v6_expect_index_corrupted(Relation index, const char *case_name)
{
	TpTestCorruptSegment corrupt;
	char				*bytes;
	uint32				 one = 1;
	uint64				 size;
	char				*result;
	TpSegmentHeader		*header;
	BlockNumber			 root;

	root   = tp_test_write_one_term_segment(index, 3, 101, "alpha");
	bytes  = tp_test_copy_segment_bytes(index, root, &size);
	header = (TpSegmentHeader *)bytes;
	if (strcmp(case_name, "v6_corrupt_field_id") == 0)
		bytes[header->strings_offset + 3] = (uint8)header->field_count;
	else if (strcmp(case_name, "v6_corrupt_dict_index") == 0)
		header->strings_offset--;
	else if (strcmp(case_name, "v6_corrupt_skip_base") == 0)
		memcpy(bytes + header->dictionary_offset +
					   offsetof(TpDictBlockIndexEntry, first_skip_index),
			   &one,
			   sizeof(one));
	else if (strcmp(case_name, "v6_corrupt_field_stats_extent") == 0)
		header->fieldnorm_offset--;
	else if (strcmp(case_name, "v6_corrupt_string_bounds") == 0)
	{
		TpDictBlockIndexEntry entry =
				{.data_offset	   = (uint32)(header->entries_offset -
										  header->strings_offset),
				 .first_skip_index = 0};

		memcpy(bytes + header->dictionary_offset, &entry, sizeof(entry));
	}
	else if (strcmp(case_name, "v6_corrupt_field_count") == 0)
		header->field_count = 0;
	else if (strcmp(case_name, "v6_corrupt_offsets") == 0)
		header->field_stats_offset = header->fieldnorm_offset + 1;
	else if (strcmp(case_name, "v6_corrupt_header_offsets") == 0)
	{
		header->skip_index_offset  = 0;
		header->field_stats_offset = 0;
	}
	else if (strcmp(case_name, "v6_corrupt_matrix_size") == 0)
		header->ctid_pages_offset--;
	else
		return psprintf("FAIL: unknown corruption case '%s'", case_name);

	corrupt.bytes	  = bytes;
	corrupt.size	  = size;
	corrupt.read_term = strcmp(case_name, "v6_corrupt_string_bounds") == 0 ||
						strcmp(case_name, "v6_corrupt_field_id") == 0 ||
						strcmp(case_name, "v6_corrupt_skip_base") == 0;
	result = tp_test_expect_sqlstate(
			tp_test_open_corrupt_segment, &corrupt, ERRCODE_INDEX_CORRUPTED);
	pfree(bytes);
	return result;
}

/*
 * Write a one-document, one-term segment with the given field count.  A
 * single-field segment builds a field-count mismatch against
 * tp_test_write_sample_segment()'s two-field segment; a two-field one on
 * distinct CTIDs agrees with that segment but can still disagree with the
 * publishing index's own metapage field_count.
 */
static BlockNumber
tp_test_write_one_term_segment(
		Relation	index,
		uint16		field_count,
		BlockNumber block,
		const char *lexeme)
{
	ItemPointerData ctid_term[1];
	ItemPointerData ctid_docs[1];
	int32			freq_term[1] = {1};
	TermInfo		terms[]		 = {
			{.key	   = {0, 0, lexeme, strlen(lexeme)},
						 .ctids	   = ctid_term,
						 .freqs	   = freq_term,
						 .count	   = 1,
						 .doc_freq = 1}};
	TpDocMapBuilder *docmap;
	BlockNumber		 root;
	uint32			 doc_id;

	ItemPointerSet(&ctid_term[0], block, 1);
	ItemPointerSet(&ctid_docs[0], block, 1);

	docmap = tp_docmap_create(field_count);
	doc_id = tp_docmap_add(docmap, &ctid_docs[0]);
	tp_docmap_set_fieldnorm(docmap, doc_id, 0, 1);
	tp_docmap_finalize(docmap);

	root = tp_write_segment(index, terms, lengthof(terms), docmap);
	tp_docmap_destroy(docmap);
	return root;
}

/*
 * Merging sources whose field counts disagree is a corruption case that
 * must be rejected by the merge layer itself, before any output page is
 * written.  Consistent multi-field input is supported and is covered by
 * the end-to-end multi-field compaction regressions.
 */
typedef struct TpTestMergeBatch
{
	Relation	 index;
	BlockNumber *roots;
	uint16		 field_count;
} TpTestMergeBatch;

static void
tp_test_merge_batch(void *arg)
{
	TpTestMergeBatch	 *merge = arg;
	TpMergedSegmentResult result;

	(void)tp_merge_segment_batch(
			merge->index,
			merge->roots,
			2,
			1,
			InvalidBlockNumber,
			merge->field_count,
			&result);
}

static char *
tp_test_v6_merge_field_mismatch(Relation index)
{
	BlockNumber		 roots[2];
	TpIndexMetaPage	 metap;
	TpTestMergeBatch merge;

	roots[0] = tp_test_write_sample_segment(index);
	roots[1] = tp_test_write_one_term_segment(index, 1, 201, "solo");

	metap			  = tp_get_metapage(index);
	merge.index		  = index;
	merge.roots		  = roots;
	merge.field_count = metap->field_count;
	pfree(metap);

	return tp_test_expect_sqlstate(
			tp_test_merge_batch, &merge, ERRCODE_DATA_CORRUPTED);
}

typedef struct TpTestSegmentAt
{
	Relation	index;
	BlockNumber root;
	char	   *bytes;
	uint64		size;
} TpTestSegmentAt;

static void
tp_test_set_segment_version(Relation index, BlockNumber root, uint32 version)
{
	Buffer			  buf;
	GenericXLogState *state;
	Page			  page;

	buf = ReadBuffer(index, root);
	LockBuffer(buf, BUFFER_LOCK_EXCLUSIVE);
	state = GenericXLogStart(index);
	page  = GenericXLogRegisterBuffer(state, buf, 0);
	memcpy(PageGetContents(page) + sizeof(uint32), &version, sizeof(version));
	GenericXLogFinish(state);
	UnlockReleaseBuffer(buf);
}

static void
tp_test_open_segment_at(void *arg)
{
	TpTestSegmentAt *at = arg;

	tp_segment_close(tp_segment_open(at->index, at->root));
}

static void
tp_test_dump_segment_at(void *arg)
{
	TpTestSegmentAt *at = arg;
	StringInfoData	 str;
	DumpOutput		 out;

	initStringInfo(&str);
	dump_init_string(&out, &str);
	tp_dump_segment_to_output(at->index, at->root, &out);
}

static void
tp_test_open_segment_copy(void *arg)
{
	TpTestSegmentAt *at = arg;
	BufFile			*file;

	tp_segment_close(tp_test_open_segment_bytes(at->bytes, at->size, &file));
	BufFileClose(file);
}

/*
 * A header version newer than this build understands must be rejected by
 * every header reader -- page open, dump, and temp-file open -- rather
 * than decoded as the current format.
 */
static char *
tp_test_v6_unknown_version(Relation index)
{
	TpTestSegmentAt at;
	uint32			unknown = TP_SEGMENT_FORMAT_VERSION + 1;
	char		   *at_block;
	char		   *in_file;
	char		   *result;

	at.index = index;
	at.root	 = tp_test_write_sample_segment(index);
	at.bytes = tp_test_copy_segment_bytes(index, at.root, &at.size);
	memcpy(at.bytes + sizeof(uint32), &unknown, sizeof(unknown));
	at_block = psprintf(
			"unsupported segment format version %u at block", unknown);
	in_file = psprintf(
			"unsupported segment format version %u in temp file", unknown);

	tp_test_set_segment_version(index, at.root, unknown);
	result = tp_test_expect_error(
			tp_test_open_segment_at, &at, ERRCODE_DATA_CORRUPTED, at_block);
	if (strcmp(result, "OK") == 0)
		result = tp_test_expect_error(
				tp_test_dump_segment_at,
				&at,
				ERRCODE_DATA_CORRUPTED,
				at_block);
	if (strcmp(result, "OK") == 0)
		result = tp_test_expect_error(
				tp_test_open_segment_copy,
				&at,
				ERRCODE_DATA_CORRUPTED,
				in_file);
	tp_test_set_segment_version(index, at.root, TP_SEGMENT_FORMAT_VERSION);

	pfree(at.bytes);
	return result;
}

static char *
tp_test_publish_sample_l0(Relation index)
{
	BlockNumber root;

	root = tp_test_write_sample_segment(index);
	tp_link_l0_chain_head(index, root, NULL);
	return pstrdup("OK");
}

/*
 * Publish two disjoint two-field segments as the entire L0 chain of a
 * fresh index.  Both sources agree with each other on field_count, so
 * the existing "do the selected sources agree with each other" preflight
 * cannot catch a mismatch against a single-field index; only comparing
 * against the index's own metapage field_count can.
 */
static char *
tp_test_publish_two_field_pair_l0(Relation index)
{
	BlockNumber root_a;
	BlockNumber root_b;

	root_a = tp_test_write_sample_segment(index);
	tp_link_l0_chain_head(index, root_a, NULL);
	root_b = tp_test_write_one_term_segment(index, 2, 301, "gammavariant");
	tp_link_l0_chain_head(index, root_b, NULL);
	return pstrdup("OK");
}

static char *
tp_test_verify_serial_fieldnorms(Relation index)
{
	TpIndexMetaPage	 metap;
	TpSegmentReader *reader;
	BlockNumber		 root;
	char			*result = NULL;

	metap = tp_get_metapage(index);
	root  = metap->level_heads[0];
	pfree(metap);

	if (!BlockNumberIsValid(root))
		return pstrdup("FAIL: serial build has no L0 segment");

	reader = tp_segment_open(index, root);
	if (reader == NULL)
		return psprintf("FAIL: could not open segment at block %u", root);

	if (reader->header->field_count < 3 || reader->header->num_docs != 4)
		result = psprintf(
				"FAIL: field_count=%u num_docs=%u, expected 3 fields and 4 "
				"docs",
				reader->header->field_count,
				reader->header->num_docs);
	else if (decode_fieldnorm(tp_segment_get_fieldnorm(reader, 1, 0)) != 1)
		result = pstrdup("FAIL: field 1 doc 0 norm was not 1");
	else if (decode_fieldnorm(tp_segment_get_fieldnorm(reader, 1, 1)) != 3)
		result = pstrdup("FAIL: field 1 doc 1 norm was not 3");
	else if (decode_fieldnorm(tp_segment_get_fieldnorm(reader, 2, 0)) != 1)
		result = pstrdup("FAIL: field 2 doc 0 norm was not 1");

	tp_segment_close(reader);
	return result != NULL ? result : pstrdup("OK");
}

static char *
tp_test_dict_api(Relation index)
{
	const uint32	 terms_per_field = 1025;
	const uint32	 num_terms		 = 2 * terms_per_field;
	ItemPointerData	 ctid;
	int32			 frequency = 1;
	TermInfo		*terms	   = palloc0_array(TermInfo, num_terms);
	TpDocMapBuilder *docmap	   = tp_docmap_create(2);
	BlockNumber		 root;
	char			*bytes;
	uint64			 size;
	char			*result = NULL;

	ItemPointerSet(&ctid, 201, 1);
	tp_docmap_add(docmap, &ctid);
	tp_docmap_set_fieldnorm(docmap, 0, 0, terms_per_field);
	tp_docmap_set_fieldnorm(docmap, 0, 1, terms_per_field);
	tp_docmap_finalize(docmap);
	for (uint32 i = 0; i < num_terms; i++)
	{
		char *term = psprintf("key%04u", (i % terms_per_field) * 2);

		terms[i].key =
				tp_term_key_make(i / terms_per_field, term, strlen(term));
		terms[i].ctids = &ctid;
		terms[i].freqs = &frequency;
		terms[i].count = terms[i].doc_freq = 1;
	}
	root = tp_write_segment(index, terms, num_terms, docmap);
	tp_docmap_destroy(docmap);
	tp_free_dictionary(terms, num_terms);
	bytes = tp_test_copy_segment_bytes(index, root, &size);

	for (int temporary = 0; temporary < 2 && result == NULL; temporary++)
	{
		BufFile			*file = NULL;
		TpSegmentReader *reader =
				temporary ? tp_test_open_segment_bytes(bytes, size, &file)
						  : tp_segment_open(index, root);
		TpDictCursor *cursor = tp_dict_cursor_open(reader, 0);

		for (uint32 i = 0; i < num_terms; i++)
		{
			TpTermKey	key;
			TpTermKey	at_key;
			TpDictEntry entry;
			TpDictEntry at_entry;
			TpDictEntry found_entry;
			uint32		found_ordinal;
			char *missing = psprintf("key%04u", (i % terms_per_field) * 2 + 1);

			if (!tp_dict_cursor_next(cursor, &key, &entry))
			{
				result = psprintf("FAIL: cursor ended at %u", i);
				pfree(missing);
				break;
			}
			tp_dict_key_at(reader, i, &at_key);
			tp_dict_entry_at(reader, i, &at_entry);
			if (tp_dict_cursor_ordinal(cursor) != i ||
				tp_term_key_compare(&key, &at_key) != 0 ||
				key.lexeme == at_key.lexeme ||
				entry.doc_freq != at_entry.doc_freq ||
				entry.block_count != at_entry.block_count ||
				entry.skip_index_offset != at_entry.skip_index_offset ||
				!tp_dict_lookup(
						reader,
						key.field_id,
						key.lexeme,
						key.lexeme_len,
						&found_ordinal,
						&found_entry) ||
				found_ordinal != i || found_entry.doc_freq != entry.doc_freq ||
				tp_dict_lower_bound(
						reader, key.field_id, key.lexeme, key.lexeme_len) !=
						i ||
				tp_dict_lookup(
						reader,
						key.field_id,
						missing,
						strlen(missing),
						NULL,
						NULL) ||
				tp_dict_lower_bound(
						reader, key.field_id, missing, strlen(missing)) !=
						i + 1)
				result = psprintf("FAIL: dictionary API at ordinal %u", i);
			pfree(missing);
			pfree((char *)key.lexeme);
			pfree((char *)at_key.lexeme);
			if (result != NULL)
				break;
		}
		if (result == NULL)
		{
			TpTermKey key;

			if (tp_dict_cursor_next(cursor, &key, NULL))
				result = pstrdup("FAIL: cursor did not end");
			else if (tp_dict_lower_bound(reader, 0, "", 0) != 0)
				result = pstrdup("FAIL: lower bound before first term");
		}
		tp_dict_cursor_close(cursor);
		/* Nonzero starts must retain absolute ordinals across a window. */
		{
			MemoryContext owner		   = CurrentMemoryContext;
			MemoryContext step_context = AllocSetContextCreate(
					owner,
					"Dictionary cursor test step",
					ALLOCSET_SMALL_SIZES);

			cursor = tp_dict_cursor_open(reader, 1023);
			for (uint32 i = 1023; i < num_terms && result == NULL; i++)
			{
				TpTermKey key;
				bool	  next;

				MemoryContextSwitchTo(step_context);
				next = tp_dict_cursor_next(cursor, &key, NULL);
				MemoryContextSwitchTo(owner);
				if (!next)
				{
					result = pstrdup("FAIL: nonzero cursor ended early");
					break;
				}
				if (tp_dict_cursor_ordinal(cursor) != i ||
					key.field_id != i / terms_per_field)
					result = pstrdup("FAIL: nonzero cursor ordinal or field");
				pfree((char *)key.lexeme);
				MemoryContextReset(step_context);
			}
			MemoryContextDelete(step_context);
			tp_dict_cursor_close(cursor);
		}
		tp_segment_close(reader);
		if (file != NULL)
			BufFileClose(file);
	}
	pfree(bytes);
	return result != NULL ? result : pstrdup("OK");
}

PG_FUNCTION_INFO_V1(bm25_test_segment_format);

typedef struct TpTestDictCodec
{
	TpSegmentReader reader;
	int				operation;
	const char	   *probe;
} TpTestDictCodec;

static void
tp_test_dict_write(void *arg, const void *bytes, Size length)
{
	BufFileWrite((BufFile *)arg, bytes, length);
}

static uint32
tp_test_dict_df(uint32 ordinal)
{
	static const uint32 values[] =
			{0, 1, 2, 127, 128, 129, 256, 257, 16383, 16384};

	return ordinal < 64 ? 0 : values[ordinal % lengthof(values)];
}

static TpTermKey
tp_test_dict_key(uint32 ordinal, uint32 count, bool long_keys)
{
	uint32 per_field = (count + 1) / 2;
	char  *lexeme;

	if (long_keys)
	{
		lexeme = palloc(TP_MAX_TERM_LENGTH + 1);
		memset(lexeme, 'a' + ordinal, TP_MAX_TERM_LENGTH);
		lexeme[TP_MAX_TERM_LENGTH] = '\0';
	}
	else
		lexeme = psprintf("key%05u", (ordinal % per_field) * 2);
	return tp_term_key_make(
			long_keys ? 0 : ordinal / per_field, lexeme, strlen(lexeme));
}

static void
tp_test_dict_codec_reader(TpTestDictCodec *test, uint32 count, bool long_keys)
{
	TpSegmentHeader *header		 = palloc0(sizeof(*header));
	TpDictEncoder	*encoder	 = tp_dict_encoder_create(count);
	uint64			 skips		 = 0;
	uint8			 zeros[8192] = {0};
	uint64			 remaining;

	memset(test, 0, sizeof(*test));
	for (uint32 i = 0; i < count; i++)
		skips += tp_posting_block_count(tp_test_dict_df(i));
	header->num_terms		  = count;
	header->field_count		  = 2;
	header->skip_index_offset = sizeof(*header);
	header->dictionary_offset = sizeof(*header) + skips * sizeof(TpSkipEntry);
	header->strings_offset	  = header->dictionary_offset +
							 tp_dict_index_size(count);
	test->reader.header			 = header;
	test->reader.segment_version = TP_SEGMENT_FORMAT_VERSION_6;
	test->reader.buffile		 = BufFileCreateTemp(false);
	remaining					 = header->dictionary_offset;
	while (remaining > 0)
	{
		Size amount = (Size)Min(remaining, (uint64)sizeof(zeros));

		BufFileWrite(test->reader.buffile, zeros, amount);
		remaining -= amount;
	}
	for (uint32 i = 0; i < count; i++)
	{
		TpTermKey key = tp_test_dict_key(i, count, long_keys);
		uint32	  df  = tp_test_dict_df(i);

		tp_dict_encoder_add(
				encoder, &key, df, (uint32)tp_posting_block_count(df));
		pfree((char *)key.lexeme);
	}
	header->entries_offset = header->dictionary_offset +
							 tp_dict_encoder_finish(
									 encoder,
									 tp_test_dict_write,
									 test->reader.buffile);
	header->field_stats_offset = header->entries_offset;
	header->data_size		   = header->entries_offset;
}

static void
tp_test_dict_codec_close(TpTestDictCodec *test)
{
	BufFileClose(test->reader.buffile);
	pfree(test->reader.header);
}

static void
tp_test_dict_codec_walk(void *arg)
{
	TpTestDictCodec *test = arg;
	TpDictCursor	*cursor;
	TpTermKey		 key;
	TpDictEntry		 entry;

	switch (test->operation)
	{
	case 1:
		tp_dict_lookup(
				&test->reader,
				0,
				test->probe != NULL ? test->probe : "key00000",
				8,
				NULL,
				NULL);
		return;
	case 2:
		tp_dict_lower_bound(
				&test->reader,
				0,
				test->probe != NULL ? test->probe : "key00000",
				8);
		return;
	case 3:
		tp_dict_key_at(&test->reader, 0, &key);
		pfree((char *)key.lexeme);
		return;
	case 4:
		tp_dict_entry_at(&test->reader, 0, &entry);
		return;
	default:
		break;
	}
	cursor = tp_dict_cursor_open(&test->reader, 0);
	while (tp_dict_cursor_next(cursor, &key, &entry))
		pfree((char *)key.lexeme);
	tp_dict_cursor_close(cursor);
}

static void
tp_test_dict_patch(
		TpTestDictCodec *test, uint64 offset, const void *bytes, Size length)
{
	int				fileno;
	TpBufFileOffset position;

	tp_buffile_decompose_offset(offset, &fileno, &position);
	if (BufFileSeek(test->reader.buffile, fileno, position, SEEK_SET) != 0)
		elog(ERROR, "could not seek dictionary test file");
	BufFileWrite(test->reader.buffile, bytes, length);
}

static void
tp_test_vector_varint_overflow(void *arg)
{
	const uint8 *bytes	= arg;
	const uint8 *cursor = bytes;

	tpvector_varint_decode(&cursor, bytes + 5);
}

static char *
tp_test_dict_codec(Relation index)
{
	static const uint32 shapes[] = {0, 1, 2, 63, 64, 65, 129, 2050};

	static const struct
	{
		const char *name;
		uint32		count;
		const uint8 bytes[14];
		Size		length;
		uint32		skips;
	} bad_data[] = {
			{"first_shared", 1, {1, 3, 0, 0, 'a', 0}, 6, 0},
			{"shared_too_long", 2, {0, 3, 0, 0, 'a', 0, 4, 0, 0}, 9, 0},
			{"short_key", 1, {0, 1, 0, 0}, 4, 0},
			{"long_key", 1, {0, 0xff, 0xff, 0xff, 0x7f}, 5, 0},
			{"suffix_truncated", 1, {0, 3, 0}, 3, 0},
			{"varint_truncated", 1, {0x80}, 1, 0},
			{"varint_six_bytes", 1, {0x80, 0x80, 0x80, 0x80, 0x80, 0}, 6, 0},
			{"varint_fifth_overflow", 1, {0x80, 0x80, 0x80, 0x80, 0x10}, 5, 0},
			{"varint_nonminimal", 1, {0x80, 0, 3, 0, 0, 'a', 0}, 7, 0},
			{"lexeme_nul", 1, {0, 3, 0, 0, 0, 0}, 6, 0},
			{"bad_field", 1, {0, 3, 0, 2, 'a', 0}, 6, 0},
			{"df_overflow",
			 1,
			 {0, 3, 0, 0, 'a', 0xff, 0xff, 0xff, 0xff, 0x10},
			 10,
			 0},
			{"df_skip_overrun", 1, {0, 3, 0, 0, 'a', 1}, 6, 0},
			{"df_skip_underrun", 1, {0, 3, 0, 0, 'a', 0}, 6, 1},
			{"duplicate_key", 2, {0, 3, 0, 0, 'a', 0, 3, 0, 0}, 9, 0},
			{"descending_key", 2, {0, 3, 0, 0, 'b', 0, 2, 1, 'a', 0}, 10, 0},
			{"extra_bytes", 1, {0, 3, 0, 0, 'a', 0, 0}, 7, 0},
			{"too_few_terms", 2, {0, 3, 0, 0, 'a', 0}, 6, 0},
	};

	(void)index;
	{
		uint8 invalid[] = {0xff, 0xff, 0xff, 0xff, 0x10};
		char *result	= tp_test_expect_error(
				   tp_test_vector_varint_overflow,
				   invalid,
				   ERRCODE_DATA_CORRUPTED,
				   "bm25vector varint exceeds 32 bits");

		if (strcmp(result, "OK") != 0)
			return result;
		pfree(result);
	}
	for (Size shape = 0; shape <= lengthof(shapes); shape++)
	{
		bool			long_keys = shape == lengthof(shapes);
		uint32			count	  = long_keys ? 2 : shapes[shape];
		TpTestDictCodec test;
		TpDictCursor   *cursor;
		uint64			skips = 0;
		TpTermKey		key;

		tp_test_dict_codec_reader(&test, count, long_keys);
		tp_dict_validate_layout(test.reader.header);
		cursor = tp_dict_cursor_open(&test.reader, 0);
		for (uint32 i = 0; i < count; i++)
		{
			TpTermKey	expected = tp_test_dict_key(i, count, long_keys);
			TpTermKey	at;
			TpDictEntry entry;
			TpDictEntry at_entry;
			TpDictEntry found;
			uint32		ordinal = PG_UINT32_MAX;

			if (!tp_dict_cursor_next(cursor, &key, &entry))
				return psprintf("FAIL: codec cursor ended at %u/%u", i, count);
			tp_dict_key_at(&test.reader, i, &at);
			tp_dict_entry_at(&test.reader, i, &at_entry);
			if (tp_term_key_compare(&expected, &key) != 0 ||
				tp_term_key_compare(&at, &key) != 0 ||
				at.lexeme == key.lexeme ||
				tp_dict_cursor_ordinal(cursor) != i ||
				entry.doc_freq != tp_test_dict_df(i) ||
				entry.block_count != tp_posting_block_count(entry.doc_freq) ||
				entry.skip_index_offset !=
						test.reader.header->skip_index_offset +
								skips * sizeof(TpSkipEntry) ||
				entry.doc_freq != at_entry.doc_freq ||
				entry.skip_index_offset != at_entry.skip_index_offset ||
				!tp_dict_lookup(
						&test.reader,
						key.field_id,
						key.lexeme,
						key.lexeme_len,
						&ordinal,
						&found) ||
				ordinal != i || found.doc_freq != entry.doc_freq ||
				found.skip_index_offset != entry.skip_index_offset ||
				tp_dict_lower_bound(
						&test.reader,
						key.field_id,
						key.lexeme,
						key.lexeme_len) != i)
				return psprintf("FAIL: codec API at %u/%u", i, count);
			skips += entry.block_count;
			if (!long_keys)
			{
				char *missing =
						psprintf("key%05u", (i % ((count + 1) / 2)) * 2 + 1);

				if (tp_dict_lookup(
							&test.reader,
							key.field_id,
							missing,
							strlen(missing),
							NULL,
							NULL) ||
					tp_dict_lower_bound(
							&test.reader,
							key.field_id,
							missing,
							strlen(missing)) != i + 1)
					return psprintf("FAIL: codec miss at %u/%u", i, count);
				pfree(missing);
			}
			pfree((char *)expected.lexeme);
			pfree((char *)at.lexeme);
			pfree((char *)key.lexeme);
		}
		if (tp_dict_cursor_next(cursor, &key, NULL) ||
			tp_dict_lower_bound(&test.reader, 0, "", 0) != 0 ||
			tp_dict_lower_bound(&test.reader, 1, "z", 1) != count ||
			tp_dict_lookup(&test.reader, 1, "z", 1, NULL, NULL))
			return psprintf("FAIL: codec end/miss for %u terms", count);
		tp_dict_cursor_close(cursor);
		/* Nonzero starts, including the final position, use absolute ordinals.
		 */
		for (uint32 start = 0; start <= count;
			 start += (start < count ? Min(63U, count - start) : 1))
		{
			cursor = tp_dict_cursor_open(&test.reader, start);
			if (start < count)
			{
				if (!tp_dict_cursor_next(cursor, &key, NULL) ||
					tp_dict_cursor_ordinal(cursor) != start)
					return psprintf("FAIL: codec nonzero start %u", start);
				pfree((char *)key.lexeme);
			}
			else if (tp_dict_cursor_next(cursor, &key, NULL))
				return pstrdup("FAIL: codec end cursor returned a term");
			tp_dict_cursor_close(cursor);
		}
		tp_test_dict_codec_close(&test);
	}
	/* Exercise short/padded and colliding signposts across block boundaries.
	 */
	for (int pattern = 0; pattern < 3; pattern++)
	{
		const uint32	 count	= 514;
		const char		*prefix = pattern == 0 ? ""
								: pattern == 1 ? "abcdef"
											   : "abcde\303\251";
		TpTestDictCodec	 test;
		TpDictEncoder	*encoder = tp_dict_encoder_create(count);
		TpSegmentHeader *header;
		TpDictCursor	*cursor;

		tp_test_dict_codec_reader(&test, count, false);
		header					  = test.reader.header;
		header->dictionary_offset = header->skip_index_offset;
		header->strings_offset	  = header->dictionary_offset +
								 tp_dict_index_size(count);
		if (BufFileSeek(
					test.reader.buffile,
					0,
					header->dictionary_offset,
					SEEK_SET) != 0)
			elog(ERROR, "could not seek signpost test file");
		for (uint32 i = 0; i < count; i++)
		{
			char	 *lexeme = psprintf("%s%04u", prefix, (i % 257) * 2);
			TpTermKey key = tp_term_key_make(i / 257, lexeme, strlen(lexeme));

			tp_dict_encoder_add(encoder, &key, 0, 0);
			pfree(lexeme);
		}
		header->entries_offset = header->dictionary_offset +
								 tp_dict_encoder_finish(
										 encoder,
										 tp_test_dict_write,
										 test.reader.buffile);
		header->field_stats_offset = header->data_size =
				header->entries_offset;
		cursor = tp_dict_cursor_open(&test.reader, 0);
		for (uint32 i = 0; i < count; i++)
		{
			char	 *lexeme  = psprintf("%s%04u", prefix, (i % 257) * 2);
			char	 *missing = psprintf("%s%04u", prefix, (i % 257) * 2 + 1);
			TpTermKey key;
			TpDictEntry entry;
			uint32		ordinal;

			if (!tp_dict_lookup(
						&test.reader,
						i / 257,
						lexeme,
						strlen(lexeme),
						&ordinal,
						&entry) ||
				ordinal != i || entry.doc_freq != 0 ||
				tp_dict_lower_bound(
						&test.reader, i / 257, lexeme, strlen(lexeme)) != i ||
				tp_dict_lookup(
						&test.reader,
						i / 257,
						missing,
						strlen(missing),
						NULL,
						NULL) ||
				tp_dict_lower_bound(
						&test.reader, i / 257, missing, strlen(missing)) !=
						i + 1 ||
				!tp_dict_cursor_next(cursor, &key, NULL) ||
				key.field_id != i / 257 || strcmp(key.lexeme, lexeme) != 0)
				return psprintf(
						"FAIL: signpost pattern %d ordinal %u", pattern, i);
			pfree((char *)key.lexeme);
			pfree(lexeme);
			pfree(missing);
		}
		tp_dict_cursor_close(cursor);
		if (pattern == 0)
		{
			TpDictBlockIndexEntry entry;
			char				 *result;

			tp_segment_read(
					&test.reader,
					header->dictionary_offset,
					&entry,
					sizeof(entry));
			entry.abbreviation[7] = 1;
			tp_test_dict_patch(
					&test, header->dictionary_offset, &entry, sizeof(entry));
			result = tp_test_expect_sqlstate(
					tp_test_dict_codec_walk, &test, ERRCODE_INDEX_CORRUPTED);
			if (strcmp(result, "OK") != 0)
				return psprintf("FAIL: signpost padding: %s", result);
			pfree(result);
		}
		tp_test_dict_codec_close(&test);
	}
	/* A wrong separator can remain ordered while excluding an existing key. */
	for (int mutation = 0; mutation < 4; mutation++)
	{
		for (int operation = 1; operation <= 2; operation++)
		{
			const char *probes[] =
					{"key00128", "key00127", "key00080", "key00081"};
			TpTestDictCodec		  test;
			TpDictBlockIndexEntry entry;
			uint64				  offset;
			char				 *result;

			tp_test_dict_codec_reader(&test, 514, false);
			offset = test.reader.header->dictionary_offset + sizeof(entry);
			tp_segment_read(&test.reader, offset, &entry, sizeof(entry));
			entry.abbreviation[7] = mutation < 2 ? '2' : '0';
			tp_test_dict_patch(&test, offset, &entry, sizeof(entry));
			test.operation = operation;
			test.probe	   = probes[mutation];
			result		   = tp_test_expect_sqlstate(
					tp_test_dict_codec_walk, &test, ERRCODE_INDEX_CORRUPTED);
			tp_test_dict_codec_close(&test);
			if (strcmp(result, "OK") != 0)
				return psprintf(
						"FAIL: excluding signpost mutation %d operation %d: "
						"%s",
						mutation,
						operation,
						result);
			pfree(result);
		}
	}
	for (int bad = 0; bad < 4; bad++)
	{
		for (int operation = 0; operation < 5; operation++)
		{
			TpTestDictCodec		  test;
			TpDictBlockIndexEntry entry;
			char				 *result;

			tp_test_dict_codec_reader(&test, bad == 3 ? 129 : 1, false);
			tp_segment_read(
					&test.reader,
					test.reader.header->dictionary_offset,
					&entry,
					sizeof(entry));
			if (bad == 0)
				entry.abbreviation[1] = 2;
			else if (bad == 1)
				entry.abbreviation[2] ^= 1;
			else if (bad == 2)
				entry.abbreviation[7] ^= 1;
			else
				memset(entry.abbreviation + 2, 'z', 6);
			tp_test_dict_patch(
					&test,
					test.reader.header->dictionary_offset,
					&entry,
					sizeof(entry));
			test.operation = operation;
			result		   = tp_test_expect_sqlstate(
					tp_test_dict_codec_walk, &test, ERRCODE_INDEX_CORRUPTED);
			tp_test_dict_codec_close(&test);
			if (strcmp(result, "OK") != 0)
				return psprintf(
						"FAIL: signpost corruption %d operation %d: %s",
						bad,
						operation,
						result);
			pfree(result);
		}
	}
	{
		const char		*lexemes[] = {"a", "a\303\251", "a\303\252"};
		TpTestDictCodec	 test;
		TpDictEncoder	*encoder = tp_dict_encoder_create(lengthof(lexemes));
		TpDictCursor	*cursor;
		TpSegmentHeader *header;

		tp_test_dict_codec_reader(&test, lengthof(lexemes), false);
		header = test.reader.header;
		if (BufFileSeek(
					test.reader.buffile,
					0,
					header->dictionary_offset,
					SEEK_SET) != 0)
			elog(ERROR, "could not seek dictionary test file");
		for (Size i = 0; i < lengthof(lexemes); i++)
		{
			TpTermKey key =
					tp_term_key_make(0, lexemes[i], strlen(lexemes[i]));

			tp_dict_encoder_add(encoder, &key, 0, 0);
		}
		header->entries_offset = header->dictionary_offset +
								 tp_dict_encoder_finish(
										 encoder,
										 tp_test_dict_write,
										 test.reader.buffile);
		header->field_stats_offset = header->data_size =
				header->entries_offset;
		cursor = tp_dict_cursor_open(&test.reader, 0);
		for (Size i = 0; i < lengthof(lexemes); i++)
		{
			TpTermKey key;

			if (!tp_dict_cursor_next(cursor, &key, NULL) ||
				strcmp(key.lexeme, lexemes[i]) != 0 ||
				!tp_dict_lookup(
						&test.reader,
						0,
						lexemes[i],
						strlen(lexemes[i]),
						NULL,
						NULL))
				return pstrdup(
						"FAIL: codec UTF8 split or term-prefix ordering");
			pfree((char *)key.lexeme);
		}
		if (tp_dict_lower_bound(&test.reader, 0, "aa", 2) != 1)
			return pstrdup("FAIL: codec UTF8 lower bound");
		tp_dict_cursor_close(cursor);
		tp_test_dict_codec_close(&test);
	}
	/* Put a two-byte shared length or df across the 8 KiB read window. */
	for (int boundary = 0; boundary < 2; boundary++)
	{
		TpTestDictCodec	 test;
		TpDictEncoder	*encoder = tp_dict_encoder_create(2);
		TpDictCursor	*cursor;
		TpSegmentHeader *header;
		uint32			 length = 8192 - (boundary == 0 ? 7 : 11);
		char			*lexeme = palloc(length + 1);
		TpTermKey		 key	= tp_term_key_make(0, lexeme, length);
		TpDictEntry		 entry;
		uint32			 ordinal;

		tp_test_dict_codec_reader(&test, 2, false);
		header					  = test.reader.header;
		header->dictionary_offset = header->skip_index_offset +
									sizeof(TpSkipEntry);
		header->strings_offset = header->dictionary_offset +
								 tp_dict_index_size(2);
		memset(lexeme, 'a', length);
		lexeme[length] = '\0';
		tp_dict_encoder_add(encoder, &key, 0, 0);
		lexeme[length - 1] = 'b';
		tp_dict_encoder_add(encoder, &key, 128, 1);
		if (BufFileSeek(
					test.reader.buffile,
					0,
					header->dictionary_offset,
					SEEK_SET) != 0)
			elog(ERROR, "could not seek dictionary boundary test file");
		header->entries_offset = header->dictionary_offset +
								 tp_dict_encoder_finish(
										 encoder,
										 tp_test_dict_write,
										 test.reader.buffile);
		header->field_stats_offset = header->data_size =
				header->entries_offset;
		if (!tp_dict_lookup(
					&test.reader, 0, lexeme, length, &ordinal, &entry) ||
			ordinal != 1 || entry.doc_freq != 128 || entry.block_count != 1)
			return psprintf("FAIL: codec window boundary %d lookup", boundary);
		cursor = tp_dict_cursor_open(&test.reader, 0);
		for (int i = 0; i < 2; i++)
		{
			TpTermKey decoded;

			if (!tp_dict_cursor_next(cursor, &decoded, &entry) ||
				decoded.lexeme_len != length ||
				decoded.lexeme[length - 1] != 'a' + i ||
				entry.doc_freq != (i == 0 ? 0 : 128))
				return psprintf(
						"FAIL: codec window boundary %d cursor", boundary);
			pfree((char *)decoded.lexeme);
		}
		tp_dict_cursor_close(cursor);
		pfree(lexeme);
		tp_test_dict_codec_close(&test);
	}
	for (Size bad = 0; bad < lengthof(bad_data); bad++)
	{
		for (int operation = 0; operation < 5; operation++)
		{
			TpTestDictCodec	 test;
			TpSegmentHeader *header;
			char			*result;

			tp_test_dict_codec_reader(&test, 1, false);
			header					  = test.reader.header;
			header->num_terms		  = bad_data[bad].count;
			header->dictionary_offset = header->skip_index_offset +
										bad_data[bad].skips *
												sizeof(TpSkipEntry);
			header->strings_offset = header->dictionary_offset +
									 tp_dict_index_size(header->num_terms);
			header->entries_offset = header->strings_offset +
									 bad_data[bad].length;
			header->field_stats_offset = header->data_size =
					header->entries_offset;
			{
				TpDictBlockIndexEntry entry = {0};

				if (bad_data[bad].length >= 5)
					memcpy(entry.abbreviation, bad_data[bad].bytes + 2, 3);
				tp_test_dict_patch(
						&test,
						header->dictionary_offset,
						&entry,
						sizeof(entry));
			}
			tp_test_dict_patch(
					&test,
					header->strings_offset,
					bad_data[bad].bytes,
					bad_data[bad].length);
			test.operation = operation;
			result		   = tp_test_expect_sqlstate(
					tp_test_dict_codec_walk, &test, ERRCODE_INDEX_CORRUPTED);
			tp_test_dict_codec_close(&test);
			if (strcmp(result, "OK") != 0)
				return psprintf(
						"FAIL: codec %s operation %d: %s",
						bad_data[bad].name,
						operation,
						result);
			pfree(result);
		}
	}
	for (int bad = 0; bad < 16; bad++)
	{
		TpTestDictCodec		  test;
		TpSegmentHeader		 *header;
		TpDictBlockIndexEntry entry;
		char				 *result;

		tp_test_dict_codec_reader(
				&test, bad == 13 || bad == 15 ? 0 : 129, false);
		header = test.reader.header;
		if (header->num_terms > 0)
			tp_segment_read(
					&test.reader,
					header->dictionary_offset + sizeof(entry),
					&entry,
					sizeof(entry));
		switch (bad)
		{
		case 0:
			header->dictionary_offset = header->skip_index_offset - 1;
			break;
		case 1:
			header->dictionary_offset++;
			break;
		case 2:
			header->strings_offset++;
			break;
		case 3:
			header->entries_offset = header->strings_offset - 1;
			break;
		case 4:
			header->field_stats_offset--;
			break;
		case 5:
			header->num_terms = 0;
			break;
		case 6:
		case 7:
		{
			TpDictBlockIndexEntry first =
					{.data_offset	   = bad == 6 ? 1 : 0,
					 .first_skip_index = bad == 7 ? 1 : 0};

			tp_test_dict_patch(
					&test, header->dictionary_offset, &first, sizeof(first));
			break;
		}
		case 8:
			entry.data_offset = 0;
			break;
		case 9:
			entry.data_offset = PG_UINT32_MAX;
			break;
		case 10:
			entry.first_skip_index = PG_UINT32_MAX;
			break;
		case 11:
			entry.first_skip_index = 1;
			break;
		case 12:
		{
			/* key00128 (ordinal64) becomes key00126 (ordinal63). */
			const uint8 duplicate = '6';

			tp_test_dict_patch(
					&test,
					header->strings_offset + entry.data_offset + 2 + 2 + 7,
					&duplicate,
					1);
			break;
		}
		case 13:
			header->entries_offset++;
			header->field_stats_offset++;
			header->data_size++;
			break;
		case 14:
			header->entries_offset = header->strings_offset +
									 TP_MAX_DICT_DATA_BYTES + 1;
			header->field_stats_offset = header->data_size =
					header->entries_offset;
			break;
		case 15:
			header->dictionary_offset += sizeof(TpSkipEntry);
			header->strings_offset			   = header->entries_offset =
					header->field_stats_offset = header->data_size =
							header->dictionary_offset;
			break;
		}
		if (bad >= 8 && bad <= 11)
			tp_test_dict_patch(
					&test,
					header->dictionary_offset + sizeof(entry),
					&entry,
					sizeof(entry));
		result = tp_test_expect_sqlstate(
				tp_test_dict_codec_walk, &test, ERRCODE_INDEX_CORRUPTED);
		tp_test_dict_codec_close(&test);
		if (strcmp(result, "OK") != 0)
			return psprintf(
					"FAIL: codec block corruption %d: %s", bad, result);
		pfree(result);
	}
	return pstrdup("OK");
}

static char *
tp_test_dict_shapes(Relation index)
{
	static const uint32 shapes[] = {0, 1, 63, 64, 65, 129, 2050, 70000, 2};
	MemoryContext		owner	 = CurrentMemoryContext;

	for (Size shape = 0; shape < lengthof(shapes); shape++)
	{
		MemoryContext context = AllocSetContextCreate(
				owner, "Dictionary writer shape", ALLOCSET_DEFAULT_SIZES);
		uint32			 count	   = shapes[shape];
		bool			 long_keys = shape + 1 == lengthof(shapes);
		uint32			 docs	   = 16385;
		TermInfo		*terms;
		ItemPointerData *ctids;
		int32			*freqs;
		uint32			*lengths;
		TpDocMapBuilder *docmap;
		TpSegmentReader *reader;
		TpDictCursor	*cursor;
		TpDictSize		 measured;
		TpTermKey		 key;
		uint64			 skips = 0;
		BlockNumber		 root;

		MemoryContextSwitchTo(context);
		terms	= palloc0_array(TermInfo, count);
		ctids	= palloc_array(ItemPointerData, docs);
		freqs	= palloc_array(int32, docs);
		lengths = palloc0_array(uint32, 2 * docs);
		for (uint32 d = 0; d < docs; d++)
		{
			ItemPointerSet(&ctids[d], 100 + d / 128, 1 + d % 128);
			freqs[d] = 1;
		}
		for (uint32 i = 0; i < count; i++)
		{
			uint32 df = count == 70000 ? 0 : i < 129 ? tp_test_dict_df(i) : 1;

			if (count == 70000 && i == 0)
				df = 1;
			if (long_keys && i == 0)
				df = 128;
			terms[i].key   = tp_test_dict_key(i, count, long_keys);
			terms[i].ctids = ctids;
			terms[i].freqs = freqs;
			terms[i].count = terms[i].doc_freq = df;
			for (uint32 d = 0; d < df; d++)
				lengths[terms[i].key.field_id * docs + d]++;
		}
		docmap = tp_docmap_create(2);
		for (uint32 d = 0; d < docs; d++)
		{
			uint32 id = tp_docmap_add(docmap, &ctids[d]);

			for (uint32 f = 0; f < 2; f++)
				tp_docmap_set_fieldnorm(docmap, id, f, lengths[f * docs + d]);
		}
		tp_docmap_finalize(docmap);
		root   = tp_write_segment(index, terms, count, docmap);
		reader = tp_segment_open(index, root);
		if (long_keys)
		{
			uint64 df_position = tp_dict_data_offset(reader->header) + 1 +
								 tp_varint_size(TP_MAX_TERM_LENGTH + 2) + 2 +
								 TP_MAX_TERM_LENGTH;
			uint32 shorten = (df_position - (SEGMENT_DATA_PER_PAGE - 1)) %
							 SEGMENT_DATA_PER_PAGE;

			tp_segment_close(reader);
			terms[0].key.lexeme_len -= shorten;
			((char *)terms[0].key.lexeme)[terms[0].key.lexeme_len] = '\0';
			root		= tp_write_segment(index, terms, count, docmap);
			reader		= tp_segment_open(index, root);
			df_position = tp_dict_data_offset(reader->header) + 1 +
						  tp_varint_size(terms[0].key.lexeme_len + 2) + 2 +
						  terms[0].key.lexeme_len;
			if (df_position % SEGMENT_DATA_PER_PAGE !=
				SEGMENT_DATA_PER_PAGE - 1)
				return pstrdup("FAIL: writer df varint did not cross a page");
		}
		tp_docmap_destroy(docmap);
		if (reader->header->num_terms != count ||
			reader->header->num_docs != docs ||
			tp_segment_get_fieldnorm(reader, 0, docs - 1) != 0 ||
			tp_segment_get_fieldnorm(reader, 1, docs - 1) != 0)
			return psprintf(
					"FAIL: writer shape %u lost terms or empty docs", count);
		tp_dict_measure(reader, &measured);
		if (measured.index_bytes + measured.text_bytes +
					measured.field_prefix_bytes + measured.metadata_bytes !=
			tp_dict_data_end(reader->header) -
					tp_dict_index_offset(reader->header))
			return psprintf("FAIL: writer shape %u byte accounting", count);
		if (count == 70000 && (measured.index_bytes <= SEGMENT_DATA_PER_PAGE ||
							   tp_dict_index_offset(reader->header) %
											   sizeof(TpDictBlockIndexEntry) ==
									   0))
			return pstrdup("FAIL: large writer index did not cross a page");
		cursor = tp_dict_cursor_open(reader, 0);
		for (uint32 i = 0; i < count; i++)
		{
			TpDictEntry entry;
			uint32		df = terms[i].doc_freq;

			if (!tp_dict_cursor_next(cursor, &key, &entry) ||
				tp_dict_cursor_ordinal(cursor) != i ||
				tp_term_key_compare(&key, &terms[i].key) != 0 ||
				entry.doc_freq != df ||
				entry.block_count != tp_posting_block_count(df) ||
				entry.skip_index_offset != reader->header->skip_index_offset +
												   skips * sizeof(TpSkipEntry))
				return psprintf("FAIL: writer cursor at %u/%u", i, count);
			skips += entry.block_count;
			if (count < 2050 || i % 64 == 0 || i % 64 == 32 || i % 64 == 63 ||
				i + 1 == count)
			{
				TpTermKey	at;
				TpDictEntry found;
				TpDictEntry at_entry;
				uint32		ordinal;

				tp_dict_key_at(reader, i, &at);
				tp_dict_entry_at(reader, i, &at_entry);
				if (tp_term_key_compare(&at, &key) != 0 ||
					!tp_dict_lookup(
							reader,
							key.field_id,
							key.lexeme,
							key.lexeme_len,
							&ordinal,
							&found) ||
					ordinal != i || found.doc_freq != df ||
					at_entry.doc_freq != df ||
					found.skip_index_offset != entry.skip_index_offset ||
					at_entry.skip_index_offset != entry.skip_index_offset ||
					tp_dict_lower_bound(
							reader,
							key.field_id,
							key.lexeme,
							key.lexeme_len) != i)
					return psprintf("FAIL: writer API at %u/%u", i, count);
				pfree((char *)at.lexeme);
				if (!long_keys)
				{
					char *missing = psprintf(
							"key%05u", (i % ((count + 1) / 2)) * 2 + 1);

					if (tp_dict_lookup(
								reader,
								key.field_id,
								missing,
								strlen(missing),
								NULL,
								NULL) ||
						tp_dict_lower_bound(
								reader,
								key.field_id,
								missing,
								strlen(missing)) != i + 1)
						return psprintf(
								"FAIL: writer miss at %u/%u", i, count);
					pfree(missing);
				}
				if (df > 0)
				{
					TpSkipEntry last;

					tp_segment_read_skip_entry(
							reader,
							entry.skip_index_offset,
							entry.block_count - 1,
							&last);
					if (last.last_doc_id != df - 1 ||
						last.doc_count != 1 + (df - 1) % TP_BLOCK_SIZE)
						return psprintf(
								"FAIL: writer skip at %u/%u", i, count);
				}
			}
			pfree((char *)key.lexeme);
		}
		if (tp_dict_cursor_next(cursor, &key, NULL) ||
			tp_dict_lower_bound(reader, 0, "", 0) != 0 ||
			tp_dict_lower_bound(reader, 1, "z", 1) != count ||
			tp_dict_lookup(reader, 0, "", 0, NULL, NULL) ||
			tp_dict_lookup(reader, 1, "z", 1, NULL, NULL))
			return psprintf("FAIL: writer end/absence for %u terms", count);
		tp_dict_cursor_close(cursor);
		if (!long_keys)
		{
			for (int length = 0; length <= 8; length++)
			{
				TpSegmentPrefixCandidates candidates;
				uint32					  expected = 0;
				uint32					  matching = 0;

				for (uint32 i = 0; length > 0 && i < count; i++)
					if (terms[i].key.field_id == 0 &&
						memcmp(terms[i].key.lexeme, "key00000", length) == 0)
					{
						expected = Max(expected, terms[i].doc_freq);
						matching++;
					}
				tp_segment_prefix_candidates_init(
						reader, 0, "key00000", length, 1, &candidates);
				if (candidates.estimate != expected ||
					(matching > 1 && candidates.doc_bitmap == NULL))
					return psprintf(
							"FAIL: writer prefix %d/%u", length, count);
				tp_test_free_prefix_candidates(&candidates);
			}
		}
		tp_segment_close(reader);
		MemoryContextSwitchTo(owner);
		MemoryContextDelete(context);
	}
	return pstrdup("OK");
}

static const struct
{
	const char *name;
	char *(*fn)(Relation index);
} tp_test_index_cases[] = {
		{"v6_publish_sample_l0", tp_test_publish_sample_l0},
		{"v6_publish_two_field_pair_l0", tp_test_publish_two_field_pair_l0},
		{"v6_merge_field_mismatch", tp_test_v6_merge_field_mismatch},
		{"v6_unknown_version", tp_test_v6_unknown_version},
		{"v6_serial_fieldnorms", tp_test_verify_serial_fieldnorms},
		{"dict_api", tp_test_dict_api},
		{"dict_codec", tp_test_dict_codec},
		{"v6_dict_shapes", tp_test_dict_shapes},
		{"v6_dictionary_merge_bound", tp_test_dictionary_merge_bound},
};

Datum
bm25_test_segment_format(PG_FUNCTION_ARGS)
{
	char	*index_name = text_to_cstring(PG_GETARG_TEXT_PP(0));
	char	*case_name	= text_to_cstring(PG_GETARG_TEXT_PP(1));
	char	*result;
	Relation index;
	size_t	 i;

	if (strcmp(case_name, "legacy_v3_v5_normalization") == 0)
		PG_RETURN_TEXT_P(
				cstring_to_text(tp_test_legacy_v3_v5_normalization()));

	index = tp_test_open_index(index_name);
	if (strcmp(case_name, "v6_roundtrip") == 0 ||
		strcmp(case_name, "v6_prefix_lookup") == 0 ||
		strcmp(case_name, "v6_compressed_roundtrip") == 0)
		result = tp_test_verify_sample_segment(
				index,
				tp_test_write_sample_segment(index),
				strcmp(case_name, "v6_roundtrip") != 0,
				strcmp(case_name, "v6_compressed_roundtrip") == 0);
	else
	{
		for (i = 0; i < lengthof(tp_test_index_cases); i++)
			if (strcmp(case_name, tp_test_index_cases[i].name) == 0)
				break;
		result = i < lengthof(tp_test_index_cases)
					   ? tp_test_index_cases[i].fn(index)
					   : tp_test_v6_expect_index_corrupted(index, case_name);
	}

	index_close(index, RowExclusiveLock);
	PG_RETURN_TEXT_P(cstring_to_text(result));
}

void
tp_segment_enable_ctid_lookup_cache(TpSegmentReader *reader)
{
	uint32 capacity;

	Assert(reader != NULL);

	if (reader->cached_ctid_pages != NULL ||
		reader->lookup_ctid_pages != NULL || reader->header->num_docs == 0)
		return;

	/* Keep both arrays within roughly one PostgreSQL block. */
	capacity =
			Min(reader->header->num_docs,
				(uint32)(BLCKSZ /
						 (sizeof(BlockNumber) + sizeof(OffsetNumber))));
	reader->lookup_ctid_pages	 = palloc(capacity * sizeof(BlockNumber));
	reader->lookup_ctid_offsets	 = palloc(capacity * sizeof(OffsetNumber));
	reader->lookup_ctid_capacity = capacity;
}

static void
tp_segment_read_cached_page(
		TpSegmentReader *reader,
		uint64			 logical_offset,
		void			*dest,
		uint32			 len,
		Buffer			*cached_buffer,
		uint32			*cached_logical_page)
{
	uint32 logical_page = (uint32)(logical_offset / SEGMENT_DATA_PER_PAGE);
	uint32 page_offset	= (uint32)(logical_offset % SEGMENT_DATA_PER_PAGE);
	Page   page;

	if (reader->buffile != NULL || page_offset + len > SEGMENT_DATA_PER_PAGE)
	{
		tp_segment_read(reader, logical_offset, dest, len);
		return;
	}

	if (*cached_logical_page != logical_page)
	{
		BlockNumber physical;

		if (BufferIsValid(*cached_buffer))
		{
			ReleaseBuffer(*cached_buffer);
			*cached_buffer = InvalidBuffer;
		}

		if (logical_page >= reader->num_pages)
			elog(ERROR,
				 "Invalid logical page %u (max %u), logical_offset=%" PRIu64,
				 logical_page,
				 reader->num_pages > 0 ? reader->num_pages - 1 : 0,
				 logical_offset);

		physical = reader->page_map[logical_page];
		if (physical >= reader->nblocks)
			elog(ERROR,
				 "Invalid physical block %u for logical page %u (nblocks=%u)",
				 physical,
				 logical_page,
				 reader->nblocks);

		*cached_buffer		 = ReadBuffer(reader->index, physical);
		*cached_logical_page = logical_page;
	}

	LockBuffer(*cached_buffer, BUFFER_LOCK_SHARE);
	page = BufferGetPage(*cached_buffer);
	memcpy(dest, (char *)page + SizeOfPageHeaderData + page_offset, len);
	LockBuffer(*cached_buffer, BUFFER_LOCK_UNLOCK);
}

/*
 * Look up a single CTID by doc_id.
 * Used for deferred CTID resolution when CTIDs weren't preloaded.
 */
void
tp_segment_lookup_ctid(
		TpSegmentReader *reader, uint32 doc_id, ItemPointerData *ctid_out)
{
	BlockNumber	 page;
	OffsetNumber offset;

	Assert(reader != NULL);
	Assert(ctid_out != NULL);

	if (doc_id >= reader->header->num_docs)
	{
		ItemPointerSetInvalid(ctid_out);
		return;
	}

	/* If CTIDs were preloaded, use the cache */
	if (reader->cached_ctid_pages != NULL)
	{
		ItemPointerSet(
				ctid_out,
				reader->cached_ctid_pages[doc_id],
				reader->cached_ctid_offsets[doc_id]);
		return;
	}

	if (reader->lookup_ctid_pages != NULL)
	{
		if (reader->lookup_ctid_count == 0 ||
			doc_id < reader->lookup_ctid_start ||
			doc_id >= reader->lookup_ctid_start + reader->lookup_ctid_count)
		{
			reader->lookup_ctid_start = doc_id;
			reader->lookup_ctid_count =
					Min(reader->lookup_ctid_capacity,
						reader->header->num_docs - doc_id);

			tp_segment_read(
					reader,
					reader->header->ctid_pages_offset +
							(uint64)doc_id * sizeof(BlockNumber),
					reader->lookup_ctid_pages,
					reader->lookup_ctid_count * sizeof(BlockNumber));
			tp_segment_read(
					reader,
					reader->header->ctid_offsets_offset +
							(uint64)doc_id * sizeof(OffsetNumber),
					reader->lookup_ctid_offsets,
					reader->lookup_ctid_count * sizeof(OffsetNumber));
		}

		doc_id -= reader->lookup_ctid_start;
		ItemPointerSet(
				ctid_out,
				reader->lookup_ctid_pages[doc_id],
				reader->lookup_ctid_offsets[doc_id]);
		return;
	}

	/* Read page number (4 bytes) from ctid_pages array */
	tp_segment_read_cached_page(
			reader,
			reader->header->ctid_pages_offset + doc_id * sizeof(BlockNumber),
			&page,
			sizeof(BlockNumber),
			&reader->ctid_pages_buffer,
			&reader->ctid_pages_logical_page);

	/* Read offset (2 bytes) from ctid_offsets array */
	tp_segment_read_cached_page(
			reader,
			reader->header->ctid_offsets_offset +
					doc_id * sizeof(OffsetNumber),
			&offset,
			sizeof(OffsetNumber),
			&reader->ctid_offsets_buffer,
			&reader->ctid_offsets_logical_page);

	ItemPointerSet(ctid_out, page, offset);
}

void
tp_segment_close(TpSegmentReader *reader)
{
	if (!reader)
		return;

	/*
	 * BufFile-backed readers don't use buffer manager.
	 * Do NOT close the BufFile — caller manages its lifecycle.
	 */
	if (reader->buffile == NULL)
	{
		if (BufferIsValid(reader->current_buffer))
			ReleaseBuffer(reader->current_buffer);

		if (BufferIsValid(reader->ctid_pages_buffer))
			ReleaseBuffer(reader->ctid_pages_buffer);

		if (BufferIsValid(reader->ctid_offsets_buffer))
			ReleaseBuffer(reader->ctid_offsets_buffer);

		if (BufferIsValid(reader->header_buffer))
			ReleaseBuffer(reader->header_buffer);

		if (reader->page_map)
			pfree(reader->page_map);
	}

	if (reader->header)
		pfree(reader->header);

	/* Free CTID caches (fieldnorm is inline in postings, no cache needed) */
	if (reader->cached_ctid_pages)
		pfree(reader->cached_ctid_pages);
	if (reader->cached_ctid_offsets)
		pfree(reader->cached_ctid_offsets);
	if (reader->lookup_ctid_pages)
		pfree(reader->lookup_ctid_pages);
	if (reader->lookup_ctid_offsets)
		pfree(reader->lookup_ctid_offsets);

	pfree(reader);
}

void
tp_segment_read(
		TpSegmentReader *reader, uint64 logical_offset, void *dest, uint64 len)
{
	char  *dest_ptr	  = (char *)dest;
	uint64 bytes_read = 0;

	/*
	 * BufFile fast path: flat byte stream, no page boundaries.
	 * logical_offset maps directly to file position.
	 */
	if (reader->buffile != NULL)
	{
		int				fileno;
		TpBufFileOffset offset;

		tp_buffile_decompose_offset(
				reader->buffile_base + logical_offset, &fileno, &offset);
		BufFileSeek(reader->buffile, fileno, offset, SEEK_SET);
		BufFileReadExact(reader->buffile, dest, len);
		return;
	}

	while (bytes_read < len)
	{
		uint32 logical_page = (uint32)(logical_offset / SEGMENT_DATA_PER_PAGE);
		uint32 page_offset	= (uint32)(logical_offset % SEGMENT_DATA_PER_PAGE);
		uint32 to_read;
		Buffer buf;
		Page   page;
		char  *src;

		/* Calculate how much to read from this page */
		to_read = (uint32)
				Min(len - bytes_read,
					(uint64)(SEGMENT_DATA_PER_PAGE - page_offset));

		/* Check if we have the page in cache */
		if (reader->current_logical_page != logical_page)
		{
			/* Release old buffer if any */
			if (BufferIsValid(reader->current_buffer))
			{
				ReleaseBuffer(reader->current_buffer);
				reader->current_buffer = InvalidBuffer;
			}

			/* Validate page number */
			if (logical_page >= reader->num_pages)
			{
				elog(ERROR,
					 "Invalid logical page %u (max %u), "
					 "logical_offset=%" PRIu64 ", "
					 "BLCKSZ=%d, reader->num_pages=%u",
					 logical_page,
					 reader->num_pages > 0 ? reader->num_pages - 1 : 0,
					 logical_offset,
					 BLCKSZ,
					 reader->num_pages);
			}

			/* Validate physical block number */
			{
				BlockNumber physical = reader->page_map[logical_page];
				if (physical >= reader->nblocks)
				{
					elog(ERROR,
						 "Invalid physical block %u for logical page %u "
						 "(nblocks=%u)",
						 physical,
						 logical_page,
						 reader->nblocks);
				}
			}

			/* Read the physical page */
			buf = ReadBuffer(reader->index, reader->page_map[logical_page]);

			reader->current_buffer		 = buf;
			reader->current_logical_page = logical_page;
		}
		else
		{
			buf = reader->current_buffer;
		}

		/* Lock buffer for reading */
		LockBuffer(buf, BUFFER_LOCK_SHARE);

		/* Segment payload starts after the page header. */
		page = BufferGetPage(buf);
		src	 = (char *)page + SizeOfPageHeaderData + page_offset;
		memcpy(dest_ptr + bytes_read, src, to_read);

		/* Unlock but keep buffer pinned for potential reuse */
		LockBuffer(buf, BUFFER_LOCK_UNLOCK);

		/* Advance pointers */
		bytes_read += to_read;
		logical_offset += to_read;
	}
}

/*
 * Read the encoded block, not the maximum-size decoder buffer: small blocks
 * near the segment end need not have that many bytes remaining on disk.
 * The zero-filled tail permits the decoder's wider unaligned loads.
 */
void
tp_segment_read_compressed_block(
		TpSegmentReader *reader,
		uint64			 logical_offset,
		uint32			 count,
		uint8			*dest)
{
	const TpCompressedBlockHeader *header;
	uint32						   encoded_size;
	uint64						   data_size = reader->header->data_size;

	if (count == 0 || count > TP_BLOCK_SIZE || logical_offset > data_size ||
		data_size - logical_offset < sizeof(TpCompressedBlockHeader))
		ereport(ERROR,
				(errcode(ERRCODE_INDEX_CORRUPTED),
				 errmsg("invalid compressed posting block bounds")));

	tp_segment_read(
			reader, logical_offset, dest, sizeof(TpCompressedBlockHeader));
	header = (const TpCompressedBlockHeader *)dest;
	if (header->doc_id_bits < 1 || header->doc_id_bits > 32 ||
		header->freq_bits < 1 || header->freq_bits > 16)
		ereport(ERROR,
				(errcode(ERRCODE_INDEX_CORRUPTED),
				 errmsg("invalid compressed posting block bit widths")));

	encoded_size = tp_compressed_block_size(dest, count);
	if (encoded_size > data_size - logical_offset)
		ereport(ERROR,
				(errcode(ERRCODE_INDEX_CORRUPTED),
				 errmsg("compressed posting block extends beyond segment "
						"data")));

	tp_segment_read(
			reader,
			logical_offset + sizeof(TpCompressedBlockHeader),
			dest + sizeof(TpCompressedBlockHeader),
			encoded_size - sizeof(TpCompressedBlockHeader));
	memset(dest + encoded_size,
		   0,
		   TP_MAX_COMPRESSED_BLOCK_SIZE - encoded_size);
}

/*
 * Get direct access to data in a segment page (zero-copy)
 * Returns true if successful, false if data spans multiple pages
 *
 * This function creates its OWN buffer pin, independent of
 * reader->current_buffer. This is necessary because multiple iterators may
 * have active direct accesses while other code calls tp_segment_read() which
 * modifies reader->current_buffer.
 *
 * The buffer is locked with BUFFER_LOCK_SHARE and must be released by calling
 * tp_segment_release_direct(), which will both unlock AND release the pin.
 */
bool
tp_segment_get_direct(
		TpSegmentReader		  *reader,
		uint64				   logical_offset,
		uint32				   len,
		TpSegmentDirectAccess *access)
{
	uint32 logical_page = (uint32)(logical_offset / SEGMENT_DATA_PER_PAGE);
	uint32 page_offset	= (uint32)(logical_offset % SEGMENT_DATA_PER_PAGE);
	Buffer buf;
	Page   page;
	BlockNumber physical_block;

	/* Initialize access structure to invalid state */
	access->buffer	  = InvalidBuffer;
	access->page	  = NULL;
	access->data	  = NULL;
	access->available = 0;

	/* Check if data spans pages - if so, can't do zero-copy */
	if (page_offset + len > SEGMENT_DATA_PER_PAGE)
		return false;

	/* Validate logical page */
	if (logical_page >= reader->num_pages)
	{
		elog(ERROR,
			 "Invalid logical page %u (segment has %u pages)",
			 logical_page,
			 reader->num_pages);
	}

	/* Get physical block from page map */
	physical_block = reader->page_map[logical_page];

	/*
	 * Always create a fresh buffer pin for direct access.
	 * This ensures the buffer remains valid even if tp_segment_read()
	 * is called and releases reader->current_buffer.
	 */
	buf = ReadBuffer(reader->index, physical_block);

	/* Lock buffer for reading */
	LockBuffer(buf, BUFFER_LOCK_SHARE);

	/* Get page and data pointer */
	page = BufferGetPage(buf);

	/*
	 * Fill in access structure with our own buffer pin.
	 * The caller MUST call tp_segment_release_direct() to release this pin.
	 */
	access->buffer	  = buf;
	access->page	  = page;
	access->data	  = (char *)page + SizeOfPageHeaderData + page_offset;
	access->available = SEGMENT_DATA_PER_PAGE - page_offset;

	return true;
}

/*
 * Release direct access to segment page
 *
 * Since tp_segment_get_direct() creates its own buffer pin, we must
 * both unlock AND release the buffer here.
 */
void
tp_segment_release_direct(TpSegmentDirectAccess *access)
{
	if (BufferIsValid(access->buffer))
	{
		LockBuffer(access->buffer, BUFFER_LOCK_UNLOCK);
		ReleaseBuffer(access->buffer);
		access->buffer = InvalidBuffer;
		access->page   = NULL;
		access->data   = NULL;
	}
}

/*
 * Allocate a single page for segment.
 * Checks FSM for recycled pages first, then extends the relation if needed.
 *
 * The returned page is intentionally left uninitialized and unlogged.  The
 * first writer to populate the page (tp_segment_writer_flush or
 * write_page_index_internal) is responsible for PageInit, laying out the
 * segment-specific header fields (e.g. pd_lower = BLCKSZ for content pages),
 * marking the buffer dirty, and emitting a WAL record for the new contents.
 *
 * Doing the page setup at content-write time — rather than here — avoids a
 * redundant alloc-time WAL image for every newly extended or recycled page.
 * Pages that are reached only by code that never writes them (e.g. an error
 * path that bails out before flushing) remain unmodified on disk; that is
 * safe because we never reference such pages from any persisted segment
 * structure.
 */
static BlockNumber
allocate_segment_page(Relation index)
{
	/*
	 * Reuse a recyclable free page from the FSM (recycled from a
	 * compaction/vacuum drain), extending the relation only when the
	 * FSM offers none.  tp_fsm_claim_or_extend_block skips any block
	 * the non-crash-safe FSM offers that is still a live structure
	 * page, so we never reinitialize a page another structure still
	 * owns (issues #426, #427).
	 */
	return tp_fsm_claim_or_extend_block(index);
}

/*
 * Grow writer's page array if needed
 */
static void
tp_segment_writer_grow_pages(TpSegmentWriter *writer)
{
	if (writer->pages_allocated >= writer->pages_capacity)
	{
		uint32 new_capacity = writer->pages_capacity == 0
									? 8
									: writer->pages_capacity * 2;

		if (writer->pages)
		{
			writer->pages = repalloc(
					writer->pages, new_capacity * sizeof(BlockNumber));
		}
		else
		{
			writer->pages = palloc(new_capacity * sizeof(BlockNumber));
		}

		writer->pages_capacity = new_capacity;
	}
}

/*
 * Allocate a new page for the writer via FSM/extend.
 */
static BlockNumber
tp_segment_writer_allocate_page(TpSegmentWriter *writer)
{
	BlockNumber new_page;

	tp_segment_writer_grow_pages(writer);
	new_page = allocate_segment_page(writer->index);
	writer->pages[writer->pages_allocated++] = new_page;
	tp_compaction_allocation_injection_point(
			TP_COMPACTION_ALLOCATION_OUTPUT_DATA);
	return new_page;
}

/*
 * Write page index (chain of BlockNumbers).
 * This function is also used by segment_merge.c for merged segments.
 */
static BlockNumber
write_page_index_internal(
		Relation	  index,
		BlockNumber	 *pages,
		uint32		  num_pages,
		BlockNumber **owned_pages,
		uint32		 *owned_count)
{
	BlockNumber index_root = InvalidBlockNumber;
	BlockNumber prev_block = InvalidBlockNumber;

	/*
	 * Calculate how many index pages we need.
	 * IMPORTANT: PageInit() aligns the special area to MAXALIGN, so we must
	 * account for that when calculating available space. Using raw sizeof()
	 * would give us 1 extra entry that overlaps the special area!
	 */
	uint32 entries_per_page = (BLCKSZ - SizeOfPageHeaderData -
							   MAXALIGN(sizeof(TpPageIndexSpecial))) /
							  sizeof(BlockNumber);
	uint32 num_index_pages = (num_pages + entries_per_page - 1) /
							 entries_per_page;

	/* Allocate index pages incrementally */
	BlockNumber *index_pages;
	uint32		 i;

	Assert(owned_pages != NULL);
	Assert(owned_count != NULL);
	*owned_pages = NULL;
	*owned_count = 0;

	index_pages	 = palloc(num_index_pages * sizeof(BlockNumber));
	*owned_pages = index_pages;
	for (i = 0; i < num_index_pages; i++)
	{
		index_pages[i] = allocate_segment_page(index);
		(*owned_count)++;
		tp_compaction_allocation_injection_point(
				TP_COMPACTION_ALLOCATION_PAGE_INDEX);
	}

	/*
	 * Write index pages in reverse order (so we can chain them).
	 * Each page i stores entries [i*entries_per_page, (i+1)*entries_per_page).
	 * We iterate in reverse so we can set next_page pointers correctly.
	 */
	for (int i = num_index_pages - 1; i >= 0; i--)
	{
		Buffer				buffer;
		Page				page;
		BlockNumber		   *page_data;
		TpPageIndexSpecial *special;
		uint32				start_idx;
		uint32				entries_to_write;
		uint32				j;

		/* Calculate which entries this page should contain */
		start_idx		 = i * entries_per_page;
		entries_to_write = Min(entries_per_page, num_pages - start_idx);

		buffer = ReadBuffer(index, index_pages[i]);
		LockBuffer(buffer, BUFFER_LOCK_EXCLUSIVE);
		page = BufferGetPage(buffer);

		/* Initialize page with special area */
		PageInit(page, BLCKSZ, sizeof(TpPageIndexSpecial));

		/* Set up special area */
		special			   = (TpPageIndexSpecial *)PageGetSpecialPointer(page);
		special->magic	   = TP_PAGE_INDEX_MAGIC;
		special->version   = TP_PAGE_INDEX_VERSION;
		special->page_type = TP_PAGE_FILE_INDEX;
		special->next_page = prev_block;
		special->num_entries = entries_to_write;
		special->flags		 = 0;

		/* Use the data area after the page header */
		page_data = (BlockNumber *)((char *)page + SizeOfPageHeaderData);

		/* Fill with page numbers from pages[start_idx..start_idx+entries-1] */
		for (j = 0; j < entries_to_write; j++)
			page_data[j] = pages[start_idx + j];

		tp_segment_log_dirty_buffer(index, buffer);
		UnlockReleaseBuffer(buffer);

		prev_block = index_pages[i];
		if (i == 0)
			index_root = index_pages[i];
	}

	return index_root;
}

BlockNumber
write_page_index(Relation index, BlockNumber *pages, uint32 num_pages)
{
	volatile BlockNumber root		  = InvalidBlockNumber;
	BlockNumber *volatile owned_pages = NULL;
	volatile uint32 owned_count		  = 0;

	PG_TRY();
	{
		root = write_page_index_internal(
				index,
				pages,
				num_pages,
				(BlockNumber **)&owned_pages,
				(uint32 *)&owned_count);
	}
	PG_CATCH();
	{
		if (owned_count > 0)
		{
			tp_segment_free_pages(index, owned_pages, owned_count);
			IndexFreeSpaceMapVacuum(index);
		}
		if (owned_pages != NULL)
			pfree(owned_pages);
		PG_RE_THROW();
	}
	PG_END_TRY();

	if (owned_pages != NULL)
		pfree(owned_pages);
	return (BlockNumber)root;
}

BlockNumber
write_page_index_tracked(
		Relation	  index,
		BlockNumber	 *pages,
		uint32		  num_pages,
		BlockNumber **owned_pages,
		uint32		 *owned_count)
{
	return write_page_index_internal(
			index, pages, num_pages, owned_pages, owned_count);
}

/*
 * Segment Writer - Block-based storage with skip index
 *
 * Posting lists are organized into fixed-size blocks of 128 docs,
 * with a skip index that enables efficient skipping during query execution.
 *
 * Layout:
 *   Header -> Dictionary -> Strings -> DictEntries ->
 *   SkipIndex -> PostingBlocks -> Fieldnorms -> CTIDMap
 */

/*
 * Comparison function for sorting TpBlockPosting by doc_id ascending.
 * Used by tp_write_segment to sort the per-term posting array before
 * splitting into TP_BLOCK_SIZE blocks -- the memtable doesn't maintain
 * sort order under concurrent inserts (see comment at the qsort call).
 */
static int
block_posting_cmp_by_doc_id(const void *a, const void *b)
{
	uint32 da = ((const TpBlockPosting *)a)->doc_id;
	uint32 db = ((const TpBlockPosting *)b)->doc_id;

	if (da < db)
		return -1;
	if (da > db)
		return 1;
	return 0;
}

/*
 * Per-term block information for streaming format.
 * Updated for streaming layout: postings written before skip index.
 */
typedef struct TermBlockInfo
{
	uint64 posting_offset;	 /* Absolute offset where postings were written */
	uint32 block_count;		 /* Number of blocks for this term */
	uint32 doc_freq;		 /* Document frequency */
	uint32 skip_entry_start; /* Index into accumulated skip entries array */
} TermBlockInfo;

static void
validate_terms(TermInfo *terms, uint32 num_terms)
{
	uint64 skip_entries = 0;
	uint32 i;

	for (i = 0; i < num_terms; i++)
	{
		uint64 blocks = tp_posting_block_count(terms[i].count);

		if (terms[i].key.field_id == TP_FIELD_ID_INVALID)
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 errmsg("invalid bm25 field identifier in segment term")));
		if (i > 0 &&
			tp_term_key_compare(&terms[i - 1].key, &terms[i].key) >= 0)
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 errmsg("segment terms are not sorted by "
							"(field_id, lexeme)")));

		/* Older writers could append uncapped counts to L0. */
		for (uint32 j = 0; j < terms[i].count; j++)
			terms[i].freqs[j] = tp_posting_frequency(terms[i].freqs[j]);

		if (blocks > TP_MAX_GROWABLE_CAPACITY - skip_entries)
			ereport(ERROR,
					(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
					 errmsg("pg_textsearch: segment exceeds %u posting blocks",
							TP_MAX_GROWABLE_CAPACITY)));
		skip_entries += blocks;
	}
}

/*
 * Write segment from a pre-built dictionary + docmap, e.g. produced
 * by walking the on-disk memtable chain via the chain source.
 *
 * Phase 4: this function no longer reads DSA memtable structures.
 * The caller is responsible for:
 *   - Building `terms[]` (sorted lexicographically; each entry owns
 *     its `term` plus parallel `ctids[]` / `freqs[]` arrays whose
 *     length is `count`, and a `doc_freq` count of distinct docs).
 *   - Building `docmap` and calling `tp_docmap_finalize` on it.
 *   - Freeing both after the call (via `tp_free_dictionary` and
 *     `tp_docmap_destroy`).  The arrays inside TermInfo are presumed
 *     to live in a memory context the caller drops as a whole.
 *
 * Layout: [header] -> [postings] -> [skip index] -> [dictionary index] ->
 *         [dictionary blocks] -> [field stats] -> [fieldnorm] -> [ctid map]
 *
 * This matches the merge format: postings written before skip index.
 */
static void
segment_dict_write(void *arg, const void *bytes, Size length)
{
	tp_segment_writer_write(arg, bytes, length);
}

BlockNumber
tp_write_segment(
		Relation		 index,
		TermInfo		*terms,
		uint32			 num_terms,
		TpDocMapBuilder *docmap)
{
	BlockNumber		header_block;
	BlockNumber		page_index_root;
	TpSegmentWriter writer;
	TpSegmentHeader header;
	TpDictionary	dict;
	TpDictEncoder  *encoder = NULL;

	uint32			*string_offsets = NULL;
	uint64			 string_pos;
	uint32			 i;
	Buffer			 header_buf;
	Page			 header_page;
	TpSegmentHeader *existing_header;
	TermBlockInfo	*term_blocks = NULL;

	/* Accumulated skip entries for all terms */
	TpSkipEntry *all_skip_entries;
	uint32		 skip_entries_count;
	uint32		 skip_entries_capacity;

	/* Test injection: publish a V4 header instead of V6. */
	uint64 legacy_total_tokens = 0;
	bool   write_legacy = tp_injected_legacy_segment(&legacy_total_tokens);

	/* Initialize the writer to avoid garbage values */
	memset(&writer, 0, sizeof(TpSegmentWriter));

	validate_terms(terms, num_terms);
	if (write_legacy && docmap->field_count != 1)
		elog(ERROR, "a legacy test segment must have exactly one field");

	/* Initialize writer with incremental page allocation */
	tp_segment_writer_init(&writer, index);

	if (writer.pages_allocated > 0)
	{
		header_block = writer.pages[0];
	}
	else
	{
		elog(ERROR, "tp_write_segment: Failed to allocate first page");
	}

	/* Initialize header */
	memset(&header, 0, sizeof(TpSegmentHeader));
	header.magic			  = TP_SEGMENT_MAGIC;
	header.version			  = TP_SEGMENT_FORMAT_VERSION;
	header.created_at		  = GetCurrentTimestamp();
	header.num_pages		  = 0;
	header.num_terms		  = num_terms;
	header.level			  = 0;
	header.next_segment		  = InvalidBlockNumber;
	header.field_count		  = docmap->field_count;
	header._field_padding	  = 0;
	header.field_stats_offset = 0;

	/* Dictionary immediately follows header */
	if (write_legacy)
		header.dictionary_offset = sizeof(TpSegmentHeader);

	/*
	 * Placeholder per-segment counts; header.num_docs and
	 * header.total_tokens are overwritten below with the docmap's
	 * per-segment values (Σ raw doc_length) before the final on-disk
	 * patch.  Build-context writes use the same raw sum; merge uses
	 * source headers plus a dead-only fieldnorm correction so all
	 * three paths produce raw-equivalent totals for the common case
	 * of all-live sources.
	 */
	header.num_docs		= 0;
	header.total_tokens = 0;

	/* Write placeholder header */
	tp_segment_writer_write(&writer, &header, sizeof(TpSegmentHeader));

	/* Only the injected V4 compatibility writer retains this layout. */
	if (write_legacy)
	{
		if ((uint64)num_terms * sizeof(TpDictEntry) > TP_MAX_DICT_DATA_BYTES)
			ereport(ERROR,
					(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
					 errmsg("pg_textsearch: legacy dictionary exceeds 4 "
							"GiB")));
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
			uint64 entry_size = sizeof(TpStringEntry) +
								(uint64)terms[i].key.lexeme_len +
								sizeof(uint32);
			if (tp_dictionary_data_overflows(string_pos, entry_size))
				ereport(ERROR,
						(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
						 errmsg("pg_textsearch: segment string pool exceeds "
								"the "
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

			tp_segment_writer_write(&writer, &length, sizeof(uint32));
			tp_segment_writer_write(&writer, terms[i].key.lexeme, length);
			tp_segment_writer_write(&writer, &dict_offset, sizeof(uint32));
		}

		/* Record entries offset - dict entries written after postings loop */
		header.entries_offset = writer.current_offset;

		/* Write placeholder dict entries - we'll fill them in after streaming
		 */
		{
			TpDictEntry placeholder;
			memset(&placeholder, 0, sizeof(TpDictEntry));
			for (i = 0; i < num_terms; i++)
				tp_segment_writer_write(
						&writer, &placeholder, sizeof(TpDictEntry));
		}
	}
	else
		encoder = tp_dict_encoder_create_replay(num_terms);

	/* Postings start here - streaming format writes postings first */
	header.postings_offset = writer.current_offset;

	/* Initialize per-term tracking and skip entry accumulator */
	if (write_legacy)
		term_blocks = palloc_extended(
				num_terms * sizeof(TermBlockInfo),
				MCXT_ALLOC_HUGE | MCXT_ALLOC_ZERO);

	skip_entries_capacity = 1024;
	skip_entries_count	  = 0;
	all_skip_entries = palloc(skip_entries_capacity * sizeof(TpSkipEntry));

	/*
	 * Streaming pass: for each term, convert postings and write immediately.
	 */
	for (i = 0; i < num_terms; i++)
	{
		uint32			doc_count = terms[i].count;
		uint32			block_idx;
		uint32			num_blocks;
		TpBlockPosting *block_postings = NULL;
		uint32			skip_start	   = skip_entries_count;

		/* Record where this term's postings start */
		if (write_legacy)
		{
			term_blocks[i].posting_offset	= writer.current_offset;
			term_blocks[i].skip_entry_start = skip_entries_count;
			term_blocks[i].doc_freq			= terms[i].doc_freq;
		}

		if (doc_count == 0)
		{
			if (write_legacy)
				term_blocks[i].block_count = 0;
			else
				tp_dict_encoder_add(
						encoder, &terms[i].key, terms[i].doc_freq, 0);
			continue;
		}

		num_blocks = (uint32)tp_posting_block_count(doc_count);
		if (write_legacy)
			term_blocks[i].block_count = num_blocks;

		/* Convert postings to block format */
		block_postings = palloc(doc_count * sizeof(TpBlockPosting));
		{
			uint32 j;
			for (j = 0; j < doc_count; j++)
			{
				uint32 doc_id = tp_docmap_lookup(docmap, &terms[i].ctids[j]);
				uint8  norm;

				if (doc_id == UINT32_MAX)
					elog(ERROR,
						 "CTID (%u,%u) not found in docmap",
						 ItemPointerGetBlockNumber(&terms[i].ctids[j]),
						 ItemPointerGetOffsetNumber(&terms[i].ctids[j]));

				norm = tp_docmap_get_fieldnorm(
						docmap, terms[i].key.field_id, doc_id);

				block_postings[j].doc_id	= doc_id;
				block_postings[j].frequency = (uint16)terms[i].freqs[j];
				block_postings[j].fieldnorm = norm;
				block_postings[j].reserved	= 0;
			}
		}

		/*
		 * Sort block_postings by doc_id.
		 *
		 * The memtable's posting list entries are appended in
		 * insertion order. Under single-writer (CREATE INDEX) this
		 * happens to match CTID order = doc_id order. But under
		 * concurrent inserts, multiple backends interleave appends
		 * to the same posting list in arbitrary thread-scheduling
		 * order -- entries[] is NOT CTID-sorted, and so the
		 * block_postings[] we just built is NOT doc_id-sorted
		 * either. (posting.c sets posting_list->is_sorted = false
		 * on every insert, but nothing was sorting on the read
		 * side before this fix.)
		 *
		 * Writing unsorted block_postings produces segments that
		 * silently violate the sorted-block invariant the entire
		 * BMW machinery (binary search on block_last_doc_ids,
		 * seek_term_to_doc, find_wand_pivot's smallest-first walk)
		 * relies on. Symptoms: MS MARCO bucket-8 hangs in
		 * seek_to_pivot / score_segment_multi_term_bmw (PR #360),
		 * because every "advance to >= target" returns a doc whose
		 * actual position in the block may be followed by smaller
		 * doc_ids that should have been returned first.
		 *
		 * Sort here -- doc_id is monotonic with CTID after
		 * tp_docmap_finalize, so this is equivalent to sorting by
		 * CTID, which is the invariant the segment format
		 * documents and the merge / scoring code assumes.
		 */
		qsort(block_postings,
			  doc_count,
			  sizeof(TpBlockPosting),
			  block_posting_cmp_by_doc_id);

		/* Write posting blocks and build skip entries */
		for (block_idx = 0; block_idx < num_blocks; block_idx++)
		{
			TpSkipEntry skip;
			uint32		block_start = block_idx * TP_BLOCK_SIZE;
			uint32 block_end = Min(block_start + TP_BLOCK_SIZE, doc_count);
			uint32 j;
			uint16 max_tf	   = 0;
			uint8  min_norm	   = 255;
			uint32 last_doc_id = 0;

			/* Calculate block stats */
			for (j = block_start; j < block_end; j++)
			{
				if (block_postings[j].doc_id > last_doc_id)
					last_doc_id = block_postings[j].doc_id;
				if (block_postings[j].frequency > max_tf)
					max_tf = block_postings[j].frequency;
				if (block_postings[j].fieldnorm < min_norm)
					min_norm = block_postings[j].fieldnorm;
			}

			/* Build skip entry with actual posting offset */
			skip.last_doc_id	= last_doc_id;
			skip.doc_count		= (uint8)(block_end - block_start);
			skip.block_max_tf	= max_tf;
			skip.block_max_norm = min_norm;
			skip.posting_offset = writer.current_offset;
			memset(skip.reserved, 0, sizeof(skip.reserved));

			/* Write posting block data (compressed or uncompressed) */
			if (tp_compress_segments)
			{
				uint8  compressed_buf[TP_MAX_COMPRESSED_BLOCK_SIZE];
				uint32 compressed_size;

				compressed_size = tp_compress_block(
						&block_postings[block_start],
						block_end - block_start,
						compressed_buf);

				skip.flags = TP_BLOCK_FLAG_DELTA;
				tp_segment_writer_write(
						&writer, compressed_buf, compressed_size);
			}
			else
			{
				skip.flags = TP_BLOCK_FLAG_UNCOMPRESSED;
				tp_segment_writer_write(
						&writer,
						&block_postings[block_start],
						(block_end - block_start) * sizeof(TpBlockPosting));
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

		pfree(block_postings);
		if (!write_legacy)
			tp_dict_encoder_add(
					encoder,
					&terms[i].key,
					terms[i].doc_freq,
					skip_entries_count - skip_start);
	}

	/* Skip index starts here - after all postings */
	header.skip_index_offset = writer.current_offset;

	/* Write all accumulated skip entries */
	if (skip_entries_count > 0)
	{
		tp_segment_writer_write(
				&writer,
				all_skip_entries,
				skip_entries_count * sizeof(TpSkipEntry));
	}

	pfree(all_skip_entries);

	if (!write_legacy)
	{
		header.dictionary_offset = writer.current_offset;
		header.strings_offset	 = header.dictionary_offset +
								tp_dict_index_size(num_terms);
		tp_dict_encoder_replay(encoder, segment_dict_write, &writer);
		for (i = 0; i < num_terms; i++)
		{
			tp_dict_encoder_add(
					encoder,
					&terms[i].key,
					terms[i].doc_freq,
					(uint32)tp_posting_block_count(terms[i].doc_freq));
			CHECK_FOR_INTERRUPTS();
		}
		tp_dict_encoder_finish(encoder, segment_dict_write, &writer);
		header.entries_offset = writer.current_offset;
	}

	/* Write per-field statistics */
	header.field_stats_offset = writer.current_offset;
	tp_segment_writer_write(
			&writer,
			docmap->field_stats,
			docmap->field_count * sizeof(TpSegmentFieldStats));

	/* Write fieldnorm table */
	header.fieldnorm_offset = writer.current_offset;
	if (docmap->num_docs > 0)
	{
		uint64 fieldnorm_bytes;

		if (!tp_fieldnorm_matrix_bytes(
					docmap->field_count, docmap->num_docs, &fieldnorm_bytes))
			ereport(ERROR,
					(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
					 errmsg("bm25 fieldnorm matrix exceeds addressable "
							"size")));
		tp_segment_writer_write(
				&writer, docmap->fieldnorms, (Size)fieldnorm_bytes);
	}

	/* Write CTID pages array */
	header.ctid_pages_offset = writer.current_offset;
	if (docmap->num_docs > 0)
	{
		tp_segment_writer_write(
				&writer,
				docmap->ctid_pages,
				docmap->num_docs * sizeof(BlockNumber));
	}

	/* Write CTID offsets array */
	header.ctid_offsets_offset = writer.current_offset;
	if (docmap->num_docs > 0)
	{
		tp_segment_writer_write(
				&writer,
				docmap->ctid_offsets,
				docmap->num_docs * sizeof(OffsetNumber));
	}

	/* Write alive bitset (all alive) */
	header.alive_bitset_offset = writer.current_offset;
	header.alive_count		   = docmap->num_docs;
	if (docmap->num_docs > 0)
	{
		uint32 bitset_size = tp_alive_bitset_size(docmap->num_docs);
		uint8 *bitset_data = palloc(bitset_size);

		tp_alive_bitset_init_data(bitset_data, docmap->num_docs);
		tp_segment_writer_write(&writer, bitset_data, bitset_size);
		pfree(bitset_data);
	}

	/* Update num_docs and total_tokens to per-segment values */
	header.num_docs		= docmap->num_docs;
	header.total_tokens = docmap->total_tokens;

	/* Write page index */
	tp_segment_writer_flush(&writer);

	/*
	 * Mark buffer as empty to prevent tp_segment_writer_finish from flushing
	 * again and overwriting our dict entry updates.
	 */
	writer.buffer_pos = SizeOfPageHeaderData;

	page_index_root =
			write_page_index(index, writer.pages, writer.pages_allocated);
	header.page_index = page_index_root;

	/* Update header with actual values */
	header.data_size = writer.current_offset;
	header.num_pages = writer.pages_allocated;

	/*
	 * The injected V4 writer alone backpatches fixed dictionary entries.
	 * Do this BEFORE tp_segment_writer_finish so writer.pages is still valid.
	 *
	 * Each per-page batch of patches is logged as a GenericXLog delta record
	 * against the page that the writer flush already wrote, so we don't pay
	 * the cost of a full-page WAL image for what amounts to a small number
	 * of 16-byte dict-entry updates per page.
	 */
	if (write_legacy)
	{
		Buffer			  dict_buf	 = InvalidBuffer;
		Page			  dict_page	 = NULL;
		GenericXLogState *xlog_state = NULL;
		uint32			  entry_logical_page;
		uint32			  current_page = UINT32_MAX;

		for (i = 0; i < num_terms; i++)
		{
			TpDictEntry entry;
			uint64		entry_offset;
			uint32		page_offset;
			BlockNumber physical_block;

			/* Build the entry */
			entry.skip_index_offset =
					header.skip_index_offset +
					((uint64)term_blocks[i].skip_entry_start *
					 sizeof(TpSkipEntry));
			entry.block_count = term_blocks[i].block_count;
			entry.doc_freq	  = term_blocks[i].doc_freq;

			/* Calculate where this entry is in the segment */
			entry_offset = header.entries_offset +
						   ((uint64)i * sizeof(TpDictEntry));
			entry_logical_page = (uint32)(entry_offset /
										  SEGMENT_DATA_PER_PAGE);
			page_offset = (uint32)(entry_offset % SEGMENT_DATA_PER_PAGE);

			/* Bounds check */
			if (entry_logical_page >= writer.pages_allocated)
				ereport(ERROR,
						(errcode(ERRCODE_INTERNAL_ERROR),
						 errmsg("dict entry %u logical page %u >= "
								"pages_allocated %u",
								i,
								entry_logical_page,
								writer.pages_allocated)));

			/* Read page if different from current */
			if (entry_logical_page != current_page)
			{
				if (current_page != UINT32_MAX)
				{
					GenericXLogFinish(xlog_state);
					UnlockReleaseBuffer(dict_buf);
				}

				physical_block = writer.pages[entry_logical_page];
				dict_buf	   = ReadBuffer(index, physical_block);
				LockBuffer(dict_buf, BUFFER_LOCK_EXCLUSIVE);
				xlog_state = GenericXLogStart(index);
				dict_page = GenericXLogRegisterBuffer(xlog_state, dict_buf, 0);
				current_page = entry_logical_page;
			}

			/* Write entry to working copy - handle page boundary spanning */
			{
				uint32 bytes_on_this_page = SEGMENT_DATA_PER_PAGE -
											page_offset;

				if (bytes_on_this_page >= sizeof(TpDictEntry))
				{
					/* Entry fits entirely on this page */
					char *dest = (char *)dict_page + SizeOfPageHeaderData +
								 page_offset;
					memcpy(dest, &entry, sizeof(TpDictEntry));
				}
				else
				{
					/* Entry spans two pages */
					char *dest = (char *)dict_page + SizeOfPageHeaderData +
								 page_offset;
					char *src = (char *)&entry;

					/* Write first part to current working copy */
					memcpy(dest, src, bytes_on_this_page);

					/* Commit current page's delta and move to next page */
					GenericXLogFinish(xlog_state);
					UnlockReleaseBuffer(dict_buf);

					entry_logical_page++;
					if (entry_logical_page >= writer.pages_allocated)
						ereport(ERROR,
								(errcode(ERRCODE_INTERNAL_ERROR),
								 errmsg("dict entry spans beyond allocated")));

					physical_block = writer.pages[entry_logical_page];
					dict_buf	   = ReadBuffer(index, physical_block);
					LockBuffer(dict_buf, BUFFER_LOCK_EXCLUSIVE);
					xlog_state = GenericXLogStart(index);
					dict_page =
							GenericXLogRegisterBuffer(xlog_state, dict_buf, 0);
					current_page = entry_logical_page;

					/* Write remaining part to next page's working copy */
					dest = (char *)dict_page + SizeOfPageHeaderData;
					memcpy(dest,
						   src + bytes_on_this_page,
						   sizeof(TpDictEntry) - bytes_on_this_page);
				}
			}
		}

		/* Release last buffer */
		if (current_page != UINT32_MAX)
		{
			GenericXLogFinish(xlog_state);
			UnlockReleaseBuffer(dict_buf);
		}
	}

	tp_segment_writer_finish(&writer);

	/* Flush to disk */
	FlushRelationBuffers(index);

	/*
	 * Update header on disk.  The header page was already written and
	 * WAL-logged in full during the writer flush above; this final patch
	 * touches only the small TpSegmentHeader struct, so we use a
	 * GenericXLog delta to avoid emitting another full-page image.
	 */
	{
		GenericXLogState *xlog_state;

		header_buf = ReadBuffer(index, header_block);
		LockBuffer(header_buf, BUFFER_LOCK_EXCLUSIVE);

		xlog_state	= GenericXLogStart(index);
		header_page = GenericXLogRegisterBuffer(xlog_state, header_buf, 0);

		existing_header = (TpSegmentHeader *)PageGetContents(header_page);
		if (write_legacy)
		{
			TpSegmentHeaderV4 legacy = {
					.magic				 = header.magic,
					.version			 = TP_SEGMENT_FORMAT_VERSION_4,
					.created_at			 = header.created_at,
					.num_pages			 = header.num_pages,
					.data_size			 = header.data_size,
					.level				 = header.level,
					.next_segment		 = header.next_segment,
					.dictionary_offset	 = header.dictionary_offset,
					.strings_offset		 = header.strings_offset,
					.entries_offset		 = header.entries_offset,
					.postings_offset	 = header.postings_offset,
					.skip_index_offset	 = header.skip_index_offset,
					.fieldnorm_offset	 = header.fieldnorm_offset,
					.ctid_pages_offset	 = header.ctid_pages_offset,
					.ctid_offsets_offset = header.ctid_offsets_offset,
					.num_terms			 = header.num_terms,
					.num_docs			 = header.num_docs,
					.total_tokens		 = legacy_total_tokens,
					.page_index			 = header.page_index,
			};

			memcpy(existing_header, &legacy, sizeof(legacy));
		}
		else
		{
			uint64 v5_total_tokens = tp_injected_v5_segment_total_len(
					header.total_tokens);

			existing_header->dictionary_offset	 = header.dictionary_offset;
			existing_header->strings_offset		 = header.strings_offset;
			existing_header->entries_offset		 = header.entries_offset;
			existing_header->postings_offset	 = header.postings_offset;
			existing_header->skip_index_offset	 = header.skip_index_offset;
			existing_header->field_stats_offset	 = header.field_stats_offset;
			existing_header->fieldnorm_offset	 = header.fieldnorm_offset;
			existing_header->ctid_pages_offset	 = header.ctid_pages_offset;
			existing_header->ctid_offsets_offset = header.ctid_offsets_offset;
			existing_header->alive_bitset_offset = header.alive_bitset_offset;
			existing_header->alive_count		 = header.alive_count;
			existing_header->field_count		 = header.field_count;
			existing_header->_field_padding		 = 0;
			existing_header->num_docs			 = header.num_docs;
			existing_header->total_tokens		 = v5_total_tokens;
			existing_header->data_size			 = header.data_size;
			existing_header->num_pages			 = header.num_pages;
			existing_header->page_index			 = header.page_index;
		}

		GenericXLogFinish(xlog_state);
		UnlockReleaseBuffer(header_buf);
	}

	FlushRelationBuffers(index);

	/* Clean up writer-owned state. Caller frees terms[] and docmap. */
	if (string_offsets)
		pfree(string_offsets);
	if (term_blocks)
		pfree(term_blocks);
	if (writer.pages)
		pfree(writer.pages);

	return header_block;
}

/*
 * Collect all pages belonging to a segment for later freeing.
 * This includes data pages (from page_map) and page index pages.
 *
 * Returns the total number of pages collected.
 * The caller must pfree the returned pages array when done.
 */
uint32
tp_segment_collect_pages(
		Relation index, BlockNumber root_block, BlockNumber **pages_out)
{
	TpSegmentReader *reader;
	BlockNumber		*all_pages;
	uint32			 num_pages;
	uint32			 capacity;
	BlockNumber		 page_index_block;
	uint32			 i;

	*pages_out = NULL;

	reader = tp_segment_open(index, root_block);
	if (!reader)
		return 0;

	/*
	 * Start with capacity for data pages. The +16 is just an optimization to
	 * reduce reallocs for page index pages; the array grows dynamically below.
	 */
	capacity  = reader->num_pages + 16;
	all_pages = palloc(sizeof(BlockNumber) * capacity);
	num_pages = 0;

	/* Collect all data pages from the page map */
	for (i = 0; i < reader->num_pages; i++)
		all_pages[num_pages++] = reader->page_map[i];

	/* Traverse and collect page index chain */
	page_index_block = reader->header->page_index;
	while (page_index_block != InvalidBlockNumber)
	{
		Buffer				index_buf;
		Page				index_page;
		TpPageIndexSpecial *special;

		/* Grow array if needed */
		if (num_pages >= capacity)
		{
			capacity *= 2;
			all_pages = repalloc(all_pages, sizeof(BlockNumber) * capacity);
		}

		/* Add this page index page */
		all_pages[num_pages++] = page_index_block;

		/* Read the page to get next pointer */
		index_buf = ReadBuffer(index, page_index_block);
		LockBuffer(index_buf, BUFFER_LOCK_SHARE);
		index_page = BufferGetPage(index_buf);

		special = (TpPageIndexSpecial *)PageGetSpecialPointer(index_page);

		/* Validate this is a page index page */
		if (special->magic != TP_PAGE_INDEX_MAGIC)
		{
			UnlockReleaseBuffer(index_buf);
			break;
		}

		page_index_block = special->next_page;
		UnlockReleaseBuffer(index_buf);
	}

	tp_segment_close(reader);

	*pages_out = all_pages;
	return num_pages;
}

/*
 * Free pages belonging to a segment by recording them in the FSM.
 * Call this after the segment is no longer referenced (metapage updated).
 */
void
tp_segment_free_pages(Relation index, BlockNumber *pages, uint32 num_pages)
{
	uint32 i;

	for (i = 0; i < num_pages; i++)
	{
		if (pages[i] == 0)
			elog(ERROR, "attempted to free metapage (block 0)");

		tp_record_free_index_page(index, pages[i]);
	}
}

/*
 * Unified segment dump function using DumpOutput abstraction.
 * This allows dumping to either StringInfo (SQL return) or FILE.
 */
static void
dump_segment_range(DumpOutput *out, const char *name, uint64 start, uint64 end)
{
	if (end < start)
		tp_segment_error_corrupted("dump section offsets are reversed");
	if (end == start)
		dump_printf(out, "%s: empty\n", name);
	else
		dump_printf(
				out,
				"%s: pages %u-%u\n",
				name,
				(uint32)(start / SEGMENT_DATA_PER_PAGE),
				(uint32)((end - 1) / SEGMENT_DATA_PER_PAGE));
}

void
tp_dump_segment_to_output(
		Relation index, BlockNumber segment_root, DumpOutput *out)
{
	TpSegmentHeader header;
	Buffer			header_buf;
	Page			header_page;
	uint32			terms_to_show;

	if (segment_root == InvalidBlockNumber)
	{
		dump_printf(out, "\nNo segments written yet\n");
		return;
	}

	dump_printf(
			out,
			"\n========== Segment at block %u ==========\n",
			segment_root);

	/* Read the header page */
	header_buf = ReadBuffer(index, segment_root);
	LockBuffer(header_buf, BUFFER_LOCK_SHARE);
	header_page = BufferGetPage(header_buf);

	/* Version-aware header read */
	{
		uint32 raw_version;
		memcpy(&raw_version,
			   (char *)PageGetContents(header_page) + sizeof(uint32),
			   sizeof(uint32));

		if (tp_segment_header_raw_size(raw_version) == 0)
		{
			UnlockReleaseBuffer(header_buf);
			ereport(ERROR,
					(errcode(ERRCODE_DATA_CORRUPTED),
					 errmsg("unsupported segment format version %u "
							"at block %u",
							raw_version,
							segment_root)));
		}
		tp_segment_decode_header(
				PageGetContents(header_page), raw_version, &header);
	}

	/* Hex dump in full mode (file output) */
	if (out->full_dump)
	{
		unsigned char *page_data = (unsigned char *)header_page;
		int			   i, j;
		int			   bytes_to_dump = BLCKSZ; /* Full page, no truncation */

		dump_printf(
				out, "\n=== RAW PAGE DATA (%d bytes) ===\n", bytes_to_dump);

		for (i = 0; i < bytes_to_dump && i < BLCKSZ; i += 16)
		{
			dump_printf(out, "%04x: ", i);
			for (j = 0; j < 16 && (i + j) < bytes_to_dump; j++)
				dump_printf(out, "%02x ", page_data[i + j]);
			for (; j < 16; j++)
				dump_printf(out, "   ");
			dump_printf(out, " |");
			for (j = 0; j < 16 && (i + j) < bytes_to_dump; j++)
			{
				unsigned char c = page_data[i + j];
				dump_printf(out, "%c", (c >= 32 && c < 127) ? c : '.');
			}
			dump_printf(out, "|\n");
		}
	}

	UnlockReleaseBuffer(header_buf);

	/* Header info */
	dump_printf(out, "\n=== SEGMENT HEADER ===\n");
	dump_printf(
			out,
			"Magic: 0x%08X (expected 0x%08X) %s\n",
			header.magic,
			TP_SEGMENT_MAGIC,
			header.magic == TP_SEGMENT_MAGIC ? "VALID" : "INVALID!");
	dump_printf(out, "Version: %u\n", header.version);
	dump_printf(out, "Pages: %u\n", header.num_pages);
	dump_printf(out, "Data size: %" PRIu64 " bytes\n", header.data_size);
	dump_printf(out, "Level: %u\n", header.level);
	dump_printf(out, "Page index: block %u\n", header.page_index);
	dump_printf(out, "Field count: %u\n", header.field_count);
	dump_printf(
			out, "Alive: %u / %u docs\n", header.alive_count, header.num_docs);
	if (header.alive_bitset_offset > 0)
		dump_printf(
				out,
				"Alive bitset offset: %" PRIu64 " (%u bytes)\n",
				header.alive_bitset_offset,
				tp_alive_bitset_size(header.num_docs));

	/* Corpus statistics */
	dump_printf(out, "\n=== CORPUS STATISTICS ===\n");
	dump_printf(out, "Terms: %u\n", header.num_terms);
	dump_printf(out, "Docs: %u\n", header.num_docs);
	dump_printf(
			out,
			"Total tokens: %llu\n",
			(unsigned long long)header.total_tokens);
	if (header.version >= TP_SEGMENT_FORMAT_VERSION_6 &&
		header.field_stats_offset > 0)
	{
		TpSegmentReader *reader = tp_segment_open(index, segment_root);
		TpFieldId		 field_id;

		dump_printf(out, "\n=== FIELD STATISTICS ===\n");
		for (field_id = 0; field_id < header.field_count; field_id++)
		{
			TpSegmentFieldStats stats;

			tp_segment_read_field_stats(reader, field_id, &stats);
			dump_printf(
					out,
					"  field %u: populated=%llu total_tokens=%llu\n",
					field_id,
					(unsigned long long)stats.populated_docs,
					(unsigned long long)stats.total_tokens);
		}
		tp_segment_close(reader);
	}

	/* Section offsets */
	dump_printf(out, "\n=== SECTION OFFSETS ===\n");
	dump_printf(
			out, "Dictionary offset: %" PRIu64 "\n", header.dictionary_offset);
	dump_printf(
			out,
			header.version >= TP_SEGMENT_FORMAT_VERSION_6
					? "Dictionary data offset: %" PRIu64 "\n"
					: "Strings offset: %" PRIu64 "\n",
			header.strings_offset);
	dump_printf(
			out,
			header.version >= TP_SEGMENT_FORMAT_VERSION_6
					? "Dictionary data end: %" PRIu64 "\n"
					: "Entries offset: %" PRIu64 "\n",
			header.entries_offset);
	dump_printf(
			out, "Skip index offset: %" PRIu64 "\n", header.skip_index_offset);
	dump_printf(out, "Postings offset: %" PRIu64 "\n", header.postings_offset);
	dump_printf(
			out, "Fieldnorm offset: %" PRIu64 "\n", header.fieldnorm_offset);
	if (header.version >= TP_SEGMENT_FORMAT_VERSION_6)
		dump_printf(
				out,
				"Field stats offset: %" PRIu64 "\n",
				header.field_stats_offset);
	dump_printf(
			out, "CTID pages offset: %" PRIu64 "\n", header.ctid_pages_offset);
	dump_printf(
			out,
			"CTID offsets offset: %" PRIu64 "\n",
			header.ctid_offsets_offset);

	/* Page layout summary */
	if (header.version >= TP_SEGMENT_FORMAT_VERSION_6)
	{
		TpSegmentReader *reader = tp_segment_open(index, segment_root);
		TpDictSize		 size;
		BlockNumber		*pages;
		uint32			 page_count;
		uint64			 physical_bytes;
		uint64			 dictionary_bytes;

		tp_dict_measure(reader, &size);
		dictionary_bytes = size.index_bytes + size.text_bytes +
						   size.field_prefix_bytes + size.metadata_bytes;
		if (dictionary_bytes !=
			tp_dict_data_end(&header) - tp_dict_index_offset(&header))
			tp_segment_error_corrupted("dictionary byte accounting mismatch");
		page_count	   = tp_segment_collect_pages(index, segment_root, &pages);
		physical_bytes = (uint64)page_count * BLCKSZ;
		pfree(pages);
		if (physical_bytes < header.data_size)
			tp_segment_error_corrupted("segment data exceeds allocated pages");
		dump_printf(out, "\n=== DICTIONARY STORAGE ===\n");
		dump_printf(out, "Dictionary bytes: %" PRIu64 "\n", dictionary_bytes);
		dump_printf(out, "Block index bytes: %" PRIu64 "\n", size.index_bytes);
		dump_printf(
				out,
				"  Included signpost bytes: %" PRIu64 "\n",
				size.index_bytes / sizeof(TpDictBlockIndexEntry) *
						sizeof(((TpDictBlockIndexEntry *)0)->abbreviation));
		dump_printf(out, "Text suffix bytes: %" PRIu64 "\n", size.text_bytes);
		dump_printf(
				out,
				"Field-prefix bytes: %" PRIu64 "\n",
				size.field_prefix_bytes);
		dump_printf(
				out,
				"Metadata varint bytes: %" PRIu64 "\n",
				size.metadata_bytes);
		dump_printf(
				out, "Logical segment bytes: %" PRIu64 "\n", header.data_size);
		dump_printf(
				out, "Physical segment bytes: %" PRIu64 "\n", physical_bytes);
		dump_printf(
				out,
				"Segment page overhead bytes: %" PRIu64 "\n",
				physical_bytes - header.data_size);
		dump_printf(out, "\n=== PAGE LAYOUT ===\n");
		dump_segment_range(
				out,
				"Postings",
				header.postings_offset,
				header.skip_index_offset);
		dump_segment_range(
				out,
				"Skips",
				header.skip_index_offset,
				tp_dict_index_offset(&header));
		dump_segment_range(
				out,
				"Dictionary index",
				tp_dict_index_offset(&header),
				tp_dict_data_offset(&header));
		dump_segment_range(
				out,
				"Dictionary blocks",
				tp_dict_data_offset(&header),
				tp_dict_data_end(&header));
		dump_segment_range(
				out,
				"Document metadata",
				header.field_stats_offset,
				header.data_size);
		tp_segment_close(reader);
	}
	else if (header.data_size > 0)
	{
		dump_printf(out, "\n=== PAGE LAYOUT ===\n");
		dump_printf(
				out,
				"Dictionary: pages %u-%u\n",
				(uint32)(header.dictionary_offset / SEGMENT_DATA_PER_PAGE),
				(uint32)((header.strings_offset - 1) / SEGMENT_DATA_PER_PAGE));
		dump_printf(
				out,
				"Strings:    pages %u-%u\n",
				(uint32)(header.strings_offset / SEGMENT_DATA_PER_PAGE),
				(uint32)((header.entries_offset - 1) / SEGMENT_DATA_PER_PAGE));
		dump_printf(
				out,
				"Entries:    pages %u-%u\n",
				(uint32)(header.entries_offset / SEGMENT_DATA_PER_PAGE),
				(uint32)((header.postings_offset - 1) /
						 SEGMENT_DATA_PER_PAGE));
		dump_printf(
				out,
				"Postings:   pages %u-%u\n",
				(uint32)(header.postings_offset / SEGMENT_DATA_PER_PAGE),
				(uint32)((header.skip_index_offset - 1) /
						 SEGMENT_DATA_PER_PAGE));
		dump_printf(
				out,
				"Skip index: pages %u-%u\n",
				(uint32)(header.skip_index_offset / SEGMENT_DATA_PER_PAGE),
				(uint32)((header.data_size - 1) / SEGMENT_DATA_PER_PAGE));
	}

	/* Dictionary dump */
	if (header.num_terms > 0 && header.dictionary_offset > 0)
	{
		TpSegmentReader *reader;
		TpDictCursor	*cursor;
		uint32			 i;

		/* Validate offsets */
		if (header.dictionary_offset >= header.data_size ||
			header.strings_offset >= header.data_size ||
			header.entries_offset >= header.data_size)
		{
			dump_printf(out, "\nERROR: Invalid offsets detected\n");
			return;
		}

		dump_printf(
				out,
				"\n=== DICTIONARY TERMS (%u total) ===\n",
				header.num_terms);

		reader = tp_segment_open(index, segment_root);

		cursor = tp_dict_cursor_open(reader, 0);

		/* In full mode show all terms; otherwise limit */
		terms_to_show = out->full_dump ? header.num_terms
									   : Min(header.num_terms, 20);

		for (i = 0; i < terms_to_show; i++)
		{
			TpTermKey	key;
			TpDictEntry entry;

			if (!tp_dict_cursor_next(cursor, &key, &entry))
				elog(ERROR, "segment dictionary ended before term %u", i);

			{
				/* Block-based storage */
				dump_printf(
						out,
						"  [%04u] field=%u '%-30s' (docs=%4u, blocks=%4u)\n",
						i,
						key.field_id,
						key.lexeme,
						entry.doc_freq,
						entry.block_count);

				/* Show blocks in full mode or for first few terms */
				if ((out->full_dump || i < 5) && entry.block_count > 0)
				{
					uint32 j;
					uint32 blocks_to_show = out->full_dump
												  ? entry.block_count
												  : Min(entry.block_count, 3);

					for (j = 0; j < blocks_to_show; j++)
					{
						TpSkipEntry skip;
						uint32		k;
						uint32		postings_to_show;

						tp_segment_read_skip_entry(
								reader, entry.skip_index_offset, j, &skip);

						dump_printf(
								out,
								"         Block %u: docs=%u, "
								"last_doc=%u, max_tf=%u, "
								"offset=%" PRIu64 "\n",
								j,
								skip.doc_count,
								skip.last_doc_id,
								skip.block_max_tf,
								skip.posting_offset);

						/* Show some postings from this block */
						postings_to_show = out->full_dump
												 ? skip.doc_count
												 : Min(skip.doc_count, 3);
						if (postings_to_show > 0)
						{
							TpBlockPosting *block_postings;
							block_postings = palloc(
									sizeof(TpBlockPosting) * postings_to_show);
							tp_segment_read(
									reader,
									skip.posting_offset,
									block_postings,
									sizeof(TpBlockPosting) * postings_to_show);

							dump_printf(out, "                  Postings: ");
							for (k = 0; k < postings_to_show; k++)
							{
								dump_printf(
										out,
										"doc%u:%u ",
										block_postings[k].doc_id,
										block_postings[k].frequency);
							}
							if (skip.doc_count > postings_to_show)
								dump_printf(
										out,
										"... (%u more)",
										skip.doc_count - postings_to_show);
							dump_printf(out, "\n");
							pfree(block_postings);
						}
					}
					if (entry.block_count > blocks_to_show)
						dump_printf(
								out,
								"         ... (%u more blocks)\n",
								entry.block_count - blocks_to_show);
				}
			}

			pfree((char *)key.lexeme);
		}

		if (header.num_terms > terms_to_show)
		{
			dump_printf(
					out,
					"  ... and %u more terms\n",
					header.num_terms - terms_to_show);
		}

		tp_dict_cursor_close(cursor);
		tp_segment_close(reader);
	}

	/* Dump fieldnorm table and CTID map */
	if (header.num_docs > 0)
	{
		TpSegmentReader *reader;
		uint32			 docs_to_show;
		uint32			 i;

		reader = tp_segment_open(index, segment_root);

		/* Fieldnorm table */
		dump_printf(
				out, "\n=== FIELDNORM TABLE (%u docs) ===\n", header.num_docs);
		docs_to_show = out->full_dump ? header.num_docs
									  : Min(header.num_docs, 10);
		if (header.fieldnorm_offset > 0)
		{
			uint8 *fieldnorms = palloc(docs_to_show);
			tp_segment_read(
					reader, header.fieldnorm_offset, fieldnorms, docs_to_show);

			dump_printf(out, "  Doc ID -> Length (encoded -> decoded):\n");
			for (i = 0; i < docs_to_show; i++)
			{
				dump_printf(
						out,
						"  [%04u] %3u -> %u\n",
						i,
						fieldnorms[i],
						decode_fieldnorm(fieldnorms[i]));
			}
			if (header.num_docs > docs_to_show)
				dump_printf(
						out,
						"  ... and %u more docs\n",
						header.num_docs - docs_to_show);
			pfree(fieldnorms);
		}

		/* CTID map */
		dump_printf(out, "\n=== CTID MAP (%u docs) ===\n", header.num_docs);
		if (header.ctid_pages_offset > 0)
		{
			BlockNumber	 *pages	  = palloc(sizeof(BlockNumber) * docs_to_show);
			OffsetNumber *offsets = palloc(
					sizeof(OffsetNumber) * docs_to_show);
			tp_segment_read(
					reader,
					header.ctid_pages_offset,
					pages,
					sizeof(BlockNumber) * docs_to_show);
			tp_segment_read(
					reader,
					header.ctid_offsets_offset,
					offsets,
					sizeof(OffsetNumber) * docs_to_show);

			dump_printf(out, "  Doc ID -> CTID:\n");
			for (i = 0; i < docs_to_show; i++)
			{
				dump_printf(
						out, "  [%04u] (%u,%u)\n", i, pages[i], offsets[i]);
			}
			if (header.num_docs > docs_to_show)
				dump_printf(
						out,
						"  ... and %u more docs\n",
						header.num_docs - docs_to_show);
			pfree(pages);
			pfree(offsets);
		}

		tp_segment_close(reader);
	}

	dump_printf(out, "\n========== End Segment Dump ==========\n");
}

/* Segment writer helper functions */

void
tp_segment_writer_init(TpSegmentWriter *writer, Relation index)
{
	writer->index			= index;
	writer->pages			= NULL;
	writer->pages_allocated = 0;
	writer->pages_capacity	= 0;
	writer->current_offset	= 0;
	writer->buffer			= palloc(BLCKSZ);
	writer->buffer_page		= 0;
	writer->buffer_pos		= SizeOfPageHeaderData; /* Skip page header */

	/* Initialize reusable posting buffer */
	writer->posting_buffer		= NULL;
	writer->posting_buffer_size = 0;

	/* Allocate first page */
	tp_segment_writer_allocate_page(writer);

	/* Initialize first page */
	PageInit((Page)writer->buffer, BLCKSZ, 0);
}

void
tp_segment_writer_write(TpSegmentWriter *writer, const void *data, Size len)
{
	const char *src			  = (const char *)data;
	Size		bytes_written = 0;

	while (bytes_written < len)
	{
		/* Calculate how much we can write to current page */
		uint32 page_space = BLCKSZ - writer->buffer_pos;
		uint32 to_write	  = (uint32)Min((Size)page_space, len - bytes_written);

		/* Copy data to buffer */
		memcpy(writer->buffer + writer->buffer_pos,
			   src + bytes_written,
			   to_write);
		writer->buffer_pos += to_write;
		writer->current_offset += to_write;
		bytes_written += to_write;

		/* If page is full, flush it */
		if (writer->buffer_pos >= BLCKSZ)
		{
			tp_segment_writer_flush(writer);

			/* Move to next page if we have more data */
			if (bytes_written < len)
			{
				writer->buffer_page++;

				/* Allocate a new page if needed */
				if (writer->buffer_page >= writer->pages_allocated)
				{
					tp_segment_writer_allocate_page(writer);
				}

				/* Initialize new page */
				PageInit((Page)writer->buffer, BLCKSZ, 0);
				writer->buffer_pos = SizeOfPageHeaderData;
			}
		}
	}
}

void
tp_segment_writer_flush(TpSegmentWriter *writer)
{
	Buffer		buffer;
	Page		page;
	BlockNumber block;

	if (writer->buffer_page >= writer->pages_allocated)
		return; /* Nothing to flush */

	block = writer->pages[writer->buffer_page];

	/* Write current buffer to disk */
	buffer = ReadBuffer(writer->index, block);
	LockBuffer(
			buffer, BUFFER_LOCK_EXCLUSIVE); /* Need exclusive lock to modify */
	page = BufferGetPage(buffer);

	/*
	 * Lay out the standard page header before populating the content area.
	 * allocate_segment_page intentionally returns uninitialized pages, so
	 * the first writer to touch a buffer is responsible for PageInit and
	 * for setting pd_lower to cover the custom segment content area.
	 */
	PageInit(page, BLCKSZ, 0);
	((PageHeader)page)->pd_lower = BLCKSZ;

	/*
	 * Copy only the data portion of the page, leaving the header we just
	 * laid out in place.  writer->buffer's first SizeOfPageHeaderData
	 * bytes are scratch and must not overwrite the buffer manager's page
	 * header on disk.
	 */
	memcpy((char *)page + SizeOfPageHeaderData,
		   (char *)writer->buffer + SizeOfPageHeaderData,
		   BLCKSZ - SizeOfPageHeaderData);

	tp_segment_log_dirty_buffer(writer->index, buffer);
	UnlockReleaseBuffer(buffer);
}

void
tp_segment_writer_finish(TpSegmentWriter *writer)
{
	/* Flush any remaining data */
	if (writer->buffer_pos > SizeOfPageHeaderData)
	{
		tp_segment_writer_flush(writer);
	}
	pfree(writer->buffer);

	/* Free reusable posting buffer if allocated */
	if (writer->posting_buffer)
	{
		pfree(writer->posting_buffer);
		writer->posting_buffer		= NULL;
		writer->posting_buffer_size = 0;
	}
}
