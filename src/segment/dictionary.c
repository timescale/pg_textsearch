/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * dictionary.c - Term dictionary for disk segments
 */
#include <postgres.h>

#include <common/int.h>
#include <miscadmin.h>
#include <string.h>
#include <utils/memutils.h>

#include "constants.h"
#include "segment/dictionary.h"
#include "segment/io.h"
#include "varint.h"

#define TP_DICT_OFFSETS_WINDOW 1024
#define TP_DICT_READ_WINDOW	   8192
#define TP_DICT_MAX_KEY		   (TP_MAX_TERM_LENGTH + 2)

struct TpDictCursor
{
	TpSegmentReader *reader;
	MemoryContext	 context;
	uint32			 ordinal;
	uint32			 next_ordinal;
	uint32			 offsets_start;
	uint32			 offsets_count;

	bool   block_loaded;
	uint32 block;
	uint64 position;
	uint64 block_end;
	uint64 window_start;
	Size   window_length;
	uint64 skip_index;
	uint64 skip_end;
	uint8  abbreviation[8];
	uint32 key_length;
	uint32 key_capacity;
	uint32 scratch_capacity;
	uint8 *key;
	uint8 *scratch;
	uint64 metadata_bytes;
	uint64 text_bytes;
	uint64 field_prefix_bytes;

	/* Raw windows are filled before use; initialize only the state above. */
	union
	{
		uint32 offsets[TP_DICT_OFFSETS_WINDOW];
		uint8  bytes[TP_DICT_READ_WINDOW];
	} window;
};

struct TpDictEncoder
{
	MemoryContext		   context;
	BufFile				  *spool;
	TpDictBlockIndexEntry *index;
	uint32				   num_terms;
	uint32				   count;
	uint64				   data_size;
	uint64				   skip_count;
	uint32				   key_length;
	uint8				  *key;
	TpDictWrite			   write;
	void				  *write_arg;
	uint64				   expected_size;
	uint64				   expected_skips;
	bool				   replaying;
};

static int
dict_compare_bytes(
		const uint8 *left,
		uint32		 left_len,
		const uint8 *right,
		uint32		 right_len)
{
	int cmp = memcmp(left, right, Min(left_len, right_len));

	return cmp != 0 ? cmp : pg_cmp_u32(left_len, right_len);
}

/* Zero padding preserves byte order; equal prefixes need the full key. */
static void
dict_abbreviate(uint8 out[8], const TpTermKey *key)
{
	memset(out, 0, 8);
	out[0] = (uint8)(key->field_id >> 8);
	out[1] = (uint8)key->field_id;
	memcpy(out + 2, key->lexeme, Min(key->lexeme_len, 6U));
}

void
tp_dict_validate_layout(const TpSegmentHeader *header)
{
	uint64 index = tp_dict_index_offset(header);
	uint64 data	 = tp_dict_data_offset(header);
	uint64 end	 = tp_dict_data_end(header);

	if (header->skip_index_offset > index || index > data || data > end ||
		end > header->field_stats_offset || end > header->data_size)
		tp_segment_error_corrupted("dictionary sections are out of order");
	if ((index - header->skip_index_offset) % sizeof(TpSkipEntry) != 0)
		tp_segment_error_corrupted(
				"dictionary skip section has a partial entry");
	if (data - index != tp_dict_index_size(header->num_terms))
		tp_segment_error_corrupted("dictionary block index size is invalid");
	if (end - data > TP_MAX_DICT_DATA_BYTES)
		tp_segment_error_corrupted("dictionary block data exceeds 4 GiB");
	if (header->num_terms == 0 &&
		(data != end || index != header->skip_index_offset))
		tp_segment_error_corrupted(
				"empty dictionary has nonempty skip/block data");
}

