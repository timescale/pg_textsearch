/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * scan.c - BM25 index scan operations
 */
#include <postgres.h>

#include <access/genam.h>
#include <access/relscan.h>
#include <access/sdir.h>
#include <access/sysattr.h>
#include <access/table.h>
#include <catalog/namespace.h>
#include <executor/executor.h>
#include <fmgr.h>
#include <math.h>
#include <miscadmin.h>
#include <nodes/execnodes.h>
#include <nodes/nodeFuncs.h>
#include <nodes/pathnodes.h>
#include <optimizer/optimizer.h>
#include <parser/parse_relation.h>
#include <pgstat.h>
#include <storage/bufmgr.h>
#include <utils/acl.h>
#include <utils/builtins.h>
#include <utils/hsearch.h>
#include <utils/lsyscache.h>
#include <utils/memutils.h>
#include <utils/regproc.h>
#include <utils/rel.h>

#include "access/am.h"
#include "access/boolean.h"
#include "constants.h"
#include "index/limit.h"
#include "index/metapage.h"
#include "index/resolve.h"
#include "index/state.h"
#include "memtable/scan.h"
#include "scoring/bmw.h"
#include "scoring/snapshot.h"
#include "types/query.h"
#include "types/vector.h"

/* Find the index scan by its scan descriptor if `desc` is set, else by id. */
typedef struct TpScoreScanLookup
{
	int				plan_node_id;
	IndexScanDesc	desc;
	IndexScanState *scan;
} TpScoreScanLookup;

static bool
tp_find_score_scan(PlanState *state, void *arg)
{
	TpScoreScanLookup *lookup = arg;

	if (state == NULL)
		return false;
	if (lookup->desc != NULL)
	{
		if (IsA(state, IndexScanState) &&
			((IndexScanState *)state)->iss_ScanDesc == lookup->desc)
		{
			lookup->scan = (IndexScanState *)state;
			return true;
		}
	}
	else if (state->plan->plan_node_id == lookup->plan_node_id)
	{
		if (!IsA(state, IndexScanState))
			elog(ERROR, "BM25 score source is not an index scan");
		lookup->scan = (IndexScanState *)state;
		return true;
	}
	return planstate_tree_walker(state, tp_find_score_scan, lookup);
}

bool
tp_get_scan_score(FunctionCallInfo fcinfo, float8 *score)
{
	IndexScanState *state = fcinfo->flinfo->fn_extra;
	IndexScanDesc	scan;

	if (state == NULL)
	{
		TpScoreScanLookup lookup = {.plan_node_id = PG_GETARG_INT32(0)};

		if (!tp_find_score_scan(tp_scoring_planstate(), &lookup))
			elog(ERROR, "could not find BM25 score source");
		state					 = lookup.scan;
		fcinfo->flinfo->fn_extra = state;
	}

	scan = state->iss_ScanDesc;
	if (scan == NULL || scan->numberOfOrderBys != 1)
		elog(ERROR, "BM25 score source has no ordered tuple");
	if (scan->xs_orderbynulls[0])
		return false;
	*score = DatumGetFloat8(scan->xs_orderbyvals[0]);
	return true;
}

/*
 * Session-local count of BM25 scoring passes.
 *
 * Scan depth is invisible in query results -- the executor's Filter,
 * Limit and backoff re-drives produce the exact top-k regardless of how
 * deep the internal top-K was seeded -- so this counter is the only
 * regression-stable signal that a scan was seeded for its own filter
 * rather than someone else's (issue #435).  A well-seeded scan costs
 * exactly one pass; each backoff re-drive adds another.
 */
static uint64 tp_scoring_passes = 0;

PG_FUNCTION_INFO_V1(tp_debug_scoring_passes);

Datum
tp_debug_scoring_passes(PG_FUNCTION_ARGS)
{
	bool   reset  = PG_GETARG_BOOL(0);
	uint64 result = tp_scoring_passes;

	if (reset)
		tp_scoring_passes = 0;

	PG_RETURN_INT64((int64)result);
}

