#!/bin/bash
#
# Guard: per-key analyzers are configured through native operator-class
# options, which PostgreSQL resolves through the access method's
# amoptsprocnum support function (number 10). An installation that
# reaches 1.7.0-dev through `ALTER EXTENSION ... UPDATE` only ever runs
# the upgrade scripts, never the install script, so a support function
# registered in the install script alone leaves multi-field indexes
# unusable on every upgraded installation. The same reasoning applies
# to the weighted multi-field query surface (bm25field, bm25_field and
# bm25_query), which is checked at the end of this script.
#
# The BEHAVIOUR is proved by test/sql/opclass_options_upgrade.sql,
# which builds an operator class shaped like a 1.6.0 installation's
# (no support function 10), shows the per-key form is rejected,
# applies the upgrade statement, and then shows both the pg_amproc
# entry and a two-key index with distinct per-key analyzers.
#
# This guard covers what a regression test cannot see: that the
# statement the regression executes is the statement the upgrade
# script actually ships, uncommented, and that the executable test is
# registered so it runs at all.
#
# All matching is done on a canonical form with both SQL comment forms
# removed, so a commented-out registration cannot satisfy any check.
# canon_self_check proves that on a sample before anything uses it.
#
# Internal test scaffolds (`bm25_test_*`) are deliberately NOT required
# in the upgrade script. They are REVOKEd from PUBLIC, documented as
# unsupported, and only ever called by tests, which always run against
# a freshly created extension at default_version. Most of the
# repository's test-only C functions go further and are declared ad hoc
# inside the test SQL file itself (see `bm25_test_segment_format`,
# `bm25_test_compaction` and `bm25_test_metapage_corruption` in
# test/sql/segment_integrity.sql), then dropped again. Adding them to
# an upgrade script would put an unsupported surface under the upgrade
# contract for no user benefit.

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"
INSTALL_SQL="${REPO_ROOT}/sql/pg_textsearch--1.7.0-dev.sql"
UPGRADE_SQL="${REPO_ROOT}/sql/pg_textsearch--1.6.0--1.7.0-dev.sql"
REGRESS_SQL="${REPO_ROOT}/test/sql/opclass_options_upgrade.sql"
MAKEFILE="${REPO_ROOT}/Makefile"

WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT

FAILURES=0

fail() {
    echo "upgrade-sql guard: $1" >&2
    FAILURES=$((FAILURES + 1))
}

# Canonical form: remove SQL comments, fold to one line, collapse
# whitespace, and drop the `@extschema@.` qualification so the install
# script, the upgrade script and the regression file are comparable.
#
# Both comment forms have to go. Stripping only `--` left the guard
# satisfied by an upgrade script whose registrations were wrapped in
# `/* ... */`, which PostgreSQL would skip entirely. Block comments nest
# in PostgreSQL, so a depth counter is used rather than a regex that
# would stop at the first `*/` and expose the tail of a nested comment.
# Single-quoted strings and dollar-quoted bodies are copied through, so
# a `--` or `/*` inside them does not start a comment.
canon() {
    awk -v Q="'" '
        function dqtag(s, i) {
            if (match(substr(s, i), /^\$[A-Za-z_0-9]*\$/))
                return substr(s, i + RSTART - 1, RLENGTH)
            return ""
        }
        BEGIN { depth = 0; inq = 0; dq = "" }
        {
            out = ""
            n = length($0)
            for (i = 1; i <= n; i++) {
                c = substr($0, i, 1)
                d = substr($0, i, 2)
                if (dq != "") {
                    if (substr($0, i, length(dq)) == dq) {
                        out = out dq
                        i += length(dq) - 1
                        dq = ""
                    } else {
                        out = out c
                    }
                    continue
                }
                if (depth > 0) {
                    if (d == "/*") { depth++; i++; continue }
                    if (d == "*/") { depth--; i++; continue }
                    continue
                }
                if (inq) {
                    out = out c
                    if (c == Q) inq = 0
                    continue
                }
                if (d == "--") break
                if (d == "/*") { depth++; i++; continue }
                if (c == Q) { inq = 1; out = out c; continue }
                t = dqtag($0, i)
                if (t != "") {
                    dq = t
                    out = out t
                    i += length(t) - 1
                    continue
                }
                out = out c
            }
            print out
        }
    ' "$1" |
        tr '\n' ' ' |
        sed -e 's/@extschema@\.//g' -e 's/[[:space:]][[:space:]]*/ /g'
}

