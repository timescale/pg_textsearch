CREATE EXTENSION IF NOT EXISTS pg_textsearch;

\set VERBOSITY terse
CREATE FUNCTION bm25_test_segment_format(index_name text, case_name text)
RETURNS text
AS '$libdir/pg_textsearch', 'bm25_test_segment_format'
LANGUAGE C STRICT;
\set VERBOSITY default

CREATE TABLE mf_docs(
    id integer PRIMARY KEY,
    title text,
    body text,
    tags text[]
);

CREATE INDEX mf_docs_idx ON mf_docs USING bm25 (
    title text_bm25_ops (text_config = 'english'),
    body  text_bm25_ops (text_config = 'simple'),
    tags  text_array_bm25_ops
) WITH (text_config = 'english');

CREATE INDEX mf_duplicate_idx ON mf_docs USING bm25 (
    title text_bm25_ops (text_config = 'english'),
    title text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'english');

\a
\t

SELECT i.indexrelid::regclass || '|' ||
       i.indnkeyatts || '|' ||
       i.indkey::text AS index_layout
FROM pg_index AS i
WHERE i.indexrelid IN ('mf_docs_idx'::regclass, 'mf_duplicate_idx'::regclass)
ORDER BY 1;

SELECT a.attrelid::regclass || '|' ||
       a.attnum || '|' ||
       pg_get_indexdef(a.attrelid, a.attnum, false) AS column_def
FROM pg_attribute AS a
WHERE a.attrelid IN ('mf_docs_idx'::regclass, 'mf_duplicate_idx'::regclass)
  AND a.attnum > 0
  AND NOT a.attisdropped
ORDER BY a.attrelid::regclass::text, a.attnum;

SELECT * FROM bm25_test_metapage_fields('mf_docs_idx');

SELECT * FROM bm25_test_metapage_fields('mf_duplicate_idx');

\a
\t

CREATE TABLE mf_params_docs(
    id integer PRIMARY KEY,
    body text
);

CREATE INDEX mf_params_idx ON mf_params_docs USING bm25 (body)
WITH (text_config = 'english', k1 = 2.5, b = 0.3);

\a
\t

SELECT substring(
           bm25_summarize_index('mf_params_idx')
           from E'k1: ([0-9.]+)') || '|' ||
       substring(
           bm25_summarize_index('mf_params_idx')
           from E'b: ([0-9.]+)') AS empty_params;

\a
\t

CREATE TABLE mf_populated_docs(
    id integer PRIMARY KEY,
    title text,
    body text,
    tags text[]
);

INSERT INTO mf_populated_docs VALUES
    (1, 'Running', 'running', ARRAY['running']),
    (2, '', 'second field only', NULL),
    (3, 'the and', NULL, ARRAY[]::text[]),
    (4, NULL, NULL, NULL);

CREATE INDEX mf_populated_idx ON mf_populated_docs USING bm25 (
    title text_bm25_ops (text_config = 'english'),
    body  text_bm25_ops (text_config = 'simple'),
    tags  text_array_bm25_ops
) WITH (text_config = 'english', compaction = 'off');

\a
\t

SELECT bm25_dump_index('mf_populated_idx') ~ E'total_docs: 4\\y' AS build_one_doc_per_row;

SELECT * FROM bm25_test_metapage_fields('mf_populated_idx');

SELECT bm25_dump_index('mf_populated_idx') LIKE
       '%field=0 ''run%' AS title_uses_english_analyzer;
SELECT bm25_dump_index('mf_populated_idx') LIKE
       '%field=1 ''running%' AS body_uses_simple_analyzer;
SELECT bm25_dump_index('mf_populated_idx') LIKE
       '%field=2 ''run%' AS tags_inherit_default_analyzer;

CREATE INDEX mf_duplicate_build_idx ON mf_populated_docs USING bm25 (
    title text_bm25_ops (text_config = 'english'),
    title text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'english', compaction = 'off');

SELECT * FROM bm25_test_metapage_fields('mf_duplicate_build_idx');

SELECT bm25_dump_index('mf_duplicate_build_idx') LIKE
       '%field=0 ''run%' AS duplicate_field_zero_distinct;
