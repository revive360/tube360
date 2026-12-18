#!/usr/bin/env python3
"""Dicas do Short em 640x480 (tela 4:3, layout 960x720) no app de PC: um quadro por idioma, tamanho de texto e foco (vídeo / ações), e a medida
que o app mesmo grava no log ("shorts: dicas 4:3 ... fundo X px de Y livres"). O Short vem da rede pública (sem conta); só o layout importa.
Uso: hints43.py <executável> <pasta de saída> [--langs pt,en,es,ar] [--sizes 0,1,2] [--focus 0,1] [--prefix antes] [--check]
--check: sai com 1 se alguma combinação deixar as dicas ocultas ou mais largas que o espaço livre ao lado do Short (não podem cobri-lo)."""
from pathlib import Path
import argparse, os, re, subprocess, sys
from PIL import Image

ap = argparse.ArgumentParser()
ap.add_argument('binary'); ap.add_argument('out')
ap.add_argument('--langs', default='pt,en,es,ar'); ap.add_argument('--sizes', default='0,2'); ap.add_argument('--focus', default='0,1')
ap.add_argument('--prefix', default='depois'); ap.add_argument('--check', action='store_true'); ap.add_argument('--seed', default='d99vrWc2m7E')
ap.add_argument('--root', default=str(Path(__file__).resolve().parents[2]))
args = ap.parse_args()
out = Path(args.out).resolve(); out.mkdir(parents=True, exist_ok=True)
root = Path(args.root)
bad = []
for lang in args.langs.split(','):
    for size in args.sizes.split(','):
        for focus in args.focus.split(','):
            name = f'{args.prefix}-{lang}-texto{size}-foco{focus}'
            assets = out / '_assets' / name
            subprocess.run(['rm', '-rf', str(assets)], check=True); assets.mkdir(parents=True)
            for font in (root / 'client/assets').glob('*.ttf'):
                (assets / font.name).write_bytes(font.read_bytes())
            (assets / 'settings.txt').write_text(f'lang={lang}\ncols=4\nquality=720\nsound=tv\noutput_height=480\ntext_size={size}\nvideo_fit=fit\ncaptions=off\n')
            keys = ('L' if lang == 'ar' else 'R') if focus == '1' else ''
            env = {k: v for k, v in os.environ.items() if not k.startswith(('XT_', 'F47_'))}
            env.update(HOME=str(assets / 'home'), XDG_CONFIG_HOME=str(assets / 'config'), XDG_CACHE_HOME=str(assets / 'cache'), SDL_VIDEO_DRIVER='offscreen',
                       SDL_AUDIODRIVER='dummy', SDL_AUDIO_DRIVER='dummy', LP_NUM_THREADS='2', XT_CAST_DISABLE='1', XT_ASSETS=str(assets), XT_PLAY=args.seed,
                       XT_PLAY_SHORT='1', XT_KEYS=keys, XT_KEYS_MS='1500', XT_SHOT=str(assets / 'screen.ppm'), XT_SHOT_MS='8000', XT_SHOT_FRAME='2147483647')
            with (assets / 'log.txt').open('w') as log:
                subprocess.run([args.binary], env=env, cwd=assets, stdout=log, stderr=subprocess.STDOUT, timeout=90, check=True)
            image = Image.open(assets / 'screen.ppm').convert('RGB')
            image.save(out / f'{name}.png')
            text = (assets / 'log.txt').read_text()
            m = re.findall(r'shorts: dicas 4:3 (visiveis|ocultas)[^,]*, fundo (\d+) px de (\d+) livres', text)
            layout = re.findall(r'layout: (\S+), (\S+), texto (\S+)', text)[-1:]
            note = f'{m[-1][0]} fundo {m[-1][1]} de {m[-1][2]} livres' if m else 'sem linha de dicas 4:3 no log (build anterior)'
            print(f'{name:28} {image.size} {layout} {note}', flush=True)
            if args.check and (not m or m[-1][0] != 'visiveis' or int(m[-1][1]) > int(m[-1][2])):
                bad.append(name)
if args.check:
    print('PASS: dicas fora do Short em todas as combinações' if not bad else 'FALHOU: ' + ', '.join(bad))
    sys.exit(1 if bad else 0)
