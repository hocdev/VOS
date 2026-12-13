"""Export only the signed public repository and separate catalogue reports."""
import csv
import hashlib
import json
from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_STORED

import sys
work = Path(sys.argv[1] if len(sys.argv) > 1 else '/var/local/vos-apt')
build = Path(__file__).resolve().parents[2] / 'build'
repo = work / 'site/nfscdos'
manifest = json.loads((work / 'manifest.json').read_text())
missing = json.loads((work / 'missing.json').read_text())
files = [repo / 'vos-nfscdos.gpg']
dist = repo / 'dists/3.0'
files.extend(dist / name for name in ['InRelease', 'Release', 'Release.gpg'])
files.extend(dist / 'softwarecenter/binary-amd64' / name
             for name in ['Packages', 'Packages.gz', 'Packages.xz'])
with (build / 'nfscdos-packages.csv').open('w', newline='', encoding='utf-8-sig') as out:
    writer = csv.writer(out)
    writer.writerow(['Package', 'Version', 'Bytes', 'SHA256', 'Debian URL'])
    for name, (url, version, digest, size) in sorted(manifest.items()):
        f = repo / 'pool/softwarecenter' / name[0] / url.rsplit('/', 1)[1]
        if f.stat().st_size != size:
            raise ValueError(name)
        files.append(f)
        writer.writerow([name, version, size, digest, url])
with (build / 'nfscdos-unmatched.csv').open('w', newline='', encoding='utf-8-sig') as out:
    writer = csv.writer(out)
    writer.writerow(['Catalogue', 'Package'])
    writer.writerows(missing)
archive = work / 'linux.hocdev.com-nfscdos.zip'
with ZipFile(archive, 'w', compression=ZIP_STORED) as z:
    for f in files:
        entry = ZipInfo.from_file(f, f.relative_to(repo.parent).as_posix())
        entry.external_attr = 0o100644 << 16
        with f.open('rb') as src, z.open(entry, 'w') as dst:
            while chunk := src.read(1024 * 1024):
                dst.write(chunk)
with ZipFile(archive) as z:
    if len(z.namelist()) != len(files) or z.testzip() is not None:
        raise ValueError('Invalid ZIP')
print('ZIP verified',len(files),archive.stat().st_size,flush=True)
sha = hashlib.sha256()
dest = build / archive.name
with archive.open('rb') as src, dest.with_suffix('.zip.part').open('wb') as dst:
    while chunk := src.read(4 * 1024 * 1024):
        sha.update(chunk)
        dst.write(chunk)
dest.with_suffix('.zip.part').replace(dest)
dest.with_suffix('.zip.sha256').write_text(f'{sha.hexdigest()}  {archive.name}\n')
print(sha.hexdigest(), flush=True)
