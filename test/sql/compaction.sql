CREATE EXTENSION IF NOT EXISTS pg_textsearch;

\pset format unaligned
SET client_min_messages = warning;
SET pg_textsearch.segments_per_level = 64;

CREATE TABLE compaction_step (id serial PRIMARY KEY, body text);
CREATE TABLE compaction_full (id serial PRIMARY KEY, body text);
CREATE INDEX compaction_step_idx ON compaction_step
    USING bm25(body) WITH (text_config = 'english', compaction = 'manual');
CREATE INDEX compaction_full_idx ON compaction_full
    USING bm25(body) WITH (text_config = 'english', compaction = 'manual');
CREATE INDEX compaction_btree_idx ON compaction_step(id);
CREATE TABLE compaction_partitioned (id integer, body text)
    PARTITION BY RANGE (id);
CREATE TABLE compaction_partitioned_leaf
    PARTITION OF compaction_partitioned FOR VALUES FROM (0) TO (10);
CREATE INDEX compaction_partitioned_idx ON compaction_partitioned
    USING bm25(body) WITH (text_config = 'english');

-- New indexes expose all levels and have no compaction debt.
SELECT array_length(
           bm25_level_counts('compaction_step_idx'::regclass), 1) = 8
       AS has_all_levels;
SELECT bm25_needs_compaction('compaction_step_idx'::regclass)
       AS new_index_needs_compaction;

-- Runtime spill publishes under the per-index lock, then applies inline
-- compaction under a separately acquired maintenance lock.
CREATE TABLE compaction_inline (id serial PRIMARY KEY, body text);
CREATE INDEX compaction_inline_idx ON compaction_inline
    USING bm25(body) WITH (text_config = 'english');
SET pg_textsearch.segments_per_level = 2;
BEGIN;
DO $$
DECLARE
    n integer;
BEGIN
    FOR n IN 1..2 LOOP
        INSERT INTO compaction_inline (body)
        VALUES (format('inline spill document %s filler', n));
        PERFORM bm25_spill_index('compaction_inline_idx');
    END LOOP;
END
$$;
SELECT bm25_level_counts('compaction_inline_idx'::regclass) =
           ARRAY[0, 1, 0, 0, 0, 0, 0, 0]
       AS inline_policy_compacts_after_spill;
SELECT NOT EXISTS (
           SELECT 1
           FROM pg_locks
           WHERE pid = pg_backend_pid()
             AND locktype = 'object'
             AND classid = 'pg_am'::regclass
             AND objid = 'compaction_inline_idx'::regclass
             AND objsubid = 3
             AND mode = 'ExclusiveLock'
             AND granted
       ) AS inline_policy_releases_maintenance_lock;
COMMIT;
DROP TABLE compaction_inline CASCADE;
SET pg_textsearch.segments_per_level = 64;

-- Non-bm25 relations are rejected.
SELECT bm25_level_counts('compaction_btree_idx'::regclass);
SELECT bm25_level_counts('compaction_step'::regclass);
SELECT bm25_spill_index('compaction_btree_idx');
SELECT bm25_force_merge('compaction_btree_idx');
SELECT bm25_spill_index('compaction_step');
SELECT bm25_force_merge('compaction_step');

