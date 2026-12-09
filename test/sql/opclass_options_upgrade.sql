-- Executable check for the operator-class options registration that
-- multi-field (per-key analyzer) indexes depend on.
--
-- PostgreSQL resolves per-key opclass options through the access
-- method's amoptsprocnum support function (number 10). The install
-- script registers it inside CREATE OPERATOR CLASS. An installation
-- that reaches this version through ALTER EXTENSION ... UPDATE runs
-- only the upgrade scripts, so the same registration has to exist
-- there too.
--
-- A true 1.6.0 -> 1.7.0-dev update cannot run from the source tree
-- (no 1.6.0 base script and no 1.6.0 binary), so this models the
-- pre-upgrade state exactly: an operator class built WITHOUT support
-- function 10, which is what a 1.6.0 installation's bm25 opclass is.
-- test/scripts/upgrade_sql_source.sh pins that the statement applied
-- below is the one the upgrade script actually ships, uncommented.
--
-- Two probe classes are used rather than one, because a backend
-- caches an operator class's support procedures on first lookup: the
-- class that must FAIL is never repaired, and the class that must
-- SUCCEED is repaired before anything looks it up.

CREATE EXTENSION IF NOT EXISTS pg_textsearch;

CREATE TABLE opt_upg_docs (id integer PRIMARY KEY, title text,
                           body text);

-- Pre-upgrade shape: every member EXCEPT support function 10.
CREATE OPERATOR CLASS probe_stale_ops FOR TYPE text USING bm25 AS
    OPERATOR 1 pg_catalog.@@ (text, pg_catalog.tsquery),
    OPERATOR 1 <@> (text, bm25query) FOR ORDER BY float_ops,
    FUNCTION 8 (text, bm25query)
        bm25_text_bm25query_score(text, bm25query);

CREATE OPERATOR CLASS probe_upgraded_ops FOR TYPE text USING bm25 AS
    OPERATOR 1 pg_catalog.@@ (text, pg_catalog.tsquery),
    OPERATOR 1 <@> (text, bm25query) FOR ORDER BY float_ops,
    FUNCTION 8 (text, bm25query)
        bm25_text_bm25query_score(text, bm25query);

-- Support function 10 per family: the two probes, plus the shipped
-- families, which must carry it whether the installation was created
-- fresh or upgraded.
CREATE TEMP VIEW opt_upg_amproc10 AS
SELECT opfname || ' amproc 10 entries: ' || count(p.oid) AS entries
FROM pg_opfamily f
LEFT JOIN pg_amproc p
       ON p.amprocfamily = f.oid AND p.amprocnum = 10
WHERE f.opfmethod = (SELECT oid FROM pg_am WHERE amname = 'bm25')
  AND f.opfname IN ('probe_stale_ops', 'probe_upgraded_ops',
                    'text_bm25_ops', 'text_array_bm25_ops')
GROUP BY opfname
ORDER BY opfname;

\a
\t

SELECT * FROM opt_upg_amproc10;

\t
\a

-- Without support function 10 a per-key analyzer is rejected.
CREATE INDEX opt_upg_stale_idx ON opt_upg_docs USING bm25 (
    title probe_stale_ops (text_config = 'english'),
    body  text_bm25_ops   (text_config = 'simple'));

-- This is exactly what sql/pg_textsearch--1.6.0--1.7.0-dev.sql
-- applies to each shipped family, with the family name changed.
ALTER OPERATOR FAMILY probe_upgraded_ops USING bm25
    ADD FUNCTION 10 (text) tp_opclass_options(internal);

\a
\t

SELECT * FROM opt_upg_amproc10;

\t
\a

-- The repaired class builds the same index, with a different
-- analyzer per key.
CREATE INDEX opt_upg_idx ON opt_upg_docs USING bm25 (
    title probe_upgraded_ops (text_config = 'english'),
    body  text_bm25_ops      (text_config = 'simple'));

INSERT INTO opt_upg_docs VALUES (1, 'alpha running', 'bravo running');

\a
\t

-- Distinct per-key analyzers actually reached durable storage.
SELECT field_id || ':' || input_type || ':' || text_config
FROM bm25_test_metapage_fields('opt_upg_idx')
ORDER BY field_id;

-- 'running' stems to 'run' under english (key 0) but not under
-- simple (key 1), so the two keys are demonstrably analyzed apart.
SELECT 'key0 english stem: ' || count(*)
FROM bm25_test_score_fields_bmw('opt_upg_idx', '0:1.0:run', 10);
SELECT 'key1 simple stem: ' || count(*)
FROM bm25_test_score_fields_bmw('opt_upg_idx', '1:1.0:run', 10);
SELECT 'key1 simple literal: ' || count(*)
FROM bm25_test_score_fields_bmw('opt_upg_idx', '1:1.0:running', 10);

