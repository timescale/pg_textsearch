-- Field-aware weighted BM25 scoring.
--
-- The exhaustive scorer is the correctness oracle for multi-field
-- ranking: it visits every posting of every ranked field instead of
-- pruning with block-max bounds, so it can be compared against an
-- independent SQL reference implementation.  The internal scaffold
-- bm25_test_score_fields() drives the scorer directly with
-- (field, weight, terms) clauses using zero-based field ordinals.
-- The public row-query surface -- bm25_query(index,
-- bm25_field(field_name, text, weight), ...) naming the index's columns --
-- is covered at the end of this file and compared against that oracle across
-- the memtable, spill and merge lifecycle stages.

CREATE EXTENSION IF NOT EXISTS pg_textsearch;

-- A BM25 scan cannot answer two independent distance orderings.
CREATE TABLE mf_two_orders(id int, title text, body text);
INSERT INTO mf_two_orders VALUES (1, 'alpha', 'other'), (2, 'other', 'beta');
CREATE INDEX mf_two_orders_idx ON mf_two_orders USING bm25(title, body)
WITH (text_config = 'simple');
SET enable_seqscan = off;
DO $$
DECLARE
    plan text := '';
    line text;
    top_id int;
BEGIN
    FOR line IN EXPLAIN (COSTS OFF)
        SELECT id FROM mf_two_orders
        ORDER BY mf_two_orders <@> bm25_query('mf_two_orders_idx',
                                      bm25_field('title', 'alpha')),
                 mf_two_orders <@> bm25_query('mf_two_orders_idx',
                                      bm25_field('body', 'beta'))
        LIMIT 1
    LOOP
        plan := plan || line;
    END LOOP;
    IF plan LIKE '%Index Scan%' THEN
        RAISE EXCEPTION 'unexpected multi-key index scan: %', plan;
    END IF;
    SELECT id INTO top_id FROM mf_two_orders
    ORDER BY mf_two_orders <@> bm25_query('mf_two_orders_idx',
                                  bm25_field('title', 'alpha')),
             mf_two_orders <@> bm25_query('mf_two_orders_idx',
                                  bm25_field('body', 'beta'))
    LIMIT 1;
    IF top_id IS DISTINCT FROM 1 THEN
        RAISE EXCEPTION 'wrong multi-key top row: %', top_id;
    END IF;
END $$;
RESET enable_seqscan;

-- A prepared constructor resolves the current index, while an already
-- stored query still names the original index after a rename.
CREATE TEMP TABLE mf_saved(q bm25rowquery);
PREPARE mf_save AS INSERT INTO mf_saved
    VALUES (bm25_query('mf_two_orders_idx', bm25_field('body', 'beta')));
-- A prepared score must follow the name even with no table scan.
PREPARE mf_score AS SELECT (v <@> to_bm25query('beta',
    'mf_two_orders_idx')) IS NOT NULL AS scored FROM (VALUES ('beta')) t(v);
EXECUTE mf_save;
EXECUTE mf_score \gset
\echo Scored: :scored
-- A new index earlier on the same search path does not invalidate the old
-- index. Use a different table so the old table stays unchanged too.
CREATE SCHEMA mf_early;
CREATE TABLE mf_early.docs(title text);
SET search_path = mf_early, public;
EXECUTE mf_score \gset
CREATE INDEX mf_two_orders_idx ON mf_early.docs USING bm25(title)
WITH (text_config = 'simple');
EXECUTE mf_score;
RESET search_path;
DROP TABLE mf_early.docs;
DROP SCHEMA mf_early;
ALTER INDEX mf_two_orders_idx RENAME TO mf_original_idx;
CREATE INDEX mf_two_orders_idx ON mf_two_orders USING bm25(title, body)
WITH (text_config = 'simple');
EXECUTE mf_save;
EXECUTE mf_score;
SELECT count(*) AS saved, bool_and(q::text LIKE '%mf_original_idx:%') AS old
FROM mf_saved \gset
\echo Saved queries: :saved original index: :old
DEALLOCATE mf_save;
DEALLOCATE mf_score;
-- Custom planning must not resolve the name in an unused CASE arm.
PREPARE mf_optional(boolean, text) AS
    SELECT CASE WHEN $1 THEN v <@> to_bm25query('beta', $2)
                ELSE 7 END AS fallback FROM (VALUES ('beta')) t(v);
SET plan_cache_mode = force_custom_plan;
EXECUTE mf_optional(false, 'mf_missing') \gset
\echo Unused score: :fallback
SET plan_cache_mode = force_generic_plan;
EXECUTE mf_optional(false, 'mf_missing') \gset
\echo Unused score: :fallback
RESET plan_cache_mode;
DEALLOCATE mf_optional;
DROP TABLE mf_saved;
DROP TABLE mf_two_orders;

-- Inlining must not turn a scalar text score into a row ranking, or hide
-- the ORDER BY inside a table function.
CREATE TABLE mf_fn_docs(id int, title text, body text);
INSERT INTO mf_fn_docs VALUES
    (1, 'other', 'needle needle needle'), (2, 'needle', 'needle'),
    (3, 'other', 'hay');
CREATE INDEX mf_fn_idx ON mf_fn_docs USING bm25(title, body)
WITH (text_config = 'simple');
CREATE FUNCTION mf_fn_score(t text, q bm25query) RETURNS float8
LANGUAGE sql STABLE RETURN t <@> q;
CREATE FUNCTION mf_fn_rank(term text DEFAULT 'needle')
RETURNS TABLE(id int, score float8) LANGUAGE sql STABLE AS $$
    SELECT d.id, d.title <@> to_bm25query(term, 'mf_fn_idx')
    FROM mf_fn_docs d ORDER BY 2 LIMIT 1
$$;
CREATE FUNCTION mf_fn_outer() RETURNS TABLE(id int, score float8)
LANGUAGE sql STABLE BEGIN ATOMIC SELECT * FROM mf_fn_rank(); END;
SET enable_indexscan = off;
SELECT id, round(score::numeric, 6) AS s FROM mf_fn_rank() \gset
\echo Function heap: :id :s
SELECT id FROM mf_fn_outer() \gset
\echo Nested function: :id
DROP FUNCTION mf_fn_outer();
-- Adding a row estimator must not change the winning document.
CREATE FUNCTION mf_fn_ids(ids int[]) RETURNS SETOF int
LANGUAGE sql STABLE SUPPORT pg_catalog.array_unnest_support AS $$
    SELECT d.id FROM mf_fn_docs d WHERE d.id = ANY(ids)
    ORDER BY d.title <@> to_bm25query('needle', 'mf_fn_idx')
    LIMIT 1
$$;
SELECT * FROM mf_fn_ids(ARRAY[1, 2]) AS f(winner) \gset
\echo Function with support: :winner
DROP FUNCTION mf_fn_ids(int[]);
CREATE VIEW mf_fn_view AS SELECT d.id,
    d.title <@> to_bm25query('needle', 'mf_fn_idx') AS score
    FROM mf_fn_docs d ORDER BY 2 LIMIT 1;
CREATE FUNCTION mf_fn_view_rank() RETURNS SETOF mf_fn_view
LANGUAGE sql STABLE AS $$ SELECT * FROM mf_fn_view $$;
SELECT id FROM mf_fn_view_rank() \gset
\echo Function view: :id
DROP FUNCTION mf_fn_view_rank();
DROP VIEW mf_fn_view;
-- Folding the dead volatile argument makes the function inlinable.
SELECT id FROM mf_fn_rank(CASE WHEN false THEN random()::text
                              ELSE 'needle' END) \gset
\echo Folded argument: :id
SELECT id, mf_fn_score(title, to_bm25query('needle', 'mf_fn_idx')) AS s
FROM mf_fn_docs ORDER BY s LIMIT 1 \gset
\echo Scalar heap: :id
SELECT id, mf_fn_score(title, to_bm25query('needle', 'mf_fn_idx')) AS scalar
FROM mf_fn_docs
ORDER BY title <@> to_bm25query('needle', 'mf_fn_idx')
LIMIT 1 \gset
\echo Mixed heap: :id :scalar
RESET enable_indexscan;
SET enable_seqscan = off;
SELECT id, round(score::numeric, 6) AS s FROM mf_fn_rank(term => 'needle') \gset
\echo Function index: :id :s
SELECT id, mf_fn_score(title, to_bm25query('needle', 'mf_fn_idx')) AS s
FROM mf_fn_docs ORDER BY s LIMIT 1 \gset
\echo Scalar ordered: :id
SELECT id, mf_fn_score(title, to_bm25query('needle', 'mf_fn_idx')) AS scalar
FROM mf_fn_docs
ORDER BY title <@> to_bm25query('needle', 'mf_fn_idx')
LIMIT 1 \gset
\echo Mixed index: :id :scalar
-- A replacement without its own ORDER BY returns scalar scores.
PREPARE mf_fn_call AS SELECT id FROM mf_fn_rank() ORDER BY score LIMIT 1;
EXECUTE mf_fn_call \gset
\echo Ranked function: :id
CREATE OR REPLACE FUNCTION mf_fn_rank(term text DEFAULT 'needle')
RETURNS TABLE(id int, score float8) LANGUAGE sql STABLE
BEGIN ATOMIC
    SELECT d.id, d.title <@> to_bm25query(term, 'mf_fn_idx')
    FROM mf_fn_docs d;
END;
EXECUTE mf_fn_call \gset
\echo Scalar function result: :id
DEALLOCATE mf_fn_call;
RESET enable_seqscan;
-- An unused argument must stay unevaluated even inside a score.
SELECT EXISTS (SELECT (SELECT id FROM mf_fn_rank((1/0)::text))) AS val \gset
\echo Discarded score: :val
-- A function sorting a numeric argument cannot change the supplied value.
CREATE FUNCTION mf_pass(s float8) RETURNS SETOF float8 LANGUAGE sql STABLE
AS $$ SELECT s ORDER BY 1 LIMIT 1 $$;
SELECT f.s AS passed FROM mf_fn_docs d CROSS JOIN LATERAL mf_pass(
    d <@> bm25_query('mf_fn_idx', bm25_field('body', 'needle'))
) f(s) WHERE d.id = 1 \gset
\echo Score argument: :passed
CREATE OR REPLACE FUNCTION mf_pass(s float8) RETURNS SETOF float8
LANGUAGE sql STABLE BEGIN ATOMIC SELECT s ORDER BY 1 LIMIT 1; END;
SELECT f.s AS passed FROM mf_fn_docs d CROSS JOIN LATERAL mf_pass(
    d <@> bm25_query('mf_fn_idx', bm25_field('body', 'needle'))
) f(s) WHERE d.id = 1 \gset
\echo SQL-standard argument: :passed
-- PostgreSQL discards these targets before considering function arguments.
SELECT EXISTS (SELECT (SELECT * FROM mf_pass(1/0))) AS val \gset
\echo Discarded target: :val
WITH a AS (SELECT * FROM mf_pass(1/0)), b AS (SELECT * FROM a)
SELECT 42 AS val \gset
\echo Unused CTE chain: :val
SELECT * FROM mf_pass(1/0);
DROP FUNCTION mf_pass(float8);
-- Only the integer invocation needs a valid function body.
CREATE FUNCTION mf_add(v anyelement) RETURNS SETOF int LANGUAGE sql IMMUTABLE
AS $$ SELECT v + 1 $$;
SELECT EXISTS (SELECT (SELECT * FROM mf_add('unused'::text))) AS ok, val
FROM mf_add(1) AS f(val) \gset
\echo Active signature: :ok :val
-- Constant folding runs a nested executor, not the outer inliner.
CREATE FUNCTION mf_eval(i int) RETURNS int LANGUAGE sql IMMUTABLE AS $$
    SELECT v FROM mf_add(i) WITH ORDINALITY AS f(v, n) LIMIT 1
$$;
SELECT mf_eval(3) AS n,
       EXISTS (SELECT (SELECT * FROM mf_add('ignored'::text))) AS ok \gset
\echo Nested executor: :n :ok
DROP FUNCTION mf_eval(int);
-- The smallint call stays inside the separately planned ranking.
CREATE FUNCTION mf_fn_inner() RETURNS SETOF float8 LANGUAGE sql STABLE AS $$
    SELECT title <@> to_bm25query('needle', 'mf_fn_idx')
    FROM mf_fn_docs, mf_add(1::smallint) ORDER BY 1 LIMIT 1
$$;
DO $$
DECLARE line text;
BEGIN
    FOR line IN EXPLAIN (COSTS OFF) SELECT * FROM mf_fn_inner(), mf_add(1)
    LOOP
        IF line LIKE '%Function Scan on mf_add%' THEN
            RAISE EXCEPTION 'inner signature prevented caller inlining';
        END IF;
    END LOOP;
END $$;
DROP FUNCTION mf_fn_inner();
DROP FUNCTION mf_add(anyelement);
DROP FUNCTION mf_fn_rank(text), mf_fn_score(text, bm25query);
CREATE FUNCTION mf_unused() RETURNS SETOF int LANGUAGE sql STABLE
AS $$ SELECT id FROM mf_fn_docs $$;
DROP TABLE mf_fn_docs;
SELECT EXISTS (SELECT (SELECT * FROM mf_unused())) AS val \gset
\echo Unused function body: :val
-- The dead arm must not cause the function body to be planned.
SELECT CASE WHEN false THEN (SELECT * FROM mf_unused() LIMIT 1)
            ELSE 7 END AS val \gset
\echo Unused function: :val
DROP FUNCTION mf_unused();

\set ECHO none
\i test/sql/validation.sql
\set ECHO all

SET pg_textsearch.memtable_pages_threshold = 0;

\a
\t

CREATE TABLE mf_rank_docs (
    id integer PRIMARY KEY,
    title text,
    body text
);

-- Two ordinals over two analyzers.  Field 0 stems ('running' -> 'run')
-- and drops stopwords; field 1 keeps the surface form.
CREATE INDEX mf_rank_idx ON mf_rank_docs USING bm25 (
    title text_bm25_ops (text_config = 'english'),
    body  text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'english', k1 = 1.2, b = 0.75, compaction = 'off');

INSERT INTO mf_rank_docs VALUES
    (1, 'alpha beta gamma', 'alpha'),
    (2, 'alpha',            'alpha alpha beta'),
    (3, 'the',              'alpha'),
    (4, NULL,               'beta'),
    (5, 'running shared',   'running shared'),
    (6, 'delta',            NULL),
    (7, '',                 ''),
    (8, NULL,               NULL);

-- Sparse per-field averages: field 0 counts only the four documents that
-- produced a title token, so the stopword-only, empty and NULL titles do
-- not drag the average length down.  Every heap row is still one
-- document.
SELECT 'documents ' || bm25_test_chain_source('mf_rank_idx', 'documents');
SELECT 'field0 ' || bm25_test_chain_source('mf_rank_idx', 'field:0');
SELECT 'field1 ' || bm25_test_chain_source('mf_rank_idx', 'field:1');

-- The same lexeme carries independent per-field document frequencies.
SELECT 'df0-alpha ' || bm25_test_chain_source('mf_rank_idx', 'term:0:alpha');
SELECT 'df1-alpha ' || bm25_test_chain_source('mf_rank_idx', 'term:1:alpha');

-- ...so the same lexeme scores the same document differently per field.
SELECT 'independent-idf ' ||
       (ROUND(t.score::numeric, 6) <> ROUND(b.score::numeric, 6))::text
FROM (SELECT o.score
      FROM bm25_test_score_fields('mf_rank_idx', '0:1:alpha', 10) o
      JOIN mf_rank_docs d ON d.ctid = o.doc_ctid
      WHERE d.id = 2) t,
     (SELECT o.score
      FROM bm25_test_score_fields('mf_rank_idx', '1:1:alpha', 10) o
      JOIN mf_rank_docs d ON d.ctid = o.doc_ctid
      WHERE d.id = 2) b;

-- Field 0 analyzes with 'english' and field 1 with 'simple', so the
-- stemmed and the surface lexeme each only exist in their own field.
SELECT 'stemmed-title ' ||
       (SELECT count(*)
        FROM bm25_test_score_fields('mf_rank_idx', '0:1:run', 10));
SELECT 'surface-title ' ||
       (SELECT count(*)
        FROM bm25_test_score_fields('mf_rank_idx', '0:1:running', 10));
SELECT 'stemmed-body ' ||
       (SELECT count(*)
        FROM bm25_test_score_fields('mf_rank_idx', '1:1:run', 10));
SELECT 'surface-body ' ||
       (SELECT count(*)
        FROM bm25_test_score_fields('mf_rank_idx', '1:1:running', 10));

-- Weights.  A zero weight keeps the clause's postings as candidates but
-- contributes exactly zero; fractional, unit and larger weights scale the
-- clause contribution linearly.
SELECT 'weight-zero ' || total || ':' || zeros
FROM (
    SELECT count(*) AS total,
           count(*) FILTER (WHERE score = 0) AS zeros
    FROM bm25_test_score_fields('mf_rank_idx', '0:0:alpha', 10)
) AS z;

SELECT 'weight-half ' ||
       bool_and(ROUND(half.score::numeric, 6) =
                ROUND((0.5 * one.score)::numeric, 6))::text
FROM bm25_test_score_fields('mf_rank_idx', '0:0.5:alpha', 10) half
JOIN bm25_test_score_fields('mf_rank_idx', '0:1:alpha', 10) one USING (rank);

SELECT 'weight-three ' ||
       bool_and(ROUND(three.score::numeric, 6) =
                ROUND((3 * one.score)::numeric, 6))::text
FROM bm25_test_score_fields('mf_rank_idx', '0:3:alpha', 10) three
JOIN bm25_test_score_fields('mf_rank_idx', '0:1:alpha', 10) one USING (rank);

-- The scaffold validates weights as bm25_field() does: -0 scores +0, and a
-- negative or non-finite weight raises bm25_field()'s error.
SELECT 'weight-negzero ' || string_agg(score::text, ',')
FROM bm25_test_score_fields('mf_rank_idx', '0:-0:alpha', 10);
\set VERBOSITY terse
SELECT * FROM bm25_test_score_fields('mf_rank_idx', '0:-1:alpha', 10);
SELECT * FROM bm25_test_score_fields('mf_rank_idx', '0:NaN:alpha', 10);
SELECT * FROM bm25_test_score_fields('mf_rank_idx', '0:-Infinity:alpha', 10);
SELECT bm25_field('title', 'alpha', -1);
\set VERBOSITY default

-- Candidates are the union of the ranked fields' postings: 'delta' only
-- occurs in a title and 'beta' only in these bodies.
SELECT 'union-candidates ' ||
       string_agg(d.id::text, ',' ORDER BY d.id)
FROM bm25_test_score_fields('mf_rank_idx', '0:1:delta;1:1:beta', 10) o
JOIN mf_rank_docs d ON d.ctid = o.doc_ctid;

-- A document with no body at all contributes exactly zero for the body
-- clause, so its two-clause score equals its title-only score.
SELECT 'missing-field-zero ' ||
       (ROUND(two.score::numeric, 6) = ROUND(one.score::numeric, 6))::text
FROM (SELECT o.score
      FROM bm25_test_score_fields(
               'mf_rank_idx', '0:1:delta;1:1:beta', 10) o
      JOIN mf_rank_docs d ON d.ctid = o.doc_ctid
      WHERE d.id = 6) two,
     (SELECT o.score
      FROM bm25_test_score_fields('mf_rank_idx', '0:1:delta', 10) o
      JOIN mf_rank_docs d ON d.ctid = o.doc_ctid
      WHERE d.id = 6) one;

-- Results are ordered (score DESC, CTID ASC) and hold one entry per
-- document even when several clauses match the same document.
SELECT 'ordering ' || string_agg(o.rank || '=' || d.id, ',' ORDER BY o.rank)
FROM bm25_test_score_fields('mf_rank_idx', '0:2:alpha;1:1:alpha beta', 20) o
JOIN mf_rank_docs d ON d.ctid = o.doc_ctid;

-- The oracle must agree with the SQL reference in every storage state.
-- Memtable only, cache disabled.
SET pg_textsearch.memtable_cache_enabled = off;
SELECT 'chain-reference ' || validate_multi_field_bm25(
    'mf_rank_idx', 'mf_rank_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:2.5:alpha;1:1:alpha beta', 1.2, 0.75, 20)::text;

-- Memtable only, in-memory cache enabled.
SET pg_textsearch.memtable_cache_enabled = on;
SELECT 'cache-reference ' || validate_multi_field_bm25(
    'mf_rank_idx', 'mf_rank_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:2.5:alpha;1:1:alpha beta', 1.2, 0.75, 20)::text;

-- One immutable segment, empty memtable.
SELECT 'spilled ' || (bm25_spill_index('mf_rank_idx') > 0)::text;
SELECT 'metapage ' || field_id || ':' || populated_docs || ':' ||
       total_tokens
FROM bm25_test_metapage_fields('mf_rank_idx')
ORDER BY field_id;
SELECT 'segment-reference ' || validate_multi_field_bm25(
    'mf_rank_idx', 'mf_rank_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:2.5:alpha;1:1:alpha beta', 1.2, 0.75, 20)::text;

-- Segment plus a live memtable.
INSERT INTO mf_rank_docs VALUES
    (9,  'alpha delta',    'alpha beta'),
    (10, 'shared',         'beta');
SELECT 'mixed-reference ' || validate_multi_field_bm25(
    'mf_rank_idx', 'mf_rank_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:2.5:alpha;1:1:alpha beta', 1.2, 0.75, 20)::text;

-- Two immutable segments.
SELECT 'spilled-again ' || (bm25_spill_index('mf_rank_idx') > 0)::text;
SELECT 'two-segment-reference ' || validate_multi_field_bm25(
    'mf_rank_idx', 'mf_rank_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:2.5:alpha;1:1:alpha beta', 1.2, 0.75, 20)::text;

-- One merged segment.
SELECT bm25_force_merge('mf_rank_idx');
SELECT 'merged-segments ' ||
       (SELECT sum(c) FROM unnest(bm25_level_counts('mf_rank_idx')) c);
SELECT 'merged-metapage ' || field_id || ':' || populated_docs || ':' ||
       total_tokens
FROM bm25_test_metapage_fields('mf_rank_idx')
ORDER BY field_id;
SELECT 'merged-reference ' || validate_multi_field_bm25(
    'mf_rank_idx', 'mf_rank_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:2.5:alpha;1:1:alpha beta', 1.2, 0.75, 20)::text;

-- A zero weight and a field with no matching term at all are still
-- reference-exact after the merge.
SELECT 'merged-zero-weight-reference ' || validate_multi_field_bm25(
    'mf_rank_idx', 'mf_rank_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:0:alpha;1:2:beta absent', 1.2, 0.75, 20)::text;

-- Field identity is the key ordinal, so an unknown ordinal is rejected.
SELECT * FROM bm25_test_score_fields('mf_rank_idx', '2:1:alpha', 10);

DROP TABLE mf_rank_docs CASCADE;

-- Duplicate key ordinals over one column keep independent statistics,
-- because durable field identity is the zero-based key ordinal, not the
-- column.
CREATE TABLE mf_dup_docs (
    id integer PRIMARY KEY,
    content text
);

CREATE INDEX mf_dup_idx ON mf_dup_docs USING bm25 (
    content text_bm25_ops (text_config = 'english'),
    content text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'english', k1 = 1.2, b = 0.75, compaction = 'off');

INSERT INTO mf_dup_docs VALUES
    (1, 'the running dogs'),
    (2, 'running');

SELECT 'dup-field0 ' || bm25_test_chain_source('mf_dup_idx', 'field:0');
SELECT 'dup-field1 ' || bm25_test_chain_source('mf_dup_idx', 'field:1');
SELECT 'dup-the-0 ' || bm25_test_chain_source('mf_dup_idx', 'term:0:the');
SELECT 'dup-the-1 ' || bm25_test_chain_source('mf_dup_idx', 'term:1:the');
SELECT 'dup-reference ' || validate_multi_field_bm25(
    'mf_dup_idx', 'mf_dup_docs',
    ARRAY['content', 'content'], ARRAY['english', 'simple'],
    '0:1:run;1:1.5:running the', 1.2, 0.75, 20)::text;

-- The reference comparison must fail closed.  A clause whose terms match
-- nothing leaves the oracle and the reference both empty, which must not
-- report success.
SELECT 'dup-no-candidate-fails-closed ' || validate_multi_field_bm25(
    'mf_dup_idx', 'mf_dup_docs',
    ARRAY['content', 'content'], ARRAY['english', 'simple'],
    '0:1:nosuchlexeme', 1.2, 0.75, 20)::text;

SELECT 'dup-spilled ' || (bm25_spill_index('mf_dup_idx') > 0)::text;
SELECT 'dup-metapage ' || field_id || ':' || populated_docs || ':' ||
       total_tokens
FROM bm25_test_metapage_fields('mf_dup_idx')
ORDER BY field_id;
SELECT 'dup-segment-reference ' || validate_multi_field_bm25(
    'mf_dup_idx', 'mf_dup_docs',
    ARRAY['content', 'content'], ARRAY['english', 'simple'],
    '0:1:run;1:1.5:running the', 1.2, 0.75, 20)::text;

DROP TABLE mf_dup_docs CASCADE;

-- Statistic modes.  A one-key index normalizes lengths with the dense
-- scalar totals every release before multi-field indexes used: empty and
-- stopword-only documents count toward the average.  A multi-key index
-- keeps sparse per-field counters, so a stopword-only first key does not
-- shorten that field's average.  A one-key v10 index therefore scores
-- exactly like one pinned to the legacy v9 layout, the same first-key
-- corpus under a two-key index scores differently, and every index scan
-- agrees with the oracle.
CREATE TABLE mf_sparse_docs (
    id integer PRIMARY KEY,
    content text,
    extra text
);

CREATE TABLE mf_dense_docs (
    id integer PRIMARY KEY,
    content text
);

CREATE TABLE mf_legacy_docs (
    id integer PRIMARY KEY,
    content text
);

CREATE INDEX mf_sparse_idx ON mf_sparse_docs USING bm25 (
    content text_bm25_ops (text_config = 'english'),
    extra   text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'english', k1 = 1.2, b = 0.75, compaction = 'off');

CREATE INDEX mf_dense_idx ON mf_dense_docs USING bm25 (
    content text_bm25_ops (text_config = 'english')
) WITH (text_config = 'english', k1 = 1.2, b = 0.75, compaction = 'off');

CREATE INDEX mf_legacy_idx ON mf_legacy_docs USING bm25 (
    content text_bm25_ops (text_config = 'english')
) WITH (text_config = 'english', k1 = 1.2, b = 0.75, compaction = 'off');

SELECT 'forced-legacy ' || bm25_test_force_legacy_dense_v9('mf_legacy_idx');

INSERT INTO mf_sparse_docs VALUES
    (1, 'hello world', 'x'), (2, 'the', 'x'), (3, 'hello', 'x');
INSERT INTO mf_dense_docs SELECT id, content FROM mf_sparse_docs;
INSERT INTO mf_legacy_docs SELECT id, content FROM mf_sparse_docs;

SELECT 'sparse-stats ' || bm25_test_chain_source('mf_sparse_idx', 'field:0');
SELECT 'legacy-stats ' || bm25_test_chain_source('mf_legacy_idx', 'field:0');

WITH doc3 AS (
    SELECT 'sparse' AS mode, o.score
    FROM bm25_test_score_fields('mf_sparse_idx', '0:1:hello', 10) o
    JOIN mf_sparse_docs r ON r.ctid = o.doc_ctid
    WHERE r.id = 3
    UNION ALL
    SELECT 'dense', o.score
    FROM bm25_test_score_fields('mf_dense_idx', '0:1:hello', 10) o
    JOIN mf_dense_docs r ON r.ctid = o.doc_ctid
    WHERE r.id = 3
    UNION ALL
    SELECT 'legacy', o.score
    FROM bm25_test_score_fields('mf_legacy_idx', '0:1:hello', 10) o
    JOIN mf_legacy_docs r ON r.ctid = o.doc_ctid
    WHERE r.id = 3
)
SELECT 'one-key-equals-legacy ' ||
       ((SELECT score FROM doc3 WHERE mode = 'dense') =
        (SELECT score FROM doc3 WHERE mode = 'legacy'))::text,
       'two-key-is-sparse ' ||
       ((SELECT score FROM doc3 WHERE mode = 'sparse') <>
        (SELECT score FROM doc3 WHERE mode = 'dense'))::text;

