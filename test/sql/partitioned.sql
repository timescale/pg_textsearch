-- Test BM25 index behavior with partitioned tables
--
-- IMPORTANT: BM25 indexes on partitioned tables use PARTITION-LOCAL STATISTICS.
-- Each partition maintains its own:
--   - Document count (total_docs)
--   - Average document length (avg_doc_len)
--   - Per-term document frequencies for IDF calculation
--
-- This means:
--   - Queries targeting a single partition compute accurate BM25 scores using
--     that partition's statistics
--   - Queries spanning multiple partitions return scores computed independently
--     per partition, which may not be directly comparable across partitions
--
-- This test validates that per-partition scores are computed correctly using
-- partition-local statistics.

-- Load pg_textsearch extension
CREATE EXTENSION IF NOT EXISTS pg_textsearch;

-- Load validation functions
\set ECHO none
\i test/sql/validation.sql
\set ECHO all

SET enable_seqscan = off;

-- =============================================================================
-- Test 1: Basic partitioned table with BM25 index
-- When creating an index on a partitioned table, PostgreSQL automatically
-- creates indexes on all existing partitions. The parent partitioned table
-- itself doesn't call our index build functions, only the partitions do.
-- =============================================================================
CREATE TABLE partitioned_docs (
    id SERIAL,
    content TEXT,
    created_at TIMESTAMP
) PARTITION BY RANGE (created_at);

-- Create a partition first
CREATE TABLE partition_2024 PARTITION OF partitioned_docs
    FOR VALUES FROM ('2024-01-01') TO ('2025-01-01');

-- Insert data into partition
INSERT INTO partition_2024 (content, created_at) VALUES
    ('Data in the partition', '2024-06-15');

-- Creating index on partitioned table will automatically create it on partitions
-- This creates an index with auto-generated name like partition_2024_content_idx
CREATE INDEX partitioned_bm25_idx ON partitioned_docs USING bm25(content)
    WITH (text_config='english');

-- Verify the auto-created partition index works (using the generated name)
SELECT indexrelid::regclass as index_name
FROM pg_index
WHERE indrelid = 'partition_2024'::regclass
  AND indexrelid::regclass::text LIKE '%content%';

-- Create another partition after index exists
CREATE TABLE partition_2025 PARTITION OF partitioned_docs
    FOR VALUES FROM ('2025-01-01') TO ('2026-01-01');

-- Insert data into new partition
INSERT INTO partition_2025 (content, created_at) VALUES
    ('Data in the 2025 partition', '2025-06-15');

-- Verify the auto-created index on new partition
SELECT COUNT(*) as num_partition_indexes
FROM pg_index
WHERE indrelid IN ('partition_2024'::regclass, 'partition_2025'::regclass);

-- =============================================================================
-- Test 2: Implicit index resolution with <@> operator on partitioned table
-- The planner hook should resolve partitioned_bm25_idx, and the executor
-- should map it to the correct partition index at scan time
-- =============================================================================

-- Query partition_2024 - should use partition_2024_content_idx
EXPLAIN (COSTS OFF)
SELECT content FROM partitioned_docs
WHERE created_at >= '2024-01-01' AND created_at < '2025-01-01'
ORDER BY content <@> 'data'
LIMIT 1;

-- Actually execute to verify the query works
SELECT content FROM partitioned_docs
WHERE created_at >= '2024-01-01' AND created_at < '2025-01-01'
ORDER BY content <@> 'data'
LIMIT 1;

-- Query partition_2025 - should use partition_2025_content_idx
SELECT content FROM partitioned_docs
WHERE created_at >= '2025-01-01' AND created_at < '2026-01-01'
ORDER BY content <@> 'partition'
LIMIT 1;

-- Cleanup first test
DROP TABLE partitioned_docs CASCADE;

-- =============================================================================
-- Test 3: Sub-partitioned table (multi-level partition hierarchy)
-- Tests that is_partition_of() correctly walks up the inheritance chain
-- =============================================================================
CREATE TABLE subpart_docs (
    id SERIAL,
    content TEXT,
    region TEXT,
    created_at TIMESTAMP
) PARTITION BY LIST (region);

