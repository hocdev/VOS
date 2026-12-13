"""Run after extracting the new catalogue, from the website document root."""
from pathlib import Path
import hashlib
import shutil
import tempfile


def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1048576), b""):
            h.update(chunk)
    return h.hexdigest()


def run(expected, obsolete):
    root = Path.cwd().resolve()
    for name, checksum in expected.items():
        if digest(root/name) != checksum:
            raise SystemExit("Upload the new catalogue first: " + name)
    backup = Path(tempfile.mkdtemp(prefix="vos-old-images-",dir="/var/tmp"))
    print("Backup:", backup)
    moved = 0
    for name, checksum in obsolete.items():
        src = root/name
        if not src.is_file():
            continue
        if not name.startswith("images_64/") or src.resolve() != src or digest(src) != checksum:
            print("Skipped changed file:", src)
            continue
        dest = backup/name
        dest.parent.mkdir(parents=True,exist_ok=True)
        shutil.move(str(src),str(dest))
        moved += 1
    print("Archived:", moved)
