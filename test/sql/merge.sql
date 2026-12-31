-- Test case: merge
-- Tests segment merge functionality and queries across multiple segment levels.
--
-- This test exercises:
-- 1. Multiple L0 segments
-- 2. L0 -> L1 merge triggered by segments_per_level = 2
-- 3. Queries across multiple segment levels (L0, L1)

CREATE EXTENSION IF NOT EXISTS pg_textsearch;

\set ECHO none
\i test/sql/validation.sql
\set ECHO all

SET pg_textsearch.log_scores = false;
SET enable_seqscan = off;

-- Enable merge: 2 segments per level triggers L0->L1 merge on 2nd spill
SET pg_textsearch.segments_per_level = 2;

-- Create table and index
CREATE TABLE merge_test (
    id SERIAL PRIMARY KEY,
    content TEXT
);

CREATE INDEX merge_test_idx ON merge_test USING bm25(content)
  WITH (text_config='english', k1=1.2, b=0.75);

--------------------------------------------------------------------------------
-- Phase 1: First batch - will become first L0 segment after spill
--------------------------------------------------------------------------------

INSERT INTO merge_test (content) VALUES ('hello world database');
INSERT INTO merge_test (content) VALUES ('goodbye cruel world');
INSERT INTO merge_test (content) VALUES ('hello goodbye friend');
INSERT INTO merge_test (content) VALUES ('world peace harmony');

-- Verify data is queryable in memtable
SELECT 'Phase 1: memtable only' AS phase;
SELECT COUNT(*) AS count_before_spill FROM (
    SELECT id FROM merge_test
    ORDER BY content <@> to_bm25query('hello', 'merge_test_idx')
    LIMIT 100
) t;

-- First spill creates segment 1 in L0
SELECT bm25_spill_index('merge_test_idx') IS NOT NULL AS first_spill;

-- Verify data is still queryable from L0 segment
SELECT 'Phase 1b: after first spill (1 segment in L0)' AS phase;
SELECT COUNT(*) AS hello_count_after_first_spill FROM (
    SELECT id FROM merge_test
    ORDER BY content <@> to_bm25query('hello', 'merge_test_idx')
    LIMIT 100
) t;

--------------------------------------------------------------------------------
-- Phase 2: Second batch - triggers L0->L1 merge (segments_per_level=2)
--------------------------------------------------------------------------------

INSERT INTO merge_test (content) VALUES ('database indexing query');
INSERT INTO merge_test (content) VALUES ('search engine optimization');
INSERT INTO merge_test (content) VALUES ('database world news');
INSERT INTO merge_test (content) VALUES ('goodbye database friend');

-- Second spill creates segment 2 in L0, which triggers merge to L1
-- After merge: L0 is empty (cleared), L1 has merged segment
-- Note: Run with client_min_messages=debug1 to see merge DEBUG messages
SELECT bm25_spill_index('merge_test_idx') IS NOT NULL AS second_spill;

-- After merge: merged segment in L1, L0 is empty
SELECT 'Phase 2: after second spill + merge (L0 empty, 1 segment in L1)' AS phase;

-- Should find 2 documents with 'hello' (both in L1 merged segment)
SELECT COUNT(*) AS hello_count_after_merge FROM (
    SELECT id FROM merge_test
    ORDER BY content <@> to_bm25query('hello', 'merge_test_idx')
    LIMIT 100
) t;

-- Should find 4 documents with 'database' (all in L1 merged segment)
SELECT COUNT(*) AS database_count_after_merge FROM (
    SELECT id FROM merge_test
    ORDER BY content <@> to_bm25query('database', 'merge_test_idx')
    LIMIT 100
) t;

-- Validate BM25 scoring is correct across L1 data
SELECT validate_bm25_scoring('merge_test', 'content', 'merge_test_idx',
                             'hello', 'english', 1.2, 0.75)
       AS hello_valid_after_merge;
SELECT validate_bm25_scoring('merge_test', 'content', 'merge_test_idx',
                             'database', 'english', 1.2, 0.75)
       AS database_valid_after_merge;
SELECT validate_bm25_scoring('merge_test', 'content', 'merge_test_idx',
                             'world', 'english', 1.2, 0.75)
       AS world_valid_after_merge;

--------------------------------------------------------------------------------
-- Phase 3: Post-merge inserts (new memtable data + 1 L1 segment)
--------------------------------------------------------------------------------

INSERT INTO merge_test (content) VALUES ('hello new insertion');
INSERT INTO merge_test (content) VALUES ('database transaction log');

SELECT 'Phase 3: post-merge inserts (memtable + 1 L1 segment)' AS phase;

-- Should find 3 documents with 'hello' (2 in L1, 1 in memtable)
SELECT COUNT(*) AS hello_count_with_new_inserts FROM (
    SELECT id FROM merge_test
    ORDER BY content <@> to_bm25query('hello', 'merge_test_idx')
    LIMIT 100
) t;

