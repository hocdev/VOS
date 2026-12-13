#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WORK_DIR="${ROOT_DIR}/build"
OUT_DIR="${ROOT_DIR}/out"
REPO_DIR="${ROOT_DIR}/.lb-repo"
CACHE_DIR="${ROOT_DIR}/.lb-cache"
BROWSER_VERSION=""
BROWSER_DEB=""

INCLUDE_VOS_BROWSER=${INCLUDE_VOS_BROWSER:-1}
case "$INCLUDE_VOS_BROWSER" in
    0|1) ;;
    *) echo "ERROR: INCLUDE_VOS_BROWSER must be 0 or 1." >&2; exit 1 ;;
esac
if [[ "$INCLUDE_VOS_BROWSER" == 1 ]]; then
    browser_packages=("${WORK_DIR}"/debs/vos-browser_*_amd64.deb)
    if [[ ${#browser_packages[@]} != 1 || ! -f "${browser_packages[0]}" ]]; then
        echo "ERROR: Stage exactly one VOS Browser release package before building the ISO." >&2
        exit 1
    fi
    BROWSER_DEB=${browser_packages[0]}
    BROWSER_VERSION=$(dpkg-deb -f "$BROWSER_DEB" Version)
    if [[ "$(dpkg-deb -f "$BROWSER_DEB" Package)" != vos-browser ||
          "$(dpkg-deb -f "$BROWSER_DEB" Architecture)" != amd64 ||
          "$(basename "$BROWSER_DEB")" != "vos-browser_${BROWSER_VERSION}_amd64.deb" ]]; then
        echo "ERROR: Invalid VOS Browser release package." >&2
        exit 1
    fi
fi

if ! splash_pkg_flags=$(pkg-config --cflags --libs cairo-xlib); then
    echo "ERROR: Install libcairo2-dev and libx11-dev to build vos-x11-splash." >&2
    exit 1
fi
read -r -a splash_flags <<< "$splash_pkg_flags"

rm -rf "${REPO_DIR}"
mkdir -p "${OUT_DIR}" "${CACHE_DIR}" "${REPO_DIR}/pool/main"

# Stage local APT repository from repo/pool/main (if present) + build/debs (built from src/)
if compgen -G "${ROOT_DIR}/repo/pool/main/*.deb" > /dev/null; then
    cp -f "${ROOT_DIR}/repo/pool/main/"*.deb "${REPO_DIR}/pool/main/"
fi
if compgen -G "${ROOT_DIR}/build/debs/*.deb" > /dev/null; then
    for deb in "${ROOT_DIR}/build/debs/"*.deb; do
        cp -f "$deb" "${REPO_DIR}/pool/main/"
    done
fi
if ! compgen -G "${REPO_DIR}/pool/main/*.deb" > /dev/null; then
    echo "ERROR: No .deb packages found in repo/pool/main or build/debs" >&2
    exit 1
fi

if [[ "$INCLUDE_VOS_BROWSER" == 0 ]]; then
    rm -f -- "${REPO_DIR}"/pool/main/vos-browser_*.deb
fi

# Build APT repository metadata for local VOS packages
cd "${REPO_DIR}"
: > /tmp/vos.override
for deb in pool/main/*.deb; do
    pkg="$(dpkg-deb -f "$deb" Package)"
    prio="$(dpkg-deb -f "$deb" Priority)"
    sect="$(dpkg-deb -f "$deb" Section)"
    printf "%s\t%s\t%s\n" "${pkg}" "${prio:-optional}" "${sect:-misc}" >> /tmp/vos.override
done
dpkg-scanpackages --multiversion pool/main /tmp/vos.override > Packages
rm -f /tmp/vos.override
gzip -9c Packages > Packages.gz
apt-ftparchive \
  -o APT::FTPArchive::Release::Origin="VOS" \
  -o APT::FTPArchive::Release::Label="VOS" \
  release . > Release

# Serve local APT repo over HTTP so live-build chroot apt-get resolves all dependencies cleanly
python3 -m http.server 18123 --bind 127.0.0.1 --directory "${REPO_DIR}" >/tmp/vos-apt-http.log 2>&1 &
HTTP_PID=$!
cleanup() {
    cd "${ROOT_DIR}"
    kill "${HTTP_PID}" >/dev/null 2>&1 || true
    rm -rf "${REPO_DIR}" >/dev/null 2>&1 || true
    if [ -d "${WORK_DIR}/cache" ]; then
        # Pack bootstrap rootfs as root so actions/cache preserves uid/gid, setuid, and /tmp 1777
        if [ -d "${WORK_DIR}/cache/bootstrap" ]; then
            tar --numeric-owner --zstd -cpf "${WORK_DIR}/cache/bootstrap.tar.zst.tmp" -C "${WORK_DIR}/cache" bootstrap \
              && mv -f "${WORK_DIR}/cache/bootstrap.tar.zst.tmp" "${WORK_DIR}/cache/bootstrap.tar.zst" \
              || rm -f "${WORK_DIR}/cache/bootstrap.tar.zst.tmp"
            rm -rf "${WORK_DIR}/cache/bootstrap"
        fi
        rm -rf "${CACHE_DIR}"
        mv "${WORK_DIR}/cache" "${CACHE_DIR}" || true
    fi
    if [ -d "${CACHE_DIR}" ]; then
        chown -R "$(stat -c '%u:%g' "${ROOT_DIR}")" "${CACHE_DIR}" >/dev/null 2>&1 || true
        chmod -R u+rwX,go+rX "${CACHE_DIR}" >/dev/null 2>&1 || true
    fi
}
trap cleanup EXIT

for _ in $(seq 1 30); do
    if python3 -c "import urllib.request; urllib.request.urlopen('http://127.0.0.1:18123/Release', timeout=1)" >/dev/null 2>&1; then
        break
    fi
    sleep 0.2
done

rm -rf "${WORK_DIR}"
mkdir -p "${WORK_DIR}"
if [ -d "${CACHE_DIR}" ] && [ "$(ls -A "${CACHE_DIR}" 2>/dev/null || true)" ]; then
    # Purge local VOS packages and local repo indices from cache so updated .deb files & hashes are always used
    find "${CACHE_DIR}" -type f \( \
        -name "*127.0.0.1*" \
        -o -name "found-*" -o -name "libfound-*" -o -name "mutter*" -o -name "libmutter-6-0*" \
        -o -name "gir1.2-mutter-6*" -o -name "nemo*" -o -name "libnemo-*" -o -name "gir1.2-nemo-*" \
        -o -name "libxapp1*" -o -name "xapps-common*" -o -name "gir1.2-xapp-1.0*" \
        -o -name "vos-*" -o -name "cdos-*" \
        -o -name "fcitx5*" \
    \) -delete || true
    mv "${CACHE_DIR}" "${WORK_DIR}/cache"
    echo "Restored $(find "${WORK_DIR}/cache" -type f -name '*.deb' | wc -l) live-build APT archives."
    if [ -f "${WORK_DIR}/cache/bootstrap.tar.zst" ]; then
        rm -rf "${WORK_DIR}/cache/bootstrap"
        if tar --numeric-owner --zstd -xpf "${WORK_DIR}/cache/bootstrap.tar.zst" -C "${WORK_DIR}/cache"; then
            echo "Restored live-build bootstrap rootfs."
        else
            rm -rf "${WORK_DIR}/cache/bootstrap"
        fi
        rm -f "${WORK_DIR}/cache/bootstrap.tar.zst"
    fi
fi

cp -a "${ROOT_DIR}/live-build/config" "${WORK_DIR}/config"
if [[ "$INCLUDE_VOS_BROWSER" == 0 ]]; then
    sed -i '/^vos-browser$/d' "${WORK_DIR}/config/package-lists/vos-desktop.list.chroot"
    includes="${WORK_DIR}/config/includes.chroot"
    sed -i "s/'vos-browser.desktop', //g" "$includes/usr/share/glib-2.0/schemas/99_vos-debian.gschema.override"
    sed -i '/<item>vos-browser\.desktop<\/item>/d' "$includes/usr/share/found-desktop/data/favorites-apps.xml"
    sed -i '/=vos-browser\.desktop$/d' "$includes/etc/xdg/mimeapps.list"
    rm -f "$includes/etc/xdg/autostart/vos-browser-prewarm.desktop" \
          "$includes/usr/libexec/vos-browser-prewarm"
fi
chmod +x "${WORK_DIR}/config/hooks/live/"*.hook.{chroot,binary}
gcc -Wall -Wextra -O2 "${ROOT_DIR}/live-build/vos-x11-splash.c" \
    -o "${WORK_DIR}/config/includes.chroot/usr/libexec/vos-x11-splash" \
    "${splash_flags[@]}"

# Protect only the packages supplied by VOS from replacement by Debian updates.
APT_PREFS_DIR="${WORK_DIR}/config/includes.chroot/etc/apt/preferences.d"
mkdir -p "${APT_PREFS_DIR}"
VOS_PACKAGES="$(awk '/^Package: / && $2 !~ /^(cpufrequtils|live-tools|usbmuxd)$/ { print $2 }' "${REPO_DIR}/Packages" | sort -u | paste -sd ' ' -)"
printf 'Package: %s\nPin: release o=Debian\nPin-Priority: -1\n' "${VOS_PACKAGES}" \
    > "${APT_PREFS_DIR}/vos-protected-packages.pref"

cd "${WORK_DIR}"

lb clean --binary || true
rm -rf "${WORK_DIR}/chroot" "${WORK_DIR}/binary" "${WORK_DIR}/.build"

lb config \
  --mode debian \
  --distribution trixie \
  --archive-areas "main contrib non-free non-free-firmware" \
  --debian-installer none \
  --architectures amd64 \
  --linux-flavours amd64 \
  --chroot-squashfs-compression-type zstd \
  --chroot-squashfs-compression-level 12 \
  --cache true \
  --cache-indices false \
  --cache-packages true \
  --cache-stages "bootstrap" \
  --bootappend-live "boot=live components quiet splash video=Virtual-1:800x600 locales=en_US.UTF-8,vi_VN.UTF-8" \
  --iso-application "VOS" \
  --iso-preparer "VOS" \
  --iso-publisher "VOS" \
  --iso-volume "VOS" \
  --memtest none \
  --checksums sha256 \
  --zsync false

lb build

if [[ "$INCLUDE_VOS_BROWSER" == 1 ]] && ! awk -v version="$BROWSER_VERSION" \
    '$1 == "vos-browser" && $2 == version { found = 1 } END { exit !found }' \
    "${WORK_DIR}/binary/live/filesystem.packages"; then
    echo "ERROR: The ISO is missing VOS Browser $BROWSER_VERSION." >&2
    exit 1
fi

# Verify the offline bootloader and encryption packages on the ISO.
MEDIA_PACKAGES="${WORK_DIR}/binary/dists/trixie/main/binary-amd64/Packages"
for package in grub-efi-amd64 grub-pc cryptsetup-initramfs cryptsetup keyutils; do
    if ! grep -Fxq "Package: ${package}" "${MEDIA_PACKAGES}"; then
        echo "ERROR: Offline installer package missing from the ISO: ${package}" >&2
        exit 1
    fi
done

ISO_FILE="$(ls -1 "${WORK_DIR}"/*.iso | head -n 1)"
if [ -z "${ISO_FILE}" ]; then
    echo "ERROR: No ISO produced by live-build"
    exit 1
fi

OUT_ISO="${OUT_DIR}/vos-desktop-amd64.iso"
if [[ "$INCLUDE_VOS_BROWSER" == 0 ]]; then
    OUT_ISO="${OUT_DIR}/vos-desktop-amd64-no-browser.iso"
fi
mv -f "${ISO_FILE}" "${OUT_ISO}"
(cd "${OUT_DIR}" && sha256sum "$(basename "${OUT_ISO}")" > "$(basename "${OUT_ISO}").sha256")
ls -lh "${OUT_DIR}"

# The ISO and checksum are already exported. Keep the reusable build cache.
lb clean --chroot --binary
