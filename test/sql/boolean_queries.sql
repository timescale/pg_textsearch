CREATE EXTENSION pg_textsearch;

SET default_text_search_config = 'pg_catalog.english';

CREATE TABLE boolean_docs (
    id integer PRIMARY KEY,
    body text NOT NULL
);

INSERT INTO boolean_docs VALUES
    (1, 'refund approved'),
    (2, 'refund fraud'),
    (3, 'fraud refund investigation'),
    (4, 'billing refund request'),
    (5, 'billing question'),
    (8, ''),
    (9, 'the');

SET client_min_messages = WARNING;
CREATE INDEX boolean_docs_body_idx ON boolean_docs USING bm25(body)
    WITH (text_config = 'english');
RESET client_min_messages;

INSERT INTO boolean_docs VALUES
    (6, 'refund fraud followup'),
    (7, 'refund suspected fraud');

SET enable_seqscan = off;

SET pg_textsearch.memtable_cache_enabled = off;
SELECT id
FROM boolean_docs
WHERE body @@ to_tsquery('english', '!fraud')
ORDER BY id;
RESET pg_textsearch.memtable_cache_enabled;

EXPLAIN (COSTS OFF)
SELECT id
FROM boolean_docs
WHERE body @@ to_tsquery('english', 'refund & fraud');

CREATE FUNCTION pg_temp.has_ranked_boolean_scan(query text)
RETURNS boolean
LANGUAGE plpgsql
AS $$
DECLARE
    plan jsonb;
BEGIN
    EXECUTE 'EXPLAIN (FORMAT JSON, COSTS OFF) ' || query INTO plan;
    RETURN jsonb_path_exists(plan,
        '$.** ? (@."Node Type" == "Index Scan"'
        ' && exists(@."Index Cond") && exists(@."Order By"))');
END
$$;

CREATE FUNCTION pg_temp.first_plan_child(query text)
RETURNS text
LANGUAGE plpgsql
AS $$
DECLARE
    plan json;
BEGIN
    EXECUTE 'EXPLAIN (FORMAT JSON, COSTS OFF) ' || query INTO plan;
    RETURN plan->0->'Plan'->'Plans'->0->>'Node Type';
END
$$;

CREATE TEMP TABLE boolean_other (id integer);
INSERT INTO boolean_other SELECT generate_series(1, 9);

\pset format unaligned
SET enable_sort = off;
SELECT pg_temp.has_ranked_boolean_scan($query$
    SELECT id
    FROM boolean_docs
    WHERE body @@ to_tsquery('english', 'refund')
    ORDER BY body <@> to_bm25query('refund', 'boolean_docs_body_idx')
    LIMIT 1
$query$) AS combined_path_uses_index;
SET enable_nestloop = off;
SELECT pg_temp.has_ranked_boolean_scan($query$
    SELECT d.id
    FROM boolean_docs d
    JOIN boolean_other other ON other.id = d.id
    WHERE d.body @@ to_tsquery('english', 'refund')
    ORDER BY d.body <@> to_bm25query('refund', 'boolean_docs_body_idx')
    LIMIT 1
$query$) AS combined_join_path_uses_index;
SELECT (
    SELECT id
    FROM boolean_docs
    WHERE body @@ to_tsquery('english', 'fraud')
    ORDER BY body <@> to_bm25query('refund', 'boolean_docs_body_idx')
    LIMIT 1
) = 2 AS combined_query_ranks_matches;
RESET enable_nestloop;
RESET enable_sort;
\pset format aligned

SELECT id
FROM boolean_docs
WHERE body @@ to_tsquery('english', 'refund & fraud')
ORDER BY id;

SELECT id
FROM boolean_docs
WHERE body @@ to_tsquery('english', 'refund | fraud')
ORDER BY id;

SELECT id
FROM boolean_docs
WHERE body @@ to_tsquery('english', 'refund & !fraud')
ORDER BY id;

SELECT id
FROM boolean_docs
WHERE body @@ to_tsquery('english', 'billing & (refund | !question)')
ORDER BY id;

SELECT id
FROM boolean_docs
WHERE body @@ to_tsquery('english', 'refund <-> fraud')
ORDER BY id;

SELECT id
FROM boolean_docs
WHERE body @@ to_tsquery('english', '!fraud')
ORDER BY id;

SELECT id
FROM boolean_docs
WHERE body @@ to_tsquery('english', 'refund | !fraud')
ORDER BY id;

SELECT id
FROM boolean_docs
WHERE body @@ to_tsquery('english', '!(refund <-> fraud)')
ORDER BY id;

SELECT id
FROM boolean_docs
WHERE body @@ to_tsquery('english', 'refund:*')
ORDER BY id;

SELECT id
FROM boolean_docs
WHERE body @@ to_tsquery('english', 'refund:A')
ORDER BY id;

SET plan_cache_mode = force_generic_plan;
PREPARE boolean_scan(tsquery) AS
SELECT id
FROM boolean_docs
WHERE body @@ $1
ORDER BY id;

EXPLAIN (COSTS OFF)
EXECUTE boolean_scan(to_tsquery('english', 'refund & !fraud'));

EXECUTE boolean_scan(to_tsquery('english', 'refund & fraud'));
EXECUTE boolean_scan(to_tsquery('english', '!fraud'));
EXECUTE boolean_scan(to_tsquery('english', 'refund <-> fraud'));
EXECUTE boolean_scan(to_tsquery('english', 'refund:*'));

