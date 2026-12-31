#!/bin/bash
#
# Crash recovery test script for pg_textsearch
# This script simulates actual crashes and verifies recovery functionality
#

set -eu

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TEST_PORT=55435
TEST_DB=crash_recovery_test
TEST_HOST=127.0.0.1
DATA_DIR="${SCRIPT_DIR}/../tmp_crash_test"
LOGFILE="${DATA_DIR}/postgres.log"

# shellcheck source=mf_lib.sh
source "${SCRIPT_DIR}/mf_lib.sh"
MF_IDX=mf_crash_idx
MF_TABLE=mf_crash_docs
MF_COL=title
MF_LABEL="Multi-field:"
MF_SIDE_A=pre-crash
MF_SIDE_B=recovered
MF_HOST="${TEST_HOST}"

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

log() {
    echo -e "${GREEN}[$(date '+%H:%M:%S')] $1${NC}"
}

warn() {
    echo -e "${YELLOW}[$(date '+%H:%M:%S')] WARNING: $1${NC}"
}

error() {
    echo -e "${RED}[$(date '+%H:%M:%S')] ERROR: $1${NC}"
    exit 1
}

cleanup() {
    local status=$?
    log "Cleaning up test environment..."
    if [ "${status}" -ne 0 ]; then
        for logfile in "${LOGFILE}" "${DATA_DIR}/log/postgres.log"; do
            if [ -f "${logfile}" ]; then
                echo "=== ${logfile} (last 80 lines) ==="
                tail -80 "${logfile}" 2>/dev/null || true
            fi
        done
    fi
    if [ -f "${DATA_DIR}/postmaster.pid" ]; then
        pg_ctl stop -D "${DATA_DIR}" -m fast &>/dev/null ||
            pg_ctl stop -D "${DATA_DIR}" -m immediate &>/dev/null || true
    fi
    rm -rf "${DATA_DIR}"
    exit "$status"
}

# Set up cleanup trap
trap cleanup EXIT
# Separate signal traps: see replication_lib.sh
trap 'trap - INT TERM; exit 130' INT
trap 'trap - INT TERM; exit 143' TERM

setup_test_db() {
    log "Setting up temporary PostgreSQL instance..."

    # Clean up any existing test data
    rm -rf "${DATA_DIR}"
    mkdir -p "${DATA_DIR}"

    # Initialize test cluster
    initdb -D "${DATA_DIR}" --auth-local=trust --auth-host=trust >/dev/null 2>&1

    local lib_name="pg_textsearch"

    # Configure test instance
    cat >> "${DATA_DIR}/postgresql.conf" << EOF
port = ${TEST_PORT}
listen_addresses = '${TEST_HOST}'
unix_socket_directories = ''
log_statement = 'all'
shared_buffers = 128MB
max_connections = 20
log_min_messages = notice
logging_collector = on
log_filename = 'postgres.log'
shared_preload_libraries = '${lib_name}'
restart_after_crash = off
EOF

    # Start PostgreSQL
    log "Starting test PostgreSQL instance on port ${TEST_PORT}..."
    pg_ctl start -D "${DATA_DIR}" -l "${LOGFILE}" -w

    # Create test database
    createdb -h "${TEST_HOST}" -p "${TEST_PORT}" "${TEST_DB}"

    # Install extension
    psql -h "${TEST_HOST}" -p "${TEST_PORT}" -d "${TEST_DB}" \
        -c "CREATE EXTENSION pg_textsearch;" >/dev/null
}

run_sql() {
    if [ "$#" -eq 0 ]; then
        psql -h "${TEST_HOST}" -p "${TEST_PORT}" -d "${TEST_DB}" \
            2>/dev/null
    else
        psql -h "${TEST_HOST}" -p "${TEST_PORT}" -d "${TEST_DB}" \
            -c "$1" 2>/dev/null
    fi
}

# run_sql() passes its argument with -c, so a heredoc piped into it
# would be silently discarded and psql would run an empty command.
# Script blocks must use this stdin form instead, and ON_ERROR_STOP
# makes a broken fixture fail loudly instead of leaving later
# assertions to pass vacuously against missing objects.
run_sql_stdin() {
    psql -v ON_ERROR_STOP=1 -h "${TEST_HOST}" -p "${TEST_PORT}" \
        -d "${TEST_DB}"
}

# Count non-empty lines. `wc -l` reports 1 for an empty string, which
# would make an empty result set look like one matching row.
count_lines() {
    printf '%s' "$1" | grep -c . || true
}