\t
\a

-- =========================================================================
-- The weighted multi-field query surface must survive an upgrade too
--
-- bm25field, bm25_field and bm25_query are new in 1.7.0-dev and are
-- the only way to build a weighted multi-field bm25query.  An upgraded
-- installation runs only the upgrade scripts,
-- so it gets this surface solely from
-- sql/pg_textsearch--1.6.0--1.7.0-dev.sql; without it the bm25query
-- type exists but no weighted value can be constructed.
--
-- As above, the pre-upgrade state is modelled rather than reached: the
-- statements below are the ones that script ships, in the order it
-- ships them, replayed into a probe schema.  The only edit is
-- MODULE_PATHNAME, which the extension machinery expands and a plain
-- SQL file has to spell out.  test/scripts/upgrade_sql_source.sh pins
-- that these are the shipped statements, uncommented, in dependency
-- order, and identical to the install script's.
-- =========================================================================

CREATE SCHEMA probe_upg;
SET search_path = probe_upg, public;

CREATE TYPE bm25field AS (
    position integer,
    query_text text,
    weight double precision
);

CREATE FUNCTION bm25_field(
    field_position integer,
    query_text text,
    weight anycompatible DEFAULT 1.0
)
RETURNS bm25field
AS '$libdir/pg_textsearch', 'bm25_field'
LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION bm25_query(index_name text, VARIADIC clauses bm25field[])
RETURNS bm25query
AS '$libdir/pg_textsearch', 'bm25_query'
LANGUAGE C IMMUTABLE PARALLEL SAFE;

INSERT INTO opt_upg_docs VALUES
    (2, 'alpha walking', 'bravo running'),
    (3, 'running running', 'charlie quiet');

SET enable_seqscan = off;

-- The replayed surface produces a typed value, the default weight and
-- the one-based field positions included.
\a
\t

SELECT 'typed value: ' || bm25_query('opt_upg_idx',
                                     bm25_field(1, 'running', 3.0),
                                     bm25_field(2, 'bravo'))::text;

\t
\a

-- ... and that value drives a weighted, field-aware ranked index scan.
EXPLAIN (COSTS OFF)
SELECT id
FROM opt_upg_docs
ORDER BY title <@> bm25_query('opt_upg_idx',
                              bm25_field(1, 'running', 3.0),
                              bm25_field(2, 'bravo'))
LIMIT 3;

\a
\t

-- The scan the upgraded surface drives ranks exactly like the internal
-- field-aware scorer asked for the same weights.  The oracle spec is
-- zero-based and takes already-analyzed lexemes, so key 0's english
-- 'running' is spelled 'run' there; the public constructor is
-- one-based and analyzes each clause with its own key's text_config.
WITH public_scan AS (
    SELECT row_number() OVER () AS rank, id
    FROM (
        SELECT id
        FROM opt_upg_docs
        ORDER BY title <@> bm25_query('opt_upg_idx',
                                      bm25_field(1, 'running', 3.0),
                                      bm25_field(2, 'bravo'))
        LIMIT 3
    ) s
), oracle AS (
    SELECT o.rank, d.id
    FROM bm25_test_score_fields_bmw('opt_upg_idx',
                                    '0:3:run;1:1:bravo', 3) o
    JOIN opt_upg_docs d ON d.ctid = o.doc_ctid
)
SELECT 'upgraded weighted ranking matches oracle: ' ||
       ((SELECT string_agg(rank || ':' || id, ',' ORDER BY rank)
         FROM public_scan) =
        (SELECT string_agg(rank || ':' || id, ',' ORDER BY rank)
         FROM oracle))::text ||
       ' order=' || (SELECT string_agg(rank || ':' || id, ',' ORDER BY rank)
                     FROM public_scan);

\t
\a

RESET enable_seqscan;
DROP FUNCTION bm25_query(text, bm25field[]);
DROP FUNCTION bm25_field(integer, text, anycompatible);
DROP TYPE bm25field;
RESET search_path;
DROP SCHEMA probe_upg;

DROP INDEX opt_upg_idx;
DROP OPERATOR CLASS probe_stale_ops USING bm25;
DROP OPERATOR CLASS probe_upgraded_ops USING bm25;
DROP TABLE opt_upg_docs;
-- Every regression file leaves the database without the extension, so
-- the next test's CREATE EXTENSION does not emit a NOTICE.
DROP EXTENSION pg_textsearch CASCADE;
