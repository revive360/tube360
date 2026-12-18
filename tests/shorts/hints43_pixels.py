#!/usr/bin/env python3
"""Dicas do Short em 640x480 (4:3) medidas no PIXEL, não no log: o Short de barras coloridas (testsrc2 9:16) da bancada f22 de tests/aspect,
e a borda do Short perto das dicas não pode escurecer (o fundo das dicas cobria 4 px dela enquanto o log dizia "fundo 230 de 254 livres").
Também confere que as dicas aparecem (texto claro do lado de fora). Sem rede nem conta: transporte gravado, offscreen, sem som.
Uso: hints43_pixels.py <tube360-replay> <pasta f22 com replay-916 (rode client/src/yt/tests/aspect/run.py antes)> <pasta das PNG> [--langs pt,en,es,ar] [--sizes 0,1,2]
Sai com 1 se alguma combinação cobre o Short ou esconde as dicas."""
from pathlib import Path
import argparse, os, shutil, subprocess, sys
from PIL import Image

ap = argparse.ArgumentParser()
ap.add_argument('binary'); ap.add_argument('work'); ap.add_argument('out')
ap.add_argument('--langs', default='pt,en,es,ar'); ap.add_argument('--sizes', default='0,1,2'); ap.add_argument('--focus', default='0,1')
args = ap.parse_args()
ROOT = Path(__file__).resolve().parents[2]
work, out = Path(args.work).resolve(), Path(args.out).resolve(); out.mkdir(parents=True, exist_ok=True)
replay = work / 'replay-916'
if not (replay / 'responses.json').exists():
    sys.exit('falta a bancada: rode client/src/yt/tests/aspect/run.py <raiz> ' + str(work) + ' antes (ela cria replay-916)')
def red_replay():
    dest = work / 'replay-r916'
    if dest.exists(): return dest
    dest.mkdir()
    for f in replay.iterdir():
        if f.name != 'v.mp4': (dest / f.name).symlink_to(f.resolve())
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'lavfi', '-i', 'color=c=red:size=406x720:rate=30:duration=12', '-t', '12', '-c:v', 'libx264', '-preset', 'ultrafast',
                    '-pix_fmt', 'yuv420p', '-threads', '2', '-g', '30', '-an', '-movflags', '+faststart', str(dest / 'v.mp4')], check=True)
    return dest


def run_red(assets, name, lang, size, focus):
    red = red_replay(); a2 = assets.parent / (assets.name + '-red'); shutil.rmtree(a2, ignore_errors=True); shutil.copytree(assets, a2)
    keys = ('......' + ('L' if lang == 'ar' else 'R')) if focus == '1' else ''
    env = dict(os.environ, HOME=str(a2), SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy', SDL_AUDIODRIVER='dummy', XT_ASSETS=str(a2), XT_CAST_DISABLE='1',
               XT_CATALOG_REPLAY=str(red), XT_ACCOUNT_FIXTURES=str(accounts), XT_KEYS=keys, XT_KEYS_MS='200', XT_SHOT=str(a2 / 'screen.ppm'), XT_SHOT_MS='3000',
               XT_PLAY='4p_9OPKgcDE', XT_PLAY_SHORT='1')
    with (a2 / 'app.log').open('w') as handle:
        subprocess.run([args.binary], env=env, stdout=handle, stderr=subprocess.STDOUT, timeout=60, check=True)
    return Image.open(a2 / 'screen.ppm').convert('RGB')


