#!/bin/bash
#
# Verify that VACUUM FULL checks relation permissions before locking children.
#

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TEST_PORT="${TEST_PORT:-55735}"
TEST_DB=vacuum_full_lock_order_test
DATA_DIR="${SCRIPT_DIR}/../tmp_vacuum_full_lock_order_${TEST_PORT}_$$"
SOCKET_DIR="$(mktemp -d "${TMPDIR:-/tmp}/pgts-vfl.XXXXXX")"
LOGFILE="${DATA_DIR}/postgres.log"
PG_CONFIG_BIN="${PG_CONFIG:-pg_config}"
PGBINDIR="$("${PG_CONFIG_BIN}" --bindir)"
VACUUM_PID=
GATE_PID=

cleanup() {
    local exit_code=$?

    trap - EXIT INT TERM
    if [ "${exit_code}" -ne 0 ] && [ -f "${LOGFILE}" ]; then
        tail -n 40 "${LOGFILE}" >&2 || true
    fi
    for pid in "${VACUUM_PID}" "${GATE_PID}"; do
        if [ -n "${pid}" ] && kill -0 "${pid}" 2>/dev/null; then
            kill "${pid}" 2>/dev/null || true
            wait "${pid}" 2>/dev/null || true
        fi
    done
    if [ -f "${DATA_DIR}/postmaster.pid" ]; then
        "${PGBINDIR}/pg_ctl" stop -D "${DATA_DIR}" -m immediate \
            >/dev/null 2>&1 || true
    fi
    rm -rf "${DATA_DIR}" "${SOCKET_DIR}"
    exit "${exit_code}"
}

trap cleanup EXIT INT TERM

psql_super() {
    "${PGBINDIR}/psql" -X -h "${SOCKET_DIR}" -p "${TEST_PORT}" \
        -d "${TEST_DB}" -qAt -v ON_ERROR_STOP=1 "$@"
}

wait_for_true() {
    local query=$1
    local description=$2

    for _ in $(seq 1 200); do
        if [ "$(psql_super -c "${query}")" = "t" ]; then
            return
        fi
        sleep 0.05
    done

    echo "Timed out waiting for ${description}" >&2
    cat "${DATA_DIR}/global-gate.out" 2>/dev/null || true
    cat "${DATA_DIR}/global-vacuum.out" 2>/dev/null || true
    exit 1
}

rm -rf "${DATA_DIR}"
mkdir -p "${DATA_DIR}"
"${PGBINDIR}/initdb" -D "${DATA_DIR}" --auth-local=trust \
    --auth-host=trust >/dev/null
cat >>"${DATA_DIR}/postgresql.conf" <<EOF
port = ${TEST_PORT}
unix_socket_directories = '${SOCKET_DIR}'
listen_addresses = ''
shared_preload_libraries = 'pg_textsearch'
EOF
"${PGBINDIR}/pg_ctl" start -D "${DATA_DIR}" -l "${LOGFILE}" -w \
    >/dev/null
"${PGBINDIR}/createdb" -h "${SOCKET_DIR}" -p "${TEST_PORT}" "${TEST_DB}"

psql_super <<'SQL' >/dev/null
CREATE EXTENSION pg_textsearch;
CREATE ROLE vacuum_lock_user LOGIN;
CREATE TABLE lock_parent (id integer) PARTITION BY RANGE (id);
CREATE TABLE lock_child_low
    PARTITION OF lock_parent FOR VALUES FROM (0) TO (10);
CREATE TABLE lock_child_high
    PARTITION OF lock_parent FOR VALUES FROM (10) TO (20);
CREATE INDEX lock_parent_idx ON lock_parent (id);
CREATE TABLE lock_gate (id integer);
SQL

PGAPPNAME=vacuum-full-lock-gate \
    "${PGBINDIR}/psql" -X -h "${SOCKET_DIR}" -p "${TEST_PORT}" \
    -d "${TEST_DB}" -v ON_ERROR_STOP=1 \
    -c "BEGIN;
        LOCK TABLE lock_gate IN ACCESS EXCLUSIVE MODE;
        SELECT pg_sleep(120);" \
    >"${DATA_DIR}/gate.out" 2>&1 &
GATE_PID=$!
wait_for_true "
    SELECT EXISTS (
        SELECT 1
        FROM pg_catalog.pg_locks AS lock
        JOIN pg_catalog.pg_stat_activity AS activity USING (pid)
        WHERE activity.application_name = 'vacuum-full-lock-gate'
          AND lock.relation = 'lock_gate'::regclass
          AND lock.mode = 'AccessExclusiveLock'
          AND lock.granted)" "gate lock"

PGAPPNAME=vacuum-full-lock-probe \
    "${PGBINDIR}/psql" -X -h "${SOCKET_DIR}" -p "${TEST_PORT}" \
    -U vacuum_lock_user -d "${TEST_DB}" -v ON_ERROR_STOP=1 \
    -c "VACUUM (FULL) lock_parent, lock_parent_idx, lock_gate;" \
    >"${DATA_DIR}/vacuum.out" 2>&1 &
VACUUM_PID=$!
wait_for_true "
    SELECT EXISTS (
        SELECT 1
        FROM pg_catalog.pg_locks AS lock
        JOIN pg_catalog.pg_stat_activity AS activity USING (pid)
        WHERE activity.application_name = 'vacuum-full-lock-probe'
          AND lock.relation = 'lock_gate'::regclass
          AND lock.mode = 'AccessShareLock'
          AND NOT lock.granted)" "VACUUM FULL gate wait"

