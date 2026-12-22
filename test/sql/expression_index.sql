-- Expression index tests for pg_textsearch

CREATE EXTENSION IF NOT EXISTS pg_textsearch;

-- ============================================================
-- JSONB expression index
-- ============================================================

CREATE TABLE expr_jsonb (
    id SERIAL PRIMARY KEY,
    data JSONB
);

INSERT INTO expr_jsonb (data) VALUES
    ('{"content": "postgresql database management system"}'),
    ('{"content": "machine learning algorithms"}'),
    ('{"content": "full text search and retrieval"}');

CREATE INDEX expr_jsonb_idx ON expr_jsonb
    USING bm25 ((data->>'content'))
    WITH (text_config='english', compaction='manual');

SET enable_seqscan = off;

-- Query with explicit index naming
SELECT id,
       ROUND(((data->>'content') <@>
              to_bm25query('database', 'expr_jsonb_idx'))::numeric, 4)
              AS score
FROM expr_jsonb
ORDER BY (data->>'content') <@>
         to_bm25query('database', 'expr_jsonb_idx')
LIMIT 5;

-- ============================================================
-- Multi-column concatenation expression index
-- ============================================================

CREATE TABLE expr_concat (
    id SERIAL PRIMARY KEY,
    title TEXT,
    body TEXT
);

INSERT INTO expr_concat (title, body) VALUES
    ('Database Systems', 'An introduction to relational databases'),
    ('Machine Learning', 'Algorithms for pattern recognition'),
    ('Search Engines', 'Full text search and information retrieval');

CREATE INDEX expr_concat_idx ON expr_concat
    USING bm25 ((coalesce(title, '') || ' ' || coalesce(body, '')))
    WITH (text_config='english');

SELECT id,
       ROUND(((coalesce(title, '') || ' ' || coalesce(body, '')) <@>
              to_bm25query('database', 'expr_concat_idx'))::numeric, 4)
              AS score
FROM expr_concat
ORDER BY (coalesce(title, '') || ' ' || coalesce(body, '')) <@>
         to_bm25query('database', 'expr_concat_idx')
LIMIT 5;

-- ============================================================
-- Simple transformation expression index
-- ============================================================

CREATE TABLE expr_lower (
    id SERIAL PRIMARY KEY,
    content TEXT
);

INSERT INTO expr_lower (content) VALUES
    ('PostgreSQL Database Management'),
    ('Machine Learning Algorithms'),
    ('Full Text Search and Retrieval');

CREATE INDEX expr_lower_idx ON expr_lower
    USING bm25 ((lower(content)))
    WITH (text_config='simple');

SELECT id,
       ROUND(((lower(content)) <@>
              to_bm25query('database', 'expr_lower_idx'))::numeric, 4)
              AS score
FROM expr_lower
ORDER BY (lower(content)) <@>
         to_bm25query('database', 'expr_lower_idx')
LIMIT 5;

-- ============================================================
-- Implicit resolution (no explicit index name)
-- ============================================================

SELECT id,
       ROUND(((data->>'content') <@>
              to_bm25query('database'))::numeric, 4) AS score
FROM expr_jsonb
ORDER BY (data->>'content') <@> to_bm25query('database')
LIMIT 5;

-- ============================================================
-- Verify index scan is used
-- ============================================================

EXPLAIN (COSTS OFF)
SELECT id
FROM expr_jsonb
ORDER BY (data->>'content') <@>
         to_bm25query('database', 'expr_jsonb_idx')
LIMIT 5;

-- ============================================================
-- NULL handling: row with missing JSONB key
-- ============================================================

INSERT INTO expr_jsonb (data) VALUES
    ('{"other_field": "no content key"}'),
    (NULL);

-- These should not affect results
SELECT id,
       ROUND(((data->>'content') <@>
              to_bm25query('database',
                           'expr_jsonb_idx'))::numeric, 4)
              AS score
FROM expr_jsonb
ORDER BY (data->>'content') <@>
         to_bm25query('database', 'expr_jsonb_idx')
LIMIT 5;

-- ============================================================
-- Delete a document and verify index still works
-- ============================================================

DELETE FROM expr_jsonb WHERE id = 1;

