import subprocess,json,tarfile,os,re,multiprocessing as mp
m=json.load(open('manifest.json'))
def scan(n):
 path='site/nfscdos/pool/softwarecenter/'+n[0]+'/'+m[n][0].split('/')[-1]
 bins=[];apps=[]
 with subprocess.Popen(['dpkg-deb','--fsys-tarfile',path],stdout=subprocess.PIPE) as p:
  with tarfile.open(fileobj=p.stdout,mode='r|') as t:
   for f in t:
    if f.name.startswith(('./usr/bin/','./usr/games/')) and not f.isdir():bins.append(f.name[1:])
    if f.name.startswith('./usr/share/applications/') and f.name.endswith('.desktop') and f.isfile():
     data=t.extractfile(f).read().decode(errors='replace')
     look=lambda k:next((e[len(k)+1:] for e in data.splitlines() if e.startswith(k+'=')),'')
     if look("NoDisplay")!='true':apps.append([look('Name'),look('Exec'),look('Terminal')])
  p.stdout.read()
 assert not p.returncode,n
 return n,[bins,apps]
with mp.Pool(3) as pool:json.dump(dict(pool.imap_unordered(scan,m)),open('exec.json','w'))
