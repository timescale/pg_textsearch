-- Scoring a table row: "row <@> bm25rowquery" searches the fields of the
-- named index.  The planner lowers it to a score on the index's own keys,
-- so every result here must equal the equivalent key-anchored query.
CREATE EXTENSION IF NOT EXISTS pg_textsearch;
SET client_min_messages = warning;

CREATE TABLE rs_articles (id int PRIMARY KEY, title text, body varchar);
INSERT INTO rs_articles VALUES
    (1, 'running shoes', 'marathon training ERR-1042 guide'),
    (2, 'cooking pasta', 'italian recipes'),
    (3, 'trail running', 'ERR-1042 appears in logs'),
    (4, 'ERR-1042', 'unrelated body text'),
    (5, 'gardening', NULL);
CREATE INDEX rs_articles_bm25 ON rs_articles USING bm25 (
    title text_bm25_ops (text_config = 'english'),
    body text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'english');

-- A field query has a distinct SQL type from a plain text query.
SELECT pg_typeof(bm25_query('rs_articles_bm25',
                            bm25_field('body', 'ERR-1042')))::text
       AS field_query_type;
SELECT pg_typeof(to_bm25query('ERR-1042', 'rs_articles_bm25'))::text
       AS text_query_type;
SELECT (bm25_query('rs_articles_bm25',
                   bm25_field('body', 'ERR-1042'))::text)::bm25query;
SELECT (bm25_query('rs_articles_bm25',
                   bm25_field('body', 'ERR-1042'))::text)::bm25rowquery
           = bm25_query('rs_articles_bm25',
                        bm25_field('body', 'ERR-1042'))
       AS row_query_text_roundtrip;
\set VERBOSITY terse
SELECT title <@> bm25_query('rs_articles_bm25',
                            bm25_field('body', 'ERR-1042'))
FROM rs_articles;
\set VERBOSITY default

SET enable_seqscan = off;

-- The row operand orders a BM25 index scan.
EXPLAIN (COSTS OFF)
SELECT a.id
FROM rs_articles AS a
ORDER BY a <@> bm25_query('rs_articles_bm25',
                          bm25_field('title', 'running', 2.0),
                          bm25_field('body', 'ERR-1042'))
LIMIT 10;

-- Positional and named constructors must give the same hits and scores.
SELECT * FROM (
    SELECT a.id,
           a <@> bm25_query(index_name => 'rs_articles_bm25',
               VARIADIC clauses => ARRAY[
                   bm25_field('title', 'running', 2.0),
                   bm25_field('body', 'ERR-1042')]) AS score
    FROM rs_articles AS a
    ORDER BY score
    LIMIT 10) AS ranked
ORDER BY score, id;
SELECT * FROM (
    SELECT a.id,
           a <@> bm25_query('rs_articles_bm25',
                                bm25_field('title', 'running', 2.0),
                                bm25_field('body', 'ERR-1042')) AS score
    FROM rs_articles AS a
    ORDER BY score
    LIMIT 10) AS ranked
ORDER BY score, id;

-- An unaliased table name is a row reference too.
SELECT id FROM (
    SELECT id, rs_articles <@> bm25_query('rs_articles_bm25',
                                          bm25_field('body', 'ERR-1042')) AS score
    FROM rs_articles
    ORDER BY score
    LIMIT 3) AS ranked
ORDER BY score, id;

-- Outside ORDER BY, a single clause scores the field it names.
SELECT id,
       round((a <@> bm25_query('rs_articles_bm25',
                               bm25_field('body', 'ERR-1042')))::numeric, 4) AS row_score,
       round((a <@> bm25_query(index_name => 'rs_articles_bm25',
           VARIADIC clauses => ARRAY[bm25_field(query_text => 'ERR-1042',
               field_name => 'body')]))::numeric, 4) AS field_score
FROM rs_articles AS a
ORDER BY id;

