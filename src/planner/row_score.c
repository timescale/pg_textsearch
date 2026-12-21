/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * row_score.c - Lower "row <@> bm25rowquery" to an index key score
 *
 * "docs <@> bm25_query('docs_idx', ...)" scores a table row through the
 * fields of the named BM25 index.  PostgreSQL orders an index scan only by
 * "indexed_expression <op> query", so before planning we replace the row
 * with one of the index's own keys:
 *
 *  - an ORDER BY score uses the first key, which the ordered scan and its
 *    heap fallback already bind to every requested field of the row;
 *  - any other single-clause score uses the requested field's key, so the
 *    scorer reads the text that the clause actually searches.
 *
 * The row form therefore adds no scoring path of its own.  Its operator
 * function only reports a score that escaped this lowering, for example
 * inside an inlined SQL function body.
 */
#include <postgres.h>

#include <access/attmap.h>
#include <access/genam.h>
#include <access/htup_details.h>
#include <access/table.h>
#include <catalog/index.h>
#include <catalog/pg_inherits.h>
#include <catalog/pg_type_d.h>
#include <nodes/makefuncs.h>
#include <nodes/nodeFuncs.h>
#include <optimizer/optimizer.h>
#include <parser/parse_coerce.h>
#include <parser/parsetree.h>
#include <storage/lmgr.h>
#include <utils/builtins.h>
#include <utils/fmgroids.h>
#include <utils/fmgrprotos.h>
#include <utils/lsyscache.h>
#include <utils/rel.h>

#include "index/fields.h"
#include "index/resolve.h"
#include "planner/row_score.h"
#include "types/query.h"

typedef struct LowerContext
{
	const TpRowScoreOids *oids;
	List				 *queries;		/* innermost query first */
	bool				  ranking;		/* node is an ORDER BY expression */
	List				 *dependencies; /* relation OIDs lowering read */
} LowerContext;

typedef struct RetargetContext
{
	const Var *row;
	AttrMap	  *attmap; /* index table attno -> row table attno, or NULL */
} RetargetContext;

static Node *lower_mutator(Node *node, void *arg);

/* PostgreSQL neither plans nor runs an unreferenced SELECT in WITH. */
static bool
is_unused_cte(Node *node)
{
	return IsA(node, CommonTableExpr) &&
		   ((CommonTableExpr *)node)->cterefcount == 0 &&
		   castNode(Query, ((CommonTableExpr *)node)->ctequery)->commandType ==
				   CMD_SELECT;
}

static Node *strip_relabel(Node *node);

static bool
contains_row_score_walker(Node *node, void *arg)
{
	const LowerContext *cxt = arg;

	if (node == NULL || is_unused_cte(node))
		return false;
	if (IsA(node, OpExpr) && ((OpExpr *)node)->opno == cxt->oids->row_operator)
		return true;
	if (IsA(node, Query))
		return query_tree_walker(
				(Query *)node, contains_row_score_walker, arg, 0);
	return expression_tree_walker(node, contains_row_score_walker, arg);
}

static Node *
strip_relabel(Node *node)
{
	while (node != NULL && IsA(node, RelabelType))
		node = (Node *)((RelabelType *)node)->arg;
	return node;
}

/* Clause count of a query operand whose clauses cannot be inspected. */
#define CLAUSES_UNKNOWN (-1)

/* Core has not reordered named arguments yet. */
static Node *
call_arg(FuncExpr *call, int position)
{
	ListCell *lc;

	foreach (lc, call->args)
	{
		Node *arg = lfirst(lc);

		if (IsA(arg, NamedArgExpr))
		{
			NamedArgExpr *named = (NamedArgExpr *)arg;

			if (named->argnumber == position)
				return strip_relabel((Node *)named->arg);
		}
		else if (foreach_current_index(lc) == position)
			return strip_relabel(arg);
	}
	return NULL;
}

/*
 * The field name of a bm25_field() clause, or NULL if it is not a constant.
 * Lowering runs before constant folding and must not evaluate expressions
 * that the query might never reach.
 */
