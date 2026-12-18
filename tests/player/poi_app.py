#!/usr/bin/env python3
"""poi_highlight (melhor momento) no app real (offscreen, rede fechada, sem som). uso: mini.py <raiz> <pasta B (prepare.py da search-account)> <saida>"""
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
rp = B / 'replay'
seg = [{'videoID': 'R6MlUcmOul8', 'segments': [{'category': 'poi_highlight', 'actionType': 'poi', 'segment': [6, 6], 'videoDuration': 8, 'UUID': 'x'}]}]
(rp / 'poi.json').write_text(json.dumps(seg))
m = json.loads((rp / 'responses.json').read_text())
url = 'https://sponsor.ajay.app/api/skipSegments/d8e5?categories=%5B%22sponsor%22%2C%22selfpromo%22%2C%22interaction%22%2C%22poi_highlight%22%5D&actionTypes=%5B%22skip%22%2C%22poi%22%5D'
m['requests'] = [r for r in m['requests'] if r.get('url') != url]
m['requests'].insert(0, dict(url=url, file='poi.json'))
(rp / 'responses.json').write_text(json.dumps(m))
S = lambda mode: f'lang=pt\ncols=4\nsound=tv\nvideo_mode=auto\nsponsorblock={mode}\n'
hud = run('poi-botao', '.', 1500, settings=S('button'))
expect('SponsorBlock: 1 trechos' in hud, 'o app recebe a marca de melhor momento')
jump = run('poi-pula', '..Y', 3500, settings=S('button'))
expect('SponsorBlock: skip' in jump and '-> 6.000' in jump, 'Y pula para o melhor momento')
off = run('poi-desligado', '..Y', 3500, settings=S('off'))
expect('SponsorBlock: skip' not in off and 'SponsorBlock:' not in off, 'desligado nao consulta nem pula')
sys.exit(1 if fails else 0)