-- A heap sort ranks the same field.
SET enable_seqscan = on;
SET enable_indexscan = off;
SELECT id,
       round((a <@> bm25_query('rs_articles_bm25',
                               bm25_field('body', 'ERR-1042')))::numeric, 4) AS score
FROM rs_articles AS a
ORDER BY a <@> bm25_query('rs_articles_bm25', bm25_field('body', 'ERR-1042')), id;

-- The same score in a predicate stays standalone: NULL, not ranked zero.
CREATE TABLE rs_null (id int PRIMARY KEY, title text, body text);
INSERT INTO rs_null VALUES (1, NULL, 'running');
CREATE INDEX rs_null_idx ON rs_null USING bm25 (title, body)
    WITH (text_config = 'english');
SELECT a.id, a <@> bm25_query('rs_null_idx',
                              bm25_field('title', 'running')) AS score
FROM rs_null a JOIN (VALUES (1)) x(id) ON a.id = x.id AND
    (a <@> bm25_query('rs_null_idx', bm25_field('title', 'running'))) IS NULL
WHERE (a <@> bm25_query('rs_null_idx', bm25_field('title', 'running'))) IS NULL
ORDER BY score DESC \gset
\echo NULL title: :id :score
-- A NULL first key must not hide an unsupported multi-clause score.
SELECT bm25_query('rs_null_idx', bm25_field('body', 'run'),
                  bm25_field('title', 'run'))::text AS clauses \gset
SELECT a.id FROM rs_null a ORDER BY a <@> :'clauses'::bm25rowquery;
SELECT a <@> :'clauses'::bm25rowquery FROM rs_null a;
UPDATE rs_null AS a SET id = id RETURNING a <@> :'clauses'::bm25rowquery;
-- Check the score only when the conflict or MERGE action actually runs.
INSERT INTO rs_null AS a VALUES (2, NULL, 'new')
ON CONFLICT (id) DO UPDATE SET body = (a <@> :'clauses'::bm25rowquery)::text;
INSERT INTO rs_null AS a VALUES (1, NULL, 'changed')
ON CONFLICT (id) DO UPDATE SET body = (a <@> :'clauses'::bm25rowquery)::text;
INSERT INTO rs_null AS a VALUES (1, NULL, 'changed')
ON CONFLICT (id) DO UPDATE SET body = EXCLUDED.body
WHERE (a <@> :'clauses'::bm25rowquery) IS NULL;
MERGE INTO rs_null a USING (VALUES (1)) s(id) ON a.id = s.id
WHEN MATCHED THEN UPDATE SET body = (a <@> :'clauses'::bm25rowquery)::text;
-- A constant expression has no source column for the non-strict scorer.
CREATE INDEX rs_null_expr ON rs_null
    USING bm25 ((lower(NULL::text)), title, body)
    WITH (text_config = 'english');
UPDATE rs_null a SET body = 'changed'
WHERE (a <@> bm25_query('rs_null_expr', bm25_field('title', 'run'),
                        bm25_field('body', 'run'))) IS NULL;
-- Core must not fold the ranked literal to NULL before checking its clauses.
SELECT bm25_query('rs_null_expr', bm25_field('lower', 'run'))::text AS first,
       bm25_query('rs_null_expr', bm25_field('title', 'run'),
                  bm25_field('body', 'run'))::text AS multi \gset
SELECT a.id FROM rs_null a ORDER BY a <@> :'multi'::bm25rowquery FOR UPDATE;
SELECT a <@> :'first'::bm25rowquery AS score
FROM rs_null a GROUP BY a.id ORDER BY score DESC LIMIT 1 \gset
\echo Ranked constant NULL: :score
-- An evaluated constructor must still resolve the requested field name.
UPDATE rs_null a SET body = 'changed'
WHERE (a <@> bm25_query('rs_null_expr', bm25_field('missing', a.body))) IS NULL;
SELECT string_agg(body, ',' ORDER BY id) AS bodies FROM rs_null \gset
\echo Unchanged bodies: :bodies
DROP TABLE rs_null;
RESET enable_indexscan;
SET enable_seqscan = off;

