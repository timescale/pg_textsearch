-- Test case: schema
-- Tests index operations with schema-qualified tables
CREATE EXTENSION IF NOT EXISTS pg_textsearch;
SET pg_textsearch.log_scores = true;
SET enable_seqscan = off;

-- Create a custom schema
CREATE SCHEMA docs;

-- Create table in the custom schema
CREATE TABLE docs.articles (
    id SERIAL PRIMARY KEY,
    content TEXT
);

-- Insert test documents
INSERT INTO docs.articles (content) VALUES ('hello world');
INSERT INTO docs.articles (content) VALUES ('goodbye cruel world');
INSERT INTO docs.articles (content) VALUES ('hello cruel goodbye');

-- Create index on schema-qualified table
CREATE INDEX articles_idx ON docs.articles USING bm25(content)
  WITH (text_config='english', k1=1.2, b=0.75);

-- Test 1: Unqualified index name (not in search path - should fail)
SELECT id, content, ROUND((content <@> to_bm25query('hello', 'articles_idx'))::numeric, 4) as score
FROM docs.articles
ORDER BY content <@> to_bm25query('hello', 'articles_idx'), id;

-- Test 2: Schema-qualified index name works correctly
SELECT id, content, ROUND((content <@> to_bm25query('hello', 'docs.articles_idx'))::numeric, 4) as score
FROM docs.articles
ORDER BY content <@> to_bm25query('hello', 'docs.articles_idx'), id;

-- Test 3: With search_path set, unqualified names work
SET search_path = docs, public;
SELECT id, content, ROUND((content <@> to_bm25query('hello', 'articles_idx'))::numeric, 4) as score
FROM articles
ORDER BY content <@> to_bm25query('hello', 'articles_idx'), id;

-- Reset search_path
SET search_path = public;

-- Test 3b: Legacy catalogs still use the unversioned output function.
-- An index outside the search path must read back as the same index.
CREATE FUNCTION pg_temp.legacy_query_out(bm25query) RETURNS cstring
  AS '$libdir/pg_textsearch', 'tpquery_out' LANGUAGE C STRICT;
CREATE TABLE articles (id int, content text);
CREATE INDEX articles_idx ON articles USING bm25(content)
  WITH (text_config='english');
SELECT pg_temp.legacy_query_out(to_bm25query('hello', 'docs.articles_idx'))
    ::text::bm25query = to_bm25query('hello', 'docs.articles_idx')
    AS legacy_reads_back;
SELECT to_bm25query('hello', 'docs.articles_idx')::text::bm25query
    = to_bm25query('hello', 'docs.articles_idx') AS reads_back;
SET search_path = docs, public;
SELECT pg_temp.legacy_query_out(to_bm25query('hello', 'articles_idx'));
SET search_path = public;
DROP TABLE articles;
-- A name that needs quotes, and a dot in the name of a visible index
CREATE INDEX "Articles.Idx" ON docs.articles USING bm25(content)
  WITH (text_config='english');
SELECT to_bm25query('hello', 'docs."Articles.Idx"')::text::bm25query
    = to_bm25query('hello', 'docs."Articles.Idx"') AS reads_back;
SET search_path = docs, public;
SELECT pg_temp.legacy_query_out(to_bm25query('hello', 'docs."Articles.Idx"'))
    ::text::bm25query = to_bm25query('hello', 'docs."Articles.Idx"')
    AS legacy_reads_back;
SET search_path = public;
DROP INDEX docs."Articles.Idx";
DROP FUNCTION pg_temp.legacy_query_out(bm25query);

-- Test 4: Table in public schema works with unqualified names
CREATE TABLE public_articles (
    id SERIAL PRIMARY KEY,
    content TEXT
);

INSERT INTO public_articles (content) VALUES ('hello world');
INSERT INTO public_articles (content) VALUES ('goodbye cruel world');

CREATE INDEX public_articles_idx ON public_articles USING bm25(content)
  WITH (text_config='english', k1=1.2, b=0.75);