accounts = ROOT / 'bench/account/fixtures'
bad = []
for lang in args.langs.split(','):
    for size in args.sizes.split(','):
        for focus in args.focus.split(','):
            name = f'{lang}-texto{size}-foco{focus}'
            assets = work / f'dicas43-{name}'
            shutil.rmtree(assets, ignore_errors=True); assets.mkdir()
            for font in (ROOT / 'client/assets').glob('*.ttf'): shutil.copyfile(font, assets / font.name)
            (assets / 'settings.txt').write_text(f'lang={lang}\ncols=4\nquality=720\nsound=tv\noutput_height=480\nvideo_fit=fit\ncaptions=off\ntext_size={size}\n')
            keys = ('......' + ('L' if lang == 'ar' else 'R')) if focus == '1' else ''  # tecla depois de o Short abrir: cedo demais ela se perde e o caso vira foco 0
            env = dict(os.environ, HOME=str(assets), SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy', SDL_AUDIODRIVER='dummy', XT_ASSETS=str(assets),
                       XT_CAST_DISABLE='1', XT_CATALOG_REPLAY=str(replay), XT_ACCOUNT_FIXTURES=str(accounts), XT_KEYS=keys, XT_KEYS_MS='200',
                       XT_SHOT=str(assets / 'screen.ppm'), XT_SHOT_MS='3000', XT_PLAY='4p_9OPKgcDE', XT_PLAY_SHORT='1')
            with (assets / 'app.log').open('w') as handle:
                subprocess.run([args.binary], env=env, stdout=handle, stderr=subprocess.STDOUT, timeout=60, check=True)
            image = Image.open(assets / 'screen.ppm').convert('RGB'); image.save(out / f'{name}.png')
            w, h = image.size
            row = [max(image.getpixel((x, 100))) for x in range(w)]
            lit = [x for x, v in enumerate(row) if v > 60]
            edge_l, edge_r = lit[0], lit[-1]                                  # o Short de verdade (altura toda do framebuffer)
            rtl = lang == 'ar'
            cols = range(edge_r - 5, edge_r + 1) if rtl else range(edge_l, edge_l + 6)
            band = range(180, 316)                                            # faixa das dicas (acima do degradê do título)
            dark = sum(1 for x in cols for y in band if max(image.getpixel((x, y))) < 100)
            side = (edge_r + 4, 0, w, h) if rtl else (0, 0, edge_l - 4, h)     # do lado de fora: o texto das dicas
            text = sum(1 for v in image.crop(side).convert('L').tobytes() if v > 170)
            # Do outro lado fica a coluna de ações: nem o fundo nem as bolinhas e rótulos podem entrar no Short (cobriam até ~30 px dele).
            # Fora o topo e a base, onde o próprio testsrc2 tem a caixa escura do relógio.
            acols = range(edge_l, edge_l + 6) if rtl else range(edge_r - 5, edge_r + 1)
            # A faixa da coluna de ações inteira (133..375 px em 480; 117..381 com texto Maior) mede-se num Short VERMELHO CHAPADO: nele só o fundo da coluna
            # é escuro (o testsrc2 tem barras escuras na borda e o degradê do título escurece o pé, o que obrigava a medir só 44% da coluna).
            acols = range(edge_l, edge_l + 6) if rtl else range(edge_r - 5, edge_r + 1)
            ared = run_red(assets, name, lang, size, focus)
            # Quanto da coluna de ações (fundo, bolinhas e rótulos cinza) entra na faixa de 70 px do Short do lado dela: no vermelho chapado conta QUALQUER pixel
            # que não seja o vermelho do vídeo (nem o dele escurecido pelo degradê): cinza/branco (G>60) ou fundo escuro (R<100). O título fica à esquerda.
            inner = range(edge_l, edge_l + 70) if rtl else range(edge_r - 69, edge_r + 1)
            adark = sum(1 for x in inner for y in range(100, h - 100) if (lambda p: p[1] > 60 or p[0] < 100)(ared.getpixel((x, y))))
            last_red = (ared.copy(), inner, h)
            video_ok = max(ared.getpixel((x, 200))[0] for x in range(edge_l + 80, edge_l + 90)) > 200 if edge_r - edge_l > 200 else True
            aside = (0, 0, edge_l - 4, h) if rtl else (edge_r + 4, 0, w, h)
            atext = sum(1 for v in image.crop(aside).convert("L").tobytes() if v > 120)  # rótulo fora de foco é cinza (#a1a1aa)
            focused = focus == '0' or 'shorts: foco 1' in (assets / 'app.log').read_text(errors='replace')
            ok = dark == 0 and text > 150 and adark == 0 and atext > 150 and focused and video_ok
            print(f'{name:18} Short x {edge_l}..{edge_r}  pixels escurecidos na borda {dark:4}  texto claro fora do Short {text:5}  '
                  f'ações: borda {adark:4} texto {atext:5}{"" if focused else "  foco não pegou"}{"" if video_ok else "  vídeo não apareceu na rodada vermelha"}  {"ok" if ok else "FALHOU"}', flush=True)
            if not ok: bad.append(name)
# O teste não pode ficar cego: um fundo de coluna jogado para dentro do Short, nas linhas de baixo da coluna, tem de ser contado (mutante simulado no pixel).
img, cols, hh = last_red
for x in list(cols)[10:40]:
    for y in range(hh - 190, hh - 150): img.putpixel((x, y), (161, 161, 170))   # rótulo cinza (#a1a1aa) dentro do Short
blind = sum(1 for x in cols for y in range(100, hh - 100) if (lambda p: p[1] > 60 or p[0] < 100)(img.getpixel((x, y)))) == 0
if blind: bad.append('o teste não enxerga rótulo cinza dentro do Short')
print('PASS: dicas e coluna de ações fora do Short, no pixel' if not bad else 'FALHOU: ' + ', '.join(bad))
sys.exit(1 if bad else 0)
