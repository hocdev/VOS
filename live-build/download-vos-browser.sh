#!/usr/bin/env bash
set -euo pipefail

repository=${1:?GitHub browser repository in OWNER/REPO form}
release_tag=${2:?GitHub release tag}
asset=${3:?Browser DEB asset name}
destination=${4:?Package download directory}
[[ "$asset" =~ ^vos-browser_.+_amd64\.deb$ ]] || { echo "ERROR: Invalid browser asset name." >&2; exit 1; }

mkdir -p "$destination"
temporary="$(mktemp -d)"
trap 'rm -rf -- "$temporary"' EXIT
gh release download "$release_tag" --repo "$repository" --dir "$temporary" \
    --pattern "$asset" --pattern "$asset.sha256"
read -r checksum checked_asset < "$temporary/$asset.sha256"
checked_asset=${checked_asset#\*}
if [[ ! "$checksum" =~ ^[[:xdigit:]]{64}$ || "$checked_asset" != "$asset" ]]; then
    echo "ERROR: Invalid VOS Browser checksum file." >&2
    exit 1
fi
(cd "$temporary" && sha256sum --check "$asset.sha256")
install -m 0644 "$temporary/$asset" "$destination/$asset"
version=${asset#vos-browser_}
version=${version%_amd64.deb}
if [[ "$(dpkg-deb -f "$destination/$asset" Package)" != vos-browser ||
      "$(dpkg-deb -f "$destination/$asset" Version)" != "$version" ||
      "$(dpkg-deb -f "$destination/$asset" Architecture)" != amd64 ]]; then
    echo "ERROR: Invalid VOS Browser package metadata." >&2
    exit 1
fi