-- Untyped queries need their index named.
SELECT id FROM rs_articles AS a
ORDER BY title <@> to_bm25query('running', 'rs_articles_bm25')
LIMIT 2;

-- Generic plans keep the literal index name visible to the planner.
SET plan_cache_mode = force_generic_plan;
PREPARE rs_ranked(text) AS
SELECT id FROM rs_articles AS a
ORDER BY a <@> bm25_query('rs_articles_bm25',
                          bm25_field('title', $1, 2.0),
                          bm25_field('body', $1))
LIMIT 3;
EXECUTE rs_ranked('running');
EXECUTE rs_ranked('ERR-1042');
DEALLOCATE rs_ranked;
RESET plan_cache_mode;

-- Opaque ordered row queries are safe with exactly one eligible index.
CREATE TEMP TABLE rs_stored_query(q bm25rowquery);
INSERT INTO rs_stored_query VALUES
    (bm25_query('rs_articles_bm25', bm25_field('body', 'ERR-1042')));
SET plan_cache_mode = force_generic_plan;
PREPARE rs_opaque(bm25rowquery) AS
SELECT id FROM rs_articles AS a ORDER BY a <@> $1 LIMIT 3;
EXECUTE rs_opaque(
    bm25_query('rs_articles_bm25', bm25_field('body', 'ERR-1042')));
SELECT id FROM rs_articles AS a
ORDER BY a <@> (SELECT q FROM rs_stored_query) LIMIT 3;
PREPARE rs_opaque_score(bm25rowquery) AS
SELECT a <@> $1 FROM rs_articles AS a;
EXECUTE rs_opaque_score(
    bm25_query('rs_articles_bm25', bm25_field('body', 'ERR-1042')));
DEALLOCATE rs_opaque_score;
DEALLOCATE rs_opaque;

-- A generic query must not guess when two indexes can serve the row.
CREATE INDEX rs_articles_bm25_second ON rs_articles USING bm25 (body)
    WITH (text_config = 'english');
PREPARE rs_ambiguous(bm25rowquery) AS
SELECT id FROM rs_articles AS a ORDER BY a <@> $1 LIMIT 3;
EXECUTE rs_ambiguous(
    bm25_query('rs_articles_bm25', bm25_field('body', 'ERR-1042')));
DEALLOCATE rs_ambiguous;
SELECT id FROM rs_articles a ORDER BY a <@> bm25_query(
    index_name => 'rs_articles_bm25',
    VARIADIC clauses => ARRAY[bm25_field('title', 'gardening')])
LIMIT 1 \gset
\echo Named index: :id
DROP INDEX rs_articles_bm25_second;

-- A uniquely selected index must still reject a query for another index.
CREATE TABLE rs_mismatch_docs (content text);
CREATE INDEX rs_mismatch_bm25 ON rs_mismatch_docs USING bm25 (content)
    WITH (text_config = 'english');
PREPARE rs_mismatch(bm25rowquery) AS
SELECT id FROM rs_articles AS a ORDER BY a <@> $1 LIMIT 3;
\set VERBOSITY terse
EXECUTE rs_mismatch(
    bm25_query('rs_mismatch_bm25', bm25_field('content', 'running')));
\set VERBOSITY default
DEALLOCATE rs_mismatch;
DROP TABLE rs_mismatch_docs;
RESET plan_cache_mode;
DROP TABLE rs_stored_query;

-- A view stores the row form, and its definition parses again.
CREATE VIEW rs_view AS
SELECT id, a <@> bm25_query('rs_articles_bm25',
                            bm25_field('title', 'running')) AS score
FROM rs_articles AS a
ORDER BY score
LIMIT 3;
SELECT pg_get_viewdef('rs_view');
DO $$
BEGIN
    EXECUTE 'CREATE VIEW rs_view_copy AS ' || pg_get_viewdef('rs_view');
END
$$;
SELECT * FROM rs_view_copy ORDER BY score, id;

