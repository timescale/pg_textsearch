/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * registry.c - Global registry mapping database-qualified index OIDs
 * to shared state
 *
 * Uses a dshash (dynamic shared hash table) for O(1) lookups and no
 * limit on the number of indexes (beyond available memory).
 */
#include <postgres.h>

#include <access/hash.h>
#include <access/relation.h>
#include <lib/dshash.h>
#include <miscadmin.h>
#include <storage/ipc.h>
#include <storage/lmgr.h>
#include <storage/lock.h>
#include <storage/lwlock.h>
#include <storage/shmem.h>
#include <utils/dsa.h>
#include <utils/memutils.h>
#include <utils/resowner.h>

#include "access/am.h"
#include "debug/injection.h"
#include "error_cleanup.h"
#include "index/metapage.h"
#include "index/registry.h"
#include "segment/io.h"
#include "segment/merge.h"
#include "segment/segment.h"

/* Backend-local pointer to the registry in shared memory */
static TpGlobalRegistry *tapir_registry = NULL;

/* Backend-local DSA area pointer */
static dsa_area *tapir_dsa = NULL;

/*
 * Wait-event name for each fixed tranche constant, keyed by the
 * constant itself so the table cannot silently drift if a TP_TRANCHE_*
 * value is added, removed or renumbered in constants.h.  Each name
 * mirrors its constant so the two read the same way in
 * pg_stat_activity.wait_event.
 */
#define TP_TRANCHE_SLOT(name) [TP_TRANCHE_##name - TP_TRANCHE_FIRST]

static const char *const tp_tranche_names[TP_TRANCHE_COUNT] = {
		TP_TRANCHE_SLOT(STRING)				 = "tapir_string",
		TP_TRANCHE_SLOT(POSTING)			 = "tapir_posting",
		TP_TRANCHE_SLOT(CORPUS)				 = "tapir_corpus",
		TP_TRANCHE_SLOT(DOC_LENGTHS)		 = "tapir_doc_lengths",
		TP_TRANCHE_SLOT(INDEX_LOCK)			 = "tapir_index_lock",
		TP_TRANCHE_SLOT(BUILD_DSA)			 = "tapir_build_dsa",
		TP_TRANCHE_SLOT(GLOBAL_DSA)			 = "tapir_global_dsa",
		TP_TRANCHE_SLOT(REGISTRY)			 = "tapir_registry",
		TP_TRANCHE_SLOT(POSTING_LOCK)		 = "tapir_posting_lock",
		TP_TRANCHE_SLOT(CACHE_APPLY_LOCK)	 = "tapir_cache_apply_lock",
		TP_TRANCHE_SLOT(CACHE_LOCK)			 = "tapir_cache_lock",
		TP_TRANCHE_SLOT(EVICTION_MUTEX)		 = "tapir_eviction_mutex",
		TP_TRANCHE_SLOT(MEMTABLE_WRITE_LOCK) = "tapir_memtable_write_lock",
};

#undef TP_TRANCHE_SLOT

/*
 * Name of a fixed tranche constant, or a placeholder if constants.h
 * grew an entry that was never named above (which would otherwise leave
 * a NULL in the table).
 */
static const char *
tp_tranche_name(int fixed_tranche_id)
{
	const char *name = tp_tranche_names[fixed_tranche_id - TP_TRANCHE_FIRST];

	Assert(name != NULL);
	return name != NULL ? name : "tapir_unnamed";
}

#if PG_VERSION_NUM >= 190000
/*
 * PG19+ removed LWLockRegisterTranche(); tranche names can only be
 * assigned when the ID is allocated via LWLockNewTrancheId().  Allocate
 * one contiguous, name-registered block of TP_TRANCHE_COUNT IDs exactly
 * once (first backend, under AddinShmemInitLock) and record them in
 * shared memory so every backend resolves the same IDs.
 */
static void
tp_init_tranche_ids(void)
{
	for (int i = 0; i < TP_TRANCHE_COUNT; i++)
		tapir_registry->tranche_ids[i] = LWLockNewTrancheId(
				tp_tranche_name(TP_TRANCHE_FIRST + i));
}