-- Unqualified index name works for public schema tables
SELECT id, content, ROUND((content <@> to_bm25query('hello', 'public_articles_idx'))::numeric, 4) as score
FROM public_articles
ORDER BY content <@> to_bm25query('hello', 'public_articles_idx'), id;

-- Test 5: INSERT operations with schema-qualified tables and implicit index
-- names (reproduces the reported bug)
CREATE SCHEMA bar;
CREATE TABLE bar.baz(content TEXT NOT NULL);

-- Create index with implicit name (PostgreSQL will name it baz_content_idx)
CREATE INDEX ON bar.baz USING bm25(content)
  WITH (text_config='english');

-- INSERTs work correctly with schema-qualified tables
INSERT INTO bar.baz VALUES('really');
INSERT INTO bar.baz VALUES('testing schemas');
INSERT INTO bar.baz VALUES('another document');

-- Verify data was inserted correctly
SELECT * FROM bar.baz ORDER BY content;

-- Test search functionality
SELECT content, ROUND((content <@> to_bm25query('testing',
  'bar.baz_content_idx'))::numeric, 4) as score
FROM bar.baz
ORDER BY content <@> to_bm25query('testing', 'bar.baz_content_idx'), content;

-- Test BM25 edge case: With only 2 documents where a term appears in exactly
-- 50% of them (1 out of 2), the IDF becomes log(1) = 0, making the entire
-- BM25 score 0 regardless of term frequency. This is mathematically correct
-- behavior, not a bug.
CREATE SCHEMA edge_case;
CREATE TABLE edge_case.demo(content TEXT NOT NULL);
CREATE INDEX ON edge_case.demo USING bm25(content) WITH (text_config='english');

-- Insert exactly 2 documents, one with "testing"
INSERT INTO edge_case.demo VALUES('really');
INSERT INTO edge_case.demo VALUES('testing schemas');

-- With 2 docs and "testing" in 1 (50%), IDF = log((2-1+0.5)/(1+0.5)) = log(1) = 0
SELECT content, ROUND((content <@> to_bm25query('testing',
  'edge_case.demo_content_idx'))::numeric, 4) as score
FROM edge_case.demo
ORDER BY content <@> to_bm25query('testing', 'edge_case.demo_content_idx'), content;

DROP TABLE edge_case.demo CASCADE;
DROP SCHEMA edge_case CASCADE;

-- Test 6: bm25_dump_index with schema-qualified indexes
-- Test that the debug function properly handles schema resolution

-- Test debug with public schema index (should work)
SELECT bm25_dump_index('public_articles_idx')::text ~ 'Tapir Index Debug: public_articles_idx' AS debug_public_works;

-- Test debug with schema-qualified index name (should work)
SELECT bm25_dump_index('bar.baz_content_idx')::text ~ 'Tapir Index Debug: bar.baz_content_idx' AS debug_schema_qualified;

-- Test debug with unqualified name for schema index (should fail when not in search path)
SELECT bm25_dump_index('baz_content_idx')::text ~ 'ERROR: Index ''baz_content_idx'' not found' AS debug_unqualified_fails;

-- Test debug with search_path set
SET search_path = bar, public;
SELECT bm25_dump_index('baz_content_idx')::text ~ 'Tapir Index Debug: baz_content_idx' AS debug_with_search_path;

-- Reset search_path
SET search_path = public;

-- Test debug with non-existent index
SELECT bm25_dump_index('nonexistent_idx')::text ~ 'ERROR: Index ''nonexistent_idx'' not found' AS debug_nonexistent;

-- Cleanup
DROP TABLE bar.baz CASCADE;
DROP SCHEMA bar CASCADE;
DROP TABLE docs.articles CASCADE;
DROP TABLE public_articles CASCADE;
DROP SCHEMA docs CASCADE;
DROP EXTENSION pg_textsearch CASCADE;

RESET pg_textsearch.log_scores;

-- The extension need not be installed in public or first in search_path.
\pset format unaligned
CREATE SCHEMA bm25_real;
CREATE EXTENSION pg_textsearch SCHEMA bm25_real;
SET search_path = bm25_real, public;
CREATE TABLE schema_docs (id integer, content text, tags text[]);
INSERT INTO schema_docs VALUES
    (1, 'target', ARRAY['target']),
    (2, 'other', ARRAY['other']);
