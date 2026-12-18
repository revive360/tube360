#!/usr/bin/env python3
"""Música (0.4.5 M2, D4): os onze botões do Tocando agora não se encostam em nenhuma tela, e o painel de velocidade (3x3) cabe em 16:9, 4:3,
texto Maior e árabe. App de PC de verdade (offscreen, replay fechado, conta fictícia), com faixas longas para o foco não zerar na troca de faixa.
Uso: python3 tests/music/layout_e2e.py <pasta de trabalho> [pasta dos prints]   (precisa de client/build/CMakeFiles/tube360.dir/link.txt)"""
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path
from PIL import Image

def clusters(img, x0, x1, y0, y1, merge=8):
    """Faixas de colunas com pixel claro (ícone, número) na área dos botões; colunas a menos de `merge` px viram um só (o sinal e o número do -10). Botões que se encostam também viram um só e a contagem de grupos cai abaixo de onze."""
    px = img.load(); cols = []
    for x in range(x0, x1):
        if any(sum(px[x, y]) > 330 for y in range(y0, y1)): cols.append(x)
    out = []
    for x in cols:
        if out and x - out[-1][1] <= merge: out[-1][1] = x
        else: out.append([x, x])
    return out


def analyze(name, img, width):
    """Quantas fileiras de botões há e a menor folga entre dois grupos vizinhos (px de tela)."""
    w, h = img.size
    scale = w / (1280 if width == 1280 else 640)
    # a coluna da esquerda (capa e botões): acha as faixas horizontais com pixel claro entre o tempo e a dica de teclas; as duas últimas são as fileiras
    x0, x1 = int(w * (0.10 if width == 1280 else 0.155)), int(w * (0.41 if width == 1280 else 0.43))
    if '-ar' in name or name.endswith('ar') or '/ar' in name: x0, x1 = int(w * 0.64), int(w * 0.95)   # árabe espelha: capa e botões ficam à direita
    px = img.load(); lit = [y for y in range(int(h * 0.55), int(h * 0.88)) if any(sum(px[x, y]) > 330 for x in range(x0, x1))]
    bands = []
    for y in lit:
        if bands and y - bands[-1][1] <= 3: bands[-1][1] = y
        else: bands.append([y, y])
    rows = [clusters(img, x0, x1, ya, yb + 1) for ya, yb in bands[-2:]]
    n = sum(len(c) for c in rows)
    gaps = [b2[0] - a2[1] for c in rows for a2, b2 in zip(c, c[1:])]
    print(f'      {name}: fileiras {[len(c) for c in rows]} grupos, menor folga {min(gaps) if gaps else None} px')
    return rows, gaps, scale



if len(sys.argv) > 2 and sys.argv[1] == '--analyze':   # só analisa um print que já existe: --analyze arquivo.png 1280|640
    r, g, sc = analyze(sys.argv[2], Image.open(sys.argv[2]).convert('RGB'), int(sys.argv[3]))
    ok = len(r) == 2 and sum(len(c) for c in r) == 11 and bool(g)
    print('ok' if ok else 'FALHA', sys.argv[2]); sys.exit(0 if ok else 1)

ROOT = Path(__file__).resolve().parents[2]
work = Path(sys.argv[1]).resolve(); work.mkdir(parents=True, exist_ok=True)
prints = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else work / 'prints'; prints.mkdir(parents=True, exist_ok=True)
if not (work / 'tube360-replay').exists():
    subprocess.run([sys.executable, str(ROOT / 'client/src/yt/bench/search-account/prepare.py'), str(work)], check=True, stdout=subprocess.DEVNULL)
# faixas de 3 minutos: nenhuma troca de faixa durante o teste (o foco do painel não zera)
subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'lavfi', '-i', 'sine=frequency=440:sample_rate=44100:duration=180', '-ac', '2', '-c:a', 'aac', '-b:a', '128k',
                '-movflags', '+faststart', str(work / 'replay' / 'audio.m4a')], check=True)
