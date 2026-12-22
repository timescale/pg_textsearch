\pset format unaligned
\set VERBOSITY terse
SET client_min_messages = warning;
CREATE EXTENSION pg_textsearch;

CREATE TABLE text_config_identity_english (id integer, content text);
INSERT INTO text_config_identity_english VALUES (1, 'running'), (2, 'walking');
CREATE INDEX text_config_identity_english_idx
    ON text_config_identity_english USING bm25 (content)
    WITH (text_config = 'English');

SELECT regexp_replace(
           bm25_summarize_index('text_config_identity_english_idx'),
           '\(oid [0-9]+\)', '(oid N)')
       ~ E'text_config: pg_catalog.english \\(oid N\\)'
    AS english_config_name_saved;
SELECT id
FROM text_config_identity_english
ORDER BY content <@> to_bm25query('run', 'text_config_identity_english_idx')
LIMIT 1;
-- Deliberately exercise standalone scoring rather than an index scan.
SELECT content <@> to_bm25query(
           'run', 'text_config_identity_english_idx') < 0
       AS standalone_config_resolved
FROM text_config_identity_english
WHERE id = 1;

CREATE ROLE text_config_identity_user;
CREATE SCHEMA text_config_identity;
CREATE TEXT SEARCH CONFIGURATION text_config_identity.simple_cfg
    (COPY = pg_catalog.simple);
CREATE TABLE text_config_identity_custom (id integer, content text);
INSERT INTO text_config_identity_custom VALUES (1, 'running');
CREATE INDEX text_config_identity_custom_idx
    ON text_config_identity_custom USING bm25 (content)
    WITH (text_config = 'text_config_identity.simple_cfg');
GRANT SELECT, INSERT ON text_config_identity_custom
    TO text_config_identity_user;
REVOKE USAGE ON SCHEMA text_config_identity FROM PUBLIC;

CREATE TABLE config_pair (id int, title text, body text);
CREATE INDEX config_pair_idx ON config_pair USING bm25(
    title, body text_bm25_ops (text_config = 'text_config_identity.simple_cfg'))
    WITH (text_config = 'english');

SET ROLE text_config_identity_user;
SELECT id
FROM text_config_identity_custom
ORDER BY content <@> to_bm25query(
    'running', 'text_config_identity_custom_idx')
LIMIT 1;
INSERT INTO text_config_identity_custom VALUES (2, 'running');
RESET ROLE;

ALTER TEXT SEARCH CONFIGURATION text_config_identity.simple_cfg
    RENAME TO simple_renamed;
SET ROLE text_config_identity_user;
SELECT id
FROM text_config_identity_custom
ORDER BY content <@> to_bm25query(
    'running', 'text_config_identity_custom_idx')
LIMIT 1;
INSERT INTO text_config_identity_custom VALUES (3, 'running');
RESET ROLE;

INSERT INTO config_pair VALUES (1, 'running', 'run'), (2, 'other', 'running');
SET enable_seqscan = off;
SELECT id FROM config_pair ORDER BY config_pair <@> bm25_query(
    'config_pair_idx', bm25_field('body', 'running')) LIMIT 5;
DROP TEXT SEARCH CONFIGURATION text_config_identity.simple_renamed;
-- Losing an override does not prevent ranking the other field.
SELECT id FROM config_pair ORDER BY config_pair <@> bm25_query(
    'config_pair_idx', bm25_field('title', 'run')) LIMIT 1;
\set VERBOSITY default
SELECT id FROM config_pair ORDER BY config_pair <@> bm25_query(
    'config_pair_idx', bm25_field('body', 'running')) LIMIT 1;
RESET enable_seqscan;
DROP TABLE config_pair;
INSERT INTO text_config_identity_custom VALUES (4, 'running');
\set VERBOSITY terse

DROP TABLE text_config_identity_english;
DROP TABLE text_config_identity_custom;
DROP EXTENSION pg_textsearch CASCADE;
DROP SCHEMA text_config_identity CASCADE;
DROP ROLE text_config_identity_user;
