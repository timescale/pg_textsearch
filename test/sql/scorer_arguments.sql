-- The planner-only scorer overloads take an internal argument, which SQL
-- can still supply as NULL through an XMLTABLE column.  Their optional
-- trailing arguments must be checked before use.  Without XML support
-- the XMLTABLE call itself is rejected (scorer_arguments_1.out).  Newer
-- XML-enabled releases reject internal XMLTABLE columns during parse
-- analysis instead (scorer_arguments_2.out).
CREATE EXTENSION IF NOT EXISTS pg_textsearch;
CREATE TABLE scorer_args (id int, body text);
INSERT INTO scorer_args VALUES (1, 'hello world'), (2, 'other words');
CREATE INDEX scorer_args_idx ON scorer_args
USING bm25 (body) WITH (text_config = 'english');
\set VERBOSITY terse
SELECT round(bm25_text_bm25query_score(
           'hello', to_bm25query('hello', 'scorer_args_idx'),
           x.v, 0::int8, NULL::oidvector)::numeric, 4)
FROM XMLTABLE('/a' PASSING (xml '<a/>') COLUMNS v internal PATH 'b') x;
SELECT round(bm25_textarray_bm25query_score(
           ARRAY['hello'], to_bm25query('hello', 'scorer_args_idx'),
           x.v, 0::int8, NULL::oidvector)::numeric, 4)
FROM XMLTABLE('/a' PASSING (xml '<a/>') COLUMNS v internal PATH 'b') x;
SELECT bm25_text_bm25query_score(
           'hello', to_bm25query('hello', 'scorer_args_idx'),
           x.v, 0::int8, a.extra)
FROM XMLTABLE('/a' PASSING (xml '<a/>') COLUMNS v internal PATH 'b') x
CROSS JOIN (VALUES (1, '0 0'::oidvector), (2, '1'::oidvector)) a(id, extra)
ORDER BY a.id;
SELECT bm25_text_bm25query_score(
           'hello', to_bm25query('hello', 'scorer_args_idx'),
           x.v, 0::int8, '1'::oidvector)
FROM XMLTABLE('/a' PASSING (xml '<a/>') COLUMNS v internal PATH 'b') x;
\set VERBOSITY default
DROP TABLE scorer_args;
DROP EXTENSION pg_textsearch;
