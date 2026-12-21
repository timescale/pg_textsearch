#!/bin/bash
#
# mf_lib.sh — multi-field assertions shared by recovery.sh,
# replication_spill_paths.sh, replication_parallel_build.sh and
# wal_audit.sh. The sourcing script defines log and error, and:
#
#   TEST_DB    database every helper connects to
#   MF_IDX     the multi-field bm25 index under test
#   MF_TABLE   its table
#   MF_COL     its first key, which anchors the ordered scans
#   MF_LABEL   prefix for every failure message
#   MF_SIDE_A  name of the reference state in mf_expect_same
#   MF_SIDE_B  name of the state compared against it
#   MF_HOST    optional psql -h value
#
# Every helper that queries takes the port first, so one fixture can
# be read on a primary and a standby, or before and after a crash.

# Strict SQL: a rejected statement fails the caller instead of
# returning an empty result that compares equal to another empty
# result.
mf_sql() {
    psql -X -qAt -v ON_ERROR_STOP=1 ${MF_HOST:+-h "${MF_HOST}"} \
        -p "$1" -d "${TEST_DB}" -c "$2"
}

# The ranking assertions need the ordered BM25 index scan, not a
# planner fallback to a heap path plus Sort. SET LOCAL confines the
# setting to this one statement.
mf_sql_seqscan_off() {
    psql -X -qAt -v ON_ERROR_STOP=1 ${MF_HOST:+-h "${MF_HOST}"} \
        -p "$1" -d "${TEST_DB}" <<EOF
BEGIN;
SET LOCAL enable_seqscan = off;
$2;
COMMIT;
EOF
}

# bm25_spill_index() returns the new segment's root block, or NULL
# when the memtable was empty. A spill that moved nothing leaves the
# fixture memtable-only, and every later comparison would then match
# no matter what the durable path did.
mf_expect_spilled() {
    local label=$1
    local value=$2
    if ! [[ "${value}" =~ ^[0-9]+$ ]] || [ "${value}" -le 0 ]; then
        error "${MF_LABEL} ${label} reported '${value}'; expected a \
segment root block"
    fi
}

mf_levels() {
    mf_sql "$1" "SELECT bm25_level_counts('${MF_IDX}'::regclass);"
}

# Exact published-segment topology. Hard-coded on purpose: a range
# check would accept a merge or a VACUUM-triggered spill that never
# happened.
mf_expect_levels() {
    local port=$1
    local label=$2
    local expected=$3
    local actual
    actual=$(mf_levels "${port}")
    log "  levels ${label}: ${actual}"
    if [ "${actual}" != "${expected}" ]; then
        error "${MF_LABEL} level counts ${label} are '${actual}', \
expected '${expected}'"
    fi
}

# Metapage field descriptors and per-field statistics.
mf_fields() {
    mf_sql "$1" "
        SELECT coalesce(string_agg(
                   version || '/' || field_count || '/' ||
                   legacy_dense || '/' || field_id || ':' ||
                   input_type || ':' || text_config || ':' ||
                   populated_docs || ':' || total_tokens, '|'
                   ORDER BY field_id), '<none>')
        FROM bm25_test_metapage_fields('${MF_IDX}');"
}

