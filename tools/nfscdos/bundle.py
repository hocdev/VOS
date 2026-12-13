"""Build a single public archive and check the catalogue against the signed pool."""
import gzip
import hashlib
from pathlib import Path
import shutil
import sqlite3
import sys
from urllib.parse import urlsplit
from zipfile import ZipFile, ZIP_STORED, ZipInfo

out = Path("build")
deb = Path(sys.argv[1])
target = out/"linux.hocdev.com-vos-full.zip"
temp = target.with_suffix(".zip.part")
with ZipFile(temp,"w",ZIP_STORED) as z:
    for part in ("nfs-full","nfscdos"):
        archive = out/f"linux.hocdev.com-{part}.zip"
        with archive.open("rb") as src:
            assert hashlib.file_digest(src,"sha256").hexdigest() == archive.with_suffix(".zip.sha256").read_text().split()[0]
        with ZipFile(archive) as src:
            for item in src.infolist():
                assert not item.filename.startswith("/") and ".." not in item.filename.split("/")
                with src.open(item) as stream, z.open(item,"w") as dest:
                    shutil.copyfileobj(stream,dest,1024*1024)
    info = ZipInfo("downloads/"+deb.name,(2026,12,14,0,0,0))
    info.create_system = 3
    info.external_attr = 0o100644 << 16
    z.writestr(info,deb.read_bytes())
with ZipFile(temp) as z:
    assert not z.testzip() and len(z.namelist()) == len(set(z.namelist()))
    index = "nfscdos/dists/3.0/softwarecenter/binary-amd64/Packages"
    data = z.read(index)
    assert gzip.decompress(z.read(index+".gz")) == data
    apps = {}
    for stanza in data.decode().strip().split("\n\n"):
        row = dict(line.split(": ",1) for line in stanza.splitlines() if line and line[0]!=' ' and ": " in line)
        name = row["Package"]
        path = "nfscdos/"+row["Filename"]
        assert name not in apps and z.getinfo(path).file_size == int(row["Size"])
        with z.open(path) as src:
            assert hashlib.file_digest(src,"sha256").hexdigest() == row["SHA256"], name
        apps[name] = (row["Version"],int(row["Size"]))
    db = sqlite3.connect(":memory:")
    db.deserialize(z.read("COS_SoftWareCenter/db/softwarecenter2.db"))
    assert db.execute("pragma integrity_check").fetchone()==("ok",)
    for n,v,size,icon in db.execute("SELECT software,cversion,size,iconPath FROM isoftware"):
        assert apps.pop(n)==(v,size),n
        assert z.getinfo(urlsplit(icon).path.lstrip("/")).file_size>0,n
    assert set(apps)=={"digimend-dkms","printer-driver-hpijs"}
    print(len(z.namelist()), "files,",db.execute("SELECT count(*) FROM isoftware").fetchone()[0],"apps")
temp.replace(target)
with target.open('rb') as f:
    digest = hashlib.file_digest(f,'sha256').hexdigest()
target.with_suffix(".zip.sha256").write_text(digest+"  "+target.name+"\n")
print(target,target.stat().st_size,digest)
