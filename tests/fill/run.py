#!/usr/bin/env python3
"""Menos pixels escritos por quadro em 1080p, com zero pixel diferente (client/src/fill_cull.hpp + gfx::backdrop).
Cada tela roda no app de PC de verdade (offscreen, rede fechada) em 720p, 1080p e 640x480, em português e árabe, DUAS vezes: com o desenho antigo
(XT_FILL_OPT=0: fundo por retângulo, lista de desenho inteira) e com a poda ligada. As imagens têm de ser idênticas byte a byte; os pixels escritos
(XT_FILL_STATS=1: soma da área recortada de cada triângulo desenhado) e os draws saem numa tabela, e cada tela tem um teto de camadas
(pixels escritos / pixels do framebuffer) para o fundo opaco não voltar a ser desenhado.
Etapa 1 (sem app): fill-cull-test, e os mutantes de fill_cull.hpp, que precisam todos derrubar o teste.
uso: run.py <raiz com client/build pronto> [pasta das PNG] [nomes dos casos...]
env: BASE_REPLAY=<tube360-replay de antes da mudança> compara também com o executável antigo; FILL_TABLE=<arquivo> grava a tabela em Markdown;
     FILL_QUICK=1 só 1080p em português; TUBE360_TEST_WORK=<pasta> reaproveita a bancada."""
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path
from PIL import Image
import numpy as np

ROOT = Path(sys.argv[1]).resolve()
sys.path.insert(0, str(ROOT / 'tests'))
import offscreen
from settings_nav import seq

PNG = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else Path(tempfile.mkdtemp(prefix='tube360-fill-png-'))
WANTED = set(sys.argv[3:])
BASE = Path(os.environ['BASE_REPLAY']).resolve() if os.environ.get('BASE_REPLAY') else None
WORK = Path(os.environ.get('TUBE360_TEST_WORK') or tempfile.mkdtemp(prefix='tube360-fill-'))
QUICK = bool(os.environ.get('FILL_QUICK'))
PNG.mkdir(parents=True, exist_ok=True)

# ---------------------------------------------------------------- etapa 1: bancada pura e mutantes
HEADER = ROOT / 'client/src/fill_cull.hpp'
MUTANTS = [   # (descrição, trecho original, troca): cada um tem de derrubar tests/fill/test.cpp
    ('cobertura nunca vira limpeza (voltaria a desenhar o fundo opaco)', 'cover = params[2] == 0 && ux <= 1.f', 'cover = false && ux <= 1.f'),
    ('cobertura aceita a borda esfumada de 1080p', 'ux <= 1.f && uy <= 1.f && x0 <= 0', 'ux <= 9.f && uy <= 9.f && x0 <= 0'),
    ('sem a folga de 1 px e da distância assinada', 'const float margin = (0.5f + params[2] * 0.2929f) * u + 1.f;', 'const float margin = 0.f;'),
    ('canto arredondado ignorado', 'params[2] * 0.2929f', 'params[2] * 0.f'),
    ('alfa menor que 1 vale como opaco', 'v[i].a != 1.f ||', 'v[i].a > 1.f ||'),
    ('esfumado (sombra) vale como opaco', 'params[3] > 1.f ||', 'params[3] > 99.f ||'),
    ('esconde também o que vem DEPOIS do painel', 'const size_t end = o.at / 3;', 'const size_t end = tris;'),
    ('a cobertura continua desenhada além de virar limpeza', 'for (size_t t = 0; t < at / 3 + 2 && t < tris; ++t)', 'for (size_t t = 0; t < at / 3 && t < tris; ++t)'),
    ('oclusor pequeno também poda', 'else if (w * h < MIN_OCCLUDER * fbW * fbH) continue;', 'else if (false) continue;'),
    ('caixa de teste maior que a do oclusor', 'maxy <= o.box.y1)', 'maxy <= o.box.y1 + 9)'),
    ('uv fora de 0..1 aceito (distância assinada diferente)', 'v[0].u != 0 || v[0].v != 0 ||', 'v[0].u != 9 || v[0].v != 9 ||'),
    ('qualquer pipeline com a textura branca vale (image.frag)', 'if ((int)c.pipe != shapePipe || c.set != white || c.sc[2]) continue;', 'if (c.set != white || c.sc[2]) continue;'),
    ('SHAPE com qualquer textura vale', 'if ((int)c.pipe != shapePipe || c.set != white || c.sc[2]) continue;', 'if ((int)c.pipe != shapePipe || c.sc[2]) continue;'),
    ('cobertura só olha a escala em x (esticado)', 'ux <= 1.f && uy <= 1.f && x0', 'ux <= 1.f && x0'),
    ('folga pela escala menor', 'u = std::max(ux, uy);', 'u = std::min(ux, uy);'),
    ('esfumado entre 1 e 1,5 vale como opaco', 'params[3] > 1.f ||', 'params[3] > 1.5f ||'),
    ('render pass sem draw quando nada vem depois da cobertura', '{ dead[at / 3] = dead[at / 3 + 1] = 0; }', '{}'),
]