static char *
clause_field_name(Node *field, const TpRowScoreOids *oids)
{
	Node *arg;

	field = strip_relabel(field);
	if (!IsA(field, FuncExpr) ||
		((FuncExpr *)field)->funcid != oids->bm25_field_func)
		return NULL;
	arg = call_arg((FuncExpr *)field, 0);
	if (arg == NULL || !IsA(arg, Const) || ((Const *)arg)->constisnull ||
		((Const *)arg)->consttype != TEXTOID)
		return NULL;
	return TextDatumGetCString(((Const *)arg)->constvalue);
}

/*
 * The index named by the query operand, or InvalidOid if the query does
 * not name one literally.  *clauses receives the number of
 * field clauses (0 for an untyped query, which searches the first field,
 * or CLAUSES_UNKNOWN).  The field of a single clause goes to *field_name,
 * or to *position once a stored query has resolved it; both stay unset
 * when it is not constant.
 */
static Oid
row_score_index(
		Node				 *query,
		const TpRowScoreOids *oids,
		int					 *clauses,
		char				**field_name,
		int					 *position)
{
	Node *name = NULL;
	char *index_name;
	Oid	  index_oid;

	*clauses	= 0;
	*field_name = NULL;
	*position	= 0;
	query		= strip_relabel(query);
	if (IsA(query, FuncExpr) &&
		((FuncExpr *)query)->funcid == oids->bm25_query_func)
	{
		FuncExpr *call	= (FuncExpr *)query;
		Node	 *array = call_arg(call, 1);

		name = call_arg(call, 0);
		if (array && IsA(array, ArrayExpr))
		{
			List *elements = ((ArrayExpr *)array)->elements;

			*clauses = list_length(elements);
			if (*clauses == 1)
				*field_name = clause_field_name(linitial(elements), oids);
		}
		else
			*clauses = CLAUSES_UNKNOWN;
	}
	else if (
			IsA(query, FuncExpr) &&
			((FuncExpr *)query)->funcid == oids->to_bm25query_func)
		name = call_arg((FuncExpr *)query, 1);
	else if (
			IsA(query, Const) &&
			((Const *)query)->consttype == oids->query_type &&
			!((Const *)query)->constisnull)
	{
		TpQuery *value = (TpQuery *)PG_DETOAST_DATUM(
				((Const *)query)->constvalue);

		index_oid = get_tpquery_index_oid(value);
		if (!OidIsValid(index_oid))
			return InvalidOid;
		*clauses = tpquery_clause_count(value);
		if (*clauses == 1)
			*position = tpquery_get_validated_clause(value, 0).field_id + 1;
		return index_oid;
	}

	if (name == NULL || !IsA(name, Const) || ((Const *)name)->constisnull)
		return InvalidOid;

	index_name = TextDatumGetCString(((Const *)name)->constvalue);
	index_oid  = tp_resolve_index_name_shared(index_name);
	if (!OidIsValid(index_oid))
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("BM25 index \"%s\" does not exist", index_name)));
	return index_oid;
}

/*
 * Find the row's sole live BM25 index, considering the row's relation and
 * its ancestors. A generic plan cannot inspect a query parameter's value;
 * it may bind that value only when this search has one result.
 */
