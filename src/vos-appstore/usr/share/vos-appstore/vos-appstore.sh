#!/bin/sh
set -e
cd /usr/share/vos-appstore
if [ "${1:-}" = "--all-apps" ]; then
    shift
fi
exec ./vos-all-apps "$@"
