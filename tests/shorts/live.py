#!/usr/bin/env python3
"""Rolagem de Shorts no app de PC contra a REDE PÚBLICA, sem conta: abre um Short, aperta ↓ N vezes e confere pelo log que a fila cresce,
que nenhum Short se repete e que o ↓ nunca fica sem andar. Offscreen, sem som, pasta de dados própria (nada do usuário).
Uso: live.py <raiz do repo com client/build/tube360 pronto> <pasta de trabalho> [--presses 70] [--ms 900] [--seed ID] [--binary EXE]
Sai com 0 se rolou --min (60) Shorts distintos sem repetir nenhum."""
from pathlib import Path
import argparse, os, re, subprocess, sys, time

ap = argparse.ArgumentParser()
ap.add_argument('root'); ap.add_argument('work')
ap.add_argument('--presses', type=int, default=70); ap.add_argument('--ms', type=int, default=900)
ap.add_argument('--seed', default='d99vrWc2m7E'); ap.add_argument('--binary')
ap.add_argument('--min', type=int, default=60, help='Shorts distintos exigidos (o 1º aperto pode cair antes de o player abrir)')
ap.add_argument('--shot', help='PNG do último quadro')
args = ap.parse_args()
root, work = Path(args.root).resolve(), Path(args.work).resolve()
assets = work / 'assets'
if assets.exists():
    subprocess.run(['rm', '-rf', str(assets)], check=True)
assets.mkdir(parents=True)
for font in (root / 'client/assets').glob('*.ttf'):
    (assets / font.name).write_bytes(font.read_bytes())
(assets / 'settings.txt').write_text('lang=en\nsound=tv\ncols=4\nvideo_mode=auto\ntext_size=0\noutput_height=720\n')
total_ms = args.presses * args.ms + 25000
env = {k: v for k, v in os.environ.items() if not k.startswith(('XT_', 'F47_'))}
env.update(HOME=str(assets / 'home'), XDG_CONFIG_HOME=str(assets / 'config'), XDG_CACHE_HOME=str(assets / 'cache'), SDL_VIDEO_DRIVER='offscreen',
           SDL_AUDIODRIVER='dummy', SDL_AUDIO_DRIVER='dummy', LP_NUM_THREADS='2', XT_CAST_DISABLE='1', XT_ASSETS=str(assets), XT_PLAY=args.seed, XT_PLAY_SHORT='1',
           XT_KEYS='D' * args.presses, XT_KEYS_MS=str(args.ms), XT_SHOT=str(assets / 'screen.ppm'), XT_SHOT_MS=str(total_ms), XT_SHOT_FRAME='2147483647')
binary = Path(args.binary) if args.binary else root / 'client/build/tube360'
t0 = time.time()
with (work / 'log.txt').open('w') as log:
    subprocess.run([str(binary)], env=env, cwd=assets, stdout=log, stderr=subprocess.STDOUT, timeout=total_ms / 1000 + 120, check=True)
text = (work / 'log.txt').read_text()
asked = re.findall(r'player: pedido (\S{11}) ', text)
distinct = list(dict.fromkeys(asked))
print(f'{time.time() - t0:.0f} s de app, {len(asked)} pedidos de vídeo, {len(distinct)} Shorts distintos')
for line in re.findall(r'shorts: (?:fila|pedindo|leva)[^\n]*', text)[:12]:
    print('  ' + line)
levas = re.findall(r'shorts: leva (\d+) ids, \+(-?\d+) novos \(fila (\d+)\)', text)
print(f'  {len(levas)} levas recebidas; fila final {levas[-1][2] if levas else "?"}')
repeated = len(asked) - len(distinct)
ok = len(distinct) >= args.min and repeated == 0
print('PASS' if ok else 'FALHOU', f'(repetidos={repeated}, esperado >= {args.min} distintos)')
if args.shot:
    from PIL import Image
    Image.open(assets / 'screen.ppm').convert('RGB').save(args.shot)
sys.exit(0 if ok else 1)
