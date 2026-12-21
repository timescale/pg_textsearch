/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * row_score.h - Lower "row <@> bm25rowquery" to an index key score
 */
#pragma once

#include <postgres.h>

#include <nodes/parsenodes.h>

/* Preserve the clause count distinction until hooks.c assigns ranking roles.
 * A location survives copies without changing expression equality. */
#define TP_MULTICLAUSE_SCORE_LOCATION (-0x7b27)

typedef struct TpRowScoreOids
{
	Oid row_operator;		/* record <@> bm25rowquery */
	Oid text_operator;		/* text <@> bm25query */
	Oid textarray_operator; /* text[] <@> bm25query */
	Oid query_type;			/* bm25rowquery */
	Oid scalar_query_type;	/* bm25query */
	Oid bm25_query_func;	/* bm25_query(text, VARIADIC bm25field[]) */
	Oid check_index_func;	/* bm25_check_row_index(bm25rowquery, regclass) */
	Oid bm25_field_func;	/* bm25_field(text, text, anycompatible) */
	Oid to_bm25query_func;	/* to_bm25query(text, text) */
	Oid bm25_am;
} TpRowScoreOids;

/* Returns the OIDs of indexes and tables the lowering read, so a cached
 * plan is invalidated when they change. */
extern List *tp_lower_row_scores(Query *query, const TpRowScoreOids *oids);
