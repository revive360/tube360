#!/usr/bin/env python3
"""F86 (rodada 0.4.1, leva 2): telas e textos, no app de PC de verdade (offscreen, replay fechado, conta fictícia).
  1) o ícone de energia do trilho pede confirmação (A sai, B volta), nos 4 idiomas;
  2) chip ativo x chip com foco (P04); 3) prateleira da conta mostra o cartão seguinte pela borda (P09);
  4) Shorts: canal acima do título de 2 linhas (P05); 5) cartão de falha do player: mensagem por código, A tenta de novo, B volta (P07);
  6) lista da conta que não carrega: texto certo e A tenta de novo (F83-revisão); 7) Biblioteca aberta antes da conta responder (P27);
  8) "Neste console" nas listas locais.
Uso: python3 tests/f86/run.py <pasta de trabalho> [caso...]   (precisa de client/build pronto; a pasta recebe o replay e as capturas)
Saída: uma linha "ok"/"FALHA" por checagem e as capturas em <pasta>/shots/ (para olhar)."""
import copy
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
work = Path(sys.argv[1]).resolve(); work.mkdir(parents=True, exist_ok=True)
wanted = set(sys.argv[2:])
if not (work / 'tube360-replay').exists():
    subprocess.run([sys.executable, str(ROOT / 'client/src/yt/bench/search-account/prepare.py'), str(work)], check=True, stdout=subprocess.DEVNULL)
shots = work / 'shots'; shots.mkdir(exist_ok=True)
fails = []
BG = (0x0b, 0x0b, 0x0e)


def check(cond, what):
    print(('ok    ' if cond else 'FALHA ') + what, flush=True)
    if not cond: fails.append(what)


def case(name): return not wanted or name in wanted


def lum(px): return round(0.2126 * px[0] + 0.7152 * px[1] + 0.0722 * px[2])


def tile(vid, title, overlays=None):
    return {'tileRenderer': {'contentType': 'TILE_CONTENT_TYPE_VIDEO', 'contentId': vid, 'onSelectCommand': {'watchEndpoint': {'videoId': vid}},
            'metadata': {'tileMetadataRenderer': {'title': {'simpleText': title}, 'lines': [{'lineRenderer': {'items': [{'lineItemRenderer': {'text': {'simpleText': 'Canal de demonstração'}}}]}}]}},
            'header': {'tileHeaderRenderer': {'thumbnailOverlays': overlays or [{'thumbnailOverlayTimeStatusRenderer': {'text': {'simpleText': '12:34'}, 'style': 'DEFAULT'}}]}}}}


def shelf(title, tiles):
    return {'shelfRenderer': {'headerRenderer': {'shelfHeaderRenderer': {'avatarLockup': {'avatarLockupRenderer': {'title': {'simpleText': title}}}}},
                              'content': {'horizontalListRenderer': {'items': tiles}}}}


def home_json(sections):
    return {'contents': {'tvBrowseRenderer': {'content': {'tvSurfaceContentRenderer': {'content': {'sectionListRenderer': {'contents': sections}}}}}}}


def player_route(manifest, replay, vid, payload):
    (replay / f'{vid}.json').write_text(json.dumps(payload))
    manifest['requests'].insert(0, {'url': 'https://www.youtube.com/youtubei/v1/player?prettyPrint=false', 'file': f'{vid}.json', 'fields': {'videoId': vid}})
    # a sessão do cliente de TV abre a página do vídeo antes do /player (sem esta rota o app só vê "rede falhou")
    manifest['requests'].insert(0, {'url': f'https://www.youtube.com/watch?v={vid}&bpctr=9999999999&has_verified=1', 'file': 'watch.html'})