SELECT id,
       ROUND(((data->>'content') <@>
              to_bm25query('search',
                           'expr_jsonb_idx'))::numeric, 4)
              AS score
FROM expr_jsonb
ORDER BY (data->>'content') <@>
         to_bm25query('search', 'expr_jsonb_idx')
LIMIT 5;

-- ============================================================
-- VACUUM: delete rows and vacuum to exercise rebuild
-- ============================================================

DELETE FROM expr_jsonb WHERE id <= 2;
VACUUM expr_jsonb;

-- Verify index still works after vacuum
SELECT id,
       ROUND(((data->>'content') <@>
              to_bm25query('search',
                           'expr_jsonb_idx'))::numeric, 4)
              AS score
FROM expr_jsonb
ORDER BY (data->>'content') <@>
         to_bm25query('search', 'expr_jsonb_idx')
LIMIT 5;

-- ============================================================
-- Partitioned table with expression index
-- ============================================================

CREATE TABLE expr_part (
    id SERIAL,
    data JSONB,
    created_at DATE NOT NULL
) PARTITION BY RANGE (created_at);

CREATE TABLE expr_part_2024 PARTITION OF expr_part
    FOR VALUES FROM ('2024-01-01') TO ('2025-01-01');
CREATE TABLE expr_part_2025 PARTITION OF expr_part
    FOR VALUES FROM ('2025-01-01') TO ('2026-01-01');

INSERT INTO expr_part (data, created_at) VALUES
    ('{"text": "database management systems"}',
     '2024-06-15'),
    ('{"text": "machine learning algorithms"}',
     '2024-09-20'),
    ('{"text": "search engine optimization"}',
     '2025-03-10');

CREATE INDEX expr_part_idx ON expr_part
    USING bm25 ((data->>'text'))
    WITH (text_config='english');

SELECT id,
       ROUND(((data->>'text') <@>
              to_bm25query('database',
                           'expr_part_idx'))::numeric,
             4) AS score
FROM expr_part
ORDER BY (data->>'text') <@>
         to_bm25query('database', 'expr_part_idx')
LIMIT 5;

DROP TABLE expr_part CASCADE;

-- ============================================================
-- Multiple expression indexes trigger warning
-- ============================================================

-- Suppress build NOTICEs: the reported doc count is non-deterministic
-- here (recently-dead tuples from the earlier delete/vacuum may be
-- indexed) and irrelevant to this multi-index test.
SET client_min_messages = warning;
CREATE INDEX expr_jsonb_idx2 ON expr_jsonb
    USING bm25 ((data->>'content'))
    WITH (text_config='simple');
RESET client_min_messages;

-- Implicit resolution warns about multiple matching indexes.
SELECT id,
       ROUND(((data->>'content') <@>
              to_bm25query('database'))::numeric, 4)
              AS score
FROM expr_jsonb
ORDER BY (data->>'content') <@> to_bm25query('database')
LIMIT 3;

-- Explicit naming with multiple expression indexes.
SELECT id,
       ROUND(((data->>'content') <@>
              to_bm25query('database',
                           'expr_jsonb_idx2'))::numeric, 4)
              AS score
FROM expr_jsonb
ORDER BY (data->>'content') <@>
         to_bm25query('database', 'expr_jsonb_idx2')
LIMIT 3;

DROP INDEX expr_jsonb_idx2;

-- ============================================================
-- Implicit text <@> text with expression index
-- ============================================================

SELECT id,
       ROUND(((data->>'content') <@> 'database')::numeric, 4)
              AS score
FROM expr_jsonb
ORDER BY (data->>'content') <@> 'database'
LIMIT 3;

-- ============================================================
-- Non-NULL INSERT/UPDATE values must use the expression's type,
-- not heap attribute zero. Run these under ASan as well.
-- ============================================================

INSERT INTO expr_lower (content) VALUES ('Insertedneedle');
SELECT id FROM expr_lower
ORDER BY lower(content) <@>
         to_bm25query('insertedneedle', 'expr_lower_idx')
LIMIT 5;

UPDATE expr_lower SET content = 'Updatedneedle' WHERE id = 4;
SELECT id FROM expr_lower
ORDER BY lower(content) <@>
         to_bm25query('updatedneedle', 'expr_lower_idx')
