#!/usr/bin/env bash
set -euo pipefail

source_dir=$(cd "$(dirname "$0")" && pwd)
libdir=$(realpath -m "$1")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

mkdir -p "$work/build/bin" "$work/build/lib"

cd "$work/build"
flags='-O2 -g0 -fstack-protector-strong -D_FORTIFY_SOURCE=2'
CFLAGS="$flags" CXXFLAGS="$flags -Wno-stringop-overflow -Wno-return-local-addr" \
    CPPFLAGS='-DU_TIMEZONE_FILES_DIR=/usr/share/zoneinfo-icu/44/le/' \
    sh "$source_dir/icu-source/source/configure" --prefix=/usr --libdir=/usr/lib/x86_64-linux-gnu \
    --disable-static --disable-tests --disable-samples

# Link against the data stub. The package uses the full libicudata built separately.
jobs="${VOS_JOBS:-$(nproc)}"
make -j"$jobs" -C stubdata
make -j"$jobs" -C common
make -j"$jobs" -C i18n
for library in libicuuc.so.67.1 libicui18n.so.67.1; do
    install -D -s -m 755 "lib/$library" "$libdir/$library"
done
