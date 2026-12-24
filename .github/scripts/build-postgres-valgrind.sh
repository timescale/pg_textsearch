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

rm -rf "${source_dir}"
mkdir -p "${source_dir}"

curl -fsSL \
	"https://ftp.postgresql.org/pub/source/v${version}/postgresql-${version}.tar.bz2" |
	tar -xj -C "${source_dir}" --strip-components=1

cd "${source_dir}"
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

# valgrind.supp is not installed by "make install"; keep a copy next to
# the binaries so test runs can find it from pg_config alone.
install -m 0644 src/tools/valgrind.supp "${prefix}/share/valgrind.supp"