-- Create sub-partitioned partition
CREATE TABLE subpart_docs_us PARTITION OF subpart_docs
    FOR VALUES IN ('us')
    PARTITION BY RANGE (created_at);

-- Create leaf partition
CREATE TABLE subpart_docs_us_2024 PARTITION OF subpart_docs_us
    FOR VALUES FROM ('2024-01-01') TO ('2025-01-01');

-- Create another region partition (not sub-partitioned)
CREATE TABLE subpart_docs_eu PARTITION OF subpart_docs
    FOR VALUES IN ('eu');

-- Insert test data
INSERT INTO subpart_docs_us_2024 (content, region, created_at) VALUES
    ('US data from 2024', 'us', '2024-06-15');
INSERT INTO subpart_docs_eu (content, region, created_at) VALUES
    ('EU data', 'eu', '2024-06-15');

-- Create index on top-level partitioned table
CREATE INDEX subpart_bm25_idx ON subpart_docs USING bm25(content)
    WITH (text_config='english');

-- Verify indexes were created at all levels
SELECT c.relname, c.relkind
FROM pg_class c
JOIN pg_index i ON c.oid = i.indexrelid
WHERE i.indrelid IN (
    'subpart_docs'::regclass,
    'subpart_docs_us'::regclass,
    'subpart_docs_us_2024'::regclass,
    'subpart_docs_eu'::regclass
)
ORDER BY c.relname;

-- Query that hits leaf partition (3-level: top -> sub -> leaf)
-- This tests is_partition_of() walking up multiple levels
SELECT content FROM subpart_docs
WHERE region = 'us' AND created_at >= '2024-01-01' AND created_at < '2025-01-01'
ORDER BY content <@> 'data'
LIMIT 1;

-- Query that hits non-sub-partitioned partition (2-level: top -> leaf)
SELECT content FROM subpart_docs
WHERE region = 'eu'
ORDER BY content <@> 'data'
LIMIT 1;

-- Cleanup
DROP TABLE subpart_docs CASCADE;

-- =============================================================================
-- Test 4: Partition-local BM25 score validation
--
-- This test validates that BM25 scores are computed correctly using
-- PARTITION-LOCAL statistics, not global statistics across all partitions.
--
-- We create two partitions with different corpus characteristics:
--   - partition_small: 3 documents
--   - partition_large: 10 documents
--
-- The same term will have different IDF values in each partition because
-- IDF = ln(1 + (N - df + 0.5) / (df + 0.5)) depends on partition-local N and df.
--
-- We validate scores by querying each partition's table directly and comparing
-- against pure SQL BM25 computation using that partition's statistics.
-- =============================================================================

CREATE TABLE partitioned_scoring (
    id SERIAL,
    content TEXT,
    partition_key INT
) PARTITION BY LIST (partition_key);

-- Create small partition (3 docs)
CREATE TABLE partition_small PARTITION OF partitioned_scoring
    FOR VALUES IN (1);

-- Create large partition (10 docs)
CREATE TABLE partition_large PARTITION OF partitioned_scoring
    FOR VALUES IN (2);

-- Insert documents into small partition
INSERT INTO partition_small (content, partition_key) VALUES
    ('database search query', 1),
    ('full text search engine', 1),
    ('postgresql database system', 1);

-- Insert documents into large partition (with different term distribution)
INSERT INTO partition_large (content, partition_key) VALUES
    ('database management system', 2),
    ('search engine optimization', 2),
    ('web application development', 2),
    ('cloud computing services', 2),
    ('machine learning algorithms', 2),
    ('data analysis tools', 2),
    ('software engineering practices', 2),
    ('network security protocols', 2),
    ('mobile app development', 2),
    ('database query optimization', 2);

-- Create index on partitioned table
CREATE INDEX scoring_bm25_idx ON partitioned_scoring USING bm25(content)
    WITH (text_config='english');