-- Nested queries bind each row to its own table.
SELECT (SELECT max(x.id)
        FROM (SELECT b.id FROM rs_articles AS b
              ORDER BY title <@> to_bm25query('running', 'rs_articles_bm25')
              LIMIT 2) AS x);
SELECT o.id, x.id
FROM (VALUES (1)) AS o(id),
     LATERAL (SELECT a.id FROM rs_articles AS a
              ORDER BY title <@> to_bm25query('running', 'rs_articles_bm25')
              LIMIT 1) AS x;

-- Partitioned tables, expression keys and text[] keys.
CREATE TABLE rs_parts (id int, cat int, title text, body text)
    PARTITION BY LIST (cat);
CREATE TABLE rs_parts1 PARTITION OF rs_parts FOR VALUES IN (1);
CREATE TABLE rs_parts2 PARTITION OF rs_parts FOR VALUES IN (2);
INSERT INTO rs_parts VALUES
    (1, 1, 'running fast', 'x'),
    (2, 2, 'running slow', 'running'),
    (3, 1, 'swim', 'y');
CREATE INDEX rs_parts_bm25 ON rs_parts USING bm25 (title, body)
    WITH (text_config = 'english');
SELECT id, p <@> bm25_query('rs_parts_bm25',
                            bm25_field('title', 'running'),
                            bm25_field('body', 'running')) AS score
FROM rs_parts AS p
ORDER BY score
LIMIT 5;

CREATE TABLE rs_exprs (id int, doc jsonb, tags text[]);
INSERT INTO rs_exprs VALUES
    (1, '{"t": "running"}', '{a,running}'),
    (2, '{"t": "walking"}', '{running,running}');
CREATE INDEX rs_exprs_bm25 ON rs_exprs USING bm25 ((doc->>'t'), tags)
    WITH (text_config = 'english');
SELECT id, e <@> bm25_query('rs_exprs_bm25',
                            bm25_field('expr', 'running'),
                            bm25_field('tags', 'running')) AS score
FROM rs_exprs AS e
ORDER BY score
LIMIT 5;
SELECT id,
       round((e <@> bm25_query('rs_exprs_bm25',
                               bm25_field('tags', 'running')))::numeric, 4) AS row_score,
       round((e <@> bm25_query('rs_exprs_bm25',
           bm25_field(field_name => 'tags',
                      query_text => 'running')))::numeric, 4) AS field_score
FROM rs_exprs AS e
ORDER BY id;

-- An expression key has no column number. A heap sort must still check
-- that the run-time value names the index chosen for this row.
SET plan_cache_mode = force_generic_plan;
RESET enable_seqscan;
SET enable_indexscan = off;
PREPARE rs_expr_rank(bm25rowquery) AS
SELECT id FROM rs_exprs AS e ORDER BY e <@> $1 LIMIT 1;
EXECUTE rs_expr_rank(
    bm25_query('rs_exprs_bm25', bm25_field('expr', 'running'))) \gset
\echo Expression match: :id
EXECUTE rs_expr_rank(
    bm25_query('rs_articles_bm25', bm25_field('title', 'running')));
DEALLOCATE rs_expr_rank;
RESET enable_indexscan;
SET enable_seqscan = off;
RESET plan_cache_mode;

-- A partition or inheritance child is scored through its parent's index,
-- like the child's key column.
SELECT id, p <@> bm25_query('rs_parts_bm25',
                            bm25_field('title', 'running'),
                            bm25_field('body', 'running')) AS score
FROM rs_parts2 AS p
ORDER BY score
LIMIT 5;
SELECT id, p <@> bm25_query('rs_parts_bm25',
                                bm25_field('title', 'running'),
                                bm25_field('body', 'running')) AS score
FROM rs_parts2 AS p
ORDER BY score
LIMIT 5;
CREATE TABLE rs_parent (id int, title text);
CREATE TABLE rs_child (extra int, title text, id int);
ALTER TABLE rs_child INHERIT rs_parent;
INSERT INTO rs_child VALUES (0, 'running', 7);
CREATE INDEX rs_parent_bm25 ON rs_parent USING bm25 (title)
    WITH (text_config = 'english');