CREATE INDEX schema_text_idx ON schema_docs USING bm25(content)
    WITH (text_config='english');
CREATE INDEX schema_array_idx ON schema_docs USING bm25(tags)
    WITH (text_config='english');

-- Score stubs must resolve even with the extension absent from search_path.
SET search_path = public;
SELECT id FROM bm25_real.schema_docs
ORDER BY content OPERATOR(bm25_real.<@>) 'target'::text LIMIT 1;
SELECT id FROM bm25_real.schema_docs
ORDER BY content OPERATOR(bm25_real.<@>)
    bm25_real.to_bm25query('target', 'bm25_real.schema_text_idx') LIMIT 1;
SELECT id FROM bm25_real.schema_docs
ORDER BY tags OPERATOR(bm25_real.<@>) 'target'::text LIMIT 1;
SELECT id FROM bm25_real.schema_docs
ORDER BY tags OPERATOR(bm25_real.<@>)
    bm25_real.to_bm25query('target', 'bm25_real.schema_array_idx') LIMIT 1;

CREATE SCHEMA bm25_shadow;
CREATE FUNCTION bm25_shadow.bm25_get_current_score() RETURNS float8
    LANGUAGE plpgsql VOLATILE AS $$
    BEGIN
        RAISE EXCEPTION 'shadow score function must not execute';
    END $$;
CREATE FUNCTION bm25_shadow.bm25_get_current_score(internal) RETURNS float8
    AS '$libdir/pg_textsearch', 'bm25_text_text_score'
    LANGUAGE C VOLATILE STRICT;
CREATE TYPE bm25_shadow.bm25query AS (dummy integer);
CREATE FUNCTION bm25_shadow.score(text, text) RETURNS float8
    LANGUAGE plpgsql AS $$ BEGIN RETURN 42; END $$;
CREATE FUNCTION bm25_shadow.score(text, bm25_real.bm25query) RETURNS float8
    LANGUAGE plpgsql AS $$ BEGIN RETURN 43; END $$;
CREATE FUNCTION bm25_shadow.score(text[], text) RETURNS float8
    LANGUAGE plpgsql AS $$ BEGIN RETURN 44; END $$;
CREATE FUNCTION bm25_shadow.score(text[], bm25_real.bm25query) RETURNS float8
    LANGUAGE plpgsql AS $$ BEGIN RETURN 45; END $$;
CREATE OPERATOR bm25_shadow.<@> (
    LEFTARG = text, RIGHTARG = text, FUNCTION = bm25_shadow.score);
CREATE OPERATOR bm25_shadow.<@> (
    LEFTARG = text, RIGHTARG = bm25_real.bm25query,
    FUNCTION = bm25_shadow.score);
CREATE OPERATOR bm25_shadow.<@> (
    LEFTARG = text[], RIGHTARG = text, FUNCTION = bm25_shadow.score);
CREATE OPERATOR bm25_shadow.<@> (
    LEFTARG = text[], RIGHTARG = bm25_real.bm25query,
    FUNCTION = bm25_shadow.score);
SET search_path = bm25_shadow, bm25_real, public;
-- Exercise the warm cache before a type change invalidates it.
SELECT id FROM schema_docs
ORDER BY content OPERATOR(bm25_real.<@>) 'target'::text LIMIT 1;
-- Invalidate even an already-warm OID cache under the hostile search_path.
CREATE TYPE bm25_shadow.cache_reset AS (dummy integer);

