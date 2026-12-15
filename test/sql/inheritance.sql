-- Test BM25 index behavior with table inheritance

-- Load pg_textsearch extension
CREATE EXTENSION IF NOT EXISTS pg_textsearch;

-- =============================================================================
-- Test 1: PostgreSQL native table inheritance
-- BM25 indexes on parent tables only index direct rows (ONLY semantics),
-- not inherited rows from child tables
-- =============================================================================
CREATE TABLE parent_docs (
    id SERIAL PRIMARY KEY,
    content TEXT
);

CREATE TABLE child_docs1 (
    category TEXT DEFAULT 'category1'
) INHERITS (parent_docs);

CREATE TABLE child_docs2 (
    category TEXT DEFAULT 'category2'
) INHERITS (parent_docs);

-- Insert data into child tables
INSERT INTO child_docs1 (content) VALUES
    ('The quick brown fox jumps over the lazy dog'),
    ('PostgreSQL inheritance allows tables to share structure');

INSERT INTO child_docs2 (content) VALUES
    ('Database normalization reduces redundancy'),
    ('Indexes help improve query performance');

-- Verify parent sees inherited data
SELECT COUNT(*) as parent_count FROM parent_docs;
SELECT COUNT(*) as parent_only_count FROM ONLY parent_docs;

-- BM25 index on parent only indexes direct rows (0 documents)
\set VERBOSITY terse
CREATE INDEX parent_bm25_idx ON parent_docs USING bm25(content)
    WITH (text_config='english');
\set VERBOSITY default

-- BM25 index on child table should work
CREATE INDEX child1_bm25_idx ON child_docs1 USING bm25(content)
    WITH (text_config='english');

-- Verify child index was created successfully with correct document count
SELECT bm25_dump_index('child1_bm25_idx')::text ~ 'total_docs: 2' as has_two_docs;

-- BM25 search on the child table returns its top hit.
SELECT content
FROM child_docs1
ORDER BY content <@> to_bm25query('postgresql inheritance', 'child1_bm25_idx')
LIMIT 1;

-- Cleanup inheritance test
DROP TABLE child_docs1 CASCADE;
DROP TABLE child_docs2 CASCADE;
DROP TABLE parent_docs CASCADE;

-- =============================================================================
-- Test 2: Regular tables (should work normally)
-- =============================================================================
CREATE TABLE regular_docs (
    id SERIAL PRIMARY KEY,
    content TEXT
);

INSERT INTO regular_docs (content) VALUES
    ('Regular table without inheritance'),
    ('Should work perfectly with BM25');

-- BM25 index on regular table should work
CREATE INDEX regular_bm25_idx ON regular_docs USING bm25(content)
    WITH (text_config='english');

-- Verify regular index works
SELECT bm25_dump_index('regular_bm25_idx')::text ~ 'total_docs: 2' as has_two_docs;

-- Cleanup
DROP TABLE regular_docs CASCADE;

-- =============================================================================
-- Test 3: An inherited row uses its physical table's BM25 index.
-- =============================================================================
CREATE TABLE inh_parent (
    id SERIAL PRIMARY KEY,
    content TEXT
);

CREATE TABLE inh_child (
    category TEXT DEFAULT 'cat1'
) INHERITS (inh_parent);

-- Insert data only into child
INSERT INTO inh_child (content) VALUES
    ('the quick brown fox jumps over the lazy dog'),
    ('postgresql full text search engine'),
    ('database query optimization techniques'),
    ('information retrieval and ranking');

-- Create BM25 index on parent (will have 0 docs since data is in child)
\set VERBOSITY terse
CREATE INDEX inh_parent_bm25 ON inh_parent USING bm25(content)
    WITH (text_config='english');
\set VERBOSITY default

-- Create BM25 index on child (will have the actual data)
CREATE INDEX inh_child_bm25 ON inh_child USING bm25(content)
    WITH (text_config='english');

-- Query via parent index — should fall back to child index.
-- ORDER BY lets the planner resolve the parent's ordered index scan.
SELECT content,
       content <@> to_bm25query('fox', 'inh_parent_bm25') AS score
FROM inh_parent
ORDER BY content <@> to_bm25query('fox', 'inh_parent_bm25')
LIMIT 3;

-- Standalone scoring against the storage-less parent.  Deliberately no
-- ORDER BY: that is what forces the standalone path (the documented
-- exception for tests whose target *is* standalone scoring).
-- The row's tableoid identifies the child index; non-matches score 0.
-- The plan assertion guards against this silently becoming an index
-- scan, which is how the query above stopped covering this path.
EXPLAIN (COSTS OFF)
SELECT content, content <@> to_bm25query('fox', 'inh_parent_bm25')
FROM inh_parent;

