/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * score.c - BM25 scoring operators and document ranking
 */
#include <postgres.h>

#include <access/genam.h>
#include <funcapi.h>
#include <math.h>
#include <miscadmin.h>
#include <storage/itemptr.h>
#include <utils/builtins.h>
#include <utils/fmgrprotos.h>
#include <utils/hsearch.h>
#include <utils/memutils.h>
#include <utils/tuplestore.h>

#include "constants.h"
#include "debug/injection.h"
#include "index/metapage.h"
#include "index/resolve.h"
#include "index/source.h"
#include "index/state.h"
#include "memtable/cache_source.h"
#include "memtable/chain_source.h"
#include "scoring/bm25.h"
#include "scoring/bmw.h"
#include "scoring/snapshot.h"
#include "segment/alive_bitset.h"
#include "segment/fieldnorm.h"
#include "segment/graph_snapshot.h"
#include "segment/io.h"
#include "segment/segment.h"
#include "types/query.h"

/*
 * Centralized IDF calculation (basic version)
 * Calculates IDF using BM25 formula: log(1 + (N - df + 0.5) / (df + 0.5))
 * This formula ensures IDF is always non-negative since log(1 + x) >= 0
 * for all x >= 0.
 */
float4
tp_calculate_idf(int32 doc_freq, int32 total_docs)
{
	double idf_numerator   = (double)(total_docs - doc_freq + 0.5);
	double idf_denominator = (double)(doc_freq + 0.5);
	double idf_ratio	   = idf_numerator / idf_denominator;
	return (float4)log(1.0 + idf_ratio);
}

/*
 * Get unified doc_freq for a field-qualified term (memtable + all
 * segments).  Returns 0 if the (field, term) key is not found in any
 * source.
 *
 * Per issue #374: `memtable_src` is a (possibly NULL) chain
 * source; we read the per-term doc_freq via the source op without
 * materializing the full posting list (which would be O(count) and
 * is wasteful for IDF lookup).
 */
static uint32
tp_get_unified_doc_freq(
		TpDataSource				 *memtable_src,
		Relation					  index,
		TpFieldId					  field_id,
		const char					 *term,
		const TpSegmentGraphSnapshot *snapshot)
{
	uint32 doc_freq = 0;

	/* Get doc_freq from memtable chain source */
	if (memtable_src != NULL)
		doc_freq = tp_source_get_doc_freq(memtable_src, field_id, term);

	doc_freq += tp_segment_roots_get_doc_freq(
			index, snapshot->roots, snapshot->root_count, field_id, term);

	return doc_freq;
}

/*
 * Batch get unified doc_freq for multiple terms of one field (memtable +
 * all segments).  Much faster than calling tp_get_unified_doc_freq in a
 * loop because it opens each segment only once instead of once per term.
 *
 * Per issue #374: `memtable_src` is a (possibly NULL) chain
 * source; we read each term's doc_freq via the source op without
 * materializing posting lists.
 */
void
tp_batch_get_unified_doc_freq(
		TpDataSource				 *memtable_src,
		Relation					  index,
		TpFieldId					  field_id,
		char						**terms,
		int							  term_count,
		const TpSegmentGraphSnapshot *snapshot,
		uint32						 *doc_freqs)
{
	int i;

	/* Initialize doc_freqs with memtable counts */
	for (i = 0; i < term_count; i++)
	{
		doc_freqs[i] = 0;
		if (memtable_src != NULL)
			doc_freqs[i] =
					tp_source_get_doc_freq(memtable_src, field_id, terms[i]);
	}

	tp_batch_get_segment_roots_doc_freq(
			index,
			snapshot->roots,
			snapshot->root_count,
			field_id,
			terms,
			term_count,
			doc_freqs);
}

/*
 * Corpus statistics a field's BM25 length normalization divides by.
 *
 * A single-key index keeps the dense scalar totals every release before
 * multi-field indexes used: all indexed documents, including empty and
 * stopword-only ones, count toward the average, so legacy and
 * bm25_field(1, ...) queries score exactly as before.  Multi-key indexes
 * use sparse per-field counters instead: a document only counts toward a
 * field once it emitted at least one token for that field, so NULL, empty
 * and stopword-only values never shorten that field's average.
 *
 * A field with no counted document gets average zero, which makes every
 * contribution zero.
 */
