\pset format unaligned
\set VERBOSITY terse
SET client_min_messages = warning;
CREATE EXTENSION pg_textsearch;
CREATE EXTENSION injection_points;
CREATE EXTENSION pg_textsearch_test;
SET enable_seqscan = off;
SET default_text_search_config = 'pg_catalog.english';

CREATE FUNCTION pg_temp.plan_uses_index(query text, index_name text)
RETURNS boolean
LANGUAGE plpgsql
AS $$
DECLARE
    plan jsonb;
BEGIN
    EXECUTE 'EXPLAIN (FORMAT JSON, COSTS OFF) ' || query INTO plan;
    RETURN jsonb_path_exists(
        plan, '$.** ? (@."Index Name" == $idx)',
        jsonb_build_object('idx', index_name));
END
$$;

-- A named index rebinds by name when its built-in OID changes.
CREATE TEMP TABLE remap_named (id serial PRIMARY KEY, content text);
CREATE INDEX remap_named_idx ON remap_named USING bm25(content)
    WITH (text_config = 'english', compaction = 'off');
INSERT INTO remap_named (content) VALUES ('running fox'), ('walking dog');
SELECT id FROM remap_named
ORDER BY content <@> to_bm25query('run', 'remap_named_idx') LIMIT 1;
SELECT pg_textsearch_test_set_text_config(
    'remap_named_idx', 'basque', false);
SELECT id FROM remap_named
ORDER BY content <@> to_bm25query('run', 'remap_named_idx') LIMIT 1;
INSERT INTO remap_named (content) VALUES ('running bird');
SELECT id FROM (
    SELECT id FROM remap_named
    ORDER BY content <@> to_bm25query('run', 'remap_named_idx') LIMIT 10
) s ORDER BY id;
SELECT bm25_force_merge('remap_named_idx');
SELECT id FROM (
    SELECT id FROM remap_named
    ORDER BY content <@> to_bm25query('run', 'remap_named_idx') LIMIT 10
) s ORDER BY id;
DROP TABLE remap_named;

-- Both saved OIDs now point at the wrong analyzer. Resolve each key
-- independently for ranked, standalone, Boolean and newly inserted terms.
CREATE TEMP TABLE remap_fields (id int, title text, body text);
INSERT INTO remap_fields VALUES (1, 'running', 'autre'),
                                (2, 'chevaux', 'chevaux');
CREATE INDEX remap_fields_idx ON remap_fields USING bm25(
    title, body text_bm25_ops (text_config = 'pg_catalog.french'))
    WITH (text_config = 'english');
SELECT pg_textsearch_test_set_text_config('remap_fields_idx', 'basque', false);
SELECT id FROM remap_fields ORDER BY remap_fields <@> bm25_query(
    'remap_fields_idx', bm25_field('title', 'run')) LIMIT 1;
SELECT id FROM remap_fields ORDER BY remap_fields <@> bm25_query(
    'remap_fields_idx', bm25_field('body', 'cheval')) LIMIT 1;
SELECT remap_fields <@> bm25_query(
    'remap_fields_idx', bm25_field('body', 'cheval')) < 0 AS standalone_french
FROM remap_fields WHERE id = 2;
INSERT INTO remap_fields VALUES (3, 'other', 'chevaux');
SET default_text_search_config = 'pg_catalog.french';
SELECT pg_temp.plan_uses_index(
    $$SELECT id FROM remap_fields WHERE body @@ 'cheval'::tsquery$$,
    'remap_fields_idx') AS french_index;
SELECT id FROM remap_fields WHERE body @@ 'cheval'::tsquery ORDER BY id;
SET default_text_search_config = 'pg_catalog.english';
SELECT pg_temp.plan_uses_index(
    $$SELECT id FROM remap_fields WHERE body @@ 'cheval'::tsquery$$,
    'remap_fields_idx') AS english_index;
DROP TABLE remap_fields;

-- A legacy built-in OID is accepted only when its reloption still matches.
CREATE TEMP TABLE remap_legacy_match (id serial PRIMARY KEY, content text);
CREATE INDEX remap_legacy_match_idx ON remap_legacy_match USING bm25(content)
    WITH (text_config = 'English');
INSERT INTO remap_legacy_match (content) VALUES ('running fox');
SELECT pg_textsearch_test_set_text_config(
    'remap_legacy_match_idx', 'English', true);
SELECT id FROM remap_legacy_match
ORDER BY content <@> to_bm25query('run', 'remap_legacy_match_idx') LIMIT 1;
DROP TABLE remap_legacy_match;

-- A mismatched legacy built-in OID fails for ranked scans and writes.
CREATE TEMP TABLE remap_legacy_mismatch (id serial PRIMARY KEY, content text);
CREATE INDEX remap_legacy_mismatch_idx
    ON remap_legacy_mismatch USING bm25(content)
    WITH (text_config = 'english');
INSERT INTO remap_legacy_mismatch (content) VALUES ('running fox');
SELECT pg_temp.plan_uses_index(
    $$SELECT id FROM remap_legacy_mismatch
      WHERE content @@ to_tsquery('english', 'run')$$,
    'remap_legacy_mismatch_idx') AS uses_index_before_remap;
SELECT pg_textsearch_test_set_text_config(
    'remap_legacy_mismatch_idx', 'basque', true);
\set VERBOSITY default
SELECT id FROM remap_legacy_mismatch
ORDER BY content <@> to_bm25query('run', 'remap_legacy_mismatch_idx')
LIMIT 1;
INSERT INTO remap_legacy_mismatch (content) VALUES ('running bird');
\set VERBOSITY terse
SELECT pg_temp.plan_uses_index(
    $$SELECT id FROM remap_legacy_mismatch
      WHERE content @@ to_tsquery('english', 'run')$$,
    'remap_legacy_mismatch_idx') AS uses_index_after_remap;