# Fails unless the clause list $2, spliced into bm25_query(), runs as
# an ordered BM25 index scan on port $1.
mf_expect_index_scan() {
    local port=$1
    local clauses=$2
    local plan
    plan=$(mf_sql_seqscan_off "${port}" "
        EXPLAIN (COSTS OFF)
        SELECT ctid,
               ${MF_COL} <@> bm25_query('${MF_IDX}', ${clauses}) AS score
        FROM ${MF_TABLE}
        ORDER BY ${MF_COL} <@> bm25_query('${MF_IDX}', ${clauses})
        LIMIT 200")
    if ! grep -q "Index Scan using ${MF_IDX} on ${MF_TABLE}" \
            <<<"${plan}" ||
       ! grep -q "Order By:" <<<"${plan}" ||
       grep -q "Seq Scan on ${MF_TABLE}" <<<"${plan}" ||
       grep -q "Sort" <<<"${plan}"; then
        error "${MF_LABEL} ranking ${clauses} did not use a BM25 Index \
Scan on port ${port}.
${plan}"
    fi
    log "  ranking ${clauses} uses BM25 Index Scan on port ${port}"
}

# Field-scoped weighted ranking through the public query path, after
# asserting that it runs as an ordered index scan. bm25_query() names
# the index, bm25_field() carries one-based field positions and
# weights, and the ORDER BY anchors on the first key. row_number()
# OVER () captures the emitted order and the matching <@> projection
# reports that row's float8 score, so the fingerprint covers (rank,
# CTID, score) rather than a row count, folded to a digest plus a
# readable head. Callers capture this with $(...), so the plan check
# reports on stderr; on stdout its log line would land in the
# fingerprint and its failure message would never be seen.
mf_rank() {
    mf_expect_index_scan "$1" "$2" >&2
    mf_sql_seqscan_off "$1" "
        WITH ranked AS (
            SELECT row_number() OVER () AS rank, ctid, score
            FROM (
                SELECT ctid,
                       ${MF_COL} <@> bm25_query('${MF_IDX}', $2) AS score
                FROM ${MF_TABLE}
                ORDER BY ${MF_COL} <@> bm25_query('${MF_IDX}', $2)
                LIMIT 200
            ) emitted
        ), folded AS (
            SELECT count(*) AS n,
                   string_agg(rank || ':' || ctid || ':' || score,
                              ',' ORDER BY rank) AS s
            FROM ranked
        )
        SELECT CASE
                   WHEN n = 0 THEN '<none>'
                   ELSE n || ' rows md5=' || md5(s) ||
                        ' head=' || left(s, 96)
               END
        FROM folded;"
}

# The one remaining use of the internal scorer: the public weighted
# query must return exactly the exhaustive scorer's (rank, CTID,
# score) rows. The terms keep the whole match set far below the
# LIMIT; otherwise the two sides would only have to agree on a
# truncated top-K, and a tie at that boundary could differ.
mf_expect_oracle_match() {
    local port=$1
    local label=$2
    local clauses="bm25_field('title', 'flush', 2.0),"
    clauses+=" bm25_field('body', 'rewritten', 0.5)"
    local value
    mf_expect_index_scan "${port}" "${clauses}"
    value=$(mf_sql_seqscan_off "${port}" "
        WITH public_rank AS (
            SELECT row_number() OVER () AS rank,
                   ctid AS doc_ctid,
                   ROUND(score::numeric, 10) AS score
            FROM (
                SELECT ctid,
                       ${MF_COL} <@> bm25_query('${MF_IDX}', ${clauses})
                           AS score
                FROM ${MF_TABLE}
                ORDER BY ${MF_COL} <@> bm25_query('${MF_IDX}', ${clauses})
                LIMIT 200
            ) emitted
        ), oracle_rank AS (
            SELECT o.rank,
                   o.doc_ctid,
                   ROUND((-o.score)::numeric, 10) AS score
            FROM bm25_test_score_fields(
                     '${MF_IDX}', '0:2:flush;1:0.5:rewritten', 200) o
        )
        SELECT ((SELECT count(*) FROM public_rank) > 0 AND NOT EXISTS (
            (SELECT rank, doc_ctid, score FROM public_rank
             EXCEPT ALL
             SELECT rank, doc_ctid, score FROM oracle_rank)
            UNION ALL
            (SELECT rank, doc_ctid, score FROM oracle_rank
             EXCEPT ALL
             SELECT rank, doc_ctid, score FROM public_rank)))::text;")
    if [ "${value}" != "true" ]; then
        error "${MF_LABEL} the public weighted query and the \
exhaustive scorer disagree ${label} (result '${value}')"
    fi
    log "  public/oracle weighted equivalence ${label}: ${value}"
}

# Legacy v1 query surface (to_bm25query, no field clauses) over the
# same index, so the pre-v3 wire format stays covered alongside the
# weighted bm25_query() path. Identity and order, on one line.
mf_scan() {
    mf_sql "$1" "
        SELECT coalesce(string_agg(id::text, ','), '<none>')
        FROM (
            SELECT id FROM ${MF_TABLE}
            ORDER BY ${MF_COL} <@>
                to_bm25query('alpha title', '${MF_IDX}')
            LIMIT 25
        ) t;"
}

# $2 is the reference state. It must not be empty: an empty
# reference would compare equal to an equally empty result, and
# would mean the fixture is not exercising the multi-field path.
mf_expect_same() {
    local label=$1
    local a=$2
    local b=$3
    if [ -z "${a}" ] || [ "${a}" = "<none>" ]; then
        error "${MF_LABEL} ${MF_SIDE_A} produced no ${label}; the \
fixture is not exercising the multi-field path"
    fi
    if [ "${b}" != "${a}" ]; then
        error "${MF_LABEL} ${label} differs.
  ${MF_SIDE_A}: ${a}
  ${MF_SIDE_B}: ${b}"
    fi
    log "  ${label} matches"
}

# If both key ordinals ranked identically, no comparison could tell
# field-qualified postings apart.
mf_expect_fields_differ() {
    if [ "$1" = "$2" ]; then
        error "${MF_LABEL} field positions 1 and 2 produced identical \
ranked results, so the comparisons prove nothing about \
field-qualified postings"
    fi
}

# Run a test function and record, but do not propagate, its failure,
# so every test still reports. The usual `( fn ) || failures=...`
# form puts the subshell in a tested context, which disables errexit
# inside it: a failing command mid-function would be stepped over
# and later assertions could still pass. `set -e` is therefore
# re-enabled explicitly inside the subshell.
run_reported_test() {
    local name=$1
    set +e
    ( set -e; "${name}" )
    local rc=$?
    set -e
    if [ "${rc}" -ne 0 ]; then
        FAILURES="${FAILURES} ${name}"
    fi
}