def stage_unit():
    out = WORK / 'unit'
    out.mkdir(parents=True, exist_ok=True)

    def build(header_dir, exe):
        subprocess.run(['g++', '-std=c++20', '-O1', '-w', '-I', str(header_dir), '-I', str(ROOT / 'client/src'), str(ROOT / 'tests/fill/test.cpp'), '-o', str(exe)],
                       check=True, stdout=subprocess.DEVNULL)
    exe = out / 'fill-test'
    build(ROOT / 'client/src', exe)
    run = subprocess.run([str(exe)], capture_output=True, text=True)
    assert run.returncode == 0, run.stdout + run.stderr
    print(run.stdout.strip(), flush=True)
    source = HEADER.read_text()
    for number, (what, old, new) in enumerate(MUTANTS):
        assert source.count(old) == 1, ('mutante sem alvo único', what)
        folder = out / f'm{number}'
        folder.mkdir(exist_ok=True)
        (folder / 'fill_cull.hpp').write_text(source.replace(old, new))
        try:
            build(folder, folder / 'test')   # -I da pasta do mutante vem antes do client/src
        except subprocess.CalledProcessError:
            raise AssertionError(('mutante não compila', what))
        result = subprocess.run([str(folder / 'test')], capture_output=True, text=True)
        assert result.returncode != 0, ('MUTANTE SOBREVIVEU', what)
        print('mutante derrubado:', what, flush=True)
    shutil.rmtree(out, ignore_errors=True)


# ---------------------------------------------------------------- etapa 2: o app de verdade
TAB = '\t'
def crow(kind, ident, author, time, likes, replies, text, pinned=0, heart=0, owner=0, vote=0):
    return TAB.join([kind, ident, author, time, likes, str(replies), str(pinned), str(heart), str(owner), str(vote), text])
