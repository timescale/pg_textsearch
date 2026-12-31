-- Test implicit index resolution via planner hook
-- Tests that to_bm25query() without an index name automatically finds the BM25 index

CREATE EXTENSION IF NOT EXISTS pg_textsearch;

SET enable_seqscan = off;

-- Create test table with BM25 index
CREATE TABLE implicit_docs (
    id SERIAL PRIMARY KEY,
    content TEXT
);

CREATE INDEX implicit_docs_idx ON implicit_docs USING bm25(content)
    WITH (text_config='english');

-- Insert test documents
INSERT INTO implicit_docs (content) VALUES
    ('hello world example'),
    ('database system design'),
    ('hello database world');

-- Test 1: Explicit index name works (baseline)
-- Note: ORDER BY must use the raw expression, not the ROUND() alias, for index scan
SELECT id, content, ROUND((content <@> to_bm25query('hello', 'implicit_docs_idx'))::numeric, 4) as score
FROM implicit_docs
ORDER BY content <@> to_bm25query('hello', 'implicit_docs_idx'), id
LIMIT 10;

-- Test 2: Implicit index resolution (main feature being tested)
SELECT id, content, ROUND((content <@> to_bm25query('hello'))::numeric, 4) as score
FROM implicit_docs
ORDER BY content <@> to_bm25query('hello'), id
LIMIT 10;

-- Test 3: Implicit resolution works with different query terms
SELECT id, content, ROUND((content <@> to_bm25query('database'))::numeric, 4) as score
FROM implicit_docs
ORDER BY content <@> to_bm25query('database'), id
LIMIT 10;

-- Test 4: Works with ORDER BY only (no WHERE clause)
SELECT id, content, ROUND((content <@> to_bm25query('database'))::numeric, 4) as score
FROM implicit_docs
ORDER BY content <@> to_bm25query('database'), id
LIMIT 3;

-- Test 5: Multiple BM25 indexes on different columns - should pick correct one
CREATE TABLE multi_col_docs (
    id SERIAL PRIMARY KEY,
    title TEXT,
    body TEXT
);

CREATE INDEX multi_col_title_idx ON multi_col_docs USING bm25(title)
    WITH (text_config='english');
CREATE INDEX multi_col_body_idx ON multi_col_docs USING bm25(body)
    WITH (text_config='english');

INSERT INTO multi_col_docs (title, body) VALUES
    ('hello title', 'goodbye body content'),
    ('goodbye title', 'hello body content'),
    ('neutral title', 'neutral body content');

-- Query on title column should use title index
SELECT id, title, ROUND((title <@> to_bm25query('hello'))::numeric, 4) as score
FROM multi_col_docs
ORDER BY title <@> to_bm25query('hello'), id
LIMIT 10;

-- Query on body column should use body index
SELECT id, body, ROUND((body <@> to_bm25query('hello'))::numeric, 4) as score
FROM multi_col_docs
ORDER BY body <@> to_bm25query('hello'), id
LIMIT 10;

-- Test 6: Schema-qualified table still works with implicit resolution
CREATE SCHEMA implicit_schema;
CREATE TABLE implicit_schema.schema_docs (
    id SERIAL PRIMARY KEY,
    content TEXT
);

CREATE INDEX schema_docs_idx ON implicit_schema.schema_docs USING bm25(content)
    WITH (text_config='english');

INSERT INTO implicit_schema.schema_docs (content) VALUES
    ('hello from schema'),
    ('goodbye from schema');

-- Implicit resolution should work even with schema-qualified tables
SELECT id, content, ROUND((content <@> to_bm25query('hello'))::numeric, 4) as score
FROM implicit_schema.schema_docs
ORDER BY content <@> to_bm25query('hello'), id
LIMIT 10;

-- Test 7: text <@> text implicit syntax for standalone scoring
-- The planner hook transforms text <@> text to text <@> bm25query for non-ORDER BY
-- expressions, enabling implicit index resolution without to_bm25query().
SELECT id, content, ROUND((content <@> 'hello')::numeric, 4) as score
FROM implicit_docs
ORDER BY content <@> 'hello', id
LIMIT 10;

-- Test 8: text <@> text works in ORDER BY with implicit index
SELECT id, content
FROM implicit_docs
ORDER BY content <@> 'database'
LIMIT 3;

-- Test 9: Combining implicit text <@> text scoring with ORDER BY
SELECT id, content, ROUND((content <@> 'hello')::numeric, 4) as score
FROM implicit_docs
ORDER BY content <@> 'hello', id
LIMIT 3;

