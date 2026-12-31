-- Test file for LIMIT detection and optimization in Tapir

-- Disable duration logging to avoid timing differences in sanitizer tests
SET log_duration = off;

-- Load pg_textsearch extension
CREATE EXTENSION IF NOT EXISTS pg_textsearch;

-- Enable score logging for testing
SET pg_textsearch.log_scores = true;
SET client_min_messages = NOTICE;
SET enable_seqscan = false;

-- Create test table with sufficient data for meaningful LIMIT testing
CREATE TABLE limit_test (
    id SERIAL PRIMARY KEY,
    title TEXT,
    content TEXT
);

-- Insert test data with varied content for BM25 scoring
INSERT INTO limit_test (title, content) VALUES
    ('Database Systems', 'postgresql database management with advanced indexing and query optimization'),
    ('Search Algorithms', 'full text search algorithms with relevance scoring and ranking mechanisms'),
    ('Information Retrieval', 'information retrieval systems using vector space models and term frequency'),
    ('Machine Learning', 'machine learning algorithms for data analysis and pattern recognition'),
    ('Data Mining', 'data mining techniques for knowledge discovery in large databases'),
    ('Text Processing', 'natural language processing and text analysis with stemming algorithms'),
    ('Database Performance', 'database optimization strategies for improving query performance'),
    ('Search Engines', 'search engine design with ranking algorithms and user experience'),
    ('Big Data Analytics', 'big data processing platforms for massive dataset analysis'),
    ('Distributed Systems', 'distributed computing and scalability in cloud environments'),
    ('Database Architecture', 'database system architecture with storage and indexing strategies'),
    ('Query Optimization', 'query optimization techniques for efficient database operations'),
    ('Text Analytics', 'text mining and document classification using statistical methods'),
    ('Information Systems', 'information management systems with data organization principles'),
    ('Database Theory', 'theoretical foundations of database systems and relational algebra'),
    ('Search Technology', 'search technology innovations with semantic understanding capabilities'),
    ('Data Structures', 'efficient data structures for database storage and retrieval operations'),
    ('Algorithm Design', 'algorithm design principles for optimal computational performance'),
    ('System Performance', 'system performance tuning and resource optimization strategies'),
    ('Database Security', 'database security measures and access control mechanisms');

-- Create pg_textsearch index
CREATE INDEX limit_test_idx ON limit_test USING bm25(content) WITH (text_config='english');

-- Test 1: Basic LIMIT functionality
-- Should detect and optimize for LIMIT 5
EXPLAIN (COSTS OFF)
SELECT title, content, content <@> 'database' as score
FROM limit_test
ORDER BY content <@> 'database'
LIMIT 5;

SELECT title, content, ROUND((content <@> 'database')::numeric, 4) as score
FROM limit_test
ORDER BY content <@> 'database'
LIMIT 5;

-- Test 2: Different LIMIT values
-- Test LIMIT 1 (should be highly optimized)
SELECT title, ROUND((content <@> 'search')::numeric, 4) as score
FROM limit_test
ORDER BY content <@> 'search'
LIMIT 1;

-- Test LIMIT 3
SELECT title, ROUND((content <@> 'optimization')::numeric, 4) as score
FROM limit_test
ORDER BY content <@> 'optimization'
LIMIT 3;

-- Test LIMIT 10
SELECT title, ROUND((content <@> 'algorithm')::numeric, 4) as score
FROM limit_test
ORDER BY content <@> 'algorithm'
LIMIT 10;

-- Test 3: LIMIT with WHERE clause (should prevent pushdown for safety)
-- This should NOT use LIMIT pushdown due to additional WHERE clause
EXPLAIN (COSTS OFF)
SELECT title, ROUND((content <@> 'database system')::numeric, 4) as score
FROM limit_test
WHERE id > 5
ORDER BY content <@> 'database system'
LIMIT 7;

SELECT title, ROUND((content <@> 'database system')::numeric, 4) as score
FROM limit_test
WHERE id > 5
ORDER BY content <@> 'database system'
LIMIT 7;

-- Test 4: No LIMIT (should use default behavior)
-- Note: Query plan varies by PG version - not testing EXPLAIN here

-- Test 5: LIMIT with OFFSET
SELECT title, ROUND((content <@> 'performance')::numeric, 4) as score
FROM limit_test
ORDER BY content <@> 'performance'
LIMIT 5 OFFSET 2;

-- Test 6: Very small LIMIT (edge case)
SELECT title, ROUND((content <@> 'text')::numeric, 4) as score
FROM limit_test
ORDER BY content <@> 'text'
LIMIT 1;

-- Test 7: Large LIMIT (should still use index optimization)
SELECT COUNT(*) > 0 as has_results
FROM (
    SELECT title, content <@> to_bm25query('xyzabc123', 'limit_test_idx') as score
    FROM limit_test
    -- Test for non-matching terms (should return no results)
    ORDER BY content <@> to_bm25query('xyzabc123', 'limit_test_idx')
    LIMIT 1000
) subq;

-- Test 8: LIMIT in subquery (requires explicit index name)
SELECT * FROM (
    SELECT title, ROUND((content <@> to_bm25query('mining', 'limit_test_idx'))::numeric, 4) as score
    FROM limit_test
    ORDER BY content <@> to_bm25query('mining', 'limit_test_idx')
    LIMIT 3
) sub;

-- Test 9: Multiple queries with different LIMIT values to test limit storage/cleanup
SELECT 'Query 1' as query_name, COUNT(*) as results FROM (
    SELECT title FROM limit_test
    ORDER BY content <@> to_bm25query('database', 'limit_test_idx')
    LIMIT 2
) q1;