COMMENTS = WORK / 'comments.fixture.txt'
COMMENTS.parent.mkdir(parents=True, exist_ok=True)
COMMENTS.write_text('\n'.join(['account\t1', 'count\t1,2 mil', 'state\tlist', 'tail\tnone', 'rstate\tlist', 'rtail\tnone', 'ratefail\t0', 'selected\t0'] + [
    crow('c', 'p1', '@lunarlena', 'há 2 dias', '12 mil', 214, 'The part where the oceans start freezing in a week genuinely scared me.', pinned=1, heart=1),
    crow('c', 'p2', '@dev_on_a_budget', 'há 1 dia', '8,4 mil', 96, 'Kurzgesagt really said "what if" and then ruined my sleep schedule again'),
    crow('c', 'p3', '@physics_dad', 'há 3 dias', '3,1 mil', 41, 'Fun fact: the Sun core makes about as much heat per volume as a compost heap.'),
]) + '\n')
PLAY = dict(XT_PLAY='R6MlUcmOul8')
VIDEO_COMMENTS = '....V' + 'R' * 7 + 'A'   # opções do player, anda até o ícone de comentários e abre
SHORT_COMMENTS = '....RDDA'                # foco nas ações do Short, desce até Comentários e abre
# (nome, argumentos de shoot, teto de camadas com a poda ligada em 1080p: pixels escritos / pixels do framebuffer)
CASES = [
    ('home', dict(), 0.9),
    ('busca', dict(XT_SCREEN='search'), 3.0),
    ('busca-resultados', dict(XT_NAV='search', XT_NAV_QUERY='astronomia'), 1.0),
    ('configuracoes', dict(XT_SCREEN='settings', keys=seq(23), ms=5500), 2.1),   # as teclas levam ~3,3 s e a lista ainda desliza depois da última: capturar em repouso
    ('player', dict(**PLAY, keys='....', ms=4500), 1.4),
    ('player-limpo', dict(**PLAY, keys='', ms=9000), 0.85),
    ('player-opcoes', dict(**PLAY, keys='....V', ms=4500), 1.4),
    ('player-comentarios', dict(**PLAY, keys=VIDEO_COMMENTS, ms=7000, XT_COMMENTS_FIXTURE=COMMENTS), 1.75),
    ('short', dict(**PLAY, XT_PLAY_SHORT='1', ms=8000), 1.15),
    ('short-comentarios', dict(**PLAY, XT_PLAY_SHORT='1', keys=SHORT_COMMENTS, ms=8000, XT_COMMENTS_FIXTURE=COMMENTS), 1.75),
    ('music', dict(XT_NAV='music', XT_MUSIC='1'), 0.45),
    ('music-tocando', dict(XT_NAV='radio', XT_NAV_ID='F12audio001', XT_MUSIC='1', ms=4500), 0.85),
    ('canal', dict(XT_NAV='channel', XT_NAV_ID='UC_x5XG1OV2P6uZZ5FSM9Ttw'), 1.2),
]
CONFIGS = [('1080', dict(height=1080)), ('720', dict(height=720)), ('sd', dict(sd=True))]
SIZES = {'1080': (1920, 1080), '720': (1280, 720), 'sd': (640, 480)}
LANGS = ['pt', 'ar']


def position(log):
    m = re.findall(r'captura: frame \d+, tempo \d+ ms, tela (\d+), vídeo \S*, posição ([\d.-]+)', log)
    return m[-1] if m else None


def same_position(reference, tag, lang, **kw):
    """Captura de novo até o vídeo estar na mesma posição da `reference` (até 8 vezes); None se nunca coincidir."""
    for _ in range(8):
        shot = offscreen.shoot(ROOT, B_HOLDER[0], WORK, tag, lang=lang, **kw)
        if position(shot['log']) == position(reference['log']):
            return shot
    return None


def caret_only(x, y):
    """Os pixels que diferem cabem numa caixa de cursor (até 6 x 49 px) e um dos lados é a cor de destaque A1 (ff0f3c)."""
    d = np.abs(x - y).max(-1) > 0
    ys, xs = np.where(d)
    if not len(ys) or xs.max() - xs.min() > 5 or ys.max() - ys.min() > 48:
        return False
    accent = np.array([255, 15, 60])
    return any(int((np.abs(side[d] - accent).max(-1) <= 80).sum()) for side in (x, y))


def parse(log):
    lines = [l for l in log.splitlines() if l.startswith('fill: ')]
    assert lines, 'sem linha "fill:" no log (XT_FILL_STATS)'
    f = dict(re.findall(r'(\w+)=([^ ]+)', lines[-1]))
    return dict(draws=int(f['draws']), tris=int(f['tris']), px=float(f['px']), layers=float(f['camadas']), shape=float(f['shape']), image=float(f['image']),
                text=float(f['text']), video=float(f['video']), clear=f['clear'])


B_HOLDER = [None]


