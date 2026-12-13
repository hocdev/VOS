#!/bin/sh
set -e
cd /usr/share/cdos-appstore
export LD_LIBRARY_PATH=/usr/lib/vos-appstore
exec ./cdos-appstore "$@"
