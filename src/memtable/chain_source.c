/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * chain_source.c - TpDataSource over the on-disk memtable page
 *                  chain (issue #374).
 *
 * See chain_source.h for the concurrency contract and high-level
 * semantics.
 *
 * A scaffold SQL function is exposed at the bottom of this file
 * (bm25_test_chain_source) for unit-level coverage, complementing
 * the end-to-end coverage in the regression suite.
 */
#include <postgres.h>

#include <access/hash.h>
#include <access/relation.h>
#include <catalog/index.h>
#include <fmgr.h>
#include <funcapi.h>
#include <miscadmin.h>
#include <storage/block.h>
#include <storage/bufmgr.h>
#include <storage/bufpage.h>
#include <storage/itemptr.h>
#include <storage/lwlock.h>
#include <utils/builtins.h>
#include <utils/hsearch.h>
#include <utils/memutils.h>
#include <utils/rel.h>
#include <utils/relcache.h>

#include "constants.h"
#include "index/metapage.h"
#include "index/resolve.h"
#include "index/source.h"
#include "index/state.h"
#include "memtable/chain_source.h"
#include "memtable/chain_walker.h"
#include "memtable/page.h"
#include "segment/dictionary.h"
#include "types/vector.h"

/*
 * One row in the per-term accumulator hash table.  The key is a
 * TpTermKey (field, lexeme) whose lexeme is copied into the source
 * memory context; the value carries parallel (ctid, freq) arrays
 * plus the rolling doc_freq.  Arrays grow geometrically.
 */
typedef struct ChainTermEntry
{
	TpTermKey		 key;
	ItemPointerData *ctids;		  /* count slots; in source mcxt */
	int32			*frequencies; /* count slots; in source mcxt */
	int32			 count;		  /* records in this term */
	int32			 capacity;	  /* allocated array capacity */
	int32			 doc_freq;	  /* documents containing the term */
} ChainTermEntry;

typedef struct ChainDocLenKey
{
	ItemPointerData ctid;
	TpFieldId		field_id;
} ChainDocLenKey;

StaticAssertDecl(
		sizeof(ChainDocLenKey) == sizeof(ItemPointerData) + sizeof(TpFieldId),
		"ChainDocLenKey must be padding-free for HASH_BLOBS");

/*
 * One row in the per-(ctid, field) doc-length hash table.  The
 * padding-free key is hashed as a blob (HASH_BLOBS).
 * Records (ctid, field → doc_length);
 * duplicate ctids are an invariant violation (each heap tuple
 * writes exactly one chain record) and we surface them as
 * DATA_CORRUPTED at open time.
 */
typedef struct ChainDocLenEntry
{
	ChainDocLenKey key;
	int32		   doc_length;
} ChainDocLenEntry;

typedef struct TpMemtableChainSource
{
	TpDataSource  base;		   /* must be first */
	MemoryContext mcxt;		   /* private context, deleted in close() */
	HTAB		 *term_ht;	   /* TpTermKey → ChainTermEntry */
	HTAB		 *doclen_ht;   /* ChainDocLenKey → ChainDocLenEntry */
	uint32		  chain_pages; /* total chain pages walked
								* (regular + continuation); used to
								* seed shared->chain_page_count when
								* a backend reopens an index whose
								* counter atomic was reset to 0 by
								* shmem init. */
	bool filter_terms;		   /* true when constructor was passed
								* a non-NULL query_terms[]: the
								* term HTAB is pre-populated with
								* those terms (and only those) at
								* construction time, and ingest_terms
								* uses HASH_FIND (not HASH_ENTER) so
								* non-query terms are skipped.  See
								* issue #374, query-term filtering. */
	bool			   legacy_dense;
	TpLocalIndexState *lock_state; /* state we acquired the per-index
									* LWLock on (NULL if the lock was
									* already held by an outer caller
									* before this source was created). */
} TpMemtableChainSource;

/* ---------- hash helpers ---------- */

static uint32
chain_term_hash(const void *key, Size keysize)
{
	const TpTermKey *term_key = (const TpTermKey *)key;
	uint32			 hash;

	(void)keysize;
	hash = DatumGetUInt32(hash_any(
			(const unsigned char *)term_key->lexeme, term_key->lexeme_len));
	return hash_combine(hash, (uint32)term_key->field_id);
}

static int
chain_term_match(const void *key1, const void *key2, Size keysize)
{
	const TpTermKey *t1 = (const TpTermKey *)key1;
	const TpTermKey *t2 = (const TpTermKey *)key2;

	(void)keysize;
	return tp_term_key_compare(t1, t2);
}

/* ---------- term-table append helpers ---------- */

static ChainTermEntry *
lookup_or_create_term(
		TpMemtableChainSource *src,
		TpFieldId			   field_id,
		const char			  *term,
		int					   term_len)
{
	bool			found;
	TpTermKey		key;
	ChainTermEntry *entry;

	/*
	 * The HTAB key is a TpTermKey stored in the entry's first
	 * field.  At HASH_ENTER, dynahash memcpy's the key, including
	 * the caller's `term` pointer, into entry->key.  Since `term`
	 * points into transient vector bytes we must overwrite
	 * entry->key.lexeme with a durable copy living in src->mcxt
	 * before any subsequent lookup.  The hash and match read only
	 * the lexeme bytes, which are unchanged by the copy.
	 *
	 * Filter mode (set when the constructor was passed a
	 * non-NULL query_terms[]): query terms have already been
	 * pre-inserted into the HTAB, so HASH_FIND is sufficient and
	 * any miss means the lexeme is not a query term — return
	 * NULL so the caller skips term_entry_append.  This is the
	 * key win: for an N-term query against a memtable with M
	 * unique lexemes, we do O(N) HASH_ENTERs at construction +
	 * O(records × terms_per_record) HASH_FINDs during the walk,
	 * vs. O(records × terms_per_record) HASH_ENTERs in the
	 * legacy unfiltered path.  HASH_FIND is materially cheaper
	 * (no allocator traffic, no bucket-split rehash).
	 */
	key = tp_term_key_make(field_id, term, (uint32)term_len);
	if (src->filter_terms)
	{
		entry = (ChainTermEntry *)
				hash_search(src->term_ht, &key, HASH_FIND, &found);
		return found ? entry : NULL;
	}

	entry = (ChainTermEntry *)
			hash_search(src->term_ht, &key, HASH_ENTER, &found);

	if (!found)
	{
		MemoryContext old  = MemoryContextSwitchTo(src->mcxt);
		char		 *copy = pnstrdup(term, term_len);

		entry->key	 = tp_term_key_make(field_id, copy, (uint32)term_len);
		entry->ctids = NULL;
		entry->frequencies = NULL;
		entry->count	   = 0;
		entry->capacity	   = 0;
		entry->doc_freq	   = 0;

		MemoryContextSwitchTo(old);
	}

	return entry;
}

static void
term_entry_append(
		TpMemtableChainSource *src,
		ChainTermEntry		  *entry,
		ItemPointer			   ctid,
		int32				   frequency)
{
	if (entry->count == entry->capacity)
	{
		MemoryContext old	  = MemoryContextSwitchTo(src->mcxt);
		int32		  new_cap = entry->capacity == 0 ? 4 : entry->capacity * 2;

		if (entry->ctids == NULL)
		{
			entry->ctids	   = palloc(new_cap * sizeof(ItemPointerData));
			entry->frequencies = palloc(new_cap * sizeof(int32));
		}
		else
		{
			entry->ctids =
					repalloc(entry->ctids, new_cap * sizeof(ItemPointerData));
			entry->frequencies =
					repalloc(entry->frequencies, new_cap * sizeof(int32));
		}
		entry->capacity = new_cap;
		MemoryContextSwitchTo(old);
	}

	entry->ctids[entry->count]		 = *ctid;
	entry->frequencies[entry->count] = frequency;
	entry->count++;
	entry->doc_freq++;
}

/* ---------- record ingestion ---------- */

/* Return bytes, or a MAXALIGNed copy in mcxt when they are misaligned. */
static const char *
chain_aligned_bytes(MemoryContext mcxt, const char *bytes, uint32 len)
{
	char *aligned;

	if (len == 0 ||
		(uintptr_t)bytes == TYPEALIGN(MAXIMUM_ALIGNOF, (uintptr_t)bytes))
		return bytes;
	aligned = MemoryContextAlloc(mcxt, len);
	memcpy(aligned, bytes, len);
	return aligned;
}

void
tp_memtable_decode_document(
		const TpChainWalkerRecord *record,
		uint16					   expected_field_count,
		MemoryContext			   mcxt,
		TpMemtableDocument		  *document)
{
	const char *cursor;
	const char *end;
	uint64		total_tokens = 0;

	Assert(record != NULL);
	Assert(document != NULL);
	Assert(expected_field_count > 0);

	memset(document, 0, sizeof(*document));
	document->ctid = record->ctid;

	if ((record->flags & TP_MEMTABLE_RECORD_FLAG_FIELDS) == 0)
	{
		if (record->doc_length < 0)
			ereport(ERROR,
					(errcode(ERRCODE_DATA_CORRUPTED),
					 errmsg("pg_textsearch legacy memtable record has "
							"negative "
							"document length %d",
							record->doc_length)));

		document->field_count = expected_field_count;
		document->fields	  = MemoryContextAllocZero(
				 mcxt, expected_field_count * sizeof(TpMemtableFieldView));
		for (TpFieldId field_id = 0; field_id < expected_field_count;
			 field_id++)
			document->fields[field_id].field_id = field_id;
		document->fields[0].token_count	 = (uint32)record->doc_length;
		document->fields[0].vector_bytes = chain_aligned_bytes(
				mcxt, record->vector_bytes, record->vector_len);
		document->fields[0].vector_len = record->vector_len;
		return;
	}

	if (record->vector_len < sizeof(TpMemtableFieldsHeader))
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("pg_textsearch multi-field memtable payload is "
						"truncated")));

	cursor = record->vector_bytes;
	end	   = cursor + record->vector_len;
	{
		TpMemtableFieldsHeader header;

		memcpy(&header, cursor, sizeof(header));
		cursor += sizeof(header);
		if (header.version != TP_MEMTABLE_FIELDS_VERSION)
			ereport(ERROR,
					(errcode(ERRCODE_DATA_CORRUPTED),
					 errmsg("unsupported pg_textsearch memtable fields "
							"version %u",
							header.version)));
		if (header.field_count == 0 ||
			header.field_count != expected_field_count)
			ereport(ERROR,
					(errcode(ERRCODE_DATA_CORRUPTED),
					 errmsg("pg_textsearch memtable field count %u does not "
							"match index field count %u",
							header.field_count,
							expected_field_count)));

		document->field_count = header.field_count;
		document->fields	  = MemoryContextAllocZero(
				 mcxt, header.field_count * sizeof(TpMemtableFieldView));
	}

	for (TpFieldId field_id = 0; field_id < document->field_count; field_id++)
	{
		TpMemtableFieldHeader header;
		TpMemtableFieldView	 *view = &document->fields[field_id];
		Size				  remaining;

		if ((Size)(end - cursor) < sizeof(header))
			ereport(ERROR,
					(errcode(ERRCODE_DATA_CORRUPTED),
					 errmsg("pg_textsearch memtable field header %u is "
							"truncated",
							field_id)));
		memcpy(&header, cursor, sizeof(header));
		cursor += sizeof(header);

		if (header.field_id != field_id || header._padding != 0)
			ereport(ERROR,
					(errcode(ERRCODE_DATA_CORRUPTED),
					 errmsg("invalid pg_textsearch memtable field ID %u at "
							"ordinal %u",
							header.field_id,
							field_id)));

		remaining = (Size)(end - cursor);
		if (header.vector_len > remaining)
			ereport(ERROR,
					(errcode(ERRCODE_DATA_CORRUPTED),
					 errmsg("pg_textsearch memtable field %u vector length %u "
							"exceeds remaining payload %zu",
							field_id,
							header.vector_len,
							remaining)));
		view->vector_bytes =
				chain_aligned_bytes(mcxt, cursor, header.vector_len);
		if (header.vector_len > 0)
			tpvector_validate_v2_buffer(view->vector_bytes, header.vector_len);

		view->field_id	  = field_id;
		view->token_count = header.token_count;
		view->vector_len  = header.vector_len;
		cursor += header.vector_len;
		total_tokens += header.token_count;
	}

	if (cursor != end)
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("pg_textsearch multi-field memtable payload has %zu "
						"trailing bytes",
						(Size)(end - cursor))));
	if (total_tokens > PG_INT32_MAX ||
		record->doc_length != (int32)total_tokens)
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("pg_textsearch memtable document length %d does not "
						"match field token total " UINT64_FORMAT,
						record->doc_length,
						total_tokens)));
}

