-- Multi-field INSERT/UPDATE coverage for the on-disk memtable, derived
-- cache, source abstraction, and spill path.

CREATE EXTENSION IF NOT EXISTS pg_textsearch;
SET pg_textsearch.memtable_pages_threshold = 0;

CREATE TABLE mf_dml_docs (
    id integer PRIMARY KEY,
    title text,
    body text,
    note text
);

CREATE INDEX mf_dml_idx ON mf_dml_docs USING bm25 (
    title text_bm25_ops (text_config = 'english'),
    body  text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'english', compaction = 'off');

INSERT INTO mf_dml_docs VALUES
    (1, 'alpha', 'beta', 'seed'),
    (2, 'gamma', NULL, 'seed');

\a
\t

SELECT bm25_test_chain_source('mf_dml_idx', 'documents');
SELECT bm25_test_chain_source('mf_dml_idx', 'term:0:alpha');
SELECT bm25_test_chain_source('mf_dml_idx', 'term:1:beta');
SELECT bm25_test_chain_source('mf_dml_idx', 'field:0');
SELECT bm25_test_chain_source('mf_dml_idx', 'field:1');

SELECT bm25_test_cache_source('mf_dml_idx', 'documents');
SELECT bm25_test_cache_source('mf_dml_idx', 'term:0:alpha');
SELECT bm25_test_cache_source('mf_dml_idx', 'term:1:beta');
SELECT bm25_test_cache_source('mf_dml_idx', 'field:0');
SELECT bm25_test_cache_source('mf_dml_idx', 'field:1');
SELECT bool_and(
           bm25_test_chain_source('mf_dml_idx', norm.key) =
           bm25_test_cache_source('mf_dml_idx', norm.key))
FROM mf_dml_docs
CROSS JOIN generate_series(0, 1) AS fields(field_id)
CROSS JOIN LATERAL (
    SELECT 'norm:' || field_id || ':' ||
           (mf_dml_docs.ctid::text::point)[0] || ':' ||
           (mf_dml_docs.ctid::text::point)[1] AS key
) AS norm;

-- Existing field-zero ranked scans must return the same positive result with
-- cache on and off.
SET pg_textsearch.memtable_cache_enabled = off;
SELECT COALESCE(array_agg(id ORDER BY id), ARRAY[]::integer[])
FROM (
    SELECT id
    FROM mf_dml_docs
    ORDER BY title <@> to_bm25query('alpha', 'mf_dml_idx')
    LIMIT 10
) AS ranked;

SET pg_textsearch.memtable_cache_enabled = on;
SELECT COALESCE(array_agg(id ORDER BY id), ARRAY[]::integer[])
FROM (
    SELECT id
    FROM mf_dml_docs
    ORDER BY title <@> to_bm25query('alpha', 'mf_dml_idx')
    LIMIT 10
) AS ranked;

-- Updating an unindexed column is HOT and must not append another record.
UPDATE mf_dml_docs SET note = 'hot update' WHERE id = 1;
SELECT bm25_test_chain_source('mf_dml_idx', 'documents');

-- Move alpha from title to body.  This is non-HOT and writes one new
-- document record containing both fields.
UPDATE mf_dml_docs
SET title = NULL, body = 'alpha migrated'
WHERE id = 1;
SELECT bm25_test_chain_source('mf_dml_idx', 'documents');
SELECT bm25_test_chain_source('mf_dml_idx', 'term:1:alpha');

-- An all-NULL indexed row still contributes one document record.
UPDATE mf_dml_docs SET title = NULL, body = NULL WHERE id = 2;
SELECT bm25_test_chain_source('mf_dml_idx', 'documents');

-- Cache and chain must expose identical field-qualified ranking inputs.
SELECT bm25_test_chain_source('mf_dml_idx', 'term:1:alpha') =
       bm25_test_cache_source('mf_dml_idx', 'term:1:alpha');