static Oid
find_unique_bm25_index(Oid relid, Oid bm25_am_oid, bool *ambiguous)
{
	Relation inhrel;
	List	*pending   = list_make1_oid(relid);
	List	*visited   = NIL;
	Oid		 candidate = InvalidOid;

	*ambiguous = false;
	inhrel	   = table_open(InheritsRelationId, AccessShareLock);
	while (pending != NIL && !*ambiguous)
	{
		Oid			current = linitial_oid(pending);
		Relation	heap;
		List	   *indexes;
		ListCell   *lc;
		ScanKeyData key;
		SysScanDesc scan;
		HeapTuple	tuple;

		pending = list_delete_first(pending);
		if (list_member_oid(visited, current))
			continue;
		visited = lappend_oid(visited, current);

		heap	= table_open(current, AccessShareLock);
		indexes = RelationGetIndexList(heap);
		foreach (lc, indexes)
		{
			Oid		 index_oid = lfirst_oid(lc);
			Relation index;

			index = try_index_open(index_oid, AccessShareLock);
			if (index == NULL)
				continue;
			if (index->rd_rel->relam == bm25_am_oid &&
				index->rd_index->indisvalid && index->rd_index->indisready &&
				index->rd_index->indislive)
			{
				if (OidIsValid(candidate) && candidate != index_oid)
					*ambiguous = true;
				else
					candidate = index_oid;
			}
			index_close(index, AccessShareLock);
			if (*ambiguous)
				break;
		}
		list_free(indexes);
		table_close(heap, AccessShareLock);
		if (*ambiguous)
			break;

		ScanKeyInit(
				&key,
				Anum_pg_inherits_inhrelid,
				BTEqualStrategyNumber,
				F_OIDEQ,
				ObjectIdGetDatum(current));
		scan = systable_beginscan(
				inhrel, InheritsRelidSeqnoIndexId, true, NULL, 1, &key);
		while (HeapTupleIsValid(tuple = systable_getnext(scan)))
		{
			Form_pg_inherits inheritance = (Form_pg_inherits)GETSTRUCT(tuple);

			pending = lappend_oid(pending, inheritance->inhparent);
		}
		systable_endscan(scan);
	}

	table_close(inhrel, AccessShareLock);
	list_free(pending);
	list_free(visited);
	return *ambiguous ? InvalidOid : candidate;
}

/*
 * Give a Var of the index's table the scored row's identity.  A child table
 * scored through its parent's index can number its columns differently.
 */
static void
bind_to_row(Var *var, const RetargetContext *cxt)
{
	if (cxt->attmap != NULL && var->varattno == InvalidAttrNumber)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("cannot score a child table's row through an index "
						"on its parent's whole row"),
				 errhint("Name an index of the child table.")));
	if (cxt->attmap != NULL && var->varattno > 0)
	{
		Assert(var->varattno <= cxt->attmap->maplen);
		var->varattno = cxt->attmap->attnums[var->varattno - 1];
		if (var->varattno == InvalidAttrNumber)
			elog(ERROR, "BM25 key column is missing from the scored table");
	}
	var->varno			= cxt->row->varno;
	var->varnosyn		= cxt->row->varno;
	var->varattnosyn	= var->varattno;
	var->varlevelsup	= cxt->row->varlevelsup;
	var->varnullingrels = bms_copy(cxt->row->varnullingrels);
#if PG_VERSION_NUM >= 180000
	var->varreturningtype = cxt->row->varreturningtype;
#endif
}

/* Point an index expression's Vars at the scored row. */
static Node *
retarget_mutator(Node *node, void *arg)
{
	RetargetContext *cxt = arg;

	if (node == NULL)
		return NULL;
	if (IsA(node, Var))
	{
		Var *var = (Var *)copyObject(node);

		Assert(var->varno == 1 && var->varlevelsup == 0);
		bind_to_row(var, cxt);
		return (Node *)var;
	}
	return expression_tree_mutator(node, retarget_mutator, cxt);
}

static Expr *
index_key_expr(Relation index, int keyno, RetargetContext *cxt)
{
	AttrNumber attno = index->rd_index->indkey.values[keyno];

	if (attno != 0)
	{
		Oid	  type;
		int32 typmod;
		Oid	  collation;
		Var	 *var;

		get_atttypetypmodcoll(
				index->rd_index->indrelid, attno, &type, &typmod, &collation);
		var = makeVar(1, attno, type, typmod, collation, 0);
		bind_to_row(var, cxt);
		return (Expr *)var;
	}
	else
	{
		List *exprs = RelationGetIndexExpressions(index);
		int	  nth	= 0;

		for (int i = 0; i < keyno; i++)
		{
			if (index->rd_index->indkey.values[i] == 0)
				nth++;
		}
		return (Expr *)retarget_mutator(list_nth(exprs, nth), cxt);
	}
}