SET enable_seqscan = off;
SELECT 'sparse-index-scan ' || validate_field_oracle_vs_index(
    'mf_sparse_docs', 'content', 'mf_sparse_idx', 'hello', 'english', 10)
    ::text;
SELECT 'dense-index-scan ' || validate_field_oracle_vs_index(
    'mf_dense_docs', 'content', 'mf_dense_idx', 'hello', 'english', 10)
    ::text;
SELECT 'legacy-index-scan ' || validate_field_oracle_vs_index(
    'mf_legacy_docs', 'content', 'mf_legacy_idx', 'hello', 'english', 10)
    ::text;

-- The index-scan comparison must fail closed too: a term no document
-- carries leaves both sides empty and must not report success.
SELECT 'index-scan-no-match-fails-closed ' ||
       validate_field_oracle_vs_index(
           'mf_sparse_docs', 'content', 'mf_sparse_idx',
           'nosuchlexeme', 'english', 10)::text;

-- A query that analyzes to no lexeme at all is a test-authoring error and
-- must raise rather than pass vacuously.
SELECT validate_field_oracle_vs_index(
    'mf_sparse_docs', 'content', 'mf_sparse_idx', 'the', 'english', 10);
RESET enable_seqscan;

DROP TABLE mf_sparse_docs CASCADE;
DROP TABLE mf_dense_docs CASCADE;
DROP TABLE mf_legacy_docs CASCADE;

-- Over the corpus ('x', '') the pre-multi-field release scores 'x' at
-- -0.491911: the empty document halves the average length.  Legacy and
-- bm25_field('content', ...) queries on a one-key index must both reproduce that
-- score through index and heap plans, in the memtable, after a spill,
-- after REINDEX, and after a parallel build of the same corpus shape.
CREATE TABLE mf_base_dense (id int, content text);
CREATE INDEX mf_base_dense_idx ON mf_base_dense
USING bm25 (content) WITH (text_config = 'simple');
INSERT INTO mf_base_dense VALUES (1, 'x'), (2, '');

CREATE FUNCTION mf_base_dense_scores(p_stage text, p_table text,
                                     p_index text)
RETURNS text LANGUAGE plpgsql AS $fn$
DECLARE
    v_plan  text;
    v_query text;
    v_operand text;
    v_score float8;
    v_out   text := p_stage;
BEGIN
    FOREACH v_plan IN ARRAY ARRAY['index', 'heap'] LOOP
        PERFORM set_config('enable_seqscan', (v_plan = 'heap')::text, true);
        PERFORM set_config('enable_indexscan', (v_plan = 'index')::text,
                           true);
        v_out := v_out || ' ' || v_plan;
        FOREACH v_query IN ARRAY ARRAY[
            format('to_bm25query(%L, %L)', 'x', p_index),
            format('bm25_query(%L, bm25_field(''content'', %L))', p_index, 'x')]
        LOOP
            v_operand := CASE
                WHEN v_query LIKE 'bm25_query(%' THEN quote_ident(p_table)
                ELSE 'content'
            END;
            EXECUTE format('SELECT %s <@> %s FROM %I '
                           'ORDER BY %s <@> %s LIMIT 1',
                           v_operand, v_query, p_table, v_operand, v_query)
                INTO v_score;
            v_out := v_out || ' ' || round(v_score::numeric, 6);
        END LOOP;
    END LOOP;
    RETURN v_out;
END $fn$;

SELECT mf_base_dense_scores('memtable', 'mf_base_dense', 'mf_base_dense_idx');
SELECT bm25_spill_index('mf_base_dense_idx') IS NOT NULL AS spilled;
SELECT mf_base_dense_scores('spilled', 'mf_base_dense', 'mf_base_dense_idx');
REINDEX INDEX mf_base_dense_idx;
SELECT mf_base_dense_scores('reindex', 'mf_base_dense', 'mf_base_dense_idx');

-- 100000 rows split evenly keep both IDF and the dense average at the
-- two-row values; the launch notice proves the build ran in parallel.
CREATE TABLE mf_base_dense_par (id int, content text);
INSERT INTO mf_base_dense_par
SELECT i, CASE WHEN i % 2 = 0 THEN 'x' ELSE '' END
FROM generate_series(1, 100000) AS i;
ANALYZE mf_base_dense_par;
ALTER TABLE mf_base_dense_par SET (parallel_workers = 2);
SET max_parallel_maintenance_workers = 2;
SET min_parallel_table_scan_size = 0;
SET maintenance_work_mem = '256MB';
CREATE INDEX mf_base_dense_par_idx ON mf_base_dense_par
USING bm25 (content) WITH (text_config = 'simple');
RESET maintenance_work_mem;
RESET min_parallel_table_scan_size;
RESET max_parallel_maintenance_workers;
SELECT mf_base_dense_scores('parallel', 'mf_base_dense_par',
                            'mf_base_dense_par_idx');

DROP FUNCTION mf_base_dense_scores(text, text, text);
DROP TABLE mf_base_dense CASCADE;
DROP TABLE mf_base_dense_par CASCADE;

-- A fixed v9 fixture compared against the pre-feature binary. Each document
-- permutes the same six term frequencies: rounding after every float4
-- addition distinguishes near-ties that a final cast of a float8 sum loses.
CREATE TABLE mf_legacy_rounding (id int, content text);
CREATE INDEX mf_legacy_rounding_idx ON mf_legacy_rounding
USING bm25(content) WITH (text_config='simple');
SELECT bm25_test_force_legacy_dense_v9('mf_legacy_rounding_idx');
INSERT INTO mf_legacy_rounding
SELECT row_number() OVER (ORDER BY a,b,c,d,e,f),
       repeat('alpha ',a) || repeat('beta ',b) || repeat('gamma ',c) ||
       repeat('delta ',d) || repeat('epsilon ',e) || repeat('zeta ',f)
FROM generate_series(1,6) a, generate_series(1,6) b,
     generate_series(1,6) c, generate_series(1,6) d,
     generate_series(1,6) e, generate_series(1,6) f
WHERE cardinality(ARRAY(SELECT DISTINCT x FROM
                       unnest(ARRAY[a,b,c,d,e,f]) x)) = 6;

CREATE FUNCTION legacy_rounding_top() RETURNS int[] LANGUAGE sql AS $$
    SELECT array_agg(id) FROM (
        SELECT id FROM mf_legacy_rounding
        ORDER BY content <@> to_bm25query(
            'alpha beta gamma delta epsilon zeta', 'mf_legacy_rounding_idx')
        LIMIT 7
    ) q;
$$;
SET enable_seqscan = off;
SELECT legacy_rounding_top() = ARRAY[27,29,34,36,42,48,78]
       AS legacy_float4_memtable_selection;
SELECT bm25_spill_index('mf_legacy_rounding_idx') IS NOT NULL AS spilled;
SELECT legacy_rounding_top() = ARRAY[27,29,34,36,42,48,78]
       AS legacy_float4_segment_selection;
RESET enable_seqscan;
DROP FUNCTION legacy_rounding_top();
DROP TABLE mf_legacy_rounding;

-- A single parameterized typed scan must release decoded query allocations
-- on rescan, with and without a field-bound Boolean key. Count scoring passes
-- so a materialized or memoized result cannot make the memory check vacuous.
CREATE TEMP TABLE mf_rescan_docs (id int, title text, body text);
INSERT INTO mf_rescan_docs VALUES
    (1,'alpha beta','alpha'), (2,'alpha beta','alpha');
CREATE INDEX mf_rescan_idx ON mf_rescan_docs USING bm25(title,body)
WITH(text_config='simple');
CREATE FUNCTION pg_temp.mf_scan_bytes() RETURNS bigint
LANGUAGE sql VOLATILE AS $$
    SELECT sum(total_bytes)::bigint FROM pg_backend_memory_contexts
    WHERE name LIKE 'Tapir%';
$$;
CREATE FUNCTION pg_temp.mf_rescan_check(n int, filtered boolean)
RETURNS boolean LANGUAGE plpgsql AS $$
DECLARE
    matches boolean;
    growth bigint;
    rows_seen bigint;
BEGIN
    PERFORM bm25_debug_scoring_passes(true);
    EXECUTE format($query$
        SELECT count(*), bool_and(r.id = 1 + g %% 2),
               max(pg_temp.mf_scan_bytes()) - min(pg_temp.mf_scan_bytes())
        FROM generate_series(1,%s) g,
        LATERAL (
            SELECT id FROM mf_rescan_docs WHERE id >= 1 + g %% 2 %s
            ORDER BY mf_rescan_docs <@> bm25_query('mf_rescan_idx',
                bm25_field('title','alpha beta'), bm25_field('body','alpha'))
            LIMIT 1
        ) r
    $query$, n, CASE WHEN filtered
                    THEN 'AND body @@ ''alpha''::tsquery' ELSE '' END)
    INTO rows_seen, matches, growth;
    RETURN rows_seen = n AND matches AND growth < 65536
           AND bm25_debug_scoring_passes(false) = n;
END;
$$;
SET default_text_search_config = 'simple';
SET enable_seqscan = off;
SET enable_memoize = off;
SELECT pg_temp.mf_rescan_check(1000,false) AS rescan_1k_unfiltered;
SELECT pg_temp.mf_rescan_check(10000,false) AS rescan_10k_unfiltered;
SELECT pg_temp.mf_rescan_check(1000,true) AS rescan_1k_boolean;
SELECT pg_temp.mf_rescan_check(10000,true) AS rescan_10k_boolean;
RESET enable_memoize;
RESET enable_seqscan;
RESET default_text_search_config;
DROP TABLE mf_rescan_docs;
DROP FUNCTION pg_temp.mf_rescan_check(int,boolean);
DROP FUNCTION pg_temp.mf_scan_bytes();

-- A typed ordering checks its fields' privileges once per scan, not on every
-- rescan, so a LATERAL ranking over partitions must not grow the executor's
-- own memory with each outer row.
CREATE TABLE mf_rescan_parts (id int, part int, title text, body text)
    PARTITION BY LIST (part);
DO $$
BEGIN
    FOR i IN 0..7 LOOP
        EXECUTE format('CREATE TABLE mf_rescan_parts_%s PARTITION OF '
                       'mf_rescan_parts FOR VALUES IN (%s)', i, i);
    END LOOP;
END $$;
INSERT INTO mf_rescan_parts
SELECT g, g % 8, 'alpha beta', 'alpha' FROM generate_series(1, 64) g;
CREATE INDEX mf_rescan_parts_idx ON mf_rescan_parts USING bm25(title, body)
WITH(text_config='simple');
CREATE FUNCTION pg_temp.mf_executor_bytes() RETURNS bigint
LANGUAGE sql VOLATILE AS $$
    SELECT sum(total_bytes)::bigint FROM pg_backend_memory_contexts
    WHERE name = 'ExecutorState';
$$;
CREATE FUNCTION pg_temp.mf_rescan_parts_check(n int) RETURNS boolean
LANGUAGE plpgsql AS $$
DECLARE
    rows_seen bigint;
    growth bigint;
BEGIN
    PERFORM bm25_debug_scoring_passes(true);
    SELECT count(*),
           max(pg_temp.mf_executor_bytes()) - min(pg_temp.mf_executor_bytes())
    INTO rows_seen, growth
    FROM generate_series(1, n) g,
    LATERAL (
        SELECT id FROM mf_rescan_parts WHERE id >= 1 + g % 2
        ORDER BY mf_rescan_parts <@> bm25_query('mf_rescan_parts_idx',
            bm25_field('title', 'alpha beta'), bm25_field('body', 'alpha'))
        LIMIT 1
    ) r;
    RETURN rows_seen = n AND growth < 65536
           AND bm25_debug_scoring_passes(false) >= n;
END;
$$;
SET enable_seqscan = off;
SET enable_memoize = off;
SELECT pg_temp.mf_rescan_parts_check(2000) AS rescan_partitions_bounded;
RESET enable_memoize;
RESET enable_seqscan;
DROP TABLE mf_rescan_parts;
DROP FUNCTION pg_temp.mf_rescan_parts_check(int);
DROP FUNCTION pg_temp.mf_executor_bytes();

-- Memtable BMW must quantize document length like segments: doc 1's 210
-- tokens decode to 200, which flips its order against 11-token doc 2 if
-- the raw length is used.  The index-scan order is what is checked.
CREATE TABLE mf_quant_docs (
    id integer PRIMARY KEY,
    body text
);

CREATE INDEX mf_quant_idx ON mf_quant_docs USING bm25 (
    body text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'simple', k1 = 1.2, b = 0.75, compaction = 'off');

INSERT INTO mf_quant_docs VALUES
    (1, (SELECT string_agg(
             CASE WHEN g <= 5 THEN 'quant' ELSE 'filler' END, ' ')
         FROM generate_series(1, 210) g)),
    (2, (SELECT string_agg(
             CASE WHEN g <= 1 THEN 'quant' ELSE 'filler' END, ' ')
         FROM generate_series(1, 11) g));

SET enable_seqscan = off;

CREATE TEMP TABLE mf_quant_memtable_order AS
SELECT id,
       row_number() OVER (
           ORDER BY body <@> to_bm25query('quant', 'mf_quant_idx')) AS rnk
FROM mf_quant_docs;

SELECT 'quant-memtable-order ' ||
       string_agg(id::text, ',' ORDER BY rnk)
FROM mf_quant_memtable_order;

SELECT 'quant-spilled ' || (bm25_spill_index('mf_quant_idx') > 0)::text;

CREATE TEMP TABLE mf_quant_segment_order AS
SELECT id,
       row_number() OVER (
           ORDER BY body <@> to_bm25query('quant', 'mf_quant_idx')) AS rnk
FROM mf_quant_docs;

SELECT 'quant-segment-order ' ||
       string_agg(id::text, ',' ORDER BY rnk)
FROM mf_quant_segment_order;


SELECT 'quant-memtable-vs-segment-order ' || bool_and(m.id = s.id)::text
FROM mf_quant_memtable_order m
JOIN mf_quant_segment_order s USING (rnk);

RESET enable_seqscan;
DROP TABLE mf_quant_memtable_order;
DROP TABLE mf_quant_segment_order;
DROP TABLE mf_quant_docs CASCADE;

-- A 65,560-token document must rank the same before and after a spill
-- (segment doc_length is uint32; 65560 would wrap to 24 in a uint16).
-- Filler tokens are distinct because tsvector keeps at most 255
-- positions per lexeme.
CREATE TABLE mf_wrap_docs (
    id integer PRIMARY KEY,
    body text
);

CREATE INDEX mf_wrap_idx ON mf_wrap_docs USING bm25 (
    body text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'simple', k1 = 1.2, b = 0.75, compaction = 'off');

INSERT INTO mf_wrap_docs VALUES
    (1, (SELECT string_agg(
             CASE WHEN g <= 10 THEN 'megaquant' ELSE 'filler' || g END, ' ')
         FROM generate_series(1, 65560) g)),
    (2, 'megaquant megaquant megaquant megaquant megaquant');

SET enable_seqscan = off;

CREATE TEMP TABLE mf_wrap_memtable_order AS
SELECT id,
       row_number() OVER (
           ORDER BY body <@> to_bm25query('megaquant', 'mf_wrap_idx')) AS rnk
FROM mf_wrap_docs;

SELECT 'wrap-memtable-order ' ||
       string_agg(id::text, ',' ORDER BY rnk)
FROM mf_wrap_memtable_order;

-- The exhaustive oracle reads the same segment doc_length, so its exact
-- scores must also agree across the spill.
CREATE TEMP TABLE mf_wrap_oracle_memtable AS
SELECT o.rank, d.id, ROUND(o.score::numeric, 6) AS score
FROM bm25_test_score_fields('mf_wrap_idx', '0:1:megaquant', 10) o
JOIN mf_wrap_docs d ON d.ctid = o.doc_ctid;

SELECT 'wrap-oracle-memtable-order ' ||
       string_agg(id::text, ',' ORDER BY rank)
FROM mf_wrap_oracle_memtable;

SELECT 'wrap-spilled ' || (bm25_spill_index('mf_wrap_idx') > 0)::text;

CREATE TEMP TABLE mf_wrap_segment_order AS
SELECT id,
       row_number() OVER (
           ORDER BY body <@> to_bm25query('megaquant', 'mf_wrap_idx')) AS rnk
FROM mf_wrap_docs;

SELECT 'wrap-segment-order ' ||
       string_agg(id::text, ',' ORDER BY rnk)
FROM mf_wrap_segment_order;


SELECT 'wrap-memtable-vs-segment-order ' || bool_and(m.id = s.id)::text
FROM mf_wrap_memtable_order m
JOIN mf_wrap_segment_order s USING (rnk);

CREATE TEMP TABLE mf_wrap_oracle_segment AS
SELECT o.rank, d.id, ROUND(o.score::numeric, 6) AS score
FROM bm25_test_score_fields('mf_wrap_idx', '0:1:megaquant', 10) o
JOIN mf_wrap_docs d ON d.ctid = o.doc_ctid;

SELECT 'wrap-oracle-segment-order ' ||
       string_agg(id::text, ',' ORDER BY rank)
FROM mf_wrap_oracle_segment;

SELECT 'wrap-oracle-memtable-vs-segment ' || bool_and(
    m.id = s.id AND m.score = s.score
)::text
FROM mf_wrap_oracle_memtable m
JOIN mf_wrap_oracle_segment s USING (rank);

RESET enable_seqscan;
DROP TABLE mf_wrap_oracle_memtable;
DROP TABLE mf_wrap_oracle_segment;
DROP TABLE mf_wrap_memtable_order;
DROP TABLE mf_wrap_segment_order;
DROP TABLE mf_wrap_docs CASCADE;

-- Optimized field-aware scoring.
--
-- tp_score_filtered_bmw() (src/scoring/bmw.c) ranks the same weighted
-- field clauses the exhaustive oracle above ranks, but prunes with WAND
-- pivots and block-max upper bounds instead of visiting every posting.
-- Pruning may only save work, never change the answer, so every case
-- below compares the optimized scaffold bm25_test_score_fields_bmw()
-- against the exhaustive bm25_test_score_fields() on result count, CTID,
-- positive float8 score and (score DESC, CTID ASC) order.
CREATE TABLE mf_bmw_docs (
    id integer PRIMARY KEY,
    title text,
    body text
);

CREATE INDEX mf_bmw_idx ON mf_bmw_docs USING bm25 (
    title text_bm25_ops (text_config = 'english'),
    body  text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'english', k1 = 1.2, b = 0.75, compaction = 'off');

-- Documents 1 and 7 are identical, so they score exactly equal and the
-- CTID tie-break decides their order.  Document 9's title holds 60
-- tokens, past the 40-token identity range of the fieldnorm encoding, so
-- the quantization path stays covered: its optimized score
-- must match the oracle both while memtable-resident and after it spills
-- into a segment.
INSERT INTO mf_bmw_docs VALUES
    (1, 'alpha beta gamma', 'alpha'),
    (2, 'alpha',            'alpha alpha beta'),
    (3, 'the',              'alpha'),
    (4, NULL,               'beta'),
    (5, 'running shared',   'running shared'),
    (6, 'delta',            NULL),
    (7, 'alpha beta gamma', 'alpha'),
    (8, NULL,               NULL),
    (9, (SELECT string_agg(
             CASE WHEN g <= 3 THEN 'alpha' ELSE 'filler' || g END, ' ')
         FROM generate_series(1, 60) g),
        'alpha beta');

-- One clause on field zero with unit weight is the legacy-compatible
-- shape: the optimized path must agree with the oracle exactly.
SELECT 'bmw-one-field ' || validate_field_bmw_vs_oracle(
    'mf_bmw_idx', '0:1:alpha', 20)::text;

-- Several terms in one clause exercise the WAND pivot/block-max loop.
SELECT 'bmw-one-field-multi-term ' || validate_field_bmw_vs_oracle(
    'mf_bmw_idx', '0:1:alpha beta gamma', 20)::text;

-- Two fields, different weights: per-clause weight, per-field average
-- length and per-field IDF must all be applied per term.
SELECT 'bmw-two-field ' || validate_field_bmw_vs_oracle(
    'mf_bmw_idx', '0:2.5:alpha;1:1:alpha beta', 20)::text;

-- Candidates are the union over the weighted fields' postings: 'delta'
-- only occurs in a title and 'beta' only in these bodies.
SELECT 'bmw-union ' || validate_field_bmw_vs_oracle(
    'mf_bmw_idx', '0:1:delta;1:1:beta', 20)::text;

-- Two differently weighted clauses over the SAME field ordinal both
-- contribute, so weights are per clause rather than per field.
SELECT 'bmw-same-field-two-clauses ' || validate_field_bmw_vs_oracle(
    'mf_bmw_idx', '0:1:alpha;0:2:gamma', 20)::text;

-- A zero weight keeps its clause's documents as candidates contributing
-- exactly zero, so it must not change which documents come back.
SELECT 'bmw-zero-weight ' || validate_field_bmw_vs_oracle(
    'mf_bmw_idx', '0:0:alpha;1:2:beta', 20)::text;

-- An all-zero query keeps the whole candidate union at score zero,
-- ordered by CTID.
SELECT 'bmw-all-zero ' || validate_field_bmw_vs_oracle(
    'mf_bmw_idx', '0:0:alpha;1:0:beta', 20)::text;

SELECT 'bmw-all-zero-scores ' || total || ':' || zeros
FROM (
    SELECT count(*) AS total,
           count(*) FILTER (WHERE score = 0) AS zeros
    FROM bm25_test_score_fields_bmw('mf_bmw_idx', '0:0:alpha;1:0:beta', 20)
) AS z;

-- Equal-scoring documents keep the oracle's CTID tie-break.
SELECT 'bmw-tie-order ' || string_agg(d.id::text, ',' ORDER BY o.rank)
FROM bm25_test_score_fields_bmw('mf_bmw_idx', '0:1:gamma', 20) o
JOIN mf_bmw_docs d ON d.ctid = o.doc_ctid;

-- Truncating to fewer results than candidates must keep the same prefix.
SELECT 'bmw-top3 ' || validate_field_bmw_vs_oracle(
    'mf_bmw_idx', '0:2.5:alpha;1:1:alpha beta', 3)::text;

-- Every storage state must agree with the oracle.  Memtable only, cache
-- disabled.
SET pg_textsearch.memtable_cache_enabled = off;
SELECT 'bmw-chain ' || validate_field_bmw_vs_oracle(
    'mf_bmw_idx', '0:2.5:alpha;1:1:alpha beta', 20)::text;

-- Memtable only, in-memory cache enabled.
SET pg_textsearch.memtable_cache_enabled = on;
SELECT 'bmw-cache ' || validate_field_bmw_vs_oracle(
    'mf_bmw_idx', '0:2.5:alpha;1:1:alpha beta', 20)::text;

-- One immutable segment, empty memtable.
SELECT 'bmw-spilled ' || (bm25_spill_index('mf_bmw_idx') > 0)::text;
SELECT 'bmw-segment ' || validate_field_bmw_vs_oracle(
    'mf_bmw_idx', '0:2.5:alpha;1:1:alpha beta', 20)::text;
SELECT 'bmw-segment-zero-weight ' || validate_field_bmw_vs_oracle(
    'mf_bmw_idx', '0:0:alpha;1:0:beta', 20)::text;
SELECT 'bmw-segment-one-term ' || validate_field_bmw_vs_oracle(
    'mf_bmw_idx', '1:1.5:beta', 20)::text;

-- Segment plus a live memtable.
INSERT INTO mf_bmw_docs VALUES
    (10, 'alpha delta', 'alpha beta'),
    (11, 'shared',      'beta');
SELECT 'bmw-mixed ' || validate_field_bmw_vs_oracle(
    'mf_bmw_idx', '0:2.5:alpha;1:1:alpha beta', 20)::text;

-- Two immutable segments.
SELECT 'bmw-spilled-again ' || (bm25_spill_index('mf_bmw_idx') > 0)::text;
SELECT 'bmw-two-segment ' || validate_field_bmw_vs_oracle(
    'mf_bmw_idx', '0:2.5:alpha;1:1:alpha beta', 20)::text;
SELECT 'bmw-two-segment-zero-weight ' || validate_field_bmw_vs_oracle(
    'mf_bmw_idx', '0:0:alpha;1:2:beta absent', 20)::text;

-- One merged segment.
SELECT bm25_force_merge('mf_bmw_idx');
SELECT 'bmw-merged ' || validate_field_bmw_vs_oracle(
    'mf_bmw_idx', '0:2.5:alpha;1:1:alpha beta', 20)::text;
SELECT 'bmw-merged-one-field ' || validate_field_bmw_vs_oracle(
    'mf_bmw_idx', '0:1:alpha', 20)::text;

-- Zero-weight clauses must still contribute their documents to the
-- candidate union once everything lives in an immutable segment.
SELECT 'bmw-merged-all-zero-scores ' || total || ':' || zeros
FROM (
    SELECT count(*) AS total,
           count(*) FILTER (WHERE score = 0) AS zeros
    FROM bm25_test_score_fields_bmw('mf_bmw_idx', '0:0:alpha;1:0:beta', 20)
) AS z;

-- The comparison must fail closed: clauses that match nothing leave both
-- scorers empty, which must not report success.
SELECT 'bmw-no-candidate-fails-closed ' || validate_field_bmw_vs_oracle(
    'mf_bmw_idx', '0:1:nosuchlexeme', 20)::text;

-- Field identity is the key ordinal, so an unknown ordinal is rejected
-- by the optimized path exactly like by the oracle.
SELECT * FROM bm25_test_score_fields_bmw('mf_bmw_idx', '2:1:alpha', 10);

-- Block-max pruning is only an upper bound for finite, nonnegative
-- weights, so anything else is rejected instead of silently returning a
-- wrong ranking.
SELECT * FROM bm25_test_score_fields_bmw('mf_bmw_idx', '0:-1:alpha', 10);
SELECT * FROM bm25_test_score_fields_bmw('mf_bmw_idx', '0:NaN:alpha', 10);
SELECT * FROM bm25_test_score_fields_bmw('mf_bmw_idx', '0:Infinity:alpha', 10);

DROP TABLE mf_bmw_docs CASCADE;

-- Exact top-K across sources.
--
-- The optimized path must decide (score DESC, CTID ASC) the same way
-- the exhaustive oracle does, including when the requested limit is
-- smaller than the candidate count and the deciding comparison is a
-- score tie between documents that live in different sources.  A
-- segment-local document ID is only ordered within one segment, so it
-- can never stand in for a heap-tuple CTID across a memtable/segment or
-- segment/segment boundary.
CREATE TABLE mf_tie_docs (
    id integer PRIMARY KEY,
    body text
);

CREATE INDEX mf_tie_idx ON mf_tie_docs USING bm25 (
    body text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'simple', k1 = 1.2, b = 0.75, compaction = 'off');

-- (a) Document 1 spills into a segment; document 2 stays in the
-- memtable with an identical score and a strictly higher CTID.  At
-- LIMIT 1 the segment document must win the tie.
INSERT INTO mf_tie_docs VALUES (1, 'tie');
SELECT 'tie-spilled ' || (bm25_spill_index('mf_tie_idx') > 0)::text;
INSERT INTO mf_tie_docs VALUES (2, 'tie');

SELECT 'tie-mixed-equal-scores ' ||
       (count(DISTINCT score) = 1 AND count(*) = 2)::text
FROM bm25_test_score_fields('mf_tie_idx', '0:1:tie', 10);

SELECT 'tie-mixed-oracle-top1 ' || string_agg(d.id::text, ',' ORDER BY o.rank)
FROM bm25_test_score_fields('mf_tie_idx', '0:1:tie', 1) o
JOIN mf_tie_docs d ON d.ctid = o.doc_ctid;

SELECT 'tie-mixed-bmw-top1 ' || string_agg(d.id::text, ',' ORDER BY w.rank)
FROM bm25_test_score_fields_bmw('mf_tie_idx', '0:1:tie', 1) w
JOIN mf_tie_docs d ON d.ctid = w.doc_ctid;

SELECT 'tie-mixed-top1 ' || validate_field_bmw_vs_oracle(
    'mf_tie_idx', '0:1:tie', 1)::text;

DROP TABLE mf_tie_docs CASCADE;