/*
 * Record one (ctid → doc_length) row in the source's
 * doc-length HTAB.  Duplicate ctids in the chain would indicate
 * a corrupt write (each heap tuple writes exactly one chain
 * record); ereport on collision.
 */
static void
ingest_doclen(
		TpMemtableChainSource *src,
		ItemPointer			   ctid,
		TpFieldId			   field_id,
		int32				   doc_length)
{
	bool			  found;
	ChainDocLenKey	  key = {.ctid = *ctid, .field_id = field_id};
	ChainDocLenEntry *dle;

	dle = (ChainDocLenEntry *)
			hash_search(src->doclen_ht, &key, HASH_ENTER, &found);
	if (found)
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("pg_textsearch chain has duplicate ctid (%u,%u) "
						"for field %u",
						ItemPointerGetBlockNumber(ctid),
						ItemPointerGetOffsetNumber(ctid),
						field_id)));
	dle->doc_length = doc_length;
}

/*
 * Decode a v2 TpVector payload and append (ctid, freq) entries
 * to per-term accumulators.  Payload may be inline on a record
 * or reassembled across continuation pages by the caller.
 */
static void
ingest_terms(
		TpMemtableChainSource *src,
		ItemPointer			   ctid,
		TpFieldId			   field_id,
		const char			  *vector_bytes,
		uint32				   vector_len)
{
	TpVector	  *vec;
	TpVectorEntry *entry;

	if (vector_len == 0)
		return;

	/*
	 * The bytes here come from chain pages we wrote ourselves
	 * via `tp_add_document_terms` → `create_tpvector_from_strings`,
	 * which always emits a well-formed v2 buffer.  Disk-level
	 * corruption is caught by the page CRC in the buffer
	 * manager, and structural corruption of an in-process write
	 * would point at our own bug rather than untrusted input.
	 * Run a full bounds-check only in assert-enabled builds so
	 * we don't pay for re-walking every varint on the read path.
	 */
#ifdef USE_ASSERT_CHECKING
	tpvector_validate_v2_buffer(vector_bytes, vector_len);
#endif
	vec = (TpVector *)vector_bytes;

	entry = get_tpvector_first_entry(vec);
	for (int i = 0; i < vec->entry_count; i++)
	{
		TpVectorEntryView v;
		ChainTermEntry	 *te;

		/*
		 * Decode-and-advance in a single pass: returns the next
		 * entry pointer in addition to populating `v`, so we
		 * don't pay for a second varint decode of (freq, lex_len)
		 * just to advance the cursor.  The legacy pattern
		 * (`tpvector_entry_decode` + `get_tpvector_next_entry`)
		 * decoded both varints twice per entry, which became the
		 * dominant per-record cost on read-heavy workloads
		 * against the on-disk memtable chain (issue #374).
		 */
		entry = tpvector_entry_decode_advance(entry, &v);

		te = lookup_or_create_term(src, field_id, v.lexeme, (int)v.lexeme_len);
		if (te != NULL)
			term_entry_append(src, te, ctid, (int32)v.frequency);
	}
}

