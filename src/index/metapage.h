/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * metapage.h - Index metapage structures and operations
 */
#pragma once

#include <postgres.h>

#include <storage/block.h>
#include <storage/bufpage.h>
#include <storage/itemptr.h>
#include <utils/rel.h>

#include "constants.h"
#include "index/fields.h"

typedef struct TpTextConfigIdentity
{
	NameData schema;
	NameData name;
} TpTextConfigIdentity;

/* The v9 prefix plus the v10 count and padding occupy 128 bytes.
 * Small-block builds must fit all three per-key arrays on block zero. */
#define TP_MAX_FIELDS                                                     \
	Min(INDEX_MAX_KEYS,                                                   \
		(int)((BLCKSZ - MAXALIGN(SizeOfPageHeaderData) - 128) /           \
			  (sizeof(TpTextConfigIdentity) + sizeof(TpFieldDescriptor) + \
			   sizeof(TpFieldStats))))

/*
 * Tapir Index Metapage Structure
 *
 * The metapage is stored on block 0 of every Tapir index and contains
 * configuration parameters and global statistics needed for BM25 scoring.
 *
 * Segment hierarchy: LSM-style tiered compaction with TP_MAX_LEVELS levels.
 * Level 0 receives segments from memtable spills (~8MB each).
 * When a level reaches segments_per_level segments, they are merged into
 * a single segment at the next level. This provides exponentially larger
 * segments at higher levels while bounding write amplification.
 */
typedef struct TpIndexMetaPageData
{
	uint32 magic;			/* Magic number for validation */
	uint32 version;			/* Index format version */
	Oid	   text_config_oid; /* Text search configuration OID */
	/*
	 * Corpus size for BM25 scoring.  Satisfies the exact invariant
	 *
	 *     total_docs = Σ segment.num_docs
	 *
	 * where the sum is over all on-disk segments reachable from
	 * level_heads[] and num_docs is the segment header field (fixed
	 * at segment creation).  VACUUM keeps the invariant by
	 * decrementing total_docs whenever a segment's num_docs changes
	 * or the segment leaves the chain: pre-V5 rebuild shrinks
	 * num_docs from old to docs_added; a V5 segment dropped because
	 * all docs are dead contributes zero.  V5 bitset flips that
	 * leave survivors are invisible here — they shrink alive_count,
	 * not num_docs.
	 *
	 * Per-segment dictionary doc_freq(t) ≤ segment.num_docs by
	 * construction, so
	 *
	 *     total_docs = Σ segment.num_docs
	 *              ≥ Σ segment.doc_freq(t)
	 *              = doc_freq(t) globally
	 *
	 * and BM25's N ≥ df(t) precondition for tp_calculate_idf holds.
	 *
	 * Unflushed memtable docs are NOT counted here; the on-disk
	 * memtable chain (issue #374) is the in-flight buffer and
	 * scoring composes its corpus totals from this metapage value
	 * plus a chain-source open at read time.
	 */
	uint64 total_docs;
	uint64 _unused_total_terms;		/* Unused, retained for on-disk compat */
	uint64 total_len;				/* Σ segment.total_len, same frame as
									   total_docs */
	float4		k1;					/* BM25 k1 parameter */
	float4		b;					/* BM25 b parameter */
	BlockNumber root_blkno;			/* Root page of the index tree */
	BlockNumber term_stats_root;	/* Root page of term statistics B-tree */
	BlockNumber _unused_docid_page; /* Reserved: was first_docid_page,
									 * retired by issue #374 (the
									 * on-disk memtable obsoletes
									 * docid pages).  Normally
									 * InvalidBlockNumber, but on an
									 * index upgraded in place from a
									 * pre-v1.3 (v6) format that still
									 * held unspilled docs it retains
									 * the legacy pointer as a durable
									 * "results may be incomplete"
									 * marker until REINDEX. */

	/* Hierarchical segment storage (LSM-style) */
	BlockNumber level_heads[TP_MAX_LEVELS]; /* Head of segment chain per level
											 */
	uint16 level_counts[TP_MAX_LEVELS];		/* Segment count per level */

	/*
	 * On-disk memtable (issue #374): head/tail of the page
	 * chain.  Both fields hold InvalidBlockNumber when the
	 * chain is empty; tail_blkno may differ from head_blkno
	 * once the chain has more than one page.  All mutations
	 * to these fields go through GenericXLog atomic with the
	 * corresponding chain-page mutation.  Introduced in
	 * TP_METAPAGE_VERSION 7.
	 */
	BlockNumber memtable_head_blkno;
	BlockNumber memtable_tail_blkno;

	/*
	 * Head of the deferred-free tombstone chain (issue #380).
	 * InvalidBlockNumber when empty.  Each tombstone page lists
	 * displaced segment blocks plus a merge horizon; pages are
	 * returned to the FSM only once that horizon is past
	 * GetOldestNonRemovableTransactionId.  Introduced in
	 * TP_METAPAGE_VERSION 8.  All mutations go through
	 * GenericXLog atomic with the corresponding chain mutation.
	 */
	BlockNumber pending_free_head;

	/*
	 * Index capabilities.  Introduced in version 9.  Older indexes did
	 * not retain documents whose configured tsvector was empty.
	 */
	uint32 capabilities;

	/* Named v9 pages already store the first pair at this offset. */
	TpTextConfigIdentity configs[TP_MAX_FIELDS];
	uint16				 field_count;
	uint16				 _field_padding;
	TpFieldDescriptor	 fields[TP_MAX_FIELDS];
	TpFieldStats		 field_stats[TP_MAX_FIELDS];
} TpIndexMetaPageData;

