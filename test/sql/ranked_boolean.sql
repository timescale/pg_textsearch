CREATE EXTENSION pg_textsearch;
SET default_text_search_config = 'pg_catalog.simple';
SET client_min_messages = WARNING;
SET enable_seqscan = off;
SET jit = off;
SET pg_textsearch.filtered_seed = off;
SET pg_textsearch.default_limit = 1;

CREATE TABLE ranked_boolean_docs (id integer PRIMARY KEY, body text);
INSERT INTO ranked_boolean_docs
SELECT g, repeat('alpha ', 100) FROM generate_series(1, 1024) g;
INSERT INTO ranked_boolean_docs
SELECT g, 'alpha ' || repeat('padding ', 100) || 'beta'
FROM generate_series(1025, 1044) g;
INSERT INTO ranked_boolean_docs VALUES (1045, 'alpha alpha beta');
CREATE INDEX ranked_boolean_idx ON ranked_boolean_docs USING bm25(body)
WITH (text_config = 'simple');
INSERT INTO ranked_boolean_docs VALUES
    (9001, 'alpha alpha alpha beta'),
    (9002, 'beta alpha'),
    (9003, 'alpha alpha alpha alpha padding beta');

CREATE FUNCTION pg_temp.ranked_boolean_plan(query text)
RETURNS boolean LANGUAGE plpgsql AS $$
DECLARE
    plan json;
BEGIN
    EXECUTE 'EXPLAIN (FORMAT JSON, COSTS OFF) ' || query INTO plan;
    RETURN plan->0->'Plan'->'Plans'->0->>'Node Type' = 'Index Scan'
       AND plan->0->'Plan'->'Plans'->0->>'Index Cond' IS NOT NULL
       AND plan->0->'Plan'->'Plans'->0->>'Order By' IS NOT NULL;
END
$$;

SELECT pg_temp.ranked_boolean_plan($q$
    SELECT id FROM ranked_boolean_docs
    WHERE body @@ 'alpha & beta'::tsquery
    ORDER BY body <@> to_bm25query('alpha', 'ranked_boolean_idx')
    LIMIT 1
$q$) AS boolean_ordered_index_scan;

-- Rejected high-scoring documents must not fill the internal top-k heap.
SELECT bm25_debug_scoring_passes(true) >= 0 AS reset_passes;
SELECT id FROM ranked_boolean_docs
WHERE body @@ 'alpha & beta & !padding'::tsquery
ORDER BY body <@> to_bm25query('alpha', 'ranked_boolean_idx')
LIMIT 1;
SELECT bm25_debug_scoring_passes(true) = 1 AS filter_before_topk;

-- A pushed predicate must not discard the scan's LIMIT/OFFSET hint.
SELECT count(*) AS limited_matches FROM (
    SELECT id FROM ranked_boolean_docs
    WHERE body @@ 'alpha & beta'::tsquery
    ORDER BY body <@> to_bm25query('alpha', 'ranked_boolean_idx')
    LIMIT 5 OFFSET 5
) s;
SELECT bm25_debug_scoring_passes(true) = 1 AS boolean_limit_seeded;

-- A tiebreak column puts an Incremental Sort between Limit and the scan.
SELECT id FROM ranked_boolean_docs
WHERE body @@ 'alpha & beta'::tsquery
ORDER BY body <@> to_bm25query('alpha', 'ranked_boolean_idx'), id
LIMIT 3;
SELECT bm25_debug_scoring_passes(true) = 1 AS tiebreak_limit_seeded;

-- A huge tiebreak LIMIT starts from a capped batch and grows as needed,
-- rather than allocating 1.5 times the LIMIT up front.
SELECT count(*) AS huge_limit_rows FROM (
    SELECT id FROM ranked_boolean_docs
    ORDER BY body <@> to_bm25query('alpha', 'ranked_boolean_idx'), id
    LIMIT 200000000
) s;
SELECT bm25_debug_scoring_passes(true) >= 1 AS huge_limit_scored;

SET pg_textsearch.filtered_seed = on;
SELECT count(*) AS residual_matches FROM (
    SELECT id FROM ranked_boolean_docs
    WHERE body @@ 'alpha & beta'::tsquery AND id % 2 = 0
    ORDER BY body <@> to_bm25query('alpha', 'ranked_boolean_idx')
    LIMIT 5
) s;
SELECT bm25_debug_scoring_passes(true) > 1 AS residual_qual_keeps_backoff;
SET pg_textsearch.filtered_seed = off;
SET pg_textsearch.default_limit = 1000;
SELECT count(*) AS lossy_matches FROM (
    SELECT id FROM ranked_boolean_docs
    WHERE body @@ 'alpha <-> beta'::tsquery
    ORDER BY body <@> to_bm25query('alpha', 'ranked_boolean_idx')
    LIMIT 2
) s;
SELECT bm25_debug_scoring_passes(true) = 1 AS lossy_qual_keeps_default;
SET pg_textsearch.default_limit = 1;