SET default_text_search_config = 'pg_catalog.simple';
EXECUTE boolean_scan(NULL);
EXECUTE boolean_scan(to_tsquery('simple', 'refund & fraud'));
DEALLOCATE boolean_scan;
RESET plan_cache_mode;

RESET enable_seqscan;
EXPLAIN (COSTS OFF)
SELECT id
FROM boolean_docs
WHERE body @@ to_tsquery('simple', 'refund & fraud');
SET enable_seqscan = off;

SET default_text_search_config = 'pg_catalog.english';
SET client_min_messages = WARNING;
SELECT id
FROM boolean_docs
WHERE body @@ to_tsquery('english', '')
ORDER BY id;

SELECT id
FROM boolean_docs
WHERE body @@ to_tsquery('english', 'the')
ORDER BY id;
RESET client_min_messages;

UPDATE boolean_docs
SET body = 'billing fraud question'
WHERE id = 5;
DELETE FROM boolean_docs WHERE id = 1;
VACUUM boolean_docs;

SELECT id
FROM boolean_docs
WHERE body @@ to_tsquery('english', '!fraud')
ORDER BY id;

SELECT id
FROM boolean_docs
WHERE body @@ to_tsquery('english', 'refund & !fraud')
ORDER BY id;

RESET enable_seqscan;
RESET default_text_search_config;

DROP TABLE boolean_docs;

CREATE TABLE boolean_empty_docs (
    id integer PRIMARY KEY,
    body text NOT NULL
);

SET client_min_messages = WARNING;
CREATE INDEX boolean_empty_docs_body_idx ON boolean_empty_docs USING bm25(body)
    WITH (text_config = 'english');
RESET client_min_messages;

INSERT INTO boolean_empty_docs VALUES
    (1, ''),
    (2, 'the');

SET enable_seqscan = off;
SET pg_textsearch.memtable_cache_enabled = off;
SELECT id
FROM boolean_empty_docs
WHERE body @@ to_tsquery('english', '!missing')
ORDER BY id;
RESET pg_textsearch.memtable_cache_enabled;

SELECT bm25_spill_index('boolean_empty_docs_body_idx') IS NOT NULL
    AS spilled_empty_docs;

INSERT INTO boolean_empty_docs VALUES
    (3, ''),
    (4, 'the');

SELECT bm25_spill_index('boolean_empty_docs_body_idx') IS NOT NULL
    AS spilled_more_empty_docs;
SELECT bm25_force_merge('boolean_empty_docs_body_idx');

SELECT id
FROM boolean_empty_docs
WHERE body @@ to_tsquery('english', '!missing')
ORDER BY id;

RESET enable_seqscan;
DROP TABLE boolean_empty_docs;

CREATE TABLE boolean_segment_docs (
    id integer PRIMARY KEY,
    body text NOT NULL
);

INSERT INTO boolean_segment_docs VALUES
    (1, 'alpha beta'),
    (2, 'alpha'),
    (3, 'beta');

SET client_min_messages = WARNING;
CREATE INDEX boolean_segment_docs_body_idx
    ON boolean_segment_docs USING bm25(body)
    WITH (text_config = 'english');
RESET client_min_messages;

INSERT INTO boolean_segment_docs VALUES
    (4, 'gamma delta'),
    (5, 'gamma'),
    (6, 'delta'),
    (7, 'alpha gamma');

SELECT bm25_spill_index('boolean_segment_docs_body_idx') IS NOT NULL
    AS spilled_segment_docs;

INSERT INTO boolean_segment_docs VALUES
    (8, 'alpha delta'),
    (9, 'beta gamma'),
    (10, 'epsilon');

DELETE FROM boolean_segment_docs WHERE id = 2;
VACUUM boolean_segment_docs;

SET enable_seqscan = off;

SELECT array_agg(id ORDER BY id) AS nested_matches
FROM boolean_segment_docs
WHERE body @@ to_tsquery('english', '(alpha & beta) | (gamma & delta)');

SELECT array_agg(id ORDER BY id) AS anchored_not_matches
FROM boolean_segment_docs
WHERE body @@ to_tsquery('english', 'alpha & !gamma');

SELECT array_agg(id ORDER BY id) AS duplicate_term_matches
FROM boolean_segment_docs
WHERE body @@ to_tsquery('english', 'alpha | alpha');

SELECT count(*) AS missing_and_matches
FROM boolean_segment_docs
WHERE body @@ to_tsquery('english', 'alpha & missing');

SELECT array_agg(id ORDER BY id) AS mixed_source_matches
FROM boolean_segment_docs
WHERE body @@ to_tsquery('english', 'alpha | epsilon');

SELECT array_agg(id ORDER BY id) AS pure_negative_matches
FROM boolean_segment_docs
WHERE body @@ to_tsquery('english', '!missing');

SELECT array_agg(id ORDER BY id) AS phrase_matches
FROM boolean_segment_docs
WHERE body @@ to_tsquery('english', 'alpha <-> beta');

RESET enable_seqscan;
DROP TABLE boolean_segment_docs;

SET default_text_search_config = 'pg_catalog.simple';

CREATE TABLE boolean_prefix_docs (
    id integer PRIMARY KEY,
    body text NOT NULL
);

INSERT INTO boolean_prefix_docs VALUES
    (1, 'cat'),
    (2, 'cater'),
    (3, 'dog');