-- Partitioned parents have no storage; their physical leaves remain usable.
SELECT bm25_level_counts('compaction_partitioned_idx'::regclass);
SELECT bm25_compact('compaction_partitioned_idx'::regclass);
SELECT bm25_compact_step('compaction_partitioned_idx'::regclass);
SELECT bm25_needs_compaction('compaction_partitioned_idx'::regclass);
SELECT bm25_spill_index('compaction_partitioned_idx');
SELECT bm25_force_merge('compaction_partitioned_idx');
SELECT bm25_summarize_index('compaction_partitioned_idx');
SELECT bm25_dump_index('compaction_partitioned_idx');
SELECT bm25_pending_free_pages('compaction_partitioned_idx');
SELECT * FROM bm25_memtable_chain('compaction_partitioned_idx');
SELECT * FROM bm25_memtable_dead_pages('compaction_partitioned_idx');
SELECT * FROM bm25_cache_cold_build('compaction_partitioned_idx');
SELECT * FROM bm25_cache_apply_to_tail('compaction_partitioned_idx');
SELECT bm25_cache_bump_spill_generation('compaction_partitioned_idx');
SELECT bm25_cache_evict_largest('compaction_partitioned_idx');
SELECT bm25_test_cache_source('compaction_partitioned_idx', 'none');
SELECT bm25_test_chain_source('compaction_partitioned_idx', 'none');
SELECT bm25_test_recycle_tombstone_head('compaction_partitioned_idx');
SELECT bm25_test_corrupt_tombstone_head('compaction_partitioned_idx');
SELECT * FROM bm25_test_metapage_fields('compaction_partitioned_idx');
SELECT * FROM bm25_test_score_fields('compaction_partitioned_idx', '0:1:run');
SELECT array_length(bm25_level_counts(i.inhrelid), 1) = 8
       AS partition_leaf_counts_supported
FROM pg_inherits i
WHERE i.inhparent = 'compaction_partitioned_idx'::regclass;
SELECT bm25_compact(i.inhrelid)
FROM pg_inherits i
WHERE i.inhparent = 'compaction_partitioned_idx'::regclass;
SELECT NOT bm25_compact_step(i.inhrelid)
       AND NOT bm25_needs_compaction(i.inhrelid)
       AS partition_leaf_compaction_supported
FROM pg_inherits i
WHERE i.inhparent = 'compaction_partitioned_idx'::regclass;

-- Construct identical four-segment layouts without inline compaction.
DO $$
DECLARE
    n integer;
BEGIN
    FOR n IN 1..4 LOOP
        INSERT INTO compaction_step (body)
        SELECT format('step batch %s document %s filler', n, i)
        FROM generate_series(1, 20) i;
        INSERT INTO compaction_full (body)
        SELECT format('full batch %s document %s filler', n, i)
        FROM generate_series(1, 20) i;
        PERFORM bm25_spill_index('compaction_step_idx');
        PERFORM bm25_spill_index('compaction_full_idx');
    END LOOP;
END
$$;

SET pg_textsearch.segments_per_level = 2;
SELECT bm25_level_counts('compaction_step_idx'::regclass) =
           ARRAY[4, 0, 0, 0, 0, 0, 0, 0]
       AND bm25_needs_compaction('compaction_step_idx'::regclass)
       AS step_starts_with_debt;

UPDATE pg_catalog.pg_class
SET reloptions = array_replace(
        reloptions, 'compaction=manual', 'compaction=background')
WHERE oid = 'compaction_step_idx'::regclass;
SELECT d.oid AS db_oid,
       c.oid AS index_oid,
       coalesce(nullif(c.reltablespace, 0), d.dattablespace) AS spc_oid,
       pg_relation_filenode(c.oid) AS relfilenumber,
       c.relowner AS owner_oid
FROM pg_class c
JOIN pg_database d ON d.datname = current_database()
WHERE c.oid = 'compaction_step_idx'::regclass
\gset target_

-- Stale physical identities are rejected without touching the live index.
SELECT NOT bm25_compact_step_if_current(
               :target_index_oid::oid, 0::oid, :target_spc_oid::oid,
               :target_relfilenumber::oid, :target_owner_oid::oid)
       AND NOT bm25_compact_step_if_current(
               :target_index_oid::oid, :target_db_oid::oid, 0::oid,
               :target_relfilenumber::oid, :target_owner_oid::oid)
       AND NOT bm25_compact_step_if_current(
               :target_index_oid::oid, :target_db_oid::oid,
               :target_spc_oid::oid, 0::oid, :target_owner_oid::oid)
       AND NOT bm25_compact_step_if_current(
               :target_index_oid::oid, :target_db_oid::oid,
               :target_spc_oid::oid, :target_relfilenumber::oid, 0::oid)
       AS stale_step_targets_rejected;

