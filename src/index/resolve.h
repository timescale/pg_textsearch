/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * resolve.h - Index name resolution and query validation
 */
#pragma once

#include <postgres.h>

#include <nodes/bitmapset.h>
#include <nodes/pg_list.h>
#include <utils/relcache.h>

#include "index/metapage.h"

extern char *tp_get_qualified_index_name(Relation indexRelation);
extern bool	 tp_is_bm25_index(Oid index_oid);
extern Oid	 tp_resolve_index_name_shared(const char *index_name);
extern void
tp_require_physical_bm25_index(Oid index_oid, const char *index_name);
extern Oid	tp_resolve_physical_index_name(const char *index_name);
extern void tp_text_config_qualified_name(
		Oid config_oid, NameData *schema, NameData *name);
extern Oid tp_resolve_index_text_config(
		Relation		index,
		TpIndexMetaPage metap,
		TpFieldId		field_id,
		bool			missing_ok);
extern void
tp_validate_query_index(Oid query_index_oid, Relation indexRelation);
extern Bitmapset *tp_index_field_attnos(
		Relation index, const Bitmapset *fields, bool with_predicate);
extern void tp_check_heap_column_privileges(
		Oid relid, Oid userid, Oid heap_oid, const Bitmapset *attnos);
extern void
tp_check_index_read_privilege(Relation index, const Bitmapset *fields);
extern bool
tp_indexes_match_by_attribute(Oid scan_index_oid, Oid query_index_oid);
extern AttrNumber tp_index_key_attno(Oid index_oid, int keypos, Oid *relid);
extern List		 *tp_anchor_field_attnos(Oid relid, AttrNumber attno);
extern void
tp_report_first_key_error(Oid index_oid, AttrNumber used_attno, bool typed);
extern void
tp_report_not_on_column_error(Oid index_oid, Oid relid, AttrNumber attno);
extern void tp_report_incomplete_index_error(Oid index_oid, Oid relid);
extern void tp_report_cannot_bind_error(void);
extern void tp_report_wrong_leaf_error(Oid index_oid, Oid table_oid);
extern int	tp_anchor_key_position(Oid index_oid, Oid relid, AttrNumber attno);
extern void tp_validate_anchor(
		Oid index_oid, Oid relid, AttrNumber attno, bool typed, bool ordering);