typedef TpIndexMetaPageData *TpIndexMetaPage;

/*
 * V6 metapage size (bytes), used by:
 *   - tp_metapage_upgrade_to_current() when bumping pd_lower on
 *     in-place upgrade.
 *   - Tests / debug code that downgrades a v7 page to v6 for
 *     compat-path exercise.
 *
 * v6 had no memtable_head_blkno / memtable_tail_blkno fields;
 * everything else is byte-identical.  Use offsetof() so we never
 * drift from the real prefix layout of the live struct.
 */
#define TP_INDEX_METAPAGE_DATA_SIZE_V6 \
	offsetof(TpIndexMetaPageData, memtable_head_blkno)

/*
 * Pin the historical v6 prefix size at 108 bytes.  v6 was frozen
 * by the v1.2.x releases; any future struct edit that changes the
 * layout of bytes [0, 108) would silently break v6 read compat
 * (issue #383).  v7 only appends new fields after this prefix.
 */
StaticAssertDecl(
		TP_INDEX_METAPAGE_DATA_SIZE_V6 == 108,
		"v6 metapage prefix layout changed - "
		"backward-compat is broken");

/*
 * v7 prefix size: everything up to (but not including)
 * pending_free_head.  v7 was frozen by v1.3.x; v8 only appends
 * pending_free_head after this prefix.  See issue #380.
 */
#define TP_INDEX_METAPAGE_DATA_SIZE_V7 \
	offsetof(TpIndexMetaPageData, pending_free_head)

StaticAssertDecl(
		TP_INDEX_METAPAGE_DATA_SIZE_V7 == 116,
		"v7 metapage prefix layout changed - "
		"backward-compat is broken");

#define TP_INDEX_METAPAGE_DATA_SIZE_V8 \
	offsetof(TpIndexMetaPageData, capabilities)

StaticAssertDecl(
		TP_INDEX_METAPAGE_DATA_SIZE_V8 == 120,
		"v8 metapage prefix layout changed - "
		"backward-compat is broken");

#define TP_INDEX_METAPAGE_DATA_SIZE_V9 offsetof(TpIndexMetaPageData, configs)
#define TP_INDEX_METAPAGE_DATA_SIZE_V9_NAMED \
	(TP_INDEX_METAPAGE_DATA_SIZE_V9 + sizeof(TpTextConfigIdentity))

StaticAssertDecl(
		TP_INDEX_METAPAGE_DATA_SIZE_V9 == 124,
		"v9 metapage prefix layout changed - "
		"backward-compat is broken");

/*
 * v10 extends the v9 name pair to one per key and appends the descriptor
 * and statistics arrays. A v10 reader locates both by struct offset, and
 * tp_get_metapage() rejects a page whose pd_lower does not cover the
 * whole struct, so any drift in this tail silently reinterprets
 * on-disk field metadata.  Pin the tail relative to the v9 prefix
 * rather than to absolute byte numbers, and keep the whole metapage
 * inside one block.
 */
StaticAssertDecl(
		offsetof(TpTextConfigIdentity, name) == NAMEDATALEN &&
				sizeof(TpTextConfigIdentity) == 2 * NAMEDATALEN,
		"v9 configuration identity layout changed");