-- Permanent-index mutators reject read-only transactions.
BEGIN READ ONLY;
SELECT bm25_compact('compaction_step_idx'::regclass);
ROLLBACK;
BEGIN READ ONLY;
SELECT bm25_compact_step('compaction_step_idx'::regclass);
ROLLBACK;

-- In this layout one pass happens to merge exactly one batch.  A pass is
-- not limited to one batch in general; it may span several, and may pull
-- in further batches to unblock a destination level.
SELECT bm25_compact_step_if_current(
           :target_index_oid::oid, :target_db_oid::oid,
           :target_spc_oid::oid, :target_relfilenumber::oid,
           :target_owner_oid::oid)
       AS one_batch_ran;
SELECT bm25_level_counts('compaction_step_idx'::regclass) =
           ARRAY[2, 1, 0, 0, 0, 0, 0, 0]
       AND bm25_needs_compaction('compaction_step_idx'::regclass)
       AS one_batch_only;

-- Repeated steps converge, then report that no batch ran.
CREATE TEMP TABLE compaction_step_result (steps integer);
DO $$
DECLARE
    step_count integer := 0;
BEGIN
    WHILE bm25_needs_compaction('compaction_step_idx'::regclass) LOOP
        step_count := step_count + 1;
        IF step_count > 100 THEN
            RAISE EXCEPTION 'bm25_compact_step did not terminate';
        END IF;
        IF NOT bm25_compact_step('compaction_step_idx'::regclass) THEN
            RAISE EXCEPTION 'bm25_needs_compaction disagrees with step';
        END IF;
    END LOOP;
    INSERT INTO compaction_step_result VALUES (step_count);
END
$$;
SELECT steps = 2 AS step_split_cascade
FROM compaction_step_result;
SELECT NOT bm25_needs_compaction('compaction_step_idx'::regclass)
       AND NOT bm25_compact_step('compaction_step_idx'::regclass)
       AS step_converged;

-- Whole-index compaction reaches the same terminal layout.
SELECT bm25_compact('compaction_full_idx'::regclass);
SELECT NOT bm25_needs_compaction('compaction_full_idx'::regclass)
       AND bm25_level_counts('compaction_step_idx'::regclass) =
           bm25_level_counts('compaction_full_idx'::regclass)
       AS full_compaction_converged;
SELECT count(*) = 80 AS step_preserves_documents
FROM (
    SELECT 1
    FROM compaction_step
    ORDER BY body <@> to_bm25query('filler', 'compaction_step_idx')
) ranked;
SELECT count(*) = 80 AS full_preserves_documents
FROM (
    SELECT 1
    FROM compaction_full
    ORDER BY body <@> to_bm25query('filler', 'compaction_full_idx')
) ranked;

-- Background workers validate mode and physical identity without writing.
CREATE TABLE compaction_background_target (id integer, body text);
CREATE INDEX compaction_background_target_idx
    ON compaction_background_target USING bm25(body)
    WITH (text_config = 'english', compaction = 'manual');
DO $$
DECLARE
    n integer;
BEGIN
    FOR n IN 1..4 LOOP
        INSERT INTO compaction_background_target (body)
        SELECT format('background batch %s document %s', n, i)
        FROM generate_series(1, 20) i;
        PERFORM bm25_spill_index('compaction_background_target_idx');
    END LOOP;
END
$$;
UPDATE pg_catalog.pg_class
SET reloptions = pg_catalog.array_replace(
        reloptions, 'compaction=manual', 'compaction=background')
