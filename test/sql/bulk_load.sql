-- Test bulk load spill threshold
-- Exercises state.c bulk_load_spill_check path

CREATE EXTENSION IF NOT EXISTS pg_textsearch;

-- Set a very low bulk load threshold to trigger automatic spill
SET pg_textsearch.bulk_load_threshold = 100;

-- Create table and index
CREATE TABLE bulk_load_test (id serial PRIMARY KEY, content text);
CREATE INDEX bulk_load_idx ON bulk_load_test USING bm25(content)
    WITH (text_config='english');

-- Insert enough distinct terms in one transaction to exceed threshold
-- With threshold=100, this should trigger auto-spill at commit
BEGIN;
INSERT INTO bulk_load_test (content)
SELECT 'uniqueterm' || i || ' extra words for length variation'
FROM generate_series(1, 200) AS i;
COMMIT;

-- Verify the data is searchable (spill should have happened)
SELECT count(*) FROM (
    SELECT 1 FROM bulk_load_test
    ORDER BY content <@> to_bm25query('uniqueterm1', 'bulk_load_idx')
) sub;

-- Check index summary shows segment data
SELECT bm25_summarize_index('bulk_load_idx') IS NOT NULL AS has_summary;

-- =============================================================================
-- Test 2: Double bulk load spill with pre-existing L0 segment
-- Exercises state.c segment chain linking in tp_bulk_load_spill_check
-- =============================================================================

-- First, create a segment by spilling the existing memtable
SELECT bm25_spill_index('bulk_load_idx');

-- Now insert more data in a single transaction with low threshold
-- This triggers bulk_load_spill_check with a pre-existing L0 chain
BEGIN;
INSERT INTO bulk_load_test (content)
SELECT 'secondbatch' || i || ' more content for spill'
FROM generate_series(1, 200) AS i;
COMMIT;

-- Verify both batches are searchable
SELECT count(*) FROM (
    SELECT 1 FROM bulk_load_test
    ORDER BY content <@> to_bm25query('uniqueterm1', 'bulk_load_idx')
) sub;

SELECT count(*) FROM (
    SELECT 1 FROM bulk_load_test
    ORDER BY content <@> to_bm25query('secondbatch1', 'bulk_load_idx')
) sub;

-- Reset threshold
SET pg_textsearch.bulk_load_threshold = 100000;

-- ============================================================================
-- Test 3: Serial multi-field build flushes with low maintenance_work_mem
-- ============================================================================

CREATE TABLE bulk_multi_build (
    id integer PRIMARY KEY,
    title text,
    body text
);

INSERT INTO bulk_multi_build
SELECT gs,
       format('title%s alpha beta', gs),
       format('body%s gamma delta', gs)
FROM generate_series(1, 1500) AS gs;

SET maintenance_work_mem = '64kB';
SET pg_textsearch.segments_per_level = 2;

-- compaction = 'off': multi-field CREATE INDEX now compacts inline just
-- like single-field, so segments would merge away the very L0 buildup
-- this test wants to observe.  Disable it here to isolate the flush
-- behavior under memory pressure from compaction.
CREATE INDEX bulk_multi_build_idx ON bulk_multi_build USING bm25 (
    title text_bm25_ops (text_config='simple'),
    body  text_bm25_ops (text_config='simple')
) WITH (text_config='simple', compaction = 'off');

RESET maintenance_work_mem;
RESET pg_textsearch.segments_per_level;

\a
\t

SELECT (bm25_level_counts('bulk_multi_build_idx'::regclass))[1] >= 2
       AS multi_field_serial_build_reached_l0_threshold;

SELECT bm25_dump_index('bulk_multi_build_idx') ~ E'total_docs: 1500\\y'
       AS multi_field_serial_build_preserves_documents;

SELECT * FROM bm25_test_metapage_fields('bulk_multi_build_idx');

-- ============================================================================
-- Test 3b: Serial multi-field build compacts inline
-- ============================================================================
-- Same table and memory pressure, but with the default (inline) compaction
-- policy: CREATE INDEX must converge the flushed L0 segments instead of
-- leaving the debt asserted above.  A restored `field_count == 1` gate in
-- the serial build path would reproduce the >= 2 L0 layout here.

SET maintenance_work_mem = '64kB';
SET pg_textsearch.segments_per_level = 2;

CREATE INDEX bulk_multi_compact_idx ON bulk_multi_build USING bm25 (
    title text_bm25_ops (text_config='simple'),
    body  text_bm25_ops (text_config='simple')
) WITH (text_config='simple');

RESET maintenance_work_mem;
RESET pg_textsearch.segments_per_level;

SELECT bm25_level_counts('bulk_multi_compact_idx'::regclass)
       AS multi_field_serial_build_inline_levels;

SELECT (bm25_level_counts('bulk_multi_compact_idx'::regclass))[1] < 2
       AS multi_field_serial_build_compacts_inline;

SELECT bm25_dump_index('bulk_multi_compact_idx') ~ E'total_docs: 1500\\y'
       AS multi_field_inline_compaction_preserves_documents;

\a
\t

-- Clean up
DROP TABLE bulk_load_test;
DROP TABLE bulk_multi_build;
DROP EXTENSION pg_textsearch CASCADE;