/* Track CTIDs already emitted by this scan. */
static bool
tp_ctid_seen_or_mark(TpScanOpaque so, ItemPointer tid)
{
	bool found;

	if (so->returned_ctids == NULL)
	{
		HASHCTL ctl;
		long	nelem;

		memset(&ctl, 0, sizeof(ctl));
		ctl.keysize	  = sizeof(ItemPointerData);
		ctl.entrysize = sizeof(ItemPointerData);
		ctl.hcxt	  = so->scan_context;

		/* Use the current batch size as the initial dynahash hint. */
		nelem = so->max_results_used > 0 ? so->max_results_used : 256;

		so->returned_ctids = hash_create(
				"Tapir scan returned ctids",
				nelem,
				&ctl,
				HASH_ELEM | HASH_BLOBS | HASH_CONTEXT);
	}

	(void)hash_search(so->returned_ctids, tid, HASH_ENTER, &found);
	return found;
}

/* Reset emitted-CTID tracking for a restarted scan. */
static void
tp_returned_ctids_reset(TpScanOpaque so)
{
	if (so && so->returned_ctids)
	{
		hash_destroy(so->returned_ctids);
		so->returned_ctids = NULL;
	}
}

/*
 * Clean up any previous scan results in the scan opaque structure
 */
static void
tp_rescan_cleanup_results(TpScanOpaque so)
{
	if (!so)
		return;

	Assert(so->scan_context != NULL);

	/* Clean up result CTIDs */
	if (so->result_ctids)
	{
		MemoryContext oldcontext = MemoryContextSwitchTo(so->scan_context);
		pfree(so->result_ctids);
		so->result_ctids = NULL;
		MemoryContextSwitchTo(oldcontext);
	}

	/* Clean up result scores */
	if (so->result_scores)
	{
		MemoryContext oldcontext = MemoryContextSwitchTo(so->scan_context);
		pfree(so->result_scores);
		so->result_scores = NULL;
		MemoryContextSwitchTo(oldcontext);
	}

	if (so->multifield_result_scores)
	{
		MemoryContext oldcontext = MemoryContextSwitchTo(so->scan_context);
		pfree(so->multifield_result_scores);
		so->multifield_result_scores = NULL;
		MemoryContextSwitchTo(oldcontext);
	}

	if (so->boolean_results)
	{
		BufFileClose(so->boolean_results);
		so->boolean_results = NULL;
	}

	if (so->zero_tail)
	{
		tp_zero_tail_close(so->zero_tail);
		so->zero_tail		   = NULL;
		so->emitting_zero_tail = false;
		MemoryContextReset(so->boolean_context);
	}

	if (so->zero_tail_recheck)
	{
		pfree(so->zero_tail_recheck);
		so->zero_tail_recheck = NULL;
	}
}

/* Release decoded clauses, term strings, filters and tokenizer scratch. */
static void
tp_rescan_cleanup_multifield_query(TpScanOpaque so)
{
	MemoryContextReset(so->multifield_context);
	memset(&so->multifield_query, 0, sizeof(so->multifield_query));
	so->is_multifield_query = false;
}

/* Point a typed query's filter at the scan's current Boolean key, if any. */
static void
tp_bind_multifield_filter(TpScanOpaque so)
{
	so->multifield_query.filter_count = 0;
	if (so->boolean_query == NULL)
		return;
	if (so->multifield_query.filters == NULL)
		so->multifield_query.filters = MemoryContextAlloc(
				so->multifield_context, sizeof(TpBooleanFieldClause));
	so->multifield_query.filters[0].field_id = so->boolean_field_id;
	so->multifield_query.filters[0].query	 = so->boolean_query;
	so->multifield_query.filter_count		 = 1;
}

/*
 * Decode a typed query once while its index metapage is available.  Terms and
 * frequencies survive limit-doubling executions, but not a new scan key.
 */
