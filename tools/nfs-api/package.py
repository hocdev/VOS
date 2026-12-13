"""Build both deployment ZIPs from the existing NFS data archive."""
import hashlib
import json
import shutil
import sqlite3
import subprocess
import sys
import tempfile
from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

public = Path(__file__).resolve().parent / 'public'
out = public.parents[2] / 'build'
data = out / 'linux.hocdev.com-nfs-appstore.zip'
prefix = 'COS_SoftWareCenter/'


def snapshots():
    # Run the same handlers as the online API against the deployed catalogue.
    with tempfile.TemporaryDirectory() as tmp, ZipFile(data) as assets:
        root = Path(tmp)
        script = root / prefix / 'api.php'
        script.parent.mkdir()
        shutil.copyfile(public / prefix / 'api.php', script)
        for name in ('cos_softwarecenter', 'softwarecenter2', 'drivecenter2'):
            assets.extract(prefix + 'db/' + name + '.db', root)
        db = sqlite3.connect(root / prefix / 'db/cos_softwarecenter.db')
        try:
            for img, in db.execute('SELECT img FROM cos_software_advertise WHERE archId=1 AND status=1'):
                if img and 'images_64/' + img in assets.namelist():
                    assets.extract('images_64/' + img, root)
        finally:
            db.close()
        for route in ('software/checkNet', 'software/advertise/queryAllList'):
            path = prefix + route
            raw = subprocess.check_output([
                'php', '-r', '$_SERVER["REQUEST_URI"]=$argv[1]; require $argv[2];',
                '/' + path, str(script)
            ])
            obj = json.loads(raw)
            if obj.get('code') != 200 or not obj.get('success') or not obj.get('result'):
                raise ValueError(path)
            if route.endswith('queryAllList'):
                for ad in obj['result']:
                    if not ad['img'].startswith('https://linux.hocdev.com/images_64/'):
                        raise ValueError(ad['img'])
            dest = public / path
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(raw)


snapshots()
for full in ((False,) if '--api-only' in sys.argv else (False, True)):
    name = 'linux.hocdev.com-nfs-full.zip' if full else 'linux.hocdev.com-nfs-api.zip'
    dest = out / name
    if full:
        shutil.copyfile(data, dest)
    with ZipFile(dest, 'a' if full else 'w', compression=ZIP_DEFLATED) as z:
        for f in sorted(public.rglob('*')):
            if f.is_file():
                info = ZipInfo(f.relative_to(public).as_posix(), (2026, 12, 14, 0, 0, 0))
                info.create_system = 3
                info.external_attr = 0o100644 << 16
                z.writestr(info, f.read_bytes(), compress_type=ZIP_DEFLATED)
    with ZipFile(dest) as z:
        assert not z.testzip()
        assert len(set(z.namelist())) == len(z.namelist())
        assert 'softcenter-conf-server/.htaccess' in z.namelist()
        assert 'COS_SoftWareCenter/.htaccess' in z.namelist()
        assert json.loads(z.read(prefix+'software/checkNet'))['result'] is True
        assert json.loads(z.read(prefix+'software/advertise/queryAllList'))['result']
        print(name, len(z.namelist()), dest.stat().st_size, flush=True)
    with dest.open('rb') as stream:
        digest = hashlib.file_digest(stream, 'sha256').hexdigest()
    dest.with_suffix('.zip.sha256').write_text(f'{digest}  {name}\n')
