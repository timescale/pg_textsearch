/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * cost.c - Cost estimation for BM25 index scans
 */
#include <postgres.h>

#include <access/genam.h>
#include <catalog/pg_type_d.h>
#include <limits.h>
#include <miscadmin.h>
#include <nodes/makefuncs.h>
#include <nodes/nodeFuncs.h>
#include <nodes/pathnodes.h>
#include <nodes/primnodes.h>
#include <optimizer/optimizer.h>
#include <optimizer/plancat.h>
#include <tsearch/ts_cache.h>
#include <tsearch/ts_type.h>
#include <tsearch/ts_utils.h>
#include <utils/builtins.h>
#include <utils/float.h>
#include <utils/lsyscache.h>
#include <utils/rel.h>
#include <utils/selfuncs.h>

#include "access/boolean.h"
#include "constants.h"
#include "index/metapage.h"
#include "index/resolve.h"
#include "planner/cost.h"
#include "planner/hooks.h"
#include "types/query.h"

static bool
tp_boolean_get_constant_query(IndexClause *index_clause, TSQuery *query)
{
	OpExpr *clause;
	Node   *query_node;
	Const  *query_const;

	if (index_clause->rinfo == NULL ||
		!IsA(index_clause->rinfo->clause, OpExpr))
		return false;

	clause = castNode(OpExpr, index_clause->rinfo->clause);
	if (list_length(clause->args) != 2)
		return false;

	query_node = lsecond(clause->args);
	while (query_node != NULL && IsA(query_node, RelabelType))
		query_node = (Node *)castNode(RelabelType, query_node)->arg;

	if (query_node == NULL || !IsA(query_node, Const))
		return false;

	query_const = castNode(Const, query_node);
	if (query_const->constisnull || query_const->consttype != TSQUERYOID)
		return false;

	*query = DatumGetTSQuery(query_const->constvalue);
	return true;
}

/*
 * A Boolean `key @@ tsquery` scan is answered from the postings of that
 * one index key, which were analyzed with that key's own text_config.
 * The executor enforces the same rule, so this planner gate must use
 * the per-field descriptor too; otherwise a key whose analyzer differs
 * from the session default would be planned as an index scan and then
 * rejected at execution time instead of falling back to a seq scan.
 */
static bool
tp_boolean_field_config_matches(
		IndexPath *path, Relation index, TpIndexMetaPage metap)
{
	ListCell *lc;
	Oid		  current = getTSCurrentConfig(true);

	if (!OidIsValid(current))
		return false;

	foreach (lc, path->indexclauses)
	{
		int indexcol = lfirst_node(IndexClause, lc)->indexcol;

		if (indexcol < 0 || indexcol >= (int)metap->field_count ||
			tp_resolve_index_text_config(index, metap, indexcol, true) !=
					current)
			return false;
	}

	return true;
}

bool
tp_boolean_index_config_matches(IndexPath *path, Oid indexoid)
{
	Relation		index_rel = index_open(indexoid, AccessShareLock);
	TpIndexMetaPage metap	  = tp_get_metapage(index_rel);
	bool matches = tp_boolean_field_config_matches(path, index_rel, metap);

	pfree(metap);
	index_close(index_rel, AccessShareLock);
	return matches;
}

/*
 * Whether every row passing the path's constant @@ clauses on its ranked key
 * contains a term of its single-field ranking query.  Only then can an
 * ordered scan that checks @@ on the heap return every match: it never
 * yields a row that scores zero.  The heap check parses text with the
 * session's configuration, so that must also be the key's.
 */