static void
tp_build_multifield_scoring_query(
		TpScanOpaque so, TpQuery *query, TpIndexMetaPage metap, Relation index)
{
	TpScoringQuery *ranking = &so->multifield_query.ranking;
	uint16			clause_count;
	char		   *query_text;
	MemoryContext	oldcontext;

	Assert(metap != NULL);

	clause_count = tpquery_clause_count(query);
	query_text	 = get_tpquery_text(query);
	oldcontext	 = MemoryContextSwitchTo(so->multifield_context);

	ranking->index_oid	  = RelationGetRelid(index);
	ranking->clauses	  = palloc0_array(TpScoringClause, clause_count);
	ranking->clause_count = clause_count;

	for (uint16 i = 0; i < clause_count; i++)
	{
		TpQueryClause	 clause = tpquery_get_validated_clause(query, i);
		TpScoringClause *scoring_clause = &ranking->clauses[i];

		if (clause.field_id >= metap->field_count)
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 errmsg("bm25 field position %u exceeds index field count "
							"%u",
							(unsigned int)clause.field_id + 1,
							(unsigned int)metap->field_count)));

		scoring_clause->field_id = clause.field_id;
		scoring_clause->weight	 = clause.weight;
		(void)tpquery_analyze_clause(
				query_text,
				clause,
				tp_resolve_index_text_config(
						index, metap, clause.field_id, false),
				&scoring_clause->terms,
				&scoring_clause->query_frequencies,
				&scoring_clause->term_count);
	}

	so->is_multifield_query = true;
	MemoryContextSwitchTo(oldcontext);
}

/* The RT index of rti's inheritance or partitioning parent, or 0. */
static Index
tp_append_parent(EState *estate, Index rti)
{
	ListCell *lc;

	if (estate->es_plannedstmt == NULL)
		return 0;
	foreach (lc, estate->es_plannedstmt->appendRelations)
	{
		AppendRelInfo *app = lfirst_node(AppendRelInfo, lc);

		if (app->child_relid == rti)
			return app->parent_relid;
	}
	return 0;
}

/*
 * Index ordering reads every clause's postings without evaluating the
 * indexed expressions, so the scored fields' columns must be readable.  The
 * planner records them for a constant query; this covers values supplied at
 * execution (parameters, lateral references), as the identity core checks
 * the scanned relation with (a view owner's, for instance).  A scan checks a
 * field set once per user rather than on every rescan, and frees its scratch.
 */
static void
tp_check_ranked_field_privileges(IndexScanDesc scan, TpQuery *query)
{
	TpScanOpaque	  so		= (TpScanOpaque)scan->opaque;
	Relation		  index		= scan->indexRelation;
	Oid				  heap_oid	= index->rd_index->indrelid;
	Oid				  userid	= GetUserId();
	Oid				  relid		= heap_oid;
	Oid				  checkuser = userid;
	Bitmapset		 *fields	= NULL;
	Bitmapset		 *attnos;
	TpScoreScanLookup lookup = {.desc = scan};
	MemoryContext	  scratch;
	MemoryContext	  old;
	uint16			  clause_count = tpquery_clause_count(query);

	for (uint16 i = 0; i < clause_count; i++)
		fields = bms_add_member(
				fields, tpquery_get_validated_clause(query, i).field_id);
	if (so->authorized_user == userid &&
		bms_is_subset(fields, so->authorized_fields))
	{
		bms_free(fields);
		return;
	}

	scratch = AllocSetContextCreate(
			CurrentMemoryContext,
			"BM25 ranked field privileges",
			ALLOCSET_SMALL_SIZES);
	old	   = MemoryContextSwitchTo(scratch);
	attnos = tp_index_field_attnos(index, fields, false);
	if (attnos != NULL && tp_find_score_scan(tp_scoring_planstate(), &lookup))
	{
		EState		  *estate = lookup.scan->ss.ps.state;
		Index		   rti	  = ((Scan *)lookup.scan->ss.ps.plan)->scanrelid;
		RangeTblEntry *rte	  = exec_rt_fetch(rti, estate);

		/* An inheritance child is authorized through its parent's record. */
		while (rte->perminfoindex == 0 &&
			   (rti = tp_append_parent(estate, rti)) != 0)
			rte = exec_rt_fetch(rti, estate);
		if (rte->perminfoindex != 0)
		{
			RTEPermissionInfo *perms =
					getRTEPermissionInfo(estate->es_rteperminfos, rte);

			relid = perms->relid;
			if (OidIsValid(perms->checkAsUser))
				checkuser = perms->checkAsUser;
		}
	}
	if (attnos != NULL)
		tp_check_heap_column_privileges(relid, checkuser, heap_oid, attnos);
	MemoryContextSwitchTo(old);
	MemoryContextDelete(scratch);

	if (so->authorized_user != userid)
	{
		bms_free(so->authorized_fields);
		so->authorized_fields = NULL;
		so->authorized_user	  = userid;
	}
	old					  = MemoryContextSwitchTo(so->scan_context);
	so->authorized_fields = bms_add_members(so->authorized_fields, fields);
	MemoryContextSwitchTo(old);
	bms_free(fields);
}