/*
 * Bind the query to the index the key was taken from.  bm25_query() would
 * otherwise resolve the name again at execution, and a same-named index
 * created earlier in search_path could disagree with the lowered key.
 */
static Node *
bind_index_name(Node *query, Oid index_oid, const TpRowScoreOids *oids)
{
	FuncExpr *call = (FuncExpr *)strip_relabel(query);
	int		  name_arg;
	char	 *qualified;
	Const	 *name;

	if (!IsA(call, FuncExpr))
		return query; /* a bm25rowquery constant already holds the index OID */
	if (call->funcid == oids->bm25_query_func)
		name_arg = 0;
	else if (call->funcid == oids->to_bm25query_func)
		name_arg = 1;
	else
		return query;

	name = (Const *)call_arg(call, name_arg);
	if (name == NULL || !IsA(name, Const) || name->constisnull)
		return query;
	qualified = quote_qualified_identifier(
			get_namespace_name(get_rel_namespace(index_oid)),
			get_rel_name(index_oid));
	/* lower_mutator copied this Const. Keep any named argument wrapper. */
	name->constvalue = CStringGetTextDatum(qualified);
	return query;
}

/*
 * An expression key has no column number for a heap sort to validate.
 * Check an opaque row query against the index we took the expression
 * from, without evaluating the query twice or changing the index key.
 */
PG_FUNCTION_INFO_V1(bm25_check_row_index);

Datum
bm25_check_row_index(PG_FUNCTION_ARGS)
{
	TpQuery *query = (TpQuery *)PG_DETOAST_DATUM(PG_GETARG_DATUM(0));

	if (!tpquery_is_multifield(query) ||
		get_tpquery_index_oid(query) != PG_GETARG_OID(1))
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("tpquery index mismatch")));
	PG_RETURN_POINTER(query);
}