SELECT bm25_dump_index('mf_duplicate_build_idx') LIKE
       '%field=1 ''running%' AS duplicate_field_one_distinct;

SELECT bm25_test_segment_format(
           'mf_populated_idx', 'v6_serial_fieldnorms')
       AS serial_build_fieldnorm_matrix;

\a
\t

DROP TABLE mf_populated_docs CASCADE;

CREATE TABLE mf_insert_docs(
    id integer PRIMARY KEY,
    title text,
    body text,
    tags text[]
);

CREATE INDEX mf_insert_idx ON mf_insert_docs USING bm25 (
    title text_bm25_ops (text_config = 'english'),
    body  text_bm25_ops (text_config = 'simple'),
    tags  text_array_bm25_ops
) WITH (text_config = 'english');

INSERT INTO mf_insert_docs VALUES
    (1, 'Insert title', 'Insert body', ARRAY['insert']);

\a
\t

SELECT count(*) AS insert_rows FROM mf_insert_docs;

\a
\t

DROP TABLE mf_insert_docs CASCADE;
DROP TABLE mf_params_docs CASCADE;

\set VERBOSITY terse
CREATE INDEX mf_bad_config_idx ON mf_docs USING bm25 (
    title text_bm25_ops (text_config = 'not_a_configuration')
);
\set VERBOSITY default

CREATE TABLE mf_many_cols(
    id integer PRIMARY KEY,
    c01 text, c02 text, c03 text, c04 text, c05 text, c06 text, c07 text,
    c08 text, c09 text, c10 text, c11 text, c12 text, c13 text, c14 text,
    c15 text, c16 text, c17 text, c18 text, c19 text, c20 text, c21 text,
    c22 text, c23 text, c24 text, c25 text, c26 text, c27 text, c28 text,
    c29 text, c30 text, c31 text, c32 text, c33 text
);

\set VERBOSITY terse
CREATE INDEX mf_too_many_idx ON mf_many_cols USING bm25 (
    c01 text_bm25_ops, c02 text_bm25_ops, c03 text_bm25_ops,
    c04 text_bm25_ops, c05 text_bm25_ops, c06 text_bm25_ops,
    c07 text_bm25_ops, c08 text_bm25_ops, c09 text_bm25_ops,
    c10 text_bm25_ops, c11 text_bm25_ops, c12 text_bm25_ops,
    c13 text_bm25_ops, c14 text_bm25_ops, c15 text_bm25_ops,
    c16 text_bm25_ops, c17 text_bm25_ops, c18 text_bm25_ops,
    c19 text_bm25_ops, c20 text_bm25_ops, c21 text_bm25_ops,
    c22 text_bm25_ops, c23 text_bm25_ops, c24 text_bm25_ops,
    c25 text_bm25_ops, c26 text_bm25_ops, c27 text_bm25_ops,
    c28 text_bm25_ops, c29 text_bm25_ops, c30 text_bm25_ops,
    c31 text_bm25_ops, c32 text_bm25_ops, c33 text_bm25_ops
) WITH (text_config = 'english');
\set VERBOSITY default

\a
\t

SELECT bm25_test_segment_format('mf_docs_idx', 'v6_roundtrip');
-- Two fields and 2050 keys cross the bounded offset windows in both readers.
SELECT bm25_test_segment_format('mf_docs_idx', 'dict_api');
SELECT bm25_test_segment_format('mf_docs_idx', 'dict_codec');
-- Real paged writers: block edges, zero DFs/docs, field boundaries,
-- page-spanning index/data, maximum keys and prefix iterator fallback.
SET pg_textsearch.compress_segments = on;
SELECT bm25_test_segment_format('mf_docs_idx', 'v6_dict_shapes');
SET pg_textsearch.compress_segments = off;
SELECT bm25_test_segment_format('mf_docs_idx', 'v6_dict_shapes');
RESET pg_textsearch.compress_segments;
-- Interleaved shared prefixes must fit the estimator's physical-byte bound.
SET client_min_messages = warning;
SET pg_textsearch.bulk_load_threshold = 0;
SET pg_textsearch.memtable_pages_threshold = 0;
CREATE TABLE mf_dict_bound (title text, body text);
CREATE INDEX mf_dict_bound_idx ON mf_dict_bound USING bm25(title, body)
    WITH (text_config='simple', compaction='manual');