SELECT bm25_test_chain_source('mf_dml_idx', 'field:0') =
       bm25_test_cache_source('mf_dml_idx', 'field:0');
SELECT bm25_test_chain_source('mf_dml_idx', 'field:1') =
       bm25_test_cache_source('mf_dml_idx', 'field:1');
SELECT bm25_test_chain_source('mf_dml_idx', 'documents') =
       bm25_test_cache_source('mf_dml_idx', 'documents');

-- Aborted INSERT/UPDATE records must never become visible through scans.
BEGIN;
INSERT INTO mf_dml_docs VALUES (3, 'abortword', 'abortword', 'abort');
UPDATE mf_dml_docs SET title = 'abortword' WHERE id = 1;
ROLLBACK;

SELECT count(*) FROM mf_dml_docs;
SELECT count(*)
FROM (
    SELECT id
    FROM mf_dml_docs
    ORDER BY title <@> to_bm25query('abortword', 'mf_dml_idx')
    LIMIT 10
) AS ranked;

DROP TABLE mf_dml_docs CASCADE;

-- Field-zero BM25 normalization must use field-zero corpus statistics rather
-- than allowing long bodies to distort title ranking.
CREATE TABLE mf_rank_norm_docs (
    id integer PRIMARY KEY,
    title text,
    body text
);

CREATE INDEX mf_rank_norm_idx ON mf_rank_norm_docs USING bm25 (
    title text_bm25_ops (text_config = 'simple'),
    body  text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'simple', compaction = 'off');

INSERT INTO mf_rank_norm_docs
SELECT 1, 'alpha', string_agg('bodya' || g, ' ' ORDER BY g)
FROM generate_series(1, 200) AS g
UNION ALL
SELECT 2,
       'alpha alpha one two three four five six seven eight',
       string_agg('bodyb' || g, ' ' ORDER BY g)
FROM generate_series(1, 200) AS g;

SET pg_textsearch.memtable_cache_enabled = off;
SELECT array_agg(id)
FROM (
    SELECT id
    FROM mf_rank_norm_docs
    ORDER BY title <@> to_bm25query('alpha', 'mf_rank_norm_idx')
    LIMIT 2
) AS ranked;

SET pg_textsearch.memtable_cache_enabled = on;
SELECT array_agg(id)
FROM (
    SELECT id
    FROM mf_rank_norm_docs
    ORDER BY title <@> to_bm25query('alpha', 'mf_rank_norm_idx')
    LIMIT 2
) AS ranked;

-- The scalar score support function must use the same field-zero average.
SET enable_indexscan = off;
SET enable_bitmapscan = off;
SELECT array_agg(id)
FROM (
    SELECT id
    FROM mf_rank_norm_docs
    ORDER BY title <@> to_bm25query('alpha', 'mf_rank_norm_idx')
    LIMIT 2
) AS ranked;
RESET enable_indexscan;
RESET enable_bitmapscan;

DROP TABLE mf_rank_norm_docs CASCADE;

-- Fresh chain with exact sparse statistics and field identity.
CREATE TABLE mf_spill_docs (
    id integer PRIMARY KEY,
    title text,
    body text
);

CREATE INDEX mf_spill_idx ON mf_spill_docs USING bm25 (
    title text_bm25_ops (text_config = 'english'),
    body  text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'english');

INSERT INTO mf_spill_docs VALUES
    (1, 'running shared', 'running shared'),
    (2, 'zebra', NULL),
    (3, NULL, 'bodyonly'),
    (4, NULL, NULL);

SELECT bm25_test_chain_source('mf_spill_idx', 'documents');
SELECT bm25_test_chain_source('mf_spill_idx', 'term:0:run');
SELECT bm25_test_chain_source('mf_spill_idx', 'term:1:running');
SELECT bm25_test_chain_source('mf_spill_idx', 'term:0:share');
SELECT bm25_test_chain_source('mf_spill_idx', 'term:1:shared');
SELECT bm25_test_chain_source('mf_spill_idx', 'term:0:zebra');
SELECT bm25_test_chain_source('mf_spill_idx', 'term:1:bodyonly');
SELECT bm25_test_chain_source('mf_spill_idx', 'field:0');
SELECT bm25_test_chain_source('mf_spill_idx', 'field:1');