LIMIT 5;

-- Array-valued expressions need flattening in both build and insert.
CREATE TABLE expr_array (id int, title text, body text);
INSERT INTO expr_array VALUES (1, 'buildneedle', 'common');

CREATE INDEX expr_array_idx ON expr_array
    USING bm25 ((ARRAY[title, body]))
    WITH (text_config='simple');

SELECT id FROM expr_array
ORDER BY ARRAY[title, body] <@>
         to_bm25query('buildneedle', 'expr_array_idx')
LIMIT 5;

INSERT INTO expr_array VALUES (2, 'insertneedle', 'common');
SELECT id FROM expr_array
ORDER BY ARRAY[title, body] <@>
         to_bm25query('insertneedle', 'expr_array_idx')
LIMIT 5;

UPDATE expr_array SET body = 'common updateneedle' WHERE id = 1;
SELECT id FROM expr_array
ORDER BY ARRAY[title, body] <@>
         to_bm25query('updateneedle', 'expr_array_idx')
LIMIT 5;

-- Ignore recently-dead rows in the reported REINDEX build count.
SET client_min_messages = warning;
REINDEX INDEX expr_array_idx;
RESET client_min_messages;
SELECT array_agg(id ORDER BY id) AS rebuilt_ids FROM (
    SELECT id FROM expr_array
    ORDER BY ARRAY[title, body] <@>
             to_bm25query('common', 'expr_array_idx')
    LIMIT 5
) hits;

DROP TABLE expr_array;

-- ============================================================
-- Error cases
-- ============================================================
\set ON_ERROR_STOP off

-- Non-text expression type
CREATE INDEX expr_bad_idx ON expr_lower
    USING bm25 ((length(content)))
    WITH (text_config='simple');

-- Constant left operand with bm25query
SELECT 'hello' <@> to_bm25query('world', 'expr_jsonb_idx');

-- Constant left operand with text
SELECT 'hello' <@> 'world';

\set ON_ERROR_STOP on

-- ============================================================
-- Multi-field expression build
-- ============================================================

CREATE TABLE expr_multi_build (
    id SERIAL PRIMARY KEY,
    title TEXT,
    body TEXT
);

INSERT INTO expr_multi_build (title, body) VALUES
    ('Running', 'running'),
    ('', 'second expression only'),
    ('the and', NULL),
    (NULL, NULL);

CREATE INDEX expr_multi_build_idx ON expr_multi_build
    USING bm25 (
        ((coalesce(title, ''))) text_bm25_ops (text_config='english'),
        ((coalesce(body, '')))  text_bm25_ops (text_config='simple')
    ) WITH (text_config='english', compaction='off');

\a
\t

SELECT bm25_dump_index('expr_multi_build_idx') ~ E'total_docs: 4\\y'
       AS expr_build_one_doc_per_row;

SELECT * FROM bm25_test_metapage_fields('expr_multi_build_idx');

SELECT bm25_dump_index('expr_multi_build_idx') LIKE
       '%field=0 ''run%' AS expr_field_zero_stems;
SELECT bm25_dump_index('expr_multi_build_idx') LIKE
       '%field=1 ''running%' AS expr_field_one_keeps_running;

CREATE INDEX expr_multi_dup_idx ON expr_multi_build
    USING bm25 (
        ((coalesce(title, ''))) text_bm25_ops (text_config='english'),
        ((coalesce(title, ''))) text_bm25_ops (text_config='simple')
    ) WITH (text_config='english', compaction='off');

SELECT bm25_dump_index('expr_multi_dup_idx') LIKE
       '%field=0 ''run%' AS duplicate_expression_field_zero;
SELECT bm25_dump_index('expr_multi_dup_idx') LIKE
       '%field=1 ''running%' AS duplicate_expression_field_one;

\a
\t

-- ============================================================
-- Cleanup
-- ============================================================

DROP TABLE expr_multi_build CASCADE;
DROP TABLE expr_jsonb CASCADE;
DROP TABLE expr_concat CASCADE;
DROP TABLE expr_lower CASCADE;
DROP EXTENSION pg_textsearch CASCADE;