WHERE oid = 'compaction_background_target_idx'::regclass;
SELECT d.oid AS db_oid,
       c.oid AS index_oid,
       coalesce(nullif(c.reltablespace, 0), d.dattablespace) AS spc_oid,
       pg_relation_filenode(c.oid) AS relfilenumber,
       c.relowner AS owner_oid
FROM pg_class c
JOIN pg_database d ON d.datname = current_database()
WHERE c.oid = 'compaction_background_target_idx'::regclass
\gset background_
SELECT bm25_background_target_is_current(
           :background_index_oid::oid, :background_db_oid::oid,
           :background_spc_oid::oid, :background_relfilenumber::oid,
           :background_owner_oid::oid)
       AS background_target_is_current;
ALTER INDEX compaction_background_target_idx
    SET (compaction = 'manual');
SELECT NOT bm25_background_target_is_current(
               :background_index_oid::oid, :background_db_oid::oid,
               :background_spc_oid::oid, :background_relfilenumber::oid,
               :background_owner_oid::oid)
       AS manual_target_is_not_current;
SELECT NOT bm25_compact_step_if_current(
               :background_index_oid::oid, :background_db_oid::oid,
               :background_spc_oid::oid, :background_relfilenumber::oid,
               :background_owner_oid::oid)
       AND bm25_level_counts('compaction_background_target_idx'::regclass) =
           ARRAY[4, 0, 0, 0, 0, 0, 0, 0]
       AS manual_target_is_not_compacted;

-- Inspection is public, but only the index owner may mutate it.
DO $$
BEGIN
    IF EXISTS (SELECT 1 FROM pg_roles WHERE rolname = 'compaction_user') THEN
        EXECUTE 'REASSIGN OWNED BY compaction_user TO CURRENT_USER';
        EXECUTE 'DROP OWNED BY compaction_user CASCADE';
        DROP ROLE compaction_user;
    END IF;
END
$$;
CREATE ROLE compaction_user LOGIN;
GRANT USAGE ON SCHEMA public TO compaction_user;
SET ROLE compaction_user;
SELECT array_length(
           bm25_level_counts('compaction_step_idx'::regclass), 1) = 8
       AS nonowner_can_inspect;
SELECT bm25_needs_compaction('compaction_step_idx'::regclass)
       AS nonowner_can_check;
SELECT bm25_compact('compaction_step_idx'::regclass);
SELECT bm25_compact_step('compaction_step_idx'::regclass);
SELECT bm25_compact_step_if_current(
           :target_index_oid::oid, :target_db_oid::oid,
           :target_spc_oid::oid, :target_relfilenumber::oid,
           :target_owner_oid::oid);
SELECT bm25_background_target_is_current(
           :background_index_oid::oid, :background_db_oid::oid,
           :background_spc_oid::oid, :background_relfilenumber::oid,
           :background_owner_oid::oid);
RESET ROLE;
DROP OWNED BY compaction_user CASCADE;
DROP ROLE compaction_user;
DROP TABLE compaction_background_target CASCADE;

-- Local temporary indexes remain mutable in read-only transactions.
SET pg_textsearch.segments_per_level = 64;
CREATE TEMP TABLE compaction_temp_step (id serial, body text);
CREATE TEMP TABLE compaction_temp_full (id serial, body text);
CREATE INDEX compaction_temp_step_idx ON compaction_temp_step
    USING bm25(body) WITH (text_config = 'english', compaction = 'manual');
CREATE INDEX compaction_temp_full_idx ON compaction_temp_full
    USING bm25(body) WITH (text_config = 'english', compaction = 'manual');
DO $$
DECLARE
    n integer;
BEGIN
    FOR n IN 1..2 LOOP
        INSERT INTO compaction_temp_step (body)
        VALUES (format('temporary step document %s filler', n));
        INSERT INTO compaction_temp_full (body)
        VALUES (format('temporary full document %s filler', n));
        PERFORM bm25_spill_index('compaction_temp_step_idx');
        PERFORM bm25_spill_index('compaction_temp_full_idx');
    END LOOP;
