/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 */
#pragma once

#include <postgres.h>

#include <utils/injection_point.h>

#define TP_INJECTION_AFTER_SPILL_FINALIZE "pg-textsearch-after-spill-finalize"
#define TP_INJECTION_SEGMENT_COUNT_LIMIT  "pg-textsearch-segment-count-limit"
#define TP_INJECTION_RECLAIM_HORIZON	  "pg-textsearch-reclaim-horizon"
#define TP_INJECTION_LEGACY_SEGMENT		  "pg-textsearch-legacy-segment"
#define TP_INJECTION_V5_SEGMENT_TOTAL_LEN "pg-textsearch-v5-segment-total-len"
#define TP_INJECTION_VACUUM_TOTAL_LEN	  "pg-textsearch-vacuum-total-len"
#define TP_INJECTION_VACUUM_MEMTABLE_RECLAIM \
	"pg-textsearch-vacuum-memtable-reclaim"

/*
 * Points that hold a backend at a chosen step of the spill and
 * compaction sequence so another session can race it.  Tests attach
 * the "wait" action from the injection_points module and release the
 * backend with injection_points_wakeup().
 */
#define TP_INJECTION_SPILL_BEFORE_FINALIZE \
	"pg-textsearch-spill-before-finalize"
#define TP_INJECTION_FORCE_MERGE_BEFORE_TRUNCATE \
	"pg-textsearch-force-merge-before-truncate"
#define TP_INJECTION_TRUNCATE_AFTER_INSPECTION \
	"pg-textsearch-truncate-after-inspection"
#define TP_INJECTION_BEFORE_COMPACTION_PUBLISH \
	"pg-textsearch-before-compaction-publish"
#define TP_INJECTION_AFTER_COMPACTION_PUBLISH \
	"pg-textsearch-after-compaction-publish"
#define TP_INJECTION_COMPACTION_AFTER_SELECT \
	"pg-textsearch-compaction-after-select"
#define TP_INJECTION_COMPACTION_SOURCE_ESTIMATE \
	"pg-textsearch-compaction-source-estimate"
#define TP_INJECTION_PARALLEL_VACUUM_LEADER_ESTIMATE \
	"pg-textsearch-parallel-vacuum-leader-estimate"
#define TP_INJECTION_COMPACTION_BEFORE_PUBLISH \
	"pg-textsearch-compaction-before-publish"
#define TP_INJECTION_COMPACTION_AFTER_RESTAMP \
	"pg-textsearch-compaction-after-restamp"
#define TP_INJECTION_COMPACTION_ALLOC_OUTPUT_DATA \
	"pg-textsearch-compaction-alloc-output-data"
#define TP_INJECTION_COMPACTION_ALLOC_PAGE_INDEX \
	"pg-textsearch-compaction-alloc-page-index"
#define TP_INJECTION_COMPACTION_ALLOC_TOMBSTONE \
	"pg-textsearch-compaction-alloc-tombstone"
#define TP_INJECTION_MEMTABLE_EXTEND	"pg-textsearch-memtable-extend"
#define TP_INJECTION_MEMTABLE_TAIL_READ "pg-textsearch-memtable-tail-read"
#define TP_INJECTION_SCORING_SOURCE		"pg-textsearch-scoring-source"
#define TP_INJECTION_STANDALONE_SCORE_SOURCE \
	"pg-textsearch-standalone-score-source"
#define TP_INJECTION_CACHE_SOURCE_OPEN "pg-textsearch-cache-source-open"
#define TP_INJECTION_CACHE_FOREACH_DOCUMENT \
	"pg-textsearch-cache-foreach-document"
#define TP_INJECTION_REGISTRY_WALK "pg-textsearch-registry-walk"
#define TP_INJECTION_INDEX_LOCK_EXCLUSIVE_WAITER \
	"pg-textsearch-index-lock-exclusive-waiter"
#define TP_INJECTION_TOMBSTONE_AFTER_UNLINK \
	"pg-textsearch-tombstone-after-unlink"
#define TP_INJECTION_ALIVE_BITSET_AFTER_PAGE \
	"pg-textsearch-alive-bitset-after-page"
#define TP_INJECTION_SEGMENT_READ "pg-textsearch-segment-read"
#define TP_INJECTION_SEGMENT_READ_COMPLETE \
	"pg-textsearch-segment-read-complete"

/* Allocations while applying chain records to the memtable cache. */
#define TP_INJECTION_CACHE_ALLOC_TERM	 "pg-textsearch-cache-alloc-term"
#define TP_INJECTION_CACHE_INSERT_TERM	 "pg-textsearch-cache-insert-term"
#define TP_INJECTION_CACHE_ALLOC_ENTRIES "pg-textsearch-cache-alloc-entries"

/* Each DSA call that can create a segment (see tp_dsa_allocate()). */
#define TP_INJECTION_DSA_SEGMENT "pg-textsearch-dsa-segment"

/* First attach to (or creation of) the shared DSA area in a backend. */
#define TP_INJECTION_REGISTRY_GET_DSA "pg-textsearch-registry-get-dsa"

#if PG_VERSION_NUM >= 180000
#define TP_INJECTION_POINT(name)		INJECTION_POINT(name, NULL)
#define TP_INJECTION_POINT_CACHED(name) INJECTION_POINT_CACHED(name, NULL)
#define TP_INJECTION_POINT_LOAD(name)	INJECTION_POINT_LOAD(name)
#else
/* PG17 has no separate load/cached forms; run the point directly. */
#define TP_INJECTION_POINT(name)		INJECTION_POINT(name)
#define TP_INJECTION_POINT_CACHED(name) INJECTION_POINT(name)
#define TP_INJECTION_POINT_LOAD(name)	((void)0)
#endif

typedef struct TpInjectionCondition
{
	int	 pid;
	bool worker_only;
} TpInjectionCondition;

/*
 * Fail like a DSA operation that could not create or map a segment.  With
 * lose_resowner, also leave CurrentResourceOwner NULL, as dsa.c does when
 * dsm_create() fails for an area whose mapping is pinned.
 */
typedef struct TpInjectionDsmFailure
{
	int	 pid;
	bool lose_resowner;
} TpInjectionDsmFailure;

typedef struct TpInjectionSegmentCountLimit
{
	int	  pid;
	int32 limit;
} TpInjectionSegmentCountLimit;

typedef struct TpInjectionTokenTotal
{
	int	   pid;
	uint64 total_tokens;
} TpInjectionTokenTotal;

/*
 * tp_injected_* report a condition that only an attached injection
 * point can produce; without one they return the natural value.
 */
extern uint32 tp_injected_segment_count_limit(void);
extern bool	  tp_injected_segment_read_cancel_requested(void);
extern bool	  tp_injected_reclaim_horizon_held(void);
extern bool	  tp_injected_legacy_segment(uint64 *total_tokens);
extern uint64 tp_injected_v5_segment_total_len(uint64 total_tokens);
extern uint64 tp_injected_vacuum_total_len(uint64 total_tokens);
