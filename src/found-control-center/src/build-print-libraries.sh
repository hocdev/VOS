#!/bin/bash
set -euo pipefail

work=$1
prefix="$work/prefix"
mkdir -p "$work"
cd "$work"

sources=$(cd "$(dirname "$0")/printing" && pwd)
cp -a "$sources/libcupsfilters-2.0.0" "$sources/libppd-2.1.1" .

# Bookworm ships libcupsfilters 1.x. Link the newer printing libraries
# into Found Control Center so legacy PPD handling does not change other apps.
(
    cd libcupsfilters-2.0.0
    autoreconf -fi
    sh ./configure --prefix="$prefix" --disable-mutool --disable-shared --enable-static \
        CFLAGS=-fPIC CXXFLAGS=-fPIC
    make -j"${VOS_JOBS:-$(nproc)}"
    make install CUPS_DATADIR="$prefix/share/cups"
)
(
    cd libppd-2.1.1
    autoreconf -fi
    export PKG_CONFIG_PATH="$prefix/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
    sh ./configure --prefix="$prefix" --disable-mutool --disable-shared --enable-static \
        CPPFLAGS="-I$prefix/include" CFLAGS=-fPIC CXXFLAGS=-fPIC
    make -j"${VOS_JOBS:-$(nproc)}"
    make install
)
