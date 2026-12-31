\pset format unaligned
SET client_min_messages = warning;
CREATE EXTENSION pg_textsearch;
CREATE EXTENSION pg_textsearch_test;
CREATE EXTENSION injection_points;
SET enable_seqscan = off;
SET pg_textsearch.memtable_pages_threshold = 0;
SET pg_textsearch.bulk_load_threshold = 0;

CREATE TABLE interrupt_cleanup_docs (id int, body text);
CREATE INDEX interrupt_cleanup_idx ON interrupt_cleanup_docs
    USING bm25(body) WITH (text_config = 'simple');
INSERT INTO interrupt_cleanup_docs VALUES (1, 'anchor');
SELECT bm25_spill_index('interrupt_cleanup_idx');
INSERT INTO interrupt_cleanup_docs VALUES (2, 'needle');

SELECT injection_points_attach(
    'pg-textsearch-standalone-score-source', 'error');
SELECT body <@> to_bm25query('needle', 'interrupt_cleanup_idx')
FROM interrupt_cleanup_docs WHERE id = 2;
SELECT pg_textsearch_test_interrupt_holdoff_count() AS interrupt_holdoff_count;
SELECT injection_points_detach('pg-textsearch-standalone-score-source');
SET statement_timeout = '10ms';
SELECT pg_sleep(0.1);
RESET statement_timeout;

SELECT injection_points_attach('pg-textsearch-cache-source-open', 'error');
SELECT body <@> to_bm25query('needle', 'interrupt_cleanup_idx')
FROM interrupt_cleanup_docs WHERE id = 2;
SELECT pg_textsearch_test_interrupt_holdoff_count() AS interrupt_holdoff_count;
SELECT injection_points_detach('pg-textsearch-cache-source-open');
SET statement_timeout = '10ms';
SELECT pg_sleep(0.1);
RESET statement_timeout;

-- Boolean pushdown needs the session text search config to match the index.
SET default_text_search_config = 'simple';
SELECT injection_points_attach(
    'pg-textsearch-cache-foreach-document', 'error');
SELECT id FROM interrupt_cleanup_docs
WHERE body @@ to_tsquery('simple', 'needle')
ORDER BY body <@> to_bm25query('absent', 'interrupt_cleanup_idx')
LIMIT 10;
SELECT pg_textsearch_test_interrupt_holdoff_count() AS interrupt_holdoff_count;
SELECT injection_points_detach('pg-textsearch-cache-foreach-document');
RESET default_text_search_config;
SET statement_timeout = '10ms';
SELECT pg_sleep(0.1);
RESET statement_timeout;

SELECT injection_points_attach('pg-textsearch-registry-walk', 'error');
SELECT bm25_cache_evict_largest('interrupt_cleanup_idx');
SELECT pg_textsearch_test_interrupt_holdoff_count() AS interrupt_holdoff_count;
SELECT injection_points_detach('pg-textsearch-registry-walk');
SET statement_timeout = '10ms';
SELECT pg_sleep(0.1);
RESET statement_timeout;

SET pg_textsearch.segments_per_level = 64;
CREATE TEMP TABLE interrupt_cleanup_temp (id int, body text);
CREATE INDEX interrupt_cleanup_temp_idx ON interrupt_cleanup_temp
    USING bm25(body)
    WITH (text_config = 'simple', compaction = 'manual');
INSERT INTO interrupt_cleanup_temp VALUES (1, 'first');
SELECT bm25_spill_index('interrupt_cleanup_temp_idx') IS NOT NULL AS spilled;
INSERT INTO interrupt_cleanup_temp VALUES (2, 'second');
SELECT bm25_spill_index('interrupt_cleanup_temp_idx') IS NOT NULL AS spilled;
SET pg_textsearch.segments_per_level = 2;
SELECT injection_points_attach(
    'pg-textsearch-before-compaction-publish', 'error');
SELECT bm25_compact_step('interrupt_cleanup_temp_idx'::regclass);
SELECT pg_textsearch_test_interrupt_holdoff_count() AS interrupt_holdoff_count;
SELECT injection_points_detach('pg-textsearch-before-compaction-publish');
SET statement_timeout = '10ms';
SELECT pg_sleep(0.1);
RESET statement_timeout;
DROP TABLE interrupt_cleanup_temp;

DROP TABLE interrupt_cleanup_docs;
RESET enable_seqscan;
RESET pg_textsearch.memtable_pages_threshold;
RESET pg_textsearch.bulk_load_threshold;
RESET pg_textsearch.segments_per_level;
DROP EXTENSION injection_points;
DROP EXTENSION pg_textsearch_test;
DROP EXTENSION pg_textsearch CASCADE;