END
$$;
SET pg_textsearch.segments_per_level = 2;
BEGIN READ ONLY;
SELECT bm25_compact_step('compaction_temp_step_idx'::regclass)
       AS temp_step_ran;
SELECT bm25_compact('compaction_temp_full_idx'::regclass);
COMMIT;
SELECT NOT bm25_needs_compaction('compaction_temp_step_idx'::regclass)
       AND NOT bm25_needs_compaction(
           'compaction_temp_full_idx'::regclass)
       AS temp_indexes_converged;

-- A published pass is a physical change, so ROLLBACK does not undo it.
-- A caller must not treat a step as transactional work.
CREATE TABLE compaction_rollback (id serial, body text);
CREATE INDEX compaction_rollback_idx ON compaction_rollback
    USING bm25(body) WITH (text_config = 'english', compaction = 'manual');
SET pg_textsearch.segments_per_level = 64;
DO $$
DECLARE
    n integer;
BEGIN
    FOR n IN 1..4 LOOP
        INSERT INTO compaction_rollback (body)
        VALUES (format('rollback document %s filler', n));
        PERFORM bm25_spill_index('compaction_rollback_idx');
    END LOOP;
END
$$;
SET pg_textsearch.segments_per_level = 2;
CREATE TEMP TABLE compaction_rollback_before AS
SELECT bm25_level_counts('compaction_rollback_idx'::regclass) AS counts;
BEGIN;
SELECT bm25_compact_step('compaction_rollback_idx'::regclass)
       AS rollback_step_ran;
ROLLBACK;
SELECT bm25_level_counts('compaction_rollback_idx'::regclass)
           <> before.counts
       AS rollback_does_not_undo_a_published_pass
FROM compaction_rollback_before before;
DROP TABLE compaction_rollback CASCADE;

-- A level can sit at the segment threshold with nothing to compact:
-- every candidate group already exceeds max_segment_size, and an
-- over-budget segment is an uncombinable singleton.  This is not
-- compaction debt, and bm25_needs_compaction() reports false so a
-- scheduler looping on it does not spin.
CREATE TABLE compaction_unreducible (id bigint PRIMARY KEY, body text);
CREATE INDEX compaction_unreducible_idx ON compaction_unreducible
    USING bm25(body) WITH (text_config = 'simple');
SET pg_textsearch.max_segment_size = '1MB';
SET pg_textsearch.memtable_pages_threshold = 0;
SET pg_textsearch.bulk_load_threshold = 0;
SET pg_textsearch.segments_per_level = 2;
DO $$
DECLARE
    batch integer;
BEGIN
    FOR batch IN 0..1 LOOP
        INSERT INTO compaction_unreducible
        SELECT batch * 2000 + gs,
               'common ' || repeat(md5((batch * 2000 + gs)::text), 32)
        FROM generate_series(1, 2000) gs;
        PERFORM bm25_spill_index('compaction_unreducible_idx');
    END LOOP;
END
$$;
SELECT bm25_level_counts('compaction_unreducible_idx'::regclass) =
           ARRAY[2, 0, 0, 0, 0, 0, 0, 0]
       AS unreducible_level_is_at_threshold;
SELECT NOT bm25_needs_compaction('compaction_unreducible_idx'::regclass)
       AS unreducible_level_reports_no_work;
SELECT bm25_compact_step('compaction_unreducible_idx'::regclass)
       AS unreducible_step_declines;
SELECT bm25_compact('compaction_unreducible_idx'::regclass);
SELECT bm25_level_counts('compaction_unreducible_idx'::regclass) =
           ARRAY[2, 0, 0, 0, 0, 0, 0, 0]
       AS unreducible_full_is_a_noop;