void
tp_collect_field_stats(
		const TpIndexMetaPageData *metap,
		TpDataSource			  *memtable_src,
		TpFieldId				   field_id,
		float4					  *avg_doc_len)
{
	uint64 populated_docs;
	uint64 total_tokens;

	Assert(field_id < metap->field_count);

	if (metap->field_count == 1)
	{
		populated_docs = metap->total_docs;
		total_tokens   = metap->total_len;
		if (memtable_src != NULL)
		{
			populated_docs += (uint64)memtable_src->total_docs;
			total_tokens += (uint64)memtable_src->total_len;
		}
	}
	else
	{
		const TpFieldStats *field_stats =
				memtable_src != NULL
						? tp_source_get_field_stats(memtable_src, field_id)
						: NULL;

		populated_docs = metap->field_stats[field_id].populated_docs;
		total_tokens   = metap->field_stats[field_id].total_tokens;
		if (field_stats != NULL)
		{
			populated_docs += field_stats->populated_docs;
			total_tokens += field_stats->total_tokens;
		}
	}

	if (populated_docs == 0)
	{
		*avg_doc_len = 0.0f;
		return;
	}

	*avg_doc_len = (float4)((double)total_tokens / (double)populated_docs);
}

/*
 * Score documents using BM25 algorithm
 * Returns number of documents scored
 */