# The canonicaliser is the whole guard: if it leaks commented text, every
# check below can be satisfied by SQL PostgreSQL never executes. Prove it
# on a sample carrying each form, including a nested block comment and a
# `/*` that is really string data.
canon_self_check() {
    local sample="${WORK}/canon_sample.sql"
    cat > "${sample}" <<'SAMPLE'
-- LEAKED_LINE_COMMENT
/*
LEAKED_BLOCK_COMMENT
*/
/* outer /* LEAKED_NESTED_COMMENT */ still inside */
SELECT 'KEPT_STRING -- not a comment /* nor this */';
$$ KEPT_DOLLAR -- not a comment $$;
KEPT_PLAIN;
SAMPLE
    local got
    got="$(canon "${sample}")"
    local token
    for token in LEAKED_LINE_COMMENT LEAKED_BLOCK_COMMENT \
                 LEAKED_NESTED_COMMENT; do
        case "${got}" in
            *"${token}"*) fail "canon() leaked ${token}; commented-out \
SQL would satisfy every check below" ;;
        esac
    done
    for token in KEPT_STRING KEPT_DOLLAR KEPT_PLAIN; do
        case "${got}" in
            *"${token}"*) ;;
            *) fail "canon() dropped ${token}, which is executable SQL" ;;
        esac
    done
}

require() {
    local haystack=$1
    local needle=$2
    local where=$3
    local what=$4
    case "${haystack}" in
        *"${needle}"*) ;;
        *) fail "${what} is missing from ${where} (checked with SQL \
comments stripped, so commenting it out does not count)" ;;
    esac
}

for sql_file in "${INSTALL_SQL}" "${UPGRADE_SQL}" "${REGRESS_SQL}"; do
    if [ ! -f "${sql_file}" ]; then
        fail "missing ${sql_file}"
        echo "upgrade-sql guard: cannot continue" >&2
        exit 1
    fi
done

canon_self_check

INSTALL_CANON="$(canon "${INSTALL_SQL}")"
UPGRADE_CANON="$(canon "${UPGRADE_SQL}")"
REGRESS_CANON="$(canon "${REGRESS_SQL}")"

require "${INSTALL_CANON}" \
    "CREATE FUNCTION tp_opclass_options(internal)" \
    "the install script" "the opclass-options support function"
require "${INSTALL_CANON}" \
    "FUNCTION 10 (text) tp_opclass_options(internal)" \
    "the install script" "support function 10 for text_bm25_ops"
require "${INSTALL_CANON}" \
    "FUNCTION 10 (text[]) tp_opclass_options(internal)" \
    "the install script" "support function 10 for text_array_bm25_ops"

require "${UPGRADE_CANON}" \
    "CREATE FUNCTION tp_opclass_options(internal)" \
    "the 1.6.0 upgrade script" "the opclass-options support function"

# Both shipped families must be registered, by their real names. The
# search runs on the canonical form, so a statement that is missing,
# commented out, or names some other family fails here.
for key in "text text_bm25_ops" "text[] text_array_bm25_ops"; do
    require "${UPGRADE_CANON}" "ALTER OPERATOR FAMILY ${key#* } USING \
bm25 ADD FUNCTION 10 (${key%% *}) tp_opclass_options(internal);" \
        "the 1.6.0 upgrade script" \
        "the support-10 registration for a ${key%% *} key"
done

# The executable test must apply the shipped text statement itself, with
# only the family name changed, so it proves the shipped registration
# rather than some paraphrase that happens to work.
require "${REGRESS_CANON}" "ALTER OPERATOR FAMILY probe_upgraded_ops \
USING bm25 ADD FUNCTION 10 (text) tp_opclass_options(internal);" \
    "test/sql/opclass_options_upgrade.sql" \
    "the shipped support-10 registration, applied to the probe family"

