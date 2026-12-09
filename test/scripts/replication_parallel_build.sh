#!/bin/bash
#
# replication_parallel_build.sh — parallel CREATE INDEX replication
# test for issue #342.
#
# PR #343 fixed three WAL-silent paths. The
# tp_write_segment_from_build_ctx (serial build) and
# write_page_index_internal (spill / merge) paths are exercised by
# replication_issue_342.sh and replication_correctness.sh at small
# data scales. The parallel-build leader path
# (src/access/build_parallel.c, write_merged_segment_to_sink + new
# FULL_IMAGE pass) only runs for tables of >= TP_MIN_PARALLEL_TUPLES
# (100K) rows when max_parallel_maintenance_workers > 0.
#
# This test inserts 150K rows on the primary, runs parallel CREATE
# INDEX, waits for the standby to catch up, and asserts the standby
# returns the same row count as the primary.
#
# On the un-fixed code path, the standby would either ERROR with
# "could not read blocks" / "invalid page index" or return 0 results
# from the un-WAL-logged merged segment.

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PRIMARY_PORT=55456
STANDBY_PORT=55457
TEST_DB=replication_parallel_build
PRIMARY_DIR="${SCRIPT_DIR}/../tmp_repl_pbuild_primary"
STANDBY_DIR="${SCRIPT_DIR}/../tmp_repl_pbuild_standby"

# shellcheck source=replication_lib.sh
source "${SCRIPT_DIR}/replication_lib.sh"
# shellcheck source=mf_lib.sh
source "${SCRIPT_DIR}/mf_lib.sh"
MF_IDX=pbuild_mf_idx
MF_TABLE=pbuild_docs
MF_COL=content
MF_LABEL="parallel multi-field build:"
MF_SIDE_A=primary
MF_SIDE_B=standby

trap repl_cleanup EXIT
# Separate signal traps: see replication_lib.sh
repl_trap_signals

# Count matching docs without the LIMIT 100 cap that search_count
# uses (we have 150K rows).
search_count_full() {
    local port=$1
    local table=$2
    local column=$3
    local query=$4
    local index=$5
    local limit=${6:-200000}
    psql -p "${port}" -d "${TEST_DB}" -tA -c "
        SELECT count(*) FROM (
            SELECT id FROM ${table}
            ORDER BY ${column} <@> to_bm25query('${query}',
                '${index}')
            LIMIT ${limit}
        ) t;" 2>/dev/null
}

expect_count() {
    local label=$1
    local got=$2
    local expected=$3
    if [[ "${got}" == *ERROR* ]] || \
       [[ "${got}" == *"invalid page"* ]] || \
       [[ "${got}" == *"invalid segment"* ]] || \
       [[ "${got}" == *"could not read blocks"* ]] || \
       ! [[ "${got}" =~ ^[0-9]+$ ]] || \
       [ "${got}" != "${expected}" ]; then
        error "${label} BUG (expected via #343): standby returned \
'${got}', expected '${expected}'"
    fi
}

primary_log_lines() {
    if [ ! -f "${PRIMARY_DIR}/log/postgres.log" ]; then
        error "the primary has no log file; the parallel-worker \
assertion cannot be scoped to a single build"
    fi
    wc -l < "${PRIMARY_DIR}/log/postgres.log"
}

