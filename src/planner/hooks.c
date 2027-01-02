/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * hooks.c - Parse analysis and planner hooks
 *
 * When queries use the <@> operator without an explicit index, this hook
 * identifies the column being scored and finds a suitable BM25 index.
 * It also optimizes BM25 score expressions in the planner.
 */
#include <postgres.h>

#include <access/amapi.h>
#include <access/genam.h>
#include <access/htup_details.h>
#include <access/sysattr.h>
#include <access/table.h>
#include <access/transam.h>
#include <access/xact.h>
#include <catalog/dependency.h>
#include <catalog/indexing.h>
#include <catalog/namespace.h>
#include <catalog/partition.h>
#include <catalog/pg_aggregate.h>
#include <catalog/pg_am.h>
#include <catalog/pg_depend.h>
#include <catalog/pg_extension.h>
#include <catalog/pg_index.h>
#include <catalog/pg_inherits.h>
#include <catalog/pg_language_d.h>
#include <catalog/pg_opclass.h>
#include <catalog/pg_operator.h>
#include <catalog/pg_proc.h>
#include <catalog/pg_type.h>
#include <catalog/pg_type_d.h>
#include <commands/defrem.h>
#include <commands/extension.h>
#include <executor/executor.h>
#include <executor/functions.h>
#include <limits.h>
#include <math.h>
#include <miscadmin.h>
#include <nodes/makefuncs.h>
#include <nodes/nodeFuncs.h>
#include <nodes/plannodes.h>
#include <optimizer/clauses.h>
#include <optimizer/cost.h>
#include <optimizer/optimizer.h>
#include <optimizer/pathnode.h>
#include <optimizer/paths.h>
#include <optimizer/plancat.h>
#include <optimizer/planmain.h>
#include <optimizer/planner.h>
#include <parser/analyze.h>
#include <parser/parse_agg.h>
#include <parser/parse_clause.h>
#include <parser/parse_coerce.h>
#include <parser/parse_collate.h>
#include <parser/parse_func.h>
#include <parser/parse_oper.h>
#include <parser/parse_relation.h>
#include <parser/parse_target.h>
#include <parser/parser.h>
#include <parser/parsetree.h>
#include <partitioning/partdesc.h>
#include <partitioning/partprune.h>
#include <rewrite/rewriteManip.h>
#include <utils/array.h>
#include <utils/builtins.h>
#include <utils/catcache.h>
#include <utils/fmgroids.h>
#include <utils/hsearch.h>
#include <utils/inval.h>
#include <utils/lsyscache.h>
#include <utils/memutils.h>
#include <utils/partcache.h>
#include <utils/rel.h>
#include <utils/syscache.h>
#include <utils/typcache.h>

#include "access/boolean.h"
#include "compat.h"
#include "constants.h"
#include "index/limit.h"
#include "index/resolve.h"
#include "planner/cost.h"
#include "planner/hooks.h"
#include "planner/row_score.h"
#include "scoring/bm25.h"
#include "types/query.h"

/* Previous hooks in chain */
static post_parse_analyze_hook_type prev_post_parse_analyze_hook = NULL;
static planner_hook_type			prev_planner_hook			 = NULL;
static ExecutorStart_hook_type		prev_executor_start			 = NULL;
static set_rel_pathlist_hook_type	prev_set_rel_pathlist_hook	 = NULL;
#if PG_VERSION_NUM >= 190000
static build_simple_rel_hook_type prev_build_simple_rel_hook = NULL;
#else
static get_relation_info_hook_type prev_get_relation_info_hook = NULL;
#endif

/*
 * Structure to hold looked-up OIDs for a query
 */
typedef struct BM25OidCache
{
	Oid extension_oid;
	Oid bm25_am_oid;
	Oid tpquery_type_oid;
	Oid rowquery_type_oid;
	Oid text_tpquery_operator_oid;
	Oid text_text_operator_oid;
	Oid textarray_tpquery_operator_oid;
	Oid textarray_text_operator_oid;
	Oid record_tpquery_operator_oid;
	Oid bm25_field_func_oid;
	Oid bm25_query_func_oid;
	Oid check_row_index_func_oid;
	Oid to_bm25query_func_oid;
	Oid score_stub_func_oid; /* bm25_get_current_score(internal), else () */
	Oid partition_score_func_oid;
	Oid partition_array_score_func_oid;
	Oid anchor_score_func_oid; /* also carries the scored column */
	Oid anchor_array_score_func_oid;
} BM25OidCache;

/* Set while planning scores needing a row's partition or ranked field. */
static BM25OidCache *partition_carry_oids = NULL;

/*
 * Backend-local cache to avoid repeated syscache lookups.
 * Cache is invalidated when the extension or its AM, type, or operators
 * change.
 */
typedef enum
{
	CACHE_UNKNOWN,	 /* Not yet checked */
	CACHE_NOT_FOUND, /* Extension not installed */
	CACHE_VALID		 /* Extension installed, OIDs cached */
} CacheState;

static CacheState	 oid_cache_state = CACHE_UNKNOWN;
static BM25OidCache	 cached_oids;
static HTAB			*field_provider_cache	   = NULL;
static MemoryContext weight_wrapper_context	   = NULL;
static HTAB			*weight_wrapper_cache	   = NULL;
static uint64		 weight_wrapper_generation = 0;
static bool			 invalidation_registered   = false;

/*
 * Structure to track explicit index requirements for a relation/column.
 * Used during planning to force the planner to use the specified index.
 */
typedef struct ExplicitIndexRequirement
{
	Oid		   relid;			   /* Table OID */
	Index	   rti;				   /* Range table entry at this query level */
	AttrNumber attnum;			   /* Column attr (0 for expr) */
	Node	  *expr;			   /* Expression (NULL for cols) */
	Oid		   required_index_oid; /* The index that must be used */
} ExplicitIndexRequirement;

typedef struct ExplicitIndexMatch
{
	RelOptInfo	 *rel;
	Oid			  required_index_oid;
	IndexOptInfo *indexinfo;
} ExplicitIndexMatch;

/*
 * One cache entry per query planned with its own PlannerInfo, including
 * subqueries not pulled up into their parent. Sibling subqueries have
 * separate entries even at the same nesting depth. Each entry holds that
 * query's list of ExplicitIndexRequirement objects.
 */
typedef struct ExplicitIndexRequirements
{
	PlannerInfo *root;		   /* Query planner; hash key must be first */
	List		*requirements; /* ExplicitIndexRequirement list */
} ExplicitIndexRequirements;

/*
 * Cache for one planner invocation, shared by the queries it plans.
 * Recursive planner invocations save and restore the outer context.
 */
typedef struct PlanningContext
{
	BM25OidCache			 *oid_cache;	 /* Borrowed planner OIDs */
	MemoryContext			  cache_context; /* Owns this invocation's cache */
	List					 *functions;
	bool					  probing;
	ExplicitIndexRequirements first; /* First query; NULL root if unused */
	HTAB *other_roots;				 /* Other queries' requirement lists */
	List *index_matches;			 /* List of ExplicitIndexMatch */
} PlanningContext;

static PlanningContext	   *current_planning_context = NULL;
static needs_fmgr_hook_type prev_needs_fmgr_hook	 = NULL;
static Oid					planning_field_oid		 = InvalidOid;

/*
 * Context for query tree mutation
 */
typedef struct ResolveIndexContext
{
	Query		 *query;
	BM25OidCache *oid_cache;
	bool		  plan_time;
} ResolveIndexContext;

/*
 * Syscache invalidation callback for the catalogs used by the OID lookup.
 */
static void
bm25_cache_invalidation_callback(
		Datum arg			   pg_attribute_unused(),
		TP_SYSCACHE_ID cacheid pg_attribute_unused(),
		uint32 hashvalue	   pg_attribute_unused())
{
	oid_cache_state = CACHE_UNKNOWN;
}

static Oid
extension_owned_oid(Oid class_id, Oid object_id, Oid extension_oid)
{
	if (!OidIsValid(object_id) ||
		getExtensionOfObject(class_id, object_id) != extension_oid)
		return InvalidOid;

	return object_id;
}

/* Query types must be the extension's varlena base types. */
static Oid
lookup_query_type(const char *name, Oid schema_oid, Oid extension_oid)
{
	HeapTuple	 tuple;
	Form_pg_type type;
	Oid			 type_oid;
	bool		 valid;

	type_oid = GetSysCacheOid2(
			TYPENAMENSP,
			Anum_pg_type_oid,
			CStringGetDatum(name),
			ObjectIdGetDatum(schema_oid));
	type_oid = extension_owned_oid(TypeRelationId, type_oid, extension_oid);
	if (!OidIsValid(type_oid))
		return InvalidOid;

	tuple = SearchSysCache1(TYPEOID, ObjectIdGetDatum(type_oid));
	if (!HeapTupleIsValid(tuple))
		return InvalidOid;
	type  = (Form_pg_type)GETSTRUCT(tuple);
	valid = type->typlen == -1 && !type->typbyval &&
			type->typtype == TYPTYPE_BASE;
	ReleaseSysCache(tuple);

	return valid ? type_oid : InvalidOid;
}

/*
 * Look up OIDs for BM25 extension objects (uncached).
 * Returns false if extension is not installed.
 *
 * Use qualified lookups for bm25query type and
 * <@> operators to prevent search-path-based type/operator squatting.
 */
static bool
lookup_bm25_oids_internal(BM25OidCache *cache)
{
	HeapTuple tuple;
	Oid		  extension_oid;
	Oid		  schema_oid;

	memset(cache, 0, sizeof(BM25OidCache));

	/* Resolve the extension before accepting any named object. */
	extension_oid = get_extension_oid("pg_textsearch", true);
	if (!OidIsValid(extension_oid))
		return false;
	cache->extension_oid = extension_oid;
	schema_oid			 = get_extension_schema(extension_oid);
	if (!OidIsValid(schema_oid))
		return false;

	/* Look up bm25 access method */
	tuple = SearchSysCache1(AMNAME, CStringGetDatum("bm25"));
	if (HeapTupleIsValid(tuple))
	{
		cache->bm25_am_oid = extension_owned_oid(
				AccessMethodRelationId,
				((Form_pg_am)GETSTRUCT(tuple))->oid,
				extension_oid);
		ReleaseSysCache(tuple);
	}

	if (!OidIsValid(cache->bm25_am_oid))
		return false;

	/* Look up bm25query type using qualified schema OID (not search_path) */
	cache->tpquery_type_oid =
			lookup_query_type("bm25query", schema_oid, extension_oid);
	if (!OidIsValid(cache->tpquery_type_oid))
		return false;
	cache->rowquery_type_oid =
			lookup_query_type("bm25rowquery", schema_oid, extension_oid);

	/* Resolve all four signatures in the extension namespace, never
	 * search_path. */
	cache->text_tpquery_operator_oid = GetSysCacheOid4(
			OPERNAMENSP,
			Anum_pg_operator_oid,
			CStringGetDatum("<@>"),
			ObjectIdGetDatum(TEXTOID),
			ObjectIdGetDatum(cache->tpquery_type_oid),
			ObjectIdGetDatum(schema_oid));
	cache->text_tpquery_operator_oid = extension_owned_oid(
			OperatorRelationId,
			cache->text_tpquery_operator_oid,
			extension_oid);
	cache->text_text_operator_oid = GetSysCacheOid4(
			OPERNAMENSP,
			Anum_pg_operator_oid,
			CStringGetDatum("<@>"),
			ObjectIdGetDatum(TEXTOID),
			ObjectIdGetDatum(TEXTOID),
			ObjectIdGetDatum(schema_oid));
	cache->text_text_operator_oid = extension_owned_oid(
			OperatorRelationId, cache->text_text_operator_oid, extension_oid);
	cache->textarray_tpquery_operator_oid = GetSysCacheOid4(
			OPERNAMENSP,
			Anum_pg_operator_oid,
			CStringGetDatum("<@>"),
			ObjectIdGetDatum(TEXTARRAYOID),
			ObjectIdGetDatum(cache->tpquery_type_oid),
			ObjectIdGetDatum(schema_oid));
	cache->textarray_tpquery_operator_oid = extension_owned_oid(
			OperatorRelationId,
			cache->textarray_tpquery_operator_oid,
			extension_oid);
	cache->textarray_text_operator_oid = GetSysCacheOid4(
			OPERNAMENSP,
			Anum_pg_operator_oid,
			CStringGetDatum("<@>"),
			ObjectIdGetDatum(TEXTARRAYOID),
			ObjectIdGetDatum(TEXTOID),
			ObjectIdGetDatum(schema_oid));
	cache->textarray_text_operator_oid = extension_owned_oid(
			OperatorRelationId,
			cache->textarray_text_operator_oid,
			extension_oid);
	if (OidIsValid(cache->rowquery_type_oid))
	{
		Oid		   args[]	= {cache->rowquery_type_oid, REGCLASSOID};
		oidvector *argtypes = buildoidvector(args, lengthof(args));

		cache->check_row_index_func_oid = GetSysCacheOid3(
				PROCNAMEARGSNSP,
				Anum_pg_proc_oid,
				CStringGetDatum("bm25_check_row_index"),
				PointerGetDatum(argtypes),
				ObjectIdGetDatum(schema_oid));
		cache->check_row_index_func_oid = extension_owned_oid(
				ProcedureRelationId,
				cache->check_row_index_func_oid,
				extension_oid);
		pfree(argtypes);
		cache->record_tpquery_operator_oid = GetSysCacheOid4(
				OPERNAMENSP,
				Anum_pg_operator_oid,
				CStringGetDatum("<@>"),
				ObjectIdGetDatum(RECORDOID),
				ObjectIdGetDatum(cache->rowquery_type_oid),
				ObjectIdGetDatum(schema_oid));
		cache->record_tpquery_operator_oid = extension_owned_oid(
				OperatorRelationId,
				cache->record_tpquery_operator_oid,
				extension_oid);
	}

	{
		Oid bm25field_oid = GetSysCacheOid2(
				TYPENAMENSP,
				Anum_pg_type_oid,
				CStringGetDatum("bm25field"),
				ObjectIdGetDatum(schema_oid));

		bm25field_oid = extension_owned_oid(
				TypeRelationId, bm25field_oid, extension_oid);
		if (OidIsValid(bm25field_oid))
		{
			Oid		   args[]		= {TEXTOID, get_array_type(bm25field_oid)};
			Oid		   field_args[] = {TEXTOID, TEXTOID, ANYCOMPATIBLEOID};
			oidvector *argtypes		= buildoidvector(args, lengthof(args));

			cache->bm25_query_func_oid = GetSysCacheOid3(
					PROCNAMEARGSNSP,
					Anum_pg_proc_oid,
					CStringGetDatum("bm25_query"),
					PointerGetDatum(argtypes),
					ObjectIdGetDatum(schema_oid));
			cache->bm25_query_func_oid = extension_owned_oid(
					ProcedureRelationId,
					cache->bm25_query_func_oid,
					extension_oid);
			pfree(argtypes);
			argtypes = buildoidvector(field_args, lengthof(field_args));
			cache->bm25_field_func_oid = GetSysCacheOid3(
					PROCNAMEARGSNSP,
					Anum_pg_proc_oid,
					CStringGetDatum("bm25_field"),
					PointerGetDatum(argtypes),
					ObjectIdGetDatum(schema_oid));
			cache->bm25_field_func_oid = extension_owned_oid(
					ProcedureRelationId,
					cache->bm25_field_func_oid,
					extension_oid);
			pfree(argtypes);
		}
	}
	{
		Oid		   args[]	= {TEXTOID, TEXTOID};
		oidvector *argtypes = buildoidvector(args, lengthof(args));

		cache->to_bm25query_func_oid = GetSysCacheOid3(
				PROCNAMEARGSNSP,
				Anum_pg_proc_oid,
				CStringGetDatum("to_bm25query"),
				PointerGetDatum(argtypes),
				ObjectIdGetDatum(schema_oid));
		cache->to_bm25query_func_oid = extension_owned_oid(
				ProcedureRelationId,
				cache->to_bm25query_func_oid,
				extension_oid);
		pfree(argtypes);
	}

	/*
	 * Resolve the scan-local score stub in the extension namespace by OID.
	 * The planner injects this call into plans on the user's behalf, so it
	 * must neither follow the user's search_path (a role with CREATE on an
	 * earlier schema could supply its own function) nor require the user to
	 * hold USAGE on the extension schema (a name-based lookup would).
	 */
	{
		Oid argtype = INTERNALOID;

		cache->score_stub_func_oid = GetSysCacheOid3(
				PROCNAMEARGSNSP,
				Anum_pg_proc_oid,
				CStringGetDatum("bm25_get_current_score"),
				PointerGetDatum(buildoidvector(&argtype, 1)),
				ObjectIdGetDatum(schema_oid));
		cache->score_stub_func_oid = extension_owned_oid(
				ProcedureRelationId,
				cache->score_stub_func_oid,
				extension_oid);

		/*
		 * Until ALTER EXTENSION UPDATE adds the internal overload, the
		 * planner can pass this argument to the legacy no-argument function
		 * OID. Direct SQL calls have no arguments and are rejected by C.
		 */
		if (!OidIsValid(cache->score_stub_func_oid))
			cache->score_stub_func_oid = GetSysCacheOid3(
					PROCNAMEARGSNSP,
					Anum_pg_proc_oid,
					CStringGetDatum("bm25_get_current_score"),
					PointerGetDatum(buildoidvector(NULL, 0)),
					ObjectIdGetDatum(schema_oid));
		cache->score_stub_func_oid = extension_owned_oid(
				ProcedureRelationId,
				cache->score_stub_func_oid,
				extension_oid);
	}

	{
		Oid *slots[] =
				{&cache->partition_score_func_oid,
				 &cache->partition_array_score_func_oid,
				 &cache->anchor_score_func_oid,
				 &cache->anchor_array_score_func_oid};

		for (int i = 0; i < 4; i++)
		{
			Oid args[] =
					{i % 2 ? TEXTARRAYOID : TEXTOID,
					 cache->tpquery_type_oid,
					 INTERNALOID,
					 ANYOID};
			oidvector *argtypes = buildoidvector(args, i < 2 ? 3 : 4);

			*slots[i] = GetSysCacheOid3(
					PROCNAMEARGSNSP,
					Anum_pg_proc_oid,
					CStringGetDatum(
							i % 2 ? "bm25_textarray_bm25query_score"
								  : "bm25_text_bm25query_score"),
					PointerGetDatum(argtypes),
					ObjectIdGetDatum(schema_oid));
			*slots[i] = extension_owned_oid(
					ProcedureRelationId, *slots[i], extension_oid);
			pfree(argtypes);
		}
	}

	return true;
}

typedef enum FieldProviderState
{
	FIELD_PROVIDER_CHECKING,
	FIELD_PROVIDER_NO,
	FIELD_PROVIDER_YES,
	/* No so far, but it relied on an ancestor still being checked. */
	FIELD_PROVIDER_TENTATIVE
} FieldProviderState;

typedef struct FieldProviderEntry
{
	Oid				   funcid;
	FieldProviderState state;
} FieldProviderEntry;

typedef struct WeightWrapperEntry
{
	Oid	  funcid;
	Oid	  userid;
	char *search_path;
	bool  veto;
} WeightWrapperEntry;

static void
reset_field_provider_cache(void)
{
	if (field_provider_cache != NULL)
		hash_destroy(field_provider_cache);
	field_provider_cache = NULL;
	if (weight_wrapper_context != NULL)
		MemoryContextDelete(weight_wrapper_context);
	weight_wrapper_context = NULL;
	weight_wrapper_cache   = NULL;
	weight_wrapper_generation++;
}

/*
 * Defaults are catalog expressions, not parsed call arguments. Check only a
 * function whose omitted defaults the statement can actually use, and memoize
 * the transitive dependency result by OID.
 */
static bool
is_field_provider_walk(Oid funcid, Oid field_oid, bool *tentative)
{
	FieldProviderEntry *entry;
	HeapTuple			proc;
	Relation			deps;
	ScanKeyData			keys[2];
	SysScanDesc			scan;
	HeapTuple			tuple;
	HASHCTL				ctl =
			{.keysize = sizeof(Oid), .entrysize = sizeof(FieldProviderEntry)};
	bool found;
	bool provides = false;
	bool pending  = false;

	check_stack_depth();
	CHECK_FOR_INTERRUPTS();
	if (!OidIsValid(funcid) || !OidIsValid(field_oid))
		return false;
	if (funcid == field_oid)
		return true;
	if (funcid < FirstNormalObjectId)
		return false;
	if (field_provider_cache == NULL)
	{
		MemoryContext old = MemoryContextSwitchTo(CacheMemoryContext);

		field_provider_cache = hash_create(
				"BM25 field default providers",
				32,
				&ctl,
				HASH_ELEM | HASH_BLOBS);
		MemoryContextSwitchTo(old);
	}
	entry = hash_search(field_provider_cache, &funcid, HASH_ENTER, &found);
	if (found)
	{
		if (entry->state == FIELD_PROVIDER_CHECKING ||
			entry->state == FIELD_PROVIDER_TENTATIVE)
			*tentative = true;
		return entry->state == FIELD_PROVIDER_YES;
	}
	entry->state = FIELD_PROVIDER_CHECKING;

	proc = SearchSysCache1(PROCOID, ObjectIdGetDatum(funcid));
	if (!HeapTupleIsValid(proc) ||
		((Form_pg_proc)GETSTRUCT(proc))->pronargdefaults == 0)
	{
		if (HeapTupleIsValid(proc))
			ReleaseSysCache(proc);
		entry->state = FIELD_PROVIDER_NO;
		return false;
	}
	ReleaseSysCache(proc);

	deps = table_open(DependRelationId, AccessShareLock);
	ScanKeyInit(
			&keys[0],
			Anum_pg_depend_classid,
			BTEqualStrategyNumber,
			F_OIDEQ,
			ObjectIdGetDatum(ProcedureRelationId));
	ScanKeyInit(
			&keys[1],
			Anum_pg_depend_objid,
			BTEqualStrategyNumber,
			F_OIDEQ,
			ObjectIdGetDatum(funcid));
	scan = systable_beginscan(
			deps, DependDependerIndexId, true, NULL, 2, keys);
	while (HeapTupleIsValid(tuple = systable_getnext(scan)))
	{
		Form_pg_depend dep = (Form_pg_depend)GETSTRUCT(tuple);

		CHECK_FOR_INTERRUPTS();
		if (dep->refclassid == ProcedureRelationId &&
			(dep->refobjid == field_oid ||
			 is_field_provider_walk(dep->refobjid, field_oid, &pending)))
		{
			provides = true;
			break;
		}
	}
	systable_endscan(scan);
	table_close(deps, AccessShareLock);
	entry = hash_search(field_provider_cache, &funcid, HASH_FIND, NULL);
	Assert(entry != NULL);
	if (provides)
		entry->state = FIELD_PROVIDER_YES;
	else if (pending)
	{
		entry->state = FIELD_PROVIDER_TENTATIVE;
		*tentative	 = true;
	}
	else
		entry->state = FIELD_PROVIDER_NO;
	return provides;
}

/*
 * Settle the answers that depended on an ancestor of this walk.  Every such
 * ancestor lies on the path from the root, so if the root is not a provider
 * none of them is, and the tentative answers are final.  Otherwise forget
 * them: a later walk recomputes them once nothing is in progress.
 */
static void
settle_field_provider_walk(bool root_provides)
{
	HASH_SEQ_STATUS		status;
	FieldProviderEntry *entry;

	hash_seq_init(&status, field_provider_cache);
	while ((entry = hash_seq_search(&status)) != NULL)
	{
		if (entry->state != FIELD_PROVIDER_TENTATIVE)
			continue;
		if (root_provides)
			hash_search(
					field_provider_cache, &entry->funcid, HASH_REMOVE, NULL);
		else
			entry->state = FIELD_PROVIDER_NO;
	}
}

/* An interrupted walk must not leave entries marked in progress. */
static bool
is_field_provider(Oid funcid, Oid field_oid)
{
	bool provides;
	bool tentative = false;

	PG_TRY();
	{
		provides = is_field_provider_walk(funcid, field_oid, &tentative);
		if (tentative && field_provider_cache != NULL)
			settle_field_provider_walk(provides);
	}
	PG_CATCH();
	{
		reset_field_provider_cache();
		PG_RE_THROW();
	}
	PG_END_TRY();
	return provides;
}

/*
 * Get BM25 OIDs with caching.
 * Returns false if extension is not installed.
 */
static bool
get_bm25_oids(BM25OidCache *cache)
{
	/* Register invalidation callbacks on first call */
	if (!invalidation_registered)
	{
		CacheRegisterSyscacheCallback(
				AMOID, bm25_cache_invalidation_callback, (Datum)0);
		CacheRegisterSyscacheCallback(
				TYPEOID, bm25_cache_invalidation_callback, (Datum)0);
		CacheRegisterSyscacheCallback(
				OPEROID, bm25_cache_invalidation_callback, (Datum)0);
		CacheRegisterSyscacheCallback(
				PROCOID, bm25_cache_invalidation_callback, (Datum)0);
		/*
		 * Older PG17 releases have no extension syscache.  Their AM/type/
		 * operator invalidations also cover extension create/drop; this
		 * extension is not relocatable.  Do not use the PG17 backpatch:
		 * binaries built with newer headers may run on older minors
		 * where its cache ID does not exist.
		 */
#if PG_VERSION_NUM >= 180000
		CacheRegisterSyscacheCallback(
				EXTENSIONOID, bm25_cache_invalidation_callback, (Datum)0);
#endif
		invalidation_registered = true;
	}

	/* Fast path: use cached result */
	switch (oid_cache_state)
	{
	case CACHE_NOT_FOUND:
		return false;
	case CACHE_VALID:
		*cache = cached_oids;
		return true;
	case CACHE_UNKNOWN:
		break;
	}

	reset_field_provider_cache();

	/* Do the actual lookup */
	if (!lookup_bm25_oids_internal(cache))
	{
		oid_cache_state = CACHE_NOT_FOUND;
		return false;
	}

	cached_oids		= *cache;
	oid_cache_state = CACHE_VALID;
	return true;
}

/*
 * Whether the extension's SQL defines the overloads that carry a row's
 * partition.  A new binary lacks them until ALTER EXTENSION ... UPDATE.
 */
bool
tp_partition_scoring_available(void)
{
	BM25OidCache oids;

	return get_bm25_oids(&oids) && OidIsValid(oids.partition_score_func_oid) &&
		   OidIsValid(oids.partition_array_score_func_oid);
}

/* A varchar column reaches a text operator through a binary relabel. */
static Node *
strip_relabels(Node *node)
{
	while (node != NULL && IsA(node, RelabelType))
		node = (Node *)((RelabelType *)node)->arg;
	return node;
}

/*
 * Find BM25 index for a column.
 */
static Oid
find_bm25_index_for_column(Oid relid, AttrNumber attnum, Oid bm25_am_oid)
{
	Relation	indexRelation;
	SysScanDesc scan;
	HeapTuple	indexTuple;
	Oid			result			= InvalidOid;
	Oid			later_key_index = InvalidOid;
	int			index_count		= 0;
	int			partial_skipped = 0;
	ScanKeyData scanKey;

	if (!OidIsValid(bm25_am_oid))
		return InvalidOid;

	indexRelation = table_open(IndexRelationId, AccessShareLock);

	ScanKeyInit(
			&scanKey,
			Anum_pg_index_indrelid,
			BTEqualStrategyNumber,
			F_OIDEQ,
			ObjectIdGetDatum(relid));

	scan = systable_beginscan(
			indexRelation, IndexIndrelidIndexId, true, NULL, 1, &scanKey);

	while ((indexTuple = systable_getnext(scan)) != NULL)
	{
		Form_pg_index indexForm = (Form_pg_index)GETSTRUCT(indexTuple);
		Oid			  indexOid	= indexForm->indexrelid;
		HeapTuple	  classTuple;
		Form_pg_class classForm;

		classTuple = SearchSysCache1(RELOID, ObjectIdGetDatum(indexOid));
		if (!HeapTupleIsValid(classTuple))
			continue;

		classForm = (Form_pg_class)GETSTRUCT(classTuple);

		if (classForm->relam == bm25_am_oid)
		{
			int keypos = 0;

			for (int i = 0; i < indexForm->indnatts; i++)
			{
				if (indexForm->indkey.values[i] == attnum)
				{
					keypos = i + 1;
					break;
				}
			}

			/*
			 * An untyped query always scores the first key; skip partial
			 * indexes, which users must name explicitly via to_bm25query.
			 */
			if (keypos > 1 && !OidIsValid(later_key_index))
				later_key_index = indexOid;
			else if (
					keypos == 1 &&
					!heap_attisnull(indexTuple, Anum_pg_index_indpred, NULL))
				partial_skipped++;
			else if (keypos == 1)
			{
				index_count++;
				if (result == InvalidOid)
					result = indexOid;
			}
		}
		ReleaseSysCache(classTuple);
	}

	systable_endscan(scan);
	table_close(indexRelation, AccessShareLock);

	if (index_count == 0 && partial_skipped == 0 &&
		OidIsValid(later_key_index))
		tp_report_first_key_error(later_key_index, attnum, false);

	if (index_count > 1)
		ereport(WARNING,
				(errmsg("multiple BM25 indexes exist on the same column"),
				 errhint("Use explicit to_bm25query('query', 'index_name') "
						 "to specify which index to use.")));

	if (index_count == 0 && partial_skipped > 0)
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("no non-partial BM25 index found "
						"for this column "
						"(%d partial index(es) skipped)",
						partial_skipped),
				 errhint("Use to_bm25query('query', "
						 "'index_name') to specify which "
						 "partial index to use.")));

	return result;
}

/*
 * Extract relation OID and attribute number from a Var node.
 */
static bool
get_var_relation_and_attnum(
		Var *var, Query *query, Oid *relid, AttrNumber *attnum)
{
	RangeTblEntry *rte;

	if (var->varno < 1 || var->varno > list_length(query->rtable))
		return false;

	rte = rt_fetch(var->varno, query->rtable);
	if (rte->rtekind != RTE_RELATION)
		return false;

	*relid	= rte->relid;
	*attnum = var->varattno;
	return true;
}