static void
dict_load_block(TpDictCursor *cursor, uint32 block, bool keep_previous)
{
	TpSegmentHeader *header = cursor->reader->header;
	uint32			 blocks = (uint32)(tp_dict_index_size(header->num_terms) /
							   sizeof(TpDictBlockIndexEntry));
	uint64 data_size = tp_dict_data_end(header) - tp_dict_data_offset(header);
	uint64 total_skips = (tp_dict_index_offset(header) -
						  header->skip_index_offset) /
						 sizeof(TpSkipEntry);
	TpDictBlockIndexEntry entries[3];
	uint32				  first = block == 0 ? 0 : block - 1;
	uint32 count = Min(blocks - first, (uint32)lengthof(entries));
	TpDictBlockIndexEntry entry;
	uint64				  end	   = data_size;
	uint64				  skip_end = total_skips;

	tp_segment_read(
			cursor->reader,
			tp_dict_index_offset(header) + (uint64)first * sizeof(*entries),
			entries,
			count * sizeof(*entries));
	entry = entries[block - first];
	for (uint32 i = 0; i < count; i++)
	{
		tp_segment_check_field_id(
				header,
				((uint16)entries[i].abbreviation[0] << 8) |
						entries[i].abbreviation[1]);
		if (i > 0 &&
			memcmp(entries[i - 1].abbreviation, entries[i].abbreviation, 8) >
					0)
			tp_segment_error_corrupted(
					"dictionary abbreviations are not ordered");
	}

	if (block == 0 && (entry.data_offset != 0 || entry.first_skip_index != 0))
		tp_segment_error_corrupted(
				"first dictionary block must start at zero");
	if (block > 0)
	{
		TpDictBlockIndexEntry previous = entries[0];

		if (previous.data_offset >= entry.data_offset ||
			previous.first_skip_index > entry.first_skip_index)
			tp_segment_error_corrupted(
					"dictionary block index is not ordered");
	}
	if (block + 1 < blocks)
	{
		TpDictBlockIndexEntry next = entries[block + 1 - first];

		end		 = next.data_offset;
		skip_end = next.first_skip_index;
	}
	if (entry.data_offset >= end || end > data_size ||
		entry.first_skip_index > skip_end || skip_end > total_skips)
		tp_segment_error_corrupted("dictionary block extent is invalid");
	cursor->block		 = block;
	cursor->block_loaded = true;
	cursor->position	 = tp_dict_data_offset(header) + entry.data_offset;
	cursor->block_end	 = tp_dict_data_offset(header) + end;
	cursor->skip_index	 = entry.first_skip_index;
	cursor->skip_end	 = skip_end;
	memcpy(cursor->abbreviation, entry.abbreviation, 8);
	cursor->window_length = 0;
	if (!keep_previous)
		cursor->key_length = 0;
}

static void
dict_ensure_window(TpDictCursor *cursor)
{
	if (cursor->position >= cursor->block_end)
		tp_segment_error_corrupted("dictionary block is truncated");
	if (cursor->window_length == 0 ||
		cursor->position - cursor->window_start >= cursor->window_length)
	{
		cursor->window_start  = cursor->position;
		cursor->window_length = (Size)
				Min((uint64)TP_DICT_READ_WINDOW,
					cursor->block_end - cursor->position);
		tp_segment_read(
				cursor->reader,
				cursor->position,
				cursor->window.bytes,
				cursor->window_length);
	}
}

static void
dict_read_bytes(TpDictCursor *cursor, void *out, Size length)
{
	uint8 *destination = out;

	if ((uint64)length > cursor->block_end - cursor->position)
		tp_segment_error_corrupted("dictionary block is truncated");
	while (length > 0)
	{
		Size available;
		Size amount;

		dict_ensure_window(cursor);
		available = cursor->window_length -
					(Size)(cursor->position - cursor->window_start);
		amount = Min(length, available);
		memcpy(destination,
			   cursor->window.bytes +
					   (cursor->position - cursor->window_start),
			   amount);
		cursor->position += amount;
		destination += amount;
		length -= amount;
	}
}

static uint32
dict_read_varint_slow(TpDictCursor *cursor)
{
	uint8		   bytes[5];
	Size		   length;
	const uint8	  *start;
	const uint8	  *position;
	TpVarintStatus status;
	uint32		   value;

	dict_ensure_window(cursor);
	start = cursor->window.bytes + (cursor->position - cursor->window_start);
	position = start;
	status	 = tp_varint_decode(
			  &position, cursor->window.bytes + cursor->window_length, &value);
	if (status == TP_VARINT_TRUNCATED)
	{
		length = 0;
		do
		{
			dict_read_bytes(cursor, &bytes[length], 1);
			length++;
		} while ((bytes[length - 1] & 0x80) != 0 && length < sizeof(bytes));
		position = bytes;
		status	 = tp_varint_decode(&position, bytes + length, &value);
	}
	else
	{
		length = position - start;
		cursor->position += length;
	}
	if (status != TP_VARINT_OK || tp_varint_size(value) != length)
		tp_segment_error_corrupted("invalid dictionary uint32 varint");
	cursor->metadata_bytes += length;
	return value;
}

