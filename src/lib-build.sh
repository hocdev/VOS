#!/usr/bin/env bash
# Shared build and packaging helpers for VOS packages in src/.

VOS_JOBS="${VOS_JOBS:-$(nproc 2>/dev/null || echo 4)}"
export VOS_JOBS

# Default C compiler flags for VOS native executables and helpers.
readonly -a VOS_COMMON_CFLAGS=(
  -std=gnu11
  -O2
  -fstack-protector-strong
  -D_FORTIFY_SOURCE=2
)

# Compile a C binary with pkg-config dependencies.
# Usage: compile_c <output> [--extra-cflag ...] -- <source...> [--pkg <pkg...>] [--ldflag <flag...>]
compile_c() {
  local output="$1"
  shift

  local -a extra_cflags=() sources=() pkgs=() extra_ldflags=()
  local mode="cflags"
  while (($# > 0)); do
    case "$1" in
      --) mode="sources" ;;
      --pkg) mode="pkgs" ;;
      --ldflag) mode="ldflags" ;;
      *)
        case "$mode" in
          cflags) extra_cflags+=("$1") ;;
          sources) sources+=("$1") ;;
          pkgs) pkgs+=("$1") ;;
          ldflags) extra_ldflags+=("$1") ;;
        esac
        ;;
    esac
    shift
  done

  local -a pkg_cflags=() pkg_libs=()
  if ((${#pkgs[@]} > 0)); then
    read -r -a pkg_cflags <<< "$(pkg-config --cflags "${pkgs[@]}")"
    read -r -a pkg_libs <<< "$(pkg-config --libs "${pkgs[@]}")"
  fi

  mkdir -p "$(dirname "$output")"
  gcc "${VOS_COMMON_CFLAGS[@]}" "${extra_cflags[@]}" \
    "${pkg_cflags[@]}" "${sources[@]}" \
    -Wl,--as-needed "${pkg_libs[@]}" "${extra_ldflags[@]}" -o "$output"
}

# Shorthand for a single-file C executable with warnings enabled.
build_c_executable() {
  local source_file="$1"
  local executable="$2"
  shift 2
  if (($# > 0)); then
    compile_c "$executable" -Wall -Wextra -- "$source_file" --pkg "$@"
  else
    compile_c "$executable" -Wall -Wextra -- "$source_file"
  fi
}

# Keep only English (en*) and Vietnamese (vi*) message catalogs to minimize ISO size.
prune_unused_locales() {
  local root="$1"
  local locale_dir="$root/usr/share/locale"
  [[ -d "$locale_dir" ]] || return 0

  local entry name
  for entry in "$locale_dir"/*; do
    [[ -e "$entry" || -L "$entry" ]] || continue
    name="$(basename "$entry")"
    case "$name" in
      en|en_*|vi|vi_*) ;;
      *) rm -rf -- "$entry" ;;
    esac
  done
  rmdir --ignore-fail-on-non-empty "$locale_dir" 2>/dev/null || true
}

# Mark ELF executables and scripts executable, and strip debug/unneeded symbols
# from all ELF executables and shared libraries (--strip-unneeded preserves .dynsym).
finalize_stage_binaries() {
  local stage="$1"
  python3 - "$stage" <<'PY'
import os
import subprocess
import sys

stage = sys.argv[1]
debian_dir = os.path.join(stage, "DEBIAN")
elf_paths = []

for root, _, files in os.walk(stage):
    if root == debian_dir or root.startswith(debian_dir + os.sep):
        continue
    for name in files:
        path = os.path.join(root, name)
        if os.path.islink(path):
            continue
        try:
            with open(path, "rb") as f:
                magic = f.read(4)
        except OSError:
            continue
        if magic == b"\x7fELF":
            elf_paths.append(path)
            if not (name.endswith(".so") or ".so." in name):
                os.chmod(path, 0o755)
        elif magic.startswith(b"#!"):
            os.chmod(path, 0o755)

if elf_paths:
    # Strip in batches; ignore non-strippable or already-stripped ELF files gracefully.
    batch_size = 64
    for i in range(0, len(elf_paths), batch_size):
        batch = elf_paths[i:i + batch_size]
        res = subprocess.run(["strip", "--strip-unneeded", "--", *batch], stderr=subprocess.DEVNULL)
        if res.returncode != 0:
            for p in batch:
                subprocess.run(["strip", "--strip-unneeded", "--", p], stderr=subprocess.DEVNULL)
PY
}

# Compute Installed-Size in KiB for DEBIAN/control.
compute_installed_size() {
  local stage="$1"
  local -a size_dirs=()
  local d
  for d in usr etc lib var opt; do
    [[ -d "$stage/$d" ]] && size_dirs+=("$stage/$d")
  done
  if ((${#size_dirs[@]} > 0)); then
    du -sk "${size_dirs[@]}" | awk '{sum += $1} END {print sum}'
  else
    echo 0
  fi
}

# Build a .deb archive with normalized root ownership.
package_deb() {
  local stage="$1"
  local out_deb="$2"
  dpkg-deb --root-owner-group --build "$stage" "$out_deb"
}
