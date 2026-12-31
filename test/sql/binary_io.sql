-- Test binary I/O for bm25query type (COPY BINARY)

CREATE EXTENSION IF NOT EXISTS pg_textsearch;

-- Create a table and index for testing
CREATE TABLE binary_io_docs (
    id SERIAL PRIMARY KEY,
    title TEXT,
    body TEXT
);
INSERT INTO binary_io_docs (title, body) VALUES
    ('hello world test', 'alpha title body'),
    ('database search query', 'beta body text');

CREATE INDEX binary_io_idx ON binary_io_docs USING bm25(title, body)
    WITH (text_config='english');

-- A row-query type round-trips independently from scalar bm25query.
CREATE TEMP TABLE row_query_binary_export(q bm25rowquery);
CREATE TEMP TABLE row_query_binary_import(q bm25rowquery);
INSERT INTO row_query_binary_export VALUES
    (bm25_query('binary_io_idx', bm25_field('body', 'beta')));
SELECT q::text::bm25rowquery = q AS row_query_text_copy
FROM row_query_binary_export;
\copy row_query_binary_export TO 'row_query_binary.bin' WITH (FORMAT binary)
\copy row_query_binary_import FROM 'row_query_binary.bin' WITH (FORMAT binary)
SELECT q = (SELECT q FROM row_query_binary_export) AS row_query_binary_copy
FROM row_query_binary_import;
\! rm -f row_query_binary.bin

-- A partitioned parent index has a different relkind from a leaf index.
CREATE TABLE binary_io_parent (id INT, content TEXT)
    PARTITION BY RANGE (id);
CREATE INDEX binary_io_parent_idx ON binary_io_parent USING bm25(content)
    WITH (text_config='english');

-- Scalar and row queries are stored in their respective SQL types.
CREATE TABLE query_export (
    id SERIAL,
    q bm25query,
    row_query bm25rowquery
);

-- Insert some queries
INSERT INTO query_export (id, q, row_query) VALUES
    (1, to_bm25query('hello world', 'binary_io_idx'), NULL),
    (2, to_bm25query('database search', 'binary_io_idx'), NULL),
    (3, NULL, bm25_query(
        'binary_io_idx',
        bm25_field('title', 'alpha', 2.0),
        bm25_field('body', 'beta')
    )),
    (4, to_bm25query('hello'), NULL),
    (5, to_bm25query('hello', 'binary_io_parent_idx'), NULL);

-- Show original data before COPY
SELECT id, coalesce(q::text, row_query::text) AS original_query
FROM query_export ORDER BY id;

-- Deterministic typed-query text I/O
SELECT row_query::text::bm25rowquery = row_query
           AS typed_text_roundtrip_match
FROM query_export WHERE id = 3;

SET extra_float_digits = 0;
\a
SELECT q::text::bm25rowquery = q AS precise_weight_roundtrip
FROM (SELECT bm25_query('binary_io_idx',
             bm25_field('title', 'a', 1.0000000000000002)) AS q) s;
\a
RESET extra_float_digits;

WITH semicolon_query AS (
    SELECT bm25_query(
        'binary_io_idx',
        bm25_field('title', 'a;b')
    ) AS q
)
SELECT
    q::text AS original_text,
    ((q::text)::bm25rowquery)::text AS reparsed_text,
    (q::text)::bm25rowquery = q AS semicolon_roundtrip_match
FROM semicolon_query;

-- =============================================================================
-- Legacy text values keep their legacy meaning
--
-- v1/v2 query text is arbitrary user text that may contain braces, so
-- '{foo}' and 'binary_io_idx:{foo}' are legitimate legacy literals whose
-- output has to parse back to the same value. Only a disjoint versioned
-- prefix selects the strict typed parser; unmarked payloads stay legacy.
-- =============================================================================

SELECT '{foo}'::bm25query::text AS legacy_braces;
SELECT 'binary_io_idx:{foo}'::bm25query::text AS legacy_index_braces;
SELECT '{alpha beta}'::bm25query::text AS legacy_braced_phrase;
-- Digits alone are not a clause prefix.
SELECT 'binary_io_idx:{1 2 3}'::bm25query::text AS legacy_braced_digits;

SELECT ('{foo}'::bm25query)::text::bm25query = '{foo}'::bm25query
    AS legacy_braces_roundtrip_match;
SELECT ('binary_io_idx:{foo}'::bm25query)::text::bm25query
           = 'binary_io_idx:{foo}'::bm25query
    AS legacy_index_braces_roundtrip_match;

-- A braced legacy value still scores through its index.
SELECT count(*) AS legacy_braced_matches
FROM binary_io_docs
WHERE (title <@> 'binary_io_idx:{hello}'::bm25query) < 0;

-- The v3 text form still parses, with and without an index name.
-- Direct old literals and base-emitted text must preserve legacy payloads.
SELECT raw::bm25query = CASE WHEN named
    THEN to_bm25query(payload, 'binary_io_idx')
    ELSE to_bm25query(payload) END AS old_input_preserves_payload
FROM (VALUES
    ('\plain', '\plain', false),
    ('binary_io_idx:\plain', '\plain', true),
    ('binary_io_idx:{1:2:alpha}', '{1:2:alpha}', true),
    ('binary_io_idx:{1:2:alpha;bogus}', '{1:2:alpha;bogus}', true),
    ('{foo}', '{foo}', false)
) t(raw, payload, named);

-- Serialization must preserve the actual index, not a same-name shadow.
CREATE TABLE query_identifier_export (
    id int,
    index_name text,
    q bm25query,
    row_query bm25rowquery
);
CREATE SCHEMA query_shadow;
CREATE TABLE query_shadow.docs (body text);
DO $$
DECLARE
    names text[];
    qualified text;
    n int := 0;
BEGIN
    FOREACH names SLICE 1 IN ARRAY ARRAY[
        ['MixedSchema','MixedIdx'], ['schema.dot','idx.dot'],
        ['schema space','idx space'], ['schema"quote','idx"quote'],
        ['schema:colon','idx:colon'], ['schema:{brace','idx:{brace'],
        ['schema:\slash','idx:\slash']
    ] LOOP
        n := n + 1;
        EXECUTE format('CREATE SCHEMA %I', names[1]);
        EXECUTE format('CREATE TABLE %I.docs (body text)', names[1]);
        qualified := format('%I.%I', names[1], names[2]);
        EXECUTE format('CREATE INDEX %I ON %I.docs USING bm25(body)'
                       ' WITH(text_config=''simple'')', names[2], names[1]);
        EXECUTE format('CREATE INDEX %I ON query_shadow.docs USING bm25(body)'
                       ' WITH(text_config=''simple'')', names[2]);
        INSERT INTO query_identifier_export VALUES
            (2*n, qualified, to_bm25query('{1:2:alpha;bogus}', qualified),
             NULL),
            (2*n+1, qualified, NULL,
             bm25_query(qualified,bm25_field('body','a;b\c')));
    END LOOP;