-- (b) Two segments, each holding one of two equal-scoring documents.
-- The lower-CTID document is the SECOND document of its segment, so its
-- segment-local doc ID (1) is larger than the higher-CTID document's
-- (0): ordering the tie by doc ID picks the wrong document whichever
-- segment is traversed first.
CREATE TABLE mf_tie2_docs (
    id integer PRIMARY KEY,
    body text
);

CREATE INDEX mf_tie2_idx ON mf_tie2_docs USING bm25 (
    body text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'simple', k1 = 1.2, b = 0.75, compaction = 'off');

INSERT INTO mf_tie2_docs VALUES (1, 'filler'), (2, 'tie');
SELECT 'tie2-spilled ' || (bm25_spill_index('mf_tie2_idx') > 0)::text;
INSERT INTO mf_tie2_docs VALUES (3, 'tie');
SELECT 'tie2-spilled-again ' || (bm25_spill_index('mf_tie2_idx') > 0)::text;

SELECT 'tie2-equal-scores ' ||
       (count(DISTINCT score) = 1 AND count(*) = 2)::text
FROM bm25_test_score_fields('mf_tie2_idx', '0:1:tie', 10);

SELECT 'tie2-oracle-top1 ' || string_agg(d.id::text, ',' ORDER BY o.rank)
FROM bm25_test_score_fields('mf_tie2_idx', '0:1:tie', 1) o
JOIN mf_tie2_docs d ON d.ctid = o.doc_ctid;

SELECT 'tie2-bmw-top1 ' || string_agg(d.id::text, ',' ORDER BY w.rank)
FROM bm25_test_score_fields_bmw('mf_tie2_idx', '0:1:tie', 1) w
JOIN mf_tie2_docs d ON d.ctid = w.doc_ctid;

SELECT 'tie2-two-segment-top1 ' || validate_field_bmw_vs_oracle(
    'mf_tie2_idx', '0:1:tie', 1)::text;

-- (c) An all-zero weighted query whose candidate union spans two
-- segments and the memtable, limited below the union size.  Every
-- candidate scores zero, so the answer is purely the lowest CTIDs; a
-- heap that stops accepting zero candidates once it is full returns the
-- wrong documents.
INSERT INTO mf_tie2_docs VALUES (4, 'tie');

SELECT 'tie2-all-zero-union ' || count(*)
FROM bm25_test_score_fields('mf_tie2_idx', '0:0:tie filler', 20);

SELECT 'tie2-all-zero-oracle ' || string_agg(d.id::text, ',' ORDER BY o.rank)
FROM bm25_test_score_fields('mf_tie2_idx', '0:0:tie filler', 2) o
JOIN mf_tie2_docs d ON d.ctid = o.doc_ctid;

SELECT 'tie2-all-zero-bmw ' || string_agg(d.id::text, ',' ORDER BY w.rank)
FROM bm25_test_score_fields_bmw('mf_tie2_idx', '0:0:tie filler', 2) w
JOIN mf_tie2_docs d ON d.ctid = w.doc_ctid;

SELECT 'tie2-all-zero-limited ' || validate_field_bmw_vs_oracle(
    'mf_tie2_idx', '0:0:tie filler', 2)::text;

-- The same query unlimited must still return the whole union.
SELECT 'tie2-all-zero-unlimited ' || validate_field_bmw_vs_oracle(
    'mf_tie2_idx', '0:0:tie filler', 20)::text;

DROP TABLE mf_tie2_docs CASCADE;

