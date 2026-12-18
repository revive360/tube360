#!/usr/bin/env python3
"""DeArrow com o quadro do miniplayer aberto: o vídeo continua tocando, então o freio da consulta de títulos (a rede é do vídeo) tem de continuar.
Mede no app real: depois de "miniplayer: quadro aberto", as consultas "DeArrow:" seguidas têm de estar espaçadas (ao menos 1 linha "decod:", 1 s de vídeo, entre elas).
uso: mini_dearrow.py <raiz> <pasta B (offscreen.prepare long_video=True)> <saida> [--base <binário antigo>]. Sai com 1 se o freio falha."""
import sys
from pathlib import Path
ROOT, B, OUT = (Path(a).resolve() for a in sys.argv[1:4])
base = sys.argv[sys.argv.index('--base') + 1] if '--base' in sys.argv else None
sys.path.insert(0, str(ROOT / 'tests')); import offscreen
OUT.mkdir(parents=True, exist_ok=True)
S = 'dearrow=on\n'
def gaps(log, after):
    """Linhas "decod:" (uma por segundo de vídeo) entre consultas DeArrow seguidas depois de `after`. O freio com vídeo tocando espaça os pedidos em 1,5 s
    (sem freio, 0,25 s): entre duas consultas tem de haver ao menos um "decod:"; sem freio elas saem coladas (0 linhas entre elas)."""
    at = log.find(after)
    if at < 0: return None
    out, since = [], None
    for line in log[at:].splitlines():
        if line.startswith('DeArrow:'):
            if since is not None: out.append(since)
            since = 0
        elif line.startswith('decod:') and since is not None: since += 1
    return out
with_mini = offscreen.shoot(ROOT, B, OUT / '_work', 'dearrow-quadro', lang='pt', keys='....m', ms=9000, settings=S, binary=base, XT_PLAY='R6MlUcmOul8')
g = gaps(with_mini['log'], 'miniplayer: quadro aberto')
print('linhas "decod:" entre consultas DeArrow seguidas, com o quadro aberto e o vídeo tocando:', g)
ok = bool(g) and min(g) >= 1
print('ok   o freio (1,5 s entre consultas) continua com o quadro aberto' if ok else 'FALHA as consultas do DeArrow saem coladas (ou não houve duas) com o vídeo tocando no quadro')
sys.exit(0 if ok else 1)