/*
 * Extract relation OID from an arbitrary expression.
 * Returns InvalidOid if vars reference multiple relations
 * or none. Sets *varno_out to the varno of the relation.
 */
static Oid
get_expr_relid(Node *expr, Query *query, Index *varno_out)
{
	List	 *vars;
	ListCell *lc;
	Oid		  relid = InvalidOid;
	Index	  varno = 0;

	vars = pull_var_clause(expr, 0);
	if (vars == NIL)
		return InvalidOid;

	foreach (lc, vars)
	{
		Var			  *var = (Var *)lfirst(lc);
		RangeTblEntry *rte;

		if (var->varlevelsup != 0)
		{
			list_free(vars);
			return InvalidOid;
		}

		if (var->varno < 1 || var->varno > list_length(query->rtable))
		{
			list_free(vars);
			return InvalidOid;
		}

		rte = rt_fetch(var->varno, query->rtable);
		if (rte->rtekind != RTE_RELATION)
		{
			list_free(vars);
			return InvalidOid;
		}

		if (relid == InvalidOid)
		{
			relid = rte->relid;
			varno = var->varno;
		}
		else if (rte->relid != relid)
		{
			list_free(vars);
			return InvalidOid;
		}
	}

	list_free(vars);
	if (varno_out)
		*varno_out = varno;
	return relid;
}

/*
 * Find BM25 index OID from a Var node representing the indexed column.
 */
static Oid
find_index_for_var(Var *var, ResolveIndexContext *context)
{
	Oid		   relid;
	AttrNumber attnum;

	if (!get_var_relation_and_attnum(var, context->query, &relid, &attnum))
		return InvalidOid;

	return find_bm25_index_for_column(
			relid, attnum, context->oid_cache->bm25_am_oid);
}

/*
 * Find BM25 index matching an expression on a relation.
 * For plain Var, delegates to find_bm25_index_for_column.
 * For complex expressions, compares expression trees.
 * With strip_relabel, also looks under a RelabelType if nothing matches.
 */
static Oid
find_bm25_index_for_expr(
		Node *expr,
		Oid	  relid,
		Index varno,
		Oid	  bm25_am_oid,
		bool  strip_relabel)
{
	Relation	indexRelation;
	SysScanDesc scan;
	HeapTuple	indexTuple;
	Oid			result			= InvalidOid;
	int			index_count		= 0;
	int			partial_skipped = 0;
	ScanKeyData scanKey;

	if (!OidIsValid(bm25_am_oid))
		return InvalidOid;

	/* Fast path: plain column reference */
	if (IsA(expr, Var))
	{
		Var *var = (Var *)expr;

		return find_bm25_index_for_column(relid, var->varattno, bm25_am_oid);
	}

	/* Slow path: expression comparison */
	indexRelation = table_open(IndexRelationId, AccessShareLock);

	ScanKeyInit(
			&scanKey,
			Anum_pg_index_indrelid,
			BTEqualStrategyNumber,
			F_OIDEQ,
			ObjectIdGetDatum(relid));

	scan = systable_beginscan(
			indexRelation, IndexIndrelidIndexId, true, NULL, 1, &scanKey);

	while ((indexTuple = systable_getnext(scan)) != NULL)
	{
		Form_pg_index indexForm = (Form_pg_index)GETSTRUCT(indexTuple);
		Oid			  indexOid	= indexForm->indexrelid;
		HeapTuple	  classTuple;
		Oid			  indexAmOid;

		classTuple = SearchSysCache1(RELOID, ObjectIdGetDatum(indexOid));
		if (!HeapTupleIsValid(classTuple))
			continue;
		indexAmOid = ((Form_pg_class)GETSTRUCT(classTuple))->relam;
		ReleaseSysCache(classTuple);

		if (indexAmOid != bm25_am_oid)
			continue;

		/* Must be an expression index */
		if (indexForm->indkey.values[0] != 0)
			continue;

		/*
		 * Skip partial indexes for implicit resolution.
		 * Users must name them explicitly via
		 * to_bm25query.
		 */
		{
			Datum predDatum;
			bool  predNull;

			predDatum = SysCacheGetAttr(
					INDEXRELID, indexTuple, Anum_pg_index_indpred, &predNull);
			(void)predDatum;
			if (!predNull)
			{
				partial_skipped++;
				continue;
			}
		}

		{
			Datum exprDatum;
			bool  isnull;
			List *idx_exprs;
			Node *idx_expr;

			exprDatum = SysCacheGetAttr(
					INDEXRELID, indexTuple, Anum_pg_index_indexprs, &isnull);
			if (isnull)
				continue;

			idx_exprs = (List *)stringToNode(TextDatumGetCString(exprDatum));
			if (idx_exprs == NIL)
				continue;

			idx_expr = (Node *)linitial(idx_exprs);

			/*
			 * pg_index stores expressions with varno=1.
			 * Normalize to match the query's varno.
			 */
			ChangeVarNodes(idx_expr, 1, varno, 0);

			if (equal(idx_expr, expr))
			{
				index_count++;
				if (result == InvalidOid)
					result = indexOid;
			}
		}
	}

	systable_endscan(scan);
	table_close(indexRelation, AccessShareLock);

	/*
	 * <@> takes text, so the parser puts a RelabelType on a varchar or domain
	 * operand.  The index definition may not have it, so look underneath.
	 */
	if (index_count == 0 && strip_relabel && IsA(expr, RelabelType))
	{
		result = find_bm25_index_for_expr(
				(Node *)castNode(RelabelType, expr)->arg,
				relid,
				varno,
				bm25_am_oid,
				strip_relabel);
		if (OidIsValid(result))
			return result;
	}

	if (index_count > 1)
		ereport(WARNING,
				(errmsg("multiple BM25 indexes match the "
						"expression"),
				 errhint("Use explicit to_bm25query('query',"
						 " 'index_name') to specify which "
						 "index.")));

	if (index_count == 0 && partial_skipped > 0)
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("no non-partial BM25 index found "
						"for this expression "
						"(%d partial index(es) skipped)",
						partial_skipped),
				 errhint("Use to_bm25query('query', "
						 "'index_name') to specify which "
						 "partial index to use.")));

	return result;
}

/*
 * Create a new tpquery Const with the resolved index OID.
 */
static Const *
create_resolved_tpquery_const(Const *original, Oid index_oid)
{
	TpQuery *old_tpquery = (TpQuery *)DatumGetPointer(original->constvalue);
	char	*query_text	 = get_tpquery_text(old_tpquery);
	TpQuery *new_tpquery = create_tpquery(query_text, index_oid);

	return makeConst(
			original->consttype,
			original->consttypmod,
			original->constcollid,
			-1, /* bm25query is variable-length, including private hints */
			PointerGetDatum(new_tpquery),
			false,
			false);
}

/*
 * Create a new OpExpr with the given arguments.
 */
static OpExpr *
create_opexpr(Oid opno, Node *left, Node *right, Oid inputcollid, int location)
{
	OpExpr *new_opexpr = makeNode(OpExpr);

	new_opexpr->opno		 = opno;
	new_opexpr->opfuncid	 = get_opcode(opno);
	new_opexpr->opresulttype = FLOAT8OID;
	new_opexpr->opretset	 = false;
	new_opexpr->opcollid	 = InvalidOid;
	new_opexpr->inputcollid	 = inputcollid;
	new_opexpr->args		 = list_make2(copyObject(left), right);
	new_opexpr->location	 = location;

	return new_opexpr;
}

/*
 * Inspect a literal bm25_query for scan checks, but keep the STABLE call
 * in the plan. A new index earlier in search_path can shadow the name
 * without invalidating the original index or the plan.
 */
Const *
tp_scan_query_constant(Node *right)
{
	BM25OidCache oids;
	Const		*value;
	FuncExpr	*func;
	Node		*query;
	int16		 typlen;
	bool		 typbyval;
	Oid			 result_type;

	if (right == NULL)
		return NULL;
	if (IsA(right, Const))
		return (Const *)right;
	if (!get_bm25_oids(&oids))
		return NULL;
	query = right;
	if (IsA(query, RelabelType))
	{
		RelabelType *relabel = (RelabelType *)query;

		if (relabel->resulttype != oids.tpquery_type_oid ||
			exprType((Node *)relabel->arg) != oids.rowquery_type_oid)
			return NULL;
		query = (Node *)relabel->arg;
	}
	if (!IsA(query, FuncExpr))
		return NULL;
	func = (FuncExpr *)query;
	if (func->funcid != oids.bm25_query_func_oid ||
		list_length(func->args) != 2 || !IsA(linitial(func->args), Const) ||
		!IsA(lsecond(func->args), Const))
		return NULL;
	result_type = exprType(right);
	value		= (Const *)evaluate_expr(
			  (Expr *)func, func->funcresulttype, -1, func->funccollid);
	if (IsA(right, RelabelType))
	{
		RelabelType *relabel = (RelabelType *)right;

		value->consttype   = result_type;
		value->consttypmod = relabel->resulttypmod;
		value->constcollid = relabel->resultcollid;
		get_typlenbyval(value->consttype, &typlen, &typbyval);
		value->constlen	  = typlen;
		value->constbyval = typbyval;
	}
	return value;
}

/*
 * coerce_to_target_type drops outer COLLATEs when casting to float8.
 * Peel them before simplification turns them into a Const or RelabelType.
 * Keep the collation of the underlying expression, including a column.
 * Return the original argument for dependency tracking and SQL body probes.
 */
static Node *
field_weight_arg(FuncExpr *field)
{
	ListCell *lc;

	if (list_length(field->args) != 3)
		return NULL;
	foreach (lc, field->args)
	{
		Node		 *arg = lfirst(lc);
		Node		 *input;
		NamedArgExpr *named = IsA(arg, NamedArgExpr) ? (NamedArgExpr *)arg
													 : NULL;

		if ((named ? named->argnumber : foreach_current_index(lc)) != 2)
			continue;
		if (named)
			arg = (Node *)named->arg;
		while (IsA(arg, CollateExpr))
			arg = (Node *)((CollateExpr *)arg)->arg;
		input = arg;
		/*
		 * Simplifying CASE can turn a derived collation into the same
		 * relabel as an outer COLLATE, or erase it altogether. Expose
		 * the cast now. Leave unsafe casts to the normal error path.
		 */
		if (OidIsValid(get_typcollation(exprType(arg))))
		{
			Oid cast;

			if (find_coercion_pathway(
						FLOAT8OID,
						getBaseType(exprType(arg)),
						COERCION_EXPLICIT,
						&cast) == COERCION_PATH_FUNC &&
				func_volatile(cast) == PROVOLATILE_IMMUTABLE &&
				func_parallel(cast) == PROPARALLEL_SAFE)
			{
				arg = coerce_to_target_type(
						NULL,
						arg,
						exprType(arg),
						FLOAT8OID,
						-1,
						COERCION_EXPLICIT,
						COERCE_EXPLICIT_CAST,
						-1);
				assign_expr_collations(NULL, arg);
			}
		}
		if (named)
			named->arg = (Expr *)arg;
		else
			lfirst(lc) = arg;
		return input;
	}
	return NULL;
}

/* Let the same walkers see constructors in omitted arguments before core
 * expands and immediately simplifies them, including named calls. */
static void
expand_field_defaults(FuncExpr *call, Oid field_oid)
{
	HeapTuple tuple;

	if (call->funcid < FirstNormalObjectId)
		return;
	tuple = SearchSysCache1(PROCOID, ObjectIdGetDatum(call->funcid));
	if (!HeapTupleIsValid(tuple))
		elog(ERROR, "cache lookup failed for function %u", call->funcid);
	if (list_length(call->args) < ((Form_pg_proc)GETSTRUCT(tuple))->pronargs &&
		is_field_provider(call->funcid, field_oid))
		call->args = expand_function_arguments(
				call->args, false, call->funcresulttype, tuple);
	ReleaseSysCache(tuple);
}

/* Post-parse literal inspection precedes the normal planner pass. */
static bool
prepare_literal_weight(Node *node, void *context)
{
	BM25OidCache *oids = context;

	if (!node)
		return false;
	if (IsA(node, FuncExpr))
	{
		FuncExpr *call = (FuncExpr *)node;

		if (call->funcid == oids->bm25_field_func_oid)
			field_weight_arg(call);
		else
			expand_field_defaults(call, oids->bm25_field_func_oid);
	}
	return expression_tree_walker(node, prepare_literal_weight, context);
}

/* We also simplify score inputs outside standard_planner. The same SQL
 * function boundaries must hold here, including during index checks. */
static Node *
fold_score_expression(Node *node, BM25OidCache *oids)
{
	Oid	  saved = planning_field_oid;
	Node *result;

	if (saved == oids->bm25_field_func_oid)
		return eval_const_expressions(NULL, node);
	planning_field_oid = oids->bm25_field_func_oid;
	PG_TRY();
	{
		result = eval_const_expressions(NULL, node);
	}
	PG_FINALLY();
	{
		planning_field_oid = saved;
	}
	PG_END_TRY();
	return result;
}

static bool
parse_fold_object_allowed(Oid classid, Oid objectid, Oid extension_oid)
{
	return OidIsValid(objectid) &&
		   (objectid < FirstGenbkiObjectId ||
			getExtensionOfObject(classid, objectid) == extension_oid);
}

static bool
parse_fold_type_allowed(Oid typeid, BM25OidCache *oids)
{
	return parse_fold_object_allowed(
			TypeRelationId, typeid, oids->extension_oid);
}

/* Leave a constructor unresolved when restore has not created its index yet.
 */
static bool
parse_fold_named_index_exists(FuncExpr *call, BM25OidCache *oids)
{
	int		  name_arg;
	Node	 *arg = NULL;
	Const	 *name;
	char	 *index_name;
	Oid		  index_oid;
	ListCell *lc;

	if (call->funcid == oids->to_bm25query_func_oid)
		name_arg = 1;
	else if (call->funcid == oids->bm25_query_func_oid)
		name_arg = 0;
	else
		return true;
	foreach (lc, call->args)
	{
		Node		 *candidate = lfirst(lc);
		NamedArgExpr *named		= IsA(candidate, NamedArgExpr)
										? (NamedArgExpr *)candidate
										: NULL;

		if ((named ? named->argnumber : foreach_current_index(lc)) != name_arg)
			continue;
		arg = named ? (Node *)named->arg : candidate;
		break;
	}
	while (arg && (IsA(arg, RelabelType) || IsA(arg, CollateExpr)))
	{
		if (IsA(arg, RelabelType))
			arg = (Node *)((RelabelType *)arg)->arg;
		else
			arg = (Node *)((CollateExpr *)arg)->arg;
	}
	if (!IsA(arg, Const))
		return false;
	name = (Const *)arg;
	if (name->constisnull)
		return true;
	if (name->consttype != TEXTOID)
		return false;
	index_name = TextDatumGetCString(name->constvalue);
	index_oid  = tp_resolve_index_name_shared(index_name);
	pfree(index_name);
	return OidIsValid(index_oid);
}

/*
 * Built-in routines dispatch to the support functions of their argument
 * types (array and row comparison, casts, domain checks), so every typed
 * node must produce an allowed type.
 */
static bool
parse_fold_node_type_allowed(Node *node, BM25OidCache *oids)
{
	switch (nodeTag(node))
	{
	case T_Const:
	case T_Param:
	case T_FuncExpr:
	case T_OpExpr:
	case T_DistinctExpr:
	case T_NullIfExpr:
	case T_ScalarArrayOpExpr:
	case T_RelabelType:
	case T_CoerceViaIO:
	case T_ArrayCoerceExpr:
	case T_ConvertRowtypeExpr:
	case T_CollateExpr:
	case T_CaseExpr:
	case T_ArrayExpr:
	case T_RowExpr:
	case T_CoalesceExpr:
	case T_MinMaxExpr:
	case T_FieldSelect:
	case T_FieldStore:
	case T_SubscriptingRef:
	case T_CoerceToDomain:
	case T_Aggref:
	case T_WindowFunc:
		return parse_fold_type_allowed(exprType(node), oids);
	default:
		return true;
	}
}

/* eval_const_expressions can invoke routines not represented by FuncExpr. */
static bool
parse_fold_expression_walker(Node *node, void *context)
{
	BM25OidCache *oids = context;

	if (node == NULL)
		return false;
	if (!parse_fold_node_type_allowed(node, oids))
		return true;
	if (IsA(node, FuncExpr))
	{
		FuncExpr *call = (FuncExpr *)node;

		if (!parse_fold_object_allowed(
					ProcedureRelationId, call->funcid, oids->extension_oid) ||
			!parse_fold_named_index_exists(call, oids))
			return true;
	}
	else if (
			IsA(node, OpExpr) || IsA(node, DistinctExpr) ||
			IsA(node, NullIfExpr))
	{
		OpExpr *op = (OpExpr *)node;

		if (!parse_fold_object_allowed(
					OperatorRelationId, op->opno, oids->extension_oid) ||
			!parse_fold_object_allowed(
					ProcedureRelationId,
					OidIsValid(op->opfuncid) ? op->opfuncid
											 : get_opcode(op->opno),
					oids->extension_oid))
			return true;
	}
	else if (IsA(node, ScalarArrayOpExpr))
	{
		ScalarArrayOpExpr *op = (ScalarArrayOpExpr *)node;

		if (!parse_fold_object_allowed(
					OperatorRelationId, op->opno, oids->extension_oid) ||
			!parse_fold_object_allowed(
					ProcedureRelationId,
					OidIsValid(op->opfuncid) ? op->opfuncid
											 : get_opcode(op->opno),
					oids->extension_oid))
			return true;
	}
	else if (IsA(node, MinMaxExpr))
	{
		MinMaxExpr	   *minmax = (MinMaxExpr *)node;
		TypeCacheEntry *typentry;

		typentry = lookup_type_cache(minmax->minmaxtype, TYPECACHE_CMP_PROC);
		if (!parse_fold_type_allowed(minmax->minmaxtype, oids) ||
			!OidIsValid(typentry->cmp_proc) ||
			!parse_fold_object_allowed(
					ProcedureRelationId,
					typentry->cmp_proc,
					oids->extension_oid))
			return true;
	}
	else if (IsA(node, CoerceViaIO))
	{
		CoerceViaIO *coerce = (CoerceViaIO *)node;
		Oid			 outfunc;
		Oid			 infunc;
		Oid			 ioparam;
		bool		 typisvarlena;

		getTypeOutputInfo(
				exprType((Node *)coerce->arg), &outfunc, &typisvarlena);
		getTypeInputInfo(coerce->resulttype, &infunc, &ioparam);
		if (!parse_fold_object_allowed(
					ProcedureRelationId, outfunc, oids->extension_oid) ||
			!parse_fold_object_allowed(
					ProcedureRelationId, infunc, oids->extension_oid))
			return true;
	}
	else if (IsA(node, SubscriptingRef))
	{
		SubscriptingRef *ref = (SubscriptingRef *)node;
		Oid				 elemtype;
		Oid handler = get_typsubscript(ref->refcontainertype, &elemtype);

		if (!OidIsValid(handler) ||
			!parse_fold_object_allowed(
					ProcedureRelationId, handler, oids->extension_oid))
			return true;
	}
	else if (IsA(node, WindowFunc))
	{
		WindowFunc *func = (WindowFunc *)node;

		if (!parse_fold_object_allowed(
					ProcedureRelationId, func->winfnoid, oids->extension_oid))
			return true;
	}
	else if (IsA(node, Aggref))
	{
		Aggref *agg = (Aggref *)node;

		if (!parse_fold_object_allowed(
					ProcedureRelationId, agg->aggfnoid, oids->extension_oid))
			return true;
	}

	return expression_tree_walker(node, parse_fold_expression_walker, context);
}

static Node *
fold_parse_score_expression(Node *node, BM25OidCache *oids)
{
	if (parse_fold_expression_walker(node, oids))
		return node;
	return fold_score_expression(node, oids);
}

/*
 * Transform text <@> bm25query with unresolved index.
 * Returns transformed OpExpr or NULL if no transformation needed.
 * Also validates that explicit indexes are on the correct column.
 */
static Node *
transform_tpquery_opexpr(OpExpr *opexpr, ResolveIndexContext *context)
{
	BM25OidCache *oids = context->oid_cache;
	Node		 *left;
	Node		 *right;
	Const		 *constNode;
	TpQuery		 *tpquery;
	Oid			  index_oid;
	Const		 *new_const;

	if (opexpr->opno != oids->text_tpquery_operator_oid &&
		opexpr->opno != oids->textarray_tpquery_operator_oid)
		return NULL;

	if (list_length(opexpr->args) != 2)
		return NULL;

	left  = linitial(opexpr->args);
	right = lsecond(opexpr->args);

	/* Try to simplify function calls (e.g., to_bm25query()) to constants */
	if (IsA(right, FuncExpr))
	{
		/* Inspection must not freeze a catalog default in a stored query. */
		right = copyObject(right);
		prepare_literal_weight(right, oids);
		right = context->plan_time ? fold_score_expression(right, oids)
								   : fold_parse_score_expression(right, oids);
	}
	constNode = tp_scan_query_constant(right);
	if (!constNode || constNode->consttype != oids->tpquery_type_oid ||
		constNode->constisnull)
		return NULL;

	tpquery = (TpQuery *)DatumGetPointer(constNode->constvalue);

	/*
	 * Reject constant left operands (no table column refs).
	 * Expression index operands contain Var nodes referencing
	 * table columns; a bare constant like 'hello' does not.
	 */
	if (!IsA(left, Var) && !contain_var_clause(left))
	{
		ereport(ERROR,
				(errcode(ERRCODE_WRONG_OBJECT_TYPE),
				 errmsg("left operand of <@> must reference "
						"a table column"),
				 errhint("Use column_name <@> bm25query, not "
						 "a constant.")));
	}

	/*
	 * If the bm25query has an explicit index, validate that the
	 * index matches the column or expression being queried.
	 */
	if (OidIsValid(tpquery->index_oid))
	{
		Node *column = strip_relabels(left);

		if (IsA(column, Var))
		{
			Var		  *var = (Var *)column;
			Oid		   relid;
			AttrNumber attnum;

			if (get_var_relation_and_attnum(
						var, context->query, &relid, &attnum))
			{
				int keypos = tp_anchor_key_position(
						tpquery->index_oid, relid, attnum);

				/* An untyped query trusts a coerced column, as before. */
				if (keypos <= 0 &&
					(column == left || tpquery_is_multifield(tpquery)))
					tp_report_not_on_column_error(
							tpquery->index_oid, relid, attnum);
				if (keypos > 1 && !tpquery_is_multifield(tpquery))
					tp_report_first_key_error(
							tpquery->index_oid,
							tp_index_key_attno(
									tpquery->index_oid, keypos, NULL),
							false);
			}
		}

		/*
		 * For expressions, trust the user's explicit index
		 * specification. Full validation would require
		 * deserializing pg_index.indexprs and comparing
		 * trees, but the user explicitly named the index.
		 */
		return NULL; /* Already resolved */
	}

	/*
	 * Implicit index resolution: find a BM25 index that
	 * matches the left operand.
	 */
	if (tpquery_is_multifield(tpquery))
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("typed bm25query requires an index name")));

	if (IsA(left, Var))
	{
		index_oid = find_index_for_var((Var *)left, context);
	}
	else
	{
		Index varno;
		Oid	  relid;

		/*
		 * Don't look under a RelabelType.  ORDER BY already works there
		 * without an index OID, and storing one can break a query on an
		 * inherited table or a view whose index is recreated.
		 */
		relid = get_expr_relid(left, context->query, &varno);
		if (OidIsValid(relid))
			index_oid = find_bm25_index_for_expr(
					left,
					relid,
					varno,
					context->oid_cache->bm25_am_oid,
					false);
		else
			index_oid = InvalidOid;
	}

	if (!OidIsValid(index_oid))
		return NULL;

	new_const = create_resolved_tpquery_const(constNode, index_oid);
	return (Node *)create_opexpr(
			opexpr->opno,
			left,
			(Node *)new_const,
			opexpr->inputcollid,
			opexpr->location);
}

/*
 * Transform text <@> text to text <@> bm25query.
 * Returns transformed OpExpr or NULL if no transformation needed.
 */
static Node *
transform_text_text_opexpr(OpExpr *opexpr, ResolveIndexContext *context)
{
	BM25OidCache *oids = context->oid_cache;
	Node		 *left;
	Node		 *right;
	Const		 *text_const;
	Oid			  index_oid;
	char		 *query_text;
	TpQuery		 *tpquery;
	Const		 *tpquery_const;
	bool		  is_text_array_op =
			(opexpr->opno == oids->textarray_text_operator_oid);

	if (opexpr->opno != oids->text_text_operator_oid && !is_text_array_op)
		return NULL;

	if (list_length(opexpr->args) != 2)
		return NULL;

	left  = linitial(opexpr->args);
	right = lsecond(opexpr->args);

	if (!IsA(right, Const))
		return NULL;

	text_const = (Const *)right;

	if (text_const->consttype != TEXTOID || text_const->constisnull)
		return NULL;

	/*
	 * Reject constant left operands (no table column refs).
	 */
	if (!IsA(left, Var) && !contain_var_clause(left))
	{
		ereport(ERROR,
				(errcode(ERRCODE_WRONG_OBJECT_TYPE),
				 errmsg("left operand of <@> must reference "
						"a table column"),
				 errhint("Use column_name <@> 'query text', "
						 "not a constant.")));
	}

	/* Find index: plain column or expression */
	if (IsA(left, Var))
	{
		index_oid = find_index_for_var((Var *)left, context);
	}
	else
	{
		Index varno;
		Oid	  relid;

		relid = get_expr_relid(left, context->query, &varno);
		if (OidIsValid(relid))
			index_oid = find_bm25_index_for_expr(
					left, relid, varno, context->oid_cache->bm25_am_oid, true);
		else
			index_oid = InvalidOid;
	}

	if (!OidIsValid(index_oid))
		return NULL;

	query_text = TextDatumGetCString(text_const->constvalue);
	tpquery	   = create_tpquery(query_text, index_oid);
	pfree(query_text);

	tpquery_const = makeConst(
			oids->tpquery_type_oid,
			-1,
			InvalidOid,
			-1, /* varlena type */
			PointerGetDatum(tpquery),
			false,
			false);

	return (Node *)create_opexpr(
			is_text_array_op ? oids->textarray_tpquery_operator_oid
							 : oids->text_tpquery_operator_oid,
			left,
			(Node *)tpquery_const,
			opexpr->inputcollid,
			opexpr->location);
}

/* Forward declaration */
static void resolve_indexes_in_query(Query *query, bool plan_time);

/*
 * Mutator function to resolve unresolved tpquery constants.
 */
static Node *
resolve_index_mutator(Node *node, void *context_arg)
{
	ResolveIndexContext *context = context_arg;
	Node				*result;

	if (node == NULL)
		return NULL;

	if (IsA(node, OpExpr))
	{
		OpExpr *opexpr = (OpExpr *)node;

		/* Try text <@> bm25query transformation */
		result = transform_tpquery_opexpr(opexpr, context);
		if (result)
			return result;

		/* Try text <@> text transformation */
		result = transform_text_text_opexpr(opexpr, context);
		if (result)
			return result;
	}

	/*
	 * expression_tree_mutator does not descend into SubLink
	 * subselects (they are Query nodes, not expression nodes).
	 * Process them here so implicit resolution works inside
	 * subqueries of DML statements like DELETE and UPDATE.
	 */
	if (IsA(node, SubLink))
	{
		SubLink *sublink = (SubLink *)node;

		if (sublink->subselect && IsA(sublink->subselect, Query))
			resolve_indexes_in_query(
					(Query *)sublink->subselect, context->plan_time);
	}

	return expression_tree_mutator(node, resolve_index_mutator, context);
}

/*
 * Process a single query's target list.
 */
static void
resolve_indexes_in_targetlist(Query *query, ResolveIndexContext *context)
{
	ListCell *lc;

	if (!query->targetList)
		return;

	foreach (lc, query->targetList)
	{
		TargetEntry *tle = (TargetEntry *)lfirst(lc);

		tle->expr = (Expr *)resolve_index_mutator((Node *)tle->expr, context);
	}
}

/*
 * Process subqueries in CTEs and FROM clause.
 */
static void
resolve_indexes_in_subqueries(Query *query, bool plan_time)
{
	ListCell *lc;

	/* Process CTEs */
	foreach (lc, query->cteList)
	{
		CommonTableExpr *cte = (CommonTableExpr *)lfirst(lc);

		if (cte->ctequery && IsA(cte->ctequery, Query))
			resolve_indexes_in_query((Query *)cte->ctequery, plan_time);
	}

	/* Process FROM subqueries */
	foreach (lc, query->rtable)
	{
		RangeTblEntry *rte = (RangeTblEntry *)lfirst(lc);

		if (rte->rtekind == RTE_SUBQUERY && rte->subquery)
			resolve_indexes_in_query(rte->subquery, plan_time);
	}
}

static void
resolve_indexes_in_query(Query *query, bool plan_time)
{
	ResolveIndexContext context;
	BM25OidCache		oid_cache;

	if (!get_bm25_oids(&oid_cache))
		return;

	context.query	  = query;
	context.oid_cache = &oid_cache;
	context.plan_time = plan_time;

	/* Process target list */
	resolve_indexes_in_targetlist(query, &context);

	/* Process WHERE clause */
	if (query->jointree && query->jointree->quals)
		query->jointree->quals =
				resolve_index_mutator(query->jointree->quals, &context);

	/* Process HAVING clause */
	if (query->havingQual)
		query->havingQual = resolve_index_mutator(query->havingQual, &context);

	/* Process subqueries */
	resolve_indexes_in_subqueries(query, plan_time);
}

/*
 * Post parse analysis hook function.
 *
 * Performance note: For non-BM25 queries, this does minimal work - just a
 * cached OID lookup and a quick walk of expressions to check operator OIDs.
 * Expensive operations (syscache lookups, index resolution) only happen
 * for actual BM25 operator expressions.
 */
static void
tp_post_parse_analyze_hook(
		ParseState *pstate		pg_attribute_unused(),
		Query				   *query,
		TP_JUMBLE_STATE *jstate pg_attribute_unused())
{
	/*
	 * Skip index resolution if we're not in a valid transaction state.
	 * This happens when a statement is parsed after an error in a
	 * transaction block (e.g., ROLLBACK after a failed query). In that
	 * state, catalog lookups are forbidden.
	 */
	if (IsTransactionState() && !IsBinaryUpgrade)
		resolve_indexes_in_query(query, false);

	if (prev_post_parse_analyze_hook)
		prev_post_parse_analyze_hook(pstate, query, jstate);
}