def prepare_case(case_dir, fixture=None, history_status=None, later_status=None, channel_status=None):
    """Cópia da conta e do replay do caso, com a fixture pedida: shelves = Início da conta em prateleiras; short = Short de título longo."""
    accounts, replay = case_dir / 'accounts', case_dir / 'replay'
    shutil.copytree(work / 'accounts', accounts); replay.mkdir()
    for f in (work / 'replay').iterdir():
        if f.name != 'responses.json': (replay / f.name).symlink_to(f)
    manifest = json.loads((work / 'replay/responses.json').read_text())
    rules = json.loads((accounts / 'responses.json').read_text())
    ids = []
    if fixture == 'home-grid':
        # Keep playlist results out of the first search slot so A opens the player.
        search = json.loads((replay / 'search.json').read_text())
        search['contents'] = [card for card in search['contents'] if 'videoRenderer' in card]
        (replay / 'search-videos.json').write_text(json.dumps(search))
        ids = [f'home{i:07d}' for i in range(45)]
        cards = [{'videoRenderer': {'videoId': vid, 'title': {'simpleText': f'Video {i}'}}}
                 for i, vid in enumerate(ids)]
        (replay / 'home-grid.json').write_text(json.dumps({'contents': cards}))
        for route in manifest['requests']:
            if route.get('fields', {}).get('browseId') == 'FEwhat_to_watch':
                route['file'] = 'home-grid.json'
            elif route['file'] == 'search.json':
                route['file'] = 'search-videos.json'
    if fixture in ('shelves', 'paging'):
        sections = []
        for si, name in enumerate(['Recomendados', 'Continuar assistindo', 'Novidades dos seus canais']):
            tiles = [tile(f'f86h{si:02d}{ti:05d}', f'Vídeo {si + 1}.{ti + 1}') for ti in range(8)]
            ids += [t['tileRenderer']['contentId'] for t in tiles]
            sections.append(shelf(name, tiles))
            if fixture == 'paging' and si < 2:
                cursor = {'nextContinuationData': {'continuation': f'ROW{si}'}}
                sections[-1]['shelfRenderer']['content']['horizontalListRenderer']['continuations'] = [cursor]
                extra = [tile(f'f86h{si:02d}{ti:05d}', f'Extra {si + 1}.{ti + 1}') for ti in range(8, 12)]
                ids.extend(t['tileRenderer']['contentId'] for t in extra)
                # A repeated boundary card and cursor must not create duplicates or loop.
                page = {'items': [tiles[-1]] + extra, 'continuations': [cursor]}
                rules.insert(0, {'url': '/youtubei/v1/browse', 'contains': f'"continuation":"ROW{si}"',
                                 'json': {'continuationContents': {'horizontalListContinuation': page}}})
        for r in rules:
            if r.get('contains') == '"browseId":"FEwhat_to_watch"': r['json'] = home_json(sections)
    wide = json.loads((replay / 'wide-player.json').read_text())
    if fixture == 'long-short':  # um vídeo de verdade (o mesmo da bancada) com título que quebra em 2 linhas na coluna vertical
        wide['videoDetails'].update(videoId='f86LongShrt', author='Canal de Demonstração', channelId='UC0000000000000000000086', title='Demo · um título bem comprido que precisa quebrar em duas linhas dentro da coluna vertical do Short')
        player_route(manifest, replay, 'f86LongShrt', wide)
    if fixture == 'failures':  # o YouTube diz "indisponível"; o outro vídeo nem tem gravação: o app só vê a rede falhar
        player_route(manifest, replay, 'f86GoneVid1', {'playabilityStatus': {'status': 'ERROR', 'reason': 'Video unavailable'}})
    if fixture == 'bright':  # vídeo claro (quase branco) de verdade, deitado: nos Shorts ele ocupa a tela toda, por trás das dicas
        bright = work / 'bright.mp4'
        if not bright.exists():
            subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'lavfi', '-i', 'color=c=0xF2F2F2:size=1280x720:rate=30:duration=8', '-an', '-c:v', 'libx264',
                            '-threads', '2', '-preset', 'ultrafast', '-g', '30', '-pix_fmt', 'yuv420p', '-movflags', '+faststart', str(bright)], check=True)
        (replay / 'bright.mp4').symlink_to(bright)
        clip = copy.deepcopy(wide); clip['videoDetails'].update(videoId='f86Brightvd', title='Demo · vídeo claro', author='Canal de Demonstração')
        clip['streamingData']['adaptiveFormats'][0].update(width=1280, height=720, fps=30, url='https://fixture.googlevideo.com/f86-bright.mp4')
        player_route(manifest, replay, 'f86Brightvd', clip)
        manifest['requests'].insert(0, {'url': 'https://fixture.googlevideo.com/f86-bright.mp4', 'file': 'bright.mp4', 'range': True})
    if channel_status:  # a página do canal (pela conta) responde erro
        for r in rules:
            if r.get('contains') == '"browseId":"UC0000000000000000000001"':
                r['status'] = channel_status; r['json'] = {'error': {'code': channel_status, 'message': 'Request contains an invalid argument.', 'status': 'INVALID_ARGUMENT'}}
    if history_status:  # a lista da conta responde erro (o Histórico), como a "conta sem canal" do Seus vídeos
        for r in rules:
            if r.get('contains') == '"browseId":"FEhistory"':
                r['status'] = history_status; r['json'] = {'error': {'code': history_status, 'message': 'Request contains an invalid argument.', 'status': 'INVALID_ARGUMENT'}}
    if fixture == 'music-video-fail':  # rádio da Música: o som toca, o vídeo das faixas não existe (o modo vídeo falha)
        for n in (1, 2, 3):
            f = replay / f'player-F12audio00{n}.json'
            data = json.loads(f.read_text()); f.unlink()
            for key in ('formats', 'adaptiveFormats'):
                for fmt in data['streamingData'].get(key, []):
                    if fmt.get('mimeType', '').startswith('video/'): fmt['url'] = 'https://fixture.googlevideo.com/f86-missing-video'
            f.write_text(json.dumps(data))
    if later_status:  # "Assistir mais tarde" da conta (browse/edit_playlist) responde erro: a AÇÃO falha, não a lista
        for r in rules:
            if r.get('url') == '/youtubei/v1/browse/edit_playlist':
                r['status'] = later_status; r['json'] = {'error': {'code': later_status, 'message': 'Request contains an invalid argument.', 'status': 'INVALID_ARGUMENT'}}
                r.pop('authorization', None)  # a conta do caso usa outro token que a fixture da bancada
    for vid in ids:
        for kind in ('sddefault', 'hq720', 'mqdefault', 'hqdefault'):
            manifest['requests'].insert(0, {'url': f'https://i.ytimg.com/vi/{vid}/{kind}.jpg', 'file': 'art.png', 'fields': {}})
    (accounts / 'responses.json').write_text(json.dumps(rules))
    (replay / 'responses.json').write_text(json.dumps(manifest))
    return accounts, replay


