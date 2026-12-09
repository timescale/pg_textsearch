/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * dictionary.c - Term dictionary for disk segments
 */
#include <postgres.h>

#include <string.h>
#include <utils/memutils.h>

#include "constants.h"
#include "segment/dictionary.h"
#include "segment/io.h"

int
tp_term_key_compare(const TpTermKey *left, const TpTermKey *right)
{
	int cmp;

	if (left->field_id < right->field_id)
		return -1;
	if (left->field_id > right->field_id)
		return 1;

	cmp =
			memcmp(left->lexeme,
				   right->lexeme,
				   Min(left->lexeme_len, right->lexeme_len));
	if (cmp != 0)
		return cmp;
	if (left->lexeme_len < right->lexeme_len)
		return -1;
	if (left->lexeme_len > right->lexeme_len)
		return 1;
	return 0;
}

static void
tp_validate_string_pool_bounds(
		TpSegmentHeader *header,
		uint32			 string_offset_value,
		uint32			 fixed_prefix_size,
		uint32			 term_length)
{
	uint64 string_pool_size;
	uint64 required_size;

	if (header->entries_offset < header->strings_offset)
		ereport(ERROR,
				(errcode(ERRCODE_INDEX_CORRUPTED),
				 errmsg("corrupt segment: string pool offsets are reversed")));

	string_pool_size = header->entries_offset - header->strings_offset;
	required_size	 = fixed_prefix_size + sizeof(uint32);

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

/*
 * Read a term key from a segment's string pool at a given dictionary index.
 * Returns a palloc'd string that must be freed by the caller.
 */
char *
tp_segment_read_term_key_at_index(
		TpSegmentReader *reader,
		TpSegmentHeader *header,
		uint32			*string_offsets,
		uint32			 index,
		TpTermKey		*key_out)
{
	uint32 string_offset_value;
	uint64 string_offset;
	uint32 length;
	char  *term;
	bool   v6	  = reader->segment_version >= TP_SEGMENT_FORMAT_VERSION_6;
	uint32 prefix = v6 ? sizeof(TpStringEntryV6) : sizeof(TpStringEntry);

	Assert(key_out != NULL);

	if (string_offsets != NULL)
		string_offset_value = string_offsets[index];
	else
		tp_segment_read(
				reader,
				header->dictionary_offset + sizeof(uint32) +
						(uint64)index * sizeof(uint32),
				&string_offset_value,
				sizeof(string_offset_value));
	string_offset = header->strings_offset + string_offset_value;

	tp_validate_string_pool_bounds(header, string_offset_value, prefix, 0);
	if (v6)
	{
		TpStringEntryV6 string_entry;

		tp_segment_read(
				reader, string_offset, &string_entry, sizeof(string_entry));
		if (string_entry.field_id >= header->field_count)
			ereport(ERROR,
					(errcode(ERRCODE_INDEX_CORRUPTED),
					 errmsg("corrupt segment: term field ID %u exceeds "
							"field count %u",
							string_entry.field_id,
							header->field_count)));
		key_out->field_id = string_entry.field_id;
		length			  = string_entry.length;
	}
	else
	{
		TpStringEntry string_entry;

		tp_segment_read(
				reader, string_offset, &string_entry, sizeof(string_entry));
		key_out->field_id = 0;
		length			  = string_entry.length;
	}
	tp_validate_string_pool_bounds(
			header, string_offset_value, prefix, length);
	string_offset += prefix;

	key_out->_padding = 0;

	if (length > TP_MAX_TERM_LENGTH)
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("corrupt segment: term length %u exceeds "
						"maximum",
						length)));

	term = palloc(length + 1);
	tp_segment_read(reader, string_offset, term, length);
	term[length]		= '\0';
	key_out->lexeme		= term;
	key_out->lexeme_len = length;

	return term;
}

/*
 * Read a term string from a segment's string pool at a given dictionary
 * index. Returns a palloc'd string that must be freed by the caller.
 */
char *
tp_segment_read_term_at_index(
		TpSegmentReader *reader,
		TpSegmentHeader *header,
		uint32			*string_offsets,
		uint32			 index)
{
	TpTermKey key;

	return tp_segment_read_term_key_at_index(
			reader, header, string_offsets, index, &key);
}

bool
tp_segment_lookup_term(
		TpSegmentReader *reader,
		TpSegmentHeader *header,
		TpFieldId		 field_id,
		const char		*term,
		uint32			*index_out,
		TpDictEntry		*entry_out)
{
	TpDictionary dict_header;
	int			 left;
	int			 right;
	TpTermKey	 probe;

	if (header->num_terms == 0 || header->dictionary_offset == 0)
		return false;

	tp_segment_read(
			reader,
			header->dictionary_offset,
			&dict_header,
			sizeof(dict_header.num_terms));

	if (dict_header.num_terms != header->num_terms)
		ereport(ERROR,
				(errcode(ERRCODE_INDEX_CORRUPTED),
				 errmsg("corrupt segment: dictionary term count %u "
						"does not match segment term count %u",
						dict_header.num_terms,
						header->num_terms)));

	if (field_id >= header->field_count)
		ereport(ERROR,
				(errcode(ERRCODE_INDEX_CORRUPTED),
				 errmsg("corrupt segment: requested field ID %u exceeds "
						"field count %u",
						field_id,
						header->field_count)));

	probe = tp_term_key_make(field_id, term, (uint32)strlen(term));
	left  = 0;
	right = dict_header.num_terms - 1;

	while (left <= right)
	{
		int		  mid = left + (right - left) / 2;
		TpTermKey key;
		int		  cmp;

		tp_segment_read_term_key_at_index(reader, header, NULL, mid, &key);
		cmp = tp_term_key_compare(&probe, &key);
		pfree((char *)key.lexeme);

		if (cmp == 0)
		{
			if (index_out != NULL)
				*index_out = mid;
			if (entry_out != NULL)
				tp_segment_read_dict_entry(reader, header, mid, entry_out);
			return true;
		}
		else if (cmp < 0)
			right = mid - 1;
		else
			left = mid + 1;
	}

	return false;
}