SET pg_textsearch.memtable_cache_enabled = off;
SELECT id FROM ranked_boolean_docs
WHERE body @@ 'alpha & beta & !padding'::tsquery
ORDER BY body <@> to_bm25query('alpha', 'ranked_boolean_idx')
LIMIT 1;
RESET pg_textsearch.memtable_cache_enabled;

-- Positions are rechecked against the heap, with deeper scoring as needed.
SELECT array_agg(id ORDER BY id) AS phrase_matches FROM (
    SELECT id FROM ranked_boolean_docs
    WHERE body @@ 'alpha <-> beta'::tsquery
    ORDER BY body <@> to_bm25query('alpha', 'ranked_boolean_idx')
    LIMIT 2
) s;
SELECT bm25_debug_scoring_passes(true) > 1 AS phrase_recheck_backoff;

-- Full-set oracles use hand-derived IDs, independently of scoring.
SELECT array_agg(id ORDER BY id) AS boolean_matches FROM (
    SELECT id FROM ranked_boolean_docs
    WHERE body @@ '(beta | (alpha & absent)) & !padding'::tsquery
    ORDER BY body <@> to_bm25query('alpha beta', 'ranked_boolean_idx')
    LIMIT 2000
) s;
SELECT array_agg(id ORDER BY id) AS prefix_matches FROM (
    SELECT id FROM ranked_boolean_docs
    WHERE body @@ 'alpha & bet:* & !padding'::tsquery
    ORDER BY body <@> to_bm25query('alpha', 'ranked_boolean_idx')
    LIMIT 2000
) s;
SELECT count(*) AS weighted_matches FROM (
    SELECT id FROM ranked_boolean_docs
    WHERE body @@ 'alpha:A'::tsquery
    ORDER BY body <@> to_bm25query('alpha', 'ranked_boolean_idx')
    LIMIT 2000
) s;

SET plan_cache_mode = force_generic_plan;
PREPARE ranked_boolean_scan(tsquery) AS
SELECT id FROM ranked_boolean_docs WHERE body @@ $1
ORDER BY body <@> to_bm25query('alpha', 'ranked_boolean_idx')
LIMIT 1;
SELECT pg_temp.ranked_boolean_plan(
    'EXECUTE ranked_boolean_scan(''beta & !padding''::tsquery)'
) AS generic_boolean_ordered_index_scan;
EXECUTE ranked_boolean_scan('beta & !padding'::tsquery);
EXECUTE ranked_boolean_scan('alpha <-> beta'::tsquery);
EXECUTE ranked_boolean_scan(NULL);
EXECUTE ranked_boolean_scan(''::tsquery);
-- Unknown predicates use SQL filtering, including over-budget queries.
SELECT '(beta & !padding) | ' || string_agg('unused' || g, ' | ')
    AS oversized_query FROM generate_series(1, 63) g \gset
EXECUTE ranked_boolean_scan(:'oversized_query'::tsquery);
SELECT '!alpha & ' || string_agg('!unused' || g, ' & ')
    AS oversized_query FROM generate_series(1, 64) g \gset
EXECUTE ranked_boolean_scan(:'oversized_query'::tsquery);
DEALLOCATE ranked_boolean_scan;
RESET plan_cache_mode;

SELECT wanted.n, found.id
FROM (VALUES
    (1, 'beta & !padding'::tsquery),
    (2, 'alpha <-> beta'::tsquery),
    (3, 'padding'::tsquery),
    (4, NULL::tsquery)
) wanted(n, query)
LEFT JOIN LATERAL (
    SELECT id FROM ranked_boolean_docs WHERE body @@ wanted.query
    ORDER BY body <@> to_bm25query('alpha', 'ranked_boolean_idx')
    LIMIT 1
) found ON true
ORDER BY wanted.n;

CREATE FUNCTION pg_temp.ranked_boolean_standalone(doc_id integer)
RETURNS float8 LANGUAGE plpgsql AS $$
BEGIN
    RETURN (
        SELECT body <@> to_bm25query('alpha beta', 'ranked_boolean_idx')
        FROM ranked_boolean_docs WHERE id = doc_id
    );
END
$$;
-- Deliberately compare cached index scores with standalone scoring.
SELECT bool_and(abs(score - pg_temp.ranked_boolean_standalone(id))
                < 0.000001) AS score_parity
FROM (
    SELECT id,
           body <@> to_bm25query('alpha beta', 'ranked_boolean_idx') AS score
    FROM ranked_boolean_docs
    WHERE body @@ 'alpha & beta & !padding'::tsquery
    ORDER BY body <@> to_bm25query('alpha beta', 'ranked_boolean_idx')
    LIMIT 10
) s;

BEGIN;
DECLARE ranked_boolean_cursor CURSOR FOR
SELECT id FROM ranked_boolean_docs
WHERE body @@ 'alpha & beta & !padding'::tsquery
ORDER BY body <@> to_bm25query('alpha', 'ranked_boolean_idx');
FETCH 1 FROM ranked_boolean_cursor;
SELECT bm25_spill_index('ranked_boolean_idx') > 0 AS cursor_spilled;
FETCH 2 FROM ranked_boolean_cursor;
CLOSE ranked_boolean_cursor;
COMMIT;
INSERT INTO ranked_boolean_docs VALUES (1046, 'alpha padding beta');

