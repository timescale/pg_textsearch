-- Test BM25 index on text[] columns
CREATE EXTENSION IF NOT EXISTS pg_textsearch;

-- Basic text array table and index
CREATE TABLE docs_array (
    id SERIAL PRIMARY KEY,
    content text[]
);

CREATE INDEX docs_array_bm25_idx ON docs_array
    USING bm25(content) WITH (text_config='english');

INSERT INTO docs_array (content) VALUES
    (ARRAY['the quick brown fox', 'jumped over the lazy dog']),
    (ARRAY['database system design', 'query optimization']),
    (ARRAY['full text search', 'inverted index structure']),
    (ARRAY['postgres extensions', 'custom access methods']),
    (ARRAY['information retrieval', 'relevance ranking']);

-- BM25 search using explicit bm25query
SELECT id, content
FROM docs_array
ORDER BY content <@> to_bm25query('database', 'docs_array_bm25_idx')
LIMIT 3;

-- Score equivalence: text[] scores should match scalar concatenation
-- Create equivalent scalar table
CREATE TABLE docs_scalar (
    id SERIAL PRIMARY KEY,
    content text
);

CREATE INDEX docs_scalar_bm25_idx ON docs_scalar
    USING bm25(content) WITH (text_config='english');

INSERT INTO docs_scalar (content) VALUES
    ('the quick brown fox jumped over the lazy dog'),
    ('database system design query optimization'),
    ('full text search inverted index structure'),
    ('postgres extensions custom access methods'),
    ('information retrieval relevance ranking');

-- Scores from text[] and text should match for same content
SELECT
    a.id,
    a.content <@> to_bm25query('database',
        'docs_array_bm25_idx') AS array_score,
    s.content <@> to_bm25query('database',
        'docs_scalar_bm25_idx') AS scalar_score
FROM docs_array a
JOIN docs_scalar s ON a.id = s.id
WHERE a.id = 2
ORDER BY a.id;

-- NULL handling: NULL elements should be skipped
INSERT INTO docs_array (content) VALUES
    (ARRAY['hello world', NULL, 'test document']);

SELECT id, content
FROM docs_array
ORDER BY content <@> to_bm25query('hello', 'docs_array_bm25_idx')
LIMIT 1;

-- NULL array should be skipped (no crash)
INSERT INTO docs_array (content) VALUES (NULL);

-- Empty array should be handled gracefully
INSERT INTO docs_array (content) VALUES (ARRAY[]::text[]);

-- Search still works after NULLs and empties
SELECT id, content
FROM docs_array
ORDER BY content <@> to_bm25query('database', 'docs_array_bm25_idx')
LIMIT 1;

-- UPDATE a text[] row and verify search picks up changes
UPDATE docs_array SET content = ARRAY['updated database', 'new content']
WHERE id = 1;

SELECT id, content
FROM docs_array
ORDER BY content <@> to_bm25query('updated', 'docs_array_bm25_idx')
LIMIT 1;

-- DELETE and verify
DELETE FROM docs_array WHERE id = 2;

SELECT count(*) FROM docs_array
WHERE id = 2;

-- Implicit text[] <@> text resolution
SELECT id, content
FROM docs_array
ORDER BY content <@> 'postgres'
LIMIT 1;

-- Domains over text[] use the array opclass and must be flattened.
CREATE DOMAIN text_array_domain AS text[];
CREATE TABLE docs_domain (id int, content text_array_domain);
INSERT INTO docs_domain VALUES (1, ARRAY['domainbuild', 'common']);

CREATE INDEX docs_domain_idx ON docs_domain USING bm25 (content)
    WITH (text_config='simple');

SELECT id,
       round((content <@>
              to_bm25query('domainbuild', 'docs_domain_idx'))::numeric,
             4) AS score
FROM docs_domain
ORDER BY content <@> to_bm25query('domainbuild', 'docs_domain_idx')
LIMIT 5;

INSERT INTO docs_domain VALUES (2, ARRAY['domaininsert', 'common']);
SELECT id,
       round((content <@>
              to_bm25query('domaininsert', 'docs_domain_idx'))::numeric,
             4) AS score
FROM docs_domain
ORDER BY content <@> to_bm25query('domaininsert', 'docs_domain_idx')
LIMIT 5;

UPDATE docs_domain SET content = ARRAY['domainupdate'] WHERE id = 1;
SELECT id,
       round((content <@>
              to_bm25query('domainupdate', 'docs_domain_idx'))::numeric,
             4) AS score
FROM docs_domain
ORDER BY content <@> to_bm25query('domainupdate', 'docs_domain_idx')
LIMIT 5;
-- Multi-field serial build with text + text[]
CREATE TABLE docs_array_multi (
    id SERIAL PRIMARY KEY,
    title text,
    tags text[]
);

INSERT INTO docs_array_multi (title, tags) VALUES
    ('alpha', ARRAY['beta', 'gamma']),
    (NULL, ARRAY['delta epsilon']),
    ('zeta eta', NULL),
    (NULL, ARRAY[]::text[]);

CREATE INDEX docs_array_multi_idx ON docs_array_multi
    USING bm25 (
        title text_bm25_ops (text_config='simple'),
        tags  text_array_bm25_ops
    ) WITH (text_config='simple', compaction='off');

\a
\t

SELECT bm25_dump_index('docs_array_multi_idx') ~ E'total_docs: 4\\y'
       AS array_multi_build_one_doc_per_row;

SELECT * FROM bm25_test_metapage_fields('docs_array_multi_idx');

SELECT bm25_dump_index('docs_array_multi_idx') LIKE
       '%field=1 ''gamma%' AS array_field_terms_are_flattened;

\a
\t

-- Clean up
DROP TABLE docs_domain;
-- A constant array scored against a per-row query gives every row the
-- score of the equivalent flattened text.
CREATE TABLE text_array_queries (id int, q bm25query);
INSERT INTO text_array_queries
SELECT i, to_bm25query(CASE WHEN i % 2 = 0 THEN 'database' ELSE 'search' END,
                       'docs_array_bm25_idx')
FROM generate_series(1, 4) i;
SELECT id,
       bm25_textarray_bm25query_score(ARRAY['database search', 'engine'], q)
     = bm25_text_bm25query_score('database search engine', q) AS same_score
FROM text_array_queries ORDER BY id;
DROP TABLE text_array_queries;

DROP DOMAIN text_array_domain;
DROP TABLE docs_array CASCADE;
DROP TABLE docs_scalar CASCADE;
DROP TABLE docs_array_multi CASCADE;
DROP EXTENSION pg_textsearch CASCADE;