/* ============================================================================
 * Planner hook: Replace BM25 score expressions with stub function
 * ============================================================================
 */

/*
 * Check if an expression is our BM25 scoring operator (text <@> bm25query).
 */
static bool
is_bm25_score_opexpr(Node *node, BM25OidCache *oids)
{
	OpExpr *opexpr;

	if (!IsA(node, OpExpr))
		return false;

	opexpr = (OpExpr *)node;
	return opexpr->opno == oids->text_tpquery_operator_oid ||
		   opexpr->opno == oids->textarray_tpquery_operator_oid;
}

/*
 * Create a scan-local score accessor. The internal argument prevents SQL
 * callers from requesting another scan's pre-visibility score.
 *
 * The function OID comes from the extension-namespace lookup cached in
 * BM25OidCache, never from a name lookup at plan time. Returns NULL if the
 * stub is unavailable so callers leave the original expression in place.
 */
static FuncExpr *
make_stub_funcexpr(BM25OidCache *oids, int plan_node_id)
{
	FuncExpr *funcexpr;

	if (!OidIsValid(oids->score_stub_func_oid))
		return NULL;

	funcexpr				 = makeNode(FuncExpr);
	funcexpr->funcid		 = oids->score_stub_func_oid;
	funcexpr->funcresulttype = FLOAT8OID;
	funcexpr->funcretset	 = false;
	funcexpr->funcvariadic	 = false;
	funcexpr->funcformat	 = COERCE_EXPLICIT_CALL;
	funcexpr->funccollid	 = InvalidOid;
	funcexpr->inputcollid	 = InvalidOid;
	funcexpr->args			 = list_make1(makeRelabelType(
			  (Expr *)makeConst(
					  INT4OID,
					  -1,
					  InvalidOid,
					  sizeof(int32),
					  Int32GetDatum(plan_node_id),
					  false,
					  true),
			  INTERNALOID,
			  -1,
			  InvalidOid,
			  COERCE_IMPLICIT_CAST));
	funcexpr->location		 = -1;

	return funcexpr;
}

/*
 * Check if the plan contains a BM25 IndexScan that will compute scores.
 */
static bool
plan_has_bm25_indexscan(Plan *plan, BM25OidCache *oids)
{
	ListCell *lc;

	if (plan == NULL)
		return false;

	/* Check if this is a BM25 IndexScan */
	if (IsA(plan, IndexScan))
	{
		IndexScan *indexscan = (IndexScan *)plan;
		Oid		   indexamid;
		HeapTuple  classTuple;

		/* Look up the index's access method */
		classTuple =
				SearchSysCache1(RELOID, ObjectIdGetDatum(indexscan->indexid));
		if (HeapTupleIsValid(classTuple))
		{
			Form_pg_class classForm = (Form_pg_class)GETSTRUCT(classTuple);

			indexamid = classForm->relam;
			ReleaseSysCache(classTuple);

			if (indexamid == oids->bm25_am_oid)
				return true;
		}
	}

	/* Recurse into child plans */
	if (plan_has_bm25_indexscan(plan->lefttree, oids))
		return true;
	if (plan_has_bm25_indexscan(plan->righttree, oids))
		return true;

	/* Handle plan-specific children */
	switch (nodeTag(plan))
	{
	case T_Append:
	{
		Append *append = (Append *)plan;

		foreach (lc, append->appendplans)
			if (plan_has_bm25_indexscan((Plan *)lfirst(lc), oids))
				return true;
	}
	break;

	case T_MergeAppend:
	{
		MergeAppend *merge = (MergeAppend *)plan;

		foreach (lc, merge->mergeplans)
			if (plan_has_bm25_indexscan((Plan *)lfirst(lc), oids))
				return true;
	}
	break;

	case T_SubqueryScan:
	{
		SubqueryScan *subquery = (SubqueryScan *)plan;

		if (plan_has_bm25_indexscan(subquery->subplan, oids))
			return true;
	}
	break;

	case T_CustomScan:
	{
		CustomScan *cscan = (CustomScan *)plan;

		foreach (lc, cscan->custom_plans)
			if (plan_has_bm25_indexscan((Plan *)lfirst(lc), oids))
				return true;
	}
	break;

	default:
		break;
	}

	return false;
}

typedef struct ScoreOuterContext
{
	Plan *outer;
	bool  unmatched;
} ScoreOuterContext;

static Node *
score_expr_for_outer(Node *node, void *arg)
{
	ScoreOuterContext *context = arg;

	if (node == NULL)
		return NULL;
	if (IsA(node, Var))
	{
		Var			*var = (Var *)node;
		TargetEntry *tle;

		if (var->varno != OUTER_VAR || var->varlevelsup != 0 ||
			var->varattno <= 0 ||
			(tle = get_tle_by_resno(
					 context->outer->targetlist, var->varattno)) == NULL)
		{
			context->unmatched = true;
			return copyObject(node);
		}
		return (Node *)copyObject(tle->expr);
	}
	return expression_tree_mutator(node, score_expr_for_outer, context);
}

/*
 * Prove that this expression belongs to a still-current ordered tuple.
 * Buffering/reordering nodes must carry a projected score, not read a scan
 * that may already have advanced beyond the row being projected.
 */
static IndexScan *
score_source_for_expr(Plan *plan, Node *expr, BM25OidCache *oids)
{
	ScoreOuterContext context = {.outer = plan->lefttree};

	CHECK_FOR_INTERRUPTS();
	check_stack_depth();
	if (IsA(plan, IndexScan))
	{
		IndexScan *scan = (IndexScan *)plan;

		if (list_length(scan->indexorderbyorig) == 1 &&
			equal(expr, linitial(scan->indexorderbyorig)) &&
			plan_has_bm25_indexscan(plan, oids))
			return scan;
		return NULL;
	}

	switch (nodeTag(plan))
	{
	case T_Result:
	case T_Limit:
		break;
	case T_NestLoop:
		switch (((Join *)plan)->jointype)
		{
		case JOIN_INNER:
		case JOIN_LEFT:
		case JOIN_SEMI:
		case JOIN_ANTI:
			break;
		default:
			return NULL;
		}
		break;
	default:
		return NULL;
	}

	if (context.outer == NULL)
		return NULL;
	expr = score_expr_for_outer(expr, &context);
	if (context.unmatched)
		return NULL;
	return score_source_for_expr(context.outer, expr, oids);
}

/*
 * Like plan_has_bm25_indexscan(), but also inspects the statement's SubPlan
 * list.  InitPlan, SubPlan and materialized-CTE subquery trees are not reached
 * through a Plan node's lefttree/righttree or the append/subquery child lists:
 * core stores each such subplan once in PlannedStmt->subplans and the parent
 * nodes reference it only by plan_id (see setrefs.c / SS_finalize_plan()).  A
 * BM25 ordered scan can therefore live entirely inside a scalar subquery or a
 * MATERIALIZED CTE while the top plan tree has none, so both must be checked.
 */
static bool
plannedstmt_has_bm25_indexscan(PlannedStmt *stmt, BM25OidCache *oids)
{
	ListCell *lc;

	if (plan_has_bm25_indexscan(stmt->planTree, oids))
		return true;

	foreach (lc, stmt->subplans)
	{
		if (plan_has_bm25_indexscan((Plan *)lfirst(lc), oids))
			return true;
	}

	return false;
}

/* Planning copies locations but equal() ignores them. */
#define TP_RANKED_SCORE_LOCATION (-0x7b25)
#define TP_SCALAR_SCORE_LOCATION (-0x7b26)

/*
 * Recursively walk the plan tree and replace BM25 score expressions.
 *
 * This descends only through a node's own child links (lefttree/righttree and
 * the append/subquery/custom child lists).  It intentionally does NOT chase
 * SubPlan/InitPlan references: those subplan trees are owned by
 * PlannedStmt->subplans and are driven exactly once from tp_planner_hook(),
 * which keeps every subplan visited a single time.
 */
static void
replace_scores_in_plan(Plan *plan, BM25OidCache *oids)
{
	ListCell *lc;

	if (plan == NULL)
		return;
	CHECK_FOR_INTERRUPTS();
	check_stack_depth();

	foreach (lc, plan->targetlist)
	{
		TargetEntry *tle = lfirst_node(TargetEntry, lc);
		IndexScan	*source;

		CHECK_FOR_INTERRUPTS();
		if (!is_bm25_score_opexpr((Node *)tle->expr, oids) ||
			((OpExpr *)tle->expr)->location != TP_RANKED_SCORE_LOCATION)
			continue;
		source = score_source_for_expr(plan, (Node *)tle->expr, oids);
		if (source != NULL)
		{
			FuncExpr *stub =
					make_stub_funcexpr(oids, source->scan.plan.plan_node_id);

			if (stub != NULL)
				tle->expr = (Expr *)stub;
		}
	}

	/* Recurse into child plans */
	replace_scores_in_plan(plan->lefttree, oids);
	replace_scores_in_plan(plan->righttree, oids);

	/* Handle plan-specific children */
	switch (nodeTag(plan))
	{
	case T_Append:
	{
		Append *append = (Append *)plan;

		foreach (lc, append->appendplans)
			replace_scores_in_plan((Plan *)lfirst(lc), oids);
	}
	break;

	case T_MergeAppend:
	{
		MergeAppend *merge = (MergeAppend *)plan;

		foreach (lc, merge->mergeplans)
			replace_scores_in_plan((Plan *)lfirst(lc), oids);
	}
	break;

	case T_SubqueryScan:
	{
		SubqueryScan *subquery = (SubqueryScan *)plan;

		replace_scores_in_plan(subquery->subplan, oids);
	}
	break;

	case T_CustomScan:
	{
		CustomScan *cscan = (CustomScan *)plan;
		ListCell   *lc2;

		foreach (lc2, cscan->custom_plans)
			replace_scores_in_plan((Plan *)lfirst(lc2), oids);
	}
	break;

	default:
		break;
	}
}

typedef struct PartitionScoreContext
{
	BM25OidCache		   *oids;
	struct ScoreWalkBudget *budget;
	List				   *rtable;
	Plan				   *plan;
	Query				   *query;
	List				   *query_stack;
	Query				   *root; /* the query whose sort keys are followed */
	/* (owning query, score) pairs, matched only within their owner */
	List *ordering_scores;
	List *ranked_scores;  /* every score a sort clause ranks by */
	List *unbound_scores; /* run-time scores below opaque sort inputs */
	List *set_scores;	  /* score projections used for set comparisons */
	List *cte_path;		  /* outputs below a repeated NOT MATERIALIZED */
	List *score_outputs;  /* those that actually supply a ranked score */
	List *window_scores;  /* individual scalar uses in window keys */
	List *shared_window_scores; /* grouped rank without grouped scalar text */
	bool  scalar;
	bool  collecting_set;
	bool  group_key;
	bool  row_level;
	bool  in_aggref;	  /* evaluated on an aggregate's input rows */
	bool  rows_preserved; /* the sorted query keeps scanned rows */
	/* the followed input is a VALUES entry or function, not a scan */
	bool  reject_field_input;
	HTAB *followed[2][2]; /* columns followed, by mode */
} PartitionScoreContext;

typedef struct ScoreWalkBudget
{
	uint64 steps;
} ScoreWalkBudget;

#define TP_SCORE_WALK_LIMIT 1048576

static void
score_walk_step(ScoreWalkBudget *budget)
{
	CHECK_FOR_INTERRUPTS();
	if (budget != NULL && ++budget->steps > TP_SCORE_WALK_LIMIT)
		tp_report_cannot_bind_error();
}

/*
 * A fixed leaf can be bound after planning without changing index pathkeys.
 * Expressions receiving rows from several leaves use a tableoid Var that
 * core carries through the plan instead.
 */
typedef struct ScorePlanColumnKey
{
	Plan	  *plan;
	AttrNumber attno;
} ScorePlanColumnKey;

typedef struct ScorePlanColumnEntry
{
	ScorePlanColumnKey key;
	Oid				   table_oid;
	bool			   resolved;
} ScorePlanColumnEntry;

typedef struct ScorePlanTableContext
{
	List *rtable;
	HTAB *columns;
	bool  include_partitioned;
} ScorePlanTableContext;

static Oid score_expression_table_internal(
		Plan *plan, Node *expr, ScorePlanTableContext *context);

static Oid
score_plan_column_table(
		Plan *plan, AttrNumber attno, ScorePlanTableContext *context)
{
	ScorePlanColumnKey	  key;
	ScorePlanColumnEntry *entry;
	TargetEntry			 *tle;
	bool				  found;

	/* HASH_BLOBS compares padding bytes too. */
	memset(&key, 0, sizeof(key));
	key.plan  = plan;
	key.attno = attno;
	CHECK_FOR_INTERRUPTS();
	entry = hash_search(context->columns, &key, HASH_ENTER, &found);
	if (found)
		return entry->resolved ? entry->table_oid : InvalidOid;

	entry->resolved = false;
	tle				= get_tle_by_resno(plan->targetlist, attno);
	if (tle != NULL)
		entry->table_oid = score_expression_table_internal(
				plan, (Node *)tle->expr, context);
	else
		entry->table_oid = InvalidOid;
	entry->resolved = true;
	return entry->table_oid;
}

static Oid
score_expression_table_internal(
		Plan *plan, Node *expr, ScorePlanTableContext *context)
{
	List *vars = pull_var_clause(
			expr,
			PVC_INCLUDE_AGGREGATES | PVC_INCLUDE_WINDOWFUNCS |
					PVC_INCLUDE_PLACEHOLDERS);
	ListCell *lc;
	Oid		  result = InvalidOid;

	foreach (lc, vars)
	{
		Var *var	   = lfirst(lc);
		Oid	 table_oid = InvalidOid;

		CHECK_FOR_INTERRUPTS();
		if (!IsA(var, Var))
		{
			result = InvalidOid;
			break;
		}
		if (var->varno == OUTER_VAR || var->varno == INNER_VAR)
		{
			Plan *child = var->varno == OUTER_VAR ? plan->lefttree
												  : plan->righttree;

			if (child != NULL)
				table_oid =
						score_plan_column_table(child, var->varattno, context);
		}
		else if (
				var->varno > 0 &&
				(unsigned int)var->varno <=
						(unsigned int)list_length(context->rtable))
		{
			RangeTblEntry *rte = rt_fetch(var->varno, context->rtable);

			if (rte->rtekind == RTE_RELATION &&
				(context->include_partitioned ||
				 (rte->relkind != RELKIND_PARTITIONED_TABLE &&
				  !(rte->inh && has_subclass(rte->relid)))))
				table_oid = rte->relid;
			else if (IsA(plan, SubqueryScan))
			{
				Plan *child = ((SubqueryScan *)plan)->subplan;

				table_oid =
						score_plan_column_table(child, var->varattno, context);
			}
		}

		/* An Append or aggregate can obscure the physical source. */
		if (!OidIsValid(table_oid) && context->include_partitioned &&
			var->varnosyn > 0 &&
			var->varnosyn <= (Index)list_length(context->rtable))
		{
			RangeTblEntry *rte = rt_fetch(var->varnosyn, context->rtable);

			if (rte->rtekind == RTE_RELATION)
				table_oid = rte->relid;
		}

		if (!OidIsValid(table_oid) ||
			(OidIsValid(result) && result != table_oid))
		{
			result = InvalidOid;
			break;
		}
		result = table_oid;
	}
	list_free(vars);
	return result;
}

static Oid
score_expression_table(
		Plan *plan, Node *expr, List *rtable, bool include_partitioned)
{
	HASHCTL ctl =
			{.keysize	= sizeof(ScorePlanColumnKey),
			 .entrysize = sizeof(ScorePlanColumnEntry)};
	ScorePlanTableContext context =
			{.rtable = rtable, .include_partitioned = include_partitioned};
	Oid result;

	/* In the planning context, so an error during the walk frees it. */
	ctl.hcxt		= CurrentMemoryContext;
	context.columns = hash_create(
			"BM25 score plan columns",
			32,
			&ctl,
			HASH_ELEM | HASH_BLOBS | HASH_CONTEXT);
	result = score_expression_table_internal(plan, expr, &context);
	hash_destroy(context.columns);
	return result;
}

/*
 * Resolve a plain Var score operand to the table column it reads, looking
 * through join, subquery and Append outputs.  Expressions do not resolve.
 */
static bool
score_anchor_column(
		Plan *plan, Node *expr, List *rtable, Oid *relid, AttrNumber *attno)
{
	Var	 *var;
	Plan *child = NULL;

	CHECK_FOR_INTERRUPTS();
	expr = strip_relabels(expr);
	var	 = (Var *)expr;
	if (expr == NULL || !IsA(expr, Var))
		return false;
	if (var->varno == OUTER_VAR || var->varno == INNER_VAR)
		child = var->varno == OUTER_VAR ? plan->lefttree : plan->righttree;
	else if (
			var->varno > 0 &&
			(unsigned int)var->varno <= (unsigned int)list_length(rtable))
	{
		RangeTblEntry *rte = rt_fetch(var->varno, rtable);

		if (rte->rtekind == RTE_RELATION)
		{
			*relid = rte->relid;
			*attno = var->varattno;
			return *attno > 0;
		}
		if (IsA(plan, SubqueryScan))
			child = ((SubqueryScan *)plan)->subplan;
	}
	if (child != NULL)
	{
		TargetEntry *tle = get_tle_by_resno(child->targetlist, var->varattno);

		if (tle != NULL &&
			score_anchor_column(
					child, (Node *)tle->expr, rtable, relid, attno))
			return true;
	}

	/* An Append or aggregate can obscure the physical source. */
	if (var->varnosyn > 0 && var->varnosyn <= (Index)list_length(rtable))
	{
		RangeTblEntry *syn = rt_fetch(var->varnosyn, rtable);

		if (syn->rtekind == RTE_RELATION)
		{
			*relid = syn->relid;
			*attno = var->varattnosyn;
			return *attno > 0;
		}
	}
	return false;
}

static Oid		get_index_table_oid(Oid index_oid);
static TpQuery *extract_tpquery_from_expr(Node *node, BM25OidCache *oids);

static bool
score_needs_partition_context(OpExpr *op, BM25OidCache *oids)
{
	Node *right;

	if (!is_bm25_score_opexpr((Node *)op, oids))
		return false;

	right = lsecond(op->args);
	/* The parser leaves to_bm25query('...', 'index') calls unfolded. */
	if (!IsA(right, Const))
		right = fold_score_expression(right, oids);
	if (IsA(right, Const))
	{
		Const	*value = (Const *)right;
		TpQuery *query;
		Oid		 index_oid;
		Oid		 table_oid;
		char	 relkind;

		if (value->constisnull)
			return false;
		query	  = (TpQuery *)DatumGetPointer(value->constvalue);
		index_oid = get_tpquery_index_oid(query);
		relkind	  = get_rel_relkind(index_oid);
		if (relkind != RELKIND_INDEX)
			return relkind == RELKIND_PARTITIONED_INDEX;
		table_oid = get_index_table_oid(index_oid);
		return has_subclass(table_oid) ||
			   (tpquery_is_explicit_index(query) &&
				IsA(strip_relabels(linitial(op->args)), Var) &&
				get_rel_relispartition(table_oid));
	}
	/* A parameter or subquery may name a parent index at run time. */
	return true;
}

typedef struct ScoreSourceContext
{
	Var *source;
} ScoreSourceContext;

/* Aggregates, windows and subqueries evaluate other rows. GROUPING reads
 * a bitmap; its arguments name keys but are never evaluated. */
static bool
score_walk_boundary(Node *node)
{
	return IsA(node, Aggref) || IsA(node, WindowFunc) || IsA(node, SubLink) ||
		   IsA(node, GroupingFunc);
}

static bool
score_source_walker(Node *node, void *arg)
{
	ScoreSourceContext *context = arg;

	if (node == NULL)
		return false;
	if (score_walk_boundary(node) || IsA(node, PlaceHolderVar))
		return true;
	if (IsA(node, Var))
	{
		Var *var = (Var *)node;

		if (context->source != NULL &&
			(context->source->varno != var->varno ||
			 context->source->varlevelsup != var->varlevelsup))
			return true;
		context->source = var;
		return false;
	}
	return expression_tree_walker(node, score_source_walker, arg);
}

static Var *
score_tableoid_var(Node *expr, List *query_stack)
{
	ScoreSourceContext context = {0};
	Var				  *source;
	Query			  *query;
	int				   varno;
	RangeTblEntry	  *rte;
	Var				  *result;

	if (score_source_walker(expr, &context))
		return NULL;
	source = context.source;
	if (source == NULL ||
		source->varlevelsup >= (unsigned int)list_length(query_stack))
		return NULL;

	query = list_nth(query_stack, source->varlevelsup);
	varno = source->varno;

	/*
	 * EXCLUDED has no tableoid.  ON CONFLICT evaluates it beside the
	 * conflicting row, which is in the partition the proposed row targets.
	 */
	if (query->onConflict != NULL && varno == query->onConflict->exclRelIndex)
		varno = query->resultRelation;
	if (varno <= 0 || varno > list_length(query->rtable))
		return NULL;

	/* Only scanned tables have a tableoid; a trigger's view row does not. */
	rte = rt_fetch(varno, query->rtable);
	if (rte->rtekind != RTE_RELATION ||
		(rte->relkind != RELKIND_RELATION &&
		 rte->relkind != RELKIND_PARTITIONED_TABLE &&
		 rte->relkind != RELKIND_FOREIGN_TABLE &&
		 rte->relkind != RELKIND_MATVIEW))
		return NULL;

	result =
			makeVar(varno,
					TableOidAttributeNumber,
					OIDOID,
					-1,
					InvalidOid,
					source->varlevelsup);
	result->varnullingrels = bms_copy(source->varnullingrels);
#if PG_VERSION_NUM >= 180000
	/* RETURNING old of a moved row needs the partition it left. */
	result->varreturningtype = source->varreturningtype;
#endif
	return result;
}

/*
 * An output Var may denote a grouping-set subtotal's synthetic NULL, not a
 * nullable field of the ranked row. Each Agg phase groups by a prefix of
 * grpColIdx for each set (as in ExecInitAgg).
 */
static bool
score_slot_survives_grouping(Plan *plan, Var *var)
{
	while (var->varno == OUTER_VAR || var->varno == INNER_VAR)
	{
		TargetEntry *input;

		if (IsA(plan, Agg) && ((Agg *)plan)->groupingSets != NIL)
		{
			Agg		 *agg	= (Agg *)plan;
			ListCell *phase = list_head(agg->chain);

			for (;;)
			{
				ListCell *set;
				int		  col = 0;

				while (col < agg->numCols &&
					   agg->grpColIdx[col] != var->varattno)
					col++;
				if (col == agg->numCols)
					return false;
				foreach (set, agg->groupingSets)
					if (col >= list_length(lfirst(set)))
						return false;
				if (phase == NULL)
					break;
				agg	  = lfirst_node(Agg, phase);
				phase = lnext(((Agg *)plan)->chain, phase);
			}
		}
		plan = var->varno == OUTER_VAR ? plan->lefttree : plan->righttree;
		if (plan == NULL)
			break;
		input = get_tle_by_resno(plan->targetlist, var->varattno);
		if (input == NULL || !IsA(input->expr, Var))
			break;
		var = (Var *)input->expr;
	}
	return true;
}

static Expr *
score_plan_attribute(Node *expr, Plan *plan, List *rtable, AttrNumber attnum)
{
	List *vars = pull_var_clause(
			expr,
			PVC_INCLUDE_AGGREGATES | PVC_INCLUDE_WINDOWFUNCS |
					PVC_INCLUDE_PLACEHOLDERS);
	Index	  source = 0;
	ListCell *lc;

	foreach (lc, vars)
	{
		Var *var = lfirst(lc);

		if (!IsA(var, Var) || var->varnosyn == 0 ||
			(source != 0 && source != var->varnosyn))
		{
			list_free(vars);
			return NULL;
		}
		source = var->varnosyn;
	}
	list_free(vars);
	/* A subquery or join numbers its columns unlike the indexed table. */
	if (source == 0 || source > (Index)list_length(rtable) ||
		rt_fetch(source, rtable)->rtekind != RTE_RELATION)
		return NULL;

	foreach (lc, plan->targetlist)
	{
		TargetEntry *tle = lfirst_node(TargetEntry, lc);

		if (IsA(tle->expr, Var))
		{
			Var	 *var	 = (Var *)tle->expr;
			Var	 *origin = var;
			Plan *input	 = plan;

			/* Grouping can replace a key with an anonymous input slot. */
			while (!origin->varnosyn &&
				   (origin->varno == OUTER_VAR || origin->varno == INNER_VAR))
			{
				TargetEntry *slot;

				input = origin->varno == OUTER_VAR ? input->lefttree
												   : input->righttree;
				if (input == NULL)
					break;
				slot = get_tle_by_resno(input->targetlist, origin->varattno);
				if (slot == NULL || !IsA(slot->expr, Var))
					break;
				origin = (Var *)slot->expr;
			}
			if ((origin->varnosyn == source &&
				 origin->varattnosyn == attnum) ||
				(origin->varno == (int)source && origin->varattno == attnum))
				return score_slot_survives_grouping(plan, var)
							 ? (Expr *)copyObject(var)
							 : NULL;
		}
	}
	return NULL;
}

static bool
score_needs_field_input(OpExpr *op, BM25OidCache *oids)
{
	TpQuery *query = extract_tpquery_from_expr((Node *)op, oids);

	return query != NULL && tpquery_is_multifield(query) &&
		   tpquery_clause_count(query) == 1 &&
		   tpquery_get_clause(query, 0).field_id != 0;
}

/* A sort key that cannot be followed must not hide an unbound field score. */
static bool
reject_unbound_score(Node *expr, void *arg)
{
	PartitionScoreContext *context = arg;

	if (expr == NULL || score_walk_boundary(expr))
		return false;
	if (is_bm25_score_opexpr(expr, context->oids))
	{
		if (score_needs_field_input((OpExpr *)expr, context->oids))
			tp_report_cannot_bind_error();
		/* For a parameter the executor checks the actual clause field. */
		if (extract_tpquery_from_expr(expr, context->oids) == NULL)
			context->unbound_scores =
					list_append_unique_ptr(context->unbound_scores, expr);
	}
	return expression_tree_walker(expr, reject_unbound_score, arg);
}

/*
 * Whether each output row of a query comes from one scanned row, so that a
 * score in its target list still has that row's partition.
 */
static bool
query_preserves_score_rows(Query *query)
{
	return query->commandType == CMD_SELECT && query->groupClause == NIL &&
		   query->groupingSets == NIL && !query->hasAggs &&
		   query->havingQual == NULL && query->distinctClause == NIL &&
		   query->setOperations == NULL;
}

static void collect_ordering_score(
		Node *expr, List *query_stack, PartitionScoreContext *context);

static bool
collect_nested_score(Node *node, void *arg)
{
	PartitionScoreContext *context = arg;

	if (node != NULL)
		collect_ordering_score(node, context->query_stack, context);
	return false;
}

/*
 * A column's (or function's) lexical query stack is fixed, so following it
 * again in the same mode collects nothing new; this also ends recursive
 * self-references.
 */
static bool
column_followed(PartitionScoreContext *context, void *column)
{
	HTAB **followed = &context->followed[context->reject_field_input]
										[context->rows_preserved];
	HASHCTL ctl =
			{.keysize	= sizeof(void *),
			 .entrysize = sizeof(void *),
			 .hcxt		= CurrentMemoryContext};
	bool found;

	score_walk_step(context->budget);
	if (*followed == NULL)
		*followed = hash_create(
				"BM25 followed score columns",
				32,
				&ctl,
				HASH_ELEM | HASH_BLOBS | HASH_CONTEXT);
	hash_search(*followed, &column, HASH_ENTER, &found);
	return found;
}

static void
reset_followed_columns(PartitionScoreContext *context)
{
	for (int reject = 0; reject < 2; reject++)
		for (int preserved = 0; preserved < 2; preserved++)
		{
			if (context->followed[reject][preserved] != NULL)
				hash_destroy(context->followed[reject][preserved]);
			context->followed[reject][preserved] = NULL;
		}
}

static List *
score_subquery_stack(RangeTblEntry *rte, List *stack, CommonTableExpr **source)
{
	Query	 *owner;
	ListCell *lc;

	if (rte->rtekind == RTE_SUBQUERY)
		return lcons(rte->subquery, list_copy(stack));
	if (rte->rtekind != RTE_CTE ||
		rte->ctelevelsup >= (Index)list_length(stack))
		return NIL;
	owner = list_nth(stack, rte->ctelevelsup);
	foreach (lc, owner->cteList)
	{
		CommonTableExpr *cte = lfirst_node(CommonTableExpr, lc);

		CHECK_FOR_INTERRUPTS();
		if (strcmp(cte->ctename, rte->ctename) == 0)
		{
			*source = cte;
			return lcons(
					cte->ctequery, list_copy_tail(stack, rte->ctelevelsup));
		}
	}
	return NIL;
}

/*
 * Follow a sort key through subquery and CTE columns to the score defining
 * it, which a pulled-up subquery or inlined CTE can expose to index paths.
 */