END $$;
-- The established raw, case-sensitive constructor convention still works.
SET search_path = "MixedSchema", public;
SELECT to_bm25query('alpha','MixedIdx') =
       to_bm25query('alpha','"MixedSchema"."MixedIdx"') AS raw_name_unchanged;
SELECT bool_and(q::text::bm25query = q) AS normal_path_identifiers
FROM query_identifier_export;
SELECT bool_and(row_query::text::bm25rowquery = row_query)
           AS normal_path_row_identifiers
FROM query_identifier_export WHERE row_query IS NOT NULL;
CREATE TEMP TABLE query_identifier_import
    (id int, index_name text, q public.bm25query,
     row_query public.bm25rowquery);
\copy public.query_identifier_export TO 'query_identifiers.txt'
\copy query_identifier_import FROM 'query_identifiers.txt'
SELECT count(*) = 14 AND bool_and(
           e.q IS NOT DISTINCT FROM i.q AND
           e.row_query IS NOT DISTINCT FROM i.row_query)
           AS normal_copy_preserves_index
FROM query_identifier_export e FULL JOIN query_identifier_import i USING(id);
TRUNCATE query_identifier_import;
SET search_path = '';
SELECT bool_and(q::text::public.bm25query OPERATOR(public.=) q)
    AS empty_path_identifiers FROM public.query_identifier_export;
SELECT bool_and(row_query::text::public.bm25rowquery OPERATOR(public.=)
                row_query)
    AS empty_path_row_identifiers
FROM public.query_identifier_export WHERE row_query IS NOT NULL;
\copy public.query_identifier_export TO 'query_identifiers.txt'
\copy query_identifier_import FROM 'query_identifiers.txt'
SET search_path = query_shadow, "MixedSchema", public;
SELECT count(*) = 14 AND bool_and(
           e.q IS NOT DISTINCT FROM i.q AND
           e.row_query IS NOT DISTINCT FROM i.row_query)
           AS identifier_copy_preserves_index
FROM query_identifier_export e FULL JOIN query_identifier_import i USING(id);
SELECT bool_and(q::text::bm25query = q) AS shadowed_path_identifiers
FROM query_identifier_export;
SELECT bool_and(row_query::text::bm25rowquery = row_query)
           AS shadowed_path_row_identifiers
FROM query_identifier_export WHERE row_query IS NOT NULL;
TRUNCATE query_identifier_import;
\copy public.query_identifier_export TO 'query_identifiers.txt'
\copy query_identifier_import FROM 'query_identifiers.txt'
SELECT count(*) = 14 AND bool_and(
           e.q IS NOT DISTINCT FROM i.q AND
           e.row_query IS NOT DISTINCT FROM i.row_query)
           AS shadowed_copy_preserves_index
FROM query_identifier_export e FULL JOIN query_identifier_import i USING(id);
RESET search_path;
DROP TABLE query_identifier_export, query_identifier_import;
DROP SCHEMA "MixedSchema", "schema.dot", "schema space", "schema""quote",
    "schema:colon", "schema:{brace", "schema:\slash", query_shadow CASCADE;
\! rm -f query_identifiers.txt

-- Constructors can carry arbitrary legacy text, including the typed grammar.
-- Text COPY uses type output/input just like dump restoration.
CREATE TEMP TABLE query_collision_export (
    id int,
    q bm25query,
    row_query bm25rowquery
);
INSERT INTO query_collision_export
SELECT row_number() OVER (), q, row_query FROM (
    SELECT to_bm25query(payload) AS q, NULL::bm25rowquery AS row_query
    FROM (VALUES
        ('{1:2:alpha}'), ('{1:2:alpha;bogus}'),
        ('{1:-1:alpha}'), ('\{1:2:alpha}'), ('\plain'),
        ('a:b'), ('{foo}'), ('pg_textsearch.query.v2::literal'),
        ('pg_textsearch.query.v3::{1:1:alpha}')
    ) t(payload)
    UNION ALL
    SELECT to_bm25query(payload, 'binary_io_idx'), NULL::bm25rowquery
    FROM (VALUES
        ('{1:2:alpha}'), ('{1:2:alpha;bogus}'),
        ('{1:-1:alpha}'), ('\{1:2:alpha}'), ('\plain'), ('{foo}'),
        ('pg_textsearch.query.v2::literal'),
        ('pg_textsearch.query.v3::{1:1:alpha}')
    ) t(payload)
    UNION ALL
    SELECT NULL::bm25query,
           'pg_textsearch.query.v3:public.binary_io_idx:{title:2:alpha}'::bm25rowquery
    UNION ALL
    SELECT NULL::bm25query,
           bm25_query('binary_io_idx', bm25_field('title','a;b\c',2))
) queries;
SELECT id, coalesce(q::text, row_query::text) AS query_text,
       q::text::bm25query IS NOT DISTINCT FROM q AND
           row_query::text::bm25rowquery IS NOT DISTINCT FROM row_query
           AS preserves_query
FROM query_collision_export ORDER BY id;
-- pg_dump writes and restores text COPY with an empty search_path.
SET search_path = '';
\copy query_collision_export TO 'query_collision.txt'
CREATE TEMP TABLE query_collision_import (
    id int,
    q public.bm25query,
    row_query public.bm25rowquery
);
\copy query_collision_import FROM 'query_collision.txt'
RESET search_path;
SELECT count(*) = 19 AND bool_and(
           e.q IS NOT DISTINCT FROM i.q AND
           e.row_query IS NOT DISTINCT FROM i.row_query)
           AS text_copy_preserves_queries
FROM query_collision_export e FULL JOIN query_collision_import i USING (id);
DROP TABLE query_collision_export, query_collision_import;
\! rm -f query_collision.txt

SELECT 'pg_textsearch.query.v3:public.binary_io_idx:{title:2:alpha;body:1:beta}'::bm25rowquery::text AS v3_with_index;
SELECT 'pg_textsearch.query.v3:public.binary_io_idx:{title:2:alpha;body:1:beta}'::bm25rowquery =
       (SELECT row_query FROM query_export WHERE id = 3)
       AS v3_text_matches_constructor;