# The primary's log accumulates one "parallel index build: launched N"
# line per build, so an assertion that greps the whole file can be
# satisfied by an EARLIER build's line. Callers record the line count
# immediately before their CREATE INDEX and pass it here, so only
# output appended by that build is inspected, and the count in that
# new message must itself be positive.
expect_parallel_workers() {
    local label=$1
    local log_offset=$2
    local launched workers
    launched=$(tail -n "+$((log_offset + 1))" \
            "${PRIMARY_DIR}/log/postgres.log" 2>/dev/null |
        grep -oE "parallel index build: launched [0-9]+" | tail -1)
    if [ -z "${launched}" ]; then
        error "${label}: the primary logged no parallel index build \
after this CREATE INDEX, so the serial path ran instead. Check \
max_parallel_maintenance_workers and reltuples on pbuild_docs."
    fi
    workers=${launched##* }
    if ! [[ "${workers}" =~ ^[0-9]+$ ]] || [ "${workers}" -le 0 ]; then
        error "${label}: the primary launched ${workers} parallel \
workers; this test is not exercising build_parallel.c"
    fi
    log "  ${label}: ${launched}"
}

# -------------------------------------------------------------------
# Test: parallel CREATE INDEX with standby streaming.
#
# Reproduces the parallel-build leg of issue #342. >=100K rows
# triggers parallel CREATE INDEX (TP_MIN_PARALLEL_TUPLES). The leader
# merges N worker segments via write_merged_segment_to_sink; before
# PR #343 the merged data pages reached disk on the primary but
# never made it into WAL.
# -------------------------------------------------------------------
test_parallel_create_index_with_standby() {
    log "=== parallel CREATE INDEX with standby streaming ==="

    primary_sql "
        DROP TABLE IF EXISTS pbuild_docs CASCADE;
        CREATE TABLE pbuild_docs (
            id SERIAL PRIMARY KEY,
            content TEXT NOT NULL,
            subject TEXT
        );
        INSERT INTO pbuild_docs (content, subject)
            SELECT 'document ' || i || ' alpha bravo charlie '
                || repeat(md5(i::text), 4),
                   CASE WHEN i % 3 = 0 THEN NULL
                        ELSE 'subject delta ' || (i % 11) END
            FROM generate_series(1, 150000) i;
        ANALYZE pbuild_docs;
    " >/dev/null

    # Force parallel build. pg_textsearch's heuristic is gated on
    # reltuples >= TP_MIN_PARALLEL_TUPLES (100K) and on the planner
    # assigning workers via plan_create_index_workers. ANALYZE above
    # ensures reltuples reflects reality; min_parallel_table_scan_size
    # = 0 keeps the planner from declining parallelism for the small
    # heap.
    local log_offset
    log_offset=$(primary_log_lines)
    primary_sql "
        SET max_parallel_maintenance_workers = 4;
        SET maintenance_work_mem = '256MB';
        SET min_parallel_table_scan_size = 0;
        CREATE INDEX pbuild_idx ON pbuild_docs
            USING bm25(content)
            WITH (text_config='english');
    " >/dev/null

    # Sanity: the index build must have launched parallel workers,
    # otherwise we are testing the serial path (already covered by
    # other replication tests) and not the build_parallel.c fix.
    # pg_textsearch emits a NOTICE "parallel index build: launched
    # N of M requested workers" when tp_build_parallel runs; the
    # NOTICE goes to the server log at log_min_messages = notice.
    expect_parallel_workers "single-field parallel build" "${log_offset}"

    wait_for_standby_catchup 30

    local primary_count
    primary_count=$(search_count_full "${PRIMARY_PORT}" \
        pbuild_docs content "alpha" pbuild_idx 200000)
    log "  primary count: ${primary_count}"
    if [ "${primary_count}" != "150000" ]; then
        error "parallel build: primary returned \
${primary_count}/150000 — test setup is broken"
    fi

    local standby_count
    standby_count=$(search_count_full "${STANDBY_PORT}" \
        pbuild_docs content "alpha" pbuild_idx 200000)
    log "  standby count: ${standby_count} (expect 150000)"
    expect_count "parallel-build" "${standby_count}" "150000"
    log "parallel CREATE INDEX replication PASSED"
}

# -------------------------------------------------------------------
# Test: parallel CREATE INDEX of a MULTI-FIELD index with standby
# streaming.
#
# The parallel leader writes the merged segment through
# write_merged_segment_to_sink. For a multi-field index that segment
# also carries the v6 per-field statistics section and one field-major
# fieldnorm matrix, and the leader publishes per-field metapage
# statistics alongside the segment link. A count-only assertion cannot
# tell a correctly replayed field-major matrix from a transposed one,
# so the standby is compared by field descriptors, per-field
# statistics, and field-scoped ranking (identity, order and score).
#
# The same 150K heap is reused, so this costs one extra build rather
# than a second bulk load.
# -------------------------------------------------------------------
test_parallel_multi_field_with_standby() {
    log "=== parallel multi-field CREATE INDEX with standby ==="

    # Two bm25 indexes whose first key is the same column make the
    # planner's choice ambiguous, and to_bm25query()'s explicit index
    # binding then rejects the scan. The single-field test above has
    # already asserted on pbuild_idx, so retire it here.
    primary_sql "DROP INDEX pbuild_idx;" >/dev/null

    local log_offset
    log_offset=$(primary_log_lines)
    primary_sql "
        SET max_parallel_maintenance_workers = 4;
        SET maintenance_work_mem = '256MB';
        SET min_parallel_table_scan_size = 0;
        CREATE INDEX pbuild_mf_idx ON pbuild_docs USING bm25 (
            content text_bm25_ops (text_config='english'),
            subject text_bm25_ops (text_config='simple'));
    " >/dev/null

    # Only the output appended by THIS build is inspected, so the
    # single-field build's line above cannot satisfy the assertion.
    expect_parallel_workers "multi-field parallel build" "${log_offset}"

    wait_for_standby_catchup 60

    local p_fields s_fields p_f0 s_f0 p_f1 s_f1
    p_fields=$(mf_fields "${PRIMARY_PORT}")
    s_fields=$(mf_fields "${STANDBY_PORT}")
    p_f0=$(mf_rank "${PRIMARY_PORT}" "bm25_field(1, 'alpha')")
    s_f0=$(mf_rank "${STANDBY_PORT}" "bm25_field(1, 'alpha')")
    p_f1=$(mf_rank "${PRIMARY_PORT}" "bm25_field(2, 'delta')")
    s_f1=$(mf_rank "${STANDBY_PORT}" "bm25_field(2, 'delta')")

    log "  primary fields: ${p_fields}"
    # One key is deliberately NULL for a third of the rows, so the two
    # keys must not agree; otherwise the parity check proves nothing.
    mf_expect_fields_differ "${p_f0}" "${p_f1}"
    mf_expect_same "field descriptors and per-field statistics" \
        "${p_fields}" "${s_fields}"
    mf_expect_same "field 1 ranking" "${p_f0}" "${s_f0}"
    mf_expect_same "field 2 ranking" "${p_f1}" "${s_f1}"

    local standby_count
    standby_count=$(search_count_full "${STANDBY_PORT}" \
        pbuild_docs content "alpha" pbuild_mf_idx 200000)
    log "  standby multi-field scan count: ${standby_count}"
    expect_count "parallel-multi-field" "${standby_count}" "150000"

    log "parallel multi-field CREATE INDEX replication PASSED"
}

main() {
    log "Starting parallel-build replication test..."
    check_required_tools
    setup_primary
    setup_standby
    wait_for_standby_catchup

    test_parallel_create_index_with_standby
    test_parallel_multi_field_with_standby

    log "Parallel-build replication test PASSED — \
build_parallel.c WAL fix verified."
    exit 0
}

if [ "${BASH_SOURCE[0]}" == "${0}" ]; then
    main "$@"
fi