/* ---------- chain walk ---------- */

/*
 * Walk every record in the on-disk chain and ingest it into
 * src->doclen_ht and src->term_ht.  Delegates page-level
 * traversal (buffer locking, fragment reassembly, structural
 * validation) to the shared TpChainWalker primitive in
 * chain_walker.c so the apply protocol (cache.c) can reuse it.
 */
static void
walk_chain(
		TpMemtableChainSource		  *src,
		Relation					   rel,
		const TpMemtableChainSnapshot *snapshot)
{
	TpChainWalker	   *walker;
	TpChainWalkerRecord rec;
	MemoryContext		decode_cxt;

	{
		TpIndexMetaPage metap = tp_get_metapage(rel);
		src->legacy_dense	  = (metap->capabilities &
							 TP_METAPAGE_LEGACY_DENSE_STATS) != 0;
		pfree(metap);
	}
	decode_cxt = AllocSetContextCreate(
			src->mcxt,
			"pg_textsearch chain source decode",
			ALLOCSET_SMALL_SIZES);

	if (snapshot != NULL)
		walker = tp_chain_walker_open_bounded(rel, snapshot, src->mcxt, false);
	else
	{
		TpIndexMetaPage metap = tp_get_metapage(rel);
		BlockNumber		start = metap->memtable_head_blkno;

		pfree(metap);
		walker = tp_chain_walker_open(rel, start, 0, src->mcxt);
	}
	while (tp_chain_walker_next(walker, &rec))
	{
		TpMemtableDocument document;

		MemoryContextReset(decode_cxt);
		tp_memtable_decode_document(
				&rec, src->base.field_count, decode_cxt, &document);
		src->base.total_docs++;

		for (TpFieldId field_id = 0; field_id < document.field_count;
			 field_id++)
		{
			TpMemtableFieldView *field = &document.fields[field_id];

			ingest_doclen(
					src, &document.ctid, field_id, (int32)field->token_count);
			ingest_terms(
					src,
					&document.ctid,
					field_id,
					field->vector_bytes,
					field->vector_len);
			if (field->token_count > 0 || (src->legacy_dense && field_id == 0))
				src->base.field_stats[field_id].populated_docs++;
			src->base.field_stats[field_id].total_tokens += field->token_count;
			src->base.total_len += field->token_count;
		}

		if (rec.owns_vector)
			pfree((void *)rec.vector_bytes);
	}

	src->chain_pages = tp_chain_walker_pages_visited(walker);
	tp_chain_walker_close(walker);
	MemoryContextDelete(decode_cxt);
}

/* ---------- TpDataSourceOps implementations ---------- */

static TpPostingData *
chain_get_postings(TpDataSource *source, TpFieldId field_id, const char *term)
{
	TpMemtableChainSource *src = (TpMemtableChainSource *)source;
	ChainTermEntry		  *entry;
	TpTermKey			   key;
	bool				   found;
	TpPostingData		  *data;

	if (term == NULL || term[0] == '\0')
		return NULL;

	key	  = tp_term_key_make(field_id, term, (uint32)strlen(term));
	entry = (ChainTermEntry *)
			hash_search(src->term_ht, &key, HASH_FIND, &found);
	if (!found || entry->count == 0)
		return NULL;

	data		   = tp_alloc_posting_data(entry->count);
	data->count	   = entry->count;
	data->doc_freq = entry->doc_freq;
	memcpy(data->ctids, entry->ctids, entry->count * sizeof(ItemPointerData));
	memcpy(data->frequencies,
		   entry->frequencies,
		   entry->count * sizeof(int32));
	return data;
}

static void
chain_free_postings(TpDataSource *source, TpPostingData *data)
{
	(void)source;
	tp_free_posting_data(data);
}

static int32
chain_get_doc_length(
		TpDataSource *source, TpFieldId field_id, ItemPointer ctid)
{
	TpMemtableChainSource *src = (TpMemtableChainSource *)source;
	ChainDocLenKey		   key = {.ctid = *ctid, .field_id = field_id};
	ChainDocLenEntry	  *dle;
	bool				   found;

	dle = (ChainDocLenEntry *)
			hash_search(src->doclen_ht, &key, HASH_FIND, &found);
	if (!found)
		return -1;
	return dle->doc_length;
}

