\pset format unaligned
SET client_min_messages = warning;
CREATE EXTENSION pg_textsearch;
CREATE EXTENSION injection_points;
CREATE EXTENSION dblink;

CREATE TEMP TABLE scoring_sessions (name text PRIMARY KEY, pid int);
CREATE TABLE scoring_readers (id int, body text)
    WITH (autovacuum_enabled = false);
CREATE INDEX scoring_readers_idx ON scoring_readers USING bm25(body)
    WITH (text_config = 'simple');
INSERT INTO scoring_readers VALUES (1, 'alpha'), (2, 'needle');
SET enable_seqscan = off;
SELECT id FROM scoring_readers
ORDER BY body <@> to_bm25query('needle', 'scoring_readers_idx') LIMIT 1;

SELECT dblink_connect('reader', format(
    'host=%s port=%s dbname=%s',
    current_setting('unix_socket_directories'),
    current_setting('port'), current_database()));
INSERT INTO scoring_sessions
SELECT 'reader', pid FROM dblink('reader', 'SELECT pg_backend_pid()')
    AS t(pid int);
SELECT dblink_exec('reader', 'SET enable_seqscan = off');
SELECT * FROM dblink('reader',
    'SELECT injection_points_set_local()') AS t(result text);
SELECT * FROM dblink('reader',
    $$SELECT injection_points_attach('pg-textsearch-scoring-source', 'wait')$$
) AS t(result text);
SELECT dblink_send_query('reader', $q$
    SELECT id FROM scoring_readers
    ORDER BY body <@> to_bm25query('alpha', 'scoring_readers_idx') LIMIT 1
$q$);
DO $$
DECLARE
    deadline timestamptz := clock_timestamp() + interval '30 seconds';
BEGIN
    LOOP
        PERFORM pg_stat_clear_snapshot();
        IF EXISTS (
            SELECT 1 FROM pg_stat_activity
            JOIN scoring_sessions USING (pid)
            WHERE name = 'reader'
              AND wait_event_type = 'InjectionPoint'
              AND wait_event = 'pg-textsearch-scoring-source'
        ) THEN
            RETURN;
        END IF;
        IF dblink_is_busy('reader') = 0 THEN
            RAISE EXCEPTION 'reader finished without reaching scoring pause';
        END IF;
        IF clock_timestamp() >= deadline THEN
            RAISE EXCEPTION 'timed out waiting for scoring pause';
        END IF;
        PERFORM pg_sleep(0.01);
    END LOOP;
END
$$;

-- A reader of the unchanged cache must finish while scoring is paused.
SELECT dblink_connect('fast', format(
    'host=%s port=%s dbname=%s',
    current_setting('unix_socket_directories'),
    current_setting('port'), current_database()));
INSERT INTO scoring_sessions
SELECT 'fast', pid FROM dblink('fast', 'SELECT pg_backend_pid()')
    AS t(pid int);
SELECT dblink_exec('fast', 'SET enable_seqscan = off');
SELECT dblink_send_query('fast', $q$
    SELECT id FROM scoring_readers
    ORDER BY body <@> to_bm25query('needle', 'scoring_readers_idx') LIMIT 1
$q$);
DO $$
DECLARE
    deadline timestamptz := clock_timestamp() + interval '30 seconds';
    wait_type text;
    wait_name text;
BEGIN
    LOOP
        EXIT WHEN dblink_is_busy('fast') = 0;
        PERFORM pg_stat_clear_snapshot();
        SELECT wait_event_type, wait_event INTO wait_type, wait_name
        FROM pg_stat_activity JOIN scoring_sessions USING (pid)
        WHERE name = 'fast';
        -- Detect the regression by its lock wait, not elapsed time.
        EXIT WHEN wait_type = 'LWLock'
              AND wait_name = 'tapir_cache_apply_lock';
        IF clock_timestamp() >= deadline THEN
            RAISE EXCEPTION 'fast reader made no progress: %/%',
                wait_type, wait_name;
        END IF;
        PERFORM pg_sleep(0.01);
    END LOOP;
END
$$;
SELECT dblink_is_busy('fast') AS blocked;
SELECT injection_points_wakeup('pg-textsearch-scoring-source');
SELECT * FROM dblink_get_result('fast') AS t(id int);
SELECT * FROM dblink_get_result('fast') AS t(id int);
SELECT dblink_disconnect('fast');
SELECT * FROM dblink_get_result('reader') AS t(id int);
SELECT * FROM dblink_get_result('reader') AS t(id int);
-- Detach before reusing the name: a disconnected backend may not have run
-- its exit cleanup yet, and a second local attach of a held name fails.
SELECT * FROM dblink('reader',
    $$SELECT injection_points_detach('pg-textsearch-scoring-source')$$
) AS t(result text);
SELECT dblink_disconnect('reader');