bool
tp_boolean_filter_implies_ranking_term(IndexPath *path)
{
	Node		   *orderby;
	Node		   *query_node;
	TpQuery		   *ranking_query;
	Relation		index_rel;
	TpIndexMetaPage metap;
	Oid				text_config;
	int				column;
	TSVector		ranking_vector;
	const char	  **ranking_terms;
	ListCell	   *lc;
	bool			implies = false;

	if (list_length(path->indexorderbys) != 1)
		return false;
	orderby = linitial(path->indexorderbys);
	if (!IsA(orderby, OpExpr) || list_length(((OpExpr *)orderby)->args) != 2)
		return false;
	query_node = lsecond(((OpExpr *)orderby)->args);
	while (query_node != NULL && IsA(query_node, RelabelType))
		query_node = (Node *)castNode(RelabelType, query_node)->arg;
	if (query_node == NULL || !IsA(query_node, Const) ||
		castNode(Const, query_node)->constisnull)
		return false;
	ranking_query = (TpQuery *)PG_DETOAST_DATUM(
			castNode(Const, query_node)->constvalue);
	if (tpquery_is_multifield(ranking_query))
		return false;

	column		= linitial_int(path->indexorderbycols);
	index_rel	= index_open(path->indexinfo->indexoid, AccessShareLock);
	metap		= tp_get_metapage(index_rel);
	text_config = column < (int)metap->field_count
						? tp_resolve_index_text_config(
								  index_rel, metap, column, true)
						: InvalidOid;
	pfree(metap);
	index_close(index_rel, AccessShareLock);
	if (!OidIsValid(text_config) || text_config != getTSCurrentConfig(true))
		return false;

	ranking_vector = DatumGetTSVector(DirectFunctionCall2Coll(
			to_tsvector_byid,
			InvalidOid,
			ObjectIdGetDatum(text_config),
			PointerGetDatum(
					cstring_to_text(get_tpquery_text(ranking_query)))));
	ranking_terms  = palloc(Max(ranking_vector->size, 1) * sizeof(char *));
	for (int i = 0; i < ranking_vector->size; i++)
	{
		WordEntry *entry = &ARRPTR(ranking_vector)[i];

		ranking_terms[i] =
				pnstrdup(STRPTR(ranking_vector) + entry->pos, entry->len);
	}

	foreach (lc, path->indexclauses)
	{
		IndexClause *clause = lfirst_node(IndexClause, lc);
		TSQuery		 query;

		if (clause->indexcol == column &&
			tp_boolean_get_constant_query(clause, &query) &&
			(query->size == 0 ||
			 tp_boolean_query_implies_terms(
					 query, ranking_terms, ranking_vector->size)))
		{
			implies = true;
			break;
		}
	}
	return implies;
}

static bool
tp_boolean_query_has_inexact_operand(TSQuery query)
{
	QueryItem *items = GETQUERY(query);

	for (int i = 0; i < query->size; i++)
	{
		if (items[i].type == QI_VAL &&
			(items[i].qoperand.prefix || items[i].qoperand.weight != 0))
			return true;
	}

	return false;
}

static bool
tp_boolean_query_requires_full_scan(TSQuery query)
{
	if (query->size == 0)
		return false;

	return !tsquery_requires_match(GETQUERY(query)) ||
		   tp_boolean_query_has_inexact_operand(query);
}

/* Whether every match must contain some exact (unweighted, whole) term. */
static bool
tp_boolean_requires_exact_operand(QueryItem *item)
{
	check_stack_depth();

	if (item->type == QI_VAL)
		return !item->qoperand.prefix && item->qoperand.weight == 0;

	switch (item->qoperator.oper)
	{
	case OP_AND:
	case OP_PHRASE:
		return tp_boolean_requires_exact_operand(
					   item + item->qoperator.left) ||
			   tp_boolean_requires_exact_operand(item + 1);
	case OP_OR:
		return tp_boolean_requires_exact_operand(
					   item + item->qoperator.left) &&
			   tp_boolean_requires_exact_operand(item + 1);
	default:
		return false;
	}
}

static bool
tp_uses_row_ranking(IndexPath *path, bool *constant)
{
	OpExpr	*orderby;
	Node	*right;
	Const	*value;
	TpQuery *query;
	bool	 result;

	if (list_length(path->indexorderbys) != 1 ||
		!IsA(linitial(path->indexorderbys), OpExpr))
		return false;
	orderby = linitial_node(OpExpr, path->indexorderbys);
	if (list_length(orderby->args) != 2)
		return false;

	right	  = lsecond(orderby->args);
	value	  = tp_scan_query_constant(right);
	*constant = value != NULL;
	if (value == NULL)
		return IsA(right, RelabelType) &&
			   exprType((Node *)castNode(RelabelType, right)->arg) !=
					   exprType(right);
	if (value->constisnull || value->consttype == TEXTOID)
		return false;
	query  = (TpQuery *)PG_DETOAST_DATUM(value->constvalue);
	result = tpquery_is_multifield(query);
	if ((Pointer)query != DatumGetPointer(value->constvalue))
		pfree(query);
	return result;
}

