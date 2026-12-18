#!/usr/bin/env python3
"""Ícones dos botões (Configurações → Ícones dos botões) no app de PC de verdade (offscreen, rede fechada, sem conta real).
Cada tela sai nos dois estilos (padrão One/Series e Xbox 360) em 720p, 1080p, TV SD 4:3 e com o texto "Maior", e as PNG lado a lado vão para a pasta de saída.
Prova nos pixels: no estilo 360 as esferas A/X/Y (cor e tamanho) e os bumpers aparecem onde o mapa de botões manda; no padrão não aparecem.
Prova de comportamento: a linha do Configurações liga e desliga, grava `button_icons=` no settings.txt e a próxima abertura usa o estilo salvo;
instalação antiga (sem a linha) e valor desconhecido ficam no padrão.
uso: run.py <raiz da árvore com client/build pronto> [pasta das PNG] [nomes dos casos...]
env: BASE_REPLAY=<tube360-replay de antes da mudança> compara o estilo padrão pixel a pixel com o que o app fazia antes."""
import json
import os
import re
import shutil
import sys
import tempfile
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(sys.argv[1]).resolve()
sys.path.insert(0, str(ROOT / 'tests'))
import offscreen
from settings_nav import seq

PNG = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else ROOT.parent / 'rodada-042/prints-i'
WANTED = set(sys.argv[3:])
BASE = Path(os.environ['BASE_REPLAY']).resolve() if os.environ.get('BASE_REPLAY') else None
WORK = Path(os.environ.get('TUBE360_TEST_WORK') or tempfile.mkdtemp(prefix='tube360-button-icons-'))
PNG.mkdir(parents=True, exist_ok=True)
B = offscreen.prepare(ROOT, WORK, long_video=True)

# ---------------------------------------------------------------- as cores das esferas vêm do código (ui_cards.hpp), não de uma cópia
CARDS = (ROOT / 'client/src/ui_cards.hpp').read_text()
BALLS = {k: int(re.search(r'BALL_%s = rgb\(0x([0-9a-f]{6})\)' % k, CARDS).group(1), 16) for k in 'AXY'}


def hsv(a):
    a = a.astype(np.float32) / 255
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    mx, mn = a.max(-1), a.min(-1)
    d = mx - mn + 1e-9
    h = np.where(mx == r, ((g - b) / d) % 6, np.where(mx == g, (b - r) / d + 2, (r - g) / d + 4)) / 6
    return h, d / (mx + 1e-9), mx


def ball_pixels(image, key, only=None):
    """Pixels saturados no tom da esfera (o degradê e o brilho mudam o valor, não o tom); `only`: máscara dos pixels que contam."""
    hex_ = BALLS[key]
    base = np.array([[[(hex_ >> 16) & 255, (hex_ >> 8) & 255, hex_ & 255]]], dtype=np.uint8)
    h0 = float(hsv(base)[0][0, 0])
    h, s, v = hsv(np.asarray(image))
    dh = np.minimum(abs(h - h0), 1 - abs(h - h0))
    hit = (dh < .045) & (s > .5) & (v > .35)
    return int((hit if only is None else hit & only).sum())


def bumper_pixels(image, only=None):
    """Cinza claro quase sem cor: o corpo dos bumpers LB/RB do 360 (o padrão não tem nada nessa faixa fora do texto branco)."""
    h, s, v = hsv(np.asarray(image))
    hit = (s < .08) & (v > .74) & (v < .93)
    return int((hit if only is None else hit & only).sum())


# ---------------------------------------------------------------- comentários: a mesma bancada de client/src/yt/tests/comments-ui (ui_comments_fixture.hpp), só o suficiente para o painel
TAB = '\t'
def row(kind, ident, author, time, likes, replies, text, pinned=0, heart=0, owner=0, vote=0):
    return TAB.join([kind, ident, author, time, likes, str(replies), str(pinned), str(heart), str(owner), str(vote), text])