/*
 * Process ORDER BY scan keys for <@> operator
 *
 * Handles both bm25query and plain text arguments to support:
 * - ORDER BY content <@> 'query'::bm25query (explicit bm25query)
 * - ORDER BY content <@> 'query' (plain text, implicit index resolution)
 */
static void
tp_rescan_process_orderby(
		IndexScanDesc	scan,
		ScanKey			orderbys,
		int				norderbys,
		TpIndexMetaPage metap)
{
	TpScanOpaque so = (TpScanOpaque)scan->opaque;

	for (int i = 0; i < norderbys; i++)
	{
		ScanKey orderby = &orderbys[i];

		/* Check for <@> operator strategy */
		if (orderby->sk_strategy == 1) /* Strategy 1: <@> operator */
		{
			Datum  query_datum = orderby->sk_argument;
			char  *query_cstr;
			Oid	   query_index_oid = InvalidOid;
			int64  hint_k;
			double hint_selectivity;
			bool   is_multifield_query = false;

			/*
			 * Reject a NULL query before dereferencing the scan-key argument.
			 */
			so->orderby_is_null = (orderby->sk_flags & SK_ISNULL) != 0;
			if (so->orderby_is_null && scan->numberOfKeys == 0)
			{
				ereport(ERROR,
						(errmsg("NULL ORDER BY clause with BM25 operator")));
			}

			/* Prepared or non-constant queries reach the anchor only here. */
			if (orderby->sk_attno != 1)
				tp_report_first_key_error(
						RelationGetRelid(scan->indexRelation),
						scan->indexRelation->rd_index->indkey
								.values[orderby->sk_attno - 1],
						!so->orderby_is_null &&
								orderby->sk_subtype != TEXTOID &&
								tpquery_is_multifield(
										(TpQuery *)DatumGetPointer(
												query_datum)));

			/*
			 * Use sk_subtype to determine the argument type.
			 * sk_subtype contains the right-hand operand's type OID.
			 */
			if (so->orderby_is_null)
				query_cstr = pstrdup("");
			else if (orderby->sk_subtype == TEXTOID)
			{
				/* Plain text - use text directly */
				text *query_text = (text *)DatumGetPointer(query_datum);

				query_cstr = text_to_cstring(query_text);
			}
			else
			{
				/* bm25query - extract query text and index OID */
				TpQuery *query = (TpQuery *)DatumGetPointer(query_datum);

				query_cstr			= pstrdup(get_tpquery_text(query));
				query_index_oid		= get_tpquery_index_oid(query);
				is_multifield_query = tpquery_is_multifield(query);
				if (tpquery_get_seed_hint(query, &hint_k, &hint_selectivity))
					so->limit = tp_seed_limit_for_filter(
							(int)hint_k, hint_selectivity);

				if (is_multifield_query && !tpquery_has_index(query))
					ereport(ERROR,
							(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
							 errmsg("typed bm25query requires an index "
									"name")));

				/* Validate index OID if provided in query */
				if (tpquery_has_index(query))
				{
					tp_validate_query_index(
							query_index_oid, scan->indexRelation);
				}

				if (is_multifield_query)
				{
					tp_check_ranked_field_privileges(scan, query);
					tp_build_multifield_scoring_query(
							so, query, metap, scan->indexRelation);
				}
			}

			/* Clear query vector since we're using text directly */
			if (so->query_vector)
			{
				pfree(so->query_vector);
				so->query_vector = NULL;
			}

			/* Free old query text if it exists */
			if (so->query_text)
			{
				MemoryContext oldcontext = MemoryContextSwitchTo(
						so->scan_context);
				pfree(so->query_text);
				MemoryContextSwitchTo(oldcontext);
			}

			/* Allocate new query text in scan context */
			{
				MemoryContext oldcontext = MemoryContextSwitchTo(
						so->scan_context);
				so->query_text = pstrdup(query_cstr);
				MemoryContextSwitchTo(oldcontext);
			}

			/* Store index OID for this scan */
			so->index_oid = RelationGetRelid(scan->indexRelation);

			/* Mark all docs as candidates for ORDER BY operation */
			if (metap && metap->total_docs > 0)
				so->result_count = metap->total_docs;

			pfree(query_cstr);
		}
	}
}

