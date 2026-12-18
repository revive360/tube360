#!/usr/bin/env python3
"""Prints do teclado da busca no app de PC de verdade (offscreen, rede fechada): ABC, QWERTY e árabe, em 720p, 1080p e 4:3 (TV SD 640x480).
Roda igual antes e depois da mudança (o QWERTY só existe depois: o app antigo ignora a linha `keyboard_layout`).
uso: shots.py <raiz com client/build pronto> <pasta de trabalho> <pasta das PNG> <prefixo> [abc qwerty qwerty-pt ar ...]"""
import shutil
import sys
from pathlib import Path

ROOT = Path(sys.argv[1]).resolve()
sys.path.insert(0, str(ROOT / 'tests'))
import offscreen

WORK, PNG, PREFIX = Path(sys.argv[2]).resolve(), Path(sys.argv[3]).resolve(), sys.argv[4]
WANTED = sys.argv[5:] or ['abc', 'qwerty', 'qwerty-pt', 'ar']
WORK.mkdir(parents=True, exist_ok=True)
PNG.mkdir(parents=True, exist_ok=True)
B = offscreen.prepare(ROOT, WORK)

# nome: (idioma da interface, teclas do controle, linhas a mais no settings.txt)
CASES = {
    'abc': ('en', '', ''),
    'qwerty': ('en', '', 'keyboard_layout=qwerty\n'),
    'qwerty-pt': ('pt', '', 'keyboard_layout=qwerty\n'),
    'ar': ('en', ']', 'keyboard_layout=qwerty\n'),     # RB: o teclado árabe; com QWERTY ligado o árabe tem de seguir igual
    'ar-abc': ('en', ']', ''),
}
SIZES = {'720p': dict(height=720), '1080p': dict(height=1080), '4x3': dict(height=480, sd=True)}

for name in WANTED:
    lang, keys, extra = CASES[name]
    for size, kw in SIZES.items():
        r = offscreen.shoot(ROOT, B, WORK, f'{name}-{size}', lang=lang, keys=keys, signed=False, settings=extra, XT_SCREEN='search', XT_SEARCH_TEXT='', **kw)
        out = PNG / f'{PREFIX}-{name}-{size}.png'
        r['image'].save(out)
        print(out.name, r['image'].size, flush=True)
