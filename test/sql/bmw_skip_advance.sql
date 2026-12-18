-- Coverage / regression test for the BMW block_max_skip_advance path
-- (issue #355).
--
-- The fix in src/scoring/bmw.c changed block_max_skip_advance() to
-- pick the pivot term whose current block ends *soonest* as the
-- term to seek forward, instead of the highest-max_score term. The
-- old selection could pick a term whose cur_doc_id was already past
-- min_block_end + 1, making seek_term_to_doc a no-op and spinning
-- the outer WAND loop forever on certain MS MARCO data
-- distributions.
--
-- A deterministic SQL workload that triggers the *old* infinite loop
-- has been elusive to construct synthetically: real-world repro
-- requires the ~8.8M-passage MS MARCO corpus with concurrent-insert
-- segment topology. Internal HorizonDB tests at Microsoft are the
-- real validation signal for the bug.
--
-- This test is a coverage-focused smoke test: it builds a workload
-- that reliably enters block_max_skip_advance many times (verified
-- via pg_textsearch.log_bmw_stats: seeks_performed > 0), exercising
-- the patched code path. statement_timeout ensures any future
-- regression that reintroduces a no-op-seek hang is caught quickly
-- rather than burning the whole test run.
CREATE EXTENSION IF NOT EXISTS pg_textsearch;

SET enable_seqscan = off;
SET statement_timeout = '30s';

CREATE TABLE bmw_skip_advance (id serial PRIMARY KEY, content text);

-- Anchor docs: short with high TF on two query terms, raise the
-- top-k threshold so most subsequent blocks fail block_max upper
-- bound and force the WAND loop into block_max_skip_advance.
INSERT INTO bmw_skip_advance (content)
SELECT 'alpha alpha alpha alpha alpha beta beta beta beta beta'
FROM generate_series(1, 20);

-- Bulk: each doc omits exactly one of the four query terms in
-- rotation. The four per-term posting lists end up misaligned, so
-- per-term block boundaries land at different doc_ids -- which is
-- exactly the data condition for the WAND skip-advance path.
INSERT INTO bmw_skip_advance (content)
SELECT CASE i % 4
         WHEN 0 THEN       'beta gamma delta '
         WHEN 1 THEN 'alpha gamma delta '
         WHEN 2 THEN 'alpha beta delta '
         ELSE        'alpha beta gamma '
       END
       || array_to_string(ARRAY(
           SELECT 'filler' || g FROM generate_series(1, 80) g), ' ')
FROM generate_series(1, 5000) i;

CREATE INDEX bmw_skip_advance_idx ON bmw_skip_advance USING bm25(content)
    WITH (text_config = 'simple');

-- This query exercises block_max_skip_advance heavily. Asserting it
-- terminates and returns 10 rows is the regression signal -- any
-- future change that reintroduces the no-op-seek would cause this to
-- hang and statement_timeout would fire.
SELECT count(*) AS got_results FROM (
    SELECT id FROM bmw_skip_advance
    ORDER BY content <@> to_bm25query(
        'alpha beta gamma delta', 'bmw_skip_advance_idx')
    LIMIT 10
) sub;

-- Same query under BMW stats logging, to exercise the
-- seeks_performed / blocks_skipped accounting in the patched
-- function. (The stats LOG line itself is filtered out of pg_regress
-- diff comparison via :v variable; we just want the code path
-- exercised.)
SET pg_textsearch.log_bmw_stats = on;
SELECT count(*) AS got_results FROM (
    SELECT id FROM bmw_skip_advance
    ORDER BY content <@> to_bm25query(
        'alpha beta gamma delta', 'bmw_skip_advance_idx')
    LIMIT 10
) sub;
SET pg_textsearch.log_bmw_stats = off;

-- Now exercise the *memtable* scoring paths (single-term and
-- multi-term), where the CHECK_FOR_INTERRUPTS calls added by this
-- patch sit. Above this point everything was in segments after
-- CREATE INDEX. Inserting fresh docs here without forcing a spill
-- leaves them in the memtable, so the next queries traverse both
-- segments (via BMW skip-advance) and the memtable.
INSERT INTO bmw_skip_advance (content)
SELECT 'alpha beta gamma delta extra_memtable_token'
FROM generate_series(1, 100);

-- Single-term query against memtable (score_memtable_single_term).
SELECT count(*) FROM (
    SELECT id FROM bmw_skip_advance
    ORDER BY content <@> to_bm25query(
        'extra_memtable_token', 'bmw_skip_advance_idx')
    LIMIT 5
) sub;

-- Multi-term query against memtable (score_memtable_multi_term).
SELECT count(*) FROM (
    SELECT id FROM bmw_skip_advance
    ORDER BY content <@> to_bm25query(
        'alpha extra_memtable_token', 'bmw_skip_advance_idx')
    LIMIT 5
) sub;

DROP TABLE bmw_skip_advance;

CREATE TABLE bmw_shallow_pruning (id int, content text);
SET pg_textsearch.bulk_load_threshold = 0;
SET pg_textsearch.memtable_pages_threshold = 0;
SET max_parallel_maintenance_workers = 0;
INSERT INTO bmw_shallow_pruning
SELECT g, CASE g % 3
    WHEN 0 THEN 'alpha beta '
    WHEN 1 THEN 'alpha gamma '
    ELSE 'beta gamma ' END || repeat('padding ', 96)
FROM generate_series(1, 32768) g;
INSERT INTO bmw_shallow_pruning VALUES
    (32769, repeat('alpha beta gamma ', 100));
CREATE INDEX bmw_shallow_pruning_idx ON bmw_shallow_pruning USING bm25(content)
WITH (text_config = 'simple');
INSERT INTO bmw_shallow_pruning VALUES
    (32770, repeat('alpha beta gamma ', 20));

CREATE FUNCTION pg_temp.shallow_pruning_is_bounded()
RETURNS boolean LANGUAGE plpgsql AS $$
DECLARE
    plan json;
BEGIN
    EXECUTE $q$
        EXPLAIN (ANALYZE, TIMING OFF, BUFFERS, FORMAT JSON)
        SELECT id FROM bmw_shallow_pruning
        ORDER BY content <@> to_bm25query(
            'alpha beta gamma', 'bmw_shallow_pruning_idx')
        LIMIT 1
    $q$ INTO plan;
    RETURN plan->0->'Plan'->'Plans'->0->>'Node Type' = 'Index Scan'
       AND (plan->0->'Plan'->>'Shared Hit Blocks')::bigint
         + (plan->0->'Plan'->>'Shared Read Blocks')::bigint < 256;
END
$$;
-- Weak, misaligned blocks should be rejected without decoding their postings.
SELECT pg_temp.shallow_pruning_is_bounded() AS shallow_pruning_bounded;
SET log_statement = none;
SET client_min_messages = log;
SET pg_textsearch.log_bmw_stats = on;
SELECT id FROM bmw_shallow_pruning
ORDER BY content <@> to_bm25query(
    'alpha beta gamma', 'bmw_shallow_pruning_idx')
LIMIT 1;
RESET pg_textsearch.log_bmw_stats;
RESET client_min_messages;
RESET log_statement;
DROP TABLE bmw_shallow_pruning;

CREATE TABLE bmw_shallow_ties (id int, content text);
INSERT INTO bmw_shallow_ties
SELECT g, 'alpha beta keep' FROM generate_series(1, 8192) g;
INSERT INTO bmw_shallow_ties VALUES
    (8193, repeat('alpha beta ', 100));
CREATE INDEX bmw_shallow_ties_idx ON bmw_shallow_ties USING bm25(content)
WITH (text_config = 'simple');
INSERT INTO bmw_shallow_ties VALUES (8194, 'padding'), (8195, 'alpha beta keep');
SELECT bm25_spill_index('bmw_shallow_ties_idx') IS NOT NULL AS ties_spilled;
-- An older segment's equal score can win the heap's tie-break.
SET default_text_search_config = 'pg_catalog.simple';
EXPLAIN (COSTS OFF)
SELECT id FROM bmw_shallow_ties
WHERE content @@ 'alpha & keep'::tsquery
ORDER BY content <@> to_bm25query('alpha beta', 'bmw_shallow_ties_idx')
LIMIT 1;
SELECT id FROM bmw_shallow_ties
WHERE content @@ 'alpha & keep'::tsquery
ORDER BY content <@> to_bm25query('alpha beta', 'bmw_shallow_ties_idx')
LIMIT 1;
RESET default_text_search_config;
DROP TABLE bmw_shallow_ties;

CREATE TABLE bmw_shallow_sparse (id int, content text);
INSERT INTO bmw_shallow_sparse
SELECT g,
    CASE WHEN g % 7 = 0 THEN 'what ' ELSE '' END ||
    CASE WHEN g % 19 = 0 THEN 'good ' ELSE '' END ||
    CASE WHEN g % 2 = 0 THEN 'for ' ELSE '' END ||
    CASE WHEN g % 3 = 0 THEN 'a ' ELSE '' END ||
    CASE WHEN g % 5 = 0 THEN 'is ' ELSE '' END ||
    CASE WHEN g % 43 = 0 THEN repeat('popul ', 5) ELSE '' END ||
    CASE WHEN g % 67 = 0 THEN repeat('size ', 7) ELSE '' END ||
    CASE WHEN g % 101 = 0 THEN repeat('sampl ', 3) ELSE '' END ||
    CASE WHEN g % 257 = 0 THEN '' ELSE repeat('padding ', 96) END
FROM generate_series(1, 32768) g;
INSERT INTO bmw_shallow_sparse VALUES
    (32769, repeat('what good for a is popul size sampl ', 100));
CREATE INDEX bmw_shallow_sparse_idx ON bmw_shallow_sparse USING bm25(content)
WITH (text_config = 'simple');
-- Sparse non-pivot cursors must not move backward when a seek overshoots.
SELECT id FROM bmw_shallow_sparse
ORDER BY content <@> to_bm25query(
    'what good for a is popul size sampl', 'bmw_shallow_sparse_idx')
LIMIT 1;
DROP TABLE bmw_shallow_sparse;
RESET pg_textsearch.bulk_load_threshold;
RESET pg_textsearch.memtable_pages_threshold;
RESET max_parallel_maintenance_workers;
DROP EXTENSION pg_textsearch CASCADE;
