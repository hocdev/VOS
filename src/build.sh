#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
SRC_ROOT="$REPO_ROOT/src"
OUT_DIR="$REPO_ROOT/build/debs"
DEB_CACHE_DIR="$REPO_ROOT/.deb-cache"

source "$SCRIPT_DIR/branding.env"
source "$SCRIPT_DIR/lib-build.sh"

mkdir -p "$OUT_DIR" "$DEB_CACHE_DIR"
rm -f -- "$OUT_DIR"/*.deb "$OUT_DIR/.cache-updated"

# Packages built via `make -C src` that install a single output binary/library.
declare -rA PKG_MAKE_OUTPUT=(
  [libfound-gtk3]="usr/lib/x86_64-linux-gnu/libfound-gtk3.so.0.0.0"
  [nemo-share]="usr/lib/x86_64-linux-gnu/nemo/extensions-3.0/libnemo-share.so"
  [vos-installer]="usr/bin/vos-installer"
)

# Extra source inputs beyond `<pkg>` that invalidate a package's build cache.
declare -rA PKG_EXTRA_INPUTS=(
  [found-desktop]="libmutter-6-0 libfound-desktop-4 vos-compat-libs/src/libcroco"
  [mutter]="libmutter-6-0"
  [found-session]="libfound-gtk3/src"
  [found-settings-daemon]="libfound-desktop-4 vos-compat-libs/src/gnome-desktop vos-compat-libs/src/libwacom vos-compat-libs/src/geocode"
  [found-control-center]="libfound-gtk3 vos-compat-libs/src/gnome-desktop found-settings-daemon/src/power/csd-enums.h"
  [nemo]="libfound-gtk3 libxapp1 vos-compat-libs libnemo-extension1/src"
)

# A package can only be reused with the same build tools and shared recipe.
build_environment=$(
  {
    dpkg-query -W -f='${binary:Package}\t${Version}\t${db:Status-Abbrev}\n'
    sha256sum < "$SCRIPT_DIR/build.sh"
    sha256sum < "$SCRIPT_DIR/lib-build.sh"
    sha256sum < "$SCRIPT_DIR/branding.env"
    printf '%s\0' "${CC:-}" "${CXX:-}" "${CFLAGS:-}" "${CPPFLAGS:-}" \
      "${CXXFLAGS:-}" "${LDFLAGS:-}" "${SOURCE_DATE_EPOCH:-}" \
      "${PKG_CONFIG_PATH:-}" "${LD_LIBRARY_PATH:-}" "${CPLUS_INCLUDE_PATH:-}"
  } | sha256sum
)

build_cached_debs() (
  local name="$1"
  shift
  local -a build_command=()
  while [[ "$1" != -- ]]; do
    build_command+=("$1")
    shift
  done
  shift

  local cached="$DEB_CACHE_DIR/$name"
  local source_hash key pending
  source_hash=$(LC_ALL=C tar --sort=name --format=gnu --mtime=@0 \
    --owner=0 --group=0 --numeric-owner -C "$SRC_ROOT" -cf - -- "$@" | sha256sum)
  key="${build_environment%% *}:${source_hash%% *}"

  shopt -s nullglob
  local -a debs=("$cached"/*.deb)
  if ((${#debs[@]} > 0)) && [[ -f "$cached/source-key" ]] &&
     [[ "$(< "$cached/source-key")" == "$key" ]] &&
     (cd "$cached" && sha256sum -- *.deb | cmp -s - SHA256SUMS); then
    echo "Reusing cached .deb for $name"
    cp -- "${debs[@]}" "$OUT_DIR/"
    return
  fi

  echo "Building .deb for $name"
  pending=$(mktemp -d "$DEB_CACHE_DIR/.$name.XXXXXXXX")
  trap 'rm -rf -- "$pending"' EXIT
  "${build_command[@]}" "$pending"
  debs=("$pending"/*.deb)
  if ((${#debs[@]} == 0)); then
    echo "ERROR: No .deb produced for $name" >&2
    return 1
  fi
  (cd "$pending" && sha256sum -- *.deb > SHA256SUMS)
  printf '%s\n' "$key" > "$pending/source-key"
  # Docker builds as root, but the runner needs to read the cache.
  chmod 0755 "$pending"
  chmod 0644 "${debs[@]}" "$pending/SHA256SUMS" "$pending/source-key"
  cp -- "${debs[@]}" "$OUT_DIR/"
  rm -rf -- "$cached"
  mv -- "$pending" "$cached"
  printf '%s\n' "$name" >> "$OUT_DIR/.cache-updated"
)

build_pkg_archive() (
  local name="$1"
  local deb_file="$2"
  local out_deb="$3/$deb_file"
  local src_dir="$SRC_ROOT/$name"
  local stage
  stage=$(mktemp -d)
  trap 'rm -rf -- "$stage"' EXIT

  cp -a "$src_dir/." "$stage/"

  local built_path="${PKG_MAKE_OUTPUT[$name]:-}"
  if [[ -n "$built_path" ]]; then
    make -C "$stage/src" clean
    make -C "$stage/src" -j"$VOS_JOBS" all
    install -D -s -m 0755 "$stage/src/${built_path##*/}" "$stage/$built_path"
  fi

  rm -rf -- "$stage/src" "$stage/taskbar"

  case "$name" in
    vos-appstore)
      local app="$stage/usr/share/cdos-appstore"
      # Keep URL handling private to these vendor Qt clients.
      local lib=libvos-store-api.so
      g++ -std=c++17 -Wall -Wextra -O2 -fPIC -shared -Wl,-z,defs,-z,relro,-z,now \
        "$src_dir/src/store-api.cpp" -o "$app/$lib" $(pkg-config --cflags --libs Qt5Widgets Qt5Network Qt5Sql sqlite3) -ldl
      g++ -std=c++17 -Wall -Wextra -O2 -fPIC "$src_dir/src/launch.cpp" -o "$app/vos-launch" $(pkg-config --cflags --libs Qt5Core)
      patchelf --remove-needed libccaccount.so.1 "$app/cdos-appstore"
      patchelf --add-needed "\$ORIGIN/$lib" "$app/cdos-appstore" "$app/cdos-appstore-datesync"
      # The Qt client fetches remote iconPath and banner URLs at runtime.
      install -d -m 0755 "$app/data/images"
      # The vendor executables query dpkg by package name. Keep ELF offsets intact.
      python3 - "$app"/cdos-appstore{,-datesync,-updater} <<'PY'