static uint32
chain_get_doc_freq(TpDataSource *source, TpFieldId field_id, const char *term)
{
	TpMemtableChainSource *src = (TpMemtableChainSource *)source;
	ChainTermEntry		  *entry;
	TpTermKey			   key;
	bool				   found;

	if (term == NULL || term[0] == '\0')
		return 0;

	key	  = tp_term_key_make(field_id, term, (uint32)strlen(term));
	entry = (ChainTermEntry *)
			hash_search(src->term_ht, &key, HASH_FIND, &found);
	if (!found)
		return 0;
	return (uint32)entry->doc_freq;
}

static void
chain_foreach_document(
		TpDataSource *source, TpDocumentCallback callback, void *arg)
{
	TpMemtableChainSource *src = (TpMemtableChainSource *)source;
	HASH_SEQ_STATUS		   sequence;
	ChainDocLenEntry	  *entry;

	hash_seq_init(&sequence, src->doclen_ht);
	while ((entry = hash_seq_search(&sequence)) != NULL)
	{
		if (entry->key.field_id == 0)
			callback(&entry->key.ctid, arg);
	}
}

static void
chain_close(TpDataSource *source)
{
	TpMemtableChainSource *src = (TpMemtableChainSource *)source;

	if (src->mcxt != NULL)
		MemoryContextDelete(src->mcxt);
	if (src->lock_state != NULL)
		tp_release_index_lock(src->lock_state);
	pfree(src);
}

static const TpDataSourceOps chain_source_ops = {
		.get_postings	  = chain_get_postings,
		.free_postings	  = chain_free_postings,
		.get_doc_length	  = chain_get_doc_length,
		.get_doc_freq	  = chain_get_doc_freq,
		.foreach_document = chain_foreach_document,
		.close			  = chain_close,
};

/* ---------- shared constructor ---------- */

static TpDataSource *
tp_memtable_chain_source_create_internal(
		TpLocalIndexState			  *state,
		Relation					   rel,
		const TpMemtableChainSnapshot *snapshot,
		bool						   acquire_index_lock,
		const char *const			  *query_terms,
		int							   query_term_count)
{
	TpMemtableChainSource *src;
	MemoryContext		   mcxt;
	HASHCTL				   info;
	TpLocalIndexState	  *lock_state_to_release;

	Assert(state != NULL || !acquire_index_lock);
	Assert(rel != NULL);
	/*
	 * A bounded (snapshot) source never acquires the lock, so the
	 * empty-snapshot early return below has nothing to release.
	 */
	Assert(snapshot == NULL || !acquire_index_lock);
	Assert(query_term_count >= 0);
	Assert(query_term_count == 0 || query_terms != NULL);

	/*
	 * The ordinary path acquires the per-index LWLock in SHARED mode for
	 * the whole scan.  The bounded path instead relies on its
	 * copied endpoint and deferred reclaim, because WAL replay does not
	 * acquire this extension lock.
	 *
	 * Lock ownership: if the caller already held the lock (e.g.,
	 * scan.c acquires SHARED for the whole scan and we're being
	 * created from inside that scope), tp_acquire_index_lock is a
	 * no-op and *we* must not release on close — otherwise the
	 * outer caller would suddenly be operating without the lock.
	 * We remember whether we ourselves grabbed the lock; close()
	 * releases only when we own the acquisition.  Releasing
	 * eagerly in close() (instead of deferring to the xact-end
	 * callback) is required because the LWLock memory lives in
	 * the shared DSA region, which is freed by
	 * tp_cleanup_index_shared_memory() when an index is dropped
	 * (including ON COMMIT DROP on a temp table); leaving the
	 * lock held past the source's lifetime risks the
	 * LWLockReleaseAll() at xact-end dereferencing freed memory.
	 */
	lock_state_to_release = NULL;
	if (acquire_index_lock)
	{
		if (!state->lock_held)
			lock_state_to_release = state;
		tp_acquire_index_lock(state, LW_SHARED);
		/*
		 * Defensive: if our acquire was a no-op because the caller
		 * already held an exclusive lock (e.g., spill path), still
		 * don't release on close().
		 */
		if (lock_state_to_release != NULL && !state->lock_held)
			lock_state_to_release = NULL;
	}

	/*
	 * A supplied snapshot already contains the empty-chain result.  The
	 * ordinary constructor retains its quick metapage check under the
	 * per-index lock.
	 */
	if (snapshot != NULL && !BlockNumberIsValid(snapshot->head_blkno))
		return NULL;
	if (snapshot == NULL)
	{
		Buffer metabuf;
		bool   empty;

		metabuf = ReadBuffer(rel, TP_METAPAGE_BLKNO);
		LockBuffer(metabuf, BUFFER_LOCK_SHARE);
		/*
		 * Use the version-tolerant helper (issue #383): on a v6
		 * page the on-disk field bytes are zero (= block 0,
		 * the metapage itself), not InvalidBlockNumber.
		 */
		empty =
				(tp_metapage_read_memtable_head(BufferGetPage(metabuf)) ==
				 InvalidBlockNumber);
		UnlockReleaseBuffer(metabuf);
		if (empty)
		{
			/*
			 * Release the lock we just acquired (if any) before
			 * returning NULL — the chain_close path doesn't run
			 * for a NULL source.
			 */
			if (lock_state_to_release != NULL)
				tp_release_index_lock(lock_state_to_release);
			return NULL;
		}
	}

	/*
	 * Allocate the source struct in CurrentMemoryContext so it
	 * survives our private mcxt deletion in close().  All
	 * accumulator memory lives inside mcxt.
	 */
	src	 = (TpMemtableChainSource *)palloc0(sizeof(TpMemtableChainSource));
	mcxt = AllocSetContextCreate(
			CurrentMemoryContext,
			"pg_textsearch chain source",
			ALLOCSET_DEFAULT_SIZES);
	src->mcxt			  = mcxt;
	src->base.ops		  = &chain_source_ops;
	src->base.field_count = tp_index_field_count(rel);
	src->lock_state		  = lock_state_to_release;
	src->filter_terms	  = (query_terms != NULL);

	{
		MemoryContext old = MemoryContextSwitchTo(mcxt);
		long		  initial_term_buckets;

		/*
		 * Filter mode: pre-size the term HTAB to exactly the
		 * number of query terms (rounded up to dynahash's
		 * minimum).  Unfiltered mode keeps the legacy 1024
		 * default since it must accommodate the entire term
		 * dictionary in the chain (used by the spill path).
		 */
		initial_term_buckets = src->filter_terms ? (long)query_term_count + 1
												 : 1024L;

		memset(&info, 0, sizeof(info));
		info.keysize   = sizeof(TpTermKey);
		info.entrysize = sizeof(ChainTermEntry);
		info.hash	   = chain_term_hash;
		info.match	   = chain_term_match;
		info.hcxt	   = mcxt;
		src->term_ht   = hash_create(
				  "pg_textsearch chain source: terms",
				  initial_term_buckets,
				  &info,
				  HASH_ELEM | HASH_FUNCTION | HASH_COMPARE | HASH_CONTEXT);

		memset(&info, 0, sizeof(info));
		info.keysize   = sizeof(ChainDocLenKey);
		info.entrysize = sizeof(ChainDocLenEntry);
		info.hcxt	   = mcxt;
		src->doclen_ht = hash_create(
				"pg_textsearch chain source: doc lengths",
				1024,
				&info,
				HASH_ELEM | HASH_BLOBS | HASH_CONTEXT);
		src->base.field_stats = palloc0(
				src->base.field_count * sizeof(TpFieldStats));

		MemoryContextSwitchTo(old);
	}

	/*
	 * Filter mode: pre-insert query terms into the term HTAB
	 * with empty postings.  The chain walk's ingest_terms uses
	 * HASH_FIND-only against this HTAB, so any lexeme not
	 * pre-inserted is skipped (no posting list materialised, no
	 * dynahash growth, no per-term memcpy).  This is the
	 * dominant read-path speedup for queries against a sizeable
	 * memtable: instead of building an HTAB with every unique
	 * lexeme in the memtable (and then reading only N of them),
	 * we build an HTAB with exactly the N terms the caller is
	 * going to read.  Issue #374.
	 */
	if (src->filter_terms)
	{
		MemoryContext old = MemoryContextSwitchTo(mcxt);

		for (int q = 0; q < query_term_count; q++)
		{
			const char	   *qt = query_terms[q];
			Size			qt_len;
			char		   *copy;
			ChainTermEntry *entry;
			TpTermKey		key;
			bool			found;

			if (qt == NULL || qt[0] == '\0')
				continue;
			qt_len = strlen(qt);
			copy   = palloc(qt_len + 1);
			memcpy(copy, qt, qt_len + 1);

			/*
			 * Briefly flip filter_terms off so this HASH_ENTER
			 * goes through the normal create path.  We re-enable
			 * filtering after pre-insertion completes; the walk
			 * uses HASH_FIND-only.
			 */
			src->filter_terms = false;
			key				  = tp_term_key_make(0, copy, (uint32)qt_len);
			entry			  = (ChainTermEntry *)
					hash_search(src->term_ht, &key, HASH_ENTER, &found);
			src->filter_terms = true;
			if (!found)
			{
				entry->key		   = tp_term_key_make(0, copy, (uint32)qt_len);
				entry->ctids	   = NULL;
				entry->frequencies = NULL;
				entry->count	   = 0;
				entry->capacity	   = 0;
				entry->doc_freq	   = 0;
			}
			else
			{
				/*
				 * Duplicate query terms (e.g. "the the") collapse
				 * into a single HTAB entry — already present from
				 * an earlier iteration, nothing more to do.
				 */
				pfree(copy);
			}
		}

		MemoryContextSwitchTo(old);
	}

	walk_chain(src, rel, snapshot);

	return (TpDataSource *)src;
}