DELETE FROM ranked_boolean_docs WHERE id = 9001;
SELECT id FROM ranked_boolean_docs
WHERE body @@ 'alpha & beta & !padding'::tsquery
ORDER BY body <@> to_bm25query('alpha', 'ranked_boolean_idx')
LIMIT 1;
SELECT bm25_spill_index('ranked_boolean_idx') > 0 AS spilled;
SELECT id FROM ranked_boolean_docs
WHERE body @@ 'alpha & beta & !padding'::tsquery
ORDER BY body <@> to_bm25query('alpha', 'ranked_boolean_idx')
LIMIT 1;
SELECT bm25_force_merge('ranked_boolean_idx') IS NOT NULL AS merged;
SELECT array_agg(id ORDER BY id) AS merged_matches FROM (
    SELECT id FROM ranked_boolean_docs
    WHERE body @@ 'alpha & beta & !padding'::tsquery
    ORDER BY body <@> to_bm25query('alpha beta', 'ranked_boolean_idx')
    LIMIT 2000
) s;

-- A large SQL limit must not become an oversized initial scoring batch.
SELECT count(*) AS large_limit_matches FROM (
    SELECT id FROM ranked_boolean_docs
    WHERE body @@ 'alpha & beta'::tsquery
    ORDER BY body <@> to_bm25query('alpha', 'ranked_boolean_idx')
    LIMIT 200000000
) s;

DROP TABLE ranked_boolean_docs;

CREATE TABLE ranked_disjoint_docs (id integer PRIMARY KEY, body text);
INSERT INTO ranked_disjoint_docs VALUES
    (1, 'alpha beta'), (2, 'beta'), (3, ''), (4, 'gamma');
CREATE INDEX ranked_disjoint_idx ON ranked_disjoint_docs USING bm25(body)
WITH (text_config = 'simple');
CREATE FUNCTION pg_temp.ranked_score_is_cached()
RETURNS boolean LANGUAGE plpgsql AS $$
DECLARE
    plan json;
BEGIN
    EXECUTE $q$
        EXPLAIN (FORMAT JSON, COSTS OFF, VERBOSE)
        SELECT id,
               body <@> to_bm25query('alpha', 'ranked_disjoint_idx') AS score
        FROM ranked_disjoint_docs WHERE body @@ 'alpha'::tsquery
        ORDER BY body <@> to_bm25query('alpha', 'ranked_disjoint_idx') LIMIT 1
    $q$ INTO plan;
    RETURN (plan->0->'Plan'->'Plans'->0->'Output')::text
           LIKE '%bm25_get_current_score%';
END
$$;
SELECT pg_temp.ranked_score_is_cached() AS constant_filter_score_cached;
-- Filtering must retain matches that have a zero ranking score.
SELECT array_agg(id ORDER BY id) AS disjoint_matches FROM (
    SELECT id FROM ranked_disjoint_docs WHERE body @@ 'beta'::tsquery
    ORDER BY body <@> to_bm25query('alpha', 'ranked_disjoint_idx') LIMIT 10
) s;
SELECT array_agg(id ORDER BY id) AS disjoint_or_matches FROM (
    SELECT id FROM ranked_disjoint_docs WHERE body @@ 'alpha | gamma'::tsquery
    ORDER BY body <@> to_bm25query('alpha', 'ranked_disjoint_idx') LIMIT 10
) s;
SELECT array_agg(id ORDER BY id) AS prefix_zero_scores FROM (
    SELECT id FROM ranked_disjoint_docs WHERE body @@ 'bet:*'::tsquery
    ORDER BY body <@> to_bm25query('alpha', 'ranked_disjoint_idx') LIMIT 10
) s;
SELECT array_agg(id ORDER BY id) AS pure_not_matches FROM (
    SELECT id FROM ranked_disjoint_docs WHERE body @@ '!absent'::tsquery
    ORDER BY body <@> to_bm25query('alpha', 'ranked_disjoint_idx') LIMIT 10
) s;
SELECT array_agg(id ORDER BY id) AS no_rank_matches FROM (
    SELECT id FROM ranked_disjoint_docs WHERE body @@ 'beta'::tsquery
    ORDER BY body <@> to_bm25query('absent', 'ranked_disjoint_idx') LIMIT 10
) s;
-- Zero-score matches stream after the positive ones without re-scoring,
-- from segments and the memtable.  The sparse prefix drives candidates
-- through each expansion's postings in turn, so a document holding two
-- expansions is offered twice and must be returned once.
CREATE TABLE ranked_tail_docs (id integer PRIMARY KEY, body text);
INSERT INTO ranked_tail_docs
SELECT g, 'common'
          || CASE WHEN g % 10 = 0 THEN ' tailx taily' ELSE '' END
          || CASE WHEN g % 200 = 0 THEN ' rare' ELSE '' END
