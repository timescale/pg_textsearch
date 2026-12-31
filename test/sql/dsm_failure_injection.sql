-- A failure to create or map a shared memory segment must fail only the
-- statement, never the server.
\pset format unaligned
SET client_min_messages = error;
CREATE EXTENSION pg_textsearch;
CREATE EXTENSION injection_points;
CREATE EXTENSION pg_textsearch_test;
SET client_min_messages = notice;
SET pg_textsearch.memtable_pages_threshold = 0;
SET pg_textsearch.bulk_load_threshold = 0;

CREATE TABLE dsm_docs (id int PRIMARY KEY, body text);
CREATE INDEX dsm_docs_idx ON dsm_docs
    USING bm25 (body) WITH (text_config = 'simple');
INSERT INTO dsm_docs
SELECT g, 'gate marsh ' || md5(g::text) FROM generate_series(1, 20) g;

-- Standalone scoring builds the memtable cache.  When dsa.c fails to
-- create a segment it leaves CurrentResourceOwner NULL, and the scorer
-- must not release its index reference before restoring it.
SELECT pg_textsearch_test_attach_dsm_failure(
    'pg-textsearch-cache-alloc-entries', true);
SELECT body <@> to_bm25query('gate marsh', 'dsm_docs_idx') < 0
  FROM dsm_docs WHERE id = 7;
DO $$
BEGIN
    PERFORM body <@> to_bm25query('gate marsh', 'dsm_docs_idx')
      FROM dsm_docs WHERE id = 7;
EXCEPTION WHEN out_of_memory THEN
    RAISE NOTICE 'caught: %', SQLERRM;
END $$;
SELECT injection_points_detach('pg-textsearch-cache-alloc-entries');
SELECT body <@> to_bm25query('gate marsh', 'dsm_docs_idx') < 0
  FROM dsm_docs WHERE id = 7;

-- A fresh backend whose first attach to the shared area fails must not
-- retry that attach while aborting, or every abort raises again.
\c
SELECT pg_textsearch_test_attach_dsm_failure(
    'pg-textsearch-registry-get-dsa', false);
SELECT id FROM dsm_docs
 ORDER BY body <@> to_bm25query('gate marsh', 'dsm_docs_idx'), id LIMIT 3;
INSERT INTO dsm_docs VALUES (1001, 'gate');
DO $$
BEGIN
    INSERT INTO dsm_docs VALUES (1002, 'gate');
EXCEPTION WHEN out_of_memory THEN
    RAISE NOTICE 'caught: %', SQLERRM;
END $$;
SELECT injection_points_detach('pg-textsearch-registry-get-dsa');
INSERT INTO dsm_docs VALUES (1003, 'gate');
SELECT count(*) FROM (
    SELECT 1 FROM dsm_docs
     ORDER BY body <@> to_bm25query('gate', 'dsm_docs_idx')
) ranked;

DROP TABLE dsm_docs;
DROP EXTENSION pg_textsearch_test;
DROP EXTENSION injection_points;
DROP EXTENSION pg_textsearch;
