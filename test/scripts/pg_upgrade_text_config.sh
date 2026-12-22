#!/usr/bin/env bash
#
# Exercise text-configuration identity across a real pg_upgrade. The source
# extension is v1.6.0; the candidate binary is installed before and after the
# PostgreSQL major-version upgrade.
#
# Required environment:
#   OLD_PG_VERSION  source PostgreSQL major (17 or 18)
#   NEW_PG_VERSION  target PostgreSQL major (18 or 19)
#
set -euo pipefail

OLD_PG_VERSION="${OLD_PG_VERSION:?set OLD_PG_VERSION}"
NEW_PG_VERSION="${NEW_PG_VERSION:?set NEW_PG_VERSION}"
case "$OLD_PG_VERSION:$NEW_PG_VERSION" in
  17:18|18:19) ;;
  *)
    echo "ERROR: unsupported PostgreSQL upgrade $OLD_PG_VERSION->$NEW_PG_VERSION" >&2
    exit 2
    ;;
esac
OLD_PG_CONFIG="/usr/lib/postgresql/$OLD_PG_VERSION/bin/pg_config"
NEW_PG_CONFIG="/usr/lib/postgresql/$NEW_PG_VERSION/bin/pg_config"
OLD_BINDIR="$("$OLD_PG_CONFIG" --bindir)"
NEW_BINDIR="$("$NEW_PG_CONFIG" --bindir)"
RUNAS="${PG_RUNAS:-$(id -un)}"
if [ "$(id -u)" -eq 0 ]; then
  RUNAS="${PG_RUNAS:-postgres}"
fi

BASE_DIR="$(mktemp -d "${TMPDIR:-/tmp}/pgts-text-config-upgrade.XXXXXX")"
OLD_DATA="$BASE_DIR/old-data"
NEW_DATA="$BASE_DIR/new-data"
SOCK_DIR="$BASE_DIR/socket"
OLD_PORT=55461
NEW_PORT=55462
OLD_SOURCE="$BASE_DIR/pg_textsearch-1.6.0"
OLD_TARBALL="$BASE_DIR/pg_textsearch-1.6.0.tar.gz"
RELEASE_URL="https://github.com/timescale/pg_textsearch/releases/download/v1.6.0/pg_textsearch-1.6.0.tar.gz"

as_pg() {
  if [ "$RUNAS" = "$(id -un)" ]; then
    env PATH="$OLD_BINDIR:$NEW_BINDIR:$PATH" "$@"
  else
    runuser -u "$RUNAS" -- env PATH="$OLD_BINDIR:$NEW_BINDIR:$PATH" "$@"
  fi
}

make_install() {
  local pg_config="$1"
  make -s PG_CONFIG="$pg_config" clean
  make -s PG_CONFIG="$pg_config"
  if [ "$(id -u)" -eq 0 ]; then
    make -s PG_CONFIG="$pg_config" install
  else
    sudo make -s PG_CONFIG="$pg_config" install
  fi
}

psql_on() {
  local port="$1"
  local psql_bin="$NEW_BINDIR/psql"
  if [ "$port" = "$OLD_PORT" ]; then
    psql_bin="$OLD_BINDIR/psql"
  fi
  shift
  as_pg "$psql_bin" -X -h "$SOCK_DIR" -p "$port" -U postgres -d postgres \
    -v ON_ERROR_STOP=1 "$@"
}

scalar_on() {
  local port="$1"
  local sql="$2"
  psql_on "$port" -Atq -c "$sql" | tr -d '\r'
}

ranked_ids() {
  local port="$1" table="$2" index="$3"
  scalar_on "$port" "
    SELECT coalesce(string_agg(id::text, ',' ORDER BY score, id), '')
    FROM (
      SELECT id, content <@> to_bm25query('run', '$index') AS score
      FROM $table
      ORDER BY content <@> to_bm25query('run', '$index'), id
      LIMIT 10
    ) ranked;"
}

assert_equal() {
  local label="$1" expected="$2" actual="$3"
  if [ "$expected" != "$actual" ]; then
    echo "ERROR: $label changed: expected [$expected], got [$actual]" >&2
    exit 1
  fi
}

assert_insert_search() {
  local port="$1" table="$2" index="$3" id="$4"
  psql_on "$port" -q -c "INSERT INTO $table VALUES ($id, 'running inserted');"
  local found
  found="$(scalar_on "$port" "
    SELECT count(*) FROM (
      SELECT id FROM $table
      ORDER BY content <@> to_bm25query('run', '$index')
      LIMIT 10
    ) ranked WHERE id = $id;")"
  assert_equal "$table insert search" 1 "$found"
}