FROM generate_series(1, 600) g;
CREATE INDEX ranked_tail_idx ON ranked_tail_docs USING bm25(body)
WITH (text_config = 'simple');
INSERT INTO ranked_tail_docs
SELECT g, 'common'
          || CASE WHEN g % 10 = 0 THEN ' tailx' ELSE '' END
          || CASE WHEN g = 650 THEN ' rare' ELSE '' END
FROM generate_series(601, 650) g;
SET pg_textsearch.default_limit = 8;
SELECT bm25_debug_scoring_passes(true) >= 0 AS reset_passes;
SELECT count(*) AS tail_rows, count(DISTINCT id) AS tail_distinct,
       array_agg(id ORDER BY ord) FILTER (WHERE ord <= 4) AS tail_positives
FROM (
    SELECT id, row_number() OVER () AS ord FROM (
        SELECT id FROM ranked_tail_docs WHERE body @@ 'common'::tsquery
        ORDER BY body <@> to_bm25query('rare', 'ranked_tail_idx')
    ) ranked
) s;
SELECT bm25_debug_scoring_passes(true) = 1 AS tail_single_pass;
SELECT count(*) AS prefix_tail_rows, count(DISTINCT id) AS prefix_tail_distinct
FROM (
    SELECT id FROM ranked_tail_docs WHERE body @@ 'common & tail:*'::tsquery
    ORDER BY body <@> to_bm25query('rare', 'ranked_tail_idx')
) s;
SET pg_textsearch.default_limit = 1;
DROP TABLE ranked_tail_docs;
-- An index created empty has no segments: the tail is memtable-only.
CREATE TABLE ranked_tail_empty (id integer PRIMARY KEY, body text);
CREATE INDEX ranked_tail_empty_idx ON ranked_tail_empty USING bm25(body)
WITH (text_config = 'simple');
INSERT INTO ranked_tail_empty
SELECT g, 'common' || CASE WHEN g = 3 THEN ' rare' ELSE '' END
FROM generate_series(1, 5) g;
SELECT array_agg(id ORDER BY id) AS memtable_tail FROM (
    SELECT id FROM ranked_tail_empty WHERE body @@ 'common'::tsquery
    ORDER BY body <@> to_bm25query('rare', 'ranked_tail_empty_idx')
) s;
DROP TABLE ranked_tail_empty;
SET plan_cache_mode = force_generic_plan;
PREPARE ranked_disjoint_scan(tsquery) AS
SELECT id FROM ranked_disjoint_docs WHERE body @@ $1
ORDER BY body <@> to_bm25query('alpha', 'ranked_disjoint_idx') LIMIT 10;
EXECUTE ranked_disjoint_scan('beta'::tsquery);
DEALLOCATE ranked_disjoint_scan;
PREPARE ranked_unknown_score(bm25query) AS
SELECT id FROM ranked_disjoint_docs WHERE body @@ 'alpha'::tsquery
ORDER BY body <@> $1 LIMIT 10;
EXECUTE ranked_unknown_score(to_bm25query('absent', 'ranked_disjoint_idx'));
DEALLOCATE ranked_unknown_score;
RESET plan_cache_mode;
CREATE FUNCTION pg_temp.ranked_recheck_query()
RETURNS tsquery LANGUAGE plpgsql STABLE AS $$
BEGIN
    PERFORM id FROM ranked_disjoint_docs
    ORDER BY body <@> to_bm25query('beta', 'ranked_disjoint_idx') LIMIT 1;
    RETURN 'alpha:D'::tsquery;
END
$$;
CREATE FUNCTION pg_temp.ranked_disjoint_score(doc_id integer)
RETURNS float8 LANGUAGE plpgsql AS $$
BEGIN
    RETURN (
        SELECT body <@> to_bm25query('alpha', 'ranked_disjoint_idx')
        FROM ranked_disjoint_docs WHERE id = doc_id
    );
END
$$;
-- A nested scan in an index recheck must not replace the projected score.
CREATE TEMP TABLE ranked_recheck_scores AS
SELECT id, body <@> to_bm25query('alpha', 'ranked_disjoint_idx') AS score
FROM ranked_disjoint_docs WHERE body @@ pg_temp.ranked_recheck_query()
ORDER BY body <@> to_bm25query('alpha', 'ranked_disjoint_idx') LIMIT 10;
SELECT count(*) = 1 AND
       bool_and(abs(score - pg_temp.ranked_disjoint_score(id)) < 0.000001)
       AS recheck_score_parity
FROM ranked_recheck_scores;
DROP TABLE ranked_recheck_scores;