int
tp_score_documents(
		TpLocalIndexState *local_state,
		Relation		   index_relation,
		char			 **query_terms,
		int32			  *query_frequencies,
		int				   query_term_count,
		int				   max_results,
		ItemPointer		   result_ctids,
		float4			 **result_scores,
		TpBMWFilter		  *filter,
		TpZeroTail		 **zero_tail)
{
	float4					avg_doc_len;
	int32					total_docs;
	float4					k1;
	float4					b;
	TpSegmentGraphSnapshot *snapshot;
	TpDataSource		   *memtable_src = NULL;
	int						i;
	int						result_count = 0;
	TpScoringSnapshot	   *scoring;
	const char *const	   *source_terms = (const char *const *)query_terms;
	int						source_term_count = query_term_count;

	/* Basic sanity checks */
	Assert(local_state != NULL);
	Assert(query_terms != NULL);
	Assert(result_ctids != NULL);
	Assert(result_scores != NULL);
	Assert(zero_tail != NULL);

	*zero_tail = NULL;
	if ((query_term_count <= 0 && filter == NULL) || max_results <= 0)
		return 0;

	if (!local_state->shared)
	{
		elog(ERROR, "tp_score_documents: shared state is NULL!");
		return 0;
	}

	/*
	 * Project filter terms too: a bounded chain source otherwise knows only
	 * ranking terms.  Corpus statistics and IDF still use the original query.
	 */
	if (filter != NULL && filter->term_count > 0)
	{
		const char **terms = palloc(
				(query_term_count + filter->term_count) * sizeof(char *));

		memcpy(terms, query_terms, query_term_count * sizeof(char *));
		memcpy(terms + query_term_count,
			   filter->terms,
			   filter->term_count * sizeof(char *));
		source_terms = terms;
		source_term_count += filter->term_count;
	}

	scoring = tp_scoring_snapshot_get(
			index_relation, source_terms, source_term_count, &memtable_src);
	snapshot = scoring->graph;
	if (memtable_src == NULL)
		memtable_src = tp_memtable_source_create_for_snapshot(
				local_state,
				index_relation,
				&snapshot->memtable,
				scoring->recovery,
				source_terms,
				source_term_count);
	if (source_terms != (const char *const *)query_terms)
		pfree((void *)source_terms);
	TP_INJECTION_POINT(TP_INJECTION_SCORING_SOURCE);
	k1			= snapshot->metapage.k1;
	b			= snapshot->metapage.b;
	total_docs	= scoring->total_docs;
	avg_doc_len = scoring->avg_doc_len;

	if (total_docs <= 0 || (avg_doc_len <= 0.0f && filter == NULL))
	{
		if (memtable_src != NULL)
			tp_source_close(memtable_src);
		return 0;
	}
	if (avg_doc_len <= 0.0f)
		avg_doc_len = 1.0f;

	/*
	 * BMW fast path for single-term queries.
	 * Uses Block-Max WAND to skip blocks that can't contribute to top-k.
	 */
	if (query_term_count == 1)
	{
		const char *term = query_terms[0];
		uint32		doc_freq;
		float4		idf;
		float4	   *scores;
		TpBMWStats	stats;

		/* Get unified doc_freq across memtable and segments */
		doc_freq = tp_get_unified_doc_freq(
				memtable_src, index_relation, 0, term, snapshot);
		if (doc_freq == 0 && filter == NULL)
		{
			if (memtable_src != NULL)
				tp_source_close(memtable_src);
			return 0;
		}

		/* Calculate IDF */
		idf = doc_freq > 0 ? tp_calculate_idf(doc_freq, total_docs) : 0.0f;
		if (query_frequencies != NULL)
			idf *= query_frequencies[0];

		/* Allocate scores array */
		scores = (float4 *)palloc(max_results * sizeof(float4));

		/* Run BMW scoring */
		result_count = tp_score_single_term_bmw(
				local_state,
				index_relation,
				snapshot,
				memtable_src,
				term,
				idf,
				k1,
				b,
				avg_doc_len,
				max_results,
				result_ctids,
				scores,
				&stats,
				filter);

		/* Log BMW stats if enabled */
		if (tp_log_bmw_stats)
		{
			elog(LOG,
				 "BMW stats: memtable=%lu docs, segments=%lu docs "
				 "(blocks: %lu scanned, %lu skipped, %.1f%% skip), "
				 "seeks=%lu, results=%lu",
				 (unsigned long)stats.memtable_docs,
				 (unsigned long)stats.segment_docs_scored,
				 (unsigned long)stats.blocks_scanned,
				 (unsigned long)stats.blocks_skipped,
				 (stats.blocks_scanned + stats.blocks_skipped) > 0
						 ? 100.0 * stats.blocks_skipped /
								   (stats.blocks_scanned +
									stats.blocks_skipped)
						 : 0.0,
				 (unsigned long)stats.seeks_performed,
				 (unsigned long)stats.docs_in_results);
		}

		*result_scores = scores;
		if (result_count < max_results)
			*zero_tail = tp_zero_tail_create(
					index_relation,
					snapshot,
					memtable_src,
					filter,
					result_ctids,
					result_count);
		if (memtable_src != NULL)
			tp_source_close(memtable_src);
		return result_count;
	}

	/*
	 * BMW fast path for multi-term queries (query_term_count >= 2).
	 * Uses block-level upper bounds to skip non-contributing blocks.
	 */
	{
		uint32	  *doc_freqs;
		float4	  *idfs;
		float4	  *scores;
		TpBMWStats stats;

		/* Batch lookup doc_freqs for all terms (opens each segment once) */
		doc_freqs = palloc(query_term_count * sizeof(uint32));
		tp_batch_get_unified_doc_freq(
				memtable_src,
				index_relation,
				0,
				query_terms,
				query_term_count,
				snapshot,
				doc_freqs);

		/* Convert doc_freqs to IDFs */
		idfs = palloc(query_term_count * sizeof(float4));
		for (i = 0; i < query_term_count; i++)
		{
			idfs[i] = (doc_freqs[i] > 0)
							? tp_calculate_idf(doc_freqs[i], total_docs)
							: 0.0f;
		}
		pfree(doc_freqs);

		/* Allocate scores array */
		scores = (float4 *)palloc(max_results * sizeof(float4));

		/* Run multi-term BMW scoring */
		result_count = tp_score_multi_term_bmw(
				local_state,
				index_relation,
				snapshot,
				memtable_src,
				query_terms,
				query_term_count,
				query_frequencies,
				idfs,
				k1,
				b,
				avg_doc_len,
				max_results,
				result_ctids,
				scores,
				&stats,
				filter);

		pfree(idfs);

		/* Log BMW stats if enabled */
		if (tp_log_bmw_stats)
		{
			elog(LOG,
				 "BMW stats: memtable=%lu docs, segments=%lu docs "
				 "(blocks: %lu scanned, %lu skipped, %.1f%% skip), "
				 "seeks=%lu, results=%lu",
				 (unsigned long)stats.memtable_docs,
				 (unsigned long)stats.segment_docs_scored,
				 (unsigned long)stats.blocks_scanned,
				 (unsigned long)stats.blocks_skipped,
				 (stats.blocks_scanned + stats.blocks_skipped) > 0
						 ? 100.0 * stats.blocks_skipped /
								   (stats.blocks_scanned +
									stats.blocks_skipped)
						 : 0.0,
				 (unsigned long)stats.seeks_performed,
				 (unsigned long)stats.docs_in_results);
		}

		*result_scores = scores;
		if (result_count < max_results)
			*zero_tail = tp_zero_tail_create(
					index_relation,
					snapshot,
					memtable_src,
					filter,
					result_ctids,
					result_count);
		if (memtable_src != NULL)
			tp_source_close(memtable_src);
		return result_count;
	}
}

/*
 * ------------------------------------------------------------
 * Exhaustive field-aware weighted scoring
 * ------------------------------------------------------------
 *
 * The exhaustive scorer is the correctness oracle for multi-field
 * ranking.  It performs no block-max pruning and no top-K early exit: it
 * visits every posting of every ranked (field, term) pair in the memtable
 * and in every immutable segment, accumulates one entry per CTID, and
 * only then sorts and truncates.  Documents are the union of the ranked
 * fields' postings, and a field a document never populated contributes
 * exactly zero rather than removing the document.
 */

