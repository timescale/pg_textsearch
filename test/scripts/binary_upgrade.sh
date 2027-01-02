#!/bin/bash
#
# Create data with a released binary, swap in the installed new binary,
# then run the released installcheck suite without ALTER EXTENSION UPDATE.
#
# Usage: PG_CONFIG=... bash test/scripts/binary_upgrade.sh /path/to/old/source
# The PostgreSQL installation must be disposable or exclusively held: this
# temporarily replaces its binary, control file and old base SQL script.
# Results and server logs are kept in OUTPUT_DIR (default: ./binary-upgrade).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OLD_SOURCE="$(cd "${1:?usage: $0 /path/to/old/source}" && pwd)"
PG_CONFIG="${PG_CONFIG:-pg_config}"
PATH="$("$PG_CONFIG" --bindir):$PATH"
export PATH
PG_CONFIG="$(command -v "$PG_CONFIG")"
export PG_CONFIG

OLD_VERSION="$(awk -F"'" '/^default_version/ {print $2}' \
  "$OLD_SOURCE/pg_textsearch.control")"
EXT_DIR="$("$PG_CONFIG" --sharedir)/extension"
LIBRARY="$("$PG_CONFIG" --pkglibdir)/pg_textsearch.so"
BASE_SQL="pg_textsearch--$OLD_VERSION.sql"
OUTPUT_DIR="${OUTPUT_DIR:-$PWD/binary-upgrade}"
mkdir -p "$OUTPUT_DIR"
OUTPUT_DIR="$(cd "$OUTPUT_DIR" && pwd)"
case "$OUTPUT_DIR/" in
  "$OLD_SOURCE/"*)
    echo "Output directory must be outside the old source: $OUTPUT_DIR" >&2
    exit 1
    ;;
esac
if [ -e "$OUTPUT_DIR/test" ]; then
  echo "Output directory already contains tests: $OUTPUT_DIR" >&2
  exit 1
fi
WORK_DIR="$(mktemp -d /tmp/pgts-binary-upgrade.XXXXXX)"
export PGHOST="$WORK_DIR" PGPORT="${TEST_PORT:-55441}"

INSTALL=()
if [ ! -w "$EXT_DIR" ] || [ ! -w "$(dirname "$LIBRARY")" ]; then
  INSTALL=(sudo -A)
fi

cp "$EXT_DIR/pg_textsearch.control" "$WORK_DIR/current.control"
cp "$LIBRARY" "$WORK_DIR/current.so"
CURRENT_VERSION="$(awk -F"'" '/^default_version/ {print $2}' \
  "$WORK_DIR/current.control")"
if [ -f "$EXT_DIR/$BASE_SQL" ]; then
  cp "$EXT_DIR/$BASE_SQL" "$WORK_DIR/original.sql"
fi

cleanup() {
  local status=$?
  trap '' INT TERM
  trap - EXIT
  if [ -f "$WORK_DIR/data/postmaster.pid" ]; then
    if ! pg_ctl -D "$WORK_DIR/data" stop -m immediate -w; then
      echo "Server did not stop; preserving $WORK_DIR for recovery" >&2
      exit 1
    fi
  fi
  if [ -f "$WORK_DIR/data/server.log" ]; then
    cp "$WORK_DIR/data/server.log" "$OUTPUT_DIR/server.log" || status=1
  fi
  "${INSTALL[@]}" install -m 644 "$WORK_DIR/current.control" \
    "$EXT_DIR/pg_textsearch.control" || status=1
  "${INSTALL[@]}" install -m 755 "$WORK_DIR/current.so" \
    "$LIBRARY" || status=1
  if [ -f "$WORK_DIR/original.sql" ]; then
    "${INSTALL[@]}" install -m 644 "$WORK_DIR/original.sql" \
      "$EXT_DIR/$BASE_SQL" || status=1
  else
    "${INSTALL[@]}" rm -f "$EXT_DIR/$BASE_SQL" || status=1
  fi
  rm -rf "$WORK_DIR"
  exit "$status"
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

tar -C "$OLD_SOURCE" --exclude=.git -cf - . |
  tar -C "$OUTPUT_DIR" -xf -
make -C "$OUTPUT_DIR" PG_CONFIG="$PG_CONFIG" -j2 \
  > "$OUTPUT_DIR/old-build.log" 2>&1 || {
    cat "$OUTPUT_DIR/old-build.log"
    exit 1
  }
cp "$OLD_SOURCE/sql/$BASE_SQL" "$WORK_DIR/old.sql"

# Every test may DROP/CREATE EXTENSION. Permit that setup under the new
# library, changing only the version comparison in the old install guard.
# All SQL object definitions, and extversion, remain those of the release.
guard="IF lib_ver OPERATOR(pg_catalog.<>) '$OLD_VERSION' THEN"
if [ "$(grep -Fc "$guard" "$WORK_DIR/old.sql")" -ne 1 ]; then
  echo "Expected exactly one library version guard in $BASE_SQL" >&2
  exit 1
fi
sed -i "s/$guard/IF lib_ver OPERATOR(pg_catalog.<>) '$CURRENT_VERSION' THEN/" \
  "$WORK_DIR/old.sql"

# Pre-1.6 projections now use float4 index scores; BMW display precision
# follows today's suite. Release patches adapt intentional planner/storage
# changes and replace direct calls to the now-private scoring stub.
# Tied scores are now unordered, so tie-order checks are relaxed.
# Never regenerate expected output or ignore a failing test at runtime.
patches=()
case "$OLD_VERSION" in
  1.4.0)
    patches=(pre-1.6 1.4.0 unordered-ties-1.4.0)
    ;;
  1.5.0|1.5.1)
    patches=(pre-1.6 1.5 unordered-ties)
    ;;
  1.6.0)
    patches=(1.6.0 ranked-boolean-generic-plan unordered-ties)
    ;;
  1.6.1)
    patches=(ranked-boolean-generic-plan unordered-ties)
    ;;
  1.7.0)
    patches=(unordered-ties unordered-ties-1.7.0 query-term-limit-1.7.0
             operand-limit-1.7.0)
    ;;
  *)
    echo "Unsupported historical suite: $OLD_VERSION" >&2
    exit 1
    ;;
