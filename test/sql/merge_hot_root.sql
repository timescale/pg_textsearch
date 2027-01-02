-- Test case: merge_hot_root
-- A serial build records a HOT-updated row under its chain's root TID.  When
-- the root's line pointer comes after the live tuple on its page, the
-- segment's doc IDs are not in CTID order.  A merge must still write each
-- term's postings in merged doc ID order.  Out of order, the multi-term
-- scorer seeks past a posting, scores that row without the term, and the
-- ordered scan ranks it too low.
CREATE EXTENSION IF NOT EXISTS pg_textsearch;

CREATE TABLE merge_hot_root (id int PRIMARY KEY, body text NOT NULL)
    WITH (autovacuum_enabled = false);

-- VACUUM frees a line pointer only once no snapshot can still see its old
-- tuple.  A backend whose xmin or running XID is not newer than the writer,
-- such as an autovacuum worker in another database, holds that back.
CREATE FUNCTION merge_hot_root_wait_for_horizon(writer xid) RETURNS void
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
              AND (age(backend_xmin) >= age(writer) OR
                   age(backend_xid) >= age(writer)));
        IF clock_timestamp() > deadline THEN
            RAISE EXCEPTION 'a backend held the cleanup horizon for 60 s';
        END IF;
        PERFORM pg_sleep(0.05);
    END LOOP;
END $$;

-- Six rows on heap page 0, at line pointers 1 to 6.
INSERT INTO merge_hot_root VALUES
    (1, 'w'), (2, 'x'), (3, 'x'), (4, 'w'), (5, 'x'), (6, 'w');
-- Free line pointers 1 and 4.
BEGIN;
DELETE FROM merge_hot_root WHERE id IN (1, 4);
SELECT pg_current_xact_id()::xid AS merge_hot_root_writer \gset
COMMIT;
SELECT merge_hot_root_wait_for_horizon(:'merge_hot_root_writer');
VACUUM merge_hot_root;
-- body has no index yet, so this update is HOT: the new version takes line
-- pointer 1, and after the VACUUM line pointer 6 redirects to it.
BEGIN;
UPDATE merge_hot_root SET body = 'v' WHERE id = 6;
SELECT pg_current_xact_id()::xid AS merge_hot_root_writer \gset
COMMIT;
SELECT merge_hot_root_wait_for_horizon(:'merge_hot_root_writer');
VACUUM merge_hot_root;
SELECT id, ctid FROM merge_hot_root ORDER BY ctid;

-- The build records (0,6), (0,2), (0,3), (0,5), in that order.
-- compaction = 'manual' keeps the spill below from merging.
CREATE INDEX merge_hot_root_idx ON merge_hot_root USING bm25 (body)
    WITH (text_config = 'simple', compaction = 'manual');

-- Row 7 takes line pointer 4 and row 8 line pointer 7, and the spill puts
-- them in a second segment.  Row 7 holds both query terms, so it ranks
-- above row 8, which holds only 'y'.
INSERT INTO merge_hot_root VALUES (7, 'x y'), (8, 'y');
SELECT id, ctid FROM merge_hot_root WHERE id >= 7 ORDER BY id;
SELECT bm25_spill_index('merge_hot_root_idx') > 0 AS spilled;

-- Independent reference: score each row standalone and sort.
PREPARE merge_hot_root_reference AS
SELECT array_agg(id ORDER BY score, id) AS ids
FROM (SELECT id, body <@> to_bm25query('x y', 'merge_hot_root_idx') AS score
      FROM merge_hot_root) AS scored
WHERE score < 0;

PREPARE merge_hot_root_ordered AS
SELECT array_agg(id) AS ids
FROM (SELECT id FROM merge_hot_root
      ORDER BY body <@> to_bm25query('x y', 'merge_hot_root_idx')
      LIMIT 10) AS ranked;

SET enable_indexscan = off;
SET enable_bitmapscan = off;
EXECUTE merge_hot_root_reference;
RESET enable_indexscan;
RESET enable_bitmapscan;
SET enable_seqscan = off;

-- Two segments.
EXPLAIN (COSTS OFF) EXECUTE merge_hot_root_ordered;
EXECUTE merge_hot_root_ordered;

SELECT bm25_force_merge('merge_hot_root_idx');
SELECT bm25_level_counts('merge_hot_root_idx'::regclass);

-- One merged segment: the same order as the reference.
EXECUTE merge_hot_root_ordered;

DEALLOCATE merge_hot_root_reference;
DEALLOCATE merge_hot_root_ordered;
RESET enable_seqscan;
DROP TABLE merge_hot_root;
DROP FUNCTION merge_hot_root_wait_for_horizon(xid);
DROP EXTENSION pg_textsearch CASCADE;