/* One accumulated document.  `ctid` is the hash key. */
typedef struct TpExhaustiveEntry
{
	ItemPointerData ctid;
	float8			score;
} TpExhaustiveEntry;

/*
 * One resolved (field, term) pair: its corpus-wide IDF, its clause weight
 * and its field's average document length.
 */
typedef struct TpExhaustiveTerm
{
	TpFieldId	field_id;
	const char *term;
	int32		query_freq;
	float4		idf;
	float4		avg_doc_len;
	float8		weight;
} TpExhaustiveTerm;

/*
 * Add one posting's weighted contribution to its document: the shared
 * float4 tp_bm25_term_score() times the query frequency, widened to float8
 * and multiplied by the clause weight, so a zero weight registers the
 * candidate and contributes nothing.
 */
static void
tp_exhaustive_accumulate(
		HTAB				   *accum,
		const TpExhaustiveTerm *qterm,
		ItemPointer				ctid,
		int32					tf,
		uint32					doc_len,
		float4					k1,
		float4					b)
{
	TpExhaustiveEntry *entry;
	bool			   found;
	float4			   term_score = 0.0f;

	entry = (TpExhaustiveEntry *)hash_search(accum, ctid, HASH_ENTER, &found);
	if (!found)
	{
		entry->ctid	 = *ctid;
		entry->score = 0.0;
	}

	if (tf > 0 && qterm->avg_doc_len > 0.0f)
		term_score = tp_bm25_term_score(
							 qterm->idf,
							 tf,
							 doc_len > 0 ? (int32)doc_len : 1,
							 k1,
							 b,
							 qterm->avg_doc_len) *
					 (float4)qterm->query_freq;

	entry->score += (float8)term_score * qterm->weight;
}

/* Sort by (score DESC, CTID ASC) - the internal scorer result order. */
static int
tp_exhaustive_compare(const void *a, const void *b)
{
	const TpExhaustiveEntry *left  = (const TpExhaustiveEntry *)a;
	const TpExhaustiveEntry *right = (const TpExhaustiveEntry *)b;

	if (left->score > right->score)
		return -1;
	if (left->score < right->score)
		return 1;

	return ItemPointerCompare(
			(ItemPointer)&left->ctid, (ItemPointer)&right->ctid);
}

/*
 * Exhaustive field-aware weighted BM25 scorer.
 *
 * This is the correctness oracle for multi-field ranking: it visits every
 * posting of every ranked (field, term) pair in the memtable and in every
 * immutable segment, accumulates one entry per CTID, and sorts by
 * (score DESC, CTID ASC).  Scores are nonnegative BM25 -- a zero-weight
 * or underflowing hit stays a candidate at exactly 0 -- and the SQL `<@>`
 * operator exposes their negation.
 *
 * Returns the number of results written to `result_ctids`, and sets
 * `*result_scores` to a palloc'd array of the same length.
 */