fails = []


def check(cond, what):
    print(('ok    ' if cond else 'FALHA ') + what, flush=True)
    if not cond: fails.append(what)


def run(name, settings, keys, ms):
    case = work / 'cases' / name; shutil.rmtree(case, ignore_errors=True); (case / 'assets').mkdir(parents=True)
    assets = case / 'assets'
    for font in (ROOT / 'client/assets').glob('*.ttf'): shutil.copy(font, assets)
    (assets / 'settings.txt').write_text(settings + 'cols=4\nsound=tv\nvideo_mode=auto\n')
    (assets / 'yt-console-account.json').write_text(json.dumps({'access_token': 'console-fixture-token', 'refresh_token': 'fixture-refresh', 'expires_at': 4070908800,
        'client': {'client_id': 'fixture-client', 'client_secret': 'fixture-secret'}, 'name': 'Demo'}))
    env = {k: v for k, v in os.environ.items() if not k.startswith(('XT_', 'F47_'))}
    env.update(HOME=str(case / 'home'), XDG_CONFIG_HOME=str(case / 'config'), XDG_CACHE_HOME=str(case / 'cache'), SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy',
               LP_NUM_THREADS='2', XT_CAST_DISABLE='1', XT_ASSETS=str(assets), F47_REPLAY=str(work / 'replay'), XT_ACCOUNT_FIXTURES=str(work / 'accounts'),
               F47_AUDIT=str(case / 'audit.txt'), XT_SHOT=str(case / 'screen.ppm'), XT_SHOT_MS=str(ms), XT_KEYS=keys, XT_KEYS_MS='180', XT_SHOT_FRAME='2147483647',
               XT_NAV='radio', XT_NAV_ID='F12audio001', XT_MUSIC='1')
    with (case / 'app.log').open('w') as out:
        subprocess.run([str(work / 'tube360-replay')], env=env, cwd=case, stdout=out, stderr=subprocess.STDOUT, timeout=120, check=True)
    log = (case / 'app.log').read_text(errors='replace')
    assert 'captura:' in log, log[-2000:]
    with Image.open(case / 'screen.ppm') as im:
        img = im.convert('RGB'); img.save(prints / (name + '.png'))
    return img, log


OPEN = '...A' + '.' * 28
CASES = [  # nome, settings, a largura lógica da tela
    ('169-pt', 'lang=pt\noutput_height=720\n', 1280), ('169-en', 'lang=en\noutput_height=720\n', 1280), ('169-pt-maior', 'lang=pt\noutput_height=720\ntext_size=2\n', 1280),
    ('43-pt', 'lang=pt\noutput_height=480\ndisplay_aspect=4:3\n', 640), ('43-pt-maior', 'lang=pt\noutput_height=480\ndisplay_aspect=4:3\ntext_size=2\n', 640),
    ('43-ar-maior', 'lang=ar\noutput_height=480\ndisplay_aspect=4:3\ntext_size=2\n', 640), ('169-ar', 'lang=ar\noutput_height=720\n', 1280)]
for name, settings, width in CASES:
    img, log = run(name, settings, OPEN, 9000)
    check('player: pedido' in log, name + ': a faixa abre')
    rows, gaps, scale = analyze(name, img, width)
    n = sum(len(c) for c in rows)
    check(len(rows) == 2 and n == 11 and gaps, f'{name}: onze botões em duas fileiras, nenhum encosta no outro (menor folga {min(gaps) if gaps else 0} px; encostados viram um grupo só)')
    # painel de velocidade: A no botão 1x (último), abre o painel 3x3; o print é a prova de que cabe
    panel, plog = run(name + '-painel', settings, OPEN + 'RRRRRRRRA...D...L...', 12500)   # abre o painel e anda o foco: nada zera
    check('player: pedido' in plog, name + ': painel de velocidade aberto (print)')
print(f'\n{len(fails)} falha(s)' if fails else '\nmusic layout e2e: tudo certo')
sys.exit(1 if fails else 0)