SELECT count(*) FROM remap_legacy_mismatch
WHERE content @@ to_tsquery('english', 'run');
DROP TABLE remap_legacy_mismatch;

-- RESET removes the reloption needed to validate a legacy built-in OID.
CREATE TEMP TABLE remap_legacy_reset (id serial PRIMARY KEY, content text);
CREATE INDEX remap_legacy_reset_idx ON remap_legacy_reset USING bm25(content)
    WITH (text_config = 'english');
INSERT INTO remap_legacy_reset (content) VALUES ('running fox');
SELECT pg_textsearch_test_set_text_config(
    'remap_legacy_reset_idx', 'english', true);
ALTER INDEX remap_legacy_reset_idx RESET (text_config);
\set VERBOSITY default
SELECT id FROM remap_legacy_reset
ORDER BY content <@> to_bm25query('run', 'remap_legacy_reset_idx')
LIMIT 1;
\set VERBOSITY terse
ALTER INDEX remap_legacy_reset_idx SET (text_config = 'english');
REINDEX INDEX remap_legacy_reset_idx;
SELECT id FROM remap_legacy_reset
ORDER BY content <@> to_bm25query('run', 'remap_legacy_reset_idx')
LIMIT 1;
DROP TABLE remap_legacy_reset;

-- Named indexes also resolve their config during a pre-V5 VACUUM rebuild.
CREATE TEMP TABLE remap_vacuum_named (id serial PRIMARY KEY, content text);
CREATE INDEX remap_vacuum_named_idx ON remap_vacuum_named USING bm25(content)
    WITH (text_config = 'english', compaction = 'off');
INSERT INTO remap_vacuum_named (content)
VALUES ('running fox'), ('walking dog');
SELECT pg_textsearch_test_attach_legacy_segment(1);
SELECT bm25_spill_index('remap_vacuum_named_idx') > 0;
SELECT injection_points_detach('pg-textsearch-legacy-segment');
SELECT pg_textsearch_test_set_text_config(
    'remap_vacuum_named_idx', 'basque', false);
DELETE FROM remap_vacuum_named WHERE id = 1;
VACUUM remap_vacuum_named;
SELECT id FROM remap_vacuum_named
ORDER BY content <@> to_bm25query('walk', 'remap_vacuum_named_idx')
LIMIT 1;
DROP TABLE remap_vacuum_named;

-- A mismatched legacy OID makes VACUUM's pre-V5 rebuild fail closed.
CREATE TEMP TABLE remap_vacuum (id serial PRIMARY KEY, content text);
CREATE INDEX remap_vacuum_idx ON remap_vacuum USING bm25(content)
    WITH (text_config = 'english', compaction = 'off');
INSERT INTO remap_vacuum (content) VALUES ('running fox'), ('walking dog');
SELECT pg_textsearch_test_attach_legacy_segment(1);
SELECT bm25_spill_index('remap_vacuum_idx') > 0;
SELECT injection_points_detach('pg-textsearch-legacy-segment');
SELECT pg_textsearch_test_set_text_config('remap_vacuum_idx', 'basque', true);
DELETE FROM remap_vacuum WHERE id = 1;
\set VERBOSITY default
\set SHOW_CONTEXT never
VACUUM remap_vacuum;
\set SHOW_CONTEXT errors
\set VERBOSITY terse
DROP TABLE remap_vacuum;

-- Legacy custom OIDs survive reloption changes while the config exists.
CREATE SCHEMA remap_config;
CREATE TEXT SEARCH CONFIGURATION remap_config.english_cfg
    (COPY = pg_catalog.english);
CREATE TEMP TABLE remap_custom (id serial PRIMARY KEY, content text);
CREATE INDEX remap_custom_idx ON remap_custom USING bm25(content)
    WITH (text_config = 'remap_config.english_cfg');
INSERT INTO remap_custom (content) VALUES ('running fox');
SELECT pg_textsearch_test_set_text_config(
    'remap_custom_idx', 'remap_config.english_cfg', true);
ALTER INDEX remap_custom_idx SET (text_config = 'simple');
SELECT id FROM remap_custom
ORDER BY content <@> to_bm25query('running', 'remap_custom_idx') LIMIT 1;
DROP TABLE remap_custom;

-- A dropped custom config on a legacy index cannot be resolved.
CREATE TEMP TABLE remap_custom_dropped (id serial PRIMARY KEY, content text);
CREATE INDEX remap_custom_dropped_idx
    ON remap_custom_dropped USING bm25(content)
    WITH (text_config = 'remap_config.english_cfg');
INSERT INTO remap_custom_dropped (content) VALUES ('running fox');
SELECT pg_textsearch_test_set_text_config(
    'remap_custom_dropped_idx', 'remap_config.english_cfg', true);
DROP TEXT SEARCH CONFIGURATION remap_config.english_cfg;
\set VERBOSITY default
SELECT id FROM remap_custom_dropped
ORDER BY content <@> to_bm25query('run', 'remap_custom_dropped_idx')
LIMIT 1;
\set VERBOSITY terse
ALTER INDEX remap_custom_dropped_idx SET (text_config = 'english');
REINDEX INDEX remap_custom_dropped_idx;
SELECT id FROM remap_custom_dropped
ORDER BY content <@> to_bm25query('run', 'remap_custom_dropped_idx')
LIMIT 1;
DROP TABLE remap_custom_dropped;
DROP SCHEMA remap_config;

DROP EXTENSION pg_textsearch_test;
DROP EXTENSION injection_points;
DROP EXTENSION pg_textsearch CASCADE;
