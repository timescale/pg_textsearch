#!/bin/bash
#
# Serial index builds must process interrupts while evaluating expressions.
#

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"
TEST_DIR="${ROOT}/test/tmp_build_cancel.$$"
export PGHOST=127.0.0.1
export PGPORT="${TEST_PORT:-55470}"
export PGDATABASE=postgres
CLIENT_PID=
SECONDARY_PID=

cleanup() {
    local status=$?
    trap - EXIT INT TERM
    if [ -n "${CLIENT_PID}" ]; then
        kill "${CLIENT_PID}" 2>/dev/null || true
        wait "${CLIENT_PID}" 2>/dev/null || true
    fi
    if [ -n "${SECONDARY_PID}" ]; then
        kill "${SECONDARY_PID}" 2>/dev/null || true
        wait "${SECONDARY_PID}" 2>/dev/null || true
    fi
    if [ -f "${TEST_DIR}/data/postmaster.pid" ]; then
        pg_ctl -D "${TEST_DIR}/data" -m immediate -w stop >/dev/null
    fi
    if [ "${status}" -ne 0 ]; then
        cat "${TEST_DIR}/postgres.log" >&2
        for output in "${TEST_DIR}"/*.out; do
            [ -f "${output}" ] && cat "${output}" >&2
        done
    fi
    rm -rf "${TEST_DIR}"
    exit "${status}"
}
trap cleanup EXIT INT TERM

fail() {
    echo "ERROR: $*" >&2
    exit 1
}

sql() {
    psql -XqAt -v ON_ERROR_STOP=1 "$@"
}

wait_for_sleep() {
    local app_name=$1

    for _ in $(seq 1 100); do
        if [ "$(sql -c "SELECT wait_event = 'PgSleep'
                         FROM pg_stat_activity
                         WHERE application_name = '${app_name}'")" = t ]; then
            return
        fi
        if ! kill -0 "${CLIENT_PID}" 2>/dev/null; then
            fail "${app_name} exited before evaluating the index expression"
        fi
        sleep 0.05
    done
    fail "${app_name} did not evaluate the index expression"
}

wait_for_exit() {
    local app_name=$1

    for _ in $(seq 1 60); do
        if ! kill -0 "${CLIENT_PID}" 2>/dev/null; then
            wait "${CLIENT_PID}" || true
            CLIENT_PID=
            return
        fi
        sleep 0.05
    done
    fail "${app_name} did not respond to the interrupt"
}

rm -rf "${TEST_DIR}"
mkdir -p "${TEST_DIR}"
initdb -D "${TEST_DIR}/data" --auth=trust --no-locale >/dev/null
cat >>"${TEST_DIR}/data/postgresql.conf" <<EOF
listen_addresses = '127.0.0.1'
unix_socket_directories = ''
port = ${PGPORT}
shared_preload_libraries = 'pg_textsearch'
max_parallel_maintenance_workers = 0
EOF
pg_ctl -D "${TEST_DIR}/data" -l "${TEST_DIR}/postgres.log" -w start >/dev/null

sql <<'SQL'
CREATE EXTENSION pg_textsearch;
CREATE FUNCTION wait_text(value text) RETURNS text
LANGUAGE plpgsql IMMUTABLE AS $$
BEGIN
    IF current_setting('pg_textsearch_test.wait', true) = 'on' THEN
        PERFORM pg_sleep(COALESCE(
            NULLIF(current_setting(
                'pg_textsearch_test.wait_seconds', true), '')::double precision,
            30));
    END IF;
    RETURN value;
END;
$$;
CREATE TABLE create_docs(body text);
INSERT INTO create_docs VALUES ('alpha');
CREATE TABLE reindex_docs(body text);
INSERT INTO reindex_docs VALUES ('bravo');
CREATE TABLE cic_docs(body text);
INSERT INTO cic_docs VALUES ('charlie');
CREATE INDEX reindex_docs_idx ON reindex_docs
USING bm25 ((wait_text(body))) WITH (text_config = 'english');
SQL

PGAPPNAME=build-cancel-create sql >"${TEST_DIR}/create.out" 2>&1 <<'SQL' &
SET pg_textsearch_test.wait = 'on';
CREATE INDEX create_docs_idx ON create_docs
USING bm25 ((wait_text(body))) WITH (text_config = 'english');
SQL
CLIENT_PID=$!
wait_for_sleep build-cancel-create
sql -c "SELECT pg_cancel_backend(pid) FROM pg_stat_activity
        WHERE application_name = 'build-cancel-create'" >/dev/null
wait_for_exit build-cancel-create
grep -Fq 'canceling statement due to user request' "${TEST_DIR}/create.out" ||
    fail "CREATE INDEX did not report query cancellation"

PGAPPNAME=build-cancel-reindex sql >"${TEST_DIR}/reindex.out" 2>&1 <<'SQL' &
SET pg_textsearch_test.wait = 'on';
REINDEX INDEX reindex_docs_idx;
SQL
CLIENT_PID=$!
wait_for_sleep build-cancel-reindex
sql -c "SELECT pg_terminate_backend(pid, 3000) FROM pg_stat_activity
        WHERE application_name = 'build-cancel-reindex'" >/dev/null
wait_for_exit build-cancel-reindex
grep -Fq 'terminating connection due to administrator command' \
    "${TEST_DIR}/reindex.out" ||
    fail "REINDEX did not report backend termination"

sql -c "REINDEX INDEX reindex_docs_idx"
sql -c "SELECT body FROM reindex_docs
        ORDER BY wait_text(body) <@>
                 to_bm25query('bravo', 'reindex_docs_idx')
        LIMIT 1" | grep -Fxq bravo ||
    fail "index was not usable after interrupted REINDEX"

PGAPPNAME=build-cancel-cic sql >"${TEST_DIR}/cic.out" 2>&1 <<'SQL' &
SET pg_textsearch_test.wait = 'on';
SET pg_textsearch_test.wait_seconds = '3';
CREATE INDEX CONCURRENTLY cic_docs_idx ON cic_docs
USING bm25 ((wait_text(body))) WITH (text_config = 'english');
SQL
CLIENT_PID=$!
wait_for_sleep build-cancel-cic

if PGAPPNAME=build-cancel-spill \
    sql >"${TEST_DIR}/spill.out" 2>&1 \
    -c "SELECT bm25_spill_index('cic_docs_idx');"; then
    fail "explicit spill was accepted while the concurrent build was running"
fi
grep -Fq 'index "cic_docs_idx" is not ready for explicit spill' \
    "${TEST_DIR}/spill.out" ||
    fail "explicit spill did not report the concurrent build"

PGAPPNAME=build-cancel-compact sql >"${TEST_DIR}/compact.out" 2>&1 <<'SQL' &
SELECT bm25_compact('cic_docs_idx'::regclass);
SQL
SECONDARY_PID=$!
for _ in $(seq 1 60); do
    state="$(sql -c "SELECT COALESCE(wait_event_type, 'running')
                     FROM pg_stat_activity
                     WHERE application_name = 'build-cancel-compact'")"
    [ -n "${state}" ] && break
    if ! kill -0 "${SECONDARY_PID}" 2>/dev/null; then
        fail "maintenance completed while the concurrent build was running"
    fi
    sleep 0.05
done
[ "${state:-}" = Lock ] ||
    fail "maintenance did not wait for the concurrent build"

wait "${CLIENT_PID}"
CLIENT_PID=
wait "${SECONDARY_PID}"
SECONDARY_PID=
sql -c "SELECT indisready AND indisvalid
        FROM pg_index WHERE indexrelid = 'cic_docs_idx'::regclass" |
    grep -Fxq t ||
    fail "concurrent index was not ready and valid"
sql -c "SELECT body FROM cic_docs
        ORDER BY wait_text(body) <@>
                 to_bm25query('charlie', 'cic_docs_idx')
        LIMIT 1" | grep -Fxq charlie ||
    fail "concurrent index results were incorrect"

echo "Serial builds respond to interrupts and serialize maintenance"
