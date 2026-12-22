/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * source.h - Abstract data source interface for posting lists
 *
 * Defines a columnar interface that both memtable and segment implement.
 * This allows scoring code to be agnostic to the underlying storage.
 */
#pragma once

#include <postgres.h>

#include <storage/itemptr.h>

#include "index/fields.h"

/*
 * Columnar posting data for a term.
 * Arrays are parallel - ctids[i] corresponds to frequencies[i].
 */
typedef struct TpPostingData
{
	ItemPointerData *ctids;		  /* Array of document CTIDs */
	int32			*frequencies; /* Array of term frequencies */
	int32			 count;		  /* Number of entries */
	int32			 doc_freq;	  /* Document frequency (for IDF) */
} TpPostingData;

/*
 * Abstract data source interface.
 * Both memtable and segment implement this interface.
 */
typedef struct TpDataSource TpDataSource;
typedef bool (*TpDocumentCallback)(ItemPointer ctid, void *arg);

typedef struct TpDataSourceOps
{
	/*
	 * Get posting data for a term.
	 * Returns NULL if term not found.
	 * Caller must free with free_postings().
	 */
	TpPostingData *(*get_postings)(
			TpDataSource *source, TpFieldId field_id, const char *term);

	/*
	 * Free posting data returned by get_postings().
	 */
	void (*free_postings)(TpDataSource *source, TpPostingData *data);

	/*
	 * Get document length for a CTID.
	 * Returns -1 if not found.
	 */
	int32 (*get_doc_length)(
			TpDataSource *source, TpFieldId field_id, ItemPointer ctid);

	/*
	 * Get the per-term document frequency without materializing
	 * the posting list.  Returns 0 if the term is unknown.
	 * Implementations should be O(1) lookup on an already-built
	 * index/htab — this is on the BM25 IDF hot path and must not
	 * allocate or copy postings.
	 */
	uint32 (*get_doc_freq)(
			TpDataSource *source, TpFieldId field_id, const char *term);

	/*
	 * Visit documents until the callback returns false or all are visited.
	 */
	void (*foreach_document)(
			TpDataSource *source, TpDocumentCallback callback, void *arg);

	/*
	 * Close and free the data source.
	 */
	void (*close)(TpDataSource *source);
} TpDataSourceOps;

struct TpDataSource
{
	const TpDataSourceOps *ops;
	int32				   total_docs; /* Corpus document count */
	int64				   total_len;  /* Corpus total length */
	uint16				   field_count;
	TpFieldStats		  *field_stats; /* field_count entries */
};

extern const TpFieldStats *
tp_source_get_field_stats(TpDataSource *source, TpFieldId field_id);

/*
 * Convenience macros for calling interface methods
 */
#define tp_source_get_postings(src, field_id, term) \
	((src)->ops->get_postings((src), (field_id), (term)))
#define tp_source_free_postings(src, data) \
	((src)->ops->free_postings((src), (data)))
#define tp_source_get_doc_length(src, field_id, ctid) \
	((src)->ops->get_doc_length((src), (field_id), (ctid)))
#define tp_source_get_doc_freq(src, field_id, term) \
	((src)->ops->get_doc_freq((src), (field_id), (term)))
#define tp_source_foreach_document(src, callback, arg) \
	((src)->ops->foreach_document((src), (callback), (arg)))
#define tp_source_close(src) ((src)->ops->close((src)))

/*
 * Helper to allocate posting data with given capacity.
 * Allocates in CurrentMemoryContext.
 */
extern TpPostingData *tp_alloc_posting_data(int32 capacity);

/*
 * Helper to free posting data allocated by tp_alloc_posting_data().
 */
extern void tp_free_posting_data(TpPostingData *data);

/* Internal regression-test summary used by chain/cache source scaffolds. */
extern char *
tp_source_test_summary(TpDataSource *source, const char *case_name);
