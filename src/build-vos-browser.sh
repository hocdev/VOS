#!/usr/bin/env bash
set -euo pipefail

sources=$(cd "$(dirname "$0")" && pwd)
pkg_src="$sources/vos-browser"
output=$(realpath "$1")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

stage="$work/package"
mkdir -p "$stage/DEBIAN" "$stage/opt/vos-browser"

cp -a "$pkg_src/DEBIAN/." "$stage/DEBIAN/"
cp -a "$pkg_src/usr" "$stage/"
chmod 0755 "$stage/DEBIAN/postinst" "$stage/DEBIAN/prerm" "$stage/usr/bin/vos-browser"

archive="$work/vos-browser-opt.tar.xz"
cat "$pkg_src/payload"/vos-browser-opt.tar.xz.part* > "$archive"
(cd "$work" && sha256sum -c "$pkg_src/payload/SHA256SUMS")
tar --exclude="locales/zh-*.pak" -xJf "$archive" -C "$stage/opt/vos-browser"

for icon in "$stage/opt/vos-browser/icons/product_logo_"*.png; do
    [ -f "$icon" ] || continue
    size="${icon##*/product_logo_}"
    size="${size%.png}"
    install -D -m 0644 "$icon" "$stage/usr/share/icons/hicolor/${size}x${size}/apps/vos-browser.png"
done

chmod 0755 "$stage"
dpkg-deb --root-owner-group --build "$stage" "$output/vos-browser_6.0.1-m3+16vos6_$(dpkg-architecture -qDEB_HOST_ARCH).deb"