static Node *
lower_row_score(OpExpr *op, bool ranking, LowerContext *cxt)
{
	Node		   *left = strip_relabel(linitial(op->args));
	Var			   *row;
	Query		   *owner;
	RangeTblEntry  *rte;
	Oid				index_oid;
	bool			opaque;
	Oid				heap_oid;
	Relation		index;
	int				clauses;
	char		   *field_name;
	int				position;
	int				keyno;
	Expr		   *key;
	Oid				key_type;
	Oid				input_type;
	Oid				opno;
	Oid				collation;
	OpExpr		   *score;
	RetargetContext retarget;

	if (!IsA(left, Var) || ((Var *)left)->varattno != InvalidAttrNumber)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("a bm25rowquery can score only a table row"),
				 errhint("Write the table name or alias, as in "
						 "docs <@> bm25_query('docs_idx', ...).")));
	row = (Var *)left;
	if (row->varlevelsup >= (Index)list_length(cxt->queries))
		elog(ERROR, "row reference outside its query");
	owner = list_nth_node(Query, cxt->queries, row->varlevelsup);
	rte	  = rt_fetch(row->varno, owner->rtable);
	if (rte->rtekind != RTE_RELATION)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("a bm25rowquery can score only a row of the indexed "
						"table"),
				 errhint("Score the table's row inside the subquery, view or "
						 "join input that reads it.")));

	/*
	 * Without a literal index name, or outside ORDER BY without a constant
	 * field, the key to score is unknown.  Leave the row score in place: its
	 * operator raises the error only if the query reaches it.
	 */
	index_oid = row_score_index(
			lsecond(op->args), cxt->oids, &clauses, &field_name, &position);
	opaque = !OidIsValid(index_oid);
	if (opaque)
	{
		bool ambiguous;

		index_oid = find_unique_bm25_index(
				rte->relid, cxt->oids->bm25_am, &ambiguous);
		if (!OidIsValid(index_oid))
		{
			if (ranking)
			{
				if (ambiguous)
					ereport(ERROR,
							(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
							 errmsg("multiple BM25 indexes can score this "
									"row"),
							 errhint("Name the intended index in "
									 "bm25_query().")));
				ereport(ERROR,
						(errcode(ERRCODE_UNDEFINED_OBJECT),
						 errmsg("no BM25 index can be determined for this "
								"row"),
						 errhint("Name a BM25 index in bm25_query() or create "
								 "an eligible index.")));
			}
			return (Node *)op;
		}
	}
	if (!ranking && (clauses == 0 || clauses == CLAUSES_UNKNOWN ||
					 (clauses == 1 && field_name == NULL && position == 0)))
		return (Node *)op;

	/*
	 * Lock the index's table before the index, as DDL does.  A stored query
	 * can outlive its index, and DROP can win the race to either lock.
	 */
	heap_oid = IndexGetRelation(index_oid, true);
	if (OidIsValid(heap_oid) && heap_oid != rte->relid)
		LockRelationOid(heap_oid, AccessShareLock);
	index = OidIsValid(heap_oid) ? try_index_open(index_oid, AccessShareLock)
								 : NULL;
	if (index == NULL)
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("the BM25 index this bm25query names no longer "
						"exists")));
	if (index->rd_rel->relam != cxt->oids->bm25_am)
		ereport(ERROR,
				(errcode(ERRCODE_WRONG_OBJECT_TYPE),
				 errmsg("\"%s\" is not a BM25 index",
						RelationGetRelationName(index))));
	heap_oid		  = index->rd_index->indrelid;
	cxt->dependencies = list_append_unique_oid(cxt->dependencies, index_oid);
	cxt->dependencies = list_append_unique_oid(cxt->dependencies, heap_oid);

	retarget.row	= row;
	retarget.attmap = NULL;
	if (heap_oid != rte->relid)
	{
		Relation parent_rel;
		Relation child_rel;

		/* A partition or inheritance child is scored through its parent's
		 * index, as with a key column of the child. */
		if (!typeInheritsFrom(
					get_rel_type_id(rte->relid), get_rel_type_id(heap_oid)))
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 errmsg("BM25 index \"%s\" is not on table \"%s\"",
							RelationGetRelationName(index),
							get_rel_name(rte->relid)),
					 errhint("Name an index of the table whose row is "
							 "scored, or of one of its ancestors.")));
		parent_rel		= table_open(heap_oid, NoLock);
		child_rel		= table_open(rte->relid, NoLock);
		retarget.attmap = build_attrmap_by_name(
				RelationGetDescr(child_rel),
				RelationGetDescr(parent_rel),
				false);
		table_close(child_rel, NoLock);
		table_close(parent_rel, NoLock);
	}

	/*
	 * Ranking binds every requested field of the row to the first key.  A
	 * single clause elsewhere scores its own field's text; several clauses
	 * fail later as standalone scores.  So does a name that matches no
	 * field: bm25_query() reports it if the query reaches it.
	 */
	if (field_name != NULL)
		position = tp_index_field_lookup(index, field_name) + 1;
	keyno = 0;
	if (!ranking && clauses == 1 && position >= 1 &&
		position <= IndexRelationGetNumberOfKeyAttributes(index))
		keyno = position - 1;

	key = index_key_expr(index, keyno, &retarget);
	if (opaque && index->rd_index->indkey.values[keyno] == 0)
	{
		Const *expected = makeConst(
				REGCLASSOID,
				-1,
				InvalidOid,
				sizeof(Oid),
				ObjectIdGetDatum(index_oid),
				false,
				true);

		if (!OidIsValid(cxt->oids->check_index_func))
			tp_report_cannot_bind_error();
		lsecond(op->args) = makeFuncExpr(
				cxt->oids->check_index_func,
				cxt->oids->query_type,
				list_make2(lsecond(op->args), expected),
				InvalidOid,
				InvalidOid,
				COERCE_EXPLICIT_CALL);
	}
	input_type = index->rd_opcintype[keyno];
	key_type   = exprType((Node *)key);
	if (key_type != input_type)
	{
		key = (Expr *)coerce_to_target_type(
				NULL,
				(Node *)key,
				key_type,
				input_type,
				-1,
				COERCION_IMPLICIT,
				COERCE_IMPLICIT_CAST,
				-1);
		if (key == NULL)
			elog(ERROR,
				 "cannot coerce BM25 key of type %s to %s",
				 format_type_be(key_type),
				 format_type_be(input_type));
	}
	/* The coercion carries no collation; the scan needs the index's. */
	collation = index->rd_indcollation[keyno];
	if (exprCollation((Node *)key) != collation)
		exprSetCollation((Node *)key, collation);
	index_close(index, NoLock);

	opno = input_type == TEXTARRAYOID ? cxt->oids->textarray_operator
									  : cxt->oids->text_operator;
	{
		Node *query = bind_index_name(lsecond(op->args), index_oid, cxt->oids);

		if (exprType(query) != cxt->oids->scalar_query_type)
			query = (Node *)makeRelabelType(
					(Expr *)query,
					cxt->oids->scalar_query_type,
					-1,
					InvalidOid,
					COERCE_IMPLICIT_CAST);
		score = (OpExpr *)make_opclause(
				opno,
				FLOAT8OID,
				false,
				key,
				(Expr *)query,
				InvalidOid,
				collation);
	}
	score->opfuncid = get_opcode(opno);
	score->location = op->location;
	if (clauses > 1 || (field_name != NULL && position == 0))
		score->location = TP_INVALID_STANDALONE_LOCATION;
	return (Node *)score;
}