DO $$
BEGIN
    FOR batch IN 0..1 LOOP
        INSERT INTO mf_dict_bound
        SELECT repeat('prefix', 16) || lpad((term * 2 + batch)::text, 6, '0'),
               repeat('prefix', 16) || lpad((term * 2 + 1 - batch)::text, 6, '0')
        FROM generate_series(1, 2000) term;
        PERFORM bm25_spill_index('mf_dict_bound_idx');
    END LOOP;
END
$$;
SELECT bm25_test_segment_format('mf_dict_bound_idx', 'v6_dictionary_merge_bound');
DROP TABLE mf_dict_bound;
RESET pg_textsearch.bulk_load_threshold;
RESET pg_textsearch.memtable_pages_threshold;
RESET client_min_messages;
SELECT bm25_test_segment_format('mf_docs_idx', 'v6_prefix_lookup');
SELECT bm25_test_segment_format('mf_docs_idx', 'v6_corrupt_field_count');
SELECT bm25_test_segment_format('mf_docs_idx', 'v6_corrupt_field_id');
SELECT bm25_test_segment_format('mf_docs_idx', 'v6_corrupt_dict_index');
SELECT bm25_test_segment_format('mf_docs_idx', 'v6_corrupt_skip_base');
SELECT bm25_test_segment_format('mf_docs_idx', 'v6_corrupt_field_stats_extent');
SELECT bm25_test_segment_format('mf_docs_idx', 'v6_corrupt_offsets');
SELECT bm25_test_segment_format('mf_docs_idx', 'v6_corrupt_header_offsets');
SELECT bm25_test_segment_format('mf_docs_idx', 'v6_corrupt_matrix_size');
SELECT bm25_test_segment_format('mf_docs_idx', 'v6_corrupt_string_bounds');
-- A newer header version is rejected by segment open, dump and temp-file open.
SELECT bm25_test_segment_format('mf_docs_idx', 'v6_unknown_version');
-- Sources that disagree on field_count must still be rejected by the merge
-- layer itself, before any output page is written.
SELECT bm25_test_segment_format('mf_docs_idx', 'v6_merge_field_mismatch');

CREATE TABLE mf_compaction_docs (
    id integer PRIMARY KEY,
    body text
);

CREATE INDEX mf_compaction_idx ON mf_compaction_docs
    USING bm25 (body) WITH (text_config = 'english', compaction = 'manual');

SET pg_textsearch.segments_per_level = 64;

INSERT INTO mf_compaction_docs VALUES (1, 'l1 seed alpha');
SELECT bm25_spill_index('mf_compaction_idx') > 0 AS mf_compaction_l0_a;
INSERT INTO mf_compaction_docs VALUES (2, 'l1 seed beta');
SELECT bm25_spill_index('mf_compaction_idx') > 0 AS mf_compaction_l0_b;

SET pg_textsearch.segments_per_level = 2;
SELECT bm25_compact_step('mf_compaction_idx'::regclass)
       AS mf_compaction_first_l1;

SET pg_textsearch.segments_per_level = 64;

INSERT INTO mf_compaction_docs VALUES (3, 'l1 seed gamma');
SELECT bm25_spill_index('mf_compaction_idx') > 0 AS mf_compaction_l0_c;
INSERT INTO mf_compaction_docs VALUES (4, 'l1 seed delta');
SELECT bm25_spill_index('mf_compaction_idx') > 0 AS mf_compaction_l0_d;

SET pg_textsearch.segments_per_level = 2;
SELECT bm25_compact_step('mf_compaction_idx'::regclass)
       AS mf_compaction_second_l1;

SET pg_textsearch.segments_per_level = 64;

INSERT INTO mf_compaction_docs VALUES (5, 'l0 single-field seed');
SELECT bm25_spill_index('mf_compaction_idx') > 0 AS mf_compaction_l0_e;
SELECT bm25_test_segment_format('mf_compaction_idx', 'v6_publish_sample_l0');

