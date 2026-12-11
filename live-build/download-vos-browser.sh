#!/usr/bin/env bash
set -euo pipefail

version_file="$(dirname "$0")/vos-browser.version"
version="$(cat "$version_file")"
repository=${1:?GitHub browser repository in OWNER/REPO form}
destination=${2:?Package download directory}
asset="vos-browser_${version}_amd64.deb"

mkdir -p "$destination"
temporary="$(mktemp -d)"
trap 'rm -rf -- "$temporary"' EXIT

gh release download "v$version" --repo "$repository" --dir "$temporary" \
    --pattern "$asset" --pattern "$asset.sha256"
read -r expected filename < "$temporary/$asset.sha256"
filename=${filename#\*}
if [[ ! "$expected" =~ ^[[:xdigit:]]{64}$ || "$filename" != "$asset" ]]; then
    echo "ERROR: Invalid release checksum for $asset." >&2
    exit 1
fi
(
    cd "$temporary"
    printf '%s  %s\n' "$expected" "$asset" | sha256sum --check -
)
install -m 0644 "$temporary/$asset" "$destination/$asset"