def snap(name, lang='pt', mode='720', signed=True, keys='', ms=3200, fixture=None, history_status=None, later_status=None, channel_status=None, **extra):
    case_dir = work / 'cases' / name; shutil.rmtree(case_dir, ignore_errors=True); (case_dir / 'assets').mkdir(parents=True)
    accounts, replay = prepare_case(case_dir, fixture, history_status, later_status, channel_status)
    assets = case_dir / 'assets'
    for font in (ROOT / 'client/assets').glob('*.ttf'): shutil.copy(font, assets)
    modes = {'720': 'output_height=720\n', '43': 'output_height=480\n'}
    (assets / 'settings.txt').write_text(f'lang={lang}\ncols=4\nsound=tv\nvideo_mode=auto\n' + modes[mode])
    if signed:
        (assets / 'yt-console-account.json').write_text(json.dumps({'access_token': 'console-fixture-token', 'refresh_token': 'fixture-refresh', 'expires_at': 4070908800,
            'client': {'client_id': 'fixture-client', 'client_secret': 'fixture-secret'}, 'name': 'Demo'}))
    env = {k: v for k, v in os.environ.items() if not k.startswith(('XT_', 'F47_'))}
    env.update(HOME=str(case_dir / 'home'), XDG_CONFIG_HOME=str(case_dir / 'config'), XDG_CACHE_HOME=str(case_dir / 'cache'), SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy',
               LP_NUM_THREADS='2', XT_CAST_DISABLE='1', XT_ASSETS=str(assets), F47_REPLAY=str(replay), XT_ACCOUNT_FIXTURES=str(accounts), F47_AUDIT=str(case_dir / 'audit.txt'),
               XT_SHOT=str(case_dir / 'screen.ppm'), XT_SHOT_MS=str(ms), XT_KEYS=keys, XT_KEYS_MS='180', XT_SHOT_FRAME='2147483647')
    env.update(extra)
    with (case_dir / 'app.log').open('w') as out:
        subprocess.run([str(work / 'tube360-replay')], env=env, cwd=case_dir, stdout=out, stderr=subprocess.STDOUT, timeout=90, check=False)
    log = (case_dir / 'app.log').read_text(errors='replace')
    image = None
    if (case_dir / 'screen.ppm').exists():
        with Image.open(case_dir / 'screen.ppm') as im: im.convert('RGB').save(shots / (name + '.png'))
        image = Image.open(shots / (name + '.png'))
    return log, image


