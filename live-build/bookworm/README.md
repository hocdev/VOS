# Debian Bookworm live-build compatibility

These scripts are based on Debian live-build `20230502`.

- `chroot_dpkg` and `chroot_hostname` register dpkg diversions separately from the file operations so that the executable can be replaced atomically on overlay filesystems.
- `isolated/binary_grub-efi` omits package removal because the EFI step runs inside a disposable OverlayFS layer. The wrapper starts that step using `build-grub-in-overlay.sh`.

The runner mounts these copies over the Debian scripts in its private mount namespace.