from pathlib import Path
import sys

for filename in sys.argv[1:]:
    path = Path(filename)
    data = path.read_bytes()
    for encoding in ("ascii", "utf-16le"):
        data = data.replace("nfs-appstore".encode(encoding), "vos-appstore".encode(encoding))
    path.write_bytes(data)
PY
      find "$stage" -type f -exec chmod 0644 {} +
      chmod 0755 "$app/vos-launch" "$app"/cdos-appstore{,-datesync,-updater} "$app"/*.sh "$app"/*.py
      ;;
    found-control-center)
      bash "$src_dir/src/build.sh" "$stage/usr/bin/found-control-center" \
        "$desktop_compat_libdir" "$desktop_compat_libdir"
      bash "$src_dir/src/search-provider/build.sh" \
        "$stage/usr/libexec/gnome-control-center-search-provider"
      build_c_executable "$src_dir/src/cc-remote-login-helper.c" \
        "$stage/usr/libexec/cc-remote-login-helper" gio-2.0
      build_c_executable "$src_dir/src/gnome-control-center-print-renderer.c" \
        "$stage/usr/libexec/gnome-control-center-print-renderer" gtk+-3.0 epoxy
      ;;
    found-session)
      local properties="$src_dir/src/properties"
      local acceleration="$src_dir/src/acceleration"
      local session_libexec="$stage/usr/lib/cdos-session"

      compile_c "$stage/usr/bin/cdos-session-properties" \
        -Wno-deprecated-declarations -I"$src_dir/src" -I"$properties" \
        -DHAVE_CONFIG_H -DVERSION=PACKAGE_VERSION \
        -DGTKBUILDER_DIR='"/usr/share/cdos-session"' \
        -- "$properties"/*.c --pkg gtk+-3.0
      build_c_executable "$src_dir/src/cdos-session-inhibit.c" \
        "$stage/usr/bin/cdos-session-inhibit" gio-2.0
      build_c_executable "$src_dir/src/cdos-session-quit.c" \
        "$stage/usr/bin/cdos-session-quit" gio-2.0
      bash "$src_dir/src/session-binary/build.sh" \
        "$session_libexec/cdos-session-binary" "$SRC_ROOT/libfound-gtk3/src"
      compile_c "$session_libexec/cdos-session-failed" \
        -Wno-deprecated-declarations -I"$src_dir/src" \
        -- "$src_dir/src/fail-dialog/gsm-fail-whale-dialog.c" \
        --pkg gtk+-3.0 gdk-x11-3.0

      local -A accel_deps=(
        [check-accelerated]="gtk+-3.0 x11 epoxy"
        [check-accelerated-gl-helper]="glib-2.0 x11 xcomposite gl"
        [check-accelerated-gles-helper]="gtk+-3.0 x11 egl glesv2"
      )
      local helper
      for helper in check-accelerated check-accelerated-gl-helper check-accelerated-gles-helper; do
        local -a deps=()
        read -r -a deps <<< "${accel_deps[$helper]}"
        compile_c "$session_libexec/cdos-session-$helper" \
          -I"$src_dir/src" -DLIBEXECDIR='"/usr/lib/cdos-session"' \
          -DPKGDATADIR='"/usr/share/cdos-session"' \
          -- "$acceleration/cdos-session-$helper.c" --pkg "${deps[@]}"
      done
      ;;
    vos-compat-libs)
      local compat_libdir="$stage/usr/lib/x86_64-linux-gnu"
      bash "$src_dir/src/icu67-data/build.sh" "$compat_libdir/libicudata.so.67.1"
      bash "$src_dir/src/icu67/build.sh" "$compat_libdir"
      bash "$src_dir/src/tracker/build.sh" "$compat_libdir"
      bash "$src_dir/src/libbfd/build.sh" "$compat_libdir/libbfd-2.35.2-system.so"
      bash "$src_dir/src/libcroco/build.sh" "$compat_libdir/libcroco-0.6.so.3.0.1"
      bash "$src_dir/src/libwacom/build.sh" "$compat_libdir/libwacom.so.2.6.1"
      bash "$src_dir/src/geocode/build.sh" "$compat_libdir/libgeocode-glib.so.0.0.0"
      bash "$src_dir/src/gnome-desktop/build.sh" "$compat_libdir/libgnome-desktop-3.so.19.0.10"
      ;;
    found-settings-daemon)
      build_c_executable "$src_dir/src/mem-usage.c" "$stage/usr/bin/mem-usage"
      make -B -C "$src_dir/src" -j"$VOS_JOBS" DESTDIR="$stage" \
        FOUND_DESKTOP_LIBRARY="$found_desktop_libdir/libfound-desktop-4.so.0.0.0"
      ;;
    libnemo-extension1)
      bash "$src_dir/src/build.sh" "$stage/usr/lib/x86_64-linux-gnu/libnemo-extension.so.1.4.0"
      ;;
    libxapp1)
      bash "$src_dir/src/build.sh" "$stage"
      ;;
    nemo)
      local nemo_libdir="$stage/usr/lib/x86_64-linux-gnu"
      bash "$src_dir/src/dialogs/build.sh" "$stage/usr/bin" "$desktop_compat_libdir" \
        nemo nemo-desktop nemo-open-with nemo-connect-server
      bash "$src_dir/src/autorun/build.sh" "$stage/usr/bin/nemo-autorun-software"
      bash "$src_dir/src/extensions-list/build.sh" \
        "$nemo_libdir/nemo/nemo-extensions-list" "$SRC_ROOT/libnemo-extension1/src"
      build_c_executable "$src_dir/src/mount-smb.c" "$stage/usr/bin/mount-smb" gio-2.0
      build_c_executable "$src_dir/src/nemo-convert-metadata.c" \
        "$nemo_libdir/nemo/nemo-convert-metadata" gio-2.0 libxml-2.0
      ;;
    nemo-print)
      bash "$src_dir/src/build.sh" "$stage/usr/bin"
      ;;
    libmutter-6-0)
      bash "$src_dir/src/mutter/build.sh" "$stage/usr/lib/x86_64-linux-gnu/mutter-6"
      ;;
    mutter)
      build_c_executable "$src_dir/src/mutter-restart-helper.c" \
        "$stage/usr/libexec/mutter-restart-helper" x11 xcomposite
      bash "$src_dir/src/wm/build.sh" "$stage" "$mutter_libdir"
      ;;
    found-desktop)
      build_c_executable "$src_dir/src/apt-tools-clear.c" "$stage/usr/bin/apt-tools-clear" glib-2.0
      build_c_executable "$src_dir/src/apt-tools-remove.c" "$stage/usr/bin/apt-tools-remove" gio-unix-2.0 gtk+-3.0
      build_c_executable "$src_dir/src/found-desktop-settings.c" "$stage/usr/bin/found-desktop-settings" gio-2.0
      build_c_executable "$src_dir/src/found-screensaver.c" "$stage/usr/bin/found-screensaver" gio-2.0
      build_c_executable "$src_dir/src/found-nm-dialogs.c" "$stage/usr/bin/found-nm-dialogs" libnm libnma gtk+-3.0

      local desktop_rpath="/usr/lib/x86_64-linux-gnu/mutter-6:/usr/lib/x86_64-linux-gnu/found-desktop"
      compile_c "$stage/usr/libexec/cdos-user-verify" \
        -Wall -Wextra -Wno-unused-parameter \
        -- "$src_dir/src/cdos-user-verify.c" "$found_desktop_libdir/libfound-desktop-4.so.0.0.0" \
        --pkg gio-2.0 \
        --ldflag -Wl,--allow-shlib-undefined "-Wl,-rpath,$desktop_rpath" -lpam

      local desktop_libdir="$stage/usr/lib/x86_64-linux-gnu/found-desktop"
      bash "$src_dir/src/gvc/build.sh" "$desktop_libdir/libgvc.so"
      bash "$src_dir/src/st/build.sh" "$desktop_libdir/libst-1.0.so" \
        "$mutter_libdir" "$SRC_ROOT/vos-compat-libs/src/libcroco"
      bash "$src_dir/src/cdos-desktop-recovery/build.sh" \
        "$desktop_libdir/libcdos-desktop.so" "$mutter_libdir" "$found_desktop_libdir"

      compile_c "$stage/usr/bin/cdos-desktop" \
        -Wall -Wextra -Wno-unused-parameter -rdynamic \
        -- "$src_dir/src/cdos-desktop.c" \
           "$src_dir/src/panel-launchers-directory.c" \
           "$src_dir/src/app-button-style.c" \
           "$desktop_libdir/libcdos-desktop.so" \
           "$mutter_libdir/libmutter-6.so.0.0.0" \
           "$mutter_libdir/mutter-6/libmutter-clutter-6.so.0.0.0" \
        --pkg gio-2.0 atk-bridge-2.0 gtk+-3.0 \
        --ldflag -Wl,--allow-shlib-undefined "-Wl,-rpath,$desktop_rpath" -ldl
      ;;
    libfound-desktop-4)
      bash "$src_dir/src/build.sh" "$stage/usr/lib/x86_64-linux-gnu/libfound-desktop-4.so.0.0.0"
      ;;
  esac

  if [[ -f "$stage/case_collisions.list" ]]; then
    while IFS=$'\t' read -r orig_rel stored_rel; do
      [[ -z "$orig_rel" ]] && continue
      mkdir -p "$stage/$(dirname "$orig_rel")"
      mv "$stage/$stored_rel" "$stage/$orig_rel"
    done < "$stage/case_collisions.list"
    rm -rf -- "$stage/_case_collisions" "$stage/case_collisions.list"
  fi

  if [[ -f "$stage/symlinks.list" ]]; then
    while IFS=$'\t' read -r link_rel link_target; do
      [[ -z "$link_rel" ]] && continue
      mkdir -p "$stage/$(dirname "$link_rel")"
      ln -sfn "$link_target" "$stage/$link_rel"
    done < "$stage/symlinks.list"
    rm -f -- "$stage/symlinks.list"
  fi

  if [[ "$name" == "found-icon-theme-dark" ]]; then
    gtk-update-icon-cache --force --index-only "$stage/usr/share/icons/FoundDark"
  fi

  prune_unused_locales "$stage"

  find "$stage" -type d -exec chmod 0755 {} +
  chmod 0755 "$stage/DEBIAN"
  local script
  for script in preinst postinst prerm postrm; do
    [[ -f "$stage/DEBIAN/$script" ]] && chmod 0755 "$stage/DEBIAN/$script"
  done
  local bin_dir
  for bin_dir in usr/bin usr/sbin usr/libexec; do
    [[ -d "$stage/$bin_dir" ]] && find "$stage/$bin_dir" -type f -exec chmod 0755 {} +
  done

  finalize_stage_binaries "$stage"

  local installed_kb
  installed_kb="$(compute_installed_size "$stage")"
  sed -i -e "s|^Maintainer:.*|Maintainer: $MAINTAINER_NAME <$MAINTAINER_EMAIL>|" \
         -e "s|^Installed-Size:.*|Installed-Size: $installed_kb|" \
         "$stage/DEBIAN/control"

  package_deb "$stage" "$out_deb"
)

build_pkg_from_src() {
  local name="$1"
  local deb_file="$2"
  local -a inputs=("$name")
  if [[ -n "${PKG_EXTRA_INPUTS[$name]:-}" ]]; then
    local -a extra=()
    read -r -a extra <<< "${PKG_EXTRA_INPUTS[$name]}"
    inputs+=("${extra[@]}")
  fi
  build_cached_debs "$name" build_pkg_archive "$name" "$deb_file" -- "${inputs[@]}"
}

echo "=== 2. Building packages from src/ ==="
mutter_deb="libmutter-6-0_3.36.11-m38+1vos5_amd64.deb"
found_desktop_lib_deb="libfound-desktop-4_4.0.10-m1+2vos5_amd64.deb"
build_pkg_from_src "libmutter-6-0" "$mutter_deb"
build_pkg_from_src "libfound-desktop-4" "$found_desktop_lib_deb"

dep_stage=$(mktemp -d)
trap 'rm -rf -- "$dep_stage"' EXIT
dpkg-deb -x "$OUT_DIR/$mutter_deb" "$dep_stage"
mutter_libdir="$dep_stage/usr/lib/x86_64-linux-gnu"
dpkg-deb -x "$OUT_DIR/$found_desktop_lib_deb" "$dep_stage/found-desktop-dependency"
found_desktop_libdir="$dep_stage/found-desktop-dependency/usr/lib/x86_64-linux-gnu"

readonly -a CORE_PACKAGES=(
  "found-desktop:found-desktop_4.0.5-m117+3vos6_amd64.deb"
  "found-desktop-common:found-desktop-common_4.0.5-m117+1vos5_all.deb"
  "found-desktop-environment:found-desktop-environment_4.0.6-m1+1vos5_all.deb"
  "found-ui-scaling:found-ui-scaling_1.0.0-m1+1vos5_all.deb"
  "found-livecd-customization:found-livecd-customization_1.0.0-1+0vos5_amd64.deb"
  "vos-custom-jjw:vos-custom-jjw_1.0.1-m5+1vos5_all.deb"
  "cdos-plymouth-theme-voslogo:cdos-plymouth-theme-voslogo_2.11-m13+2vos5_all.deb"
  "found-gsettings-schemas:found-gsettings-schemas_4.0.1-m5+1vos5_all.deb"
  "libfound-desktop-data:libfound-desktop-data_4.0.10-m1+2vos5_all.deb"
  "libfound-gtk-data:libfound-gtk-data_4.0.0-m3+1vos5_all.deb"
  "found-themes:found-themes_4.0.6-m4+1vos5_all.deb"
  "found-session-common:found-session-common_3.22.7-m5+1vos5_all.deb"
  "mutter-common:mutter-common_3.36.11-m38+1vos5_all.deb"
  "nemo-data:nemo-data_4.8.6-m262+1vos5_all.deb"
  "xapps-common:xapps-common_2.0.7-1+vos5_all.deb"
  "found-backgrounds:found-backgrounds_4.0.2-m3+1vos5_all.deb"
  "found-control-center-data:found-control-center-data_1_3.38.5-m120+1vos5_all.deb"
  "found-icon-theme:found-icon-theme_4.0.6-m10+1vos5_all.deb"
  "libfound-gtk3:libfound-gtk3_4.0.0-m3+1vos5_amd64.deb"
  "gir1.2-xapp-1.0:gir1.2-xapp-1.0_2.0.7-1+vos5_amd64.deb"
  "gir1.2-mutter-6:gir1.2-mutter-6_3.36.11-m38+1vos5_amd64.deb"
  "gir1.2-nemo-3.0:gir1.2-nemo-3.0_4.8.6-m262+1vos5_amd64.deb"
  "nemo-share:nemo-share_3.2.0+2-m11+1vos5_amd64.deb"
  "libxapp1:libxapp1_2.0.7-1+vos5_amd64.deb"
  "nemo-print:nemo-print_1.0.5-m2+1vos5_amd64.deb"
  "mutter:mutter_3.36.11-m38+1vos5_amd64.deb"
  "libnemo-extension1:libnemo-extension1_4.8.6-m262+1vos5_amd64.deb"
  "found-session:found-session_3.22.7-m5+2vos5_amd64.deb"
  "found-tools:found-tools_4.0.0-m18+1vos6_amd64.deb"
  "found-settings-daemon:found-settings-daemon_4.0.4-m19+1vos5_amd64.deb"
  "vos-compat-libs:vos-compat-libs_1.0+vos5_amd64.deb"
)
for entry in "${CORE_PACKAGES[@]}"; do
  build_pkg_from_src "${entry%%:*}" "${entry#*:}"
done

for dependency_deb in \
  libfound-gtk3_4.0.0-m3+1vos5_amd64.deb \
  libxapp1_2.0.7-1+vos5_amd64.deb \
  vos-compat-libs_1.0+vos5_amd64.deb; do
  dpkg-deb -x "$OUT_DIR/$dependency_deb" "$dep_stage/desktop-dependencies"
done
desktop_compat_libdir="$dep_stage/desktop-dependencies/usr/lib/x86_64-linux-gnu"

readonly -a DESKTOP_PACKAGES=(
  "found-control-center:found-control-center_1_3.38.5-m120+1vos6_amd64.deb"
  "nemo:nemo_4.8.6-m262+1vos5_amd64.deb"
  "found-icon-theme-dark:found-icon-theme-dark_4.0.6-m10+1vos5_all.deb"
  "vos-installer:vos-installer_1.0.0+1vos6_amd64.deb"
  "vos-appstore:vos-appstore_1.0.1-m50+1vos6_amd64.deb"
)
for entry in "${DESKTOP_PACKAGES[@]}"; do
  build_pkg_from_src "${entry%%:*}" "${entry#*:}"
done

build_cached_debs fcitx5 bash "$SRC_ROOT/build-fcitx5.sh" -- \
  fcitx fcitx-components build-fcitx5.sh lib-build.sh

echo "=== 3. Built packages in $OUT_DIR ==="
ls -lh "$OUT_DIR"