-- Only explicitly enveloped input is typed; malformed marked values
-- fail strictly without being reinterpreted as legacy text.
\set VERBOSITY terse
SELECT 'pg_textsearch.query.v3:public.binary_io_idx:{title:2:alpha;bogus}'::bm25rowquery;
SELECT 'pg_textsearch.query.v3:public.binary_io_idx:{nope:1:alpha}'::bm25rowquery;
SELECT 'pg_textsearch.query.v3:public.binary_io_idx:{title:-1:alpha}'::bm25rowquery;
SELECT 'pg_textsearch.query.v3:public.binary_io_idx:{title:NaN:alpha}'::bm25rowquery;
SELECT 'pg_textsearch.query.v3:public.binary_io_idx:{1:1:alpha}'::bm25rowquery;
SELECT 'pg_textsearch.query.v3:public.binary_io_idx:{bogus}'::bm25rowquery;
SELECT 'pg_textsearch.query.v3:public.binary_io_idx:{title:1:x;}'::bm25rowquery;
SELECT 'pg_textsearch.query.v3:public.binary_io_idx:{}'::bm25rowquery;
SELECT 'pg_textsearch.query.v3:public.binary_io_idx:not-braced'::bm25rowquery;
SELECT 'pg_textsearch.query.v3:public.missing_idx:{title:1:x}'::bm25rowquery;
-- Field clauses are bound to an index, so the envelope must name one.
SELECT 'pg_textsearch.query.v3::{title:1:x}'::bm25rowquery;
SELECT 'pg_textsearch.query.v2:public."unclosed:literal'::bm25query;
\set VERBOSITY default

-- Envelope field names are SQL identifiers: unquoted ones fold to lower
-- case, and quoted ones match exactly.
SELECT 'pg_textsearch.query.v3:public.binary_io_idx:{TITLE:1:x;"body":1:y}'::bm25rowquery::text AS identifier_fields;
\set VERBOSITY terse
SELECT 'pg_textsearch.query.v3:public.binary_io_idx:{"Title":1:x}'::bm25rowquery;
SELECT 'pg_textsearch.query.v3:public.binary_io_idx:{"title:1:x}'::bm25rowquery;
SELECT 'pg_textsearch.query.v3:public.binary_io_idx:{"":1:x}'::bm25rowquery;
SELECT 'pg_textsearch.query.v3:public.binary_io_idx:{:1:x}'::bm25rowquery;
\set VERBOSITY default

-- Test COPY TO BINARY (exercises tpquery_send)
-- The text parser and the array constructor share the uint16 clause limit.
-- Inspect the accepted boundary's size without serializing every clause.
SELECT pg_column_size(
    ('pg_textsearch.query.v3:public.binary_io_idx:{' || repeat('title:1:x;', 65534) || 'title:1:x}')::bm25rowquery
) > 65535 * 24 AS maximum_clause_count_preserved;
\set VERBOSITY terse
SELECT pg_column_size(
    ('pg_textsearch.query.v3:public.binary_io_idx:{' || repeat('title:1:x;', 65535) || 'title:1:x}')::bm25rowquery);
SELECT pg_column_size(
    ('pg_textsearch.query.v3:public.binary_io_idx:{' || repeat('title:1:x;', 65536) || 'title:1:x}')::bm25rowquery);
\set VERBOSITY default
-- Traversing moderately large values exercises validation and all clauses,
-- rather than just parsing a header. COPY below covers the binary path too.
CREATE TABLE query_many_export AS
SELECT ('pg_textsearch.query.v3:public.binary_io_idx:{' || repeat('title:1:x;', 999) || 'title:1:x}')::bm25rowquery AS q;
SELECT q::text::bm25rowquery = q AS many_clauses_text_roundtrip
FROM query_many_export;
\copy query_many_export TO 'query_many.bin' WITH (FORMAT binary)
CREATE TABLE query_many_import (q bm25rowquery);
\copy query_many_import FROM 'query_many.bin' WITH (FORMAT binary)
SELECT i.q = e.q AS many_clauses_binary_roundtrip
FROM query_many_import i CROSS JOIN query_many_export e;
DROP TABLE query_many_export, query_many_import;
\! rm -f query_many.bin

-- Use \copy (client-side) with a workspace-relative file
\copy query_export TO 'query_export.bin' WITH (FORMAT binary)

-- Test COPY FROM BINARY (exercises tpquery_recv)
CREATE TABLE query_import (
    id int,
    q bm25query,
    row_query bm25rowquery
);
\copy query_import FROM 'query_export.bin' WITH (FORMAT binary)

-- Verify data was imported correctly
SELECT COUNT(*) AS imported_count FROM query_import;

-- Verify the queries are equivalent
SELECT
    e.id,
    coalesce(e.q::text, e.row_query::text) AS exported,
    coalesce(i.q::text, i.row_query::text) AS imported,
    e.q IS NOT DISTINCT FROM i.q AND
        e.row_query IS NOT DISTINCT FROM i.row_query AS queries_match
FROM query_export e
JOIN query_import i ON e.id = i.id
ORDER BY e.id;

-- =============================================================================
-- The value's byte image is deterministic
--
-- A v3 clause is a TpQueryClause copied into the value with memcpy, and
-- that struct carries six bytes of ABI padding between its uint16 field
-- ID and its float8 weight. Padding left uninitialised becomes part of
-- the value, so two logically identical queries built through different
-- paths would differ byte for byte -- and PostgreSQL compares Const
-- datums byte-wise (datumIsEqual) when it matches an ORDER BY expression
-- against its target-list copy.
--
-- bm25rowquery and bytea are both int-aligned varlenas, so a
-- binary-coercible cast exposes the payload. Offsets are 1-based into
-- the varlena DATA (a bytea value does not carry its length header):
-- version(1) flags(1) pad(2) index_oid(4) clause_count(2) reserved(2)
-- text_bytes(4), then 24-byte clauses whose padding is bytes 3..8 of
-- each clause.
-- =============================================================================

CREATE CAST (bm25rowquery AS bytea) WITHOUT FUNCTION;

WITH built AS (
    SELECT bm25_query(
               'binary_io_idx',
               bm25_field('title', 'alpha', 2.0),
               bm25_field('body', 'beta')
           ) AS row_query
)
SELECT
    substring(row_query::bytea from 19 for 6) = '\x000000000000'::bytea
        AS clause0_padding_zeroed,
    substring(row_query::bytea from 43 for 6) = '\x000000000000'::bytea
        AS clause1_padding_zeroed,
    row_query::bytea = (row_query::text)::bm25rowquery::bytea
        AS text_path_bytes_match,
    row_query::bytea = (SELECT i.row_query::bytea
                        FROM query_import i WHERE i.id = 3)
        AS binary_path_bytes_match
FROM built;

DROP CAST (bm25rowquery AS bytea);

-- Reject invalid typed-query constructor inputs
\set VERBOSITY terse
SELECT bm25_field(NULL, 'alpha');
SELECT bm25_field('title', 'alpha', 'NaN'::float8);
SELECT bm25_field('title', 'alpha', -1.0);
SELECT bm25_field('title', NULL, 1.0);
SELECT bm25_field('title', 'alpha', NULL);
SELECT bm25_query('binary_io_idx', VARIADIC ARRAY[]::bm25field[]);

-- The weight casts as weight::double precision would
CREATE DOMAIN binary_io_weight AS numeric CHECK (VALUE >= 0);
SELECT (bm25_field('title', 'a', 2)).weight AS int_weight,
       (bm25_field('title', 'a', 3::bigint)).weight AS bigint_weight,
       (bm25_field('title', 'a', 2.5::real)).weight AS real_weight,
       (bm25_field('title', 'a', '0.25')).weight AS text_weight,
       (bm25_field('title', 'a', '0.75'::jsonb)).weight AS jsonb_weight,
       (bm25_field('title', 'a', 1.5::binary_io_weight)).weight AS domain_weight;
