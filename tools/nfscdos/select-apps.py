"""Select installable amd64 apps and stage the exact Debian packages for signing."""
import csv
import json
from pathlib import Path
import re
import sqlite3
import sys

work = Path(sys.argv[1]).resolve()
stage = work/'release'
stage.mkdir(exist_ok=True)
manifest = json.loads((work/'manifest.json').read_text())
checks = {n:r for n,r,_ in json.loads((work/'valid.json').read_text())}
assert set(checks) == set(manifest)
desktop = json.loads((work/'exec.json').read_text())
aliases = dict(l.split() for l in Path(__file__).with_name('aliases.txt').read_text().splitlines())
real = set((work/'quick').read_text().split())
assert real == {line.split()[0] for line in (work/'installed.txt').read_text().splitlines()
                if line.endswith(' installed')}
assert not (work/'audit').read_text().strip()
assert not any(s.endswith(' installed') for s in (work/'removed.txt').read_text().splitlines())
assert real <= {s.split()[1] for s in (work/'removal-plan').read_text().splitlines() if s.startswith('Remv ')}
assert 'End-Date:' in (work/'root/var/log/apt/history.log').read_text()
approved = {}
report = []
names = set()
db = sqlite3.connect(work/'base.db')
for old,cmd in db.execute('SELECT software,cmd FROM isoftware ORDER BY software'):
    name = aliases.get(old,old)
    result = checks.get(name,'no verified Debian package')
    if name == "xmabacus":
        result = "conflicts with xabacus"
    if name in ('keepassx','colord-kde'):
        result = 'duplicate or missing launcher'
    if result != 'ok':
        report.append((old,name,result,''))
        continue
    assert name not in names
    names.add(name)
    bins,entries = desktop[name]
    label = ''
    if entries:
        entry = next((e for e in entries if e[1].split(' ')[0].split('/')[-1] == name), entries[0])
        label,launch,_ = entry
        launch = re.sub(r'\s+(-qwindowtitle|-caption) "?%c"?','',launch)
        launch = re.sub(r'\s+%[a-zA-Z]', '', launch).strip()
        if re.fullmatch(r'[a-zA-Z0-9_./ +:=,@-]+',launch):
            cmd = launch
    if not cmd or '/opt/apps/' in cmd:
        cmd = next((b for b in bins if b.endswith('/'+name)),bins[0] if bins else name)
    url,version,digest,size = manifest[name]
    approved[old] = dict(name=name,version=version,bytes=size,cmd=cmd,label=label)
    report.append((old,name,'ok','installed and removed' if name in real else 'simulated'))
for driver in ('digimend-dkms','printer-driver-hpijs'):
    assert checks[driver]=='ok'
    names.add(driver)
pool = Path('site/nfscdos/pool/softwarecenter')
for name in names:
    file = pool/name[0]/manifest[name][0].split('/')[-1]
    (stage/file).parent.mkdir(parents=True,exist_ok=True)
    if not (stage/file).exists():
        (stage/file).hardlink_to(work/file)
(stage/'keyid').write_text((work/'keyid').read_text())
(stage/'manifest.json').write_text(json.dumps({n:manifest[n] for n in sorted(names)}))
(stage/'missing.json').write_text(json.dumps([['isoftware',n] for n,_,r,_ in report if r!='ok']))
(stage/'approved.json').write_text(json.dumps(approved))
with open('build/vos-availability.csv','w',newline='',encoding='utf-8-sig') as f:
    w = csv.writer(f)
    w.writerow(['Original','Debian','Result','Test'])
    w.writerows(report)
print('apps',len(approved),'packages',len(names),'mapped',len(set(aliases)&set(approved)),'real',len(names&real))