/*
 * Resolve a fixed logical tranche constant to its runtime tranche ID.
 * See constants.h for the PG17/18 (compile-time identity) counterpart.
 */
int
tp_tranche_id(int fixed_tranche_id)
{
	int idx = fixed_tranche_id - TP_TRANCHE_FIRST;

	Assert(tapir_registry != NULL);
	Assert(idx >= 0 && idx < TP_TRANCHE_COUNT);
	return tapir_registry->tranche_ids[idx];
}
#else
/*
 * PG17/18: the fixed IDs are used as-is, so the names just have to be
 * registered in every backend that may report a wait event on them.
 */
static void
tp_register_tranche_names(void)
{
	for (int i = 0; i < TP_TRANCHE_COUNT; i++)
		LWLockRegisterTranche(
				TP_TRANCHE_FIRST + i, tp_tranche_name(TP_TRANCHE_FIRST + i));
}
#endif

/*
 * Hash function for database-qualified index keys
 */
static uint32
registry_hash_fn(const void *key, size_t keysize, void *arg)
{
	const TpRegistryKey *registry_key = (const TpRegistryKey *)key;
	Oid					 key_parts[2] = {
			 registry_key->database_oid,
			 registry_key->index_oid,
	 };

	(void)keysize;
	(void)arg;
	return hash_bytes((const unsigned char *)key_parts, sizeof(key_parts));
}

/*
 * Compare function for database-qualified index keys
 */
static int
registry_compare_fn(const void *a, const void *b, size_t keysize, void *arg)
{
	const TpRegistryKey *key_a = (const TpRegistryKey *)a;
	const TpRegistryKey *key_b = (const TpRegistryKey *)b;

	(void)keysize;
	(void)arg;

	if (key_a->database_oid < key_b->database_oid)
		return -1;
	if (key_a->database_oid > key_b->database_oid)
		return 1;
	if (key_a->index_oid < key_b->index_oid)
		return -1;
	if (key_a->index_oid > key_b->index_oid)
		return 1;
	return 0;
}

/*
 * Copy function for database-qualified index keys
 */
static void
registry_copy_fn(void *dest, const void *src, size_t keysize, void *arg)
{
	(void)keysize;
	(void)arg;
	*(TpRegistryKey *)dest = *(const TpRegistryKey *)src;
}

/*
 * Fill in dshash parameters for the registry
 */
static void
get_registry_params(dshash_parameters *params)
{
	params->key_size		 = sizeof(TpRegistryKey);
	params->entry_size		 = sizeof(TpRegistryEntry);
	params->compare_function = registry_compare_fn;
	params->hash_function	 = registry_hash_fn;
	params->copy_function	 = registry_copy_fn;
	params->tranche_id		 = tp_tranche_id(TP_REGISTRY_HASH_TRANCHE_ID);
}

dsa_pointer
tp_dsa_allocate(dsa_area *area, size_t size)
{
	ResourceOwner owner = CurrentResourceOwner;
	dsa_pointer	  dp;

	PG_TRY();
	{
		TP_INJECTION_POINT(TP_INJECTION_DSA_SEGMENT);
		dp = dsa_allocate(area, size);
	}
	PG_CATCH();
	{
		CurrentResourceOwner = owner;
		PG_RE_THROW();
	}
	PG_END_TRY();

	return dp;
}

dshash_table *
tp_dshash_create(dsa_area *area, const dshash_parameters *params, void *arg)
{
	ResourceOwner owner = CurrentResourceOwner;
	dshash_table *table;

	PG_TRY();
	{
		TP_INJECTION_POINT(TP_INJECTION_DSA_SEGMENT);
		table = dshash_create(area, params, arg);
	}
	PG_CATCH();
	{
		CurrentResourceOwner = owner;
		PG_RE_THROW();
	}
	PG_END_TRY();

	return table;
}

void *
tp_dshash_find_or_insert(dshash_table *table, const void *key, bool *found)
{
	ResourceOwner owner = CurrentResourceOwner;
	void		 *entry;

	PG_TRY();
	{
		TP_INJECTION_POINT(TP_INJECTION_DSA_SEGMENT);
		entry = dshash_find_or_insert(table, key, found);
	}
	PG_CATCH();
	{
		CurrentResourceOwner = owner;
		PG_RE_THROW();
	}
	PG_END_TRY();

	return entry;
}