\pset format unaligned
SELECT name, pg_temp.ranked_boolean_plan(format($q$
    SELECT id FROM ranked_disjoint_docs WHERE body @@ %L::tsquery
    ORDER BY body <@> to_bm25query(%L, 'ranked_disjoint_idx') LIMIT 10
$q$, predicate, ranking)) AS ordered_index_scan
FROM (VALUES
    ('independent', 'beta', 'alpha'),
    ('nested', '(beta | gamma) & !alpha', 'alpha gamma'),
    ('negative', '!alpha', 'alpha'),
    ('prefix', 'bet:*', 'alpha'),
    ('anchored prefix', 'beta & bet:*', 'alpha'),
    ('anchored disjunction', '(beta & bet:*) | (gamma & gam:*)', 'alpha'),
    ('prefix disjunction', 'beta | bet:*', 'alpha'),
    ('negated prefix', '!alpha & bet:*', 'alpha'),
    ('weighted', 'beta:A', 'alpha'),
    ('empty ranking', 'beta', '')
) cases(name, predicate, ranking)
ORDER BY name;
SELECT pg_temp.ranked_boolean_plan($q$
    SELECT id FROM ranked_disjoint_docs
    WHERE body @@ 'beta'::tsquery AND body @@ '!alpha'::tsquery
    ORDER BY body <@> to_bm25query('alpha', 'ranked_disjoint_idx') LIMIT 10
$q$) AS multiple_boolean_keys;
SELECT pg_temp.ranked_boolean_plan($q$
    SELECT id FROM ranked_disjoint_docs
    WHERE body @@ 'beta'::tsquery
    ORDER BY body <@> to_bm25query('absent', 'ranked_disjoint_idx'),
             body <@> to_bm25query('alpha', 'ranked_disjoint_idx')
    LIMIT 10
$q$) AS multiple_order_keys_use_index;
SELECT array_agg(id ORDER BY id) AS multiple_order_key_matches FROM (
    SELECT id FROM ranked_disjoint_docs WHERE body @@ 'beta'::tsquery
    ORDER BY body <@> to_bm25query('absent', 'ranked_disjoint_idx'),
             body <@> to_bm25query('alpha', 'ranked_disjoint_idx')
    LIMIT 10
) s;
-- One key that requires an exact term lets ranked scans filter the rest.
SELECT pg_temp.ranked_boolean_plan($q$
    SELECT id FROM ranked_disjoint_docs
    WHERE body @@ 'bet:*'::tsquery AND body @@ 'beta | gamma'::tsquery
    ORDER BY body <@> to_bm25query('alpha', 'ranked_disjoint_idx') LIMIT 10
$q$) AS anchored_prefix_keys;
SELECT 'beta | ' || string_agg('unused' || g, ' | ') AS oversized_query
FROM generate_series(1, 64) g \gset
SELECT pg_temp.ranked_boolean_plan(format($q$
    SELECT id FROM ranked_disjoint_docs WHERE body @@ %L::tsquery
    ORDER BY body <@> to_bm25query('alpha', 'ranked_disjoint_idx') LIMIT 10
$q$, :'oversized_query')) AS oversized_ordered_index_scan;
SELECT array_agg(id ORDER BY id) AS oversized_matches FROM (
    SELECT id FROM ranked_disjoint_docs
    WHERE body @@ :'oversized_query'::tsquery
    ORDER BY body <@> to_bm25query('alpha', 'ranked_disjoint_idx') LIMIT 10
) s;
SELECT array_agg(id ORDER BY id) AS nested_zero_matches FROM (
    SELECT id FROM ranked_disjoint_docs
    WHERE body @@ '(beta | gamma) & !alpha'::tsquery
    ORDER BY body <@> to_bm25query('alpha absent', 'ranked_disjoint_idx')
    LIMIT 10
) s;
SELECT count(*) = 2 AND bool_and(score = 0) AS empty_ranking_scores FROM (
    SELECT body <@> to_bm25query('', 'ranked_disjoint_idx') AS score
    FROM ranked_disjoint_docs WHERE body @@ 'beta'::tsquery
    ORDER BY body <@> to_bm25query('', 'ranked_disjoint_idx') LIMIT 10
) s;

SET plan_cache_mode = force_generic_plan;
PREPARE ranked_runtime_both(tsquery, bm25query) AS
SELECT id, (body <@> $2) IS NULL AS null_score
FROM ranked_disjoint_docs WHERE body @@ $1
ORDER BY body <@> $2 LIMIT 10;
SELECT pg_temp.ranked_boolean_plan($q$
    EXECUTE ranked_runtime_both(
        'beta', to_bm25query('absent', 'ranked_disjoint_idx'))
$q$) AS runtime_queries_ordered_index_scan;
EXECUTE ranked_runtime_both(
    'beta', to_bm25query('absent', 'ranked_disjoint_idx'));
EXECUTE ranked_runtime_both('!absent', NULL);
EXECUTE ranked_runtime_both(
    NULL, to_bm25query('alpha', 'ranked_disjoint_idx'));
EXECUTE ranked_runtime_both(
    'beta', to_bm25query('absent', 'ranked_disjoint_idx'));
