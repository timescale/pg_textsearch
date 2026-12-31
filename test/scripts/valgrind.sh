#!/usr/bin/env bash
#
# Run SQL regression tests against postmasters running under Valgrind
# memcheck.  PostgreSQL must be built with -DUSE_VALGRIND (see
# .github/scripts/build-postgres-valgrind.sh) so memcheck tracks palloc
# chunks individually instead of whole memory-context blocks.
#
# Usage: test/scripts/valgrind.sh TEST [TEST...]
#
# Environment:
#   PG_CONFIG        pg_config of the Valgrind-enabled server
#   VALGRIND_JOBS    clusters to run in parallel (default: 1).  Each
#                    cluster runs "preload" first (if listed), then pulls
#                    the remaining tests from a shared queue.
#   VALGRIND_DIR     parent for run directories (default: tmp_valgrind)
#   VALGRIND_PORT    first port (default: 55434); cluster N uses PORT+N
#   VALGRIND_EXTRA   extra whitespace-separated valgrind options
#
# Exits non-zero if pg_regress fails or any process reports a memcheck
# error.  Each invocation creates a run-* directory under $VALGRIND_DIR,
# with per-process logs in sN/logs and pg_regress output in sN/out/TEST.

set -uo pipefail

if [[ $# -eq 0 ]]; then
	echo "usage: $0 TEST [TEST...]" >&2
	exit 2
fi

repo_root=$(cd "$(dirname "$0")/../.." && pwd)
pg_config=${PG_CONFIG:-pg_config}
bindir=$("${pg_config}" --bindir)
sharedir=$("${pg_config}" --sharedir)
pgxs=$("${pg_config}" --pgxs)
pg_regress="$(dirname "${pgxs}")/../../src/test/regress/pg_regress"
work=${VALGRIND_DIR:-${repo_root}/tmp_valgrind}
base_port=${VALGRIND_PORT:-55434}
jobs=${VALGRIND_JOBS:-1}

if ! command -v valgrind >/dev/null; then
	echo "error: valgrind not found in PATH" >&2
	exit 2
fi
if ! "${pg_config}" --cppflags | grep -q -- '-DUSE_VALGRIND' &&
	! grep -q '^#define USE_VALGRIND' \
		"$("${pg_config}" --includedir-server)/pg_config_manual.h"; then
	echo "error: ${pg_config} was not built with -DUSE_VALGRIND" >&2
	exit 2
fi

supp_args=(--suppressions="${repo_root}/test/valgrind.supp")
read -r -a extra_args <<<"${VALGRIND_EXTRA:-}"
if [[ -f "${sharedir}/valgrind.supp" ]]; then
	supp_args+=(--suppressions="${sharedir}/valgrind.supp")
else
	echo "warning: ${sharedir}/valgrind.supp not found;" \
		"PostgreSQL's own suppressions are not applied" >&2
fi

# next_test: atomically pop the next queued test name ("" when empty).
next_test() {
	(
		flock 9
		n=$(<"${work}/queue.next")
		echo $((n + 1)) >"${work}/queue.next"
		sed -n "$((n + 1))p" "${work}/queue"
	) 9>"${work}/queue.lock"
}

# run_regress DIR PORT OUTDIR TEST...
run_regress() {
	local dir=$1 port=$2 out=$3
	shift 3
	mkdir -p "${out}"
	(cd "${repo_root}" && "${pg_regress}" --use-existing \
		--host="${dir}" --port="${port}" --dbname=contrib_regression \
		--inputdir=test --outputdir="${out}" "$@")
}

# run_cluster DIR PORT: start a valgrind cluster in DIR, run "preload"
# if requested, then pull tests from the shared queue until it is empty.
run_cluster() {
	local dir=$1 port=$2
	local data="${dir}/data" logs="${dir}/logs"
	local wrapper="${dir}/postgres-valgrind"
	local status=0 t

	mkdir -p "${logs}"
	if ! "${bindir}/initdb" -D "${data}" --auth-local=trust \
		--encoding=UTF8 --locale=C.UTF-8 >"${dir}/initdb.log" 2>&1; then
		cat "${dir}/initdb.log"
		return 1
	fi

	cat >>"${data}/postgresql.conf" <<-EOF
		port = ${port}
		listen_addresses = ''
		unix_socket_directories = '"${dir}"'
		shared_preload_libraries = 'pg_textsearch'
		max_connections = 20
		shared_buffers = 128MB
		max_parallel_maintenance_workers = 2
		log_line_prefix = '%m [%p] '
	EOF

	# Socket-only: on some glibc builds getaddrinfo() traps under
	# valgrind while the postmaster resolves pg_hba.conf "host" lines.
	echo "local all all trust" >"${data}/pg_hba.conf"

	# pg_ctl -p names the postmaster executable; make that valgrind.
	# Forked backends and workers inherit the instrumentation.
	{
		printf '%s\n' '#!/usr/bin/env bash'
		printf 'exec valgrind'
		printf ' %q' --quiet --trace-children=yes --track-origins=yes \
			--read-var-info=yes --num-callers=40 --leak-check=no \
			--gen-suppressions=all \
			--error-markers=VALGRINDERROR-BEGIN,VALGRINDERROR-END \
			"${supp_args[@]}" "${extra_args[@]}" \
			"--log-file=${logs}/%p.log" "${bindir}/postgres"
		printf '%s\n' ' "$@"'
	} >"${wrapper}" || return 1
	chmod +x "${wrapper}" || return 1

	if ! "${bindir}/pg_ctl" start -D "${data}" -p "${wrapper}" \
		-l "${dir}/postmaster.log" -w -t 600 >/dev/null; then
		cat "${dir}/postmaster.log"
		return 1
	fi

	if ! "${bindir}/createdb" -h "${dir}" -p "${port}" \
		contrib_regression; then
		status=1
	elif ((run_preload)) &&
		! run_regress "${dir}" "${port}" "${dir}/out/preload" preload; then
		status=1
	else
		while t=$(next_test) && [[ -n "${t}" ]]; do
			run_regress "${dir}" "${port}" "${dir}/out/${t}" "${t}" ||
				status=1
		done
	fi

	"${bindir}/pg_ctl" stop -D "${data}" -m fast -w -t 600 >/dev/null ||
		status=1
	return "${status}"
}

run_preload=0
tests=()
for t in "$@"; do
	if [[ "${t}" == preload ]]; then
		run_preload=1
	else
		tests+=("${t}")
	fi
done
((jobs > ${#tests[@]} && ${#tests[@]} > 0)) && jobs=${#tests[@]}
((jobs < 1)) && jobs=1

if ! run_dir=$(mkdir -p -- "${work}" && CDPATH= cd -- "${work}" &&
	mktemp -d "${PWD}/run-XXXXXX"); then
	echo "error: cannot create run directory under ${work}" >&2
	exit 2
fi
work=${run_dir}
printf '%s\n' "${tests[@]}" >"${work}/queue" || exit 1
echo 0 >"${work}/queue.next" || exit 1
echo "Running ${#tests[@]} test(s) in ${jobs} valgrind cluster(s)" \
	"under ${work}..."

pids=()
for ((s = 0; s < jobs; s++)); do
	mkdir -p "${work}/s${s}"
	run_cluster "${work}/s${s}" $((base_port + s)) \
		>"${work}/s${s}/run.log" 2>&1 &
	pids+=($!)
done

regress_failed=0
for ((s = 0; s < jobs; s++)); do
	wait "${pids[s]}" || regress_failed=1
done

grep -hE '^(not )?ok ' "${work}"/s*/run.log
for ((s = 0; s < jobs; s++)); do
	# Surface setup failures, which produce no test lines.
	if ! grep -qE '^(not )?ok ' "${work}/s${s}/run.log"; then
		echo "--- cluster s${s}"
		cat "${work}/s${s}/run.log"
	fi
done

error_logs=$(grep -l VALGRINDERROR-BEGIN "${work}"/s*/logs/*.log \
	2>/dev/null)
if [[ -n "${error_logs}" ]]; then
	echo
	echo "Valgrind reported errors in $(echo "${error_logs}" | wc -l)" \
		"process(es):"
	while IFS= read -r f; do
		echo "==== ${f}"
		sed -n '/VALGRINDERROR-BEGIN/,/VALGRINDERROR-END/p' "${f}"
	done <<<"${error_logs}"
	exit 1
fi

if ((regress_failed)); then
	echo "pg_regress failed; see ${work}/s*/out/*/regression.diffs" >&2
	exit 1
fi

echo "No valgrind errors."