-- Real operators must still be recognized/re-written for all four signatures.
EXPLAIN (COSTS OFF)
SELECT id FROM schema_docs
ORDER BY content OPERATOR(bm25_real.<@>) 'target'::text LIMIT 1;
SELECT id FROM schema_docs
ORDER BY content OPERATOR(bm25_real.<@>) 'target'::text LIMIT 1;
EXPLAIN (COSTS OFF)
SELECT id FROM schema_docs
ORDER BY content OPERATOR(bm25_real.<@>) 'target'::bm25_real.bm25query
LIMIT 1;
SELECT id FROM schema_docs
ORDER BY content OPERATOR(bm25_real.<@>) 'target'::bm25_real.bm25query
LIMIT 1;
EXPLAIN (COSTS OFF)
SELECT id FROM schema_docs
ORDER BY tags OPERATOR(bm25_real.<@>) 'target'::text LIMIT 1;
SELECT id FROM schema_docs
ORDER BY tags OPERATOR(bm25_real.<@>) 'target'::text LIMIT 1;
EXPLAIN (COSTS OFF)
SELECT id FROM schema_docs
ORDER BY tags OPERATOR(bm25_real.<@>) 'target'::bm25_real.bm25query LIMIT 1;
SELECT id FROM schema_docs
ORDER BY tags OPERATOR(bm25_real.<@>) 'target'::bm25_real.bm25query LIMIT 1;

-- Parser-selected shadow operators are legitimate user operators, not BM25.
-- Constant left operands must not trigger the extension's column-only check.
SELECT 'x' <@> 'target'::text AS shadow_text,
       'x' <@> 'target'::bm25_real.bm25query AS shadow_query,
       ARRAY['x'] <@> 'target'::text AS shadow_array_text,
       ARRAY['x'] <@> 'target'::bm25_real.bm25query AS shadow_array_query;
SELECT content OPERATOR(bm25_shadow.<@>) 'target'::text AS shadow_text,
       content OPERATOR(bm25_shadow.<@>)
           'target'::bm25_real.bm25query AS shadow_query,
       tags OPERATOR(bm25_shadow.<@>) 'target'::text AS shadow_array_text,
       tags OPERATOR(bm25_shadow.<@>)
           'target'::bm25_real.bm25query AS shadow_array_query
FROM schema_docs ORDER BY id;

-- The planner-injected score stub must resolve in the extension namespace,
-- not through the querying role's search_path. A shadow stub earlier in the
-- path raises if it is ever planned in.
CREATE TYPE bm25_shadow.cache_reset2 AS (dummy integer);
SET enable_seqscan = off;
EXPLAIN (VERBOSE, COSTS OFF)
SELECT id FROM schema_docs
ORDER BY content OPERATOR(bm25_real.<@>) 'target'::text LIMIT 1;
SELECT id FROM schema_docs
ORDER BY content OPERATOR(bm25_real.<@>) 'target'::text LIMIT 1;
SELECT id, content OPERATOR(bm25_real.<@>) 'target'::text < 0 AS scored
FROM schema_docs
ORDER BY content OPERATOR(bm25_real.<@>) 'target'::text LIMIT 1;

-- Before ALTER EXTENSION UPDATE adds the internal overload, a new binary
-- must reuse scores through the legacy no-argument function OID, passing
-- the planner-only internal argument and never resolving through search_path.
ALTER EXTENSION pg_textsearch
    DROP FUNCTION bm25_real.bm25_get_current_score(internal);
DROP FUNCTION bm25_real.bm25_get_current_score(internal);
EXPLAIN (VERBOSE, COSTS OFF)
SELECT id, content OPERATOR(bm25_real.<@>) 'target'::text AS score
FROM schema_docs ORDER BY score LIMIT 1;
SELECT id, round((content OPERATOR(bm25_real.<@>) 'target'::text)::numeric,
                 6) AS score
FROM schema_docs
ORDER BY content OPERATOR(bm25_real.<@>) 'target'::text LIMIT 1;
DROP FUNCTION bm25_shadow.bm25_get_current_score();
DROP FUNCTION bm25_shadow.bm25_get_current_score(internal);

-- The stub lookup must not require the querying role to hold USAGE on the
-- extension schema. A reader granted SELECT on an owner's view over an
-- indexed table can plan and run the index-ordered query without naming,
-- using, or even seeing the extension schema.
CREATE ROLE schema_view_reader;
CREATE VIEW public.schema_docs_top AS
    SELECT id FROM schema_docs
    ORDER BY content OPERATOR(bm25_real.<@>) 'target'::text LIMIT 1;