/*
 * Create the registry dshash table
 */
static dshash_table *
registry_create(dsa_area *area)
{
	dshash_parameters params;

	get_registry_params(&params);
	return tp_dshash_create(area, &params, NULL);
}

/*
 * Attach to the registry dshash table
 */
static dshash_table *
registry_attach(dsa_area *area, dshash_table_handle handle)
{
	dshash_parameters params;

	get_registry_params(&params);
	return dshash_attach(area, &params, handle, NULL);
}

/*
 * Request shared memory for the registry
 * Called during shared_preload_libraries processing
 */
void
tp_registry_init(void)
{
	/* Request shared memory for the registry control structure */
	RequestAddinShmemSpace(sizeof(TpGlobalRegistry));
}

/*
 * Create or attach to the registry in shared memory
 * This is called during backend startup
 */
void
tp_registry_shmem_startup(void)
{
	bool found;

	LWLockAcquire(AddinShmemInitLock, LW_EXCLUSIVE);

	tapir_registry = ShmemInitStruct(
			"Tapir Index Registry", sizeof(TpGlobalRegistry), &found);

	if (!found)
	{
		/* First time initialization */
		memset(tapir_registry, 0, sizeof(TpGlobalRegistry));

#if PG_VERSION_NUM >= 190000
		/*
		 * Allocate the runtime LWLock tranche-ID block before any lock
		 * or DSA is initialized with a tranche ID (PG19 validates the
		 * tranche ID in LWLockInitialize).
		 */
		tp_init_tranche_ids();
#endif

		/*
		 * Initialize the registry lock using a fixed tranche ID.
		 * Using a fixed ID avoids exhausting tranche IDs when creating many
		 * indexes (e.g., partitioned tables with 500+ partitions).
		 */
		LWLockInitialize(
				&tapir_registry->lock, tp_tranche_id(TP_TRANCHE_REGISTRY));

		/*
		 * In-memory memtable cache fields.  eviction_mutex
		 * serializes evict_largest invocations across backends;
		 * estimated_total_bytes is the live sum of per-index
		 * cache estimated_bytes.
		 */
		LWLockInitialize(
				&tapir_registry->eviction_mutex,
				tp_tranche_id(TP_TRANCHE_EVICTION_MUTEX));
		pg_atomic_init_u64(&tapir_registry->estimated_total_bytes, 0);

		/* Initialize handles as invalid - DSA/dshash created on first use */
		tapir_registry->dsa_handle		= DSA_HANDLE_INVALID;
		tapir_registry->registry_handle = DSHASH_HANDLE_INVALID;
	}

	LWLockRelease(AddinShmemInitLock);

#if PG_VERSION_NUM < 190000
	/*
	 * Register the lock tranche names in this backend.  On PG19+ the
	 * names are supplied to LWLockNewTrancheId() at allocation time
	 * (see tp_init_tranche_ids()) and LWLockRegisterTranche() no longer
	 * exists.
	 */
	tp_register_tranche_names();
#endif
}

/*
 * Get or create the shared DSA area
 *
 * This function is called by any backend that needs access to the DSA.
 * The first backend creates it, others attach to it.
 */
