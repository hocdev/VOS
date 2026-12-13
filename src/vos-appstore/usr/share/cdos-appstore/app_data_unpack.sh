#!/bin/sh
set -eu
cd "$1"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
case "$2" in
  softcenterdbs.tar.gz)
    for file in softwarecenter2.db drivecenter2.db softwarecenter3.db; do
      if [ "$file" = softwarecenter3.db ] && ! tar -tzf "$2" "dbs/$file" >/dev/null 2>&1; then
        continue
      fi
      tar -xOzf "$2" "dbs/$file" > "$work/$file"
      python3 - "$work/$file" <<'PY'
import sqlite3, sys
db = sqlite3.connect("file:" + sys.argv[1] + "?mode=ro", uri=True)
if not db.execute("SELECT 1 FROM sqlite_master WHERE type='table'").fetchone() or db.execute("PRAGMA quick_check").fetchone() != ("ok",):
    sys.exit(1)
PY
    done
    install -m 0644 "$work"/*.db ./
    ;;
  images.tar.gz)
    tar -xzf "$2" --no-same-owner --no-same-permissions -C "$work" icon/1
    find "$work/icon/1" -maxdepth 1 -type f -exec install -m 0644 -t data/images -- {} +
    ;;
  *) exit 1 ;;
esac
rm -f -- "$2"
