#!/bin/bash
#
# Run a released version's installcheck suite with the installed new binary,
# but the released SQL catalog. No ALTER EXTENSION UPDATE is performed.
#
# Usage: PG_CONFIG=... bash test/scripts/binary_upgrade.sh /path/to/old/source
# The PostgreSQL installation must be disposable or exclusively held: this
# temporarily replaces its extension control file and old base SQL script.
# Results and server logs are kept in OUTPUT_DIR (default: ./binary-upgrade).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OLD_SOURCE="$(cd "${1:?usage: $0 /path/to/old/source}" && pwd)"
PG_CONFIG="${PG_CONFIG:-pg_config}"
export PATH="$("$PG_CONFIG" --bindir):$PATH"
PG_CONFIG="$(command -v "$PG_CONFIG")"
export PG_CONFIG

OLD_VERSION="$(awk -F"'" '/^default_version/ {print $2}' \
  "$OLD_SOURCE/pg_textsearch.control")"
EXT_DIR="$("$PG_CONFIG" --sharedir)/extension"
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
if [ ! -w "$EXT_DIR" ]; then
  INSTALL=(sudo -A)
fi

cp "$EXT_DIR/pg_textsearch.control" "$WORK_DIR/current.control"
CURRENT_VERSION="$(awk -F"'" '/^default_version/ {print $2}' \
  "$WORK_DIR/current.control")"
if [ -f "$EXT_DIR/$BASE_SQL" ]; then
  cp "$EXT_DIR/$BASE_SQL" "$WORK_DIR/original.sql"
fi

cleanup() {
  local status=$?
  trap - EXIT
  if [ -f "$WORK_DIR/data/postmaster.pid" ]; then
    pg_ctl -D "$WORK_DIR/data" stop -m immediate -w || status=1
  fi
  if [ -f "$WORK_DIR/data/server.log" ]; then
    cp "$WORK_DIR/data/server.log" "$OUTPUT_DIR/server.log" || status=1
  fi
  "${INSTALL[@]}" install -m 644 "$WORK_DIR/current.control" \
    "$EXT_DIR/pg_textsearch.control" || status=1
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

# Float precision and debug score logging changed after 1.5.1. The release
# patches also cover changed plans, empty-doc accounting and physical page
# numbers. Prepared-plan assertions accept the new scan-token stub; 1.6.0
# uses the public scoring operator instead of calling that internal stub.
# Never regenerate expected output or ignore a failing test at runtime.
patches=("$SCRIPT_DIR/binary_upgrade/$OLD_VERSION.patch")
case "$OLD_VERSION" in
  1.4.0|1.5.0|1.5.1)
    patches=("$SCRIPT_DIR/binary_upgrade/pre-1.6.patch" "${patches[@]}")
    ;;
esac
for patch_file in "${patches[@]}"; do
  if [ -f "$patch_file" ]; then
    patch --batch --fuzz=0 -p1 -d "$OUTPUT_DIR" < "$patch_file"
  fi
done

"${INSTALL[@]}" install -m 644 "$OLD_SOURCE/pg_textsearch.control" \
  "$EXT_DIR/pg_textsearch.control"
"${INSTALL[@]}" install -m 644 "$WORK_DIR/old.sql" "$EXT_DIR/$BASE_SQL"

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
  -v old_version="$OLD_VERSION" <<'SQL'
CREATE EXTENSION pg_textsearch;
SELECT extversion = :'old_version'
       AND extversion <> current_setting('pg_textsearch.library_version')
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
SQL
dropdb binary_upgrade_check

# Use the release's own test selection and prerequisites, not today's suite.
make -C "$OUTPUT_DIR" PG_CONFIG="$PG_CONFIG" installcheck