dsa_area *
tp_registry_get_dsa(void)
{
	/*
	 * Quick check if already attached in this backend.  The registry
	 * handle is published once, under the lock, after the area; a stale
	 * read only sends us down the locked path.
	 */
	if (tapir_dsa != NULL && tapir_registry != NULL &&
		tapir_registry->registry_handle != DSHASH_HANDLE_INVALID)
		return tapir_dsa;

	/* Registry must be initialized via shared_preload_libraries */
	if (!tapir_registry)
		elog(ERROR,
			 "Tapir registry not initialized. "
			 "Is pg_textsearch in shared_preload_libraries?");

	TP_INJECTION_POINT(TP_INJECTION_REGISTRY_GET_DSA);

	LWLockAcquire(&tapir_registry->lock, LW_EXCLUSIVE);

	if (tapir_registry->dsa_handle == DSA_HANDLE_INVALID)
	{
		/* First backend - create the DSA */
		MemoryContext oldcontext;

		oldcontext = MemoryContextSwitchTo(TopMemoryContext);

		/*
		 * Create DSA using fixed tranche ID. Using a fixed ID avoids
		 * exhausting tranche IDs when creating many indexes (e.g.,
		 * partitioned tables with 500+ partitions).
		 */
		tapir_dsa = dsa_create(tp_tranche_id(TP_TRANCHE_GLOBAL_DSA));
		MemoryContextSwitchTo(oldcontext);

		if (tapir_dsa == NULL)
		{
			LWLockRelease(&tapir_registry->lock);
			elog(ERROR, "Failed to create DSA area");
		}

		/* Pin the DSA to keep it alive across backends */
		dsa_pin(tapir_dsa);

		/* Pin the mapping for this backend */
		dsa_pin_mapping(tapir_dsa);

		/* Store handle for other backends */
		tapir_registry->dsa_handle = dsa_get_handle(tapir_dsa);
	}
	else if (tapir_dsa == NULL)
	{
		/* DSA exists - attach to it */
		MemoryContext oldcontext;

		oldcontext = MemoryContextSwitchTo(TopMemoryContext);
		tapir_dsa  = dsa_attach(tapir_registry->dsa_handle);
		MemoryContextSwitchTo(oldcontext);

		if (tapir_dsa == NULL)
		{
			LWLockRelease(&tapir_registry->lock);
			elog(ERROR,
				 "Failed to attach to pg_textsearch "
				 "shared DSA");
		}

		/* Pin the mapping for this backend */
		dsa_pin_mapping(tapir_dsa);
	}

	/*
	 * Create the registry dshash separately from the area, so that a
	 * backend failing here leaves the next caller to retry instead of
	 * every backend finding an area without a registry.
	 */
	if (tapir_registry->registry_handle == DSHASH_HANDLE_INVALID)
	{
		dshash_table *registry_hash = registry_create(tapir_dsa);

		tapir_registry->registry_handle = dshash_get_hash_table_handle(
				registry_hash);
		dshash_detach(registry_hash);
	}

	LWLockRelease(&tapir_registry->lock);

	return tapir_dsa;
}

/*
 * Register an index in the global registry
 * Returns true on success (always succeeds with dshash - no limit)
 */
bool
tp_registry_register(
		TpRegistryKey		key,
		TpSharedIndexState *shared_state,
		dsa_pointer			shared_dp)
{
	dshash_table	*registry_hash;
	TpRegistryEntry *entry;
	bool			 found;

	(void)shared_state; /* Not stored - we use DSA pointer instead */

	/* Ensure DSA and registry are initialized */
	tp_registry_get_dsa();

	if (!tapir_registry ||
		tapir_registry->registry_handle == DSHASH_HANDLE_INVALID)
	{
		elog(ERROR,
			 "Failed to initialize Tapir registry for database %u index %u",
			 key.database_oid,
			 key.index_oid);
	}

	registry_hash =
			registry_attach(tapir_dsa, tapir_registry->registry_handle);
	if (!registry_hash)
		elog(ERROR, "Failed to attach to registry hash table");

	/* Insert or update the entry */
	entry = (TpRegistryEntry *)
			tp_dshash_find_or_insert(registry_hash, &key, &found);
	entry->key			   = key;
	entry->shared_state_dp = shared_dp;
	dshash_release_lock(registry_hash, entry);

	dshash_detach(registry_hash);

	return true;
}

/*
 * Atomic register-if-absent. Returns true if we created a fresh
 * entry (caller's shared_dp is now in the registry); false if an
 * entry already existed (in which case *existing_dp is set to its
 * shared_state_dp and the caller should free its own allocation).
 */