SELECT bm25_level_counts('mf_compaction_idx'::regclass) =
           ARRAY[2, 2, 0, 0, 0, 0, 0, 0]
       AS v6_compaction_preflight_setup;

CREATE TEMP TABLE mf_compaction_before AS
SELECT bm25_level_counts('mf_compaction_idx'::regclass) AS counts,
       pg_relation_size('mf_compaction_idx') AS bytes,
       bm25_pending_free_pages('mf_compaction_idx') AS pending_pages;

-- The injected sample segment has field_count=2 while every other segment
-- in this single-field index has field_count=1.  Multi-field compaction is
-- now supported, but sources with mismatched field counts must still be
-- rejected before any batch write touches the relation.
\set VERBOSITY terse
SELECT bm25_force_merge('mf_compaction_idx');
\set VERBOSITY default

SELECT bm25_level_counts('mf_compaction_idx'::regclass) = before.counts
       AS v6_compaction_preflight_keeps_counts,
       pg_relation_size('mf_compaction_idx') = before.bytes
       AS v6_compaction_preflight_writes_no_orphans,
       bm25_pending_free_pages('mf_compaction_idx') = before.pending_pages
       AS v6_compaction_preflight_keeps_pending_free
FROM mf_compaction_before before;

RESET pg_textsearch.segments_per_level;

DROP TABLE mf_compaction_docs CASCADE;

-- Sources that agree with each other on field_count but disagree with the
-- index's own metapage field_count must also be rejected, not silently
-- truncated to the smaller of the two counts.  This index is freshly
-- created and has no real segments of its own; both selected sources
-- agree with each other (field_count=2) while the index metapage says
-- field_count=1.
CREATE TABLE mf_fieldcount_preflight_docs (
    id integer PRIMARY KEY,
    body text
);

CREATE INDEX mf_fieldcount_preflight_idx ON mf_fieldcount_preflight_docs
    USING bm25 (body) WITH (text_config = 'english');

SELECT bm25_test_segment_format(
           'mf_fieldcount_preflight_idx', 'v6_publish_two_field_pair_l0');

SELECT bm25_level_counts('mf_fieldcount_preflight_idx'::regclass) =
           ARRAY[2, 0, 0, 0, 0, 0, 0, 0]
       AS v6_samecount_preflight_setup;

CREATE TEMP TABLE mf_fieldcount_preflight_before AS
SELECT bm25_level_counts('mf_fieldcount_preflight_idx'::regclass) AS counts,
       pg_relation_size('mf_fieldcount_preflight_idx') AS bytes,
       bm25_pending_free_pages('mf_fieldcount_preflight_idx') AS pending_pages;

\set VERBOSITY terse
SELECT bm25_force_merge('mf_fieldcount_preflight_idx');
\set VERBOSITY default

SELECT bm25_level_counts('mf_fieldcount_preflight_idx'::regclass) =
           before.counts
       AS v6_samecount_preflight_keeps_counts,
       pg_relation_size('mf_fieldcount_preflight_idx') = before.bytes
       AS v6_samecount_preflight_writes_no_orphans,
       bm25_pending_free_pages('mf_fieldcount_preflight_idx') =
           before.pending_pages
       AS v6_samecount_preflight_keeps_pending_free
FROM mf_fieldcount_preflight_before before;

DROP TABLE mf_fieldcount_preflight_docs CASCADE;

-- Real multi-field compaction: four L0 segments, each with a lexeme shared
-- across both fields, must merge into a field-aware output segment with
-- correct per-field statistics and unbroken field-zero ranking.
CREATE TABLE mf2_compaction_docs (
    id integer PRIMARY KEY,
    title text,
    body text
);

CREATE INDEX mf2_compaction_idx ON mf2_compaction_docs USING bm25 (
    title text_bm25_ops (text_config = 'simple'),
    body  text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'simple', compaction = 'off');