SELECT bm25_field('title', 'alpha', true);
SELECT bm25_field('title', 'alpha', 'heavy');
CREATE DOMAIN binary_io_ints AS int[];
SELECT '{1}'::binary_io_ints::float8;
SELECT bm25_field('title', 'alpha', '{1}'::binary_io_ints);
DROP DOMAIN binary_io_ints;
DROP DOMAIN binary_io_weight;

-- The cast sees the weight's collation, not the search text's.
CREATE FUNCTION binary_io_grade(w varchar) RETURNS float8
    LANGUAGE sql IMMUTABLE PARALLEL SAFE AS $$
    SELECT CASE COLLATION FOR (w) WHEN '"C"' THEN 7::float8 ELSE 2 END
$$;
CREATE CAST (varchar AS float8) WITH FUNCTION binary_io_grade(varchar);
CREATE DOMAIN binary_io_grade_type AS varchar;
CREATE TEMP TABLE binary_io_grades(w varchar COLLATE "C",
    p varchar COLLATE "POSIX", d binary_io_grade_type,
    stored_weight float8 GENERATED ALWAYS AS
        ((bm25_field('title', 'a', (p COLLATE "C")::float8)).weight) STORED);
INSERT INTO binary_io_grades VALUES ('Z', 'Z', 'Z');
SELECT w::float8 AS direct,
       (bm25_field('title', 'a' COLLATE "POSIX", w)).weight AS implicit,
       (bm25_field('title', 'a', w::float8)).weight AS explicit
FROM binary_io_grades \gset
\echo Collated weight: :direct :implicit :explicit
-- A cast to a noncollatable type drops an outer COLLATE clause.
SELECT stored_weight, (p COLLATE "C")::float8 AS direct,
       (bm25_field('title', 'a', p COLLATE "C")).weight AS implicit,
       (bm25_field(weight => w COLLATE "POSIX", field_name => 'title',
                   query_text => 'a')).weight AS named,
       (w COLLATE "POSIX")::float8 AS explicit
FROM binary_io_grades \gset
\echo Outer COLLATE: :stored_weight :direct :implicit :named :explicit
ALTER TABLE binary_io_grades DROP COLUMN stored_weight;
-- Expression-only planning can make the next two inputs identical.
-- Require an explicit cast rather than guessing the stored collation.
ALTER TABLE binary_io_grades ADD COLUMN relabeled float8 GENERATED ALWAYS AS
    ((bm25_field('title', 'a', p COLLATE "C")).weight) STORED;
ALTER TABLE binary_io_grades ADD COLUMN simplified float8 GENERATED ALWAYS AS
    ((bm25_field('title', 'a', CASE WHEN true THEN p COLLATE "C" ELSE p END))
        .weight) STORED;
SELECT (bm25_field('title', 'a', CASE WHEN true THEN p COLLATE "C" ELSE p END))
           .weight AS ordinary,
       (CASE WHEN true THEN p COLLATE "C" ELSE p END)::float8 AS native
FROM binary_io_grades \gset
\echo CASE weight: :ordinary :native
-- A genuinely derived collation must survive folding, whereas the
-- expression-only planner loses the origin of a folded constant.
CREATE FUNCTION binary_io_derived() RETURNS SETOF float8
LANGUAGE sql STABLE AS $$
    SELECT (bm25_field('title', 'a', upper('z' COLLATE "C")::varchar)).weight
$$;
SELECT (bm25_field('title', 'a', upper('z' COLLATE "C")::varchar)).weight
       AS derived, w AS wrapped FROM binary_io_derived() w \gset
\echo Derived weight: :derived :wrapped
DROP FUNCTION binary_io_derived();
ALTER TABLE binary_io_grades ADD COLUMN folded float8 GENERATED ALWAYS AS
    ((bm25_field('title', 'a', 'Z'::varchar COLLATE "C")).weight) STORED;
-- Even the default label can hide an inner collation after folding.
ALTER TABLE binary_io_grades ADD COLUMN masked float8 GENERATED ALWAYS AS
    ((bm25_field('title', 'a',
        ('z' COLLATE "C" || '')::varchar COLLATE "default")).weight) STORED;
SELECT (bm25_field('title', 'a',
           ('z' COLLATE "C" || '')::varchar COLLATE "default")).weight
       AS unmasked \gset
\echo Unmasked weight: :unmasked
-- Inlining either SQL body would fold the COLLATE before the cast.
CREATE FUNCTION binary_io_wrapped(w varchar) RETURNS float8
    LANGUAGE sql STABLE AS $$
    SELECT (bm25_field('title', 'a', w COLLATE "C")).weight
$$;
CREATE FUNCTION binary_io_return(w varchar) RETURNS float8
    LANGUAGE sql STABLE RETURN (bm25_field('title', 'a', w COLLATE "C")).weight;
SELECT binary_io_wrapped(p) AS wrapped, binary_io_return(p) AS stored
FROM binary_io_grades \gset
\echo Wrapped weight: :wrapped :stored
DROP FUNCTION binary_io_wrapped(varchar), binary_io_return(varchar);
-- Non-inlineable bodies need their own CTE and window namespaces.
CREATE FUNCTION binary_io_cte(int) RETURNS float8 LANGUAGE sql STABLE AS $$
    WITH src(w) AS (VALUES ($1))
    SELECT (bm25_field('title', 'a', (SELECT w FROM src))).weight
$$;
CREATE FUNCTION binary_io_window(int) RETURNS float8 LANGUAGE sql STABLE AS $$
    SELECT (bm25_field('title', 'a', $1 + row_number() OVER win)).weight
    WINDOW win AS ()
$$;
SELECT binary_io_cte(i) AS cte FROM generate_series(2, 2) s(i) \gset
SELECT binary_io_window(i) AS win FROM generate_series(2, 2) s(i) \gset
\echo Scoped weights: :cte :win
DROP FUNCTION binary_io_cte(int), binary_io_window(int);
-- Neither an unrelated overload nor a default that was overridden
-- should block SQL inlining and hide a primary-key lookup.
CREATE SCHEMA binary_io_other;
CREATE FUNCTION binary_io_other.bm25_field(int, int, int) RETURNS int
    LANGUAGE sql IMMUTABLE RETURN $1;
SET search_path = binary_io_other, public;
CREATE FUNCTION binary_io_key_arg(i int,
    w bm25field DEFAULT public.bm25_field('title', 'a', 2),
    flag boolean DEFAULT false)
    RETURNS int LANGUAGE sql STABLE RETURN i;
