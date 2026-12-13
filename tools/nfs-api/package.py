"""Generate VOS API directory entry points and deterministic ZIP files."""
import hashlib
import re
import shutil
import sys
from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

base = Path(__file__).resolve().parent
public = base / 'public'
out = base.parents[1] / 'build'
out.mkdir(exist_ok=True)
routes = (base / 'endpoints.txt').read_text().splitlines()
assert len(routes) == len(set(routes))
files = ['COS_SoftWareCenter/api.php', 'COS_SoftWareCenter/ServerConfig.ini',
         'COS_SoftWareCenter/.htaccess', 'softcenter-conf-server/.htaccess']
for route in routes:
    assert re.fullmatch(r'[A-Za-z0-9_./-]+',route) and '..' not in route
    name = route + '/index.php'
    entry = public / name
    entry.parent.mkdir(parents=True, exist_ok=True)
    entry.write_text(f"""<?php
declare(strict_types=1);
const VOS_ENDPOINT = '/{route}';
require dirname(__DIR__, {len(route.split('/'))}) . '/COS_SoftWareCenter/api.php';
""", newline="\n")
    files.append(name)

# Optional Apache VirtualHost mapping for clients that don't follow redirects.
alias = ['# Replace /var/www/linux.hocdev.com with the actual DocumentRoot.',
         '# Include inside the HTTPS VirtualHost, before any catch-all Alias.']
for route in routes:
    pattern = route.replace('.',r'\.')
    alias.append(f'AliasMatch "^/{pattern}/?$" "/var/www/linux.hocdev.com/{route}/index.php"')
(out / 'vos-appstore-aliases.conf').write_text('\n'.join(alias)+'\n')

for full in ((False,) if '--api-only' in sys.argv else (False, True)):
    dest = out / ('linux.hocdev.com-nfs-full.zip' if full else 'linux.hocdev.com-nfs-api.zip')
    with ZipFile(dest, 'w', compression=ZIP_DEFLATED) as z:
        if full:
            with ZipFile(out/'linux.hocdev.com-vos-catalog.zip') as data:
                for item in data.infolist():
                    if item.filename in routes or item.filename in files:
                        continue
                    with data.open(item) as src, z.open(item,'w') as dst:
                        shutil.copyfileobj(src,dst)
        for name in files:
            info = ZipInfo(name, (2026,12,14,0,0,0))
            info.create_system = 3
            info.external_attr = 0o100644 << 16
            z.writestr(info, (public/name).read_bytes(),compress_type=ZIP_DEFLATED)
    with ZipFile(dest) as z:
        assert not z.testzip()
        names = set(z.namelist())
        assert not names.intersection(routes)
        assert set(files) <= names and len(names) == len(z.namelist())
        print(dest.name,len(names),dest.stat().st_size,flush=True)
    with dest.open('rb') as stream:
        digest = hashlib.file_digest(stream,'sha256').hexdigest()
    dest.with_suffix('.zip.sha256').write_text(f'{digest}  {dest.name}\n')
