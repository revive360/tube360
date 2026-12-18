#!/usr/bin/env python3
"""Custo de GPU do quadro do miniplayer: `fill:` (pixels escritos por quadro) da Home com o quadro aberto e com ele fechado (R3), no mesmo instante.
uso: mini_fill.py <raiz> <pasta B> <saida> [--binary <tube360-replay>] [--max <px>]. Imprime os dois valores e o delta; com --max, sai com 1 se o delta passa do teto."""
import re, sys
from pathlib import Path
ROOT, B, OUT = (Path(a).resolve() for a in sys.argv[1:4])
binary = sys.argv[sys.argv.index('--binary') + 1] if '--binary' in sys.argv else None
limit = int(sys.argv[sys.argv.index('--max') + 1]) if '--max' in sys.argv else None
sys.path.insert(0, str(ROOT / 'tests')); import offscreen
def px(log):
    m = re.findall(r'fill: .*? px=(\d+) camadas=([\d.]+)', log); return (int(m[-1][0]), float(m[-1][1])) if m else None
res = {}
for name, keys in (('aberto', '....m'), ('fechado', '....mc')):
    r = offscreen.shoot(ROOT, B, OUT / '_work', 'fill-' + name, keys=keys, ms=6000, binary=binary, settings='card_preview=off\n', XT_PLAY='R6MlUcmOul8', XT_FILL_STATS='1'); res[name] = px(r['log'])
(a, ca), (c, cc) = res['aberto'], res['fechado']
print(f'fill: quadro fechado px={c} camadas={cc}; aberto px={a} camadas={ca}; delta {a - c} px ({(a - c) / c * 100:.0f}%), +{ca - cc:.3f} camadas')
sys.exit(1 if limit and a - c > limit else 0)