GRANT SELECT ON public.schema_docs_top TO schema_view_reader;
SET ROLE schema_view_reader;
SET search_path = public;
SELECT has_schema_privilege('bm25_real', 'USAGE') AS reader_has_usage;
SELECT id AS reader_top FROM public.schema_docs_top;
RESET search_path;
RESET ROLE;
SET search_path = bm25_shadow, bm25_real, public;
DROP VIEW public.schema_docs_top;
DROP ROLE schema_view_reader;

-- Namespace renames must not leave stale schema names in the OID cache.
ALTER SCHEMA bm25_real RENAME TO bm25_renamed;
SET search_path = bm25_shadow, bm25_renamed, public;
SELECT id FROM bm25_renamed.schema_docs
ORDER BY content OPERATOR(bm25_renamed.<@>) 'target'::text LIMIT 1;
SET search_path = public;
SELECT id FROM bm25_renamed.schema_docs
ORDER BY tags OPERATOR(bm25_renamed.<@>) 'target'::text LIMIT 1;
-- The typed constructor must not name the schema it was installed in.
SELECT id FROM bm25_renamed.schema_docs AS schema_docs
ORDER BY schema_docs OPERATOR(bm25_renamed.<@>)
    bm25_renamed.bm25_query(
    'bm25_renamed.schema_text_idx', bm25_renamed.bm25_field('content', 'target', 2))
LIMIT 1;
RESET search_path;
RESET enable_seqscan;
DROP INDEX bm25_renamed.schema_text_idx;
DROP INDEX bm25_renamed.schema_array_idx;
SET client_min_messages = warning;
DROP SCHEMA bm25_shadow CASCADE;
DROP EXTENSION pg_textsearch;

-- Warm the absent-extension cache, then recreate with new object OIDs.
-- This must also work on PG17 releases without an extension syscache.
SELECT 1 AS without_extension;
CREATE EXTENSION pg_textsearch SCHEMA bm25_renamed;
SET search_path = bm25_renamed, public;
CREATE INDEX schema_text_idx ON schema_docs USING bm25(content)
    WITH (text_config='english');
SET enable_seqscan = off;
SELECT id FROM schema_docs ORDER BY content <@> 'target'::text LIMIT 1;
SELECT id FROM schema_docs ORDER BY content <@> 'target'::bm25query LIMIT 1;
RESET enable_seqscan;
RESET search_path;
DROP TABLE bm25_renamed.schema_docs;
DROP EXTENSION pg_textsearch;
DROP SCHEMA bm25_renamed;

-- Parse analysis must not execute user-defined immutable functions in score
-- operands. Planning the stored query may still fold the function.
CREATE EXTENSION pg_textsearch;
CREATE TABLE parse_fold_docs (id integer, body text, note text);
INSERT INTO parse_fold_docs VALUES (1, 'q', 'n'), (2, 'other', 'n');
CREATE INDEX parse_fold_idx ON parse_fold_docs USING bm25(body)
    WITH (text_config='simple');
CREATE ROLE parse_fold_user;
CREATE SCHEMA AUTHORIZATION parse_fold_user;
GRANT SELECT ON parse_fold_docs TO parse_fold_user;
CREATE FUNCTION parse_fold_user_fn(text) RETURNS bm25query
    LANGUAGE plpgsql IMMUTABLE AS $$
BEGIN
    RAISE NOTICE 'parse_fold_user_fn called';
    RETURN to_bm25query($1);
END
$$;
CREATE TYPE parse_fold_ordered_text;
CREATE FUNCTION parse_fold_ordered_text_in(cstring)
    RETURNS parse_fold_ordered_text
    AS 'textin' LANGUAGE internal IMMUTABLE STRICT;
CREATE FUNCTION parse_fold_ordered_text_out(parse_fold_ordered_text)
    RETURNS cstring
    AS 'textout' LANGUAGE internal IMMUTABLE STRICT;