static int
tp_score_documents_exhaustive(
		TpLocalIndexState	 *local_state,
		Relation			  index_relation,
		const TpScoringQuery *query,
		int					  max_results,
		ItemPointer			  result_ctids,
		float8				**result_scores)
{
	TpIndexMetaPage			metap;
	TpScoringSnapshot	   *scoring;
	TpSegmentGraphSnapshot *snapshot;
	TpDataSource		   *memtable_src = NULL;
	TpExhaustiveTerm	   *qterms;
	TpExhaustiveEntry	   *entries;
	TpExhaustiveEntry	   *entry;
	HASH_SEQ_STATUS			seq;
	HASHCTL					hash_ctl;
	HTAB				   *accum;
	float4					avg_doc_lens[INDEX_MAX_KEYS];
	float8				   *scores;
	float4					k1;
	float4					b;
	int64					total_docs64;
	int32					total_docs;
	int						qterm_capacity = 0;
	int						qterm_count	   = 0;
	int						entry_count;
	int						result_count;
	uint32					root;
	int						i;
	uint16					field_count;
	uint16					c;

	Assert(local_state != NULL);
	Assert(query != NULL);
	Assert(result_ctids != NULL);
	Assert(result_scores != NULL);

	if (query->clause_count == 0 || max_results <= 0)
		return 0;

	if (!local_state->shared)
		elog(ERROR, "tp_score_documents_exhaustive: shared state is NULL!");

	if (OidIsValid(query->index_oid) &&
		query->index_oid != RelationGetRelid(index_relation))
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("bm25 scoring query targets index %u, not \"%s\"",
						query->index_oid,
						RelationGetRelationName(index_relation))));

	scoring		 = tp_scoring_snapshot_get(index_relation, NULL, 0, NULL);
	snapshot	 = scoring->graph;
	metap		 = &snapshot->metapage;
	k1			 = metap->k1;
	b			 = metap->b;
	total_docs64 = (int64)metap->total_docs;

	/*
	 * field_count comes from the metapage, so bound it by the array the
	 * page itself carries before indexing anything with it.
	 */
	field_count = Min(metap->field_count, (uint16)INDEX_MAX_KEYS);

	for (c = 0; c < query->clause_count; c++)
	{
		if (query->clauses[c].field_id >= field_count)
		{
			TpFieldId requested = query->clauses[c].field_id;
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 errmsg("bm25 field ID %u exceeds index field count %u",
							requested,
							field_count)));
		}
		if (query->clauses[c].term_count > 0)
			qterm_capacity += query->clauses[c].term_count;
	}

	if (qterm_capacity == 0)
	{
		return 0;
	}

	/*
	 * The oracle reads every field of every document, so it opens the
	 * memtable source without a term filter.
	 */
	memtable_src = tp_memtable_source_create_for_snapshot(
			local_state,
			index_relation,
			&snapshot->memtable,
			scoring->recovery,
			NULL,
			0);
	if (memtable_src != NULL)
		total_docs64 += memtable_src->total_docs;

	total_docs = (total_docs64 > PG_INT32_MAX) ? PG_INT32_MAX
											   : (int32)total_docs64;
	if (total_docs <= 0)
	{
		if (memtable_src != NULL)
			tp_source_close(memtable_src);
		return 0;
	}

	for (i = 0; i < (int)field_count; i++)
		tp_collect_field_stats(
				metap, memtable_src, (TpFieldId)i, &avg_doc_lens[i]);

	/*
	 * Resolve every pair's IDF before scoring anything: document
	 * frequencies are corpus-wide, so they must combine the memtable and
	 * all segments before the first posting is weighted.
	 */
	qterms = palloc_array(TpExhaustiveTerm, qterm_capacity);
	for (c = 0; c < query->clause_count; c++)
	{
		const TpScoringClause *clause = &query->clauses[c];
		uint32				  *doc_freqs;

		if (clause->term_count <= 0)
			continue;

		doc_freqs = palloc_array(uint32, clause->term_count);
		tp_batch_get_unified_doc_freq(
				memtable_src,
				index_relation,
				clause->field_id,
				clause->terms,
				clause->term_count,
				snapshot,
				doc_freqs);

		for (i = 0; i < clause->term_count; i++)
		{
			TpExhaustiveTerm *qterm;

			/* No posting anywhere: no candidate and no contribution. */
			if (doc_freqs[i] == 0)
				continue;

			qterm			  = &qterms[qterm_count++];
			qterm->field_id	  = clause->field_id;
			qterm->term		  = clause->terms[i];
			qterm->query_freq = (clause->query_frequencies != NULL)
									  ? clause->query_frequencies[i]
									  : 1;
			qterm->idf = tp_calculate_idf((int32)doc_freqs[i], total_docs);
			qterm->avg_doc_len = avg_doc_lens[clause->field_id];
			qterm->weight	   = clause->weight;
		}
		pfree(doc_freqs);
	}

	if (qterm_count == 0)
	{
		pfree(qterms);
		if (memtable_src != NULL)
			tp_source_close(memtable_src);
		return 0;
	}

	memset(&hash_ctl, 0, sizeof(hash_ctl));
	hash_ctl.keysize   = sizeof(ItemPointerData);
	hash_ctl.entrysize = sizeof(TpExhaustiveEntry);
	hash_ctl.hcxt	   = CurrentMemoryContext;
	accum			   = hash_create(
			 "BM25 Exhaustive Doc Accum",
			 1024,
			 &hash_ctl,
			 HASH_ELEM | HASH_BLOBS | HASH_CONTEXT);

	/* Memtable postings: no skip index, so every posting is visited. */
	if (memtable_src != NULL)
	{
		for (i = 0; i < qterm_count; i++)
		{
			TpExhaustiveTerm *qterm = &qterms[i];
			TpPostingData	 *postings;
			int				  p;

			postings = tp_source_get_postings(
					memtable_src, qterm->field_id, qterm->term);
			if (postings == NULL)
				continue;

			for (p = 0; p < postings->count; p++)
			{
				int32 doc_len;

				if ((p & 0xFFF) == 0)
					CHECK_FOR_INTERRUPTS();

				doc_len = tp_source_get_doc_length(
						memtable_src, qterm->field_id, &postings->ctids[p]);
				tp_exhaustive_accumulate(
						accum,
						qterm,
						&postings->ctids[p],
						postings->frequencies[p],
						tp_quantize_doc_length(doc_len),
						k1,
						b);
			}

			tp_source_free_postings(memtable_src, postings);
		}
	}

	/* Immutable segments: open each segment once and score every pair. */
	for (root = 0; root < snapshot->root_count; root++)
	{
		{
			TpSegmentReader *reader;

			CHECK_FOR_INTERRUPTS();

			reader = tp_segment_open(index_relation, snapshot->roots[root]);
			if (reader == NULL)
				break;

			tp_segment_enable_ctid_lookup_cache(reader);

			for (i = 0; i < qterm_count; i++)
			{
				TpExhaustiveTerm		*qterm = &qterms[i];
				TpSegmentPostingIterator iter;
				TpSegmentPosting		*posting;
				uint32					 visited = 0;

				if (!tp_segment_posting_iterator_init_field(
							&iter, reader, qterm->field_id, qterm->term))
					continue;
				/* The lookups below read pages; hold no block lock. */
				iter.force_copy = true;

				while (tp_segment_posting_iterator_next(&iter, &posting))
				{
					ItemPointerData ctid;

					if ((++visited & 0xFFF) == 0)
						CHECK_FOR_INTERRUPTS();

					/* Documents removed by VACUUM never score. */
					if (!tp_segment_is_alive(reader, posting->doc_id))
						continue;

					ctid = posting->ctid;
					if (!ItemPointerIsValid(&ctid))
						tp_segment_lookup_ctid(reader, posting->doc_id, &ctid);

					/*
					 * A document whose CTID does not resolve has no heap
					 * identity to accumulate against; skip it instead of
					 * keying the accumulator on an invalid pointer.
					 */
					if (!ItemPointerIsValid(&ctid))
						continue;

					tp_exhaustive_accumulate(
							accum,
							qterm,
							&ctid,
							posting->frequency,
							posting->doc_length,
							k1,
							b);
				}

				tp_segment_posting_iterator_free(&iter);
			}

			tp_segment_close(reader);
		}
	}

	entry_count = (int)hash_get_num_entries(accum);
	if (entry_count == 0)
	{
		hash_destroy(accum);
		pfree(qterms);
		if (memtable_src != NULL)
			tp_source_close(memtable_src);
		return 0;
	}

	entries = palloc_array(TpExhaustiveEntry, entry_count);
	i		= 0;
	hash_seq_init(&seq, accum);
	while ((entry = (TpExhaustiveEntry *)hash_seq_search(&seq)) != NULL)
		entries[i++] = *entry;
	Assert(i == entry_count);

	qsort(entries,
		  entry_count,
		  sizeof(TpExhaustiveEntry),
		  tp_exhaustive_compare);

	result_count = Min(entry_count, max_results);
	scores		 = (float8 *)palloc(max_results * sizeof(float8));
	for (i = 0; i < result_count; i++)
	{
		result_ctids[i] = entries[i].ctid;
		scores[i]		= entries[i].score;
	}
	*result_scores = scores;

	pfree(entries);
	hash_destroy(accum);
	pfree(qterms);
	if (memtable_src != NULL)
		tp_source_close(memtable_src);

	return result_count;
}