# ---- 1) ícone de energia: pede confirmação
RAIL = dict(XT_SCREEN='rail')
if case('quit'):
    down7 = 'D' * 7  # trilho: 7 passos para baixo chegam à energia
    log, im = snap('quit-open', signed=False, keys=down7 + 'A', ms=3600, **RAIL)
    check('captura:' in log and 'captura painel sair: 1' in log, 'A no ícone de energia abre "Sair do Tube360?" e o app continua aberto até a captura')
    log, _ = snap('quit-no', signed=False, keys=down7 + 'AB', ms=3800, **RAIL)
    check('captura:' in log and 'captura painel sair: 0' in log, 'B na confirmação volta ao trilho sem sair')
    log, _ = snap('quit-keys', signed=False, keys=down7 + 'ADURL', ms=4200, **RAIL)
    check('captura:' in log and 'captura painel sair: 1' in log, 'as direções por cima da confirmação não a fecham nem saem')
    # mapa único (F85): View abre opções e Y busca na Home; com a confirmação aberta nenhum dos dois passa por baixo dela
    log, _ = snap('quit-map-keys', signed=False, keys=down7 + 'AVSXY', ms=4600, **RAIL)
    check('captura painel sair: 1' in log and re.search(r'captura: frame \d+, tempo \d+ ms, tela 0,', log) is not None and 'captura busca: painel=0' in log,
          'View, Menu, X e Y por cima da confirmação não a fecham nem abrem opções ou a busca')
    log, _ = snap('quit-yes', signed=False, keys=down7 + 'AA', ms=6000, **RAIL)
    check('captura:' not in log and 'Tube360 saindo' in log, 'A na confirmação sai do app antes da captura (o comportamento de antes, depois do sim)')
    for lang, mode in (('en', '720'), ('es', '43'), ('ar', '720'), ('pt', '43')):
        snap(f'quit-{lang}-{mode}', lang=lang, mode=mode, signed=False, keys=down7 + 'A', ms=3600, **RAIL)
    # a Home sem conta tem o fundo em movimento; o painel é sempre a mesma caixa no centro (SURFACE 18181d)
    check(im is not None and abs(lum(im.getpixel((640, 360))) - lum((0x18, 0x18, 0x1d))) < 12, 'a caixa de confirmação está no centro da tela')

# ---- 2) chip ativo x chip com foco
if case('chips'):
    _, active = snap('chip-active', signed=False, keys='', ms=3000)
    _, focused = snap('chip-focused', signed=False, keys='', ms=3000, XT_SCREEN='chips')
    a, f = lum(active.getpixel((144, 96))), lum(focused.getpixel((144, 96)))
    check(f - a >= 100, f'chip com foco (luminância {f}) se distingue do chip ativo sem foco ({a}): diferença {f - a}')
    check(f >= 245, f'o chip com foco é a pílula branca cheia ({f})')

