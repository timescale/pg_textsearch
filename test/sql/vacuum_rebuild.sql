-- Test: VACUUM correctly removes dead index entries so CTID reuse
-- does not produce false positives.
--
-- The bug only manifests via ORDER BY <@> LIMIT queries, which use
-- the index scan path. Seq scans re-evaluate the <@> operator on
-- the heap tuple and catch stale results. We use enable_seqscan=off
-- to ensure the index scan is used even for small tables.

CREATE EXTENSION IF NOT EXISTS pg_textsearch;

SET enable_seqscan = off;

-- ================================================================
-- Test 1: Basic CTID reuse after VACUUM
-- ================================================================

CREATE TABLE vacuum_rebuild_test (
    id serial PRIMARY KEY,
    content text
);
CREATE INDEX vacuum_rebuild_idx
    ON vacuum_rebuild_test USING bm25(content)
    WITH (text_config = 'english');

-- Insert documents with distinctive terms
INSERT INTO vacuum_rebuild_test (content) VALUES
    ('alpha bravo charlie'),
    ('delta echo foxtrot'),
    ('golf hotel india');

-- Force to segments so VACUUM has something to rebuild
SELECT bm25_spill_index('vacuum_rebuild_idx');

-- Verify baseline: index scan for 'alpha' returns the right row
SELECT id, content FROM vacuum_rebuild_test
ORDER BY content <@> to_bm25query('alpha', 'vacuum_rebuild_idx')
LIMIT 1;

-- Delete rows containing 'alpha' and 'delta', then VACUUM to free
-- their CTIDs for reuse.
DELETE FROM vacuum_rebuild_test WHERE id <= 2;
VACUUM vacuum_rebuild_test;

-- Insert new rows. Postgres will reuse the freed CTIDs (0,1) and
-- (0,2) for these new rows.
INSERT INTO vacuum_rebuild_test (content) VALUES
    ('juliet kilo lima'),
    ('mike november oscar');

-- Index scan for 'alpha' must return no rows. Without the fix,
-- the stale segment entry for 'alpha' points to reused CTID (0,1)
-- and the index scan returns 'juliet kilo lima' as a false match.
SELECT id, content FROM vacuum_rebuild_test
ORDER BY content <@> to_bm25query('alpha', 'vacuum_rebuild_idx')
LIMIT 10;

-- Search for new terms must work via index scan
SELECT id, content FROM vacuum_rebuild_test
ORDER BY content <@> to_bm25query('juliet', 'vacuum_rebuild_idx')
LIMIT 1;

DROP TABLE vacuum_rebuild_test;

-- ================================================================
-- Test 2: All docs in segment deleted (segment removed from chain)
-- ================================================================

CREATE TABLE vacuum_allgone (
    id serial PRIMARY KEY,
    content text
);
CREATE INDEX vacuum_allgone_idx
    ON vacuum_allgone USING bm25(content)
    WITH (text_config = 'english');

INSERT INTO vacuum_allgone (content) VALUES
    ('papaya mango'),
    ('papaya kiwi');

SELECT bm25_spill_index('vacuum_allgone_idx');

-- Delete everything, vacuum
DELETE FROM vacuum_allgone;
VACUUM vacuum_allgone;

-- Insert fresh data
INSERT INTO vacuum_allgone (content) VALUES
    ('strawberry banana');

-- Must NOT find phantom 'papaya' results via index scan
SELECT id, content FROM vacuum_allgone
ORDER BY content <@> to_bm25query('papaya', 'vacuum_allgone_idx')
LIMIT 10;

-- Must find the new row
SELECT id, content FROM vacuum_allgone
ORDER BY content <@> to_bm25query('strawberry',
    'vacuum_allgone_idx')
LIMIT 1;

DROP TABLE vacuum_allgone;

-- ================================================================
-- Test 3: Multi-level segments with deletions
-- ================================================================

SET pg_textsearch.memtable_pages_threshold = 0;
SET pg_textsearch.segments_per_level = 2;

CREATE TABLE vacuum_multilevel (
    id serial PRIMARY KEY,
    content text
);
CREATE INDEX vacuum_multilevel_idx
    ON vacuum_multilevel USING bm25(content)
    WITH (text_config = 'english');

-- Spill three L0 segments; inline compaction merges the first two into L1
-- and leaves the third at L0.
DO $$
BEGIN
    FOR batch IN 0..2 LOOP
        INSERT INTO vacuum_multilevel (content)
        SELECT 'multilevel test document number ' || i ||
               ' with keyword searchterm'
        FROM generate_series(batch * 700 + 1,
                             least((batch + 1) * 700, 2000)) AS i;
        PERFORM bm25_spill_index('vacuum_multilevel_idx');
    END LOOP;
END
$$;

-- Verify we have segments at multiple levels
SELECT bm25_level_counts('vacuum_multilevel_idx'::regclass) =
           ARRAY[1, 1, 0, 0, 0, 0, 0, 0]
       AS has_l0_and_l1_segments;