esac
for patch_file in "${patches[@]}"; do
  patch --batch --fuzz=0 -p1 -d "$OUTPUT_DIR" \
    < "$SCRIPT_DIR/binary_upgrade/$patch_file.patch"
done

"${INSTALL[@]}" install -m 644 "$OLD_SOURCE/pg_textsearch.control" \
  "$EXT_DIR/pg_textsearch.control"
"${INSTALL[@]}" install -m 644 "$OLD_SOURCE/sql/$BASE_SQL" \
  "$EXT_DIR/$BASE_SQL"
"${INSTALL[@]}" install -m 755 "$OUTPUT_DIR/pg_textsearch.so" "$LIBRARY"

initdb -D "$WORK_DIR/data" --encoding=UTF8 --locale=C.UTF-8 -A trust \
  > "$OUTPUT_DIR/initdb.log"
cat >> "$WORK_DIR/data/postgresql.conf" <<EOF
shared_preload_libraries = 'pg_textsearch'
shared_buffers = '256MB'
max_connections = 20
listen_addresses = ''
port = $PGPORT
unix_socket_directories = '$PGHOST'
EOF
pg_ctl -D "$WORK_DIR/data" start -w -l "$WORK_DIR/data/server.log"
pg_isready

createdb binary_upgrade_check
psql -X -v ON_ERROR_STOP=1 -d binary_upgrade_check \
  -v old_version="$OLD_VERSION" <<'SQL' | tee "$OUTPUT_DIR/before-swap.log"
CREATE EXTENSION pg_textsearch VERSION :'old_version';
SELECT 1 / (current_setting('pg_textsearch.library_version')
            = :'old_version')::int AS old_binary_loaded;
SET pg_textsearch.bulk_load_threshold = 0;
SET pg_textsearch.memtable_pages_threshold = 0;
CREATE TABLE upgrade_docs (id int PRIMARY KEY, content text);
INSERT INTO upgrade_docs
SELECT g, CASE WHEN g = 1 THEN 'builtneedle' ELSE 'filler common' END
FROM generate_series(1, 200) g;
CREATE INDEX upgrade_idx ON upgrade_docs USING bm25 (content)
  WITH (text_config = 'english');
INSERT INTO upgrade_docs
SELECT g, CASE WHEN g = 201 THEN 'spilledneedle' ELSE 'filler common' END
FROM generate_series(201, 300) g;
SELECT bm25_spill_index('upgrade_idx');
INSERT INTO upgrade_docs
SELECT g, CASE WHEN g = 301 THEN 'tailneedle' ELSE 'filler common' END
FROM generate_series(301, 400) g;
CREATE FUNCTION assert_upgrade_hit(term text, expected_id int)
RETURNS void LANGUAGE plpgsql AS $$
DECLARE
  actual_id int;
  score float8;
BEGIN
  SELECT id, content <@> to_bm25query(term, 'upgrade_idx')
  INTO actual_id, score
  FROM upgrade_docs
  ORDER BY content <@> to_bm25query(term, 'upgrade_idx') LIMIT 1;
  IF actual_id IS DISTINCT FROM expected_id OR
     (expected_id IS NOT NULL AND
      (score IS NULL OR NOT (score < 0 AND score > '-Infinity'::float8))) THEN
    RAISE EXCEPTION 'query %: expected %, got % (score %)',
      term, expected_id, actual_id, score;
  END IF;
