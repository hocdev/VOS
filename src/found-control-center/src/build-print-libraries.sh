#!/bin/bash
set -euo pipefail

work=$1
prefix="$work/prefix"
mkdir -p "$work"
cd "$work"

sources=$(cd "$(dirname "$0")/printing" && pwd)
cp -a "$sources/libcupsfilters-2.0.0" "$sources/libppd-2.1.1" .

# Git checkout timestamps can trigger Automake's regeneration rules.
# Both snapshots ship generated files. Refresh them in dependency order.
for source in libcupsfilters-2.0.0 libppd-2.1.1; do
    touch "$source/aclocal.m4"
    touch "$source/configure" "$source/config.h.in" "$source/Makefile.in"
done

# Bookworm ships libcupsfilters 1.x. Link the newer printing libraries
# into Found Control Center so legacy PPD handling does not change other apps.
(
    cd libcupsfilters-2.0.0
    sh ./configure --prefix="$prefix" --disable-mutool --disable-shared --enable-static \
        CFLAGS=-fPIC CXXFLAGS=-fPIC
    make -j4
    make install CUPS_DATADIR="$prefix/share/cups"
)
(
    cd libppd-2.1.1
    export PKG_CONFIG_PATH="$prefix/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
    sh ./configure --prefix="$prefix" --disable-mutool --disable-shared --enable-static \
        CPPFLAGS="-I$prefix/include" CFLAGS=-fPIC CXXFLAGS=-fPIC
    make -j4
    make install
)