static inline uint32
dict_read_varint(TpDictCursor *cursor)
{
	uint8 value;

	dict_ensure_window(cursor);
	value = cursor->window.bytes[cursor->position - cursor->window_start];
	if ((value & 0x80) != 0)
		return dict_read_varint_slow(cursor);
	cursor->position++;
	cursor->metadata_bytes++;
	return value;
}

static bool
dict_decode_next(
		TpDictCursor *cursor, TpTermKey *key_out, TpDictEntry *entry_out)
{
	TpSegmentHeader *header	 = cursor->reader->header;
	uint32			 ordinal = cursor->next_ordinal;
	uint32			 block	 = ordinal / TP_DICT_BLOCK_TERMS;
	uint32			 shared;
	uint32			 suffix;
	uint32			 length;
	uint32			 df;
	uint64			 blocks;
	TpFieldId		 field;
	uint8			*key;

	if (ordinal == header->num_terms)
		return false;
	if (!cursor->block_loaded || cursor->block != block)
		dict_load_block(cursor, block, cursor->block_loaded);
	shared = dict_read_varint(cursor);
	suffix = dict_read_varint(cursor);
	if ((ordinal % TP_DICT_BLOCK_TERMS == 0 && shared != 0) ||
		shared > cursor->key_length || shared > TP_DICT_MAX_KEY ||
		suffix > TP_DICT_MAX_KEY - shared || shared + suffix < 2)
		tp_segment_error_corrupted("invalid dictionary shared/suffix length");
	length = shared + suffix;
	cursor->field_prefix_bytes += shared < 2 ? Min(suffix, 2 - shared) : 0;
	cursor->text_bytes += suffix - (shared < 2 ? Min(suffix, 2 - shared) : 0);
	if (cursor->scratch_capacity < length)
	{
		cursor->scratch_capacity =
				Min((uint32)TP_DICT_MAX_KEY,
					Max(length, cursor->scratch_capacity * 2));
		cursor->scratch =
				cursor->scratch == NULL
						? MemoryContextAlloc(
								  cursor->context, cursor->scratch_capacity)
						: repalloc(cursor->scratch, cursor->scratch_capacity);
	}
	key = cursor->scratch;
	if (shared > 0)
		memcpy(key, cursor->key, shared);
	dict_read_bytes(cursor, key + shared, suffix);
	field = ((uint16)key[0] << 8) | key[1];
	tp_segment_check_field_id(header, field);
	if (memchr(key + 2, '\0', length - 2) != NULL)
		tp_segment_error_corrupted("dictionary lexeme contains NUL");
	if (ordinal % TP_DICT_BLOCK_TERMS == 0)
	{
		uint8	  abbreviation[8];
		TpTermKey first = tp_term_key_make(field, (char *)key + 2, length - 2);

		dict_abbreviate(abbreviation, &first);
		if (memcmp(abbreviation, cursor->abbreviation, 8) != 0)
			tp_segment_error_corrupted(
					"dictionary abbreviation does not match its first key");
	}
	if (cursor->key_length != 0 &&
		dict_compare_bytes(cursor->key, cursor->key_length, key, length) >= 0)
		tp_segment_error_corrupted("dictionary keys are not strictly ordered");
	df	   = dict_read_varint(cursor);
	blocks = tp_posting_block_count(df);
	if (blocks > cursor->skip_end - cursor->skip_index)
		tp_segment_error_corrupted("dictionary df overruns its skip extent");
	if (entry_out != NULL)
	{
		entry_out->skip_index_offset = header->skip_index_offset +
									   cursor->skip_index *
											   sizeof(TpSkipEntry);
		entry_out->block_count = (uint32)blocks;
		entry_out->doc_freq	   = df;
	}
	cursor->skip_index += blocks;
	if (ordinal + 1 == header->num_terms ||
		(ordinal + 1) % TP_DICT_BLOCK_TERMS == 0)
	{
		if (cursor->position != cursor->block_end ||
			cursor->skip_index != cursor->skip_end)
			tp_segment_error_corrupted(
					"dictionary block bytes or skip counts do not reconcile");
	}
	{
		uint32 capacity = cursor->scratch_capacity;

		cursor->scratch			 = cursor->key;
		cursor->scratch_capacity = cursor->key_capacity;
		cursor->key_capacity	 = capacity;
	}
	cursor->key		   = key;
	cursor->key_length = length;
	cursor->ordinal	   = ordinal;
	cursor->next_ordinal++;
	if (key_out != NULL)
	{
		char *lexeme = palloc(length - 2 + 1);

		memcpy(lexeme, key + 2, length - 2);
		lexeme[length - 2] = '\0';
		*key_out		   = tp_term_key_make(field, lexeme, length - 2);
	}
	return true;
}