/*
 * Begin a scan of the Tapir index
 */
IndexScanDesc
tp_beginscan(Relation index, int nkeys, int norderbys)
{
	IndexScanDesc scan;
	TpScanOpaque  so;

	if (norderbys > 1)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("BM25 index scans support only one ORDER BY key")));

	/*
	 * Surface the durable "results may be incomplete" marker left by
	 * an in-place pre-v1.3 upgrade so read-only workloads
	 * see it; throttled to once per index per session.
	 */
	tp_warn_if_pending_docid(index);

	scan = RelationGetIndexScan(index, nkeys, norderbys);

	/* Allocate and initialize scan opaque data */
	so				 = (TpScanOpaque)palloc0(sizeof(TpScanOpaqueData));
	so->scan_context = AllocSetContextCreate(
			CurrentMemoryContext,
			"Tapir Scan Context",
			ALLOCSET_DEFAULT_SIZES);
	so->boolean_context = AllocSetContextCreate(
			so->scan_context,
			"Tapir Boolean Scan Context",
			ALLOCSET_DEFAULT_SIZES);
	so->scoring_context = AllocSetContextCreate(
			so->scan_context,
			"Tapir Scoring Execution Context",
			ALLOCSET_DEFAULT_SIZES);
	so->multifield_context = AllocSetContextCreate(
			so->scan_context,
			"Tapir Typed Query Context",
			ALLOCSET_DEFAULT_SIZES);
	so->limit			 = -1; /* Initialize limit to -1 (no limit) */
	so->max_results_used = 0;
	scan->opaque		 = so;

	/*
	 * Custom index AMs must allocate ORDER BY arrays themselves.
	 */
	if (norderbys > 0)
	{
		scan->xs_orderbyvals  = (Datum *)palloc0(sizeof(Datum) * norderbys);
		scan->xs_orderbynulls = (bool *)palloc(sizeof(bool) * norderbys);
		/* Initialize all orderbynulls to true */
		memset(scan->xs_orderbynulls, true, sizeof(bool) * norderbys);
	}

	return scan;
}

/*
 * Restart a scan with new keys
 */
void
tp_rescan(
		IndexScanDesc scan,
		ScanKey		  keys,
		int			  nkeys,
		ScanKey		  orderbys,
		int			  norderbys)
{
	TpScanOpaque	so	  = (TpScanOpaque)scan->opaque;
	TpIndexMetaPage metap = NULL;

	Assert(scan != NULL);
	Assert(scan->opaque != NULL);

	if (!so)
		return;

	so->limit = -1;

	/* Reset scan state */
	if (so)
	{
		/* Clean up any previous results */
		tp_rescan_cleanup_results(so);

		/* Release scratch allocations from the previous Boolean execution. */
		MemoryContextReset(so->boolean_context);

		/* Release scratch allocations from the previous scoring execution. */
		so->query_vector = NULL;
		MemoryContextReset(so->scoring_context);

		/* Drop the emitted-CTID dedup set from any prior scan */
		tp_returned_ctids_reset(so);

		/* Reset scan position and state */
		so->current_pos	 = 0;
		so->result_count = 0;
		so->eof_reached	 = false;
		/*
		 * NULL orderbys restart the scan with its previous ORDER BY keys, so
		 * keep their decoded typed query; only replacements discard it.
		 */
		if (orderbys != NULL)
			tp_rescan_cleanup_multifield_query(so);

		/*
		 * NULL keys restart the scan with its previous keys.  Only discard
		 * the copied Boolean query when PostgreSQL supplies replacements.
		 */
		if (keys != NULL)
		{
			if (so->boolean_query != NULL)
			{
				pfree(so->boolean_query);
				so->boolean_query = NULL;
			}
			so->is_boolean_scan		= false;
			so->boolean_recheck		= false;
			so->boolean_row_recheck = false;
			so->boolean_field_id	= 0;
		}
	}

	if (nkeys > 0 && keys && so)
	{
		if (!metap)
			metap = tp_get_metapage(scan->indexRelation);

		tp_boolean_rescan(scan, keys, nkeys, metap);
	}

	/* Process ORDER BY scan keys for <@> operator */
	if (norderbys > 0 && orderbys && so)
	{
		/* Get index metadata to check if we have documents */
		if (!metap)
			metap = tp_get_metapage(scan->indexRelation);

		tp_rescan_process_orderby(scan, orderbys, norderbys, metap);
	}

	if (metap)
		pfree(metap);
}

