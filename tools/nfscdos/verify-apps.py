"""Simulate independent APT transactions against a prepared VOS desktop status."""
import apt_pkg
import json
import multiprocessing as mp
import sys
import subprocess
import tempfile
from pathlib import Path

apt_pkg.init_config()
apt_pkg.read_config_file(apt_pkg.config, sys.argv[1])
apt_pkg.init_system()
cache = apt_pkg.Cache(None)
dep = apt_pkg.DepCache(cache)
assert dep.broken_count == 0
manifest = json.loads(Path("manifest.json").read_text())
desktop = Path(apt_pkg.config.find_file("Dir::State::status")).read_bytes()
installed = {}
for filename in Path(sys.argv[3]).glob("*_Packages"):
    with filename.open("rb") as f:
        for entry in apt_pkg.TagFile(f):
            key = (entry["Package"], entry["Version"], entry["Architecture"])
            installed[key] = ("Status: install ok installed\n" + str(entry).strip() + "\n\n").encode()

def check(name):
    pkg = cache[name]
    version = dep.get_candidate_ver(pkg)
    if not version or version.ver_str != manifest[name][1]:
        return name, "candidate mismatch", 0
    if pkg.current_ver:
        dep.mark_delete(pkg)
        if dep.broken_count or dep.del_count != 1:
            return name, "desktop depends on it", 0
        dep.mark_keep(pkg)
    dep.mark_install(pkg, True, True)
    if dep.broken_count or dep.del_count or not (pkg.current_ver or dep.marked_install(pkg)):
        return name, "install conflict", 0
    size = dep.deb_size
    # Test removal against an installed state, not cancellation of an install.
    added = set()
    with tempfile.NamedTemporaryFile() as status:
        status.write(desktop)
        for change in cache.packages:
            if not dep.marked_install(change):
                continue
            v = dep.get_candidate_ver(change)
            status.write(installed[change.name, v.ver_str, v.arch])
            added.add(change.name)
        if len(added) != dep.inst_count:
            return name, "changes installed package", size
        status.flush()
        run = subprocess.run(["apt-get","-s","-o","Dir::State::status="+status.name,
            "-o","Dir::Etc::sourcelist=-","-o","Dir::Etc::sourceparts=-",
            "-o","Dir::Cache::pkgcache=","-o","Dir::Cache::srcpkgcache=",
            "remove","--",name], capture_output=True, text=True)
        gone = {line.split()[1] for line in run.stdout.splitlines() if line.startswith("Remv ")}
        if run.returncode or name not in gone or gone - added - {name}:
            return name, "removal conflict", size
    return name, "ok", size

if __name__ == "__main__":
    with mp.get_context('fork').Pool(4, maxtasksperchild=1) as pool:
        rows = list(pool.imap(check, manifest, chunksize=1))
    Path(sys.argv[2]).write_text(json.dumps(rows))
    print(len(rows), [r for r in rows if r[1]!='ok'][:25])
