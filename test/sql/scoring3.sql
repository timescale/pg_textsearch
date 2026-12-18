-- Test case: scoring3
-- Generated BM25 test with 3 documents and 2 queries
-- Testing both bulk build and incremental build modes
CREATE EXTENSION IF NOT EXISTS pg_textsearch;

\set ECHO none
\i test/sql/validation.sql
\set ECHO all

SET pg_textsearch.log_scores = true;
SET enable_seqscan = off;

-- MODE 1: Bulk build (insert data, then create index)
CREATE TABLE scoring3_bulk (
    id SERIAL PRIMARY KEY,
    content TEXT
);

-- Insert test documents
INSERT INTO scoring3_bulk (content) VALUES ('the quick brown fox jumps over the lazy dog');
INSERT INTO scoring3_bulk (content) VALUES ('a short sentence');
INSERT INTO scoring3_bulk (content) VALUES ('this is a medium length sentence that contains several words');

-- Create index after data insertion (bulk build)
CREATE INDEX scoring3_bulk_idx ON scoring3_bulk USING bm25(content)
  WITH (text_config='english', k1=1.2, b=0.75);

-- Bulk mode query 1: 'quick'
SELECT id, content, ROUND((content <@> to_bm25query('quick',
'scoring3_bulk_idx'))::numeric, 4) as score
FROM scoring3_bulk
ORDER BY content <@> 'quick', id;

-- Validate BM25 scoring for 'quick'
SELECT validate_bm25_scoring('scoring3_bulk', 'content', 'scoring3_bulk_idx', 'quick', 'english', 1.2, 0.75) as quick_bulk_valid;

-- Bulk mode query 2: 'sentence'
SELECT id, content, ROUND((content <@> to_bm25query('sentence',
'scoring3_bulk_idx'))::numeric, 4) as score
FROM scoring3_bulk
ORDER BY content <@> 'sentence', id;

-- Validate BM25 scoring for 'sentence'
SELECT validate_bm25_scoring('scoring3_bulk', 'content', 'scoring3_bulk_idx', 'sentence', 'english', 1.2, 0.75) as sentence_bulk_valid;

-- MODE 2: Incremental build (create index, then insert data)
CREATE TABLE scoring3_incr (
    id SERIAL PRIMARY KEY,
    content TEXT
);

-- Create index before data insertion (incremental build)
CREATE INDEX scoring3_incr_idx ON scoring3_incr USING bm25(content)
  WITH (text_config='english', k1=1.2, b=0.75);

-- Insert test documents incrementally
INSERT INTO scoring3_incr (content) VALUES ('the quick brown fox jumps over the lazy dog');
INSERT INTO scoring3_incr (content) VALUES ('a short sentence');
INSERT INTO scoring3_incr (content) VALUES ('this is a medium length sentence that contains several words');

-- Incremental mode query 1: 'quick'
SELECT id, content, ROUND((content <@> to_bm25query('quick',
'scoring3_incr_idx'))::numeric, 4) as score
FROM scoring3_incr
ORDER BY content <@> 'quick', id;

-- Validate BM25 scoring for 'quick' (incremental)
SELECT validate_bm25_scoring('scoring3_incr', 'content', 'scoring3_incr_idx', 'quick', 'english', 1.2, 0.75) as quick_incr_valid;

-- Incremental mode query 2: 'sentence'
SELECT id, content, ROUND((content <@> to_bm25query('sentence',
'scoring3_incr_idx'))::numeric, 4) as score
FROM scoring3_incr
ORDER BY content <@> 'sentence', id;

-- Validate BM25 scoring for 'sentence' (incremental)
SELECT validate_bm25_scoring('scoring3_incr', 'content', 'scoring3_incr_idx', 'sentence', 'english', 1.2, 0.75) as sentence_incr_valid;

-- The exhaustive field-aware scorer is the correctness oracle for BM25
-- ranking.  On a single-field index it must reproduce the index scan's
-- ranking exactly; <@> exposes the negation of the oracle's positive
-- score, so the orders coincide and the values negate.
SELECT validate_field_oracle_vs_index('scoring3_bulk', 'content',
    'scoring3_bulk_idx', 'quick', 'english', 10) as quick_bulk_oracle;

SELECT validate_field_oracle_vs_index('scoring3_incr', 'content',
    'scoring3_incr_idx', 'sentence', 'english', 10) as sentence_incr_oracle;

-- Cleanup
DROP TABLE scoring3_bulk CASCADE;
DROP TABLE scoring3_incr CASCADE;
DROP EXTENSION pg_textsearch CASCADE;