/*
 * End a scan and cleanup resources
 */
void
tp_endscan(IndexScanDesc scan)
{
	TpScanOpaque so = (TpScanOpaque)scan->opaque;

	if (so)
	{
		tp_rescan_cleanup_results(so);

		if (so->scan_context)
			MemoryContextDelete(so->scan_context);

		pfree(so);
		scan->opaque = NULL;
	}

	/*
	 * Don't free ORDER BY arrays here - PostgreSQL's core code will free them.
	 */
	if (scan->numberOfOrderBys > 0)
	{
		scan->xs_orderbyvals  = NULL;
		scan->xs_orderbynulls = NULL;
	}
}

/*
 * Execute BM25 scoring query to get ordered results
 */
static bool
tp_execute_scoring_query(IndexScanDesc scan)
{
	TpScanOpaque	   so		   = (TpScanOpaque)scan->opaque;
	bool			   success	   = false;
	TpLocalIndexState *index_state = NULL;
	TpVector		  *query_vector;

	if (!so || !so->query_text)
		return false;

	tp_scoring_passes++;

	Assert(so->scan_context != NULL);
	Assert(so->scoring_context != NULL);

	/* Clean up previous results */
	if (so->result_ctids || so->result_scores)
	{
		MemoryContext oldcontext = MemoryContextSwitchTo(so->scan_context);

		if (so->result_ctids)
		{
			pfree(so->result_ctids);
			so->result_ctids = NULL;
		}
		if (so->result_scores)
		{
			pfree(so->result_scores);
			so->result_scores = NULL;
		}
		if (so->multifield_result_scores)
		{
			pfree(so->multifield_result_scores);
			so->multifield_result_scores = NULL;
		}

		MemoryContextSwitchTo(oldcontext);
	}

	so->result_count = 0;
	so->current_pos	 = 0;
	so->query_vector = NULL;
	MemoryContextReset(so->scoring_context);

	if (scan->numberOfKeys > 0 &&
		(so->boolean_query == NULL || so->boolean_query->size == 0))
		return false;

	/* Get the index state with posting lists */
	index_state = tp_get_local_index_state(
			RelationGetRelid(scan->indexRelation));

	if (!index_state)
	{
		ereport(ERROR,
				(errcode(ERRCODE_INTERNAL_ERROR),
				 errmsg("could not get index state for BM25 "
						"search")));
	}

	/*
	 * No per-index LWLock here: scoring reads one statement-level snapshot
	 * of the memtable endpoint and segment roots (captured atomically under
	 * the metapage buffer lock), and deferred reclaim keeps its pages valid
	 * while this transaction's snapshot can see them.  Holding the LWLock
	 * would also hold off interrupts and queue spills, and the readers
	 * behind them, for the whole pass.
	 */

	if (so->is_multifield_query)
	{
		int			  max_results;
		MemoryContext oldcontext;
		MemoryContext scoring_oldcontext;

		max_results		 = so->limit > 0 ? so->limit : tp_default_limit;
		oldcontext		 = MemoryContextSwitchTo(so->scan_context);
		so->result_ctids = palloc(max_results * sizeof(ItemPointerData));
		so->multifield_result_scores = palloc(max_results * sizeof(float8));
		MemoryContextSwitchTo(oldcontext);

		tp_bind_multifield_filter(so);
		scoring_oldcontext = MemoryContextSwitchTo(so->scoring_context);
		so->result_count   = tp_score_filtered_bmw(
				  index_state,
				  scan->indexRelation,
				  &so->multifield_query,
				  max_results,
				  so->result_ctids,
				  so->multifield_result_scores);
		MemoryContextSwitchTo(scoring_oldcontext);

		so->current_pos		 = 0;
		so->max_results_used = max_results;
		success				 = so->result_count > 0;
		return success;
	}

	/* Use the original query vector or create one from text */
	query_vector = so->query_vector;

	if (!query_vector && so->query_text)
	{
		MemoryContext oldcontext;

		/*
		 * We have a text query - tokenize it with the scanned index's own
		 * configuration; its name need not resolve back to this index.
		 */
		oldcontext	 = MemoryContextSwitchTo(so->scoring_context);
		query_vector = tp_index_text_to_vector(
				scan->indexRelation,
				tp_get_qualified_index_name(scan->indexRelation),
				cstring_to_text(so->query_text));

		/* Free existing query vector if present */
		if (so->query_vector)
			pfree(so->query_vector);

		/* Store the converted vector for this query execution */
		so->query_vector = query_vector;
		MemoryContextSwitchTo(oldcontext);
	}

	if (!query_vector)
	{
		ereport(ERROR,
				(errcode(ERRCODE_INTERNAL_ERROR),
				 errmsg("no query vector available in scan state")));
	}

	/* Find documents matching the query using posting lists */
	{
		bool		  result;
		MemoryContext oldcontext = MemoryContextSwitchTo(so->scoring_context);

		result = tp_memtable_search(scan, index_state, query_vector);
		MemoryContextSwitchTo(oldcontext);
		return result;
	}
}