SET client_min_messages = WARNING;
SET pg_textsearch.compress_segments = off;
CREATE INDEX boolean_prefix_docs_body_idx
    ON boolean_prefix_docs USING bm25(body)
    WITH (text_config = 'simple');
RESET client_min_messages;

INSERT INTO boolean_prefix_docs VALUES
    (4, 'cattle'),
    (5, 'catalog'),
    (6, 'catch');

\pset format unaligned
SELECT bm25_spill_index('boolean_prefix_docs_body_idx') IS NOT NULL
    AS spilled_prefix_docs;
RESET pg_textsearch.compress_segments;

INSERT INTO boolean_prefix_docs VALUES
    (7, 'catfish'),
    (8, 'category'),
    (9, 'bird'),
    (10, 'cat cater');

SET enable_seqscan = off;

SELECT array_agg(id ORDER BY id) AS prefix_matches
FROM boolean_prefix_docs
WHERE body @@ to_tsquery('simple', 'cat:*');
\pset format aligned

RESET enable_seqscan;
DROP TABLE boolean_prefix_docs;

CREATE TABLE boolean_broad_prefix_docs (
    id integer PRIMARY KEY,
    body text NOT NULL
);

INSERT INTO boolean_broad_prefix_docs
SELECT id,
       CASE WHEN id <= 257
           THEN format('broadprefix%s', lpad(id::text, 4, '0'))
           ELSE 'unrelated'
       END
FROM generate_series(1, 258) AS id;

SET client_min_messages = WARNING;
CREATE INDEX boolean_broad_prefix_docs_body_idx
    ON boolean_broad_prefix_docs USING bm25(body)
    WITH (text_config = 'simple');
RESET client_min_messages;

SET enable_seqscan = off;

\pset format unaligned
SELECT count(*) AS broad_prefix_matches
FROM boolean_broad_prefix_docs
WHERE body @@ to_tsquery('simple', 'broadprefix:*');
\pset format aligned

RESET enable_seqscan;
DROP TABLE boolean_broad_prefix_docs;

SET default_text_search_config = 'pg_catalog.english';

CREATE TABLE boolean_seek_docs (
    id integer PRIMARY KEY,
    body text NOT NULL
);

INSERT INTO boolean_seek_docs
SELECT id,
       concat_ws(' ',
           CASE WHEN id % 2 = 0 THEN 'common' END,
           CASE WHEN id % 997 = 0 OR id = 5001 THEN 'anchor' END)
FROM generate_series(1, 5001) AS id;

SET client_min_messages = WARNING;
CREATE INDEX boolean_seek_docs_body_idx
    ON boolean_seek_docs USING bm25(body)
    WITH (text_config = 'english');
RESET client_min_messages;

ANALYZE boolean_seek_docs;

\pset format unaligned
SELECT pg_temp.first_plan_child($query$
    SELECT id
    FROM boolean_seek_docs
    WHERE body @@ to_tsquery('english', 'common')
    LIMIT 1
$query$) = 'Seq Scan' AS boolean_limit_avoids_materializing_index;
\pset format aligned

SET enable_seqscan = off;

\pset format unaligned
SELECT array_agg(id ORDER BY id) AS galloping_seek_matches
FROM boolean_seek_docs
WHERE body @@ to_tsquery('english', 'anchor & common');
\pset format aligned

RESET enable_seqscan;
DROP TABLE boolean_seek_docs;

CREATE TABLE boolean_memtable_stream_docs (
    id integer PRIMARY KEY,
    body text NOT NULL
);

SET client_min_messages = WARNING;
CREATE INDEX boolean_memtable_stream_docs_body_idx
    ON boolean_memtable_stream_docs USING bm25(body)
    WITH (text_config = 'english');
RESET client_min_messages;

SET pg_textsearch.bulk_load_threshold = 0;
SET pg_textsearch.memtable_pages_threshold = 0;

INSERT INTO boolean_memtable_stream_docs
SELECT id,
       concat_ws(' ',
           CASE WHEN id % 2 = 0 THEN 'common' END,
           CASE WHEN id % 997 = 0 OR id = 5001 THEN 'anchor' END,
           CASE WHEN id = 5001 THEN 'alternative' END,
           'ubiquitous')
FROM generate_series(1, 5001) AS id;

SET enable_seqscan = off;

\pset format unaligned
SELECT array_agg(id ORDER BY id) AS memtable_selective_and_matches
FROM boolean_memtable_stream_docs
WHERE body @@ to_tsquery('english', 'anchor & common');

SELECT array_agg(id ORDER BY id) AS memtable_nested_matches
FROM boolean_memtable_stream_docs
WHERE body @@ to_tsquery(
    'english', 'anchor & (common | alternative)');

SELECT array_agg(id ORDER BY id) AS memtable_anchored_not_matches
FROM boolean_memtable_stream_docs
WHERE body @@ to_tsquery('english', 'anchor & !common');

SELECT count(*) AS memtable_nested_not_matches
FROM boolean_memtable_stream_docs
WHERE body @@ to_tsquery(
    'english', '(alternative | !common) & ubiquitous');
\pset format aligned

SET pg_textsearch.memtable_cache_enabled = off;

\pset format unaligned
SELECT array_agg(id ORDER BY id) AS chain_selective_and_matches
FROM boolean_memtable_stream_docs
WHERE body @@ to_tsquery('english', 'anchor & common');

SELECT count(*) AS chain_nested_not_matches
FROM boolean_memtable_stream_docs
WHERE body @@ to_tsquery(
    'english', '(alternative | !common) & ubiquitous');