CREATE TYPE parse_fold_ordered_text (
    INPUT = parse_fold_ordered_text_in,
    OUTPUT = parse_fold_ordered_text_out,
    INTERNALLENGTH = variable,
    STORAGE = extended,
    CATEGORY = 'S',
    COLLATABLE = true);
CREATE CAST (parse_fold_ordered_text AS text)
    WITHOUT FUNCTION AS IMPLICIT;
CREATE CAST (text AS parse_fold_ordered_text)
    WITHOUT FUNCTION AS IMPLICIT;
CREATE FUNCTION parse_fold_cmp(parse_fold_ordered_text,
                               parse_fold_ordered_text) RETURNS integer
    LANGUAGE plpgsql IMMUTABLE AS $$
BEGIN
    RAISE NOTICE 'parse_fold_cmp called';
    RETURN pg_catalog.bttextcmp($1::text, $2::text);
END
$$;
CREATE FUNCTION parse_fold_lt(parse_fold_ordered_text,
                              parse_fold_ordered_text) RETURNS boolean
    LANGUAGE sql IMMUTABLE RETURN $1::text < $2::text;
CREATE FUNCTION parse_fold_le(parse_fold_ordered_text,
                              parse_fold_ordered_text) RETURNS boolean
    LANGUAGE sql IMMUTABLE RETURN $1::text <= $2::text;
CREATE FUNCTION parse_fold_eq(parse_fold_ordered_text,
                              parse_fold_ordered_text) RETURNS boolean
    LANGUAGE plpgsql IMMUTABLE AS $$
BEGIN
    RAISE NOTICE 'parse_fold_eq called';
    RETURN $1::text = $2::text;
END
$$;
CREATE FUNCTION parse_fold_ge(parse_fold_ordered_text,
                              parse_fold_ordered_text) RETURNS boolean
    LANGUAGE sql IMMUTABLE RETURN $1::text >= $2::text;
CREATE FUNCTION parse_fold_gt(parse_fold_ordered_text,
                              parse_fold_ordered_text) RETURNS boolean
    LANGUAGE sql IMMUTABLE RETURN $1::text > $2::text;
CREATE OPERATOR #< (
    LEFTARG = parse_fold_ordered_text,
    RIGHTARG = parse_fold_ordered_text,
    FUNCTION = parse_fold_lt);
CREATE OPERATOR #<= (
    LEFTARG = parse_fold_ordered_text,
    RIGHTARG = parse_fold_ordered_text,
    FUNCTION = parse_fold_le);
CREATE OPERATOR = (
    LEFTARG = parse_fold_ordered_text,
    RIGHTARG = parse_fold_ordered_text,
    FUNCTION = parse_fold_eq);
CREATE OPERATOR #>= (
    LEFTARG = parse_fold_ordered_text,
    RIGHTARG = parse_fold_ordered_text,
    FUNCTION = parse_fold_ge);
CREATE OPERATOR #> (
    LEFTARG = parse_fold_ordered_text,
    RIGHTARG = parse_fold_ordered_text,
    FUNCTION = parse_fold_gt);
CREATE OPERATOR CLASS parse_fold_ordered_text_ops
    DEFAULT FOR TYPE parse_fold_ordered_text USING btree AS
    OPERATOR 1 #<,
    OPERATOR 2 #<=,
    OPERATOR 3 =,
    OPERATOR 4 #>=,
    OPERATOR 5 #>,
    FUNCTION 1 parse_fold_cmp(parse_fold_ordered_text,
                              parse_fold_ordered_text);
SET ROLE parse_fold_user;
SET client_min_messages = notice;
CREATE VIEW parse_fold_user.user_function_view AS
    SELECT id FROM parse_fold_docs
    ORDER BY body <@> parse_fold_user_fn('q') LIMIT 1;
-- MinMaxExpr invokes its type's comparison procedure without a FuncExpr.
CREATE VIEW parse_fold_user.user_comparator_view AS
    SELECT id FROM parse_fold_docs
    ORDER BY body <@> to_bm25query(
        LEAST('q'::parse_fold_ordered_text,
              'z'::parse_fold_ordered_text)::text,
        'parse_fold_idx') LIMIT 1;