static void
lower_query(Query *query, LowerContext *cxt)
{
	List	 *targets = query->targetList;
	ListCell *lc;

	cxt->queries = lcons(query, cxt->queries);
	foreach (lc, targets)
	{
		TargetEntry *target = lfirst_node(TargetEntry, lc);

		cxt->ranking = target->ressortgroupref != 0 &&
					   get_sortgroupref_clause_noerr(
							   target->ressortgroupref, query->sortClause) !=
							   NULL;
		target->expr = (Expr *)lower_mutator((Node *)target->expr, cxt);
	}
	cxt->ranking	  = false;
	query->targetList = NIL;
	(void)query_tree_mutator(query, lower_mutator, cxt, QTW_DONT_COPY_QUERY);
	query->targetList = targets;
	cxt->queries	  = list_delete_first(cxt->queries);
}

static Node *
lower_mutator(Node *node, void *arg)
{
	LowerContext *cxt	  = arg;
	bool		  ranking = cxt->ranking;

	if (node == NULL)
		return NULL;
	if (is_unused_cte(node))
		return node;

	/* Only an ORDER BY expression itself ranks; its operands score. */
	cxt->ranking = false;
	if (IsA(node, Query))
	{
		lower_query((Query *)node, cxt);
		return node;
	}
	if (IsA(node, OpExpr) && ((OpExpr *)node)->opno == cxt->oids->row_operator)
	{
		OpExpr *op = (OpExpr *)
				expression_tree_mutator(node, lower_mutator, cxt);

		return lower_row_score(op, ranking, cxt);
	}
	return expression_tree_mutator(node, lower_mutator, cxt);
}

List *
tp_lower_row_scores(Query *query, const TpRowScoreOids *oids)
{
	LowerContext cxt = {.oids = oids};

	if (!OidIsValid(oids->row_operator) ||
		!contains_row_score_walker((Node *)query, &cxt))
		return NIL;
	lower_query(query, &cxt);
	return cxt.dependencies;
}

/*
 * Lowering replaces every row score whose index and field it can determine
 * when the query is planned, so this runs only for one it could not.
 */
PG_FUNCTION_INFO_V1(bm25_record_bm25query_score);

Datum
bm25_record_bm25query_score(PG_FUNCTION_ARGS)
{
	ereport(ERROR,
			(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
			 errmsg("cannot determine how to score this row with a BM25 "
					"index"),
			 errdetail(
					 "The planner could not bind the row query to one "
					 "index key."),
			 errhint("For ORDER BY, name the index in bm25_query() or use a "
					 "row with one eligible BM25 index.  For a score outside "
					 "ORDER BY, provide a constant field name in "
					 "bm25_field().  Write the score in the query itself, "
					 "not in an inlined SQL function body.")));
	PG_RETURN_NULL();
}
