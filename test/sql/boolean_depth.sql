-- Deep Boolean operator chains stop at the stack depth limit.  This
-- relies on check_stack_depth(), which sanitizer builds disable, so
-- those runs skip this file (SKIP_STACK_DEPTH_TESTS).
CREATE EXTENSION IF NOT EXISTS pg_textsearch;
SET default_text_search_config = 'english';
CREATE TABLE boolean_depth (id integer, body text);
INSERT INTO boolean_depth
SELECT i, 'word' || i FROM generate_series(1, 50) i;
CREATE INDEX boolean_depth_idx ON boolean_depth
USING bm25 (body) WITH (text_config = 'english');
SET enable_seqscan = off;
SET enable_bitmapscan = off;
\set VERBOSITY terse
SELECT count(*) FROM boolean_depth
WHERE body @@ (SELECT string_agg('x:A', ' | ')::tsquery
               FROM generate_series(1, 300000));
\set VERBOSITY default
RESET enable_bitmapscan;
RESET enable_seqscan;
RESET default_text_search_config;
DROP TABLE boolean_depth;
DROP EXTENSION pg_textsearch;