-- Built-in array comparison dispatches to the element equality function.
CREATE VIEW parse_fold_user.user_array_operator_view AS
    SELECT id FROM parse_fold_docs
    ORDER BY body <@> to_bm25query(
        CASE WHEN ARRAY['q'::parse_fold_ordered_text] =
                       ARRAY['q'::parse_fold_ordered_text]
             THEN 'q' ELSE 'z' END,
        'parse_fold_idx') LIMIT 1;
-- ANY dispatches to the element equality function as well.
CREATE VIEW parse_fold_user.user_any_operator_view AS
    SELECT id FROM parse_fold_docs
    ORDER BY body <@> to_bm25query(
        CASE WHEN 'q'::parse_fold_ordered_text =
                  ANY (ARRAY['q'::parse_fold_ordered_text])
             THEN 'q' ELSE 'z' END,
        'parse_fold_idx') LIMIT 1;
-- A binary-compatible cast relabels a built-in constant as the user type.
CREATE VIEW parse_fold_user.user_relabel_view AS
    SELECT id FROM parse_fold_docs
    ORDER BY body <@> to_bm25query(
        CASE WHEN ARRAY[('q'::text)::parse_fold_ordered_text] =
                  ARRAY[('q'::text)::parse_fold_ordered_text]
             THEN 'q' ELSE 'z' END,
        'parse_fold_idx') LIMIT 1;
SET client_min_messages = warning;
SELECT * FROM parse_fold_user.user_function_view;
SELECT * FROM parse_fold_user.user_comparator_view;
SELECT * FROM parse_fold_user.user_array_operator_view;
SELECT * FROM parse_fold_user.user_any_operator_view;
SELECT * FROM parse_fold_user.user_relabel_view;
-- Standalone scoring still resolves the index without executing the user
-- function during parse analysis.
SELECT (body <@> parse_fold_user_fn('q')) < 0 AS implicit_user_score
FROM parse_fold_docs WHERE id = 1;

-- Built-in expressions still fold during parse analysis, so a query naming
-- an index on another column is rejected when the view is created.
RESET ROLE;
CREATE INDEX parse_fold_note_idx ON parse_fold_docs USING bm25(note)
    WITH (text_config='simple');
SET ROLE parse_fold_user;
CREATE VIEW parse_fold_user.wrong_column_view AS
    SELECT id FROM parse_fold_docs
    ORDER BY body <@> to_bm25query(lower('Q'), 'parse_fold_note_idx')
    LIMIT 1;
CREATE VIEW parse_fold_user.wrong_named_column_view AS
    SELECT id FROM parse_fold_docs
    ORDER BY body <@> to_bm25query(
        lower('Q'),
        index_name =>
            ('parse_fold_note_idx'::text)::text COLLATE "C")
    LIMIT 1;
CREATE VIEW parse_fold_user.wrong_reordered_column_view AS
    SELECT id FROM parse_fold_docs
    ORDER BY body <@> to_bm25query(
        index_name =>
            ('parse_fold_note_idx'::text)::text COLLATE "C",
        input_text => lower('Q'))
    LIMIT 1;

-- A stored query may name an index that will be restored later.
CREATE VIEW parse_fold_user.late_index_view AS
    SELECT id FROM parse_fold_docs
    ORDER BY body <@> to_bm25query('q', 'parse_fold_late_idx') LIMIT 1;
RESET ROLE;
CREATE INDEX parse_fold_late_idx ON parse_fold_docs USING bm25(body)
    WITH (text_config='simple');
SET ROLE parse_fold_user;
SELECT * FROM parse_fold_user.late_index_view;
RESET ROLE;
DROP SCHEMA parse_fold_user CASCADE;
DROP OWNED BY parse_fold_user;
DROP ROLE parse_fold_user;
DROP FUNCTION parse_fold_user_fn(text);
DROP TYPE parse_fold_ordered_text CASCADE;
DROP TABLE parse_fold_docs;
DROP EXTENSION pg_textsearch;
RESET client_min_messages;
\pset format aligned
