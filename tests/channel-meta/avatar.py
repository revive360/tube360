#!/usr/bin/env python3
"""Avatar redondo e metadados da página de canal, no app de PC de verdade (offscreen, rede fechada, conta de mentira).

Uso: avatar.py <pasta de trabalho> [--prints PASTA] [--label NOME] [--binary tube360-replay] [--only cena ...]
  --binary  o `tube360-replay` a usar (padrão: o de <trabalho>/_B, ligado com o client/build desta árvore). Para o "antes", passe o da base
            (release-043) e `--label antes`.
Cenas: search (cartão do canal em destaque, 76 px lógicos) e channel/channel-videos (avatar do cabeçalho de 72 px e os cartões), em
1280x720, 1920x1080 e 640x480 (SD 4:3). O avatar de teste é quadrado, de borda magenta lisa: a cobertura de cada pixel sai do canal vermelho.
Na cena `search` mede o disco (alfa fora do círculo, largura/altura, borda suavizada em SD) e sai com 1 se reprovar."""
from pathlib import Path
import argparse
import json
import math
import shutil
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tests'))
import offscreen  # noqa: E402
from PIL import Image, ImageDraw  # noqa: E402

BG = (24, 24, 27)   # cor do cartão (ui::SURFACE) só aproximada: a cobertura usa o canal vermelho contra o fundo medido ao lado do disco


