#!/bin/bash
#
# Guard: a shell test whose EXIT trap tears down a temporary
# PostgreSQL instance must still report failure to its caller, and
# must still finish that teardown, when the test fails or is
# interrupted.
#
# Four properties are load-bearing for CI and for the recovery /
# replication suites:
#
#   * a cleanup that ends in a hard `exit 0` makes every assertion in
#     the script vacuous — the script can never fail;
#   * a cleanup that aborts partway leaves postmasters running on the
#     script's fixed ports and leaves data directories behind, which
#     makes the *next* run fail for an unrelated reason, and skips
#     repl_cleanup's failure-log dump;
#   * a combined `trap handler EXIT INT TERM` runs the handler with
#     `$?` still 0 on a signal, so an interrupted run reports success;
#   * a teardown step that fails must not stop the remaining teardown.
#
# All four are proved by running two real scripts under stubs.
#
# The guard runs the real scripts with stub PostgreSQL binaries on
# PATH, so no cluster is ever created: the stub `initdb` fails
# immediately, which is the cheapest reachable setup failure. Copies
# are used so the repository tree is never touched.

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

WORK="$(mktemp -d)"
trap 'chmod -R u+w "${WORK}" 2>/dev/null || true; rm -rf "${WORK}"' EXIT

mkdir -p "${WORK}/bin" "${WORK}/slowbin" "${WORK}/scripts"

# Stubs that succeed, so the scripts get as far as initdb.
for tool in pg_ctl psql pg_basebackup createdb; do
    printf '#!/bin/bash\nexit 0\n' > "${WORK}/bin/${tool}"
    printf '#!/bin/bash\nexit 0\n' > "${WORK}/slowbin/${tool}"
done
printf '#!/bin/bash\necho "initdb stub: forced failure" >&2\nexit 1\n' \
    > "${WORK}/bin/initdb"
# The signal cases need the script blocked in initdb, past its trap
# setup, when the signal arrives. This stub reports that it started,
# then waits (bounded) for run_signalled to release it. bash defers a
# trap until the foreground child returns, so the release also gates
# when the handler runs.
READY="${WORK}/initdb.ready"
RELEASE="${WORK}/initdb.release"
cat > "${WORK}/slowbin/initdb" <<EOF
#!/bin/bash
: > "${READY}"
for _ in {1..200}; do
    [ -e "${RELEASE}" ] && break
    sleep 0.05
