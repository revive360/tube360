#!/usr/bin/env python3
"""Tocando agora da Música (decisão 22): LT/RT trocam as abas A seguir, Letra e Relacionados no app de PC de verdade (offscreen, replay
fechado da bancada, conta fictícia). RT pede a letra, RT de novo os relacionados, LT volta; sem gatilho nenhuma das duas é pedida.
Uso: python3 tests/controls/music_tabs_e2e.py <pasta de trabalho>   (precisa de client/build pronto; a pasta recebe o replay e as capturas)"""
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
work = Path(sys.argv[1]).resolve(); work.mkdir(parents=True, exist_ok=True)
if not (work / 'tube360-replay').exists():
    subprocess.run([sys.executable, str(ROOT / 'client/src/yt/bench/search-account/prepare.py'), str(work)], check=True, stdout=subprocess.DEVNULL)
fails = []


def check(cond, what):
    print(('ok    ' if cond else 'FALHA ') + what, flush=True)
    if not cond: fails.append(what)


def run(name, keys, ms):
    case = work / 'cases' / name; shutil.rmtree(case, ignore_errors=True); (case / 'assets').mkdir(parents=True)
    assets = case / 'assets'
    for font in (ROOT / 'client/assets').glob('*.ttf'): shutil.copy(font, assets)
    (assets / 'settings.txt').write_text('lang=pt\ncols=4\nsound=tv\nvideo_mode=auto\noutput_height=720\n')
    (assets / 'yt-console-account.json').write_text(json.dumps({'access_token': 'console-fixture-token', 'refresh_token': 'fixture-refresh', 'expires_at': 4070908800,
        'client': {'client_id': 'fixture-client', 'client_secret': 'fixture-secret'}, 'name': 'Demo'}))
    env = {k: v for k, v in os.environ.items() if not k.startswith(('XT_', 'F47_'))}
    env.update(HOME=str(case / 'home'), XDG_CONFIG_HOME=str(case / 'config'), XDG_CACHE_HOME=str(case / 'cache'), SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy',
               LP_NUM_THREADS='2', XT_CAST_DISABLE='1', XT_ASSETS=str(assets), F47_REPLAY=str(work / 'replay'), XT_ACCOUNT_FIXTURES=str(work / 'accounts'),
               F47_AUDIT=str(case / 'audit.txt'), XT_SHOT=str(case / 'screen.ppm'), XT_SHOT_MS=str(ms), XT_KEYS=keys, XT_KEYS_MS='180', XT_SHOT_FRAME='2147483647',
               XT_NAV='radio', XT_NAV_ID='F12audio001', XT_MUSIC='1')
    with (case / 'app.log').open('w') as out:
        subprocess.run([str(work / 'tube360-replay')], env=env, cwd=case, stdout=out, stderr=subprocess.STDOUT, timeout=90, check=True)
    log = (case / 'app.log').read_text(errors='replace')
    assert 'captura:' in log, log[-2000:]
    with Image.open(case / 'screen.ppm') as im: im.convert('RGB').save(work / (name + '.png'))
    return log


OPEN = '...A' + '.' * 28  # abre a rádio e espera a primeira faixa tocar (como tests/f71 start-music)
plain = run('tabs-none', OPEN + '.....', 9000)
check('/api/nav/lyrics' not in plain and '/api/nav/related' not in plain, 'sem gatilho: nem letra nem relacionados são pedidos')
lyrics = run('tabs-rt', OPEN + 'r....', 9000)
check('/api/nav/lyrics' in lyrics and '/api/nav/related' not in lyrics, 'RT leva à aba Letra (pede a letra)')
related = run('tabs-rt-rt', OPEN + 'r...r....', 9600)
check('/api/nav/related' in related, 'RT de novo leva a Relacionados')
back = run('tabs-rt-lt', OPEN + 'r...l....', 9600)
check('/api/nav/lyrics' in back and '/api/nav/related' not in back, 'LT volta da Letra sem pular para Relacionados')
print(f'\n{len(fails)} falha(s)' if fails else '\nmusic_tabs_e2e: tudo certo')
sys.exit(1 if fails else 0)