/* Whether a phrase operator sits beneath a NOT. */
static bool
tp_boolean_phrase_under_not(QueryItem *item, bool negated)
{
	check_stack_depth();
	if (item->type != QI_OPR)
		return false;
	if (item->qoperator.oper == OP_NOT)
		return tp_boolean_phrase_under_not(item + 1, true);
	if (item->qoperator.oper == OP_PHRASE && negated)
		return true;
	return tp_boolean_phrase_under_not(item + 1, negated) ||
		   tp_boolean_phrase_under_not(item + item->qoperator.left, negated);
}

/*
 * The index evaluates a phrase as the AND of its terms and leaves word
 * positions to the heap recheck, so it returns, and the heap fetches, every
 * document holding all the terms.  Scale the clause selectivity to that
 * candidate set: estimate each phrase clause again with its phrases relaxed
 * to AND.  A phrase under NOT cannot be relaxed that way; keep the old fixed
 * estimate as a floor for it.
 */
static Selectivity
tp_boolean_candidate_selectivity(
		PlannerInfo *root, IndexPath *path, Selectivity clause_selectivity)
{
	ListCell   *lc;
	Selectivity exact	   = 1.0;
	Selectivity relaxed	   = 1.0;
	bool		has_phrase = false;

	if (root == NULL)
		return clause_selectivity;
	foreach (lc, path->indexclauses)
	{
		IndexClause *index_clause = lfirst_node(IndexClause, lc);
		OpExpr		*clause;
		TSQuery		 query;
		TSQuery		 relaxed_query;
		QueryItem	*items;
		bool		 found = false;

		if (!tp_boolean_get_constant_query(index_clause, &query))
			continue;
		items = GETQUERY(query);
		for (int i = 0; i < query->size && !found; i++)
			found = items[i].type == QI_OPR &&
					items[i].qoperator.oper == OP_PHRASE;
		if (!found)
			continue;
		if (tp_boolean_phrase_under_not(items, false))
			return Max(clause_selectivity, TP_DEFAULT_INDEX_SELECTIVITY);

		relaxed_query = palloc(VARSIZE(query));
		memcpy(relaxed_query, query, VARSIZE(query));
		items = GETQUERY(relaxed_query);
		for (int i = 0; i < relaxed_query->size; i++)
			if (items[i].type == QI_OPR &&
				items[i].qoperator.oper == OP_PHRASE)
				items[i].qoperator.oper = OP_AND;

		clause = castNode(OpExpr, index_clause->rinfo->clause);
		exact *= restriction_selectivity(
				root, clause->opno, clause->args, clause->inputcollid, 0);
		relaxed *= restriction_selectivity(
				root,
				clause->opno,
				list_make2(
						linitial(clause->args),
						makeConst(
								TSQUERYOID,
								-1,
								InvalidOid,
								-1,
								PointerGetDatum(relaxed_query),
								false,
								false)),
				clause->inputcollid,
				0);
		has_phrase = true;
	}
	if (!has_phrase || exact <= 0.0)
		return clause_selectivity;
	return Min(1.0, clause_selectivity * relaxed / exact);
}

static bool
tp_row_ranking_accepts_filter(TSQuery query)
{
	QueryItem *items = GETQUERY(query);

	if (query->size == 0 || tp_boolean_query_requires_full_scan(query))
		return false;
	for (int i = 0; i < query->size; i++)
		if (items[i].type == QI_OPR && items[i].qoperator.oper == OP_PHRASE)
			return false;
	return true;
}

static bool
tp_has_ranking_operator(Node *node, void *context)
{
	IndexOptInfo *index = context;

	if (node == NULL || IsA(node, Query))
		return false;
	if (IsA(node, OpExpr))
	{
		OpExpr *expr = castNode(OpExpr, node);

		for (int i = 0; i < index->nkeycolumns; i++)
		{
			if (OidIsValid(get_op_opfamily_sortfamily(
						expr->opno, index->opfamily[i])))
				return true;
		}
	}
	return expression_tree_walker(node, tp_has_ranking_operator, context);
}

static bool
tp_query_has_ranked_sort(PlannerInfo *root, IndexPath *path)
{
	ListCell *lc;

	if (root == NULL || root->parse == NULL || path->indexinfo == NULL)
		return false;
	foreach (lc, root->parse->sortClause)
	{
		SortGroupClause *clause = lfirst_node(SortGroupClause, lc);
		Node *expr = get_sortgroupclause_expr(clause, root->parse->targetList);

		if (tp_has_ranking_operator(expr, path->indexinfo))
			return true;
	}
	return false;
}