run_sql_file() {
    psql -h "${TEST_HOST}" -p "${TEST_PORT}" -d "${TEST_DB}" \
        -f "$1" 2>/dev/null
}

# Single scalar, unaligned, no header. ON_ERROR_STOP so a broken
# query fails the script instead of returning an empty fingerprint
# that would compare equal to another empty fingerprint.
run_sql_value() {
    psql -v ON_ERROR_STOP=1 -tA -h "${TEST_HOST}" -p "${TEST_PORT}" \
        -d "${TEST_DB}" -c "$1"
}

simulate_crash() {
    log "Simulating PostgreSQL crash (SIGKILL)..."

    # Get PostgreSQL process PID
    POSTGRES_PID=$(head -1 "${DATA_DIR}/postmaster.pid")

    if [ -n "$POSTGRES_PID" ] && kill -0 "$POSTGRES_PID" 2>/dev/null; then
        # Kill PostgreSQL immediately (simulates crash)
        kill -9 "$POSTGRES_PID"

        # Wait for process to die
        sleep 2

        # Clean up PID file if it still exists
        rm -f "${DATA_DIR}/postmaster.pid"

        log "PostgreSQL crashed (PID: $POSTGRES_PID)"
    else
        error "Could not find PostgreSQL process to kill"
    fi
}

restart_postgres() {
    log "Restarting PostgreSQL after crash..."

    # Start PostgreSQL again
    pg_ctl start -D "${DATA_DIR}" -l "${LOGFILE}" -w -t 30

    # Verify connection works
    psql -h "${TEST_HOST}" -p "${TEST_PORT}" -d "${TEST_DB}" \
        -c "SELECT 1;" >/dev/null
    log "PostgreSQL restarted successfully"
}

