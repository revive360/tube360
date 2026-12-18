#!/usr/bin/env python3
"""Estatisticas para nerds no app real (offscreen, rede fechada, sem som). uso: mini.py <raiz> <pasta B (prepare.py da search-account)> <saida>"""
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
log = run('stats-aberto', '....VRRAY', 6500)
expect(log.count('stats: ') >= 8, 'painel abre e as linhas vao para o log')
for l in log.splitlines():
    if l.startswith('stats: '): print('   ', l)
sys.exit(1 if fails else 0)