DEALLOCATE ranked_runtime_both;
PREPARE ranked_runtime_keys(tsquery, tsquery) AS
SELECT id FROM ranked_disjoint_docs WHERE body @@ $1 AND body @@ $2
ORDER BY body <@> to_bm25query('alpha', 'ranked_disjoint_idx') LIMIT 10;
EXECUTE ranked_runtime_keys('beta', '!alpha');
EXECUTE ranked_runtime_keys('', 'beta');
EXECUTE ranked_runtime_keys('beta', '');
EXECUTE ranked_runtime_keys(NULL, 'beta');
EXECUTE ranked_runtime_keys('beta', '!absent');

-- Individually bounded runtime keys can exceed the combined operand cap.
SELECT 'beta | ' || string_agg('unused' || g, ' | ') AS first_query,
       '!alpha & ' || string_agg('!unused' || g, ' & ') AS second_query
FROM generate_series(1, 39) g \gset
EXECUTE ranked_runtime_keys(:'first_query', :'second_query');
DEALLOCATE ranked_runtime_keys;
PREPARE boolean_runtime_keys(tsquery, tsquery) AS
SELECT array_agg(id ORDER BY id) AS runtime_matches
FROM ranked_disjoint_docs WHERE body @@ $1 AND body @@ $2;
EXECUTE boolean_runtime_keys(:'first_query', :'second_query');
DEALLOCATE boolean_runtime_keys;
PREPARE boolean_mixed_keys(tsquery) AS
SELECT array_agg(id ORDER BY id) AS mixed_matches
FROM ranked_disjoint_docs
WHERE body @@ :'first_query'::tsquery AND body @@ $1;
EXECUTE boolean_mixed_keys(:'second_query');
DEALLOCATE boolean_mixed_keys;
RESET plan_cache_mode;

CREATE TABLE ranked_runtime_index_docs (id integer PRIMARY KEY, body text);
INSERT INTO ranked_runtime_index_docs VALUES
    (1, 'beta run run'),
    (2, 'beta running running running');
CREATE INDEX ranked_runtime_index_simple_idx
ON ranked_runtime_index_docs USING bm25(body) WITH (text_config = 'simple');
CREATE INDEX ranked_runtime_index_english_idx
ON ranked_runtime_index_docs USING bm25(body) WITH (text_config = 'english');
SET plan_cache_mode = force_generic_plan;
PREPARE ranked_runtime_index_scan(tsquery, bm25query) AS
SELECT id FROM ranked_runtime_index_docs
WHERE body @@ $1 ORDER BY body <@> $2 LIMIT 1;
SELECT pg_temp.ranked_boolean_plan($q$
    EXECUTE ranked_runtime_index_scan(
        'beta', to_bm25query('run', 'ranked_runtime_index_english_idx'))
$q$) AS runtime_index_uses_ordered_scan;
SET enable_indexscan = off;
SELECT id AS expected_runtime_rank FROM ranked_runtime_index_docs
WHERE body @@ 'beta'::tsquery
ORDER BY body <@> to_bm25query('run', 'ranked_runtime_index_english_idx')
LIMIT 1;
RESET enable_indexscan;
EXECUTE ranked_runtime_index_scan(
    'beta', to_bm25query('run', 'ranked_runtime_index_english_idx'));
DEALLOCATE ranked_runtime_index_scan;
RESET plan_cache_mode;
DROP TABLE ranked_runtime_index_docs;

INSERT INTO ranked_disjoint_docs VALUES (5, 'beta delta'), (6, ''), (9, NULL);
CREATE FUNCTION pg_temp.ranked_zero_matches()
RETURNS integer[] LANGUAGE sql AS $$
    SELECT array_agg(id ORDER BY id) FROM (
        SELECT id FROM ranked_disjoint_docs WHERE body @@ '!alpha'::tsquery
        ORDER BY body <@> to_bm25query('alpha absent', 'ranked_disjoint_idx')
        LIMIT 10
    ) s;
$$;
SELECT pg_temp.ranked_zero_matches() AS mixed_zero_matches;
SET pg_textsearch.memtable_cache_enabled = off;
SELECT pg_temp.ranked_zero_matches() AS chain_zero_matches;
RESET pg_textsearch.memtable_cache_enabled;
UPDATE ranked_disjoint_docs SET body = 'alpha' WHERE id = 2;
DELETE FROM ranked_disjoint_docs WHERE id = 4;
SELECT pg_temp.ranked_zero_matches() AS live_zero_matches;
SELECT bm25_spill_index('ranked_disjoint_idx') > 0 AS zero_spilled;
VACUUM ranked_disjoint_docs;
SELECT pg_temp.ranked_zero_matches() AS spilled_zero_matches;
SELECT bm25_force_merge('ranked_disjoint_idx') IS NOT NULL AS zero_merged;
SELECT pg_temp.ranked_zero_matches() AS merged_zero_matches;
TRUNCATE ranked_disjoint_docs;
INSERT INTO ranked_disjoint_docs VALUES (7, ''), (8, '');
SELECT pg_temp.ranked_zero_matches() AS empty_corpus_matches;
SELECT bm25_spill_index('ranked_disjoint_idx') > 0 AS empty_corpus_spilled;
SELECT pg_temp.ranked_zero_matches() AS empty_segment_matches;