SELECT 'Query 2' as query_name, COUNT(*) as results FROM (
    SELECT title FROM limit_test
    ORDER BY content <@> to_bm25query('search', 'limit_test_idx')
    LIMIT 8
) q2;

SELECT 'Query 3' as query_name, COUNT(*) as results FROM (
    SELECT title FROM limit_test
    ORDER BY content <@> to_bm25query('algorithm', 'limit_test_idx')
    LIMIT 4
) q3;

-- Test 10: LIMIT pushdown safety verification
-- These tests verify that LIMIT pushdown is only used when safe

-- Safe case: Simple ORDER BY with pg_textsearch score, no WHERE clause
-- This SHOULD allow LIMIT pushdown
EXPLAIN (COSTS OFF)
SELECT title, content <@> 'simple' as score
FROM limit_test
ORDER BY content <@> 'simple'
LIMIT 3;

-- Case: Multiple ORDER BY clauses
-- Tapir requires exactly one ORDER BY, so not using the index here is correct behavior
-- Query plan varies by PG version (Sort vs Incremental Sort) - not testing EXPLAIN

-- Unsafe case: Complex WHERE clause with additional conditions
-- This should NOT allow LIMIT pushdown due to WHERE clause
-- Query plan varies by PG version - not testing EXPLAIN

-- Test 11: Basic LIMIT functionality verification
-- Test with safe pushdown case
SELECT COUNT(*) as pushdown_safe_count
FROM (
    SELECT title, content <@> to_bm25query('pushdown_safe', 'limit_test_idx') as score
    FROM limit_test
    ORDER BY content <@> to_bm25query('pushdown_safe', 'limit_test_idx')
    LIMIT 2
) subq;

-- Test with unsafe pushdown case (has WHERE clause)
SELECT COUNT(*) as pushdown_unsafe_count
FROM (
    SELECT title, content <@> to_bm25query('pushdown_unsafe', 'limit_test_idx') as score
    FROM limit_test
    WHERE id % 2 = 0
    ORDER BY content <@> to_bm25query('pushdown_unsafe', 'limit_test_idx')
    LIMIT 2
) subq;

-- Test 12: Edge cases for LIMIT pushdown
-- Very large LIMIT (should still use index optimization efficiently)
SELECT COUNT(*) > 0 as large_limit_has_results
FROM (
    SELECT title, content <@> to_bm25query('qwertyuiop999', 'limit_test_idx') as score
    FROM limit_test
    -- Test with non-matching nonsense term
    ORDER BY content <@> to_bm25query('qwertyuiop999', 'limit_test_idx')
    LIMIT 50000  -- Much larger than our dataset
) subq;

-- LIMIT 0 edge case
SELECT title, content <@> to_bm25query('zero_limit', 'limit_test_idx') as score
FROM limit_test
ORDER BY content <@> to_bm25query('zero_limit', 'limit_test_idx')
LIMIT 0;

-- A large LIMIT or OFFSET must not size the first ranked batch directly.
SET pg_textsearch.log_scores = false;
CREATE FUNCTION pg_temp.large_limit_check(with_offset boolean)
RETURNS boolean LANGUAGE plpgsql AS $$
DECLARE
    c refcursor;
    first_id integer;
    scan_bytes bigint;
    actual integer[];
    expected integer[];
    current_id integer;
    current_score float8;
    previous_score float8;
BEGIN
    IF with_offset THEN
        OPEN c FOR
            SELECT id FROM limit_test
            ORDER BY content <@>
                to_bm25query('database', 'limit_test_idx')
            LIMIT 1 OFFSET 1000000;
    ELSE
        OPEN c FOR
            SELECT id FROM limit_test
            ORDER BY content <@>
                to_bm25query('database', 'limit_test_idx')
            LIMIT 1000000;
    END IF;
    FETCH c INTO first_id;
    SELECT coalesce(sum(total_bytes), 0) INTO scan_bytes
    FROM pg_backend_memory_contexts
    WHERE name LIKE 'Tapir%';
    CLOSE c;

    IF scan_bytes >= 16 * 1024 * 1024 THEN
        RETURN false;
    END IF;

    IF with_offset THEN
        SELECT ARRAY(
            SELECT id FROM limit_test
            ORDER BY content <@>
                to_bm25query('database', 'limit_test_idx')
            LIMIT 1 OFFSET 100000000
        ) INTO actual;
        RETURN actual = ARRAY[]::integer[];
    END IF;

    FOR current_id, current_score IN
        SELECT id,
               content <@> to_bm25query(
                   'database', 'limit_test_idx') AS score
        FROM limit_test
        ORDER BY score
        LIMIT 100000000
    LOOP
        IF previous_score IS NOT NULL AND current_score < previous_score THEN
            RETURN false;
        END IF;
        actual := array_append(actual, current_id);
        previous_score := current_score;
    END LOOP;

    SELECT array_agg(id ORDER BY id) INTO actual
    FROM unnest(actual) ids(id);
    SELECT array_agg(id ORDER BY id) INTO expected
    FROM (
        SELECT id FROM limit_test
        ORDER BY content <@> to_bm25query(
            'database', 'limit_test_idx')
    ) ranked;
    RETURN actual = expected;
END;
$$;

SELECT pg_temp.large_limit_check(false) AS large_limit_batch_bounded;
SELECT pg_temp.large_limit_check(true) AS large_offset_batch_bounded;

-- Cleanup
DROP TABLE limit_test CASCADE;
DROP EXTENSION pg_textsearch CASCADE;
