-- Test indexing of documents whose unique-token volume would otherwise
-- exceed Postgres's tsvector 1 MB lexeme dictionary cap.
CREATE EXTENSION IF NOT EXISTS pg_textsearch;
SET client_min_messages = WARNING;

-- Sanity: bare to_tsvector still rejects oversized inputs.
DO $$
DECLARE
    big_doc text;
BEGIN
    SELECT string_agg('w' || gs::text, ' ')
      INTO big_doc
      FROM generate_series(1, 250000) gs;
    PERFORM to_tsvector('english', big_doc);
    RAISE EXCEPTION 'to_tsvector unexpectedly succeeded';
EXCEPTION WHEN program_limit_exceeded THEN
    RAISE NOTICE 'to_tsvector rejected oversized input as expected';
END $$;

-- CREATE INDEX over a >2 MB many-unique-token document must succeed.
CREATE TABLE large_docs (id int, content text);
INSERT INTO large_docs VALUES (1, 'short doc with hello world');
INSERT INTO large_docs (id, content)
SELECT 2, string_agg('w' || gs::text, ' ')
  FROM generate_series(1, 250000) gs;
INSERT INTO large_docs VALUES (3, 'another short doc mentioning hello');

SELECT id, length(content) > 1048576 AS oversized FROM large_docs ORDER BY id;

CREATE INDEX large_idx ON large_docs USING bm25 (content text_bm25_ops)
    WITH (text_config = 'english');

-- Index scan: a token from the large doc must be retrievable.
SELECT id FROM large_docs
ORDER BY content <@> to_bm25query('w12345', 'large_idx')
LIMIT 1;

-- Index scan over a token that is in two short docs (sanity).
SELECT id FROM large_docs
ORDER BY content <@> to_bm25query('hello', 'large_idx')
LIMIT 5;

-- INSERT (aminsert) of a >2 MB many-unique-token row.
INSERT INTO large_docs (id, content)
SELECT 4, string_agg('z' || gs::text, ' ')
  FROM generate_series(1, 250000) gs;

SELECT id FROM large_docs
ORDER BY content <@> to_bm25query('z67890', 'large_idx')
LIMIT 1;

-- VACUUM after deleting the large rows must succeed.
DELETE FROM large_docs WHERE id IN (2, 4);
VACUUM large_docs;

DROP TABLE large_docs;

-- Each full chunk contributes 254 positions. A term's merged count in one
-- field saturates at 65,535 in builds and writes; other terms, fields and
-- the field length keep their real values.
CREATE TABLE large_tf (id int, title text, body text);
INSERT INTO large_tf VALUES
    (1, 'x', repeat(rpad(repeat('x ', 254), 262144, ' '), 258)
             || repeat('x ', 4) || 'y');
CREATE INDEX large_tf_idx ON large_tf USING bm25 (title, body)
    WITH (text_config = 'simple', b = 0);
INSERT INTO large_tf VALUES
    (2, 'x', repeat(rpad(repeat('x ', 254), 262144, ' '), 258)
             || repeat('x ', 3) || 'y'),
    (3, 'x', repeat(rpad(repeat('x ', 254), 262144, ' '), 260) || 'y'),
    (4, 'x', 'x y');
SET enable_seqscan = off;
SELECT string_agg(id || ':' || round(-score::numeric, 4), ' ' ORDER BY id)
       AS unspilled
FROM (SELECT id, large_tf <@> bm25_query('large_tf_idx', bm25_field('body', 'x'))
                 AS score
      FROM large_tf ORDER BY score LIMIT 10) s \gset
-- The spill merges the compressed build segment into an uncompressed one,
-- which the dump can read.
SET pg_textsearch.compress_segments = off;
SELECT bm25_spill_index('large_tf_idx') AS spilled \gset
SELECT string_agg(id || ':' || round(-score::numeric, 4), ' ' ORDER BY id)
       AS spilled_scores,
       string_agg(id || ':' || round(-score::numeric, 4), ' ' ORDER BY id)
           = :'unspilled' AS spill_kept_scores
FROM (SELECT id, large_tf <@> bm25_query('large_tf_idx', bm25_field('body', 'x'))
                 AS score
      FROM large_tf ORDER BY score LIMIT 10) s;
RESET enable_seqscan;
SELECT field_id, total_tokens
FROM bm25_test_metapage_fields('large_tf_idx')
ORDER BY field_id;
SELECT m[1] AS field, m[2] AS lexeme, m[3] AS max_tf, m[4] AS postings
FROM regexp_matches(
         bm25_dump_index('large_tf_idx'),
         'field=(\d) ''(\w+) *'' [^\n]*\n *Block 0: [^\n]*max_tf=(\d+)'
         '[^\n]*\n *Postings: ([^\n]*?) *\n',
         'g') AS m;
RESET pg_textsearch.compress_segments;
DROP TABLE large_tf;
DROP EXTENSION pg_textsearch CASCADE;