/*
 * Get next tuple from scan
 */
bool
tp_gettuple(IndexScanDesc scan, ScanDirection dir)
{
	TpScanOpaque so = (TpScanOpaque)scan->opaque;
	float8		 bm25_score;
	BlockNumber	 blknum;

	(void)dir; /* BM25 index only supports forward scan */

	Assert(scan != NULL);
	Assert(so != NULL);
	Assert(so->is_boolean_scan || so->query_text != NULL);

	/* Execute scoring query if we haven't done so yet */
	if (so->result_ctids == NULL && so->boolean_results == NULL &&
		!so->eof_reached)
	{
		/* Count index scan for pg_stat_user_indexes */
		pgstat_count_index_scan(scan->indexRelation);
#if PG_VERSION_NUM >= 180000
		if (scan->instrument)
			scan->instrument->nsearches++;
#endif

		if (so->is_boolean_scan)
		{
			TpLocalIndexState *index_state = tp_get_local_index_state(
					RelationGetRelid(scan->indexRelation));

			if (!index_state)
				ereport(ERROR,
						(errcode(ERRCODE_INTERNAL_ERROR),
						 errmsg("could not get index state for BM25 "
								"Boolean search")));

			if (!tp_boolean_execute(scan, index_state))
			{
				so->eof_reached = true;
				return false;
			}
		}
		else if (!tp_execute_scoring_query(scan))
		{
			so->eof_reached = true;
			return false;
		}
		if (so->result_ctids == NULL && so->boolean_results == NULL)
		{
			so->eof_reached = true;
			return false;
		}
	}

	if (so->boolean_results != NULL)
	{
		if (!tp_boolean_next(scan))
		{
			so->eof_reached = true;
			return false;
		}

		scan->xs_recheck = so->boolean_recheck || so->boolean_row_recheck;
		scan->xs_recheckorderby = false;
		return true;
	}

	/* Advance, growing the scoring batch if needed. */
	for (;;)
	{
		if (so->current_pos >= so->result_count || so->eof_reached)
		{
			/*
			 * Every positive result has been returned; the remaining
			 * matches all score 0.0 and stream without re-scoring.
			 */
			if (so->zero_tail != NULL && !so->eof_reached)
			{
				if (so->zero_tail_recheck == NULL)
					so->zero_tail_recheck = MemoryContextAlloc(
							so->scan_context,
							so->max_results_used * sizeof(bool));
				so->result_count = tp_zero_tail_next(
						so->zero_tail,
						so->result_ctids,
						so->zero_tail_recheck,
						so->max_results_used);
				so->current_pos = 0;
				if (so->result_count == 0)
				{
					so->eof_reached = true;
					return false;
				}
				for (int i = 0; i < so->result_count; i++)
					so->result_scores[i] = 0.0f;
				so->emitting_zero_tail = true;
				continue;
			}

			/*
			 * If result_count hit the internal limit, there may be
			 * more documents.  Double the limit and re-execute the
			 * scoring query.
			 */
			if (!so->is_boolean_scan && !so->eof_reached &&
				so->result_count > 0 &&
				so->result_count >= so->max_results_used)
			{
				int old_count = so->result_count;
				int new_limit;
				int max_limit =
						Min((Size)PG_INT32_MAX,
							MaxAllocSize / sizeof(ItemPointerData));

				if (so->max_results_used >= max_limit)
					ereport(ERROR,
							(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
							 errmsg("BM25 result batch is too large")));
				new_limit = so->max_results_used > max_limit / 2
								  ? max_limit
								  : so->max_results_used * 2;

				so->limit = new_limit;
				if (tp_execute_scoring_query(scan) &&
					(so->result_count > old_count || so->zero_tail != NULL))
				{
					/*
					 * Re-scoring can reorder concurrent results, so
					 * restart and filter by emitted CTID, not position.
					 */
					so->current_pos = 0;
					continue;
				}
				else
				{
					so->eof_reached = true;
					return false;
				}
			}
			else
				return false;
		}

		Assert(so->scan_context != NULL);
		Assert(so->result_ctids != NULL);
		Assert(so->current_pos < so->result_count);
		Assert(ItemPointerIsValid(&so->result_ctids[so->current_pos]));

		/* Skip results with invalid block numbers */
		blknum = BlockIdGetBlockNumber(
				&(so->result_ctids[so->current_pos].ip_blkid));
		if (blknum == InvalidBlockNumber)
		{
			so->current_pos++;
			continue;
		}

		/*
		 * Skip CTIDs already emitted by an earlier pass (dedup).  The tail
		 * excludes every positive result and never repeats itself, so its
		 * rows need no tracking.
		 */
		if (!so->emitting_zero_tail &&
			tp_ctid_seen_or_mark(so, &so->result_ctids[so->current_pos]))
		{
			so->current_pos++;
			continue;
		}

		/* This position is emittable. */
		break;
	}

	scan->xs_heaptid = so->result_ctids[so->current_pos];
	scan->xs_recheck = so->boolean_recheck ||
					   (so->emitting_zero_tail &&
						so->zero_tail_recheck[so->current_pos]);
	scan->xs_recheckorderby = false;

	/* Set ORDER BY distance value */
	if (scan->numberOfOrderBys > 0)
	{
		float8 raw_score;

		Assert(scan->numberOfOrderBys == 1);
		Assert(scan->xs_orderbyvals != NULL);
		Assert(scan->xs_orderbynulls != NULL);
		Assert(so->is_multifield_query ? so->multifield_result_scores != NULL
									   : so->result_scores != NULL);

		/* Convert BM25 score to Datum (ensure negative for ASC sort) */
		raw_score				 = so->is_multifield_query
										 ? so->multifield_result_scores[so->current_pos]
										 : (float8)so->result_scores[so->current_pos];
		bm25_score				 = raw_score == 0 ? 0.0 : -fabs(raw_score);
		scan->xs_orderbyvals[0]	 = Float8GetDatum((float8)bm25_score);
		scan->xs_orderbynulls[0] = so->orderby_is_null;

		/*
		 * These results have not passed heap visibility or RLS checks.
		 * Require the superuser-only opt-in even at DEBUG message levels.
		 */
		if (tp_log_scores)
		{
			elog(NOTICE,
				 "BM25 index scan: tid=(%u,%u), BM25_score=%.4f",
				 BlockIdGetBlockNumber(&scan->xs_heaptid.ip_blkid),
				 scan->xs_heaptid.ip_posid,
				 bm25_score);
		}
	}

	/* Move to next position */
	so->current_pos++;

	return true;
}
