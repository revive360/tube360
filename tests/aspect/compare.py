#!/usr/bin/env python3
"""Compara dois conjuntos de prints (pastas de PNG de prints.py) pixel a pixel.
O app mexe em coisa que depende do relógio (quadro do vídeo, cursor piscando), então uma segunda rodada da MESMA árvore marca o ruído:
só conta como diferença o pixel que mudou entre as duas árvores e ficou igual entre as duas rodadas da árvore de referência.
uso: compare.py <antes> <depois> <antes-2ª-rodada (só das telas com relógio)> [trecho do nome, ex.: 720]
saída: uma linha por tela; sai com 1 se alguma tela de 16:9 (-720) tem pixel estável diferente."""
import sys
from pathlib import Path
from PIL import Image, ImageChops

before, after, repeat = (Path(a) for a in sys.argv[1:4])
only = sys.argv[4] if len(sys.argv) > 4 else ''
bad = 0
for first in sorted(before.glob('*.png')):
    stem = first.stem.rsplit('-', 1)[0]                      # nome sem o rótulo antes/depois
    if only and only not in stem: continue
    other = next(after.glob(stem + '-*.png'), None)
    again = next(repeat.glob(stem + '-*.png'), None)
    if not other: print('FALTA', stem); bad += 1; continue
    a, b = (Image.open(p).convert('RGB') for p in (first, other))
    c = Image.open(again).convert('RGB') if again else a      # sem 2ª rodada a tela é estática: ruído zero
    if not (a.size == b.size == c.size): print('TAMANHO', stem, a.size, b.size); bad += 1; continue
    noise = ImageChops.difference(a, c).convert('L').point(lambda v: 255 if v else 0)      # mudou entre duas rodadas da mesma árvore
    change = ImageChops.difference(a, b).convert('L').point(lambda v: 255 if v else 0)     # mudou entre as árvores
    stable = ImageChops.subtract(change, noise)
    differ = sum(1 for v in stable.tobytes() if v)
    ruido = sum(1 for v in noise.tobytes() if v)
    print(f'{"IGUAL    " if not differ else "DIFERENTE"} {stem:24} {a.size[0]}x{a.size[1]}  pixels estáveis diferentes: {differ:6}  (ruído de relógio: {ruido})', stable.getbbox() or '')
    if differ and stem.endswith('720'): bad += 1
sys.exit(1 if bad else 0)