static bool
tp_query_has_multiple_ranked_sort_keys(PlannerInfo *root, IndexPath *path)
{
	ListCell *lc;
	int		  ranked_keys = 0;

	if (root == NULL || root->parse == NULL || path->indexinfo == NULL)
		return false;

	foreach (lc, root->parse->sortClause)
	{
		SortGroupClause *clause = lfirst_node(SortGroupClause, lc);
		Node *expr = get_sortgroupclause_expr(clause, root->parse->targetList);

		if (tp_has_ranking_operator(expr, path->indexinfo) &&
			++ranked_keys > 1)
			return true;
	}

	return false;
}

static bool
tp_has_runtime_ranking_query(Node *node, void *context)
{
	IndexOptInfo *index = context;

	if (node == NULL || IsA(node, Query))
		return false;

	if (IsA(node, OpExpr))
	{
		OpExpr *expr = castNode(OpExpr, node);

		for (int i = 0; i < index->nkeycolumns; i++)
		{
			if (OidIsValid(get_op_opfamily_sortfamily(
						expr->opno, index->opfamily[i])))
			{
				Node *query = list_length(expr->args) == 2
									? lsecond(expr->args)
									: NULL;

				if (query == NULL)
					return true;

				if (!IsA(query, Const))
					query = eval_const_expressions(NULL, query);
				while (query != NULL && IsA(query, RelabelType))
					query = (Node *)castNode(RelabelType, query)->arg;

				return query == NULL || !IsA(query, Const);
			}
		}
	}

	return expression_tree_walker(node, tp_has_runtime_ranking_query, context);
}

static bool
tp_query_has_runtime_ranked_sort(PlannerInfo *root, IndexPath *path)
{
	ListCell *lc;

	if (root == NULL || root->parse == NULL || path->indexinfo == NULL)
		return false;

	foreach (lc, root->parse->sortClause)
	{
		SortGroupClause *clause = lfirst_node(SortGroupClause, lc);
		Node *expr = get_sortgroupclause_expr(clause, root->parse->targetList);

		if (tp_has_runtime_ranking_query(expr, path->indexinfo))
			return true;
	}

	return false;
}

static bool
tp_has_alternative_ranking_index(IndexPath *path)
{
	IndexOptInfo *index = path->indexinfo;
	ListCell	 *lc;

	if (index == NULL || index->rel == NULL)
		return false;

	foreach (lc, index->rel->indexlist)
	{
		IndexOptInfo *candidate = lfirst_node(IndexOptInfo, lc);

		if (candidate == index || candidate->relam != index->relam ||
			!candidate->amcanorderbyop ||
			candidate->indexkeys[0] != index->indexkeys[0] ||
			!equal(linitial_node(TargetEntry, candidate->indextlist)->expr,
				   linitial_node(TargetEntry, index->indextlist)->expr) ||
			(candidate->indpred != NIL && !candidate->predOK))
			continue;

		return true;
	}

	return false;
}

static void
tp_disable_index_path(
		IndexPath	*path,
		Cost		*indexStartupCost,
		Cost		*indexTotalCost,
		Selectivity *indexSelectivity,
		double		*indexCorrelation,
		double		*indexPages)
{
#if PG_VERSION_NUM >= 180000
	/* A fallback can add a disabled sequential scan and sort. */
	path->path.disabled_nodes += 3;
#else
	(void)path;
#endif
	*indexStartupCost = 0.0;
	*indexTotalCost	  = get_float8_infinity();
#if PG_VERSION_NUM >= 180000
	*indexSelectivity = 1.0;
#else
	/* Removed by the pathlist hook after core finishes constructing paths. */
	*indexSelectivity = -1.0;
#endif
	*indexCorrelation = 0.0;
	*indexPages		  = 0.0;
}

/*
 * Estimate cost of BM25 index scan
 */