CREATE TABLE ranked_field_docs (id int, title text, body text);
CREATE INDEX ranked_field_idx ON ranked_field_docs USING bm25(title, body)
WITH (text_config = 'simple');
INSERT INTO ranked_field_docs VALUES
    (1, 'rank alpha', 'beta'), (2, 'rank alpha beta', ''),
    (3, 'rank', 'alpha beta'), (4, 'alpha', 'beta');
SELECT bm25_spill_index('ranked_field_idx') > 0 AS fields_spilled;
SELECT pg_temp.ranked_boolean_plan($q$
    SELECT id FROM ranked_field_docs
    WHERE title @@ 'alpha'::tsquery AND title @@ '!beta'::tsquery
    ORDER BY title <@> to_bm25query('rank', 'ranked_field_idx') LIMIT 10
$q$) AS same_field_ordered_scan;
SELECT array_agg(id) AS same_field_ranked_ids FROM (
    SELECT id FROM ranked_field_docs
    WHERE title @@ 'alpha'::tsquery AND title @@ '!beta'::tsquery
    ORDER BY title <@> to_bm25query('rank', 'ranked_field_idx') LIMIT 10
) s;
SELECT array_agg(id ORDER BY id) AS cross_field_ids
FROM ranked_field_docs
WHERE title @@ 'alpha'::tsquery AND body @@ 'beta'::tsquery;
SELECT array_agg(id) AS row_ranked_ids FROM (
    SELECT id FROM ranked_field_docs d WHERE body @@ 'beta'::tsquery
    ORDER BY d <@> bm25_query('ranked_field_idx', bm25_field('title', 'rank'))
    LIMIT 10
) s;
DROP TABLE ranked_field_docs;

\pset format aligned

-- enable_boolean_pushdown = off keeps @@ out of BM25 indexes.  A ranked
-- query whose filter implies a ranking term scans the index in score order
-- with @@ as a heap filter; any other ranked query must keep its zero-score
-- matches, so it sorts every match; unordered @@ leaves the BM25 index.
-- Results match either way.  The best-scoring 'beta' rows fail the first
-- filter, so the heap-filtered scan must re-drive past them.
CREATE TABLE pushdown_guc_docs (id int PRIMARY KEY, body text);
INSERT INTO pushdown_guc_docs
SELECT g, CASE WHEN g % 5 = 0 THEN 'beta delta'
                WHEN g % 3 = 0 THEN 'alpha beta' || repeat(' pad', g)
                ELSE 'alpha gamma' END
FROM generate_series(1, 300) g;
CREATE INDEX pushdown_guc_idx ON pushdown_guc_docs USING bm25(body)
WITH (text_config = 'simple');
SET pg_textsearch.default_limit = 5;
-- EXECUTE plans each call under the current setting; a SQL function body
-- would reuse its cached plan.
CREATE FUNCTION pushdown_guc_results()
RETURNS TABLE (implied int[], zero bigint, unordered bigint)
LANGUAGE plpgsql AS $f$
BEGIN
    RETURN QUERY EXECUTE $q$
    SELECT
        (SELECT array_agg(id) FROM (
            SELECT id FROM pushdown_guc_docs
            WHERE body @@ 'beta & !delta'::tsquery
            ORDER BY body <@> to_bm25query('beta', 'pushdown_guc_idx') LIMIT 5
        ) s),
        (SELECT count(*) FROM (
            SELECT id FROM pushdown_guc_docs WHERE body @@ 'alpha'::tsquery
            ORDER BY body <@> to_bm25query('beta', 'pushdown_guc_idx')
            LIMIT 1000
        ) s),
        (SELECT count(*) FROM pushdown_guc_docs WHERE body @@ 'beta'::tsquery)
    $q$;
END $f$;
CREATE TEMP TABLE pushdown_guc_on AS SELECT * FROM pushdown_guc_results();
SELECT * FROM pushdown_guc_on;
SET pg_textsearch.enable_boolean_pushdown = off;
-- PG18+ also prints "Disabled: true" under the forced Seq Scans.
CREATE FUNCTION pushdown_guc_plan(q text) RETURNS SETOF text
LANGUAGE plpgsql AS $$
DECLARE
    line text;
BEGIN
    FOR line IN EXECUTE 'EXPLAIN (COSTS OFF) ' || q LOOP
        IF line NOT LIKE '%Disabled:%' THEN
            RETURN NEXT line;
        END IF;
    END LOOP;
END $$;
-- Two analyzed query rows give the disabled parameterized path loop_count 2.
CREATE TEMP TABLE pushdown_join_queries (query tsquery);
INSERT INTO pushdown_join_queries VALUES ('beta'), ('alpha');
ANALYZE pushdown_join_queries;
SELECT regexp_replace(
    line,
    ' on (pushdown_guc_docs d|pushdown_join_queries q)$',
    '') AS plan
