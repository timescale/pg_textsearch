#!/bin/bash
#
# A failed DSA segment creation in a compaction step must fail the
# statement, not the server.  After a restart the index is absent from
# the shared registry, so the step rebuilds its shared state inside a
# PG_TRY whose PG_FINALLY closes the index.
#

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TEST_PORT=55469
TEST_DB=dsm_failure_test
DATA_DIR="${SCRIPT_DIR}/../tmp_dsm_failure"
LOGFILE="${DATA_DIR}/postgres.log"

RED='\033[0;31m'
GREEN='\033[0;32m'
NC='\033[0m'

log() { echo -e "${GREEN}[$(date '+%H:%M:%S')] $1${NC}"; }
error() { echo -e "${RED}[$(date '+%H:%M:%S')] ERROR: $1${NC}"; exit 1; }

cleanup() {
    if [ -f "${DATA_DIR}/postmaster.pid" ]; then
        pg_ctl stop -D "${DATA_DIR}" -m immediate &>/dev/null || true
    fi
    rm -rf "${DATA_DIR}"
}

trap cleanup EXIT
# Separate signal traps: see replication_lib.sh
trap 'trap - INT TERM; exit 130' INT
trap 'trap - INT TERM; exit 143' TERM

run_sql() { psql -X -p ${TEST_PORT} -d ${TEST_DB} -v ON_ERROR_STOP=1 "$@"; }

rm -rf "${DATA_DIR}"
mkdir -p "${DATA_DIR}"
initdb -D "${DATA_DIR}" --auth-local=trust --auth-host=trust \
    --encoding=UTF8 --locale=C.UTF-8 >/dev/null 2>&1
cat >> "${DATA_DIR}/postgresql.conf" << EOF
port = ${TEST_PORT}
listen_addresses = ''
shared_preload_libraries = 'pg_textsearch'
EOF
pg_ctl start -D "${DATA_DIR}" -l "${LOGFILE}" -w || \
    error "Failed to start PostgreSQL"
createdb -p ${TEST_PORT} ${TEST_DB}

log "Creating index..."
run_sql -q <<EOF >/dev/null
CREATE EXTENSION pg_textsearch;
CREATE EXTENSION injection_points;
CREATE EXTENSION pg_textsearch_test;
CREATE TABLE docs (id int PRIMARY KEY, body text);
CREATE INDEX docs_idx ON docs USING bm25 (body)
    WITH (text_config = 'simple', compaction = 'manual');
INSERT INTO docs
SELECT g, 'gate marsh ' || md5(g::text) FROM generate_series(1, 50) g;
-- Background workers need pg_durable; mark the index directly instead.
UPDATE pg_catalog.pg_class
   SET reloptions = array_replace(
           reloptions, 'compaction=manual', 'compaction=background')
 WHERE oid = 'docs_idx'::regclass;
EOF

log "Restarting so the index is absent from the shared registry..."
pg_ctl restart -D "${DATA_DIR}" -l "${LOGFILE}" -w -m fast >/dev/null || \
    error "Failed to restart PostgreSQL"

TARGET=$(run_sql -At <<EOF
SELECT format('%s::oid, %s::oid, %s::oid, %s::oid, %s::oid',
              c.oid, d.oid,
              coalesce(nullif(c.reltablespace, 0), d.dattablespace),
              pg_relation_filenode(c.oid), c.relowner)
  FROM pg_class c JOIN pg_database d ON d.datname = current_database()
 WHERE c.oid = 'docs_idx'::regclass;
EOF
)

log "Failing shared-state creation inside a compaction step..."
OUTPUT=$(psql -X -p ${TEST_PORT} -d ${TEST_DB} -At 2>&1 <<EOF || true
SELECT pg_textsearch_test_attach_dsm_failure(
    'pg-textsearch-dsa-segment', true);
SELECT bm25_compact_step_if_current(${TARGET});
SELECT injection_points_detach('pg-textsearch-dsa-segment');
SELECT 'step ran: ' || bm25_compact_step_if_current(${TARGET});
SELECT 'docs: ' || count(*) FROM (
    SELECT 1 FROM docs ORDER BY body <@> to_bm25query('gate', 'docs_idx')
) ranked;
EOF
)
echo "${OUTPUT}"

if grep -q "terminated by signal" "${LOGFILE}"; then
    error "a backend crashed"
fi
echo "${OUTPUT}" | grep -q \
    "ERROR:  could not create shared memory segment for injection point" ||
    error "injected failure did not fire"
echo "${OUTPUT}" | grep -q "^step ran: " ||
    error "session did not recover after the failure"
echo "${OUTPUT}" | grep -q "^docs: 50$" || error "unexpected search result"

log "DSM failure test passed"
