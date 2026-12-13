"""Resume downloads using SHA256 and sizes from authenticated Debian indexes."""
from concurrent.futures import ThreadPoolExecutor, as_completed
import hashlib
from http.client import HTTPSConnection
import json
import os
from pathlib import Path
import threading
import time
from urllib.parse import urlsplit

work = Path('/var/local/vos-apt')
pool = work / 'site/nfscdos/pool/softwarecenter'
manifest = json.loads((work/'manifest.json').read_text())
local = threading.local()


def fetch_part(url, path, start, stop, size):
    remote = urlsplit(url)
    if remote.scheme != 'https' or remote.hostname != 'deb.debian.org':
        raise ValueError(url)
    for attempt in range(5):
        try:
            if not getattr(local, 'conn', None):
                local.conn = HTTPSConnection('deb.debian.org', timeout=45)
            headers = {} if start == 0 and stop == size else {'Range': f'bytes={start}-{stop-1}'}
            local.conn.request('GET', remote.path, headers=headers)
            r = local.conn.getresponse()
            if headers:
                if r.status != 206 or r.getheader('Content-Range') != f'bytes {start}-{stop-1}/{size}':
                    raise IOError(f'Range error {r.status}')
            elif r.status != 200:
                raise IOError(f'HTTP {r.status}')
            with path.open('r+b') as out:
                out.seek(start)
                while chunk := r.read(128 * 1024):
                    if out.tell() + len(chunk) > stop:
                        raise IOError('Oversized response')
                    out.write(chunk)
                if out.tell() != stop:
                    raise IOError('Short response')
            return
        except Exception:
            if getattr(local,'conn',None):
                local.conn.close()
            local.conn = None
            if attempt == 4:
                raise
            time.sleep(2**attempt)


def valid(path, size, sha):
    if not path.exists() or path.stat().st_size != size:
        return False
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest() == sha


jobs = {}
pending = {}
with ThreadPoolExecutor(10) as workers:
    for n,(url,ver,sha,size) in sorted(manifest.items(),key=lambda x:-x[1][3]):
        path = pool/n[0]/url.split('/')[-1]
        if valid(path,size,sha):
            continue
        path.parent.mkdir(exist_ok=True,parents=True)
        tmp = path.with_suffix('.deb.tmp')
        tmp.touch()
        start = tmp.stat().st_size
        if start >= size or start < 1024*1024:
            start = 0
        with tmp.open('r+b') as f:
            f.truncate(start)
        chunks = list(range(start,size,8*1024*1024))
        pending[path] = len(chunks)
        for pos in chunks:
            task = workers.submit(fetch_part,url,tmp,pos,min(size,pos+8*1024*1024),size)
            jobs[task] = (tmp,path,size,sha)
    print('Pending',len(pending),flush=True)
    for job in as_completed(jobs):
        tmp,path,size,sha = jobs[job]
        try:
            job.result()
        except Exception as exc:
            print('Retry needed',path.name,exc,flush=True)
            continue
        pending[path] -= 1
        if pending[path] == 0:
            if not valid(tmp,size,sha):
                raise ValueError(f'Checksum mismatch {tmp}')
            os.replace(tmp,path)
            del pending[path]
            if len(pending)%100 == 0:
                print('Remaining',len(pending),flush=True)
if pending:
    raise SystemExit(f'Incomplete packages: {list(pending)}')
