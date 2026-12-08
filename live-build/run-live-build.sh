#!/bin/bash
set -euo pipefail

# Keep the Bookworm compatibility scripts private to this invocation.
export VOS_LIVE_BUILD_DIR
VOS_LIVE_BUILD_DIR=$(cd "$(dirname "$0")" && pwd)
exec unshare --mount --propagation private bash -eu -c '
    scripts=/usr/lib/live/build
    staged=$(mktemp -d)
    names=(bootstrap chroot_dpkg chroot_hostname chroot_prep binary_grub-efi)
    mounted=()
    cleanup() {
        for name in "${mounted[@]}"; do
            umount "$scripts/$name"
        done
        for name in "${names[@]}"; do
            rm -f "$staged/$name"
        done
        rmdir "$staged"
    }
    trap cleanup EXIT

    for name in "${names[@]}"; do
        install -m 0755 "$VOS_LIVE_BUILD_DIR/bookworm/$name" "$staged/$name"
        mount --bind "$staged/$name" "$scripts/$name"
        mounted+=("$name")
    done
    lb "$@"
' live-build "$@"