-- Test 10: Prepared statements require explicit index name
-- Implicit resolution doesn't work because to_bm25query($1) can't be
-- folded to a constant at plan time when the parameter isn't known.
PREPARE explicit_search(text) AS
SELECT id, content, ROUND((content <@> to_bm25query($1, 'implicit_docs_idx'))::numeric, 4) as score
FROM implicit_docs
ORDER BY content <@> to_bm25query($1, 'implicit_docs_idx'), id
LIMIT 10;

EXECUTE explicit_search('hello');
EXECUTE explicit_search('database');

DEALLOCATE explicit_search;

-- The score rewrite must use the query being planned, not parse-hook state
-- left over from PREPARE. The DO statement itself clears that old state.
PREPARE prepared_score(text) AS
SELECT id FROM implicit_docs
ORDER BY content <@> to_bm25query($1, 'implicit_docs_idx')
LIMIT 10;

-- The planner-time BM25 check must descend into a FROM subquery. The outer
-- SELECT has no BM25 operator of its own.
PREPARE prepared_subquery_score(text) AS
SELECT id FROM (
    SELECT id FROM implicit_docs
    ORDER BY content <@> to_bm25query($1, 'implicit_docs_idx')
    LIMIT 2
) AS ranked;

-- An inlined CTE also has no BM25 operator at the outer query level.
PREPARE prepared_cte_score(text) AS
WITH ranked AS (
    SELECT id FROM implicit_docs
    ORDER BY content <@> to_bm25query($1, 'implicit_docs_idx')
    LIMIT 2
)
SELECT id FROM ranked;

DO $$
DECLARE
    plan json;
    mode text;
    statement text;
BEGIN
    FOREACH mode IN ARRAY ARRAY['force_generic_plan', 'force_custom_plan']
    LOOP
        PERFORM set_config('plan_cache_mode', mode, true);
        FOREACH statement IN ARRAY ARRAY[
            'prepared_score', 'prepared_subquery_score', 'prepared_cte_score'
        ]
        LOOP
            EXECUTE format(
                'EXPLAIN (FORMAT JSON, COSTS OFF, VERBOSE) EXECUTE %I(%L)',
                statement, 'hello') INTO plan;
            IF plan::text NOT LIKE '%bm25_get_current_score(%' THEN
                RAISE EXCEPTION '% (%) did not reuse the index score: %',
                    statement, mode, plan;
            END IF;
        END LOOP;
    END LOOP;
END $$;
DEALLOCATE prepared_score;
DEALLOCATE prepared_subquery_score;
DEALLOCATE prepared_cte_score;

-- Nested scoring must not force its explicit index onto the outer scan.
CREATE TABLE planner_scope_docs (id int PRIMARY KEY, content text);
INSERT INTO planner_scope_docs VALUES
    (1, 'running'), (2, 'runs'), (3, 'run');
CREATE INDEX planner_scope_simple ON planner_scope_docs USING bm25(content)
    WITH (text_config = 'simple') WHERE id = 1;
CREATE INDEX planner_scope_english ON planner_scope_docs USING bm25(content)
    WITH (text_config = 'english');
DO $$
DECLARE
    baseline_ids int[];
    nested_ids int[];
BEGIN
    SELECT array_agg(id ORDER BY id) INTO baseline_ids FROM (
        SELECT id FROM planner_scope_docs
        ORDER BY content <@> 'running' LIMIT 3
    ) AS ranked;
    IF baseline_ids IS DISTINCT FROM ARRAY[1, 2, 3] THEN
        RAISE EXCEPTION 'unexpected outer scan results: %', baseline_ids;
    END IF;
    SELECT array_agg(id ORDER BY id) INTO nested_ids FROM (
        SELECT id FROM planner_scope_docs
        WHERE (
            SELECT content <@>
                to_bm25query('running', 'planner_scope_simple')
            FROM planner_scope_docs WHERE id = 1
        ) IS NOT NULL
        ORDER BY content <@> 'running' LIMIT 3
    ) AS ranked;
    IF nested_ids IS DISTINCT FROM baseline_ids THEN
        RAISE EXCEPTION 'nested index changed outer results: % vs %',
            nested_ids, baseline_ids;
    END IF;
END $$;
-- Outer requirements must not leak into child planners or another alias.
-- Exercise an InitPlan, FROM subquery, materialized/inlined CTE, and pullup.
DO $$
DECLARE
    command text;
    actual int[];
