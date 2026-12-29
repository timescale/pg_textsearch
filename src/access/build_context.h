/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * build_context.h - Arena-based build context for CREATE INDEX
 *
 * Replaces the DSA-based memtable during index builds with a
 * process-local arena + EXPULL structure. This eliminates DSA
 * fragmentation, dshash lock overhead, and posting list
 * reallocation copies.
 *
 * The build context is NOT shared between backends — it is used
 * only during serial CREATE INDEX (and per-worker in parallel
 * builds). Concurrent INSERT operations continue to use the
 * shared dshash/DSA memtable.
 */
#pragma once

#include <postgres.h>

#include <storage/itemptr.h>
#include <utils/hsearch.h>

#include "memtable/arena.h"
#include "memtable/expull.h"
#include "segment/dictionary.h"
#include "segment/docmap.h"
#include "segment/segment.h"

/*
 * Hash table entry for one term during index build.
 * The term string is stored in the arena; the HTAB key
 * is a pointer to it.
 */
typedef struct TpBuildTermEntry
{
	TpTermKey key;	  /* Field-qualified term key */
	TpExpull  expull; /* Inline EXPULL posting list header */
} TpBuildTermEntry;

/*
 * Initial and growth sizes for flat arrays.
 */
#define TP_BUILD_INITIAL_DOCS 4096

/*
 * Build context for CREATE INDEX.
 * Holds all in-memory state for one spill batch.
 */
typedef struct TpBuildContext
{
	/*
	 * Stable wrapper ownership remains with the caller. Batch allocations
	 * live in this resettable child context.
	 */
	MemoryContext memory_context;

	/* Arena for EXPULL blocks and term strings */
	TpArena *arena;

	/* Local hash table: term string -> TpBuildTermEntry */
	HTAB *terms_ht;

	uint16 field_count;

	/* Flat arrays indexed by doc_id (sequential assignment) */
	uint8			*fieldnorms;  /* Field-major encoded norm matrix */
	TpFieldStats	*field_stats; /* Per-field populated_docs/total_tokens */
	ItemPointerData *ctids;		  /* Heap CTID per doc */
	uint32			 num_docs;	  /* Documents in current batch */
	uint32			 docs_capacity;
	uint32			 num_terms; /* Vocabulary in current batch */
	uint32			 max_term_length;
	uint64			 posting_blocks; /* Serialized posting-block count */

	/* Corpus statistics for this batch */
	uint64 total_len; /* Sum of document lengths */

	/* Budget for flush decisions */
	Size budget; /* Max tracked bytes before flush */

	/*
	 * Parallel workers account actual child-context allocation plus
	 * serialization scratch. Serial builds retain their existing estimator.
	 */
	bool account_full_allocation;
} TpBuildContext;

typedef struct TpAnalyzedField
{
	TpFieldId field_id;
	char	**terms;
	int32	 *frequencies;
	uint32	  term_count;
	uint32	  token_count;
} TpAnalyzedField;

/*
 * Create a new build context.
 * budget: max tracked bytes before caller should flush (0 = no limit).
 */
extern TpBuildContext *
tp_build_context_create(Size budget, uint16 field_count);

/*
 * Add a single document's terms to the build context.
 * Assigns a sequential doc_id and stores fieldnorm + CTID.
 *
 * terms: array of null-terminated term strings
 * frequencies: parallel array of term frequencies
 * term_count: number of terms
 * doc_length: sum of all frequencies (for fieldnorm encoding)
 * ctid: heap tuple ID
 *
 * Returns the assigned doc_id.
 */
extern uint32 tp_build_context_add_document(
		TpBuildContext		  *ctx,
		ItemPointer			   ctid,
		const TpAnalyzedField *fields,
		uint16				   field_count);

/*
 * Check if the build context should be flushed (budget exceeded).
 */
extern bool tp_build_context_should_flush(TpBuildContext *ctx);

/*
 * Minimum useful worker budget: initial context allocations, one arena page,
 * and the serialization scratch needed for the initial document capacity.
 */
extern Size tp_build_context_minimum_budget(TpBuildContext *ctx);

/*
 * Build a sorted term array from the build context.
 * Returns a palloc'd array of TermInfo-like structures.
 * Caller must pfree the returned array.
 *
 * The returned TpBuildTermInfo entries have:
 *   - key: from the hash table entry
 *   - expull: pointer to the TpExpull in the hash table entry
 *   - doc_freq: number of distinct documents for the term
 */
typedef struct TpBuildTermInfo
{
	TpTermKey key;
	TpExpull *expull;	/* Points into HTAB entry */
	uint32	  doc_freq; /* Number of documents for this term */
} TpBuildTermInfo;

extern TpBuildTermInfo *
tp_build_context_get_sorted_terms(TpBuildContext *ctx, uint32 *num_terms);

/*
 * Write a segment from the build context to an index relation.
 * Returns the header block number of the written segment.
 */
extern BlockNumber
tp_write_segment_from_build_ctx(TpBuildContext *ctx, Relation index);

/*
 * Write a segment from the build context to a BufFile as a flat
 * byte stream (no page boundaries). Used by parallel build workers.
 * Returns the data_size (total bytes written for this segment).
 */
extern uint64 tp_write_segment_to_buffile(TpBuildContext *ctx, BufFile *file);

/*
 * Reset the build context for reuse (new spill batch).
 * Frees all arena memory and clears the hash table and arrays.
 */
extern void tp_build_context_reset(TpBuildContext *ctx);

/*
 * Destroy the build context, freeing all memory.
 */
extern void tp_build_context_destroy(TpBuildContext *ctx);