COMMENTS = WORK / 'comments.fixture.txt'
COMMENTS.write_text('\n'.join(['account\t1', 'count\t1,2 mil', 'state\tlist', 'tail\tnone', 'rstate\tlist', 'rtail\tnone', 'ratefail\t0', 'selected\t0'] + [
    row('c', 'p1', '@lunarlena', 'há 2 dias', '12 mil', 214, 'The part where the oceans start freezing in a week genuinely scared me.', pinned=1, heart=1),
    row('c', 'p2', '@dev_on_a_budget', 'há 1 dia', '8,4 mil', 96, 'Kurzgesagt really said "what if" and then ruined my sleep schedule again'),
    row('c', 'p3', '@physics_dad', 'há 3 dias', '3,1 mil', 41, 'Fun fact: the Sun core makes about as much heat per volume as a compost heap.'),
    row('c', 'p4', '@watching_on_360', 'há 5 horas', '1,2 mil', 12, 'Watching this on an Xbox 360 in 2026 hits different'),
]) + '\n')
VIDEO_COMMENTS = '....V' + 'R' * 7 + 'A'   # opções do player, anda até o ícone de comentários e abre

# (nome, argumentos de shoot, esferas esperadas no 360, bumpers esperados, configs)
ALL = ['720', '1080', 'sd', 'sd-maior', '720-maior']
CONFIGS = {'720': {}, '1080': dict(height=1080), 'sd': dict(sd=True), 'sd-maior': dict(sd=True, size=2), '720-maior': dict(size=2)}
CASES = [
    ('home', dict(local={'version': 1, 'later': [{'id': 'b44Local002', 'title': 'Video para depois', 'channel': 'Canal', 'duration': 600, 'position': 0, 'order': 2}], 'history': [{'id': 'b44Local001', 'title': 'Video local', 'channel': 'Canal', 'duration': 600, 'position': 120, 'order': 1}]}), 'XY', False, ALL),
    ('busca', dict(XT_SCREEN='search'), 'AX', False, ALL),
    ('configuracoes', dict(XT_SCREEN='settings', keys=seq(21)), '', True, ALL),
    ('player', dict(XT_PLAY='R6MlUcmOul8', keys='....V', ms=4500), 'Y', True, ['720', '1080', 'sd-maior']),
    ('comentarios', dict(XT_PLAY='R6MlUcmOul8', keys=VIDEO_COMMENTS, ms=7000, XT_COMMENTS_FIXTURE=COMMENTS), 'A', True, ['720', '1080', 'sd-maior']),
]
SIZES = {'720': (1280, 720), '1080': (1920, 1080), 'sd': (640, 480), 'sd-maior': (640, 480), '720-maior': (1280, 720)}


def side_by_side(left, right, path, title):
    scale = 1 if left.width <= 1280 else 2 / 3
    size = (round(left.width * scale), round(left.height * scale))
    sheet = Image.new('RGB', (size[0] * 2 + 12, size[1] + 28), (30, 30, 34))
    sheet.paste(left.resize(size, Image.LANCZOS) if scale != 1 else left, (0, 28))
    sheet.paste(right.resize(size, Image.LANCZOS) if scale != 1 else right, (size[0] + 12, 28))
    draw = ImageDraw.Draw(sheet)
    draw.text((8, 8), f'{title}: Xbox One / Series (padrao)', fill=(235, 235, 235))
    draw.text((size[0] + 20, 8), f'{title}: Xbox 360', fill=(235, 235, 235))
    sheet.save(path)


def check_style(name, cfg, series, x360, balls, bumpers):
    """O 360 acende as esferas e os bumpers esperados; o padrão não."""
    scale = (SIZES[cfg][1] / 720) ** 2
    changed = (np.abs(np.asarray(series).astype(int) - np.asarray(x360).astype(int)).max(-1) > 0)   # só o que o estilo mudou
    assert changed.any(), (name, cfg, 'o estilo 360 não mudou nenhum pixel')
    assert changed.mean() < .12, (name, cfg, 'o estilo mexeu em mais que as dicas', float(changed.mean()))
    for key in balls:
        a, b = ball_pixels(series, key, changed), ball_pixels(x360, key, changed)
        # o padrão só tem a letra colorida (dezenas de pixels); a esfera acrescenta centenas
        assert b - a >= 150 * scale, (name, cfg, 'esfera', key, 'padrão', a, '360', b)
    if bumpers:
        a, b = bumper_pixels(series, changed), bumper_pixels(x360, changed)
        assert b >= a + 600 * scale, (name, cfg, 'bumpers', 'padrão', a, '360', b)


