#!/usr/bin/env bash

set -euo pipefail

repo_root=$(cd "$(dirname "$0")/../.." && pwd)
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT

fail() {
	echo "Valgrind directory test failed: $*" >&2
	exit 1
}

pg_config() {
	case "$1" in
		--bindir) echo "${scratch}/unused/bin" ;;
		--sharedir) echo "${scratch}/unused/share" ;;
		--pgxs) echo "${scratch}/unused/pgxs.mk" ;;
		--cppflags) echo '-DUSE_VALGRIND' ;;
		*) return 1 ;;
	esac
}

valgrind() { return 1; }

refuse_rm() {
	echo "unexpected rm: $*" >&2
	return 1
}

check_run_dirs() (
	rm() { refuse_rm "$@"; }
	export -f pg_config valgrind rm refuse_rm
	export scratch PG_CONFIG=pg_config VALGRIND_JOBS=1
	export VALGRIND_DIR="${scratch}/runs with spaces"
	mkdir -p "${VALGRIND_DIR}"
	echo keep >"${VALGRIND_DIR}/unrelated"
	for run in 1 2; do
		if bash "${repo_root}/test/scripts/valgrind.sh" preload \
			>"${scratch}/run-${run}.log" 2>&1; then
			fail "run unexpectedly succeeded without PostgreSQL"
		fi
		grep -q 'unused/bin/initdb' "${scratch}/run-${run}.log" ||
			fail "run did not reach PostgreSQL startup"
	done
	test "$(cat "${VALGRIND_DIR}/unrelated")" = keep ||
		fail "an existing file in VALGRIND_DIR was changed"
	shopt -s nullglob
	local -a queues=("${VALGRIND_DIR}"/run-*/queue)
	[[ "${#queues[@]}" -eq 2 ]] ||
		fail "two runs did not initialize separate queues"
)

check_build_dirs() (
	rm() { refuse_rm "$@"; }
	curl() { printf 'fixture archive'; }
	tar() {
		cat >/dev/null
		mkdir -p src/tools
		printf '#!/usr/bin/env bash\nexit 0\n' >configure
		chmod +x configure
		echo fixture >src/tools/valgrind.supp
	}
	make() { :; }
	export -f rm refuse_rm curl tar make
	export fixture_share="${scratch}/install/share/postgresql"
	local build="${repo_root}/.github/scripts/build-postgres-valgrind.sh"
	local source="${scratch}/source" prefix="${scratch}/install"

	mkdir -p "${source}" "${prefix}/bin" "${fixture_share}"
	echo keep >"${source}/unrelated"
	if bash "${build}" 18.4 "${source}" "${prefix}" \
		>"${scratch}/nonempty.log" 2>&1; then
		fail "nonempty source directory was accepted"
	fi
	test "$(cat "${source}/unrelated")" = keep ||
		fail "an existing file in SOURCE_DIR was changed"
	grep -q 'must be empty' "${scratch}/nonempty.log" ||
		fail "nonempty source directory was not rejected explicitly"

	cat >"${prefix}/bin/pg_config" <<'EOF'
#!/usr/bin/env bash
[[ "$1" == --sharedir ]] || exit 1
printf '%s\n' "${fixture_share}"
EOF
	chmod +x "${prefix}/bin/pg_config"
	bash "${build}" 18.4 "${scratch}/empty-source" "${prefix}" ||
		fail "build failed for an empty source directory"
	test "$(cat "${fixture_share}/valgrind.supp")" = fixture ||
		fail "suppressions were not installed in pg_config --sharedir"
)

status=0
check_run_dirs || status=1
check_build_dirs || status=1
[[ "${status}" -eq 0 ]] || exit "${status}"
echo "Valgrind directory tests passed"
