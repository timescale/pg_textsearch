/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * resolve.h - Index name resolution and query validation
 */
#pragma once

#include <postgres.h>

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
		Relation index, TpIndexMetaPage metap, bool missing_ok);
extern void
tp_validate_query_index(Oid query_index_oid, Relation indexRelation);
extern void tp_check_index_read_privilege(Oid index_oid);