static void
collect_ordering_score(
		Node *expr, List *query_stack, PartitionScoreContext *context)
{
	Query			*query = linitial(query_stack);
	Var				*var;
	RangeTblEntry	*rte;
	Query			*subquery = NULL;
	List			*substack = NIL;
	TargetEntry		*tle;
	bool			 preserved	= context->rows_preserved;
	bool			 reject		= context->reject_field_input;
	CommonTableExpr *cte		= NULL;
	List			*saved_path = context->cte_path;

	score_walk_step(context->budget);
	check_stack_depth();
	if (is_bm25_score_opexpr(expr, context->oids))
	{
		Var *tableoid;

		if (context->collecting_set)
		{
			context->set_scores =
					list_append_unique_ptr(context->set_scores, expr);
			return;
		}
		if (context->cte_path)
			context->score_outputs = list_concat_unique_ptr(
					context->score_outputs, context->cte_path);
		if (reject)
		{
			reject_unbound_score(expr, context);
			return;
		}
		/* The query defining a score owns it, even through a Var. */
		context->ranked_scores =
				lappend(context->ranked_scores, list_make2(query, expr));
		if (score_needs_field_input((OpExpr *)expr, context->oids))
		{
			context->ordering_scores =
					lappend(context->ordering_scores, list_make2(query, expr));
			return;
		}
		if (!context->rows_preserved ||
			!score_needs_partition_context((OpExpr *)expr, context->oids))
			return;
		tableoid = score_tableoid_var(
				linitial(((OpExpr *)expr)->args), query_stack);
		if (tableoid != NULL && tableoid->varlevelsup == 0)
			context->ordering_scores =
					lappend(context->ordering_scores, list_make2(query, expr));
		return;
	}
	if (!IsA(expr, Var))
	{
		List *saved = context->query_stack;

		if (score_walk_boundary(expr))
			return;
		context->query_stack	= query_stack;
		context->rows_preserved = false;
		expression_tree_walker(expr, collect_nested_score, context);
		context->query_stack	= saved;
		context->rows_preserved = preserved;
		return;
	}
	var = (Var *)expr;
	if (var->varlevelsup != 0)
	{
		/* A followed subquery's outer column is the ranked query's own. */
		List *outer = list_copy_tail(query_stack, var->varlevelsup);

		if (list_member_ptr(outer, context->root))
		{
			Var column = *var;

			column.varlevelsup = 0;
			collect_ordering_score((Node *)&column, outer, context);
		}
		list_free(outer);
		return;
	}
	if (var->varattno < 0 || var->varno <= 0 ||
		var->varno > list_length(query->rtable))
		return;
	if (var->varattno == 0)
	{
		/* A whole-row key compares each column of its row. */
		Var column	 = *var;
		int ncolumns = list_length(
				rt_fetch(var->varno, query->rtable)->eref->colnames);

		while (column.varattno++ < ncolumns)
		{
			score_walk_step(context->budget);
			collect_ordering_score((Node *)&column, query_stack, context);
		}
		return;
	}

	if (query->setOperations != NULL)
	{
		/* An EXCEPT exclusion compares values but never supplies the key. */
		List *pending = list_make1(query->setOperations);

		while (pending != NIL)
		{
			Node *node = linitial(pending);

			score_walk_step(context->budget);
			pending = list_delete_first(pending);
			if (IsA(node, SetOperationStmt))
			{
				SetOperationStmt *setop = (SetOperationStmt *)node;

				pending = lappend(pending, setop->larg);
				if (context->collecting_set || setop->op != SETOP_EXCEPT)
					pending = lappend(pending, setop->rarg);
				continue;
			}
			rte = rt_fetch(
					castNode(RangeTblRef, node)->rtindex, query->rtable);
			subquery = rte->subquery;
			tle		 = get_tle_by_resno(subquery->targetList, var->varattno);
			if (tle == NULL || tle->resjunk)
				continue;
			/* Grouping hides a scanned row's partition, not its fields. */
			context->rows_preserved = preserved &&
									  (subquery->setOperations != NULL ||
									   query_preserves_score_rows(subquery));
			if (column_followed(context, tle))
				continue;
			substack = lcons(subquery, list_copy(query_stack));
			collect_ordering_score((Node *)tle->expr, substack, context);
			list_free(substack);
		}
		context->rows_preserved = preserved;
		return;
	}

	rte = rt_fetch(var->varno, query->rtable);
#if PG_VERSION_NUM >= 180000
	/* A grouped target names its expression through the query's group RTE. */
	if (rte->rtekind == RTE_GROUP)
	{
		collect_ordering_score(
				list_nth(rte->groupexprs, var->varattno - 1),
				query_stack,
				context);
		return;
	}
#endif
	if (rte->rtekind == RTE_SUBQUERY || rte->rtekind == RTE_CTE)
	{
		substack = score_subquery_stack(rte, query_stack, &cte);
		if (substack != NIL)
			subquery = linitial_node(Query, substack);
	}
	else if (rte->rtekind == RTE_JOIN)
	{
		/* A merged join column names its inputs' columns. */
		Node *alias = list_nth(rte->joinaliasvars, var->varattno - 1);

		if (alias != NULL)
			collect_ordering_score(alias, query_stack, context);
		return;
	}
	else if (rte->rtekind == RTE_VALUES)
	{
		ListCell *lc;

		/* A VALUES entry or function input is not a scan column. */
		context->reject_field_input = true;
		foreach (lc, rte->values_lists)
		{
			score_walk_step(context->budget);
			collect_ordering_score(
					list_nth(lfirst(lc), var->varattno - 1),
					query_stack,
					context);
		}
		context->reject_field_input = reject;
		return;
	}
	else if (rte->rtekind == RTE_FUNCTION)
	{
		AttrNumber attno = var->varattno;
		ListCell  *lc;

		context->reject_field_input = true;
		foreach (lc, rte->functions)
		{
			RangeTblFunction *rtfunc = lfirst_node(RangeTblFunction, lc);

			score_walk_step(context->budget);
			if (attno <= rtfunc->funccolcount)
			{
				if (!column_followed(context, rtfunc))
					collect_ordering_score(
							rtfunc->funcexpr, query_stack, context);
				break;
			}
			attno -= rtfunc->funccolcount;
		}
		context->reject_field_input = reject;
		return;
	}
	else if (rte->rtekind == RTE_TABLEFUNC)
	{
		context->reject_field_input = true;
		if (!column_followed(context, rte->tablefunc))
			collect_ordering_score(
					(Node *)rte->tablefunc, query_stack, context);
		context->reject_field_input = reject;
		return;
	}
	if (subquery == NULL)
		return;

	tle = get_tle_by_resno(
			subquery->commandType == CMD_SELECT ? subquery->targetList
												: subquery->returningList,
			var->varattno);
	if (tle == NULL || tle->resjunk)
		return;
	/* RETURNING scores the modified row, whose fields are not carried. */
	if (!context->collecting_set && subquery->commandType != CMD_SELECT)
		reject_unbound_score((Node *)tle->expr, context);
	/* A recursive CTE's rows come from its work table, not a scan. */
	context->rows_preserved = preserved && !(cte && cte->cterecursive) &&
							  (subquery->setOperations != NULL ||
							   query_preserves_score_rows(subquery));
	if (cte && !context->collecting_set)
	{
		if (cte->cterecursive ||
			cte->ctematerialized == CTEMaterializeAlways ||
			(cte->cterefcount > 1 &&
			 cte->ctematerialized == CTEMaterializeDefault))
			context->cte_path = NIL;
		else if (saved_path || cte->cterefcount > 1)
			context->cte_path = lcons(tle, list_copy(saved_path));
	}
	if (!column_followed(context, tle))
		collect_ordering_score((Node *)tle->expr, substack, context);
	else if (context->cte_path && list_member_ptr(context->score_outputs, tle))
		context->score_outputs = list_concat_unique_ptr(
				context->score_outputs, context->cte_path);
	context->cte_path = saved_path;
	list_free(substack);
	context->rows_preserved = preserved;
}

static bool
collect_ordering_scores_walker(Node *node, void *arg)
{
	PartitionScoreContext *context = arg;

	if (node == NULL)
		return false;
	if (IsA(node, Query))
	{
		Query	 *query = (Query *)node;
		List	 *saved = context->query_stack;
		ListCell *lc;
		bool	  result;

		context->query_stack = lcons(query, list_copy(saved));
		/* A grouped sort key still needs its clause field bound per row. */
		context->rows_preserved = query_preserves_score_rows(query);
		context->root			= query;
		reset_followed_columns(context);
		foreach (lc, query->sortClause)
		{
			score_walk_step(context->budget);
			collect_ordering_score(
					(Node *)get_sortgroupclause_expr(
							lfirst(lc), query->targetList),
					context->query_stack,
					context);
		}
		/* Core can sort either input for comparison, even through a
		 * projection or a CTE defined outside this query level. */
		if (query->setOperations)
		{
			context->collecting_set = true;
			reset_followed_columns(context);
			foreach (lc, query->targetList)
			{
				TargetEntry *tle = lfirst_node(TargetEntry, lc);

				score_walk_step(context->budget);
				if (!tle->resjunk)
					collect_ordering_score(
							(Node *)tle->expr, context->query_stack, context);
			}
			context->collecting_set = false;
		}
		result = query_tree_walker(
				query, collect_ordering_scores_walker, arg, 0);
		reset_followed_columns(context);
		context->query_stack = saved;
		return result;
	}
	return expression_tree_walker(node, collect_ordering_scores_walker, arg);
}

/*
 * A NOT MATERIALIZED score can rank one reference but supply a scalar
 * to another. Give each inlined reference its own Query before assigning
 * roles. Match SS_process_ctes, including processing dependencies first;
 * a singly referenced CTE can itself supply the shared score.
 */
typedef struct ScoreCTE
{
	CommonTableExpr *cte;
	ScoreWalkBudget *budget;
	Index			 depth;
} ScoreCTE;

typedef struct ExpandScoreContext
{
	List			*outputs;
	ScoreWalkBudget *budget;
} ExpandScoreContext;

static bool
score_cte_barrier(Node *node, void *arg)
{
	ScoreCTE *source = arg;

	if (!node)
		return false;
	/* Literal lists are wide, not deep: charge only for structure. */
	if (!IsA(node, Const))
		score_walk_step(source->budget);
	if (IsA(node, Query))
	{
		Query	*query = (Query *)node;
		ScoreCTE sub   = {source->cte, source->budget, source->depth + 1};

		if (query->commandType != CMD_SELECT || query->rowMarks)
			return true;
		return query_tree_walker(
				query, score_cte_barrier, &sub, QTW_EXAMINE_RTES_BEFORE);
	}
	if (IsA(node, RangeTblEntry))
	{
		RangeTblEntry *rte = (RangeTblEntry *)node;

		/* Never duplicate a reference to an enclosing recursive CTE. */
		return source->cte->cterefcount > 1 && rte->rtekind == RTE_CTE &&
			   rte->self_reference && rte->ctelevelsup >= source->depth;
	}
	return expression_tree_walker(node, score_cte_barrier, arg);
}

static bool
inline_score_cte(Node *node, void *arg)
{
	ScoreCTE *source = arg;

	if (!node)
		return false;
	/* Literal lists are wide, not deep: charge only for structure. */
	if (!IsA(node, Const))
		score_walk_step(source->budget);
	if (IsA(node, Query))
	{
		ScoreCTE sub = {source->cte, source->budget, source->depth + 1};

		return query_tree_walker(
				(Query *)node, inline_score_cte, &sub, QTW_EXAMINE_RTES_AFTER);
	}
	if (IsA(node, RangeTblEntry))
	{
		RangeTblEntry *rte = (RangeTblEntry *)node;

		if (rte->rtekind == RTE_CTE && rte->ctelevelsup == source->depth &&
			strcmp(rte->ctename, source->cte->ctename) == 0)
		{
			Query *copy = copyObject(castNode(Query, source->cte->ctequery));

			if (source->depth)
				IncrementVarSublevelsUp((Node *)copy, source->depth, 1);
			rte->rtekind		  = RTE_SUBQUERY;
			rte->subquery		  = copy;
			rte->security_barrier = false;
			rte->ctename		  = NULL;
			rte->ctelevelsup	  = 0;
			rte->self_reference	  = false;
			rte->coltypes = rte->coltypmods = rte->colcollations = NIL;
		}
		return false;
	}
	return expression_tree_walker(node, inline_score_cte, arg);
}

static bool
expand_score_ctes(Node *node, void *arg)
{
	ExpandScoreContext *context = arg;

	if (!node)
		return false;
	if (!IsA(node, Const))
		score_walk_step(context->budget);
	if (IsA(node, Query))
	{
		Query	 *query = (Query *)node;
		ListCell *lc;

		/* Expand nested definitions before copying the containing query. */
		query_tree_walker(query, expand_score_ctes, arg, 0);
		foreach (lc, query->cteList)
		{
			CommonTableExpr *cte	= lfirst_node(CommonTableExpr, lc);
			ScoreCTE		 source = {cte, context->budget, 0};
			ListCell		*output;

			score_walk_step(context->budget);
			foreach (output, castNode(Query, cte->ctequery)->targetList)
			{
				score_walk_step(context->budget);
				if (list_member_ptr(context->outputs, lfirst(output)))
					break;
			}
			if (!output || score_cte_barrier(cte->ctequery, &source) ||
				contain_volatile_functions(cte->ctequery))
				continue;
			query_tree_walker(
					query, inline_score_cte, &source, QTW_EXAMINE_RTES_AFTER);
			cte->cterefcount = 0;
		}
		return false;
	}
	return expression_tree_walker(node, expand_score_ctes, arg);
}

typedef struct RelScoreContext
{
	BM25OidCache *oids;
	int			  relid;
	PlannerInfo	 *root;
	List		 *field_inputs;
	bool		  needs_tableoid;
	bool		  has_scalar;
	bool		  has_rank;
} RelScoreContext;

/* Carry a ranked clause field column of the rel as a resjunk target. */
static void
carry_ranked_field(
		RelScoreContext *context,
		RangeTblEntry	*rte,
		Var				*anchor,
		AttrNumber		 attno,
		bool			 selected)
{
	Oid	  type_oid;
	int32 typmod;
	Oid	  collation;
	Var	 *var;

	if (selected && rte->perminfoindex > 0)
	{
		RTEPermissionInfo *perms =
				getRTEPermissionInfo(context->root->parse->rteperminfos, rte);

		perms->selectedCols = bms_add_member(
				perms->selectedCols,
				attno - FirstLowInvalidHeapAttributeNumber);
	}
	/* A grouped column already reaches the input. Its grouping sets may
	 * null it independently of the rank, so do not copy the rank's marker. */
	if (context->root->parse->groupingSets)
	{
		ListCell *lc;

		foreach (lc, context->root->parse->groupClause)
		{
			var = (Var *)get_sortgroupclause_expr(
					lfirst(lc), context->root->processed_tlist);
			if (IsA(var, Var) && var->varno == context->relid &&
				var->varattno == attno && !var->varlevelsup)
				return;
		}
	}
	get_atttypetypmodcoll(rte->relid, attno, &type_oid, &typmod, &collation);
	var = makeVar(context->relid, attno, type_oid, typmod, collation, 0);
	var->varnullingrels	  = bms_copy(anchor->varnullingrels);
	context->field_inputs = list_append_unique(context->field_inputs, var);
}

/* Only this occurrence is evaluated inside the key. An equal score
 * outside the wrapper must still prove its own source. */
static bool
contains_score_node(Node *node, void *score)
{
	if (node == NULL)
		return false;
	return node == score ||
		   expression_tree_walker(node, contains_score_node, score);
}

/* Does this score need a field from an arbitrary group member? */
static bool
score_field_ungrouped(RelScoreContext *context, Node *op, AttrNumber attno)
{
	Query	 *parse = context->root->parse;
	ListCell *lc;

	if (parse->groupClause == NIL && parse->groupingSets == NIL)
		return false;
	foreach (lc, parse->groupClause)
	{
		SortGroupClause *sgc = lfirst_node(SortGroupClause, lc);
		Var				*key = (Var *)
				get_sortgroupclause_expr(sgc, context->root->processed_tlist);
		ListCell *set;

		if (op && (equal(key, op) || contains_score_node((Node *)key, op)))
			return false;
		if (!IsA(key, Var) || key->varno != context->relid ||
			key->varattno != attno || key->varlevelsup != 0)
			continue;
		/* The planner has expanded each set to its grouping-key refs. */
		foreach (set, parse->groupingSets)
			if (!list_member_int(lfirst(set), sgc->tleSortGroupRef))
				break;
		if (set == NULL)
			return false;
	}
	return true;
}

static bool
rel_field_input_walker(Node *node, void *arg)
{
	RelScoreContext *context = arg;
	OpExpr			*op		 = (OpExpr *)node;
	TpQuery			*query;
	Var				*anchor;
	Oid				 table_oid;
	AttrNumber		 first_attno;
	AttrNumber		 field_attno;
	RangeTblEntry	*rte;
	bool			 ranked;

	if (node == NULL || IsA(node, GroupingFunc))
		return false;
	if (!is_bm25_score_opexpr(node, context->oids))
		return expression_tree_walker(node, rel_field_input_walker, arg);
	anchor = (Var *)strip_relabels(linitial(op->args));
	if (!IsA(anchor, Var) || anchor->varno != context->relid ||
		anchor->varlevelsup != 0)
		return false;
	rte	   = planner_rt_fetch(context->relid, context->root);
	ranked = op->location == TP_RANKED_SCORE_LOCATION;
	context->has_scalar |= !ranked;
	context->has_rank |= ranked;
	if (rte->rtekind != RTE_RELATION)
		return false;
	query = extract_tpquery_from_expr(node, context->oids);
	if (query == NULL)
	{
		/*
		 * A run-time value may rank any clause field of an index led by the
		 * anchor.  The scorer reads only the one its index names, which the
		 * index's read privilege check covers.
		 */
		if (ranked && !IsA(lsecond(op->args), Const))
		{
			List *fields =
					tp_anchor_field_attnos(rte->relid, anchor->varattno);
			ListCell *lc;

			foreach (lc, fields)
				if (!score_field_ungrouped(context, node, lfirst_int(lc)))
					carry_ranked_field(
							context, rte, anchor, lfirst_int(lc), false);
			list_free(fields);
		}
		return false;
	}
	if (!(query->flags & TPQUERY_FLAG_FIELD_INPUT) &&
		!(ranked && score_needs_field_input(op, context->oids)))
		return false;
	first_attno = tp_index_key_attno(query->index_oid, 1, &table_oid);
	field_attno = tp_index_key_attno(
			query->index_oid, tpquery_get_clause(query, 0).field_id + 1, NULL);
	if (rte->relid == table_oid)
	{
		if (anchor->varattno != first_attno)
			tp_report_first_key_error(
					query->index_oid, anchor->varattno, true);
	}
	else
	{
		if (field_attno <= 0 ||
			tp_anchor_key_position(
					query->index_oid, rte->relid, anchor->varattno) != 1)
			return false;
		field_attno = get_attnum(
				rte->relid, get_attname(table_oid, field_attno, false));
	}
	if (field_attno > 0)
	{
		if (score_field_ungrouped(context, node, field_attno))
			tp_report_cannot_bind_error();
		carry_ranked_field(context, rte, anchor, field_attno, true);
	}
	return false;
}

static Node *
scalar_score_call(OpExpr *op)
{
	FuncExpr *func = makeFuncExpr(
			get_opcode(op->opno),
			FLOAT8OID,
			op->args,
			op->opcollid,
			op->inputcollid,
			COERCE_EXPLICIT_CALL);

	func->location = TP_SCALAR_SCORE_LOCATION;
	return (Node *)func;
}

/* A scalar SQL wrapper may have inlined to the same expression as a rank.
 * Keep their projections distinct before core merges equal sort inputs. */
static Node *
separate_scalar_scores(Node *node, void *arg)
{
	if (!node || IsA(node, GroupingFunc))
		return node;
	if (is_bm25_score_opexpr(node, arg) &&
		((OpExpr *)node)->location != TP_RANKED_SCORE_LOCATION)
		return scalar_score_call((OpExpr *)node);
	return expression_tree_mutator(node, separate_scalar_scores, arg);
}

static bool
rel_score_walker(Node *node, void *arg)
{
	RelScoreContext *context = arg;

	if (node == NULL || IsA(node, GroupingFunc))
		return false;
	if (IsA(node, OpExpr) &&
		score_needs_partition_context((OpExpr *)node, context->oids))
	{
		ScoreSourceContext source = {0};

		if (!score_source_walker(linitial(((OpExpr *)node)->args), &source) &&
			source.source != NULL && source.source->varno == context->relid &&
			source.source->varlevelsup == 0)
		{
			/* A score evaluated above grouping cannot pick an arbitrary
			 * member's index. A score that is itself grouped runs below. */
			if (score_field_ungrouped(context, node, TableOidAttributeNumber))
				tp_report_cannot_bind_error();
			context->needs_tableoid = true;
		}
	}
	return expression_tree_walker(node, rel_score_walker, arg);
}

/*
 * A score left unbound for index ordering, or written over a pulled-up
 * subquery's column, is bound after planning.  Where a Sort, join or upper
 * projection evaluates it, the input must carry each row's tableoid.  Core
 * adds row-mark tableoid columns to processed_tlist the same way; this runs
 * before build_base_rel_tlists(), so the column reaches the rel's target.
 * Carry ranked clause fields here too, without changing index pathkeys.
 */
static void
tp_carry_partition_tableoid(PlannerInfo *root, RelOptInfo *rel)
{
	RangeTblEntry  *rte;
	RelScoreContext context;
	ListCell	   *lc;
	Var			   *tableoid;

	if (partition_carry_oids == NULL || rel->reloptkind != RELOPT_BASEREL ||
		root->processed_tlist == NIL)
		return;
	memset(&context, 0, sizeof(context));
	context.oids  = partition_carry_oids;
	context.relid = (int)rel->relid;
	context.root  = root;
	rel_field_input_walker((Node *)root->processed_tlist, &context);
	if (context.has_rank && context.has_scalar)
		root->processed_tlist = (List *)separate_scalar_scores(
				(Node *)root->processed_tlist, context.oids);
	foreach (lc, context.field_inputs)
		root->processed_tlist =
				lappend(root->processed_tlist,
						makeTargetEntry(
								lfirst(lc),
								list_length(root->processed_tlist) + 1,
								pstrdup("bm25_ranked_field"),
								true));
	rte = planner_rt_fetch(rel->relid, root);
	if (rte->rtekind != RTE_RELATION || !rte->inh ||
		(rte->relkind == RELKIND_PARTITIONED_TABLE
				 ? !query_preserves_score_rows(root->parse) &&
						   ((root->parse->groupClause == NIL &&
							 root->parse->groupingSets == NIL &&
							 (root->parse->hasAggs ||
							  root->parse->havingQual != NULL)) ||
							score_field_ungrouped(
									&context, NULL, TableOidAttributeNumber))
				 : !has_subclass(rte->relid)))
		return;

	rel_score_walker((Node *)root->processed_tlist, &context);
	rel_score_walker(root->parse->havingQual, &context);
	if (!context.needs_tableoid)
		return;

	foreach (lc, root->processed_tlist)
	{
		Var *var = (Var *)lfirst_node(TargetEntry, lc)->expr;

		if (IsA(var, Var) && var->varno == context.relid &&
			var->varattno == TableOidAttributeNumber && var->varlevelsup == 0)
			return;
	}

	tableoid = makeVar(
			rel->relid, TableOidAttributeNumber, OIDOID, -1, InvalidOid, 0);
	root->processed_tlist =
			lappend(root->processed_tlist,
					makeTargetEntry(
							(Expr *)tableoid,
							list_length(root->processed_tlist) + 1,
							pstrdup("bm25_partition_tableoid"),
							true));
}

#if PG_VERSION_NUM >= 190000
static void
tp_build_simple_rel_hook(
		PlannerInfo *root, RelOptInfo *rel, RangeTblEntry *rte)
{
	if (prev_build_simple_rel_hook)
		prev_build_simple_rel_hook(root, rel, rte);
	tp_carry_partition_tableoid(root, rel);
}
#else
static void
tp_get_relation_info_hook(
		PlannerInfo *root,
		Oid			 relationObjectId,
		bool		 inhparent,
		RelOptInfo	*rel)
{
	if (prev_get_relation_info_hook)
		prev_get_relation_info_hook(root, relationObjectId, inhparent, rel);
	tp_carry_partition_tableoid(root, rel);
}
#endif

/*
 * A clause field read from the row as the scored text: coerced to text or
 * text[] (by its base type, so a domain over text[] is an array) and never
 * NULL, like the empty field the index scores.  Returns NULL when the column
 * has no implicit coercion.
 */
static CoalesceExpr *
ranked_field_text(Expr *input)
{
	Oid input_type = getBaseType(exprType((Node *)input)) == TEXTARRAYOID
						   ? TEXTARRAYOID
						   : TEXTOID;
	CoalesceExpr *nonnull;

	input = (Expr *)coerce_to_target_type(
			NULL,
			(Node *)input,
			exprType((Node *)input),
			input_type,
			-1,
			COERCION_IMPLICIT,
			COERCE_IMPLICIT_CAST,
			-1);
	if (input == NULL)
		return NULL;
	nonnull					= makeNode(CoalesceExpr);
	nonnull->coalescetype	= input_type;
	nonnull->coalescecollid = exprCollation((Node *)input);
	nonnull->args			= list_make2(
			  input,
			  makeConst(
					  input_type,
					  -1,
					  nonnull->coalescecollid,
					  -1,
					  input_type == TEXTOID
									  ? CStringGetTextDatum("")
									  : PointerGetDatum(construct_empty_array(TEXTOID)),
					  false,
					  false));
	nonnull->location = -1;
	return nonnull;
}

/*
 * A ranked first-field clause reads a NULL row as the index's empty field,
 * as bind_ranked_field_input() does for a later field. A NULL key must not
 * hide a missing field name or an unsupported multi-clause score.
 */
static void
bind_empty_first_field(OpExpr *op, TpQuery *query, bool ranked)
{
	CoalesceExpr *nonnull;

	if (op->location == TP_INVALID_STANDALONE_LOCATION)
		op->location = -1;
	else
	{
		if (!ranked || query == NULL || !tpquery_is_multifield(query))
			return;
		if (tpquery_clause_count(query) == 1 &&
			tpquery_get_validated_clause(query, 0).field_id != 0)
			return;
	}
	nonnull = ranked_field_text(linitial(op->args));
	if (nonnull != NULL)
		linitial(op->args) = nonnull;
}

/* PG18+ can name a grouping key through the query's group RTE. */
static Node *
group_input(Query *query, Node *node)
{
#if PG_VERSION_NUM >= 180000
	if (IsA(node, Var))
	{
		Var *var = (Var *)node;

		if (var->varlevelsup == 0 && var->varno > 0)
		{
			RangeTblEntry *rte = rt_fetch(var->varno, query->rtable);

			if (rte->rtekind == RTE_GROUP)
				return list_nth(rte->groupexprs, var->varattno - 1);
		}
	}
#else
	(void)query;
#endif
	return node;
}

static Var *projected_oid_var(Query *query, Var *id);

static bool
always_grouped(Query *query, SortGroupClause *sgc)
{
	ListCell *set;
	List	 *sets;

	if (!query->groupingSets)
		return true;
	sets = expand_grouping_sets(query->groupingSets, query->groupDistinct, -1);
	foreach (set, sets)
		if (!list_member_int(lfirst(set), sgc->tleSortGroupRef))
			return false;
	return true;
}

/* Before planning, only columns present in every grouping set are usable. */
static Expr *
grouped_score_column(Query *query, int varno, AttrNumber attno)
{
	ListCell *lc;

	foreach (lc, query->groupClause)
	{
		SortGroupClause *sgc = lfirst_node(SortGroupClause, lc);
		Node *key	= get_sortgroupclause_expr(sgc, query->targetList);
		Var	 *input = (Var *)group_input(query, key);

		if (attno == TableOidAttributeNumber && IsA(input, Var) &&
			input->vartype == OIDOID)
			input = projected_oid_var(query, input);
		if (!IsA(input, Var) || input->varno != varno ||
			input->varattno != attno || input->varlevelsup != 0)
			continue;
		return always_grouped(query, sgc) ? (Expr *)copyObject(key) : NULL;
	}
	return NULL;
}

typedef struct GroupBinding
{
	Oid	  relid;
	List *columns;	  /* (relation, attribute) pairs for bare set inputs */
	List *partitions; /* bare partition scans and their own restrictions */
	List *tableoids;  /* outer keys proven to identify every input */
	bool  sourceless;
	bool  scalar_arm;
	bool  opaque;
	bool  variable_source; /* not a single fixed physical relation */
} GroupBinding;

typedef struct GroupSource
{
	struct GroupSource *outer;
	ScoreWalkBudget	   *budget;
	List			   *stack;
	List			   *keys; /* (projected OID Var, key of the outer group) */
	GroupBinding	   *binding;
	bool				computed;
	bool				row_level;
	struct GroupSource *recursive;
	AttrNumber			column;
	GroupBinding	   *seed;
} GroupSource;

/* A LATERAL alias can project the OID even if the text stays outside.
 * Do not trace an independently null-extended alias back to the scan. */
static Var *
projected_oid_var(Query *query, Var *id)
{
	check_stack_depth();
	while (!id->varlevelsup && id->varattno > 0 && !id->varnullingrels)
	{
		RangeTblEntry *rte = rt_fetch(id->varno, query->rtable);
		TargetEntry	  *tle;
		Var			  *source;

		CHECK_FOR_INTERRUPTS();
		if (rte->rtekind != RTE_SUBQUERY ||
			!query_preserves_score_rows(rte->subquery))
			break;
		tle = get_tle_by_resno(rte->subquery->targetList, id->varattno);
		if (!tle || !IsA(tle->expr, Var))
			break;
		source = projected_oid_var(rte->subquery, (Var *)tle->expr);
		if (!source->varlevelsup)
			break;
		id = copyObject(source);
		id->varlevelsup--;
	}
	return id;
}

/* Keep all copies until every set arm has proved the same projection. */
static List *
projected_oids(GroupSource *input, Var *var, AttrNumber attno)
{
	ListCell *lc;
	List	 *keys = NIL;

	foreach (lc, input->keys)
	{
		List *pair = lfirst(lc);
		Var	 *id   = linitial_node(Var, pair);

		score_walk_step(input->budget);
		if (id->varlevelsup == var->varlevelsup && id->varno == var->varno &&
			id->varattno == attno)
			keys = lappend(keys, lsecond(pair));
	}
	return keys;
}

static bool ungrouped_score_source(Node *node, void *arg);

/* UNION can emit either input. EXCEPT emits only the left input, and
 * INTERSECT can use a source proven by either side of the equality. */