BEGIN
    FOREACH command IN ARRAY ARRAY[
        $q$SELECT ARRAY(SELECT id FROM planner_scope_docs
            ORDER BY content <@> 'running' LIMIT 3)
           FROM planner_scope_docs WHERE id=1
           ORDER BY content <@> to_bm25query('running','planner_scope_simple')
           LIMIT 1$q$,
        $q$SELECT ranked.ids FROM planner_scope_docs,
           (SELECT ARRAY(SELECT id FROM planner_scope_docs
             ORDER BY content <@> 'running' LIMIT 3) AS ids OFFSET 0) ranked
           WHERE id=1
           ORDER BY content <@> to_bm25query('running','planner_scope_simple')
           LIMIT 1$q$,
        $q$WITH ranked AS MATERIALIZED
           (SELECT id FROM planner_scope_docs
            ORDER BY content <@> 'running' LIMIT 3)
           SELECT ARRAY(SELECT id FROM ranked) FROM planner_scope_docs
           WHERE id=1
           ORDER BY content <@> to_bm25query('running','planner_scope_simple')
           LIMIT 1$q$,
        $q$WITH ranked AS NOT MATERIALIZED
           (SELECT id FROM planner_scope_docs
            ORDER BY content <@> 'running' LIMIT 3)
           SELECT ARRAY(SELECT id FROM ranked) FROM planner_scope_docs
           WHERE id=1
           ORDER BY content <@> to_bm25query('running','planner_scope_simple')
           LIMIT 1$q$,
        $q$SELECT ARRAY(SELECT b.id FROM planner_scope_docs a,
             planner_scope_docs b
           WHERE a.id=1 AND
             (a.content <@> to_bm25query('running','planner_scope_simple'))
             IS NOT NULL
           ORDER BY b.content <@> 'running' LIMIT 3)$q$,
        $q$SELECT ARRAY(SELECT b.id FROM
             (SELECT * FROM planner_scope_docs WHERE id=1) a,
             planner_scope_docs b
           WHERE (a.content <@> to_bm25query('running','planner_scope_simple'))
             IS NOT NULL
           ORDER BY b.content <@> 'running' LIMIT 3)$q$
    ]
    LOOP
        EXECUTE command INTO actual;
        SELECT array_agg(id ORDER BY id) INTO actual FROM unnest(actual) id;
        IF actual IS DISTINCT FROM ARRAY[1,2,3] THEN
            RAISE EXCEPTION 'outer index changed nested/alias results: %: %',
                command, actual;
        END IF;
    END LOOP;
END $$;
-- Check the selected path as well as the returned rows.
DO $$
DECLARE
    plan json;
    message text;
BEGIN
    PERFORM set_config('enable_sort', 'off', true);
    EXECUTE $q$EXPLAIN (FORMAT JSON, COSTS OFF)
        SELECT b.id FROM planner_scope_docs a, planner_scope_docs b
        WHERE a.id=1 AND
          (a.content <@> to_bm25query('running','planner_scope_simple'))
          IS NOT NULL
        ORDER BY b.content <@> 'running' LIMIT 3$q$ INTO plan;
    IF NOT jsonb_path_exists(plan::jsonb,
        '$.** ? (@."Node Type" == "Index Scan" && @."Index Name" == "planner_scope_english" && @."Alias" == "b")') THEN
        RAISE EXCEPTION 'alias b did not use the full BM25 index: %', plan;
    END IF;
    -- The same alias must not be redirected to an unproven partial index.
    -- The existing explicit-index validation rejects the full-index path.
    BEGIN
        EXECUTE $q$EXPLAIN (FORMAT JSON, COSTS OFF)
            SELECT id FROM planner_scope_docs
            ORDER BY content <@>
                to_bm25query('running','planner_scope_simple') LIMIT 3$q$
            INTO plan;
        RAISE EXCEPTION 'unproven partial index was accepted: %', plan;
    EXCEPTION WHEN wrong_object_type THEN
        GET STACKED DIAGNOSTICS message = MESSAGE_TEXT;
        IF message <> 'query specifies index "planner_scope_simple" but planner chose index "planner_scope_english"' THEN
            RAISE EXCEPTION 'unexpected explicit-index error: %', message;
        END IF;
    END;
    -- With its predicate supplied, the named partial index remains usable.
    EXECUTE $q$EXPLAIN (FORMAT JSON, COSTS OFF)
        SELECT id FROM planner_scope_docs WHERE id=1
        ORDER BY content <@>
            to_bm25query('running','planner_scope_simple') LIMIT 1$q$
        INTO plan;
    IF NOT jsonb_path_exists(plan::jsonb,
        '$.** ? (@."Node Type" == "Index Scan" && @."Index Name" == "planner_scope_simple")') THEN
        RAISE EXCEPTION 'proven partial index was not used: %', plan;
    END IF;
