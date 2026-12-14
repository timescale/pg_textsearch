\set ON_ERROR_STOP on
SET enable_seqscan = off;
SET jit = off;
SET statement_timeout = '10min';

-- This intentionally exercises standalone scoring as the correctness oracle.
CREATE TEMP TABLE oracle (doc_id integer PRIMARY KEY, score float8);
CREATE TEMP TABLE indexed (doc_id integer PRIMARY KEY, score float8);
CREATE TEMP TABLE rankings (query_id integer PRIMARY KEY, result jsonb);
CREATE TEMP TABLE samples (result jsonb);

DO $$
DECLARE
    q record;
    plan jsonb;
    started timestamptz;
    elapsed numeric;
    returned integer;
    total_results integer;
    trial integer;
BEGIN
    IF (SELECT count(*) FROM cranfield_full_documents) <> 1400 OR
       (SELECT count(*) FROM cranfield_full_queries) <> 225 THEN
        RAISE EXCEPTION 'Unexpected Cranfield corpus/query count';
    END IF;

    FOR q IN SELECT * FROM cranfield_full_queries ORDER BY query_id LOOP
        TRUNCATE oracle, indexed;
        -- No ORDER BY here: materialize every document's standalone score.
        INSERT INTO oracle
        SELECT doc_id, full_text <@> to_bm25query(
            q.query_text, 'cranfield_full_tapir_idx')
        FROM cranfield_full_documents;

        EXECUTE 'EXPLAIN (FORMAT JSON) SELECT count(*) FROM (
            SELECT doc_id FROM cranfield_full_documents
            ORDER BY full_text <@> to_bm25query(
                $1, ''cranfield_full_tapir_idx'') LIMIT 10) t'
        INTO plan USING q.query_text;
        IF NOT jsonb_path_exists(plan,
            '$.**."Index Name" ? (@ == "cranfield_full_tapir_idx")') THEN
            RAISE EXCEPTION 'Timed query % does not use BM25: %',
                q.query_id, plan;
        END IF;

        INSERT INTO indexed
        SELECT doc_id, full_text <@> to_bm25query(
            q.query_text, 'cranfield_full_tapir_idx')
        FROM cranfield_full_documents
        ORDER BY full_text <@> to_bm25query(
            q.query_text, 'cranfield_full_tapir_idx') LIMIT 10;

        IF NOT EXISTS (SELECT FROM indexed) OR EXISTS (
            SELECT FROM oracle
            WHERE score IS NULL OR NOT (
                score > '-Infinity'::float8 AND score < 'Infinity'::float8)
        ) OR EXISTS (
            SELECT FROM (
                SELECT score, row_number() OVER (ORDER BY score) AS rank
                FROM oracle WHERE score < 0 ORDER BY score LIMIT 10
            ) o FULL JOIN (
                SELECT score, row_number() OVER (ORDER BY score) AS rank
                FROM indexed
            ) i USING (rank)
            WHERE o.score IS NULL OR i.score IS NULL OR
                NOT (abs(i.score - o.score) <= 0.001)
        ) OR EXISTS (
            SELECT FROM indexed i LEFT JOIN oracle o USING (doc_id)
            WHERE o.score IS NULL OR NOT (abs(i.score - o.score) <= 0.001)
        ) THEN
            RAISE EXCEPTION 'Correctness preflight failed for query %',
                q.query_id;
        END IF;

        INSERT INTO rankings VALUES (q.query_id, jsonb_build_object(
            'expected', (SELECT jsonb_agg(score ORDER BY score) FROM (
                SELECT score FROM oracle WHERE score < 0
                ORDER BY score LIMIT 10) t),
            'actual', (SELECT jsonb_agg(score ORDER BY score) FROM indexed),
            'documents_match', NOT EXISTS (
                SELECT 1 FROM indexed i LEFT JOIN oracle o USING (doc_id)
                WHERE o.score IS NULL OR NOT (abs(i.score - o.score) <= 0.001)
            )));
    END LOOP;

    -- Same deterministic full-query warmup for each arm, outside timings.
    FOR q IN SELECT * FROM cranfield_full_queries ORDER BY query_id LOOP
        EXECUTE 'SELECT doc_id FROM cranfield_full_documents
            ORDER BY full_text <@> to_bm25query(
                $1, ''cranfield_full_tapir_idx'') LIMIT 10'
        USING q.query_text;
    END LOOP;

    FOR trial IN 1..3 LOOP
        total_results := 0;
        started := clock_timestamp();
        FOR q IN SELECT * FROM cranfield_full_queries ORDER BY query_id LOOP
            EXECUTE 'SELECT count(*) FROM (
                SELECT doc_id FROM cranfield_full_documents
                ORDER BY full_text <@> to_bm25query(
                    $1, ''cranfield_full_tapir_idx'') LIMIT 10) t'
            INTO returned USING q.query_text;
            total_results := total_results + returned;
        END LOOP;
        elapsed := extract(epoch FROM clock_timestamp() - started) * 1000;
        INSERT INTO samples VALUES (jsonb_build_object(
            'total_ms', elapsed, 'queries', 225, 'results', total_results));
    END LOOP;
END;
$$;

SELECT jsonb_build_object(
    'rankings', (SELECT jsonb_object_agg(query_id, result) FROM rankings),
    'samples', (SELECT jsonb_agg(result) FROM samples));
