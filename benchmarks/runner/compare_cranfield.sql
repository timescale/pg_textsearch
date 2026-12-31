\set ON_ERROR_STOP on
SET enable_seqscan = off;
SET jit = off;
SET statement_timeout = :'query_timeout';

-- This intentionally exercises standalone scoring as the correctness oracle.
CREATE TEMP TABLE oracle (doc_id integer PRIMARY KEY, score float8);
CREATE TEMP TABLE indexed (doc_id integer PRIMARY KEY, score float8);
CREATE TEMP TABLE rankings (query_id integer PRIMARY KEY, result jsonb);
CREATE TEMP TABLE samples (result jsonb);
CREATE TEMP TABLE protocol AS SELECT :documents::bigint AS documents,
    :queries::integer AS queries;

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
    IF (SELECT count(*) FROM comparison_documents) <>
           (SELECT documents FROM protocol) OR
       (SELECT count(*) FROM comparison_queries) <>
           (SELECT queries FROM protocol) THEN
        RAISE EXCEPTION 'Unexpected corpus/query count';
    END IF;

    RAISE NOTICE 'comparison_phase=correctness at=%',
        clock_timestamp() AT TIME ZONE 'UTC';
    FOR q IN SELECT * FROM comparison_queries ORDER BY query_id LOOP
        TRUNCATE oracle, indexed;
        EXECUTE 'EXPLAIN (FORMAT JSON) SELECT count(*) FROM (
            SELECT doc_id FROM comparison_documents
            ORDER BY full_text <@> to_bm25query(
                $1, $2) LIMIT 10) t'
        INTO plan USING q.query_text, q.index_name;
        IF NOT jsonb_path_exists(plan,
            '$.**."Index Name" ? (@ == $index)',
            jsonb_build_object('index', q.index_name)) THEN
            RAISE EXCEPTION 'Timed query % does not use BM25: %',
                q.query_id, plan;
        END IF;

        EXECUTE 'INSERT INTO indexed
            SELECT doc_id, full_text <@> to_bm25query($1, $2)
            FROM comparison_documents
            ORDER BY full_text <@> to_bm25query($1, $2) LIMIT 10'
        USING q.query_text, q.index_name;

        -- Full-corpus oracle for every Cranfield query or one per large
        -- corpus bucket. Other queries still verify every returned doc score.
        IF q.full_oracle THEN
            INSERT INTO oracle
            SELECT doc_id, full_text <@> to_bm25query(q.query_text, q.index_name)
            FROM comparison_documents;
        ELSE
            INSERT INTO oracle
            SELECT d.doc_id, d.full_text <@>
                to_bm25query(q.query_text, q.index_name)
            FROM indexed i JOIN comparison_documents d USING (doc_id);
        END IF;

        IF EXISTS (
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
            'full_oracle', q.full_oracle,
            'expected', COALESCE((SELECT jsonb_agg(score ORDER BY score) FROM (
                SELECT score FROM oracle WHERE score < 0
                ORDER BY score LIMIT 10) t), '[]'::jsonb),
            'actual', COALESCE(
                (SELECT jsonb_agg(score ORDER BY score) FROM indexed),
                '[]'::jsonb),
            'documents_match', NOT EXISTS (
                SELECT 1 FROM indexed i LEFT JOIN oracle o USING (doc_id)
                WHERE o.score IS NULL OR NOT (abs(i.score - o.score) <= 0.001)
            )));
    END LOOP;

    -- Same deterministic full-query warmup for each arm, outside timings.
    RAISE NOTICE 'comparison_phase=warmup at=%',
        clock_timestamp() AT TIME ZONE 'UTC';
    FOR q IN SELECT * FROM comparison_queries ORDER BY query_id LOOP
        EXECUTE 'SELECT doc_id FROM comparison_documents
            ORDER BY full_text <@> to_bm25query($1, $2) LIMIT 10'
        USING q.query_text, q.index_name;
    END LOOP;

    FOR trial IN 1..3 LOOP
        RAISE NOTICE 'comparison_phase=timing trial=% at=%', trial,
            clock_timestamp() AT TIME ZONE 'UTC';
        total_results := 0;
        started := clock_timestamp();
        FOR q IN SELECT * FROM comparison_queries ORDER BY query_id LOOP
            EXECUTE 'SELECT count(*) FROM (
                SELECT doc_id FROM comparison_documents
                ORDER BY full_text <@> to_bm25query($1, $2) LIMIT 10) t'
            INTO returned USING q.query_text, q.index_name;
            total_results := total_results + returned;
        END LOOP;
        elapsed := extract(epoch FROM clock_timestamp() - started) * 1000;
        INSERT INTO samples VALUES (jsonb_build_object(
            'total_ms', elapsed, 'queries', (SELECT queries FROM protocol),
            'results', total_results));
    END LOOP;
    RAISE NOTICE 'comparison_phase=complete at=%',
        clock_timestamp() AT TIME ZONE 'UTC';
END;
$$;

SELECT jsonb_build_object(
    'rankings', (SELECT jsonb_object_agg(query_id, result) FROM rankings),
    'samples', (SELECT jsonb_agg(result) FROM samples));