INSERT INTO mf2_compaction_docs VALUES (1, 'shared alpha', 'shared uno');
SELECT bm25_spill_index('mf2_compaction_idx') > 0 AS mf2_compaction_l0_a;
INSERT INTO mf2_compaction_docs VALUES (2, 'shared beta', 'shared dos');
SELECT bm25_spill_index('mf2_compaction_idx') > 0 AS mf2_compaction_l0_b;
INSERT INTO mf2_compaction_docs VALUES (3, 'shared gamma', 'shared tres');
SELECT bm25_spill_index('mf2_compaction_idx') > 0 AS mf2_compaction_l0_c;
INSERT INTO mf2_compaction_docs VALUES (4, 'shared delta', 'shared cuatro');
SELECT bm25_spill_index('mf2_compaction_idx') > 0 AS mf2_compaction_l0_d;

SELECT bm25_level_counts('mf2_compaction_idx'::regclass) =
           ARRAY[4, 0, 0, 0, 0, 0, 0, 0]
       AS mf2_compaction_l0_setup;

SET pg_textsearch.segments_per_level = 2;
SELECT bm25_compact('mf2_compaction_idx'::regclass);

SELECT bm25_level_counts('mf2_compaction_idx'::regclass) =
           ARRAY[0, 1, 0, 0, 0, 0, 0, 0]
       AS mf2_compaction_merged_to_l1;

SELECT field_id, populated_docs, total_tokens
FROM bm25_test_metapage_fields('mf2_compaction_idx')
ORDER BY field_id;

-- Ranked scores cannot show that the merge preserved (field_id, lexeme)
-- identity on their own.  Assert it against the storage dump instead: the
-- body-only lexeme must stay on field 1 and never appear under field 0,
-- while 'shared' must remain indexed once per field.
SELECT bm25_dump_index('mf2_compaction_idx') LIKE '%field=1 ''uno %'
       AS mf2_body_term_stays_field_one;

SELECT bm25_dump_index('mf2_compaction_idx') NOT LIKE '%field=0 ''uno %'
       AS mf2_body_term_absent_from_field_zero;

SELECT bm25_dump_index('mf2_compaction_idx') LIKE '%field=0 ''shared %'
   AND bm25_dump_index('mf2_compaction_idx') LIKE '%field=1 ''shared %'
       AS mf2_shared_term_indexed_once_per_field;

-- Merged segment-level field statistics (independent of the metapage
-- counters) prove the output segment itself is field-aware.
SELECT bm25_dump_index('mf2_compaction_idx') ~
           'field 0: populated=4 total_tokens=8'
       AS mf2_segment_field_zero_stats;

SELECT bm25_dump_index('mf2_compaction_idx') ~
           'field 1: populated=4 total_tokens=8'
       AS mf2_segment_field_one_stats;

SELECT bm25_test_segment_format('mf2_compaction_idx', 'v6_prefix_lookup');

SELECT count(*) = 4 AS mf2_compaction_ranking_preserved
FROM (
    SELECT id
    FROM mf2_compaction_docs
    ORDER BY title <@> to_bm25query('shared', 'mf2_compaction_idx')
    LIMIT 10
) AS ranked;

RESET pg_textsearch.segments_per_level;

DROP TABLE mf2_compaction_docs CASCADE;

-- The empty middle field shares the last field's start ordinal. The two
-- outer fields have identical lexemes but disjoint postings.
SET default_text_search_config = 'simple';
SET enable_seqscan = off;
CREATE TABLE mf_ranges (id int, a text, b text, c text);
INSERT INTO mf_ranges VALUES (1, 'shared', '', NULL), (2, NULL, '', 'shared');
CREATE INDEX mf_ranges_idx ON mf_ranges USING bm25 (a, b, c)
WITH (text_config = 'simple', compaction = 'off');
INSERT INTO mf_ranges VALUES (3, NULL, '', 'shared');
SELECT bm25_spill_index('mf_ranges_idx') > 0;
CREATE VIEW mf_hits(first_field, middle, last_field) AS
SELECT ARRAY(SELECT id FROM mf_ranges WHERE a @@ 'shared'::tsquery ORDER BY id),
       ARRAY(SELECT id FROM mf_ranges WHERE b @@ 'sh:*'::tsquery),
       ARRAY(SELECT id FROM mf_ranges WHERE c @@ 'sh:*'::tsquery ORDER BY id);
