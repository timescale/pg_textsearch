-- Test case: segment_integrity
-- Verifies that segment operations preserve exact document scores.
--
-- Key insight: BM25 scores legitimately change when documents are added
-- (IDF and avgdl change). This test captures scores IMMEDIATELY before
-- an operation and verifies they are IDENTICAL after. This catches:
-- - Data loss during spill/merge
-- - Corruption of posting lists
-- - Document length encoding errors
-- - Term frequency encoding errors

CREATE EXTENSION IF NOT EXISTS pg_textsearch;

SET pg_textsearch.log_scores = false;
SET enable_seqscan = off;

-- Create table with enough documents to be meaningful
CREATE TABLE integrity_test (
    id SERIAL PRIMARY KEY,
    content TEXT
);

CREATE INDEX integrity_test_idx ON integrity_test USING bm25(content)
  WITH (text_config='english', k1=1.2, b=0.75);

-- Insert a variety of documents with different term frequencies and lengths
INSERT INTO integrity_test (content) VALUES
    ('hello world'),
    ('hello hello world'),
    ('hello hello hello world world'),
    ('goodbye cruel world'),
    ('goodbye goodbye'),
    ('the quick brown fox jumps over the lazy dog'),
    ('fox fox fox hunting'),
    ('lazy dog sleeps'),
    ('world peace and harmony'),
    ('database indexing and search'),
    ('full text search with ranking'),
    ('search search search query'),
    ('query optimization techniques'),
    ('hello world database search'),
    ('unique document here'),
    ('another unique entry'),
    ('fox and dog are friends'),
    ('peace in the world'),
    ('cruel cruel world'),
    ('harmony and peace forever');

--------------------------------------------------------------------------------
-- Test 1: Spill integrity (memtable -> segment)
--------------------------------------------------------------------------------

-- Capture scores IMMEDIATELY before spill
CREATE TEMP TABLE pre_spill_scores AS
SELECT
    id,
    content,
    query,
    score
FROM (
    SELECT id, content, 'hello'::text AS query,
           (content <@> to_bm25query('hello', 'integrity_test_idx'))::numeric AS score
    FROM integrity_test
    UNION ALL
    SELECT id, content, 'world'::text,
           (content <@> to_bm25query('world', 'integrity_test_idx'))::numeric
    FROM integrity_test
    UNION ALL
    SELECT id, content, 'fox'::text,
           (content <@> to_bm25query('fox', 'integrity_test_idx'))::numeric
    FROM integrity_test
    UNION ALL
    SELECT id, content, 'search'::text,
           (content <@> to_bm25query('search', 'integrity_test_idx'))::numeric
    FROM integrity_test
    UNION ALL
    SELECT id, content, 'hello world'::text,
           (content <@> to_bm25query('hello world', 'integrity_test_idx'))::numeric
    FROM integrity_test
    UNION ALL
    SELECT id, content, 'peace harmony'::text,
           (content <@> to_bm25query('peace harmony', 'integrity_test_idx'))::numeric
    FROM integrity_test
) sub;

SELECT 'Test 1: Spill integrity' AS test,
       COUNT(DISTINCT id) AS docs,
       COUNT(DISTINCT query) AS queries
FROM pre_spill_scores;

-- Spill to segment
SELECT bm25_spill_index('integrity_test_idx') IS NOT NULL AS spill_ok;

-- Verify ALL scores match after spill
SELECT
    CASE
        WHEN COUNT(*) = (SELECT COUNT(*) FROM pre_spill_scores)
        THEN 'PASS'
        ELSE 'FAIL'
    END AS spill_integrity,
    COUNT(*) AS matching,
    (SELECT COUNT(*) FROM pre_spill_scores) AS expected
FROM pre_spill_scores p
WHERE ABS(p.score -
          (p.content <@> to_bm25query(p.query, 'integrity_test_idx'))::numeric)
      <= 0.0001;

-- Show any mismatches (should be empty)
SELECT 'Spill mismatches:' AS label;
SELECT p.id, p.query,
       ROUND(p.score, 6) AS before,
       ROUND((p.content <@> to_bm25query(p.query, 'integrity_test_idx'))::numeric, 6)
           AS after
FROM pre_spill_scores p
WHERE ABS(p.score -
          (p.content <@> to_bm25query(p.query, 'integrity_test_idx'))::numeric)
      > 0.0001
LIMIT 5;

DROP TABLE pre_spill_scores;

--------------------------------------------------------------------------------
-- Test 2: Second spill integrity (add docs, then spill again)
--------------------------------------------------------------------------------

