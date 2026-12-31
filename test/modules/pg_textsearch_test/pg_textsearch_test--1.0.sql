\echo Use "CREATE EXTENSION pg_textsearch_test" to load this file. \quit

CREATE FUNCTION pg_textsearch_test_move_level(
    idx regclass, source_level integer, destination_level integer)
RETURNS void
AS 'MODULE_PATHNAME', 'pg_textsearch_test_move_level'
LANGUAGE C STRICT PARALLEL UNSAFE;

CREATE FUNCTION pg_textsearch_test_set_tombstone_link(
    idx regclass, at_head boolean, block bigint)
RETURNS void
AS 'MODULE_PATHNAME', 'pg_textsearch_test_set_tombstone_link'
LANGUAGE C STRICT PARALLEL UNSAFE;

CREATE FUNCTION pg_textsearch_test_corrupt_segment(
    idx regclass, page_count boolean)
RETURNS void
AS 'MODULE_PATHNAME', 'pg_textsearch_test_corrupt_segment'
LANGUAGE C STRICT PARALLEL UNSAFE;

CREATE FUNCTION pg_textsearch_test_set_text_config(
    idx regclass, cfg regconfig, legacy boolean)
RETURNS void
AS 'MODULE_PATHNAME', 'pg_textsearch_test_set_text_config'
LANGUAGE C STRICT PARALLEL UNSAFE;

CREATE FUNCTION pg_textsearch_test_attach_cancel(point text)
RETURNS void
AS 'MODULE_PATHNAME', 'pg_textsearch_test_attach_cancel'
LANGUAGE C STRICT PARALLEL UNSAFE;

CREATE FUNCTION pg_textsearch_test_interrupt_holdoff_count()
RETURNS bigint
AS 'MODULE_PATHNAME', 'pg_textsearch_test_interrupt_holdoff_count'
LANGUAGE C STRICT PARALLEL UNSAFE;

CREATE FUNCTION pg_textsearch_test_attach_panic(point text DEFAULT NULL)
RETURNS void
AS 'MODULE_PATHNAME', 'pg_textsearch_test_attach_panic'
LANGUAGE C PARALLEL UNSAFE;

CREATE FUNCTION pg_textsearch_test_attach_worker_panic(
    point text DEFAULT NULL)
RETURNS void
AS 'MODULE_PATHNAME', 'pg_textsearch_test_attach_worker_panic'
LANGUAGE C PARALLEL UNSAFE;

CREATE FUNCTION pg_textsearch_test_attach_dsm_failure(
    point text, lose_resowner boolean)
RETURNS void
AS 'MODULE_PATHNAME', 'pg_textsearch_test_attach_dsm_failure'
LANGUAGE C STRICT PARALLEL UNSAFE;

CREATE FUNCTION pg_textsearch_test_attach_segment_limit(limit_value integer)
RETURNS void
AS 'MODULE_PATHNAME', 'pg_textsearch_test_attach_segment_limit'
LANGUAGE C STRICT PARALLEL UNSAFE;

CREATE FUNCTION pg_textsearch_test_attach_reclaim_horizon_hold()
RETURNS void
AS 'MODULE_PATHNAME', 'pg_textsearch_test_attach_reclaim_horizon_hold'
LANGUAGE C STRICT PARALLEL UNSAFE;

CREATE FUNCTION pg_textsearch_test_query_hint_roundtrip(query text, k bigint)
RETURNS boolean
AS 'MODULE_PATHNAME', 'pg_textsearch_test_query_hint_roundtrip'
LANGUAGE C STRICT PARALLEL UNSAFE;

CREATE FUNCTION pg_textsearch_test_query_truncate(query anyelement, size integer)
RETURNS text
AS 'MODULE_PATHNAME', 'pg_textsearch_test_query_truncate'
LANGUAGE C STRICT PARALLEL UNSAFE;

CREATE FUNCTION pg_textsearch_test_query_truncate(
    query anyelement, size integer, fn regprocedure)
RETURNS text
AS 'MODULE_PATHNAME', 'pg_textsearch_test_query_truncate'
LANGUAGE C STRICT PARALLEL UNSAFE;

CREATE FUNCTION pg_textsearch_test_attach_legacy_segment(total_tokens bigint)
RETURNS void
AS 'MODULE_PATHNAME', 'pg_textsearch_test_attach_legacy_segment'
LANGUAGE C STRICT PARALLEL UNSAFE;

CREATE FUNCTION pg_textsearch_test_attach_v5_segment_total_len(
    total_tokens bigint)
RETURNS void
AS 'MODULE_PATHNAME', 'pg_textsearch_test_attach_v5_segment_total_len'
LANGUAGE C STRICT PARALLEL UNSAFE;

CREATE FUNCTION pg_textsearch_test_attach_vacuum_total_len(
    total_tokens bigint)
RETURNS void
AS 'MODULE_PATHNAME', 'pg_textsearch_test_attach_vacuum_total_len'
LANGUAGE C STRICT PARALLEL UNSAFE;

CREATE FUNCTION pg_textsearch_test_segment_data_page(idx regclass)
RETURNS bigint
AS 'MODULE_PATHNAME', 'pg_textsearch_test_segment_data_page'
LANGUAGE C STRICT PARALLEL UNSAFE;

CREATE FUNCTION pg_textsearch_test_retired_header()
RETURNS bytea
AS 'MODULE_PATHNAME', 'pg_textsearch_test_retired_header'
LANGUAGE C STRICT PARALLEL UNSAFE;

CREATE FUNCTION pg_textsearch_test_swap_page_prefix(
    idx regclass, blkno bigint, prefix bytea)
RETURNS bytea
AS 'MODULE_PATHNAME', 'pg_textsearch_test_swap_page_prefix'
LANGUAGE C STRICT PARALLEL UNSAFE;

CREATE FUNCTION pg_textsearch_test_page_free_space(
    idx regclass, blkno bigint)
RETURNS integer
AS 'MODULE_PATHNAME', 'pg_textsearch_test_page_free_space'
LANGUAGE C STRICT PARALLEL UNSAFE;