/* Find a separator block, then fully validate at most its 64 entries. */
static uint32
dict_find(
		TpSegmentReader *reader,
		const TpTermKey *probe,
		bool			*equal_out,
		TpDictEntry		*entry_out)
{
	TpDictCursor *cursor = palloc(sizeof(*cursor));
	uint32		  left	 = 0;
	uint32 right  = (uint32)(tp_dict_index_size(reader->header->num_terms) /
							 sizeof(TpDictBlockIndexEntry));
	uint32 result = reader->header->num_terms;
	uint8  abbreviation[8];

	memset(cursor, 0, offsetof(TpDictCursor, window));
	dict_abbreviate(abbreviation, probe);
	*equal_out		= false;
	cursor->reader	= reader;
	cursor->context = CurrentMemoryContext;
	while (left < right)
	{
		uint32 mid = left + (right - left) / 2;
		int	   cmp;

		dict_load_block(cursor, mid, false);
		cmp = memcmp(cursor->abbreviation, abbreviation, 8);
		if (cmp == 0)
		{
			TpTermKey key;

			cursor->next_ordinal = mid * TP_DICT_BLOCK_TERMS;
			dict_decode_next(cursor, NULL, NULL);
			key = tp_term_key_make(
					((uint16)cursor->key[0] << 8) | cursor->key[1],
					(char *)cursor->key + 2,
					cursor->key_length - 2);
			cmp = tp_term_key_compare(&key, probe);
		}
		if (cmp <= 0)
			left = mid + 1;
		else
			right = mid;
	}
	if (reader->header->num_terms > 0)
	{
		uint32 block = left == 0 ? 0 : left - 1;
		uint32 end	 = (uint32)
				Min((uint64)reader->header->num_terms,
					((uint64)block + 1) * TP_DICT_BLOCK_TERMS);

		dict_load_block(cursor, block, false);
		cursor->next_ordinal = block * TP_DICT_BLOCK_TERMS;
		while (cursor->next_ordinal < end)
		{
			TpDictEntry entry;
			TpTermKey	key;
			int			cmp;

			dict_decode_next(cursor, NULL, &entry);
			key = tp_term_key_make(
					((uint16)cursor->key[0] << 8) | cursor->key[1],
					(char *)cursor->key + 2,
					cursor->key_length - 2);
			cmp = tp_term_key_compare(&key, probe);
			if (result == reader->header->num_terms && cmp >= 0)
			{
				result	   = cursor->ordinal;
				*equal_out = cmp == 0;
				if (entry_out != NULL)
					*entry_out = entry;
			}
		}
		if (result == reader->header->num_terms)
		{
			result = end;
			/* Validate the separator that excludes the next block. */
			if (end < reader->header->num_terms)
			{
				dict_load_block(cursor, block + 1, true);
				cursor->next_ordinal = end;
				dict_decode_next(cursor, NULL, NULL);
			}
		}
	}
	tp_dict_cursor_close(cursor);
	return result;
}

TpDictEncoder *
tp_dict_encoder_create_replay(uint32 num_terms)
{
	uint64		   size = tp_dict_index_size(num_terms);
	TpDictEncoder *encoder;

	if (size > MaxAllocSize)
		ereport(ERROR,
				(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
				 errmsg("pg_textsearch: dictionary block index is too large"),
				 errhint("Build smaller segments.")));
	encoder			   = palloc0(sizeof(*encoder));
	encoder->context   = CurrentMemoryContext;
	encoder->index	   = palloc0(Max((Size)size, (Size)1));
	encoder->num_terms = num_terms;
	return encoder;
}

TpDictEncoder *
tp_dict_encoder_create(uint32 num_terms)
{
	TpDictEncoder *encoder = tp_dict_encoder_create_replay(num_terms);

	encoder->spool = BufFileCreateTemp(false);
	return encoder;
}

