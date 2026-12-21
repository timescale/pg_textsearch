-- Uses the existing test module installed in injection-enabled CI builds.
-- This case itself does not require injection points.
SET client_min_messages = warning;
CREATE EXTENSION pg_textsearch;
CREATE EXTENSION pg_textsearch_test;
CREATE TABLE hint_copy_docs (id int, body text);
INSERT INTO hint_copy_docs
SELECT g, 'common' FROM generate_series(1, 1000) g;
CREATE INDEX hint_copy_idx ON hint_copy_docs USING bm25(body)
    WITH (text_config='english');
ANALYZE hint_copy_docs;
SET enable_seqscan = off;

-- Validate zeroed padding, full datum copying and plan serialization.
-- Use both implicit index resolution and an explicitly named index.
SELECT pg_textsearch_test_query_hint_roundtrip($q$
    SELECT id FROM hint_copy_docs WHERE id < 100
    ORDER BY body <@> 'common'::bm25query LIMIT 10 OFFSET 2
$q$, 12) AS typed_query_roundtrip;
SELECT pg_textsearch_test_query_hint_roundtrip($q$
    SELECT id FROM hint_copy_docs WHERE id < 100
    ORDER BY body <@> to_bm25query('common', 'hint_copy_idx') LIMIT 20
$q$, 20) AS explicit_query_roundtrip;

-- Typed (V3) constants carry the same hint. The STABLE constructor itself
-- is a runtime expression, so supply its result as a literal.
SELECT pg_textsearch_test_query_hint_roundtrip(format($q$
    SELECT id FROM hint_copy_docs WHERE id < 100
    ORDER BY hint_copy_docs <@> %L::bm25rowquery LIMIT 20
$q$, bm25_query('hint_copy_idx', bm25_field('body', 'common'))),
    20) AS v3_query_roundtrip;

-- Without a constant hint, backoff must still satisfy the filtered LIMIT.
SET pg_textsearch.default_limit = 5;
SELECT count(*) AS n FROM (
    SELECT id FROM hint_copy_docs WHERE id > 900
    ORDER BY hint_copy_docs <@> bm25_query(
        'hint_copy_idx', bm25_field('body', 'common'))
    LIMIT 20
) hits \gset
\echo Runtime hits: :n
RESET pg_textsearch.default_limit;

-- A value truncated inside its fixed or typed header is corrupt and must
-- be rejected before the missing bytes are read (a guard page follows it),
-- both when printed and when compared.
DO $$
DECLARE
    query bm25rowquery := bm25_query(
        'hint_copy_idx', bm25_field('body', 'common'));
BEGIN
    FOR size IN 4..19 LOOP
        BEGIN
            PERFORM pg_textsearch_test_query_truncate(query, size);
            RAISE EXCEPTION 'accepted a query truncated to % bytes', size;
        EXCEPTION WHEN data_corrupted THEN
            NULL;
        END;
        BEGIN
            PERFORM pg_textsearch_test_query_truncate(query, size,
                'bm25rowquery_eq(bm25rowquery, bm25rowquery)'::regprocedure);
            RAISE EXCEPTION 'compared a query truncated to % bytes', size;
        EXCEPTION WHEN data_corrupted THEN
            NULL;
        END;
    END LOOP;
END $$;

-- Exercise a large query value, where redundant datum copies cost more.
SELECT pg_textsearch_test_query_hint_roundtrip(format($q$
    SELECT id FROM hint_copy_docs WHERE id < 100
    ORDER BY body <@> %L::bm25query LIMIT 10
$q$, repeat('common ', 10000)), 10) AS large_query_roundtrip;

RESET enable_seqscan;
DROP TABLE hint_copy_docs;
DROP EXTENSION pg_textsearch_test;
DROP EXTENSION pg_textsearch;
