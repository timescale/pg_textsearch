-- Single-term BMW: skip posting blocks whose score only ties the top-k
-- threshold when every tie in them would lose under heap_beats_root.
--
-- Every document below has the same length and the same term frequency,
-- so every match ties at the top score. Without the skip, LIMIT 10 loads
-- every block of the term's posting list. The ids returned must be the
-- ones the unskipped scan returns: a tie evicts a segment root only with
-- a lower doc_id and never evicts a memtable root.
--
-- pg_textsearch.log_bmw_stats reports how many blocks the scan loaded
-- and skipped.
CREATE EXTENSION IF NOT EXISTS pg_textsearch;

SET enable_seqscan = off;
SET extra_float_digits = -9;

-- ============================================================
-- One segment, built by CREATE INDEX
-- ============================================================

-- 2,000 equal-length matches, 16 blocks of 128 postings.
CREATE TABLE bmw_tie_one (id int PRIMARY KEY, content text);
INSERT INTO bmw_tie_one
SELECT i, 'alpha bravo charlie' FROM generate_series(1, 2000) i;
CREATE INDEX bmw_tie_one_idx ON bmw_tie_one USING bm25 (content)
    WITH (text_config = 'simple');
SELECT bm25_level_counts('bmw_tie_one_idx'::regclass);

SET log_statement = none;
SET client_min_messages = log;
SET pg_textsearch.log_bmw_stats = on;

SELECT array_agg(id ORDER BY ord) AS ids,
       count(DISTINCT score) AS distinct_scores
FROM (
    SELECT id, score, row_number() OVER () AS ord
    FROM (
        SELECT id,
               content <@> to_bm25query('alpha', 'bmw_tie_one_idx') AS score
        FROM bmw_tie_one
        ORDER BY content <@> to_bm25query('alpha', 'bmw_tie_one_idx')
        LIMIT 10
    ) top
) r;

SELECT array_agg(id ORDER BY ord) AS ids
FROM (
    SELECT id, row_number() OVER () AS ord
    FROM (
        SELECT id FROM bmw_tie_one
        ORDER BY content <@> to_bm25query('alpha', 'bmw_tie_one_idx')
        LIMIT 10 OFFSET 10
    ) top
) r;

RESET pg_textsearch.log_bmw_stats;
SET client_min_messages = warning;
RESET log_statement;

-- ============================================================
-- Several segments, then a memtable on top
-- ============================================================

-- Three segments of 1,000 rows each. Manual compaction keeps them apart.
-- A tie between segments compares raw doc_ids, so a later segment can
-- still win a tie against the root; the skip must not drop it. The ids
-- below are the ones an unskipped scan returns for this layout.
CREATE TABLE bmw_tie_multi (id int PRIMARY KEY, content text);
CREATE INDEX bmw_tie_multi_idx ON bmw_tie_multi USING bm25 (content)
    WITH (text_config = 'simple', compaction = 'manual');

INSERT INTO bmw_tie_multi
SELECT i, 'alpha bravo charlie' FROM generate_series(1, 1000) i;
SELECT bm25_spill_index('bmw_tie_multi_idx') > 0 AS spilled;
INSERT INTO bmw_tie_multi
SELECT i, 'alpha bravo charlie' FROM generate_series(1001, 2000) i;
SELECT bm25_spill_index('bmw_tie_multi_idx') > 0 AS spilled;
INSERT INTO bmw_tie_multi
SELECT i, 'alpha bravo charlie' FROM generate_series(2001, 3000) i;
SELECT bm25_spill_index('bmw_tie_multi_idx') > 0 AS spilled;
SELECT bm25_level_counts('bmw_tie_multi_idx'::regclass);

SET log_statement = none;
SET client_min_messages = log;
SET pg_textsearch.log_bmw_stats = on;

SELECT array_agg(id ORDER BY ord) AS ids
FROM (
    SELECT id, row_number() OVER () AS ord
    FROM (
        SELECT id FROM bmw_tie_multi
        ORDER BY content <@> to_bm25query('alpha', 'bmw_tie_multi_idx')
        LIMIT 10
    ) top
) r;

SELECT count(*) AS rows, count(DISTINCT id) AS distinct_ids
FROM (
    SELECT id FROM bmw_tie_multi
    ORDER BY content <@> to_bm25query('alpha', 'bmw_tie_multi_idx')
    LIMIT 50
) top;