SELECT bm25_test_chain_source('mf_spill_idx', 'documents') =
       bm25_test_cache_source('mf_spill_idx', 'documents');
SELECT bm25_test_chain_source('mf_spill_idx', 'field:0') =
       bm25_test_cache_source('mf_spill_idx', 'field:0');
SELECT bm25_test_chain_source('mf_spill_idx', 'field:1') =
       bm25_test_cache_source('mf_spill_idx', 'field:1');

SELECT bm25_spill_index('mf_spill_idx') > 0;
SELECT count(*) FROM bm25_memtable_chain('mf_spill_idx');
SELECT bm25_dump_index('mf_spill_idx') ~ E'total_docs: 4\\y';
SELECT bm25_dump_index('mf_spill_idx') LIKE '%field=0 ''run%';
SELECT bm25_dump_index('mf_spill_idx') LIKE '%field=1 ''running%';
SELECT bm25_dump_index('mf_spill_idx') LIKE '%field=0 ''share%';
SELECT bm25_dump_index('mf_spill_idx') LIKE '%field=1 ''shared%';

SELECT field_id || ':' || populated_docs || ':' || total_tokens
FROM bm25_test_metapage_fields('mf_spill_idx')
ORDER BY field_id;

DROP TABLE mf_spill_docs CASCADE;

-- Legacy-dense indexes count empty field-zero documents during chain/cache
-- reads and preserve that statistic across spill.
CREATE TABLE mf_legacy_dense_docs (
    id integer PRIMARY KEY,
    content text
);

CREATE INDEX mf_legacy_dense_idx
ON mf_legacy_dense_docs USING bm25 (
    content text_bm25_ops (text_config = 'english')
) WITH (text_config = 'english', compaction = 'off');

SELECT bm25_test_force_legacy_dense_v9('mf_legacy_dense_idx');
INSERT INTO mf_legacy_dense_docs VALUES
    (1, 'the'),
    (2, 'alpha');

SELECT bm25_test_chain_source('mf_legacy_dense_idx', 'field:0');
SELECT bm25_test_cache_source('mf_legacy_dense_idx', 'field:0');
SELECT bm25_spill_index('mf_legacy_dense_idx') > 0;
SELECT field_id || ':' || populated_docs || ':' || total_tokens
FROM bm25_test_metapage_fields('mf_legacy_dense_idx')
ORDER BY field_id;

DROP TABLE mf_legacy_dense_docs CASCADE;

-- VACUUM marks a deleted row dead only once no snapshot can still see it.
-- A backend such as an autovacuum worker running ANALYZE, whose xmin or
-- running XID is not newer than the deleting transaction, holds it back.
CREATE FUNCTION mf_dml_wait_for_horizon(deleter xid) RETURNS void
LANGUAGE plpgsql AS $$
DECLARE
    deadline timestamptz := clock_timestamp() + interval '60 seconds';
BEGIN
    LOOP
        PERFORM pg_stat_clear_snapshot();
        EXIT WHEN NOT EXISTS (
            SELECT FROM pg_stat_activity
            WHERE pid <> pg_backend_pid()
              AND (datid IS NULL OR
                   datid = (SELECT oid FROM pg_database
                            WHERE datname = current_database()))
              AND (age(backend_xmin) >= age(deleter) OR
                   age(backend_xid) >= age(deleter)));
        IF clock_timestamp() > deadline THEN
            RAISE EXCEPTION 'a backend held the cleanup horizon for 60 s';
        END IF;
        PERFORM pg_sleep(0.05);
    END LOOP;
END $$;

