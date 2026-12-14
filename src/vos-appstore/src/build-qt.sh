#!/bin/sh
set -eu

if [ "$#" -ne 1 ]; then
    echo "Usage: sh build-qt.sh OUTPUT_BINARY" >&2
    exit 2
fi

source_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
qt_flags=$(pkg-config --cflags --libs Qt5Widgets Qt5Network)
"${CXX:-g++}" -std=c++17 -Wall -Wextra -O2 -fPIC \
    "$source_dir/all-apps.cpp" -o "$1" $qt_flags
