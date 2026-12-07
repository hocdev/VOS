# Debian Bookworm live-build compatibility

These scripts are based on Debian live-build `20230502`.

- `chroot_dpkg` and `chroot_hostname` register dpkg diversions separately from the file operations so that the executable can be replaced atomically on overlay filesystems.
- `chroot_prep` removes the Debian chroot marker during binary cleanup only when its setup stage ran.
- `isolated/binary_grub-efi` omits package removal because the EFI step runs inside a disposable OverlayFS layer. The wrapper starts that step using `build-grub-in-overlay.sh`.

The runner mounts these copies over the Debian scripts in its private mount namespace.

The `packages` directory contains maintainer-script fixes for the affected Bookworm revisions. The build retrieves the Debian packages through APT, applies the patches, and adds the resulting packages to the temporary ISO build repository.
