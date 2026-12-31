-- Test case: parallel_build_merge
-- Tests the parallel build leader merge on larger tables
CREATE EXTENSION IF NOT EXISTS pg_textsearch;

SET enable_seqscan = off;

-- Lower threshold so our test tables qualify for parallel build
SET min_parallel_table_scan_size = 0;
-- Sufficient memory for parallel workers (32MB per worker + leader)
SET maintenance_work_mem = '256MB';

--------------------------------------------------------------------------------
-- Test 1: Serial and parallel streaming builds produce identical results
--------------------------------------------------------------------------------
SET maintenance_work_mem = '256MB';

CREATE TABLE parallel_stream_test AS
SELECT i AS id,
       CASE WHEN i % 100 = 0 THEN ''
            ELSE 'anchor shared t' || i::text END AS content
FROM generate_series(1, 100000) i;

ALTER TABLE parallel_stream_test SET (parallel_workers=2);
ANALYZE parallel_stream_test;

CREATE TYPE parallel_stream_result AS (
    id integer,
    score double precision
);

SET max_parallel_maintenance_workers=0;
CREATE INDEX parallel_stream_serial ON parallel_stream_test
  USING bm25(content) WITH (text_config='simple');

CREATE TEMP TABLE parallel_stream_expected AS
SELECT
    ARRAY(
        SELECT ROW(id, score)::parallel_stream_result
        FROM (
            SELECT id,
                   content <@> to_bm25query(
                       'anchor shared', 'parallel_stream_serial') AS score
            FROM parallel_stream_test
            ORDER BY content <@> to_bm25query(
                         'anchor shared', 'parallel_stream_serial'),
                     id
            LIMIT 100000
        ) ranked
    ) AS shared_results,
    ARRAY(
        SELECT ROW(id, score)::parallel_stream_result
        FROM (
            SELECT id,
                   content <@> to_bm25query(
                       't99999', 'parallel_stream_serial') AS score
            FROM parallel_stream_test
            ORDER BY content <@> to_bm25query(
                         't99999', 'parallel_stream_serial'),
                     id
            LIMIT 100000
        ) ranked
    ) AS unique_results,
    ARRAY(
        SELECT ROW(id, score)::parallel_stream_result
        FROM (
            SELECT id,
                   content <@> to_bm25query(
                       'missing', 'parallel_stream_serial') AS score
            FROM parallel_stream_test
            ORDER BY content <@> to_bm25query(
                         'missing', 'parallel_stream_serial'),
                     id
            LIMIT 100000
        ) ranked
    ) AS missing_results;

SELECT cardinality(shared_results) AS shared_count,
       ARRAY(SELECT (result).id FROM unnest(unique_results) result)
           AS unique_ids,
       cardinality(missing_results) AS missing_count
FROM parallel_stream_expected;

SELECT bm25_summarize_index('parallel_stream_serial')
           ~ E'total_docs: 100000\n  total_len: 297000\n'
    AS serial_corpus_totals;

DROP INDEX parallel_stream_serial;

SET max_parallel_maintenance_workers=2;
CREATE INDEX parallel_stream_parallel ON parallel_stream_test
  USING bm25(content) WITH (text_config='simple');

WITH actual AS (
    SELECT
        ARRAY(
            SELECT ROW(id, score)::parallel_stream_result
            FROM (
                SELECT id,
                       content <@> to_bm25query(
                           'anchor shared',
                           'parallel_stream_parallel') AS score
                FROM parallel_stream_test
                ORDER BY content <@> to_bm25query(
                             'anchor shared',
                             'parallel_stream_parallel'),
                         id
                LIMIT 100000
            ) ranked
        ) AS shared_results,
        ARRAY(
            SELECT ROW(id, score)::parallel_stream_result
            FROM (
                SELECT id,
                       content <@> to_bm25query(
                           't99999', 'parallel_stream_parallel') AS score
                FROM parallel_stream_test
                ORDER BY content <@> to_bm25query(
                             't99999', 'parallel_stream_parallel'),
                         id
                LIMIT 100000
            ) ranked
        ) AS unique_results,
        ARRAY(
            SELECT ROW(id, score)::parallel_stream_result
            FROM (
                SELECT id,
                       content <@> to_bm25query(
                           'missing', 'parallel_stream_parallel') AS score
                FROM parallel_stream_test
                ORDER BY content <@> to_bm25query(
                             'missing', 'parallel_stream_parallel'),
                         id
                LIMIT 100000
            ) ranked
        ) AS missing_results
)
SELECT actual.shared_results = expected.shared_results AS shared_matches,
       actual.unique_results = expected.unique_results AS unique_matches,
       actual.missing_results = expected.missing_results AS missing_matches