-- Exact field-qualified Boolean AND filtering inside the weighted scan.
--
-- tp_score_filtered_bmw() now takes field-qualified Boolean filter
-- clauses (TpBooleanFieldClause) alongside the ranking clauses.  Every
-- filter is evaluated with the existing Boolean truth machinery
-- (TS_execute_ternary, src/access/boolean.c) against the candidate's
-- own field, all filters combine with AND, and a candidate that fails
-- any of them never enters the top-K heap.  Filtering may only remove
-- candidates: it must not change a single WAND upper bound.
--
-- A filter match that carries no ranked contribution is still a result:
-- once the ranked pass leaves room, the Boolean AND intersection is
-- enumerated and the unscored matches are added with score 0.0, keeping
-- the (score DESC, CTID ASC) contract.
--
-- The reference side of every validator below is built WITHOUT the
-- filtering C code: candidate scores come from the unfiltered exhaustive
-- oracle and the filter decision is PostgreSQL's own `to_tsvector(...)
-- @@ tsquery` on the heap row.  There is still no public SQL syntax for
-- any of this; both sides are driven through internal C scaffolds.
-- Immediate physical-removal assertions below need a session-local horizon.
CREATE TEMP TABLE mf_filter_docs (
    id integer PRIMARY KEY,
    title text,
    body text
);

CREATE INDEX mf_filter_idx ON mf_filter_docs USING bm25 (
    title text_bm25_ops (text_config = 'english'),
    body  text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'english', k1 = 1.2, b = 0.75, compaction = 'off');

-- Field 0 (title) stems and drops stopwords, field 1 (body) keeps the
-- surface form, so a lexeme present in one ordinal is deliberately
-- absent from the other for several documents.  Document 5 is the
-- highest-ranking title match AND has no body at all, so a body filter
-- must drop the top scorer.  Document 6 is the only 'delta' document and
-- its body never matches a body 'alpha' filter, which makes a
-- ranked-match-free zero-score tail constructible.
INSERT INTO mf_filter_docs VALUES
    (1,  'alpha beta',        'alpha'),
    (2,  'alpha',             'beta gamma'),
    (3,  'gamma',             'alpha'),
    (4,  NULL,                'alpha beta'),
    (5,  'alpha alpha alpha', NULL),
    (6,  'delta',             'delta'),
    (7,  'the',               'beta'),
    (8,  'running',           'alpha'),
    (9,  'alpha',             'alpha'),
    (10, 'beta',              'gamma');

-- Fixture preconditions.  These keep every assertion below honest: the
-- unfiltered ranking really does return more documents than the filtered
-- one, and the document a body filter removes really is the top scorer.
SELECT 'filter-fixture-unfiltered ' || string_agg(d.id::text, ',' ORDER BY w.rank)
FROM bm25_test_score_fields_bmw('mf_filter_idx', '0:1:alpha', 20) w
JOIN mf_filter_docs d ON d.ctid = w.doc_ctid;

-- One field filter: title-alpha candidates restricted to body-alpha
-- documents, then the body-alpha documents with no title alpha follow at
-- score zero.  Document 5 (the top scorer) is gone because its body is
-- NULL.
SELECT 'filter-one-field ' || string_agg(d.id::text, ',' ORDER BY w.rank)
FROM bm25_test_score_fields_bmw('mf_filter_idx', '0:1:alpha', 20, '1:alpha') w
JOIN mf_filter_docs d ON d.ctid = w.doc_ctid;

SELECT 'filter-one-field-positive ' || count(*) FILTER (WHERE score > 0)
       || ':' || count(*) FILTER (WHERE score = 0)
FROM bm25_test_score_fields_bmw('mf_filter_idx', '0:1:alpha', 20, '1:alpha');

SELECT 'filter-one-field-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:1:alpha', '1:alpha', 20)::text;

-- The same filter on the ranked field itself.
SELECT 'filter-same-field-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:1:alpha', '0:alpha', 20)::text;

-- Two-field AND whose terms occur in DIFFERENT rows: 'delta' is only a
-- title of document 6 and 'gamma' is only a body of documents 2 and 10,
-- so the intersection is empty.  Each filter alone must return rows, or
-- the empty result would prove nothing.
SELECT 'filter-two-field-none ' || count(*)
FROM bm25_test_score_fields_bmw(
    'mf_filter_idx', '0:1:alpha;1:1:alpha', 20, '0:delta;1:gamma');

SELECT 'filter-two-field-left ' || count(*)
FROM bm25_test_score_fields_bmw(
    'mf_filter_idx', '0:1:alpha;1:1:alpha', 20, '0:delta');

SELECT 'filter-two-field-right ' || count(*)
FROM bm25_test_score_fields_bmw(
    'mf_filter_idx', '0:1:alpha;1:1:alpha', 20, '1:gamma');

-- Two-field AND that does intersect (title alpha AND body alpha).
SELECT 'filter-two-field-both ' || string_agg(d.id::text, ',' ORDER BY w.rank)
FROM bm25_test_score_fields_bmw(
    'mf_filter_idx', '0:1:alpha;1:1:alpha', 20, '0:alpha;1:alpha') w
JOIN mf_filter_docs d ON d.ctid = w.doc_ctid;

SELECT 'filter-two-field-both-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:1:alpha;1:1:alpha', '0:alpha;1:alpha', 20)::text;

-- Weighted multi-field ranking with a filter on the other field.
SELECT 'filter-weighted-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:2.5:alpha;1:1:beta', '1:alpha', 20)::text;

-- Boolean structure inside one field clause: AND, OR and an anchored
-- NOT are all evaluated by the existing ternary truth machinery.
SELECT 'filter-and-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:1:alpha;1:1:beta', '1:alpha & beta', 20)::text;

SELECT 'filter-or-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:1:alpha', '1:alpha | gamma', 20)::text;

SELECT 'filter-anchored-not-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:1:alpha', '1:alpha & !beta', 20)::text;

-- The filter lexemes are the caller's responsibility: field 0 stems, so
-- a filter for 'running' has to be the stemmed lexeme the index stores.
SELECT 'filter-stemmed-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '1:1:alpha', '0:' || to_tsquery('english', 'running')::text, 20)::text;

-- Zero-score tail with NO ranked match at all: 'delta' ranks only
-- document 6, whose body is not 'alpha', so every returned row comes
-- from the tail in CTID order.
SELECT 'filter-tail-source ' || count(*) || ':' ||
       count(*) FILTER (WHERE score > 0)
FROM bm25_test_score_fields_bmw('mf_filter_idx', '0:1:delta', 20);

SELECT 'filter-tail-only ' || string_agg(d.id::text, ',' ORDER BY w.rank)
FROM bm25_test_score_fields_bmw('mf_filter_idx', '0:1:delta', 20, '1:alpha') w
JOIN mf_filter_docs d ON d.ctid = w.doc_ctid;

SELECT 'filter-tail-only-zero ' || count(*) FILTER (WHERE score = 0)
FROM bm25_test_score_fields_bmw('mf_filter_idx', '0:1:delta', 20, '1:alpha');

SELECT 'filter-tail-only-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:1:delta', '1:alpha', 20)::text;

-- An all-zero ranking (zero weight) plus a filter: every filter match is
-- a score-zero row, so the answer is purely the filter set in CTID
-- order.
SELECT 'filter-all-zero ' || string_agg(d.id::text, ',' ORDER BY w.rank)
FROM bm25_test_score_fields_bmw('mf_filter_idx', '0:0:alpha', 20, '1:alpha') w
JOIN mf_filter_docs d ON d.ctid = w.doc_ctid;

SELECT 'filter-all-zero-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:0:alpha', '1:alpha', 20)::text;

-- Limits truncate the same ordering: positives first, then the lowest
-- CTIDs among the score-zero tail.
SELECT 'filter-limit2 ' || string_agg(d.id::text, ',' ORDER BY w.rank)
FROM bm25_test_score_fields_bmw('mf_filter_idx', '0:1:alpha', 2, '1:alpha') w
JOIN mf_filter_docs d ON d.ctid = w.doc_ctid;

SELECT 'filter-limit3 ' || string_agg(d.id::text, ',' ORDER BY w.rank)
FROM bm25_test_score_fields_bmw('mf_filter_idx', '0:1:alpha', 3, '1:alpha') w
JOIN mf_filter_docs d ON d.ctid = w.doc_ctid;

SELECT 'filter-limit-zero-ties ' || string_agg(d.id::text, ',' ORDER BY w.rank)
FROM bm25_test_score_fields_bmw('mf_filter_idx', '0:0:alpha', 2, '1:alpha') w
JOIN mf_filter_docs d ON d.ctid = w.doc_ctid;

SELECT 'filter-limit2-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:1:alpha', '1:alpha', 2)::text;

-- Source matrix.  The answers above were produced from the on-disk
-- memtable chain; every other storage state must produce them too.
SET pg_textsearch.memtable_cache_enabled = off;
SELECT 'filter-chain ' || string_agg(d.id::text, ',' ORDER BY w.rank)
FROM bm25_test_score_fields_bmw('mf_filter_idx', '0:1:alpha', 20, '1:alpha') w
JOIN mf_filter_docs d ON d.ctid = w.doc_ctid;
SELECT 'filter-chain-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:2.5:alpha;1:1:beta', '1:alpha', 20)::text;

SET pg_textsearch.memtable_cache_enabled = on;
SELECT 'filter-cache ' || string_agg(d.id::text, ',' ORDER BY w.rank)
FROM bm25_test_score_fields_bmw('mf_filter_idx', '0:1:alpha', 20, '1:alpha') w
JOIN mf_filter_docs d ON d.ctid = w.doc_ctid;
SELECT 'filter-cache-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:2.5:alpha;1:1:beta', '1:alpha', 20)::text;

SELECT 'filter-spilled ' || (bm25_spill_index('mf_filter_idx') > 0)::text;

SELECT 'filter-segment ' || string_agg(d.id::text, ',' ORDER BY w.rank)
FROM bm25_test_score_fields_bmw('mf_filter_idx', '0:1:alpha', 20, '1:alpha') w
JOIN mf_filter_docs d ON d.ctid = w.doc_ctid;
SELECT 'filter-segment-tail ' || string_agg(d.id::text, ',' ORDER BY w.rank)
FROM bm25_test_score_fields_bmw('mf_filter_idx', '0:1:delta', 20, '1:alpha') w
JOIN mf_filter_docs d ON d.ctid = w.doc_ctid;
SELECT 'filter-segment-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:2.5:alpha;1:1:beta', '1:alpha', 20)::text;
SELECT 'filter-segment-and-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:1:alpha;1:1:beta', '1:alpha & beta', 20)::text;
SELECT 'filter-segment-limit-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:1:alpha', '1:alpha', 2)::text;

-- Segment plus a live memtable: the tail must span both sources.
INSERT INTO mf_filter_docs VALUES
    (11, 'alpha gamma', 'alpha'),
    (12, 'beta',        'alpha beta');

SELECT 'filter-mixed-all-zero ' || string_agg(d.id::text, ',' ORDER BY w.rank)
FROM bm25_test_score_fields_bmw('mf_filter_idx', '0:0:alpha', 20, '1:alpha') w
JOIN mf_filter_docs d ON d.ctid = w.doc_ctid;
SELECT 'filter-mixed-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:2.5:alpha;1:1:beta', '1:alpha', 20)::text;
SELECT 'filter-mixed-tail-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:1:delta', '1:alpha', 20)::text;

SELECT 'filter-spilled-again ' || (bm25_spill_index('mf_filter_idx') > 0)::text;

SELECT 'filter-two-segment-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:2.5:alpha;1:1:beta', '1:alpha', 20)::text;
SELECT 'filter-two-segment-tail-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:1:delta', '1:alpha', 20)::text;
SELECT 'filter-two-segment-limit-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:0:alpha', '1:alpha', 3)::text;

SELECT bm25_force_merge('mf_filter_idx');

SELECT 'filter-merged-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:2.5:alpha;1:1:beta', '1:alpha', 20)::text;
SELECT 'filter-merged-tail-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:1:delta', '1:alpha', 20)::text;
SELECT 'filter-merged-and-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:1:alpha;1:1:beta', '1:alpha & !beta', 20)::text;

-- Dead documents never become filter matches or tail rows.
SELECT 'filter-dead-before ' || count(*)
FROM bm25_test_score_fields_bmw('mf_filter_idx', '0:1:delta', 20, '1:alpha') w
JOIN mf_filter_docs d ON d.ctid = w.doc_ctid
WHERE d.id = 9;

CREATE TEMP TABLE mf_filter_deleted AS
SELECT ctid AS deleted_ctid FROM mf_filter_docs WHERE id = 9;
DELETE FROM mf_filter_docs WHERE id = 9;
VACUUM mf_filter_docs;

-- Inspect raw index CTIDs, not a heap join that could hide a retained hit.
SELECT 'filter-dead-raw-bmw ' || (NOT EXISTS (
    SELECT FROM bm25_test_score_fields_bmw(
        'mf_filter_idx', '0:1:delta', 20, '1:alpha') w,
        mf_filter_deleted d WHERE w.doc_ctid = d.deleted_ctid
))::text;
SELECT 'filter-dead-raw-exhaustive ' || (NOT EXISTS (
    SELECT FROM bm25_test_score_fields(
        'mf_filter_idx', '0:2.5:alpha;1:1:beta', 20) w,
        mf_filter_deleted d WHERE w.doc_ctid = d.deleted_ctid
))::text;

SELECT 'filter-dead-after ' || count(*)
FROM bm25_test_score_fields_bmw('mf_filter_idx', '0:1:delta', 20, '1:alpha') w
JOIN mf_filter_docs d ON d.ctid = w.doc_ctid
WHERE d.id = 9;

SELECT 'filter-dead-tail-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:1:delta', '1:alpha', 20)::text;
SELECT 'filter-dead-ranked-ref ' || validate_field_bmw_filtered(
    'mf_filter_idx', 'mf_filter_docs',
    ARRAY['title', 'body'], ARRAY['english', 'simple'],
    '0:2.5:alpha;1:1:beta', '1:alpha', 20)::text;

-- Only filter shapes the Boolean evaluator answers exactly belong in the
-- integrated scan.  Lossy shapes (prefix, phrase, weighted operands) and
-- shapes that would need the whole document universe (a filter that
-- requires no positive match) are rejected instead of silently
-- filtering inexactly; choosing a lossy fallback is planner scope.
SELECT * FROM bm25_test_score_fields_bmw(
    'mf_filter_idx', '0:1:alpha', 10, '1:alph:*');
SELECT * FROM bm25_test_score_fields_bmw(
    'mf_filter_idx', '0:1:alpha', 10, '1:alpha <-> beta');
SELECT * FROM bm25_test_score_fields_bmw(
    'mf_filter_idx', '0:1:alpha', 10, '1:alpha:A');
SELECT * FROM bm25_test_score_fields_bmw(
    'mf_filter_idx', '0:1:alpha', 10, '1:!alpha');
SELECT * FROM bm25_test_score_fields_bmw(
    'mf_filter_idx', '0:1:alpha', 10, '5:alpha');
SELECT * FROM bm25_test_score_fields_bmw(
    'mf_filter_idx', '0:1:alpha', 10, '1:');

DROP TABLE mf_filter_docs CASCADE;
DROP TABLE mf_filter_deleted;

-- Unsupported filters fail closed even before the index contains documents.
CREATE TABLE mf_filter_empty (title text, body text);
CREATE INDEX mf_filter_empty_idx ON mf_filter_empty
USING bm25 (title, body)
WITH (text_config = 'english');

SELECT * FROM bm25_test_score_fields_bmw(
    'mf_filter_empty_idx', '0:1:alpha', 10, '1:alph:*');
SELECT * FROM bm25_test_score_fields_bmw(
    'mf_filter_empty_idx', '0:1:alpha', 10, '1:alpha <-> beta');
SELECT * FROM bm25_test_score_fields_bmw(
    'mf_filter_empty_idx', '0:1:alpha', 10, '1:alpha:A');
SELECT * FROM bm25_test_score_fields_bmw(
    'mf_filter_empty_idx', '0:1:alpha', 10, '1:!alpha');
SELECT * FROM bm25_test_score_fields_bmw(
    'mf_filter_empty_idx', '0:1:alpha', 10, '1:');

-- Internal parser boundaries must not silently erase clauses or filters.
SELECT count(*) = 0 AS exhaustive_max_clauses
FROM bm25_test_score_fields('mf_filter_empty_idx',
    repeat('0:1:alpha;',65534) || '0:1:alpha',1);
SELECT count(*) = 0 AS bmw_max_clauses
FROM bm25_test_score_fields_bmw('mf_filter_empty_idx',
    repeat('0:1:alpha;',65534) || '0:1:alpha',1);
-- 65,535 filters reach the independent 64-operand execution limit;
-- 65,536 must instead fail at the parser's representable-count boundary.
SELECT *
FROM bm25_test_score_fields_bmw('mf_filter_empty_idx','0:1:alpha',1,
    repeat('1:alpha;',65534) || '1:alpha');
SELECT * FROM bm25_test_score_fields('mf_filter_empty_idx',
    repeat('0:1:alpha;',65535) || '0:1:alpha',1);
SELECT * FROM bm25_test_score_fields_bmw('mf_filter_empty_idx',
    repeat('0:1:alpha;',65535) || '0:1:alpha',1);
SELECT * FROM bm25_test_score_fields_bmw('mf_filter_empty_idx','0:1:alpha',1,
    repeat('1:alpha;',65535) || '1:alpha');

-- Reject signs, whitespace and overflow on LP64 and 32-bit unsigned long.
-- Both internal entry points share scoring parsing; filters use the same
-- ordinal validator. These expected errors must not wrap to valid field one.
SELECT * FROM bm25_test_score_fields(
    'mf_filter_empty_idx','-18446744073709551615:1:alpha',1);
SELECT * FROM bm25_test_score_fields(
    'mf_filter_empty_idx','-4294967295:1:alpha',1);
SELECT * FROM bm25_test_score_fields_bmw(
    'mf_filter_empty_idx','+1:1:alpha',1);
SELECT * FROM bm25_test_score_fields_bmw(
    'mf_filter_empty_idx',' 1:1:alpha',1);
SELECT * FROM bm25_test_score_fields(
    'mf_filter_empty_idx','18446744073709551616:1:alpha',1);
SELECT * FROM bm25_test_score_fields(
    'mf_filter_empty_idx','4294967296:1:alpha',1);
SELECT * FROM bm25_test_score_fields_bmw(
    'mf_filter_empty_idx','0:1:alpha',1,'-18446744073709551615:alpha');
SELECT * FROM bm25_test_score_fields_bmw(
    'mf_filter_empty_idx','0:1:alpha',1,'-4294967295:alpha');
SELECT * FROM bm25_test_score_fields_bmw(
    'mf_filter_empty_idx','0:1:alpha',1,'+1:alpha');
SELECT * FROM bm25_test_score_fields_bmw(
    'mf_filter_empty_idx','0:1:alpha',1,' 1:alpha');
SELECT * FROM bm25_test_score_fields_bmw(
    'mf_filter_empty_idx','0:1:alpha',1,'18446744073709551616:alpha');
SELECT * FROM bm25_test_score_fields_bmw(
    'mf_filter_empty_idx','0:1:alpha',1,'4294967296:alpha');

DROP TABLE mf_filter_empty CASCADE;

-- Public typed multi-field ranking must use every clause's field analyzer and
-- weight, match the BMW oracle, and retain its exact CTID tie order.
\set ECHO none
CREATE TABLE multi_field_rank_docs (
    id integer PRIMARY KEY,
    title text,
    body text
);

CREATE INDEX multi_field_rank_idx ON multi_field_rank_docs USING bm25 (
    title text_bm25_ops (text_config = 'english'),
    body  text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'english', k1 = 1.2, b = 0.75, compaction = 'off');

INSERT INTO multi_field_rank_docs VALUES
    (1, 'running', 'ERR-1042'),
    (2, 'running running', NULL),
    (3, NULL, 'ERR-1042'),
    (4, 'other', 'ERR-1042'),
    (5, 'running', NULL),
    (6, 'running', NULL);

-- The planner inspects these literal clauses to bind multi_field_rank_idx
-- without folding the STABLE bm25_query() call. The oracle uses a separate
-- specification and orders by score, ctid to keep ties deterministic.
CREATE FUNCTION oracle_field_rank(spec text)
RETURNS TABLE(id integer, score numeric, rank bigint)
LANGUAGE sql
AS $$
    SELECT d.id,
           ROUND((-o.score)::numeric, 12),
           o.rank
    FROM bm25_test_score_fields_bmw('multi_field_rank_idx', spec, 20) o
    JOIN multi_field_rank_docs d ON d.ctid = o.doc_ctid;
$$;

SET enable_seqscan = off;
EXPLAIN (COSTS OFF)
SELECT id
FROM multi_field_rank_docs
ORDER BY multi_field_rank_docs <@> bm25_query(
    'multi_field_rank_idx',
    bm25_field('title', 'running', 3.0),
    bm25_field('body', 'ERR-1042', 1.0)
)
LIMIT 3;

-- Typed clauses name fields of an index, so they must name the index whose
-- fields and text configurations they target.
PREPARE indexless_typed_query(bm25query) AS
SELECT id
FROM multi_field_rank_docs
ORDER BY title <@> $1
LIMIT 3;
EXECUTE indexless_typed_query('pg_textsearch.query.v3::{title:1:running;body:1:foo}'::bm25query);
DEALLOCATE indexless_typed_query;

-- A field name must match an index column exactly; the error lists them.
SELECT bm25_query(
    'multi_field_rank_idx',
    bm25_field('tag', 'running', 1.0)
);
SELECT bm25_query(
    'multi_field_rank_idx',
    bm25_field('Title', 'running', 1.0)
);

\set label public-weight-0
\set weight 0.0
\set oracle '0:0:run;1:1:err -1042'
\i test/sql/multi_field_rank_check.sql
\set label public-weight-half
\set weight 0.5
\set oracle '0:0.5:run;1:1:err -1042'
\i test/sql/multi_field_rank_check.sql
\set label public-weight-one
\set weight 1.0
\set oracle '0:1:run;1:1:err -1042'
\i test/sql/multi_field_rank_check.sql
\set label public-weight-three
\set weight 3.0
\set oracle '0:3:run;1:1:err -1042'
\i test/sql/multi_field_rank_check.sql

-- Typed (v3) queries bind to the named index's field ordering, so an
-- ordered scan must be anchored by the ORDER BY left operand to that index's
-- first key.  Anchoring on the first key (title) returns exactly the body
-- matches; anchoring on any other indexed column (body) is a named-index/field
-- mismatch and must error, because the typed field positions are only
-- meaningful relative to the first-key anchor.
SELECT 'v3-anchor-first-key ' || string_agg(id::text, ',' ORDER BY id)
FROM (
    SELECT id
    FROM multi_field_rank_docs
    ORDER BY multi_field_rank_docs <@> bm25_query(
        'multi_field_rank_idx',
        bm25_field('body', 'ERR-1042')
    )
    LIMIT 20
) anchored;
SELECT id
FROM multi_field_rank_docs
ORDER BY multi_field_rank_docs <@> bm25_query(
    'multi_field_rank_idx',
    bm25_field('body', 'ERR-1042')
)
LIMIT 3;

-- A one-clause typed value scores standalone using the named field's analyzer,
-- statistics, postings and norm.  Field two ('simple' body) must equal the BMW
-- field-two oracle for every populated document; the pre-fix field-zero path
-- silently returned zero here.
SELECT 'v3-standalone-field-two ' || (
    NOT EXISTS (
        SELECT 1
        FROM multi_field_rank_docs d
        LEFT JOIN bm25_test_score_fields_bmw(
                      'multi_field_rank_idx', '1:1:err -1042', 20) o
               ON o.doc_ctid = d.ctid
        WHERE d.body IS NOT NULL
          AND ROUND((d <@> bm25_query(
                        'multi_field_rank_idx',
                        bm25_field('body', 'ERR-1042')))::numeric, 8)
              IS DISTINCT FROM ROUND(COALESCE(-o.score, 0)::numeric, 8)
    )
)::text;

-- Non-default standalone clause weights must scale the final float8 score for
-- the named field before the ASC-order negation, including the degenerate
-- zero-weight case.
SELECT 'v3-standalone-field-two-weight-three ' || (
    NOT EXISTS (
        SELECT 1
        FROM multi_field_rank_docs d
        LEFT JOIN bm25_test_score_fields_bmw(
                      'multi_field_rank_idx', '1:3:err -1042', 20) o
               ON o.doc_ctid = d.ctid
        WHERE d.body IS NOT NULL
          AND ROUND((d <@> bm25_query(
                        'multi_field_rank_idx',
                        bm25_field('body', 'ERR-1042', 3.0)))::numeric, 8)
              IS DISTINCT FROM ROUND(COALESCE(-o.score, 0)::numeric, 8)
    )
)::text;
SELECT 'v3-standalone-field-two-weight-zero ' || (
    NOT EXISTS (
        SELECT 1
        FROM multi_field_rank_docs d
        LEFT JOIN bm25_test_score_fields_bmw(
                      'multi_field_rank_idx', '1:0:err -1042', 20) o
               ON o.doc_ctid = d.ctid
        WHERE d.body IS NOT NULL
          AND ROUND((d <@> bm25_query(
                        'multi_field_rank_idx',
                        bm25_field('body', 'ERR-1042', 0.0)))::numeric, 8)
              IS DISTINCT FROM ROUND(COALESCE(-o.score, 0)::numeric, 8)
    )
)::text;

-- A standalone typed value with more than one clause has no single field to
-- score against and must raise FEATURE_NOT_SUPPORTED rather than silently
-- scoring field zero.
SELECT multi_field_rank_docs <@> bm25_query(
    'multi_field_rank_idx',
    bm25_field('title', 'running'),
    bm25_field('body', 'ERR-1042')
)
FROM multi_field_rank_docs
WHERE id = 1;

-- Document 1 beats title-only document 2 only when its body contribution is
-- added, while document 3 proves a missing title contributes zero, not a miss.
SELECT 'public-cross-field-winner ' || (
    SELECT id
    FROM multi_field_rank_docs
    ORDER BY multi_field_rank_docs <@> bm25_query(
        'multi_field_rank_idx',
        bm25_field('title', 'running', 3.0),
        bm25_field('body', 'ERR-1042', 1.0)
    )
    LIMIT 1
)::text;
SELECT 'public-missing-title ' || (
    SELECT count(*)
    FROM (
        SELECT id
        FROM multi_field_rank_docs
        ORDER BY multi_field_rank_docs <@> bm25_query(
            'multi_field_rank_idx',
            bm25_field('title', 'running', 3.0),
            bm25_field('body', 'ERR-1042', 1.0)
        )
        LIMIT 20
    ) ranked
    WHERE id = 3
)::text;

SELECT 'public-ctid-tie ' || string_agg(id::text, ',' ORDER BY pos)
FROM (
    SELECT id, row_number() OVER () AS pos
    FROM (
        SELECT id
        FROM multi_field_rank_docs
        ORDER BY multi_field_rank_docs <@> bm25_query(
            'multi_field_rank_idx',
            bm25_field('title', 'running', 1.0),
            bm25_field('body', 'not-present', 1.0)
        )
        LIMIT 20
    ) emitted
) ranked
WHERE id IN (5, 6);

SELECT 'public-spilled ' ||
       (bm25_spill_index('multi_field_rank_idx') > 0)::text;
\set label public-spilled-weight-three
\set weight 3.0
\set oracle '0:3:run;1:1:err -1042'
\i test/sql/multi_field_rank_check.sql

-- Planner subplan traversal: an index-backed multi-clause v3 ranking
-- nested in a MATERIALIZED CTE lives in the plan's subplan list, not the main
-- plan tree, so the planner must descend into that subplan to rewrite the
-- ordered scan's resjunk score projection.  Without the descent the multi-clause
-- value is scored standalone and raises FEATURE_NOT_SUPPORTED; with it the CTE
-- ranks by the index scan and returns the weighted top-three (doc 1 wins on its
-- body contribution, then the title-only docs in ctid order).  The scalar
-- subquery (InitPlan) form of this descent is already covered above by
-- public-cross-field-winner and public-missing-title.
SELECT 'public-cte-subplan-top3 ' || (
    WITH ranked AS MATERIALIZED (
        SELECT id
        FROM multi_field_rank_docs
        ORDER BY multi_field_rank_docs <@> bm25_query(
            'multi_field_rank_idx',
            bm25_field('title', 'running', 3.0),
            bm25_field('body', 'ERR-1042', 1.0)
        )
        LIMIT 3
    )
    SELECT string_agg(id::text, ',' ORDER BY id) FROM ranked
);

-- Merge/compaction lifecycle through the public path: a compaction
-- pass rewrites the published segments, repacking field-qualified postings,
-- field-major fieldnorms and per-field statistics into one new segment.  The
-- weighted public query must still agree with the oracle afterwards, so the
-- levels are asserted before and after to prove a merge actually ran rather
-- than leaving the earlier single segment in place.
INSERT INTO multi_field_rank_docs VALUES
    (7, 'running deep', 'ERR-1042 deep'),
    (8, 'other deep', NULL);
SELECT 'public-merge-spilled ' ||
       (bm25_spill_index('multi_field_rank_idx') > 0)::text;
SELECT 'public-merge-levels-before ' ||
       bm25_level_counts('multi_field_rank_idx'::regclass)::text;
SELECT 'public-merge-forced ' ||
       (bm25_force_merge('multi_field_rank_idx')::text = '')::text;
SELECT 'public-merge-levels-after ' ||
       bm25_level_counts('multi_field_rank_idx'::regclass)::text;
\set label public-merged-weight-three
\set weight 3.0
\set oracle '0:3:run;1:1:err -1042'
\i test/sql/multi_field_rank_check.sql

RESET enable_seqscan;
DROP FUNCTION oracle_field_rank(text);
DROP TABLE multi_field_rank_docs CASCADE;
\set ECHO all

\t
\a

RESET pg_textsearch.memtable_cache_enabled;
RESET pg_textsearch.memtable_pages_threshold;
-- A same-analyzer Boolean path must not interpret a body clause as a
-- title clause or discard the weighted request's field binding.
SET default_text_search_config = 'simple';
SET enable_seqscan = off;
CREATE TABLE mf_rank_boolean (id integer, title text, body text);
INSERT INTO mf_rank_boolean VALUES
    (1, 'alpha', 'beta'), (2, 'beta', 'alpha'), (3, 'alpha', 'alpha');
CREATE INDEX mf_rank_boolean_idx ON mf_rank_boolean USING bm25(title, body)
    WITH (text_config='simple');
DO $$
DECLARE
    ids integer[];
BEGIN
    FOR pass IN 1..2 LOOP
    SELECT array_agg(id) INTO ids FROM (
        SELECT id FROM mf_rank_boolean
        WHERE title @@ 'alpha'::tsquery
        ORDER BY mf_rank_boolean <@> bm25_query(
            'mf_rank_boolean_idx', bm25_field('body', 'alpha'))
        LIMIT 10
    ) ranked;
    IF ids IS DISTINCT FROM ARRAY[3,1] THEN
        RAISE EXCEPTION 'weighted Boolean field binding: %', ids;
    END IF;
    SELECT array_agg(id) INTO ids FROM (
        SELECT id FROM mf_rank_boolean
        WHERE title @@ to_tsquery('alpha')
        ORDER BY mf_rank_boolean <@> bm25_query(
            'mf_rank_boolean_idx', bm25_field('body', 'alpha'))
        LIMIT 10
    ) ranked;
    IF ids IS DISTINCT FROM ARRAY[3,1] THEN
        RAISE EXCEPTION 'weighted fallback field binding: %', ids;
    END IF;
    SELECT array_agg(id) INTO ids FROM (
        SELECT id FROM mf_rank_boolean
        WHERE body @@ 'alpha'::tsquery
        ORDER BY title <@> to_bm25query('alpha', 'mf_rank_boolean_idx')
        LIMIT 10
    ) ranked;
    IF ids IS DISTINCT FROM ARRAY[3,2] THEN
        RAISE EXCEPTION 'legacy Boolean field binding: %', ids;
    END IF;
    IF pass = 1 THEN
        PERFORM bm25_spill_index('mf_rank_boolean_idx');
    END IF;
    END LOOP;
END $$;
DROP TABLE mf_rank_boolean;
-- A heap fallback uses the requested field's text, analyzer and sparse
-- statistics, including a zero score when that field is NULL.
CREATE TABLE mf_rank_fallback (id integer, title text, body text);
INSERT INTO mf_rank_fallback VALUES
    (1, 'running', 'noise noise'), (2, 'other', NULL),
    (3, 'running', 'run'), (4, 'running', NULL);
CREATE INDEX mf_rank_fallback_idx ON mf_rank_fallback USING bm25(
    title text_bm25_ops(text_config='simple'),
    body text_bm25_ops(text_config='english'));
DO $$
DECLARE
    ids integer[];
    mismatches integer;
    plan jsonb;
BEGIN
    EXECUTE $plan$
        EXPLAIN (FORMAT JSON, COSTS OFF)
        SELECT id FROM mf_rank_fallback
        WHERE title @@ to_tsquery('running')
        ORDER BY mf_rank_fallback <@> bm25_query(
            'mf_rank_fallback_idx', bm25_field('body', 'running', 2.0))
        LIMIT 10
    $plan$ INTO plan;
    IF NOT jsonb_path_exists(plan, '$.**."Node Type" ? (@ == "Seq Scan")')
       OR NOT jsonb_path_exists(plan, '$.**."Node Type" ? (@ == "Sort")') THEN
        RAISE EXCEPTION 'expected conservative heap fallback: %', plan;
    END IF;
    SELECT array_agg(id) INTO ids FROM (
        SELECT id FROM mf_rank_fallback
        WHERE title @@ to_tsquery('running')
        ORDER BY mf_rank_fallback <@> bm25_query(
            'mf_rank_fallback_idx', bm25_field('body', 'running', 2.0))
        LIMIT 10
    ) ranked;
    IF ids IS DISTINCT FROM ARRAY[3,1,4] THEN
        RAISE EXCEPTION 'fallback analyzer/text/NULL binding: %', ids;
    END IF;
    WITH ranked AS MATERIALIZED (
        SELECT id, mf_rank_fallback <@> bm25_query(
            'mf_rank_fallback_idx', bm25_field('body', 'running', 2.0)) AS score
        FROM mf_rank_fallback
        WHERE title @@ to_tsquery('running')
        ORDER BY mf_rank_fallback <@> bm25_query(
            'mf_rank_fallback_idx', bm25_field('body', 'running', 2.0))
        LIMIT 10
    )
    SELECT count(*) INTO mismatches FROM ranked r
    JOIN mf_rank_fallback d USING (id)
    WHERE r.score IS DISTINCT FROM COALESCE(
        d <@> bm25_query(
            'mf_rank_fallback_idx', bm25_field('body', 'running', 2.0)), 0.0);
    IF mismatches != 0 THEN
        RAISE EXCEPTION 'fallback field statistics/weight: %', mismatches;
    END IF;
    -- Standalone evaluation still scores its supplied scalar, not the
    -- indexed row's body. This title matches; its body does not.
    IF NOT (SELECT
        title <@> to_bm25query('running', 'mf_rank_fallback_idx') < 0
        AND mf_rank_fallback <@> bm25_query(
            'mf_rank_fallback_idx', bm25_field('body', 'running', 2.0)) = 0
        FROM mf_rank_fallback WHERE id = 1) THEN
        RAISE EXCEPTION 'standalone scalar input was rebound';
    END IF;
END $$;
-- Do not silently score the anchor when a subquery hides the indexed row.
SELECT id FROM (
    SELECT id, title FROM mf_rank_fallback OFFSET 0
) projected
ORDER BY projected <@> bm25_query(
    'mf_rank_fallback_idx', bm25_field('body', 'running'))
LIMIT 10;
-- Exposing the field under another column number must not bind that column.
SELECT id, b, title FROM (
    SELECT id, body AS b, title FROM mf_rank_fallback OFFSET 0
) projected
ORDER BY projected <@> bm25_query(
    'mf_rank_fallback_idx', bm25_field('body', 'running'))
LIMIT 10;
SET plan_cache_mode = force_generic_plan;
PREPARE mf_rank_projected(bm25query) AS
SELECT id, b, title FROM (
    SELECT id, body AS b, title FROM mf_rank_fallback OFFSET 0
) projected
ORDER BY title <@> $1
LIMIT 10;
EXECUTE mf_rank_projected(
    to_bm25query('running', 'mf_rank_fallback_idx'));
DEALLOCATE mf_rank_projected;
RESET plan_cache_mode;
CREATE TEMP TABLE mf_rank_wrong_table AS SELECT * FROM mf_rank_fallback;
SELECT id, body FROM mf_rank_wrong_table
ORDER BY mf_rank_wrong_table <@> bm25_query(
    'mf_rank_fallback_idx', bm25_field('body', 'running'))
LIMIT 10;
DROP TABLE mf_rank_wrong_table;
-- A score is ranked, or bound to a ranking's row, only in the query whose
-- ORDER BY names it.  An equal expression in another subquery, CTE or
-- UNION ALL branch of the statement scores like the same projection alone.
CREATE TEMP TABLE mf_scope_alone AS
SELECT id, title <@> to_bm25query('running', 'mf_rank_fallback_idx') AS s
FROM mf_rank_fallback;
SELECT (SELECT title <@> to_bm25query('running', 'mf_rank_fallback_idx')
        FROM mf_rank_fallback WHERE id = 1)
       = (SELECT s FROM mf_scope_alone WHERE id = 1) AS sublink_alone,
       (SELECT id FROM mf_rank_fallback
        ORDER BY mf_rank_fallback <@> bm25_query('mf_rank_fallback_idx',
            bm25_field('body', 'running', 2.0))
        LIMIT 1) AS top_id;
SELECT u.s = a.s AS union_alone
FROM (SELECT 1 AS branch, id,
             title <@> to_bm25query('running', 'mf_rank_fallback_idx') AS s
      FROM mf_rank_fallback WHERE id = 1
      UNION ALL
      (SELECT 2, id, id::float8 FROM mf_rank_fallback
       ORDER BY mf_rank_fallback <@> bm25_query('mf_rank_fallback_idx',
           bm25_field('body', 'running', 2.0))
       LIMIT 1)) u
JOIN mf_scope_alone a USING (id)
WHERE u.branch = 1;
WITH r AS (
    SELECT id, title FROM mf_rank_fallback
    ORDER BY mf_rank_fallback <@> bm25_query('mf_rank_fallback_idx',
        bm25_field('body', 'running', 2.0))
    LIMIT 10)
SELECT r.id, title <@> to_bm25query('running', 'mf_rank_fallback_idx')
           = a.s AS cte_alone
FROM r JOIN mf_scope_alone a USING (id) ORDER BY r.id;
WITH r AS (
    SELECT title, id FROM mf_rank_fallback
    ORDER BY mf_rank_fallback <@> bm25_query('mf_rank_fallback_idx',
        bm25_field('body', 'running', 2.0))
    LIMIT 10)
SELECT r.id, title <@> to_bm25query('running', 'mf_rank_fallback_idx')
           = a.s AS cte_alone
FROM r JOIN mf_scope_alone a USING (id) ORDER BY r.id;
DROP TABLE mf_scope_alone;
-- An aggregate scores each partition's rows with that leaf's index even
-- beside a ranking of the same table.
SET client_min_messages = warning;
CREATE TABLE mf_scope_parts (id int, content text) PARTITION BY LIST (id);
CREATE TABLE mf_scope_parts_a PARTITION OF mf_scope_parts
    FOR VALUES IN (1, 2);
CREATE TABLE mf_scope_parts_b PARTITION OF mf_scope_parts
    FOR VALUES IN (3, 4);
INSERT INTO mf_scope_parts VALUES
    (1, 'alpha beta'), (2, 'beta'), (3, 'alpha'), (4, 'gamma');
CREATE INDEX mf_scope_parts_idx ON mf_scope_parts USING bm25(content)
    WITH (text_config = 'simple');
RESET client_min_messages;
CREATE TEMP TABLE mf_scope_parts_alone AS
SELECT avg(content <@> to_bm25query('alpha', 'mf_scope_parts_idx')) AS s
FROM mf_scope_parts;
SELECT (SELECT avg(content <@> to_bm25query('alpha', 'mf_scope_parts_idx'))
        FROM mf_scope_parts)
       = (SELECT s FROM mf_scope_parts_alone) AS aggregate_alone,
       (SELECT id FROM mf_scope_parts
        ORDER BY content <@> to_bm25query('alpha', 'mf_scope_parts_idx')
        LIMIT 1) AS top_id;
DROP TABLE mf_scope_parts, mf_scope_parts_alone;
\set mf_score 'title <@> to_bm25query(''running'', ''mf_rank_fallback_idx'')'
\set mf_rows 'SELECT id, ' :mf_score ' AS s FROM mf_rank_fallback'
-- A scalar aggregate or window must not borrow the outer ranking's field.
SELECT array_agg(id ORDER BY m,id) AS aggregate_order FROM (
    SELECT id, :mf_score AS s, max(:mf_score) AS m
    FROM mf_rank_fallback GROUP BY id,title,body ORDER BY s,id
) r \gset
\echo Scalar aggregate order: :aggregate_order
SELECT array_agg(id ORDER BY pos) AS window_only FROM (
    SELECT id, row_number() OVER (ORDER BY :mf_score,id) pos
    FROM mf_rank_fallback ORDER BY id
) r \gset
\echo Scalar window alone: :window_only
SELECT array_agg(id ORDER BY pos) AS window_order,
       array_agg(id ORDER BY s,id) AS rank_order FROM (
    SELECT id, :mf_score AS s, row_number() OVER (ORDER BY :mf_score,id) pos
    FROM mf_rank_fallback ORDER BY s,id
) r \gset
\echo Scalar window order: :window_order outer ranking: :rank_order
SET plan_cache_mode = force_generic_plan;
PREPARE mf_group_window(bm25query) AS
SELECT array_agg(id ORDER BY pos) AS window_order,
       array_agg(id ORDER BY s,id) AS rank_order FROM (
    SELECT id, title <@> $1 AS s,
           row_number() OVER (ORDER BY title <@> $1,id) pos
    FROM mf_rank_fallback GROUP BY id,title,body ORDER BY s,id
) r;
EXECUTE mf_group_window(to_bm25query('running',
    'mf_rank_fallback_idx')) \gset
\echo Grouped window order: :window_order outer ranking: :rank_order
DEALLOCATE mf_group_window;
-- Pull-up and grouping the score itself must not merge the two uses.
SET enable_seqscan = on;
SET enable_indexscan = off;
\set mf_gw 'SELECT id, title <@> $1 AS s, row_number() OVER (ORDER BY title <@> $1,id) pos'
\set mf_gq 'to_bm25query(''running'',''mf_rank_fallback_idx'')'
PREPARE mf_gw_cte(bm25query) AS
WITH v AS (SELECT * FROM mf_rank_fallback)
SELECT array_agg(id ORDER BY pos) AS w, array_agg(id ORDER BY s,id) AS r
FROM (:mf_gw FROM v GROUP BY id,title,body ORDER BY s) g;
EXECUTE mf_gw_cte(:mf_gq) \gset
\echo Grouped CTE window: :w ranking: :r
DEALLOCATE mf_gw_cte;
PREPARE mf_gw_key(bm25query) AS
SELECT array_agg(id ORDER BY pos) AS w, array_agg(id ORDER BY s,id) AS r
FROM (:mf_gw FROM mf_rank_fallback GROUP BY id,title,body,s ORDER BY s) g;
EXECUTE mf_gw_key(:mf_gq) \gset
\echo Grouped score window: :w ranking: :r
DEALLOCATE mf_gw_key;
SELECT :mf_score AS s, row_number() OVER (ORDER BY :mf_score)
FROM mf_rank_fallback GROUP BY s ORDER BY s;
-- Wrapping a shared rank does not make the scalar title a grouping key.
SELECT (:mf_score)+0 AS s, row_number() OVER (ORDER BY (:mf_score)+0)
FROM mf_rank_fallback GROUP BY s ORDER BY s;
SELECT :mf_score AS s, row_number() OVER (PARTITION BY (:mf_score)+0)
FROM mf_rank_fallback GROUP BY s ORDER BY s;
SELECT array_agg(id ORDER BY pos) AS w, array_agg(id ORDER BY s,id) AS r
FROM (
    SELECT id, :mf_score AS s,
           row_number() OVER (ORDER BY (:mf_score)+0,id) pos
    FROM mf_rank_fallback GROUP BY id,title,body,s ORDER BY s
) g \gset
\echo Wrapped window: :w ranking: :r
-- Only legacy values can reuse the grouped rank without the input text.
PREPARE mf_shared(bm25query) AS
SELECT array_agg(pos ORDER BY s) AS positions FROM (
    SELECT title <@> $1 AS s, row_number() OVER (ORDER BY title <@> $1) pos
    FROM mf_rank_fallback GROUP BY s ORDER BY s
) w;
EXECUTE mf_shared(to_bm25query('running','mf_rank_fallback_idx')) \gset
\echo Legacy grouped window: :positions
EXECUTE mf_shared(:mf_gq);
DEALLOCATE mf_shared;
PREPARE mf_wrapped(bm25query) AS
SELECT array_agg(pos ORDER BY s) AS positions FROM (
    SELECT (title <@> $1)+0 AS s,
           row_number() OVER (ORDER BY (title <@> $1)+0) pos
    FROM mf_rank_fallback GROUP BY s ORDER BY s
) w;
EXECUTE mf_wrapped(to_bm25query('running','mf_rank_fallback_idx')) \gset
\echo Wrapped grouped window: :positions
EXECUTE mf_wrapped(:mf_gq);
DEALLOCATE mf_wrapped;
-- Reuse the grouped legacy score, not its ungrouped input, alongside
-- a typed score whose scalar text is available to the window.
CREATE TEMP TABLE mf_win(ordinary text, title text, body text);
INSERT INTO mf_win VALUES
    ('running','running','noise'), ('noise','noise','running'),
    ('other','noise','running'), ('running','running long','running');
CREATE INDEX mf_win_l ON mf_win USING bm25(ordinary)
    WITH (text_config='simple');
CREATE INDEX mf_win_t ON mf_win USING bm25(title,body)
    WITH (text_config='simple');
\set mf_l 'ordinary <@> to_bm25query(''running'',''mf_win_l'')'
\set mf_t 'title <@> to_bm25query(''running'',''mf_win_t'')'
SELECT array_agg(pos ORDER BY l,t,title) AS positions FROM (
    SELECT :mf_l AS l, :mf_t AS t, title,
           row_number() OVER (ORDER BY (:mf_l)+(:mf_t),title,body) pos
    FROM mf_win GROUP BY l,title,body ORDER BY l,t,title
) w \gset
\echo Mixed window: :positions
-- The grouped expression supplies the text without its raw column.
\set mf_lq 'to_bm25query(''running'',''mf_win_l'')'
\set mf_low 'lower(ordinary) <@> ' :mf_lq
SELECT array_agg(n ORDER BY pos) AS sizes FROM (
    SELECT :mf_low AS s, count(*) AS n,
           row_number() OVER (ORDER BY :mf_low,lower(ordinary)) pos
    FROM mf_win GROUP BY lower(ordinary),s ORDER BY s
) w \gset
\echo Grouped expression window: :sizes
-- Sorting the GROUPING bitmap must not turn the scalar group key into a
-- rank. The two titles for body 'running' score differently as text.
SELECT array_agg(n ORDER BY mask,body,n) AS sizes FROM (
    SELECT body, grouping(:mf_t) AS mask, count(*) AS n FROM mf_win
    GROUP BY GROUPING SETS ((body,:mf_t),(body)) ORDER BY mask,body,n
) w \gset
\echo Grouping mask: :sizes
-- The window needs only the bitmap, not the ungrouped scalar input.
SELECT array_agg(pos ORDER BY s) AS ranks FROM (
    SELECT :mf_t AS s, dense_rank() OVER (ORDER BY grouping(:mf_t)) pos
    FROM mf_win GROUP BY GROUPING SETS ((:mf_t),()) ORDER BY s
) w \gset
\echo Grouping mask window: :ranks
DROP TABLE mf_win;
-- Only the rank is nullable in the second grouping set, not its field.
SELECT count(*) AS rows, count(s) AS ranks, max(pos) AS last FROM (
    SELECT id, :mf_score AS s, row_number() OVER (ORDER BY :mf_score,id) pos
    FROM mf_rank_fallback GROUP BY GROUPING SETS ((id,title,body,s),
                                                 (id,title,body))
    ORDER BY s,id
) w \gset
\echo Grouped window sets: :rows rows :ranks ranks last position :last
-- Every arm has the same source, even when the index is a parameter.
PREPARE mf_having(bm25query) AS
SELECT title, count(*) AS n FROM (
    SELECT title FROM mf_rank_fallback
    UNION ALL SELECT title FROM mf_rank_fallback
) u GROUP BY title HAVING title <@> $1 < 0;
EXECUTE mf_having(to_bm25query('running','mf_rank_fallback_idx')) \gset
\echo Same-source UNION ALL: :title rows: :n
DEALLOCATE mf_having;
-- Both columns supply scalar text. Validate every arm, not just the first.
\set mf_first 'to_bm25query(''running'',''mf_rank_fallback_idx'')'
PREPARE mf_columns(bm25query) AS
SELECT x, count(*) AS n FROM (
    SELECT title AS x FROM mf_rank_fallback
    UNION ALL SELECT body FROM mf_rank_fallback
) u GROUP BY x HAVING x <@> $1 < 0;
EXECUTE mf_columns(:mf_first) \gset
\echo Grouped covered columns: :x rows: :n
EXECUTE mf_columns(to_bm25query('running','mf_rank_fallback_idx'));
DEALLOCATE mf_columns;
CREATE TEMP TABLE mf_suffix(suffix text);
INSERT INTO mf_suffix VALUES (' tail');
PREPARE mf_joined(bm25query) AS
SELECT count(*) AS n FROM mf_rank_fallback CROSS JOIN mf_suffix
GROUP BY title,suffix HAVING (title || suffix) <@> $1 < 0;
EXECUTE mf_joined(:mf_first) \gset
\echo Computed joined text: :n
EXECUTE mf_joined(to_bm25query('running','mf_rank_fallback_idx')) \gset
\echo Legacy computed joined text: :n
DEALLOCATE mf_joined;
-- Computed text in different arms needs no common physical table.
SELECT count(*) AS n FROM (
    SELECT lower(title) AS x FROM mf_rank_fallback
    UNION ALL SELECT lower(trim(suffix)) FROM mf_suffix
) u GROUP BY x HAVING x <@> to_bm25query('running','mf_rank_fallback_idx') < 0
\gset
\echo Computed union rows: :n
-- A legacy scalar accepts unrelated text; typed queries check both tables.
PREPARE mf_mixed(bm25query) AS
SELECT count(x <@> $1) AS n FROM (
    SELECT title AS x FROM mf_rank_fallback UNION ALL SELECT suffix FROM mf_suffix
) u;
EXECUTE mf_mixed(to_bm25query('running','mf_rank_fallback_idx')) \gset
\echo Mixed scalar rows: :n
EXECUTE mf_mixed(:mf_first);
DEALLOCATE mf_mixed;
DROP TABLE mf_suffix;
ALTER TABLE mf_rank_fallback ADD COLUMN note text DEFAULT 'running';
WITH v AS MATERIALIZED (SELECT note FROM mf_rank_fallback)
SELECT note, count(*) FROM v GROUP BY note HAVING note <@> :mf_first < 0;
PREPARE mf_uncovered(bm25query) AS
SELECT x, count(*) FROM (
    SELECT title AS x FROM mf_rank_fallback
    UNION ALL SELECT note FROM mf_rank_fallback
) u GROUP BY x HAVING x <@> $1 < 0;
EXECUTE mf_uncovered(:mf_first);
DEALLOCATE mf_uncovered;
-- An Append can hide the same uncovered column even without grouping.
SELECT x <@> :mf_first FROM (
    SELECT title AS x FROM mf_rank_fallback
    UNION ALL SELECT note FROM mf_rank_fallback
) u;
WITH v AS MATERIALIZED (SELECT note FROM mf_rank_fallback)
SELECT note <@> :mf_first FROM v;
-- Materialization must not hide an uncovered or non-leading rank anchor.
PREPARE mf_hidden(bm25query) AS
WITH v AS MATERIALIZED (SELECT note FROM mf_rank_fallback)
SELECT note <@> $1 AS s FROM v ORDER BY s;
PREPARE mf_nonleading(bm25query) AS
WITH v AS MATERIALIZED (SELECT body FROM mf_rank_fallback)
SELECT body <@> $1 AS s FROM v ORDER BY s;
PREPARE mf_inline(bm25query) AS
SELECT note <@> $1 AS s FROM (SELECT note FROM mf_rank_fallback) v ORDER BY s;
EXECUTE mf_hidden(:mf_first);
EXECUTE mf_nonleading(:mf_first);
EXECUTE mf_inline(:mf_first);
SET plan_cache_mode = force_custom_plan;
EXECUTE mf_hidden(:mf_first);
EXECUTE mf_nonleading(:mf_first);
EXECUTE mf_inline(:mf_first);
DEALLOCATE mf_inline;
DEALLOCATE mf_hidden;
DEALLOCATE mf_nonleading;
SET plan_cache_mode = force_generic_plan;
WITH v AS MATERIALIZED (
    SELECT z.x FROM mf_rank_fallback p CROSS JOIN LATERAL (SELECT p.note AS x) z
)
SELECT x <@> :mf_first FROM v;
-- A modifying CTE exposes RETURNING, not the assignment expression.
CREATE TEMP TABLE mf_update(title text, note text);
INSERT INTO mf_update VALUES ('other','running');
CREATE INDEX mf_update_idx ON mf_update USING bm25(title)
    WITH (text_config='simple');
\set mf_update_q 'to_bm25query(''running'',''mf_update_idx'')'
WITH v AS (UPDATE mf_update SET title=note RETURNING title)
SELECT title <@> :mf_update_q AS updated_score FROM v \gset
\echo Updated title: :updated_score
WITH v AS (UPDATE mf_update SET title=title RETURNING note)
SELECT note <@> :mf_update_q FROM v;
DROP TABLE mf_update;
ALTER TABLE mf_rank_fallback DROP COLUMN note;
-- A fixed index can score computed text from a relation-free union.
SELECT count(*) AS n FROM (
    SELECT 'running'::text UNION ALL SELECT 'running'::text
) s(x) GROUP BY x
HAVING lower(x) <@> to_bm25query('running','mf_rank_fallback_idx') < 0
\gset
\echo Literal union rows: :n
-- A recursive arm can read the same physical column as its seed.
PREPARE mf_recursive(bm25query) AS
WITH RECURSIVE r AS (
    SELECT title,id FROM mf_rank_fallback WHERE id=1
    UNION ALL
    SELECT d.title,d.id FROM mf_rank_fallback d JOIN r ON d.id=r.id+1
) SELECT title, count(*) AS n FROM r GROUP BY title HAVING title <@> $1 < 0;
EXECUTE mf_recursive(to_bm25query('running',
    'mf_rank_fallback_idx')) \gset
\echo Recursive same-source rows: :n
DEALLOCATE mf_recursive;
WITH RECURSIVE r AS (
    SELECT title,id FROM mf_rank_fallback WHERE id=1
    UNION ALL SELECT r.title,r.id+1 FROM r WHERE id<2
) SELECT count(*) AS n FROM r GROUP BY title HAVING title <@> :mf_first < 0
\gset
\echo Recursive pass-through rows: :n
RESET enable_indexscan;
SET enable_seqscan = off;
RESET plan_cache_mode;
-- ORDER BY an output score ranks that column in every contributing leaf.
\set mf_left :mf_rows ' WHERE id <= 2'
\set mf_right :mf_rows ' WHERE id > 2'
SET enable_seqscan = on;
SET enable_indexscan = off;
SELECT jsonb_agg(r) AS mf_bound FROM (:mf_rows ORDER BY s, id) r \gset
RESET enable_indexscan;
SET enable_seqscan = off;
SELECT :'mf_bound'::jsonb @> '[{"id":4,"s":0}]' AS null_body_zero;
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS union_bound
FROM (:mf_left UNION :mf_right ORDER BY s, id) r;
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS intersect_bound
FROM (:mf_rows INTERSECT :mf_rows ORDER BY s, id) r;
-- The exclusion compares scalar text; it never supplies the sort key.
SET enable_indexscan = off;
SELECT 0::float8 AS kept
EXCEPT SELECT :mf_score FROM mf_rank_fallback WHERE id=1
ORDER BY kept \gset
RESET enable_indexscan;
SELECT 0::float8 AS kept_default
EXCEPT SELECT :mf_score FROM mf_rank_fallback WHERE id=1
ORDER BY kept_default \gset
\echo Scalar exclusion: :kept :kept_default
-- Pulling up the projection must not turn the comparison into a rank.
SET enable_hashagg = off;
SELECT count(*) AS retained FROM (
    SELECT 0::float8 AS s EXCEPT SELECT s FROM (:mf_rows) d ORDER BY s
) e \gset
WITH d AS NOT MATERIALIZED (:mf_rows)
SELECT count(*) AS inline_retained FROM (
    SELECT 0::float8 AS s EXCEPT SELECT s FROM d ORDER BY s
) e \gset
\echo Projected scalar exclusion: :retained inlined: :inline_retained
-- Each inlined reference has its own role. Row 3's body ranks like
-- row 1's scalar title, not like row 1's body.
\set mf_except 'SELECT s FROM d WHERE id=3 EXCEPT SELECT s FROM d WHERE id=1'
SELECT count(*) AS expanded FROM (
    SELECT s FROM (:mf_rows) a WHERE id=3
    EXCEPT SELECT s FROM (:mf_rows) b WHERE id=1 ORDER BY s
) e \gset
WITH d AS NOT MATERIALIZED (:mf_rows)
SELECT count(*) AS shared FROM (:mf_except ORDER BY s) e \gset
SET enable_indexscan = off;
WITH a AS (:mf_rows), d AS NOT MATERIALIZED (SELECT * FROM a)
SELECT count(*) AS chained FROM (:mf_except ORDER BY s) e \gset
-- Both titles match and neither body does. Only the left score is zero.
WITH d AS NOT MATERIALIZED (:mf_rows)
SELECT count(*) AS kept FROM (
    SELECT s FROM d WHERE id=1 EXCEPT SELECT s FROM d WHERE id=4 ORDER BY s
) e \gset
-- A volatile CTE still computes one value shared by both references.
WITH d AS NOT MATERIALIZED (
    SELECT id, :mf_score AS s, random() FROM mf_rank_fallback
)
SELECT count(*) AS stored FROM (:mf_except ORDER BY s) e \gset
RESET enable_indexscan;
RESET enable_hashagg;
\echo Exclusion rows: :expanded shared: :shared chained: :chained
\echo Distinct roles: :kept stored: :stored
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS nested_from_bound
FROM (SELECT * FROM ((:mf_left UNION :mf_right) INTERSECT :mf_rows) u
      ORDER BY s, id) r;
WITH u AS MATERIALIZED (:mf_left UNION :mf_right)
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS cte_bound
FROM (SELECT * FROM u ORDER BY s, id) r;
-- The bigint leaf prevents UNION ALL flattening.
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS union_all_bound
FROM (:mf_left UNION ALL
      SELECT id::bigint, :mf_score FROM mf_rank_fallback WHERE id > 2
      ORDER BY s, id) r;
-- A flattened UNION ALL ranks every appended leaf the same way.
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS flat_union_all_bound
FROM (:mf_left UNION ALL :mf_right ORDER BY s, id) r;
-- A DISTINCT or grouped subquery or leaf still ranks each scanned row.
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS distinct_sub_bound
FROM (SELECT * FROM (SELECT DISTINCT id, :mf_score AS s
                     FROM mf_rank_fallback) x ORDER BY s, id) r;
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS group_sub_bound
FROM (SELECT * FROM (:mf_rows GROUP BY 1, 2) x ORDER BY s, id) r;
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS distinct_leaf_bound
FROM ((SELECT DISTINCT id, :mf_score AS s FROM mf_rank_fallback
       WHERE id <= 2) UNION :mf_right ORDER BY s, id) r;
-- A qual-free UNION ALL is pulled up into the outer query.
SELECT * FROM (:mf_rows UNION ALL :mf_rows) u ORDER BY s, id;
SET enable_seqscan = on;
SET enable_indexscan = off;
SELECT * FROM (:mf_rows UNION ALL :mf_rows) u ORDER BY s, id;
RESET enable_indexscan;
SET enable_seqscan = off;
-- A recursive CTE ranks the rows its base term scanned.
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS recursive_cte_bound
FROM (WITH RECURSIVE c(id, s) AS (
          SELECT id, :mf_score FROM mf_rank_fallback
          UNION ALL SELECT id, s FROM c WHERE false)
      SELECT * FROM c ORDER BY s, id) r;
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS recursive_cte_permuted_bound
FROM (WITH RECURSIVE c(id, s, x, n) AS (
          SELECT id, 0::float8, :mf_score, 0 FROM mf_rank_fallback
          UNION ALL SELECT id, x, x, n + 1 FROM c WHERE n < 1)
      SELECT id, s FROM c WHERE n = 1 ORDER BY s, id) r;
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS recursive_cte_rotated_bound
FROM (WITH RECURSIVE c(id, s, x, y, n) AS (
          SELECT id, 0::float8, 0::float8, :mf_score, 0 FROM mf_rank_fallback
          UNION ALL SELECT id, x, y, s, n + 1 FROM c WHERE n < 2)
      SELECT id, s FROM c WHERE n = 2 ORDER BY s, id) r;
-- Following sort-key columns stays linear in densely self-referencing CTEs.
SET statement_timeout = '10s';
DO $$
DECLARE
    total text := (SELECT string_agg('c' || i, ' + ' ORDER BY i)
                   FROM generate_series(1, 14) i);
    score text := ', (SELECT min(title <@> to_bm25query(''running'', '
                  '''mf_rank_fallback_idx'')) FROM mf_rank_fallback) FROM ';
    q     text;
BEGIN
    SELECT format('WITH RECURSIVE r(%s, n) AS (SELECT %s, 0 UNION ALL '
                  'SELECT %s, n + 1 FROM r WHERE n < 2) '
                  'SELECT r.c1%sr ORDER BY r.c1',
                  string_agg('c' || i, ', ' ORDER BY i),
                  string_agg('0::float8', ', '),
                  string_agg(total, ', '), score)
    INTO q FROM generate_series(1, 14) i;
    EXECUTE 'EXPLAIN (COSTS OFF) ' || q;
    SELECT format('WITH c0 AS MATERIALIZED (SELECT 0::float8 AS s), %s '
                  'SELECT s%sc40 ORDER BY s',
                  string_agg(format('c%s AS MATERIALIZED (SELECT a.s + b.s '
                                    'AS s FROM c%s a, c%s b)', i, i - 1,
                                    i - 1), ', ' ORDER BY i), score)
    INTO q FROM generate_series(1, 40) i;
    EXECUTE 'EXPLAIN (COSTS OFF) ' || q;
    SELECT format('SELECT f40.s%s(SELECT 0::float8) f0(s), %s ORDER BY f40.s',
                  score, string_agg(format('abs(f%s.s + f%s.s) f%s(s)',
                                           i - 1, i - 1, i), ', '
                                    ORDER BY i))
    INTO q FROM generate_series(1, 40) i;
    EXECUTE 'EXPLAIN (COSTS OFF) ' || q;
    SELECT format('SELECT l.x%s(SELECT id, 0::float8 AS s FROM '
                  'mf_rank_fallback) a, LATERAL (SELECT f40.s AS x FROM '
                  'abs(a.s) f0(s), %s) l ORDER BY l.x',
                  score, string_agg(format('abs(f%s.s + f%s.s) f%s(s)',
                                           i - 1, i - 1, i), ', '
                                    ORDER BY i))
    INTO q FROM generate_series(1, 40) i;
    EXECUTE 'EXPLAIN (COSTS OFF) ' || q;
END $$;
RESET statement_timeout;
-- Repeated projections through non-flattened subqueries must not multiply
-- plan-level source resolution work.
DO $$
DECLARE
    q text := 'SELECT title FROM mf_rank_fallback WHERE id = 1';
    v boolean;
BEGIN
    FOR i IN 1..6 LOOP
        q := format('SELECT x || x || x AS title FROM (%s OFFSET 0) s(x)', q);
    END LOOP;
    EXECUTE 'EXPLAIN (COSTS OFF) SELECT title <@> '
            'to_bm25query(''running'', ''mf_rank_fallback_idx'') '
            'FROM (' || q || ') s ORDER BY 1';

    q := 'SELECT title FROM mf_rank_fallback WHERE id = 1';
    FOR i IN 1..6 LOOP
        q := format('SELECT x || x AS title FROM (%s OFFSET 0) s(x)', q);
    END LOOP;
    EXECUTE 'SELECT (title <@> to_bm25query(''running'', '
            '''mf_rank_fallback_idx'')) IS NOT NULL FROM (' || q ||
            ') s ORDER BY 1 LIMIT 1' INTO v;
    IF v IS DISTINCT FROM true THEN
        RAISE EXCEPTION 'deep subquery score changed';
    END IF;
END $$;
-- A much deeper nest stops at the walk budget well before the timeout,
-- which only guards against an unbounded walk.
SET statement_timeout = '60s';
DO $$
DECLARE
    q text := 'SELECT title FROM mf_rank_fallback WHERE id = 1';
BEGIN
    FOR i IN 1..18 LOOP
        q := format('SELECT x || x || x AS title FROM (%s OFFSET 0) s(x)', q);
    END LOOP;
    EXECUTE 'EXPLAIN (COSTS OFF) SELECT title <@> '
            'to_bm25query(''running'', ''mf_rank_fallback_idx'') '
            'FROM (' || q || ') s ORDER BY 1';
    RAISE EXCEPTION 'deep subquery walk was not bounded';
EXCEPTION
    WHEN feature_not_supported THEN NULL;
END $$;
RESET statement_timeout;
-- Repeated NOT MATERIALIZED references exercise both expression and
-- UNION ALL provenance without changing the winning score.
DO $$
DECLARE
    defs text := 'c0 AS NOT MATERIALIZED (SELECT title <@> '
                 'to_bm25query(''running'', ''mf_rank_fallback_idx'') '
                 'AS s FROM mf_rank_fallback WHERE id = 1)';
    q text;
    v boolean;
BEGIN
    FOR i IN 1..6 LOOP
        defs := defs || format(', c%s AS NOT MATERIALIZED '
                '(SELECT a.s + b.s AS s FROM c%s a, c%s b)',
                i, i - 1, i - 1);
    END LOOP;
    q := format('WITH %s SELECT s IS NOT NULL FROM c6 '
                'ORDER BY s LIMIT 1', defs);
    EXECUTE q INTO v;
    IF v IS DISTINCT FROM true THEN
        RAISE EXCEPTION 'deep expression CTE score changed';
    END IF;

    defs := 'c0 AS NOT MATERIALIZED (SELECT title <@> '
            'to_bm25query(''running'', ''mf_rank_fallback_idx'') '
            'AS s FROM mf_rank_fallback WHERE id = 1)';
    FOR i IN 1..6 LOOP
        defs := defs || format(', c%s AS NOT MATERIALIZED '
                '(SELECT s FROM c%s UNION ALL '
                'SELECT s FROM c%s WHERE false)',
                i, i - 1, i - 1);
    END LOOP;
    q := format('WITH %s SELECT s IS NOT NULL FROM c6 '
                'ORDER BY s LIMIT 1', defs);
    EXECUTE q INTO v;
    IF v IS DISTINCT FROM true THEN
        RAISE EXCEPTION 'deep UNION ALL CTE score changed';
    END IF;
END $$;
SET statement_timeout = '60s';
DO $$
DECLARE
    defs text := 'c0 AS NOT MATERIALIZED (SELECT title <@> '
                 'to_bm25query(''running'', ''mf_rank_fallback_idx'') '
                 'AS s FROM mf_rank_fallback WHERE id = 1)';
BEGIN
    FOR i IN 1..20 LOOP
        defs := defs || format(', c%s AS NOT MATERIALIZED '
                '(SELECT a.s + b.s AS s FROM c%s a, c%s b)',
                i, i - 1, i - 1);
    END LOOP;
    EXECUTE format('EXPLAIN (COSTS OFF) WITH %s '
                   'SELECT s FROM c20 ORDER BY s', defs);
    RAISE EXCEPTION 'deep CTE walk was not bounded';
EXCEPTION
    WHEN feature_not_supported THEN NULL;
END $$;
RESET statement_timeout;
-- A wide VALUES list in a repeated score CTE is not deep nesting and
-- stays within the walk budget.
DO $$
DECLARE
    v boolean;
BEGIN
    EXECUTE 'WITH c0 AS NOT MATERIALIZED (SELECT id, title <@> '
        'to_bm25query(''running'', ''mf_rank_fallback_idx'') AS s '
        'FROM mf_rank_fallback JOIN (VALUES ' ||
        (SELECT string_agg(format('(%s)', g), ',')
         FROM generate_series(1, 300000) g) ||
        ') v(x) ON v.x = mf_rank_fallback.id), '
        'c1 AS NOT MATERIALIZED (SELECT a.id, a.s + b.s AS s '
        'FROM c0 a, c0 b WHERE a.id = b.id) '
        'SELECT s IS NOT NULL FROM c1 WHERE id = 1 ORDER BY s LIMIT 1'
        INTO v;
    IF v IS DISTINCT FROM true THEN
        RAISE EXCEPTION 'wide CTE score changed';
    END IF;
END $$;
-- Invalidating the function OID cache must not make an unrelated statement
-- retrace bm25_field default dependencies.
SELECT pg_stat_force_next_flush() \gset
SELECT pg_stat_get_numscans('pg_depend_reference_index'::regclass)
    AS mf_depend_scans \gset
CREATE OR REPLACE FUNCTION mf_dependency_probe() RETURNS int
LANGUAGE sql IMMUTABLE AS 'SELECT 1';
SELECT 1 AS dependency_probe \gset
SELECT pg_stat_force_next_flush() \gset
SELECT pg_stat_get_numscans('pg_depend_reference_index'::regclass)
       - :mf_depend_scans AS unrelated_dependency_scans \gset
\echo Unrelated dependency scans: :unrelated_dependency_scans
DROP FUNCTION mf_dependency_probe();
-- A sort key that is an expression of a score ranks by that score.
\set mf_neg :mf_rows ' ORDER BY -(' :mf_score ') DESC, id'
\set mf_coalesce :mf_rows ' ORDER BY coalesce(' :mf_score ', 0), id'
\set mf_cast :mf_rows ' ORDER BY (' :mf_score ')::float4, id'
\set mf_outer 'SELECT * FROM (' :mf_rows ') x ORDER BY -s DESC, id'
\set mf_full 'SELECT id, s FROM (' :mf_rows ') a FULL JOIN (' :mf_rows ') b USING (id, s) ORDER BY s, id'
\set mf_max 'SELECT id, max(' :mf_score ') AS m FROM mf_rank_fallback GROUP BY id ORDER BY max(' :mf_score '), id'
SET enable_seqscan = on;
SET enable_indexscan = off;
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS neg_bound FROM (:mf_neg) r;
SELECT array_agg(id) AS neg_top2 FROM (:mf_neg LIMIT 2) r;
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS coalesce_bound
FROM (:mf_coalesce) r;
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS cast_bound FROM (:mf_cast) r;
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS outer_neg_bound
FROM (:mf_outer) r;
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS full_join_bound FROM (:mf_full) r;
-- An aggregate of a score is operator evaluation.
:mf_max;
RESET enable_indexscan;
SET enable_seqscan = off;
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS neg_bound FROM (:mf_neg) r;
SELECT array_agg(id) AS neg_top2 FROM (:mf_neg LIMIT 2) r;
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS coalesce_bound
FROM (:mf_coalesce) r;
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS cast_bound FROM (:mf_cast) r;
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS outer_neg_bound
FROM (:mf_outer) r;
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS full_join_bound FROM (:mf_full) r;
:mf_max;
SET plan_cache_mode = force_generic_plan;
PREPARE mf_neg(bm25query) AS
SELECT id, title <@> $1 AS s FROM mf_rank_fallback
ORDER BY -(title <@> $1) DESC, id;
EXECUTE mf_neg(to_bm25query('running', 'mf_rank_fallback_idx'));
DEALLOCATE mf_neg;
RESET plan_cache_mode;
-- A grouped score must be a grouping key or have its field grouped.
SELECT title, :mf_score AS s FROM mf_rank_fallback GROUP BY title
ORDER BY s, title;
SELECT * FROM (SELECT title, :mf_score AS s FROM mf_rank_fallback
               GROUP BY title) x ORDER BY s, title;
SELECT title, :mf_score AS s FROM mf_rank_fallback GROUP BY ROLLUP (title)
ORDER BY s, title;
SET plan_cache_mode = force_generic_plan;
PREPARE mf_group(bm25query) AS
SELECT title, title <@> $1 AS s FROM mf_rank_fallback GROUP BY title
ORDER BY s, title;
EXECUTE mf_group(to_bm25query('running', 'mf_rank_fallback_idx'));
DEALLOCATE mf_group;
PREPARE mf_sets(bm25query) AS
SELECT count(*) FROM (SELECT body, title <@> $1 AS s FROM mf_rank_fallback
GROUP BY GROUPING SETS ((title,body),(title)) ORDER BY s, body) sub
WHERE s IS NOT NULL;
EXECUTE mf_sets(to_bm25query('running','mf_rank_fallback_idx'));
EXECUTE mf_sets(to_bm25query('running','mf_rank_fallback_idx')) \gset
\echo Groups scored with the common field: :count
DEALLOCATE mf_sets;
RESET plan_cache_mode;
-- VALUES and RETURNING cannot carry the requested field.
SET enable_seqscan = on;
SET enable_indexscan = off;
SELECT t.id, v.s FROM mf_rank_fallback t,
     LATERAL (VALUES (:mf_score)) v(s) ORDER BY v.s, t.id;
SELECT t.id, v.s FROM mf_rank_fallback t,
     LATERAL (VALUES (-(:mf_score))) v(s) ORDER BY v.s, t.id;
SELECT t.id, v.s FROM mf_rank_fallback t,
     LATERAL (VALUES (coalesce(:mf_score, 0))) v(s) ORDER BY v.s, t.id;
SELECT a.id, v.s FROM (:mf_rows) a, LATERAL (VALUES (a.s)) v(s)
ORDER BY v.s, a.id;
-- Nor can a function in FROM; another of its columns is not a ranking.
SELECT t.id, u.s FROM mf_rank_fallback t, unnest(ARRAY[:mf_score]) AS u(s)
ORDER BY u.s, t.id;
SET plan_cache_mode = force_generic_plan;
PREPARE mf_hidden(bm25query) AS
SELECT t.id, u.s FROM mf_rank_fallback t, unnest(ARRAY[t.title <@> $1]) u(s)
ORDER BY u.s, t.id LIMIT 1;
\a
EXECUTE mf_hidden(to_bm25query('running','mf_rank_fallback_idx'));
EXECUTE mf_hidden(to_bm25query('running','mf_rank_fallback_idx'));
\a
DEALLOCATE mf_hidden;
RESET plan_cache_mode;
SELECT t.id, u.s FROM mf_rank_fallback t,
     JSON_TABLE(jsonb_build_object('s', :mf_score), '$'
                COLUMNS (s float8 PATH '$.s')) AS u
ORDER BY u.s, t.id;
SELECT t.id, u.g FROM mf_rank_fallback t,
     ROWS FROM (abs(:mf_score), generate_series(1, 1)) AS u(s, g)
ORDER BY u.g, t.id;
-- A whole-row sort key ranks by each of its columns.
\set mf_whole 'SELECT (x).id, (x).s FROM (SELECT ' :mf_score ' AS s, id FROM mf_rank_fallback) x ORDER BY x'
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS whole_row_bound FROM (:mf_whole) r;
-- A lateral subquery's outer score column is the ranked query's own.
\set mf_lateral 'SELECT a.id, -l.x AS s FROM (' :mf_rows ') a, LATERAL (SELECT -a.s AS x) l ORDER BY l.x DESC, a.id'
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS lateral_bound
FROM (SELECT a.id, l.x AS s FROM (:mf_rows) a, LATERAL (SELECT a.s AS x) l
      ORDER BY l.x, a.id) r;
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS lateral_neg_bound
FROM (:mf_lateral) r;
-- A lateral CTE's outer score column cannot bind.
SELECT a.id, l.x FROM (:mf_rows) a,
     LATERAL (WITH c AS (SELECT a.s AS x) SELECT x FROM c) l
ORDER BY l.x, a.id;
-- A sublink's own sort key over an outer score is operator evaluation.
SELECT a.id, a.s, (SELECT 1 ORDER BY a.s LIMIT 1) AS one
FROM (:mf_rows) a ORDER BY a.id;
RESET enable_indexscan;
SET enable_seqscan = off;
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS whole_row_bound FROM (:mf_whole) r;
SELECT jsonb_agg(r) = :'mf_bound'::jsonb AS lateral_neg_bound
FROM (:mf_lateral) r;
SELECT t.id, v.s FROM mf_rank_fallback t,
     LATERAL (VALUES (-(:mf_score))) v(s) ORDER BY v.s, t.id LIMIT 2;
SELECT t.id, u.s FROM mf_rank_fallback t, unnest(ARRAY[:mf_score]) AS u(s)
ORDER BY u.s, t.id LIMIT 2;
BEGIN;
WITH u AS (UPDATE mf_rank_fallback SET id = id RETURNING id, :mf_score AS s)
SELECT * FROM u ORDER BY s, id;
ROLLBACK;
BEGIN;
WITH d AS (DELETE FROM mf_rank_fallback t USING (:mf_rows) sub
           WHERE t.id = sub.id RETURNING sub.id, sub.s)
SELECT * FROM d ORDER BY s, id;
ROLLBACK;
BEGIN;
WITH d AS (DELETE FROM mf_rank_fallback t
           USING (SELECT id, body, :mf_score AS s FROM mf_rank_fallback) sub
           WHERE t.id = sub.id RETURNING sub.id, sub.s, sub.body)
SELECT id, s FROM d ORDER BY s, id;
ROLLBACK;
BEGIN;
WITH u AS (UPDATE mf_rank_fallback t SET id = t.id FROM (:mf_rows) sub
           WHERE t.id = sub.id RETURNING sub.id, sub.s)
SELECT * FROM u ORDER BY s, id;
ROLLBACK;
BEGIN;
SET LOCAL plan_cache_mode = force_generic_plan;
PREPARE mf_return(bm25query) AS
WITH u AS (UPDATE mf_rank_fallback t SET id = t.id
           FROM (SELECT id, title <@> $1 AS s FROM mf_rank_fallback) sub
           WHERE t.id = sub.id RETURNING sub.id, sub.s)
SELECT * FROM u ORDER BY s, id;
EXECUTE mf_return(to_bm25query('running','mf_rank_fallback_idx'));
ROLLBACK;
DEALLOCATE mf_return;
BEGIN;
WITH m AS (MERGE INTO mf_rank_fallback t USING (:mf_rows) sub ON t.id = sub.id
           WHEN MATCHED THEN UPDATE SET id = t.id RETURNING sub.id, sub.s)
SELECT * FROM m ORDER BY s, id;
ROLLBACK;
DROP TABLE mf_rank_fallback;

-- A generic heap plan can select any later field, even when two indexes
-- together cover more columns than fit as individual scorer arguments.
SELECT format('CREATE TABLE mf_wide(id int, t text, %s)',
    string_agg(format('f%s text', i), ', ' ORDER BY i))
FROM generate_series(1,49) i \gexec
INSERT INTO mf_wide(id,t,f49) VALUES (1,'needle',NULL),(2,NULL,'needle');
SELECT format('CREATE INDEX mf_wide_%s ON mf_wide USING bm25(t,%s)
               WITH (text_config=''simple'')', part,
              string_agg(format('f%s', i), ',' ORDER BY i))
FROM (SELECT i, (i-1)/25 AS part FROM generate_series(1,49) i) s
GROUP BY part ORDER BY part \gexec
SET plan_cache_mode = force_generic_plan;
SET enable_indexscan = off;
SET enable_seqscan = on;
PREPARE mf_wide_q(bm25rowquery) AS
SELECT id FROM mf_wide ORDER BY mf_wide <@> $1, id LIMIT 1;
\a
EXECUTE mf_wide_q(bm25_query('mf_wide_0', bm25_field('t','needle')));
EXECUTE mf_wide_q(bm25_query('mf_wide_1', bm25_field('f49','needle')));
\a
DEALLOCATE mf_wide_q;
RESET plan_cache_mode;
RESET enable_indexscan;
RESET enable_seqscan;
DROP TABLE mf_wide;
-- The requested field may have a different input type from the anchor.
CREATE TABLE mf_rank_array (id integer, title text, body text[]);
INSERT INTO mf_rank_array VALUES
    (1, 'alpha', ARRAY['noise']), (2, 'other', ARRAY['run']),
    (3, 'alpha', ARRAY['running']), (4, 'alpha', NULL);
CREATE INDEX mf_rank_array_idx ON mf_rank_array USING bm25(
    title text_bm25_ops(text_config='simple'),
    body text_array_bm25_ops(text_config='english'));
DO $$
DECLARE
    ids integer[];
BEGIN
    SELECT array_agg(id) INTO ids FROM (
        SELECT id FROM mf_rank_array
        WHERE title @@ to_tsquery('alpha')
        ORDER BY mf_rank_array <@> bm25_query(
            'mf_rank_array_idx', bm25_field('body', 'running'))
        LIMIT 10
    ) ranked;
    IF ids IS DISTINCT FROM ARRAY[3,1,4] THEN
        RAISE EXCEPTION 'fallback array field binding: %', ids;
    END IF;
END $$;
DROP TABLE mf_rank_array;
-- A later key of a domain over text[] binds as its text[] base type, in
-- index and heap plans, constant and generic values, and scalar copies;
-- a NULL or empty value is the empty field.
CREATE DOMAIN mf_rank_tags AS text[];
CREATE TABLE mf_rank_dom (id integer, title text, tags mf_rank_tags);
INSERT INTO mf_rank_dom VALUES
    (1, 'alpha', ARRAY['needle', 'x']), (2, 'beta', ARRAY['needle']),
    (3, 'gamma', ARRAY['other']), (4, 'delta', NULL), (5, 'eps', '{}');
CREATE INDEX mf_rank_dom_idx ON mf_rank_dom USING bm25(title, tags)
WITH (text_config='simple');
SET enable_seqscan = off;
\a
EXPLAIN (COSTS OFF)
SELECT id, round((mf_rank_dom <@> bm25_query(
    'mf_rank_dom_idx', bm25_field('tags', 'needle')))::numeric, 4) AS score
FROM mf_rank_dom
ORDER BY mf_rank_dom <@> bm25_query('mf_rank_dom_idx', bm25_field('tags', 'needle'))
LIMIT 2;
\a
SELECT id, round((mf_rank_dom <@> bm25_query(
    'mf_rank_dom_idx', bm25_field('tags', 'needle')))::numeric, 4) AS score
FROM mf_rank_dom
ORDER BY mf_rank_dom <@> bm25_query('mf_rank_dom_idx', bm25_field('tags', 'needle'))
LIMIT 2;
SET plan_cache_mode = force_generic_plan;
PREPARE mf_rank_dom_g(bm25rowquery) AS
SELECT id
FROM mf_rank_dom ORDER BY mf_rank_dom <@> $1 LIMIT 2;
EXPLAIN (COSTS OFF)
EXECUTE mf_rank_dom_g(bm25_query('mf_rank_dom_idx', bm25_field('tags', 'needle')));
EXECUTE mf_rank_dom_g(bm25_query('mf_rank_dom_idx', bm25_field('tags', 'needle')));
DEALLOCATE mf_rank_dom_g;
SET enable_seqscan = on;
SET enable_indexscan = off;
SET enable_bitmapscan = off;
SELECT id, round((mf_rank_dom <@> bm25_query(
    'mf_rank_dom_idx', bm25_field('tags', 'needle')))::numeric, 4) AS score
FROM mf_rank_dom
ORDER BY mf_rank_dom <@> bm25_query('mf_rank_dom_idx', bm25_field('tags', 'needle')),
         id;
PREPARE mf_rank_dom_g(bm25rowquery) AS
SELECT id
FROM mf_rank_dom ORDER BY mf_rank_dom <@> $1, id;
EXECUTE mf_rank_dom_g(bm25_query('mf_rank_dom_idx', bm25_field('tags', 'needle')));
SELECT generic_plans > 0 AS generic FROM pg_prepared_statements
WHERE name = 'mf_rank_dom_g';
DEALLOCATE mf_rank_dom_g;
RESET plan_cache_mode;
RESET enable_indexscan;
RESET enable_bitmapscan;
SET enable_seqscan = off;
DROP TABLE mf_rank_dom;
DROP DOMAIN mf_rank_tags;
RESET enable_seqscan;
RESET default_text_search_config;
-- Extreme weights (2^54 beside 1, a denormal, zero) must give BMW the
-- exact oracle's candidates and order in every storage layout.
CREATE TABLE mf_numeric(id int, a text, b text, c text);
CREATE INDEX mf_numeric_idx ON mf_numeric USING bm25(a,b,c)
WITH(text_config='simple',compaction='off');
INSERT INTO mf_numeric VALUES
    (1,'alpha',NULL,NULL),(2,NULL,'beta',NULL),
    (3,'alpha','beta','gamma'),(4,NULL,NULL,'gamma'),
    (5,NULL,'beta',NULL),(6,NULL,NULL,'gamma'),
    (7,'alpha','beta','gamma'),(8,'alpha',NULL,NULL);
SET enable_seqscan=off;
CREATE FUNCTION mf_check_numeric(stage text) RETURNS text
LANGUAGE plpgsql AS $$
DECLARE
    spec text;
    clauses text;
    actual tid[];
    expected tid[];
    qexpr text;
BEGIN
    FOR spec,clauses IN VALUES
        ('0:18014398509481984:alpha;1:1:beta;2:1:gamma',
         'bm25_field(''a'',''alpha'',18014398509481984::float8),
          bm25_field(''b'',''beta''),bm25_field(''c'',''gamma'')'),
        ('0:4.9406564584124654e-324:alpha',
         'bm25_field(''a'',''alpha'',''4.9406564584124654e-324''::float8)'),
        ('0:0:alpha','bm25_field(''a'',''alpha'',0)'),
        ('0:4.9406564584124654e-324:alpha;1:4.9406564584124654e-324:beta',
         'bm25_field(''a'',''alpha'',''4.9406564584124654e-324''::float8),
          bm25_field(''b'',''beta'',''4.9406564584124654e-324''::float8)'),
        ('0:0:alpha;1:0:beta',
         'bm25_field(''a'',''alpha'',0),bm25_field(''b'',''beta'',0)'),
        ('0:1:alpha','bm25_field(''a'',''alpha'')')
    LOOP
        IF EXISTS (
            (SELECT rank,doc_ctid,score FROM
                bm25_test_score_fields('mf_numeric_idx',spec,20)
             EXCEPT ALL SELECT rank,doc_ctid,score FROM
                bm25_test_score_fields_bmw('mf_numeric_idx',spec,20))
            UNION ALL
            (SELECT rank,doc_ctid,score FROM
                bm25_test_score_fields_bmw('mf_numeric_idx',spec,20)
             EXCEPT ALL SELECT rank,doc_ctid,score FROM
                bm25_test_score_fields('mf_numeric_idx',spec,20))
        ) THEN
            RAISE EXCEPTION 'BMW arithmetic/candidates differ: %, %',stage,spec;
        END IF;
        qexpr := format('bm25_query(''mf_numeric_idx'',%s)',clauses);
        FOR k IN 1..4 LOOP
            SELECT array_agg(doc_ctid ORDER BY rank) INTO expected
            FROM bm25_test_score_fields('mf_numeric_idx',spec,k);
            EXECUTE format(
                'SELECT array_agg(ctid) FROM
                 (SELECT ctid,mf_numeric <@> %s AS score FROM mf_numeric
                  ORDER BY mf_numeric <@> %s LIMIT %s) emitted',
                qexpr,qexpr,k) INTO actual;
            IF actual IS DISTINCT FROM expected THEN
                RAISE EXCEPTION 'emitted top-% differs: %, %, % <> %',
                    k,stage,spec,actual,expected;
            END IF;
        END LOOP;
    END LOOP;
    RETURN stage || ' exact';
END $$;
SELECT mf_check_numeric('memtable');
SET pg_textsearch.memtable_cache_enabled=off;
SELECT mf_check_numeric('chain');
SET pg_textsearch.memtable_cache_enabled=on;
SELECT bm25_spill_index('mf_numeric_idx') IS NOT NULL;
SELECT mf_check_numeric('segment');
INSERT INTO mf_numeric VALUES(9,'alpha','beta','gamma');
SELECT mf_check_numeric('mixed');
SELECT bm25_spill_index('mf_numeric_idx') IS NOT NULL;
SELECT mf_check_numeric('two segments');
SELECT bm25_force_merge('mf_numeric_idx');
SELECT mf_check_numeric('merged');
DROP FUNCTION mf_check_numeric(text);
DROP TABLE mf_numeric;
-- A denormal weight times a common term's low score underflows to an
-- exact zero; segment WAND must still keep those matching documents.
CREATE TABLE mf_underflow(id int, a text, b text);
CREATE INDEX mf_underflow_idx ON mf_underflow USING bm25(a,b)
WITH(text_config='simple',compaction='off');
INSERT INTO mf_underflow VALUES(1,'x','y'),(2,'x','y'),(3,'x','y');
SELECT bm25_spill_index('mf_underflow_idx') IS NOT NULL;
SELECT (SELECT count(*) FROM bm25_test_score_fields('mf_underflow_idx',
            '0:4.9406564584124654e-324:x;1:4.9406564584124654e-324:y',10)),
       (SELECT count(*) FROM bm25_test_score_fields_bmw('mf_underflow_idx',
            '0:4.9406564584124654e-324:x;1:4.9406564584124654e-324:y',10));
DROP TABLE mf_underflow;
-- Heap scoring weights each term before summing, like the index scan, so
-- a tiny weight picks the same top row under either plan.
CREATE TABLE mf_termweight(id int, title text, body text);
CREATE INDEX mf_termweight_idx ON mf_termweight USING bm25(title,body)
WITH(text_config='simple');
INSERT INTO mf_termweight
VALUES(1,'anchor','x y z'),(2,'anchor','x y z w'),(3,'anchor','w');
CREATE FUNCTION mf_termweight_top(heap bool) RETURNS text
LANGUAGE plpgsql AS $$
DECLARE
    q text := 'FROM mf_termweight ORDER BY mf_termweight <@> '
        'bm25_query(''mf_termweight_idx'', bm25_field(''body'',''x y z w'','
        '''4.9406564584124654e-324''::float8)) LIMIT 1';
    plan text := '';
    line text;
    top int;
    score float8;
BEGIN
    PERFORM set_config('enable_seqscan', heap::text, true);
    PERFORM set_config('enable_indexscan', (NOT heap)::text, true);
    PERFORM set_config('enable_bitmapscan', 'off', true);
    FOR line IN EXECUTE 'EXPLAIN (COSTS OFF) SELECT id ' || q LOOP
        plan := plan || line;
    END LOOP;
    IF (plan LIKE '%Index Scan%') = heap THEN
        RAISE EXCEPTION 'unexpected plan: %', plan;
    END IF;
    EXECUTE 'SELECT id, mf_termweight <@> bm25_query(''mf_termweight_idx'', '
        'bm25_field(''body'',''x y z w'',''4.9406564584124654e-324''::float8)) '
        || q INTO top, score;
    RETURN format('%s %s', top, score);
END $$;
SELECT mf_termweight_top(false) AS index_top, mf_termweight_top(true) AS heap_top;
SELECT bm25_spill_index('mf_termweight_idx') IS NOT NULL;
SELECT mf_termweight_top(false) AS index_top, mf_termweight_top(true) AS heap_top;
DROP FUNCTION mf_termweight_top(bool);
DROP TABLE mf_termweight;
RESET enable_seqscan;
-- Heap scoring rounds each typed term in float4 like the index scan, so a
-- repeated term, a fractional weight and varied lengths give bit-identical
-- scores under either plan, before and after spill.
CREATE TABLE mf_round(id int, title text, body text);
CREATE INDEX mf_round_idx ON mf_round USING bm25(title,body)
WITH(text_config='simple');
INSERT INTO mf_round
SELECT g, 'anchor', 'x ' || repeat('x ', g % 3) || repeat('y ', g % 5) ||
       repeat('z ', g % 7) || repeat('pad ', g)
FROM generate_series(1,40) g;
CREATE FUNCTION mf_round_scores(heap bool,
    field text DEFAULT 'bm25_field(''body'',''x x x y z'',0.1)') RETURNS text
LANGUAGE plpgsql AS $$
DECLARE
    s text := 'mf_round <@> bm25_query(''mf_round_idx'', ' || field || ')';
    q text;
    plan text := '';
    line text;
    r text;
BEGIN
    PERFORM set_config('enable_seqscan', heap::text, true);
    PERFORM set_config('enable_indexscan', (NOT heap)::text, true);
    PERFORM set_config('enable_bitmapscan', 'off', true);
    q := 'SELECT id, ' || s || ' AS s FROM mf_round ORDER BY ' || s ||
        ' LIMIT 100';
    FOR line IN EXECUTE 'EXPLAIN (COSTS OFF) ' || q LOOP
        plan := plan || line;
    END LOOP;
    IF (plan LIKE '%Index Scan%') = heap THEN
        RAISE EXCEPTION 'unexpected plan: %', plan;
    END IF;
    EXECUTE 'SELECT count(*) || '' '' || string_agg(id || '':'' || '
        'encode(float8send(s), ''hex''), '','' ORDER BY id) FROM ('
        || q || ') t' INTO r;
    RETURN r;
END $$;
SELECT split_part(a, ' ', 1) AS index_rows, a = b AS same_scores
FROM (SELECT mf_round_scores(false) a, mf_round_scores(true) b) t;
SELECT bm25_spill_index('mf_round_idx') IS NOT NULL;
SELECT split_part(a, ' ', 1) AS index_rows, a = b AS same_scores
FROM (SELECT mf_round_scores(false) a, mf_round_scores(true) b) t;
-- A clause longer than one tsvector chunk is analyzed in chunks on both
-- plans: 150000 repeats of x keep every chunk's frequency, and over 1 MB
-- of distinct lexemes no longer overflows a single heap-side tsvector.
SELECT split_part(a, ' ', 1) AS index_rows, a = b AS same_scores
FROM (SELECT mf_round_scores(false, f) a, mf_round_scores(true, f) b
      FROM (SELECT 'bm25_field(''body'',repeat(''x '',150000))' f) f) t;
SELECT split_part(a, ' ', 1) AS index_rows, a = b AS same_scores
FROM (SELECT mf_round_scores(false, f) a, mf_round_scores(true, f) b
      FROM (SELECT format('bm25_field(''body'',%L)',
                          string_agg('w' || g || repeat('q', 115), ' ')
                   || ' x') f
            FROM generate_series(1,9000) g) f) t;
DROP FUNCTION mf_round_scores(bool, text);
DROP TABLE mf_round;

-- Ordered scans must authorize every consumed key, even a zero-weight key.
CREATE TABLE mf_acl_docs(id int, title text, secret_body text);
INSERT INTO mf_acl_docs VALUES
    (1,'public','secretneedle'),(2,'public','other');
CREATE INDEX mf_acl_idx ON mf_acl_docs USING bm25(title,secret_body)
WITH(text_config='simple');
CREATE ROLE mf_acl_reader;
GRANT SELECT(id,title) ON mf_acl_docs TO mf_acl_reader;
CREATE VIEW mf_acl_owner_view AS
SELECT id FROM mf_acl_docs ORDER BY mf_acl_docs <@> bm25_query(
    'mf_acl_idx',bm25_field('title','public',0),bm25_field('secret_body','secretneedle'))
LIMIT 2;
GRANT SELECT ON mf_acl_owner_view TO mf_acl_reader;
CREATE TABLE mf_acl_queries(q bm25rowquery);
INSERT INTO mf_acl_queries VALUES(bm25_query(
    'mf_acl_idx',bm25_field('title','public'),bm25_field('secret_body','secretneedle')));
GRANT SELECT ON mf_acl_queries TO mf_acl_reader;
CREATE VIEW mf_acl_owner_lateral AS
SELECT d.id FROM mf_acl_queries q CROSS JOIN LATERAL (
    SELECT id FROM mf_acl_docs ORDER BY mf_acl_docs <@> q.q LIMIT 2
) d;
GRANT SELECT ON mf_acl_owner_lateral TO mf_acl_reader;
-- Run q under a forced heap or index plan; return its id:score pairs.
CREATE FUNCTION mf_acl_plan(q text, heap bool) RETURNS text
LANGUAGE plpgsql AS $$
DECLARE
    plan text := '';
    line text;
    rec record;
    pairs text[] := '{}';
BEGIN
    PERFORM set_config('enable_seqscan', heap::text, true);
    PERFORM set_config('enable_indexscan', (NOT heap)::text, true);
    PERFORM set_config('enable_bitmapscan', 'off', true);
    FOR line IN EXECUTE 'EXPLAIN (COSTS OFF) ' || q LOOP
        plan := plan || line;
    END LOOP;
    IF (plan LIKE '%Index Scan%') = heap THEN
        RAISE EXCEPTION 'unexpected plan: %', plan;
    END IF;
    FOR rec IN EXECUTE q LOOP
        pairs := pairs || (rec.id || ':' || round(rec.s::numeric, 4));
    END LOOP;
    RETURN (SELECT string_agg(p, ',' ORDER BY p) FROM unnest(pairs) p);
END $$;
-- An unrequested expression key is neither authorized nor evaluated.
CREATE FUNCTION mf_acl_shout(t text) RETURNS text IMMUTABLE
LANGUAGE plpgsql AS $$
BEGIN
    RAISE NOTICE 'mf_acl_shout evaluated';
    RETURN upper(t);
END $$;
CREATE TABLE mf_acl_expr(id int, title text, body text);
INSERT INTO mf_acl_expr VALUES(1,'public','hidden'),(2,'public public','x');
SET client_min_messages=warning;
CREATE INDEX mf_acl_expr_idx ON mf_acl_expr
USING bm25(title,(mf_acl_shout(body))) WITH(text_config='simple');
RESET client_min_messages;
GRANT SELECT(id,title) ON mf_acl_expr TO mf_acl_reader;
SET enable_seqscan=off;
\a
EXPLAIN(COSTS off) SELECT id FROM mf_acl_docs
ORDER BY mf_acl_docs <@> bm25_query('mf_acl_idx',
    bm25_field('title','public',0),bm25_field('secret_body','secretneedle')) LIMIT 2;
\a
SET ROLE mf_acl_reader;
\set VERBOSITY terse
SELECT id FROM mf_acl_docs ORDER BY mf_acl_docs <@> bm25_query(
    'mf_acl_idx',bm25_field('title','public')) LIMIT 2;
\set VERBOSITY default
SELECT 'acl-owner-view ' || count(*) FROM mf_acl_owner_view;
SELECT 'acl-owner-lateral-view ' || count(*) FROM mf_acl_owner_lateral;
DO $$
DECLARE command text;
BEGIN
    command := $q$SELECT id FROM mf_acl_docs ORDER BY mf_acl_docs <@>
        bm25_query('mf_acl_idx',bm25_field('title','public'),
                   bm25_field('secret_body','secretneedle')) LIMIT 2$q$;
    BEGIN
        EXECUTE command;
        RAISE EXCEPTION 'row ranking without SELECT on every column succeeded';
    EXCEPTION WHEN insufficient_privilege THEN NULL;
    END;
END $$;
-- The planner requires an expression key's columns as it does a plain
-- key's, so the executor's permission check rejects the scan up front.
\set VERBOSITY terse
SELECT id FROM mf_acl_expr ORDER BY mf_acl_expr <@> bm25_query('mf_acl_expr_idx',
    bm25_field('mf_acl_shout','hidden',0)) LIMIT 2;
\set VERBOSITY default
SET plan_cache_mode=force_generic_plan;
PREPARE mf_acl_param(bm25query) AS SELECT id FROM mf_acl_docs
ORDER BY title <@> $1 LIMIT 2;
\set VERBOSITY terse
EXECUTE mf_acl_param(to_bm25query('public', 'mf_acl_idx'));
\set VERBOSITY default
EXECUTE mf_acl_param(to_bm25query('public', 'mf_acl_idx'));
DEALLOCATE mf_acl_param;
RESET plan_cache_mode;
-- Scalar scoring reads only its text operand. Row scoring requires SELECT
-- on the complete table row.
SELECT heap,
    mf_acl_plan($q$SELECT id, round((title <@> to_bm25query('public',
    'mf_acl_idx'))::numeric, 4) AS s FROM mf_acl_docs
    ORDER BY title <@> to_bm25query('public','mf_acl_idx') LIMIT 2$q$,
    heap) AS legacy
FROM (VALUES(false),(true)) v(heap);
SET plan_cache_mode=force_generic_plan;
PREPARE mf_acl_index(bm25query) AS SELECT id,
    round((title <@> $1)::numeric, 4) AS s FROM mf_acl_docs
ORDER BY title <@> $1 LIMIT 2;
PREPARE mf_acl_heap(bm25query) AS SELECT id,
    round((title <@> $1)::numeric, 4) AS s FROM mf_acl_docs
ORDER BY title <@> $1 LIMIT 2;
SELECT mf_acl_plan($q$EXECUTE mf_acl_index(to_bm25query('public',
    'mf_acl_idx'))$q$, false) AS generic_index,
    mf_acl_plan($q$EXECUTE mf_acl_heap(to_bm25query('public',
    'mf_acl_idx'))$q$, true) AS generic_heap;
PREPARE mf_acl_expr_heap(bm25query) AS SELECT id,
    round((title <@> $1)::numeric, 4) AS s FROM mf_acl_expr
ORDER BY title <@> $1 LIMIT 2;
SELECT mf_acl_plan($q$EXECUTE mf_acl_expr_heap(to_bm25query('public',
    'mf_acl_expr_idx'))$q$, true) AS expr_generic_heap;
-- A requested protected field is denied at any weight and plan.
\set VERBOSITY terse
SELECT mf_acl_plan($q$EXECUTE mf_acl_heap(to_bm25query(
    'secretneedle','mf_acl_idx'))$q$, true);
\set VERBOSITY default
DEALLOCATE mf_acl_index;
DEALLOCATE mf_acl_heap;
DEALLOCATE mf_acl_expr_heap;
RESET plan_cache_mode;
RESET ROLE;
GRANT SELECT ON mf_acl_docs TO mf_acl_reader;
SET ROLE mf_acl_reader;
SELECT 'acl-allowed-body ' || count(*) FROM (
    SELECT id FROM mf_acl_docs ORDER BY mf_acl_docs <@> bm25_query(
        'mf_acl_idx',bm25_field('title','public'),bm25_field('secret_body','secretneedle'))
    LIMIT 2
) s;
SELECT id, round((mf_acl_docs <@> bm25_query('mf_acl_idx',
    bm25_field('title','public')))::numeric, 4) AS scalar
FROM mf_acl_docs ORDER BY id;
RESET ROLE;
DROP VIEW mf_acl_owner_view, mf_acl_owner_lateral;
DROP TABLE mf_acl_docs, mf_acl_queries, mf_acl_expr;
DROP FUNCTION mf_acl_plan(text, bool), mf_acl_shout(text);
DROP ROLE mf_acl_reader;
RESET enable_seqscan;
-- SELECT on an inheritance parent covers only the parent's columns. A field
-- that exists only in the child is rejected whether the query value is
-- known at planning or only at run time; an inherited field still ranks.
CREATE TABLE mf_acl_parent(id int, t text);
CREATE INDEX mf_acl_parent_idx ON mf_acl_parent USING bm25(t)
WITH (text_config='simple') WHERE id < 0;
CREATE TABLE mf_acl_child(c text) INHERITS (mf_acl_parent);
INSERT INTO mf_acl_child VALUES
    (10, 'inherited needle', 'child needle'),
    (11, 'inherited other', 'child other');
CREATE INDEX mf_acl_child_idx ON mf_acl_child USING bm25(t, c)
WITH (text_config='simple');
CREATE TABLE mf_acl_child_queries(q bm25rowquery);
INSERT INTO mf_acl_child_queries VALUES (bm25_query(
    'mf_acl_child_idx', bm25_field('c', 'needle')));
CREATE ROLE mf_acl_parent_reader;
GRANT SELECT ON mf_acl_parent, mf_acl_child_queries TO mf_acl_parent_reader;
SET enable_seqscan = off;
SET ROLE mf_acl_parent_reader;
SET plan_cache_mode = force_generic_plan;
PREPARE mf_acl_child_rank(bm25rowquery) AS
SELECT id FROM mf_acl_parent ORDER BY mf_acl_parent <@> $1 LIMIT 2;
EXECUTE mf_acl_child_rank(bm25_query(
    'mf_acl_child_idx', bm25_field('c', 'needle')));
SELECT id FROM mf_acl_parent
ORDER BY mf_acl_parent <@> (SELECT q FROM mf_acl_child_queries) LIMIT 2;
EXECUTE mf_acl_child_rank(bm25_query(
    'mf_acl_child_idx', bm25_field('t', 'needle')));
DEALLOCATE mf_acl_child_rank;
RESET plan_cache_mode;
RESET ROLE;
RESET enable_seqscan;
DROP TABLE mf_acl_child_queries, mf_acl_child, mf_acl_parent;
DROP ROLE mf_acl_parent_reader;

-- Fields map to the queried table by name, not position: the child below
-- has a different physical column order and a dropped column.
CREATE TABLE mf_acl_parent2(id int, t text);
CREATE INDEX mf_acl_parent2_idx ON mf_acl_parent2 USING bm25(t)
WITH (text_config='simple') WHERE id < 0;
CREATE TABLE mf_acl_child2(junk int, c text, t text, id int);
ALTER TABLE mf_acl_child2 DROP COLUMN junk;
ALTER TABLE mf_acl_child2 INHERIT mf_acl_parent2;
INSERT INTO mf_acl_child2(id, t, c) VALUES
    (20, 'inherited needle', 'child needle'),
    (21, 'inherited other', 'child other');
CREATE INDEX mf_acl_child2_idx ON mf_acl_child2 USING bm25(t, c)
WITH (text_config='simple');
CREATE ROLE mf_acl_layout_reader;
GRANT SELECT ON mf_acl_parent2 TO mf_acl_layout_reader;
SET enable_seqscan = off;
SET ROLE mf_acl_layout_reader;
SET plan_cache_mode = force_generic_plan;
PREPARE mf_acl_layout_rank(bm25rowquery) AS
SELECT id FROM mf_acl_parent2 ORDER BY mf_acl_parent2 <@> $1 LIMIT 2;
EXECUTE mf_acl_layout_rank(bm25_query(
    'mf_acl_child2_idx', bm25_field('c', 'needle')));
EXECUTE mf_acl_layout_rank(bm25_query(
    'mf_acl_child2_idx', bm25_field('t', 'needle')));
DEALLOCATE mf_acl_layout_rank;
RESET plan_cache_mode;
RESET ROLE;
RESET enable_seqscan;
DROP TABLE mf_acl_child2, mf_acl_parent2;
DROP ROLE mf_acl_layout_reader;

-- An inheritance child index is used for a typed query only when every key
-- corresponds in order; a reordered child must not be scanned silently.
CREATE TABLE mfi_parent(id int, a text, b text, c text);
CREATE INDEX mfi_parent_idx ON mfi_parent USING bm25(a,b,c)
WITH(text_config='simple');
CREATE TABLE mfi_good() INHERITS (mfi_parent);
CREATE TABLE mfi_swap() INHERITS (mfi_parent);
INSERT INTO mfi_parent VALUES (1,'x','needle','other');
INSERT INTO mfi_good VALUES (2,'x','needle','other');
INSERT INTO mfi_swap VALUES (3,'x','other','needle');
CREATE INDEX mfi_good_idx ON mfi_good USING bm25(a,b,c)
WITH(text_config='simple');
CREATE INDEX mfi_swap_idx ON mfi_swap USING bm25(a,c,b)
WITH(text_config='simple');
SET enable_seqscan=off;
\set VERBOSITY terse
SELECT id FROM mfi_parent
ORDER BY mfi_parent <@> bm25_query('mfi_parent_idx',bm25_field('b','needle')) LIMIT 5;
\set VERBOSITY default
DROP TABLE mfi_swap;
CREATE TABLE mfi_sub(d text) INHERITS (mfi_parent);
INSERT INTO mfi_sub VALUES (4,'x','needle','other','other');
CREATE INDEX mfi_sub_idx ON mfi_sub USING bm25(a,b,d)
WITH(text_config='simple');
\set VERBOSITY terse
SELECT id FROM mfi_parent
ORDER BY mfi_parent <@> bm25_query('mfi_parent_idx',bm25_field('b','needle')) LIMIT 5;
\set VERBOSITY default
DROP TABLE mfi_sub;
SELECT id FROM mfi_parent
ORDER BY mfi_parent <@> bm25_query('mfi_parent_idx',bm25_field('b','needle')) LIMIT 5;
DROP TABLE mfi_good, mfi_parent;
RESET enable_seqscan;
-- An untyped bm25query always scores an index's first key, so anchoring
-- one on a later key is an error on every path rather than a silent
-- first-key ranking (and a read of the first key's column).
CREATE TABLE mfl_docs(id int, title text, body text);
INSERT INTO mfl_docs VALUES
    (1,'apple apple apple','banana'),(2,'apple','banana banana banana'),
    (3,'other','other');
CREATE INDEX mfl_idx ON mfl_docs USING bm25(title,body)
WITH(text_config='simple');
CREATE ROLE mfl_reader;
GRANT SELECT(id,body) ON mfl_docs TO mfl_reader;
\set VERBOSITY terse
SET enable_seqscan=off;
SELECT id FROM mfl_docs ORDER BY body <@> to_bm25query('banana','mfl_idx')
LIMIT 3;
SELECT id FROM mfl_docs ORDER BY body <@> 'banana' LIMIT 3;
SELECT id FROM mfl_docs ORDER BY body <@> to_bm25query('banana') LIMIT 3;
SET ROLE mfl_reader;
SELECT id FROM mfl_docs ORDER BY body <@> 'banana' LIMIT 3;
RESET ROLE;
RESET enable_seqscan;
SET enable_indexscan=off;
SELECT id, body <@> to_bm25query('banana','mfl_idx') FROM mfl_docs;
SELECT id, body <@> 'banana' FROM mfl_docs;
SELECT id, body <@> to_bm25query('banana') FROM mfl_docs;
RESET enable_indexscan;
\set VERBOSITY default
SET enable_seqscan=off;
SELECT 'legacy-first-key ' || string_agg(id::text, ',') FROM (
    SELECT id FROM mfl_docs
    ORDER BY title <@> to_bm25query('apple','mfl_idx') LIMIT 3) s;
SELECT 'legacy-first-key-implicit ' || string_agg(id::text, ',') FROM (
    SELECT id FROM mfl_docs ORDER BY title <@> 'apple' LIMIT 3) s;
-- A BM25 scan orders only by its first key, so even a generic plan sorts a
-- run-time value anchored on a later key; the scorer checks its anchor at
-- execution, as the ranking matrix below does for every source.
SET plan_cache_mode=force_generic_plan;
PREPARE mfl_body(bm25query) AS
SELECT id FROM mfl_docs ORDER BY body <@> $1 LIMIT 3;
DO $$
DECLARE
    line text;
    indexed bool := false;
BEGIN
    FOR line IN EXECUTE 'EXPLAIN (COSTS OFF) EXECUTE mfl_body('
        'to_bm25query(''banana'', ''mfl_idx''))' LOOP
        indexed := indexed OR line LIKE '%Index Scan%';
    END LOOP;
    RAISE NOTICE 'later-key generic plan uses an index scan: %', indexed;
END $$;
\set VERBOSITY terse
EXECUTE mfl_body(to_bm25query('banana','mfl_idx'));
\set VERBOSITY default
DEALLOCATE mfl_body;
RESET plan_cache_mode;
RESET enable_seqscan;
-- The row and scalar query types have separate prepared statements. Plans
-- agree only on index-scan candidates; a heap plan also returns the rest at
-- score 0.
SET plan_cache_mode=force_generic_plan;
SET enable_seqscan=off;
PREPARE mfl_typed(bm25rowquery) AS
SELECT id FROM mfl_docs ORDER BY mfl_docs <@> $1 LIMIT 3;
EXECUTE mfl_typed(bm25_query('mfl_idx',bm25_field('body','banana')));
PREPARE mfl_title(bm25query) AS
SELECT id FROM mfl_docs ORDER BY title <@> $1 LIMIT 3;
EXECUTE mfl_title(to_bm25query('apple','mfl_idx'));
SELECT name, generic_plans, custom_plans FROM pg_prepared_statements
WHERE name IN ('mfl_title','mfl_typed') ORDER BY name;
DEALLOCATE mfl_typed;
DEALLOCATE mfl_title;
RESET enable_seqscan;
SET enable_indexscan=off;
SET enable_bitmapscan=off;
PREPARE mfl_typed(bm25rowquery) AS
SELECT id FROM mfl_docs ORDER BY mfl_docs <@> $1 LIMIT 3;
EXECUTE mfl_typed(bm25_query('mfl_idx',bm25_field('body','banana')));
PREPARE mfl_title(bm25query) AS
SELECT id FROM mfl_docs ORDER BY title <@> $1 LIMIT 3;
EXECUTE mfl_title(to_bm25query('apple','mfl_idx'));
DEALLOCATE mfl_typed;
DEALLOCATE mfl_title;
RESET enable_bitmapscan;
RESET enable_indexscan;
RESET plan_cache_mode;
-- Heap fallbacks (seq scan and sort, projection, aggregate) check a
-- run-time value's anchor like the ordered index scan, so generic and
-- custom plans agree.
SET enable_indexscan=off;
SET enable_bitmapscan=off;
CREATE TABLE mfl_legacy(q bm25query);
INSERT INTO mfl_legacy VALUES (to_bm25query('banana','mfl_idx'));
PREPARE mfl_proj(bm25query) AS
SELECT id, round((body <@> $1)::numeric, 4) FROM mfl_docs ORDER BY id;
PREPARE mfl_agg(bm25query) AS
SELECT count(*), sum(body <@> $1) FROM mfl_docs;
PREPARE mfl_title_proj(bm25query) AS
SELECT id, round((title <@> $1)::numeric, 4) FROM mfl_docs ORDER BY id;
SELECT id, round((mfl_docs <@> bm25_query('mfl_idx',bm25_field('body','other')))
    ::numeric, 4) FROM mfl_docs ORDER BY id;
SET plan_cache_mode=force_generic_plan;
\set VERBOSITY terse
EXECUTE mfl_proj(to_bm25query('banana','mfl_idx'));
EXECUTE mfl_agg(to_bm25query('banana','mfl_idx'));
\set VERBOSITY default
EXECUTE mfl_title_proj(to_bm25query('other','mfl_idx'));
SET plan_cache_mode=force_custom_plan;
\set VERBOSITY terse
EXECUTE mfl_proj(to_bm25query('banana','mfl_idx'));
EXECUTE mfl_agg(to_bm25query('banana','mfl_idx'));
\set VERBOSITY default
EXECUTE mfl_title_proj(to_bm25query('other','mfl_idx'));
RESET plan_cache_mode;
\set VERBOSITY terse
SELECT d.id, d.body <@> q.q FROM mfl_docs d CROSS JOIN mfl_legacy q;
\set VERBOSITY default
DEALLOCATE mfl_proj;
DEALLOCATE mfl_agg;
DEALLOCATE mfl_title_proj;
RESET enable_bitmapscan;
RESET enable_indexscan;
DROP TABLE mfl_docs, mfl_legacy;
DROP ROLE mfl_reader;
-- An untyped score that does not order its query keeps its single-column
-- behavior on a column the index does not cover: a run-time value or a
-- coerced (varchar) operand scores that column's text with the first key's
-- statistics.  Ordering by such a score stays an error, as does a constant
-- value on a plain non-key column, which was always rejected.
CREATE TABLE mflc_docs(id int, content text, extra text, vextra varchar);
INSERT INTO mflc_docs VALUES
    (1,'needle in haystack','needle extra','needle vextra'),
    (2,'hay hay','needle needle','x'),(3,'needle','nothing','needle');
CREATE INDEX mflc_idx ON mflc_docs USING bm25(content)
WITH(text_config='english');
CREATE TABLE mflc_other(id int, vbody varchar);
INSERT INTO mflc_other VALUES (1,'needle needle'),(2,'x');
CREATE TABLE mflc_queries(q bm25query);
INSERT INTO mflc_queries VALUES (to_bm25query('needle','mflc_idx'));
CREATE TABLE mflc_p(id int, vb varchar) PARTITION BY LIST(id);
CREATE TABLE mflc_p1 PARTITION OF mflc_p FOR VALUES IN (1,2);
CREATE TABLE mflc_p2 PARTITION OF mflc_p FOR VALUES IN (3,4);
INSERT INTO mflc_p VALUES (1,'needle'),(2,'hay'),(3,'needle needle'),(4,'x');
CREATE INDEX mflc_pidx ON mflc_p USING bm25(vb) WITH(text_config='english');
SELECT id, round((vextra <@> to_bm25query('needle','mflc_idx'))::numeric, 4)
FROM mflc_docs ORDER BY id;
SELECT id FROM mflc_docs
WHERE vextra <@> to_bm25query('needle','mflc_idx') < -0.01 ORDER BY id;
SELECT id, round((vbody <@> to_bm25query('needle','mflc_idx'))::numeric, 4)
FROM mflc_other ORDER BY id;
SELECT id, round((vb <@> to_bm25query('needle','mflc_p1_vb_idx'))::numeric, 4)
FROM mflc_p ORDER BY id;
SET plan_cache_mode=force_generic_plan;
PREPARE mflc_proj(bm25query) AS
SELECT id, round((extra <@> $1)::numeric, 4) FROM mflc_docs ORDER BY id;
PREPARE mflc_where(bm25query) AS
SELECT id FROM mflc_docs WHERE extra <@> $1 < -0.01 ORDER BY id;
PREPARE mflc_vproj(bm25query) AS
SELECT id, round((vextra <@> $1)::numeric, 4) FROM mflc_docs ORDER BY id;
PREPARE mflc_agg(bm25query) AS
SELECT round(sum(extra <@> $1)::numeric, 4) FROM mflc_docs;
PREPARE mflc_order(bm25query) AS
SELECT id FROM mflc_docs ORDER BY extra <@> $1, id;
EXECUTE mflc_proj(to_bm25query('needle','mflc_idx'));
EXECUTE mflc_where(to_bm25query('needle','mflc_idx'));
EXECUTE mflc_vproj(to_bm25query('needle','mflc_idx'));
EXECUTE mflc_agg(to_bm25query('needle','mflc_idx'));
\set VERBOSITY terse
EXECUTE mflc_order(to_bm25query('needle','mflc_idx'));
SELECT id FROM mflc_docs
ORDER BY vextra <@> to_bm25query('needle','mflc_idx'), id;
SELECT id, extra <@> to_bm25query('needle','mflc_idx') FROM mflc_docs;
\set VERBOSITY default
SELECT name, generic_plans > 0 AS generic FROM pg_prepared_statements
WHERE name LIKE 'mflc%' ORDER BY name;
SET plan_cache_mode=force_custom_plan;
EXECUTE mflc_proj(to_bm25query('needle','mflc_idx'));
RESET plan_cache_mode;
DEALLOCATE mflc_proj;
DEALLOCATE mflc_where;
DEALLOCATE mflc_vproj;
DEALLOCATE mflc_agg;
DEALLOCATE mflc_order;
SELECT d.id, round((d.extra <@> q.q)::numeric, 4)
FROM mflc_docs d CROSS JOIN mflc_queries q ORDER BY d.id;
SELECT d.id, s.s FROM mflc_docs d CROSS JOIN LATERAL (
    SELECT round((d.extra <@> q.q)::numeric, 4) AS s FROM mflc_queries q) s
ORDER BY d.id;
-- A typed value on a table the index does not cover is an error whatever
-- its source; only untyped scores keep the single-column behavior.
ALTER TABLE mflc_other ADD COLUMN tbody text;
UPDATE mflc_other SET tbody = vbody;
SET plan_cache_mode=force_generic_plan;
PREPARE mflc_typed(bm25query) AS
SELECT id, tbody <@> $1 FROM mflc_other ORDER BY id;
PREPARE mflc_vtyped(bm25query) AS
SELECT id, round((vbody <@> $1)::numeric, 4) FROM mflc_other ORDER BY id;
\set VERBOSITY terse
SELECT id, mflc_other <@> bm25_query('mflc_idx',bm25_field('content','needle'))
FROM mflc_other;
EXECUTE mflc_typed(bm25_query('mflc_idx',bm25_field('content','needle')));
EXECUTE mflc_vtyped(bm25_query('mflc_idx',bm25_field('content','needle')));
\set VERBOSITY default
EXECUTE mflc_vtyped(to_bm25query('needle','mflc_idx'));
-- A NULL operand does not skip the check, while an untyped value keeps
-- its NULL score unless it orders the rows.
UPDATE mflc_other SET tbody = NULL;
UPDATE mflc_docs SET extra = NULL;
PREPARE mflc_norder(bm25query) AS
SELECT id FROM mflc_docs ORDER BY extra <@> $1, id;
\set VERBOSITY terse
EXECUTE mflc_typed(bm25_query('mflc_idx',bm25_field('content','needle')));
EXECUTE mflc_norder(to_bm25query('needle','mflc_idx'));
\set VERBOSITY default
EXECUTE mflc_typed(to_bm25query('needle','mflc_idx'));
SELECT generic_plans > 0 AS generic FROM pg_prepared_statements
WHERE name = 'mflc_norder';
RESET plan_cache_mode;
DEALLOCATE mflc_typed;
DEALLOCATE mflc_vtyped;
DEALLOCATE mflc_norder;
-- With no column to anchor it, a NULL operand under an untyped run-time
-- value scores NULL as in base, for text and text[] alike.
SET plan_cache_mode=force_generic_plan;
PREPARE mflc_nanchor(text, bm25query) AS
SELECT $1 <@> $2 AS score ORDER BY score;
PREPARE mflc_nanchor_arr(text[], bm25query) AS
SELECT $1 <@> $2 AS score ORDER BY score;
EXECUTE mflc_nanchor(NULL, to_bm25query('needle'));
EXECUTE mflc_nanchor(NULL, to_bm25query('needle','mflc_idx'));
EXECUTE mflc_nanchor_arr(NULL, to_bm25query('needle'));
SELECT name, generic_plans > 0 AS generic FROM pg_prepared_statements
WHERE name LIKE 'mflc_nanchor%' ORDER BY name;
RESET plan_cache_mode;
DEALLOCATE mflc_nanchor;
DEALLOCATE mflc_nanchor_arr;
DROP TABLE mflc_docs, mflc_other, mflc_queries, mflc_p;
-- A NULL first key is the index's empty field.  A typed clause ranking it
-- scores that row 0, as the index scan's Boolean tail does, under every
-- plan and value source, before and after spill.  Rows are listed by
-- (score, id) because the order of zero-score ties is unspecified.
-- "prefer" is only the plan the cell asks for; each result starts with
-- the plan that ran.  A ranked scan's Boolean tail needs a constant query
-- value, so generic and LATERAL values are sorted outside the index scan.
SET default_text_search_config = 'english';
CREATE TABLE mfn_docs(id int, title text, body text);
CREATE INDEX mfn_idx ON mfn_docs USING bm25(title, body)
WITH(text_config='english');
INSERT INTO mfn_docs VALUES
    (1,'alpha','alpha'),(2,NULL,'alpha'),(3,'beta','alpha');
CREATE TABLE mfn_q(q bm25rowquery);
INSERT INTO mfn_q VALUES (bm25_query('mfn_idx', bm25_field('title', 'alpha')));
CREATE FUNCTION mfn_run(src text, scan text) RETURNS text
LANGUAGE plpgsql AS $f$
DECLARE
    v text := CASE src
        WHEN 'const' THEN 'bm25_query(''mfn_idx'', bm25_field(''title'', ''alpha''))'
        WHEN 'generic' THEN '$1' ELSE 'q.q' END;
    core text := format('SELECT d.id, round((d.title <@> '
        'to_bm25query(''alpha'', ''mfn_idx''))::numeric, 4) AS s '
        'FROM mfn_docs d WHERE d.body @@ ''alpha''::tsquery '
        'ORDER BY d <@> %1$s LIMIT 3', v);
    val bm25rowquery := bm25_query('mfn_idx', bm25_field('title', 'alpha'));
    ids int[];
    ss numeric[];
    r record;
    plan text := '';
    res text;
BEGIN
    IF src = 'lateral' THEN
        core := format('SELECT x.id, x.s FROM mfn_q q CROSS JOIN LATERAL '
                       '(%s) x', core);
    END IF;
    PERFORM set_config('plan_cache_mode', 'force_generic_plan', true);
    PERFORM set_config('enable_seqscan',
                       CASE scan WHEN 'idx' THEN 'off' ELSE 'on' END, true);
    PERFORM set_config('enable_indexscan',
                       CASE scan WHEN 'seq' THEN 'off' ELSE 'on' END, true);
    PERFORM set_config('enable_bitmapscan', 'off', true);
    IF src = 'generic' THEN
        EXECUTE format('PREPARE mfn_cell(bm25rowquery) AS %s', core);
        core := format('EXECUTE mfn_cell(%L)', val);
    END IF;
    FOR r IN EXECUTE 'EXPLAIN (COSTS OFF) ' || core LOOP
        plan := plan || r."QUERY PLAN";
    END LOOP;
    FOR r IN EXECUTE core LOOP
        ids := ids || r.id;
        ss := ss || r.s;
    END LOOP;
    SELECT string_agg(concat(i, ':', s), ' ' ORDER BY s, i) INTO res
    FROM unnest(ids, ss) AS u(i, s);
    IF src = 'generic' THEN
        SELECT res || CASE WHEN generic_plans > 0 THEN '' ELSE ' (custom)'
                      END INTO res
        FROM pg_prepared_statements WHERE name = 'mfn_cell';
        DEALLOCATE mfn_cell;
    END IF;
    RETURN CASE WHEN plan LIKE '%Index Scan using mfn_idx%' THEN 'idx'
                ELSE 'seq' END || ' ' || res;
END $f$;
SELECT src, prefer, mfn_run(src, prefer) AS result
FROM unnest(ARRAY['const','generic','lateral']) src,
     unnest(ARRAY['idx','seq']) prefer;
SELECT bm25_spill_index('mfn_idx') IS NOT NULL AS spilled;
SELECT src, prefer, mfn_run(src, prefer) AS result
FROM unnest(ARRAY['const','generic','lateral']) src,
     unnest(ARRAY['idx','seq']) prefer;
-- Scores that do not rank keep SQL NULL semantics.
SELECT id, title <@> to_bm25query('alpha', 'mfn_idx') AS untyped,
       mfn_docs <@> bm25_query('mfn_idx', bm25_field('title', 'alpha')) AS typed
FROM mfn_docs ORDER BY id;
-- Without the filter a generic typed value takes the ordered index scan.
-- Ranking the second key makes rows with a NULL first key candidates; the
-- index and heap plans agree before and after spill.
UPDATE mfn_docs SET body = CASE id WHEN 1 THEN 'alpha beta beta'
    WHEN 2 THEN 'alpha alpha beta' ELSE 'beta beta beta' END;
INSERT INTO mfn_docs VALUES (4, NULL, 'alpha alpha alpha');
SET plan_cache_mode = force_generic_plan;
SET enable_bitmapscan = off;
PREPARE mfn_gidx(bm25rowquery) AS
SELECT id FROM mfn_docs
ORDER BY mfn_docs <@> $1 LIMIT 3;
PREPARE mfn_gheap(bm25rowquery) AS
SELECT id FROM mfn_docs
ORDER BY mfn_docs <@> $1 LIMIT 3;
CREATE FUNCTION mfn_heap_plan() RETURNS text LANGUAGE plpgsql AS $f$
DECLARE r record; plan text := '';
BEGIN
    FOR r IN EXECUTE 'EXPLAIN (COSTS OFF) EXECUTE mfn_gheap('
        || quote_literal(bm25_query('mfn_idx', bm25_field('body', 'alpha')))
        || ')' LOOP
        plan := plan || r."QUERY PLAN";
    END LOOP;
    RETURN CASE WHEN plan LIKE '%Index Scan%' THEN 'index'
                WHEN plan LIKE '%Seq Scan on mfn_docs%' THEN 'heap'
                ELSE plan END;
END $f$;
SET enable_seqscan = off;
EXPLAIN (COSTS OFF)
EXECUTE mfn_gidx(bm25_query('mfn_idx', bm25_field('body', 'alpha')));
EXECUTE mfn_gidx(bm25_query('mfn_idx', bm25_field('body', 'alpha')));
SET enable_seqscan = on;
SET enable_indexscan = off;
SELECT mfn_heap_plan() AS heap_plan;
EXECUTE mfn_gheap(bm25_query('mfn_idx', bm25_field('body', 'alpha')));
SELECT bm25_spill_index('mfn_idx') IS NOT NULL AS spilled;
SELECT mfn_heap_plan() AS heap_plan;
EXECUTE mfn_gheap(bm25_query('mfn_idx', bm25_field('body', 'alpha')));
RESET enable_indexscan;
SET enable_seqscan = off;
EXPLAIN (COSTS OFF)
EXECUTE mfn_gidx(bm25_query('mfn_idx', bm25_field('body', 'alpha')));
EXECUTE mfn_gidx(bm25_query('mfn_idx', bm25_field('body', 'alpha')));
SELECT name, generic_plans > 0 AS generic, custom_plans
FROM pg_prepared_statements WHERE name LIKE 'mfn_g%' ORDER BY name;
DEALLOCATE mfn_gidx;
DEALLOCATE mfn_gheap;
RESET enable_seqscan;
RESET enable_bitmapscan;
RESET plan_cache_mode;
DROP FUNCTION mfn_heap_plan();
DROP FUNCTION mfn_run(text, text);
DROP TABLE mfn_docs, mfn_q;
RESET default_text_search_config;
-- Standalone scoring through a storage-less inheritance parent falls back
-- to a child index only when every key corresponds in order.
CREATE TABLE mfs_parent(id int, a text, b text, c text);
CREATE INDEX mfs_parent_idx ON mfs_parent USING bm25(a,b,c)
WITH(text_config='simple');
CREATE TABLE mfs_swap() INHERITS (mfs_parent);
INSERT INTO mfs_swap VALUES
    (1,'x','needle','needle'),(2,'x','other','needle'),(3,'x','other','needle');
CREATE INDEX mfs_swap_idx ON mfs_swap USING bm25(a,c,b)
WITH(text_config='simple');
SET enable_indexscan=off;
SET enable_bitmapscan=off;
\set VERBOSITY terse
SELECT id FROM mfs_parent
ORDER BY mfs_parent <@> bm25_query('mfs_parent_idx',bm25_field('b','needle')), id;
\set VERBOSITY default
DROP TABLE mfs_swap;
CREATE TABLE mfs_good() INHERITS (mfs_parent);
INSERT INTO mfs_good VALUES
    (1,'x','needle','needle'),(2,'x','other','needle'),(3,'x','other','needle');
CREATE INDEX mfs_good_idx ON mfs_good USING bm25(a,b,c)
WITH(text_config='simple');
SELECT id, round((mfs_parent <@> bm25_query('mfs_parent_idx',
    bm25_field('b','needle')))::numeric, 4) AS score
FROM mfs_parent
ORDER BY mfs_parent <@> bm25_query('mfs_parent_idx',bm25_field('b','needle')), id;
RESET enable_indexscan;
RESET enable_bitmapscan;
DROP TABLE mfs_good, mfs_parent;
-- Many matching clauses must not exhaust PostgreSQL's 200 held LWLocks:
-- weighted segment scoring copies uncompressed blocks instead of keeping
-- a zero-copy buffer lock per clause.  Term-length padding varies the
-- posting alignment, which decides whether zero-copy was possible.
SET pg_textsearch.compress_segments=off;
CREATE FUNCTION mfw_check(pad text) RETURNS text LANGUAGE plpgsql AS $f$
DECLARE
    q text := (SELECT format('bm25_query(%L, VARIADIC ARRAY[%s])',
        'mfw_idx', string_agg('bm25_field(''body'',''needle'')', ','))
        FROM generate_series(1,256));
    clauses text := (SELECT string_agg('0:1:needle', ';')
        FROM generate_series(1,256));
    oracle text;
    scanned text;
    mem bool;
BEGIN
    DROP TABLE IF EXISTS mfw_docs;
    CREATE TABLE mfw_docs(id int, body text);
    CREATE INDEX mfw_idx ON mfw_docs USING bm25(body)
    WITH(text_config='simple');
    INSERT INTO mfw_docs SELECT g, CASE WHEN g % 3 = 0
        THEN 'needle ' || pad || 'hay' ELSE pad || 'hay' END
    FROM generate_series(1,300) g;
    FOR i IN 1..2 LOOP
        SELECT string_agg(doc_ctid::text || '=' || round(score::numeric,6),
            ',' ORDER BY rank) INTO oracle
        FROM bm25_test_score_fields('mfw_idx', clauses, 5);
        EXECUTE format('SELECT string_agg(ctid::text || ''='' ||
            round((-s)::numeric,6), '','' ORDER BY s, ctid)
            FROM (SELECT ctid, mfw_docs <@> %s AS s FROM mfw_docs
                  ORDER BY mfw_docs <@> %s LIMIT 5) t', q, q) INTO scanned;
        IF i = 1 THEN
            mem := scanned = oracle;
            PERFORM bm25_spill_index('mfw_idx');
        END IF;
    END LOOP;
    RETURN format('memtable=%s segment=%s', mem, scanned = oracle);
EXCEPTION WHEN others THEN
    RETURN SQLERRM;
END $f$;
SET enable_seqscan=off;
SET client_min_messages=warning;
SELECT length(pad) AS pad, mfw_check(pad)
FROM (SELECT repeat('p', n) AS pad FROM generate_series(0,7) n) s;
DROP FUNCTION mfw_check(text);
DROP TABLE IF EXISTS mfw_docs;
-- A zero-weight clause walks its own postings for score-zero candidates
-- and resolves their CTIDs mid-walk, so that walk must not keep its
-- block's buffer lock either (PG19 asserts against relocking).  'rare'
-- hits rank first, CTID breaks their ties, and zero-score 'needle'
-- candidates fill the remaining slots in CTID order.
CREATE FUNCTION mfz_check(pad text) RETURNS text LANGUAGE plpgsql AS $f$
DECLARE
    r record;
    used bool := false;
    ids text := '';
BEGIN
    DROP TABLE IF EXISTS mfz_docs;
    CREATE TABLE mfz_docs(id int, body text);
    CREATE INDEX mfz_idx ON mfz_docs USING bm25(body)
    WITH(text_config='simple');
    INSERT INTO mfz_docs SELECT g,
        CASE WHEN g % 3 = 0 THEN 'needle ' ELSE '' END || pad || 'hay' ||
        CASE WHEN g % 50 = 0 THEN ' rare' ELSE '' END
    FROM generate_series(1,300) g;
    PERFORM bm25_spill_index('mfz_idx');
    FOR r IN EXPLAIN (COSTS OFF) SELECT id FROM mfz_docs
        ORDER BY mfz_docs <@> bm25_query('mfz_idx', bm25_field('body','rare'),
            bm25_field('body','needle',0)) LIMIT 10
    LOOP
        used := used OR r."QUERY PLAN" LIKE '%Index Scan using mfz_idx%';
    END LOOP;
    FOR r IN SELECT id FROM mfz_docs
        ORDER BY mfz_docs <@> bm25_query('mfz_idx', bm25_field('body','rare'),
            bm25_field('body','needle',0)) LIMIT 10
    LOOP
        ids := ids || r.id || ' ';
    END LOOP;
    RETURN format('index=%s ids=%s', used, rtrim(ids));
END $f$;
SELECT length(pad) AS pad, mfz_check(pad)
FROM (SELECT repeat('p', n) AS pad FROM generate_series(0,7) n) s;
DROP FUNCTION mfz_check(text);
DROP TABLE mfz_docs;
RESET client_min_messages;
RESET enable_seqscan;
RESET pg_textsearch.compress_segments;
-- A scalar score naming (title, abstract) must not move the Boolean body
-- qual's path off (title, body): the swapped index's second key indexes
-- abstract, so the qual would be evaluated against the wrong key.
CREATE TABLE mfr_docs (id int, title text, body text, abstract text);
INSERT INTO mfr_docs SELECT g, 'title ' || g,
    CASE WHEN g % 2 = 0 THEN 'needle body' ELSE 'hay body' END,
    CASE WHEN g % 3 = 0 THEN 'needle abstract' ELSE 'hay abstract' END
FROM generate_series(1, 30) g;
CREATE INDEX mfr_tb_idx ON mfr_docs USING bm25 (title, body)
    WITH (text_config = 'simple');
CREATE INDEX mfr_ta_idx ON mfr_docs USING bm25 (title, abstract)
    WITH (text_config = 'simple');
SET default_text_search_config = 'simple';
SET enable_seqscan = off;
CREATE FUNCTION mfr_plan_index(sql text) RETURNS text LANGUAGE plpgsql AS $f$
DECLARE
    r record;
    idx text := 'none';
BEGIN
    FOR r IN EXECUTE 'EXPLAIN (COSTS OFF) ' || sql LOOP
        idx := coalesce(substring(r."QUERY PLAN" from 'mfr_t[ab]_idx'), idx);
    END LOOP;
    RETURN idx;
END $f$;
SELECT mfr_plan_index($q$
    SELECT id, mfr_docs <@> bm25_query('mfr_ta_idx', bm25_field('title', 'title'))
    FROM mfr_docs WHERE body @@ to_tsquery('simple', 'needle') ORDER BY id
$q$) AS boolean_index;
SELECT string_agg(id::text, ',' ORDER BY id) AS ids,
       count(DISTINCT score) AS distinct_scores
FROM (SELECT id, mfr_docs <@> bm25_query('mfr_ta_idx', bm25_field('title', 'title'))
             AS score
      FROM mfr_docs WHERE body @@ to_tsquery('simple', 'needle')
      ORDER BY id) s;
DROP FUNCTION mfr_plan_index(text);
DROP TABLE mfr_docs;
RESET enable_seqscan;
RESET default_text_search_config;
-- Beside other BM25 indexes, an ordering runs on the index its query names
-- or resolves to whenever that index can serve it, whatever the key counts,
-- and never on a later key, which a BM25 scan cannot order by.  Each pair is
-- created in both orders: on a cost tie the newest index's path is kept.
-- Results must equal the field oracle over the expected index.
CREATE TABLE mfp_a1(id int, title text, body text);
INSERT INTO mfp_a1 SELECT g, repeat('alpha ', 1 + g % 3) || 't' || (g % 7),
    'beta ' || repeat('w' || (g % 17) || ' ', 1 + g % 5) ||
    CASE WHEN g % 4 = 0 THEN 'beta' ELSE '' END
FROM generate_series(1, 3000) g;
CREATE TABLE mfp_a2 AS SELECT * FROM mfp_a1;
CREATE TABLE mfp_b1 AS SELECT * FROM mfp_a1;
CREATE TABLE mfp_b2 AS SELECT * FROM mfp_a1;
SET client_min_messages = error;
CREATE INDEX mfp_a1_t ON mfp_a1 USING bm25(title) WITH (text_config='simple');
CREATE INDEX mfp_a1_tb ON mfp_a1 USING bm25(title, body)
    WITH (text_config='simple');
CREATE INDEX mfp_a2_tb ON mfp_a2 USING bm25(title, body)
    WITH (text_config='simple');
CREATE INDEX mfp_a2_t ON mfp_a2 USING bm25(title) WITH (text_config='simple');
CREATE INDEX mfp_b1_tb ON mfp_b1 USING bm25(title, body)
    WITH (text_config='simple');
CREATE INDEX mfp_b1_bt ON mfp_b1 USING bm25(body, title)
    WITH (text_config='simple');
CREATE INDEX mfp_b2_bt ON mfp_b2 USING bm25(body, title)
    WITH (text_config='simple');
CREATE INDEX mfp_b2_tb ON mfp_b2 USING bm25(title, body)
    WITH (text_config='simple');
ANALYZE mfp_a1, mfp_a2, mfp_b1, mfp_b2;
SET enable_seqscan = off;
-- '@' in val and idx stands for the table.  A NULL idx expects the index
-- implicit resolution picks: the first BM25 index led by the anchor.
CREATE FUNCTION mfp_run(tbl text, anchor text, val text, idx text, spec text)
RETURNS text LANGUAGE plpgsql AS $f$
DECLARE
    q text;
    line text;
    used text;
    ok bool;
BEGIN
    val := replace(val, '@', tbl);
    idx := coalesce(replace(idx, '@', tbl), (
        SELECT i.indexrelid::regclass::text FROM pg_index i
        JOIN pg_attribute a ON a.attrelid = i.indrelid
         AND a.attnum = i.indkey[0]
        WHERE i.indrelid = tbl::regclass AND a.attname = anchor
        ORDER BY i.ctid LIMIT 1));
    q := format('SELECT id, ctid, %1$s <@> %2$s AS s FROM %3$s '
                'ORDER BY %1$s <@> %2$s LIMIT 10',
                CASE WHEN val LIKE 'bm25_query(%' THEN tbl ELSE anchor END,
                val, tbl);
    FOR line IN EXECUTE 'EXPLAIN (COSTS OFF) ' || q LOOP
        used := coalesce(substring(line from 'Index Scan using (\w+)'), used);
    END LOOP;
    EXECUTE format($q$
        WITH a AS (SELECT id, round(s::numeric, 4) AS score,
                          row_number() OVER (ORDER BY s, ctid) AS rank
                   FROM (%s) p),
             b AS (SELECT d.id, round((-o.score)::numeric, 4), o.rank::bigint
                   FROM bm25_test_score_fields_bmw(%L, %L, 10) o
                   JOIN %s d ON d.ctid = o.doc_ctid)
        SELECT NOT EXISTS ((TABLE a EXCEPT ALL TABLE b)
                           UNION ALL (TABLE b EXCEPT ALL TABLE a))$q$,
        q, idx, spec, tbl) INTO ok;
    RETURN format('index=%s oracle=%s', used = idx, ok);
EXCEPTION WHEN OTHERS THEN
    RETURN 'ERROR: ' || SQLERRM;
END $f$;
SELECT t.tbl, c.label, mfp_run(t.tbl, c.anchor, c.val, c.idx, c.spec)
FROM (VALUES ('mfp_a1', 'a'), ('mfp_a2', 'a'),
             ('mfp_b1', 'b'), ('mfp_b2', 'b')) t(tbl, pair),
     (VALUES
        (1, 'tb typed', 'title', $v$bm25_query('@_tb', bm25_field('title', 'alpha'),
            bm25_field('body', 'beta', 2))$v$, '@_tb', '0:1:alpha;1:2:beta', ''),
        (2, 'tb field 1', 'title', $v$bm25_query('@_tb',
            bm25_field('title', 'alpha'))$v$, '@_tb', '0:1:alpha', ''),
        (3, 'tb untyped', 'title', $v$to_bm25query('alpha', '@_tb')$v$,
            '@_tb', '0:1:alpha', ''),
        (4, 't field 1', 'title', $v$bm25_query('@_t',
            bm25_field('title', 'alpha'))$v$, '@_t', '0:1:alpha', 'a'),
        (5, 't untyped', 'title', $v$to_bm25query('alpha', '@_t')$v$,
            '@_t', '0:1:alpha', 'a'),
        (6, 'implicit title', 'title', $v$'alpha'$v$, NULL, '0:1:alpha', 'a'),
        (4, 'bt typed', 'body', $v$bm25_query('@_bt', bm25_field('body', 'beta'),
            bm25_field('title', 'alpha', 2))$v$, '@_bt', '0:1:beta;1:2:alpha', 'b'),
        (5, 'bt field 1', 'body', $v$bm25_query('@_bt',
            bm25_field('body', 'beta'))$v$, '@_bt', '0:1:beta', 'b'),
        (6, 'bt untyped', 'body', $v$to_bm25query('beta', '@_bt')$v$,
            '@_bt', '0:1:beta', 'b'),
        (7, 'implicit body', 'body', $v$'beta'$v$, NULL, '0:1:beta', 'b'),
        (8, 'implicit title', 'title', $v$'alpha'$v$, NULL, '0:1:alpha', 'b'))
     c(n, label, anchor, val, idx, spec, pair)
WHERE c.pair IN ('', t.pair)
ORDER BY 1, c.n;
-- Row ranking requires SELECT on every table column, even when the named
-- index scores only title.
CREATE ROLE mfp_reader;
GRANT SELECT(id, title) ON mfp_b1, mfp_b2 TO mfp_reader;
SET ROLE mfp_reader;
\set VERBOSITY terse
SELECT 'b1 title reader ' || string_agg(id::text, ',') FROM (
    SELECT id FROM mfp_b1 ORDER BY mfp_b1 <@> bm25_query('mfp_b1_tb',
        bm25_field('title', 'alpha')) LIMIT 5) s;
\set VERBOSITY default
\set VERBOSITY terse
SELECT 'b2 title reader ' || string_agg(id::text, ',') FROM (
    SELECT id FROM mfp_b2 ORDER BY mfp_b2 <@> bm25_query('mfp_b2_tb',
        bm25_field('title', 'alpha')) LIMIT 5) s;
\set VERBOSITY default
RESET ROLE;
GRANT SELECT(body) ON mfp_b1, mfp_b2 TO mfp_reader;
SET ROLE mfp_reader;
SELECT 'b1 full-row reader ' || string_agg(id::text, ',') FROM (
    SELECT id FROM mfp_b1 ORDER BY mfp_b1 <@> bm25_query('mfp_b1_tb',
        bm25_field('title', 'alpha')) LIMIT 5) s;
SELECT 'b2 full-row reader ' || string_agg(id::text, ',') FROM (
    SELECT id FROM mfp_b2 ORDER BY mfp_b2 <@> bm25_query('mfp_b2_tb',
        bm25_field('title', 'alpha')) LIMIT 5) s;
SELECT id FROM mfp_b1 ORDER BY mfp_b1 <@> bm25_query('mfp_b1_tb',
    bm25_field('title', 'alpha'), bm25_field('body', 'beta')) LIMIT 5;
RESET ROLE;
-- A generic plan resolves the constant index name of a bm25_query() or
-- to_bm25query() call whose text is a parameter, so it ranks with the named
-- index as a custom plan does.  A wholly parameterized bm25query names its
-- index only at execution, so the generic plan can scan the smaller sibling
-- and the scan then rejects the value.
PREPARE mfp_g_typed(text) AS SELECT id FROM mfp_a2
ORDER BY mfp_a2 <@> bm25_query('mfp_a2_tb', bm25_field('title', $1),
    bm25_field('body', 'beta', 2))
LIMIT 10;
PREPARE mfp_g_untyped(text) AS SELECT id FROM mfp_a2
ORDER BY title <@> to_bm25query($1, 'mfp_a2_tb') LIMIT 10;
PREPARE mfp_g_value(bm25query) AS SELECT id FROM mfp_a2
ORDER BY title <@> $1 LIMIT 10;
CREATE FUNCTION mfp_plan_run(stmt text, mode text) RETURNS text
LANGUAGE plpgsql AS $f$
DECLARE
    line text;
    used text;
    ids text := '';
    r record;
BEGIN
    PERFORM set_config('plan_cache_mode', mode, true);
    FOR line IN EXECUTE 'EXPLAIN (COSTS OFF) ' || stmt LOOP
        used := coalesce(substring(line from 'Index Scan using (\w+)'), used);
    END LOOP;
    FOR r IN EXECUTE stmt LOOP
        ids := ids || r.id || ' ';
    END LOOP;
    RETURN coalesce(used, 'no index scan') || ': ' || rtrim(ids);
EXCEPTION WHEN OTHERS THEN
    RETURN 'ERROR: ' || SQLERRM;
END $f$;
SELECT label, mfp_plan_run(stmt, 'force_generic_plan') AS generic,
       mfp_plan_run(stmt, 'force_generic_plan') =
       mfp_plan_run(stmt, 'force_custom_plan') AS same_as_custom
FROM (VALUES
    ('typed text', $s$EXECUTE mfp_g_typed('alpha')$s$),
    ('untyped text', $s$EXECUTE mfp_g_untyped('alpha')$s$),
    ('bm25query value', $s$EXECUTE mfp_g_value(to_bm25query(
        'alpha', 'mfp_a2_tb'))$s$)) s(label, stmt);
SELECT name, generic_plans > 0 AS generic FROM pg_prepared_statements
WHERE name LIKE 'mfp_g_%' ORDER BY name;
DEALLOCATE mfp_g_typed;
DEALLOCATE mfp_g_untyped;
DEALLOCATE mfp_g_value;
DROP FUNCTION mfp_plan_run(text, text);
DROP FUNCTION mfp_run(text, text, text, text, text);
DROP TABLE mfp_a1, mfp_a2, mfp_b1, mfp_b2;
DROP ROLE mfp_reader;
RESET enable_seqscan;
RESET client_min_messages;
-- Ranking contract matrix.  Every query value source, field, key column
-- type and plan shape either returns the constant index scan's scores and
-- order for the requested field's candidates or one consistent error.  Fields: f1
-- and f2 are typed fields 1 and 2 ordered by the first key, u is untyped on
-- the first key, Lt and Lu are typed and untyped values anchored on the
-- later key.  The unrel sources anchor on a table the index is not on.
CREATE TABLE mfm_t(id int, title text, body text);
CREATE TABLE mfm_v(id int, title varchar, body varchar);
CREATE TABLE mfm_tp(id int, title text, body text);
CREATE TABLE mfm_tc() INHERITS (mfm_tp);
CREATE TABLE mfm_vp(id int, title varchar, body varchar);
CREATE TABLE mfm_vc() INHERITS (mfm_vp);
CREATE TABLE mfm_o(id int, title text, body text);
CREATE TABLE mfm_vo(id int, title varchar, body varchar);
-- Declarative partitions: rows split across two leaves, each scored with
-- its own leaf index statistics.
CREATE TABLE mfm_tq(id int, title text, body text) PARTITION BY LIST(id);
CREATE TABLE mfm_tq1 PARTITION OF mfm_tq FOR VALUES IN (1,3);
CREATE TABLE mfm_tq2 PARTITION OF mfm_tq FOR VALUES IN (2,4);
CREATE TABLE mfm_vq(id int, title varchar, body varchar)
    PARTITION BY LIST(id);
CREATE TABLE mfm_vq1 PARTITION OF mfm_vq FOR VALUES IN (1,3);
CREATE TABLE mfm_vq2 PARTITION OF mfm_vq FOR VALUES IN (2,4);
CREATE TEMP TABLE mfm_rows(id int, title text, body text);
INSERT INTO mfm_rows VALUES
    (1,'apple apple apple','banana'),(2,'apple','banana banana banana'),
    (3,'apple banana','other'),(4,'other','apple banana');
INSERT INTO mfm_t SELECT * FROM mfm_rows;
INSERT INTO mfm_v SELECT * FROM mfm_rows;
-- Inherited rows live in the child; the parent index is storage-less and
-- both index scans and heap fallbacks score with the child index.
INSERT INTO mfm_tc SELECT * FROM mfm_rows;
INSERT INTO mfm_vc SELECT * FROM mfm_rows;
INSERT INTO mfm_o SELECT * FROM mfm_rows;
INSERT INTO mfm_vo SELECT * FROM mfm_rows;
INSERT INTO mfm_tq SELECT * FROM mfm_rows;
INSERT INTO mfm_vq SELECT * FROM mfm_rows;
CREATE INDEX mfm_t_idx ON mfm_t USING bm25(title, body)
    WITH (text_config='simple');
CREATE INDEX mfm_v_idx ON mfm_v USING bm25(title, body)
    WITH (text_config='simple');
CREATE INDEX mfm_tp_idx ON mfm_tp USING bm25(title, body)
    WITH (text_config='simple');
CREATE INDEX mfm_tc_idx ON mfm_tc USING bm25(title, body)
    WITH (text_config='simple');
CREATE INDEX mfm_vp_idx ON mfm_vp USING bm25(title, body)
    WITH (text_config='simple');
CREATE INDEX mfm_vc_idx ON mfm_vc USING bm25(title, body)
    WITH (text_config='simple');
CREATE INDEX mfm_tq_idx ON mfm_tq USING bm25(title, body)
    WITH (text_config='simple');
CREATE INDEX mfm_vq_idx ON mfm_vq USING bm25(title, body)
    WITH (text_config='simple');
CREATE FUNCTION mfm_value(idx text, fld text) RETURNS text
LANGUAGE sql IMMUTABLE AS $f$
    SELECT CASE fld
        WHEN 'f1' THEN format('bm25_query(%L, bm25_field(''title'', %L))', idx, 'apple')
        WHEN 'u' THEN format('to_bm25query(%L, %L)', 'apple', idx)
        WHEN 'Lu' THEN format('to_bm25query(%L, %L)', 'banana', idx)
        ELSE format('bm25_query(%L, bm25_field(''body'', %L))', idx, 'banana')
    END
$f$;
CREATE TABLE mfm_q(k text, row_q bm25rowquery, scalar_q bm25query);
DO $d$
DECLARE
    idx text;
    fld text;
BEGIN
    FOREACH idx IN ARRAY ARRAY['mfm_t_idx','mfm_v_idx','mfm_tp_idx',
                               'mfm_vp_idx'] LOOP
        FOREACH fld IN ARRAY ARRAY['f1','f2','u','Lt','Lu'] LOOP
            IF fld IN ('f1', 'f2', 'Lt') THEN
                EXECUTE format('INSERT INTO mfm_q VALUES (%L, %s, NULL)',
                               idx || fld, mfm_value(idx, fld));
            ELSE
                EXECUTE format('INSERT INTO mfm_q VALUES (%L, NULL, %s)',
                               idx || fld, mfm_value(idx, fld));
            END IF;
        END LOOP;
    END LOOP;
END $d$;
-- Run one cell and return "id:score ..." in output order, or the error.
-- The cell runs in a subtransaction that is always rolled back.
CREATE FUNCTION mfm_run(tbl text, typ text, fld text, src text,
                        shape text, scan text) RETURNS text
LANGUAGE plpgsql AS $f$
DECLARE
    base text := 'mfm_' || CASE typ WHEN 'varchar' THEN 'v' ELSE 't' END ||
                 CASE tbl WHEN 'inh' THEN 'p' WHEN 'part' THEN 'q'
                          ELSE '' END;
    idx text := base || '_idx';
    t text := CASE WHEN src LIKE 'unrel%' THEN 'mfm_' ||
                   CASE typ WHEN 'varchar' THEN 'v' ELSE '' END || 'o'
                   ELSE base END;
    a text := format(CASE typ WHEN 'expr' THEN 'lower(%s)' ELSE '%s' END,
                     CASE WHEN fld LIKE 'L%' THEN 'd.body' ELSE 'd.title' END);
    lhs text := CASE WHEN fld IN ('u', 'Lu') THEN a ELSE 'd' END;
    vexpr text := mfm_value(idx, fld);
    v text := CASE WHEN src IN ('custom','generic','unrel_generic')
                   THEN '$1'
                   WHEN src IN ('lateral','column') THEN
                       CASE WHEN fld IN ('f1', 'f2', 'Lt') THEN 'q.row_q'
                            ELSE 'q.scalar_q' END
                   ELSE vexpr END;
    fromx text := t || ' d' || CASE src WHEN 'column' THEN ', mfm_q q'
                                        ELSE '' END;
    w text := CASE src WHEN 'column' THEN format('q.k = %L', idx || fld)
                       ELSE 'true' END;
    core text;
    row_val bm25rowquery;
    scalar_val bm25query;
    r record;
    res text := '';
BEGIN
    core := format(CASE shape
        WHEN 'wrapper' THEN 'SELECT d.id, round((%1$s <@> %2$s)::numeric, '
            '4)::float8 AS s FROM %3$s WHERE %4$s ORDER BY %1$s <@> %2$s '
            'LIMIT 3'
        WHEN 'where' THEN 'SELECT d.id, %1$s <@> %2$s AS s FROM %3$s '
            'WHERE %4$s AND %1$s <@> %2$s < 0 ORDER BY s LIMIT 3'
        WHEN 'group' THEN 'SELECT d.id, %1$s <@> %2$s AS s, count(*) AS n '
            'FROM %3$s WHERE %4$s GROUP BY 1, 2 ORDER BY s LIMIT 3'
        WHEN 'distinct' THEN 'SELECT DISTINCT d.id, %1$s <@> %2$s AS s '
            'FROM %3$s WHERE %4$s ORDER BY s LIMIT 3'
        WHEN 'forupdate' THEN 'SELECT d.id, %1$s <@> %2$s AS s FROM %3$s '
            'WHERE %4$s ORDER BY s LIMIT 3 FOR UPDATE OF d'
        ELSE 'SELECT d.id, %1$s <@> %2$s AS s FROM %3$s WHERE %4$s '
            'ORDER BY s LIMIT 3' END, lhs, v, fromx, w);
    IF src = 'lateral' THEN
        core := format('SELECT x.id, x.s FROM mfm_q q CROSS JOIN LATERAL '
                       '(%s) x WHERE q.k = %L', core, idx || fld);
    END IF;
    IF shape = 'delete' THEN
        core := format('WITH del AS (DELETE FROM %s d0 USING (%s) sub '
                       'WHERE d0.id = sub.id RETURNING sub.id, sub.s) '
                       'SELECT id, s FROM del ORDER BY s', t, core);
    END IF;
    PERFORM set_config('plan_cache_mode', CASE
        WHEN src = 'custom' THEN 'force_custom_plan'
        WHEN src IN ('generic','unrel_generic') THEN 'force_generic_plan'
        ELSE 'auto' END, true);
    PERFORM set_config('enable_seqscan',
                       CASE scan WHEN 'idx' THEN 'off' ELSE 'on' END, true);
    PERFORM set_config('enable_indexscan',
                       CASE scan WHEN 'seq' THEN 'off' ELSE 'on' END, true);
    PERFORM set_config('enable_bitmapscan',
                       CASE scan WHEN 'seq' THEN 'off' ELSE 'on' END, true);
    BEGIN
        -- Parameterized cells run a named prepared statement, so
        -- pg_prepared_statements proves which plan each one used.
        IF v = '$1' THEN
            IF fld IN ('f1', 'f2', 'Lt') THEN
                EXECUTE 'SELECT ' || vexpr INTO row_val;
                EXECUTE format('PREPARE mfm_cell(bm25rowquery) AS %s', core);
                core := format('EXECUTE mfm_cell(%L)', row_val);
            ELSE
                EXECUTE 'SELECT ' || vexpr INTO scalar_val;
                EXECUTE format('PREPARE mfm_cell(bm25query) AS %s', core);
                core := format('EXECUTE mfm_cell(%L)', scalar_val);
            END IF;
        END IF;
        FOR r IN EXECUTE core LOOP
            res := res || concat(r.id, ':', round(r.s::numeric, 4), ' ');
        END LOOP;
        RAISE EXCEPTION USING ERRCODE = 'MFM01', MESSAGE = rtrim(res);
    EXCEPTION
        WHEN SQLSTATE 'MFM01' THEN
            res := SQLERRM;
        WHEN OTHERS THEN
            res := 'ERROR: ' || regexp_replace(SQLERRM, 'mfm_\w+', 'mfm_*',
                                               'g');
    END;
    IF v = '$1' THEN
        INSERT INTO mfm_plans
        SELECT src, generic_plans, custom_plans, res LIKE 'ERROR:%'
        FROM pg_prepared_statements WHERE name = 'mfm_cell';
        EXECUTE 'DEALLOCATE mfm_cell';
    END IF;
    RETURN res;
END $f$;
CREATE TEMP TABLE mfm_plans(src text, generic_plans bigint,
                            custom_plans bigint, failed bool);
CREATE TEMP TABLE mfm_results AS
SELECT tbl, typ, fld, src, shape, scan,
       mfm_run(tbl, typ, fld, src, shape, scan) AS res
FROM unnest(ARRAY['plain','inh']) tbl,
     unnest(ARRAY['text','varchar','expr']) typ,
     unnest(ARRAY['f1','f2','u','Lt','Lu']) fld,
     unnest(ARRAY['const','custom','generic','lateral','column',
                  'unrel_const','unrel_generic']) src,
     unnest(ARRAY['plain','wrapper','where','group','distinct','forupdate',
                  'delete']) shape,
     unnest(ARRAY['idx','seq']) scan;
-- Declarative-partition slice: typed field 2 and untyped values, ordered,
-- through index and heap plans with constant and generic values.
INSERT INTO mfm_results
SELECT 'part', typ, fld, src, 'plain', scan,
       mfm_run('part', typ, fld, src, 'plain', scan)
FROM unnest(ARRAY['text','varchar']) typ,
     unnest(ARRAY['f2','u','Lt','Lu']) fld,
     unnest(ARRAY['const','generic']) src,
     unnest(ARRAY['idx','seq']) scan;
-- The partition slice's generic cells run per-leaf index scans or a heap
-- sort, as their scan dimension names.
SET plan_cache_mode = force_generic_plan;
CREATE FUNCTION pg_temp.mfm_part_plan() RETURNS SETOF text
LANGUAGE plpgsql AS $$
DECLARE
    line text;
BEGIN
    EXECUTE 'PREPARE mfm_part(bm25rowquery) AS SELECT d.id '
        'FROM mfm_tq d ORDER BY d <@> $1 LIMIT 3';
    FOR line IN EXECUTE 'EXPLAIN (COSTS OFF) EXECUTE mfm_part('
        'bm25_query(''mfm_tq_idx'', bm25_field(''body'', ''banana'')))' LOOP
        RETURN NEXT regexp_replace(line, '''\d+''::', '''N''::', 'g');
    END LOOP;
    DEALLOCATE mfm_part;
END $$;
SET enable_seqscan = off;
SELECT pg_temp.mfm_part_plan();
RESET enable_seqscan;
SET enable_indexscan = off;
SET enable_bitmapscan = off;
\a
SELECT pg_temp.mfm_part_plan();
\a
RESET enable_indexscan;
RESET enable_bitmapscan;
RESET plan_cache_mode;
DROP FUNCTION pg_temp.mfm_part_plan();
-- Reference: constant value, plain projection, ordered index scan.
SELECT tbl, typ, fld, res AS reference
FROM mfm_results
WHERE src = 'const' AND shape = 'plain' AND scan = 'idx'
ORDER BY tbl DESC, typ, fld;
-- Parameterized cells ran a reusable prepared statement under the plan kind
-- their source names; a custom cell that fails while planning reports none.
SELECT src,
       bool_or(generic_plans > 0) AS uses_generic_plan,
       bool_or(custom_plans > 0) AS uses_custom_plan,
       bool_or(failed) AS has_errors,
       count(*) AS cells
FROM mfm_plans GROUP BY 1 ORDER BY 1;
-- Successful cells must match their reference; unsupported cells must error.
SELECT r.fld,
       bool_and(r.res = ref.res OR r.res LIKE 'ERROR:%') AS matches_or_errors,
       bool_or(r.res = ref.res) AS has_matching_result,
       bool_or(r.res LIKE 'ERROR:%') AS has_errors
FROM mfm_results r
JOIN mfm_results ref
  ON ref.tbl = r.tbl AND ref.typ = r.typ AND ref.fld = r.fld
 AND ref.src = 'const' AND ref.shape = 'plain' AND ref.scan = 'idx'
WHERE NOT (r.src = 'const' AND r.shape = 'plain' AND r.scan = 'idx')
GROUP BY 1
ORDER BY 1;
-- A multi-clause query orders a SELECT's index scan.  Under row locks or in
-- DML the ORDER BY score is re-evaluated standalone, which takes one clause.
SET enable_seqscan = off;
SELECT id FROM mfm_t
ORDER BY mfm_t <@> bm25_query('mfm_t_idx', bm25_field('title', 'apple'),
                              bm25_field('body', 'banana', 2.0))
LIMIT 3;
SELECT id FROM mfm_t
ORDER BY mfm_t <@> bm25_query('mfm_t_idx', bm25_field('title', 'apple'),
                              bm25_field('body', 'banana', 2.0))
LIMIT 3 FOR UPDATE;
DELETE FROM mfm_t WHERE id IN (
    SELECT id FROM mfm_t
    ORDER BY mfm_t <@> bm25_query('mfm_t_idx', bm25_field('title', 'apple'),
                                  bm25_field('body', 'banana', 2.0))
    LIMIT 1);
RESET enable_seqscan;
DROP TABLE mfm_results, mfm_rows, mfm_q, mfm_plans;
DROP FUNCTION mfm_run(text, text, text, text, text, text);
DROP FUNCTION mfm_value(text, text);
DROP TABLE mfm_t, mfm_v, mfm_tp, mfm_tc, mfm_vp, mfm_vc, mfm_o, mfm_vo,
    mfm_tq, mfm_vq;
DROP EXTENSION pg_textsearch CASCADE;