def make_avatar(path, size=640):
    """Quadrado de borda magenta lisa e miolo com detalhe fino (anéis e listras) para expor serrilhado."""
    image = Image.new('RGB', (size, size), (255, 0, 200))
    draw = ImageDraw.Draw(image)
    for k in range(0, size // 2, 14):
        shade = 255 if (k // 14) % 2 == 0 else 60
        draw.ellipse([k, k, size - k, size - k], outline=(shade, 200 - shade // 2, 40 + shade // 3), width=5)
    for x in range(0, size, 24):
        draw.line([(x, 0), (x, size)], fill=(255, 255, 255), width=1)
    image.save(path)


def route_avatars(replay):
    """Todo avatar (yt3/ggpht/googleusercontent) do replay sai com o quadrado de teste; miniaturas de vídeo seguem na `art.png`."""
    make_avatar(replay / 'avatar.png')
    manifest = json.loads((replay / 'responses.json').read_text())
    n = 0
    for entry in manifest['requests']:
        if any(host in entry.get('url', '') for host in ('ggpht.com/', 'googleusercontent.com/', 'yt3.')):
            entry['file'] = 'avatar.png'; n += 1
    import re
    known = {e['url'] for e in manifest['requests']}
    for f in replay.glob('*.json'):
        if f.name == 'responses.json': continue
        for m in re.finditer(r'(?:https:)?//(?:yt3\.ggpht\.com|yt3\.googleusercontent\.com|lh3\.googleusercontent\.com)/[^"\\ ]+', f.read_text()):
            u = m.group(0); u = u if u.startswith('https:') else 'https:' + u
            base = u.rsplit('=', 1)[0]
            for url in (u, base + '=w320-h320-l90-rj', base + '=w120-h120-l90-rj'):
                if url not in known:
                    manifest['requests'].insert(0, dict(url=url, file='avatar.png', fields={})); known.add(url); n += 1
    (replay / 'responses.json').write_text(json.dumps(manifest))
    return n


def disc_metrics(image):
    """Mede o disco do avatar de teste no cartão em destaque da busca (canto superior esquerdo da imagem). O disco é magenta de borda lisa
    sobre o cartão escuro: acha a caixa dos pixels magenta, o centro e o raio, e conta
      leak  = pixels bem diferentes do fundo a mais de r+2 px do centro (alfa fora do círculo: pílula, quina, halo)
      edge  = pixels de borda com cobertura parcial por px de circunferência (borda suavizada: 0 = borda dura, serrilhada)
      ratio = largura/altura do disco."""
    px = image.load(); W, H = image.size
    region = (0, int(H * .15), int(W * .30), int(H * .45))
    mag = [(x, y) for y in range(region[1], region[3]) for x in range(region[0], region[2]) if px[x, y][0] > 180 and px[x, y][2] > 100 and px[x, y][1] < 140]
    if len(mag) < 50: return None
    xs = [p[0] for p in mag]; ys = [p[1] for p in mag]
    x0, x1, y0, y1 = min(xs) - 10, max(xs) + 11, min(ys) - 10, max(ys) + 11
    bg = px[x0, y0]
    def diff(p): return max(abs(p[i] - bg[i]) for i in range(3))
    solid = [(x, y) for y in range(y0, y1) for x in range(x0, x1) if diff(px[x, y]) > 60]
    sx = [p[0] for p in solid]; sy = [p[1] for p in solid]
    cx, cy = (min(sx) + max(sx) + 1) / 2, (min(sy) + max(sy) + 1) / 2
    r = (max(sx) - min(sx) + 1 + max(sy) - min(sy) + 1) / 4
    leak = edge = 0
    for y in range(y0, y1):
        for x in range(x0, x1):
            d = diff(px[x, y]); dist = math.hypot(x + .5 - cx, y + .5 - cy)
            if d > 60 and dist > r + 1.5: leak += 1
            if 15 < d <= 60 and abs(dist - r) < 2.5: edge += 1
    return dict(r=round(r, 1), ratio=round((max(sx) - min(sx) + 1) / (max(sy) - min(sy) + 1), 3), leak=leak, edge=round(edge / (2 * math.pi * r), 2))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('work'); ap.add_argument('--prints', default=None); ap.add_argument('--label', default='depois')
    ap.add_argument('--binary', default=None, help='tube360-replay da base (para o "antes"); o replay da árvore em teste serve de rede fechada')
    ap.add_argument('--only', nargs='*', default=[])
    a = ap.parse_args()
    work = Path(a.work).resolve(); work.mkdir(parents=True, exist_ok=True)
    b = offscreen.prepare(ROOT, work)
    print('avatares roteados:', route_avatars(b / 'replay'))
    prints = Path(a.prints).resolve() if a.prints else work / 'prints'
    prints.mkdir(parents=True, exist_ok=True)
    scenes = [
        ('search', dict(XT_NAV='search', XT_NAV_QUERY='astronomia'), '', 3500),
        ('channel', dict(XT_NAV='channel', XT_NAV_ID='UC_x5XG1OV2P6uZZ5FSM9Ttw'), '', 3500),
        ('channel-videos', dict(XT_NAV='channel', XT_NAV_ID='UC_x5XG1OV2P6uZZ5FSM9Ttw'), 'DR', 4500),
    ]
    sizes = [('720', dict(height=720)), ('1080', dict(height=1080)), ('480sd', dict(height=480, sd=True))]
    failed = []
    for name, env, keys, ms in scenes:
        if a.only and name not in a.only: continue
        for tag, kw in sizes:
            shot = offscreen.shoot(ROOT, b, work / 'shots', f'{a.label}-{name}-{tag}', ms=ms, keys=keys, binary=a.binary, **kw, **env)
            out = prints / f'{a.label}-{name}-{tag}.png'
            shot['image'].save(out)
            line = f'{out.name} {shot["image"].size}'
            if name == 'search':
                m = disc_metrics(shot['image'])
                line += f' {m}'
                # círculo: sem alfa fora dele, largura = altura, e (SD) borda suavizada em vez de degraus
                if not m or m['leak'] > 0 or abs(m['ratio'] - 1) > .03 or (tag == '480sd' and m['edge'] < .2): failed.append(out.name)
            print(line, flush=True)
    if failed:
        print('REPROVADO:', ', '.join(failed)); return 1
    print('avatar: ok')
    return 0


if __name__ == '__main__':
    sys.exit(main())
