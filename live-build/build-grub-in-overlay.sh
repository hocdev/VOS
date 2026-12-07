#!/bin/bash
set -euo pipefail

exec unshare --mount --propagation private bash -eu -c '
    program=$1
    shift
    root=$(realpath chroot)
    packages=chroot.installed_tmp_pkgs
    test ! -e "$packages"
    # Use the build volume for the writable layer. Inside Docker, /tmp can
    # be on the container overlay, which cannot serve as an OverlayFS upperdir.
    scratch=$(mktemp -d "${root%/*}/.grub-overlay.XXXXXXXX")
    overlay=false
    cleanup() {
        if "$overlay"; then
            umount -R "$root" || return
        fi
        for name in sys proc dev/pts dev; do
            if mountpoint -q "$scratch/mounts/$name"; then
                umount "$scratch/mounts/$name" || return
            fi
        done
        if mountpoint -q "$scratch/lower"; then
            umount -R "$scratch/lower" || return
        fi
        rm -f "$packages"
        rm -rf "$scratch"
    }
    trap cleanup EXIT
    mkdir "$scratch/lower" "$scratch/upper" "$scratch/work" "$scratch/mounts"
    mount --bind "$root" "$scratch/lower"

    for name in dev dev/pts proc sys; do
        if mountpoint -q "$root/$name"; then
            mkdir -p "$scratch/mounts/$name"
            mount --bind "$root/$name" "$scratch/mounts/$name"
        fi
    done
    mount -t overlay overlay -o "lowerdir=$scratch/lower,upperdir=$scratch/upper,workdir=$scratch/work" "$root"
    overlay=true
    for name in dev dev/pts proc sys; do
        if mountpoint -q "$scratch/mounts/$name"; then
            mount --bind "$scratch/mounts/$name" "$root/$name"
            umount "$scratch/mounts/$name"
        fi
    done
    sh "$program" "$@"
' grub-overlay "$@"
