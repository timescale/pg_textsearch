-- Single-term BMW: once the top-k heap is full, skip posting blocks whose
-- score can only tie the threshold. Equal scores are unordered, so a tie
-- never evicts and such a block cannot change the result.
--
-- Every document below has the same length and the same term frequency,
-- so every match ties at the top score. Without the skip, LIMIT 10 loads
-- every block of the term's posting list. Any LIMIT rows are a correct
-- answer, so the checks are the row count, distinct ids and one score.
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

SELECT count(*) AS rows, count(DISTINCT id) AS distinct_ids,
       count(DISTINCT score) AS distinct_scores
FROM (
    SELECT id,
           content <@> to_bm25query('alpha', 'bmw_tie_one_idx') AS score
    FROM bmw_tie_one
    ORDER BY content <@> to_bm25query('alpha', 'bmw_tie_one_idx')
    LIMIT 10
) top;

-- A larger LIMIT still returns distinct rows.
SELECT count(*) AS rows, count(DISTINCT id) AS distinct_ids
FROM (
    SELECT id FROM bmw_tie_one
    ORDER BY content <@> to_bm25query('alpha', 'bmw_tie_one_idx')
    LIMIT 20
) top;

RESET pg_textsearch.log_bmw_stats;
SET client_min_messages = warning;
RESET log_statement;

-- ============================================================
-- Several segments, then a memtable on top
-- ============================================================

-- Three segments of 1,000 rows each. Manual compaction keeps them apart.
-- Once the first segment scanned fills the heap, every block of the others
-- only ties the threshold and is skipped.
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

SELECT count(*) AS rows, count(DISTINCT id) AS distinct_ids
FROM (
    SELECT id FROM bmw_tie_multi
    ORDER BY content <@> to_bm25query('alpha', 'bmw_tie_multi_idx')
    LIMIT 10
) top;

SELECT count(*) AS rows, count(DISTINCT id) AS distinct_ids
FROM (
    SELECT id FROM bmw_tie_multi
    ORDER BY content <@> to_bm25query('alpha', 'bmw_tie_multi_idx')
    LIMIT 50
) top;

-- LIMIT 385 is one more than three full blocks, so the heap fills partway
-- into the fourth block of the first segment scanned.
SELECT count(*) AS rows, count(DISTINCT id) AS distinct_ids
FROM (
    SELECT id FROM bmw_tie_multi
    ORDER BY content <@> to_bm25query('alpha', 'bmw_tie_multi_idx')
    LIMIT 385
) top;

RESET pg_textsearch.log_bmw_stats;
SET client_min_messages = warning;
RESET log_statement;

-- Unspilled rows stay in the memtable. Memtable entries fill the heap
-- first, so every segment block is skipped.
INSERT INTO bmw_tie_multi
SELECT i, 'alpha bravo charlie' FROM generate_series(3001, 3020) i;

SET log_statement = none;
SET client_min_messages = log;
SET pg_textsearch.log_bmw_stats = on;

SELECT count(*) AS rows, count(DISTINCT id) AS distinct_ids
FROM (
    SELECT id FROM bmw_tie_multi
    ORDER BY content <@> to_bm25query('alpha', 'bmw_tie_multi_idx')
    LIMIT 10
) top;

RESET pg_textsearch.log_bmw_stats;
SET client_min_messages = warning;
RESET log_statement;

-- ============================================================
-- A tie-break column gives stable pages
-- ============================================================

-- Tied rows come out in no particular order, so an application that pages
-- through them adds a unique column to ORDER BY. The sort above the scan
-- reads each tied group whole, so every page must be exact. 3,000 tied
-- rows span two segments and the memtable and outnumber the scan's first
-- batch, so the scan re-drives with larger batches. 30 higher-scoring
-- rows, also spread across the sources, sort first.
CREATE TABLE bmw_tie_page (id int PRIMARY KEY, content text);
CREATE INDEX bmw_tie_page_idx ON bmw_tie_page USING bm25 (content)
    WITH (text_config = 'simple', compaction = 'manual');
INSERT INTO bmw_tie_page
SELECT i, 'alpha bravo charlie' FROM generate_series(1, 1000) i;
INSERT INTO bmw_tie_page
SELECT i, 'alpha alpha bravo' FROM generate_series(5001, 5010) i;
SELECT bm25_spill_index('bmw_tie_page_idx') > 0 AS spilled;
INSERT INTO bmw_tie_page
SELECT i, 'alpha bravo charlie' FROM generate_series(1001, 2000) i;
INSERT INTO bmw_tie_page
SELECT i, 'alpha alpha bravo' FROM generate_series(5011, 5020) i;
SELECT bm25_spill_index('bmw_tie_page_idx') > 0 AS spilled;
INSERT INTO bmw_tie_page
SELECT i, 'alpha bravo charlie' FROM generate_series(2001, 3000) i;
INSERT INTO bmw_tie_page
SELECT i, 'alpha alpha bravo' FROM generate_series(5021, 5030) i;
SELECT bm25_level_counts('bmw_tie_page_idx'::regclass);