\pset format aligned

RESET pg_textsearch.memtable_cache_enabled;
RESET enable_seqscan;
RESET pg_textsearch.bulk_load_threshold;
RESET pg_textsearch.memtable_pages_threshold;
DROP TABLE boolean_memtable_stream_docs;

CREATE TABLE boolean_many_term_docs (
    id integer PRIMARY KEY,
    body text NOT NULL
);

INSERT INTO boolean_many_term_docs
SELECT document, query.body
FROM generate_series(1, 1000) AS document
CROSS JOIN (
    SELECT string_agg(format('term%s', term), ' ') AS body
    FROM generate_series(1, 201) AS term
) AS query;

SET pg_textsearch.compress_segments = off;
SET client_min_messages = WARNING;
CREATE INDEX boolean_many_term_docs_body_idx
    ON boolean_many_term_docs USING bm25(body)
    WITH (text_config = 'simple');
RESET client_min_messages;
RESET pg_textsearch.compress_segments;

CREATE FUNCTION pg_temp.boolean_and_query(term_count integer)
RETURNS tsquery
LANGUAGE sql
IMMUTABLE
STRICT
AS $$
    SELECT string_agg(format('term%s', term), ' & ')::tsquery
    FROM generate_series(1, term_count) AS term
$$;

CREATE FUNCTION pg_temp.boolean_repeated_or_query(term_count integer)
RETURNS tsquery
LANGUAGE sql
IMMUTABLE
STRICT
AS $$
    SELECT string_agg('term1', ' | ')::tsquery
    FROM generate_series(1, term_count)
$$;

SET default_text_search_config = 'pg_catalog.simple';
SELECT pg_temp.boolean_and_query(64)::text AS query \gset exact_limit_
SELECT pg_temp.boolean_and_query(201)::text AS query \gset oversized_
SELECT pg_temp.boolean_repeated_or_query(65)::text AS query \gset repeated_

\pset format unaligned
SELECT pg_temp.first_plan_child(format(
    'SELECT count(*) FROM boolean_many_term_docs WHERE body @@ %L::tsquery',
    :'oversized_query'
)) = 'Seq Scan' AS oversized_boolean_falls_back;
SELECT pg_temp.first_plan_child(format(
    'SELECT count(*) FROM boolean_many_term_docs WHERE body @@ %L::tsquery',
    :'repeated_query'
)) = 'Seq Scan' AS repeated_boolean_falls_back;

SET enable_seqscan = off;
SELECT pg_temp.first_plan_child(format(
    'SELECT count(*) FROM boolean_many_term_docs WHERE body @@ %L::tsquery',
    :'exact_limit_query'
)) = 'Index Scan' AS exact_operand_limit_uses_index;
SELECT count(*) = 1000 AS exact_operand_limit_succeeds
FROM boolean_many_term_docs
WHERE body @@ :'exact_limit_query'::tsquery;
RESET enable_seqscan;
\pset format aligned
DROP TABLE boolean_many_term_docs;

-- Multicolumn Boolean scans.  A multi-field memtable record stores a
-- fields header plus one vector per key, so a reader that assumes the
-- legacy single-vector payload misreads a memtable-resident document.
-- A scan must also resolve each @@ key against its own key ordinal
-- rather than answering every key from ordinal zero.  Both properties
-- must hold identically before and after a spill.
CREATE TABLE boolean_multi_docs (
    id integer PRIMARY KEY,
    title text NOT NULL,
    body text NOT NULL
);

SET default_text_search_config = 'pg_catalog.english';

INSERT INTO boolean_multi_docs
SELECT g, 'alpha title ' || g, 'beta body ' || g
FROM generate_series(1, 20) g;

SET client_min_messages = WARNING;
CREATE INDEX boolean_multi_idx ON boolean_multi_docs USING bm25(
    title text_bm25_ops (text_config = 'english'),
    body text_bm25_ops (text_config = 'english')
) WITH (text_config = 'english', compaction = 'off');
RESET client_min_messages;

-- CREATE INDEX published a segment; this row stays memtable-resident.
INSERT INTO boolean_multi_docs
VALUES (21, 'alpha memtable title', 'gamma memtable body');

SET enable_seqscan = off;
\pset format unaligned
SELECT pg_temp.first_plan_child(
    'SELECT count(*) FROM boolean_multi_docs'
    ' WHERE title @@ ''alpha''::tsquery'
) = 'Index Scan' AS multi_memtable_uses_index;
SELECT count(*) = 21 AS multi_memtable_key0_matches
FROM boolean_multi_docs WHERE title @@ 'alpha'::tsquery;
SELECT pg_temp.first_plan_child(
    'SELECT count(*) FROM boolean_multi_docs'
    ' WHERE body @@ ''gamma''::tsquery'
) = 'Index Scan' AS multi_memtable_key1_uses_index;
SELECT count(*) = 1 AS multi_memtable_key1_memtable_only
FROM boolean_multi_docs WHERE body @@ 'gamma'::tsquery;
SELECT count(*) = 20 AS multi_memtable_key1_segment_only
FROM boolean_multi_docs WHERE body @@ 'beta'::tsquery;

SELECT bm25_spill_index('boolean_multi_idx') > 0 AS multi_spill_ran;

