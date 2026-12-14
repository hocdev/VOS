"""Rebuild the VOS catalogues from the original data ZIP. Run from the repo root."""
import csv
import hashlib
import io
import json
from pathlib import Path
import shutil
import sqlite3
import sys
import tarfile
import tempfile
from urllib.parse import urlsplit
from zipfile import ZipFile, ZIP_DEFLATED, ZIP_STORED

out = Path("build")
app = Path("src/vos-appstore/usr/share/cdos-appstore")
prefix = "COS_SoftWareCenter/"
blocked = set(Path(__file__).with_name("domestic-packages.txt").read_text().split())
target = out / "linux.hocdev.com-vos-catalog.zip"
release = Path(sys.argv[1])
packages = json.loads((release/"approved.json").read_text())


def pack(items):
    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode="w:gz", compresslevel=3) as archive:
        for name, data in items:
            entry = tarfile.TarInfo(name)
            entry.size = len(data)
            archive.addfile(entry, io.BytesIO(data))
    return buf.getvalue()


def clean(folder, source):
    for name in ("softwarecenter2.db", "cos_softwarecenter.db", "drivecenter2.db"):
        (folder/name).write_bytes(source.read(prefix+"db/"+name))
    db = sqlite3.connect(folder/"cos_softwarecenter.db")
    db.execute("ATTACH ? AS localcat", (str(folder/"softwarecenter2.db"),))
    db.execute("ATTACH ? AS drivers", (str(folder/"drivecenter2.db"),))
    rows = db.execute("SELECT id,software,title FROM cos_software UNION SELECT id,software,title FROM isoftware").fetchall()
    local = db.execute("SELECT id,software,title FROM isoftware").fetchall()
    selected = {i:n for i,n,t in local if n in packages}
    assert set(selected.values()) == set(packages) and blocked.isdisjoint(packages)
    assert len(set(p["name"] for p in packages.values())) == len(selected)
    removed = [(i,n,t) for i,n,t in rows if i not in selected]
    ids = {i for i,n,t in removed}
    assert ids.isdisjoint(selected)
    db.execute("CREATE TEMP TABLE excluded(id INTEGER PRIMARY KEY)")
    db.executemany("INSERT INTO excluded VALUES(?)", [(i,) for i in ids])
    media = set()
    for table, col in (("advertise","img"), ("recommend","img"), ("image","url")):
        media.update(r[0] for r in db.execute(f"SELECT {col} FROM cos_software_{table} WHERE softwareId IN excluded"))
    for table in ("advertise","recommend","image","comment","group_software","arch_software"):
        db.execute(f"DELETE FROM cos_software_{table} WHERE softwareId IN excluded")
    count = db.execute("DELETE FROM isoftware WHERE id IN excluded").rowcount
    db.execute("DELETE FROM cos_software WHERE id IN excluded")
    for i,original in selected.items():
        p = packages[original]
        for table in ("isoftware","cos_software"):
            db.execute(f"UPDATE {table} SET software=?, cversion=?, size=?, cmd=? WHERE id=?",
                       (p["name"], p["version"], p["bytes"], p["cmd"], i))
        if p["label"]:
            db.execute("UPDATE isoftware SET en_name=? WHERE id=?", (p["label"],i))
            db.execute("UPDATE cos_software SET entitle=? WHERE id=?", (p["label"],i))
    db.execute("""INSERT INTO cos_software(id,software,title,entitle,size,cversion,cmd,status,categoryId)
                  SELECT id,software,title,en_name,size,cversion,cmd,status,categoryId FROM isoftware
                  WHERE id NOT IN (SELECT id FROM cos_software)""")
    for table, fields in (
        ("main.cos_software", ("score", "ratercount", "star")),
        ("main.cos_software_comment", ("star",)),
        ("main.drive_info", ("star",)),
        ("localcat.isoftware", ("score", "ratercount")),
        ("drivers.drive_info", ("star",)),
    ):
        schema, name = table.split(".")
        columns = {row[1] for row in db.execute(f"PRAGMA {schema}.table_info({name})")}
        for field in fields:
            if field in columns:
                db.execute(f"ALTER TABLE {table} DROP COLUMN {field}")
    db.execute("UPDATE localcat.version SET version=1797206400000")
    assert db.execute("SELECT COUNT(*) FROM cos_software").fetchone()[0] == len(selected)
    for table, col in (("advertise","img"), ("recommend","img"), ("image","url"),
                       ("group","image"), ("group","icon"), ("group","checkedIcon")):
        media.difference_update(r[0] for r in db.execute(f"SELECT {col} FROM cos_software_{table}"))
    db.commit()
    for schema in ("main","localcat","drivers"):
        db.execute("VACUUM "+schema)
        assert db.execute(f"PRAGMA {schema}.integrity_check").fetchone() == ("ok",)
    keep = {urlsplit(p).path.lstrip("/") for p, in db.execute(
        "SELECT iconPath FROM isoftware UNION SELECT iconPath FROM drivers.drive_info") if p}
    paths = {"images_64/"+p for p in media if p}
    paths.update(n for n in source.namelist() if n.startswith("images_64/icon/") and n not in keep)
    paths.intersection_update(source.namelist())
    assert not (keep & paths)
    print(len(ids),"removed ids",count,"removed amd64 rows",len(paths),"removed assets")
    print("remaining",db.execute("SELECT count(*) FROM isoftware").fetchone()[0])
    db.close()
    with (out/"vos-removed-apps.csv").open("w",encoding="utf-8-sig",newline="") as f:
        writer = csv.writer(f)
        writer.writerow(["Package","Title","ID"])
        writer.writerows(sorted((n,t,i) for i,n,t in removed))
    return paths, keep