void
tp_dict_encoder_replay(TpDictEncoder *encoder, TpDictWrite write, void *arg)
{
	if (encoder->spool != NULL || encoder->replaying ||
		encoder->count != encoder->num_terms)
		elog(ERROR, "invalid dictionary encoder replay");
	write(arg, encoder->index, (Size)tp_dict_index_size(encoder->num_terms));
	encoder->expected_size	= encoder->data_size;
	encoder->expected_skips = encoder->skip_count;
	encoder->data_size = encoder->skip_count = 0;
	encoder->count = encoder->key_length = 0;
	if (encoder->key != NULL)
		pfree(encoder->key);
	encoder->key	   = NULL;
	encoder->write	   = write;
	encoder->write_arg = arg;
	encoder->replaying = true;
}

void
tp_dict_encoder_add(
		TpDictEncoder	*encoder,
		const TpTermKey *term,
		uint32			 doc_freq,
		uint32			 emitted_skip_entries)
{
	uint8 *key;
	uint8 *encoded;
	uint32 length = term->lexeme_len + 2;
	uint32 shared = 0;
	uint32 suffix;
	Size   bytes = 0;
	uint64 skips = tp_posting_block_count(doc_freq);

	Assert(skips == emitted_skip_entries);
	(void)emitted_skip_entries;
	if (encoder->count == encoder->num_terms ||
		term->lexeme_len > TP_MAX_TERM_LENGTH ||
		memchr(term->lexeme, '\0', term->lexeme_len) != NULL)
		elog(ERROR, "invalid dictionary encoder input");
	key		= MemoryContextAlloc(encoder->context, length);
	encoded = palloc(length + 15);
	key[0]	= (uint8)(term->field_id >> 8);
	key[1]	= (uint8)term->field_id;
	memcpy(key + 2, term->lexeme, term->lexeme_len);
	if (encoder->key_length != 0 &&
		dict_compare_bytes(encoder->key, encoder->key_length, key, length) >=
				0)
		elog(ERROR, "dictionary encoder keys are not strictly ordered");
	if (encoder->count % TP_DICT_BLOCK_TERMS != 0)
		while (shared < Min(length, encoder->key_length) &&
			   key[shared] == encoder->key[shared])
			shared++;
	suffix = length - shared;
	bytes += tp_varint_encode(shared, encoded + bytes);
	bytes += tp_varint_encode(suffix, encoded + bytes);
	memcpy(encoded + bytes, key + shared, suffix);
	bytes += suffix;
	bytes += tp_varint_encode(doc_freq, encoded + bytes);
	if (tp_dictionary_data_overflows(encoder->data_size, bytes) ||
		skips > (uint64)PG_UINT32_MAX - encoder->skip_count)
		ereport(ERROR,
				(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
				 errmsg("pg_textsearch: dictionary exceeds its uint32 limit"),
				 errhint("Build smaller segments.")));
	if (encoder->count % TP_DICT_BLOCK_TERMS == 0)
	{
		TpDictBlockIndexEntry *stored =
				&encoder->index[encoder->count / TP_DICT_BLOCK_TERMS];
		TpDictBlockIndexEntry  value;
		TpDictBlockIndexEntry *entry = &value;

		entry->data_offset		= (uint32)encoder->data_size;
		entry->first_skip_index = (uint32)encoder->skip_count;
		dict_abbreviate(entry->abbreviation, term);
		if (encoder->replaying)
		{
			if (memcmp(stored, entry, sizeof(*entry)) != 0)
				elog(ERROR, "dictionary encoder replay index mismatch");
		}
		else
			*stored = *entry;
	}
	if (encoder->spool != NULL)
		BufFileWrite(encoder->spool, encoded, bytes);
	else if (encoder->replaying)
		encoder->write(encoder->write_arg, encoded, bytes);
	pfree(encoded);
	encoder->data_size += bytes;
	encoder->skip_count += skips;
	encoder->count++;
	if (encoder->key != NULL)
		pfree(encoder->key);
	encoder->key		= key;
	encoder->key_length = length;
}

uint64
tp_dict_encoder_finish(TpDictEncoder *encoder, TpDictWrite write, void *arg)
{
	uint64 index_size = tp_dict_index_size(encoder->num_terms);
	uint64 remaining  = encoder->data_size;
	uint64 size		  = index_size + remaining;
	uint8  bytes[TP_DICT_READ_WINDOW];

	if (encoder->count != encoder->num_terms)
		elog(ERROR, "dictionary encoder term count mismatch");
	if (encoder->spool == NULL)
	{
		if (!encoder->replaying ||
			encoder->data_size != encoder->expected_size ||
			encoder->skip_count != encoder->expected_skips)
			elog(ERROR, "dictionary encoder replay totals mismatch");
	}
	else
	{
		if (index_size > 0)
			write(arg, encoder->index, (Size)index_size);
		if (BufFileSeek(encoder->spool, 0, 0, SEEK_SET) != 0)
			elog(ERROR, "could not rewind dictionary spool");
		while (remaining > 0)
		{
			Size amount = (Size)Min(remaining, (uint64)sizeof(bytes));

			if (BufFileRead(encoder->spool, bytes, amount) != amount)
				elog(ERROR, "could not read dictionary spool");
			write(arg, bytes, amount);
			remaining -= amount;
		}
		BufFileClose(encoder->spool);
	}
	pfree(encoder->index);
	if (encoder->key != NULL)
		pfree(encoder->key);
	pfree(encoder);
	return size;
}