# ---- 3) a prateleira da conta mostra o cartão seguinte pela borda
if case('peek'):
    _, im = snap('shelf-peek', keys='', ms=3600, fixture='shelves')
    cells = [im.getpixel((x, y)) for x in range(1250, 1275, 6) for y in range(215, 300, 12)]
    art = sum(1 for p in cells if max(abs(p[i] - BG[i]) for i in range(3)) > 18)
    check(art >= len(cells) * 0.6, f'Início da conta: o 5º cartão da prateleira aparece pela borda direita ({art}/{len(cells)} amostras com a capa)')
    _, scrolled = snap('shelf-peek-end', keys='.' + 'R' * 7, ms=5200, fixture='shelves')
    check(scrolled is not None, 'Início da conta rolado até o fim da prateleira continua desenhando')

if case('home-return'):
    log, image = snap('home-return', lang='en', signed=False, fixture='home-grid', ms=8500,
                      keys='.....' + 'D' * 12 + 'YAS.....A.....B....B....D')
    before, _, after = log.partition('navegacao: Navegacao -> Home')
    check('foco 45/45' in before and 'Navegacao -> Player' in before and 'Player -> Navegacao' in before,
          'Search opens a video after browsing to the last Home row')
    check(image is not None and 'foco 5/45' in after, 'Down from Home after Search reaches row two')

if case('paging'):
    log, image = snap('shelf-paging', lang='en', mode='43', fixture='paging', ms=7800,
                      keys='....' + 'R' * 12 + 'D' + 'R' * 12 + 'UL')
    check(image is not None and 'foco 12/28' in log and 'foco 13/28' in log and 'foco 9/24' not in log, 'Recommended extends past its original eight videos')
    check('foco 24/32' in log and 'foco 11/32' in log, 'Second row extends independently and Up restores the first column position')

# ---- 4) Shorts: o canal acima do título que quebra em 2 linhas
def text_bands(im, x0, x1, y0, y1, bright=200, need=3):
    bands, inside = [], False
    for y in range(y0, y1):
        hit = sum(1 for x in range(x0, x1) if min(im.getpixel((x, y))) > bright) >= need
        if hit and not inside: bands.append([y, y]); inside = True
        elif hit: bands[-1][1] = y
        elif inside: inside = False
    return bands


if case('shorts'):
    log, im = snap('shorts-long-title', lang='en', keys='', ms=5600, fixture='long-short', XT_PLAY='f86LongShrt', XT_PLAY_SHORT='1')
    if im is not None:
        vx = int((1280 - int(720 * 9 / 16)) / 2)
        bands = text_bands(im, vx + 22, vx + 280, 500, 700)
        check(len(bands) == 3, f'Shorts com título de 2 linhas: canal e as 2 linhas do título são 3 faixas de texto separadas (faixas: {bands})')
    else:
        check(False, 'Shorts: sem captura')

# ---- 5) cartão de falha do vídeo
if case('failure'):
    KEEP = dict(fixture='failures')
    for name, vid, code in (('gone', 'f86GoneVid1', 'gone'), ('offline', 'f86Nowhere1', 'offline')):
        log, im = snap(f'failure-{name}', lang='en', keys='', ms=9000, XT_PLAY=vid, **KEEP)
        check(f'erro={code}' in log, f'vídeo "{name}": o cartão de falha usa o código {code} (log: {re.findall(r"erro=[a-z_]*", log)[-1:]})')
    log_g, _ = snap('failure-gone-keys', lang='en', keys='.' * 36 + 'A', ms=9500, XT_PLAY='f86GoneVid1', **KEEP)
    check('A tenta de novo' not in log_g, 'vídeo indisponível: o A não tenta de novo (não adianta)')
    log_o, _ = snap('failure-offline-retry', lang='en', keys='.' * 36 + 'A', ms=11000, XT_PLAY='f86Nowhere1', **KEEP)
    check('A tenta de novo f86Nowhere1' in log_o, 'sem rede: o A tenta de novo')
    log_b, _ = snap('failure-offline-back', lang='en', keys='.' * 36 + 'B', ms=9500, XT_PLAY='f86Nowhere1', **KEEP)
    check('falha, B volta' in log_b and re.search(r'captura: frame \d+, tempo \d+ ms, tela 0,', log_b) is not None, 'B no cartão de falha volta para o Início')
    snap('failure-offline-pt', lang='pt', keys='', ms=9000, XT_PLAY='f86Nowhere1', **KEEP)
    snap('failure-offline-es-crt', lang='es', mode='43', keys='', ms=9000, XT_PLAY='f86Nowhere1', **KEEP)
    snap('failure-offline-ar', lang='ar', keys='', ms=9000, XT_PLAY='f86Nowhere1', **KEEP)
    snap('failure-gone-short', lang='en', keys='', ms=9000, XT_PLAY='f86GoneVid1', XT_PLAY_SHORT='1', **KEEP)

