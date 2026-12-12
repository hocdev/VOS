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
python3 -B "$pkg_src/recovery/install_welcome_resource.py" "$stage/opt/vos-browser/resources.pak"

for icon in "$stage/opt/vos-browser/icons/product_logo_"*.png; do
    [ -f "$icon" ] || continue
    size="${icon##*/product_logo_}"
    size="${size%.png}"
    install -D -m 0644 "$icon" "$stage/usr/share/icons/hicolor/${size}x${size}/apps/vos-browser.png"
done

chmod 0755 "$stage"
version=$(sed -n 's/^Version: //p' "$stage/DEBIAN/control")
dpkg-deb --root-owner-group --build "$stage" "$output/vos-browser_${version}_$(dpkg-architecture -qDEB_HOST_ARCH).deb"