with tempfile.TemporaryDirectory() as tmp, ZipFile(out/"linux.hocdev.com-nfs-appstore.zip") as source:
    folder = Path(tmp)
    paths, keep = clean(folder, source)
    icons = sorted(n for n in source.namelist() if n.startswith("images_64/icon/") and n not in paths)
    backups = {
        "db": ("softcenterdbs.tar.gz", pack(("dbs/"+n,(folder/n).read_bytes()) for n in ("softwarecenter2.db","drivecenter2.db"))),
        "backupImg": ("images.tar.gz", pack((n.removeprefix("images_64/"),source.read(n)) for n in icons))
    }
    with ZipFile(target,"w",ZIP_DEFLATED,compresslevel=3) as z:
        for name in source.namelist():
            if name.startswith("images_64/") and name not in paths:
                z.writestr(name,source.read(name))
        for file in folder.glob("*.db"):
            z.write(file,prefix+"db/"+file.name)
        for part,(name,data) in backups.items():
            z.writestr(prefix+part+"/"+name,data,compress_type=ZIP_STORED)
        for entry in z.infolist():
            entry.create_system = 3
            entry.external_attr = 0o100644 << 16
    with ZipFile(target) as z:
        assert z.testzip() is None
        # The current PHP API serves the archives through cdos/index.php.
        legacy = {prefix+part+"/1710238809060/cdos" for part in backups}
        assert keep <= set(z.namelist()) and set(source.namelist())-set(z.namelist()) == paths | legacy
        expected = {n: hashlib.sha256(z.read(n)).hexdigest() for n in z.namelist() if n.startswith(prefix)}
        obsolete = {n: hashlib.sha256(source.read(n)).hexdigest() for n in sorted(paths)}
        script = Path(__file__).with_name("archive-icons.py").read_text()
        script += '\nif __name__ == "__main__":\n    run(' + json.dumps(expected,indent=4)
        script += ',' + json.dumps(obsolete,indent=4) + ')\n'
        (out/"vos-archive-icons.py").write_text(script)
        with tarfile.open(fileobj=z.open(prefix+"backupImg/images.tar.gz"),mode="r|gz") as tar:
            assert {"images_64/"+m.name for m in tar} == set(icons)
    for name in ("softwarecenter2.db","cos_softwarecenter.db"):
        shutil.copyfile(folder/name,app/name)
    for part,(name,data) in backups.items():
        dest = out/"linux.hocdev.com"/prefix/part/name
        dest.parent.mkdir(parents=True,exist_ok=True)
        dest.write_bytes(data)
    (out/"vos-obsolete-images.txt").write_text("\n".join(sorted(paths))+"\n",newline="\n")
    with target.open("rb") as f:
        digest = hashlib.file_digest(f,"sha256").hexdigest()
    target.with_suffix(".zip.sha256").write_text(digest+"  "+target.name+"\n")
    print(target, digest)
