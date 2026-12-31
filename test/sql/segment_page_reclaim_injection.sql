-- VACUUM reclaims only memtable pages stamped as retired, so a live segment
-- page whose contents resemble a retired memtable header stays in use.
SET client_min_messages = error;
CREATE EXTENSION pg_textsearch;
CREATE EXTENSION pg_textsearch_test;
SET enable_seqscan = off;

CREATE TABLE reclaim_docs (id int, body text);
INSERT INTO reclaim_docs
SELECT g, 'term' || (g % 97) || ' word' || (g % 13) || ' filler' || g
FROM generate_series(1, 4000) g;
CREATE INDEX reclaim_idx ON reclaim_docs USING bm25(body)
    WITH (text_config = 'simple');

SELECT array_agg(id ORDER BY id) AS expected FROM (
    SELECT id FROM reclaim_docs
    ORDER BY body <@> to_bm25query('term7 word3', 'reclaim_idx')) q \gset

SELECT pg_textsearch_test_segment_data_page('reclaim_idx') AS blk \gset
SELECT pg_textsearch_test_swap_page_prefix(
    'reclaim_idx', :blk, pg_textsearch_test_retired_header()) AS saved \gset

VACUUM reclaim_docs;

SELECT pg_textsearch_test_swap_page_prefix('reclaim_idx', :blk, :'saved')
    = pg_textsearch_test_retired_header() AS prefix_unchanged;
SELECT pg_textsearch_test_page_free_space('reclaim_idx', :blk) AS fsm_free;

-- Later writes may allocate from the FSM; the segment must stay intact.
INSERT INTO reclaim_docs
SELECT g, 'other' || g FROM generate_series(4001, 6000) g;
SELECT bm25_spill_index('reclaim_idx') > 0 AS spilled;

SELECT array_agg(id ORDER BY id) = :'expected'::int[] AS same_matches FROM (
    SELECT id FROM reclaim_docs
    ORDER BY body <@> to_bm25query('term7 word3', 'reclaim_idx')) q;

DROP TABLE reclaim_docs;
DROP EXTENSION pg_textsearch_test;
DROP EXTENSION pg_textsearch;