bool
tp_registry_register_if_absent(
		TpRegistryKey key, dsa_pointer shared_dp, dsa_pointer *existing_dp)
{
	dshash_table	*registry_hash;
	TpRegistryEntry *entry;
	bool			 found;

	tp_registry_get_dsa();

	if (!tapir_registry ||
		tapir_registry->registry_handle == DSHASH_HANDLE_INVALID)
	{
		elog(ERROR,
			 "Failed to initialize Tapir registry for database %u index %u",
			 key.database_oid,
			 key.index_oid);
	}

	registry_hash =
			registry_attach(tapir_dsa, tapir_registry->registry_handle);
	if (!registry_hash)
		elog(ERROR, "Failed to attach to registry hash table");

	entry = (TpRegistryEntry *)
			tp_dshash_find_or_insert(registry_hash, &key, &found);
	if (found)
	{
		if (existing_dp)
			*existing_dp = entry->shared_state_dp;
	}
	else
	{
		entry->key			   = key;
		entry->shared_state_dp = shared_dp;
	}
	dshash_release_lock(registry_hash, entry);
	dshash_detach(registry_hash);

	return !found;
}

/*
 * Look up an index in the registry
 * Returns the shared state pointer (as DSA pointer cast) or NULL if not found
 */
TpSharedIndexState *
tp_registry_lookup(TpRegistryKey key)
{
	dshash_table	*registry_hash;
	TpRegistryEntry *entry;
	dsa_pointer		 result = InvalidDsaPointer;

	/* Ensure DSA is initialized */
	tp_registry_get_dsa();

	if (!tapir_registry ||
		tapir_registry->registry_handle == DSHASH_HANDLE_INVALID)
	{
		return NULL;
	}

	registry_hash =
			registry_attach(tapir_dsa, tapir_registry->registry_handle);
	if (!registry_hash)
		return NULL;

	entry = (TpRegistryEntry *)dshash_find(registry_hash, &key, false);
	if (entry)
	{
		result = entry->shared_state_dp;
		dshash_release_lock(registry_hash, entry);
	}

	dshash_detach(registry_hash);

	/* Return DSA pointer cast as TpSharedIndexState pointer
	 * The caller will convert it back */
	return (TpSharedIndexState *)(uintptr_t)result;
}

/*
 * Look up an index's DSA pointer in the registry
 * Returns the DSA pointer if found, InvalidDsaPointer otherwise
 */
dsa_pointer
tp_registry_lookup_dsa(TpRegistryKey key)
{
	dshash_table	*registry_hash;
	TpRegistryEntry *entry;
	dsa_pointer		 result = InvalidDsaPointer;

	/* Ensure DSA is initialized */
	tp_registry_get_dsa();

	if (!tapir_registry ||
		tapir_registry->registry_handle == DSHASH_HANDLE_INVALID)
	{
		return InvalidDsaPointer;
	}

	registry_hash =
			registry_attach(tapir_dsa, tapir_registry->registry_handle);
	if (!registry_hash)
		return InvalidDsaPointer;

	entry = (TpRegistryEntry *)dshash_find(registry_hash, &key, false);
	if (entry)
	{
		result = entry->shared_state_dp;
		dshash_release_lock(registry_hash, entry);
	}

	dshash_detach(registry_hash);

	return result;
}

/*
 * Check if an index is registered
 * Returns true if the index is in the registry, false otherwise
 */
bool
tp_registry_is_registered(TpRegistryKey key)
{
	dshash_table	*registry_hash;
	TpRegistryEntry *entry;
	bool			 result = false;

	/*
	 * If registry is not initialized, no indexes can be registered.
	 * This function is called from object access hook which may fire
	 * before any index has been created.
	 */
	if (!tapir_registry)
		return false;

	if (tapir_registry->registry_handle == DSHASH_HANDLE_INVALID)
		return false;

	/* Ensure DSA is attached */
	tp_registry_get_dsa();
	if (!tapir_dsa)
		return false;

	registry_hash =
			registry_attach(tapir_dsa, tapir_registry->registry_handle);
	if (!registry_hash)
		return false;

	entry = (TpRegistryEntry *)dshash_find(registry_hash, &key, false);
	if (entry)
	{
		result = true;
		dshash_release_lock(registry_hash, entry);
	}

	dshash_detach(registry_hash);

	return result;
}

/*
 * Unregister an index from the registry
 * Called when an index is dropped
 */
