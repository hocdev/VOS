#!/usr/bin/env bash
set -euo pipefail

sources="$(cd "$(dirname "$0")" && pwd)"
libdir=$1
source="$sources/graphics-source"
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

cogl=cogl/cogl/libmutter-cogl-6.so.0.0.0
clutter=clutter/clutter/libmutter-clutter-6.so.0.0.0
meson setup "$work/build" "$source" --prefix=/usr --libdir=lib/x86_64-linux-gnu \
    --buildtype=plain '-Dc_args=-O2 -fstack-protector-strong -D_FORTIFY_SOURCE=2'
ninja -C "$work/build" -j"${VOS_JOBS:-$(nproc)}" "$cogl" "$clutter"
meson install -C "$work/build" --no-rebuild --tags vos-graphics --destdir "$work/stage"
for library in "$cogl" "$clutter"; do
    install -D -s -m 755 "$work/stage/usr/lib/x86_64-linux-gnu/mutter-6/${library##*/}" "$libdir/${library##*/}"
done
bash "$sources/../cogl-addons/build.sh" "$libdir" "$source/cogl" "$work/build/cogl"
bash "$sources/core-recovery/build.sh" "$libdir/../libmutter-6.so.0.0.0"
