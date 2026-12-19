-- Test case: parallel_build
-- Tests parallel index build with various worker counts and corner cases
CREATE EXTENSION IF NOT EXISTS pg_textsearch;

SET enable_seqscan = off;

-- Lower threshold so our test tables qualify for parallel build
SET min_parallel_table_scan_size = 0;
-- Sufficient memory for parallel workers (32MB per worker + leader)
SET maintenance_work_mem = '256MB';

--------------------------------------------------------------------------------
-- Test 1: Serial build (0 workers)
--------------------------------------------------------------------------------
SET max_parallel_maintenance_workers = 0;

CREATE TABLE parallel_test_serial (
    id SERIAL PRIMARY KEY,
    content TEXT
);

INSERT INTO parallel_test_serial (content)
SELECT 'Document ' || i || ' contains words like apple banana cherry'
FROM generate_series(1, 100000) AS i;

ANALYZE parallel_test_serial;

-- Should NOT show "parallel index build" notice (serial build)
CREATE INDEX parallel_test_serial_idx ON parallel_test_serial USING bm25(content)
  WITH (text_config='english');

-- Verify queries work
SELECT COUNT(*) AS apple_count FROM (SELECT 1 FROM parallel_test_serial
ORDER BY content <@> to_bm25query('apple', 'parallel_test_serial_idx')) sub;

--------------------------------------------------------------------------------
-- Test 2: Multi-field parallel build (two workers) + single worker edge case
--------------------------------------------------------------------------------
-- Two workers so the leader's merge exercises field-aware min-source
-- ordering, cross-source fieldnorm concatenation, and per-field statistics
-- summation across two independent worker segments.
SET max_parallel_maintenance_workers = 2;

CREATE TABLE parallel_test_multifield (
    id SERIAL PRIMARY KEY,
    title TEXT,
    body TEXT
);

-- Cross the 1024-offset worker window before the final body term.
INSERT INTO parallel_test_multifield (title, body)
SELECT CASE WHEN i % 2 = 0 THEN 'titlealpha' END,
       CASE WHEN i % 3 = 0 THEN (i % 2047)::text || ' bodybeta' END
FROM generate_series(1, 100000) AS i;

ANALYZE parallel_test_multifield;

-- Multi-field builds should launch two workers and preserve per-field statistics.
CREATE INDEX parallel_test_multifield_idx
ON parallel_test_multifield USING bm25 (
    title text_bm25_ops (text_config = 'simple'),
    body text_bm25_ops (text_config = 'simple')
) WITH (text_config='simple', compaction='off');

\a
\t
SELECT field_id || '|' || populated_docs || '|' || total_tokens
FROM bm25_test_metapage_fields('parallel_test_multifield_idx')
ORDER BY field_id;
SELECT count(*) FROM (
    SELECT 1 FROM parallel_test_multifield
    ORDER BY parallel_test_multifield <@> bm25_query('parallel_test_multifield_idx',
                                 bm25_field('body', 'bodybeta'))
) sub;
\t
\a

SELECT COUNT(*) AS titlealpha_count
FROM (
    SELECT 1
    FROM parallel_test_multifield
    ORDER BY title <@> to_bm25query('titlealpha', 'parallel_test_multifield_idx')
) sub;

-- Reset to a single worker for the dedicated 1-worker edge case below.
SET max_parallel_maintenance_workers = 1;

CREATE TABLE parallel_test_1worker (
    id SERIAL PRIMARY KEY,
    content TEXT
);

INSERT INTO parallel_test_1worker (content)
SELECT 'Document ' || i || ' with database query optimization terms'
FROM generate_series(1, 100000) AS i;

ANALYZE parallel_test_1worker;

-- Should show "parallel index build: launched 1 of 1 requested workers"
CREATE INDEX parallel_test_1worker_idx ON parallel_test_1worker USING bm25(content)
  WITH (text_config='english');

SELECT COUNT(*) AS database_count FROM (SELECT 1 FROM parallel_test_1worker
ORDER BY content <@> to_bm25query('database', 'parallel_test_1worker_idx')) sub;

REINDEX INDEX parallel_test_1worker_idx;

-- Parallel workers must flatten array-valued index expressions too.
CREATE INDEX parallel_test_array_expr_idx ON parallel_test_1worker
    USING bm25 ((ARRAY[content, 'arrayneedle']))
    WITH (text_config='english');

SELECT count(*) AS array_expression_hits FROM (
    SELECT id FROM parallel_test_1worker
    ORDER BY ARRAY[content, 'arrayneedle'] <@>
             to_bm25query('arrayneedle', 'parallel_test_array_expr_idx')
    LIMIT 5
) hits;