# ---- 6) lista da conta que não carregou
if case('list-error'):
    for lang, want in (('en', 'Could not load. Press A to retry.'), ('pt', 'Não foi possível carregar. A para tentar de novo.'), ('es', 'No se pudo cargar. Pulsa A para reintentar.')):
        log, _ = snap(f'list-error-{lang}', lang=lang, keys='', ms=3600, history_status=400, XT_NAV='history')
        check(f'navegação history: erro "{want}"' in log, f'Histórico que não carregou ({lang}): "{want}"')
        check('Could not save' not in log and 'salvar' not in log, f'Histórico que não carregou ({lang}): não diz "salvar"')
    log, _ = snap('list-error-retry', lang='en', keys='.A', ms=4800, history_status=400, XT_NAV='history')
    check('navegação history: A tenta de novo' in log, 'Histórico que não carregou: A pede a lista de novo')
    snap('list-error-ar', lang='ar', keys='', ms=3600, history_status=400, XT_NAV='history')
    snap('list-error-crt', lang='pt', mode='43', keys='', ms=3600, history_status=400, XT_NAV='history')
    snap('list-ok-history', lang='en', keys='', ms=3600, XT_NAV='history')

# ---- 6b) revisão: a AÇÃO da conta que falha (Assistir mais tarde) continua dizendo "salvar", não "carregar"
if case('action-error'):
    for lang, want in (('en', 'Could not save. Press A to retry.'), ('pt', 'Não foi possível salvar. Aperte A para tentar de novo.')):
        log, _ = snap(f'action-error-{lang}', lang=lang, keys='.' * 22 + 'X', ms=6400, later_status=400, XT_NAV='history')
        got = re.findall(r'navegação ação: falha "([^"]*)"', log)
        check(got == [want], f'Assistir mais tarde que falha ({lang}) avisa "{want}" (aviso: {got})')

# A linha de ícones do player abre no pausar (decisão 1); sem faixas de áudio, CC, vídeo e áudio vêm antes do Timer.
TO_TIMER = 'RRRR'

# ---- 5b) revisão: com um botão em foco (ícones do player, ações do Short), o A age no botão e não vira "tentar de novo"
if case('failure-focus'):
    KEEP = dict(fixture='failures')
    log, _ = snap('failure-focus-player', lang='en', keys='.' * 36 + 'DD' + TO_TIMER + 'RRRA', ms=11000, XT_PLAY='f86Nowhere1', **KEEP)
    panel = re.findall(r'captura qualidade: .*? painel=([0-9]+)', log)
    check('A tenta de novo' not in log and panel == ['5'], f'falha no player com o ícone Comentários em foco: A abre os comentários (painel 5), não tenta de novo (painel: {panel})')
    log, _ = snap('failure-focus-short', lang='en', keys='.' * 36 + 'RDDDA', ms=11000, XT_PLAY='f86Nowhere1', XT_PLAY_SHORT='1', **KEEP)
    check('A tenta de novo' not in log and 'captura navegação: channel' in log, 'falha no Short com a ação Canal em foco: A abre o canal, não tenta de novo')
    log, _ = snap('failure-nofocus-short', lang='en', keys='.' * 36 + 'A', ms=11000, XT_PLAY='f86Nowhere1', XT_PLAY_SHORT='1', **KEEP)
    check('A tenta de novo f86Nowhere1' in log, 'falha no Short sem ação em foco: A tenta de novo')