-- Delete half, from both levels
DELETE FROM vacuum_multilevel WHERE id % 2 = 0;
VACUUM vacuum_multilevel;

-- Verify remaining docs are searchable via index scan
SELECT count(*) AS remaining
FROM (
    SELECT id FROM vacuum_multilevel
    ORDER BY content <@> to_bm25query('searchterm',
        'vacuum_multilevel_idx')
    LIMIT 2000
) sub;

RESET pg_textsearch.memtable_pages_threshold;
RESET pg_textsearch.segments_per_level;
DROP TABLE vacuum_multilevel;

-- ================================================================
-- Test 4: VACUUM with no dead tuples (no-op)
-- ================================================================

CREATE TABLE vacuum_noop (
    id serial PRIMARY KEY,
    content text
);
CREATE INDEX vacuum_noop_idx
    ON vacuum_noop USING bm25(content)
    WITH (text_config = 'english');

INSERT INTO vacuum_noop (content) VALUES
    ('nothing deleted here');

SELECT bm25_spill_index('vacuum_noop_idx');
VACUUM vacuum_noop;

SELECT id, content FROM vacuum_noop
ORDER BY content <@> to_bm25query('deleted', 'vacuum_noop_idx')
LIMIT 1;

DROP TABLE vacuum_noop;

-- ================================================================
-- VACUUM marks a deleted row dead only once no snapshot can still see it.
-- A backend such as an autovacuum worker running ANALYZE, whose xmin or
-- running XID is not newer than the deleting transaction, holds it back.
CREATE FUNCTION vacuum_mf_wait_for_horizon(deleter xid) RETURNS void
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

-- Test 5: Multi-field VACUUM statistics survive a rebuild
-- ================================================================
--
-- VACUUM must leave a multi-field metapage in exactly the state a
-- from-scratch rebuild of the same surviving rows produces.  The
-- segment drop below removes the only document that populates either
-- field in the second segment; if VACUUM shrinks only the scalar
-- totals, the per-field rows printed before the rebuild disagree with
-- the ones printed after it.

SET pg_textsearch.segments_per_level = 64;

-- Unaligned, tuples-only output keeps the per-field rows compact, as in
-- the other multi-field regressions.
\a
\t

CREATE TABLE vacuum_mf_rebuild (
    id integer PRIMARY KEY,
    title text,
    body text
);
CREATE INDEX vacuum_mf_rebuild_idx ON vacuum_mf_rebuild USING bm25 (
    title text_bm25_ops (text_config = 'simple'),
    body  text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'simple', compaction = 'off');

INSERT INTO vacuum_mf_rebuild VALUES
    (1, 'alpha one', 'beta one'),
    (2, 'alpha two', NULL),
    (3, NULL, 'beta three'),
    (4, NULL, NULL);
SELECT bm25_spill_index('vacuum_mf_rebuild_idx') > 0 AS mf_rebuild_l0_a;

INSERT INTO vacuum_mf_rebuild VALUES
    (5, 'alpha five extra', 'beta five extra');
SELECT bm25_spill_index('vacuum_mf_rebuild_idx') > 0 AS mf_rebuild_l0_b;

BEGIN;
DELETE FROM vacuum_mf_rebuild WHERE id = 5;
SELECT pg_current_xact_id()::xid AS vacuum_mf_deleter \gset
COMMIT;
SELECT vacuum_mf_wait_for_horizon(:'vacuum_mf_deleter');
VACUUM vacuum_mf_rebuild;

-- Dropping the second segment removes 1 document and 3 tokens from
-- each field, leaving ids 1, 2 on field 0 and ids 1, 3 on field 1.
SELECT field_id || ':' || populated_docs || ':' || total_tokens
FROM bm25_test_metapage_fields('vacuum_mf_rebuild_idx')
ORDER BY field_id;

-- VACUUM FULL rebuilds the index from the surviving heap rows, so its
-- per-field statistics are computed from scratch.  They must match the
-- rows above exactly.
SET client_min_messages = warning;
VACUUM FULL vacuum_mf_rebuild;
RESET client_min_messages;

SELECT field_id || ':' || populated_docs || ':' || total_tokens
FROM bm25_test_metapage_fields('vacuum_mf_rebuild_idx')
ORDER BY field_id;

-- Field-zero ranking still returns both surviving 'alpha' titles.
SELECT COALESCE(array_agg(id ORDER BY id), ARRAY[]::integer[])
           AS mf_rebuild_field_zero_ranked
FROM (
    SELECT id FROM vacuum_mf_rebuild
    ORDER BY title <@> to_bm25query('alpha', 'vacuum_mf_rebuild_idx')
    LIMIT 2
) AS ranked;

\a
\t

RESET pg_textsearch.segments_per_level;
DROP TABLE vacuum_mf_rebuild;
DROP FUNCTION vacuum_mf_wait_for_horizon(xid);

RESET enable_seqscan;

DROP EXTENSION pg_textsearch CASCADE;