DROP INDEX parallel_test_array_expr_idx;

--------------------------------------------------------------------------------
-- Test 3: Two workers (common case)
--------------------------------------------------------------------------------
SET max_parallel_maintenance_workers = 2;

CREATE TABLE parallel_test_2workers (
    id SERIAL PRIMARY KEY,
    content TEXT
);

INSERT INTO parallel_test_2workers (content)
SELECT 'Document number ' || i || ' contains words like ' ||
       CASE i % 5
           WHEN 0 THEN 'apple banana cherry'
           WHEN 1 THEN 'database query optimization'
           WHEN 2 THEN 'machine learning algorithm'
           WHEN 3 THEN 'distributed systems design'
           ELSE 'network protocol security'
       END ||
       ' and additional text to make it longer ' ||
       CASE i % 3
           WHEN 0 THEN 'with some extra content here'
           WHEN 1 THEN 'including more varied terms'
           ELSE 'plus different phrases altogether'
       END
FROM generate_series(1, 150000) AS i;

ANALYZE parallel_test_2workers;

-- Should show "parallel index build: launched 2 of 2 requested workers"
CREATE INDEX parallel_test_2workers_idx ON parallel_test_2workers USING bm25(content)
  WITH (text_config='english');

-- Verify all document groups are searchable
SELECT COUNT(*) AS apple_count FROM (SELECT 1 FROM parallel_test_2workers
ORDER BY content <@> to_bm25query('apple', 'parallel_test_2workers_idx')) sub;

SELECT COUNT(*) AS database_count FROM (SELECT 1 FROM parallel_test_2workers
ORDER BY content <@> to_bm25query('database', 'parallel_test_2workers_idx')) sub;

SELECT COUNT(*) AS machine_count FROM (SELECT 1 FROM parallel_test_2workers
ORDER BY content <@> to_bm25query('machine', 'parallel_test_2workers_idx')) sub;

SELECT COUNT(*) AS distributed_count FROM (SELECT 1 FROM parallel_test_2workers
ORDER BY content <@> to_bm25query('distributed', 'parallel_test_2workers_idx')) sub;

SELECT COUNT(*) AS network_count FROM (SELECT 1 FROM parallel_test_2workers
ORDER BY content <@> to_bm25query('network', 'parallel_test_2workers_idx')) sub;

-- Verify top-k ordering (limit to deterministic results)
SELECT id, ROUND((content <@> to_bm25query('machine learning', 'parallel_test_2workers_idx'))::numeric, 4) AS score
FROM parallel_test_2workers
WHERE id <= 100
ORDER BY content <@> to_bm25query('machine learning', 'parallel_test_2workers_idx'), id
LIMIT 5;

--------------------------------------------------------------------------------
-- Test 4: Four workers (higher parallelism)
--------------------------------------------------------------------------------
SET max_parallel_maintenance_workers = 4;

CREATE TABLE parallel_test_4workers (
    id SERIAL PRIMARY KEY,
    content TEXT
);

INSERT INTO parallel_test_4workers (content)
SELECT 'Document ' || i || ' with search engine indexing text ' ||
       CASE i % 7
           WHEN 0 THEN 'quick brown fox'
           WHEN 1 THEN 'lazy sleeping dog'
           WHEN 2 THEN 'postgres full text'
           WHEN 3 THEN 'inverted index structure'
           WHEN 4 THEN 'bm25 ranking algorithm'
           WHEN 5 THEN 'term frequency idf'
           ELSE 'document relevance score'
       END
FROM generate_series(1, 200000) AS i;

ANALYZE parallel_test_4workers;

-- Should show "parallel index build: launched N of 4 requested workers"
-- (may launch fewer if system limits)
CREATE INDEX parallel_test_4workers_idx ON parallel_test_4workers USING bm25(content)
  WITH (text_config='english');

SELECT COUNT(*) AS fox_count FROM (SELECT 1 FROM parallel_test_4workers
ORDER BY content <@> to_bm25query('fox', 'parallel_test_4workers_idx')) sub;

SELECT COUNT(*) AS postgres_count FROM (SELECT 1 FROM parallel_test_4workers
ORDER BY content <@> to_bm25query('postgres', 'parallel_test_4workers_idx')) sub;

--------------------------------------------------------------------------------
-- Test 5: Corner case - very short documents (single term)
--------------------------------------------------------------------------------
SET max_parallel_maintenance_workers = 2;

CREATE TABLE parallel_test_short (
    id SERIAL PRIMARY KEY,
    content TEXT
);