-- The .id here is a composite field, not the polymorphic parameter.
CREATE FUNCTION binary_io_key(payload binary_io_docs, id anyelement) RETURNS int
LANGUAGE sql STABLE AS $$
    SELECT binary_io_key_arg(
        binary_io_other.bm25_field(bm25_field(payload.id, 0, 0), 0, 0),
        w => NULL::bm25field)
$$;
-- Neither a qualified parameter nor a real attribute calls id(), even
-- when another parameter in the same expression is polymorphic.
CREATE FUNCTION id(binary_io_parent,
    f bm25field DEFAULT public.bm25_field('title', 'a', 2))
    RETURNS int LANGUAGE sql STABLE RETURN length((f).field);
CREATE FUNCTION binary_io_ident(id anyelement) RETURNS anyelement
    LANGUAGE sql IMMUTABLE AS 'SELECT binary_io_ident.id';
CREATE FUNCTION binary_io_attr(binary_io_docs, anyelement) RETURNS int
    LANGUAGE sql STABLE AS $$
    SELECT CASE WHEN $2 IS NULL THEN 0 ELSE ($1).id END
$$;
DO $$
DECLARE line text;
BEGIN
    SET LOCAL enable_seqscan = off;
    FOR line IN EXPLAIN (COSTS OFF)
        SELECT id FROM binary_io_docs
        WHERE binary_io_ident(binary_io_attr(ROW(
            binary_io_key(ROW(id, NULL, NULL)::binary_io_docs, 0),
            NULL, NULL)::binary_io_docs, 0)) = 1
    LOOP
        IF line LIKE '%Index Cond:%' THEN
            RETURN;
        END IF;
    END LOOP;
    RAISE EXCEPTION 'unrelated wrapper blocked the primary-key lookup';
END $$;
DROP FUNCTION binary_io_key(binary_io_docs, anyelement),
    binary_io_ident(anyelement), binary_io_attr(binary_io_docs, anyelement),
    id(binary_io_parent, bm25field),
    binary_io_key_arg(int, bm25field, boolean),
    binary_io_other.bm25_field(int, int, int);
RESET search_path;
-- Defaults arrive after parse analysis. Test invalidation without a
-- visible cast in the cached statement to supply the dependency for us.
CREATE FUNCTION binary_io_default(
    f bm25field DEFAULT bm25_field('title', 'a', 'Z'::varchar COLLATE "C")
) RETURNS float8 LANGUAGE sql STABLE RETURN (f).weight;
CREATE FUNCTION binary_io_indirect() RETURNS float8 LANGUAGE sql STABLE AS $$
    SELECT binary_io_default()
$$;
-- Same argument types, but the earlier schema's functions cannot accept
-- the argument names or supply the omitted default used by these wrappers.
CREATE FUNCTION binary_io_other.bm25_field(p text, q text, v anycompatible)
    RETURNS int LANGUAGE sql IMMUTABLE AS 'SELECT 0';
CREATE FUNCTION binary_io_other.binary_io_default(f bm25field)
    RETURNS float8 LANGUAGE sql STABLE RETURN 42::float8;
SET search_path = binary_io_other, public;
CREATE FUNCTION binary_io_named(varchar) RETURNS float8
LANGUAGE sql STABLE AS $$
    SELECT (bm25_field('title', 'a', weight => $1)).weight
$$;
SELECT binary_io_named(w) AS named FROM binary_io_grades \gset
SELECT binary_io_indirect() AS omitted \gset
\echo Shadowed signatures: :named :omitted
DROP FUNCTION binary_io_named(varchar),
    binary_io_other.bm25_field(text, text, anycompatible),
    binary_io_other.binary_io_default(bm25field);
RESET search_path;
DROP SCHEMA binary_io_other;
-- Composite field notation can call a function with a default argument.
CREATE FUNCTION binary_io_project(binary_io_docs,
    f bm25field DEFAULT bm25_field('title', 'a', 'Z'::varchar COLLATE "C"))
    RETURNS float8 LANGUAGE sql STABLE RETURN (f).weight;
CREATE FUNCTION binary_io_path(d binary_io_docs) RETURNS float8
    LANGUAGE sql STABLE AS 'SELECT d.binary_io_project';
CREATE FUNCTION binary_io_path_poly(anyelement) RETURNS float8
    LANGUAGE sql STABLE AS 'SELECT ($1).binary_io_project';
SELECT binary_io_project(d) AS direct, binary_io_path(d) AS named,
       binary_io_path_poly(d) AS positional
FROM binary_io_docs d LIMIT 1 \gset
\echo Computed field: :direct :named :positional
DROP FUNCTION binary_io_path(binary_io_docs), binary_io_path_poly(anyelement),
    binary_io_project(binary_io_docs, bm25field);
PREPARE binary_io_omitted AS SELECT binary_io_default() AS w;
PREPARE binary_io_nested AS SELECT binary_io_indirect() AS nested;
EXECUTE binary_io_omitted \gset
EXECUTE binary_io_nested \gset
\echo Default weight: :w :nested
-- Even the parser's literal index check must use the uncollated weight.
CREATE OR REPLACE FUNCTION binary_io_grade(w varchar) RETURNS float8
    LANGUAGE sql IMMUTABLE PARALLEL SAFE AS $$
    SELECT CASE COLLATION FOR (w) WHEN '"C"' THEN -1::float8 ELSE 3 END
$$;
EXECUTE binary_io_omitted \gset
EXECUTE binary_io_nested \gset
\echo Updated default: :w :nested
DEALLOCATE binary_io_omitted;
DEALLOCATE binary_io_nested;
DROP FUNCTION binary_io_indirect(), binary_io_default(bm25field);
SELECT count(*) AS n FROM (
    SELECT 1 FROM binary_io_docs ORDER BY binary_io_docs <@>
        bm25_query('binary_io_idx',
                   bm25_field('title', 'hello', 'Z'::varchar COLLATE "C"))
    LIMIT 1
) ranked \gset
\echo Literal weight: :n
DROP CAST (varchar AS float8);
DROP FUNCTION binary_io_grade(varchar);
-- A polymorphic cast sees the domain, not just its underlying varchar.
CREATE FUNCTION binary_io_grade(anyelement) RETURNS float8
    LANGUAGE sql IMMUTABLE PARALLEL SAFE AS $$
    SELECT CASE WHEN pg_typeof($1) = 'binary_io_grade_type'::regtype
                THEN 7::float8 ELSE 2 END
$$;
CREATE CAST (varchar AS float8) WITH FUNCTION binary_io_grade(anyelement);
SELECT d::float8 AS direct, (bm25_field('title', 'a', d)).weight AS implicit
FROM binary_io_grades \gset
\echo Domain weight: :direct :implicit
DROP CAST (varchar AS float8);
DROP FUNCTION binary_io_grade(anyelement);
DROP TABLE binary_io_grades;
DROP DOMAIN binary_io_grade_type;