static bool
set_score_source(Node *node, Var *var, GroupSource *input)
{
	GroupBinding	 *left	= input->binding;
	GroupBinding	  right = {0};
	GroupSource		  arm	= *input;
	SetOperationStmt *op;
	bool			  left_failed;
	bool			  right_failed;

	score_walk_step(input->budget);
	check_stack_depth();
	if (IsA(node, RangeTblRef))
	{
		GroupBinding source = *left;
		Var			 column = *var;
		ListCell	*lc;

		column.varno = ((RangeTblRef *)node)->rtindex;
		foreach (lc, arm.keys)
		{
			score_walk_step(input->budget);
			linitial_node(Var, (List *)lfirst(lc))->varno = column.varno;
		}
		/* Each arm must prove its source independently of the outer
		 * materialization barrier, including the leftmost one. */
		source.opaque = false;
		arm.binding	  = &source;
		if (ungrouped_score_source((Node *)&column, &arm))
			return true;
		source.opaque |= left->opaque;
		*left = source;
		left->sourceless |= !OidIsValid(left->relid);
		left->scalar_arm |= OidIsValid(left->relid) && !left->columns;
		return false;
	}

	op			= castNode(SetOperationStmt, node);
	left_failed = set_score_source(op->larg, var, input);
	if (op->op == SETOP_EXCEPT || (left_failed && op->op != SETOP_INTERSECT))
		return left_failed;
	arm.binding	 = &right;
	right_failed = set_score_source(op->rarg, var, &arm);
	if (op->op == SETOP_INTERSECT)
	{
		/* A matching tuple belongs to both inputs. A filter without
		 * a usable source cannot invalidate the other input's proof. */
		if (left_failed || left->sourceless)
		{
			if (right_failed || (left_failed && right.sourceless))
				return true;
			right.opaque |= left->opaque;
			*left = right;
			return false;
		}
		if (right_failed || right.sourceless)
			return false;
		/* Only a genuine tableoid, not a matching OID literal, proves
		 * which input supplied the projected physical identity. */
		if ((left->tableoids == NIL) != (right.tableoids == NIL))
		{
			if (right.tableoids)
			{
				right.opaque |= left->opaque;
				*left = right;
			}
			return false;
		}
	}
	else if (right_failed)
		return true;
	else
		left->sourceless |= right.sourceless;
	left->scalar_arm |= right.scalar_arm;
	left->variable_source |= right.variable_source;
	left->columns	 = list_union(left->columns, right.columns);
	left->partitions = list_concat_copy(left->partitions, right.partitions);
	if (!OidIsValid(right.relid))
		return false;
	if (!OidIsValid(left->relid))
	{
		left->relid		= right.relid;
		left->tableoids = right.tableoids;
		return false;
	}
	left->variable_source |= left->relid != right.relid;
	/* Both positions identify the same fixed table in the result, even
	 * when neither position carries a tableoid in both inputs. */
	if (op->op == SETOP_INTERSECT && !left->variable_source)
		left->tableoids = list_union(left->tableoids, right.tableoids);
	else if (left->tableoids || right.tableoids)
	{
		left->tableoids = list_intersection(left->tableoids, right.tableoids);
		return !left->tableoids;
	}
	return left->relid != right.relid &&
		   (has_subclass(left->relid) || has_superclass(left->relid) ||
			has_subclass(right.relid) || has_superclass(right.relid));
}

/*
 * Core can pull up a subquery and then push a movable HAVING below its
 * Append. Check the inputs of computed keys too, before either rewrite.
 */
static bool
ungrouped_score_source(Node *node, void *arg)
{
	GroupSource	  *input   = arg;
	GroupBinding  *binding = input->binding;
	List		  *stack   = input->stack;
	Query		  *query   = linitial(stack);
	Var			  *var;
	RangeTblEntry *rte;
	ListCell	  *lc;

	if (node == NULL || IsA(node, Aggref) || IsA(node, SubLink) ||
		IsA(node, GroupingFunc))
		return false;
	score_walk_step(input->budget);
	node = strip_relabels(node);
	if (!IsA(node, Var))
	{
		input->computed = true;
		return expression_tree_walker(node, ungrouped_score_source, arg);
	}
	var = (Var *)node;
	if (var->varno <= 0 || var->varattno <= 0)
		return false;
	check_stack_depth();
	if (var->varlevelsup != 0)
	{
		GroupSource *outer = input->outer;
		GroupSource	 correlated;
		Var			 ref = *var;

		/* A LATERAL output may name an enclosing scan. Resolve it
		 * with that query's OID mappings, not the lateral RTE's. */
		if (var->varlevelsup >= (Index)list_length(stack))
			return true;
		while (outer &&
			   linitial(outer->stack) != list_nth(stack, var->varlevelsup))
			outer = outer->outer;
		if (!outer)
			return true;
		correlated		   = *outer;
		correlated.binding = binding;
		correlated.computed |= input->computed;
		correlated.keys = list_copy(outer->keys);
		foreach (lc, input->keys)
		{
			List *pair = lfirst(lc);
			Var	 *id   = linitial_node(Var, pair);

			score_walk_step(input->budget);
			if (id->varlevelsup == var->varlevelsup && id->varno == var->varno)
			{
				Var *key = copyObject(id);

				key->varlevelsup = 0;
				correlated.keys =
						lappend(correlated.keys,
								list_make2(key, lsecond(pair)));
			}
		}
		ref.varlevelsup = 0;
		return ungrouped_score_source((Node *)&ref, &correlated);
	}
	rte = rt_fetch(var->varno, query->rtable);
#if PG_VERSION_NUM >= 180000
	if (rte->rtekind == RTE_GROUP)
		return ungrouped_score_source(group_input(query, node), arg);
#endif
	if (rte->rtekind == RTE_JOIN)
		return ungrouped_score_source(
				list_nth(rte->joinaliasvars, var->varattno - 1), arg);
	if (rte->rtekind == RTE_SUBQUERY || rte->rtekind == RTE_CTE)
	{
		CommonTableExpr *cte	  = NULL;
		List			*substack = score_subquery_stack(rte, stack, &cte);
		GroupSource		 subinput = *input;
		Query			*sub;
		List			*outputs;
		TargetEntry		*tle;
		bool			 found;

		if (substack == NIL)
			return true;
		sub				   = linitial_node(Query, substack);
		subinput.outer	   = input;
		subinput.stack	   = substack;
		subinput.keys	   = NIL;
		subinput.row_level = false;
		if (rte->self_reference)
		{
			/* A recursive pass-through must carry both the seed text
			 * and its physical identity in their original positions. */
			if (!input->recursive ||
				sub != linitial(input->recursive->stack) ||
				var->varattno != input->column ||
				!OidIsValid(input->seed->relid))
				return true;
			*binding = *input->seed;
			if (input->seed->tableoids)
			{
				binding->tableoids = NIL;
				foreach (lc, input->recursive->keys)
				{
					List *pair = lfirst(lc);
					Var	 *id   = linitial_node(Var, pair);
					Expr *key  = lsecond(pair);

					score_walk_step(input->budget);
					if (list_member(input->seed->tableoids, key) &&
						list_member(
								projected_oids(input, var, id->varattno), key))
						binding->tableoids = lappend(binding->tableoids, key);
				}
				if (!binding->tableoids)
					return true;
			}
			if (input->computed)
			{
				binding->columns	= NIL;
				binding->partitions = NIL;
			}
			list_free(substack);
			return false;
		}
		outputs = sub->commandType == CMD_SELECT ? sub->targetList
												 : sub->returningList;
		tle		= get_tle_by_resno(outputs, var->varattno);
		/* Across a pull-up barrier the plan can lose even a bare
		 * column's relation. Bind it before core hides the source. */
		if (!query_preserves_score_rows(sub) || sub->limitOffset ||
			sub->limitCount || sub->sortClause || sub->hasWindowFuncs ||
			sub->hasTargetSRFs || sub->rowMarks || sub->cteList ||
			rte->security_barrier ||
			(cte && (cte->ctematerialized == CTEMaterializeAlways ||
					 (cte->ctematerialized == CTEMaterializeDefault &&
					  cte->cterefcount > 1) ||
					 cte->cterecursive)) ||
			contain_volatile_functions(
					cte ? (Node *)sub : (Node *)sub->targetList))
			binding->opaque = true;
		/* A row-level projection can use any output that traces back
		 * to the same scan's tableoid, not just grouped OID keys. */
		foreach (lc, input->row_level ? outputs : input->keys)
		{
			Expr		*outer;
			TargetEntry *target;
			Var			*id;

			score_walk_step(input->budget);
			if (input->row_level)
			{
				Var *key;

				target = lfirst_node(TargetEntry, lc);
				if (target->resjunk ||
					exprType((Node *)target->expr) != OIDOID)
					continue;
				key = makeVarFromTargetEntry(var->varno, target);
				key->varnullingrels = bms_copy(var->varnullingrels);
				outer				= (Expr *)key;
			}
			else
			{
				List *pair = lfirst(lc);
				Var	 *key  = linitial_node(Var, pair);

				if (key->varlevelsup || key->varno != var->varno ||
					key->varattno <= 0)
					continue;
				target = get_tle_by_resno(outputs, key->varattno);
				if (!target || target->resjunk)
					continue;
				outer = lsecond(pair);
			}
			id = (Var *)group_input(sub, (Node *)target->expr);
			if (IsA(id, Var) &&
				(!sub->groupingSets ||
				 grouped_score_column(sub, id->varno, id->varattno)))
				subinput.keys =
						lappend(subinput.keys,
								list_make2(
										projected_oid_var(sub, copyObject(id)),
										outer));
		}
		if (sub->setOperations)
		{
			if (cte && cte->cterecursive)
			{
				subinput.recursive = &subinput;
				subinput.column	   = var->varattno;
				subinput.seed	   = binding;
			}
			found = set_score_source(sub->setOperations, var, &subinput);
		}
		else
			found = !tle ||
					ungrouped_score_source((Node *)tle->expr, &subinput);
		list_free(subinput.keys);
		list_free(substack);
		return found;
	}
	if (rte->rtekind != RTE_RELATION)
		return false;
	/* An ordinary computed scalar supplies text, not a source row. */
	if (input->computed && !has_subclass(rte->relid) &&
		!has_superclass(rte->relid))
		return false;
	if (OidIsValid(binding->relid) && binding->relid != rte->relid)
		return true;
	binding->relid = rte->relid;
	binding->variable_source |= rte->inh && has_subclass(rte->relid);
	if (!input->computed)
	{
		binding->columns = list_make1(
				list_make2_oid(rte->relid, var->varattno));
		if (rte->inh && rte->relkind == RELKIND_PARTITIONED_TABLE)
			binding->partitions = list_make1(
					list_make2(query, makeInteger(var->varno)));
	}
	{
		List *keys = projected_oids(input, var, TableOidAttributeNumber);

		if (keys)
		{
			binding->tableoids =
					binding->tableoids
							? list_intersection(binding->tableoids, keys)
							: keys;
			return !binding->tableoids;
		}
		if (!binding->variable_source)
			return false;
	}
	/* A partitioned parent has no local statistics. The scorer rejects
	 * it with the partition-specific diagnostic when the OID is hidden. */
	return !(binding->opaque && rte->relkind == RELKIND_PARTITIONED_TABLE);
}

/* Inner GROUP BY keys alone cannot identify a regrouped row. A row-level
 * score can still obtain its physical source after subquery pull-up. */
static GroupBinding
group_score_binding(
		Node *left, List *stack, bool grouped, ScoreWalkBudget *budget)
{
	Query		*owner	 = linitial_node(Query, stack);
	GroupBinding binding = {0};
	GroupSource	 input =
			{.budget	= budget,
			 .stack		= stack,
			 .binding	= &binding,
			 .row_level = !grouped};
	ListCell *lc;

	foreach (lc, grouped ? owner->groupClause : NIL)
	{
		Var *key = (Var *)group_input(
				owner,
				get_sortgroupclause_expr(lfirst(lc), owner->targetList));
		Expr *grouped_key;

		score_walk_step(budget);
		if (!IsA(key, Var) || key->vartype != OIDOID || key->varlevelsup != 0)
			continue;
		grouped_key = grouped_score_column(owner, key->varno, key->varattno);
		if (grouped_key)
			input.keys = lappend(
					input.keys,
					list_make2(projected_oid_var(owner, key), grouped_key));
	}
	if (ungrouped_score_source(left, &input) ||
		(binding.sourceless && OidIsValid(binding.relid) &&
		 (has_subclass(binding.relid) || has_superclass(binding.relid))))
	{
		if (grouped || binding.opaque)
			tp_report_cannot_bind_error();
		return (GroupBinding){0};
	}
	list_free(input.keys);
	return binding;
}

/* Use core's plan-time pruning for each bare scan, not the union of
 * partitions in the final plan: a computed arm may scan the same parent
 * with different restrictions. Match the key expressions in plancat.c. */
static List *
bare_partition_leaves(Relation parent, Index rti, List *quals, List *sources)
{
	PartitionKey		key	  = RelationGetPartitionKey(parent);
	PartitionDesc		parts = RelationGetPartitionDesc(parent, true);
	PartitionSchemeData scheme =
			{.strategy		= key->strategy,
			 .partnatts		= key->partnatts,
			 .partopfamily	= key->partopfamily,
			 .partopcintype = key->partopcintype,
			 .partcollation = key->partcollation,
			 .parttyplen	= key->parttyplen,
			 .parttypbyval	= key->parttypbyval,
			 .partsupfunc	= key->partsupfunc};
	RelOptInfo *rel	 = makeNode(RelOptInfo);
	ListCell   *expr = list_head(key->partexprs);
	Bitmapset  *live;
	int			i = -1;

	check_stack_depth();
	rel->relid			  = rti;
	rel->part_scheme	  = &scheme;
	rel->nparts			  = parts->nparts;
	rel->boundinfo		  = parts->boundinfo;
	rel->baserestrictinfo = quals;
	rel->partexprs		  = palloc(sizeof(List *) * key->partnatts);
	for (int j = 0; j < key->partnatts; j++)
	{
		Expr *col;

		if (key->partattrs[j] != InvalidAttrNumber)
			col = (Expr *)
					makeVar(rti,
							key->partattrs[j],
							key->parttypid[j],
							key->parttypmod[j],
							key->parttypcoll[j],
							0);
		else
		{
			col = copyObject(lfirst(expr));
			ChangeVarNodes((Node *)col, 1, rti, 0);
			expr = lnext(key->partexprs, expr);
		}
		rel->partexprs[j] = list_make1(col);
	}
	live = prune_append_rel_partitions(rel);
	while ((i = bms_next_member(live, i)) >= 0)
	{
		Oid oid = parts->oids[i];

		if (!parts->is_leaf[i] || (!enable_partition_pruning && quals))
		{
			Relation child = try_table_open(oid, AccessShareLock);
			List	*child_quals;
			bool	 excluded = false;

			if (child == NULL)
				continue; /* concurrently detached and dropped */
			child_quals = map_partition_varattnos(quals, rti, child, parent);
			if (!parts->is_leaf[i])
				sources = bare_partition_leaves(
						child, rti, child_quals, sources);
			else
			{
				/* With pruning disabled, retain the constraint proof. */
				List *bound = RelationGetPartitionQual(child);

				ChangeVarNodes((Node *)bound, 1, rti, 0);
				excluded = predicate_refuted_by(bound, child_quals, false);
			}
			table_close(child, NoLock);
			if (!parts->is_leaf[i] || excluded)
				continue;
		}
		/* A zero attribute marks a physical source, not a column. */
		sources = lappend(sources, list_make2_oid(oid, InvalidAttrNumber));
	}
	return sources;
}

static List *
bare_partition_sources(List *scans, BM25OidCache *oids)
{
	List	 *sources = NIL;
	ListCell *lc;

	foreach (lc, scans)
	{
		List	*scan	= lfirst(lc);
		Query	*query	= linitial_node(Query, scan);
		int		 rti	= intVal(lsecond(scan));
		Oid		 relid	= rt_fetch(rti, query->rtable)->relid;
		Relation parent = table_open(relid, NoLock);
		Expr	*qual	= (Expr *)
				fold_score_expression(query->jointree->quals, oids);

		sources = bare_partition_leaves(
				parent, rti, make_ands_implicit(qual), sources);
		table_close(parent, NoLock);
	}
	return sources;
}

static Aggref *
tableoid_bound(Oid func, Var *tableoid)
{
	Aggref *agg = makeNode(Aggref);

	agg->aggfnoid	 = func;
	agg->aggtype	 = OIDOID;
	agg->aggargtypes = list_make1_oid(OIDOID);
	agg->args		 = list_make1(
			   makeTargetEntry((Expr *)copyObject(tableoid), 1, NULL, false));
	agg->aggkind = AGGKIND_NORMAL;
	agg->aggno = agg->aggtransno = -1;
	agg->location				 = -1;
	return agg;
}

/*
 * Run-time pruning can leave just one leaf. Prove that all contributors
 * came from it without adding tableoid to GROUP BY (which splits groups).
 * A mixed group keeps the logical parent, never one arbitrary leaf.
 * If all inputs are null-extended, both bounds stay NULL.
 */
static Expr *
grouped_partition_oid(Query *query, Var *tableoid, Oid parent)
{
	CaseExpr *result = makeNode(CaseExpr);
	CaseWhen *mixed	 = makeNode(CaseWhen);
	Aggref	 *lo	 = tableoid_bound(F_MIN_OID, tableoid);
	Aggref	 *hi	 = tableoid_bound(F_MAX_OID, tableoid);

	mixed->expr = (Expr *)makeFuncExpr(
			F_OIDNE,
			BOOLOID,
			list_make2(lo, hi),
			InvalidOid,
			InvalidOid,
			COERCE_EXPLICIT_CALL);
	mixed->result = (Expr *)makeConst(
			OIDOID,
			-1,
			InvalidOid,
			sizeof(Oid),
			ObjectIdGetDatum(parent),
			false,
			true);
	mixed->location	  = -1;
	result->casetype  = OIDOID;
	result->args	  = list_make1(mixed);
	result->defresult = (Expr *)copyObject(lo);
	result->location  = -1;
	query->hasAggs	  = true;
	return (Expr *)result;
}

/*
 * Carry one record of named fields for the anchor table's columns that a
 * BM25 index led by the anchor indexes after its first key; the scorer reads
 * the one its clause field names. Only grouped columns survive grouping.
 */
static List *
append_ranked_fields(
		List	  *args,
		Oid		   relid,
		AttrNumber anchor_attno,
		Node	  *anchor,
		Plan	  *plan,
		List	  *rtable,
		Query	  *group)
{
	List	 *fields = tp_anchor_field_attnos(relid, anchor_attno);
	ListCell *lc;
	RowExpr	 *row = makeNode(RowExpr);

	row->row_typeid = RECORDOID;
	row->row_format = COERCE_IMPLICIT_CAST;
	row->location	= -1;

	foreach (lc, fields)
	{
		AttrNumber	  attno = lfirst_int(lc);
		Expr		 *input;
		CoalesceExpr *text;

		if (group != NULL)
			input = grouped_score_column(group, ((Var *)anchor)->varno, attno);
		else if (plan != NULL)
			input = score_plan_attribute(anchor, plan, rtable, attno);
		else
		{
			Var	 *source = (Var *)strip_relabels(anchor);
			Oid	  type_oid;
			int32 typmod;
			Oid	  collation;
			Var	 *var;

			get_atttypetypmodcoll(
					relid, attno, &type_oid, &typmod, &collation);
			var =
					makeVar(source->varno,
							attno,
							type_oid,
							typmod,
							collation,
							source->varlevelsup);
			var->varnullingrels = bms_copy(source->varnullingrels);
#if PG_VERSION_NUM >= 180000
			var->varreturningtype = source->varreturningtype;
#endif
			input = (Expr *)var;
		}
		text = input == NULL ? NULL : ranked_field_text(input);
		if (text == NULL)
			continue;
		row->args = lappend(row->args, text);
		row->colnames =
				lappend(row->colnames,
						makeString(get_attname(relid, attno, false)));
	}
	list_free(fields);
	return row->args == NIL ? args : lappend(args, row);
}

/*
 * Leave the first-key anchor visible to index path selection.  Only scores
 * still evaluated as scalar expressions after planning need the actual
 * clause field; index-backed projections have already become score stubs.
 */
static Expr *
bind_ranked_field_input(
		OpExpr *op, TpQuery *query, PartitionScoreContext *context)
{
	Oid		   index_table;
	AttrNumber attnum = tp_index_key_attno(
			query->index_oid,
			tpquery_get_clause(query, 0).field_id + 1,
			&index_table);
	Oid source_table = score_expression_table(
			context->plan, linitial(op->args), context->rtable, true);
	Expr		 *input = NULL;
	CoalesceExpr *nonnull;
	Const		 *right;
	TpQuery		 *bound;
	Oid			  anchor_relid;
	AttrNumber	  anchor_attno;

	/* An expression anchor has no indexed row to take the field from. */
	if (OidIsValid(source_table) && attnum > 0 &&
		score_anchor_column(
				context->plan,
				linitial(op->args),
				context->rtable,
				&anchor_relid,
				&anchor_attno))
	{
		if (source_table != index_table)
			attnum = get_attnum(
					source_table, get_attname(index_table, attnum, false));
		input = score_plan_attribute(
				linitial(op->args), context->plan, context->rtable, attnum);
	}
	if (input == NULL)
		tp_report_cannot_bind_error();
	nonnull = ranked_field_text(input);
	if (nonnull == NULL)
		ereport(ERROR,
				(errcode(ERRCODE_DATATYPE_MISMATCH),
				 errmsg("ranked BM25 fallback requires text or text[]")));
	linitial(op->args) = nonnull;
	op->opno		   = nonnull->coalescetype == TEXTARRAYOID
							   ? context->oids->textarray_tpquery_operator_oid
							   : context->oids->text_tpquery_operator_oid;
	op->opfuncid	   = get_opcode(op->opno);
	op->inputcollid	   = nonnull->coalescecollid;
	right			   = copyObject(lsecond_node(Const, op->args));
	bound			   = (TpQuery *)PG_DETOAST_DATUM_COPY(right->constvalue);
	bound->flags &= ~TPQUERY_FLAG_FIELD_INPUT;
	right->constvalue = PointerGetDatum(bound);
	lsecond(op->args) = right;
	return linitial(nonnull->args);
}

/*
 * Whether node equals a score that query's own sort clauses collected.  An
 * equal expression in another query level reads other rows.
 */
static bool
score_listed(List *scores, Query *query, Node *node)
{
	ListCell *lc;

	foreach (lc, scores)
	{
		List *entry = lfirst(lc);

		if (linitial(entry) == query && equal(lsecond(entry), node))
			return true;
	}
	return false;
}

static SortGroupClause *
score_group_clause(Query *query, Node *node)
{
	ListCell *lc;

	foreach (lc, query->groupClause)
	{
		Node *key = get_sortgroupclause_expr(lfirst(lc), query->targetList);

		if (equal(node, group_input(query, key)))
			return lfirst(lc);
	}
	return NULL;
}

/* A grouped expression supplies its value, not its constituent columns. */
static bool
ungrouped_window_input(Node *node, void *arg)
{
	Query			*query = arg;
	SortGroupClause *sgc;

	if (!node)
		return false;
	sgc = score_group_clause(query, node);
	if (sgc && always_grouped(query, sgc))
		return false;
	if (IsA(node, Var))
		return ((Var *)node)->varlevelsup == 0;
	if (IsA(node, SubLink))
		return contain_vars_of_level(node, 0);
	return expression_tree_walker(node, ungrouped_window_input, arg);
}

/* Copy the window expression, expanding only group keys that contain ranks.
 * Recomputing such a key as a scalar needs all its inputs after grouping. */
static Node *
window_score_input(Node *node, void *arg)
{
	PartitionScoreContext *context = arg;
	Query				  *query   = context->query;
	Node				  *input;
	Node				  *copy;
	int					   count = list_length(context->window_scores);
	ListCell			  *lc;

	if (node == NULL || score_walk_boundary(node))
		return copyObject(node);

	input = group_input(query, node);
	if (IsA(input, OpExpr) &&
		score_listed(context->ranked_scores, query, input))
	{
		copy				   = copyObject(input);
		context->window_scores = lappend(context->window_scores, copy);
	}
	else
		copy = expression_tree_mutator(input, window_score_input, arg);
	if (list_length(context->window_scores) == count)
		return input == node ? copy : copyObject(node);
	if (!score_group_clause(query, input) ||
		!expression_tree_walker(input, ungrouped_window_input, query))
		return copy;

	/* Only this grouped subexpression must reuse its rank. Other operands
	 * of the window key can still compute independent scalar scores. */
	for_each_from(lc, context->window_scores, count)
	{
		Node	*score = lfirst(lc);
		TpQuery *value = extract_tpquery_from_expr(score, context->oids);

		if (value && tpquery_is_multifield(value))
			tp_report_cannot_bind_error();
		if (!value)
			context->shared_window_scores =
					lappend(context->shared_window_scores, score);
	}
	context->window_scores = list_truncate(context->window_scores, count);
	return copyObject(node);
}

/* The parser can reuse a ranking's target for a scalar window sort key. */
static void
separate_window_scores(Query *query, PartitionScoreContext *context)
{
	ListCell *lc;

	foreach (lc, query->windowClause)
	{
		WindowClause *window = lfirst_node(WindowClause, lc);
		List		 *keys =
				list_concat_copy(window->partitionClause, window->orderClause);
		ListCell *key;

		foreach (key, keys)
		{
			SortGroupClause *sgc = lfirst_node(SortGroupClause, key);
			TargetEntry *tle = get_sortgroupclause_tle(sgc, query->targetList);
			TargetEntry *scalar;
			int			 count = list_length(context->window_scores);
			Node		*expr = window_score_input((Node *)tle->expr, context);

			if (list_length(context->window_scores) == count)
			{
				if (is_bm25_score_opexpr((Node *)tle->expr, context->oids) &&
					!score_listed(
							context->ranked_scores, query, (Node *)tle->expr))
					context->window_scores = list_append_unique_ptr(
							context->window_scores, tle->expr);
				continue;
			}
			scalar = makeTargetEntry(
					(Expr *)expr,
					list_length(query->targetList) + 1,
					NULL,
					true);
			sgc->tleSortGroupRef =
					assignSortGroupRef(scalar, query->targetList);
			query->targetList = lappend(query->targetList, scalar);
		}
		list_free(keys);
	}
}

