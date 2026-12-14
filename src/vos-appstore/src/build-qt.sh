#!/bin/sh
set -eu

if [ "$#" -ne 1 ]; then
    echo "Usage: sh build-qt.sh OUTPUT_BINARY" >&2
    exit 2
fi

source_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
qt_flags=$(pkg-config --cflags --libs Qt5Widgets Qt5Network)
resource=$(mktemp)
trap 'rm -f -- "$resource"' EXIT
rcc -name original_ui "$source_dir/original-ui.qrc" -o "$resource"
"${CXX:-g++}" -std=c++17 -Wall -Wextra -O2 -fPIC \
    "$source_dir/all-apps.cpp" -x c++ "$resource" -x none -o "$1" $qt_flags
