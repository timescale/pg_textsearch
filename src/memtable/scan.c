/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * scan.c - Memtable scan operations
 *
 * This module provides the search interface for scanning the memtable
 * (and segments) during index scans.
 */
#include <postgres.h>

#include <access/relscan.h>
#include <utils/memutils.h>

#include "access/boolean.h"
#include "index/fields.h"
#include "index/limit.h"
#include "index/metapage.h"
#include "index/state.h"
#include "memtable/scan.h"
#include "scoring/bm25.h"
#include "scoring/bmw.h"
#include "types/vector.h"

/*
 * Search the memtable (and segments) for documents matching the query vector.
 * Returns true on success (results stored in scan opaque), false on failure.
 *
 * This is the main entry point called from am/scan.c during tp_gettuple.
 */
bool
tp_memtable_search(
		IndexScanDesc	   scan,
		TpLocalIndexState *index_state,
		TpVector		  *query_vector)
{
	TpScanOpaque  so = (TpScanOpaque)scan->opaque;
	int			  max_results;
	int			  result_count = 0;
	MemoryContext oldcontext;
	TpBMWFilter	 *filter = NULL;

	/* Extract terms and frequencies from query vector */
	char		 **query_terms;
	int32		  *query_frequencies;
	TpVectorEntry *entries_ptr;
	int			   entry_count;
	char		  *ptr;

	if (!so)
		return false;

	/* Use limit from scan state, fallback to GUC parameter */
	if (so->limit > 0)
		max_results = so->limit;
	else
		max_results = tp_default_limit;

	if ((Size)max_results > MaxAllocSize / sizeof(ItemPointerData))
		ereport(ERROR,
				(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
				 errmsg("BM25 result batch is too large")));

	entry_count = query_vector->entry_count;
	if (entry_count > TP_MAX_QUERY_TERMS)
		ereport(ERROR,
				(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
				 errmsg("BM25 queries support at most %d distinct field-term "
						"pairs",
						TP_MAX_QUERY_TERMS)));
	query_terms		  = palloc(entry_count * sizeof(char *));
	query_frequencies = palloc(entry_count * sizeof(int32));
	entries_ptr		  = TPVECTOR_ENTRIES_PTR(query_vector);

	/* Parse the query vector entries */
	ptr = (char *)entries_ptr;
	for (int i = 0; i < entry_count; i++)
	{
		TpVectorEntry	 *entry = (TpVectorEntry *)ptr;
		TpVectorEntryView v;
		char			 *term_str;

		ptr = (char *)tpvector_entry_decode_advance(entry, &v);

		term_str = palloc(v.lexeme_len + 1);
		memcpy(term_str, v.lexeme, v.lexeme_len);
		term_str[v.lexeme_len] = '\0';

		query_terms[i]		 = term_str;
		query_frequencies[i] = (int32)v.frequency;
	}

	Assert(so->zero_tail == NULL);
	if (scan->numberOfKeys > 0)
	{
		MemoryContextReset(so->boolean_context);
		oldcontext = MemoryContextSwitchTo(so->boolean_context);
		filter	   = tp_ranked_boolean_filter_create(
				so->boolean_query,
				(const char *const *)query_terms,
				entry_count,
				so->boolean_field_id,
				tp_index_field_count(scan->indexRelation),
				&so->boolean_recheck);
		MemoryContextSwitchTo(oldcontext);
	}

	/* Allocate result arrays in scan context */
	oldcontext		  = MemoryContextSwitchTo(so->scan_context);
	so->result_ctids  = palloc(max_results * sizeof(ItemPointerData));
	so->result_scores = palloc(max_results * sizeof(float4));
	/* Initialize to invalid TIDs for safety */
	memset(so->result_ctids, 0, max_results * sizeof(ItemPointerData));
	MemoryContextSwitchTo(oldcontext);

	Assert(index_state != NULL);
	Assert(query_terms != NULL);
	Assert(query_frequencies != NULL);
	Assert(so->result_ctids != NULL);

	/* Score documents using the unified scoring function */
	result_count = tp_score_documents(
			index_state,
			scan->indexRelation,
			query_terms,
			query_frequencies,
			entry_count,
			max_results,
			so->result_ctids,
			so->result_scores,
			filter,
			&so->zero_tail);

	/* The zero-score tail still needs the filter in boolean_context. */
	if (so->zero_tail == NULL)
		MemoryContextReset(so->boolean_context);

	so->result_count	 = result_count;
	so->current_pos		 = 0;
	so->max_results_used = max_results;

	/* Free the query terms array and individual term strings */
	for (int i = 0; i < entry_count; i++)
		pfree(query_terms[i]);

	pfree(query_terms);
	pfree(query_frequencies);

	return result_count > 0 || so->zero_tail != NULL;
}