CREATE INDEX rs_child_bm25 ON rs_child USING bm25 (title)
    WITH (text_config = 'english');
-- rs_child numbers its columns differently from rs_parent.
SELECT id, round((c <@> bm25_query('rs_parent_bm25',
                                   bm25_field('title', 'running')))::numeric, 4)
FROM rs_child AS c;
SELECT id, round((title <@> to_bm25query('running', 'rs_parent_bm25'))::numeric, 4)
FROM rs_child AS c;

-- A generic row query keeps its field binding when the parent index is
-- recreated. A missing field must not silently change the query's meaning.
CREATE TABLE rs_rparent (id int, title text, body text);
CREATE TABLE rs_rchild () INHERITS (rs_rparent);
INSERT INTO rs_rchild VALUES (1, 'apple', 'banana');
CREATE INDEX rs_rchild_title_bm25 ON rs_rchild USING bm25 (title)
    WITH (text_config = 'english');
CREATE INDEX rs_rchild_body_bm25 ON rs_rchild USING bm25 (body)
    WITH (text_config = 'english');
CREATE INDEX rs_rparent_bm25 ON rs_rparent USING bm25 (title)
    WITH (text_config = 'english');
SET plan_cache_mode = force_generic_plan;
PREPARE rs_replan AS
SELECT id, round((c <@> bm25_query('rs_rparent_bm25',
                                   bm25_field('title', 'banana')))::numeric, 4)
FROM rs_rchild AS c;
EXECUTE rs_replan;
DROP INDEX rs_rparent_bm25;
CREATE INDEX rs_rparent_bm25 ON rs_rparent USING bm25 (body)
    WITH (text_config = 'english');
EXECUTE rs_replan;
DEALLOCATE rs_replan;
RESET plan_cache_mode;

-- Lowering binds the index name, so a same-named index created earlier in
-- search_path cannot disagree with a cached plan's key.
CREATE SCHEMA rs_s0;
CREATE SCHEMA rs_s1;
CREATE TABLE rs_s1.pa (a text);
CREATE TABLE rs_s0.pb (b text);
CREATE TABLE rs_s1.kid () INHERITS (rs_s1.pa, rs_s0.pb);
INSERT INTO rs_s1.kid VALUES ('apple', 'banana');
CREATE INDEX kid_a ON rs_s1.kid USING bm25 (a) WITH (text_config = 'english');
CREATE INDEX kid_b ON rs_s1.kid USING bm25 (b) WITH (text_config = 'english');
CREATE INDEX same_idx ON rs_s1.pa USING bm25 (a) WITH (text_config = 'english');
SET search_path = rs_s0, rs_s1, public;
SET plan_cache_mode = force_generic_plan;
PREPARE rs_shadow AS
SELECT round((k <@> bm25_query('same_idx', bm25_field('a', 'apple')))::numeric, 4)
FROM kid AS k;
PREPARE rs_shadow_ranked AS
SELECT count(*) FROM (
    SELECT 1 FROM kid AS k
    ORDER BY k <@> bm25_query('same_idx', bm25_field('a', 'apple'))
    LIMIT 5) AS ranked;
EXECUTE rs_shadow;
EXECUTE rs_shadow_ranked;
CREATE INDEX same_idx ON rs_s0.pb USING bm25 (b) WITH (text_config = 'english');
EXECUTE rs_shadow;
EXECUTE rs_shadow_ranked;
DEALLOCATE rs_shadow;
DEALLOCATE rs_shadow_ranked;
RESET plan_cache_mode;
RESET search_path;
DROP SCHEMA rs_s0, rs_s1 CASCADE;