# ---- 7) Biblioteca aberta antes de a conta responder
if case('library'):
    log, im = snap('library-early', lang='en', keys='', ms=4800, XT_NAV='library')
    counts = [int(n) for n in re.findall(r'navegação library: (\d+) itens', log)]
    check(counts and counts[-1] > 2, f'Biblioteca aberta cedo termina com a lista inteira da conta, não só as 2 locais (itens por carga: {counts})')

# ---- 8) "Neste console" nas listas locais (Início da conta tem os chips e a Biblioteca os atalhos)
if case('local-names'):
    for lang, mode in (('pt', '720'), ('en', '720'), ('es', '720'), ('ar', '720'), ('es', '43')):
        log, _ = snap(f'local-chips-{lang}-{mode}', lang=lang, mode=mode, keys='....U' + 'R' * 5 + '..', ms=4800)  # chip "Continuar · Neste console" (lista local vazia)
        snap(f'local-later-{lang}-{mode}', lang=lang, mode=mode, keys='....U' + 'R' * 6 + '..', ms=4800)
        snap(f'local-library-{lang}-{mode}', lang=lang, mode=mode, keys='', ms=4200, XT_NAV='library')

# ---- leva 2 da revisão (decisão 25 e achados das revisões)
def count(im, box, test):
    return sum(1 for x in range(box[0], box[2]) for y in range(box[1], box[3]) if test(im.getpixel((x, y))))


def red(p): return p[0] > 200 and p[1] < 140 and p[2] < 140


def gray(p): return 120 < p[0] < 200 and abs(p[0] - p[1]) < 14 and abs(p[1] - p[2]) < 14


def green(p): return p[1] > 150 and p[0] < 140 and p[2] < 160


if case('sleep-xbox'):  # decisão 25: "Só o Xbox" volta ao painel do timer (o timer desliga o console, não a TV)
    _, im = snap('sleep-xbox-warning', lang='pt', keys='', ms=3600, XT_SLEEP_PATH='/api/sleep/set?what=xbox&min=0.5')
    n = count(im, (300, 326, 700, 366), red)
    check(n > 60, f'aviso de 60 s do timer: "Só o Xbox" em vermelho embaixo do título ({n} px)')
    for lang in ('pt', 'en', 'es', 'ar'):
        _, im = snap(f'sleep-xbox-panel-{lang}', lang=lang, keys='.' * 36 + 'DD' + TO_TIMER + 'A', ms=8600, XT_PLAY='f86Nowhere1', fixture='failures')  # ↓↓ abre a linha no pausar, →×4 leva ao Timer, A abre o painel
        n = count(im, (300, 350, 1000, 382), gray)
        pill = count(im, (330, 290, 880, 330), lambda p: min(p[:3]) > 230)  # a linha da escolha (pílula clara): o painel do timer está aberto
        check(n > 40 and pill > 5000, f'painel do timer ({lang}): a linha "Só o Xbox" embaixo da escolha ({n} px; pílula da escolha {pill} px)')

if case('channel-error'):  # o canal que não carregou: o texto promete "A para tentar de novo" e o A faz
    log, _ = snap('channel-error', lang='en', keys='.' * 14 + 'A', ms=5200, channel_status=400, XT_NAV='channel', XT_NAV_ID='UC0000000000000000000001')
    check('navegação channel: erro "Could not load. Press A to retry."' in log and 'navegação channel: A tenta de novo' in log, 'canal que não carregou: A pede o canal de novo')