SELECT count(*) = 21 AS multi_spilled_key0_matches
FROM boolean_multi_docs WHERE title @@ 'alpha'::tsquery;
SELECT pg_temp.first_plan_child(
    'SELECT count(*) FROM boolean_multi_docs'
    ' WHERE body @@ ''gamma''::tsquery'
) = 'Index Scan' AS multi_spilled_key1_uses_index;
SELECT count(*) = 1 AS multi_spilled_key1_memtable_only
FROM boolean_multi_docs WHERE body @@ 'gamma'::tsquery;
SELECT count(*) = 20 AS multi_spilled_key1_segment_only
FROM boolean_multi_docs WHERE body @@ 'beta'::tsquery;
\pset format aligned
RESET enable_seqscan;
DROP TABLE boolean_multi_docs;

-- A key's own analyzer, not the index-level default, decides whether a
-- Boolean scan can answer that key.  A mismatch must fall back to a
-- sequential scan rather than be planned and then rejected.
CREATE TABLE boolean_multi_cfg (
    id integer PRIMARY KEY,
    title text NOT NULL,
    body text NOT NULL
);

INSERT INTO boolean_multi_cfg VALUES (1, 'alpha title', 'gamma body');

SET client_min_messages = WARNING;
CREATE INDEX boolean_multi_cfg_idx ON boolean_multi_cfg USING bm25(
    title text_bm25_ops (text_config = 'english'),
    body text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'english', compaction = 'off');
RESET client_min_messages;

SET enable_seqscan = off;
\pset format unaligned
SET default_text_search_config = 'pg_catalog.english';
SELECT pg_temp.first_plan_child(
    'SELECT count(*) FROM boolean_multi_cfg'
    ' WHERE title @@ ''alpha''::tsquery'
) = 'Index Scan' AS cfg_key0_english_uses_index;
SELECT pg_temp.first_plan_child(
    'SELECT count(*) FROM boolean_multi_cfg'
    ' WHERE body @@ ''gamma''::tsquery'
) = 'Seq Scan' AS cfg_key1_english_falls_back;

SET default_text_search_config = 'pg_catalog.simple';
SELECT pg_temp.first_plan_child(
    'SELECT count(*) FROM boolean_multi_cfg'
    ' WHERE body @@ ''gamma''::tsquery'
) = 'Index Scan' AS cfg_key1_simple_uses_index;
SELECT count(*) = 1 AS cfg_key1_simple_matches
FROM boolean_multi_cfg WHERE body @@ 'gamma'::tsquery;
\pset format aligned
RESET enable_seqscan;
RESET default_text_search_config;
DROP TABLE boolean_multi_cfg;

-- NULL and empty are different documents, but a multi-field index stores
-- a NULL field as empty, so postings cannot tell them apart.  SQL says
-- `NULL @@ tsquery` is NULL (no match) while `'' @@ !x` is true, so a
-- query that can be satisfied without matching any term must ask the heap
-- about rows whose field is empty instead of returning its NULL rows.
CREATE TABLE boolean_null_docs (
    id integer PRIMARY KEY,
    title text,
    body text
);

SET default_text_search_config = 'pg_catalog.english';

INSERT INTO boolean_null_docs VALUES
    (1, 'foo alpha', 'beta one'),
    (2, '', 'beta two'),
    (3, NULL, 'beta three');
INSERT INTO boolean_null_docs
SELECT g, 'filler' || g, 'beta pad' || g FROM generate_series(10, 40) g;

SET client_min_messages = WARNING;
CREATE INDEX boolean_null_idx ON boolean_null_docs USING bm25(
    title text_bm25_ops (text_config = 'english'),
    body text_bm25_ops (text_config = 'english')
) WITH (text_config = 'english', compaction = 'off');
RESET client_min_messages;

-- Empty and NULL rows that stay memtable-resident.
INSERT INTO boolean_null_docs VALUES
    (4, '', 'beta mem'),
    (5, NULL, 'beta mem');

SET enable_seqscan = off;
\pset format unaligned
SELECT pg_temp.first_plan_child(
    'SELECT count(*) FROM boolean_null_docs'
    ' WHERE title @@ ''!foo''::tsquery'
) = 'Index Scan' AS null_negation_uses_index;
-- 2 and 4 are empty and match; 3 and 5 are NULL and must not.
SELECT string_agg(id::text, ',' ORDER BY id) = '2,4'
    AS null_negation_memtable_ids
FROM boolean_null_docs WHERE title @@ '!foo'::tsquery AND id < 10;
SELECT count(*) = 33 AS null_negation_memtable_total
FROM boolean_null_docs WHERE title @@ '!foo'::tsquery;
-- `x | !y` can also be satisfied with no term present.
SELECT string_agg(id::text, ',' ORDER BY id) = '1,2,4'
    AS null_disjunction_memtable_ids
FROM boolean_null_docs
WHERE title @@ '''foo'' | !''bar'''::tsquery AND id < 10;
-- A query that still requires a term match is unaffected.
SELECT string_agg(id::text, ',' ORDER BY id) = '1'
    AS null_positive_memtable_ids
FROM boolean_null_docs WHERE title @@ 'foo'::tsquery AND id < 10;

SELECT bm25_spill_index('boolean_null_idx') > 0 AS null_spill_ran;

SELECT pg_temp.first_plan_child(
    'SELECT count(*) FROM boolean_null_docs'
    ' WHERE title @@ ''!foo''::tsquery'
) = 'Index Scan' AS null_negation_spilled_uses_index;
SELECT string_agg(id::text, ',' ORDER BY id) = '2,4'
    AS null_negation_spilled_ids