/* ---------- public constructors ---------- */

TpDataSource *
tp_memtable_chain_source_create(
		TpLocalIndexState *state,
		Relation		   rel,
		const char *const *query_terms,
		int				   query_term_count)
{
	return tp_memtable_chain_source_create_internal(
			state, rel, NULL, true, query_terms, query_term_count);
}

TpDataSource *
tp_memtable_chain_source_create_bounded(
		Relation					   rel,
		const TpMemtableChainSnapshot *snapshot,
		const char *const			  *query_terms,
		int							   query_term_count)
{
	Assert(snapshot != NULL);
	return tp_memtable_chain_source_create_internal(
			NULL, rel, snapshot, false, query_terms, query_term_count);
}

/*
 * Return the total number of chain pages walked by a chain source.
 * Includes both regular memtable pages and continuation pages of
 * any fragments encountered.  Matches the writer's
 * shared->chain_page_count accounting (which adds +1 per regular
 * page and +(2 + n_cont) per fragment publish).  Used by
 * tp_rebuild_index_from_disk to seed the atomic counter when a
 * backend reopens an index whose shmem state was just (re-)created.
 */
uint32
tp_memtable_chain_source_page_count(TpDataSource *base)
{
	TpMemtableChainSource *src;

	if (base == NULL)
		return 0;

	Assert(base->ops == &chain_source_ops);
	src = (TpMemtableChainSource *)base;
	return src->chain_pages;
}

/* ---------- public extractor ---------- */

#include "segment/docmap.h"

static int
term_info_cmp(const void *a, const void *b)
{
	const TermInfo *ta = (const TermInfo *)a;
	const TermInfo *tb = (const TermInfo *)b;

	return tp_term_key_compare(&ta->key, &tb->key);
}

