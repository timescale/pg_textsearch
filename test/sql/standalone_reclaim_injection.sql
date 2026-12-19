-- Standalone scoring must not read segment pages that a concurrent
-- VACUUM displaced and reclaimed (issue #640).
--
-- Lazy VACUUM runs with PROC_IN_VACUUM, so concurrent snapshots and the
-- reclaim horizon ignore any XID it assigns.  A standalone scorer whose
-- snapshot starts after that XID can capture the graph VACUUM is about to
-- replace while its xmin is already past the XID.  Pause VACUUM's empty
-- segment cleanup just before publication, let a scorer capture the old
-- graph, finish VACUUM, then make the scorer look up an uncached term in
-- the displaced segments.
\pset format unaligned
SET client_min_messages = warning;
CREATE EXTENSION pg_textsearch;
CREATE EXTENSION injection_points;
CREATE EXTENSION dblink;

CREATE TEMP TABLE reclaim_sessions (name text PRIMARY KEY, pid int);
CREATE TABLE standalone_reclaim (id int, body text, q text)
    WITH (autovacuum_enabled = false);
-- Manual compaction keeps both spills as separate segments.
CREATE INDEX standalone_reclaim_idx ON standalone_reclaim USING bm25(body)
    WITH (text_config = 'simple', compaction = 'manual');

-- One segment of rows about to be deleted, then one of reader rows.
INSERT INTO standalone_reclaim
SELECT g, 'doomed', NULL FROM generate_series(1, 5) g;
SELECT bm25_spill_index('standalone_reclaim_idx') IS NOT NULL
    AS doomed_spilled;
INSERT INTO standalone_reclaim VALUES
    (10, 'alpha', 'alpha'), (11, 'beta', 'beta');
SELECT bm25_spill_index('standalone_reclaim_idx') IS NOT NULL
    AS reader_spilled;
DELETE FROM standalone_reclaim WHERE id < 10;

-- Row 11 blocks on an advisory lock after row 10 has been scored.
CREATE FUNCTION standalone_reclaim_gate(row_id int) RETURNS bool
LANGUAGE plpgsql AS $$
BEGIN
    IF row_id = 11 THEN
        PERFORM pg_advisory_lock_shared(640);
        PERFORM pg_advisory_unlock_shared(640);
    END IF;
    RETURN true;
END
$$;

CREATE FUNCTION standalone_reclaim_wait(
    session text, kind text, event text, allow_finished bool DEFAULT false)
RETURNS bool LANGUAGE plpgsql AS $$
DECLARE
    deadline timestamptz := clock_timestamp() + interval '30 seconds';
BEGIN
    LOOP
        PERFORM pg_stat_clear_snapshot();
        IF EXISTS (
            SELECT 1 FROM pg_stat_activity
            JOIN reclaim_sessions USING (pid)
            WHERE name = session
              AND wait_event_type = kind
              AND wait_event = event
        ) THEN
            RETURN true;
        END IF;
        IF dblink_is_busy(session) = 0 THEN
            IF allow_finished THEN
                RETURN false;
            END IF;
            RAISE EXCEPTION '% finished before waiting on %', session, event;
        END IF;
        IF clock_timestamp() >= deadline THEN
            RAISE EXCEPTION 'timed out waiting for % on %', session, event;
        END IF;
        PERFORM pg_sleep(0.01);
    END LOOP;
END
$$;

-- Pause VACUUM's empty-segment cleanup just before it publishes.
SELECT dblink_connect('vacuum', format(
    'host=%s port=%s dbname=%s',
    current_setting('unix_socket_directories'),
    current_setting('port'), current_database()));
INSERT INTO reclaim_sessions
SELECT 'vacuum', pid FROM dblink('vacuum', 'SELECT pg_backend_pid()')
    AS t(pid int);
SELECT * FROM dblink('vacuum',
    'SELECT injection_points_set_local()') AS t(result text);
SELECT * FROM dblink('vacuum', $$
    SELECT injection_points_attach(
        'pg-textsearch-compaction-before-publish', 'wait')
$$) AS t(result text);
-- An older snapshot can still see the deleted rows.  If VACUUM
-- finishes without publishing, release our snapshot and try again.
DO $$
DECLARE
    deadline timestamptz := clock_timestamp() + interval '30 seconds';
BEGIN
    LOOP
        IF dblink_send_query('vacuum',
            'VACUUM (INDEX_CLEANUP ON, PARALLEL 0) standalone_reclaim') <> 1
        THEN
            RAISE EXCEPTION 'could not send VACUUM';
        END IF;
        EXIT WHEN standalone_reclaim_wait('vacuum', 'InjectionPoint',
            'pg-textsearch-compaction-before-publish', true);
        PERFORM status FROM dblink_get_result('vacuum') AS t(status text);
        PERFORM status FROM dblink_get_result('vacuum') AS t(status text);
        IF clock_timestamp() >= deadline THEN
            RAISE EXCEPTION 'timed out waiting for VACUUM to publish';
        END IF;
        PERFORM pg_sleep(0.01);
        COMMIT;
    END LOOP;
END
$$;

-- Complete a later XID so the horizon can pass VACUUM's XID.
SELECT pg_advisory_lock(640);
SELECT txid_current() IS NOT NULL AS later_xid_committed;

-- The scorer captures the pre-cleanup graph on row 10, then blocks.
SELECT dblink_connect('reader', format(
    'host=%s port=%s dbname=%s',
    current_setting('unix_socket_directories'),
    current_setting('port'), current_database()));
INSERT INTO reclaim_sessions
SELECT 'reader', pid FROM dblink('reader', 'SELECT pg_backend_pid()')
    AS t(pid int);
SELECT dblink_send_query('reader', $q$
    SELECT id,
           (body <@> to_bm25query(q, 'standalone_reclaim_idx')) < 0
               AS scored
    FROM standalone_reclaim
    WHERE standalone_reclaim_gate(id)
$q$);
SELECT standalone_reclaim_wait('reader', 'Lock', 'advisory');

-- Let VACUUM publish the cleanup and drain whatever its horizon allows.
SELECT injection_points_detach('pg-textsearch-compaction-before-publish');
SELECT injection_points_wakeup('pg-textsearch-compaction-before-publish');
SELECT * FROM dblink_get_result('vacuum') AS t(status text);
SELECT * FROM dblink_get_result('vacuum') AS t(status text);

-- Neither that VACUUM's drain nor a later one may reclaim the displaced
-- segments while the scorer still holds their roots.
SELECT txid_current() IS NOT NULL AS another_xid_committed;
VACUUM standalone_reclaim;
SELECT bm25_pending_free_pages('standalone_reclaim_idx') > 0
    AS parked_while_scorer_runs;

-- Row 11 misses the IDF cache and reads the captured segment roots.
SELECT pg_advisory_unlock(640);
SELECT * FROM dblink_get_result('reader') AS t(id int, scored bool);
SELECT * FROM dblink_get_result('reader') AS t(id int, scored bool);
SELECT dblink_disconnect('reader');

-- Unrelated snapshots can still hold the reclaim horizon after the scorer
-- exits. Retry until they finish, using dblink to VACUUM outside this
-- transaction. Keep the final exact-zero check and bound the wait.
SELECT txid_current() IS NOT NULL AS t1;
SELECT txid_current() IS NOT NULL AS t2;
VACUUM standalone_reclaim;
DO $$
DECLARE
    deadline timestamptz := clock_timestamp() + interval '30 seconds';
BEGIN
    WHILE bm25_pending_free_pages('standalone_reclaim_idx') > 0 LOOP
        IF clock_timestamp() >= deadline THEN
            RAISE EXCEPTION 'timed out waiting for standalone reclaim';
        END IF;
        PERFORM pg_sleep(0.01);
        -- Release our own xmin so an old XID cannot pin every retry.
        COMMIT;
        PERFORM dblink_exec('vacuum', 'VACUUM standalone_reclaim');
    END LOOP;
END
$$;
SELECT bm25_pending_free_pages('standalone_reclaim_idx')
    AS parked_after_scorer;
SELECT dblink_disconnect('vacuum');

DROP FUNCTION standalone_reclaim_wait(text, text, text, bool);
DROP FUNCTION standalone_reclaim_gate(int);
DROP TABLE reclaim_sessions;
DROP TABLE standalone_reclaim;
DROP EXTENSION dblink;
DROP EXTENSION injection_points;
DROP EXTENSION pg_textsearch;
\pset format aligned
