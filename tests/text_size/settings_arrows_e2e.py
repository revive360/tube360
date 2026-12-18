#!/usr/bin/env python3
"""Configurações no app de PC de verdade (offscreen): na linha selecionada que muda com ←→, o valor nunca encosta nas setas "< >".
Em árabe o valor fica à direita, ao lado das setas; com o texto Maior na TV SD (1,75x) as setas cobriam a palavra.
Mede nos pixels: o último pixel vermelho do valor (A2) fica antes do primeiro pixel cinza das setas (MUTED) na caixa da linha.
Uso: python3 tests/text_size/settings_arrows_e2e.py [pasta]   (precisa de client/build pronto)"""
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tests'))
from settings_nav import seq
work = Path(sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp(prefix='tube360-arrows-')).resolve()
fails = []


def gap(path):
    """Distância em px entre o fim do valor e o começo das setas (negativa = sobreposição)."""
    im = Image.open(path).convert('RGB'); W, H = im.size; px = im.load()
    rows = {}
    for y in range(H):  # contorno vermelho (A1) da linha selecionada
        xs = [x for x in range(W) if px[x, y][0] > 200 and px[x, y][1] < 60 and px[x, y][2] < 90]
        if len(xs) > W * .15: rows[y] = xs
    y0, y1 = min(rows), max(rows)
    x0, x1 = min(min(v) for v in rows.values()), max(max(v) for v in rows.values())
    red, gray = [], []
    for y in range(y0 + 6, y1 - 6):
        for x in range(x0 + 6, x1 - 6):
            r, g, b = px[x, y]
            if r > g + 60 and r > 120: red.append((x, y))
            elif abs(r - g) < 10 and abs(g - b) < 14 and 100 < r < 200 and x >= x1 - 100 * H / 720: gray.append((x, y))
    top, bottom = min(y for _, y in red), max(y for _, y in red)
    gray = [x for x, y in gray if top <= y <= bottom]
    assert red and gray, (path, len(red), len(gray))
    return min(gray) - max(x for x, _ in red) - 1


for row, lang, height, size in [(11, *c) for c in (('ar', 480, 2), ('ar', 480, 1), ('ar', 720, 2), ('ar', 720, 1), ('ar', 1080, 2), ('en', 480, 2), ('pt', 720, 2))] + [
        (21, *c) for c in (('ar', 480, 2), ('ar', 720, 2), ('en', 480, 2), ('pt', 720, 2), ('es', 480, 2))]:  # 11 = Tamanho do texto, 21 = Ícones dos botões (valor mais longo: "Xbox One / Series")
    name = f'{lang}-{height}-t{size}' + ('' if row == 11 else f'-linha{row}')
    case = work / name; shutil.rmtree(case, ignore_errors=True); assets = case / 'assets'; assets.mkdir(parents=True)
    for font in (ROOT / 'client/assets').glob('*.ttf'): shutil.copy(font, assets)
    (assets / 'settings.txt').write_text(f'lang={lang}\nsound=tv\noutput_height={height}\ntext_size={size}\nlarge_text={"on" if size else "off"}\n')
    env = {k: v for k, v in os.environ.items() if not k.startswith('XT_')}
    env.update(HOME=str(case), XDG_CACHE_HOME=str(case / 'cache'), SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy', XT_CAST_DISABLE='1',
               XT_ASSETS=str(assets), XT_YT_REPLAY=str(case), XT_SCREEN='settings', XT_KEYS=seq(row), XT_KEYS_MS='130',
               XT_SHOT=str(case / 'screen.ppm'), XT_SHOT_MS='5500')
    (case / 'error.txt').write_text('network')
    run = subprocess.run([str(ROOT / 'client/build/tube360')], cwd=case, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=40)
    assert run.returncode == 0 and (case / 'screen.ppm').exists(), (name, run.stdout[-1500:])
    Image.open(case / 'screen.ppm').save(case / 'screen.png')
    d = gap(case / 'screen.png')
    ok = d >= 4 * height / 720
    print(('ok    ' if ok else 'FALHA ') + f'{name}: {d}px entre o valor e as setas ({case / "screen.png"})', flush=True)
    if not ok: fails.append(name)
print(f'\n{len(fails)} falha(s)' if fails else '\nsettings_arrows_e2e: tudo certo')
sys.exit(1 if fails else 0)