FROM pushdown_guc_plan($$
    SELECT q.query, d.id
    FROM pushdown_join_queries q
    JOIN pushdown_guc_docs d ON d.body @@ q.query$$) AS p(line);
SELECT pushdown_guc_plan($$
    SELECT id FROM pushdown_guc_docs WHERE body @@ 'beta & !delta'::tsquery
    ORDER BY body <@> to_bm25query('beta', 'pushdown_guc_idx') LIMIT 5$$);
SELECT pushdown_guc_plan($$
    SELECT id FROM pushdown_guc_docs WHERE body @@ 'alpha'::tsquery
    ORDER BY body <@> to_bm25query('beta', 'pushdown_guc_idx') LIMIT 1000$$);
SELECT pushdown_guc_plan($$
    SELECT id FROM pushdown_guc_docs WHERE body @@ 'beta'::tsquery$$);
SELECT r = o AS results_match FROM pushdown_guc_results() r, pushdown_guc_on o;
-- Disabled paths on indexes with the same key tie, and add_path keeps one.
-- A query naming either index still gets its ordered scan.
CREATE INDEX pushdown_guc_idx2 ON pushdown_guc_docs USING bm25(body)
WITH (text_config = 'simple');
SELECT pushdown_guc_plan($$
    SELECT id FROM pushdown_guc_docs WHERE body @@ 'beta & !delta'::tsquery
    ORDER BY body <@> to_bm25query('beta', 'pushdown_guc_idx') LIMIT 5$$);
SELECT pushdown_guc_plan($$
    SELECT id FROM pushdown_guc_docs WHERE body @@ 'beta & !delta'::tsquery
    ORDER BY body <@> to_bm25query('beta', 'pushdown_guc_idx2') LIMIT 5$$);
RESET pg_textsearch.enable_boolean_pushdown;
RESET pg_textsearch.default_limit;
DROP FUNCTION pushdown_guc_results();
DROP FUNCTION pushdown_guc_plan(text);
DROP TABLE pushdown_guc_docs;

-- A ranked scan must evaluate a later-key Boolean qual on that key.
CREATE TABLE ranked_bound_key_docs (id integer PRIMARY KEY, a text, b text);
CREATE INDEX ranked_bound_key_idx ON ranked_bound_key_docs USING bm25(a, b)
WITH (text_config = 'simple');
INSERT INTO ranked_bound_key_docs VALUES
    (1, 'rank rank', 'no'),
    (2, 'other', 'rank'),
    (3, 'rank', 'rank');
SET cpu_tuple_cost = '1.79769e308';
SET cpu_operator_cost = '1.79769e308';
SET random_page_cost = '1.79769e308';
SET seq_page_cost = '1.79769e308';
SELECT array_agg(id ORDER BY id) AS memtable_bound_key_matches FROM (
    SELECT id FROM ranked_bound_key_docs WHERE b @@ 'rank'::tsquery
    ORDER BY a <@> to_bm25query('rank', 'ranked_bound_key_idx')
    LIMIT 10
) s;
SELECT bm25_spill_index('ranked_bound_key_idx') > 0 AS bound_key_spilled;
SELECT array_agg(id ORDER BY id) AS segment_bound_key_matches FROM (
    SELECT id FROM ranked_bound_key_docs WHERE b @@ 'rank'::tsquery
    ORDER BY a <@> to_bm25query('rank', 'ranked_bound_key_idx')
    LIMIT 10
) s;
RESET cpu_tuple_cost;
RESET cpu_operator_cost;
RESET random_page_cost;
RESET seq_page_cost;

CREATE ROLE ranked_bound_key_reader;
GRANT SELECT ON ranked_bound_key_docs TO ranked_bound_key_reader;
ALTER TABLE ranked_bound_key_docs ENABLE ROW LEVEL SECURITY;
CREATE POLICY ranked_bound_key_policy ON ranked_bound_key_docs
    TO ranked_bound_key_reader USING (b @@ 'rank'::tsquery);
SET ROLE ranked_bound_key_reader;
SELECT array_agg(id ORDER BY id) AS rls_bound_key_matches FROM (
    SELECT id FROM ranked_bound_key_docs
    ORDER BY a <@> to_bm25query('rank', 'ranked_bound_key_idx')
    LIMIT 10
) s;
SET cpu_tuple_cost = '1.79769e308';
SET cpu_operator_cost = '1.79769e308';
SET random_page_cost = '1.79769e308';
SET seq_page_cost = '1.79769e308';
SELECT array_agg(id ORDER BY id) AS rls_max_cost_bound_key_matches FROM (
    SELECT id FROM ranked_bound_key_docs
    ORDER BY a <@> to_bm25query('rank', 'ranked_bound_key_idx')
    LIMIT 10
) s;
RESET ROLE;
RESET cpu_tuple_cost;
RESET cpu_operator_cost;
RESET random_page_cost;
RESET seq_page_cost;
DROP TABLE ranked_bound_key_docs;
DROP ROLE ranked_bound_key_reader;

DROP TABLE ranked_disjoint_docs;
DROP EXTENSION pg_textsearch;
