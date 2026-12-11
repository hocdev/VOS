#!/usr/bin/env bash
set -euo pipefail

package_src=$(cd "$(dirname "$0")/.." && pwd)
chromium_src=$(realpath "${1:?Path to the Chromium source checkout}")
destination=${2:?Package output directory}
version=159.0.8154.58
revision=dddaafb376caed960222ec039fe068737c3bb2db

test "$(git -C "$chromium_src" rev-parse HEAD)" = "$revision"
build="$chromium_src/out/vos-recovery"
test -x "$build/chrome"
"$build/chrome" --version | grep -F "$version"
mkdir -p "$destination"
staging=$(mktemp -d)
trap 'rm -rf -- "$staging"' EXIT

cp -a "$package_src/DEBIAN" "$package_src/usr" "$staging/"
chmod 0755 "$staging" "$staging/DEBIAN/postinst" "$staging/DEBIAN/prerm" \
    "$staging/usr/bin/vos-browser"
test "$(sed -n 's/^Version: //p' "$staging/DEBIAN/control")" = "${version}+vos1"

browser="$staging/opt/vos-browser"
install -d "$browser/locales"
install -m 0755 "$build/chrome" "$browser/vos-browser"
install -m 0755 "$build/chrome_crashpad_handler" "$browser/"
install -m 4755 "$build/chrome_sandbox" "$browser/chrome-sandbox"
install -m 0644 "$build/resources.pak" "$build/icudtl.dat" \
    "$build/chrome_100_percent.pak" "$build/chrome_200_percent.pak" "$browser/"
install -m 0644 "$build/locales/vi.pak" "$build/locales/en-US.pak" "$browser/locales/"
shopt -s nullglob
for file in "$build/"{*.so,*.so.*,*.bin,vk_swiftshader_icd.json}; do
    install -m 0644 "$file" "$browser/"
done

icon_src="$package_src/recovery/branding-assets/chrome/app/theme"
for size in 16 24 32 48 64 128 256; do
    case "$size" in
        16|32) directory=default_100_percent/chromium/linux ;;
        *) directory=chromium/linux ;;
    esac
    install -D -m 0644 "$icon_src/$directory/product_logo_$size.png" \
        "$staging/usr/share/icons/hicolor/${size}x${size}/apps/vos-browser.png"
done

dpkg-deb --root-owner-group --build "$staging" \
    "$destination/vos-browser_${version}+vos1_amd64.deb"