# ... and it has to actually run.
if ! grep -qE '^REGRESS[[:space:]]*\+?=.*[[:space:]]opclass_options_upgrade([[:space:]]|$)' \
     "${MAKEFILE}"; then
    fail "opclass_options_upgrade is not in the Makefile REGRESS list, \
so the executable upgrade check never runs"
fi

# The weighted multi-field query surface is new in 1.7.0-dev: the
# bm25field composite type, its C constructor bm25_field(), and
# bm25_query(), which turns the clauses into a typed bm25query. They are public, documented surface, not
# bm25_test_* scaffolds, so an installation that reached this version
# through `ALTER EXTENSION ... UPDATE` must end up with them too;
# otherwise it has a bm25query type it cannot build a weighted value
# for, and every weighted query fails with "function does not exist".
#
# Each statement is read out of the upgrade script (so the guard cannot
# keep passing against a statement the script no longer ships), then
# required unchanged in the install script, so a fresh and an upgraded
# installation declare the same surface rather than two dialects of it.
# The executable probe in the regression file applies the same
# statements, with MODULE_PATHNAME spelled the way a plain SQL file has
# to spell it.
shipped_stmt() {
    # A missing declaration must reach the explicit check below with an
    # empty result, not abort the guard silently through `set -e`.
    grep -oE "$1[^;]*;" <<<"${UPGRADE_CANON}" | head -1 || true
}

# Offset of a literal needle inside a haystack, or -1 when absent.
offset_of() {
    local hay=$1 needle=$2 pre
    pre=${hay%%"${needle}"*}
    if [ "${#pre}" -eq "${#hay}" ]; then
        echo -1
    else
        echo "${#pre}"
    fi
}

SURFACE_WHAT=(
    "the bm25field composite type"
    "bm25_field(integer, text, anycompatible)"
    "bm25_query(text, VARIADIC bm25field[])"
)
SURFACE_PATTERN=(
    "CREATE TYPE bm25field AS \("
    "CREATE FUNCTION bm25_field\("
    "CREATE FUNCTION bm25_query\(index_name text, VARIADIC clauses bm25field\[\]\)"
)

SURFACE_STMT=()
for i in "${!SURFACE_PATTERN[@]}"; do
    stmt="$(shipped_stmt "${SURFACE_PATTERN[$i]}")"
    SURFACE_STMT+=("${stmt}")
    if [ -z "${stmt}" ]; then
        fail "the 1.6.0 upgrade script does not declare \
${SURFACE_WHAT[$i]}, so an upgraded installation cannot build a \
weighted multi-field bm25query (checked with SQL comments stripped, so \
commenting it out does not count)"
        continue
    fi
    require "${INSTALL_CANON}" "${stmt}" \
        "the install script" \
        "the upgrade script's declaration of ${SURFACE_WHAT[$i]}, which \
must match the install script exactly so a fresh and an upgraded \
installation expose one surface: ${stmt}"
    probe_stmt="${stmt//MODULE_PATHNAME/\$libdir/pg_textsearch}"
    require "${REGRESS_CANON}" "${probe_stmt}" \
        "test/sql/opclass_options_upgrade.sql" \
        "the shipped declaration of ${SURFACE_WHAT[$i]}, applied by the \
executable probe as: ${probe_stmt}"
done

# Dependency order: neither function can take or return the composite
# type before it exists. `ALTER EXTENSION ... UPDATE` runs the script
# top to bottom in one transaction, so an out-of-order declaration fails
# the whole upgrade.
for i in 1 2; do
    prev="${SURFACE_STMT[$((i - 1))]}"
    cur="${SURFACE_STMT[$i]}"
    [ -n "${prev}" ] && [ -n "${cur}" ] || continue
    if [ "$(offset_of "${UPGRADE_CANON}" "${prev}")" -ge \
         "$(offset_of "${UPGRADE_CANON}" "${cur}")" ]; then
        fail "the 1.6.0 upgrade script declares ${SURFACE_WHAT[$i]} \
before ${SURFACE_WHAT[$((i - 1))]} it depends on, so the upgrade would \
abort"
    fi
done

if [ "${FAILURES}" -ne 0 ]; then
    echo "upgrade-sql guard: ${FAILURES} check(s) failed; an upgraded \
installation would not be able to create a multi-field bm25 index" >&2
    exit 1
fi

echo "Extension upgrade SQL registration passed"
