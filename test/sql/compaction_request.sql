CREATE EXTENSION IF NOT EXISTS pg_textsearch;

\pset format unaligned
SET client_min_messages = warning;
SET pg_textsearch.segments_per_level = 2;

SHOW pg_textsearch.background_compaction_schedule;

-- Legacy "off" remains accepted as an alias for manual mode.
CREATE TABLE legacy_off_docs (id serial PRIMARY KEY, body text);
CREATE INDEX legacy_off_docs_idx ON legacy_off_docs
    USING bm25(body)
    WITH (text_config = 'english', compaction = 'off');
SELECT reloptions @> ARRAY['compaction=off']
FROM pg_class WHERE oid = 'legacy_off_docs_idx'::regclass;
INSERT INTO legacy_off_docs (body)
SELECT 'legacy off one ' || i FROM generate_series(1, 20) i;
SELECT bm25_spill_index('legacy_off_docs_idx') IS NOT NULL;
INSERT INTO legacy_off_docs (body)
SELECT 'legacy off two ' || i FROM generate_series(1, 20) i;
SELECT bm25_spill_index('legacy_off_docs_idx') IS NOT NULL;
SELECT bm25_needs_compaction('legacy_off_docs_idx'::regclass)
       AS legacy_off_debt_remains;

-- The compaction policy and schedule are per-index options.
CREATE TABLE relopt_docs (id serial PRIMARY KEY, body text);
CREATE INDEX relopt_docs_idx ON relopt_docs
    USING bm25(body) WITH (text_config = 'english');
ALTER INDEX relopt_docs_idx SET (compaction = 'manual');
SELECT reloptions @> ARRAY['compaction=manual']
FROM pg_class WHERE oid = 'relopt_docs_idx'::regclass;

ALTER INDEX relopt_docs_idx
    SET (compaction_schedule = '17 * * * *');
SELECT reloptions @> ARRAY['compaction_schedule=17 * * * *']
FROM pg_class WHERE oid = 'relopt_docs_idx'::regclass;

-- The post-ALTER activation hook preserves IF EXISTS no-op semantics.
ALTER INDEX IF EXISTS missing_background_idx
    SET (compaction = 'background');
ALTER INDEX IF EXISTS missing_background_idx
    RESET (compaction_schedule);

-- Managed background mode requires pg_durable, but temporary indexes are
-- rejected before admission is attempted.
CREATE INDEX CONCURRENTLY relopt_background_idx ON relopt_docs
    USING bm25(body)
    WITH (text_config = 'english', compaction = 'background');
SELECT pg_catalog.to_regclass('relopt_background_idx') IS NULL
       AS rejected_cic_left_no_relation;
CREATE TEMP TABLE relopt_temp_docs (id integer, body text);
CREATE INDEX relopt_temp_background_idx ON relopt_temp_docs
    USING bm25(body)
    WITH (text_config = 'english', compaction = 'background');
CREATE INDEX CONCURRENTLY relopt_temp_background_cic_idx ON relopt_temp_docs
    USING bm25(body)
    WITH (text_config = 'english', compaction = 'background');

-- Manual mode leaves spill-time compaction debt in place.
CREATE TABLE manual_docs (id serial PRIMARY KEY, body text);
CREATE INDEX manual_docs_idx ON manual_docs
    USING bm25(body)
    WITH (text_config = 'english', compaction = 'manual');
INSERT INTO manual_docs (body)
SELECT 'manual one ' || i FROM generate_series(1, 20) i;
SELECT bm25_spill_index('manual_docs_idx') IS NOT NULL;
INSERT INTO manual_docs (body)
SELECT 'manual two ' || i FROM generate_series(1, 20) i;
SELECT bm25_spill_index('manual_docs_idx') IS NOT NULL;
SELECT bm25_needs_compaction('manual_docs_idx'::regclass)
       AS manual_debt_remains;

-- The final serial build batch gets the same inline policy as
-- intermediate batches.
SET max_parallel_maintenance_workers = 0;
SET maintenance_work_mem = '1MB';
CREATE TABLE final_build_docs (
    id integer PRIMARY KEY,
    body text
);
INSERT INTO final_build_docs
SELECT i, 'token' || i || ' ' || repeat(md5(i::text) || ' ', 8)
FROM generate_series(1, 10000) i;
CREATE INDEX final_build_docs_idx ON final_build_docs
    USING bm25(body) WITH (text_config = 'simple');
SELECT NOT bm25_needs_compaction('final_build_docs_idx'::regclass)
       AS final_build_batch_compacted;

-- CREATE INDEX honors manual mode, leaving its build batches uncompacted.
CREATE TABLE manual_build_docs (
    id integer PRIMARY KEY,
    body text
);
INSERT INTO manual_build_docs
SELECT i, 'token' || i || ' ' || repeat(md5(i::text) || ' ', 8)
FROM generate_series(1, 10000) i;
CREATE INDEX manual_build_docs_idx ON manual_build_docs
    USING bm25(body) WITH (text_config = 'simple', compaction = 'manual');
SELECT bm25_needs_compaction('manual_build_docs_idx'::regclass)
       AS manual_build_debt_remains;
RESET maintenance_work_mem;
RESET max_parallel_maintenance_workers;

-- Inline mode compacts synchronously.
CREATE TABLE inline_docs (id serial PRIMARY KEY, body text);
CREATE INDEX inline_docs_idx ON inline_docs
    USING bm25(body) WITH (text_config = 'english', compaction = 'inline');
INSERT INTO inline_docs (body)
SELECT 'inline one ' || i FROM generate_series(1, 20) i;
SELECT bm25_spill_index('inline_docs_idx') IS NOT NULL;
INSERT INTO inline_docs (body)
SELECT 'inline two ' || i FROM generate_series(1, 20) i;
SELECT bm25_spill_index('inline_docs_idx') IS NOT NULL;
SELECT NOT bm25_needs_compaction('inline_docs_idx'::regclass)
       AS inline_compacted;

RESET pg_textsearch.segments_per_level;
RESET client_min_messages;
DROP TABLE inline_docs CASCADE;
DROP TABLE manual_build_docs CASCADE;
DROP TABLE final_build_docs CASCADE;
DROP TABLE manual_docs CASCADE;
DROP TABLE relopt_docs CASCADE;
DROP TABLE legacy_off_docs CASCADE;
-- Internal reloption updates at the internal commits of REINDEX
-- CONCURRENTLY stay out of an enabled event trigger's command collection.
CREATE FUNCTION cr_ddl_end() RETURNS event_trigger
LANGUAGE plpgsql AS $$ BEGIN END $$;
CREATE EVENT TRIGGER cr_ddl_end ON ddl_command_end
EXECUTE FUNCTION cr_ddl_end();
CREATE TABLE cr_evt_docs (id int, body text);
INSERT INTO cr_evt_docs VALUES (1, 'hello world');
CREATE INDEX cr_evt_idx ON cr_evt_docs USING bm25 (body)
WITH (text_config = 'english');
ALTER TABLE cr_evt_idx SET (compaction = 'background');
SET client_min_messages = error;
REINDEX INDEX CONCURRENTLY cr_evt_idx;
RESET client_min_messages;
SELECT array_to_string(reloptions, ',') ~ 'compaction_lineage=' AS has_lineage
FROM pg_class WHERE relname = 'cr_evt_idx';
DROP EVENT TRIGGER cr_ddl_end;
DROP FUNCTION cr_ddl_end();
DROP TABLE cr_evt_docs;

DROP EXTENSION pg_textsearch CASCADE;
