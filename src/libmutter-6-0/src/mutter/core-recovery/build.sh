#!/usr/bin/env bash
set -euo pipefail

sources=$(cd "$(dirname "$0")" && pwd)
output=$1
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

mkdir -p "$work/source"
cp -a "$sources/mutter-3.36.9/." "$work/source/"
cp -a "$sources/../graphics-source/cogl" "$work/source/cogl"
cp -a "$sources/../graphics-source/clutter" "$work/source/clutter"

target=src/libmutter-6.so.0.0.0
meson setup "$work/build" "$work/source" --prefix=/usr --libdir=lib/x86_64-linux-gnu \
    --buildtype=plain -Dc_args=-O2 -Dtests=false -Dinstalled_tests=false \
    -Dintrospection=false -Dprofiler=false
ninja -C "$work/build" -j"${VOS_JOBS:-$(nproc)}" "$target"

meson install -C "$work/build" --no-rebuild --tags vos-mutter --destdir "$work/stage"
install -D -s -m 755 "$work/stage/usr/lib/x86_64-linux-gnu/libmutter-6.so.0.0.0" "$output"