END $$;
-- Keep alias requirements isolated across many independently planned CTEs.
DO $$
DECLARE
    ctes text;
    counts text;
    n integer;
BEGIN
    SELECT string_agg(format('scope_%s AS MATERIALIZED (%s)', i,
        CASE WHEN i % 2 = 0 THEN
            $q$SELECT b.id FROM planner_scope_docs a, planner_scope_docs b
               WHERE a.id=1 AND
                 (a.content <@> to_bm25query('running','planner_scope_simple'))
                 IS NOT NULL
               ORDER BY b.content <@> 'running' LIMIT 3$q$
        ELSE
            $q$SELECT id FROM planner_scope_docs
               ORDER BY content <@> 'running' LIMIT 3$q$
        END), ', ' ORDER BY i) INTO ctes FROM generate_series(1,64) i;
    SELECT string_agg(format('SELECT count(*) AS n FROM scope_%s', i),
        ' UNION ALL ' ORDER BY i) INTO counts FROM generate_series(1,64) i;
    EXECUTE format('WITH %s SELECT sum(n) FROM (%s) counts', ctes, counts)
        INTO n;
    IF n IS DISTINCT FROM 192 THEN
        RAISE EXCEPTION 'independent CTEs changed alias results: %', n;
    END IF;
END $$;
-- Recursive planning and caught errors must restore the outer context.
CREATE FUNCTION planner_scope_recursive() RETURNS integer
LANGUAGE plpgsql IMMUTABLE AS $$
DECLARE
    n integer;
BEGIN
    EXECUTE $q$SELECT count(*) FROM (
        SELECT id FROM planner_scope_docs
        ORDER BY content <@> 'running' LIMIT 3) ranked$q$ INTO n;
    IF n <> 3 THEN
        RAISE EXCEPTION 'recursive ranked result: %', n;
    END IF;
    BEGIN
        EXECUTE 'SELECT 1/0';
    EXCEPTION WHEN division_by_zero THEN
        NULL;
    END;
    SELECT count(*) INTO n FROM pg_backend_memory_contexts
    WHERE name = 'BM25 planner requirements';
    IF n <> 1 THEN
        RAISE EXCEPTION 'outer planner context lost or leaked: %', n;
    END IF;
    RETURN 1;
END $$;
CREATE FUNCTION planner_scope_failed_child() RETURNS boolean
LANGUAGE plpgsql AS $$
BEGIN
    BEGIN
        EXECUTE $q$SELECT a.id FROM
            (SELECT id FROM planner_scope_docs
             ORDER BY content <@> 'running' LIMIT 3) a,
            (SELECT 1/0 AS bad OFFSET 0) b WHERE b.bad=0$q$;
    EXCEPTION WHEN division_by_zero THEN
        RETURN true;
    END;
    RETURN false;
END $$;
DO $$
DECLARE
    n integer;
    actual int[];
    valid boolean;
    mode text;
BEGIN
    SELECT count(*) = 3 AND bool_and(marker = 1) INTO valid FROM (
        SELECT id, planner_scope_recursive() AS marker
        FROM planner_scope_docs
        ORDER BY content <@> 'running' LIMIT 3) ranked;
    IF valid IS DISTINCT FROM true THEN
        RAISE EXCEPTION 'recursive planning changed outer results';
    END IF;
    IF NOT planner_scope_failed_child() THEN
        RAISE EXCEPTION 'child planning error was not caught';
    END IF;
    SELECT ARRAY(SELECT b.id FROM planner_scope_docs a, planner_scope_docs b
        WHERE a.id=1 AND
          (a.content <@> to_bm25query('running','planner_scope_simple'))
          IS NOT NULL
        ORDER BY b.content <@> 'running' LIMIT 3) INTO actual;
    SELECT array_agg(id ORDER BY id) INTO actual FROM unnest(actual) id;
    IF actual IS DISTINCT FROM ARRAY[1,2,3] THEN
        RAISE EXCEPTION 'alias isolation lost after planning error: %', actual;
    END IF;
    FOREACH mode IN ARRAY ARRAY['force_generic_plan','force_custom_plan']
    LOOP
        PERFORM set_config('plan_cache_mode', mode, true);
        EXECUTE $q$PREPARE planner_scope_prepared(text) AS
            WITH ranked AS MATERIALIZED (
                SELECT id FROM planner_scope_docs
                ORDER BY content <@>
                    to_bm25query($1,'planner_scope_english') LIMIT 3)
            SELECT array_agg(id ORDER BY id) FROM ranked$q$;
        EXECUTE $q$EXECUTE planner_scope_prepared('running')$q$ INTO actual;
        IF actual IS DISTINCT FROM ARRAY[1,2,3] THEN
            RAISE EXCEPTION '% changed nested prepared results: %',
                mode, actual;
        END IF;
        EXECUTE 'DEALLOCATE planner_scope_prepared';
    END LOOP;
    SELECT count(*) INTO n FROM pg_backend_memory_contexts
    WHERE name = 'BM25 planner requirements';
    IF n <> 0 THEN
        RAISE EXCEPTION 'completed or failed planner leaked % contexts', n;
    END IF;
