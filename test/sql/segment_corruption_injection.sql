-- Corrupt segment page indexes must report their on-disk values.
SET client_min_messages = error;
CREATE EXTENSION pg_textsearch;
CREATE EXTENSION pg_textsearch_test;
SET enable_seqscan = off;
\set VERBOSITY default

CREATE TABLE corrupt_docs (id int, body text);
INSERT INTO corrupt_docs SELECT g, 'alpha beta' FROM generate_series(1, 40) g;
CREATE INDEX corrupt_idx ON corrupt_docs USING bm25(body)
    WITH (text_config = 'simple');

-- The header claims one more page than the page index lists.
SELECT pg_textsearch_test_corrupt_segment('corrupt_idx', true);
SELECT id FROM corrupt_docs
ORDER BY body <@> to_bm25query('alpha', 'corrupt_idx') LIMIT 1;

REINDEX INDEX corrupt_idx;

-- The first page index page has a bad magic.
SELECT pg_textsearch_test_corrupt_segment('corrupt_idx', false);
SELECT id FROM corrupt_docs
ORDER BY body <@> to_bm25query('alpha', 'corrupt_idx') LIMIT 1;

DROP TABLE corrupt_docs;
DROP EXTENSION pg_textsearch_test;
DROP EXTENSION pg_textsearch;