SELECT count(*) = 4000 AS unreducible_preserves_documents
FROM (
    SELECT 1
    FROM compaction_unreducible
    ORDER BY body <@> to_bm25query('common', 'compaction_unreducible_idx')
    LIMIT 5000
) ranked;
RESET pg_textsearch.max_segment_size;
RESET pg_textsearch.memtable_pages_threshold;
RESET pg_textsearch.bulk_load_threshold;
DROP TABLE compaction_unreducible CASCADE;

-- A pass must not copy segments it cannot combine.  Spills prepend, so
-- a level reads newest-first and its oldest, largest runs sit at the
-- tail.  Here two fresh small segments head a 2MB run that is already
-- over max_segment_size: the pair merges, and the run is handed back
-- instead of being rewritten to say the same thing in a new place.
--
-- The handback is visible as a level count: a retained segment keeps
-- its level, while a rewritten one is promoted.  Without the trim this
-- ends at [0, 2, ...] with the run copied to a fresh block, and the
-- index grows by the full size of the run rather than by the pair.
CREATE TABLE compaction_uncombinable_tail (id bigint PRIMARY KEY, body text);
CREATE INDEX compaction_uncombinable_tail_idx ON compaction_uncombinable_tail
    USING bm25(body) WITH (text_config = 'simple', compaction = 'manual');
SET pg_textsearch.memtable_pages_threshold = 0;
SET pg_textsearch.bulk_load_threshold = 0;
SET pg_textsearch.max_segment_size = '1MB';
-- Manual mode preserves the layout until the explicit pass.
SET pg_textsearch.segments_per_level = 64;
INSERT INTO compaction_uncombinable_tail
SELECT gs, 'common ' || repeat(md5(gs::text), 32)
FROM generate_series(1, 2000) gs;
SELECT bm25_spill_index('compaction_uncombinable_tail_idx') > 0
       AS tail_run_spilled;
INSERT INTO compaction_uncombinable_tail
SELECT 100000 + gs, 'common small ' || gs FROM generate_series(1, 20) gs;
SELECT bm25_spill_index('compaction_uncombinable_tail_idx') > 0
       AS head_pair_first_spilled;
INSERT INTO compaction_uncombinable_tail
SELECT 200000 + gs, 'common small ' || gs FROM generate_series(1, 20) gs;
SELECT bm25_spill_index('compaction_uncombinable_tail_idx') > 0
       AS head_pair_second_spilled;
SET pg_textsearch.segments_per_level = 3;
SELECT bm25_level_counts('compaction_uncombinable_tail_idx'::regclass) =
           ARRAY[3, 0, 0, 0, 0, 0, 0, 0]
       AS tail_level_is_at_threshold;
CREATE TEMP TABLE compaction_tail_before AS
SELECT pg_relation_size('compaction_uncombinable_tail_idx') AS bytes;
SELECT bm25_compact('compaction_uncombinable_tail_idx'::regclass);
SELECT bm25_level_counts('compaction_uncombinable_tail_idx'::regclass) =
           ARRAY[1, 1, 0, 0, 0, 0, 0, 0]
       AS tail_run_retained_at_its_level;
SELECT pg_relation_size('compaction_uncombinable_tail_idx') - before.bytes
           < 1024 * 1024
       AS tail_run_was_not_copied
FROM compaction_tail_before before;
SELECT count(*) = 2040 AS tail_preserves_documents
FROM (
    SELECT 1
    FROM compaction_uncombinable_tail
    ORDER BY body <@> to_bm25query(
        'common', 'compaction_uncombinable_tail_idx')
    LIMIT 5000
) ranked;
RESET pg_textsearch.max_segment_size;
RESET pg_textsearch.memtable_pages_threshold;
RESET pg_textsearch.bulk_load_threshold;
DROP TABLE compaction_uncombinable_tail CASCADE;


RESET pg_textsearch.segments_per_level;