-- Should find 5 documents with 'database' (4 in L1, 1 in memtable)
SELECT COUNT(*) AS database_count_with_new_inserts FROM (
    SELECT id FROM merge_test
    ORDER BY content <@> to_bm25query('database', 'merge_test_idx')
    LIMIT 100
) t;

-- Validate BM25 scoring with mixed sources (memtable + L1 segment)
SELECT validate_bm25_scoring('merge_test', 'content', 'merge_test_idx',
                             'hello', 'english', 1.2, 0.75)
       AS hello_valid_mixed;
SELECT validate_bm25_scoring('merge_test', 'content', 'merge_test_idx',
                             'database', 'english', 1.2, 0.75)
       AS database_valid_mixed;

--------------------------------------------------------------------------------
-- Phase 4: Verify total document count
--------------------------------------------------------------------------------

SELECT 'Phase 4: final verification' AS phase;
SELECT COUNT(*) AS total_documents FROM merge_test;

-- Show final scores for reference
SELECT id, content,
       ROUND((content <@> to_bm25query('database', 'merge_test_idx'))::numeric, 4)
       AS database_score
FROM merge_test
ORDER BY content <@> to_bm25query('database', 'merge_test_idx'), id;


--------------------------------------------------------------------------------
-- Phase 7: Bound ordinary compaction outputs
--------------------------------------------------------------------------------

SET pg_textsearch.segments_per_level = 4;
SET pg_textsearch.max_segment_size = '1MB';

CREATE TABLE merge_bounded (id bigint PRIMARY KEY, content text);
CREATE INDEX merge_bounded_idx ON merge_bounded USING bm25(content)
  WITH (text_config='simple');

DO $$
DECLARE
    batch integer;
BEGIN
    FOR batch IN 0..3 LOOP
        INSERT INTO merge_bounded
        SELECT batch * 2000 + gs,
               'common ' || repeat(md5((batch * 2000 + gs)::text), 4)
        FROM generate_series(1, 2000) gs;
        PERFORM bm25_spill_index('merge_bounded_idx');
    END LOOP;
END
$$;

DO $$
DECLARE
    summary text := bm25_summarize_index('merge_bounded_idx');
BEGIN
    IF regexp_count(summary, 'L1 Segment [0-9]+:') <> 2
       OR summary ~ 'L0 Segment' THEN
        RAISE EXCEPTION 'ordinary bounded compaction layout is wrong: %',
                        summary;
    END IF;
END
$$;

SELECT count(*) = 8000 AS bounded_merge_docs_preserved
FROM (
    SELECT 1 FROM merge_bounded
    ORDER BY content <@> to_bm25query('common', 'merge_bounded_idx')
    LIMIT 8000
) ranked;

RESET pg_textsearch.max_segment_size;
RESET pg_textsearch.segments_per_level;
DROP TABLE merge_bounded CASCADE;

-- A level with no legal count reduction must not starve a higher
-- level that has one.  Explicit spills only, so the layout below is
-- deterministic.
SET pg_textsearch.memtable_pages_threshold = 0;
SET pg_textsearch.bulk_load_threshold = 0;
SET pg_textsearch.max_segment_size = '1MB';
SET pg_textsearch.segments_per_level = 2;

-- Every batch must yield exactly one spill. Autovacuum can spill part of
-- a batch during insertion, leaving a mergeable pair at the head of L0.
CREATE TABLE merge_starve (id bigint PRIMARY KEY, content text)
  WITH (autovacuum_enabled = false);
CREATE INDEX merge_starve_idx ON merge_starve USING bm25(content)
  WITH (text_config='simple', compaction='manual');

DO $$
DECLARE
    batch integer;
BEGIN
    -- Eight pairable segments compact into a four-segment L1 run.
    FOR batch IN 0..7 LOOP
        INSERT INTO merge_starve
        SELECT batch * 2000 + gs,
               'common ' || repeat(md5((batch * 2000 + gs)::text), 4)
        FROM generate_series(1, 2000) gs;
        PERFORM bm25_spill_index('merge_starve_idx');
        IF batch % 2 = 1
           AND NOT bm25_compact_step('merge_starve_idx') THEN
            RAISE EXCEPTION 'failed to construct an L1 segment';
        END IF;
    END LOOP;
    PERFORM set_config('pg_textsearch.segments_per_level', '8', false);
    -- Each of these alone exceeds the budget, so L0 becomes an
    -- uncombinable run while staying below the level threshold.
    FOR batch IN 8..11 LOOP
        INSERT INTO merge_starve
        SELECT batch * 2000 + gs,
               'common ' || repeat(md5((batch * 2000 + gs)::text), 32)
        FROM generate_series(1, 2000) gs;
        PERFORM bm25_spill_index('merge_starve_idx');
    END LOOP;
END
$$;