StaticAssertDecl(
		offsetof(TpIndexMetaPageData, fields) ==
				TP_INDEX_METAPAGE_DATA_SIZE_V9 +
						TP_MAX_FIELDS * sizeof(TpTextConfigIdentity) +
						2 * sizeof(uint16),
		"v10 field descriptors no longer follow configuration names");

StaticAssertDecl(
		offsetof(TpIndexMetaPageData, field_stats) ==
				offsetof(TpIndexMetaPageData, fields) +
						TP_MAX_FIELDS * sizeof(TpFieldDescriptor),
		"v10 field statistics are not packed behind the descriptors");

StaticAssertDecl(
		sizeof(TpIndexMetaPageData) ==
				offsetof(TpIndexMetaPageData, field_stats) +
						TP_MAX_FIELDS * sizeof(TpFieldStats),
		"v10 metapage gained unexpected trailing padding");

StaticAssertDecl(
		TP_MAX_FIELDS > 0 &&
				MAXALIGN(SizeOfPageHeaderData) + sizeof(TpIndexMetaPageData) <=
						BLCKSZ,
		"v10 metapage no longer fits in one block");

/*
 * Metapage operations
 */
/* Caller must hold at least BUFFER_LOCK_SHARE on the metapage buffer. */
extern TpIndexMetaPage tp_metapage_copy_from_page(Relation index, Page page);
extern void			   tp_init_metapage(Relation index, Page page);
extern TpIndexMetaPage tp_get_metapage(Relation index);
extern void
tp_check_level_count_increment(TpIndexMetaPage metap, uint32 level);

/*
 * Read the on-disk memtable chain head/tail from a buffer page,
 * tolerating v6 metapages (where the fields do not exist on disk
 * and the underlying bytes are zero — which would otherwise be
 * misinterpreted as block 0, i.e. the metapage itself, rather
 * than InvalidBlockNumber).
 *
 * Caller must hold at least BUFFER_LOCK_SHARE on the metapage
 * buffer.  These helpers are for direct-buffer reader sites that
 * bypass tp_get_metapage() (which already normalizes its palloc'd
 * copy).  See src/memtable/log.c and src/memtable/chain_source.c.
 */
extern BlockNumber tp_metapage_read_memtable_head(Page page);
extern BlockNumber tp_metapage_read_memtable_tail(Page page);

/*
 * In-place upgrade of read-compatible metapages.  Must be
 * called on a GenericXLogRegisterBuffer-returned page copy under
 * BUFFER_LOCK_EXCLUSIVE, BEFORE setting any newer field on the
 * page.  On the current version this is a no-op.  On older pages the
 * helper:
 *   - initializes memtable_head_blkno = memtable_tail_blkno =
 *     InvalidBlockNumber,
 *   - PRESERVES any non-Invalid _unused_docid_page pointer as a
 *     durable "results may be incomplete" marker and emits a
 *     client-visible WARNING (see the rationale block in
 *     tp_metapage_upgrade_to_current()); the marker persists in
 *     v8 and is re-surfaced on the scan path (at most once per
 *     session) by tp_warn_if_pending_docid() until a REINDEX
 *     clears it,
 *   - preserves fields already present in that version,
 *   - initializes missing fields and clears capability flags,
 *   - bumps the version field to TP_METAPAGE_VERSION,
 *   - bumps pd_lower to cover the new fields so GenericXLog
 *     records them in the page image.
 *
 * The upgrade piggybacks on the surrounding GenericXLog record;
 * there is no extra WAL traffic.  Concurrent writers cannot race
 * the upgrade — the EXCLUSIVE buffer lock serializes them, and a
 * later writer simply observes v7 and the helper is a no-op.
 *
 * The Relation is only used to format the marker WARNING with the
 * index name; the function does not otherwise touch it.
 */
extern void tp_metapage_upgrade_to_current(Relation index, Page page);

/*
 * Emit a client-visible WARNING (at most once per index per backend
 * session) when the index carries the durable "results may be
 * incomplete" marker left by an in-place pre-v1.3 (v6) upgrade that
 * still held unspilled documents.  Called on the scan path
 * so read-only workloads also learn a REINDEX is required.  No-op on
 * a clean index.
 */
extern void tp_warn_if_pending_docid(Relation index);
