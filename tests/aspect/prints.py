#!/usr/bin/env python3
"""Prints das telas principais em 640x480 (4:3, pixel quadrado) e 1280x720 (16:9) com o app real, para comparar duas árvores (antes/depois).
Home, busca (teclado e resultados), player 16:9 e 4:3, Short, Music (lista e tocando), canal e Configurações; os comentários vêm de client/src/yt/tests/comments-ui.
uso: prints.py <raiz com client/build pronto> <pasta de trabalho> <pasta das PNG> <rótulo> [chave=valor das configurações extras ...]"""
import json, os, shlex, shutil, subprocess, sys
from pathlib import Path
from PIL import Image

ROOT, WORK, OUT = (Path(a).resolve() for a in sys.argv[1:4])
LABEL = sys.argv[4]
sys.path.insert(0, str(ROOT / 'tests'))
from settings_nav import seq
EXTRA = ''.join(a + '\n' for a in sys.argv[5:])
WORK.mkdir(parents=True, exist_ok=True); OUT.mkdir(parents=True, exist_ok=True)
(ROOT / '.work').mkdir(exist_ok=True)
if not (ROOT / '.work/ffmpeg-pc').exists():   # a bancada de search-account procura os cabeçalhos do ffmpeg do PC em .work/ffmpeg-pc
    (ROOT / '.work/ffmpeg-pc').symlink_to(Path.home() / 'Documentos/VS/tube360/.work/ffmpeg-pc')
if not (WORK / 'tube360-replay').exists():
    subprocess.run([sys.executable, str(ROOT / 'client/src/yt/bench/search-account/prepare.py'), str(WORK)], check=True, stdout=subprocess.DEVNULL)
replay = WORK / 'replay'

def variant(name, size, seconds=14):
    """Cópia da bancada com outro vídeo no lugar do 1920x800 (mesmo vídeo, mesmas rotas)."""
    out = WORK / name
    if out.exists(): return out
    out.mkdir()
    for f in replay.iterdir():
        if f.name not in ('wide.mp4', 'wide-player.json'): (out / f.name).symlink_to(f)
    # Quadro parado (o primeiro do testsrc2 repetido): a imagem do vídeo não depende do relógio, então duas árvores se comparam pixel a pixel.
    still = out / 'still.png'
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'lavfi', '-i', f'testsrc2=size={size}:rate=24', '-frames:v', '1', str(still)], check=True)
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-loop', '1', '-framerate', '24', '-i', str(still), '-t', str(seconds), '-an', '-c:v', 'libx264', '-threads', '2',
                    '-preset', 'ultrafast', '-g', '24', '-pix_fmt', 'yuv420p', '-movflags', '+faststart', str(out / 'wide.mp4')], check=True)
    player = json.loads((replay / 'wide-player.json').read_text())
    w, h = map(int, size.split('x'))
    player['videoDetails']['lengthSeconds'] = str(seconds)
    player['videoDetails']['title'] = f'Demo · {w}×{h}'
    player['streamingData']['adaptiveFormats'][0].update(width=w, height=h, fps=24)
    (out / 'wide-player.json').write_text(json.dumps(player))
    return out
V169, V43, V219, VSHORT = variant('replay-169', '1280x720'), variant('replay-43', '640x480'), variant('replay-219', '1920x800'), variant('replay-short', '406x720')

def shot(name, height, *, replay_dir=replay, keys='', ms=2600, signed=True, settings='', **env):
    case = WORK / f'{LABEL}-{name}-{height}'
    shutil.rmtree(case, ignore_errors=True)
    assets = case / 'assets'; assets.mkdir(parents=True)
    for font in (ROOT / 'client/assets').glob('*.ttf'): shutil.copy(font, assets)
    (assets / 'settings.txt').write_text(f'lang=pt\ncols=4\nsound=tv\nvideo_mode=auto\noutput_height={height}\n{settings}{EXTRA}')
    if signed:
        (assets / 'yt-console-account.json').write_text(json.dumps({'access_token': 'console-fixture-token', 'refresh_token': 'fixture-refresh', 'expires_at': 4070908800,
                                                                    'client': {'client_id': 'fixture-client', 'client_secret': 'fixture-secret'}, 'name': 'Demo'}))
    environment = {k: v for k, v in os.environ.items() if not k.startswith(('XT_', 'F47_'))}
    environment.update(HOME=str(case / 'home'), XDG_CONFIG_HOME=str(case / 'config'), XDG_CACHE_HOME=str(case / 'cache'), SDL_VIDEO_DRIVER='offscreen',
                       SDL_AUDIO_DRIVER='dummy', SDL_AUDIODRIVER='dummy', LP_NUM_THREADS='2', XT_CAST_DISABLE='1', XT_ASSETS=str(assets), F47_REPLAY=str(replay_dir),
                       XT_ACCOUNT_FIXTURES=str(WORK / 'accounts'), F47_AUDIT=str(case / 'audit.txt'), XT_SHOT=str(case / 'screen.ppm'), XT_SHOT_MS=str(ms),
                       XT_KEYS=keys, XT_KEYS_MS='200', XT_SHOT_FRAME='2147483647')
    environment.update(env)
    with (case / 'app.log').open('w') as log:
        subprocess.run([str(WORK / 'tube360-replay')], env=environment, cwd=case, stdout=log, stderr=subprocess.STDOUT, timeout=90, check=True)
    image = Image.open(case / 'screen.ppm').convert('RGB')
    assert image.size == ((640, 480) if height == 480 else (1280, 720)), image.size
    image.save(OUT / f'{name}-{height}-{LABEL}.png')
    print('ok', name, height, flush=True)

CASES = [
    ('home', {}),
    ('busca-teclado', dict(XT_SCREEN='search')),
    ('busca-resultados', dict(XT_NAV='search', XT_NAV_QUERY='astronomia')),
    ('player-16x9', dict(replay_dir=V169, XT_PLAY='R6MlUcmOul8', ms=3200, signed=False, keys='....')),
    ('player-4x3', dict(replay_dir=V43, XT_PLAY='R6MlUcmOul8', ms=3200, signed=False, keys='....')),
    ('player-21x9', dict(replay_dir=V219, XT_PLAY='R6MlUcmOul8', ms=3200, signed=False, keys='....')),
    ('short', dict(replay_dir=VSHORT, XT_PLAY='R6MlUcmOul8', XT_PLAY_SHORT='1', ms=3200)),
    ('music', dict(XT_NAV='music', XT_MUSIC='1')),
    ('music-tocando', dict(XT_NAV='radio', XT_NAV_ID='F12audio001', XT_MUSIC='1', ms=4500)),
    ('canal', dict(XT_NAV='channel', XT_NAV_ID='UC_x5XG1OV2P6uZZ5FSM9Ttw')),
    ('configuracoes', dict(XT_SCREEN='settings')),
    # seção Vídeo = [2,9,12,10,15,7,23]: a linha 23 (Formato da tela, só na árvore nova) é a logo abaixo da 7
    ('configuracoes-video', dict(XT_SCREEN='settings', keys=seq(23), ms=2000 + 260 * len(seq(23)))),
]
wanted = {w for w in os.environ.get('ASPECT_ONLY', '').split(',') if w}
for height in (480, 720):
    for name, kw in CASES:
        if wanted and name not in wanted: continue
        shot(name, height, **dict(kw))
