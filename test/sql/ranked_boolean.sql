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
DROP TABLE ranked_disjoint_docs;
DROP EXTENSION pg_textsearch;