assert_field_search() {
  local port="$1" expected="$2"
  local results
  results="$(scalar_on "$port" "
    SET enable_seqscan = off;
    SELECT id FROM field_docs ORDER BY field_docs <@> bm25_query(
        'field_idx', bm25_field('title', 'run')) LIMIT 1;
    SELECT id FROM field_docs ORDER BY field_docs <@> bm25_query(
        'field_idx', bm25_field('body', 'cheval')) LIMIT 1;
    SELECT id FROM field_docs ORDER BY field_docs <@> bm25_query(
        'field_idx', bm25_field('tag', 'walk')) LIMIT 1;")"
  assert_equal "field-specific ranking" "$expected" "$results"
}

stop_servers() {
  as_pg "$OLD_BINDIR/pg_ctl" -D "$OLD_DATA" stop -m immediate \
    >/dev/null 2>&1 || true
  as_pg "$NEW_BINDIR/pg_ctl" -D "$NEW_DATA" stop -m immediate \
    >/dev/null 2>&1 || true
}
cleanup() {
  stop_servers
  rm -rf "$BASE_DIR"
}
trap cleanup EXIT INT TERM

mkdir -p "$SOCK_DIR" "$OLD_DATA" "$NEW_DATA"
if [ "$RUNAS" != "$(id -un)" ]; then
  chown -R "$RUNAS" "$BASE_DIR"
fi

echo "Building the genuine v1.6.0 source extension for PostgreSQL $OLD_PG_VERSION"
curl -fsSL --retry 3 --retry-connrefused --retry-delay 2 \
  --connect-timeout 15 --max-time 120 \
  -o "$OLD_TARBALL" "$RELEASE_URL"
tar -xzf "$OLD_TARBALL" -C "$BASE_DIR"
( cd "$OLD_SOURCE" && make -s PG_CONFIG="$OLD_PG_CONFIG" clean &&
  make -s PG_CONFIG="$OLD_PG_CONFIG" )
if [ "$(id -u)" -eq 0 ]; then
  make -s -C "$OLD_SOURCE" PG_CONFIG="$OLD_PG_CONFIG" install
else
  sudo make -s -C "$OLD_SOURCE" PG_CONFIG="$OLD_PG_CONFIG" install
fi

as_pg "$OLD_BINDIR/initdb" -D "$OLD_DATA" --username=postgres --auth=trust \
  --encoding=UTF8 --locale=C --data-checksums >/dev/null
cat >>"$OLD_DATA/postgresql.conf" <<EOF
shared_preload_libraries = 'pg_textsearch'
listen_addresses = ''
unix_socket_directories = '$SOCK_DIR'
port = $OLD_PORT
EOF
as_pg "$OLD_BINDIR/pg_ctl" -D "$OLD_DATA" -l "$OLD_DATA/logfile" start -w

psql_on "$OLD_PORT" -q -c "
  CREATE EXTENSION pg_textsearch;
  CREATE TABLE legacy_docs (id integer PRIMARY KEY, content text);
  INSERT INTO legacy_docs VALUES (1, 'running fox'), (2, 'walking dog');
  CREATE INDEX legacy_idx ON legacy_docs USING bm25(content)
    WITH (text_config = 'english');"
legacy_before="$(ranked_ids "$OLD_PORT" legacy_docs legacy_idx)"
english_old_oid="$(scalar_on "$OLD_PORT" "SELECT 'english'::regconfig::oid")"

echo "Installing the candidate binary on the source PostgreSQL server"
make_install "$OLD_PG_CONFIG"
as_pg "$OLD_BINDIR/pg_ctl" -D "$OLD_DATA" stop -m fast -w
as_pg "$OLD_BINDIR/pg_ctl" -D "$OLD_DATA" -l "$OLD_DATA/logfile" start -w
legacy_same_cluster="$(ranked_ids "$OLD_PORT" legacy_docs legacy_idx)"
assert_equal "legacy index on the source cluster" \
  "$legacy_before" "$legacy_same_cluster"

psql_on "$OLD_PORT" -q -c "
  ALTER EXTENSION pg_textsearch UPDATE;
  CREATE TABLE named_docs (id integer PRIMARY KEY, content text);
  INSERT INTO named_docs VALUES (1, 'running fox'), (2, 'walking dog');
  CREATE INDEX named_idx ON named_docs USING bm25(content)
    WITH (text_config = 'english');
  CREATE SCHEMA text_config_upgrade;
  CREATE TEXT SEARCH CONFIGURATION text_config_upgrade.english_cfg
    (COPY = pg_catalog.english);
  CREATE TABLE custom_docs (id integer PRIMARY KEY, content text);
  INSERT INTO custom_docs VALUES (1, 'running fox'), (2, 'walking dog');
  CREATE INDEX custom_idx ON custom_docs USING bm25(content)
    WITH (text_config = 'text_config_upgrade.english_cfg');
  CREATE TABLE field_docs (id int, title text, body text, tag text);
  INSERT INTO field_docs VALUES (1, 'running', 'autre', 'other'),
      (2, 'other', 'chevaux', 'other'), (3, 'other', 'autre', 'walking');
  CREATE INDEX field_idx ON field_docs USING bm25(
      title, body text_bm25_ops (text_config = 'pg_catalog.french'),
      tag text_bm25_ops (text_config = 'text_config_upgrade.english_cfg'))
    WITH (text_config = 'english');
  CREATE UNLOGGED TABLE unlogged_docs (id integer PRIMARY KEY, content text);
  INSERT INTO unlogged_docs VALUES (1, 'running fox'), (2, 'walking dog');
  CREATE INDEX unlogged_idx ON unlogged_docs USING bm25(content)
    WITH (text_config = 'english');"