results = []
if __name__ == '__main__':
    for name, kw, balls, bumpers, configs in CASES:
        if WANTED and name not in WANTED:
            continue
        for cfg in configs:
            shots = {}
            for style in ('series', '360'):
                r = offscreen.shoot(ROOT, B, WORK, f'{name}-{cfg}-{style}', style=style, **CONFIGS[cfg], **kw)
                assert r['image'].size == SIZES[cfg], (name, cfg, r['image'].size)
                if 'XT_COMMENTS_FIXTURE' in kw:
                    assert 'comentarios: fixture' in r['log'] or 'fixture' in r['log'], (name, cfg, r['log'][-600:])
                shots[style] = r['image']
            check_style(name, cfg, shots['series'], shots['360'], balls, bumpers)
            side_by_side(shots['series'], shots['360'], PNG / f'{name}-{cfg}.png', f'{name} {cfg}')
            if BASE and name in ('home', 'player', 'comentarios'):   # o padrão não mudou nada do que o app desenhava antes
                before = offscreen.shoot(ROOT, B, WORK, f'{name}-{cfg}-base', style=None, binary=BASE, **CONFIGS[cfg], **kw)['image']
                now = shots['series']
                diff = np.asarray(before).astype(int) - np.asarray(now).astype(int)
                changed = (abs(diff).sum(-1) > 0)
                if name == 'home':
                    # Home: a comparação é da imagem INTEIRA (as abas inclusas). Com conta e lista local vazia o item 19 esconde "· Neste console"; por isso a Home
                    # roda com as duas listas locais com 1 item (a aba existe no app de antes e no de agora) e qualquer mudança de cor das abas falha.
                    assert not changed.any(), (name, cfg, 'o estilo padrão difere do app de antes', int(changed.sum()))
                else:
                    # Player e comentários: só os dígitos do relógio (canto de baixo à esquerda) e a faixa da barra de progresso (a bolinha anda com o tempo real)
                    # ficam de fora; a fileira de ícones de controle (à direita) e a dica do item em foco continuam comparadas. Poucos pixels de borda de vídeo
                    # e de fade são tolerados (<= 48; o mutante de controles muda milhares).
                    height, width = changed.shape
                    changed[int(height * 0.86):, :int(width * 0.36)] = False          # dígitos do relógio
                    changed[int(height * 0.835):int(height * 0.885), :] = False       # barra de progresso
                    assert int(changed.sum()) <= 48, (name, cfg, 'o estilo padrão difere do app de antes', int(changed.sum()))
            results.append((name, cfg))
            print('ok', name, cfg, flush=True)

    # ---- a linha do Configurações: liga, grava, persiste, desliga; sem a linha ou com valor estranho fica no padrão
    if not WANTED or 'persistencia' in WANTED:
        def style_of(settings_txt):
            m = re.search(r'^button_icons=(.*)$', settings_txt, re.M)
            return m.group(1) if m else None
        old = offscreen.shoot(ROOT, B, WORK, 'persist-instalacao-antiga', style=None)         # settings.txt sem a linha
        assert ball_pixels(old['image'], 'X') < 150, 'instalação antiga deveria abrir no padrão'
        junk = offscreen.shoot(ROOT, B, WORK, 'persist-valor-estranho', style=None, settings='button_icons=abc\n')
        assert ball_pixels(junk['image'], 'X') < 150
        on = offscreen.shoot(ROOT, B, WORK, 'persist-liga', style='series', XT_SCREEN='settings', keys=seq(21, 'R'))
        assert style_of(on['settings']) == '360', on['settings']
        again = offscreen.shoot(ROOT, B, WORK, 'persist-reabre', style='360')                   # o que foi gravado volta na próxima abertura
        assert ball_pixels(again['image'], 'X') >= 200 and ball_pixels(again['image'], 'Y') >= 200
        off = offscreen.shoot(ROOT, B, WORK, 'persist-desliga', style='360', XT_SCREEN='settings', keys=seq(21, 'R'))
        assert style_of(off['settings']) == 'series', off['settings']
        left = offscreen.shoot(ROOT, B, WORK, 'persist-esquerda', style='360', XT_SCREEN='settings', keys=seq(21, 'L'))   # a seta para a esquerda também alterna
        assert style_of(left['settings']) == 'series', left['settings']
        # trocar o idioma e outras linhas não perde o estilo salvo
        kept = offscreen.shoot(ROOT, B, WORK, 'persist-troca-idioma', style='360', XT_SCREEN='settings', keys=seq(5, 'R'))
        assert style_of(kept['settings']) == '360' and 'lang=' in kept['settings'], kept['settings']
        print('ok persistencia', flush=True)

    print('PASS button-icons', len(results), 'telas ->', PNG)
    if not os.environ.get('TUBE360_TEST_WORK'):
        shutil.rmtree(WORK, ignore_errors=True)