FROM actual, parallel_stream_expected expected;

SELECT bm25_summarize_index('parallel_stream_parallel')
           ~ E'total_docs: 100000\n  total_len: 297000\n'
    AS parallel_corpus_totals;

DROP INDEX parallel_stream_parallel;

SET pg_textsearch.compress_segments=off;
CREATE INDEX parallel_stream_parallel ON parallel_stream_test
  USING bm25(content) WITH (text_config='simple');

WITH actual AS (
    SELECT
        ARRAY(
            SELECT ROW(id, score)::parallel_stream_result
            FROM (
                SELECT id,
                       content <@> to_bm25query(
                           'anchor shared',
                           'parallel_stream_parallel') AS score
                FROM parallel_stream_test
                ORDER BY content <@> to_bm25query(
                             'anchor shared',
                             'parallel_stream_parallel'),
                         id
                LIMIT 100000
            ) ranked
        ) AS shared_results,
        ARRAY(
            SELECT ROW(id, score)::parallel_stream_result
            FROM (
                SELECT id,
                       content <@> to_bm25query(
                           't99999', 'parallel_stream_parallel') AS score
                FROM parallel_stream_test
                ORDER BY content <@> to_bm25query(
                             't99999', 'parallel_stream_parallel'),
                         id
                LIMIT 100000
            ) ranked
        ) AS unique_results,
        ARRAY(
            SELECT ROW(id, score)::parallel_stream_result
            FROM (
                SELECT id,
                       content <@> to_bm25query(
                           'missing', 'parallel_stream_parallel') AS score
                FROM parallel_stream_test
                ORDER BY content <@> to_bm25query(
                             'missing', 'parallel_stream_parallel'),
                         id
                LIMIT 100000
            ) ranked
        ) AS missing_results
)
SELECT actual.shared_results = expected.shared_results AS shared_matches,
       actual.unique_results = expected.unique_results AS unique_matches,
       actual.missing_results = expected.missing_results AS missing_matches
FROM actual, parallel_stream_expected expected;

SELECT bm25_summarize_index('parallel_stream_parallel')
           ~ E'total_docs: 100000\n  total_len: 297000\n'
    AS uncompressed_corpus_totals;

RESET pg_textsearch.compress_segments;

--------------------------------------------------------------------------------
-- Test 2: Small worker budgets can produce more than 64 segments per worker
--------------------------------------------------------------------------------
SET max_parallel_maintenance_workers = 2;
SET maintenance_work_mem = '4MB';

CREATE TABLE parallel_many_segments AS
SELECT i AS id, 'anchor ' || (
    SELECT string_agg('t' || lpad(((i - 1) * 10 + j)::text, 9, '0'),
                      ' ' ORDER BY j)
    FROM generate_series(1, 10) j
) AS content
FROM generate_series(1, 100000) i;

ALTER TABLE parallel_many_segments SET (parallel_workers=2);
ANALYZE parallel_many_segments;

CREATE INDEX parallel_many_segments_idx ON parallel_many_segments
  USING bm25(content) WITH (text_config='simple');
REINDEX INDEX parallel_many_segments_idx;

SELECT count(*) AS all_worker_segments_indexed
FROM (
    SELECT id FROM parallel_many_segments
    ORDER BY content <@> to_bm25query('anchor', 'parallel_many_segments_idx')
    LIMIT 100000
) ranked;

SELECT id AS last_worker_document
FROM parallel_many_segments
ORDER BY content <@> to_bm25query('t001000000', 'parallel_many_segments_idx')
LIMIT 10;

--------------------------------------------------------------------------------
-- Cleanup
--------------------------------------------------------------------------------
DROP TABLE parallel_stream_test CASCADE;
DROP TABLE parallel_many_segments CASCADE;
DROP TABLE parallel_stream_expected;
DROP TYPE parallel_stream_result;
DROP EXTENSION pg_textsearch CASCADE;