static void
dict_validate_count(TpSegmentReader *reader)
{
	TpSegmentHeader *header = reader->header;
	uint32			 num_terms;

	if (reader->segment_version >= TP_SEGMENT_FORMAT_VERSION_6)
	{
		tp_dict_validate_layout(header);
		return;
	}
	if (header->dictionary_offset == 0 && header->num_terms == 0)
		return;
	tp_segment_read(
			reader, header->dictionary_offset, &num_terms, sizeof(num_terms));
	if (num_terms != header->num_terms)
		ereport(ERROR,
				(errcode(ERRCODE_INDEX_CORRUPTED),
				 errmsg("corrupt segment: dictionary term count %u "
						"does not match segment term count %u",
						num_terms,
						header->num_terms)));
}

static void
dict_check_ordinal(TpSegmentReader *reader, uint32 ordinal, bool allow_end)
{
	if (ordinal > reader->header->num_terms ||
		(!allow_end && ordinal == reader->header->num_terms))
		ereport(ERROR,
				(errcode(ERRCODE_INDEX_CORRUPTED),
				 errmsg("corrupt segment: dictionary ordinal %u exceeds "
						"term count %u",
						ordinal,
						reader->header->num_terms)));
}

int
tp_term_key_compare(const TpTermKey *left, const TpTermKey *right)
{
	int cmp = pg_cmp_u16(left->field_id, right->field_id);

	if (cmp == 0)
		cmp =
				memcmp(left->lexeme,
					   right->lexeme,
					   Min(left->lexeme_len, right->lexeme_len));
	return cmp != 0 ? cmp : pg_cmp_u32(left->lexeme_len, right->lexeme_len);
}

static void
tp_validate_string_pool_bounds(
		TpSegmentHeader *header,
		uint32			 string_offset_value,
		uint32			 term_length)
{
	uint64 string_pool_size;
	uint64 required_size;

	if (header->entries_offset < header->strings_offset)
		ereport(ERROR,
				(errcode(ERRCODE_INDEX_CORRUPTED),
				 errmsg("corrupt segment: string pool offsets are reversed")));

	string_pool_size = header->entries_offset - header->strings_offset;
	required_size	 = sizeof(TpStringEntry) + sizeof(uint32);

	if ((uint64)string_offset_value > string_pool_size ||
		required_size > string_pool_size - (uint64)string_offset_value)
		ereport(ERROR,
				(errcode(ERRCODE_INDEX_CORRUPTED),
				 errmsg("corrupt segment: string entry at offset %u exceeds "
						"the declared string pool",
						string_offset_value)));

	required_size += term_length;
	if (required_size > string_pool_size - (uint64)string_offset_value)
		ereport(ERROR,
				(errcode(ERRCODE_INDEX_CORRUPTED),
				 errmsg("corrupt segment: term text at offset %u exceeds the "
						"declared string pool",
						string_offset_value)));
}

/*
 * Free dictionary's term keys.
 *
 * Phase 4: the ctids/freqs arrays are owned by the source's memory
 * context (e.g. chain_source's private mcxt) and are dropped when
 * that context is reset.  We only free the per-entry palloc'd
 * lexeme and the array itself.
 */
void
tp_free_dictionary(TermInfo *terms, uint32 num_terms)
{
	uint32 i;

	if (!terms)
		return;

	for (i = 0; i < num_terms; i++)
	{
		if (terms[i].key.lexeme)
			pfree((char *)terms[i].key.lexeme);
	}

	pfree(terms);
}

void
tp_segment_check_field_id(TpSegmentHeader *header, TpFieldId field_id)
{
	if (field_id >= header->field_count)
		tp_segment_error_corrupted(psprintf(
				"requested field ID %u exceeds field count %u",
				field_id,
				header->field_count));
}