test_crash_recovery() {
    log "Running crash recovery test..."

    # Phase 1: Set up initial data
    log "Phase 1: Creating initial test data..."
    cat << 'EOF' | run_sql_stdin
DROP TABLE IF EXISTS crash_test_docs CASCADE;
CREATE TABLE crash_test_docs (
    id SERIAL PRIMARY KEY,
    content TEXT NOT NULL,
    category VARCHAR(50)
);

INSERT INTO crash_test_docs (content, category) VALUES
('database systems and query optimization performance', 'tech'),
('full text search algorithms implementation', 'tech'),
('postgresql extension development guide', 'tech'),
('crash recovery mechanisms testing', 'tech'),
('bm25 ranking algorithm implementation details', 'tech'),
('advanced database indexing structures', 'tech'),
('search engine optimization techniques', 'tech'),
('distributed systems architecture patterns', 'tech'),
('machine learning algorithms overview', 'ai'),
('natural language processing methods', 'ai'),
('computer vision applications', 'ai'),
('deep learning neural networks', 'ai'),
('data mining and analytics', 'data'),
('big data processing frameworks', 'data'),
('real time streaming systems', 'data'),
('cloud computing infrastructure', 'cloud'),
('microservices architecture design', 'cloud'),
('container orchestration platforms', 'cloud'),
('security protocols and encryption', 'security'),
('network security best practices', 'security');

CREATE INDEX crash_idx ON crash_test_docs USING bm25(content)
  WITH (text_config='english', k1=1.2, b=0.75);
EOF

    # Verify initial search works and capture baseline results
    log "Verifying initial search functionality..."

    # Test 1: Search for 'database' - should return documents with database-related content
    INITIAL_RESULTS=$(run_sql "SELECT id, content FROM crash_test_docs ORDER BY content <@> to_bm25query('database', 'crash_idx') LIMIT 5;" | grep -E "^\s*[0-9]+\s*\|" || echo "")

    # Count results and validate
    INITIAL_COUNT=$(count_lines "$INITIAL_RESULTS")
    if [ "$INITIAL_COUNT" -eq 0 ]; then
        error "Initial search returned no results - this indicates a problem"
    fi

    log "Initial search test passed (found $INITIAL_COUNT documents)"
    log "Sample results: $(echo "$INITIAL_RESULTS" | head -2 | tr '\n' '; ')..."

    # Store expected results for comparison after recovery
    echo "$INITIAL_RESULTS" > "${DATA_DIR}/expected_results.txt"

    # Phase 2: Simulate crash during operation
    log "Phase 2: Simulating crash..."

    # Add more data that will be in WAL but not necessarily flushed
    run_sql "INSERT INTO crash_test_docs (content, category) VALUES ('crash recovery test document with database terms', 'test');" &
    INSERT_PID=$!

    # Give the insert a moment to start
    sleep 0.1

    # Crash PostgreSQL
    simulate_crash

    # Wait for insert process to complete (it will fail due to crash)
    wait $INSERT_PID 2>/dev/null || true

    # Phase 3: Recovery
    log "Phase 3: Testing recovery..."
    restart_postgres

    # Verify data consistency after crash
    log "Verifying data consistency after recovery..."

    # Test same query as before crash
    RECOVERY_RESULTS=$(run_sql "SELECT id, content FROM crash_test_docs ORDER BY content <@> to_bm25query('database', 'crash_idx') LIMIT 5;" | grep -E "^\s*[0-9]+\s*\|" || echo "")

    RECOVERY_COUNT=$(count_lines "$RECOVERY_RESULTS")
    if [ "$RECOVERY_COUNT" -eq 0 ]; then
        error "Recovery search returned no results - recovery failed!"
    fi

    # Compare results with pre-crash baseline
    if [ -f "${DATA_DIR}/expected_results.txt" ]; then
        EXPECTED_RESULTS=$(cat "${DATA_DIR}/expected_results.txt")
        if [ "$RECOVERY_RESULTS" != "$EXPECTED_RESULTS" ]; then
            warn "Search results differ after recovery:"
            warn "Expected: $(echo "$EXPECTED_RESULTS" | head -2 | tr '\n' '; ')..."
            warn "Got: $(echo "$RECOVERY_RESULTS" | head -2 | tr '\n' '; ')..."
            # Don't fail here as insert during crash might have succeeded
        else
            log "Search results match pre-crash baseline perfectly"
        fi
    fi

    log "Recovery search test passed (found $RECOVERY_COUNT documents)"

    # Test that we can still insert and search
    log "Testing post-recovery functionality..."
    run_sql "INSERT INTO crash_test_docs (content, category) VALUES ('post recovery test document with algorithms', 'test');"

    # Test search for 'algorithms' which should find multiple documents
    POST_RECOVERY_RESULTS=$(run_sql "SELECT id, content FROM crash_test_docs ORDER BY content <@> to_bm25query('algorithms', 'crash_idx') LIMIT 5;" | grep -E "^\s*[0-9]+\s*\|" || echo "")

    POST_RECOVERY_COUNT=$(count_lines "$POST_RECOVERY_RESULTS")
    if [ "$POST_RECOVERY_COUNT" -eq 0 ]; then
        error "Post-recovery search returned no results - functionality broken!"
    fi

    log "Post-recovery insert and search test passed (found $POST_RECOVERY_COUNT documents)"
    log "Sample results: $(echo "$POST_RECOVERY_RESULTS" | head -2 | tr '\n' '; ')..."

    # Test debug dump functionality after recovery - this exposes the bug
    log "Phase 4: Testing debug dump functionality after recovery..."

    # This is the critical test that should expose the recovery bug
    DEBUG_RESULT=$(run_sql "SELECT bm25_dump_index('crash_idx');" 2>&1 | head -5 || echo "FAILED: Debug dump crashed")

    if echo "$DEBUG_RESULT" | grep -q "FAILED\|ERROR\|connection.*lost"; then
        error "Debug dump failed after recovery - this exposes the recovery bug!"
    fi

    log "Debug dump test passed - recovery working correctly"

    # Test index rebuild scenario
    log "Phase 5: Testing index rebuild after crash..."

    # Drop and recreate index to test rebuild from heap
    run_sql "DROP INDEX crash_idx;"
    run_sql "CREATE INDEX crash_idx_rebuilt ON crash_test_docs USING bm25(content) WITH (text_config='english', k1=1.2, b=0.75);"

    # Test rebuild with 'systems' query to verify full functionality
    REBUILD_RESULTS=$(run_sql "SELECT id, content FROM crash_test_docs ORDER BY content <@> to_bm25query('systems', 'crash_idx_rebuilt') LIMIT 5;" | grep -E "^\s*[0-9]+\s*\|" || echo "")

    REBUILD_COUNT=$(count_lines "$REBUILD_RESULTS")
    if [ "$REBUILD_COUNT" -eq 0 ]; then
        error "Index rebuild search returned no results - rebuild failed!"
    fi

    log "Index rebuild test passed (found $REBUILD_COUNT documents)"
    log "Sample results: $(echo "$REBUILD_RESULTS" | head -2 | tr '\n' '; ')..."
}