void
tp_registry_unregister(TpRegistryKey key)
{
	dshash_table *registry_hash;
	bool		  deleted;

	if (!tapir_registry ||
		tapir_registry->registry_handle == DSHASH_HANDLE_INVALID)
	{
		return;
	}

	/* Ensure DSA is attached */
	tp_registry_get_dsa();
	if (!tapir_dsa)
		return;

	registry_hash =
			registry_attach(tapir_dsa, tapir_registry->registry_handle);
	if (!registry_hash)
		return;

	deleted = dshash_delete_key(registry_hash, &key);
	(void)deleted; /* Ignore if not found */

	dshash_detach(registry_hash);
}

typedef struct DatabaseKeyCollector
{
	Oid			   database_oid;
	TpRegistryKey *keys;
	Size		   count;
	Size		   capacity;
} DatabaseKeyCollector;

static bool
collect_database_key_cb(TpRegistryKey key, dsa_pointer shared_dp, void *ctx)
{
	DatabaseKeyCollector *collector = (DatabaseKeyCollector *)ctx;

	(void)shared_dp;

	if (key.database_oid != collector->database_oid)
		return false;

	if (collector->count == collector->capacity)
	{
		Size new_capacity;

		if (collector->capacity == 0)
			new_capacity = 16;
		else
		{
			if (collector->capacity >
				MaxAllocSize / (2 * sizeof(TpRegistryKey)))
				elog(ERROR, "too many pg_textsearch registry entries");
			new_capacity = collector->capacity * 2;
		}

		if (new_capacity > MaxAllocSize / sizeof(TpRegistryKey))
			elog(ERROR, "too many pg_textsearch registry entries");

		if (collector->keys == NULL)
			collector->keys = palloc(new_capacity * sizeof(TpRegistryKey));
		else
			collector->keys = repalloc(
					collector->keys, new_capacity * sizeof(TpRegistryKey));
		collector->capacity = new_capacity;
	}

	collector->keys[collector->count++] = key;
	return false;
}

Size
tp_registry_collect_database_keys(Oid database_oid, TpRegistryKey **keys)
{
	DatabaseKeyCollector collector = {
			.database_oid = database_oid,
			.keys		  = NULL,
			.count		  = 0,
			.capacity	  = 0,
	};

	Assert(keys != NULL);
	*keys = NULL;

	if (!OidIsValid(database_oid))
		return 0;

	tp_registry_walk(collect_database_key_cb, &collector);
	*keys = collector.keys;
	return collector.count;
}

/*
 * Cache memory accounting accessors.  Both return pointers into
 * the shmem registry control struct, valid for the lifetime of
 * the postmaster.
 */
pg_atomic_uint64 *
tp_registry_estimated_total_bytes(void)
{
	Assert(tapir_registry != NULL);
	return &tapir_registry->estimated_total_bytes;
}

LWLock *
tp_registry_eviction_mutex(void)
{
	Assert(tapir_registry != NULL);
	return &tapir_registry->eviction_mutex;
}

void
tp_registry_walk(TpRegistryWalkCb cb, void *ctx)
{
	dshash_table	  *registry_hash;
	dshash_seq_status *status;
	TpRegistryEntry	  *entry;
	volatile bool	   walk_completed = false;

	Assert(cb != NULL);

	tp_registry_get_dsa();
	if (!tapir_registry ||
		tapir_registry->registry_handle == DSHASH_HANDLE_INVALID)
		return;

	status = palloc(sizeof(*status));
	registry_hash =
			registry_attach(tapir_dsa, tapir_registry->registry_handle);
	if (!registry_hash)
	{
		pfree(status);
		return;
	}

	dshash_seq_init(status, registry_hash, false);
	PG_TRY();
	{
		while ((entry = (TpRegistryEntry *)dshash_seq_next(status)) != NULL)
		{
			TP_INJECTION_POINT(TP_INJECTION_REGISTRY_WALK);
			if (cb(entry->key, entry->shared_state_dp, ctx))
				break;
		}
		walk_completed = true;
	}
	PG_FINALLY();
	{
		if (!walk_completed)
			tp_error_cleanup_rehold_interrupts();
		dshash_seq_term(status);
		dshash_detach(registry_hash);
		pfree(status);
	}
	PG_END_TRY();
}