-- A function cast needs EXECUTE on its function, in bm25_field as in SQL
CREATE TYPE binary_io_boxed AS (v float8);
CREATE FUNCTION binary_io_unbox(binary_io_boxed) RETURNS float8
    LANGUAGE sql IMMUTABLE AS 'SELECT $1.v';
CREATE CAST (binary_io_boxed AS float8)
    WITH FUNCTION binary_io_unbox(binary_io_boxed);
-- bm25_field is immutable and parallel safe, so a cast it runs must be both
SELECT bm25_field('title', 'a', ROW(2.0)::binary_io_boxed);
ALTER FUNCTION binary_io_unbox(binary_io_boxed) PARALLEL RESTRICTED;
SELECT bm25_field('title', 'a', ROW(2.0)::binary_io_boxed);
ALTER FUNCTION binary_io_unbox(binary_io_boxed) PARALLEL SAFE;
REVOKE EXECUTE ON FUNCTION binary_io_unbox(binary_io_boxed) FROM PUBLIC;
CREATE ROLE binary_io_caster;
SET ROLE binary_io_caster;
SELECT (ROW(2.0)::binary_io_boxed)::float8;
SELECT bm25_field('title', 'a', ROW(2.0)::binary_io_boxed);
RESET ROLE;
GRANT EXECUTE ON FUNCTION binary_io_unbox(binary_io_boxed)
    TO binary_io_caster;
SET ROLE binary_io_caster;
SELECT (ROW(2.0)::binary_io_boxed)::float8 AS cast_weight,
       (bm25_field('title', 'a', ROW(2.0)::binary_io_boxed)).weight AS field_weight;
RESET ROLE;
-- The cached weight depends on the cast function just like an explicit cast.
PREPARE binary_io_cast AS
SELECT (bm25_field('title', 'a', ROW(2.0)::binary_io_boxed)).weight AS w;
EXECUTE binary_io_cast \gset
\echo Original weight: :w
CREATE OR REPLACE FUNCTION binary_io_unbox(binary_io_boxed) RETURNS float8
    LANGUAGE sql IMMUTABLE PARALLEL SAFE AS 'SELECT $1.v + 1';
EXECUTE binary_io_cast \gset
\echo New weight: :w
DEALLOCATE binary_io_cast;
DROP CAST (binary_io_boxed AS float8);
DROP FUNCTION binary_io_unbox(binary_io_boxed);

-- Likewise for a cast function taking a typmod.  It is not STRICT, so it
-- maps NULL to a weight as the SQL cast does; a cast yielding NULL for a
-- value is reported after the field name and text checks.
CREATE FUNCTION binary_io_unbox(binary_io_boxed, integer, boolean)
    RETURNS float8 LANGUAGE sql IMMUTABLE PARALLEL SAFE
    AS 'SELECT CASE WHEN $1 IS NULL THEN 0.5 ELSE nullif($1.v, 0) END';
CREATE CAST (binary_io_boxed AS float8)
    WITH FUNCTION binary_io_unbox(binary_io_boxed, integer, boolean);
REVOKE EXECUTE ON FUNCTION binary_io_unbox(binary_io_boxed, integer, boolean)
    FROM PUBLIC;
SET ROLE binary_io_caster;
SELECT (ROW(2.0)::binary_io_boxed)::float8;
SELECT bm25_field('title', 'a', ROW(2.0)::binary_io_boxed);
RESET ROLE;
GRANT EXECUTE ON FUNCTION binary_io_unbox(binary_io_boxed, integer, boolean)
    TO binary_io_caster;
SET ROLE binary_io_caster;
SELECT (NULL::binary_io_boxed)::float8 AS cast_weight,
       (bm25_field('title', 'a', NULL::binary_io_boxed)).weight AS field_weight;
SELECT bm25_field(NULL, 'a', ROW(0)::binary_io_boxed);
SELECT bm25_field('title', NULL, ROW(0)::binary_io_boxed);
SELECT bm25_field('title', 'a', ROW(0)::binary_io_boxed);
RESET ROLE;
DROP CAST (binary_io_boxed AS float8);
DROP FUNCTION binary_io_unbox(binary_io_boxed, integer, boolean);
DROP TYPE binary_io_boxed;
DROP ROLE binary_io_caster;

-- A volatile or stable cast is refused, without running it; written as an
-- explicit weight::double precision the planner sees it and evaluates it as
-- its volatility says
CREATE SEQUENCE binary_io_seq;
CREATE TYPE binary_io_vbox AS (v float8);
CREATE FUNCTION binary_io_vnext(binary_io_vbox) RETURNS float8
    LANGUAGE plpgsql VOLATILE
    AS 'BEGIN RETURN nextval(''binary_io_seq''); END';
CREATE CAST (binary_io_vbox AS float8)
    WITH FUNCTION binary_io_vnext(binary_io_vbox);
CREATE TYPE binary_io_sbox AS (v float8);
CREATE FUNCTION binary_io_setting(binary_io_sbox) RETURNS float8
    LANGUAGE plpgsql STABLE PARALLEL SAFE
    AS 'BEGIN RETURN current_setting(''binary_io.w'')::float8; END';
CREATE CAST (binary_io_sbox AS float8)
    WITH FUNCTION binary_io_setting(binary_io_sbox);
SET binary_io.w = '1';
\set VERBOSITY default
SELECT bm25_field('title', 'a', ROW(0)::binary_io_vbox);
\set VERBOSITY terse
SELECT g, (bm25_field('title', 'a', ROW(0)::binary_io_vbox)).weight
FROM generate_series(1, 3) g;
SELECT bm25_field('title', 'a', ROW(0)::binary_io_sbox);
SELECT last_value, is_called FROM binary_io_seq;
SELECT g, (bm25_field('title', 'a', ROW(0)::binary_io_vbox::float8)).weight
FROM generate_series(1, 3) g;
EXPLAIN (VERBOSE, COSTS OFF)
SELECT (bm25_field('title', 'a', ROW(0)::binary_io_vbox::float8)).weight;
SET debug_parallel_query = on;
EXPLAIN (COSTS OFF)
SELECT (bm25_field('title', 'a', ROW(0)::binary_io_vbox::float8)).weight;
RESET debug_parallel_query;
PREPARE binary_io_stable AS
SELECT (bm25_field('title', 'a', ROW(0)::binary_io_sbox::float8)).weight;
EXECUTE binary_io_stable;
SET binary_io.w = '5';
EXECUTE binary_io_stable;
DEALLOCATE binary_io_stable;
RESET binary_io.w;
-- An I/O conversion cast is checked the same way: enum output is stable
CREATE TYPE binary_io_ebox AS ENUM ('1.5');
CREATE CAST (binary_io_ebox AS float8) WITH INOUT;
SELECT bm25_field('title', 'a', '1.5'::binary_io_ebox);
SELECT (bm25_field('title', 'a', '1.5'::binary_io_ebox::float8)).weight;
DROP CAST (binary_io_ebox AS float8);
DROP TYPE binary_io_ebox;
DROP CAST (binary_io_vbox AS float8);
DROP CAST (binary_io_sbox AS float8);
DROP FUNCTION binary_io_vnext(binary_io_vbox);
DROP FUNCTION binary_io_setting(binary_io_sbox);
DROP TYPE binary_io_vbox;
DROP TYPE binary_io_sbox;
DROP SEQUENCE binary_io_seq;
\set VERBOSITY default