INSERT INTO parallel_test_short (content)
SELECT CASE i % 10
           WHEN 0 THEN 'alpha'
           WHEN 1 THEN 'beta'
           WHEN 2 THEN 'gamma'
           WHEN 3 THEN 'delta'
           WHEN 4 THEN 'epsilon'
           WHEN 5 THEN 'zeta'
           WHEN 6 THEN 'eta'
           WHEN 7 THEN 'theta'
           WHEN 8 THEN 'iota'
           ELSE 'kappa'
       END
FROM generate_series(1, 100000) AS i;

ANALYZE parallel_test_short;

CREATE INDEX parallel_test_short_idx ON parallel_test_short USING bm25(content)
  WITH (text_config='english');

-- Each term should appear in 10% of documents
SELECT COUNT(*) AS alpha_count FROM (SELECT 1 FROM parallel_test_short
ORDER BY content <@> to_bm25query('alpha', 'parallel_test_short_idx')) sub;

SELECT COUNT(*) AS beta_count FROM (SELECT 1 FROM parallel_test_short
ORDER BY content <@> to_bm25query('beta', 'parallel_test_short_idx')) sub;

--------------------------------------------------------------------------------
-- Test 6: Corner case - documents with many duplicate terms
--------------------------------------------------------------------------------
CREATE TABLE parallel_test_dupes (
    id SERIAL PRIMARY KEY,
    content TEXT
);

INSERT INTO parallel_test_dupes (content)
SELECT repeat('repeat ', (i % 50) + 1) || 'unique' || i
FROM generate_series(1, 100000) AS i;

ANALYZE parallel_test_dupes;

CREATE INDEX parallel_test_dupes_idx ON parallel_test_dupes USING bm25(content)
  WITH (text_config='english');

-- "repeat" appears in all documents with varying term frequency
SELECT COUNT(*) AS repeat_count FROM (SELECT 1 FROM parallel_test_dupes
ORDER BY content <@> to_bm25query('repeat', 'parallel_test_dupes_idx')) sub;

-- Each "unique" term appears exactly once
SELECT COUNT(*) AS unique_count FROM (SELECT 1 FROM parallel_test_dupes
ORDER BY content <@> to_bm25query('unique1', 'parallel_test_dupes_idx')) sub;

--------------------------------------------------------------------------------
-- Test 7: Corner case - NULL content (should be skipped)
--------------------------------------------------------------------------------
CREATE TABLE parallel_test_nulls (
    id SERIAL PRIMARY KEY,
    content TEXT
);

INSERT INTO parallel_test_nulls (content)
SELECT CASE WHEN i % 10 = 0 THEN NULL ELSE 'document ' || i || ' has content' END
FROM generate_series(1, 100000) AS i;

ANALYZE parallel_test_nulls;

CREATE INDEX parallel_test_nulls_idx ON parallel_test_nulls USING bm25(content)
  WITH (text_config='english');

-- Only non-NULL documents should be indexed (90%)
SELECT COUNT(*) AS document_count FROM (SELECT 1 FROM parallel_test_nulls
ORDER BY content <@> to_bm25query('document', 'parallel_test_nulls_idx')) sub;

--------------------------------------------------------------------------------
-- Test 8: Post-build operations work correctly
--------------------------------------------------------------------------------
-- Use the 2-worker table for post-build tests

-- Additional inserts after parallel build
INSERT INTO parallel_test_2workers (content)
VALUES ('completely new unique document inserted after parallel build');

-- Search for newly inserted content
SELECT COUNT(*) AS new_doc_found FROM (SELECT 1 FROM parallel_test_2workers
ORDER BY content <@> to_bm25query('completely', 'parallel_test_2workers_idx')) sub;

-- VACUUM should work
VACUUM parallel_test_2workers;

-- Queries still work after VACUUM
SELECT COUNT(*) AS apple_after_vacuum FROM (SELECT 1 FROM parallel_test_2workers
ORDER BY content <@> to_bm25query('apple', 'parallel_test_2workers_idx')) sub;

-- Index stats still available
SELECT bm25_summarize_index('parallel_test_2workers_idx') IS NOT NULL AS has_summary;

--------------------------------------------------------------------------------
-- Test 9: Custom BM25 parameters with parallel build
--------------------------------------------------------------------------------
CREATE TABLE parallel_test_custom (
    id SERIAL PRIMARY KEY,
    content TEXT
);

INSERT INTO parallel_test_custom (content)
SELECT 'Testing custom parameters with document ' || i || ' and some text'
FROM generate_series(1, 100000) AS i;

ANALYZE parallel_test_custom;

-- Use non-default k1 and b parameters
CREATE INDEX parallel_test_custom_idx ON parallel_test_custom USING bm25(content)
  WITH (text_config='english', k1='1.5', b='0.5');