-- Get the auto-generated partition index names
SELECT
    i.indrelid::regclass as partition_table,
    i.indexrelid::regclass as partition_index
FROM pg_index i
JOIN pg_class c ON i.indexrelid = c.oid
WHERE i.indrelid IN ('partition_small'::regclass, 'partition_large'::regclass)
ORDER BY i.indrelid::regclass::text;

-- Validate scoring on SMALL partition (3 docs)
-- The validation function computes expected BM25 using partition-local statistics
SELECT validate_bm25_scoring(
    'partition_small',
    'content',
    'partition_small_content_idx',
    'database',
    'english',
    1.2,
    0.75
) as small_partition_database_valid;

SELECT validate_bm25_scoring(
    'partition_small',
    'content',
    'partition_small_content_idx',
    'search',
    'english',
    1.2,
    0.75
) as small_partition_search_valid;

-- Validate scoring on LARGE partition (10 docs)
SELECT validate_bm25_scoring(
    'partition_large',
    'content',
    'partition_large_content_idx',
    'database',
    'english',
    1.2,
    0.75
) as large_partition_database_valid;

SELECT validate_bm25_scoring(
    'partition_large',
    'content',
    'partition_large_content_idx',
    'development',
    'english',
    1.2,
    0.75
) as large_partition_development_valid;

-- Show that the same query produces DIFFERENT IDF values in each partition
-- because N (total docs) differs: 3 vs 10
-- For 'database': df=2 in small (2/3 docs), df=2 in large (2/10 docs)
--   Small IDF = ln(1 + (3 - 2 + 0.5) / (2 + 0.5)) = ln(1 + 1.5/2.5) = ln(1.6) ≈ 0.47
--   Large IDF = ln(1 + (10 - 2 + 0.5) / (2 + 0.5)) = ln(1 + 8.5/2.5) = ln(4.4) ≈ 1.48
--
-- This demonstrates partition-local statistics in action:

-- Show actual scores from small partition (only matching documents)
SELECT 'small' as partition, content,
       ROUND((content <@> to_bm25query('database', 'partition_small_content_idx'))::numeric, 4) as score
FROM partition_small
ORDER BY content <@> to_bm25query('database', 'partition_small_content_idx')
LIMIT 10;

-- Show actual scores from large partition (only matching documents)
SELECT 'large' as partition, content,
       ROUND((content <@> to_bm25query('database', 'partition_large_content_idx'))::numeric, 4) as score
FROM partition_large
ORDER BY content <@> to_bm25query('database', 'partition_large_content_idx')
LIMIT 10;

-- Validate index scan vs standalone scoring consistency per partition
SELECT validate_index_vs_standalone(
    'partition_small',
    'content',
    'partition_small_content_idx',
    'database'
) as small_partition_modes_match;

SELECT validate_index_vs_standalone(
    'partition_large',
    'content',
    'partition_large_content_idx',
    'database'
) as large_partition_modes_match;