-- =============================================================================
-- Unsupported scalar-query binary format versions are rejected
--
-- tpquery_recv() reads a one-byte format version before anything else.
-- v1 (0.0.6, index OID) and v2 (0.5.0, explicit-index flag) are scalar
-- formats. V3 is reserved for bm25rowquery. A value declaring another
-- version must be
-- refused at the boundary rather than reinterpreted, otherwise it would
-- silently resolve the wrong index or the wrong query text. The frames
-- below are well-formed apart from that one byte, so a missing check
-- would import them rather than fail for an unrelated reason.
-- =============================================================================

CREATE TABLE query_version_reject (id int, q bm25query);

-- Should fail: version 0 is the retired pre-0.0.6 layout.
\set VERBOSITY terse
\copy query_version_reject FROM PROGRAM 'python3 test/scripts/gen_bad_clause_bm25query.py version 0' WITH (FORMAT binary)
\set VERBOSITY default

-- Should fail: version 4 does not exist.
\set VERBOSITY terse
\copy query_version_reject FROM PROGRAM 'python3 test/scripts/gen_bad_clause_bm25query.py version 4' WITH (FORMAT binary)
\set VERBOSITY default

-- Confirm nothing was imported.
SELECT count(*) AS rows_after_version_rejection FROM query_version_reject;

-- =============================================================================
-- Malformed v3 clause payloads are rejected by bm25rowquery
-- =============================================================================

CREATE TABLE query_clause_reject (id int, q bm25rowquery);

-- Typed clauses are bound to an index, so a frame without one is rejected
-- first; the other frames name a real index to reach their own checks.
\set VERBOSITY terse
\copy query_clause_reject FROM PROGRAM 'python3 test/scripts/gen_bad_clause_bm25query.py flags 1' WITH (FORMAT binary)
SELECT 'binary_io_idx'::regclass::oid AS binary_io_idx_oid \gset
\setenv BM25_INDEX_OID :binary_io_idx_oid
\copy query_clause_reject FROM PROGRAM 'python3 test/scripts/gen_bad_clause_bm25query.py past_end' WITH (FORMAT binary)
\copy query_clause_reject FROM PROGRAM 'python3 test/scripts/gen_bad_clause_bm25query.py overlap' WITH (FORMAT binary)
SET statement_timeout = '2s';
\copy query_clause_reject FROM PROGRAM 'python3 test/scripts/gen_bad_clause_bm25query.py overlap_many' WITH (FORMAT binary)
RESET statement_timeout;
\copy query_clause_reject FROM PROGRAM 'python3 test/scripts/gen_bad_clause_bm25query.py unterminated' WITH (FORMAT binary)
\copy query_clause_reject FROM PROGRAM 'python3 test/scripts/gen_bad_clause_bm25query.py invalid_field_id' WITH (FORMAT binary)
\copy query_clause_reject FROM PROGRAM 'python3 test/scripts/gen_bad_clause_bm25query.py nan_weight' WITH (FORMAT binary)
\copy query_clause_reject FROM PROGRAM 'python3 test/scripts/gen_bad_clause_bm25query.py negative_weight' WITH (FORMAT binary)
\copy query_clause_reject FROM PROGRAM 'python3 test/scripts/gen_bad_clause_bm25query.py trailing_bytes' WITH (FORMAT binary)
\copy query_clause_reject FROM PROGRAM 'python3 test/scripts/gen_bad_clause_bm25query.py interior_nul' WITH (FORMAT binary)
\copy query_clause_reject FROM PROGRAM 'python3 test/scripts/gen_bad_clause_bm25query.py invalid_encoding' WITH (FORMAT binary)
-- Only the explicit-index flag is wire format; seed-hint (0x02) and
-- field-input (0x04) are planner-owned, and other bits are undefined.
\copy query_clause_reject FROM PROGRAM 'python3 test/scripts/gen_bad_clause_bm25query.py flags 5' WITH (FORMAT binary)
\copy query_clause_reject FROM PROGRAM 'python3 test/scripts/gen_bad_clause_bm25query.py flags 2' WITH (FORMAT binary)
\copy query_clause_reject FROM PROGRAM 'python3 test/scripts/gen_bad_clause_bm25query.py flags 128' WITH (FORMAT binary)
\set VERBOSITY default

SELECT count(*) AS rows_after_clause_rejection FROM query_clause_reject;

-- The same frame with only public flag bits is accepted and round-trips.
\copy query_clause_reject FROM PROGRAM 'python3 test/scripts/gen_bad_clause_bm25query.py flags 1' WITH (FORMAT binary)
\copy query_clause_reject FROM PROGRAM 'python3 test/scripts/gen_bad_clause_bm25query.py flags 0' WITH (FORMAT binary)
SELECT q::text, q::text::bm25rowquery = q AS text_roundtrip
FROM query_clause_reject;
TRUNCATE query_clause_reject;
\setenv BM25_INDEX_OID

-- A represented clause need not begin at text-pool offset zero.
CREATE TEMP TABLE query_offset (id int, q bm25rowquery);
\copy (SELECT 1, '\x0301'::bytea || int4send('binary_io_idx'::regclass::oid::int) || int2send(1::int2) || int2send(0::int2) || int4send(12) || int2send(1::int2) || float8send(1::float8) || int4send(6) || int4send(5) || '\x77726f6e6700616c70686100'::bytea) TO 'query_offset.bin' WITH (FORMAT binary)
\copy query_offset FROM 'query_offset.bin' WITH (FORMAT binary)
SELECT q = bm25_query('binary_io_idx',bm25_field('body','alpha')) AS offset_equal,
       q::text::bm25rowquery = q AS offset_text_roundtrip
FROM query_offset;
-- Deliberate standalone oracle: use the actual represented clause text.
SELECT bool_and((d.body <@> to_bm25query('alpha', 'binary_io_idx')) =
    (d <@> bm25_query('binary_io_idx',bm25_field('body','alpha'))))
    AS offset_standalone
FROM binary_io_docs d;
CREATE FUNCTION binary_offset_query() RETURNS bm25rowquery
LANGUAGE sql IMMUTABLE AS 'SELECT q FROM query_offset';
SET enable_seqscan = off;
SELECT id FROM binary_io_docs
ORDER BY binary_io_docs <@> binary_offset_query() LIMIT 2;
RESET enable_seqscan;
SELECT id, binary_io_docs <@> binary_offset_query() AS offset_fallback_score
FROM binary_io_docs
WHERE body @@ to_tsquery('english',substring(title,1,0) || 'alpha')
ORDER BY binary_io_docs <@> binary_offset_query() LIMIT 2;
DROP FUNCTION binary_offset_query();
DROP TABLE query_offset;
\! rm -f query_offset.bin