FROM boolean_null_docs WHERE title @@ '!foo'::tsquery AND id < 10;
SELECT count(*) = 33 AS null_negation_spilled_total
FROM boolean_null_docs WHERE title @@ '!foo'::tsquery;
\pset format aligned
RESET enable_seqscan;
DROP TABLE boolean_null_docs;

-- A single-key index never stores a NULL row (build and INSERT skip it),
-- so a negation's empty-document candidates all match.
CREATE TABLE boolean_null_single (
    id integer PRIMARY KEY,
    body text
);

INSERT INTO boolean_null_single VALUES (1, 'foo alpha'), (2, ''), (3, NULL);
INSERT INTO boolean_null_single
SELECT g, 'filler' || g FROM generate_series(10, 40) g;

SET client_min_messages = WARNING;
CREATE INDEX boolean_null_single_idx ON boolean_null_single
USING bm25(body) WITH (text_config = 'english', compaction = 'off');
RESET client_min_messages;

SET enable_seqscan = off;
\pset format unaligned
SELECT pg_temp.first_plan_child(
    'SELECT count(*) FROM boolean_null_single'
    ' WHERE body @@ ''!foo''::tsquery'
) = 'Index Scan' AS null_single_uses_index;
SELECT string_agg(id::text, ',' ORDER BY id) = '2'
    AS null_single_ids
FROM boolean_null_single WHERE body @@ '!foo'::tsquery AND id < 10;
\pset format aligned
RESET enable_seqscan;
RESET default_text_search_config;
DROP TABLE boolean_null_single;

-- Only rows whose field is empty need the heap, and only on a multi-field
-- index.  An expression key that bumps a sequence counts the rechecks.
SET default_text_search_config = 'pg_catalog.english';
CREATE SEQUENCE boolean_recheck_calls;
CREATE FUNCTION boolean_recheck_counted(t text) RETURNS text
LANGUAGE plpgsql IMMUTABLE AS $$
BEGIN
    PERFORM nextval('public.boolean_recheck_calls');
    RETURN t;
END $$;
CREATE FUNCTION pg_temp.recheck_calls(query text, OUT rows bigint,
                                      OUT calls bigint)
LANGUAGE plpgsql AS $$
BEGIN
    PERFORM setval('public.boolean_recheck_calls', 1, false);
    EXECUTE format('SELECT count(*) FROM (%s) q', query) INTO rows;
    calls := nextval('public.boolean_recheck_calls') - 1;
END $$;

-- Per ten ids: a NULL, an empty and a stopword-only title.
CREATE TABLE boolean_recheck_docs (id integer PRIMARY KEY, title text,
                                   body text);
INSERT INTO boolean_recheck_docs
SELECT g, CASE g % 10 WHEN 0 THEN NULL WHEN 1 THEN '' WHEN 2 THEN 'the and'
          ELSE 'word' || g END, 'beta'
FROM generate_series(1, 100) g;

SET client_min_messages = WARNING;
CREATE INDEX boolean_recheck_single_idx ON boolean_recheck_docs
USING bm25 ((boolean_recheck_counted(title)))
WITH (text_config = 'english', compaction = 'off');
RESET client_min_messages;
-- Memtable-resident rows of each kind.
INSERT INTO boolean_recheck_docs
SELECT g, CASE g % 10 WHEN 0 THEN NULL WHEN 1 THEN '' WHEN 2 THEN 'the and'
          ELSE 'word' || g END, 'beta'
FROM generate_series(101, 120) g;

SET enable_seqscan = off;
SELECT * FROM pg_temp.recheck_calls(
    'SELECT id FROM boolean_recheck_docs'
    ' WHERE boolean_recheck_counted(title) @@ ''!foo''::tsquery');
SELECT * FROM pg_temp.recheck_calls(
    'SELECT id FROM boolean_recheck_docs'
    ' WHERE boolean_recheck_counted(title) @@ ''!foo''::tsquery'
    ' ORDER BY boolean_recheck_counted(title) <@>'
    '     to_bm25query(''word5'', ''boolean_recheck_single_idx''), id'
    ' LIMIT 50');
DROP INDEX boolean_recheck_single_idx;

SET client_min_messages = WARNING;
CREATE INDEX boolean_recheck_multi_idx ON boolean_recheck_docs
USING bm25 ((boolean_recheck_counted(title)), body)
WITH (text_config = 'english', compaction = 'off');
RESET client_min_messages;
DELETE FROM boolean_recheck_docs WHERE id > 100;
INSERT INTO boolean_recheck_docs
SELECT g, CASE g % 10 WHEN 0 THEN NULL WHEN 1 THEN '' WHEN 2 THEN 'the and'
          ELSE 'word' || g END, 'beta'
FROM generate_series(101, 120) g;

-- The 36 zero-term titles (12 NULL, 12 empty, 12 stopword-only) are
-- rechecked; the heap drops the NULL ones.
SELECT * FROM pg_temp.recheck_calls(
    'SELECT id FROM boolean_recheck_docs'
    ' WHERE boolean_recheck_counted(title) @@ ''!foo''::tsquery');
SELECT * FROM pg_temp.recheck_calls(
    'SELECT id FROM boolean_recheck_docs'
    ' WHERE boolean_recheck_counted(title) @@ ''!foo''::tsquery'
    ' ORDER BY boolean_recheck_counted(title) <@>'
    '     to_bm25query(''word5'', ''boolean_recheck_multi_idx''), id'
    ' LIMIT 200');
