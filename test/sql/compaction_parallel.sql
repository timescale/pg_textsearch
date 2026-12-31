CREATE EXTENSION IF NOT EXISTS pg_textsearch;

\pset format unaligned
SET client_min_messages = warning;
SET pg_textsearch.segments_per_level = 64;

CREATE TABLE compaction_parallel (id serial PRIMARY KEY, body text);
CREATE INDEX compaction_parallel_idx ON compaction_parallel
    USING bm25(body) WITH (text_config = 'english', compaction = 'manual');

DO $$
DECLARE
    n integer;
BEGIN
    FOR n IN 1..2 LOOP
        INSERT INTO compaction_parallel (body)
        VALUES (format('parallel compaction document %s', n));
        PERFORM bm25_spill_index('compaction_parallel_idx');
    END LOOP;
END
$$;

SET pg_textsearch.segments_per_level = 2;
INSERT INTO compaction_parallel (body)
VALUES ('pending document for parallel maintenance');
CREATE TEMP TABLE compaction_parallel_before AS
SELECT bm25_level_counts('compaction_parallel_idx'::regclass) AS counts,
       bm25_summarize_index('compaction_parallel_idx') AS summary;

-- A parallel-safe wrapper must not bypass any mutator's parallel-mode
-- restriction.
CREATE FUNCTION compaction_parallel_call(operation text) RETURNS void
    LANGUAGE plpgsql PARALLEL SAFE
    AS $$
DECLARE
    index_oid oid := 'compaction_parallel_idx'::regclass;
    database_oid oid;
    tablespace_oid oid;
    relfilenumber oid;
    owner_oid oid;
BEGIN
    CASE operation
        WHEN 'compact' THEN
            PERFORM bm25_compact(index_oid);
        WHEN 'compact_step' THEN
            PERFORM bm25_compact_step(index_oid);
        WHEN 'compact_step_if_current' THEN
            SELECT d.oid,
                   coalesce(nullif(c.reltablespace, 0), d.dattablespace),
                   pg_relation_filenode(c.oid),
                   c.relowner
            INTO database_oid, tablespace_oid, relfilenumber, owner_oid
            FROM pg_class c
            JOIN pg_database d ON d.datname = current_database()
            WHERE c.oid = index_oid;
            PERFORM bm25_compact_step_if_current(
                index_oid, database_oid, tablespace_oid,
                relfilenumber, owner_oid);
        WHEN 'force_merge' THEN
            PERFORM bm25_force_merge('compaction_parallel_idx');
        WHEN 'spill' THEN
            PERFORM bm25_spill_index('compaction_parallel_idx');
    END CASE;
END
$$;
SET max_parallel_workers_per_gather = 1;
SET debug_parallel_query = on;
\set VERBOSITY terse
SELECT compaction_parallel_call('compact');
SELECT bm25_level_counts('compaction_parallel_idx'::regclass) = before.counts
           AND bm25_summarize_index('compaction_parallel_idx') = before.summary
       AS parallel_compact_leaves_index_unchanged
FROM compaction_parallel_before before;
SELECT compaction_parallel_call('compact_step');
SELECT bm25_level_counts('compaction_parallel_idx'::regclass) = before.counts
           AND bm25_summarize_index('compaction_parallel_idx') = before.summary
       AS parallel_step_leaves_index_unchanged
FROM compaction_parallel_before before;
SELECT compaction_parallel_call('compact_step_if_current');
SELECT bm25_level_counts('compaction_parallel_idx'::regclass) = before.counts
           AND bm25_summarize_index('compaction_parallel_idx') = before.summary
       AS parallel_current_step_leaves_index_unchanged
FROM compaction_parallel_before before;
SELECT compaction_parallel_call('force_merge');
SELECT bm25_level_counts('compaction_parallel_idx'::regclass) = before.counts
           AND bm25_summarize_index('compaction_parallel_idx') = before.summary
       AS parallel_force_merge_leaves_index_unchanged
FROM compaction_parallel_before before;
SELECT compaction_parallel_call('spill');
SELECT bm25_level_counts('compaction_parallel_idx'::regclass) = before.counts
           AND bm25_summarize_index('compaction_parallel_idx') = before.summary
       AS parallel_spill_leaves_index_unchanged
FROM compaction_parallel_before before;
\set VERBOSITY default
RESET debug_parallel_query;
RESET max_parallel_workers_per_gather;
DROP FUNCTION compaction_parallel_call(text);
SELECT bm25_compact_step('compaction_parallel_idx'::regclass)
       AS direct_step_runs;

DROP TABLE compaction_parallel CASCADE;
DROP EXTENSION pg_textsearch CASCADE;
