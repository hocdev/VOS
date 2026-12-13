#!/usr/bin/env bash
# Run from the website document root. Supply the ZIP path as the only argument.
set -euo pipefail
zip=$(realpath "${1:?Usage: bash install.sh /path/to/linux.hocdev.com-nfs-api.zip}")
test -f COS_SoftWareCenter/db/softwarecenter2.db || { echo "Run from the website DocumentRoot"; exit 1; }
unzip -tq "$zip"
backup=$(mktemp -d /var/tmp/vos-api-backup.XXXXXXXX)
echo "Backup: $backup"
files=(COS_SoftWareCenter/software/checkNet COS_SoftWareCenter/software/advertise/queryAllList
       COS_SoftWareCenter/db/1710238809060/cdos COS_SoftWareCenter/backupImg/1710238809060/cdos)
for path in "${files[@]}"; do
  if [[ -L "$path" ]]; then echo "Unexpected link: $path"; exit 1; fi
done
while IFS= read -r path; do
  case "$path" in
    COS_SoftWareCenter/*|softcenter-conf-server/*) ;;
    *) echo "Unexpected ZIP entry: $path"; exit 1 ;;
  esac
  [[ "$path" != *..* && ! -L "$path" ]] || exit 1
  if [[ -f "$path" ]]; then cp -p --parents "$path" "$backup"; fi
done < <(unzip -Z1 "$zip")
for path in "${files[@]}"; do
  if [[ -f "$path" ]]; then
    mkdir -p "$backup/$(dirname "$path")"
    mv -- "$path" "$backup/$path"
  fi
done
umask 022
unzip -oq "$zip"
echo 'API installed. Test /COS_SoftWareCenter/software/searchSoftware/index.php?keyword=vlc'