/*
 * ------------------------------------------------------------
 * INTERNAL-ONLY regression scaffold
 * ------------------------------------------------------------
 *
 * bm25_test_score_fields() drives the exhaustive (non-BMW) scorer
 * directly, keeping it as the test oracle that public bm25_query() rankings
 * are checked against.  Its grammar, signature and existence are not a
 * supported API and may change or disappear in any release.
 *
 *     field_id ':' weight ':' term [' ' term]...  [';' <next clause>]
 *
 * Terms are already-analyzed lexemes for that ordinal's analyzer; a
 * repeated term raises that term's query frequency.
 */

/* Split *rest at the next `delim`, returning the token before it. */
static char *
tp_test_next_token(char **rest, char delim)
{
	char *start = *rest;
	char *sep;

	if (start == NULL)
		return NULL;

	sep = strchr(start, delim);
	if (sep == NULL)
		*rest = NULL;
	else
	{
		*sep  = '\0';
		*rest = sep + 1;
	}

	return start;
}

static TpFieldId
tp_test_parse_field_ordinal(const char *field_text)
{
	unsigned long field_value;

	if (*field_text == '\0' ||
		strspn(field_text, "0123456789") != strlen(field_text))
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("invalid bm25 field ordinal \"%s\"", field_text)));
	errno		= 0;
	field_value = strtoul(field_text, NULL, 10);
	if (errno == ERANGE || field_value > PG_UINT16_MAX)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("invalid bm25 field ordinal \"%s\"", field_text)));

	return (TpFieldId)field_value;
}

