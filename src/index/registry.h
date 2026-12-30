/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * registry.h - Global registry for shared index states
 *
 * Uses a dshash (dynamic shared hash table) to map database-qualified
 * index OIDs to their shared state DSA pointers. This allows unlimited
 * indexes (bounded only by available memory) with O(1) lookup performance.
 */
#pragma once

#include <postgres.h>

#include <lib/dshash.h>
#include <port/atomics.h>
#include <storage/lwlock.h>
#include <utils/dsa.h>

#include "index/state.h"

/*
 * LWLock tranche ID for the registry dshash is defined in constants.h
 * as TP_TRANCHE_REGISTRY. We use fixed tranche IDs to avoid exhausting
 * tranche IDs when creating many indexes (e.g., partitioned tables with
 * 500+ partitions).
 */
#include "constants.h"
#define TP_REGISTRY_HASH_TRANCHE_ID TP_TRANCHE_REGISTRY

/*
 * Cluster-wide registry key.  Relation OIDs are unique only within a
 * database, so every registry operation must carry both identifiers.
 */
typedef struct TpRegistryKey
{
	Oid database_oid;
	Oid index_oid;
} TpRegistryKey;

static inline TpRegistryKey
tp_registry_key(Oid database_oid, Oid index_oid)
{
	TpRegistryKey key = {
			.database_oid = database_oid,
			.index_oid	  = index_oid,
	};

	return key;
}

/*
 * Registry entry stored in dshash
 * The key is the first field, value is shared_state_dp.
 */
typedef struct TpRegistryEntry
{
	TpRegistryKey key;			   /* Hash key - must be first */
	dsa_pointer	  shared_state_dp; /* DSA pointer to TpSharedIndexState */
} TpRegistryEntry;

/*
 * Global registry control structure stored in shared memory.
 * The actual entries are in a dshash stored in DSA.
 *
 * The eviction_mutex and estimated_total_bytes fields are part
 * of the in-memory memtable cache memory-cap protocol.
 * estimated_total_bytes tracks the sum of TpMemtable.estimated_bytes
 * across all registered caches in this shmem segment;
 * eviction_mutex serializes tp_cache_evict_largest invocations
 * (and DROP-time shared-state teardown) so a victim's
 * TpSharedIndexState cannot be dsa_freed while another backend
 * is inspecting it.
 */
typedef struct TpGlobalRegistry
{
	LWLock				lock;			 /* Protects initialization */
	dsa_handle			dsa_handle;		 /* Handle for shared DSA area */
	dshash_table_handle registry_handle; /* Handle for the registry dshash */
	LWLock				eviction_mutex;	 /* Serializes cache eviction */
	pg_atomic_uint64	estimated_total_bytes; /* Σ per-index est bytes */
	/*
	 * PG19+: runtime LWLock tranche IDs, one per fixed TP_TRANCHE_*
	 * constant, allocated once via LWLockNewTrancheId() at shmem startup
	 * (LWLockRegisterTranche() no longer exists).  Indexed by
	 * (fixed_id - TP_TRANCHE_FIRST); see tp_tranche_id().  Unused on
	 * PG17/18, where fixed IDs are used directly.
	 */
	int tranche_ids[TP_TRANCHE_COUNT];
} TpGlobalRegistry;

/* Registry management functions */
extern void tp_registry_init(void);
extern void tp_registry_shmem_startup(void);

/* DSA management */
extern dsa_area *tp_registry_get_dsa(void);

/*
 * Use these for every DSA call that can create a segment.  When creation
 * fails, dsa.c raises with CurrentResourceOwner still set to the area's
 * owner, which is NULL because our mapping is pinned.  A PG_CATCH or
 * PG_FINALLY that then releases a relation, buffer, or lock would crash.
 * The wrappers restore the caller's owner before the error propagates.
 */
extern dsa_pointer tp_dsa_allocate(dsa_area *area, size_t size);
extern dshash_table *
tp_dshash_create(dsa_area *area, const dshash_parameters *params, void *arg);
extern void *
tp_dshash_find_or_insert(dshash_table *table, const void *key, bool *found);

/* Registry operations */
extern bool tp_registry_register(
		TpRegistryKey		key,
		TpSharedIndexState *shared_state,
		dsa_pointer			shared_dp);
/*
 * Register `shared_dp` for `key` only if no entry exists.
 * Returns true if a fresh entry was created, false if an existing
 * entry was found (in which case `*existing_dp` is set to the
 * existing shared_state_dp and the caller is expected to free its
 * own allocation and use the existing entry).
 */
extern bool tp_registry_register_if_absent(
		TpRegistryKey key, dsa_pointer shared_dp, dsa_pointer *existing_dp);
extern TpSharedIndexState *tp_registry_lookup(TpRegistryKey key);
extern dsa_pointer		   tp_registry_lookup_dsa(TpRegistryKey key);
extern bool				   tp_registry_is_registered(TpRegistryKey key);
extern void				   tp_registry_unregister(TpRegistryKey key);

/*
 * Collect every key qualified by `database_oid` in one registry walk.
 * The returned array is allocated in CurrentMemoryContext and must be
 * pfree'd by the caller.  No entries are removed while the iterator holds
 * a dshash partition lock.
 */
extern Size
tp_registry_collect_database_keys(Oid database_oid, TpRegistryKey **keys);

/*
 * Cache memory accounting helpers.  Increment/decrement the
 * registry's estimated_total_bytes alongside per-index updates.
 * Internally these route through TpGlobalRegistry; cache code that
 * mutates TpMemtable.estimated_bytes MUST go through these so the
 * global counter stays in lockstep with the per-index counter.
 *
 * tp_registry_eviction_mutex returns the address of the global
 * eviction LWLock; tp_cache_evict_largest is the only legitimate
 * caller, and tp_cleanup_index_shared_memory takes it EXCL before
 * dsa_freeing a victim shared state.
 */
extern pg_atomic_uint64 *tp_registry_estimated_total_bytes(void);
extern LWLock			*tp_registry_eviction_mutex(void);

/*
 * Callback-based registry iterator.  For each registered index,
 * invokes `cb(key, shared_state_dp, ctx)`.  A true callback return
 * stops the void iterator early.  Bucket locks are held while the
 * callback runs; the callback MUST NOT acquire arbitrary LWLocks
 * (the dshash partition lock is held).  Reading fields via
 * dsa_get_address from the supplied DSA pointer is safe.
 *
 * Used by tp_cache_evict_largest to scan for the largest-bytes
 * cache.  Reads only — no entry mutation from within the
 * callback.
 */
typedef bool (*TpRegistryWalkCb)(
		TpRegistryKey key, dsa_pointer shared_dp, void *ctx);
extern void tp_registry_walk(TpRegistryWalkCb cb, void *ctx);
