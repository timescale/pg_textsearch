-- Test compression functionality
-- Tests that compression (now default) produces correct results

CREATE EXTENSION IF NOT EXISTS pg_textsearch;

-- Compression is now on by default
SHOW pg_textsearch.compress_segments;

-- Create test table
CREATE TABLE compression_docs (
    id serial PRIMARY KEY,
    content text
);

-- Create BM25 index
CREATE INDEX compression_idx ON compression_docs
    USING bm25 (content)
    WITH (text_config = 'english', compaction = 'manual');

-- Insert enough documents to create multiple blocks (block size is 128)
-- We need at least 128+ docs with the same term to test block compression
INSERT INTO compression_docs (content)
SELECT 'the quick brown fox jumps over lazy dog number ' || i
FROM generate_series(1, 200) AS i;

-- Force segment creation by spilling memtable
SELECT bm25_spill_index('compression_idx');

-- Query should work correctly with compressed segments
SELECT count(*) FROM (SELECT 1 FROM compression_docs
ORDER BY content <@> to_bm25query('fox', 'compression_idx')) sub;

-- Test with multiple query terms
SELECT count(*) FROM (SELECT 1 FROM compression_docs
ORDER BY content <@> to_bm25query('quick brown', 'compression_idx')) sub;

-- Test that scores are reasonable (not corrupted by compression)
-- Scores should be negative (BM25 returns negative for ORDER BY ASC)
SELECT id, content <@> to_bm25query('fox', 'compression_idx') AS score
FROM compression_docs
ORDER BY score
LIMIT 5;

-- Add more documents and test again
INSERT INTO compression_docs (content)
SELECT 'different content with unique words like zephyr ' || i
FROM generate_series(1, 100) AS i;

-- Spill again to create a second segment
SELECT bm25_spill_index('compression_idx');

-- Query across both segments
SELECT count(*) FROM (SELECT 1 FROM compression_docs
ORDER BY content <@> to_bm25query('fox', 'compression_idx')) sub;

-- Query the new content
SELECT count(*) FROM (SELECT 1 FROM compression_docs
ORDER BY content <@> to_bm25query('zephyr', 'compression_idx')) sub;

-- Test BMW query with compressed segments
SELECT id FROM compression_docs
ORDER BY content <@> to_bm25query('fox', 'compression_idx')
LIMIT 5;

-- Clean up
DROP TABLE compression_docs;

-- Test that compression can be disabled
SET pg_textsearch.compress_segments = off;
SHOW pg_textsearch.compress_segments;

-- Create another table with compression off
CREATE TABLE uncompressed_docs (
    id serial PRIMARY KEY,
    content text
);

CREATE INDEX uncompressed_idx ON uncompressed_docs
    USING bm25 (content) WITH (text_config = 'english');

INSERT INTO uncompressed_docs (content)
SELECT 'testing uncompressed segments ' || i
FROM generate_series(1, 150) AS i;

SELECT bm25_spill_index('uncompressed_idx');

-- Should work the same
SELECT count(*) FROM (SELECT 1 FROM uncompressed_docs
ORDER BY content <@> to_bm25query('testing', 'uncompressed_idx')) sub;

-- Clean up
DROP TABLE uncompressed_docs;

-- =============================================================================
-- Test mixed compression: toggle GUC after index has segments
-- =============================================================================

-- Reset to default (compression on)
SET pg_textsearch.compress_segments = on;

-- Create table and index
CREATE TABLE mixed_docs (
    id serial PRIMARY KEY,
    content text
);

CREATE INDEX mixed_idx ON mixed_docs
    USING bm25 (content)
    WITH (text_config = 'english', compaction = 'manual');

-- Insert first batch with compression ON
INSERT INTO mixed_docs (content)
SELECT 'alpha beta gamma document ' || i
FROM generate_series(1, 150) AS i;

SELECT bm25_spill_index('mixed_idx');

-- Verify compressed segment works
SELECT count(*) FROM (SELECT 1 FROM mixed_docs
ORDER BY content <@> to_bm25query('alpha', 'mixed_idx')) sub;

-- Now turn compression OFF and add more data
SET pg_textsearch.compress_segments = off;

INSERT INTO mixed_docs (content)
SELECT 'alpha delta epsilon document ' || i
FROM generate_series(151, 300) AS i;

-- This creates an uncompressed segment
SELECT bm25_spill_index('mixed_idx');

-- Query should work across mixed compressed/uncompressed segments
SELECT count(*) FROM (SELECT 1 FROM mixed_docs
ORDER BY content <@> to_bm25query('alpha', 'mixed_idx')) sub;

-- Query term only in compressed segment
SELECT count(*) FROM (SELECT 1 FROM mixed_docs
ORDER BY content <@> to_bm25query('beta', 'mixed_idx')) sub;

-- Query term only in uncompressed segment
SELECT count(*) FROM (SELECT 1 FROM mixed_docs
ORDER BY content <@> to_bm25query('delta', 'mixed_idx')) sub;

-- Turn compression back on and add a third segment
SET pg_textsearch.compress_segments = on;

INSERT INTO mixed_docs (content)
SELECT 'alpha zeta theta document ' || i
FROM generate_series(301, 450) AS i;

SELECT bm25_spill_index('mixed_idx');

-- Now we have: compressed segment, uncompressed segment, compressed segment
-- Query should still work
SELECT count(*) FROM (SELECT 1 FROM mixed_docs
ORDER BY content <@> to_bm25query('alpha', 'mixed_idx')) sub;

