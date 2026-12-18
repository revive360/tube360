"""Home pronta no PC: roda o executável de replay (rede fechada, feed e miniaturas de fixture) N vezes e lê os carimbos do boot-app.log.
Uso: home_ready.py <pasta de trabalho> <tube360-replay> [--runs 3] [--sync-ms 22] [--label nome]
Sem rede: o que se mede é o caminho local (log, GPU, fontes, feed, miniaturas), não a latência do YouTube. --sync-ms modela o fsync do disco do console."""
import argparse
import json
import os
import re
import shutil
import statistics
import subprocess
import sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'tests'))
import offscreen
ap=argparse.ArgumentParser()
ap.add_argument('work');ap.add_argument('binary');ap.add_argument('--runs',type=int,default=3);ap.add_argument('--sync-ms',type=int,default=0)
ap.add_argument('--label',default='run');ap.add_argument('--bundle',default=None,help='pasta _B do prepare.py (replay/accounts); padrão: <work>/_B')
a=ap.parse_args()
work=Path(a.work).resolve();work.mkdir(parents=True,exist_ok=True)
b=Path(a.bundle).resolve() if a.bundle else offscreen.prepare(ROOT,work)
sys.path.insert(0,str(ROOT/'tests/startup'))
import thumb_fixture
thumb_fixture.add(b)  # a Home da conta usa ids sem miniatura no replay padrão: sem isto o carimbo `home.ready` nunca sai
pre=work/'fsync_delay.so'
if not pre.exists():subprocess.run(['cc','-shared','-fPIC','-O1',str(ROOT/'tests/startup/fsync_delay.c'),'-ldl','-o',str(pre)],check=True)
def stamp(text,step):
    m=re.search(r'#\d+ \+(\d+)ms (?:info|end|begin) '+re.escape(step)+r'\b',text)
    return int(m.group(1)) if m else None
rows=[]
for i in range(a.runs):
    name=f'{a.label}-{i}'
    count=work/f'{name}.syncs'
    count.unlink(missing_ok=True)
    extra=dict(LD_PRELOAD=str(pre),SYNC_COUNT_FILE=str(count))
    if a.sync_ms:extra['SYNC_DELAY_MS']=str(a.sync_ms)
    r=offscreen.shoot(ROOT,b,work,name,binary=Path(a.binary),ms=5000,**extra)
    boot=(r['assets']/'boot-app.log').read_text()
    last=boot[boot.rfind('begin entry'):]
    row=dict(first_frame=stamp(last,'app.first-frame') if 'end app.first-frame' in last else None,feed=stamp(last,'home.feed'),thumb=stamp(last,'home.thumb'),ready=stamp(last,'home.ready'),
             lines=len(re.findall(r'^boot app #',last,re.M)),syncs=int(count.read_text()) if count.exists() else None)
    m=re.search(r'#\d+ \+(\d+)ms end app.first-frame',last);row['first_frame']=int(m.group(1)) if m else None
    rows.append(row);print(name,row,flush=True)
def med(k):
    v=[x[k] for x in rows if x[k] is not None];return statistics.median(v) if v else None
print(json.dumps(dict(label=a.label,sync_ms=a.sync_ms,runs=a.runs,median={k:med(k) for k in ('first_frame','feed','thumb','ready','lines','syncs')}),indent=None))
