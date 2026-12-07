#!/bin/bash
set -euo pipefail

sources=$(cd "$(dirname "$0")" && pwd)
output=$(realpath "$1")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

# Give APT's download sandbox access without sharing build output with it.
chmod 0755 "$work"
install -d -o _apt -m 0755 "$work/download"
cd "$work/download"
apt-get download cpufrequtils live-tools usbmuxd

for archive in ./*.deb; do
    package=$(dpkg-deb -f "$archive" Package)
    version=$(dpkg-deb -f "$archive" Version)
    architecture=$(dpkg-deb -f "$archive" Architecture)
    case "$package=$version" in
        cpufrequtils=008-2|live-tools=1:20190831.1|usbmuxd=1.1.1-2+deb12u1) ;;
        *)
            printf 'Using Debian %s %s directly. The Bookworm fix targets an older version.\n' "$package" "$version"
            continue
            ;;
    esac

    stage="$work/$package"
    dpkg-deb --raw-extract "$archive" "$stage"
    install -m 0755 "$sources/maintainer-scripts/$package.postinst" "$stage/DEBIAN/postinst"
    # Keep newer Debian revisions eligible for normal updates.
    version="$version+~vos1"
    awk -v version="$version" '/^Version: / { $0 = "Version: " version } { print }' \
        "$stage/DEBIAN/control" > "$stage/control.new"
    mv "$stage/control.new" "$stage/DEBIAN/control"
    dpkg-deb --build "$stage" "$output/${package}_${version#*:}_${architecture}.deb"
done