-- Legacy-dense indexes mirror the scalar totals in field zero.  Compaction
-- must preserve that when it physically drops a dead document, even though
-- the dropped document is stopword-only and therefore never counted in any
-- segment's per-field statistics.
CREATE TABLE mf_legacy_dense_compact (
    id integer PRIMARY KEY,
    content text
);

CREATE INDEX mf_legacy_dense_compact_idx
ON mf_legacy_dense_compact USING bm25 (
    content text_bm25_ops (text_config = 'english')
) WITH (text_config = 'english', compaction = 'off');

SELECT bm25_test_force_legacy_dense_v9('mf_legacy_dense_compact_idx');

SET pg_textsearch.segments_per_level = 64;
INSERT INTO mf_legacy_dense_compact VALUES (1, 'the'), (2, 'alpha beta');
SELECT bm25_spill_index('mf_legacy_dense_compact_idx') > 0;
INSERT INTO mf_legacy_dense_compact VALUES (3, 'gamma delta'), (4, 'epsilon');
SELECT bm25_spill_index('mf_legacy_dense_compact_idx') > 0;

BEGIN;
DELETE FROM mf_legacy_dense_compact WHERE id = 1;
SELECT pg_current_xact_id()::xid AS mf_dml_deleter \gset
COMMIT;
SELECT mf_dml_wait_for_horizon(:'mf_dml_deleter');
VACUUM mf_legacy_dense_compact;

SET pg_textsearch.segments_per_level = 2;
SELECT bm25_compact('mf_legacy_dense_compact_idx'::regclass);
RESET pg_textsearch.segments_per_level;

SELECT field_id || ':' || populated_docs || ':' || total_tokens
FROM bm25_test_metapage_fields('mf_legacy_dense_compact_idx')
ORDER BY field_id;

SELECT bm25_dump_index('mf_legacy_dense_compact_idx') ~ E'total_docs: 3\\y'
       AS legacy_dense_totals_match_field_zero;

DROP TABLE mf_legacy_dense_compact CASCADE;
DROP FUNCTION mf_dml_wait_for_horizon(xid);

-- A non-MAXALIGN first vector must not leave the following field vector
-- unaligned when the packed record is decoded.
CREATE TABLE mf_alignment_docs (
    id integer PRIMARY KEY,
    title text,
    body text
);

CREATE INDEX mf_alignment_idx ON mf_alignment_docs USING bm25 (
    title text_bm25_ops (text_config = 'simple'),
    body  text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'simple', compaction = 'off');

INSERT INTO mf_alignment_docs VALUES (1, 'x', 'aligned');
SELECT bm25_test_chain_source('mf_alignment_idx', 'term:1:aligned');
SELECT bm25_test_cache_source('mf_alignment_idx', 'term:1:aligned');

DROP TABLE mf_alignment_docs CASCADE;

-- Oversized multi-field payloads must fragment, reassemble, and spill.
CREATE TABLE mf_fragment_docs (
    id integer PRIMARY KEY,
    title text,
    body text
);

CREATE INDEX mf_fragment_idx ON mf_fragment_docs USING bm25 (
    title text_bm25_ops (text_config = 'simple'),
    body  text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'simple', compaction = 'off');

INSERT INTO mf_fragment_docs
SELECT 1,
       string_agg('titlefrag' || g, ' ' ORDER BY g),
       string_agg('bodyfrag' || g, ' ' ORDER BY g)
FROM generate_series(1, 1200) AS g;

SELECT count(*) > 0
FROM bm25_memtable_chain('mf_fragment_idx')
WHERE (flags & 2) <> 0;
SELECT bm25_test_chain_source('mf_fragment_idx', 'documents');
SELECT bm25_test_chain_source('mf_fragment_idx', 'term:0:titlefrag1');
SELECT bm25_test_chain_source('mf_fragment_idx', 'term:1:bodyfrag1200');
SELECT bm25_spill_index('mf_fragment_idx') > 0;
SELECT bm25_dump_index('mf_fragment_idx') ~ E'total_docs: 1\\y';
SELECT bm25_dump_index('mf_fragment_idx') LIKE '%field=0 ''titlefrag1%';
SELECT bm25_dump_index('mf_fragment_idx') LIKE
       '%field 1: populated=1 total_tokens=1200%';