SELECT bool_and(title IS NOT NULL) AS no_null_titles
FROM (SELECT title FROM boolean_recheck_docs
      WHERE boolean_recheck_counted(title) @@ '!foo'::tsquery
      ORDER BY boolean_recheck_counted(title) <@>
          to_bm25query('word5', 'boolean_recheck_multi_idx'), id
      LIMIT 200) q;
-- A negation on the second key keeps its empty rows too.  The unordered
-- scan evaluates it in the index; ranking by the first key filters on the
-- heap.  Updated rows land in the memtable; the originals stay in their
-- segment.
UPDATE boolean_recheck_docs
SET body = CASE id % 10 WHEN 3 THEN NULL WHEN 4 THEN '' ELSE 'the' END
WHERE id % 10 IN (3, 4, 5);
CREATE TEMP TABLE boolean_recheck_body AS
SELECT (SELECT array_agg(id ORDER BY id) FROM boolean_recheck_docs
        WHERE body @@ '!foo'::tsquery) AS unordered,
       (SELECT array_agg(id ORDER BY id) FROM (
            SELECT id FROM boolean_recheck_docs
            WHERE body @@ '!foo'::tsquery
            ORDER BY boolean_recheck_counted(title) <@>
                to_bm25query('word5', 'boolean_recheck_multi_idx'), id
            LIMIT 200) q) AS ranked;
SET enable_seqscan = on;
SET enable_indexscan = off;
SELECT unordered = oracle AS unordered_matches,
       ranked = oracle AS ranked_matches,
       cardinality(oracle) AS matches
FROM boolean_recheck_body,
     (SELECT array_agg(id ORDER BY id) AS oracle FROM boolean_recheck_docs
      WHERE body @@ '!foo'::tsquery) o;
RESET enable_indexscan;
RESET enable_seqscan;
RESET default_text_search_config;
DROP TABLE boolean_recheck_docs;
DROP FUNCTION boolean_recheck_counted(text);
DROP SEQUENCE boolean_recheck_calls;

-- An implicit ORDER BY keeps its index when SELECT names another.
-- Before the fix, this scanned u_r, which cannot evaluate 'simple'.
CREATE TABLE u(id int, a text);
INSERT INTO u VALUES
    (1, 'quick fox'), (2, 'quick dog'), (3, 'slow fox'), (4, 'quick cat'),
    (5, 'quickly runs');
CREATE INDEX u_o ON u USING bm25 (a) WITH (text_config = 'simple');
CREATE INDEX u_r ON u USING bm25 (a) WITH (text_config = 'english');
SET default_text_search_config = 'simple';
SET enable_seqscan = off;
SET client_min_messages = error;
EXPLAIN (COSTS OFF)
SELECT id, round((a <@> to_bm25query('quick', 'u_r'))::numeric, 4) AS s
FROM u WHERE a @@ 'quick'::tsquery ORDER BY a <@> 'quick', id LIMIT 5;
SELECT id, round((a <@> to_bm25query('quick', 'u_r'))::numeric, 4) AS s
FROM u WHERE a @@ 'quick'::tsquery ORDER BY a <@> 'quick', id LIMIT 5;
RESET client_min_messages;
RESET enable_seqscan;
RESET default_text_search_config;
DROP TABLE u;

-- An explicit-index swap keeps the original index when the named one
-- cannot evaluate the Boolean clause's key.
-- Before the fix, this scanned u_b_req and failed.
CREATE TABLE u_b(id int, a text, b text);
INSERT INTO u_b VALUES
    (1, 'quick fox', 'running shoes'), (2, 'quick dog', 'run fast'),
    (3, 'slow fox', 'runs daily'), (4, 'quick cat', 'walking only');
CREATE INDEX u_b_req ON u_b
    USING bm25 (a, b text_bm25_ops(text_config = 'english'))
    WITH (text_config = 'english');
CREATE INDEX u_b_other ON u_b
    USING bm25 (a, b text_bm25_ops(text_config = 'simple'))
    WITH (text_config = 'english');
SET default_text_search_config = 'simple';
SET enable_seqscan = off;
EXPLAIN (COSTS OFF)
SELECT id, round((a <@> to_bm25query('quick', 'u_b_req'))::numeric, 4) AS s
FROM u_b WHERE b @@ to_tsquery('simple', 'run');
SELECT id, round((a <@> to_bm25query('quick', 'u_b_req'))::numeric, 4) AS s
FROM u_b WHERE b @@ to_tsquery('simple', 'run');
SET enable_indexscan = off;
SET enable_bitmapscan = off;
SELECT id, round((a <@> to_bm25query('quick', 'u_b_req'))::numeric, 4) AS s
FROM u_b WHERE b @@ to_tsquery('simple', 'run');
RESET enable_indexscan;
RESET enable_bitmapscan;
RESET enable_seqscan;
RESET default_text_search_config;
DROP TABLE u_b;

-- Unordered Boolean scans are costed from the clause's estimated selectivity:
-- a rare term plans the BM25 index, a term in half the rows a seq scan.  A
-- tiny effective_cache_size makes every heap fetch a page read, as on a table
-- much larger than cache; a fixed 10% estimate would then always seq scan.
SET default_text_search_config = 'english';
CREATE TABLE boolean_sel (id int, body text);
INSERT INTO boolean_sel
SELECT g, 'row ' || g
       || CASE WHEN g % 1000 = 0 THEN ' zebra' ELSE '' END
       || CASE WHEN g % 2 = 0 THEN ' common' ELSE '' END
