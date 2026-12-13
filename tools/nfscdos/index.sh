#!/bin/bash
# Run under WSL with the Debian-verified download manifest and a dedicated key.
set -euo pipefail
work=${1:-/var/local/vos-apt}
root=$(cd "$(dirname "$0")/../.." && pwd)
export GNUPGHOME=/root/.gnupg-vos-nfscdos
export LC_ALL=C
key=$(cat "$work/keyid")
cd "$work/site/nfscdos"
cp "$root/src/vos-appstore/usr/share/keyrings/vos-nfscdos.gpg" .
gpg --export "$key" | cmp - vos-nfscdos.gpg
dist=dists/3.0
bin="$dist/softwarecenter/binary-amd64"
mkdir -p "$bin"
apt-ftparchive packages pool/softwarecenter > "$bin/Packages"
python3 - "$work/manifest.json" "$bin/Packages" <<'PY'
import apt_pkg, json, sys
from pathlib import Path
manifest = json.load(open(sys.argv[1]))
seen = set()
with open(sys.argv[2]) as index:
    for row in apt_pkg.TagFile(index):
        n = row['Package']
        url, version, sha, size = manifest[n]
        if (n in seen or row['Version'] != version or row['SHA256'] != sha
                or row['Architecture'] not in ('amd64','all') or int(row['Size']) != size
                or Path(row['Filename']).name != url.split('/')[-1]):
            raise ValueError(n)
        seen.add(n)
if seen != set(manifest):
    raise ValueError(sorted(set(manifest)-seen))
print('Verified packages:',len(seen))
PY
gzip -9nc "$bin/Packages" > "$bin/Packages.gz"
xz -T2 -9c "$bin/Packages" > "$bin/Packages.xz"
apt-ftparchive -o APT::FTPArchive::Release::Origin=VOS \
    -o APT::FTPArchive::Release::Label="VOS App Store" \
    -o APT::FTPArchive::Release::Suite=3.0 \
    -o APT::FTPArchive::Release::Codename=3.0 \
    -o APT::FTPArchive::Release::Architectures=amd64 \
    -o APT::FTPArchive::Release::Components=softwarecenter \
    release "$dist" > "$work/Release.new"
mv "$work/Release.new" "$dist/Release"
gpg --batch --yes --local-user "$key" --digest-algo SHA256 --clearsign -o "$dist/InRelease" "$dist/Release"
gpg --batch --yes --local-user "$key" --digest-algo SHA256 -abs -o "$dist/Release.gpg" "$dist/Release"
gpgv --keyring "$PWD/vos-nfscdos.gpg" "$dist/InRelease"
gpgv --keyring "$PWD/vos-nfscdos.gpg" "$dist/Release.gpg" "$dist/Release"