-- Add more documents
INSERT INTO integrity_test (content) VALUES
    ('new document after first spill'),
    ('hello from the other side'),
    ('world domination plans'),
    ('search and rescue mission'),
    ('fox news network');

-- Capture scores IMMEDIATELY before second spill
CREATE TEMP TABLE pre_spill2_scores AS
SELECT
    id,
    content,
    query,
    score
FROM (
    SELECT id, content, 'hello'::text AS query,
           (content <@> to_bm25query('hello', 'integrity_test_idx'))::numeric AS score
    FROM integrity_test
    UNION ALL
    SELECT id, content, 'world'::text,
           (content <@> to_bm25query('world', 'integrity_test_idx'))::numeric
    FROM integrity_test
    UNION ALL
    SELECT id, content, 'search'::text,
           (content <@> to_bm25query('search', 'integrity_test_idx'))::numeric
    FROM integrity_test
) sub;

SELECT 'Test 2: Second spill integrity' AS test,
       COUNT(DISTINCT id) AS docs
FROM pre_spill2_scores;

-- Second spill
SELECT bm25_spill_index('integrity_test_idx') IS NOT NULL AS spill2_ok;

-- Verify scores match
SELECT
    CASE
        WHEN COUNT(*) = (SELECT COUNT(*) FROM pre_spill2_scores)
        THEN 'PASS'
        ELSE 'FAIL'
    END AS spill2_integrity,
    COUNT(*) AS matching,
    (SELECT COUNT(*) FROM pre_spill2_scores) AS expected
FROM pre_spill2_scores p
WHERE ABS(p.score -
          (p.content <@> to_bm25query(p.query, 'integrity_test_idx'))::numeric)
      <= 0.0001;

DROP TABLE pre_spill2_scores;

--------------------------------------------------------------------------------
-- Test 3: Merge integrity
--------------------------------------------------------------------------------

-- Configure for merge (2 segments triggers merge)
SET pg_textsearch.segments_per_level = 2;

-- Add more docs and spill to trigger merge
INSERT INTO integrity_test (content) VALUES
    ('merge test document one'),
    ('merge test hello world'),
    ('merge fox and dog'),
    ('search merge optimization');

-- Capture scores IMMEDIATELY before merge-triggering spill
CREATE TEMP TABLE pre_merge_scores AS
SELECT
    id,
    content,
    query,
    score
FROM (
    SELECT id, content, 'hello'::text AS query,
           (content <@> to_bm25query('hello', 'integrity_test_idx'))::numeric AS score
    FROM integrity_test
    UNION ALL
    SELECT id, content, 'world'::text,
           (content <@> to_bm25query('world', 'integrity_test_idx'))::numeric
    FROM integrity_test
    UNION ALL
    SELECT id, content, 'merge'::text,
           (content <@> to_bm25query('merge', 'integrity_test_idx'))::numeric
    FROM integrity_test
    UNION ALL
    SELECT id, content, 'search'::text,
           (content <@> to_bm25query('search', 'integrity_test_idx'))::numeric
    FROM integrity_test
) sub;

SELECT 'Test 3: Merge integrity' AS test,
       COUNT(DISTINCT id) AS docs
FROM pre_merge_scores;

-- This spill triggers merge
SELECT bm25_spill_index('integrity_test_idx') IS NOT NULL AS merge_spill_ok;

-- Verify all scores match after merge
SELECT
    CASE
        WHEN COUNT(*) = (SELECT COUNT(*) FROM pre_merge_scores)
        THEN 'PASS'
        ELSE 'FAIL'
    END AS merge_integrity,
    COUNT(*) AS matching,
    (SELECT COUNT(*) FROM pre_merge_scores) AS expected
FROM pre_merge_scores p
WHERE ABS(p.score -
          (p.content <@> to_bm25query(p.query, 'integrity_test_idx'))::numeric)
      <= 0.0001;

-- Show any mismatches (should be empty)
SELECT 'Merge mismatches:' AS label;
SELECT p.id, p.query,
       ROUND(p.score, 6) AS before,
       ROUND((p.content <@> to_bm25query(p.query, 'integrity_test_idx'))::numeric, 6)
           AS after
FROM pre_merge_scores p
WHERE ABS(p.score -
          (p.content <@> to_bm25query(p.query, 'integrity_test_idx'))::numeric)
      > 0.0001
LIMIT 5;

DROP TABLE pre_merge_scores;

--------------------------------------------------------------------------------
-- Test 4: Document reachability
-- Verify documents with matching terms are returned by index scan.
-- Note: Documents without any queried terms correctly return score=0
-- and may not appear in ORDER BY results - this is expected behavior.
--------------------------------------------------------------------------------