static Node *
bind_partition_score_mutator(Node *node, void *arg)
{
	PartitionScoreContext *context = arg;
	OpExpr				  *op;
	Node				  *row_source;
	Expr				  *table_expr = NULL;
	Oid					   funcid;
	bool				   ordering;
	bool				   ranked;
	bool				   unbound;
	bool				   shared;
	bool				   anchored	   = false;
	bool				   null_anchor = false;
	bool				   scalar_set;
	Expr				  *bound_field = NULL;
	bool				   needs_context;
	bool				   var_anchor;
	TpQuery				  *query;
	Oid					   anchor_relid = InvalidOid;
	AttrNumber			   anchor_attno = InvalidAttrNumber;
	Oid					   anchor_func;
	Oid					   table_oid	= InvalidOid;
	Var					  *group_anchor = NULL;
	Expr				  *group_table	= NULL;
	GroupBinding		   binding		= {0};

	if (node == NULL)
		return NULL;
	/* Core compares expressions without their locations. A scalar score
	 * was kept as the operator's function to distinguish it from a rank. */
	if (context->plan && IsA(node, FuncExpr) &&
		((FuncExpr *)node)->location == TP_SCALAR_SCORE_LOCATION)
	{
		FuncExpr *func = (FuncExpr *)node;
		Oid opno = getBaseType(exprType(linitial(func->args))) == TEXTARRAYOID
						 ? context->oids->textarray_tpquery_operator_oid
						 : context->oids->text_tpquery_operator_oid;

		node = (Node *)make_opclause(
				opno,
				FLOAT8OID,
				false,
				linitial(func->args),
				lsecond(func->args),
				func->funccollid,
				func->inputcollid);
		((OpExpr *)node)->opfuncid = func->funcid;
	}
	if (IsA(node, Query))
	{
		PartitionScoreContext subcontext = *context;
		Query				 *query		 = (Query *)node;

		subcontext.query = query;
		/* lcons() extends a list in place, which later siblings would see. */
		subcontext.query_stack = lcons(query, list_copy(context->query_stack));
		subcontext.row_level   = false;
		subcontext.in_aggref   = false;
		subcontext.group_key   = false;
		subcontext.scalar	   = false;
		subcontext.window_scores		= NIL;
		subcontext.shared_window_scores = NIL;
		separate_window_scores(query, &subcontext);
		query = query_tree_mutator(
				query, bind_partition_score_mutator, &subcontext, 0);
		query->hasAggs = subcontext.query->hasAggs;
		return (Node *)query;
	}

	if (context->query != NULL && !context->scalar &&
		(IsA(node, Aggref) || IsA(node, WindowFunc) ||
		 node == context->query->havingQual ||
		 list_member_ptr(context->window_scores, node)))
	{
		PartitionScoreContext scalar = *context;

		scalar.scalar = true;
		scalar.row_level |= IsA(node, Aggref);
		scalar.in_aggref |= IsA(node, Aggref);
		return bind_partition_score_mutator(node, &scalar);
	}
	/*
	 * Keep ordering operators visible to index path selection.  The tableoid
	 * carried by tp_carry_partition_tableoid() binds any that a Sort or
	 * projection ultimately evaluates.
	 */
	ordering = !context->scalar &&
			   score_listed(context->ordering_scores, context->query, node);
	unbound = list_member_ptr(context->unbound_scores, node);
	shared	= !context->scalar && IsA(node, OpExpr) &&
			 list_member(context->shared_window_scores, node);
	ranked = unbound ||
			 (!context->scalar &&
			  score_listed(context->ranked_scores, context->query, node));
	scalar_set = !ranked && !context->row_level &&
				 list_member_ptr(context->set_scores, node);

	if (context->query != NULL && !context->row_level &&
		(IsA(node, Aggref) || node == (Node *)context->query->jointree))
	{
		PartitionScoreContext rowcontext = *context;

		/* WHERE and JOIN quals are never projections of the sort key. */
		rowcontext.scalar	 = true;
		rowcontext.row_level = true;
		rowcontext.in_aggref |= IsA(node, Aggref);
		return bind_partition_score_mutator(node, &rowcontext);
	}

	/* The entire grouping expression, including any wrapped scores, is
	 * evaluated on input rows rather than on the resulting group. */
	if (context->query && !context->row_level && !context->group_key &&
		context->query->groupClause && !IsA(node, List) &&
		!IsA(node, TargetEntry) && score_group_clause(context->query, node))
	{
		PartitionScoreContext row = *context;

		row.group_key = true;
		return bind_partition_score_mutator(node, &row);
	}

	if (context->query && is_bm25_score_opexpr(node, context->oids))
	{
		Query *owner   = context->query;
		List  *args	   = ((OpExpr *)node)->args;
		Node  *left	   = strip_relabels(linitial(args));
		Var	  *source  = (Var *)group_input(owner, left);
		bool   grouped = !context->row_level && !context->group_key &&
					   owner->groupClause;
		bool projected = false;

		/* A constant NULL key has no row source. Use the non-strict
		 * anchor scorer before core can fold the entire ranking to NULL. */
		null_anchor = ranked && IsA(left, Const) &&
					  ((Const *)left)->constisnull &&
					  exprType(strip_relabels(lsecond(args))) ==
							  context->oids->rowquery_type_oid;
		if (!IsA(source, Var))
		{
			ScoreSourceContext input = {0};

			if (!score_source_walker(left, &input) && input.source)
				source = (Var *)group_input(owner, (Node *)input.source);
		}
		if (IsA(source, Var) && source->varlevelsup == 0 &&
			source->varno > 0 && source->varattno > 0)
		{
			RangeTblEntry *rte = rt_fetch(source->varno, owner->rtable);

			projected = rte->rtekind == RTE_SUBQUERY ||
						rte->rtekind == RTE_CTE;
			if (grouped && rte->rtekind == RTE_RELATION)
			{
				bool inherited = rte->inh && has_subclass(rte->relid);

				group_table = grouped_score_column(
						owner, source->varno, TableOidAttributeNumber);
				if (inherited && group_table == NULL &&
					rte->relkind != RELKIND_PARTITIONED_TABLE)
					tp_report_cannot_bind_error();
				if (inherited && rte->relkind == RELKIND_PARTITIONED_TABLE)
				{
					group_anchor = source;
					ordering	 = false;
				}
			}
		}
		if (!group_anchor && (projected || (grouped && !ranked)))
		{
			List *column;

			binding = group_score_binding(
					left, context->query_stack, grouped, context->budget);
			column = binding.columns ? linitial(binding.columns) : NIL;

			/* Different set arms need a proven physical source and a
			 * first-key check for each contributing column. */
			if (ranked && !binding.tableoids &&
				list_length(binding.columns) > 1)
				tp_report_cannot_bind_error();
			if (ranked && !grouped && !binding.opaque)
			{
				/* Without a base Var yet, a private call would capture
				 * InvalidOid. Bind after pull-up, just as for a scan. */
				ordering = true;
				query	 = extract_tpquery_from_expr(node, context->oids);
				if (query && column &&
					OidIsValid(get_tpquery_index_oid(query)))
					tp_validate_anchor(
							get_tpquery_index_oid(query),
							linitial_oid(column),
							lsecond_oid(column),
							tpquery_is_multifield(query),
							true);
				binding = (GroupBinding){0};
			}

			/* A CTE scan can hide even a fixed physical table. Keep its
			 * identity separate from the column used for anchor checks. */
			if (OidIsValid(binding.relid))
			{
				ordering = false;
				if (binding.tableoids)
					table_expr = linitial(binding.tableoids);
				else
					table_expr = (Expr *)makeConst(
							OIDOID,
							-1,
							InvalidOid,
							sizeof(Oid),
							ObjectIdGetDatum(binding.relid),
							false,
							true);
				anchored = true;
				if (column)
				{
					anchor_relid = linitial_oid(column);
					anchor_attno = lsecond_oid(column);
				}
			}
		}
	}

	node = expression_tree_mutator(node, bind_partition_score_mutator, arg);
	if (context->plan && IsA(node, FuncExpr) &&
		(((FuncExpr *)node)->funcid == context->oids->anchor_score_func_oid ||
		 ((FuncExpr *)node)->funcid ==
				 context->oids->anchor_array_score_func_oid))
	{
		FuncExpr *func = (FuncExpr *)node;

		/* A pulled-up grouped projection may expose the other keys.
		 * Never use a subquery's output numbers as table attributes. */
		if (func->location == TP_RANKED_SCORE_LOCATION)
		{
			int64 desc = DatumGetInt64(
					lfourth_node(Const, func->args)->constvalue);

			func->args = append_ranked_fields(
					func->args,
					tp_anchor_desc_relid(desc),
					tp_anchor_desc_attno(desc),
					linitial(func->args),
					context->plan,
					context->rtable,
					NULL);
			func->location = -1;
		}
		/* Core folds a fixed table OID's relabel into an INTERNAL Const.
		 * Restore the displayable OID for EXPLAIN VERBOSE. */
		if (IsA(lthird(func->args), Const))
		{
			Const *id = lthird_node(Const, func->args);

			if (id->consttype == INTERNALOID && !id->constisnull)
				lthird(func->args) = makeRelabelType(
						(Expr *)makeConst(
								OIDOID,
								-1,
								InvalidOid,
								sizeof(Oid),
								id->constvalue,
								false,
								true),
						INTERNALOID,
						-1,
						InvalidOid,
						COERCE_IMPLICIT_CAST);
		}
	}
	if (ordering && IsA(node, OpExpr) &&
		score_needs_field_input((OpExpr *)node, context->oids))
	{
		TpQuery *bound;

		query = extract_tpquery_from_expr(node, context->oids);
		bound = (TpQuery *)PG_DETOAST_DATUM_COPY(PointerGetDatum(query));
		bound->flags |= TPQUERY_FLAG_FIELD_INPUT;
		lsecond(((OpExpr *)node)->args) = makeConst(
				context->oids->tpquery_type_oid,
				-1,
				InvalidOid,
				-1,
				PointerGetDatum(bound),
				false,
				false);
	}
	if (ranked && IsA(node, OpExpr))
		((OpExpr *)node)->location = TP_RANKED_SCORE_LOCATION;
	if ((ordering && !unbound && !shared) || !IsA(node, OpExpr))
		return node;
	op		   = (OpExpr *)node;
	row_source = linitial(op->args);
	query	   = extract_tpquery_from_expr(node, context->oids);
	/* Preserve legacy ordered paths such as ROW_NUMBER() OVER (ORDER BY
	 * text <@> 'term'). A late-inlined scalar has neither marker. */
	if (context->query && !ranked && query && !tpquery_is_multifield(query))
		op->location = TP_SCALAR_SCORE_LOCATION;
	if (context->plan != NULL)
	{
		ranked	 = op->location == TP_RANKED_SCORE_LOCATION;
		anchored = score_anchor_column(
				context->plan,
				linitial(op->args),
				context->rtable,
				&anchor_relid,
				&anchor_attno);
		if (anchored && query != NULL &&
			OidIsValid(get_tpquery_index_oid(query)))
			/* A custom plan sees the constant the Query-level pass did not. */
			tp_validate_anchor(
					get_tpquery_index_oid(query),
					anchor_relid,
					anchor_attno,
					tpquery_is_multifield(query),
					ranked);
	}
	needs_context = score_needs_partition_context(op, context->oids);
	var_anchor	  = IsA(strip_relabels(row_source), Var);
	if (context->plan != NULL && query != NULL &&
		((query->flags & TPQUERY_FLAG_FIELD_INPUT) ||
		 (ranked && score_needs_field_input(op, context->oids))))
		bound_field = bind_ranked_field_input(op, query, context);
	/* Guard standalone scores before core splits off ON CONFLICT, MERGE
	 * and RETURNING. Keep ranked keys intact until index path selection. */
	if ((context->plan && ranked) ||
		(context->query && op->location == TP_INVALID_STANDALONE_LOCATION))
		bind_empty_first_field(op, query, ranked);
	/* Core may sort a set input to compare it, even when the user's
	 * ordering does not rank that input. Keep scalar keys off index paths. */
	if (!table_expr && !group_anchor && !context->row_level &&
		(context->scalar || scalar_set) &&
		((!needs_context &&
		  (scalar_set || (query && tpquery_is_multifield(query)))) ||
		 (needs_context && context->query->groupClause != NIL)))
		return scalar_score_call(op);
	if (!needs_context && !table_expr && !group_anchor && !null_anchor)
		return node;
	if (!group_anchor && !table_expr && !null_anchor &&
		context->query != NULL && !context->row_level && !unbound && !shared &&
		(context->query->hasAggs || context->query->groupClause != NIL))
		return node;

	if (!scalar_set && !group_anchor && !table_expr && query != NULL &&
		tpquery_is_explicit_index(query) && var_anchor &&
		get_rel_relkind(query->index_oid) == RELKIND_INDEX &&
		get_rel_relispartition(get_index_table_oid(query->index_oid)))
	{
		/*
		 * Validate a named leaf only after partition pruning has run.  An
		 * aggregate's input has no per-row tableoid after grouping, so bind
		 * its scores to the row's own tableoid here instead.
		 */
		if (context->query != NULL && !context->in_aggref)
			return node;

		table_oid = score_expression_table(
				context->plan, row_source, context->rtable, false);

		/* An unranked untyped score trusts a coerced column, as before. */
		if (OidIsValid(table_oid) &&
			table_oid != get_index_table_oid(query->index_oid) &&
			(ranked || tpquery_is_multifield(query) || IsA(row_source, Var)))
			tp_report_wrong_leaf_error(query->index_oid, table_oid);
		if (OidIsValid(table_oid))
			return node;
	}

	funcid		= op->opno == context->oids->textarray_tpquery_operator_oid
						? context->oids->partition_array_score_func_oid
						: context->oids->partition_score_func_oid;
	anchor_func = op->opno == context->oids->textarray_tpquery_operator_oid
						? context->oids->anchor_array_score_func_oid
						: context->oids->anchor_score_func_oid;
	/* An older extension SQL version has no partition-aware overload yet. */
	if (!OidIsValid(funcid))
		return node;

	if (context->query != NULL && !table_expr)
	{
		Var *anchor = group_anchor ? group_anchor
								   : (Var *)strip_relabels(linitial(op->args));

		table_expr = (Expr *)score_tableoid_var(
				group_anchor ? (Node *)group_anchor : row_source,
				context->query_stack);
		if (table_expr != NULL && IsA(anchor, Var) && anchor->varattno > 0)
		{
			Var	  *tableoid = (Var *)table_expr;
			Query *owner =
					list_nth(context->query_stack, tableoid->varlevelsup);

			anchored	 = var_anchor;
			anchor_relid = rt_fetch(tableoid->varno, owner->rtable)->relid;
			anchor_attno = anchor->varattno;
			if (group_anchor)
			{
				table_expr = group_table;
				if (!table_expr)
					table_expr = grouped_partition_oid(
							owner, tableoid, anchor_relid);
			}
		}
	}
	else if (context->plan)
	{
		table_oid = score_expression_table(
				context->plan, row_source, context->rtable, false);
		if (!OidIsValid(table_oid))
		{
			table_expr = score_plan_attribute(
					row_source,
					context->plan,
					context->rtable,
					TableOidAttributeNumber);
			/* A logical parent cannot stand in for a named physical leaf. */
			if (table_expr == NULL && OidIsValid(anchor_relid) &&
				get_rel_relkind(anchor_relid) == RELKIND_PARTITIONED_TABLE)
				table_oid = anchor_relid;
		}
	}

	/*
	 * A run-time query value is checked against its anchor when it arrives.
	 * A ranked anchor that is no table column gets an invalid relid, which
	 * fails a later clause field the way a constant value fails it. Mark
	 * computed scalar text explicitly too: its tableoid can locate a parent
	 * index's statistics but does not bind the text to a named leaf.
	 */
	if (!anchored && (ranked || (!var_anchor && table_expr != NULL)))
	{
		anchored	 = true;
		anchor_relid = InvalidOid;
		anchor_attno = InvalidAttrNumber;
	}
	anchored = anchored && OidIsValid(anchor_func) &&
			   (group_anchor || OidIsValid(binding.relid) ||
				(table_expr && query && tpquery_is_multifield(query)) ||
				!IsA(lsecond(op->args), Const));
	if (table_expr == NULL)
	{
		if (!OidIsValid(table_oid) && !anchored)
			return node;
		table_expr = (Expr *)makeConst(
				OIDOID,
				-1,
				InvalidOid,
				sizeof(Oid),
				ObjectIdGetDatum(table_oid),
				false,
				true);
	}

	/*
	 * The overload takes internal so that SQL callers, which cannot construct
	 * one, cannot name a partition; the relabeled OID needs no conversion.
	 */
	table_expr = (Expr *)makeRelabelType(
			table_expr, INTERNALOID, -1, InvalidOid, COERCE_IMPLICIT_CAST);
	op->args = lappend(op->args, table_expr);
	if (anchored)
	{
		int64 desc = tp_anchor_desc_make(anchor_relid, anchor_attno, ranked);

		if (shared)
			desc |= TP_ANCHOR_LEGACY_ONLY;
		/* Only strict operators need an empty-string substitute. The
		 * anchor scorer distinguishes a missing row from supplied text. */
		if (bound_field)
		{
			desc |= TP_ANCHOR_FIELD_BOUND;
			linitial(op->args) = bound_field;
		}
		else if (context->plan)
			linitial(op->args) = row_source;
		if (binding.scalar_arm && binding.columns)
		{
			desc |= TP_ANCHOR_MIXED;
			binding.columns = list_concat(
					binding.columns,
					bare_partition_sources(binding.partitions, context->oids));
		}
		op->args =
				lappend(op->args,
						makeConst(
								INT8OID,
								-1,
								InvalidOid,
								sizeof(int64),
								Int64GetDatum(desc),
								false,
								get_typbyval(INT8OID)));
		if (list_length(binding.columns) > 1)
		{
			int		   n	 = list_length(binding.columns) - 1;
			oidvector *extra = buildoidvector(NULL, 2 * n);
			ListCell  *lc;

			for_each_from(lc, binding.columns, 1)
			{
				List *pair = lfirst(lc);
				int	  pos  = 2 * (foreach_current_index(lc) - 1);

				extra->values[pos]	   = linitial_oid(pair);
				extra->values[pos + 1] = lsecond_oid(pair);
			}
			op->args =
					lappend(op->args,
							makeConst(
									OIDVECTOROID,
									-1,
									InvalidOid,
									-1,
									PointerGetDatum(extra),
									false,
									false));
		}
		else if (
				ranked && !binding.columns && !unbound && !shared &&
				(!context->plan || !query) && OidIsValid(anchor_relid))
			op->args = append_ranked_fields(
					op->args,
					anchor_relid,
					anchor_attno,
					group_anchor ? (Node *)group_anchor : row_source,
					context->plan,
					context->rtable,
					group_anchor ? context->query : NULL);
		funcid = anchor_func;
	}
	/* A private function is no longer recognized as a score operator. */
	if (context->query != NULL && !anchored)
		bind_empty_first_field(op, query, ranked);

	node = (Node *)makeFuncExpr(
			funcid,
			FLOAT8OID,
			op->args,
			op->opcollid,
			op->inputcollid,
			COERCE_EXPLICIT_CALL);
	if (anchored && ranked && list_length(binding.columns) == 1 && !unbound &&
		!shared)
		((FuncExpr *)node)->location = TP_RANKED_SCORE_LOCATION;
	return node;
}

/* Only scores still evaluated in RETURNING lack the source row's fields. */
static Node *
reject_returning_field_mutator(Node *node, void *arg)
{
	BM25OidCache *oids = arg;
	TpQuery		 *query;

	if (node == NULL)
		return NULL;
	query = IsA(node, OpExpr) ? extract_tpquery_from_expr(node, oids) : NULL;
	if (query != NULL &&
		((query->flags & TPQUERY_FLAG_FIELD_INPUT) ||
		 (((OpExpr *)node)->location == TP_RANKED_SCORE_LOCATION &&
		  score_needs_field_input((OpExpr *)node, oids))))
		tp_report_cannot_bind_error();
	node = expression_tree_mutator(node, reject_returning_field_mutator, oids);
	if (IsA(node, FuncExpr))
	{
		FuncExpr *func = (FuncExpr *)node;

		/* A run-time query checks its requested field at execution. */
		if ((func->funcid == oids->anchor_score_func_oid ||
			 func->funcid == oids->anchor_array_score_func_oid) &&
			list_length(func->args) == 5 &&
			exprType(llast(func->args)) == RECORDOID)
			func->args = list_truncate(func->args, 4);
	}
	return node;
}

static void
bind_partition_scores_in_plan(Plan *plan, List *rtable, BM25OidCache *oids)
{
	PartitionScoreContext context =
			{.oids = oids, .rtable = rtable, .plan = plan};
	List	 *children = NIL;
	ListCell *lc;

	if (plan == NULL)
		return;

	if (IsA(plan, ModifyTable))
		((ModifyTable *)plan)->returningLists = (List *)
				reject_returning_field_mutator(
						(Node *)((ModifyTable *)plan)->returningLists, oids);
	plan->targetlist = (List *)
			bind_partition_score_mutator((Node *)plan->targetlist, &context);
	plan->qual = (List *)
			bind_partition_score_mutator((Node *)plan->qual, &context);
	if (IsA(plan, NestLoop) || IsA(plan, MergeJoin) || IsA(plan, HashJoin))
		((Join *)plan)->joinqual = (List *)bind_partition_score_mutator(
				(Node *)((Join *)plan)->joinqual, &context);
	if (IsA(plan, Result))
		((Result *)plan)->resconstantqual = bind_partition_score_mutator(
				((Result *)plan)->resconstantqual, &context);
	if (IsA(plan, HashJoin))
	{
		HashJoin *join = (HashJoin *)plan;

		join->hashclauses = (List *)bind_partition_score_mutator(
				(Node *)join->hashclauses, &context);
		join->hashkeys = (List *)
				bind_partition_score_mutator((Node *)join->hashkeys, &context);
	}
	if (IsA(plan, Hash))
		((Hash *)plan)->hashkeys = (List *)bind_partition_score_mutator(
				(Node *)((Hash *)plan)->hashkeys, &context);
	if (IsA(plan, MergeJoin))
		((MergeJoin *)plan)->mergeclauses = (List *)
				bind_partition_score_mutator(
						(Node *)((MergeJoin *)plan)->mergeclauses, &context);

	bind_partition_scores_in_plan(plan->lefttree, rtable, oids);
	bind_partition_scores_in_plan(plan->righttree, rtable, oids);

	if (IsA(plan, Append))
		children = ((Append *)plan)->appendplans;
	else if (IsA(plan, MergeAppend))
		children = ((MergeAppend *)plan)->mergeplans;
	else if (IsA(plan, CustomScan))
		children = ((CustomScan *)plan)->custom_plans;
	else if (IsA(plan, SubqueryScan))
		bind_partition_scores_in_plan(
				((SubqueryScan *)plan)->subplan, rtable, oids);

	foreach (lc, children)
		bind_partition_scores_in_plan(lfirst(lc), rtable, oids);
}

/*
 * Extract a TpQuery from an expression, if present.
 * Returns NULL if the expression doesn't contain a bm25query constant.
 */
static TpQuery *
extract_tpquery_from_expr(Node *node, BM25OidCache *oids)
{
	if (node == NULL)
		return NULL;

	if (IsA(node, OpExpr))
	{
		OpExpr *opexpr = (OpExpr *)node;

		if ((opexpr->opno == oids->text_tpquery_operator_oid ||
			 opexpr->opno == oids->textarray_tpquery_operator_oid) &&
			list_length(opexpr->args) == 2)
		{
			Node *right = lsecond(opexpr->args);

			if (IsA(right, FuncExpr))
				right = fold_score_expression(right, oids);

			if (IsA(right, Const))
			{
				Const *constNode = (Const *)right;

				if (constNode->consttype == oids->tpquery_type_oid &&
					!constNode->constisnull)
				{
					return (TpQuery *)DatumGetPointer(constNode->constvalue);
				}
			}
		}
	}

	return NULL;
}

/*
 * Resolve the literal index name of a parameterized text constructor.
 */
static Oid
extract_named_index_oid(Node *node, BM25OidCache *oids)
{
	FuncExpr *func;
	Const	 *name;
	int		  name_arg;
	char	 *index_name;
	Oid		  index_oid;

	node = strip_relabels(node);
	if (!IsA(node, FuncExpr))
		return InvalidOid;

	func = (FuncExpr *)node;
	if (func->funcid == oids->bm25_query_func_oid)
		name_arg = 0;
	else if (func->funcid == oids->to_bm25query_func_oid)
		name_arg = 1;
	else
		return InvalidOid;

	if (list_length(func->args) <= name_arg ||
		!IsA(list_nth(func->args, name_arg), Const))
		return InvalidOid;

	name = (Const *)list_nth(func->args, name_arg);
	if (name->constisnull || name->consttype != TEXTOID)
		return InvalidOid;

	index_name = TextDatumGetCString(name->constvalue);
	index_oid  = tp_resolve_index_name_shared(index_name);
	pfree(index_name);
	return index_oid;
}

static Oid
extract_tpquery_index_oid(Node *node, BM25OidCache *oids)
{
	TpQuery *query = extract_tpquery_from_expr(node, oids);

	if (query != NULL)
		return get_tpquery_index_oid(query);

	if (IsA(node, OpExpr) && list_length(((OpExpr *)node)->args) == 2)
		return extract_named_index_oid(lsecond(((OpExpr *)node)->args), oids);

	return InvalidOid;
}

static TpQuery *
scan_query_value(Node *node, BM25OidCache *oids)
{
	Const *value;

	if (!is_bm25_score_opexpr(node, oids) ||
		list_length(((OpExpr *)node)->args) != 2)
		return NULL;
	value = tp_scan_query_constant(lsecond(((OpExpr *)node)->args));
	if (!value || value->constisnull ||
		value->consttype != oids->tpquery_type_oid)
		return NULL;
	return (TpQuery *)DatumGetPointer(value->constvalue);
}

/* Find the first known query value in a scan's expressions. */
static TpQuery *
find_tpquery_in_list(List *exprlist, BM25OidCache *oids)
{
	ListCell *lc;

	foreach (lc, exprlist)
	{
		Node	*node	 = (Node *)lfirst(lc);
		TpQuery *tpquery = scan_query_value(node, oids);

		if (tpquery != NULL)
			return tpquery;
	}

	return NULL;
}

/*
 * Check if scan_index is a descendant of specified_index via partitioned
 * index inheritance or regular table inheritance.
 *
 * For partitioned indexes, walks up the index inheritance chain.
 * For regular indexes, checks if the scan index's table inherits
 * from the specified index's table (PG17 planner may choose child
 * table indexes).
 */
static bool
is_child_partition_index(Oid specified_index_oid, Oid scan_index_oid)
{
	char relkind;
	Oid	 current_oid;
	int	 depth;

	/*
	 * Check if specified index is a partitioned index or a regular
	 * index on an inheritance parent table.  For regular inheritance,
	 * PG17's planner may choose the child table's index instead of
	 * the parent's.
	 */
	relkind = get_rel_relkind(specified_index_oid);
	if (relkind != RELKIND_PARTITIONED_INDEX && relkind != RELKIND_INDEX)
		return false;

	/*
	 * For regular (non-partitioned) indexes, check table-level
	 * inheritance: does the scan index's table inherit from the
	 * specified index's table?
	 */
	if (relkind == RELKIND_INDEX)
	{
		Oid specified_table = get_index_table_oid(specified_index_oid);

		/* Must be a different table (child), not the same table */
		if (!OidIsValid(specified_table) ||
			specified_table == get_index_table_oid(scan_index_oid))
			return false;
		return tp_indexes_match_by_attribute(
				scan_index_oid, specified_index_oid);
	}

	/*
	 * Walk up the inheritance chain from scan_index_oid. At each step, look
	 * up the parent in pg_inherits. If we reach specified_index_oid, return
	 * true. Limit depth to prevent infinite loops.
	 */
	current_oid = scan_index_oid;
	for (depth = 0; depth < 100; depth++)
	{
		Relation	inhrel;
		SysScanDesc scan;
		HeapTuple	tuple;
		ScanKeyData skey;
		Oid			parent_oid = InvalidOid;

		inhrel = table_open(InheritsRelationId, AccessShareLock);

		ScanKeyInit(
				&skey,
				Anum_pg_inherits_inhrelid,
				BTEqualStrategyNumber,
				F_OIDEQ,
				ObjectIdGetDatum(current_oid));

		scan = systable_beginscan(
				inhrel, InheritsRelidSeqnoIndexId, true, NULL, 1, &skey);

		tuple = systable_getnext(scan);
		if (tuple != NULL)
		{
			Form_pg_inherits inhform = (Form_pg_inherits)GETSTRUCT(tuple);
			parent_oid				 = inhform->inhparent;
		}

		systable_endscan(scan);
		table_close(inhrel, AccessShareLock);

		if (!OidIsValid(parent_oid))
			return false; /* No parent, reached top without finding match */

		if (parent_oid == specified_index_oid)
			return true; /* Found the specified index in the chain */

		current_oid = parent_oid;
	}

	return false; /* Depth limit exceeded */
}

/*
 * Get the table OID that an index is built on.
 */
static Oid
get_index_table_oid(Oid index_oid)
{
	HeapTuple	  idx_tuple;
	Form_pg_index idx_form;
	Oid			  result = InvalidOid;

	idx_tuple = SearchSysCache1(INDEXRELID, ObjectIdGetDatum(index_oid));
	if (HeapTupleIsValid(idx_tuple))
	{
		idx_form = (Form_pg_index)GETSTRUCT(idx_tuple);
		result	 = idx_form->indrelid;
		ReleaseSysCache(idx_tuple);
	}
	return result;
}

/*
 * Check if an index is a BM25 index.
 */
static bool
is_bm25_index(Oid index_oid, Oid bm25_am_oid)
{
	HeapTuple classTuple;
	bool	  result = false;

	classTuple = SearchSysCache1(RELOID, ObjectIdGetDatum(index_oid));
	if (HeapTupleIsValid(classTuple))
	{
		Form_pg_class classForm = (Form_pg_class)GETSTRUCT(classTuple);
		result					= (classForm->relam == bm25_am_oid);
		ReleaseSysCache(classTuple);
	}
	return result;
}

static IndexOptInfo *find_index_opt_info(RelOptInfo *rel, Oid index_oid);

/*
 * Cache index identity, not usability: ordering and predicates are per path.
 */
static IndexOptInfo *
find_required_index_opt_info(RelOptInfo *rel, Oid required_index)
{
	IndexOptInfo *indexinfo;
	ListCell	 *lc;

	if (current_planning_context != NULL)
	{
		foreach (lc, current_planning_context->index_matches)
		{
			ExplicitIndexMatch *match = (ExplicitIndexMatch *)lfirst(lc);

			if (match->rel == rel &&
				match->required_index_oid == required_index)
				return match->indexinfo;
		}
	}

	indexinfo = find_index_opt_info(rel, required_index);
	/* A partition's or an inheritance child's index stands in for it. */
	if (indexinfo == NULL)
	{
		foreach (lc, rel->indexlist)
		{
			IndexOptInfo *candidate = lfirst_node(IndexOptInfo, lc);

			if (is_child_partition_index(required_index, candidate->indexoid))
			{
				indexinfo = candidate;
				break;
			}
		}
	}

	if (current_planning_context != NULL)
	{
		MemoryContext old_context = MemoryContextSwitchTo(
				current_planning_context->cache_context);
		ExplicitIndexMatch *match = palloc(sizeof(ExplicitIndexMatch));

		match->rel				  = rel;
		match->required_index_oid = required_index;
		match->indexinfo		  = indexinfo;
		current_planning_context->index_matches =
				lappend(current_planning_context->index_matches, match);
		MemoryContextSwitchTo(old_context);
	}

	return indexinfo;
}

/*
 * Whether candidate can serve the path's ordering.  A BM25 scan orders only
 * by its first key, so that key, its sort family and its collation must
 * match; the key count and later keys do not matter.
 */
static bool
index_matches_path_ordering(
		IndexPath *path, IndexOptInfo *candidate, Oid bm25_am_oid)
{
	OpExpr *orderby;

	if (candidate->relam != bm25_am_oid || !candidate->amcanorderbyop ||
		!equal(linitial_node(TargetEntry, candidate->indextlist)->expr,
			   linitial_node(TargetEntry, path->indexinfo->indextlist)->expr))
		return false;

	orderby = linitial_node(OpExpr, path->indexorderbys);
	if (OidIsValid(candidate->indexcollations[0]) &&
		candidate->indexcollations[0] != orderby->inputcollid)
		return false;

	if (candidate->opfamily[0] != path->indexinfo->opfamily[0] &&
		get_op_opfamily_sortfamily(orderby->opno, candidate->opfamily[0]) !=
				linitial_node(PathKey, path->path.pathkeys)->pk_opfamily)
		return false;

	return true;
}

/*
 * The explicit requirement matches a path on its first key only.  Every
 * later key position the path's clauses or orderings use must index the
 * same thing in the same way in `candidate`, or swapping the index would
 * evaluate those clauses against a different key.
 */
static bool
index_matches_path_later_keys(IndexPath *path, IndexOptInfo *candidate)
{
	IndexOptInfo *index = path->indexinfo;
	Bitmapset	 *cols	= NULL;
	ListCell	 *lc;
	int			  col = 0;

	foreach (lc, path->indexclauses)
		cols = bms_add_member(cols, lfirst_node(IndexClause, lc)->indexcol);
	foreach (lc, path->indexorderbycols)
		cols = bms_add_member(cols, lfirst_int(lc));

	while ((col = bms_next_member(cols, col)) >= 0)
	{
		if (col >= candidate->nkeycolumns ||
			!equal(list_nth_node(TargetEntry, candidate->indextlist, col)
						   ->expr,
				   list_nth_node(TargetEntry, index->indextlist, col)->expr) ||
			candidate->opfamily[col] != index->opfamily[col] ||
			candidate->opcintype[col] != index->opcintype[col] ||
			candidate->indexcollations[col] != index->indexcollations[col])
			return false;
	}
	return true;
}

/*
 * Constrain paths using their folded ordering query.  A BM25 scan cannot
 * order by a later key.  Reject a path on another index only if the index
 * the query names, or implicitly resolved to, can serve the ordering on this
 * relation; otherwise leave the path for the existing explicit-index
 * validation.
 */
