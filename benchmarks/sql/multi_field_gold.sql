-- Run from the repository root. Generation needs only stock PostgreSQL:
-- psql -Xq -v ON_ERROR_STOP=1 -v emit=1 -f \
--   benchmarks/sql/multi_field_gold.sql > multi_field_gold.csv
-- Without emit, verify the checked-in CSV and the public index-scan API.
\set ON_ERROR_STOP on
BEGIN;
SET LOCAL client_min_messages = warning;
\ir ../../test/sql/validation.sql

CREATE TEMP TABLE mf_gold_docs (id integer PRIMARY KEY, title text, body text);
INSERT INTO mf_gold_docs VALUES
    (1, 'alpha beta gamma', 'alpha'),
    (2, 'alpha',            'alpha alpha beta'),
    (3, 'the',              'alpha'),
    (4, NULL,               'beta'),
    (5, 'running shared',   'running shared'),
    (6, 'delta',            NULL),
    (7, '',                 ''),
    (8, NULL,               NULL);

CREATE TEMP TABLE mf_gold_queries (
    name text, title_query text, body_query text,
    title_weight float8, body_weight float8, lexemes text
);
INSERT INTO mf_gold_queries VALUES
    ('weighted', 'alpha', 'alpha beta', 2.5, 1,
     '0:2.5:alpha;1:1:alpha beta'),
    ('analyzers', 'running', 'running', 3, 0.5,
     '0:3:run;1:0.5:running'),
    ('zero', 'alpha', 'beta absent', 0, 2,
     '0:0:alpha;1:2:beta absent'),
    ('repeated', 'alpha alpha', 'beta', 1, 1,
     '0:1:alpha alpha;1:1:beta'),
    ('union', 'delta', 'beta', 1, 1,
     '0:1:delta;1:1:beta');

CREATE TEMP TABLE mf_gold_results (
    query text, rank integer, id integer, score numeric
);
DO $$
DECLARE q record;
BEGIN
    FOR q IN SELECT * FROM mf_gold_queries LOOP
        INSERT INTO mf_gold_results
        SELECT q.name, r.rank, d.id, round(r.score::numeric, 4)
        FROM multi_field_bm25_reference(
            'mf_gold_docs', ARRAY['title', 'body'],
            ARRAY['english', 'simple'], q.lexemes, 1.2, 0.75) r
        JOIN mf_gold_docs d ON d.ctid = r.doc_ctid;
    END LOOP;
END
$$;

\if :{?emit}
COPY (SELECT * FROM mf_gold_results ORDER BY query, rank)
TO STDOUT WITH (FORMAT csv, HEADER);
\else
CREATE TEMP TABLE mf_gold_expected (LIKE mf_gold_results);
\copy mf_gold_expected FROM 'benchmarks/expected/multi_field_gold.csv' WITH (FORMAT csv, HEADER)
DO $$
BEGIN
    IF EXISTS (
        (TABLE mf_gold_results EXCEPT ALL TABLE mf_gold_expected)
        UNION ALL
        (TABLE mf_gold_expected EXCEPT ALL TABLE mf_gold_results)
    ) THEN
        RAISE EXCEPTION 'independent SQL gold results changed';
    END IF;
END
$$;

CREATE EXTENSION IF NOT EXISTS pg_textsearch;
CREATE INDEX mf_gold_idx ON mf_gold_docs USING bm25 (
    title text_bm25_ops (text_config = 'english'),
    body text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'english', k1 = 1.2, b = 0.75);
SET LOCAL enable_seqscan = off;
DO $$
DECLARE
    q record;
    expr text;
    stmt text;
    plan json;
    differs boolean;
BEGIN
    FOR q IN SELECT * FROM mf_gold_queries LOOP
        expr := format(
            'mf_gold_docs <@> bm25_query(''mf_gold_idx'', '
            'bm25_field(''title'', %L, %L), bm25_field(''body'', %L, %L))',
            q.title_query, q.title_weight, q.body_query, q.body_weight);
        stmt := format(
            'SELECT id, ctid, %s AS score FROM mf_gold_docs '
            'ORDER BY %s LIMIT 100', expr, expr);
        EXECUTE 'EXPLAIN (FORMAT JSON) ' || stmt INTO plan;
        IF plan::text NOT LIKE '%"Index Name": "mf_gold_idx"%' THEN
            RAISE EXCEPTION 'gold query % did not use index: %', q.name, plan;
        END IF;
        EXECUTE format($sql$
            WITH actual AS (
                SELECT row_number() OVER (ORDER BY score, ctid) AS rank,
                       id, round((-score)::numeric, 4) AS score
                FROM (%s) ranked
            )
            SELECT EXISTS (
                SELECT 1 FROM actual a
                FULL JOIN (SELECT * FROM mf_gold_expected WHERE query = %L) e
                    USING (rank)
                WHERE a.id IS DISTINCT FROM e.id
                   OR a.score IS DISTINCT FROM e.score
            )
        $sql$, stmt, q.name) INTO differs;
        IF differs THEN
            RAISE EXCEPTION 'public ranking differs from SQL gold: %', q.name;
        END IF;
    END LOOP;
END
$$;
COPY (SELECT 'SQL gold and public multi-field ranking agree') TO STDOUT;
\endif
ROLLBACK;