SELECT * FROM mf_hits;
SELECT bm25_force_merge('mf_ranges_idx');
SELECT bm25_level_counts('mf_ranges_idx'::regclass);
SELECT * FROM mf_hits;
DROP VIEW mf_hits;
DROP TABLE mf_ranges;
RESET enable_seqscan;
RESET default_text_search_config;

-- VACUUM marks a deleted document dead only once no snapshot can still see
-- it.  Any backend, such as an autovacuum worker running ANALYZE, whose
-- xmin or running XID is not newer than the deleting transaction holds the
-- rows back, and the checks below would then count them as live.  A
-- snapshot taken after this wait is newer than the deleter, so it cannot.
CREATE FUNCTION mf_wait_for_horizon(deleter xid) RETURNS void
LANGUAGE plpgsql AS $$
DECLARE
    deadline timestamptz := clock_timestamp() + interval '60 seconds';
BEGIN
    LOOP
        PERFORM pg_stat_clear_snapshot();
        EXIT WHEN NOT EXISTS (
            SELECT FROM pg_stat_activity
            WHERE pid <> pg_backend_pid()
              AND (age(backend_xmin) >= age(deleter) OR
                   age(backend_xid) >= age(deleter)));
        IF clock_timestamp() > deadline THEN
            RAISE EXCEPTION 'a backend held the cleanup horizon for 60 s';
        END IF;
        PERFORM pg_sleep(0.05);
    END LOOP;
END $$;

-- Dead-document removal during compaction must also shrink the per-field
-- metapage statistics, not only the scalar totals: multi-field scoring reads
-- avgdl from field_stats[0], so leaving those counters at their pre-merge
-- values inflates avgdl for every later query.
CREATE TABLE mf_stats_docs (
    id integer PRIMARY KEY,
    title text,
    body text
);

CREATE INDEX mf_stats_idx ON mf_stats_docs USING bm25 (
    title text_bm25_ops (text_config = 'simple'),
    body  text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'simple', compaction = 'off');

SET pg_textsearch.segments_per_level = 64;

INSERT INTO mf_stats_docs VALUES
    (1, 'alpha one', 'beta one'),
    (2, 'alpha two extra tokens here', 'beta two extra tokens here');
SELECT bm25_spill_index('mf_stats_idx') > 0 AS mf_stats_l0_a;

INSERT INTO mf_stats_docs VALUES
    (3, 'alpha three', 'beta three'),
    (4, 'alpha four extra tokens here', 'beta four extra tokens here');
SELECT bm25_spill_index('mf_stats_idx') > 0 AS mf_stats_l0_b;

BEGIN;
DELETE FROM mf_stats_docs WHERE id IN (2, 4);
SELECT pg_current_xact_id()::xid AS mf_deleter \gset
COMMIT;
SELECT mf_wait_for_horizon(:'mf_deleter');
VACUUM mf_stats_docs;

-- VACUUM only flips alive bits, so both long documents' tokens are still
-- counted per field here (4 documents, 2 + 5 tokens per segment per field).
SELECT field_id, populated_docs, total_tokens
FROM bm25_test_metapage_fields('mf_stats_idx')
ORDER BY field_id;

-- The index-level diagnostics must expose the same field metadata without
-- assuming field zero, and must label the counters as an upper bound while
-- dead bits exist rather than presenting them as live totals.
SELECT bm25_summarize_index('mf_stats_idx') ~
           E'Fields:\n  count: 2\n  statistics: per_field\n'
       AS mf_stats_summary_reports_fields;

SELECT bm25_summarize_index('mf_stats_idx') ~ 'stale_after_vacuum'
       AS mf_stats_summary_stale_after_vacuum;

SELECT bm25_dump_index('mf_stats_idx') ~
           'field 1: type=text analyzer=simple populated_docs=4 total_tokens=14 avg_tokens=3.50'
       AS mf_stats_dump_field_one_metadata;

SET pg_textsearch.segments_per_level = 2;
SELECT bm25_compact('mf_stats_idx'::regclass);
RESET pg_textsearch.segments_per_level;

