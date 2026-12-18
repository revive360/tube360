#!/usr/bin/env python3
"""Testes de unidade da Frente L (sem GPU, rede nem app): cache e liberação da prévia, estatísticas e corrida do painel (sem TSan na máquina: valor rasgado ou queda).
uso: unit.py <raiz do repo> <pasta de trabalho>. Os casos `legacy`/`racy` reproduzem o comportamento ANTIGO e têm de falhar."""
import subprocess, sys
from pathlib import Path
root, work = (Path(a).resolve() for a in sys.argv[1:3]); work.mkdir(parents=True, exist_ok=True)
def build(src, out, extra=(), folder='tests/player'):
    subprocess.run(['g++', '-std=c++20', '-O1', '-g', *extra, '-I', str(root / 'client/src'), str(root / folder / src), '-o', str(work / out)], check=True)
def run(out, *args):
    p = subprocess.run([str(work / out), *args], capture_output=True, text=True); return p.returncode, p.stdout + p.stderr
bad = []
def expect(ok, msg):
    print('ok   ' if ok else 'FALHA', msg)
    if not ok: bad.append(msg)
build('card_preview_test.cpp', 'card-preview-test')
rc, out = run('card-preview-test'); expect(rc == 0, 'card_preview_test novo: ' + out.strip().splitlines()[-1])
rc, out = run('card-preview-test', 'legacy'); expect(rc != 0, 'card_preview_test com a regra antiga reprova: ' + out.strip().splitlines()[-1])
build('stats_test.cpp', 'stats-test', ['-pthread'], 'client/src/yt/tests/player')  # o teste cita nomes de cliente: mora no núcleo privado
for i in range(3):
    rc, out = run('stats-test'); expect(rc == 0, 'stats_test novo (rodada %d): %s' % (i + 1, out.strip().splitlines()[-1]))
failures = 0
for i in range(8):  # a corrida antiga não é determinística: basta uma rodada rasgar o valor ou derrubar o processo
    rc, out = run('stats-test', 'racy'); failures += rc != 0
expect(failures > 0, 'acesso antigo (leitura direta do media) falha em %d de 8 rodadas' % failures)
sys.exit(1 if bad else 0)