named_before="$(ranked_ids "$OLD_PORT" named_docs named_idx)"
custom_before="$(ranked_ids "$OLD_PORT" custom_docs custom_idx)"
unlogged_before="$(ranked_ids "$OLD_PORT" unlogged_docs unlogged_idx)"
assert_field_search "$OLD_PORT" $'1\n2\n3'
as_pg "$OLD_BINDIR/pg_ctl" -D "$OLD_DATA" stop -m fast -w

echo "Installing the candidate binary for PostgreSQL $NEW_PG_VERSION"
make_install "$NEW_PG_CONFIG"
as_pg "$NEW_BINDIR/initdb" -D "$NEW_DATA" --username=postgres --auth=trust \
  --encoding=UTF8 --locale=C --data-checksums >/dev/null
cat >>"$NEW_DATA/postgresql.conf" <<EOF
shared_preload_libraries = 'pg_textsearch'
listen_addresses = ''
unix_socket_directories = '$SOCK_DIR'
port = $NEW_PORT
EOF

echo "Running pg_upgrade from PostgreSQL $OLD_PG_VERSION to $NEW_PG_VERSION"
(
  cd "$BASE_DIR"
  as_pg "$NEW_BINDIR/pg_upgrade" \
    --username=postgres \
    --old-bindir="$OLD_BINDIR" \
    --new-bindir="$NEW_BINDIR" \
    --old-datadir="$OLD_DATA" \
    --new-datadir="$NEW_DATA" \
    --old-port="$OLD_PORT" \
    --new-port="$NEW_PORT" \
    --socketdir="$SOCK_DIR"
)

as_pg "$NEW_BINDIR/pg_ctl" -D "$NEW_DATA" -l "$NEW_DATA/logfile" start -w
english_new_oid="$(scalar_on "$NEW_PORT" "SELECT 'english'::regconfig::oid")"
if [ "$english_old_oid" = "$english_new_oid" ]; then
  echo "ERROR: english regconfig OID did not change across pg_upgrade" >&2
  exit 1
fi

assert_equal "named index results" "$named_before" \
  "$(ranked_ids "$NEW_PORT" named_docs named_idx)"
assert_equal "custom index results" "$custom_before" \
  "$(ranked_ids "$NEW_PORT" custom_docs custom_idx)"
assert_equal "unlogged index results" "$unlogged_before" \
  "$(ranked_ids "$NEW_PORT" unlogged_docs unlogged_idx)"

assert_insert_search "$NEW_PORT" named_docs named_idx 3
assert_insert_search "$NEW_PORT" custom_docs custom_idx 3
assert_insert_search "$NEW_PORT" unlogged_docs unlogged_idx 3
assert_field_search "$NEW_PORT" $'1\n2\n3'
psql_on "$NEW_PORT" -q -c "
  DELETE FROM field_docs;
  INSERT INTO field_docs VALUES (4, 'running', 'autre', 'other'),
      (5, 'other', 'chevaux', 'other'), (6, 'other', 'autre', 'walking');"
psql_on "$NEW_PORT" -q -c 'VACUUM field_docs;'
assert_field_search "$NEW_PORT" $'4\n5\n6'

legacy_error="$BASE_DIR/legacy-error.txt"
if psql_on "$NEW_PORT" -q -c "
  SELECT id FROM legacy_docs
  ORDER BY content <@> to_bm25query('run', 'legacy_idx')
  LIMIT 1;" >"$BASE_DIR/legacy-output.txt" 2>"$legacy_error"; then
  echo "ERROR: legacy index unexpectedly worked after pg_upgrade" >&2
  exit 1
fi
if ! grep -qi 'REINDEX INDEX' "$legacy_error"; then
  echo "ERROR: legacy index failure omitted the REINDEX hint" >&2
  cat "$legacy_error" >&2
  exit 1
fi

psql_on "$NEW_PORT" -q -c "REINDEX INDEX legacy_idx;"
assert_equal "legacy index after REINDEX" "$legacy_before" \
  "$(ranked_ids "$NEW_PORT" legacy_docs legacy_idx)"

echo "pg_upgrade text-configuration test passed ($OLD_PG_VERSION->$NEW_PG_VERSION)"