-- Ranked scoring holds no per-index LWLock.  With the memtable read from
-- its chain, a spill completes while a reader is paused before scoring.
INSERT INTO scoring_readers VALUES (3, 'alpha beta');
SELECT dblink_connect('paused', format(
    'host=%s port=%s dbname=%s',
    current_setting('unix_socket_directories'),
    current_setting('port'), current_database()));
INSERT INTO scoring_sessions
SELECT 'paused', pid FROM dblink('paused', 'SELECT pg_backend_pid()')
    AS t(pid int);
SELECT dblink_exec('paused', 'SET enable_seqscan = off');
SELECT dblink_exec('paused',
    'SET pg_textsearch.memtable_cache_enabled = off');
SELECT * FROM dblink('paused',
    'SELECT injection_points_set_local()') AS t(result text);
SELECT * FROM dblink('paused',
    $$SELECT injection_points_attach('pg-textsearch-scoring-source', 'wait')$$
) AS t(result text);
CREATE FUNCTION pg_temp.await_scoring_pause() RETURNS void
LANGUAGE plpgsql AS $$
DECLARE
    deadline timestamptz := clock_timestamp() + interval '30 seconds';
BEGIN
    LOOP
        PERFORM pg_stat_clear_snapshot();
        IF EXISTS (
            SELECT 1 FROM pg_stat_activity
            JOIN scoring_sessions USING (pid)
            WHERE name = 'paused'
              AND wait_event_type = 'InjectionPoint'
              AND wait_event = 'pg-textsearch-scoring-source'
        ) THEN
            RETURN;
        END IF;
        IF dblink_is_busy('paused') = 0 THEN
            RAISE EXCEPTION 'reader finished without reaching scoring pause';
        END IF;
        IF clock_timestamp() >= deadline THEN
            RAISE EXCEPTION 'timed out waiting for scoring pause';
        END IF;
        PERFORM pg_sleep(0.01);
    END LOOP;
END $$;
-- Returns once the session is idle, or the pg_textsearch lock it waits on.
CREATE FUNCTION pg_temp.await_idle(session text) RETURNS text
LANGUAGE plpgsql AS $$
DECLARE
    deadline timestamptz := clock_timestamp() + interval '30 seconds';
    wait_type text;
    wait_name text;
BEGIN
    LOOP
        IF dblink_is_busy(session) = 0 THEN
            RETURN 'idle';
        END IF;
        PERFORM pg_stat_clear_snapshot();
        SELECT wait_event_type, wait_event INTO wait_type, wait_name
        FROM pg_stat_activity JOIN scoring_sessions USING (pid)
        WHERE name = session;
        IF wait_type = 'LWLock' AND wait_name LIKE 'tapir%' THEN
            RETURN 'blocked on ' || wait_name;
        END IF;
        IF clock_timestamp() >= deadline THEN
            RETURN format('stuck: %s/%s', wait_type, wait_name);
        END IF;
        PERFORM pg_sleep(0.01);
    END LOOP;
END $$;

SELECT dblink_send_query('paused', $q$
    SELECT array_agg(id ORDER BY id) FROM (
        SELECT id FROM scoring_readers
        ORDER BY body <@> to_bm25query('alpha', 'scoring_readers_idx')
        LIMIT 5) s
$q$);
SELECT pg_temp.await_scoring_pause();
SELECT dblink_connect('spiller', format(
    'host=%s port=%s dbname=%s',
    current_setting('unix_socket_directories'),
    current_setting('port'), current_database()));
INSERT INTO scoring_sessions
SELECT 'spiller', pid FROM dblink('spiller', 'SELECT pg_backend_pid()')
    AS t(pid int);
SELECT dblink_send_query('spiller',
    $q$SELECT bm25_spill_index('scoring_readers_idx') IS NOT NULL$q$);
SELECT pg_temp.await_idle('spiller') AS spill_while_paused;
SELECT injection_points_wakeup('pg-textsearch-scoring-source');
SELECT * FROM dblink_get_result('spiller') AS t(spilled bool);
SELECT * FROM dblink_get_result('spiller') AS t(spilled bool);
SELECT dblink_disconnect('spiller');
-- The paused reader still sees its pre-spill chain.
SELECT * FROM dblink_get_result('paused') AS t(ids int[]);
SELECT * FROM dblink_get_result('paused') AS t(ids int[]);

SELECT dblink_disconnect('paused');

DROP TABLE scoring_sessions;
DROP TABLE scoring_readers;
DROP EXTENSION dblink;
DROP EXTENSION injection_points;
DROP EXTENSION pg_textsearch;