void
tp_costestimate(
		PlannerInfo *root,
		IndexPath	*path,
		double		 loop_count,
		Cost		*indexStartupCost,
		Cost		*indexTotalCost,
		Selectivity *indexSelectivity,
		double		*indexCorrelation,
		double		*indexPages)
{
	GenericCosts	costs;
	TpIndexMetaPage metap;
	double			num_tuples			  = TP_DEFAULT_TUPLE_ESTIMATE;
	bool			has_orderby			  = path->indexorderbys != NIL;
	bool			has_boolean			  = path->indexclauses != NIL;
	bool			boolean_full_scan	  = false;
	Selectivity		candidate_selectivity = 1.0;

	/*
	 * With Boolean pushdown off, no path evaluates @@ in the index.  The
	 * set_rel_pathlist hook adds the clause-free ordered path that ranked
	 * queries then use, checking @@ as a heap filter.
	 */
	if ((!has_orderby && !has_boolean) ||
		(has_boolean && !tp_enable_boolean_pushdown) ||
		(has_boolean && has_orderby &&
		 (!path->indexinfo || !OidIsValid(path->indexinfo->indexoid))) ||
		(has_orderby && list_length(path->indexorderbys) != 1) ||
		(has_orderby && tp_query_has_multiple_ranked_sort_keys(root, path)) ||
		(has_boolean && has_orderby &&
		 tp_query_has_runtime_ranked_sort(root, path) &&
		 tp_has_alternative_ranking_index(path)) ||
		(has_orderby && tp_indexpath_requires_other_index(path)))
	{
		tp_disable_index_path(
				path,
				indexStartupCost,
				indexTotalCost,
				indexSelectivity,
				indexCorrelation,
				indexPages);
		return;
	}

	if (has_boolean)
	{
		ListCell *lc;
		int		  exact_operands   = 0;
		bool	  runtime_key	   = false;
		bool	  inexact		   = false;
		bool	  exact_filter	   = false;
		bool	  constant_ranking = false;
		bool	  row_ranking	   = has_orderby &&
						   tp_uses_row_ranking(path, &constant_ranking);
		int field = linitial_node(IndexClause, path->indexclauses)->indexcol;

		foreach (lc, path->indexclauses)
		{
			IndexClause *clause		   = lfirst_node(IndexClause, lc);
			TSQuery		 boolean_query = NULL;

			/*
			 * The scalar driver can AND keys only within its ranking field.
			 * Keep the row scorer's existing single, exact filter contract.
			 */
			if (clause->indexcol != field ||
				(has_orderby && !row_ranking && field != 0) ||
				(row_ranking &&
				 (!constant_ranking || list_length(path->indexclauses) != 1 ||
				  !tp_boolean_get_constant_query(clause, &boolean_query) ||
				  !tp_row_ranking_accepts_filter(boolean_query))))
			{
				tp_disable_index_path(
						path,
						indexStartupCost,
						indexTotalCost,
						indexSelectivity,
						indexCorrelation,
						indexPages);
				return;
			}
			if (!tp_boolean_get_constant_query(clause, &boolean_query))
			{
				/*
				 * Unordered scans reject runtime keys over the operand cap.
				 * Combined keys have no plan-time bound, and ranked queries
				 * have an ordered path that rechecks instead.
				 */
				if (!has_orderby && (list_length(path->indexclauses) > 1 ||
									 tp_query_has_ranked_sort(root, path)))
				{
					tp_disable_index_path(
							path,
							indexStartupCost,
							indexTotalCost,
							indexSelectivity,
							indexCorrelation,
							indexPages);
					return;
				}
				runtime_key		  = true;
				boolean_full_scan = true;
			}
			else
			{
				int operands = tp_boolean_query_exact_operand_count(
						boolean_query);

				/* Ranked scans cannot filter over-budget predicates either. */
				if (operands > TP_BOOLEAN_MAX_EXACT_OPERANDS - exact_operands)
				{
					tp_disable_index_path(
							path,
							indexStartupCost,
							indexTotalCost,
							indexSelectivity,
							indexCorrelation,
							indexPages);
					return;
				}
				exact_operands += operands;
				boolean_full_scan |= tp_boolean_query_requires_full_scan(
						boolean_query);
				inexact |= tp_boolean_query_has_inexact_operand(boolean_query);
				exact_filter |= boolean_query->size == 0 ||
								tp_boolean_requires_exact_operand(
										GETQUERY(boolean_query));
			}
		}

		/*
		 * Ranked scans filter BMW candidates on exact terms only.  Unless
		 * every match contains one, prefix and weighted operands leave each
		 * candidate to the heap recheck, which rescans ever deeper.
		 */
		if (has_orderby && inexact && !exact_filter && !runtime_key)
		{
			tp_disable_index_path(
					path,
					indexStartupCost,
					indexTotalCost,
					indexSelectivity,
					indexCorrelation,
					indexPages);
			return;
		}
	}

	/* Ranked scans evaluate the predicate on BMW candidates, not every doc. */
	boolean_full_scan = boolean_full_scan && !has_orderby;

	/* Try to get actual statistics from the index */
	if (path->indexinfo && path->indexinfo->indexoid != InvalidOid)
	{
		Relation index_rel =
				index_open(path->indexinfo->indexoid, AccessShareLock);

		if (index_rel)
		{
			metap = tp_get_metapage(index_rel);
			if (has_boolean &&
				!tp_boolean_field_config_matches(path, index_rel, metap))
			{
				pfree(metap);
				index_close(index_rel, AccessShareLock);
				tp_disable_index_path(
						path,
						indexStartupCost,
						indexTotalCost,
						indexSelectivity,
						indexCorrelation,
						indexPages);
				return;
			}

			if (metap && metap->total_docs > 0)
				num_tuples = (double)metap->total_docs;

			if (metap)
				pfree(metap);

			index_close(index_rel, AccessShareLock);
		}
	}

	/* Initialize generic costs */
	MemSet (&costs, 0, sizeof(costs))
		;
	genericcostestimate(root, path, loop_count, &costs);
	if (has_boolean && !boolean_full_scan)
	{
		candidate_selectivity = tp_boolean_candidate_selectivity(
				root, path, costs.indexSelectivity);
		if (costs.indexSelectivity > 0.0)
			costs.numIndexTuples *= candidate_selectivity /
									costs.indexSelectivity;
	}

	/* Override with BM25-specific estimates */
	*indexTotalCost = boolean_full_scan
							? costs.indexTotalCost +
									  cpu_operator_cost * num_tuples
							: costs.indexTotalCost * TP_INDEX_SCAN_COST_FACTOR;
	/*
	 * An unordered Boolean scan decodes its candidates' postings before
	 * returning a row.  They are compressed and contiguous, so charge CPU
	 * per candidate and their own pages, not the proportional share of every
	 * index page genericcostestimate() assumes.  That share made the whole
	 * index scan look slower than a LIMIT's prefix of a sequential scan.
	 */
	if (has_boolean && !has_orderby && !boolean_full_scan)
		*indexTotalCost = costs.numIndexTuples * cpu_operator_cost +
						  ceil(costs.numIndexTuples * TP_POSTING_COST_BYTES /
							   BLCKSZ) *
								  seq_page_cost;
	*indexStartupCost = has_orderby ? costs.indexStartupCost + 0.01
									: *indexTotalCost;

	/*
	 * Ranked scans use LIMIT as an upper bound when available.  Unordered
	 * Boolean scans that must visit every document cover all of them.
	 */
	if (boolean_full_scan)
	{
		*indexSelectivity = 1.0;
	}
	else if (
			has_orderby && root && root->limit_tuples > 0 &&
			root->limit_tuples < INT_MAX && num_tuples > 0)
	{
		/* Use LIMIT as upper bound for selectivity calculation */
		double limit_selectivity = Min(1.0, root->limit_tuples / num_tuples);
		*indexSelectivity =
				Max(limit_selectivity, TP_DEFAULT_INDEX_SELECTIVITY);
	}
	else
	{
		*indexSelectivity = TP_DEFAULT_INDEX_SELECTIVITY;
	}

	/*
	 * The selectivities above are fractions of the index's documents, but
	 * cost_index() applies indexSelectivity to the heap.  A partial index
	 * holds only part of the heap, so scale to the heap's tuple count.
	 */
	if (path->indexinfo->rel->tuples > num_tuples)
		*indexSelectivity *= num_tuples / path->indexinfo->rel->tuples;

	/*
	 * A Boolean scan returns only the documents matching its tsquery, so
	 * use the clause selectivity genericcostestimate() derived from the
	 * operator's restriction estimator, widened for phrases to the
	 * candidates the heap rechecks.  That is already a fraction of the
	 * heap and includes a partial index's predicate.  A ranked scan stops
	 * at its LIMIT, so it is never charged more than the same ranked scan
	 * without the filter, which can only shorten its output.
	 */
	if (has_boolean && !boolean_full_scan)
		*indexSelectivity = has_orderby ? Min(*indexSelectivity,
											  candidate_selectivity)
										: candidate_selectivity;

	*indexCorrelation = 0.0; /* No correlation assumptions */
	*indexPages		  = Max(1.0, num_tuples / 100.0); /* Rough page estimate */
}