static void
tp_test_parse_scoring_query(char *spec, Oid index_oid, TpScoringQuery *query)
{
	char			*rest	  = spec;
	TpScoringClause *clauses  = NULL;
	int				 capacity = 4;
	int				 count	  = 0;

	clauses = palloc_array(TpScoringClause, capacity);

	while (rest != NULL && *rest != '\0')
	{
		char			*clause_text = tp_test_next_token(&rest, ';');
		char			*clause_rest = clause_text;
		char			*field_text	 = tp_test_next_token(&clause_rest, ':');
		char			*weight_text = tp_test_next_token(&clause_rest, ':');
		char			*terms_text	 = clause_rest;
		TpScoringClause *clause;
		TpFieldId		 field_id;
		int				 term_capacity = 4;

		if (count == PG_UINT16_MAX)
			ereport(ERROR,
					(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
					 errmsg("bm25 scoring query supports at most %u clauses",
							PG_UINT16_MAX)));
		if (field_text == NULL || weight_text == NULL || terms_text == NULL)
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 errmsg("malformed bm25 scoring clause")));

		field_id = tp_test_parse_field_ordinal(field_text);

		if (count == capacity)
		{
			capacity = Min(capacity * 2, PG_UINT16_MAX);
			clauses	 = repalloc_array(clauses, TpScoringClause, capacity);
		}

		clause			 = &clauses[count++];
		clause->field_id = field_id;
		clause->weight	 = DatumGetFloat8(
				  DirectFunctionCall1(float8in, CStringGetDatum(weight_text)));
		tpquery_validate_weight(&clause->weight);
		clause->terms			  = palloc_array(char *, term_capacity);
		clause->query_frequencies = palloc_array(int32, term_capacity);
		clause->term_count		  = 0;

		while (terms_text != NULL && *terms_text != '\0')
		{
			char *term = tp_test_next_token(&terms_text, ' ');
			int	  t;

			if (term == NULL || *term == '\0')
				continue;

			for (t = 0; t < clause->term_count; t++)
			{
				if (strcmp(clause->terms[t], term) == 0)
					break;
			}

			if (t < clause->term_count)
			{
				clause->query_frequencies[t]++;
				continue;
			}

			if (clause->term_count == term_capacity)
			{
				term_capacity *= 2;
				clause->terms =
						repalloc_array(clause->terms, char *, term_capacity);
				clause->query_frequencies = repalloc_array(
						clause->query_frequencies, int32, term_capacity);
			}

			clause->terms[clause->term_count]			  = term;
			clause->query_frequencies[clause->term_count] = 1;
			clause->term_count++;
		}
	}

	if (count == 0)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("bm25 scoring query has no clause")));

	query->index_oid	= index_oid;
	query->clauses		= clauses;
	query->clause_count = (uint16)count;
}

/*
 * Parse the optimized scaffold's filter argument:
 *
 *     field_id ':' tsquery-text [';' <next filter>]
 *
 * The tsquery text is read with the raw tsquery input function, so its
 * lexemes are taken literally -- the same "already-analyzed lexemes"
 * convention the clause grammar uses.  An empty spec means no filter.
 */
static void
tp_test_parse_filters(
		char				  *spec,
		TpBooleanFieldClause **filters_out,
		uint16				  *filter_count_out)
{
	char				 *rest	   = spec;
	TpBooleanFieldClause *filters  = NULL;
	int					  capacity = 4;
	int					  count	   = 0;

	*filters_out	  = NULL;
	*filter_count_out = 0;

	if (spec == NULL || *spec == '\0')
		return;

	filters = palloc_array(TpBooleanFieldClause, capacity);

	while (rest != NULL && *rest != '\0')
	{
		char	 *filter_text = tp_test_next_token(&rest, ';');
		char	 *filter_rest = filter_text;
		char	 *field_text  = tp_test_next_token(&filter_rest, ':');
		TpFieldId field_id;

		if (count == PG_UINT16_MAX)
			ereport(ERROR,
					(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
					 errmsg("bm25 scoring query supports at most %u filters",
							PG_UINT16_MAX)));
		if (field_text == NULL || filter_rest == NULL)
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 errmsg("malformed bm25 boolean filter")));

		field_id = tp_test_parse_field_ordinal(field_text);

		if (count == capacity)
		{
			capacity = Min(capacity * 2, PG_UINT16_MAX);
			filters	 = repalloc_array(filters, TpBooleanFieldClause, capacity);
		}

		filters[count].field_id = field_id;
		filters[count].query	= DatumGetTSQuery(
				   DirectFunctionCall1(tsqueryin, CStringGetDatum(filter_rest)));
		count++;
	}

	*filters_out	  = filters;
	*filter_count_out = (uint16)count;
}