SELECT 'Test 4: Document reachability' AS test;

-- Test that documents with 'hello' are found when searching for 'hello'
-- Count docs containing 'hello' in table vs docs returned by index
SELECT
    'hello' AS term,
    (SELECT COUNT(*) FROM integrity_test
     WHERE to_tsvector('english', content) @@ to_tsquery('english', 'hello'))
        AS expected,
    (SELECT COUNT(*) FROM (
        SELECT id FROM integrity_test
        ORDER BY content <@> to_bm25query('hello', 'integrity_test_idx')
    ) t) AS found,
    CASE
        WHEN (SELECT COUNT(*) FROM integrity_test
              WHERE to_tsvector('english', content) @@ to_tsquery('english', 'hello'))
           = (SELECT COUNT(*) FROM (
                SELECT id FROM integrity_test
                ORDER BY content <@> to_bm25query('hello', 'integrity_test_idx')
              ) t)
        THEN 'PASS'
        ELSE 'FAIL'
    END AS hello_reachable;

SELECT
    'world' AS term,
    (SELECT COUNT(*) FROM integrity_test
     WHERE to_tsvector('english', content) @@ to_tsquery('english', 'world'))
        AS expected,
    (SELECT COUNT(*) FROM (
        SELECT id FROM integrity_test
        ORDER BY content <@> to_bm25query('world', 'integrity_test_idx')
    ) t) AS found,
    CASE
        WHEN (SELECT COUNT(*) FROM integrity_test
              WHERE to_tsvector('english', content) @@ to_tsquery('english', 'world'))
           = (SELECT COUNT(*) FROM (
                SELECT id FROM integrity_test
                ORDER BY content <@> to_bm25query('world', 'integrity_test_idx')
              ) t)
        THEN 'PASS'
        ELSE 'FAIL'
    END AS world_reachable;

SELECT
    'search' AS term,
    (SELECT COUNT(*) FROM integrity_test
     WHERE to_tsvector('english', content) @@ to_tsquery('english', 'search'))
        AS expected,
    (SELECT COUNT(*) FROM (
        SELECT id FROM integrity_test
        ORDER BY content <@> to_bm25query('search', 'integrity_test_idx')
    ) t) AS found,
    CASE
        WHEN (SELECT COUNT(*) FROM integrity_test
              WHERE to_tsvector('english', content) @@ to_tsquery('english', 'search'))
           = (SELECT COUNT(*) FROM (
                SELECT id FROM integrity_test
                ORDER BY content <@> to_bm25query('search', 'integrity_test_idx')
              ) t)
        THEN 'PASS'
        ELSE 'FAIL'
    END AS search_reachable;

--------------------------------------------------------------------------------
-- Summary
--------------------------------------------------------------------------------

SELECT 'SUMMARY' AS section,
       COUNT(*) AS total_documents
FROM integrity_test;

\set VERBOSITY terse
CREATE FUNCTION bm25_test_segment_format(index_name text, case_name text)
RETURNS text
AS '$libdir/pg_textsearch', 'bm25_test_segment_format'
LANGUAGE C STRICT;
\set VERBOSITY default

\a
\t

SELECT bm25_test_segment_format('legacy_dense_idx', 'legacy_v3_v5_normalization');

\a
\t

DROP FUNCTION bm25_test_segment_format(text, text);

\set VERBOSITY terse
CREATE FUNCTION bm25_test_compaction(case_name text)
RETURNS text
AS '$libdir/pg_textsearch', 'bm25_test_compaction'
LANGUAGE C STRICT;
\set VERBOSITY default

\a
\t

SELECT bm25_test_compaction('legacy_v3_v5_string_overhead');

\a
\t

DROP FUNCTION bm25_test_compaction(text);

--------------------------------------------------------------------------------
-- Test 5: Legacy dense v9 normalization
--------------------------------------------------------------------------------

CREATE TABLE legacy_dense_docs (
    id SERIAL PRIMARY KEY,
    content TEXT
);

INSERT INTO legacy_dense_docs (content)
VALUES ('alpha beta beta');

CREATE INDEX legacy_dense_idx ON legacy_dense_docs USING bm25(content)
  WITH (text_config='english');

\a
\t

SELECT bm25_test_force_legacy_dense_v9('legacy_dense_idx') AS forced_version;

SELECT * FROM bm25_test_metapage_fields('legacy_dense_idx');