-- The merge physically dropped both dead documents, so each field must now
-- report only the two survivors and their two tokens each.
SELECT field_id, populated_docs, total_tokens
FROM bm25_test_metapage_fields('mf_stats_idx')
ORDER BY field_id;

-- With no dead bits left the same diagnostics drop the stale label and
-- report the merged per-field counters.
SELECT bm25_summarize_index('mf_stats_idx') ~ 'stale_after_vacuum'
       AS mf_stats_summary_stale_after_compaction;

SELECT bm25_summarize_index('mf_stats_idx') ~
           'field 1: type=text analyzer=simple populated_docs=2 total_tokens=4 avg_tokens=2.00'
       AS mf_stats_summary_field_one_metadata;

-- The merged segment's own statistics agree with the metapage.
SELECT bm25_dump_index('mf_stats_idx') ~
           'field 0: populated=2 total_tokens=4'
       AS mf_stats_segment_field_zero;

SELECT bm25_dump_index('mf_stats_idx') ~
           'field 1: populated=2 total_tokens=4'
       AS mf_stats_segment_field_one;

DROP TABLE mf_stats_docs CASCADE;

-- A quantized dead length must not leave tokens in an empty source field,
-- including when a different merged source still has a populated body.
CREATE TABLE mf_sparse (id int, title text, body text);
CREATE INDEX mf_sparse_idx ON mf_sparse USING bm25 (title, body)
WITH (text_config = 'simple', compaction = 'off');
INSERT INTO mf_sparse VALUES (1, 'a', repeat('beta ', 41)), (2, 'b', NULL);
SELECT bm25_spill_index('mf_sparse_idx') > 0;
INSERT INTO mf_sparse VALUES (3, 'c', NULL);
SELECT bm25_spill_index('mf_sparse_idx') > 0;
BEGIN;
DELETE FROM mf_sparse WHERE id = 1;
SELECT pg_current_xact_id()::xid AS mf_deleter \gset
COMMIT;
SELECT mf_wait_for_horizon(:'mf_deleter');
VACUUM mf_sparse;
SELECT bm25_force_merge('mf_sparse_idx');
SELECT field_id, populated_docs, total_tokens
FROM bm25_test_metapage_fields('mf_sparse_idx') WHERE field_id = 1;
INSERT INTO mf_sparse VALUES (4, 'd', 'beta');
SELECT bm25_spill_index('mf_sparse_idx') > 0;
SELECT field_id, populated_docs, total_tokens
FROM bm25_test_metapage_fields('mf_sparse_idx') WHERE field_id = 1;
DROP TABLE mf_sparse;

CREATE TABLE mf_sparse_mixed (id int, title text, body text);
CREATE INDEX mf_sparse_mixed_idx ON mf_sparse_mixed USING bm25 (title, body)
WITH (text_config = 'simple', compaction = 'off');
INSERT INTO mf_sparse_mixed VALUES
    (1, 'a', repeat('beta ', 41)), (2, 'b', NULL);
SELECT bm25_spill_index('mf_sparse_mixed_idx') > 0;
INSERT INTO mf_sparse_mixed VALUES (3, 'c', 'beta');
SELECT bm25_spill_index('mf_sparse_mixed_idx') > 0;
BEGIN;
DELETE FROM mf_sparse_mixed WHERE id = 1;
SELECT pg_current_xact_id()::xid AS mf_deleter \gset
COMMIT;
SELECT mf_wait_for_horizon(:'mf_deleter');
VACUUM mf_sparse_mixed;
SELECT bm25_force_merge('mf_sparse_mixed_idx');
SELECT field_id, populated_docs, total_tokens
FROM bm25_test_metapage_fields('mf_sparse_mixed_idx') WHERE field_id = 1;
DROP TABLE mf_sparse_mixed;

\a
\t

DROP FUNCTION bm25_test_segment_format(text, text);
DROP FUNCTION mf_wait_for_horizon(xid);

DROP TABLE mf_many_cols;
DROP TABLE mf_docs CASCADE;
DROP EXTENSION pg_textsearch CASCADE;