bool
tp_indexpath_requires_other_index(IndexPath *path)
{
	BM25OidCache  oids;
	Oid			  required_index;
	IndexOptInfo *candidate;
	ListCell	 *lc;

	foreach (lc, path->indexorderbycols)
	{
		if (lfirst_int(lc) != 0)
			return true;
	}

	if (!get_bm25_oids(&oids))
		return false;

	required_index = InvalidOid;
	foreach (lc, path->indexorderbys)
	{
		/* A scalar SQL function can inline to <@> after we assigned
		 * ranking roles. It still scores its argument, not a row field. */
		OpExpr *op = lfirst_node(OpExpr, lc);

		if (op->location != TP_RANKED_SCORE_LOCATION &&
			op->location != TP_SCALAR_SCORE_LOCATION)
			return true;
		required_index = extract_tpquery_index_oid(lfirst(lc), &oids);
		if (OidIsValid(required_index))
			break;
	}
	if (!OidIsValid(required_index) ||
		required_index == path->indexinfo->indexoid)
		return false;

	/* Regular table inheritance has no corresponding index hierarchy. */
	if (get_rel_relkind(required_index) == RELKIND_INDEX &&
		is_child_partition_index(required_index, path->indexinfo->indexoid))
		return false;

	candidate =
			find_required_index_opt_info(path->indexinfo->rel, required_index);
	if (candidate == NULL || candidate == path->indexinfo ||
		(candidate->indpred != NIL && !candidate->predOK) ||
		!index_matches_path_ordering(path, candidate, oids.bm25_am_oid))
		return false;

	return true;
}

/*
 * Walker context for collecting explicit index requirements from a query.
 */
typedef struct CollectExplicitIndexContext
{
	PlannerInfo	 *root;
	BM25OidCache *oid_cache;
	List		 *requirements; /* List of ExplicitIndexRequirement */
} CollectExplicitIndexContext;

typedef struct ScorePreparation
{
	BM25OidCache *oids;
	PlannerInfo	 *root;
	List		 *functions;
	bool		  found;
} ScorePreparation;

static PlannerInfo *
score_preparation_root(ScorePreparation *prep)
{
	if (!prep->root)
	{
		prep->root		 = makeNode(PlannerInfo);
		prep->root->glob = makeNode(PlannerGlobal);
	}
	return prep->root;
}

/*
 * bm25_field_weight performs the explicit float8 cast inside C. Record
 * the same function dependency as a visible cast before core can fold
 * the whole field to a constant. The float8 input function is built in.
 */
static void
prepare_weight_cast(FuncExpr *field, ScorePreparation *prep)
{
	Node *arg = field_weight_arg(field);
	Oid	  type;
	Oid	  funcid;
	bool  varlena;

	if (!arg)
		return;
	type = getBaseType(exprType(arg));
	if (type == FLOAT8OID)
		return;
	switch (find_coercion_pathway(FLOAT8OID, type, COERCION_EXPLICIT, &funcid))
	{
	case COERCION_PATH_FUNC:
		break;
	case COERCION_PATH_COERCEVIAIO:
		getTypeOutputInfo(type, &funcid, &varlena);
		break;
	default:
		return;
	}
	record_plan_function_dependency(score_preparation_root(prep), funcid);
}

/*
 * Remember only the signature of a potential SQL table function. Even
 * parsing its body here could raise errors in a discarded EXISTS target.
 * Typed placeholders keep caller expressions out of the body probe.
 */
static void
prepare_score_function(RangeTblEntry *rte, ScorePreparation *prep)
{
	RangeTblFunction *rtfunc;
	FuncExpr		 *func;
	HeapTuple		  tuple;
	ListCell		 *lc;

	if (rte->rtekind != RTE_FUNCTION || rte->funcordinality ||
		list_length(rte->functions) != 1)
		return;
	rtfunc = linitial_node(RangeTblFunction, rte->functions);
	if (!IsA(rtfunc->funcexpr, FuncExpr))
		return;
	func = (FuncExpr *)rtfunc->funcexpr;
	if (func->funcid < FirstNormalObjectId || !func->funcretset)
		return;
	tuple = SearchSysCache1(PROCOID, ObjectIdGetDatum(func->funcid));
	if (!HeapTupleIsValid(tuple))
		elog(ERROR, "cache lookup failed for function %u", func->funcid);
	if (((Form_pg_proc)GETSTRUCT(tuple))->prolang != SQLlanguageId)
	{
		ReleaseSysCache(tuple);
		return;
	}
	rtfunc	   = copyObject(rtfunc);
	func	   = castNode(FuncExpr, rtfunc->funcexpr);
	func->args = expand_function_arguments(
			func->args, false, func->funcresulttype, tuple);
	ReleaseSysCache(tuple);
	foreach (lc, func->args)
	{
		Node *arg = lfirst(lc);

		lfirst(lc) = makeNullConst(
				exprType(arg), exprTypmod(arg), exprCollation(arg));
	}
	prep->functions = list_append_unique(prep->functions, rtfunc);
}

/* Find scores and field constructors, including in nested queries. */
static bool
prepare_score_walker(Node *node, void *context)
{
	ScorePreparation *prep = context;
	BM25OidCache	 *oids = prep->oids;

	if (node == NULL)
		return false;

	if (IsA(node, FuncExpr))
	{
		FuncExpr *call = (FuncExpr *)node;

		if (call->funcid == oids->bm25_field_func_oid)
			prepare_weight_cast(call, prep);
		else
			expand_field_defaults(call, oids->bm25_field_func_oid);
	}
	else if (IsA(node, OpExpr))
	{
		OpExpr *opexpr = (OpExpr *)node;

		if (is_bm25_score_opexpr(node, oids) ||
			opexpr->opno == oids->text_text_operator_oid ||
			opexpr->opno == oids->textarray_text_operator_oid)
			prep->found = true;
	}

	if (IsA(node, RangeTblEntry))
	{
		prepare_score_function((RangeTblEntry *)node, prep);
		return false;
	}
	if (IsA(node, CommonTableExpr) &&
		((CommonTableExpr *)node)->cterefcount == 0 &&
		castNode(Query, ((CommonTableExpr *)node)->ctequery)->commandType ==
				CMD_SELECT)
		return false;
	if (IsA(node, Query))
		return query_tree_walker(
				(Query *)node,
				prepare_score_walker,
				prep,
				QTW_EXAMINE_RTES_AFTER);

	return expression_tree_walker(node, prepare_score_walker, prep);
}

/*
 * Constant folding can start an executor inside the planner. Its fmgr
 * lookups initialize calls, not inlining candidates of the outer query.
 */
static void
tp_executor_start(QueryDesc *query, int eflags)
{
	ExecutorStart_hook_type start		= prev_executor_start
												? prev_executor_start
												: standard_ExecutorStart;
	PlanningContext		   *saved		= current_planning_context;
	Oid						saved_field = planning_field_oid;

	if ((!saved || !saved->functions) && !OidIsValid(saved_field))
	{
		start(query, eflags);
		return;
	}
	current_planning_context = NULL;
	planning_field_oid		 = InvalidOid;
	PG_TRY();
	{
		start(query, eflags);
	}
	PG_FINALLY();
	{
		planning_field_oid		 = saved_field;
		current_planning_context = saved;
	}
	PG_END_TRY();
}

/* An earlier schema's identical signature need not accept the same
 * argument names or defaults. Let core match the actual call shape. */
static bool
raw_weight_call(List *name, int nargs, List *argnames, bool expand_variadic)
{
	FuncCandidateList candidate;
#if PG_VERSION_NUM >= 190000
	int flags;

	candidate = FuncnameGetCandidates(
			name, nargs, argnames, expand_variadic, true, false, true, &flags);
#else
	candidate = FuncnameGetCandidates(
			name, nargs, argnames, expand_variadic, true, false, true);
#endif
	for (; candidate; candidate = candidate->next)
	{
		CHECK_FOR_INTERRUPTS();
		if (!is_field_provider(candidate->oid, planning_field_oid))
			continue;
		if (candidate->oid == planning_field_oid ? nargs == 3
												 : candidate->ndargs > 0)
			return true;
	}
	return false;
}

/* Match sql_fn_post_column_ref: function.arg wins over arg.field.
 * Report how many names belong to the parameter, not a projection. */
static Oid
sql_argument_type(Node *node, SQLFunctionParseInfoPtr info, int *consumed)
{
	*consumed = 0;
	if (IsA(node, ParamRef))
	{
		int n = ((ParamRef *)node)->number;

		if (n > 0 && n <= info->nargs)
			return info->argtypes[n - 1];
	}
	else if (IsA(node, ColumnRef) && info->argnames)
	{
		List	   *fields = ((ColumnRef *)node)->fields;
		const char *first;
		const char *qualified = NULL;
		Oid			type	  = InvalidOid;

		if (!IsA(linitial(fields), String))
			return InvalidOid;
		first	  = strVal(linitial(fields));
		*consumed = 1;
		if (list_length(fields) > 1 && IsA(lsecond(fields), String) &&
			strcmp(first, info->fname) == 0)
			qualified = strVal(lsecond(fields));
		for (int i = 0; i < info->nargs; i++)
		{
			const char *name = info->argnames[i];

			if (!name)
				continue;
			if (qualified && strcmp(qualified, name) == 0)
			{
				*consumed = 2;
				return info->argtypes[i];
			}
			if (strcmp(first, name) == 0)
				type = info->argtypes[i];
		}
		return type;
	}
	return InvalidOid;
}

static bool
uses_polymorphic_arg(Node *node, void *context)
{
	int consumed;

	if (!node)
		return false;
	if (IsA(node, ParamRef) || IsA(node, ColumnRef))
	{
		Oid type = sql_argument_type(node, context, &consumed);

		return IsPolymorphicType(type);
	}
	return raw_expression_tree_walker(node, uses_polymorphic_arg, context);
}

static bool
raw_weight_candidate(Node *node, SQLFunctionParseInfoPtr info)
{
	ListCell *lc;
	List	 *fields;
	int		  skip = 0;

	if (IsA(node, FuncCall))
	{
		FuncCall *call	   = (FuncCall *)node;
		List	 *argnames = NIL;

		foreach (lc, call->args)
			if (IsA(lfirst(lc), NamedArgExpr))
				argnames =
						lappend(argnames, lfirst_node(NamedArgExpr, lc)->name);
		return raw_weight_call(
				call->funcname,
				list_length(call->args),
				argnames,
				!call->func_variadic);
	}

	/* Both d.f and ($1).f can call f(d) with omitted defaults. */
	if (IsA(node, ColumnRef))
	{
		fields = ((ColumnRef *)node)->fields;
		sql_argument_type(node, info, &skip);
	}
	else if (IsA(node, A_Indirection))
		fields = ((A_Indirection *)node)->indirection;
	else
		return false;
	for_each_from(lc, fields, skip)
	{
		Node *field = lfirst(lc);

		if (IsA(field, String) &&
			raw_weight_call(list_make1(field), 1, NIL, true))
			return true;
	}
	return false;
}

/*
 * Scalar SQL inlining simplifies the body before our planner can see
 * the weight. Keep weighted constructors in their own plan. Inspect
 * only the target list of a possible inline SELECT, without resolving
 * polymorphic arguments or evaluating caller expressions.
 */
static bool
contains_weight(Node *node, void *raw)
{
	if (!node)
		return false;
	if (raw)
	{
		ParseState			   *pstate = raw;
		SQLFunctionParseInfoPtr info   = pstate->p_ref_hook_state;
		ResTarget			   *target;
		List				   *typed;

		if (IsA(node, SubLink)) /* Not inlineable; different name scope. */
			return false;
		if (!raw_weight_candidate(node, info))
			return raw_expression_tree_walker(node, contains_weight, raw);

		/* Resolve this expression alone. An unrelated polymorphic input
		 * must not turn a real attribute into an inlining veto. */
		if (uses_polymorphic_arg(node, info))
			return true;
		target		= makeNode(ResTarget);
		target->val = node;
		typed		= transformTargetList(
				  pstate, list_make1(target), EXPR_KIND_SELECT_TARGET);
		return contains_weight((Node *)typed, NULL);
	}
	if (IsA(node, FuncExpr))
	{
		FuncExpr *call = (FuncExpr *)node;

		if (call->funcid == planning_field_oid)
		{
			if (list_length(call->args) == 3)
				return true;
		}
		else
			expand_field_defaults(call, planning_field_oid);
	}
	return expression_tree_walker(node, contains_weight, raw);
}

static bool
sql_body_has_weight(HeapTuple tuple)
{
	bool  isnull;
	Datum body =
			SysCacheGetAttr(PROCOID, tuple, Anum_pg_proc_prosqlbody, &isnull);
	Node *stmt;

	if (isnull)
	{
		Form_pg_proc			proc = (Form_pg_proc)GETSTRUCT(tuple);
		SelectStmt			   *query;
		ParseState			   *pstate;
		SQLFunctionParseInfoPtr info;
		FuncExpr				signature = {.xpr.type = T_FuncExpr};
		Datum					src =
				SysCacheGetAttrNotNull(PROCOID, tuple, Anum_pg_proc_prosrc);
		char *sql = TextDatumGetCString(src);
		List *stmts;
		bool  found;

		CHECK_FOR_INTERRUPTS();
		stmts = raw_parser(sql, RAW_PARSE_DEFAULT);
		CHECK_FOR_INTERRUPTS();
		if (list_length(stmts) != 1)
			return false;
		stmt = linitial_node(RawStmt, stmts)->stmt;
		if (!IsA(stmt, SelectStmt))
			return false;
		/* These bodies cannot be inlined. Their names would be out of
		 * scope when resolving a target expression on its own. */
		query = (SelectStmt *)stmt;
		if (query->fromClause || query->withClause || query->windowClause)
			return false;

		/* The hook supplies no call expression. Use declared types. */
		for (int i = 0; i < proc->pronargs; i++)
			signature.args = lappend(
					signature.args,
					makeNullConst(
							proc->proargtypes.values[i], -1, InvalidOid));
		info = prepare_sql_fn_parse_info(
				tuple, (Node *)&signature, InvalidOid);
		pstate				 = make_parsestate(NULL);
		pstate->p_sourcetext = sql;
		sql_fn_parser_setup(pstate, info);
		found = contains_weight((Node *)query->targetList, pstate);
		free_parsestate(pstate);
		return found;
	}
	stmt = stringToNode(TextDatumGetCString(body));

	/* RETURN stores one Query; BEGIN ATOMIC stores a list of statements. */
	if (IsA(stmt, List))
	{
		List *stmts = linitial_node(List, (List *)stmt);

		if (list_length(stmts) != 1)
			return false;
		stmt = linitial(stmts);
	}
	return IsA(stmt, Query) && !((Query *)stmt)->rtable &&
		   contains_weight((Node *)((Query *)stmt)->targetList, NULL);
}

static bool
scalar_weight_wrapper(Oid funcid)
{
	HeapTuple			tuple;
	Form_pg_proc		proc;
	WeightWrapperEntry *entry;
	const char *path = namespace_search_path ? namespace_search_path : "";
	uint64		generation;
	bool		found;
	bool		veto;

	/*
	 * Remember the verdict per function.  The body's names resolve through
	 * the search path, so keep it only for the same path and role.  Any
	 * function change invalidates the OID cache, which drops this one.
	 */
	if (oid_cache_state != CACHE_VALID)
		reset_field_provider_cache();
	else if (weight_wrapper_cache != NULL)
	{
		entry = hash_search(weight_wrapper_cache, &funcid, HASH_FIND, NULL);
		if (entry != NULL && entry->userid == GetUserId() &&
			strcmp(entry->search_path, path) == 0)
			return entry->veto;
	}
	generation = weight_wrapper_generation;

	tuple = SearchSysCache1(PROCOID, ObjectIdGetDatum(funcid));
	if (!HeapTupleIsValid(tuple))
		elog(ERROR, "cache lookup failed for function %u", funcid);
	proc = (Form_pg_proc)GETSTRUCT(tuple);
	veto = proc->prolang == SQLlanguageId && !proc->proretset &&
		   proc->prokind == PROKIND_FUNCTION && !proc->prosecdef &&
		   heap_attisnull(tuple, Anum_pg_proc_proconfig, NULL) &&
		   sql_body_has_weight(tuple);
	ReleaseSysCache(tuple);

	/* Store nothing if the check reset the cache or the OIDs changed. */
	if (oid_cache_state != CACHE_VALID ||
		generation != weight_wrapper_generation)
		return veto;
	if (weight_wrapper_cache == NULL)
	{
		HASHCTL ctl =
				{.keysize	= sizeof(Oid),
				 .entrysize = sizeof(WeightWrapperEntry)};

		weight_wrapper_context = AllocSetContextCreate(
				CacheMemoryContext,
				"BM25 weight wrapper cache",
				ALLOCSET_SMALL_SIZES);
		ctl.hcxt			 = weight_wrapper_context;
		weight_wrapper_cache = hash_create(
				"BM25 weight wrappers",
				32,
				&ctl,
				HASH_ELEM | HASH_BLOBS | HASH_CONTEXT);
	}
	{
		char *copy = MemoryContextStrdup(weight_wrapper_context, path);

		entry = hash_search(weight_wrapper_cache, &funcid, HASH_ENTER, &found);
		if (found)
			pfree(entry->search_path);
		entry->search_path = copy;
		entry->userid	   = GetUserId();
		entry->veto		   = veto;
	}
	return veto;
}

/*
 * Veto inlining for SQL table functions with their own scores.
 * Their normal planner pass sees expanded views and the function's own
 * ORDER BY, without mistaking a caller's argument for a ranked score.
 */
static bool
tp_needs_fmgr_hook(Oid funcid)
{
	PlanningContext	 *context	= current_planning_context;
	RangeTblFunction *candidate = NULL;
	RangeTblEntry	 *rte;
	PlannerInfo		 *root;
	ScorePreparation  body = {0};
	Query			 *query;
	bool			  veto;
	MemoryContext	  old;
	ListCell		 *lc;

	if (prev_needs_fmgr_hook && prev_needs_fmgr_hook(funcid))
		return true;
	if (OidIsValid(planning_field_oid) && funcid >= FirstNormalObjectId &&
		scalar_weight_wrapper(funcid))
		return true;
	if (!context || context->probing || !context->functions)
		return false;
	foreach (lc, context->functions)
	{
		RangeTblFunction *rtfunc = lfirst_node(RangeTblFunction, lc);

		if (castNode(FuncExpr, rtfunc->funcexpr)->funcid != funcid)
			continue;
		/* The hook supplies only an OID. With distinct polymorphic or
		 * record signatures, probing the wrong call could raise errors. */
		if (candidate)
			return true;
		candidate = rtfunc;
	}
	if (!candidate)
		return false;
#if PG_VERSION_NUM >= 190000
	/* A support function may decline inlining and leave core to inline
	 * the SQL body. Don't invoke it with a synthetic PlannerInfo. */
	if (OidIsValid(get_func_support(funcid)))
		return true;
#endif
	old				 = MemoryContextSwitchTo(context->cache_context);
	rte				 = makeNode(RangeTblEntry);
	rte->rtekind	 = RTE_FUNCTION;
	rte->functions	 = list_make1(candidate);
	root			 = makeNode(PlannerInfo);
	root->glob		 = makeNode(PlannerGlobal);
	context->probing = true;
#if PG_VERSION_NUM >= 190000
	query = inline_function_in_from(root, rte);
#else
	query = inline_set_returning_function(root, rte);
#endif
	context->probing = false;
	body.oids		 = context->oid_cache;
	prepare_score_walker((Node *)query, &body);
	/* A hidden weight cast also needs its own plan dependency. */
	veto = body.found || (body.root && body.root->glob->invalItems);
	if (!veto && body.functions)
		context->functions = list_union(context->functions, body.functions);
	MemoryContextSwitchTo(old);
	return veto;
}

/*
 * Walker to find explicit index requirements in query expressions.
 */
static bool
collect_explicit_indexes_walker(Node *node, void *context_arg)
{
	CollectExplicitIndexContext *context = context_arg;

	if (node == NULL)
		return false;

	/* Nested requirements must not constrain another query's index paths. */
	if (IsA(node, Query))
		return false;

	if (IsA(node, OpExpr))
	{
		OpExpr *opexpr = (OpExpr *)node;

		if ((opexpr->opno == context->oid_cache->text_tpquery_operator_oid ||
			 opexpr->opno ==
					 context->oid_cache->textarray_tpquery_operator_oid) &&
			list_length(opexpr->args) == 2)
		{
			Node *left		= linitial(opexpr->args);
			Node *right		= lsecond(opexpr->args);
			Oid	  index_oid = InvalidOid;

			/*
			 * Try to fold FuncExpr (e.g., to_bm25query())
			 * to a Const.
			 */
			if (IsA(right, FuncExpr))
				right = fold_score_expression(right, context->oid_cache);

			if (IsA(right, Const))
			{
				Const *constNode = (Const *)right;

				if (constNode->consttype ==
							context->oid_cache->tpquery_type_oid &&
					!constNode->constisnull)
				{
					TpQuery *tpquery = (TpQuery *)DatumGetPointer(
							constNode->constvalue);

					/*
					 * Only collect explicitly specified indexes
					 * (from to_bm25query with index name).
					 */
					if (tpquery_is_explicit_index(tpquery))
						index_oid = get_tpquery_index_oid(tpquery);
				}
			}
			else
				index_oid = extract_named_index_oid(
						lsecond(opexpr->args), context->oid_cache);

			if (OidIsValid(index_oid))
			{
				Oid table_oid = get_index_table_oid(index_oid);

				if (OidIsValid(table_oid))
				{
					ExplicitIndexRequirement *req;
					Bitmapset				 *relids;
					int						  rti;

					relids = pull_varnos(context->root, left);
					if (!bms_get_singleton_member(relids, &rti))
					{
						bms_free(relids);
						return false;
					}
					bms_free(relids);

					req		   = palloc(sizeof(ExplicitIndexRequirement));
					req->relid = table_oid;
					req->rti   = rti;
					req->required_index_oid = index_oid;

					if (IsA(strip_relabels(left), Var))
					{
						Var *var = (Var *)strip_relabels(left);

						req->attnum = var->varattno;
						req->expr	= NULL;
					}
					else
					{
						req->attnum = 0;
						req->expr	= left;
					}
					context->requirements =
							lappend(context->requirements, req);
				}
			}
		}
	}

	return expression_tree_walker(
			node, collect_explicit_indexes_walker, context);
}

/*
 * Collect all explicit index requirements from a query.
 *
 * Performance note: This walks the query tree, which is O(n) where n is the
 * number of nodes. However, the per-node work is minimal - just a type check
 * and integer comparison for non-BM25 queries. The expensive work (folding
 * FuncExpr, syscache lookups) only happens for actual BM25 operator
 * expressions with explicit index names, which is rare.
 */
static List *
collect_explicit_index_requirements(PlannerInfo *root, BM25OidCache *oid_cache)
{
	CollectExplicitIndexContext context;

	context.root		 = root;
	context.oid_cache	 = oid_cache;
	context.requirements = NIL;

	/* Collect requirements at this query level only. */
	query_tree_walker(
			root->parse, collect_explicit_indexes_walker, &context, 0);

	return context.requirements;
}

/* Pullup and expression preprocessing are complete before base paths are
 * built. Child queries have separate roots, so cache even an empty result
 * once per actual PlannerInfo, rather than walking the query for each alias.
 * The private context belongs to this planner invocation, including errors. */
static List *
get_explicit_index_requirements(PlannerInfo *root, PlanningContext *context)
{
	ExplicitIndexRequirements *entry;
	MemoryContext			   old_context;
	List					  *requirements;

	if (context->first.root == root)
		return context->first.requirements;

	if (context->other_roots != NULL)
	{
		entry = hash_search(context->other_roots, &root, HASH_FIND, NULL);
		if (entry != NULL)
			return entry->requirements;
	}

	old_context = MemoryContextSwitchTo(context->cache_context);
	PG_TRY();
	{
		requirements =
				collect_explicit_index_requirements(root, context->oid_cache);

		/* Collect before publishing: collection can invoke the planner. */
		if (context->first.root == NULL)
		{
			context->first.requirements = requirements;
			context->first.root			= root;
		}
		else
		{
			if (context->other_roots == NULL)
			{
				HASHCTL ctl = {0};

				ctl.keysize			 = sizeof(root);
				ctl.entrysize		 = sizeof(ExplicitIndexRequirements);
				ctl.hcxt			 = context->cache_context;
				context->other_roots = hash_create(
						"BM25 query requirements",
						8,
						&ctl,
						HASH_ELEM | HASH_BLOBS | HASH_CONTEXT);
			}
			entry = hash_search(context->other_roots, &root, HASH_ENTER, NULL);
			entry->requirements = requirements;
		}
	}
	PG_FINALLY();
	{
		MemoryContextSwitchTo(old_context);
	}
	PG_END_TRY();

	return requirements;
}

/*
 * Find an explicit index requirement for a given relation and
 * column or expression.  For plain columns (attnum > 0), matches
 * by range table entry, relid and attnum. For expression indexes (attnum ==
 * 0), matches by relid and expression tree equality. Returns NULL if no
 * explicit requirement exists.
 */
static ExplicitIndexRequirement *
find_explicit_requirement(
		List	  *requirements,
		Index	   rti,
		Oid		   relid,
		AttrNumber attnum,
		Node	  *expr)
{
	ListCell *lc;

	foreach (lc, requirements)
	{
		ExplicitIndexRequirement *req = (ExplicitIndexRequirement *)lfirst(lc);

		if (req->relid != relid || req->rti != rti)
			continue;

		if (attnum != 0 && req->attnum == attnum)
			return req;

		if (attnum == 0 && req->attnum == 0 && expr != NULL &&
			req->expr != NULL && equal(expr, req->expr))
			return req;
	}

	return NULL;
}

/*
 * Check if a path uses a specific BM25 index.
 * Returns the index OID if it's a BM25 IndexPath, InvalidOid otherwise.
 */
static Oid
get_path_bm25_index_oid(Path *path, Oid bm25_am_oid)
{
	if (IsA(path, IndexPath))
	{
		IndexPath *indexpath = (IndexPath *)path;

		if (is_bm25_index(indexpath->indexinfo->indexoid, bm25_am_oid))
			return indexpath->indexinfo->indexoid;
	}
	return InvalidOid;
}

/*
 * Find the IndexOptInfo for a specific index in the relation's indexlist.
 */
static IndexOptInfo *
find_index_opt_info(RelOptInfo *rel, Oid index_oid)
{
	ListCell *lc;

	foreach (lc, rel->indexlist)
	{
		IndexOptInfo *indexinfo = (IndexOptInfo *)lfirst(lc);

		if (indexinfo->indexoid == index_oid)
			return indexinfo;
	}

	return NULL;
}

/*
 * Fix BM25 IndexPaths in a path list to use the explicitly specified index.
 *
 * For each BM25 IndexPath, finds the matching explicit requirement by
 * column and swaps the indexinfo if needed.
 */
static void
fix_bm25_indexpaths(
		List	   *pathlist,
		RelOptInfo *rel,
		Index		rti,
		Oid			relid,
		Oid			bm25_am_oid,
		List	   *requirements)
{
	ListCell *lc;

	foreach (lc, pathlist)
	{
		Path					 *path = (Path *)lfirst(lc);
		IndexPath				 *indexpath;
		Oid						  index_oid;
		AttrNumber				  attnum;
		ExplicitIndexRequirement *req;
		IndexOptInfo			 *correct_indexinfo;

		if (!IsA(path, IndexPath))
			continue;

		index_oid = get_path_bm25_index_oid(path, bm25_am_oid);
		if (!OidIsValid(index_oid))
			continue;

		indexpath = (IndexPath *)path;
		if (indexpath->indexinfo->nkeycolumns < 1)
			continue;
		attnum = indexpath->indexinfo->indexkeys[0];

		{
			Node *idx_expr = NULL;

			if (attnum == 0 && indexpath->indexinfo->indexprs)
				idx_expr = (Node *)linitial(indexpath->indexinfo->indexprs);

			req = find_explicit_requirement(
					requirements, rti, relid, attnum, idx_expr);
		}
		if (req == NULL)
			continue;

		if (index_oid == req->required_index_oid)
			continue;

		if (is_child_partition_index(req->required_index_oid, index_oid))
			continue;

		correct_indexinfo = find_index_opt_info(rel, req->required_index_oid);
		if (correct_indexinfo == NULL ||
			(correct_indexinfo->indpred != NIL && !correct_indexinfo->predOK))
			continue;

		if (indexpath->indexorderbys != NIL &&
			!index_matches_path_ordering(
					indexpath, correct_indexinfo, bm25_am_oid))
			continue;

		if (!index_matches_path_later_keys(indexpath, correct_indexinfo))
			continue;

		if (indexpath->indexclauses != NIL &&
			!tp_boolean_index_config_matches(
					indexpath, correct_indexinfo->indexoid))
			continue;

		indexpath->indexinfo = correct_indexinfo;
		/* ORDER BY still ranks by the original index. */
		if (tp_indexpath_requires_other_index(indexpath))
			indexpath->indexinfo = find_index_opt_info(rel, index_oid);
	}
}

/*
 * Index ordering reads postings without evaluating the indexed expressions.
 * Register their column dependencies on core's permission record, retaining
 * its checkAsUser (in particular, a view owner's identity). A query value
 * unknown at plan time is checked when the scan receives it.  Only the named
 * index, or its partition or inheritance stand-in, runs a typed query: costing
 * disables or validation rejects a path on another index, so such a path
 * neither raises an error nor requires its columns.
 */
