#!/bin/bash
set -euo pipefail

sources=$(cd "$(dirname "$0")" && pwd)
output=$(realpath "$1")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cd "$work"

cp -a "$sources/fcitx" fcitx5-5.1.25
for component in xcb-imdkit-1.0.9 fcitx5-gtk-5.1.8 fcitx5-qt-5.1.17 fcitx5-vietnamese fcitx5-configtool-5.0.16; do
    cp -a "$sources/fcitx-components/$component" .
done

stage="$work/package"
multiarch=$(dpkg-architecture -qDEB_HOST_MULTIARCH)
export LD_LIBRARY_PATH="$stage/usr/lib/$multiarch${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export CPLUS_INCLUDE_PATH="$stage/usr/include${CPLUS_INCLUDE_PATH:+:$CPLUS_INCLUDE_PATH}"
build() {
    local name=$1
    shift
    cmake -GNinja -S "$name" -B "$name.build" -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_INSTALL_LIBDIR="lib/$multiarch" \
        -DCMAKE_PREFIX_PATH="$stage/usr" -DCMAKE_SKIP_INSTALL_RPATH=ON \
        -DCMAKE_CXX_FLAGS=-DFMT_HEADER_ONLY "$@"
    cmake --build "$name.build" -j4
    DESTDIR="$stage" cmake --install "$name.build"

}
build xcb-imdkit-1.0.9
build fcitx5-5.1.25 -DENABLE_WAYLAND=OFF -DENABLE_TEST=OFF -DENABLE_TESTING_ADDONS=OFF \
    -DENABLE_EMOJI=OFF -DENABLE_ENCHANT=OFF -DBUILD_SPELL_DICT=OFF
build fcitx5-gtk-5.1.8 -DENABLE_GTK4_IM_MODULE=OFF -DENABLE_GIR=OFF
build fcitx5-qt-5.1.17 -DENABLE_QT6=OFF
build fcitx5-vietnamese -DENABLE_TEST=OFF
build fcitx5-configtool-5.0.16 -DENABLE_KCM=OFF -DCMAKE_CXX_STANDARD=20
test -x "$stage/usr/bin/fcitx5-config-qt"

for component in fcitx5-5.1.25 xcb-imdkit-1.0.9 fcitx5-gtk-5.1.8 fcitx5-qt-5.1.17 fcitx5-vietnamese fcitx5-configtool-5.0.16; do
    doc="$stage/usr/share/doc/fcitx5/$component"
    mkdir -p "$doc"
    find "$component" -maxdepth 1 \( -name 'COPYING*' -o -name 'LICENSE*' \) \
        -exec cp -a -t "$doc" {} +
done

lib="$stage/usr/lib/$multiarch"
# Drop optional tools outside Telex/VNI input from the runtime package.
# Keep the keyboard engine, input frontends, and input method switching.
fcitx_data="$stage/usr/share/fcitx5"
for unused_addon in clipboard unicode quickphrase spell; do
    rm -f "$lib/fcitx5/lib${unused_addon}.so" "$fcitx_data/addon/${unused_addon}.conf"
done
rm -rf "$fcitx_data/unicode" "$fcitx_data/spell" "$fcitx_data/data/quickphrase.d"
chmod 0755 "$stage"
mkdir -p "$stage/DEBIAN"

# The component libraries are shipped together. Record the distro packages
# providing their remaining direct ELF dependencies.
depends=$(python3 - "$stage" <<'PY'
import re
import subprocess
import sys
from pathlib import Path

stage = Path(sys.argv[1])
packages = {"im-config"}
for elf in stage.rglob("*"):
    if elf.is_symlink() or not elf.is_file():
        continue
    with elf.open("rb") as contents:
        if contents.read(4) != b"\x7fELF":
            continue
    dynamic = subprocess.check_output(["readelf", "-d", elf], text=True)
    rpath = re.search(r"\((?:RPATH|RUNPATH)\).*\[([^\]]+)\]", dynamic)
    if rpath is not None:
        if any(Path(entry).is_relative_to(stage) for entry in rpath.group(1).split(":")):
            raise SystemExit(f"{elf} contains a build-only library search path")
    needed = set(re.findall(r"\(NEEDED\).*\[([^\]]+)\]", dynamic))
    if not needed:
        continue
    linked = subprocess.check_output(["ldd", elf], text=True)
    for soname in needed:
        match = re.search(r"^\s*" + re.escape(soname) + r"\s+=>\s+(/\S+)", linked, re.M)
        if match is None:
            match = re.search(r"^\s*(/\S+/" + re.escape(soname) + r")\s+\(", linked, re.M)
        if match is None:
            raise SystemExit(f"{elf} has an unresolved dependency: {soname}")
        path = Path(match.group(1))
        if path.is_relative_to(stage):
            continue
        candidates = [str(path), str(path.resolve())]
        candidates += [p.removeprefix("/usr") for p in candidates if p.startswith("/usr/lib/")]
        for candidate in candidates:
            owner = subprocess.run(["dpkg-query", "-S", candidate], text=True, capture_output=True)
            if owner.returncode == 0:
                packages.add(owner.stdout.split(":")[0])
                break
        else:
            raise SystemExit(f"No Debian package owns {path}")
print(", ".join(sorted(packages)))
PY
)

rm -rf "$stage/usr/include" "$lib/cmake" "$lib/pkgconfig" "$stage/usr/share/pkgconfig"
find "$lib" -maxdepth 1 -type l -name '*.so' -delete
cat >"$stage/DEBIAN/control" <<EOF
Package: fcitx5
Version: 5.1.25-1+vos7
Architecture: $(dpkg-architecture -qDEB_HOST_ARCH)
Maintainer: VOS Desktop
Section: utils
Priority: optional
Depends: $depends
Provides: fcitx5-config-qt (= 5.0.16), fcitx5-modules, fcitx5-data, fcitx5-frontend-gtk2, fcitx5-frontend-gtk3, fcitx5-frontend-qt5, libxcb-imdkit1 (= 1.0.9)
Conflicts: fcitx, fcitx-bin, fcitx5-pinyin, fcitx5-config-qt, fcitx5-modules, fcitx5-data, fcitx5-frontend-gtk2, fcitx5-frontend-gtk3, fcitx5-frontend-qt5, libxcb-imdkit1
Replaces: fcitx5-pinyin, fcitx5-config-qt, fcitx5-modules, fcitx5-data, fcitx5-frontend-gtk2, fcitx5-frontend-gtk3, fcitx5-frontend-qt5, libxcb-imdkit1
Description: Fcitx 5 input framework with Vietnamese input method for VOS
 Includes the X11 input framework, Vietnamese candidate-based input method,
 GTK and Qt frontends, and the Qt configuration tool.
EOF

dpkg-deb --root-owner-group --build "$stage" "$output/fcitx5_5.1.25-1+vos7_$(dpkg-architecture -qDEB_HOST_ARCH).deb"