def stage_app():
    B = offscreen.prepare(ROOT, WORK, long_video=True)
    B_HOLDER[0] = B
    rows, failures = [], []
    for name, kw, ceiling in CASES:
        if WANTED and name not in WANTED:
            continue
        for cfg, size_kw in CONFIGS:
            for lang in (['pt'] if QUICK else LANGS):
                if QUICK and cfg != '1080':
                    continue
                tag = f'{name}-{cfg}-{lang}'
                # A captura sai por tempo de parede: o relógio e a barra do player seguem a posição do vídeo (que cai em 3,96 ou 4,00 conforme a rodada)
                # e o cursor da busca pisca. Só vale comparar capturas na mesma posição, e uma diferença só conta se persistir em todas as tentativas
                # (um bug de desenho dá o mesmo pixel errado sempre).
                diff, a, b = 1, np.zeros((1, 1, 3), int), np.zeros((1, 1, 3), int)
                for attempt in range(5):
                    off = offscreen.shoot(ROOT, B, WORK, tag + '-off', lang=lang, XT_FILL_OPT='0', XT_FILL_STATS='1', **size_kw, **kw)
                    on = same_position(off, tag + '-on', lang, XT_FILL_OPT='1', XT_FILL_STATS='1', **size_kw, **kw)
                    if on is None:
                        continue
                    assert off['image'].size == SIZES[cfg] == on['image'].size, (tag, off['image'].size)
                    a, b = np.asarray(off['image']).astype(int), np.asarray(on['image']).astype(int)
                    diff = int((np.abs(a - b).max(-1) > 0).sum())
                    if not diff:
                        break
                    print('  (tentativa', attempt + 1, 'com', diff, 'pixels diferentes)', flush=True)
                if on is None:
                    raise AssertionError((tag, 'posição do vídeo nunca coincidiu'))
                so, sn = parse(off['log']), parse(on['log'])
                status = 'ok'
                if diff:
                    status = f'PIXELS DIFERENTES: {diff}'
                    off['image'].save(PNG / f'{tag}-off.png'); on['image'].save(PNG / f'{tag}-on.png')
                    Image.fromarray((np.abs(a - b).max(-1) > 0).astype(np.uint8) * 255).save(PNG / f'{tag}-diff.png')
                if BASE:
                    base_shot = same_position(on, tag + '-base', lang, binary=BASE, **size_kw, **kw)
                    base_diff = -1
                    if base_shot is not None and base_shot['image'].size == on['image'].size:
                        c = np.asarray(base_shot['image']).astype(int)
                        base_diff = int((np.abs(c - b).max(-1) > 0).sum())
                        if base_diff and caret_only(c, b):   # o cursor da busca pisca pelo relógio absoluto (t = SDL_GetTicks), que cada executável tem em outra fase
                            print('  (só o cursor da busca pisca em outra fase:', base_diff, 'pixels)', flush=True)
                            base_diff = 0
                    if base_diff:
                        status = (status if status != 'ok' else '') + f' | DIFERE DO EXECUTAVEL ANTIGO: {base_diff}'
                if cfg == '1080' and lang == 'pt' and sn['layers'] > ceiling:
                    status += f' | CAMADAS {sn["layers"]:.2f} > teto {ceiling}'
                if status != 'ok':
                    failures.append((tag, status))
                if cfg == '1080' and lang == 'pt':
                    on['image'].save(PNG / f'{name}-1080.png')
                rows.append((name, cfg, lang, so, sn, status))
                print(f'{status:>6}  {tag:<34} px {so["px"]/1e6:7.2f} -> {sn["px"]/1e6:7.2f} M  camadas {so["layers"]:5.2f} -> {sn["layers"]:5.2f}  draws {so["draws"]:4d} -> {sn["draws"]:4d}', flush=True)
    return rows, failures


def table(rows):
    out = ['| tela | tamanho | idioma | pixels antes (M) | pixels depois (M) | camadas antes | camadas depois | draws antes | draws depois | imagem |', '|---|---|---|---|---|---|---|---|---|---|']
    for name, cfg, lang, so, sn, status in rows:
        out.append(f'| {name} | {cfg} | {lang} | {so["px"]/1e6:.2f} | {sn["px"]/1e6:.2f} | {so["layers"]:.2f} | {sn["layers"]:.2f} | {so["draws"]} | {sn["draws"]} | {"igual" if status == "ok" else status} |')
    return '\n'.join(out)


if __name__ == '__main__':
    if not WANTED:
        stage_unit()
    rows, failures = stage_app()
    text = table(rows)
    if os.environ.get('FILL_TABLE'):
        Path(os.environ['FILL_TABLE']).write_text(text + '\n')
    if failures:
        print('\nFALHAS:'); [print(' ', t, s) for t, s in failures]
        sys.exit(1)
    print(f'PASS fill {len(rows)} telas -> {PNG}')
    if not os.environ.get('TUBE360_TEST_WORK'):
        shutil.rmtree(WORK, ignore_errors=True)
