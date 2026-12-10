-- Upgrade from 1.6.0 to 1.7.0-dev

-- Verify the library is loaded. The version-equality check lives in
-- the main install file (pg_textsearch--<default_version>.sql); upgrade
-- scripts must accept any loaded version because they may run as
-- intermediate steps in a chain that ends at default_version, not at
-- the version named in this filename.
DO $$
BEGIN
    IF pg_catalog.current_setting('pg_textsearch.library_version', true)
       IS NULL THEN
        RAISE EXCEPTION
            'pg_textsearch library not loaded. '
            'Add pg_textsearch to shared_preload_libraries and restart.';
    END IF;
END $$;

CREATE FUNCTION @extschema@.bm25_get_current_score(internal) RETURNS float8
    AS 'MODULE_PATHNAME', 'bm25_get_current_score'
    LANGUAGE C VOLATILE STRICT PARALLEL SAFE;

-- Per-key analyzers are configured through native operator-class
-- options.  PostgreSQL resolves them through the access method's
-- amoptsprocnum support function (number 10), so without this
-- registration an installation that reached this version through
-- ALTER EXTENSION ... UPDATE could not create a multi-field bm25
-- index at all.  The install script registers the same support
-- function inside CREATE OPERATOR CLASS.
CREATE FUNCTION @extschema@.tp_opclass_options(internal)
RETURNS void
AS 'MODULE_PATHNAME', 'tp_opclass_options'
LANGUAGE C IMMUTABLE PARALLEL SAFE;

ALTER OPERATOR FAMILY @extschema@.text_bm25_ops USING bm25
    ADD FUNCTION 10 (text) @extschema@.tp_opclass_options(internal);

ALTER OPERATOR FAMILY @extschema@.text_array_bm25_ops USING bm25
    ADD FUNCTION 10 (text[])
        @extschema@.tp_opclass_options(internal);

-- Weighted multi-field queries are new in this version.  The clause
-- constructors and bm25_query() are public, documented surface -- not
-- bm25_test_* scaffolds -- so they belong under the upgrade contract:
-- without them an upgraded installation has a bm25query type it cannot
-- build a weighted value for, and every weighted query fails with
-- "function bm25_query(...) does not exist".
--
-- These declarations are identical to the install script's, and must
-- stay that way, so a fresh and an upgraded installation expose one
-- surface.  Order matters: the whole script runs as one transaction,
-- and the composite type has to exist before a function can return it.
-- test/scripts/upgrade_sql_source.sh pins both properties, and
-- test/sql/opclass_options_upgrade.sql executes these statements.
CREATE TYPE @extschema@.bm25field AS (
    position integer,
    query_text text,
    weight double precision
);

CREATE FUNCTION @extschema@.bm25_field(
    field_position integer,
    query_text text,
    weight anycompatible DEFAULT 1.0
)
RETURNS @extschema@.bm25field
AS 'MODULE_PATHNAME', 'bm25_field'
LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION @extschema@.bm25_query(index_name text, VARIADIC clauses @extschema@.bm25field[])
RETURNS @extschema@.bm25query
AS 'MODULE_PATHNAME', 'bm25_query'
LANGUAGE C IMMUTABLE PARALLEL SAFE;

-- Planner-only overloads that also carry the scored column, so a heap
-- fallback validates a run-time query value's anchor like an index scan.
-- Their variadic arguments are an int8 anchor descriptor followed by
-- (attno, value) pairs of the row's candidate clause fields.
-- SQL cannot construct an internal value, so callers cannot supply one.
-- Not STRICT: a bound clause field is scored even when the anchor is NULL.
CREATE FUNCTION @extschema@.bm25_text_bm25query_score(
    text, @extschema@.bm25query, internal, VARIADIC "any")
RETURNS float8
AS 'MODULE_PATHNAME', 'bm25_text_bm25query_score'
LANGUAGE C STABLE PARALLEL UNSAFE COST 1000;

CREATE FUNCTION @extschema@.bm25_textarray_bm25query_score(
    text[], @extschema@.bm25query, internal, VARIADIC "any")
RETURNS float8
AS 'MODULE_PATHNAME', 'bm25_textarray_bm25query_score'
LANGUAGE C STABLE PARALLEL UNSAFE COST 1000;

-- INTERNAL-ONLY test scaffolds, declared and revoked exactly as in the
-- install script so an upgraded catalog matches a fresh one, as
-- test/scripts/upgrade_verify.sh checks.  Not a supported API.
CREATE FUNCTION @extschema@.bm25_test_force_legacy_dense_v9(
    index_name text)
    RETURNS integer
    AS 'MODULE_PATHNAME', 'tp_test_force_legacy_dense_v9'
    LANGUAGE C VOLATILE STRICT;

CREATE FUNCTION @extschema@.bm25_test_metapage_fields(
    index_name text,
    OUT version integer,
    OUT field_count integer,
    OUT legacy_dense boolean,
    OUT field_id integer,
    OUT input_type text,
    OUT text_config text,
    OUT populated_docs bigint,
    OUT total_tokens bigint)
    RETURNS SETOF record
    AS 'MODULE_PATHNAME', 'bm25_test_metapage_fields'
    LANGUAGE C STRICT STABLE;

CREATE FUNCTION @extschema@.bm25_test_score_fields(
    index_name text,
    clauses text,
    max_results integer DEFAULT 100,
    OUT rank integer,
    OUT doc_ctid tid,
    OUT score double precision)
    RETURNS SETOF record
    AS 'MODULE_PATHNAME', 'bm25_test_score_fields'
    LANGUAGE C STRICT VOLATILE;

CREATE FUNCTION @extschema@.bm25_test_score_fields_bmw(
    index_name text,
    clauses text,
    max_results integer DEFAULT 100,
    filters text DEFAULT '',
    OUT rank integer,
    OUT doc_ctid tid,
    OUT score double precision)
    RETURNS SETOF record
    AS 'MODULE_PATHNAME', 'bm25_test_score_fields_bmw'
    LANGUAGE C STRICT VOLATILE;

REVOKE EXECUTE ON FUNCTION
    @extschema@.bm25_test_force_legacy_dense_v9(text) FROM PUBLIC;
REVOKE EXECUTE ON FUNCTION
    @extschema@.bm25_test_metapage_fields(text) FROM PUBLIC;
REVOKE EXECUTE ON FUNCTION
    @extschema@.bm25_test_score_fields(text, text, integer) FROM PUBLIC;
REVOKE EXECUTE ON FUNCTION
    @extschema@.bm25_test_score_fields_bmw(text, text, integer, text)
    FROM PUBLIC;