void
tp_memtable_chain_source_extract(
		TpDataSource	 *base,
		MemoryContext	  dest_mcxt,
		TermInfo		**out_terms,
		uint32			 *out_num_terms,
		TpDocMapBuilder **out_docmap)
{
	TpMemtableChainSource *src = (TpMemtableChainSource *)base;
	MemoryContext		   old;
	HASH_SEQ_STATUS		   seq;
	ChainTermEntry		  *te;
	ChainDocLenEntry	  *dle;
	uint32				   num_terms;
	uint32				   i;
	TermInfo			  *terms;
	TpDocMapBuilder		  *docmap;

	Assert(base != NULL);
	Assert(base->ops == &chain_source_ops);
	Assert(out_terms != NULL && out_num_terms != NULL && out_docmap != NULL);

	old = MemoryContextSwitchTo(dest_mcxt);

	/* Build docmap from the doclen HTAB. */
	docmap = tp_docmap_create(base->field_count);
	hash_seq_init(&seq, src->doclen_ht);
	while ((dle = (ChainDocLenEntry *)hash_seq_search(&seq)) != NULL)
	{
		uint32 doc_id = tp_docmap_add(docmap, &dle->key.ctid);

		tp_docmap_set_fieldnorm(
				docmap, doc_id, dle->key.field_id, (uint32)dle->doc_length);
	}
	tp_docmap_finalize(docmap);

	/* Materialize the term dictionary. */
	num_terms = (uint32)hash_get_num_entries(src->term_ht);
	if (num_terms == 0)
	{
		*out_terms	   = NULL;
		*out_num_terms = 0;
		*out_docmap	   = docmap;
		MemoryContextSwitchTo(old);
		return;
	}

	terms = (TermInfo *)palloc_extended(
			num_terms * sizeof(TermInfo), MCXT_ALLOC_HUGE | MCXT_ALLOC_ZERO);
	i = 0;
	hash_seq_init(&seq, src->term_ht);
	while ((te = (ChainTermEntry *)hash_seq_search(&seq)) != NULL)
	{
		uint32 c = (uint32)te->count;

		terms[i].key = tp_term_key_make(
				te->key.field_id,
				pnstrdup(te->key.lexeme, te->key.lexeme_len),
				te->key.lexeme_len);
		terms[i].count	  = c;
		terms[i].doc_freq = (uint32)te->doc_freq;

		if (c > 0)
		{
			terms[i].ctids = (ItemPointerData *)palloc(
					c * sizeof(ItemPointerData));
			memcpy(terms[i].ctids, te->ctids, c * sizeof(ItemPointerData));
			terms[i].freqs = (int32 *)palloc(c * sizeof(int32));
			memcpy(terms[i].freqs, te->frequencies, c * sizeof(int32));
		}

		i++;
	}
	Assert(i == num_terms);

	/* Sort lexicographically for the segment writer's dict layout. */
	qsort(terms, num_terms, sizeof(TermInfo), term_info_cmp);

	for (i = 0; i < num_terms; i++)
		terms[i].dict_entry_idx = i;

	*out_terms	   = terms;
	*out_num_terms = num_terms;
	*out_docmap	   = docmap;

	MemoryContextSwitchTo(old);
}

/* ---------------------------------------------------------------------
 * Scaffold SQL function for unit-level coverage.
 *
 * bm25_test_chain_source(idx_name text, case_name text) -> text
 *
 * Each case writes one or more records via tp_memtable_append()
 * with real TpVector payloads, then opens a chain source over
 * the same index and verifies the read-back through the
 * TpDataSource interface.  Returns 'OK' or 'FAIL: <detail>'.
 *
 * The harness drops and re-creates the host index between test
 * cases (in the SQL harness) so each case starts on an empty
 * chain.
 * ---------------------------------------------------------------------
 */

#include "memtable/log.h"

PG_FUNCTION_INFO_V1(bm25_test_chain_source);