-- The expected order: higher score first, then id.
CREATE TEMP TABLE bmw_tie_page_truth AS
SELECT id, row_number() OVER (ORDER BY id > 5000 DESC, id) AS ord
FROM bmw_tie_page;

EXPLAIN (COSTS OFF)
SELECT id FROM bmw_tie_page
ORDER BY content <@> to_bm25query('alpha', 'bmw_tie_page_idx'), id
LIMIT 20;

-- Each page must match the expected order exactly.
SELECT 'page 1-20' AS page,
       (SELECT array_agg(id) FROM (
            SELECT id FROM bmw_tie_page
            ORDER BY content <@> to_bm25query('alpha', 'bmw_tie_page_idx'),
                     id
            LIMIT 20) s)
     = (SELECT array_agg(id ORDER BY ord) FROM bmw_tie_page_truth
        WHERE ord BETWEEN 1 AND 20) AS exact;
SELECT 'page 21-70' AS page,
       (SELECT array_agg(id) FROM (
            SELECT id FROM bmw_tie_page
            ORDER BY content <@> to_bm25query('alpha', 'bmw_tie_page_idx'),
                     id
            LIMIT 50 OFFSET 20) s)
     = (SELECT array_agg(id ORDER BY ord) FROM bmw_tie_page_truth
        WHERE ord BETWEEN 21 AND 70) AS exact;
SELECT 'page 1501-1520' AS page,
       (SELECT array_agg(id) FROM (
            SELECT id FROM bmw_tie_page
            ORDER BY content <@> to_bm25query('alpha', 'bmw_tie_page_idx'),
                     id
            LIMIT 20 OFFSET 1500) s)
     = (SELECT array_agg(id ORDER BY ord) FROM bmw_tie_page_truth
        WHERE ord BETWEEN 1501 AND 1520) AS exact;
SELECT 'page 2991-3030' AS page,
       (SELECT array_agg(id) FROM (
            SELECT id FROM bmw_tie_page
            ORDER BY content <@> to_bm25query('alpha', 'bmw_tie_page_idx'),
                     id
            LIMIT 100 OFFSET 2990) s)
     = (SELECT array_agg(id ORDER BY ord) FROM bmw_tie_page_truth
        WHERE ord BETWEEN 2991 AND 3030) AS exact;

-- ============================================================
-- Equal documents score equally under multi-term WAND
-- ============================================================
-- Every seventh document holds the same six terms; the rest hold varying
-- subsets, so the WAND cursors sort into a different pivot order at each
-- twin. A score summed in pivot order rounds differently per twin, and
-- twins that tie under standalone scoring would not tie in the index, so
-- a unique ORDER BY tie-break could not order them.
CREATE TABLE bmw_tie_twins (id int PRIMARY KEY, content text);
CREATE INDEX bmw_tie_twins_idx ON bmw_tie_twins USING bm25 (content)
    WITH (text_config = 'english');
INSERT INTO bmw_tie_twins
SELECT i, CASE WHEN i % 7 = 0
               THEN 'alpha beta gamma delta epsilon zeta'
          ELSE concat_ws(' ',
               CASE WHEN i % 2 = 0 THEN 'alpha' END,
               CASE WHEN i % 3 = 0 THEN 'beta' END,
               CASE WHEN i % 5 = 0 THEN 'gamma' END,
               CASE WHEN i % 11 = 0 THEN 'delta' END,
               CASE WHEN i % 13 = 0 THEN 'epsilon' END,
               CASE WHEN i % 17 = 0 THEN 'zeta' END,
               'filler', 'word' || (i % 50)) END
FROM generate_series(1, 5000) i;

-- Memtable, then one segment.
SELECT count(*) AS twins, count(DISTINCT score) AS distinct_scores
FROM (SELECT id, content <@> to_bm25query(
                 'alpha beta gamma delta epsilon zeta', 'bmw_tie_twins_idx')
                 AS score
      FROM bmw_tie_twins
      ORDER BY content <@> to_bm25query(
                   'alpha beta gamma delta epsilon zeta', 'bmw_tie_twins_idx')
      LIMIT 1000) s
WHERE id % 7 = 0;
SELECT bm25_spill_index('bmw_tie_twins_idx') > 0 AS spilled;
SELECT count(*) AS twins, count(DISTINCT score) AS distinct_scores
FROM (SELECT id, content <@> to_bm25query(
                 'alpha beta gamma delta epsilon zeta', 'bmw_tie_twins_idx')
                 AS score
      FROM bmw_tie_twins
      ORDER BY content <@> to_bm25query(
                   'alpha beta gamma delta epsilon zeta', 'bmw_tie_twins_idx')
      LIMIT 1000) s
WHERE id % 7 = 0;

DROP TABLE bmw_tie_twins;
DROP TABLE bmw_tie_page_truth;
DROP TABLE bmw_tie_page;
DROP TABLE bmw_tie_one;
DROP TABLE bmw_tie_multi;
DROP EXTENSION pg_textsearch CASCADE;
