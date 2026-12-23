/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * source.c - Common helpers for data source interface
 */
#include <postgres.h>

#include <utils/memutils.h>

#include "index/source.h"

const TpFieldStats *
tp_source_get_field_stats(TpDataSource *source, TpFieldId field_id)
{
	if (field_id >= source->field_count)
		return NULL;
	return &source->field_stats[field_id];
}

static bool
tp_source_test_count_document(ItemPointer ctid, void *arg)
{
	int32 *count = (int32 *)arg;

	(void)ctid;
	(*count)++;
	return true;
}

char *
tp_source_test_summary(TpDataSource *source, const char *case_name)
{
	if (strcmp(case_name, "documents") == 0)
	{
		int32 docs = 0;

		tp_source_foreach_document(
				source, tp_source_test_count_document, &docs);
		return psprintf(
				"OK:docs=%d,total_docs=%d,total_len=" INT64_FORMAT,
				docs,
				source->total_docs,
				source->total_len);
	}
	if (strncmp(case_name, "term:", 5) == 0)
	{
		char		  *end;
		unsigned long  field_value;
		const char	  *term;
		TpPostingData *postings;
		uint32		   doc_freq;
		int64		   total_frequency = 0;

		field_value = strtoul(case_name + 5, &end, 10);
		if (end == case_name + 5 || *end != ':' ||
			field_value >= source->field_count)
			return psprintf("FAIL: invalid term case '%s'", case_name);
		term = end + 1;
		postings =
				tp_source_get_postings(source, (TpFieldId)field_value, term);
		doc_freq =
				tp_source_get_doc_freq(source, (TpFieldId)field_value, term);
		if (postings == NULL)
			return psprintf("MISS:df=%u", doc_freq);
		for (int i = 0; i < postings->count; i++)
			total_frequency += postings->frequencies[i];
		{
			char *result = psprintf(
					"OK:df=%u,count=%d,tf=" INT64_FORMAT,
					doc_freq,
					postings->count,
					total_frequency);

			tp_source_free_postings(source, postings);
			return result;
		}
	}
	if (strncmp(case_name, "field:", 6) == 0)
	{
		char			   *end;
		unsigned long		field_value;
		const TpFieldStats *stats;

		field_value = strtoul(case_name + 6, &end, 10);
		if (end == case_name + 6 || *end != '\0' ||
			field_value >= source->field_count)
			return psprintf("FAIL: invalid field case '%s'", case_name);
		stats = tp_source_get_field_stats(source, (TpFieldId)field_value);
		if (stats == NULL)
			return psprintf("FAIL: missing field stats %lu", field_value);

		return psprintf(
				"OK:populated=" UINT64_FORMAT ",tokens=" UINT64_FORMAT,
				stats->populated_docs,
				stats->total_tokens);
	}
	if (strncmp(case_name, "norm:", 5) == 0)
	{
		char		   *field_end;
		char		   *block_end;
		char		   *offset_end;
		unsigned long	field_value;
		unsigned long	block_value;
		unsigned long	offset_value;
		ItemPointerData ctid;

		field_value = strtoul(case_name + 5, &field_end, 10);
		if (field_end == case_name + 5 || *field_end != ':' ||
			field_value >= source->field_count)
			return psprintf("FAIL: invalid norm case '%s'", case_name);
		block_value = strtoul(field_end + 1, &block_end, 10);
		if (block_end == field_end + 1 || *block_end != ':')
			return psprintf("FAIL: invalid norm case '%s'", case_name);
		offset_value = strtoul(block_end + 1, &offset_end, 10);
		if (offset_end == block_end + 1 || *offset_end != '\0' ||
			block_value > MaxBlockNumber || offset_value > MaxOffsetNumber)
			return psprintf("FAIL: invalid norm case '%s'", case_name);
		ItemPointerSet(
				&ctid, (BlockNumber)block_value, (OffsetNumber)offset_value);
		return psprintf(
				"OK:len=%d",
				tp_source_get_doc_length(
						source, (TpFieldId)field_value, &ctid));
	}

	return NULL;
}

/*
 * Allocate posting data with given capacity.
 * Arrays are allocated but not initialized.
 */
TpPostingData *
tp_alloc_posting_data(int32 capacity)
{
	TpPostingData *data;

	data		= (TpPostingData *)palloc(sizeof(TpPostingData));
	data->ctids = (ItemPointerData *)palloc(
			capacity * sizeof(ItemPointerData));
	data->frequencies = (int32 *)palloc(capacity * sizeof(int32));
	data->count		  = 0;
	data->doc_freq	  = 0;

	return data;
}

/*
 * Free posting data allocated by tp_alloc_posting_data().
 */
void
tp_free_posting_data(TpPostingData *data)
{
	if (data)
	{
		if (data->ctids)
			pfree(data->ctids);
		if (data->frequencies)
			pfree(data->frequencies);
		pfree(data);
	}
}