if case('failure-hint'):  # a dica do A no cartão de falha segue quem tem o A
    KEEP = dict(fixture='failures')
    _, im = snap('failure-hint-focus', lang='en', keys='.' * 36 + 'DD' + TO_TIMER, ms=8200, XT_PLAY='f86Nowhere1', **KEEP)
    n = count(im, (190, 380, 700, 455), green)
    check(n == 0, f'player com o Timer em foco: o cartão não mostra "A Tentar de novo" ({n} px verdes)')
    _, im = snap('failure-hint-free', lang='en', keys='', ms=8200, XT_PLAY='f86Nowhere1', **KEEP)
    n = count(im, (190, 380, 700, 455), green)
    check(n > 10, f'player sem foco: o cartão mostra "A Tentar de novo" ({n} px verdes)')
    _, im = snap('failure-hint-short-focus', lang='en', keys='.' * 36 + 'R', ms=8200, XT_PLAY='f86Nowhere1', XT_PLAY_SHORT='1', **KEEP)
    n = count(im, (440, 200, 840, 520), green)
    check(n == 0, f'Short com uma ação em foco: o cartão não mostra o A ({n} px verdes)')
    _, im = snap('failure-hint-short-free', lang='en', keys='', ms=8200, XT_PLAY='f86Nowhere1', XT_PLAY_SHORT='1', **KEEP)
    n = count(im, (440, 200, 840, 520), green)
    check(n > 10, f'Short sem foco: o cartão mostra o A ({n} px verdes)')

if case('music-failure'):  # vídeo da rádio da Música que falha no modo vídeo: o B não encerra a fila
    log, _ = snap('music-video-fail', lang='en', keys='...A' + '.' * 28 + 'V' + '.' * 40 + 'B' + '.' * 10, ms=19000, fixture='music-video-fail',
                  XT_NAV='radio', XT_NAV_ID='F12audio001', XT_MUSIC='1')
    check('console: opcoes diretas esgotadas' in log, 'Música no modo vídeo: o vídeo da faixa falha de verdade')
    check('falha, B volta' not in log and 'transport?action=stop' not in log and re.search(r'captura: .* vídeo F12audio00[0-9]', log) is not None,
          'Música: o B não passa pelo B do cartão de falha nem para a fila (a faixa segue carregada)')


def contrast(im, box):
    """Pior contraste do texto da caixa: fundo = cor mais comum, texto = pixel de luminância mais longe do fundo (WCAG)."""
    def L(p):
        c = [v / 255 for v in p[:3]]; c = [v / 12.92 if v <= 0.03928 else ((v + 0.055) / 1.055) ** 2.4 for v in c]
        return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]
    px = [im.getpixel((x, y)) for x in range(box[0], box[2]) for y in range(box[1], box[3])]
    bg = max(set(px), key=px.count); lb = L(bg)
    lt = max((L(p) for p in px), key=lambda v: abs(v - lb))
    return (max(lb, lt) + 0.05) / (min(lb, lt) + 0.05)


if case('shorts-contrast'):  # dicas dos Shorts sobre vídeo claro: pelo menos 4,5:1
    _, im = snap('shorts-bright', lang='en', keys='', ms=5200, fixture='bright', XT_PLAY='f86Brightvd', XT_PLAY_SHORT='1')
    hx = int((1280 - 405) / 2) + 405 + 150
    rows = [contrast(im, (hx + 30, y, min(1270, hx + 240), y + 26)) for y in range(252, 252 + 40 * 6, 40)]
    check(min(rows) >= 4.5, f'Shorts sobre vídeo claro: dicas a pelo menos 4,5:1 (pior {min(rows):.2f}; {[round(r, 2) for r in rows]})')
    # rótulos das ações (Curtir, Não gostei, Comentários, Canal), embaixo de cada botão: F_TINY de 19 px (linha 23), passo 58 + 23 + 26
    cx = int((1280 - 405) / 2) + 405 + 56
    labels = [contrast(im, (cx - 55, 234 + 107 * i, cx + 55, 234 + 107 * i + 24)) for i in range(4)]
    check(min(labels) >= 4.5, f'Shorts sobre vídeo claro: rótulos das ações a pelo menos 4,5:1 (pior {min(labels):.2f}; {[round(r, 2) for r in labels]})')

# ---- visuais soltos para olhar (menu do cartão, painel do timer)
if case('misc'):
    snap('card-menu', lang='en', keys='....V', ms=3600, fixture='shelves')
    snap('sleep-warning', lang='pt', keys='', ms=3600, XT_SLEEP_PATH='/api/sleep/set?what=xbox&min=0.5')  # aviso de 60 s do timer (P16: sem o "Só o Xbox")

print(f'\n{len(fails)} falha(s)' if fails else '\nf86: tudo certo')
sys.exit(1 if fails else 0)