done
exit 1
EOF
chmod +x "${WORK}"/bin/* "${WORK}"/slowbin/*

cp "${SCRIPT_DIR}/recovery.sh" \
   "${SCRIPT_DIR}/mf_lib.sh" \
   "${SCRIPT_DIR}/replication_compat.sh" \
   "${SCRIPT_DIR}/replication_lib.sh" \
   "${WORK}/scripts/"
chmod +x "${WORK}"/scripts/*.sh

FAILURES=0

fail() {
    echo "cleanup-status guard: $1" >&2
    FAILURES=$((FAILURES + 1))
}

# Run a copied script under the stubs. Sets OUTPUT and RC.
run_stubbed() {
    set +e
    OUTPUT="$(cd "${WORK}/scripts" && PATH="${WORK}/bin:${PATH}" \
        "./$1" 2>&1)"
    RC=$?
    set -e
}

# Run a copied script in the background under the slow stubs, send it
# a signal, and wait. Sets OUTPUT and RC. Job control is enabled for
# the launch because a background command started without it inherits
# SIGINT as ignored, which neither an interactive Ctrl-C nor a CI
# cancellation does.
run_signalled() {
    local script=$1
    local signal=$2
    local out="${WORK}/${script}.${signal}.out"
    rm -f "${READY}" "${RELEASE}"
    set +e
    set -m
    # exec makes $! the script itself; bash 5.1 forks rather than
    # execs the last command of a subshell's && list, so the signal
    # would otherwise reach only the wrapper subshell.
    ( cd "${WORK}/scripts" && PATH="${WORK}/slowbin:${PATH}" \
        exec "./${script}" ) > "${out}" 2>&1 &
    local pid=$!
    for _ in {1..200}; do
        [ -e "${READY}" ] && break
        sleep 0.05
    done
    if [ ! -e "${READY}" ]; then
        fail "${script} never reached initdb, so ${signal} was not tested"
    fi
    kill -"${signal}" "${pid}" 2>/dev/null
    : > "${RELEASE}"
    wait "${pid}"
    RC=$?
    set +m
    set -e
    OUTPUT="$(cat "${out}")"
}

# --- recovery.sh -----------------------------------------------------
# Setup failure must reach the caller.
run_stubbed recovery.sh
if [ "${RC}" -eq 0 ]; then
    fail "recovery.sh exited 0 after its setup failed; its EXIT trap \
masks every assertion in the script"
fi
if [ -d "${WORK}/tmp_crash_test" ]; then
    fail "recovery.sh left ${WORK}/tmp_crash_test behind"
fi

# An interrupted run must report the signal, not success, and must
# still clean up.
run_signalled recovery.sh TERM
if [ "${RC}" -ne 143 ]; then
    fail "recovery.sh reported ${RC} after SIGTERM, expected 143; a \
combined EXIT/INT/TERM trap turns an interrupted run into a pass"
fi
if ! grep -q "Cleaning up test environment" <<<"${OUTPUT}"; then
    fail "recovery.sh skipped its cleanup after SIGTERM"
fi
run_signalled recovery.sh INT
if [ "${RC}" -ne 130 ]; then
    fail "recovery.sh reported ${RC} after SIGINT, expected 130"
fi

# --- replication_compat.sh -------------------------------------------
# Setup failure must reach the caller AND the shared repl_cleanup must
# still run (it stops the primary/standby and dumps their logs).
run_stubbed replication_compat.sh
if [ "${RC}" -eq 0 ]; then
    fail "replication_compat.sh exited 0 after its setup failed"
fi
if ! grep -q "Cleaning up replication test environment" <<<"${OUTPUT}"
then
    fail "replication_compat.sh skipped repl_cleanup after a setup \
failure; primary/standby instances and their data directories leak"
fi
if [ -d "${WORK}/tmp_repl_compat_primary" ]; then
    fail "replication_compat.sh left ${WORK}/tmp_repl_compat_primary \
behind"
fi

run_signalled replication_compat.sh TERM
if [ "${RC}" -ne 143 ]; then
    fail "replication_compat.sh reported ${RC} after SIGTERM, \
expected 143"
fi
if ! grep -q "Cleaning up replication test environment" <<<"${OUTPUT}"
then
    fail "replication_compat.sh skipped repl_cleanup after SIGTERM"
fi
run_signalled replication_compat.sh INT
if [ "${RC}" -ne 130 ]; then
    fail "replication_compat.sh reported ${RC} after SIGINT, \
expected 130"
fi

# A teardown step that fails must not stop the rest of the teardown.
# compat_cleanup always tries to remove the subscriber directory; an
# unremovable entry inside it used to abort the handler under set -e
# before repl_cleanup ever ran. Root ignores directory permissions, so
# the case is only meaningful as an unprivileged user.
if [ "$(id -u)" -ne 0 ]; then
    mkdir -p "${WORK}/tmp_repl_compat_subscriber/sub"
    : > "${WORK}/tmp_repl_compat_subscriber/sub/stuck"
    chmod 555 "${WORK}/tmp_repl_compat_subscriber/sub"
    run_stubbed replication_compat.sh
    chmod 755 "${WORK}/tmp_repl_compat_subscriber/sub" 2>/dev/null || true
    rm -rf "${WORK}/tmp_repl_compat_subscriber"
    if [ "${RC}" -eq 0 ]; then
        fail "replication_compat.sh exited 0 when its teardown could \
not remove the subscriber directory"
    fi
    if ! grep -q "Cleaning up replication test environment" \
         <<<"${OUTPUT}"; then
        fail "replication_compat.sh aborted its EXIT handler on a \
failing rm -rf, so the shared repl_cleanup never ran"
    fi
fi

if [ "${FAILURES}" -ne 0 ]; then
    echo "cleanup-status guard: ${FAILURES} check(s) failed" >&2
    exit 1
fi

echo "Shell-test cleanup status propagation passed"
