#!/usr/bin/env python3
"""Luz ambiente no app real (offscreen, rede fechada, sem som). uso: mini.py <raiz> <pasta B (prepare.py da search-account)> <saida>"""
import json, os, shutil, subprocess, sys
from pathlib import Path
ROOT, B, OUT = (Path(a).resolve() for a in sys.argv[1:4])
OUT.mkdir(parents=True, exist_ok=True)
def run(name, keys, ms, extra=None, settings='lang=pt\ncols=4\nsound=tv\nvideo_mode=auto\n'):
    assets = OUT / '_work' / name; assets.mkdir(parents=True, exist_ok=True)
    for f in ROOT.joinpath('client/assets').glob('*.ttf'): shutil.copyfile(f, assets / f.name)
    (assets / 'settings.txt').write_text(settings)
    (assets / 'local-library.json').unlink(missing_ok=True)
    (assets / 'yt-console-account.json').write_text(json.dumps({'access_token': 'console-fixture-token', 'refresh_token': 'fixture-refresh',
        'expires_at': 4070908800, 'client': {'client_id': 'fixture-client', 'client_secret': 'fixture-secret'}, 'name': 'Demo'}))
    env = {k: v for k, v in os.environ.items() if not k.startswith(('XT_', 'F47_'))}
    env.update(HOME=str(assets / 'home'), XDG_CONFIG_HOME=str(assets / 'config'), XDG_CACHE_HOME=str(assets / 'cache'), SDL_VIDEO_DRIVER='offscreen',
               SDL_AUDIO_DRIVER='dummy', SDL_AUDIODRIVER='dummy', LP_NUM_THREADS='2', XT_CAST_DISABLE='1', XT_ASSETS=str(assets), XT_KEYS=keys, XT_KEYS_MS='180',
               XT_SHOT=str(OUT / (name + '.ppm')), XT_SHOT_MS=str(ms), XT_SHOT_FRAME='2147483647', XT_FILL_STATS='1',
               F47_REPLAY=str(B / 'replay'), XT_ACCOUNT_FIXTURES=str(B / 'accounts'), XT_PLAY='R6MlUcmOul8')
    env.update(extra or {})
    with (OUT / (name + '.log')).open('w') as log:
        subprocess.run([str(B / 'tube360-replay')], env=env, cwd=assets, stdout=log, stderr=subprocess.STDOUT, timeout=90, check=True)
    return (OUT / (name + '.log')).read_text(errors='replace')
def has(log, s): return s in log
fails = []
def expect(c, m):
    print(('ok   ' if c else 'FALHA'), m); 
    if not c: fails.append(m)
import re
def px(log):
    m = re.findall(r'fill: .*? px=(\d+)', log); return int(m[-1]) if m else -1
S = lambda on: f'lang=pt\ncols=4\nsound=tv\nvideo_mode=auto\nambient_light={on}\n'
# Short 9:16 de verdade: troca o video do replay por um 540x960 (as laterais da tela 16:9 ficam livres)
rp = B / 'replay'
subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'lavfi', '-i', 'testsrc2=size=540x960:rate=24:duration=8', '-an', '-c:v', 'libx264', '-threads', '2', '-preset', 'ultrafast', '-g', '24', '-pix_fmt', 'yuv420p', '-movflags', '+faststart', str(rp / 'vert.mp4')], check=True)
m = json.loads((rp / 'responses.json').read_text())
for r in m['requests']:
    if r.get('url') == 'https://fixture.googlevideo.com/wide.mp4': r['file'] = 'vert.mp4'
(rp / 'responses.json').write_text(json.dumps(m))
pj = json.loads((rp / 'wide-player.json').read_text())
for f in pj['streamingData']['adaptiveFormats']:
    if f.get('itag') == 137: f.update(width=540, height=960)
(rp / 'wide-player.json').write_text(json.dumps(pj))
for name, extra in (('short', {'XT_PLAY_SHORT': '1'}),):
    on = run(f'ambient-{name}-on', '', 3500, extra, settings=S('on'))
    off = run(f'ambient-{name}-off', '', 3500, extra, settings=S('off'))
    print(f'    {name}: px com luz {px(on)}, sem luz {px(off)}, diferenca {px(on)-px(off)}')
    expect(px(on) > 0 and px(off) > 0, f'{name}: capturas com fill')
    expect(px(on) - px(off) < 0.20 * 1280 * 720, f'{name}: a luz de 96 px custa menos de 20% do quadro em pixels escritos')
sys.exit(1 if fails else 0)