-- A negative-zero weight is stored as zero on every input path, so index
-- and heap plans print the same zero score.
SELECT bm25_field('title', 'alpha', '-0'::float8) AS field_value,
       replace(bm25_query('binary_io_idx', bm25_field('title', 'alpha', 0))::text,
               ':0:', ':-0:')::bm25rowquery::text AS text_input;
CREATE TEMP TABLE query_negzero (id int, q bm25rowquery);
\copy (SELECT 1, '\x0301'::bytea || int4send('binary_io_idx'::regclass::oid::int) || int2send(1::int2) || int2send(0::int2) || int4send(6) || int2send(1::int2) || float8send('-0'::float8) || int4send(0) || int4send(5) || '\x616c70686100'::bytea) TO 'query_negzero.bin' WITH (FORMAT binary)
\copy query_negzero FROM 'query_negzero.bin' WITH (FORMAT binary)
\! rm -f query_negzero.bin
SELECT q::text AS binary_input FROM query_negzero;
DROP TABLE query_negzero;
CREATE TEMP TABLE negzero_docs (id int, title text, body text);
CREATE INDEX negzero_idx ON negzero_docs USING bm25(title, body)
    WITH (text_config='simple');
INSERT INTO negzero_docs VALUES (1, 'x', 'alpha');
SET enable_seqscan = off;
SELECT id, negzero_docs <@> bm25_query('negzero_idx',
           bm25_field('body', 'alpha', '-0'::float8)) AS index_score
FROM negzero_docs
ORDER BY negzero_docs <@> bm25_query('negzero_idx',
             bm25_field('body', 'alpha', '-0'::float8)) LIMIT 1;
RESET enable_seqscan;
SET enable_indexscan = off;
SELECT id, negzero_docs <@> bm25_query('negzero_idx',
           bm25_field('body', 'alpha', '-0'::float8)) AS heap_score
FROM negzero_docs
ORDER BY negzero_docs <@> bm25_query('negzero_idx',
             bm25_field('body', 'alpha', '-0'::float8)) LIMIT 1;
RESET enable_indexscan;
DROP TABLE negzero_docs;

-- Preserve the base text/stored domain; the binary receiver's own cap stays.
WITH large AS (
    SELECT to_bm25query(repeat('x ',500001)) AS q
)
SELECT length(q::text) > 1000000 AS large_legacy_output,
       q::text::bm25query = q AS large_legacy_roundtrip FROM large;
CREATE TEMP TABLE large_legacy (q bm25query);
INSERT INTO large_legacy SELECT to_bm25query(repeat('x ',500001));
\copy large_legacy TO 'large_legacy.txt'
CREATE TEMP TABLE large_legacy_in (q bm25query);
\copy large_legacy_in FROM 'large_legacy.txt'
SELECT i.q = o.q AS large_legacy_text_copy
FROM large_legacy o, large_legacy_in i;
DROP TABLE large_legacy, large_legacy_in;
\! rm -f large_legacy.txt

\set VERBOSITY terse
SELECT id FROM binary_io_docs
ORDER BY binary_io_docs <@> 'pg_textsearch.query.v3::{body:2:alpha;title:1:hello}'::bm25rowquery
LIMIT 1;
\set VERBOSITY default

-- =============================================================================
-- Test bm25vector binary I/O (exercises vector.c recv/send functions)
-- =============================================================================

-- Create table with bm25vector column for binary copy test
CREATE TABLE vector_export (id serial, v bm25vector);
INSERT INTO vector_export (v) VALUES
    ('binary_io_idx:{hello:1,world:2}'::bm25vector),
    ('binary_io_idx:{database:3,search:1}'::bm25vector);

-- Export via COPY BINARY (exercises bm25vector_send)
\copy vector_export TO 'vector_export.bin' WITH (FORMAT binary)

-- Import via COPY BINARY (exercises bm25vector_recv)
CREATE TABLE vector_import (id int, v bm25vector);
\copy vector_import FROM 'vector_export.bin' WITH (FORMAT binary)

-- Verify round-trip
SELECT COUNT(*) AS vector_imported_count FROM vector_import;

-- =============================================================================
-- Binary input preserves OIDs; standalone scoring validates their types.
-- =============================================================================

CREATE TABLE query_bad_oid (q bm25query);

-- Craft binary bm25query referencing a B-tree index OID (binary_io_docs_pkey)
\copy (SELECT E'\\x0201'::bytea || int4send('binary_io_docs_pkey'::regclass::oid::integer) || int4send(5) || convert_to('hello', 'UTF8')) TO '/tmp/query_btree_oid.bin' WITH (FORMAT binary)
\copy query_bad_oid FROM '/tmp/query_btree_oid.bin' WITH (FORMAT binary)

-- Deliberately exercise standalone scoring of an imported non-BM25 OID.
\set VERBOSITY terse
SELECT title <@> q FROM binary_io_docs, query_bad_oid LIMIT 1;
\set VERBOSITY default

-- Craft binary bm25query referencing a heap table OID (binary_io_docs)
\copy (SELECT E'\\x0201'::bytea || int4send('binary_io_docs'::regclass::oid::integer) || int4send(5) || convert_to('hello', 'UTF8')) TO '/tmp/query_table_oid.bin' WITH (FORMAT binary)
\copy query_bad_oid FROM '/tmp/query_table_oid.bin' WITH (FORMAT binary)

\set VERBOSITY terse
SELECT title <@> q FROM binary_io_docs, query_bad_oid
WHERE q::text = 'pg_textsearch.query.v2:public.binary_io_docs:hello' LIMIT 1;
\set VERBOSITY default

SELECT COUNT(*) AS bad_oid_imported_count FROM query_bad_oid;

-- Queries must still round-trip after their index has been dropped.
DROP INDEX binary_io_idx;
TRUNCATE query_import;
\copy query_export TO 'query_export.bin' WITH (FORMAT binary)
\copy query_import FROM 'query_export.bin' WITH (FORMAT binary)
SELECT count(*) AS dropped_index_imported_count,
       bool_and(e.q = i.q) AS queries_match
FROM query_export e JOIN query_import i USING (id);

-- Clean up
\! rm -f query_export.bin vector_export.bin /tmp/query_btree_oid.bin /tmp/query_table_oid.bin
DROP TABLE query_bad_oid;
DROP TABLE query_export;
DROP TABLE query_import;
DROP TABLE query_version_reject;
DROP TABLE query_clause_reject;
DROP TABLE vector_export;
DROP TABLE vector_import;
DROP TABLE binary_io_docs CASCADE;
DROP TABLE binary_io_parent;
DROP EXTENSION pg_textsearch CASCADE;