END $$;
DROP FUNCTION planner_scope_recursive();
DROP FUNCTION planner_scope_failed_child();
DROP TABLE planner_scope_docs;

-- Test 11: Implicit text <@> text in DELETE subquery (issue #213)
-- The implicit form should work inside subqueries of DML statements
DELETE FROM implicit_docs WHERE id = (
  SELECT id FROM implicit_docs ORDER BY content <@> 'database' LIMIT 1
);

-- Verify the top-scoring document for 'database' was deleted
SELECT id, content
FROM implicit_docs
ORDER BY content <@> 'database'
LIMIT 3;

-- Re-insert the deleted row for subsequent tests
INSERT INTO implicit_docs (content) VALUES ('database system design');

-- Test 12: Implicit text <@> text in UPDATE subquery
UPDATE implicit_docs
SET content = 'updated via subquery'
WHERE id = (
  SELECT id FROM implicit_docs ORDER BY content <@> 'hello' LIMIT 1
);

-- Verify the update happened to the top-scoring 'hello' document
SELECT id, content FROM implicit_docs ORDER BY id;

-- Test 13: Implicit form in UPDATE SET subquery
UPDATE implicit_docs
SET content = (
  SELECT content FROM implicit_docs
  ORDER BY content <@> 'database' LIMIT 1
)
WHERE id = (SELECT max(id) FROM implicit_docs);

SELECT id, content FROM implicit_docs ORDER BY id;

-- Test 14: Nested subquery (exercises recursive SubLink handling)
SELECT id, content FROM implicit_docs
WHERE id IN (
  SELECT id FROM implicit_docs
  WHERE id = (
    SELECT id FROM implicit_docs
    ORDER BY content <@> 'database' LIMIT 1
  )
);

-- Test 15: varchar and domain operands
-- <@> takes text, so the parser adds a cast that the index doesn't have
CREATE DOMAIN implicit_label AS TEXT;
CREATE TABLE implicit_types (
    id INT PRIMARY KEY,
    name VARCHAR(50),
    label implicit_label,
    note VARCHAR
);

INSERT INTO implicit_types VALUES
    (1, 'hello name', 'goodbye label', NULL),
    (2, 'goodbye name', 'hello label', NULL),
    (3, 'neutral name', 'neutral label', 'hello note');

CREATE INDEX implicit_name_idx ON implicit_types USING bm25(name)
    WITH (text_config='english');
CREATE INDEX implicit_label_idx ON implicit_types USING bm25(label)
    WITH (text_config='english');
CREATE INDEX implicit_note_idx ON implicit_types
    USING bm25((coalesce(note, ''))) WITH (text_config='english');

EXPLAIN (COSTS OFF)
SELECT id, name FROM implicit_types
ORDER BY name <@> 'hello' LIMIT 1;

SELECT id, name FROM implicit_types
ORDER BY name <@> 'hello' LIMIT 1;

SELECT id, label FROM implicit_types
ORDER BY label <@> 'hello' LIMIT 1;

-- An expression index can return varchar too
SELECT id, note FROM implicit_types
ORDER BY coalesce(note, '') <@> 'hello' LIMIT 1;

-- Standalone scoring
SELECT id, ROUND((name <@> 'hello')::numeric, 4) as score
FROM implicit_types
WHERE id = 1;

-- to_bm25query() without an index name stays unresolved here, so the planner
-- can still pick a partial index
DROP INDEX implicit_name_idx;
CREATE INDEX implicit_partial_idx ON implicit_types USING bm25(name)
    WITH (text_config='english') WHERE id < 3;

SELECT id, name FROM implicit_types
WHERE id < 3
ORDER BY name <@> to_bm25query('hello') LIMIT 1;

-- A full index on the cast is found before the partial index on the column
CREATE INDEX implicit_cast_idx ON implicit_types USING bm25((name::text))
    WITH (text_config='english');

SELECT id, name FROM implicit_types
ORDER BY name <@> 'hello' LIMIT 1;

-- Test 16: a column from an outer query
-- The index lookup must not read an outer column against the subquery's tables
CREATE TABLE implicit_outer (id INT PRIMARY KEY, content TEXT);
CREATE TABLE implicit_inner (id INT PRIMARY KEY, note TEXT);

INSERT INTO implicit_outer
SELECT i, 'red ' || CASE WHEN i % 4 = 0 THEN 'blue' ELSE 'green' END
FROM generate_series(1, 8) i;
INSERT INTO implicit_inner
SELECT i, 'blue sky over the long wide river' FROM generate_series(1, 100) i;

CREATE INDEX implicit_outer_idx ON implicit_outer USING bm25(content)
    WITH (text_config='english');
CREATE INDEX implicit_inner_idx ON implicit_inner USING bm25(note)
    WITH (text_config='english');

-- The score row 4 should get
SELECT id, ROUND((content <@> to_bm25query('blue', 'implicit_outer_idx'))::numeric, 4) as score
FROM implicit_outer
WHERE id = 4;

-- Naming the index works in a correlated subquery and in LATERAL
SELECT o.id, (
  SELECT ROUND((o.content <@> to_bm25query('blue', 'implicit_outer_idx'))::numeric, 4)
  FROM implicit_inner LIMIT 1
) as score
FROM implicit_outer o
WHERE o.id = 4;

SELECT o.id, s.score
FROM implicit_outer o, LATERAL (
  SELECT ROUND((o.content <@> to_bm25query('blue', 'implicit_outer_idx'))::numeric, 4) as score
  FROM implicit_inner LIMIT 1
) s
WHERE o.id = 4;

-- Without an index name it fails instead of scoring with implicit_inner_idx
SELECT o.id, (
  SELECT ROUND((o.content <@> 'blue')::numeric, 4)
  FROM implicit_inner LIMIT 1
) as score
FROM implicit_outer o
WHERE o.id = 4;

SELECT o.id, (
  SELECT ROUND((o.content <@> to_bm25query('blue'))::numeric, 4)
  FROM implicit_inner LIMIT 1
) as score
FROM implicit_outer o
WHERE o.id = 4;

-- The same cases on a text[] column
CREATE TABLE implicit_outer_arr (id INT PRIMARY KEY, tags TEXT[]);
INSERT INTO implicit_outer_arr
SELECT i, ARRAY['red', CASE WHEN i % 4 = 0 THEN 'blue' ELSE 'green' END]
FROM generate_series(1, 8) i;
CREATE INDEX implicit_outer_arr_idx ON implicit_outer_arr USING bm25(tags)
    WITH (text_config='english');

SELECT id, ROUND((tags <@> to_bm25query('blue', 'implicit_outer_arr_idx'))::numeric, 4) as score
FROM implicit_outer_arr
WHERE id = 4;

SELECT o.id, (
  SELECT ROUND((o.tags <@> to_bm25query('blue', 'implicit_outer_arr_idx'))::numeric, 4)
  FROM implicit_inner LIMIT 1
) as score
FROM implicit_outer_arr o
WHERE o.id = 4;

SELECT o.id, (
  SELECT ROUND((o.tags <@> 'blue')::numeric, 4)
  FROM implicit_inner LIMIT 1
) as score
FROM implicit_outer_arr o
WHERE o.id = 4;

SELECT o.id, (
  SELECT ROUND((o.tags <@> to_bm25query('blue'))::numeric, 4)
  FROM implicit_inner LIMIT 1
) as score
FROM implicit_outer_arr o
WHERE o.id = 4;

DROP TABLE implicit_outer, implicit_outer_arr, implicit_inner CASCADE;

-- Cleanup
DROP TABLE implicit_types CASCADE;
DROP DOMAIN implicit_label;
DROP TABLE implicit_schema.schema_docs CASCADE;
DROP SCHEMA implicit_schema CASCADE;
DROP TABLE multi_col_docs CASCADE;
DROP TABLE implicit_docs CASCADE;
DROP EXTENSION pg_textsearch CASCADE;