-- A parent index over its whole row cannot be mapped onto a child's row.
CREATE FUNCTION rs_row_text(r rs_rparent) RETURNS text
LANGUAGE plpgsql IMMUTABLE AS $$ BEGIN RETURN r.title || ' ' || r.body; END $$;
CREATE INDEX rs_rparent_row_bm25 ON rs_rparent USING bm25 (rs_row_text(rs_rparent))
    WITH (text_config = 'english');
SELECT c <@> bm25_query('rs_rparent_row_bm25',
                        bm25_field('rs_row_text', 'apple'))
FROM rs_rchild AS c;

-- Outside ORDER BY, a field name must be a constant.  A row score whose
-- field is unknown, or names no field, is checked only if the query
-- reaches it.
SELECT id,
       round((a <@> bm25_query('rs_articles_bm25',
                               bm25_field('bo' || 'dy', 'ERR-1042')))::numeric, 4) AS score
FROM rs_articles AS a
ORDER BY id;
SELECT CASE WHEN false
            THEN a <@> bm25_query('rs_articles_bm25', bm25_field(1 / 0 || '', 'x'))
            ELSE 0 END
FROM rs_articles AS a
WHERE id = 1;
SELECT CASE WHEN false
            THEN a <@> bm25_query('rs_articles_bm25', bm25_field('nope', 'x'))
            ELSE 0 END
FROM rs_articles AS a
WHERE id = 1;
SELECT id,
       round((a <@> 'pg_textsearch.query.v3:public.rs_articles_bm25:{body:1:ERR-1042}'::bm25rowquery)::numeric, 4) AS score
FROM rs_articles AS a
ORDER BY id;
PREPARE rs_field(text) AS
SELECT a <@> bm25_query('rs_articles_bm25', bm25_field($1, 'ERR-1042'))
FROM rs_articles AS a;
EXECUTE rs_field('body');
DEALLOCATE rs_field;
PREPARE rs_ranked_field(text) AS
SELECT id FROM rs_articles AS a
ORDER BY a <@> bm25_query('rs_articles_bm25', bm25_field($1, 'ERR-1042'))
LIMIT 3;
EXECUTE rs_ranked_field('body');
DEALLOCATE rs_ranked_field;

-- RETURNING OLD and NEW (PostgreSQL 18+) score their own versions of the
-- row. Only the old body matches.
DO $$
DECLARE
    old_score float8;
    new_score float8;
BEGIN
    IF current_setting('server_version_num')::int < 180000 THEN
        RETURN;
    END IF;
    EXECUTE $query$
        UPDATE rs_articles SET body = 'nothing relevant' WHERE id = 1
        RETURNING old <@> bm25_query('rs_articles_bm25',
                                     bm25_field('body', 'ERR-1042')),
                  new <@> bm25_query('rs_articles_bm25',
                                     bm25_field('body', 'ERR-1042'))
    $query$ INTO old_score, new_score;
    IF old_score IS NULL OR old_score >= 0 OR new_score IS DISTINCT FROM 0 THEN
        RAISE EXCEPTION 'RETURNING scored the wrong row: old %, new %',
            old_score, new_score;
    END IF;
    RAISE EXCEPTION USING ERRCODE = 'P0004', MESSAGE = 'rollback';
EXCEPTION WHEN assert_failure THEN
    NULL;
END $$;

-- An unreferenced WITH query is neither planned nor lowered.
WITH unused AS (
    SELECT a <@> bm25_query('rs_missing_index', bm25_field('title', 'x'))
    FROM rs_articles AS a)
SELECT 1;

-- The row operand must be a row of the named index's table.
SELECT id FROM rs_articles AS a ORDER BY a <@> 'running' LIMIT 1;
\set VERBOSITY terse
SELECT id FROM rs_articles AS a
ORDER BY a <@> to_bm25query('running') LIMIT 1;
\set VERBOSITY default
SELECT id FROM (SELECT * FROM rs_articles) AS s
ORDER BY s <@> bm25_query('rs_articles_bm25', bm25_field('title', 'running'))
LIMIT 1;
SELECT id FROM rs_articles AS a
ORDER BY ROW(1, 'x') <@>
         bm25_query('rs_articles_bm25', bm25_field('title', 'running'))