/* Released V3-V5 string pools have one implicit field. */
static char *
dict_key_at_offset(
		TpSegmentReader *reader,
		uint32			 string_offset_value,
		TpTermKey		*key_out)
{
	TpSegmentHeader *header = reader->header;
	uint64			 string_offset;
	uint32			 length;
	char			*term;

	string_offset = header->strings_offset + string_offset_value;

	tp_validate_string_pool_bounds(header, string_offset_value, 0);
	tp_segment_read(reader, string_offset, &length, sizeof(length));
	tp_validate_string_pool_bounds(header, string_offset_value, length);
	string_offset += sizeof(length);

	if (length > TP_MAX_TERM_LENGTH)
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("corrupt segment: term length %u exceeds "
						"maximum",
						length)));

	term = palloc(length + 1);
	tp_segment_read(reader, string_offset, term, length);
	term[length] = '\0';
	if (key_out != NULL)
		*key_out = tp_term_key_make(0, term, length);

	return term;
}

static char *
dict_key_at(TpSegmentReader *reader, uint32 ordinal, TpTermKey *key_out)
{
	uint32 offset;

	tp_segment_read(
			reader,
			reader->header->dictionary_offset + sizeof(uint32) +
					(uint64)ordinal * sizeof(uint32),
			&offset,
			sizeof(offset));
	return dict_key_at_offset(reader, offset, key_out);
}

static void
dict_read_at(
		TpSegmentReader *reader,
		uint32			 ordinal,
		TpTermKey		*key_out,
		TpDictEntry		*entry_out)
{
	uint32 start = ordinal - ordinal % TP_DICT_BLOCK_TERMS;
	uint32 end	 = (uint32)
			Min((uint64)reader->header->num_terms,
				(uint64)start + TP_DICT_BLOCK_TERMS);
	TpDictCursor *cursor = tp_dict_cursor_open(reader, start);

	while (cursor->next_ordinal < end)
	{
		bool target = cursor->next_ordinal == ordinal;

		dict_decode_next(
				cursor, target ? key_out : NULL, target ? entry_out : NULL);
	}
	tp_dict_cursor_close(cursor);
}

char *
tp_dict_key_at(TpSegmentReader *reader, uint32 ordinal, TpTermKey *key_out)
{
	dict_validate_count(reader);
	dict_check_ordinal(reader, ordinal, false);
	if (reader->segment_version >= TP_SEGMENT_FORMAT_VERSION_6)
	{
		dict_read_at(reader, ordinal, key_out, NULL);
		return (char *)key_out->lexeme;
	}
	return dict_key_at(reader, ordinal, key_out);
}

void
tp_dict_entry_at(
		TpSegmentReader *reader, uint32 ordinal, TpDictEntry *entry_out)
{
	dict_validate_count(reader);
	dict_check_ordinal(reader, ordinal, false);
	if (reader->segment_version >= TP_SEGMENT_FORMAT_VERSION_6)
	{
		dict_read_at(reader, ordinal, NULL, entry_out);
		return;
	}
	tp_segment_read_dict_entry(reader, reader->header, ordinal, entry_out);
}

uint32
tp_dict_lower_bound(
		TpSegmentReader *reader,
		TpFieldId		 field_id,
		const char		*lexeme,
		uint32			 lexeme_len)
{
	uint32	  left	= 0;
	uint32	  right = reader->header->num_terms;
	TpTermKey probe = tp_term_key_make(field_id, lexeme, lexeme_len);

	dict_validate_count(reader);
	tp_segment_check_field_id(reader->header, field_id);
	if (reader->segment_version >= TP_SEGMENT_FORMAT_VERSION_6)
	{
		bool equal;

		return dict_find(reader, &probe, &equal, NULL);
	}
	while (left < right)
	{
		uint32	  mid = left + (right - left) / 2;
		TpTermKey key;
		int		  cmp;

		dict_key_at(reader, mid, &key);
		cmp = tp_term_key_compare(&key, &probe);
		pfree((char *)key.lexeme);
		if (cmp < 0)
			left = mid + 1;
		else
			right = mid;
	}
	return left;
}