PG_FUNCTION_INFO_V1(bm25_test_score_fields);

/*
 * Shared body of the two field-scoring scaffolds.
 *
 * `optimized` picks the pruning scorer (tp_score_filtered_bmw) over the
 * exhaustive oracle (tp_score_documents_exhaustive).  Both return
 * positive internal scores ordered (score DESC, CTID ASC), so a caller
 * can compare them row for row.  Only the optimized scaffold accepts
 * exact field-qualified Boolean filters (argument 4); the oracle has no
 * filtering, which is what lets a test build its reference from the
 * unfiltered oracle plus PostgreSQL's own heap-side tsquery matching.
 */
static Datum
tp_test_score_fields_impl(FunctionCallInfo fcinfo, bool optimized)
{
	ReturnSetInfo		 *rsinfo	  = (ReturnSetInfo *)fcinfo->resultinfo;
	char				 *index_name  = text_to_cstring(PG_GETARG_TEXT_PP(0));
	char				 *spec		  = text_to_cstring(PG_GETARG_TEXT_PP(1));
	int32				  max_results = PG_GETARG_INT32(2);
	char				 *filter_spec = NULL;
	Oid					  index_oid;
	Relation			  index_rel;
	TpLocalIndexState	 *state;
	TpScoringQuery		  query;
	TpBooleanFieldClause *filters	   = NULL;
	uint16				  filter_count = 0;
	ItemPointer			  ctids;
	float8				 *scores = NULL;
	int					  count;
	int					  i;

	if (optimized && PG_NARGS() > 3)
		filter_spec = text_to_cstring(PG_GETARG_TEXT_PP(3));

	if (max_results <= 0 || max_results > TP_MAX_INITIAL_QUERY_LIMIT)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("bm25 scoring result limit must be between 1 and %d",
						TP_MAX_INITIAL_QUERY_LIMIT)));

	index_oid = tp_resolve_physical_index_name(index_name);
	if (!OidIsValid(index_oid))
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("pg_textsearch index \"%s\" not found", index_name)));

	InitMaterializedSRF(fcinfo, MAT_SRF_USE_EXPECTED_DESC);

	tp_test_parse_scoring_query(spec, index_oid, &query);
	tp_test_parse_filters(filter_spec, &filters, &filter_count);

	index_rel = index_open(index_oid, AccessShareLock);
	state	  = tp_get_local_index_state(index_oid);
	if (state == NULL)
	{
		index_close(index_rel, AccessShareLock);
		ereport(ERROR,
				(errcode(ERRCODE_INTERNAL_ERROR),
				 errmsg("local index state not available for \"%s\"",
						index_name)));
	}

	ctids = (ItemPointer)palloc(max_results * sizeof(ItemPointerData));

	/*
	 * Hold the per-index shared lock across metapage, memtable and
	 * segment reads, exactly like the ranked scan path, so a concurrent
	 * spill cannot publish between them.
	 */
	tp_acquire_index_lock(state, LW_SHARED);
	if (optimized)
	{
		TpSearchQuery search;

		memset(&search, 0, sizeof(search));
		search.ranking		= query;
		search.filters		= filters;
		search.filter_count = filter_count;

		scores = (float8 *)palloc(max_results * sizeof(float8));
		count  = tp_score_filtered_bmw(
				 state, index_rel, &search, max_results, ctids, scores);
	}
	else
	{
		count = tp_score_documents_exhaustive(
				state, index_rel, &query, max_results, ctids, &scores);
	}
	tp_release_index_lock(state);

	for (i = 0; i < count; i++)
	{
		Datum values[3];
		bool  nulls[3] = {false, false, false};

		values[0] = Int32GetDatum(i + 1);
		values[1] = PointerGetDatum(&ctids[i]);
		values[2] = Float8GetDatum(scores[i]);

		tuplestore_putvalues(
				rsinfo->setResult, rsinfo->setDesc, values, nulls);
	}

	index_close(index_rel, AccessShareLock);

	return (Datum)0;
}

Datum
bm25_test_score_fields(PG_FUNCTION_ARGS)
{
	return tp_test_score_fields_impl(fcinfo, false);
}

PG_FUNCTION_INFO_V1(bm25_test_score_fields_bmw);

Datum
bm25_test_score_fields_bmw(PG_FUNCTION_ARGS)
{
	return tp_test_score_fields_impl(fcinfo, true);
}