SELECT content, round((content <@>
           to_bm25query('fox', 'inh_parent_bm25'))::numeric, 4) AS score
FROM inh_parent
ORDER BY content;

-- Cleanup
DROP TABLE inh_child CASCADE;
DROP TABLE inh_parent CASCADE;

-- =============================================================================
-- Test 4: Inheritance with dropped columns (attnum drift)
-- When a parent table has dropped columns, child tables created after
-- the drop get different physical attnum values for the same logical
-- column. BM25 index matching must handle this by comparing column
-- names rather than raw attnums. (GitHub issue #288)
-- =============================================================================

-- 4a: Index scan path (tests indexes_match_by_attribute in scan.c)
CREATE TABLE drift_parent (
    id SERIAL PRIMARY KEY,
    extra_col TEXT,
    content TEXT
);

-- Insert data into parent before dropping column
INSERT INTO drift_parent (extra_col, content) VALUES
    ('filler', 'the quick brown fox jumps over the lazy dog'),
    ('filler', 'postgresql full text search engine');

-- Drop a column to create an attnum gap in the parent
ALTER TABLE drift_parent DROP COLUMN extra_col;

-- Create child AFTER the column drop.  The child will NOT inherit the
-- dropped-column slot, so "content" gets a different attnum than in
-- the parent.
CREATE TABLE drift_child () INHERITS (drift_parent);

INSERT INTO drift_child (content) VALUES
    ('memory store retrieval and caching layer'),
    ('database query optimization techniques');

-- Create BM25 indexes on both parent and child
\set VERBOSITY terse
CREATE INDEX drift_parent_bm25 ON drift_parent USING bm25(content)
    WITH (text_config='english');
\set VERBOSITY default
CREATE INDEX drift_child_bm25 ON drift_child USING bm25(content)
    WITH (text_config='english');

-- Verify attnum drift exists: parent content attnum != child content attnum
SELECT
    (SELECT indkey[0] FROM pg_index
     WHERE indexrelid = 'drift_parent_bm25'::regclass) AS parent_attnum,
    (SELECT indkey[0] FROM pg_index
     WHERE indexrelid = 'drift_child_bm25'::regclass) AS child_attnum,
    (SELECT indkey[0] FROM pg_index
     WHERE indexrelid = 'drift_parent_bm25'::regclass) <>
    (SELECT indkey[0] FROM pg_index
     WHERE indexrelid = 'drift_child_bm25'::regclass) AS attnums_differ;

-- Index scan through parent should work despite attnum mismatch.
-- Before the fix, this failed with "tpquery index mismatch".
SET enable_seqscan = off;
SELECT id, content <@> 'fox' AS score
FROM drift_parent
ORDER BY content <@> 'fox'
LIMIT 3;
RESET enable_seqscan;

-- Cleanup
DROP TABLE drift_child CASCADE;
DROP TABLE drift_parent CASCADE;

-- 4b: Child index resolution must also tolerate attnum drift.
CREATE TABLE drift2_parent (
    id SERIAL PRIMARY KEY,
    extra_col TEXT,
    content TEXT
);

ALTER TABLE drift2_parent DROP COLUMN extra_col;

CREATE TABLE drift2_child () INHERITS (drift2_parent);
INSERT INTO drift2_child (content) VALUES
    ('the quick brown fox jumps over the lazy dog'),
    ('postgresql full text search engine'),
    ('database query optimization techniques'),
    ('information retrieval and ranking');

\set VERBOSITY terse
CREATE INDEX drift2_parent_bm25 ON drift2_parent USING bm25(content)
    WITH (text_config='english');
\set VERBOSITY default
CREATE INDEX drift2_child_bm25 ON drift2_child USING bm25(content)
    WITH (text_config='english');

-- Verify attnum drift
SELECT
    (SELECT indkey[0] FROM pg_index
     WHERE indexrelid = 'drift2_parent_bm25'::regclass) <>
    (SELECT indkey[0] FROM pg_index
     WHERE indexrelid = 'drift2_child_bm25'::regclass) AS attnums_differ;

-- Query via parent index — should fall back to child index for scoring
SELECT content,
       content <@> to_bm25query('fox', 'drift2_parent_bm25') AS score
FROM drift2_parent
ORDER BY content <@> to_bm25query('fox', 'drift2_parent_bm25')
LIMIT 3;

-- Cleanup
DROP TABLE drift2_child CASCADE;
DROP TABLE drift2_parent CASCADE;

-- A child index scored differently cannot stand in for the parent index.
CREATE TABLE ip(id int, title text);
INSERT INTO ip VALUES (1, 'running shoes'), (2, 'run fast');
CREATE TABLE ic() INHERITS (ip);
INSERT INTO ic VALUES (3, 'runs daily'), (4, 'walking only'), (5, 'run run');
CREATE INDEX ip_idx ON ip USING bm25 (title) WITH (text_config = 'english');
CREATE INDEX ic_simple ON ic USING bm25 (title)
    WITH (text_config = 'simple');
SET enable_seqscan = off;
-- Before the fix, this scored ic with ic_simple.
\set VERBOSITY terse
SELECT id, round((title <@> to_bm25query('run', 'ip_idx'))::numeric, 4) s
FROM ip ORDER BY title <@> to_bm25query('run', 'ip_idx'), id LIMIT 10;
\set VERBOSITY default
CREATE INDEX ic_en ON ic USING bm25 (title) WITH (text_config = 'english');
EXPLAIN (COSTS OFF)
SELECT id, round((title <@> to_bm25query('run', 'ip_idx'))::numeric, 4) s
FROM ip ORDER BY title <@> to_bm25query('run', 'ip_idx'), id LIMIT 10;
SELECT id, round((title <@> to_bm25query('run', 'ip_idx'))::numeric, 4) s
FROM ip ORDER BY title <@> to_bm25query('run', 'ip_idx'), id LIMIT 10;
RESET enable_seqscan;

-- Standalone scoring of an empty parent uses a matching child index.
CREATE TABLE ep(id int, title text);
CREATE TABLE ec() INHERITS (ep);
INSERT INTO ec VALUES (3, 'runs daily'), (4, 'walking only'), (5, 'run run');
CREATE INDEX ep_idx ON ep USING bm25 (title) WITH (text_config = 'english');
CREATE INDEX ec_simple ON ec USING bm25 (title)
    WITH (text_config = 'simple');
SET enable_indexscan = off;
SET enable_bitmapscan = off;
-- Before the fix, this scored ec with ec_simple.
\set VERBOSITY terse
SELECT id, round((title <@> to_bm25query('run', 'ep_idx'))::numeric, 4) s
FROM ep ORDER BY id;
\set VERBOSITY default
CREATE INDEX ec_en ON ec USING bm25 (title) WITH (text_config = 'english');
-- Before the fix, this still scored ec with ec_simple.
SELECT id, round((title <@> to_bm25query('run', 'ep_idx'))::numeric, 4) s
FROM ep ORDER BY id;
RESET enable_indexscan;
RESET enable_bitmapscan;
DROP TABLE ip, ep CASCADE;

-- A nonempty parent and its child use their own statistics in both plans.
CREATE TABLE ih_parent(id int, title text, body text);
-- The matching parent is not the first pg_inherits entry; key attnums shift.
CREATE TABLE ih_other(extra int);
CREATE TABLE ih_child() INHERITS (ih_other, ih_parent);
INSERT INTO ih_parent VALUES (1, 'other', 'other');
INSERT INTO ih_child(id, title, body) VALUES (2, 'needle', 'thread');
CREATE INDEX ih_parent_idx ON ih_parent USING bm25(title, body)
WITH (text_config = 'simple');
CREATE INDEX ih_child_idx ON ih_child USING bm25(title, body)
WITH (text_config = 'simple');
DO $$
DECLARE
    index_id int;
    heap_id int;
    index_score float8;
    heap_score float8;
    implicit_index_score float8;
    group_table oid;
BEGIN
    PERFORM set_config('enable_seqscan', 'off', true);
    SELECT id, title <@> bm25_query('ih_parent_idx', bm25_field(1, 'needle'))
    INTO index_id, index_score FROM ih_parent
    ORDER BY title <@> bm25_query('ih_parent_idx', bm25_field(1, 'needle'))
    LIMIT 1;
    SELECT title <@> 'needle' AS s INTO implicit_index_score FROM ih_parent
    ORDER BY s LIMIT 1;
    PERFORM set_config('enable_seqscan', 'on', true);
    PERFORM set_config('enable_indexscan', 'off', true);
    PERFORM set_config('enable_bitmapscan', 'off', true);
    SELECT id, title <@> bm25_query('ih_parent_idx', bm25_field(1, 'needle'))
    INTO heap_id, heap_score FROM ih_parent
    ORDER BY title <@> bm25_query('ih_parent_idx', bm25_field(1, 'needle'))
    LIMIT 1;
    IF index_id IS DISTINCT FROM 2 OR heap_id IS DISTINCT FROM index_id OR
       heap_score IS DISTINCT FROM index_score THEN
        RAISE EXCEPTION 'inheritance score mismatch: (%, %) vs (%, %)',
            index_id, index_score, heap_id, heap_score;
    END IF;
    SELECT id, title <@> 'needle' AS s INTO heap_id, heap_score FROM ih_parent
    ORDER BY s LIMIT 1;
    IF heap_id IS DISTINCT FROM 2 OR (heap_score < 0) IS NOT TRUE OR
       heap_score IS DISTINCT FROM implicit_index_score THEN
        RAISE EXCEPTION 'implicit inheritance score mismatch: (%, %) vs %',
            heap_id, heap_score, implicit_index_score;
    END IF;
    SELECT tableoid::regclass, title <@> bm25_query(
        'ih_parent_idx', bm25_field(1, 'needle')) AS s
    INTO group_table, heap_score FROM ih_parent
    GROUP BY title, tableoid ORDER BY s LIMIT 1;
    IF group_table IS DISTINCT FROM 'ih_child'::regclass OR
       heap_score IS DISTINCT FROM index_score THEN
        RAISE EXCEPTION 'grouped tableoid lost its physical score';
    END IF;
    SELECT tableoid, title <@> bm25_query(
        'ih_parent_idx', bm25_field(2, 'thread')) AS s
    INTO group_table, heap_score FROM ih_parent
    GROUP BY title, body, tableoid ORDER BY s LIMIT 1;
    IF group_table IS DISTINCT FROM 'ih_child'::regclass OR
       heap_score IS DISTINCT FROM index_score THEN
        RAISE EXCEPTION 'grouped later field used parent statistics';
    END IF;
    SELECT title <@> bm25_query('ih_parent_idx', bm25_field(2, 'thread')) AS s
    INTO heap_score FROM ONLY ih_child ORDER BY s LIMIT 1;
    IF heap_score IS DISTINCT FROM index_score THEN
        RAISE EXCEPTION 'direct child did not carry its later field';
    END IF;
    SELECT id, title <@> bm25_query('ih_parent_idx', bm25_field(1, 'needle'))
    INTO heap_id, heap_score FROM ih_parent GROUP BY 1, 2 ORDER BY 2 LIMIT 1;
    IF heap_id IS DISTINCT FROM index_id OR
       heap_score IS DISTINCT FROM index_score THEN
        RAISE EXCEPTION 'grouped inheritance score mismatch';
    END IF;
    SELECT title <@> bm25_query('ih_parent_idx', bm25_field(1, 'needle'))
    INTO heap_score FROM ONLY ih_parent ORDER BY 1 LIMIT 1;
    IF heap_score IS DISTINCT FROM 0::float8 THEN
        RAISE EXCEPTION 'ONLY parent used child statistics';
    END IF;
END $$;
-- Grouping one score must not lend its row identity to a different score.
SELECT title, title <@> bm25_query('ih_parent_idx',bm25_field(1,'other')) AS z,
       title <@> bm25_query('ih_parent_idx',bm25_field(1,'needle')) AS k
FROM ih_parent GROUP BY 1,2 ORDER BY k;
-- Subtotals without a physical table cannot choose its statistics.
SELECT title, title <@> bm25_query('ih_parent_idx',bm25_field(1,'needle')) AS s
FROM ih_parent GROUP BY GROUPING SETS ((title,tableoid),(title)) ORDER BY s;
SELECT title FROM ih_parent GROUP BY title
HAVING title <@> bm25_query('ih_parent_idx',bm25_field(1,'needle'))
       < -0.5 + count(*) * 0;
-- A movable HAVING must not discard individual rows before grouping.
INSERT INTO ih_parent VALUES (3,'needle','other'), (4,'needle','other');
SELECT title, count(*) FROM ih_parent GROUP BY title
HAVING title <@> bm25_query('ih_parent_idx',bm25_field(1,'needle')) < -0.4;
SELECT title, count(*) FROM ih_parent GROUP BY title
HAVING lower(title) <@> bm25_query('ih_parent_idx',bm25_field(1,'needle'))
       < -0.4;
SELECT title, count(*) FROM (SELECT title FROM ih_parent) s GROUP BY title
HAVING title <@> bm25_query('ih_parent_idx',bm25_field(1,'needle')) < -0.4;
WITH s AS (SELECT title FROM ih_parent)
SELECT title, count(*) FROM s GROUP BY title
HAVING title <@> bm25_query('ih_parent_idx',bm25_field(1,'needle')) < -0.4;
-- Only the outer query knows that the source OID is grouped.
WITH s AS (SELECT title, tableoid AS src FROM ih_parent)
SELECT src::regclass AS origin, count(*) AS n FROM s GROUP BY title,src
HAVING title <@> bm25_query('ih_parent_idx',bm25_field(1,'needle')) < -0.4
\gset
\echo Grouped source: :origin rows: :n
-- Regrouping drops the inner source key; HAVING cannot halve the count.
SELECT title, count(*) FROM (
    SELECT tableoid, title FROM ih_parent GROUP BY tableoid, title
) s GROUP BY title
HAVING title <@> bm25_query('ih_parent_idx',bm25_field(1,'needle')) < -0.4;
-- Follow the grouped OID even when the scorer cannot see the scan.
WITH v AS MATERIALIZED (
    SELECT lower(title) AS term, tableoid AS src FROM ih_parent
), s AS (SELECT term, src FROM v)
SELECT src::regclass AS origin, count(*) AS n FROM s GROUP BY term,src
HAVING term <@> bm25_query('ih_parent_idx',bm25_field(1,'needle')) < -0.4
\gset
\echo Grouped projected source: :origin rows: :n
-- A set operation's leftmost arm cannot speak for the other arm.
\set ih_a 'SELECT title FROM ONLY ih_parent'
\set ih_b 'SELECT title FROM ih_parent WHERE id=2'
SELECT title, count(*) FROM (:ih_a UNION ALL :ih_b) s GROUP BY title
HAVING title <@> bm25_query('ih_parent_idx',bm25_field(1,'needle')) < -0.4;
SELECT title, count(*) FROM (:ih_b UNION ALL :ih_a) s GROUP BY title
HAVING title <@> bm25_query('ih_parent_idx',bm25_field(1,'needle')) < -0.4;
SELECT title, count(*) FROM (
    :ih_a UNION ALL SELECT title FROM ONLY ih_child
) s GROUP BY title
HAVING title <@> bm25_query('ih_parent_idx',bm25_field(1,'needle')) < -0.4;
-- A literal cannot agree on the child's statistics, in either arm.
\set ih_c 'SELECT title FROM ONLY ih_child'
SELECT title, count(*) FROM (:ih_c UNION ALL SELECT 'needle'::text) u
GROUP BY title
HAVING title <@> bm25_query('ih_parent_idx',bm25_field(1,'needle')) < -0.4;
SELECT title, count(*) FROM (VALUES ('needle'::text) UNION ALL :ih_c) u(title)
GROUP BY title
HAVING title <@> bm25_query('ih_parent_idx',bm25_field(1,'needle')) < -0.4;
-- A materialized union must use the child's score, not the parent's.
WITH u AS MATERIALIZED (:ih_c UNION ALL :ih_c)
SELECT count(*) AS n FROM u GROUP BY title
HAVING title <@> bm25_query('ih_parent_idx',bm25_field(1,'needle')) > -0.4
\gset
\echo Matching rows from the same child: :n
SET plan_cache_mode = force_generic_plan;
-- A score inside a grouping key still runs on individual input rows.
PREPARE ih_wrapped(bm25query) AS
SELECT array_agg(n ORDER BY s) AS counts FROM (
    SELECT coalesce(title <@> $1,0) AS s, count(*) AS n
    FROM ih_parent GROUP BY s ORDER BY s
) g;
EXECUTE ih_wrapped(bm25_query('ih_parent_idx',bm25_field(1,'needle'))) \gset
\echo Wrapped group counts: :counts
EXECUTE ih_wrapped(to_bm25query('needle','ih_parent_idx')) \gset
\echo Legacy wrapped group counts: :counts
DEALLOCATE ih_wrapped;
-- The wrapped occurrence does not supply the bare score's row identity.
\set ih_score 'title <@> bm25_query(''ih_parent_idx'',bm25_field(1,''needle''))'
SELECT coalesce(:ih_score,0) AS s, :ih_score AS z
FROM ih_parent GROUP BY title,s ORDER BY z;
-- Projection and HAVING must use the same child's statistics.
PREPARE ih_projected(bm25query) AS
WITH v AS MATERIALIZED (SELECT title, tableoid AS src FROM ih_parent)
SELECT src::regclass AS origin, count(*) AS n, (title <@> $1 > -0.4) AS ok
FROM v WHERE title='needle' GROUP BY title,src HAVING title <@> $1 > -0.4;
EXECUTE ih_projected(bm25_query('ih_parent_idx',bm25_field(1,'needle')))
\gset
\echo Grouped score agrees with HAVING: :origin rows: :n match: :ok
DEALLOCATE ih_projected;
WITH v AS MATERIALIZED (SELECT title, tableoid AS src FROM ih_parent)
SELECT src::regclass AS origin, title <@> bm25_query(
    'ih_parent_idx',bm25_field(1,'needle')) AS s FROM v
WHERE title='needle' GROUP BY title,src
HAVING title <@> bm25_query('ih_parent_idx',bm25_field(1,'needle')) > -0.4
ORDER BY s \gset
\echo Grouped ordered source: :origin score: :s
-- A materialized row needs its source for both scalar and ordered scores.
WITH v AS MATERIALIZED (SELECT title, tableoid AS src FROM ih_parent)
SELECT :ih_score AS child_scalar FROM v WHERE src='ih_child'::regclass
\gset
WITH v AS MATERIALIZED (SELECT title, tableoid AS src FROM ih_parent)
SELECT :ih_score AS child_rank FROM v WHERE src='ih_child'::regclass
ORDER BY child_rank \gset
WITH v AS MATERIALIZED (SELECT title FROM ONLY ih_child)
SELECT :ih_score AS fixed_rank FROM v ORDER BY fixed_rank \gset
\echo Child scores: :child_scalar :child_rank :fixed_rank
-- Pull-up must not replace the same child's statistics with the parent's.
WITH v AS NOT MATERIALIZED (SELECT title FROM ONLY ih_child)
SELECT :ih_score AS inline_rank FROM v ORDER BY inline_rank \gset
WITH v AS MATERIALIZED (
    SELECT z.title, p.tableoid AS src FROM ih_parent p
    CROSS JOIN LATERAL (SELECT p.title) z
)
SELECT :ih_score AS lateral_score FROM v WHERE src='ih_child'::regclass
\gset
\echo Inline and lateral scores: :inline_rank :lateral_score
WITH v AS MATERIALIZED (
    SELECT z.* FROM ih_parent p
    CROSS JOIN LATERAL (SELECT p.title, p.tableoid AS src) z
)
SELECT :ih_score AS alias_score FROM v WHERE src='ih_child'::regclass
ORDER BY alias_score \gset
\echo Lateral alias score: :alias_score
WITH v AS MATERIALIZED (
    SELECT p.title, z.src FROM ih_parent p
    CROSS JOIN LATERAL (SELECT p.tableoid AS src) z
)
SELECT :ih_score AS oid_score FROM v WHERE src='ih_child'::regclass \gset
\echo Lateral source alone: :oid_score
SELECT :ih_score AS grouped_alias FROM ih_parent p
CROSS JOIN LATERAL (SELECT p.tableoid AS src) z
WHERE p.id=2 GROUP BY p.title,z.src \gset
WITH v AS MATERIALIZED (
    SELECT p.title,z.src FROM ih_parent p CROSS JOIN LATERAL (
        SELECT a.src FROM LATERAL (SELECT p.tableoid AS src) a
    ) z
)
SELECT :ih_score AS nested_alias FROM v WHERE src='ih_child'::regclass \gset
\echo Grouped and nested aliases: :grouped_alias :nested_alias
-- Only the outer subquery needs LATERAL to reference p.
WITH v AS MATERIALIZED (
    SELECT p.title,z.src FROM ih_parent p CROSS JOIN LATERAL (
        SELECT a.src FROM (SELECT p.tableoid AS src) a
    ) z
)
SELECT :ih_score AS outer_alias FROM v WHERE src='ih_child'::regclass
GROUP BY title,src \gset
\echo Correlated source: :outer_alias
-- A recursive pass-through must preserve the text and its source together.
\set ih_seed 'SELECT title,tableoid,0 FROM ih_parent WHERE id=2'
WITH RECURSIVE r(title,src,n) AS (
    :ih_seed UNION ALL SELECT title,src,n+1 FROM r WHERE n=0
)
SELECT :ih_score AS recursive_score FROM r WHERE n=1 \gset
\echo Recursive child score: :recursive_score
WITH RECURSIVE r(title,src,n) AS (
    :ih_seed UNION ALL SELECT title,'ih_parent'::regclass::oid,n+1
    FROM r WHERE n=0
)
SELECT :ih_score FROM r WHERE n=1;
-- Only the second copy of tableoid survives the recursive arm.
WITH RECURSIVE r(title,spare,src,n) AS (
    SELECT title,tableoid,tableoid,0 FROM ih_parent WHERE id=2
    UNION ALL SELECT title,'ih_parent'::regclass::oid,src,n+1
    FROM r WHERE n=0
)
SELECT :ih_score AS kept_score FROM r WHERE n=1 \gset
\echo Preserved recursive source: :kept_score
-- Every arm must establish the same physical identity for the text.
\set ih_src 'SELECT title, tableoid AS src FROM ih_parent'
WITH v AS MATERIALIZED (:ih_src UNION ALL :ih_src)
SELECT :ih_score AS arm_score, count(*) AS n FROM v
WHERE src='ih_child'::regclass GROUP BY title,src ORDER BY arm_score \gset
\echo Grouped child arms: :arm_score rows: :n
WITH v AS MATERIALIZED (
    SELECT title,tableoid AS src FROM ONLY ih_parent
    UNION ALL SELECT title,tableoid FROM ONLY ih_child
)
SELECT :ih_score AS fixed_arm FROM v WHERE src='ih_child'::regclass
ORDER BY fixed_arm \gset
\echo Fixed child arm: :fixed_arm
-- An earlier spare OID need not agree when src still proves both arms.
WITH v AS MATERIALIZED (
    SELECT title,tableoid AS spare,tableoid AS src FROM ONLY ih_parent
    UNION ALL SELECT title,'ih_parent'::regclass::oid,tableoid
    FROM ONLY ih_child
)
SELECT :ih_score AS common_src FROM v WHERE src='ih_child'::regclass
ORDER BY common_src \gset
\echo Common source: :common_src
-- The exclusion cannot supply a row; the intersection must match the
-- child's title and source. Neither literal is a new source of rows.
WITH v AS MATERIALIZED (
    SELECT title,tableoid AS src FROM ONLY ih_child
    INTERSECT SELECT 'needle','ih_child'::regclass::oid
    EXCEPT ALL SELECT 'other','ih_child'::regclass::oid
)
SELECT title <@> to_bm25query('needle','ih_child_idx') AS child_set
FROM v \gset
\echo Legacy child set score: :child_set
-- Either input can prove an INTERSECT row, even without a source key.
WITH v AS MATERIALIZED (:ih_c INTERSECT :ih_b)
SELECT :ih_score AS child_left FROM v \gset
WITH v AS MATERIALIZED (:ih_b INTERSECT :ih_c)
SELECT :ih_score AS child_right FROM v \gset
WITH v AS MATERIALIZED (
    SELECT title,tableoid AS src FROM ONLY ih_child
    INTERSECT SELECT title,'ih_child'::regclass::oid FROM ONLY ih_child
)
SELECT :ih_score AS child_oid FROM v \gset
\echo Intersection scores: :child_left :child_right :child_oid
-- A matching literal can come from a different table. Two projections
-- of the same fixed source need not even occupy the same position.
\set ih_oid '''ih_child''::regclass::oid'
WITH v AS MATERIALIZED (
    SELECT title,:ih_oid FROM ONLY ih_parent
    INTERSECT SELECT title,tableoid FROM ONLY ih_child
)
SELECT :ih_score AS filtered_child FROM v \gset
WITH v AS MATERIALIZED (
    SELECT title,tableoid,:ih_oid FROM ONLY ih_child
    INTERSECT SELECT title,:ih_oid,tableoid FROM ONLY ih_child
)
SELECT :ih_score AS swapped_child FROM v \gset
\echo Matching source: :filtered_child swapped: :swapped_child
WITH v AS MATERIALIZED (
    SELECT title,tableoid AS spare,tableoid AS src FROM ih_parent
    UNION ALL SELECT title,'ih_parent'::regclass::oid,tableoid FROM ih_parent
    UNION ALL SELECT title,tableoid,'ih_parent'::regclass::oid FROM ih_parent
)
SELECT :ih_score FROM v;
WITH v AS MATERIALIZED (:ih_src UNION ALL
    SELECT title, 'ih_child'::regclass::oid FROM ih_parent)
SELECT :ih_score FROM v;
-- Null extension of the source OID scores zero, not NULLS FIRST.
WITH v AS MATERIALIZED (:ih_src)
SELECT k, :ih_score AS s FROM (VALUES (1),(2)) a(k)
LEFT JOIN v ON k=2 ORDER BY s NULLS FIRST,k LIMIT 1 \gset
\echo First joined row: :k score: :s
WITH v AS MATERIALIZED (:ih_src)
SELECT :ih_score AS missing_score FROM (VALUES (1)) a(k)
LEFT JOIN v ON k=2 ORDER BY missing_score \gset
\echo Missing joined row: :missing_score
-- A missing source OID does not null out the supplied scalar text.
WITH v AS MATERIALIZED (:ih_src)
SELECT coalesce(title,'needle') <@> to_bm25query(
    'needle','ih_child_idx') AS fallback_scalar
FROM (VALUES (1)) a(k) LEFT JOIN v ON k=2 \gset
WITH v AS MATERIALIZED (:ih_src)
SELECT k, coalesce(title,'needle') <@> bm25_query(
    'ih_child_idx',bm25_field(1,'needle')) AS fallback_rank
FROM (VALUES (1),(2)) a(k) LEFT JOIN v ON k=1 AND title='other'
ORDER BY fallback_rank,k LIMIT 1 \gset
\echo Fallback text: :fallback_scalar winner: :k score: :fallback_rank
-- The scorer must see supplied text even when the scan's OID is NULL.
\set ih_join 'FROM (VALUES (0),(2)) a(k) LEFT JOIN ih_parent p ON p.id=k'
\set ih_text 'coalesce(p.title,''other'')'
\set ih_q 'bm25_query(''ih_parent_idx'',bm25_field(1,''other''))'
SELECT k AS literal, :ih_text <@> :ih_q AS s :ih_join
ORDER BY s,k DESC LIMIT 1 \gset
PREPARE ih_join_score(bm25query) AS
SELECT k AS prepared, :ih_text <@> $1 AS s :ih_join ORDER BY s,k DESC LIMIT 1;
EXECUTE ih_join_score(:ih_q) \gset
DEALLOCATE ih_join_score;
\echo Supplied text: :literal prepared: :prepared score: :s
-- An unrelated OID is not evidence of which table supplied the text.
WITH v AS MATERIALIZED (SELECT title, 'ih_parent'::regclass::oid AS src
                        FROM ih_parent)
SELECT :ih_score FROM v;
-- A projected physical OID cannot replace anchor column validation.
PREPARE ih_later(bm25query) AS
WITH v AS (SELECT tableoid AS src, body FROM ih_parent)
SELECT src, count(*) FROM v GROUP BY src, body HAVING body <@> $1 < 0;
EXECUTE ih_later(to_bm25query('thread','ih_parent_idx'));
DEALLOCATE ih_later;
ALTER TABLE ih_parent ADD COLUMN note text DEFAULT 'needle';
-- Both null-extended anchors and other set arms still need validation.
PREPARE ih_missing(bm25query) AS
WITH v AS MATERIALIZED (SELECT note,tableoid AS src FROM ih_parent)
SELECT note <@> $1 FROM (VALUES (1)) a(k) LEFT JOIN v ON k=2;
EXECUTE ih_missing(bm25_query('ih_parent_idx',bm25_field(1,'needle')));
DEALLOCATE ih_missing;
WITH v AS MATERIALIZED (
    SELECT title,tableoid AS src FROM ONLY ih_parent
    UNION ALL SELECT note,tableoid FROM ONLY ih_child
)
SELECT :ih_score AS s FROM v ORDER BY s;
-- A computed arm contributes no attnum. Validate the other arm against
-- its own table, where title is column 3 rather than column 2.
WITH v(title,src) AS MATERIALIZED (
    SELECT lower(title),tableoid FROM ONLY ih_parent
    UNION ALL SELECT title,tableoid FROM ONLY ih_child
)
SELECT :ih_score AS mixed_score FROM v WHERE src='ih_child'::regclass
ORDER BY mixed_score \gset
\echo Computed and bare arms: :mixed_score
PREPARE ih_mixed(bm25query) AS
WITH v(title,src) AS MATERIALIZED (
    SELECT lower(title),tableoid FROM ONLY ih_child
    UNION ALL SELECT note,tableoid FROM ONLY ih_parent
)
SELECT title <@> $1 FROM v;
EXECUTE ih_mixed(bm25_query('ih_parent_idx',bm25_field(1,'needle')));
DEALLOCATE ih_mixed;
PREPARE ih_note(bm25query) AS SELECT tableoid, count(*) FROM ih_parent
GROUP BY tableoid, note HAVING note <@> $1 < 0;
EXECUTE ih_note(bm25_query('ih_parent_idx',bm25_field(1,'needle')));
DEALLOCATE ih_note;
RESET plan_cache_mode;
SELECT count(*) AS n FROM ih_parent GROUP BY title
HAVING min(title <@> bm25_query('ih_parent_idx',bm25_field(1,'needle'))) < 0
\gset
\echo Rows in the matching aggregate group: :n
DROP TABLE ih_parent, ih_other CASCADE;
DROP EXTENSION pg_textsearch CASCADE;