-- LIMIT 385 is one more than three full blocks, so the heap ends up holding
-- the first block of each segment and one row of a second block. Later
-- blocks of the last two segments still hold doc_ids below the root's, so
-- they can win the tie and must be read. The digest covers every id in order.
SELECT count(*) AS rows, md5(string_agg(id::text, ',' ORDER BY ord)) AS ids
FROM (
    SELECT id, row_number() OVER () AS ord
    FROM (
        SELECT id FROM bmw_tie_multi
        ORDER BY content <@> to_bm25query('alpha', 'bmw_tie_multi_idx')
        LIMIT 385
    ) top
) r;

-- LIMIT 1: after the first segment the root has doc_id 0, which no tie in
-- a later segment can beat. The skip index shows that before any block of
-- the later segments is scored, so only the first segment's first block is
-- scanned.
SELECT id FROM bmw_tie_multi
ORDER BY content <@> to_bm25query('alpha', 'bmw_tie_multi_idx')
LIMIT 1;

RESET pg_textsearch.log_bmw_stats;
SET client_min_messages = warning;
RESET log_statement;

-- Unspilled rows stay in the memtable. Memtable entries fill the heap
-- first, and a segment tie never evicts a memtable root.
INSERT INTO bmw_tie_multi
SELECT i, 'alpha bravo charlie' FROM generate_series(3001, 3020) i;

SET log_statement = none;
SET client_min_messages = log;
SET pg_textsearch.log_bmw_stats = on;

SELECT array_agg(id ORDER BY ord) AS ids
FROM (
    SELECT id, row_number() OVER () AS ord
    FROM (
        SELECT id FROM bmw_tie_multi
        ORDER BY content <@> to_bm25query('alpha', 'bmw_tie_multi_idx')
        LIMIT 10
    ) top
) r;

RESET pg_textsearch.log_bmw_stats;
SET client_min_messages = warning;
RESET log_statement;

-- ============================================================
-- Two segments whose rows interleave in the heap
-- ============================================================

-- The first segment's rows are deleted in alternating runs of 100 and
-- vacuumed, so the second segment's rows refill the freed space and share
-- heap pages with the first segment's survivors. Each segment numbers its
-- own documents from 0, so heap order and doc_id order disagree across
-- segments. The lowest rows of both segments survive, so each segment has
-- rows that can win. The ids below are the ones an unskipped scan returns.
CREATE TEMP TABLE bmw_tie_interleaved (id int PRIMARY KEY, content text);
CREATE INDEX bmw_tie_interleaved_idx ON bmw_tie_interleaved
    USING bm25 (content) WITH (text_config = 'simple', compaction = 'manual');

INSERT INTO bmw_tie_interleaved
SELECT i, 'alpha bravo charlie' FROM generate_series(1, 2000) i;
SELECT bm25_spill_index('bmw_tie_interleaved_idx') > 0 AS spilled;
DELETE FROM bmw_tie_interleaved WHERE (id / 100) % 2 = 1;
VACUUM bmw_tie_interleaved;
INSERT INTO bmw_tie_interleaved
SELECT i, 'alpha bravo charlie' FROM generate_series(2001, 3000) i;
SELECT bm25_spill_index('bmw_tie_interleaved_idx') > 0 AS spilled;
SELECT bm25_level_counts('bmw_tie_interleaved_idx'::regclass);

-- Heap pages that hold rows of both segments.
SELECT count(*) > 0 AS interleaved
FROM (
    SELECT (ctid::text::point)[0] AS page
    FROM bmw_tie_interleaved
    GROUP BY 1
    HAVING bool_or(id <= 2000) AND bool_or(id > 2000)
) p;

SET log_statement = none;
SET client_min_messages = log;
SET pg_textsearch.log_bmw_stats = on;

SELECT array_agg(id ORDER BY ord) AS ids
FROM (
    SELECT id, row_number() OVER () AS ord
    FROM (
        SELECT id FROM bmw_tie_interleaved
        ORDER BY content <@> to_bm25query('alpha', 'bmw_tie_interleaved_idx')
        LIMIT 10
    ) top
) r;

SELECT count(*) AS rows, count(DISTINCT id) AS distinct_ids
FROM (
    SELECT id FROM bmw_tie_interleaved
    ORDER BY content <@> to_bm25query('alpha', 'bmw_tie_interleaved_idx')
    LIMIT 50
) top;

RESET pg_textsearch.log_bmw_stats;
SET client_min_messages = warning;
RESET log_statement;

DROP TABLE bmw_tie_one;
DROP TABLE bmw_tie_multi;
DROP TABLE bmw_tie_interleaved;
DROP EXTENSION pg_textsearch CASCADE;