-- Multi-field indexes participate in the same spill/build convergence as
-- single-field indexes: automatic compaction merges field-aware segments
-- and field-zero ranking survives.
SET pg_textsearch.segments_per_level = 64;
CREATE TABLE compaction_mf (id serial PRIMARY KEY, title text, body text);
CREATE INDEX compaction_mf_idx ON compaction_mf USING bm25 (
    title text_bm25_ops (text_config = 'simple'),
    body  text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'simple', compaction = 'manual');

DO $$
DECLARE
    n integer;
BEGIN
    FOR n IN 1..4 LOOP
        INSERT INTO compaction_mf (title, body)
        SELECT format('mf title batch %s document %s filler', n, i),
               format('mf body batch %s document %s filler', n, i)
        FROM generate_series(1, 20) i;
        PERFORM bm25_spill_index('compaction_mf_idx');
    END LOOP;
END
$$;

SET pg_textsearch.segments_per_level = 2;
SELECT bm25_level_counts('compaction_mf_idx'::regclass) =
           ARRAY[4, 0, 0, 0, 0, 0, 0, 0]
       AND bm25_needs_compaction('compaction_mf_idx'::regclass)
       AS mf_starts_with_debt;

SELECT bm25_compact('compaction_mf_idx'::regclass);
SELECT NOT bm25_needs_compaction('compaction_mf_idx'::regclass)
       AS mf_full_compaction_converged;

SELECT field_id, populated_docs, total_tokens
FROM bm25_test_metapage_fields('compaction_mf_idx')
ORDER BY field_id;

SELECT count(*) = 80 AS mf_preserves_documents
FROM (
    SELECT 1
    FROM compaction_mf
    ORDER BY title <@> to_bm25query('filler', 'compaction_mf_idx')
) ranked;

RESET pg_textsearch.segments_per_level;
DROP TABLE compaction_mf CASCADE;

-- Automatic convergence: multi-field spills run the same inline compaction
-- step from tp_finish_spill() as single-field spills, so repeated spills
-- promote segments instead of accumulating L0 debt.  Asserted at the
-- segment level: a restored multi-field early return would leave four L0
-- segments here.
SET pg_textsearch.segments_per_level = 2;
CREATE TABLE compaction_mf_auto (id serial PRIMARY KEY, title text, body text);
CREATE INDEX compaction_mf_auto_idx ON compaction_mf_auto USING bm25 (
    title text_bm25_ops (text_config = 'simple'),
    body  text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'simple');

DO $$
DECLARE
    n integer;
BEGIN
    FOR n IN 1..4 LOOP
        INSERT INTO compaction_mf_auto (title, body)
        SELECT format('mf auto title batch %s document %s filler', n, i),
               format('mf auto body batch %s document %s filler', n, i)
        FROM generate_series(1, 20) i;
        PERFORM bm25_spill_index('compaction_mf_auto_idx');
    END LOOP;
END
$$;

SELECT bm25_level_counts('compaction_mf_auto_idx'::regclass) AS mf_auto_levels;

SELECT (bm25_level_counts('compaction_mf_auto_idx'::regclass))[1] = 0
       AND NOT bm25_needs_compaction('compaction_mf_auto_idx'::regclass)
       AS mf_auto_spill_converged;

SELECT count(*) = 80 AS mf_auto_preserves_documents
FROM (
    SELECT 1
    FROM compaction_mf_auto
    ORDER BY title <@> to_bm25query('filler', 'compaction_mf_auto_idx')
) ranked;

RESET pg_textsearch.segments_per_level;
DROP TABLE compaction_mf_auto CASCADE;
DROP TABLE compaction_partitioned CASCADE;
DROP TABLE compaction_full CASCADE;
DROP TABLE compaction_step CASCADE;
SELECT NOT bm25_compact_step_if_current(
               :target_index_oid::oid, :target_db_oid::oid,
               :target_spc_oid::oid, :target_relfilenumber::oid,
               :target_owner_oid::oid)
       AS dropped_step_target_rejected;
DROP EXTENSION pg_textsearch CASCADE;