DROP TABLE mf_fragment_docs CASCADE;

RESET pg_textsearch.memtable_cache_enabled;
RESET pg_textsearch.memtable_pages_threshold;
-- Catalog option edits apply on REINDEX, not halfway through an existing
-- posting set. Both INSERT and UPDATE must keep the persisted analyzers.
SET enable_seqscan = off;
CREATE TABLE mf_alter_docs (id integer, title text, body text);
INSERT INTO mf_alter_docs VALUES (1, 'running', 'running');
CREATE INDEX mf_alter_idx ON mf_alter_docs USING bm25(title, body)
    WITH (text_config = 'english');
ALTER INDEX mf_alter_idx SET (text_config = 'simple');
INSERT INTO mf_alter_docs VALUES (2, 'running', 'running');
UPDATE mf_alter_docs SET title = 'running running', body = 'running running'
WHERE id = 1;
DO $$
DECLARE
    ids integer[];
BEGIN
    FOR pass IN 1..4 LOOP
        PERFORM set_config('pg_textsearch.memtable_cache_enabled',
                           CASE WHEN pass % 2 = 0 THEN 'on' ELSE 'off' END,
                           true);
        SELECT array_agg(id ORDER BY id) INTO ids FROM (
            SELECT id FROM mf_alter_docs
            ORDER BY mf_alter_docs <@> bm25_query(
                'mf_alter_idx', bm25_field('title', 'running'),
                bm25_field('body', 'running'))
            LIMIT 10
        ) ranked;
        IF ids IS DISTINCT FROM ARRAY[1,2] THEN
            RAISE EXCEPTION 'ALTER changed persisted analyzers: %', ids;
        END IF;
        IF pass = 2 THEN
            PERFORM bm25_spill_index('mf_alter_idx');
        END IF;
    END LOOP;
END $$;
DROP TABLE mf_alter_docs;

-- A first-key override is also the legacy query analyzer, even when the
-- index default disagrees. Exercise build, INSERT and immutable segments.
CREATE TABLE mf_override_docs (id integer, title text, body text);
INSERT INTO mf_override_docs VALUES (1, 'running', 'noise');
CREATE INDEX mf_override_idx ON mf_override_docs USING bm25(
    title text_bm25_ops(text_config = 'simple'), body)
    WITH (text_config = 'english');
INSERT INTO mf_override_docs VALUES (2, 'running', 'noise');
DO $$
DECLARE
    legacy_ids integer[];
    typed_ids integer[];
BEGIN
    FOR pass IN 1..2 LOOP
        SELECT array_agg(id ORDER BY id) INTO legacy_ids FROM (
            SELECT id FROM mf_override_docs
            ORDER BY title <@> to_bm25query('running', 'mf_override_idx')
            LIMIT 10
        ) ranked;
        SELECT array_agg(id ORDER BY id) INTO typed_ids FROM (
            SELECT id FROM mf_override_docs
            ORDER BY mf_override_docs <@> bm25_query(
                'mf_override_idx', bm25_field('title', 'running'))
            LIMIT 10
        ) ranked;
        IF legacy_ids IS DISTINCT FROM ARRAY[1,2]
           OR legacy_ids IS DISTINCT FROM typed_ids THEN
            RAISE EXCEPTION 'first-key analyzer: legacy %, typed %',
                legacy_ids, typed_ids;
        END IF;
        IF pass = 1 THEN
            PERFORM bm25_spill_index('mf_override_idx');
        END IF;
    END LOOP;
END $$;
DROP TABLE mf_override_docs;
RESET enable_seqscan;
DROP EXTENSION pg_textsearch CASCADE;