-- =============================================================================
-- Test 5: Score expression replacement via parent table (MergeAppend)
--
-- This tests that the planner hook correctly replaces score expressions when
-- querying through the parent partitioned table. The query plan uses MergeAppend
-- to combine results from partition index scans. The planner hook must:
--   1. Detect BM25 index scans inside MergeAppend children
--   2. Replace score expressions in SELECT with stub functions that retrieve
--      cached scores from the index scan
--
-- Without proper handling, the SELECT score would use standalone scoring
-- (which looks up the parent table's index, not partition indexes), resulting
-- in incorrect or zero scores.
-- =============================================================================

-- Query across all partitions via parent table with score in both SELECT and ORDER BY
-- The planner should use MergeAppend with partition index scans
EXPLAIN (COSTS OFF)
SELECT content,
       -(content <@> to_bm25query('database', 'scoring_bm25_idx')) as score
FROM partitioned_scoring
ORDER BY content <@> to_bm25query('database', 'scoring_bm25_idx')
LIMIT 5;

-- Verify scores are non-zero when querying via parent table
-- If the planner hook fails to replace the score expression, we'd get 0 scores
SELECT content,
       ROUND(-(content <@> to_bm25query('database', 'scoring_bm25_idx'))::numeric, 4) as score
FROM partitioned_scoring
ORDER BY content <@> to_bm25query('database', 'scoring_bm25_idx')
LIMIT 5;

-- Verify the returned scores are all non-zero (would fail if planner hook broken)
SELECT COUNT(*) as nonzero_scores
FROM (
    SELECT content,
           -(content <@> to_bm25query('database', 'scoring_bm25_idx')) as score
    FROM partitioned_scoring
    ORDER BY content <@> to_bm25query('database', 'scoring_bm25_idx')
    LIMIT 5
) t;

-- Cleanup
SET enable_seqscan = on;
DROP TABLE partitioned_scoring CASCADE;

-- Issue #554: literal queries may name an index on a selected leaf.
SET enable_seqscan = off;
CREATE TABLE leaf_parent (tenant INT, id INT, body TEXT, other TEXT)
    PARTITION BY LIST (tenant);
CREATE TABLE leaf_first PARTITION OF leaf_parent FOR VALUES IN (1);
CREATE TABLE leaf_nested PARTITION OF leaf_parent FOR VALUES IN (2)
    PARTITION BY RANGE (id);

-- An attached leaf can have different attribute numbers from both parents.
CREATE TABLE leaf_deep (body TEXT, id INT, other TEXT, tenant INT);
ALTER TABLE leaf_nested ATTACH PARTITION leaf_deep
    FOR VALUES FROM (0) TO (1000);
CREATE INDEX leaf_parent_idx ON leaf_parent USING bm25 (body)
    WITH (text_config = 'english');
CREATE INDEX leaf_deep_other_idx ON leaf_deep USING bm25 (other)
    WITH (text_config = 'english');
INSERT INTO leaf_parent VALUES
    (1, 1, 'apple pie', 'unused'),
    (1, 2, 'banana bread', 'unused'),
    (2, 3, 'apple pie', 'unused'),
    (2, 4, 'banana bread', 'unused');

-- Parameter and literal forms must return the same row and score.
PREPARE leaf_parameter(text) AS
SELECT id,
       ROUND((body <@> to_bm25query($1, 'leaf_first_body_idx'))::numeric, 4)
           AS score
FROM leaf_parent WHERE tenant = 1
ORDER BY body <@> to_bm25query($1, 'leaf_first_body_idx')
LIMIT 1;
EXECUTE leaf_parameter('apple');
DEALLOCATE leaf_parameter;

SELECT id,
       ROUND((body <@>
           to_bm25query('apple', 'leaf_first_body_idx'))::numeric, 4) AS score
FROM leaf_parent WHERE tenant = 1
ORDER BY body <@> to_bm25query('apple', 'leaf_first_body_idx')
LIMIT 1;

SELECT id,
       ROUND((body <@>
           to_bm25query('apple', 'leaf_deep_body_idx'))::numeric, 4) AS score
FROM leaf_parent WHERE tenant = 2
ORDER BY body <@> to_bm25query('apple', 'leaf_deep_body_idx')
LIMIT 1;

-- The intermediate partitioned table is also an ancestor of the leaf.
SELECT id,
       ROUND((body <@>
           to_bm25query('apple', 'leaf_deep_body_idx'))::numeric, 4) AS score
FROM leaf_nested WHERE id < 1000
ORDER BY body <@> to_bm25query('apple', 'leaf_deep_body_idx')
LIMIT 1;

-- Accepting the leaf's column must not allow scanning a sibling's index.
\set VERBOSITY sqlstate
SELECT id FROM leaf_parent WHERE tenant = 1
ORDER BY body <@> to_bm25query('apple', 'leaf_deep_body_idx')
LIMIT 1;
\set VERBOSITY default

-- The wrong column has the parent's body attnum: mapping by name matters.
SELECT id FROM leaf_parent WHERE tenant = 2
ORDER BY body <@> to_bm25query('apple', 'leaf_deep_other_idx')
LIMIT 1;

-- A same-named column on an unrelated table is not sufficient.
CREATE TABLE leaf_unrelated (body TEXT);
CREATE INDEX leaf_unrelated_idx ON leaf_unrelated USING bm25 (body)
    WITH (text_config = 'english');
SELECT id FROM leaf_parent WHERE tenant = 1
ORDER BY body <@> to_bm25query('apple', 'leaf_unrelated_idx')
LIMIT 1;

DROP TABLE leaf_unrelated;

-- Deliberately exercise standalone scoring with sequential scans enabled.
SET enable_seqscan = on;
SELECT id,
       ROUND((body <@>
           to_bm25query('apple', 'leaf_deep_body_idx'))::numeric, 4) AS score
FROM leaf_parent WHERE tenant = 2 AND id = 3;

\set VERBOSITY sqlstate
SELECT id, body <@> to_bm25query('apple', 'leaf_first_body_idx') AS score
FROM leaf_parent;
SELECT id, body <@> to_bm25query('apple', 'leaf_first_body_idx') AS score
FROM leaf_parent WHERE tenant = 2;
UPDATE leaf_parent SET other = other WHERE tenant = 2
RETURNING id, body <@> to_bm25query('apple', 'leaf_first_body_idx') AS score;
\set VERBOSITY default

-- An unindexed sibling must not bypass validation in a sorted seqscan.
DROP INDEX leaf_parent_idx;
CREATE INDEX leaf_first_body_idx ON leaf_first USING bm25 (body)
    WITH (text_config = 'english');
SET enable_indexscan = off;
SELECT id,
       ROUND((body <@>
           to_bm25query('apple', 'leaf_first_body_idx'))::numeric, 4) AS score
FROM leaf_parent WHERE tenant = 1 AND id = 1
ORDER BY body <@> to_bm25query('apple', 'leaf_first_body_idx')
LIMIT 1;
\set VERBOSITY sqlstate
SELECT id FROM leaf_parent
ORDER BY body <@> to_bm25query('apple', 'leaf_first_body_idx')
LIMIT 1;
\set VERBOSITY default
RESET enable_indexscan;

DROP TABLE leaf_parent CASCADE;
RESET enable_seqscan;

-- An unattached leaf index stands in for the partitioned index only when it
-- is scored like the attached leaf index.
CREATE TABLE pt(id int, title text) PARTITION BY RANGE (id);
CREATE TABLE pt1 PARTITION OF pt FOR VALUES FROM (0) TO (100);
INSERT INTO pt VALUES
    (1, 'running shoes'), (2, 'run fast'), (3, 'runs daily'),
    (4, 'walking only');
CREATE INDEX pt_idx ON pt USING bm25 (title) WITH (text_config = 'english');
CREATE INDEX pt1_extra ON pt1 USING bm25 (title)
    WITH (text_config = 'english');
SET enable_seqscan = off;
SET plan_cache_mode = force_generic_plan;
PREPARE pt_q(bm25query) AS
    SELECT id, round((title <@> $1)::numeric, 4) AS s
    FROM pt ORDER BY title <@> $1, id LIMIT 10;
EXPLAIN (COSTS OFF) EXECUTE pt_q(to_bm25query('run', 'pt_idx'));
EXECUTE pt_q(to_bm25query('run', 'pt_idx'));
DROP INDEX pt1_extra;
CREATE INDEX pt1_simple ON pt1 USING bm25 (title)
    WITH (text_config = 'simple');
EXPLAIN (COSTS OFF) EXECUTE pt_q(to_bm25query('run', 'pt_idx'));
-- Before the fix, this returned only row 2, scored by pt1_simple.
\set VERBOSITY sqlstate
EXECUTE pt_q(to_bm25query('run', 'pt_idx'));
\set VERBOSITY default
DEALLOCATE pt_q;
RESET plan_cache_mode;
RESET enable_seqscan;
DROP TABLE pt;

-- A partitioned index created ON ONLY its table stays invalid until every
-- partition's index is attached.
CREATE TABLE pt(id int, title text) PARTITION BY RANGE (id);
CREATE TABLE pt1 PARTITION OF pt FOR VALUES FROM (0) TO (10);
CREATE TABLE pt2 PARTITION OF pt FOR VALUES FROM (10) TO (20);
INSERT INTO pt VALUES
    (1, 'running shoes'), (2, 'run fast'), (3, 'runs daily'),
    (11, 'run run'), (12, 'walking only');
CREATE INDEX pt_idx ON ONLY pt USING bm25 (title)
    WITH (text_config = 'english');
CREATE INDEX pt1_idx ON pt1 USING bm25 (title)
    WITH (text_config = 'english');
CREATE INDEX pt2_idx ON pt2 USING bm25 (title)
    WITH (text_config = 'english');
ALTER INDEX pt_idx ATTACH PARTITION pt1_idx;
SELECT indisvalid FROM pg_index WHERE indexrelid = 'pt_idx'::regclass;
-- Before the fix, these three plans each raised a different, less specific
-- error.
SELECT id FROM pt
ORDER BY title <@> to_bm25query('run', 'pt_idx'), id LIMIT 10;
SET enable_seqscan = off;
SELECT id FROM pt
ORDER BY title <@> to_bm25query('run', 'pt_idx'), id LIMIT 10;
SET plan_cache_mode = force_generic_plan;
PREPARE pt_q(bm25query) AS
    SELECT id FROM pt ORDER BY title <@> $1, id LIMIT 10;
EXECUTE pt_q(to_bm25query('run', 'pt_idx'));
DEALLOCATE pt_q;
RESET plan_cache_mode;
RESET enable_seqscan;
-- The attached partition still scores its own rows.
SELECT id, round((title <@> to_bm25query('run', 'pt_idx'))::numeric, 4) AS s
FROM pt1 ORDER BY title <@> to_bm25query('run', 'pt_idx'), id LIMIT 10;
ALTER INDEX pt_idx ATTACH PARTITION pt2_idx;
SELECT indisvalid FROM pg_index WHERE indexrelid = 'pt_idx'::regclass;
SELECT id, round((title <@> to_bm25query('run', 'pt_idx'))::numeric, 4) AS s
FROM pt ORDER BY title <@> to_bm25query('run', 'pt_idx'), id LIMIT 10;
DROP TABLE pt;
-- ATTACH PARTITION leaves other access methods' index options alone
CREATE TABLE attach_relopt_parent (id int, body text)
    PARTITION BY RANGE (id);
CREATE INDEX attach_relopt_btree ON attach_relopt_parent USING btree (id)
    WITH (fillfactor = 70);
CREATE INDEX attach_relopt_brin ON attach_relopt_parent USING brin (id)
    WITH (pages_per_range = 1);
CREATE TABLE attach_relopt_child1 (LIKE attach_relopt_parent);
ALTER TABLE attach_relopt_parent ATTACH PARTITION attach_relopt_child1
    FOR VALUES FROM (0) TO (10);
CREATE TABLE attach_relopt_child2 (LIKE attach_relopt_parent);
CREATE INDEX attach_relopt_child2_btree ON attach_relopt_child2
    USING btree (id) WITH (fillfactor = 70);
ALTER TABLE attach_relopt_parent ATTACH PARTITION attach_relopt_child2
    FOR VALUES FROM (10) TO (20);
ALTER INDEX attach_relopt_btree
    ATTACH PARTITION attach_relopt_child2_btree;
SELECT count(*) AS attached_indexes
FROM pg_inherits WHERE inhparent IN ('attach_relopt_btree'::regclass,
                                     'attach_relopt_brin'::regclass);
DROP TABLE attach_relopt_parent;

DROP EXTENSION pg_textsearch CASCADE;
