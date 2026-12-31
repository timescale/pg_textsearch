#!/usr/bin/env bash
#
# Build PostgreSQL with Valgrind memory-context annotations
# (USE_VALGRIND), so memcheck tracks palloc chunks individually.
#
# Usage: build-postgres-valgrind.sh VERSION SOURCE_DIR PREFIX

set -euo pipefail

version=${1:?PostgreSQL version is required}
source_dir=${2:?source directory is required}
prefix=${3:?installation prefix is required}

mkdir -p -- "${source_dir}"
CDPATH= cd -- "${source_dir}"
existing=$(find . -mindepth 1 -maxdepth 1 -print -quit)
if [[ -n "${existing}" ]]; then
	echo "error: source directory must be empty: ${source_dir}" >&2
	exit 1
fi

curl -fsSL \
	"https://ftp.postgresql.org/pub/source/v${version}/postgresql-${version}.tar.bz2" |
	tar -xj --strip-components=1

CFLAGS="-Og -g -fno-omit-frame-pointer" \
	CPPFLAGS="-DUSE_VALGRIND" \
	./configure \
	"--prefix=${prefix}" \
	--enable-debug \
	--enable-cassert \
	--enable-injection-points \
	--with-openssl \
	--without-readline \
	--without-zlib \
	--without-libxml \
	--without-icu

make -j"$(nproc)"
make -C src/test/modules/injection_points -j"$(nproc)"
make -C contrib/dblink -j"$(nproc)"
make -C contrib/pg_walinspect -j"$(nproc)"

make install
make -C src/test/modules/injection_points install
make -C contrib/dblink install
make -C contrib/pg_walinspect install

# valgrind.supp is not installed by "make install".
sharedir=$("${prefix}/bin/pg_config" --sharedir)
install -m 0644 src/tools/valgrind.supp "${sharedir}/valgrind.supp"