# Cover the bootstrap path's empty-index branch: an index with no
# docs (no segments, no docid pages, metap.total_docs=0) opened on
# the first backend access after a server restart fires
# tp_rebuild_index_from_disk's empty-index branch
# (state.c). This is otherwise hard to reach from SQL because
# CREATE INDEX populates the registry — only a server restart
# (or fresh standby) leaves the registry empty and the index
# non-empty-on-disk-but-also-totally-empty.
test_empty_index_rebuild() {
    log "Running empty-index rebuild test..."

    # Phase 1: create an empty index (table has no rows).
    log "Phase 1: create empty bm25 index"
    run_sql "DROP TABLE IF EXISTS empty_rebuild_test CASCADE;" >/dev/null
    run_sql "CREATE TABLE empty_rebuild_test (id SERIAL PRIMARY KEY, content TEXT);" >/dev/null
    run_sql "CREATE INDEX empty_rebuild_idx ON empty_rebuild_test USING bm25(content) WITH (text_config='english');" >/dev/null

    # Phase 2: clean restart. Stop drops the per-backend registry;
    # the next backend's first access has to bootstrap.
    log "Phase 2: restart server"
    pg_ctl stop -D "${DATA_DIR}" -m fast >/dev/null 2>&1
    pg_ctl start -D "${DATA_DIR}" -l "${LOGFILE}" -w >/dev/null 2>&1
    psql -h "${TEST_HOST}" -p "${TEST_PORT}" -d "${TEST_DB}" \
        -c "SELECT 1;" >/dev/null

    # Phase 3: first query against the empty index — drives
    # bootstrap. Empty-index branch should leave shared state
    # registered with total_docs=0.
    log "Phase 3: first query post-restart fires bootstrap"
    local count
    count=$(psql -tA -h "${TEST_HOST}" -p "${TEST_PORT}" \
        -d "${TEST_DB}" -c "
        SELECT count(*) FROM (
            SELECT id FROM empty_rebuild_test
            ORDER BY content <@> to_bm25query('alpha', 'empty_rebuild_idx')
            LIMIT 100
        ) t;")
    if [ "${count}" != "0" ]; then
        error "Empty-index query returned '${count}', expected 0"
    fi

    # Phase 4: verify the index is functional post-bootstrap. An
    # insert should be queryable via the same backend's now-warm
    # local state.
    log "Phase 4: post-bootstrap insert + query"
    psql -h "${TEST_HOST}" -p "${TEST_PORT}" -d "${TEST_DB}" -c \
        "INSERT INTO empty_rebuild_test (content) VALUES ('alpha bravo charlie');" >/dev/null
    count=$(psql -tA -h "${TEST_HOST}" -p "${TEST_PORT}" \
        -d "${TEST_DB}" -c "
        SELECT count(*) FROM (
            SELECT id FROM empty_rebuild_test
            ORDER BY content <@> to_bm25query('alpha', 'empty_rebuild_idx')
            LIMIT 100
        ) t;")
    if [ "${count}" != "1" ]; then
        error "Post-bootstrap query returned '${count}', expected 1"
    fi

    log "Empty-index rebuild test passed"
}

# -------------------------------------------------------------------
# Multi-field durable state across a crash.
#
# A multi-field bm25 index carries per-key state a single-field index
# does not: v10 metapage field descriptors and per-field statistics,
# field-qualified dictionary keys and posting lists, and one
# field-major fieldnorm matrix per document map. None of it uses a
# custom WAL resource manager; it rides the same GenericXLog page
# mutations and full-page segment writes as everything else. The
# proof that it is durable is therefore that an identical fingerprint
# comes back after a SIGKILL.
#
# The fixture puts the index into a mixed state first: two spilled
# segments merged into one, a third unmerged segment, unspilled
# memtable rows, updated rows, and deleted rows folded into
# per-segment alive bitsets by VACUUM. Everything after the explicit
# CHECKPOINT is recoverable only by replaying WAL.
#
# Parallel multi-field builds need TP_MIN_PARALLEL_TUPLES (100K)
# rows, which this single-node harness does not load; that path is
# covered against a streaming standby by
# replication_parallel_build.sh.
# -------------------------------------------------------------------
test_multi_field_crash_recovery() {
    log "Running multi-field crash recovery test..."

    log "Phase 1: build a mixed multi-field index state"
    cat << 'EOF' | run_sql_stdin
DROP TABLE IF EXISTS mf_crash_docs CASCADE;
CREATE TABLE mf_crash_docs (
    id serial PRIMARY KEY,
    title text,
    body text
);

CREATE INDEX mf_crash_idx ON mf_crash_docs USING bm25 (
    title text_bm25_ops (text_config = 'english'),
    body  text_bm25_ops (text_config = 'simple')
) WITH (text_config = 'english', compaction = 'manual');
EOF

    # Each stage asserts its spill result and the resulting published
    # topology. Without this a fixture whose spills silently did
    # nothing would stay memtable-only, and every comparison below
    # would still match across the crash.
    local spill1 spill2 spill3
    run_sql_value "
        INSERT INTO mf_crash_docs (title, body)
            SELECT 'alpha title ' || g, 'bravo body ' || (g % 7)
            FROM generate_series(1, 200) g;" >/dev/null
    spill1=$(run_sql_value "SELECT bm25_spill_index('mf_crash_idx');")
    mf_expect_spilled "first spill" "${spill1}"
    mf_expect_levels "${TEST_PORT}" "after first spill" "{1,0,0,0,0,0,0,0}"

    # Field 1 left NULL, so the two keys keep different
    # populated-document counts and different posting lists.
    run_sql_value "
        INSERT INTO mf_crash_docs (title, body)
            SELECT 'alpha edge ' || g, NULL
            FROM generate_series(201, 320) g;" >/dev/null
    spill2=$(run_sql_value "SELECT bm25_spill_index('mf_crash_idx');")
    mf_expect_spilled "second spill" "${spill2}"
    mf_expect_levels "${TEST_PORT}" "after second spill" "{2,0,0,0,0,0,0,0}"

    # Merge both into one segment: exercises the compaction path's
    # per-field statistics maintenance and field-major norm repacking.
    run_sql_value "SELECT bm25_force_merge('mf_crash_idx');" >/dev/null
    mf_expect_levels "${TEST_PORT}" "after force merge" "{1,0,0,0,0,0,0,0}"

    run_sql_value "
        INSERT INTO mf_crash_docs (title, body)
            SELECT 'alpha tail ' || g, 'bravo tail ' || (g % 5)
            FROM generate_series(321, 400) g;" >/dev/null
    spill3=$(run_sql_value "SELECT bm25_spill_index('mf_crash_idx');")
    mf_expect_spilled "third spill" "${spill3}"
    mf_expect_levels "${TEST_PORT}" "after third spill" "{2,0,0,0,0,0,0,0}"

    log "  spill roots: ${spill1}, ${spill2}, ${spill3}"
    run_sql_value "CHECKPOINT;" >/dev/null

    log "Phase 2: post-checkpoint DML, VACUUM, and unspilled rows"
    cat << 'EOF' | run_sql_stdin
INSERT INTO mf_crash_docs (title, body)
    SELECT 'alpha fresh ' || g, 'bravo fresh ' || (g % 3)
    FROM generate_series(401, 460) g;

UPDATE mf_crash_docs SET body = 'bravo rewritten ' || id
    WHERE id BETWEEN 10 AND 29;

DELETE FROM mf_crash_docs WHERE id BETWEEN 100 AND 119;
VACUUM mf_crash_docs;

-- Lazy VACUUM does not assign a transaction ID, so PostgreSQL
-- commits it asynchronously and never flushes the WAL its index
-- cleanup wrote. A crash right after VACUUM therefore legitimately
-- rewinds the index to its pre-VACUUM shape -- alive bits unset and
-- the VACUUM-triggered spill undone -- which is safe because dead
-- entries are filtered at the heap. This insert assigns an XID, so
-- its synchronous commit flushes every earlier record too and the
-- pre-crash state below is the one recovery must reproduce.
INSERT INTO mf_crash_docs (title, body)
    VALUES ('alpha flush', 'bravo flush');
EOF

    # VACUUM's bulkdelete phase spills the dirty memtable, so the
    # published topology must have grown again.
    mf_expect_levels "${TEST_PORT}" "after VACUUM" "{3,0,0,0,0,0,0,0}"

    local mix="bm25_field('title', 'alpha', 2.0), bm25_field('body', 'bravo', 0.5)"
    local fields_before parked_before f0_before f1_before
    local mixed_before scan_before levels_before
    levels_before=$(mf_levels "${TEST_PORT}")
    fields_before=$(mf_fields "${TEST_PORT}")
    parked_before=$(run_sql_value \
        "SELECT bm25_pending_free_pages('mf_crash_idx');")
    f0_before=$(mf_rank "${TEST_PORT}" "bm25_field('title', 'alpha')")
    f1_before=$(mf_rank "${TEST_PORT}" "bm25_field('body', 'bravo')")
    mixed_before=$(mf_rank "${TEST_PORT}" "${mix}")
    scan_before=$(mf_scan "${TEST_PORT}")
    mf_expect_oracle_match "${TEST_PORT}" "before the crash"
    mf_expect_fields_differ "${f0_before}" "${f1_before}"

    log "  fields: ${fields_before}"
    log "  parked pages: ${parked_before}"

    simulate_crash
    restart_postgres

    local fields_after parked_after f0_after f1_after
    local mixed_after scan_after levels_after
    levels_after=$(mf_levels "${TEST_PORT}")
    fields_after=$(mf_fields "${TEST_PORT}")
    parked_after=$(run_sql_value \
        "SELECT bm25_pending_free_pages('mf_crash_idx');")
    f0_after=$(mf_rank "${TEST_PORT}" "bm25_field('title', 'alpha')")
    f1_after=$(mf_rank "${TEST_PORT}" "bm25_field('body', 'bravo')")
    mixed_after=$(mf_rank "${TEST_PORT}" "${mix}")
    scan_after=$(mf_scan "${TEST_PORT}")
    mf_expect_oracle_match "${TEST_PORT}" "after recovery"

    # Each pre-crash value must be non-empty, so an empty fingerprint
    # cannot compare equal after the crash no matter what recovery
    # did.
    mf_expect_same "published segment topology" \
        "${levels_before}" "${levels_after}"
    mf_expect_same "field descriptors and per-field statistics" \
        "${fields_before}" "${fields_after}"
    mf_expect_same "deferred-reclaim page count" \
        "${parked_before}" "${parked_after}"
    mf_expect_same "field 1 ranking" "${f0_before}" "${f0_after}"
    mf_expect_same "field 2 ranking" "${f1_before}" "${f1_after}"
    mf_expect_same "weighted two-field ranking" \
        "${mixed_before}" "${mixed_after}"
    mf_expect_same "ordered index scan" "${scan_before}" "${scan_after}"

    # The diagnostic view of the same durable state must survive too.
    local summary
    summary=$(run_sql_value \
        "SELECT bm25_summarize_index('mf_crash_idx');")
    if ! grep -q "count: 2" <<<"${summary}" ||
       ! grep -q "statistics: per_field" <<<"${summary}"; then
        error "Multi-field: bm25_summarize_index() lost the field \
section after recovery:
${summary}"
    fi
    if ! grep -q "field 1: type=text analyzer=simple" <<<"${summary}"
    then
        error "Multi-field: per-key analyzer metadata did not survive \
recovery:
${summary}"
    fi

    # Post-recovery writes must still land in the right field.
    run_sql_value "INSERT INTO mf_crash_docs (title, body)
             VALUES ('alpha postcrash', 'bravo postcrash');" >/dev/null
    local f1_reinsert
    f1_reinsert=$(mf_rank "${TEST_PORT}" \
        "bm25_field('body', 'postcrash')")
    if [ "${f1_reinsert}" = "<none>" ] || [ -z "${f1_reinsert}" ]; then
        error "Multi-field: a post-recovery insert is not searchable \
through field 2"
    fi

    log "Multi-field crash recovery test passed"
}

main() {
    log "Starting pg_textsearch crash recovery test..."

    # Check if we have necessary tools
    command -v pg_ctl >/dev/null 2>&1 || error "pg_ctl not found in PATH"
    command -v psql >/dev/null 2>&1 || error "psql not found in PATH"
    command -v createdb >/dev/null 2>&1 || error "createdb not found in PATH"
    command -v initdb >/dev/null 2>&1 || error "initdb not found in PATH"

    # Run the test
    setup_test_db
    test_empty_index_rebuild
    test_crash_recovery
    test_multi_field_crash_recovery

    log "✅ All crash recovery tests passed!"
    exit 0
}

# Only run main if script is executed directly
if [ "${BASH_SOURCE[0]}" == "${0}" ]; then
    main "$@"
fi