-- Diagnostics report the normalized synthetic field zero and say which
-- statistics mode produced it, instead of claiming a configured field.
SELECT bm25_summarize_index('legacy_dense_idx') ~
           'statistics: legacy_dense \(synthetic field 0\)'
       AS legacy_dense_mode_labeled;

SELECT bm25_summarize_index('legacy_dense_idx') ~
           'field 0: type=text analyzer=english populated_docs=1 total_tokens=3'
       AS legacy_dense_field_zero_mirrors_scalars;

INSERT INTO legacy_dense_docs (content)
VALUES ('gamma delta');

SELECT * FROM bm25_test_metapage_fields('legacy_dense_idx');

-- A v9 page resolves its analyzer from the persisted OID, so renaming the
-- configuration the reloption names does not break reads or writes.
CREATE TEXT SEARCH CONFIGURATION legacy_dense_cfg (COPY = english);
CREATE TABLE legacy_rename_docs (id int, content text);
INSERT INTO legacy_rename_docs VALUES (1, 'running dogs');
CREATE INDEX legacy_rename_idx ON legacy_rename_docs USING bm25(content)
  WITH (text_config='public.legacy_dense_cfg');
SELECT bm25_test_force_legacy_dense_v9('legacy_rename_idx') AS forced_version;
ALTER TEXT SEARCH CONFIGURATION legacy_dense_cfg RENAME TO legacy_dense_cfg2;
INSERT INTO legacy_rename_docs VALUES (2, 'running cats');
SELECT 'renamed-v9 ' || string_agg(id::text, ',' ORDER BY id)
FROM (SELECT id FROM legacy_rename_docs
      ORDER BY content <@> to_bm25query('run', 'legacy_rename_idx')
      LIMIT 5) s;
DROP TABLE legacy_rename_docs;
DROP TEXT SEARCH CONFIGURATION legacy_dense_cfg2;

\a
\t

DROP TABLE legacy_dense_docs CASCADE;

--------------------------------------------------------------------------------
-- Test 6: v10 metapage field metadata fails closed
--
-- field_count indexes the fixed-size descriptor/statistics arrays on the
-- metapage, and pd_lower is what GenericXLog replays, so a page whose
-- used area stops short of the v10 struct has a truncated tail.  Both
-- must be rejected by the read path instead of being walked.
--------------------------------------------------------------------------------

CREATE TABLE metapage_corrupt_docs (
    id SERIAL PRIMARY KEY,
    content TEXT
);

INSERT INTO metapage_corrupt_docs (content)
VALUES ('alpha beta'), ('gamma delta');

CREATE INDEX metapage_corrupt_idx
ON metapage_corrupt_docs USING bm25(content)
  WITH (text_config='english');

\set VERBOSITY terse
CREATE FUNCTION bm25_test_metapage_corruption(index_name text, case_name text)
RETURNS text
AS '$libdir/pg_textsearch', 'bm25_test_metapage_corruption'
LANGUAGE C STRICT;
\set VERBOSITY default

\a
\t

-- Baseline reachability before any corruption is written.
SELECT count(*) FROM (
    SELECT id FROM metapage_corrupt_docs
    ORDER BY content <@> to_bm25query('alpha', 'metapage_corrupt_idx')
) t;

SELECT bm25_test_metapage_corruption(
    'metapage_corrupt_idx', 'field_count_zero');
SELECT bm25_test_metapage_corruption(
    'metapage_corrupt_idx', 'field_count_overflow');
SELECT bm25_test_metapage_corruption(
    'metapage_corrupt_idx', 'truncated_fields');

-- The fixture restores the page, so the index still answers queries
-- exactly as it did above and keeps its field metadata.
SELECT count(*) FROM (
    SELECT id FROM metapage_corrupt_docs
    ORDER BY content <@> to_bm25query('alpha', 'metapage_corrupt_idx')
) t;

SELECT field_id || '|' || populated_docs || '|' || total_tokens
FROM bm25_test_metapage_fields('metapage_corrupt_idx');

\a
\t

DROP FUNCTION bm25_test_metapage_corruption(text, text);
DROP TABLE metapage_corrupt_docs CASCADE;

--------------------------------------------------------------------------------
-- Test 7: legacy v9 normalization preserves scores, sign and ordering
--
-- A v9 metapage carries no field metadata; the read path synthesizes a
-- field zero whose counters mirror the scalar corpus totals.  That
-- normalization must not move any score an existing index already
-- produced, must keep the operator's negated-BM25 convention (so
-- PostgreSQL's ascending order is best-first), and must leave the index
-- scan order untouched.
--
-- The standalone (sequential-scan) operator is a deliberate test target
-- here, per the documented exception: it is the code path the field
-- zero statistics feed.
--------------------------------------------------------------------------------