#define TEST_FAIL(fmt, ...)                                 \
	do                                                      \
	{                                                       \
		char *_buf = psprintf("FAIL: " fmt, ##__VA_ARGS__); \
		if (rel)                                            \
			index_close(rel, RowExclusiveLock);             \
		if (src)                                            \
			tp_source_close(src);                           \
		PG_RETURN_TEXT_P(cstring_to_text(_buf));            \
	} while (0)

#define TEST_OK()                                \
	do                                           \
	{                                            \
		if (src)                                 \
			tp_source_close(src);                \
		index_close(rel, RowExclusiveLock);      \
		PG_RETURN_TEXT_P(cstring_to_text("OK")); \
	} while (0)

static TpVector *
test_make_tpvector(
		const char	*index_name,
		int			 n_terms,
		const char **terms,
		const int32 *freqs)
{
	return create_tpvector_from_strings(index_name, n_terms, terms, freqs);
}

static int32
test_append_terms(
		Relation	 rel,
		const char	*idx_name,
		ItemPointer	 ctid,
		int			 n_terms,
		const char **terms,
		const int32 *freqs)
{
	TpVector *v			 = test_make_tpvector(idx_name, n_terms, terms, freqs);
	int32	  doc_length = 0;

	for (int i = 0; i < n_terms; i++)
		doc_length += freqs[i];

	tp_memtable_append(rel, ctid, 0, doc_length, (const char *)v, VARSIZE(v));
	pfree(v);
	return doc_length;
}

Datum
bm25_test_chain_source(PG_FUNCTION_ARGS)
{
	text			  *idx_text	 = PG_GETARG_TEXT_PP(0);
	text			  *case_text = PG_GETARG_TEXT_PP(1);
	char			  *idx_name	 = text_to_cstring(idx_text);
	char			  *case_name = text_to_cstring(case_text);
	Oid				   oid		 = tp_resolve_index_name_shared(idx_name);
	Relation		   rel		 = NULL;
	TpDataSource	  *src		 = NULL;
	TpLocalIndexState *state;

	if (!OidIsValid(oid))
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("pg_textsearch index \"%s\" not found", idx_name)));

	rel	  = index_open(oid, RowExclusiveLock);
	state = tp_get_local_index_state(oid);
	if (state == NULL)
		TEST_FAIL("local index state not available");

	if (strcmp(case_name, "documents") == 0 ||
		strncmp(case_name, "term:", 5) == 0 ||
		strncmp(case_name, "field:", 6) == 0 ||
		strncmp(case_name, "norm:", 5) == 0)
	{
		char *summary;

		src = tp_memtable_chain_source_create(state, rel, NULL, 0);
		if (src == NULL)
			TEST_FAIL("chain source NULL");
		summary = tp_source_test_summary(src, case_name);
		tp_source_close(src);
		src = NULL;
		index_close(rel, RowExclusiveLock);
		PG_RETURN_TEXT_P(cstring_to_text(summary));
	}
	else if (strcmp(case_name, "empty_chain") == 0)
	{
		ItemPointerData any_ctid;

		src = tp_memtable_chain_source_create(state, rel, NULL, 0);
		if (src != NULL)
			TEST_FAIL("chain source over empty index is non-NULL");

		ItemPointerSet(&any_ctid, 1, 1);
		/* Without a source we cannot exercise the API, so just OK. */
		TEST_OK();
	}
	else if (strcmp(case_name, "one_doc_one_term") == 0)
	{
		ItemPointerData ctid;
		const char	   *terms[] = {"alpha"};
		int32			freqs[] = {3};
		int32			expected_doc_length;
		TpPostingData  *post;

		ItemPointerSet(&ctid, 100, 1);
		expected_doc_length =
				test_append_terms(rel, idx_name, &ctid, 1, terms, freqs);

		src = tp_memtable_chain_source_create(state, rel, NULL, 0);
		if (src == NULL)
			TEST_FAIL("chain source NULL after one append");

		if (src->total_docs != 1)
			TEST_FAIL("total_docs=%d, expected 1", src->total_docs);
		if (src->total_len != expected_doc_length)
			TEST_FAIL(
					"total_len=%lld, expected %d",
					(long long)src->total_len,
					expected_doc_length);

		post = tp_source_get_postings(src, 0, "alpha");
		if (post == NULL)
			TEST_FAIL("get_postings(alpha) returned NULL");
		if (post->count != 1)
			TEST_FAIL("count=%d, expected 1", post->count);
		if (post->doc_freq != 1)
			TEST_FAIL("doc_freq=%d, expected 1", post->doc_freq);
		if (!ItemPointerEquals(&post->ctids[0], &ctid))
			TEST_FAIL("ctid roundtrip mismatch");
		if (post->frequencies[0] != 3)
			TEST_FAIL("freq=%d, expected 3", post->frequencies[0]);
		tp_source_free_postings(src, post);

		if (tp_source_get_doc_length(src, 0, &ctid) != expected_doc_length)
			TEST_FAIL("get_doc_length mismatch");
		TEST_OK();
	}
	else if (strcmp(case_name, "one_doc_no_terms") == 0)
	{
		ItemPointerData ctid;
		TpVector	   *v;

		ItemPointerSet(&ctid, 800, 1);
		v = test_make_tpvector(idx_name, 0, NULL, NULL);
		tp_memtable_append(rel, &ctid, 0, 7, (const char *)v, VARSIZE(v));
		pfree(v);

		src = tp_memtable_chain_source_create(state, rel, NULL, 0);
		if (src == NULL)
			TEST_FAIL("chain source NULL after termless append");
		if (src->total_docs != 1)
			TEST_FAIL("total_docs=%d, expected 1", src->total_docs);
		if (src->total_len != 7)
			TEST_FAIL("total_len=%lld, expected 7", (long long)src->total_len);
		TEST_OK();
	}
	else if (strcmp(case_name, "multi_doc_shared_term") == 0)
	{
		const char	   *terms[] = {"shared"};
		int32			freqs[] = {1};
		const int		N		= 5;
		TpPostingData  *post;
		ItemPointerData expected_ctids[5];

		for (int i = 0; i < N; i++)
		{
			ItemPointerSet(
					&expected_ctids[i],
					(BlockNumber)(200 + i),
					(OffsetNumber)(i + 1));
			test_append_terms(
					rel, idx_name, &expected_ctids[i], 1, terms, freqs);
		}

		src = tp_memtable_chain_source_create(state, rel, NULL, 0);
		if (src == NULL)
			TEST_FAIL("chain source NULL");

		post = tp_source_get_postings(src, 0, "shared");
		if (post == NULL)
			TEST_FAIL("get_postings(shared) NULL");
		if (post->count != N)
			TEST_FAIL("count=%d, expected %d", post->count, N);
		if (post->doc_freq != N)
			TEST_FAIL("doc_freq=%d, expected %d", post->doc_freq, N);
		for (int i = 0; i < N; i++)
		{
			if (!ItemPointerEquals(&post->ctids[i], &expected_ctids[i]))
				TEST_FAIL("ctid mismatch at i=%d", i);
			if (post->frequencies[i] != 1)
				TEST_FAIL(
						"freq mismatch at i=%d: got %d",
						i,
						post->frequencies[i]);
		}
		tp_source_free_postings(src, post);
		TEST_OK();
	}
	else if (strcmp(case_name, "multi_term") == 0)
	{
		ItemPointerData ctid;
		const char	   *terms[] = {"red", "green", "blue"};
		int32			freqs[] = {2, 1, 4};
		TpPostingData  *post;

		ItemPointerSet(&ctid, 300, 1);
		test_append_terms(rel, idx_name, &ctid, 3, terms, freqs);

		src = tp_memtable_chain_source_create(state, rel, NULL, 0);
		if (src == NULL)
			TEST_FAIL("chain source NULL");

		for (int i = 0; i < 3; i++)
		{
			post = tp_source_get_postings(src, 0, terms[i]);
			if (post == NULL)
				TEST_FAIL("get_postings(%s) NULL", terms[i]);
			if (post->count != 1)
				TEST_FAIL("count for %s = %d", terms[i], post->count);
			if (post->frequencies[0] != freqs[i])
				TEST_FAIL(
						"freq for %s = %d, expected %d",
						terms[i],
						post->frequencies[0],
						freqs[i]);
			if (!ItemPointerEquals(&post->ctids[0], &ctid))
				TEST_FAIL("ctid mismatch for %s", terms[i]);
			tp_source_free_postings(src, post);
		}
		TEST_OK();
	}
	else if (strcmp(case_name, "documents_only") == 0)
	{
		ItemPointerData ctid;
		const char	   *terms[]		   = {"alpha"};
		const char	   *documents_only = NULL;
		int32			freqs[]		   = {2};

		ItemPointerSet(&ctid, 301, 1);
		test_append_terms(rel, idx_name, &ctid, 1, terms, freqs);

		src = tp_memtable_chain_source_create(state, rel, &documents_only, 0);
		if (src == NULL)
			TEST_FAIL("chain source NULL");
		if (!((TpMemtableChainSource *)src)->filter_terms)
			TEST_FAIL("documents-only source did not enable term filtering");
		if (hash_get_num_entries(((TpMemtableChainSource *)src)->term_ht) != 0)
			TEST_FAIL(
					"documents-only source retained %ld terms",
					hash_get_num_entries(
							((TpMemtableChainSource *)src)->term_ht));
		if (src->total_docs != 1)
			TEST_FAIL("total_docs=%d, expected 1", src->total_docs);
		if (tp_source_get_doc_length(src, 0, &ctid) != 2)
			TEST_FAIL("get_doc_length mismatch");
		if (tp_source_get_postings(src, 0, "alpha") != NULL)
			TEST_FAIL("documents-only source materialized postings");
		TEST_OK();
	}
	else if (strcmp(case_name, "multi_page_chain") == 0)
	{
		const int N = 30;
		/*
		 * Use a fixed lexeme so the per-record TpVector is
		 * relatively large from filler frequencies and forces
		 * the chain past one page.
		 */
		char		   big_term[512];
		const char	  *terms[1];
		int32		   freqs[1];
		TpPostingData *post;

		for (size_t i = 0; i < sizeof(big_term) - 1; i++)
			big_term[i] = 'a' + (char)(i % 26);
		big_term[sizeof(big_term) - 1] = '\0';
		terms[0]					   = big_term;
		freqs[0]					   = 1;

		for (int i = 0; i < N; i++)
		{
			ItemPointerData ctid;
			ItemPointerSet(
					&ctid, (BlockNumber)(400 + i), (OffsetNumber)(i + 1));
			test_append_terms(rel, idx_name, &ctid, 1, terms, freqs);
		}

		src = tp_memtable_chain_source_create(state, rel, NULL, 0);
		if (src == NULL)
			TEST_FAIL("chain source NULL");

		if (src->total_docs != N)
			TEST_FAIL("total_docs=%d, expected %d", src->total_docs, N);

		post = tp_source_get_postings(src, 0, big_term);
		if (post == NULL)
			TEST_FAIL("get_postings(big_term) NULL");
		if (post->count != N)
			TEST_FAIL("count=%d, expected %d", post->count, N);
		tp_source_free_postings(src, post);
		TEST_OK();
	}
	else if (strcmp(case_name, "term_not_found") == 0)
	{
		ItemPointerData ctid;
		const char	   *terms[] = {"present"};
		int32			freqs[] = {1};
		TpPostingData  *post;

		ItemPointerSet(&ctid, 500, 1);
		test_append_terms(rel, idx_name, &ctid, 1, terms, freqs);

		src = tp_memtable_chain_source_create(state, rel, NULL, 0);
		if (src == NULL)
			TEST_FAIL("chain source NULL");

		post = tp_source_get_postings(src, 0, "absent");
		if (post != NULL)
			TEST_FAIL("get_postings(absent) returned non-NULL");
		TEST_OK();
	}
	else if (strcmp(case_name, "doc_length_lookup") == 0)
	{
		ItemPointerData ctid_a, ctid_b, ctid_missing;
		const char	   *t_a[] = {"x", "y"};
		int32			f_a[] = {3, 4};
		const char	   *t_b[] = {"z"};
		int32			f_b[] = {7};

		ItemPointerSet(&ctid_a, 600, 1);
		ItemPointerSet(&ctid_b, 600, 2);
		ItemPointerSet(&ctid_missing, 9999, 1);
		test_append_terms(rel, idx_name, &ctid_a, 2, t_a, f_a);
		test_append_terms(rel, idx_name, &ctid_b, 1, t_b, f_b);

		src = tp_memtable_chain_source_create(state, rel, NULL, 0);
		if (src == NULL)
			TEST_FAIL("chain source NULL");

		if (tp_source_get_doc_length(src, 0, &ctid_a) != 7)
			TEST_FAIL(
					"doc_length(ctid_a)=%d, expected 7",
					tp_source_get_doc_length(src, 0, &ctid_a));
		if (tp_source_get_doc_length(src, 0, &ctid_b) != 7)
			TEST_FAIL(
					"doc_length(ctid_b)=%d, expected 7",
					tp_source_get_doc_length(src, 0, &ctid_b));
		if (tp_source_get_doc_length(src, 0, &ctid_missing) != -1)
			TEST_FAIL("doc_length(missing) != -1");
		TEST_OK();
	}
	else if (strcmp(case_name, "fragment_roundtrip") == 0)
	{
		/*
		 * Construct a TpVector whose payload exceeds
		 * TP_MEMTABLE_PAGE_MAX_VECTOR_LEN so the writer takes
		 * the fragment branch (head page + N continuations
		 * + fresh tail).  Then verify the chain source
		 * reassembles the payload and round-trips per-term
		 * postings and the doc-length entry.
		 */
		const int		N_TERMS	 = 240;
		const int		LEX_LEN	 = 60;
		const char	  **terms	 = palloc(N_TERMS * sizeof(char *));
		int32		   *freqs	 = palloc(N_TERMS * sizeof(int32));
		int32			expected = 0;
		ItemPointerData ctid;
		TpPostingData  *post;
		uint32			vec_len;

		for (int i = 0; i < N_TERMS; i++)
		{
			char *t = palloc(LEX_LEN + 1);
			snprintf(t, LEX_LEN + 1, "frag_%05d_", i);
			/*
			 * Pad with deterministic bytes so each lexeme is
			 * exactly LEX_LEN characters; the lookup later
			 * needs to use the same encoding.
			 */
			for (int j = (int)strlen(t); j < LEX_LEN; j++)
				t[j] = 'a' + (j % 26);
			t[LEX_LEN] = '\0';
			terms[i]   = t;
			freqs[i]   = i + 1;
			expected += freqs[i];
		}

		/*
		 * Sanity: confirm the resulting TpVector exceeds the
		 * single-page cap so we're actually exercising the
		 * fragment path.
		 */
		{
			TpVector *v = test_make_tpvector(idx_name, N_TERMS, terms, freqs);
			vec_len		= VARSIZE(v);
			pfree(v);
		}
		if (vec_len <= TP_MEMTABLE_PAGE_MAX_VECTOR_LEN)
			TEST_FAIL(
					"test built TpVector with len=%u (<= max %u); "
					"increase N_TERMS/LEX_LEN to exercise fragmentation",
					vec_len,
					(unsigned)TP_MEMTABLE_PAGE_MAX_VECTOR_LEN);

		ItemPointerSet(&ctid, 700, 1);
		test_append_terms(rel, idx_name, &ctid, N_TERMS, terms, freqs);

		src = tp_memtable_chain_source_create(state, rel, NULL, 0);
		if (src == NULL)
			TEST_FAIL("chain source NULL after fragment append");

		if (src->total_docs != 1)
			TEST_FAIL("total_docs=%d, expected 1", src->total_docs);
		if (src->total_len != expected)
			TEST_FAIL(
					"total_len=%lld, expected %d",
					(long long)src->total_len,
					expected);
		if (tp_source_get_doc_length(src, 0, &ctid) != expected)
			TEST_FAIL(
					"doc_length=%d, expected %d",
					tp_source_get_doc_length(src, 0, &ctid),
					expected);

		/* Spot-check a handful of terms across the payload. */
		{
			int probe_idx[] = {0, 1, N_TERMS / 4, N_TERMS / 2, N_TERMS - 1};

			for (size_t k = 0; k < sizeof(probe_idx) / sizeof(probe_idx[0]);
				 k++)
			{
				int			i = probe_idx[k];
				const char *t = terms[i];

				post = tp_source_get_postings(src, 0, t);
				if (post == NULL)
					TEST_FAIL("get_postings(%s) returned NULL", t);
				if (post->count != 1)
					TEST_FAIL("count for %s = %d, expected 1", t, post->count);
				if (post->doc_freq != 1)
					TEST_FAIL(
							"doc_freq for %s = %d, expected 1",
							t,
							post->doc_freq);
				if (!ItemPointerEquals(&post->ctids[0], &ctid))
					TEST_FAIL("ctid mismatch for %s", t);
				if (post->frequencies[0] != freqs[i])
					TEST_FAIL(
							"freq for %s = %d, expected %d",
							t,
							post->frequencies[0],
							freqs[i]);
				tp_source_free_postings(src, post);
			}
		}

		for (int i = 0; i < N_TERMS; i++)
			pfree((void *)terms[i]);
		pfree(terms);
		pfree(freqs);
		TEST_OK();
	}

	TEST_FAIL("unknown case '%s'", case_name);
}