descendant_locks="$(psql_super -c "
    WITH descendants AS (
        SELECT inheritance.inhrelid
        FROM pg_catalog.pg_inherits AS inheritance
        WHERE inheritance.inhparent IN (
            'lock_parent'::regclass,
            'lock_parent_idx'::regclass)
    )
    SELECT pg_catalog.count(*)
    FROM pg_catalog.pg_locks AS lock
    JOIN pg_catalog.pg_stat_activity AS activity USING (pid)
    WHERE activity.application_name = 'vacuum-full-lock-probe'
      AND lock.relation IN (SELECT inhrelid FROM descendants);")"
if [ "${descendant_locks}" != "0" ]; then
    echo "VACUUM FULL locked ${descendant_locks} unauthorized child relations" \
        >&2
    exit 1
fi

strong_named_locks="$(psql_super -c "
    SELECT pg_catalog.count(*)
    FROM pg_catalog.pg_locks AS lock
    JOIN pg_catalog.pg_stat_activity AS activity USING (pid)
    WHERE activity.application_name = 'vacuum-full-lock-probe'
      AND lock.relation IN (
          'lock_parent'::regclass,
          'lock_parent_idx'::regclass)
      AND lock.mode <> 'AccessShareLock';")"
if [ "${strong_named_locks}" != "0" ]; then
    echo "VACUUM FULL took strong locks on unauthorized named relations" >&2
    exit 1
fi

echo "VACUUM FULL leaves unauthorized child relations unlocked"

psql_super -c "
    SELECT pg_catalog.pg_terminate_backend(pid)
    FROM pg_catalog.pg_stat_activity
    WHERE application_name IN (
        'vacuum-full-lock-probe',
        'vacuum-full-lock-gate');" >/dev/null
wait "${VACUUM_PID}" 2>/dev/null || true
wait "${GATE_PID}" 2>/dev/null || true
VACUUM_PID=
GATE_PID=

psql_super <<'SQL' >/dev/null
CREATE TABLE global_vacuum_unauthorized (body text);
INSERT INTO global_vacuum_unauthorized VALUES ('unauthorized');
CREATE INDEX global_vacuum_unauthorized_idx
    ON global_vacuum_unauthorized USING bm25(body)
    WITH (text_config = 'english');
CREATE TABLE global_vacuum_authorized (body text);
INSERT INTO global_vacuum_authorized VALUES ('authorized');
CREATE INDEX global_vacuum_authorized_idx
    ON global_vacuum_authorized USING bm25(body)
    WITH (text_config = 'english');
GRANT MAINTAIN ON global_vacuum_authorized TO vacuum_lock_user;
SQL
authorized_index_oid="$(psql_super -c "
    SELECT 'global_vacuum_authorized_idx'::regclass::oid;")"

PGAPPNAME=global-vacuum-lock-gate \
    "${PGBINDIR}/psql" -X -h "${SOCKET_DIR}" -p "${TEST_PORT}" \
    -d "${TEST_DB}" -v ON_ERROR_STOP=1 \
    -c "BEGIN;
        REINDEX INDEX global_vacuum_authorized_idx;
        SELECT pg_catalog.pg_sleep(120);" \
    >"${DATA_DIR}/global-gate.out" 2>&1 &
GATE_PID=$!
wait_for_true "
    SELECT EXISTS (
        SELECT 1
        FROM pg_catalog.pg_locks AS lock
        JOIN pg_catalog.pg_stat_activity AS activity USING (pid)
        WHERE activity.application_name = 'global-vacuum-lock-gate'
          AND lock.relation = ${authorized_index_oid}
          AND lock.mode = 'AccessExclusiveLock'
          AND lock.granted)" "global VACUUM index gate"

PGAPPNAME=global-vacuum-lock-probe \
    "${PGBINDIR}/psql" -X -h "${SOCKET_DIR}" -p "${TEST_PORT}" \
    -U vacuum_lock_user -d "${TEST_DB}" -v ON_ERROR_STOP=1 \
    -c "VACUUM (FULL, SKIP_LOCKED);" \
    >"${DATA_DIR}/global-vacuum.out" 2>&1 &
VACUUM_PID=$!
wait_for_true "
    SELECT EXISTS (
        SELECT 1
        FROM pg_catalog.pg_locks AS lock
        JOIN pg_catalog.pg_stat_activity AS activity USING (pid)
        WHERE activity.application_name = 'global-vacuum-lock-probe'
          AND lock.relation = ${authorized_index_oid}
          AND lock.mode = 'AccessShareLock'
          AND NOT lock.granted)" "database-wide VACUUM index wait"

unauthorized_locks="$(psql_super -c "
    SELECT pg_catalog.count(*)
    FROM pg_catalog.pg_locks AS lock
    JOIN pg_catalog.pg_stat_activity AS activity USING (pid)
    WHERE activity.application_name = 'global-vacuum-lock-probe'
      AND lock.relation = 'global_vacuum_unauthorized'::regclass;")"
if [ "${unauthorized_locks}" != "0" ]; then
    echo "Database-wide VACUUM FULL locked an unauthorized BM25 heap" >&2
    exit 1
fi

echo "Database-wide VACUUM FULL leaves unauthorized BM25 heaps unlocked"
