#!/usr/bin/env python3
"""Miniplayer: o quadro e as dicas ficam SEMPRE dentro do quadro e da área segura, em 720p, 4:3 SD (480i), texto Maior e árabe. Medido de dois jeitos:
1. a geometria que o app registra (`miniplayer: caixa ...`, em unidades lógicas) cabe no canvas, as 3 dicas aparecem e a largura delas cabe no quadro;
2. o PIXEL: a mesma tela com o quadro aberto e com ele fechado (R3) só pode diferir DENTRO da caixa (nada vaza para fora dela).
uso: mini_hints.py <raiz> <pasta B (offscreen.prepare)> <saida> [--only nome] [--base <binário>]. Sai com 1 se algum caso falha.
`--base`: roda um binário ANTIGO (sem a linha de geometria no log) só com o PIXEL, usando a caixa fixa de 320x243 que ele desenhava: prova que o defeito existia."""
import re, sys
from pathlib import Path
from PIL import ImageChops
ROOT, B, OUT = (Path(a).resolve() for a in sys.argv[1:4])
only = sys.argv[sys.argv.index('--only') + 1] if '--only' in sys.argv else None
base = sys.argv[sys.argv.index('--base') + 1] if '--base' in sys.argv else None
sys.path.insert(0, str(ROOT / 'tests')); import offscreen
OUT.mkdir(parents=True, exist_ok=True)
RAIL = 96
# nome, idioma, tamanho do texto, altura, TV SD (480i, 4:3), teclas (L3 = m, Menu = S, R3 = c), dicas esperadas
CASES = [('pt-720', 'pt', 0, 720, False, '....m', 3), ('pt-720-pausado', 'pt', 0, 720, False, '....m..S', 3), ('en-720-maior', 'en', 2, 720, False, '....m', 3),
         ('pt-sd', 'pt', 0, 480, True, '....m', 3), ('pt-sd-pausado', 'pt', 0, 480, True, '....m..S', 3), ('en-sd-maior', 'en', 2, 480, True, '....m', 3),
         ('es-sd-maior-pausado', 'es', 2, 480, True, '....m..S', 3), ('ar-720', 'ar', 0, 720, False, '....m', 3), ('ar-sd-maior', 'ar', 2, 480, True, '....m', 3)]
bad = []
shots = {}; geo = {}
def expect(ok, msg):
    print('ok   ' if ok else 'FALHA', msg, flush=True)
    if not ok: bad.append(msg)
for name, lang, size, height, sd, keys, hints in CASES:
    if only and name != only: continue
    kw = dict(lang=lang, size=size, height=height, sd=sd, ms=6000, XT_PLAY='R6MlUcmOul8', XT_FILL_STATS='1', binary=base, settings='card_preview=off\n')  # sem a prévia animada: com o quadro fechado o cartão em foco passaria a animar e a diferença deixaria de ser só do quadro
    a = offscreen.shoot(ROOT, B, OUT / '_work', name + '-aberto', keys=keys, **kw)
    c = offscreen.shoot(ROOT, B, OUT / '_work', name + '-fechado', keys=keys + 'c', **kw)
    a['image'].save(OUT / f'{name}.png'); shots[name] = a['image']
    m = re.findall(r'miniplayer: caixa x=(\d+)\.\.(\d+) y=(\d+)\.\.(\d+) de (\d+)x720, dicas (\d+) em (\d+) fileira\(s\), largura das dicas (\d+) de (\d+)', a['log'])
    if base:
        W = 960 if sd else 1280; x0, x1, y0, y1 = (32, 352, 417, 660) if lang == 'ar' else (W - 32 - 320, W - 32, 417, 660)
    else:
        expect(bool(m), f'{name}: o app registra a geometria do quadro')
        if not m: continue
        x0, x1, y0, y1, W, n, rows, hw, vw = map(int, m[-1])
        expect(n == hints, f'{name}: {n} dicas (esperado {hints}), em {rows} fileira(s)')
        expect(0 <= x0 and x1 <= W and 0 <= y0 and y1 <= 720, f'{name}: quadro x {x0}..{x1} de {W}, y {y0}..{y1} de 720 dentro do canvas (área segura)')
        expect(hw <= vw, f'{name}: dicas com {hw} de largura cabem nos {vw} do quadro')
        if lang == 'ar': expect(x0 >= RAIL, f'{name}: em árabe o quadro (x={x0}) não cobre o trilho (até {RAIL})')
    # PIXEL: lógico -> físico. Em SD (640x480) a escala é 0,9 e há 5% de margem; em 720p é 1:1.
    width, hpx = a['image'].size
    if sd: sx, sy, ix, iy = width / W * .9, hpx / 720 * .9, width * .05, hpx * .05
    else: sx, sy, ix, iy = width / W, hpx / 720, 0, 0
    geo[name] = (int((x0 + 8 + 152) * sx + ix), int((y0 + 8 + 85) * sy + iy), int(28 * sx))
    box = (int(x0 * sx + ix) - 3, int(y0 * sy + iy) - 3, int(x1 * sx + ix) + 4, int(y1 * sy + iy) + 4)
    diff = ImageChops.difference(a['image'], c['image']).convert('L').point(lambda v: 255 if v > 24 else 0)
    outside = diff.copy(); outside.paste(0, tuple(max(0, min(v, lim)) for v, lim in zip(box, (width, hpx, width, hpx))))
    spill = sum(1 for v in outside.tobytes() if v)
    inside = sum(1 for v in diff.crop(box).tobytes() if v)
    expect(inside > 2000, f'{name}: o quadro aparece de fato (pixels que mudam dentro da caixa: {inside})')
    expect(spill <= 30, f'{name}: nada vaza para fora da caixa (pixels que mudam fora: {spill}; caixa física {box})')
# Menu pausa de verdade: o quadro pausado desenha o glifo de pausa no centro do vídeo (as barras SMPTE são estáticas: só o glifo muda ali)
for paused, playing in (('pt-720-pausado', 'pt-720'), ('pt-sd-pausado', 'pt-sd')):
    if paused in shots and playing in shots and not base:
        A, P = shots[paused], shots[playing]
        cx, cy, r = geo[paused]; box = (cx - r, cy - r, cx + r, cy + r)
        n = sum(1 for v in ImageChops.difference(A.crop(box), P.crop(box)).convert('L').tobytes() if v > 24)
        expect(n > 300, f'{paused}: Menu pausou o quadro (glifo de pausa: {n} pixels mudam no centro do vídeo)')
sys.exit(1 if bad else 0)