END
$$;
SET enable_seqscan = off;
SELECT assert_upgrade_hit('builtneedle', 1);
SELECT assert_upgrade_hit('spilledneedle', 201);
SELECT assert_upgrade_hit('tailneedle', 301);
CREATE TABLE catalog_before AS
SELECT p.oid, pg_get_functiondef(p.oid) AS definition
FROM pg_proc p JOIN pg_depend d ON d.objid = p.oid
WHERE d.classid = 'pg_proc'::regclass AND d.deptype = 'e'
  AND d.refclassid = 'pg_extension'::regclass
  AND d.refobjid = (SELECT oid FROM pg_extension
                   WHERE extname = 'pg_textsearch');
SQL

pg_ctl -D "$WORK_DIR/data" stop -m fast -w
"${INSTALL[@]}" install -m 755 "$WORK_DIR/current.so" "$LIBRARY"
"${INSTALL[@]}" install -m 644 "$WORK_DIR/old.sql" "$EXT_DIR/$BASE_SQL"
pg_ctl -D "$WORK_DIR/data" start -w -l "$WORK_DIR/data/server.log"
pg_isready

psql -X -v ON_ERROR_STOP=1 -d binary_upgrade_check \
  -v old_version="$OLD_VERSION" -v new_version="$CURRENT_VERSION" \
  <<'SQL' | tee "$OUTPUT_DIR/after-swap.log"
SELECT extversion = :'old_version'
       AND current_setting('pg_textsearch.library_version') = :'new_version'
       AND extversion <> :'new_version'
       AS old_catalog_new_binary
FROM pg_extension WHERE extname = 'pg_textsearch' \gset
\if :old_catalog_new_binary
\else
  DO $$
  BEGIN
    RAISE EXCEPTION
      'expected the released SQL catalog and a different binary';
  END
  $$;
\endif
SELECT extversion AS catalog_version,
       current_setting('pg_textsearch.library_version') AS binary_version
FROM pg_extension WHERE extname = 'pg_textsearch';
DO $$
BEGIN
  IF EXISTS (SELECT FROM catalog_before
             WHERE definition IS DISTINCT FROM pg_get_functiondef(oid)) THEN
    RAISE EXCEPTION 'binary swap changed SQL definitions';
  END IF;
END
$$;
SET enable_seqscan = off;
SELECT assert_upgrade_hit('builtneedle', 1);
SELECT assert_upgrade_hit('spilledneedle', 201);
SELECT assert_upgrade_hit('tailneedle', 301);
INSERT INTO upgrade_docs VALUES (401, 'newneedle');
UPDATE upgrade_docs SET content = 'updatedneedle' WHERE id = 1;
DELETE FROM upgrade_docs WHERE id = 201;
VACUUM upgrade_docs;
SELECT assert_upgrade_hit('builtneedle', NULL);
SELECT assert_upgrade_hit('spilledneedle', NULL);
SELECT assert_upgrade_hit('tailneedle', 301);
SELECT assert_upgrade_hit('newneedle', 401);
SELECT assert_upgrade_hit('updatedneedle', 1);
SQL

if [ "$OLD_VERSION" = "1.6.1" ]; then
  psql -X -v ON_ERROR_STOP=1 -d binary_upgrade_check \
    <<'SQL' | tee "$OUTPUT_DIR/extension-oid-lookup.log"
CREATE TABLE oid_lookup_docs (id integer);
INSERT INTO oid_lookup_docs VALUES (1);

CREATE TYPE bm25rowquery AS ENUM ('enum query');
CREATE FUNCTION user_row_score(record, bm25rowquery)
RETURNS double precision
LANGUAGE plpgsql
IMMUTABLE
AS $$
BEGIN
  RETURN 17.0;
END
$$;
CREATE OPERATOR <@> (
  LEFTARG = record,
  RIGHTARG = bm25rowquery,
  FUNCTION = user_row_score
);
SELECT 1 / ((d <@> 'enum query'::bm25rowquery) = 17.0)::integer
FROM oid_lookup_docs AS d;

DROP OPERATOR <@> (record, bm25rowquery);
DROP FUNCTION user_row_score(record, bm25rowquery);
DROP TYPE bm25rowquery;

CREATE DOMAIN bm25rowquery AS int8;
CREATE FUNCTION user_row_score(record, bm25rowquery)
RETURNS double precision
LANGUAGE plpgsql
IMMUTABLE
AS $$
BEGIN
  RETURN 23.0;
END
$$;
CREATE OPERATOR <@> (
  LEFTARG = record,
  RIGHTARG = bm25rowquery,
  FUNCTION = user_row_score
);
SELECT 1 / ((d <@> 1::bm25rowquery) = 23.0)::integer
FROM oid_lookup_docs AS d;
SQL
fi

dropdb binary_upgrade_check
# Keep the regression suite's cluster-wide cache assertions independent
# of the fixture database.
pg_ctl -D "$WORK_DIR/data" restart -m fast -w \
  -l "$WORK_DIR/data/server.log"

# Use the release's own test selection and prerequisites, not today's suite.
make -C "$OUTPUT_DIR" PG_CONFIG="$PG_CONFIG" installcheck
