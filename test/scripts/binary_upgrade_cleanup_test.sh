#!/usr/bin/env bash

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
TEST_DIR="$(mktemp -d)"
trap 'rm -rf "$TEST_DIR"' EXIT

fail()
{
	echo "binary-upgrade cleanup test failed: $*" >&2
	exit 1
}

# Stop at the build boundary, using only private installation fixtures.
pg_config()
{
	case "$1" in
		--bindir) echo "$TEST_ROOT/bin" ;;
		--sharedir) echo "$TEST_ROOT/share" ;;
		--pkglibdir) echo "$TEST_ROOT/lib" ;;
		*) return 1 ;;
	esac
}

make()
{
	mv "$WORK_DIR" "$TEST_ROOT/work"
	WORK_DIR="$TEST_ROOT/work"
	mkdir -p "$WORK_DIR/data"
	echo 12345 > "$WORK_DIR/data/postmaster.pid"
	echo replaced > "$TEST_ROOT/share/extension/pg_textsearch.control"
	echo replaced > "$TEST_ROOT/lib/pg_textsearch.so"
	echo replaced > "$TEST_ROOT/share/extension/pg_textsearch--1.6.1.sql"
	if [[ "$OUTCOME" == term ]]; then
		kill -TERM "$BASHPID"
	else
		return 7
	fi
}

pg_ctl()
{
	# Deliver additional signals while the real EXIT handler is running.
	kill -TERM "$BASHPID"
	kill -INT "$BASHPID"
	return 0
}
export -f pg_config make pg_ctl

for OUTCOME in term error; do
	export OUTCOME
	TEST_ROOT="$TEST_DIR/$OUTCOME"
	export TEST_ROOT
	mkdir -p "$TEST_ROOT"/{bin,lib,old-source,share/extension}
	printf "default_version = '1.6.1'\n" \
		> "$TEST_ROOT/old-source/pg_textsearch.control"
	printf "default_version = '1.7.0-dev'\n" > "$TEST_ROOT/control"
	echo 'current binary' > "$TEST_ROOT/library"
	echo 'original SQL' > "$TEST_ROOT/catalog"
	EXTENSION_DIR="$TEST_ROOT/share/extension"
	SQL_FILE="$EXTENSION_DIR/pg_textsearch--1.6.1.sql"
	cp "$TEST_ROOT/control" "$EXTENSION_DIR/pg_textsearch.control"
	cp "$TEST_ROOT/library" "$TEST_ROOT/lib/pg_textsearch.so"
	if [[ "$OUTCOME" == term ]]; then
		cp "$TEST_ROOT/catalog" "$SQL_FILE"
		expected_status=143
	else
		expected_status=1
	fi

	status=0
	PG_CONFIG=pg_config OUTPUT_DIR="$TEST_ROOT/output" \
		bash "$SCRIPT_DIR/binary_upgrade.sh" "$TEST_ROOT/old-source" \
		> "$TEST_ROOT/run.log" 2>&1 || status=$?
	cmp -s "$TEST_ROOT/control" "$EXTENSION_DIR/pg_textsearch.control" ||
		fail "$OUTCOME: control file was not restored"
	cmp -s "$TEST_ROOT/library" "$TEST_ROOT/lib/pg_textsearch.so" ||
		fail "$OUTCOME: binary was not restored"
	if [[ "$OUTCOME" == term ]]; then
		cmp -s "$TEST_ROOT/catalog" "$SQL_FILE" ||
			fail "$OUTCOME: SQL file was not restored"
	else
		[[ ! -e "$SQL_FILE" ]] ||
			fail "$OUTCOME: temporary SQL file was not removed"
	fi
	[[ "$status" == "$expected_status" ]] ||
		fail "$OUTCOME: expected status $expected_status, got $status"
	[[ ! -e "$TEST_ROOT/work" ]] ||
		fail "$OUTCOME: temporary work directory was not removed"
done

echo "binary-upgrade cleanup tests passed"