-- Widening the budget admits all four L1 sources but still cannot admit
-- a pair of L0 sources. Lowering the threshold makes both levels eligible.
SET pg_textsearch.max_segment_size = '4MB';
SET pg_textsearch.segments_per_level = 4;
INSERT INTO merge_starve
SELECT 24000 + gs, 'common ' || repeat(md5((24000 + gs)::text), 32)
FROM generate_series(1, 2000) gs;
SELECT bm25_spill_index('merge_starve_idx') > 0 AS starve_spilled;

DO $$
BEGIN
    IF bm25_level_counts('merge_starve_idx') <>
       ARRAY[5, 4, 0, 0, 0, 0, 0, 0] THEN
        RAISE EXCEPTION 'unexpected starvation test setup: %',
                        bm25_summarize_index('merge_starve_idx');
    END IF;
    IF NOT bm25_compact_step('merge_starve_idx') THEN
        RAISE EXCEPTION 'higher-level compaction did not run';
    END IF;
    IF bm25_level_counts('merge_starve_idx') <>
       ARRAY[5, 1, 0, 0, 0, 0, 0, 0] THEN
        RAISE EXCEPTION 'uncombinable L0 starved a compactable L1: %',
                        bm25_summarize_index('merge_starve_idx');
    END IF;
END
$$;

SELECT count(*) = 26000 AS starve_docs_preserved
FROM (
    SELECT 1 FROM merge_starve
    ORDER BY content <@> to_bm25query('common', 'merge_starve_idx')
    LIMIT 26000
) ranked;

RESET pg_textsearch.max_segment_size;
RESET pg_textsearch.segments_per_level;
RESET pg_textsearch.bulk_load_threshold;
RESET pg_textsearch.memtable_pages_threshold;
DROP TABLE merge_starve CASCADE;

-- A merge that drops deleted documents subtracts their exact lengths.
-- Their fieldnorms round lengths above 40 tokens down, and subtracting
-- those left the rest in total_len after every such merge (#683).
SET pg_textsearch.segments_per_level = 64;

CREATE TABLE merge_dead_len (id integer PRIMARY KEY, content text)
  WITH (autovacuum_enabled = false);
CREATE INDEX merge_dead_len_idx ON merge_dead_len USING bm25(content)
  WITH (text_config='simple');

-- Document i has 41 + 2 * i tokens, a length no fieldnorm holds exactly.
INSERT INTO merge_dead_len
SELECT i, repeat('alpha ', 20 + i) || repeat('beta ', 21 + i)
FROM generate_series(1, 10) i;
SELECT bm25_spill_index('merge_dead_len_idx') > 0 AS dead_len_first_spill;
INSERT INTO merge_dead_len
SELECT i, repeat('alpha ', 20 + i) || repeat('beta ', 21 + i)
FROM generate_series(11, 20) i;
SELECT bm25_spill_index('merge_dead_len_idx') > 0 AS dead_len_second_spill;

BEGIN;
DELETE FROM merge_dead_len WHERE id % 2 = 0;
SELECT set_config('merge.deleting_xid', pg_current_xact_id()::text, false)
       IS NOT NULL AS recorded;
COMMIT;

-- VACUUM keeps the deleted rows while another backend in this database,
-- such as an autovacuum worker running ANALYZE, can still see them.  Wait
-- until no other backend's xmin or running XID precedes the DELETE.
DO $$
DECLARE
    deleting xid := current_setting('merge.deleting_xid')::xid8::xid;
    deadline timestamptz := clock_timestamp() + interval '60 seconds';
BEGIN
    LOOP
        PERFORM pg_stat_clear_snapshot();
        EXIT WHEN NOT EXISTS (
            SELECT 1
            FROM pg_stat_activity
            WHERE datname = current_database()
              AND pid <> pg_backend_pid()
              AND (age(backend_xmin) >= age(deleting) OR
                   age(backend_xid) >= age(deleting))
        );
        IF clock_timestamp() >= deadline THEN
            RAISE EXCEPTION 'timed out waiting for older snapshots';
        END IF;
        PERFORM pg_sleep(0.05);
    END LOOP;
END
$$;
VACUUM merge_dead_len;
SELECT bm25_force_merge('merge_dead_len_idx');

DO $$
DECLARE
    dump text := bm25_dump_index('merge_dead_len_idx')::text;
    live_len bigint := (SELECT sum(41 + 2 * id) FROM merge_dead_len);
BEGIN
    IF dump !~ E'total_docs: 10\n' THEN
        RAISE EXCEPTION 'force merge kept the deleted documents: %', dump;
    END IF;
    IF dump !~ (E'total_len: ' || live_len || E'\n') THEN
        RAISE EXCEPTION 'total_len is %, the live documents have % tokens',
                        substring(dump FROM 'total_len: ([0-9]+)'), live_len;
    END IF;
END
$$;

RESET pg_textsearch.segments_per_level;
DROP TABLE merge_dead_len CASCADE;

-- Cleanup
DROP TABLE merge_test CASCADE;
DROP EXTENSION pg_textsearch CASCADE;