-- Clean up
DROP TABLE mixed_docs;

-- =============================================================================
-- Test: start uncompressed, then enable compression
-- =============================================================================

SET pg_textsearch.compress_segments = off;

CREATE TABLE mixed_docs2 (
    id serial PRIMARY KEY,
    content text
);

CREATE INDEX mixed_idx2 ON mixed_docs2
    USING bm25 (content)
    WITH (text_config = 'english', compaction = 'manual');

-- First batch uncompressed
INSERT INTO mixed_docs2 (content)
SELECT 'apple banana cherry ' || i
FROM generate_series(1, 150) AS i;

SELECT bm25_spill_index('mixed_idx2');

-- Enable compression
SET pg_textsearch.compress_segments = on;

-- Second batch compressed
INSERT INTO mixed_docs2 (content)
SELECT 'apple date elderberry ' || i
FROM generate_series(151, 300) AS i;

SELECT bm25_spill_index('mixed_idx2');

-- Query across uncompressed and compressed segments
SELECT count(*) FROM (SELECT 1 FROM mixed_docs2
ORDER BY content <@> to_bm25query('apple', 'mixed_idx2')) sub;

SELECT count(*) FROM (SELECT 1 FROM mixed_docs2
ORDER BY content <@> to_bm25query('banana', 'mixed_idx2')) sub;

SELECT count(*) FROM (SELECT 1 FROM mixed_docs2
ORDER BY content <@> to_bm25query('date', 'mixed_idx2')) sub;

-- Clean up

-- Small compressed blocks near the last data page must not read a full
-- maximum-size block from disk. Long lexemes place postings near that boundary.
SET default_text_search_config = 'pg_catalog.simple';
SET enable_seqscan = off;
CREATE TABLE compression_boundary (id integer, content text);
INSERT INTO compression_boundary
SELECT 1, string_agg(repeat(chr(97 + i), 1950), ' ' ORDER BY i)
FROM generate_series(0, 7) AS i;
CREATE INDEX compression_boundary_idx ON compression_boundary
    USING bm25 (content)
    WITH (text_config = 'simple', compaction = 'manual');

-- Exercise both Boolean and ranked segment scans after CREATE INDEX.
SELECT id FROM compression_boundary
WHERE content @@ to_tsquery('simple', repeat('h', 1950)) ORDER BY id;
SELECT id FROM (SELECT id FROM compression_boundary
ORDER BY content <@> to_bm25query(repeat('h', 1950),
                                 'compression_boundary_idx')) sub ORDER BY id;

-- A second small segment also exercises compressed reads during compaction.
INSERT INTO compression_boundary
SELECT 2, content FROM compression_boundary WHERE id = 1;
SELECT bm25_spill_index('compression_boundary_idx') IS NOT NULL AS spilled;
SELECT sum(n) AS segments_before
FROM unnest(bm25_level_counts('compression_boundary_idx')) AS n;
SELECT bm25_force_merge('compression_boundary_idx');
SELECT sum(n) AS segments_after
FROM unnest(bm25_level_counts('compression_boundary_idx')) AS n;
SELECT id FROM compression_boundary
WHERE content @@ to_tsquery('simple', repeat('h', 1950)) ORDER BY id;
SELECT id FROM (SELECT id FROM compression_boundary
ORDER BY content <@> to_bm25query(repeat('h', 1950),
                                 'compression_boundary_idx')) sub ORDER BY id;

DROP TABLE compression_boundary;
RESET enable_seqscan;
RESET default_text_search_config;
\set VERBOSITY terse
CREATE FUNCTION bm25_test_segment_format(index_name text, case_name text)
RETURNS text
AS '$libdir/pg_textsearch', 'bm25_test_segment_format'
LANGUAGE C STRICT;
\set VERBOSITY default

\a
\t

SELECT bm25_test_segment_format('mixed_idx2', 'v6_compressed_roundtrip');

\a
\t

DROP FUNCTION bm25_test_segment_format(text, text);

-- Clean up
DROP TABLE mixed_docs2;

-- BMW scoring copies uncompressed posting blocks rather than holding their
-- buffer locks while reading other pages of the segment.
SET pg_textsearch.compress_segments = off;
CREATE TABLE zc(id int, content text);
INSERT INTO zc SELECT i, 'apple ' ||
    (ARRAY['banana', 'cherry', 'date', 'elder'])[1 + i % 4] ||
    CASE WHEN i % 3 = 0 THEN ' fig' ELSE '' END
FROM generate_series(1, 12) i;
CREATE INDEX zc_idx ON zc USING bm25 (content)
    WITH (text_config = 'english');
SET enable_seqscan = off;
-- Before the fix, this failed an assertion on PG19.
SELECT id,
    round((content <@> to_bm25query('apple banana', 'zc_idx'))::numeric, 4) s
FROM zc ORDER BY content <@> to_bm25query('apple banana', 'zc_idx'), id
LIMIT 5;
DELETE FROM zc WHERE id IN (1, 2, 5);
VACUUM zc;
SELECT bm25_summarize_index('zc_idx') ~ 'dead=3\)' AS has_dead_docs;
-- Before the fix, this failed an assertion on PG19.
SELECT id, round((content <@> to_bm25query('apple', 'zc_idx'))::numeric, 4) s
FROM zc ORDER BY content <@> to_bm25query('apple', 'zc_idx'), id LIMIT 5;
RESET enable_seqscan;
RESET pg_textsearch.compress_segments;
DROP TABLE zc;

DROP EXTENSION pg_textsearch CASCADE;