CREATE TABLE legacy_score_docs (id integer PRIMARY KEY, content text);

INSERT INTO legacy_score_docs VALUES
    (1, 'alpha beta gamma'),
    (2, 'alpha alpha delta'),
    (3, 'beta gamma delta epsilon'),
    (4, 'alpha beta');

CREATE INDEX legacy_score_idx ON legacy_score_docs USING bm25(content)
  WITH (text_config='english');

CREATE TEMP TABLE legacy_score_before AS
SELECT id,
       content <@> to_bm25query('alpha beta', 'legacy_score_idx') AS score
FROM legacy_score_docs;

CREATE TEMP TABLE legacy_order_before AS
SELECT id,
       row_number() OVER (
           ORDER BY content <@> to_bm25query('alpha beta',
                                             'legacy_score_idx')) AS rnk
FROM legacy_score_docs;

\a
\t

SELECT bm25_test_force_legacy_dense_v9('legacy_score_idx') AS forced_version;

-- Standalone scores are bit-identical after normalization.
SELECT 'legacy-scores-unchanged ' || bool_and(b.score = a.score)::text
FROM legacy_score_before b
JOIN (SELECT id,
             content <@> to_bm25query('alpha beta',
                                      'legacy_score_idx') AS score
      FROM legacy_score_docs) a USING (id);

-- Matching documents keep a negative score, non-matching ones zero.
SELECT 'legacy-scores-non-positive ' || bool_and(score <= 0)::text
FROM legacy_score_before;

SELECT 'legacy-scores-negative-for-matches ' ||
       bool_and(score < 0)::text
FROM legacy_score_before WHERE id IN (1, 2, 4);

-- Index-scan order is unchanged too.
SELECT 'legacy-order-before ' || string_agg(id::text, ',' ORDER BY rnk)
FROM legacy_order_before;

SELECT 'legacy-order-after ' || string_agg(id::text, ',' ORDER BY rnk)
FROM (SELECT id,
             row_number() OVER (
                 ORDER BY content <@> to_bm25query(
                     'alpha beta', 'legacy_score_idx')) AS rnk
      FROM legacy_score_docs) s;

\a
\t

DROP TABLE legacy_score_before;
DROP TABLE legacy_order_before;
DROP TABLE legacy_score_docs CASCADE;

-- Cleanup
-- Dictionary encoding must not consume the session's temporary-file quota.
SET max_parallel_maintenance_workers = 0;
SET temp_file_limit = '64kB';
CREATE TABLE quota_docs (id integer, content text);
INSERT INTO quota_docs
SELECT i, 'needle lexeme' ||
       translate(md5(i::text), '0123456789', 'ghijklmnop')
FROM generate_series(1, 8000) i;
CREATE INDEX quota_idx ON quota_docs USING bm25(content)
    WITH (text_config = 'simple', compaction = 'manual');
DROP INDEX quota_idx;
TRUNCATE quota_docs;
CREATE INDEX quota_idx ON quota_docs USING bm25(content)
    WITH (text_config = 'simple', compaction = 'manual');
INSERT INTO quota_docs
SELECT i, 'needle lexeme' ||
       translate(md5(i::text), '0123456789', 'ghijklmnop')
FROM generate_series(1, 8000) i;
DO $$
DECLARE
    before_spill text := bm25_summarize_index('quota_idx');
    after_merge text;
BEGIN
    IF regexp_count(before_spill, 'L[0-7] Segment [0-9]+:') <> 1
       OR before_spill !~ 'docs_persisted: [1-9][0-9]*' THEN
        RAISE EXCEPTION 'quota fixture did not auto-spill: %', before_spill;
    END IF;
    PERFORM bm25_spill_index('quota_idx');
    IF regexp_count(bm25_summarize_index('quota_idx'),
                    'L[0-7] Segment [0-9]+:') <> 2 THEN
        RAISE EXCEPTION 'quota fixture needs two merge sources';
    END IF;
    PERFORM bm25_force_merge('quota_idx');
    after_merge := bm25_summarize_index('quota_idx');
    IF regexp_count(after_merge, 'L[0-7] Segment [0-9]+:') <> 1
       OR after_merge !~ 'docs=8000' THEN
        RAISE EXCEPTION 'quota fixture did not merge: %', after_merge;
    END IF;
END
$$;
DROP TABLE quota_docs;
RESET temp_file_limit;
RESET max_parallel_maintenance_workers;
DROP TABLE integrity_test CASCADE;
DROP EXTENSION pg_textsearch CASCADE;