static void
authorize_bm25_ranked_fields(
		PlannerInfo *root, IndexPath *path, BM25OidCache *oids)
{
	IndexOptInfo  *index  = path->indexinfo;
	Bitmapset	  *fields = NULL;
	Bitmapset	  *attrs  = NULL;
	Index		   rti	  = index->rel->relid;
	RangeTblEntry *rte;
	ListCell	  *lc;
	int			   att;

	if (index->relam != oids->bm25_am_oid || path->indexorderbys == NIL)
		return;
	foreach (lc, path->indexorderbys)
	{
		OpExpr	*op = lfirst_node(OpExpr, lc);
		TpQuery *query;

		query = scan_query_value((Node *)op, oids);
		if (query != NULL && tpquery_is_multifield(query) &&
			(get_tpquery_index_oid(query) == index->indexoid ||
			 is_child_partition_index(
					 get_tpquery_index_oid(query), index->indexoid)))
		{
			uint16 count = tpquery_clause_count(query);

			for (uint16 i = 0; i < count; i++)
			{
				TpFieldId field =
						tpquery_get_validated_clause(query, i).field_id;

				if (field >= index->nkeycolumns)
					ereport(ERROR,
							(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
							 errmsg("bm25query field position out of range "
									"for index")));
				fields = bms_add_member(fields, field);
			}
		}
	}
	att = -1;
	while ((att = bms_next_member(fields, att)) >= 0)
		pull_varattnos(
				(Node *)list_nth_node(TargetEntry, index->indextlist, att)
						->expr,
				rti,
				&attrs);
	bms_free(fields);
	rte = planner_rt_fetch(rti, root);
	while (attrs != NULL && rte->perminfoindex == 0)
	{
		AppendRelInfo *app			= root->append_rel_array[rti];
		Bitmapset	  *parent_attrs = NULL;

		if (app == NULL || !OidIsValid(app->parent_reloid))
			ereport(ERROR,
					(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
					 errmsg("cannot bind BM25 ranked field permissions")));
		att = -1;
		while ((att = bms_next_member(attrs, att)) >= 0)
		{
			AttrNumber col = att + FirstLowInvalidHeapAttributeNumber;

			if (col > 0)
			{
				if (col > app->num_child_cols ||
					app->parent_colnos[col - 1] == 0)
					ereport(ERROR,
							(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
							 errmsg("cannot bind inherited BM25 ranked field "
									"permissions")));
				col = app->parent_colnos[col - 1];
			}
			parent_attrs = bms_add_member(
					parent_attrs, col - FirstLowInvalidHeapAttributeNumber);
		}
		bms_free(attrs);
		attrs = parent_attrs;
		rti	  = app->parent_relid;
		rte	  = planner_rt_fetch(rti, root);
	}
	if (attrs != NULL)
	{
		RTEPermissionInfo *perms =
				getRTEPermissionInfo(root->parse->rteperminfos, rte);

		perms->requiredPerms |= ACL_SELECT;
		perms->selectedCols = bms_add_members(perms->selectedCols, attrs);
		bms_free(attrs);
	}
}

/* Whether two BM25 indexes index the same key columns, in order. */
static bool
tp_index_keys_match(const IndexOptInfo *a, const IndexOptInfo *b)
{
	if (a->nkeycolumns != b->nkeycolumns || !equal(a->indexprs, b->indexprs))
		return false;
	for (int i = 0; i < a->nkeycolumns; i++)
		if (a->indexkeys[i] != b->indexkeys[i])
			return false;
	return true;
}

/*
 * With pg_textsearch.enable_boolean_pushdown off, costing disables every
 * BM25 path that holds a @@ index clause.  Core builds one path per index
 * from all matching clauses, so a ranked query would lose its ordered scan.
 * Add the pre-pushdown path instead: the same ordering with no index
 * clauses, leaving @@ to the heap filter.  That scan yields only rows
 * holding a ranking term, so it is complete only when the filter implies
 * one; otherwise the query keeps a non-BM25 plan that scores every match.
 *
 * Disabled paths on indexes with the same keys tie, so add_path() keeps
 * only one of them.  Use it as a template for every such BM25 index, so a
 * query naming another one still gets its scan.
 */
static void
add_ranked_paths_without_boolean(
		PlannerInfo *root, RelOptInfo *rel, BM25OidCache *oids)
{
	ListCell *lc;

	if (tp_enable_boolean_pushdown)
		return;
	foreach (lc, list_copy(rel->pathlist))
	{
		IndexPath *path = (IndexPath *)lfirst(lc);
		ListCell  *ilc;

		if (!IsA(path, IndexPath) ||
			path->indexinfo->relam != oids->bm25_am_oid ||
			path->indexclauses == NIL ||
			list_length(path->indexorderbys) != 1 ||
			path->path.param_info != NULL ||
			!IsA(linitial(path->indexorderbys), OpExpr) ||
			linitial_node(OpExpr, path->indexorderbys)->opno !=
					oids->text_tpquery_operator_oid)
			continue;
		foreach (ilc, rel->indexlist)
		{
			IndexOptInfo *index = lfirst_node(IndexOptInfo, ilc);
			IndexPath	  candidate;

			if (index->relam != oids->bm25_am_oid ||
				(index->indpred != NIL && !index->predOK) ||
				!tp_index_keys_match(index, path->indexinfo))
				continue;
			candidate			= *path;
			candidate.indexinfo = index;
			if (!tp_boolean_filter_implies_ranking_term(&candidate))
				continue;
			add_path(
					rel,
					(Path *)create_index_path(
							root,
							index,
							NIL,
							path->indexorderbys,
							path->indexorderbycols,
							path->path.pathkeys,
							ForwardScanDirection,
							false,
							NULL,
							1.0,
							false));
		}
	}
}

#if PG_VERSION_NUM < 180000
/*
 * PG17 has no disabled_nodes path metric.  Infinite costs alone are not a
 * reliable rejection because user-set cost GUCs can make every alternative
 * infinite.  Costing marks unsupported BM25 paths with infinite AM total
 * cost; discard them before core chooses a cheapest path.  add_path() may
 * already have pruned the sequential scan in their favor, so the caller
 * re-adds one.
 */
static bool
remove_disabled_bm25_paths(List **paths, Oid bm25_am_oid)
{
	List	 *kept = NIL;
	ListCell *lc;
	bool	  removed = false;

	foreach (lc, *paths)
	{
		Path *path = lfirst(lc);

		if (IsA(path, IndexPath) &&
			((IndexPath *)path)->indexinfo->relam == bm25_am_oid &&
			isinf(((IndexPath *)path)->indextotalcost))
		{
			removed = true;
			continue;
		}
		kept = lappend(kept, path);
	}
	list_free(*paths);
	*paths = kept;
	return removed;
}
#endif

/*
 * set_rel_pathlist_hook: Replace BM25 IndexPaths that use the wrong index.
 *
 * When a query specifies an explicit BM25 index via to_bm25query(), we need
 * to ensure the planner uses that index. This hook finds BM25 IndexPaths
 * using the wrong index and updates them to use the correct one.
 *
 * For partitioned tables, we allow child partition indexes of the specified
 * parent index.
 *
 * Performance note: This hook returns immediately for non-BM25 queries since
 * current_planning_context will be NULL when the query has no BM25 operators.
 * The overhead for non-BM25 queries is just a single pointer comparison.
 */
static void
tp_set_rel_pathlist_hook(
		PlannerInfo *root, RelOptInfo *rel, Index rti, RangeTblEntry *rte)
{
	List		 *requirements;
	BM25OidCache *oids;
	ListCell	 *cell;
	bool		  has_bm25_index = false;

	if (prev_set_rel_pathlist_hook)
		prev_set_rel_pathlist_hook(root, rel, rti, rte);

	/* Only process base relations */
	if (rel->reloptkind != RELOPT_BASEREL &&
		rel->reloptkind != RELOPT_OTHER_MEMBER_REL)
		return;

	/* Check if we have planning context */
	if (current_planning_context == NULL)
		return;

	/* Subqueries are planned by subquery_planner, without re-entering our
	 * planner hook. Collect from the actual root after pullup has adjusted
	 * Vars, and keep aliases distinct by their range table entry. */
	oids = current_planning_context->oid_cache;
	foreach (cell, rel->indexlist)
	{
		if (lfirst_node(IndexOptInfo, cell)->relam == oids->bm25_am_oid)
		{
			has_bm25_index = true;
			break;
		}
	}
	if (!has_bm25_index)
		return;
	add_ranked_paths_without_boolean(root, rel, oids);
#if PG_VERSION_NUM < 180000
	if (remove_disabled_bm25_paths(&rel->pathlist, oids->bm25_am_oid) &&
		rel->rtekind == RTE_RELATION)
		add_path(rel, create_seqscan_path(root, rel, rel->lateral_relids, 0));
	remove_disabled_bm25_paths(&rel->partial_pathlist, oids->bm25_am_oid);
#endif
	requirements =
			get_explicit_index_requirements(root, current_planning_context);
	if (rel->reloptkind == RELOPT_BASEREL && requirements != NIL)
	{
		fix_bm25_indexpaths(
				rel->pathlist,
				rel,
				rti,
				rte->relid,
				oids->bm25_am_oid,
				requirements);
		fix_bm25_indexpaths(
				rel->partial_pathlist,
				rel,
				rti,
				rte->relid,
				oids->bm25_am_oid,
				requirements);
	}
	foreach (cell, list_concat_copy(rel->pathlist, rel->partial_pathlist))
	{
		if (IsA(lfirst(cell), IndexPath))
			authorize_bm25_ranked_fields(root, lfirst(cell), oids);
	}
}

/*
 * Check an IndexScan node for explicit index mismatch.
 * If the IndexScan uses a different index than what's specified in the
 * bm25query, raise an error (if explicit) or warning (if implicit).
 *
 * Exception: partitioned indexes - if the specified index is a partitioned
 * index and the scan uses a child partition index, that's allowed.
 */
static void
validate_indexscan_explicit_index(IndexScan *indexscan, BM25OidCache *oids)
{
	TpQuery	 *tpquery;
	Oid		  specified_index_oid;
	HeapTuple classTuple;
	Oid		  indexamid;
	ListCell *lc;

	/* First check this is a BM25 index scan */
	classTuple = SearchSysCache1(RELOID, ObjectIdGetDatum(indexscan->indexid));
	if (!HeapTupleIsValid(classTuple))
		return;

	indexamid = ((Form_pg_class)GETSTRUCT(classTuple))->relam;
	ReleaseSysCache(classTuple);

	if (indexamid != oids->bm25_am_oid)
		return; /* Not a BM25 index scan */

	/* Look for bm25query in the indexorderby expressions */
	tpquery = find_tpquery_in_list(indexscan->indexorderby, oids);
	if (tpquery == NULL)
	{
		/* Also check the indexqual */
		tpquery = find_tpquery_in_list(indexscan->indexqual, oids);
	}

	if (tpquery == NULL)
		return; /* No bm25query found */

	specified_index_oid = get_tpquery_index_oid(tpquery);
	if (!OidIsValid(specified_index_oid))
		return; /* No index specified in query */

	/*
	 * A bm25query ranks relative to its index's first key: typed field
	 * positions are defined from it and a legacy query always scores it.  In
	 * indexorderby the column operand references the index (varno ==
	 * INDEX_VAR) with varattno set to its 1-based key position, so reject the
	 * first plain-column BM25 ordering whose varattno is not 1.
	 */
	foreach (lc, indexscan->indexorderby)
	{
		OpExpr *op = (OpExpr *)lfirst(lc);
		Var	   *left;

		if (!is_bm25_score_opexpr((Node *)op, oids) ||
			list_length(op->args) != 2)
			continue;
		left = (Var *)strip_relabels(linitial(op->args));
		if (!IsA(left, Var))
			continue;
		if (left->varattno != 1)
			tp_report_first_key_error(
					indexscan->indexid,
					tp_index_key_attno(
							indexscan->indexid, left->varattno, NULL),
					tpquery_is_multifield(tpquery));
		break;
	}

	/* Validate they match */
	if (specified_index_oid != indexscan->indexid)
	{
		/*
		 * Allow partitioned indexes: if specified is parent and scan is child
		 */
		if (is_child_partition_index(specified_index_oid, indexscan->indexid))
			return; /* Child partition index - allowed */

		/*
		 * When the user names an index explicitly via
		 * to_bm25query(text, index_name), that index must be used for the
		 * scan to ensure consistent tokenization; error if the planner chose
		 * a different one. Implicitly resolved indexes (e.g. text <@> text)
		 * impose no such constraint, so no diagnostic is emitted.
		 */
		if (tpquery_is_explicit_index(tpquery))
		{
			char *specified_name = get_rel_name(specified_index_oid);
			char *scan_name		 = get_rel_name(indexscan->indexid);

			tp_report_incomplete_index_error(
					specified_index_oid,
					get_index_table_oid(indexscan->indexid));
			ereport(ERROR,
					(errcode(ERRCODE_WRONG_OBJECT_TYPE),
					 errmsg("query specifies index \"%s\" but planner chose "
							"index \"%s\"",
							specified_name ? specified_name : "(unknown)",
							scan_name ? scan_name : "(unknown)"),
					 errdetail(
							 "When an explicit index is specified in "
							 "to_bm25query(), that index must be used for "
							 "the scan to ensure consistent tokenization."),
					 errhint("Use a planner hint to force the specified "
							 "index, or remove the explicit index name to let "
							 "the planner choose automatically.")));
		}
	}
}

/*
 * Validate that when an explicit index is specified in bm25query, the planner
 * uses that same index for the scan.
 *
 * Walks the plan tree looking for BM25 IndexScan nodes and validates their
 * ORDER BY expressions.
 */
static void
validate_explicit_index_usage(Plan *plan, BM25OidCache *oids)
{
	ListCell *lc;

	if (plan == NULL)
		return;

	/* Check this node if it's an IndexScan */
	if (IsA(plan, IndexScan))
	{
		validate_indexscan_explicit_index((IndexScan *)plan, oids);
	}

	/* Recurse into child plans */
	validate_explicit_index_usage(plan->lefttree, oids);
	validate_explicit_index_usage(plan->righttree, oids);

	/* Handle plan-specific children */
	switch (nodeTag(plan))
	{
	case T_Append:
	{
		Append *append = (Append *)plan;

		foreach (lc, append->appendplans)
			validate_explicit_index_usage((Plan *)lfirst(lc), oids);
	}
	break;

	case T_MergeAppend:
	{
		MergeAppend *merge = (MergeAppend *)plan;

		foreach (lc, merge->mergeplans)
			validate_explicit_index_usage((Plan *)lfirst(lc), oids);
	}
	break;

	case T_SubqueryScan:
	{
		SubqueryScan *subquery = (SubqueryScan *)plan;

		validate_explicit_index_usage(subquery->subplan, oids);
	}
	break;

	case T_CustomScan:
	{
		CustomScan *cscan = (CustomScan *)plan;

		foreach (lc, cscan->custom_plans)
			validate_explicit_index_usage((Plan *)lfirst(lc), oids);
	}
	break;

	default:
		break;
	}
}

/*
 * Planner hook: sets up planning context and post-processes the plan.
 *
 * We set up the planning context BEFORE calling standard_planner so that
 * set_rel_pathlist_hook can filter out unwanted BM25 index paths.
 *
 * PG19 added a trailing ExplainState *es parameter to planner_hook,
 * standard_planner() and prev planner hooks.  These macros splice that
 * parameter into the signature and the pass-through calls only when
 * building against PG19+.
 */
#if PG_VERSION_NUM >= 190000
#define TP_PLANNER_HOOK_DECL_EXTRA , ExplainState *es
#define TP_PLANNER_HOOK_PASS_EXTRA , es
#else
#define TP_PLANNER_HOOK_DECL_EXTRA
#define TP_PLANNER_HOOK_PASS_EXTRA
#endif

static bool
tp_limit_const_value(Node *node, int64 *value)
{
	Const *c;

	if (node == NULL || !IsA(node, Const))
		return false;
	c = (Const *)node;
	if (c->constisnull || c->consttype != INT8OID)
		return false;
	*value = DatumGetInt64(c->constvalue);
	return true;
}

static bool
tp_limit_k(Limit *limit, int64 *k)
{
	int64 count;
	int64 offset = 0;

	if (!tp_limit_const_value(limit->limitCount, &count) || count <= 0)
		return false;
	if (limit->limitOffset != NULL &&
		!tp_limit_const_value(limit->limitOffset, &offset))
		return false;
	if (offset < 0)
		return false;
	if (count >= INT_MAX - offset)
		return false;
	*k = count + offset;
	return true;
}

static bool
tp_ranked_indexquals_are_exact(IndexScan *scan)
{
	OpExpr	  *clause;
	Node	  *argument;
	Const	  *constant;
	TSQuery	   query;
	QueryItem *items;

	if (scan->indexqual == NIL)
		return true;
	/* Residual quals need their own selectivity, not the combined estimate. */
	if (scan->scan.plan.qual != NIL || list_length(scan->indexqual) != 1 ||
		!IsA(linitial(scan->indexqual), OpExpr))
		return false;
	clause = linitial_node(OpExpr, scan->indexqual);
	if (list_length(clause->args) != 2)
		return false;
	argument = lsecond(clause->args);
	if (!IsA(argument, Const))
		return false;
	constant = (Const *)argument;
	if (constant->constisnull || constant->consttype != TSQUERYOID)
		return false;
	query = DatumGetTSQuery(constant->constvalue);
	if (tp_boolean_query_exact_operand_count(query) >
		TP_BOOLEAN_MAX_EXACT_OPERANDS)
		return false;
	items = GETQUERY(query);
	for (int i = 0; i < query->size; i++)
	{
		if ((items[i].type == QI_OPR &&
			 items[i].qoperator.oper == OP_PHRASE) ||
			(items[i].type == QI_VAL &&
			 (items[i].qoperand.prefix || items[i].qoperand.weight != 0)))
			return false;
	}
	return true;
}

static void
tp_attach_seed_hint(
		IndexScan	 *scan,
		Limit		 *limit,
		bool		  tie_margin,
		List		 *rtable,
		BM25OidCache *oids)
{
	ListCell	  *lc;
	int64		   k;
	RangeTblEntry *rte;
	Relation	   heap;
	double		   selectivity = 0.0;

	if (list_length(scan->indexorderby) != 1 || !tp_limit_k(limit, &k) ||
		scan->scan.scanrelid <= 0)
		return;
	/*
	 * A tiebreak sort reads past the limit to the end of the last score
	 * group.  Equal BM25 scores are common, so leave room for a tie group
	 * rather than pay for a second scoring pass.
	 */
	if (tie_margin)
		k = Min(k + k / 2 + 1, (int64)PG_INT32_MAX);
	if (get_rel_relam(scan->indexid) != oids->bm25_am_oid)
		return;
	if (!tp_ranked_indexquals_are_exact(scan))
		return;
	/*
	 * Cap the first batch; a larger LIMIT grows through the usual executor
	 * backoff instead of allocating its whole batch up front.
	 */
	k	= Min(k, TP_MAX_INITIAL_QUERY_LIMIT);
	rte = rt_fetch(scan->scan.scanrelid, rtable);
	if (rte == NULL || !OidIsValid(rte->relid))
		return;
	heap = table_open(rte->relid, AccessShareLock);
	if (scan->scan.plan.qual != NIL && heap->rd_rel->reltuples > 0)
		selectivity = scan->scan.plan.plan_rows / heap->rd_rel->reltuples;
	table_close(heap, AccessShareLock);

	foreach (lc, scan->indexorderby)
	{
		Node *expr = (Node *)lfirst(lc);
		if (IsA(expr, OpExpr) && list_length(((OpExpr *)expr)->args) == 2)
		{
			Node *right = lsecond(((OpExpr *)expr)->args);
			if (IsA(right, Const) &&
				((Const *)right)->consttype == oids->tpquery_type_oid &&
				!((Const *)right)->constisnull)
			{
				Const	*original = (Const *)right;
				TpQuery *query	  = (TpQuery *)DatumGetPointer(
						   original->constvalue);
				TpQuery *hinted =
						tpquery_copy_with_seed_hint(query, k, selectivity);

				Const *replacement = makeConst(
						original->consttype,
						original->consttypmod,
						original->constcollid,
						-1,
						PointerGetDatum(hinted),
						false,
						false);

				replacement->location = original->location;
				/* Original nodes may be shared; their context owns them. */
				lsecond(((OpExpr *)expr)->args) = replacement;
			}
		}
	}
}

static void
tp_attach_seed_hints(Plan *plan, List *rtable, BM25OidCache *oids)
{
	ListCell *lc;
	if (plan == NULL)
		return;
	if (IsA(plan, Limit) && plan->lefttree != NULL &&
		IsA(plan->lefttree, IndexScan))
		tp_attach_seed_hint(
				(IndexScan *)plan->lefttree,
				(Limit *)plan,
				false,
				rtable,
				oids);

	/* ORDER BY score, tiebreak: the scan's order is the presorted prefix. */
	if (IsA(plan, Limit) && plan->lefttree != NULL &&
		IsA(plan->lefttree, IncrementalSort) &&
		((IncrementalSort *)plan->lefttree)->nPresortedCols >= 1 &&
		plan->lefttree->lefttree != NULL &&
		IsA(plan->lefttree->lefttree, IndexScan))
		tp_attach_seed_hint(
				(IndexScan *)plan->lefttree->lefttree,
				(Limit *)plan,
				true,
				rtable,
				oids);
	tp_attach_seed_hints(plan->lefttree, rtable, oids);
	tp_attach_seed_hints(plan->righttree, rtable, oids);
	switch (nodeTag(plan))
	{
	case T_Append:
		foreach (lc, ((Append *)plan)->appendplans)
			tp_attach_seed_hints(lfirst(lc), rtable, oids);
		break;
	case T_MergeAppend:
		foreach (lc, ((MergeAppend *)plan)->mergeplans)
			tp_attach_seed_hints(lfirst(lc), rtable, oids);
		break;
	case T_SubqueryScan:
		tp_attach_seed_hints(((SubqueryScan *)plan)->subplan, rtable, oids);
		break;
	case T_CustomScan:
		foreach (lc, ((CustomScan *)plan)->custom_plans)
			tp_attach_seed_hints(lfirst(lc), rtable, oids);
		break;
	default:
		break;
	}
}

static PlannedStmt *
tp_planner_hook(
		Query					 *parse,
		const char				 *query_string,
		int						  cursorOptions,
		ParamListInfo boundParams TP_PLANNER_HOOK_DECL_EXTRA)
{
	PlannedStmt		*result;
	BM25OidCache	 oid_cache;
	PlanningContext *planning_context = NULL;
	MemoryContext	 planning_cache	  = NULL;
	MemoryContext	 caller_context	  = CurrentMemoryContext;
	PlanningContext *saved_context;
	BM25OidCache	*saved_carry_oids;
	Oid				 saved_field_oid   = planning_field_oid;
	ScorePreparation prep			   = {.oids = &oid_cache};
	ScoreWalkBudget	 score_walk_budget = {0};
	List			*row_dependencies  = NIL;

	/* Get BM25 OIDs - if extension not installed, just pass through */
	if (!get_bm25_oids(&oid_cache))
	{
		if (prev_planner_hook)
			return prev_planner_hook(
					parse,
					query_string,
					cursorOptions,
					boundParams TP_PLANNER_HOOK_PASS_EXTRA);
		else
			return standard_planner(
					parse,
					query_string,
					cursorOptions,
					boundParams TP_PLANNER_HOOK_PASS_EXTRA);
	}

	resolve_indexes_in_query(parse, true);

	/* Each recursive planner call owns its context, including calls that
	 * contain no BM25 operators. Query-level requirements are collected in
	 * the path hook from the PlannerInfo being processed. */
	{
		TpRowScoreOids row_oids = {
				.row_operator		= oid_cache.record_tpquery_operator_oid,
				.text_operator		= oid_cache.text_tpquery_operator_oid,
				.textarray_operator = oid_cache.textarray_tpquery_operator_oid,
				.query_type			= oid_cache.rowquery_type_oid,
				.scalar_query_type	= oid_cache.tpquery_type_oid,
				.bm25_query_func	= oid_cache.bm25_query_func_oid,
				.check_index_func	= oid_cache.check_row_index_func_oid,
				.bm25_field_func	= oid_cache.bm25_field_func_oid,
				.to_bm25query_func	= oid_cache.to_bm25query_func_oid,
				.bm25_am			= oid_cache.bm25_am_oid,
		};

		/* Before anything inspects scores: they become key scores. */
		row_dependencies = tp_lower_row_scores(parse, &row_oids);
	}
	prepare_score_walker((Node *)parse, &prep);
	if (prep.found)
	{
		PartitionScoreContext context =
				{.oids = &oid_cache, .budget = &score_walk_budget};

		collect_ordering_scores_walker((Node *)parse, &context);
		if (context.score_outputs)
		{
			ExpandScoreContext expand =
					{.outputs = context.score_outputs,
					 .budget  = &score_walk_budget};

			expand_score_ctes((Node *)parse, &expand);
			context = (PartitionScoreContext){.oids	  = &oid_cache,
											  .budget = &score_walk_budget};
			collect_ordering_scores_walker((Node *)parse, &context);
		}
		parse = (Query *)bind_partition_score_mutator((Node *)parse, &context);
	}
	if (prep.found || prep.functions)
	{
		planning_cache = AllocSetContextCreate(
				CurrentMemoryContext,
				"BM25 planner requirements",
				ALLOCSET_SMALL_SIZES);
		planning_context = MemoryContextAllocZero(
				planning_cache, sizeof(*planning_context));
		planning_context->oid_cache		= &oid_cache;
		planning_context->cache_context = planning_cache;
		planning_context->functions		= prep.functions;
	}
	saved_context			 = current_planning_context;
	current_planning_context = planning_context;

	/* A nested planner call restores its caller's carry state. */
	saved_carry_oids	 = partition_carry_oids;
	partition_carry_oids = prep.found ? &oid_cache : NULL;
	planning_field_oid	 = oid_cache.bm25_field_func_oid;

	/* Call previous hook or standard planner */
	PG_TRY();
	{
		if (prev_planner_hook)
			result = prev_planner_hook(
					parse,
					query_string,
					cursorOptions,
					boundParams TP_PLANNER_HOOK_PASS_EXTRA);
		else
			result = standard_planner(
					parse,
					query_string,
					cursorOptions,
					boundParams TP_PLANNER_HOOK_PASS_EXTRA);
	}
	PG_FINALLY();
	{
		planning_field_oid		 = saved_field_oid;
		partition_carry_oids	 = saved_carry_oids;
		current_planning_context = saved_context;
		if (planning_cache != NULL)
		{
			MemoryContextSwitchTo(caller_context);
			MemoryContextDelete(planning_cache);
		}
	}
	PG_END_TRY();

	foreach_oid(relid, row_dependencies) result->relationOids =
			list_append_unique_oid(result->relationOids, relid);

	if (prep.root)
		result->invalItems =
				list_concat(result->invalItems, prep.root->glob->invalItems);

	/*
	 * Post-process the plan if it may have BM25 index scans.
	 *
	 * Performance optimization: Only check for BM25 IndexScans if the
	 * current query contains BM25 operators. This avoids expensive
	 * syscache lookups in plan_has_bm25_indexscan() for non-BM25 queries.
	 */
	if (prep.found && result->planTree != NULL &&
		plannedstmt_has_bm25_indexscan(result, &oid_cache))
	{
		ListCell *lc;

		/*
		 * Validate implicit index resolution - for explicit indexes, the
		 * set_rel_pathlist_hook should have already forced the correct index.
		 * This validation errors when an explicitly named index differs from
		 * the one the planner scanned; implicit resolution mismatches are
		 * allowed and emit no diagnostic.
		 *
		 * Each InitPlan/SubPlan/CTE subplan tree is stored once in
		 * PlannedStmt->subplans and referenced by plan_id, so iterating that
		 * list visits each subplan exactly once, as set_plan_refs() does.
		 * Subplans hold their own ordered BM25 scans, so these checks and the
		 * score replacement below must reach them too; otherwise one keeps
		 * its raw "col <@> bm25query" ORDER BY, which the executor would
		 * score standalone instead of reading the scan's cached score.
		 */
		validate_explicit_index_usage(result->planTree, &oid_cache);
		foreach (lc, result->subplans)
			validate_explicit_index_usage((Plan *)lfirst(lc), &oid_cache);

		/*
		 * EPQ rechecks use a separate executor tree and may project an
		 * updated tuple whose score differs from the original index tuple.
		 * INSERT never rechecks its source rows (ON CONFLICT locks only the
		 * conflicting target row), so row marks alone signal EPQ there.
		 */
		if ((result->commandType == CMD_SELECT ||
			 result->commandType == CMD_INSERT) &&
			result->rowMarks == NIL)
		{
			replace_scores_in_plan(result->planTree, &oid_cache);
			foreach (lc, result->subplans)
				replace_scores_in_plan((Plan *)lfirst(lc), &oid_cache);
		}
	}

	if (prep.found)
	{
		ListCell *lc;

		bind_partition_scores_in_plan(
				result->planTree, result->rtable, &oid_cache);
		foreach (lc, result->subplans)
			bind_partition_scores_in_plan(
					lfirst(lc), result->rtable, &oid_cache);
	}

	/*
	 * Inspect the actual plan, including separately stored SubPlans.
	 * A saved query can be planned after another statement has reset the
	 * post-parse flag, so that flag cannot gate hint attachment.
	 */
	if (result->planTree != NULL)
	{
		ListCell *lc;

		tp_attach_seed_hints(result->planTree, result->rtable, &oid_cache);
		foreach (lc, result->subplans)
			tp_attach_seed_hints(
					(Plan *)lfirst(lc), result->rtable, &oid_cache);
	}

	return result;
}

/*
 * Initialize planner hooks (called from _PG_init).
 */
void
tp_planner_hook_init(void)
{
	prev_needs_fmgr_hook = needs_fmgr_hook;
	needs_fmgr_hook		 = tp_needs_fmgr_hook;
	prev_executor_start	 = ExecutorStart_hook;
	ExecutorStart_hook	 = tp_executor_start;

	prev_post_parse_analyze_hook = post_parse_analyze_hook;
	post_parse_analyze_hook		 = tp_post_parse_analyze_hook;

	prev_set_rel_pathlist_hook = set_rel_pathlist_hook;
	set_rel_pathlist_hook	   = tp_set_rel_pathlist_hook;

	prev_planner_hook = planner_hook;
	planner_hook	  = tp_planner_hook;

#if PG_VERSION_NUM >= 190000
	prev_build_simple_rel_hook = build_simple_rel_hook;
	build_simple_rel_hook	   = tp_build_simple_rel_hook;
#else
	prev_get_relation_info_hook = get_relation_info_hook;
	get_relation_info_hook		= tp_get_relation_info_hook;
#endif
}