SELECT COUNT(*) AS custom_count FROM (SELECT 1 FROM parallel_test_custom
ORDER BY content <@> to_bm25query('custom', 'parallel_test_custom_idx')) sub;

--------------------------------------------------------------------------------
-- Test 10: Below threshold - should use serial even with workers configured
--------------------------------------------------------------------------------
-- Table with fewer than 100K rows should use serial build
CREATE TABLE parallel_test_below_threshold (
    id SERIAL PRIMARY KEY,
    content TEXT
);

INSERT INTO parallel_test_below_threshold (content)
SELECT 'Small table document ' || i
FROM generate_series(1, 50000) AS i;

ANALYZE parallel_test_below_threshold;

-- Should NOT show "parallel index build" (below 100K threshold)
CREATE INDEX parallel_test_below_idx ON parallel_test_below_threshold USING bm25(content)
  WITH (text_config='english');

SELECT COUNT(*) AS small_count FROM (SELECT 1 FROM parallel_test_below_threshold
ORDER BY content <@> to_bm25query('small', 'parallel_test_below_idx')) sub;

--------------------------------------------------------------------------------
-- Test 11: Parallel build with documents that produce no lexemes
--------------------------------------------------------------------------------
CREATE TABLE parallel_test_empty (
    id SERIAL PRIMARY KEY,
    content TEXT NOT NULL
);

INSERT INTO parallel_test_empty (content)
SELECT CASE WHEN i % 2 = 0 THEN '' ELSE 'the' END
FROM generate_series(1, 100000) AS i;

ANALYZE parallel_test_empty;

CREATE INDEX parallel_test_empty_idx ON parallel_test_empty USING bm25(content)
  WITH (text_config='english');

SELECT COUNT(*) AS empty_count
FROM parallel_test_empty
WHERE content @@ to_tsquery('english', '!missing');

--------------------------------------------------------------------------------
-- Test 12: Zero-lexeme documents respect the serial build memory budget
--------------------------------------------------------------------------------
SET max_parallel_maintenance_workers = 0;
SET maintenance_work_mem = '1MB';

CREATE TABLE serial_test_empty (
    id SERIAL PRIMARY KEY,
    content TEXT NOT NULL
);

INSERT INTO serial_test_empty (content)
SELECT ''
FROM generate_series(1, 140000);

CREATE INDEX serial_test_empty_idx ON serial_test_empty USING bm25(content)
  WITH (text_config='english');

SELECT bm25_summarize_index('serial_test_empty_idx')
           ~ 'Total: 2 segments,.*0 terms, 140000 docs'
    AS document_arrays_flushed;

--------------------------------------------------------------------------------
-- Test 13: Low parallel budgets are divided across actual workers
--------------------------------------------------------------------------------
SET max_parallel_maintenance_workers = 2;
SET maintenance_work_mem = '64MB';

INSERT INTO parallel_test_2workers (content)
VALUES (repeat('large ', 20000)), ('');
ANALYZE parallel_test_2workers;

CREATE INDEX parallel_test_low_budget_idx ON parallel_test_2workers
  USING bm25(content) WITH (text_config='english');

SELECT COUNT(*) AS low_budget_documents
FROM (
    SELECT 1
    FROM parallel_test_2workers
    ORDER BY content <@> to_bm25query(
        'database', 'parallel_test_low_budget_idx')
) ranked;

SELECT id AS parallel_large_document_id
FROM parallel_test_2workers
ORDER BY content <@> to_bm25query(
    'large', 'parallel_test_low_budget_idx'), id
LIMIT 1;

SELECT bm25_summarize_index('parallel_test_low_budget_idx')
           ~ E'total_docs: 150003\n'
    AS parallel_tokenless_row_counted;

--------------------------------------------------------------------------------
-- Test 14: Serial and parallel streaming builds produce identical results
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
-- Test 15: Small worker budgets can produce more than 64 segments per worker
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
-- Test 13: Parallel build with a text[] field (opclass-based array detection)
--------------------------------------------------------------------------------
-- Parallel workers must flatten each row's text[] value using the
-- opclass-registered input type (TpFieldDescriptor.input_type from
-- tp_index_load_fields()/rd_opcintype), not the heap column type, so
-- array detection stays correct for parallel builds too.
SET max_parallel_maintenance_workers = 2;
SET maintenance_work_mem = '256MB';

CREATE TABLE parallel_test_array (
    id SERIAL PRIMARY KEY,
    content text[]
);

INSERT INTO parallel_test_array (content)
SELECT ARRAY[
    'segment ' || i,
    CASE WHEN i % 2 = 0 THEN 'arrayeven' ELSE 'arrayodd' END
]
FROM generate_series(1, 100000) AS i;