LIMIT 1;
SELECT id FROM rs_exprs AS e
ORDER BY e <@> bm25_query('rs_articles_bm25', bm25_field('title', 'running'))
LIMIT 1;
SELECT id FROM rs_articles AS a
ORDER BY a <@> bm25_query('rs_articles' || '_bm25',
                          bm25_field('title', 'running')) LIMIT 1;

-- A row score inside an inlined SQL function body is not lowered.
CREATE FUNCTION rs_inlined(a rs_articles) RETURNS float8
LANGUAGE sql AS $$ SELECT a <@> bm25_query('rs_articles_bm25',
                                            bm25_field('title', 'running')) $$;
SELECT rs_inlined(a) FROM rs_articles AS a WHERE id = 1;

-- Scoring the row reads the row, so it needs SELECT on every column.
CREATE ROLE rs_column_reader;
GRANT SELECT (id, title) ON rs_articles TO rs_column_reader;
SET ROLE rs_column_reader;
SELECT id FROM rs_articles AS a
ORDER BY a <@> bm25_query('rs_articles_bm25', bm25_field('title', 'running'))
LIMIT 2;
RESET ROLE;

-- A first key that is not plain text, or that the index collates
-- differently, still ranks through an ordered index scan.
CREATE DOMAIN rs_text AS text;
CREATE TABLE rs_keys (id int, v varchar(40), d rs_text, c text, body text);
INSERT INTO rs_keys VALUES
    (1, 'running fast', 'running fast', 'running fast', 'quiet'),
    (2, 'walking', 'walking', 'walking', 'running');
CREATE INDEX rs_keys_v ON rs_keys USING bm25 (v, body)
    WITH (text_config = 'english');
CREATE INDEX rs_keys_d ON rs_keys USING bm25 (d, body)
    WITH (text_config = 'english');
CREATE INDEX rs_keys_c ON rs_keys USING bm25 (c COLLATE "C", body)
    WITH (text_config = 'english');
EXPLAIN (COSTS OFF)
SELECT id FROM rs_keys AS k
ORDER BY k <@> bm25_query('rs_keys_v', bm25_field('v', 'running'),
                          bm25_field('body', 'running'))
LIMIT 2;
SELECT id FROM rs_keys AS k
ORDER BY k <@> bm25_query('rs_keys_v', bm25_field('v', 'running'),
                          bm25_field('body', 'running')), id
LIMIT 2;
EXPLAIN (COSTS OFF)
SELECT id FROM rs_keys AS k
ORDER BY k <@> bm25_query('rs_keys_d', bm25_field('d', 'running'),
                          bm25_field('body', 'running'))
LIMIT 2;
EXPLAIN (COSTS OFF)
SELECT id FROM rs_keys AS k
ORDER BY k <@> bm25_query('rs_keys_c', bm25_field('c', 'running'),
                          bm25_field('body', 'running'))
LIMIT 2;

-- A stored query that outlives its index reports the missing index.
CREATE VIEW rs_stale AS
SELECT id, k <@> 'pg_textsearch.query.v3:public.rs_keys_v:{body:1:running}'::bm25rowquery AS s
FROM rs_keys AS k;
DROP INDEX rs_keys_v;
SELECT * FROM rs_stale;
DROP VIEW rs_stale;
DROP TABLE rs_keys;
DROP DOMAIN rs_text;

RESET enable_seqscan;
DROP VIEW rs_view_copy, rs_view;
DROP FUNCTION rs_inlined(rs_articles);
REVOKE ALL ON rs_articles FROM rs_column_reader;
DROP ROLE rs_column_reader;
DROP INDEX rs_rparent_row_bm25;
DROP FUNCTION rs_row_text(rs_rparent);
DROP TABLE rs_articles, rs_parts, rs_exprs, rs_child, rs_parent,
    rs_rchild, rs_rparent;
DROP EXTENSION pg_textsearch CASCADE;
