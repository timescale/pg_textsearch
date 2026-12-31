/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * fields.h - Index field metadata helpers
 */
#pragma once

#include <postgres.h>

#include <common/int.h>
#include <fmgr.h>
#include <storage/block.h>
#include <utils/rel.h>

typedef uint16 TpFieldId;

typedef struct TpFieldDescriptor
{
	Oid input_type;
	Oid text_config_oid;
} TpFieldDescriptor;

typedef struct TpFieldStats
{
	uint64 populated_docs;
	uint64 total_tokens;
} TpFieldStats;

/* Add docs then tokens into dst; false on uint64 overflow. */
static inline bool
tp_field_stats_add(TpFieldStats *dst, uint64 docs, uint64 tokens)
{
	return !pg_add_u64_overflow(
				   dst->populated_docs, docs, &dst->populated_docs) &&
		   !pg_add_u64_overflow(dst->total_tokens, tokens, &dst->total_tokens);
}

typedef struct TpOpclassOptions
{
	int32 vl_len_;
	int32 text_config_offset;
} TpOpclassOptions;

extern PGDLLEXPORT Datum tp_opclass_options(PG_FUNCTION_ARGS);
extern uint16			 tp_index_field_count(Relation index);
extern int tp_index_field_lookup(Relation index, const char *field_name);
extern TpFieldId
tp_index_field_by_name(Relation index, const char *field_name);
extern const char *tp_index_field_name(Relation index, TpFieldId field_id);
extern bool		   tp_index_uses_legacy_dense_stats(Relation index);
extern void
tp_index_load_fields(Relation index, TpFieldDescriptor *descriptors);
extern Oid tp_index_field_text_config(Relation index, AttrNumber index_attno);
extern Size
tp_field_major_offset(TpFieldId field_id, uint32 doc_id, uint32 num_docs);