ANALYZE parallel_test_array;

-- Should show "parallel index build: launched 2 of 2 requested workers"
CREATE INDEX parallel_test_array_idx ON parallel_test_array USING bm25(content)
  WITH (text_config='simple');

SELECT COUNT(*) AS arrayeven_count FROM (SELECT 1 FROM parallel_test_array
ORDER BY content <@> to_bm25query('arrayeven', 'parallel_test_array_idx')) sub;

SELECT COUNT(*) AS arrayodd_count FROM (SELECT 1 FROM parallel_test_array
ORDER BY content <@> to_bm25query('arrayodd', 'parallel_test_array_idx')) sub;

--------------------------------------------------------------------------------
-- Cleanup
--------------------------------------------------------------------------------
-- A single NULL field is not an indexed document, regardless of ingestion.
-- Empty and stopword-only non-NULL documents still belong to the corpus.
SET max_parallel_maintenance_workers = 0;
CREATE TABLE parallel_null_policy AS
SELECT i AS id, CASE i % 4
    WHEN 0 THEN NULL WHEN 1 THEN '' WHEN 2 THEN 'the'
    ELSE 'apple' END AS content
FROM generate_series(1, 100000) i;
ALTER TABLE parallel_null_policy SET (parallel_workers = 2);
ANALYZE parallel_null_policy;
CREATE INDEX parallel_null_policy_idx ON parallel_null_policy
    USING bm25(content) WITH (text_config = 'english');
SELECT bm25_summarize_index('parallel_null_policy_idx')
    ~ E'total_docs: 75000\n' AS serial_null_corpus;
CREATE TEMP TABLE null_policy_scores AS
SELECT id, content <@> to_bm25query(
    'apple', 'parallel_null_policy_idx') AS score
FROM parallel_null_policy
ORDER BY content <@> to_bm25query('apple', 'parallel_null_policy_idx')
LIMIT 5;

SET max_parallel_maintenance_workers = 2;
REINDEX INDEX parallel_null_policy_idx;
SELECT bm25_summarize_index('parallel_null_policy_idx')
    ~ E'total_docs: 75000\n' AS parallel_null_corpus;
SELECT bool_and(score = (SELECT score FROM null_policy_scores LIMIT 1))
    AS parallel_null_scores FROM (
    SELECT content <@> to_bm25query(
        'apple', 'parallel_null_policy_idx') AS score
    FROM parallel_null_policy
    ORDER BY content <@> to_bm25query('apple', 'parallel_null_policy_idx')
    LIMIT 5
) ranked;

CREATE TABLE incremental_null_policy (id integer, content text);
CREATE INDEX incremental_null_policy_idx ON incremental_null_policy
    USING bm25(content) WITH (text_config = 'english');
INSERT INTO incremental_null_policy SELECT * FROM parallel_null_policy;
SELECT bool_and(score = (SELECT score FROM null_policy_scores LIMIT 1))
    AS incremental_null_scores FROM (
    SELECT content <@> to_bm25query(
        'apple', 'incremental_null_policy_idx') AS score
    FROM incremental_null_policy
    ORDER BY content <@> to_bm25query('apple', 'incremental_null_policy_idx')
    LIMIT 5
) ranked;
SELECT bm25_spill_index('incremental_null_policy_idx') IS NOT NULL;
SELECT bm25_summarize_index('incremental_null_policy_idx')
    ~ E'total_docs: 75000\n' AS incremental_null_corpus;
DROP TABLE parallel_null_policy, incremental_null_policy, null_policy_scores;

DROP TABLE parallel_test_serial CASCADE;
DROP TABLE parallel_test_multifield CASCADE;
DROP TABLE parallel_test_1worker CASCADE;
DROP TABLE parallel_test_2workers CASCADE;
DROP TABLE parallel_test_4workers CASCADE;
DROP TABLE parallel_test_short CASCADE;
DROP TABLE parallel_test_dupes CASCADE;
DROP TABLE parallel_test_nulls CASCADE;
DROP TABLE parallel_test_custom CASCADE;
DROP TABLE parallel_test_below_threshold CASCADE;
DROP TABLE parallel_test_empty CASCADE;
DROP TABLE serial_test_empty CASCADE;
DROP TABLE parallel_stream_test CASCADE;
DROP TABLE parallel_many_segments CASCADE;
DROP TABLE parallel_stream_expected;
DROP TYPE parallel_stream_result;
DROP TABLE parallel_test_array CASCADE;
DROP EXTENSION pg_textsearch CASCADE;