bool
tp_dict_lookup(
		TpSegmentReader *reader,
		TpFieldId		 field_id,
		const char		*lexeme,
		uint32			 lexeme_len,
		uint32			*ordinal_out,
		TpDictEntry		*entry_out)
{
	TpTermKey probe = tp_term_key_make(field_id, lexeme, lexeme_len);
	TpTermKey key;
	bool	  found;
	uint32	  ordinal;

	if (reader->segment_version >= TP_SEGMENT_FORMAT_VERSION_6)
	{
		dict_validate_count(reader);
		tp_segment_check_field_id(reader->header, field_id);
		ordinal = dict_find(reader, &probe, &found, entry_out);
		if (found && ordinal_out != NULL)
			*ordinal_out = ordinal;
		return found;
	}
	ordinal = tp_dict_lower_bound(reader, field_id, lexeme, lexeme_len);

	if (ordinal == reader->header->num_terms)
		return false;
	tp_dict_key_at(reader, ordinal, &key);
	found = tp_term_key_compare(&key, &probe) == 0;
	pfree((char *)key.lexeme);
	if (found)
	{
		if (ordinal_out != NULL)
			*ordinal_out = ordinal;
		if (entry_out != NULL)
			tp_dict_entry_at(reader, ordinal, entry_out);
	}
	return found;
}

TpDictCursor *
tp_dict_cursor_open(TpSegmentReader *reader, uint32 absolute_ordinal)
{
	TpDictCursor *cursor;

	dict_validate_count(reader);
	dict_check_ordinal(reader, absolute_ordinal, true);
	cursor = palloc(sizeof(*cursor));
	memset(cursor, 0, offsetof(TpDictCursor, window));
	cursor->reader		 = reader;
	cursor->context		 = CurrentMemoryContext;
	cursor->ordinal		 = absolute_ordinal;
	cursor->next_ordinal = absolute_ordinal;
	if (reader->segment_version >= TP_SEGMENT_FORMAT_VERSION_6 &&
		absolute_ordinal != reader->header->num_terms)
	{
		uint32 block = absolute_ordinal / TP_DICT_BLOCK_TERMS;

		cursor->next_ordinal = block * TP_DICT_BLOCK_TERMS;
		while (cursor->next_ordinal < absolute_ordinal)
			dict_decode_next(cursor, NULL, NULL);
		cursor->ordinal = absolute_ordinal;
	}
	return cursor;
}

bool
tp_dict_cursor_next(
		TpDictCursor *cursor, TpTermKey *key_out, TpDictEntry *entry_out)
{
	uint32 ordinal = cursor->next_ordinal;

	if (cursor->reader->segment_version >= TP_SEGMENT_FORMAT_VERSION_6)
		return dict_decode_next(cursor, key_out, entry_out);
	if (ordinal == cursor->reader->header->num_terms)
		return false;
	if (ordinal < cursor->offsets_start ||
		ordinal - cursor->offsets_start >= cursor->offsets_count)
	{
		cursor->offsets_start = ordinal;
		cursor->offsets_count =
				Min(TP_DICT_OFFSETS_WINDOW,
					cursor->reader->header->num_terms - ordinal);
		tp_segment_read(
				cursor->reader,
				cursor->reader->header->dictionary_offset + sizeof(uint32) +
						(uint64)ordinal * sizeof(uint32),
				cursor->window.offsets,
				(Size)cursor->offsets_count * sizeof(uint32));
	}
	dict_key_at_offset(
			cursor->reader,
			cursor->window.offsets[ordinal - cursor->offsets_start],
			key_out);
	if (entry_out != NULL)
		tp_dict_entry_at(cursor->reader, ordinal, entry_out);
	cursor->ordinal = ordinal;
	cursor->next_ordinal++;
	return true;
}

uint32
tp_dict_cursor_ordinal(TpDictCursor *cursor)
{
	return cursor->ordinal;
}

void
tp_dict_cursor_close(TpDictCursor *cursor)
{
	if (cursor->key != NULL)
		pfree(cursor->key);
	if (cursor->scratch != NULL)
		pfree(cursor->scratch);
	pfree(cursor);
}

void
tp_dict_measure(TpSegmentReader *reader, TpDictSize *size)
{
	TpDictCursor *cursor = tp_dict_cursor_open(reader, 0);

	Assert(reader->segment_version >= TP_SEGMENT_FORMAT_VERSION_6);
	while (dict_decode_next(cursor, NULL, NULL))
		CHECK_FOR_INTERRUPTS();
	size->index_bytes		 = tp_dict_index_size(reader->header->num_terms);
	size->text_bytes		 = cursor->text_bytes;
	size->field_prefix_bytes = cursor->field_prefix_bytes;
	size->metadata_bytes	 = cursor->metadata_bytes;
	tp_dict_cursor_close(cursor);
}
