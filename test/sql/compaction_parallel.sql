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
CREATE TEMP TABLE compaction_parallel_before AS
SELECT bm25_level_counts('compaction_parallel_idx'::regclass) AS counts;

-- A parallel-safe wrapper must not bypass the mutator's parallel-mode
-- restriction.  The rejected call leaves the segment layout unchanged.
CREATE FUNCTION compaction_parallel_step() RETURNS boolean
    LANGUAGE plpgsql PARALLEL SAFE
    AS $$
BEGIN
    RETURN bm25_compact_step('compaction_parallel_idx'::regclass);
END
$$;
SET max_parallel_workers_per_gather = 1;
SET debug_parallel_query = on;
\set VERBOSITY terse
SELECT compaction_parallel_step();
\set VERBOSITY default
RESET debug_parallel_query;
RESET max_parallel_workers_per_gather;
DROP FUNCTION compaction_parallel_step();

SELECT bm25_level_counts('compaction_parallel_idx'::regclass) = before.counts
           AND bm25_needs_compaction('compaction_parallel_idx'::regclass)
       AS parallel_step_leaves_index_unchanged
FROM compaction_parallel_before before;
SELECT bm25_compact_step('compaction_parallel_idx'::regclass)
       AS direct_step_runs;

DROP TABLE compaction_parallel CASCADE;
DROP EXTENSION pg_textsearch CASCADE;