FROM generate_series(1, 20000) g;
SET client_min_messages = WARNING;
CREATE INDEX boolean_sel_idx ON boolean_sel USING bm25 (body)
    WITH (text_config = 'english');
RESET client_min_messages;
ANALYZE boolean_sel;
SET max_parallel_workers_per_gather = 0;
SET effective_cache_size = '8kB';
EXPLAIN (COSTS OFF)
SELECT id FROM boolean_sel WHERE body @@ 'zebra'::tsquery;
EXPLAIN (COSTS OFF)
SELECT id FROM boolean_sel WHERE body @@ 'zebra'::tsquery LIMIT 5;
EXPLAIN (COSTS OFF)
SELECT id FROM boolean_sel WHERE body @@ 'common'::tsquery;
SELECT count(*) FROM boolean_sel WHERE body @@ 'zebra'::tsquery;
-- Under a LIMIT, the index's startup cost decides.  It decodes one compact
-- posting per candidate; charging a share of every index page instead let
-- a seq scan's short LIMIT prefix win.  Long documents (kept under
-- ANALYZE's 1 kB width limit) make that share large.
CREATE TABLE boolean_sel_long (id int, body text);
INSERT INTO boolean_sel_long
SELECT g, (SELECT string_agg('f' || i, ' ') FROM generate_series(1, 150) i)
          || CASE WHEN g % 25 = 0 THEN ' heron' ELSE ' reed' || g % 25 END
FROM generate_series(1, 20000) g;
SET client_min_messages = WARNING;
CREATE INDEX boolean_sel_long_idx ON boolean_sel_long USING bm25 (body)
    WITH (text_config = 'english');
RESET client_min_messages;
ANALYZE boolean_sel_long;
EXPLAIN (COSTS OFF)
SELECT id FROM boolean_sel_long WHERE body @@ 'heron'::tsquery LIMIT 1;
DROP TABLE boolean_sel_long;
-- The index answers a phrase with every document holding all its terms
-- and leaves word positions to the heap recheck, so a phrase scan fetches
-- the same candidates as the AND of its terms and costs the same.
CREATE TABLE boolean_sel_phrase (id int, body text);
INSERT INTO boolean_sel_phrase
SELECT g, CASE WHEN g % 500 = 0 THEN 'common filler word' || g % 40
               WHEN g % 2 = 0 THEN 'common middle filler word' || g % 40
               ELSE 'other word' || g % 40 END
FROM generate_series(1, 20000) g;
SET client_min_messages = WARNING;
CREATE INDEX boolean_sel_phrase_idx ON boolean_sel_phrase USING bm25 (body)
    WITH (text_config = 'english');
RESET client_min_messages;
ANALYZE boolean_sel_phrase;
CREATE FUNCTION pg_temp.boolean_index_cost(q text) RETURNS float8
LANGUAGE plpgsql AS $$
DECLARE
    plan json;
BEGIN
    EXECUTE format('EXPLAIN (FORMAT JSON) SELECT id FROM boolean_sel_phrase '
                   'WHERE body @@ %L::tsquery', q) INTO plan;
    RETURN (plan -> 0 -> 'Plan' ->> 'Total Cost')::float8;
END $$;
SET enable_seqscan = off;
SELECT pg_temp.boolean_index_cost('common <-> filler')
     = pg_temp.boolean_index_cost('common & filler') AS phrase_costs_candidates;
RESET enable_seqscan;
SELECT count(*) AS phrase_matches
FROM boolean_sel_phrase WHERE body @@ 'common <-> filler'::tsquery;
DROP TABLE boolean_sel_phrase;
RESET effective_cache_size;
RESET max_parallel_workers_per_gather;
RESET default_text_search_config;
DROP TABLE boolean_sel;

-- Runtime prefix operands beyond the iterator budget use heap rechecks.
-- Compare the BM25 index scan with PostgreSQL's sequential scan.
SET default_text_search_config = 'english';
CREATE TABLE boolean_bounds (id integer, body text);
INSERT INTO boolean_bounds
SELECT i, 'word' || i FROM generate_series(1, 50) i;
CREATE INDEX boolean_bounds_idx ON boolean_bounds
USING bm25 (body) WITH (text_config = 'english');
SET enable_indexscan = off;
SELECT array_agg(id ORDER BY id)::text AS ids
FROM boolean_bounds
WHERE body @@ (SELECT string_agg('word:*', ' | ')::tsquery
               FROM generate_series(1, 65)) \gset seqscan_
RESET enable_indexscan;
SET enable_seqscan = off;
SET enable_bitmapscan = off;
SELECT array_agg(id ORDER BY id)::text = :'seqscan_ids'
    AS runtime_prefix_matches_seqscan
FROM boolean_bounds
WHERE body @@ (SELECT string_agg('word:*', ' | ')::tsquery
               FROM generate_series(1, 65));
SELECT count(*) FROM boolean_bounds
WHERE body @@ (SELECT string_agg('word:*', ' | ')::tsquery
               FROM generate_series(1, 64));
SELECT count(*) FROM boolean_bounds
WHERE body @@ (
    SELECT string_agg(format('word%s', i), ' | ')::tsquery
    FROM generate_series(1, 65) AS i
);
RESET enable_bitmapscan;
RESET enable_seqscan;
RESET default_text_search_config;
DROP TABLE boolean_bounds;

DROP EXTENSION pg_textsearch;
