"""Roda o app de PC de verdade (offscreen, rede fechada, sem conta real) e devolve a imagem e o log: o que client/src/yt/tests/comments-ui e
tests/player/ui-test.py fazem, num helper só para os testes de ícones de botão e de teclado.
O executável é o `tube360-replay` de client/src/yt/bench/search-account/prepare.py: os objetos do produto, com o transporte HTTPS trocado por gravações."""
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path
from PIL import Image

SD = 'board=corona\nmode=480i\ncable=component\n'   # TV SD 4:3 (480i, margem de overscan): a tela sai 640x480


def prepare(root, work, long_video=False):
    """Liga o replay com o código desta árvore (precisa de client/build pronto). `long_video`: vídeo de 120 s, para a captura não pegar o fim dele.
    As barras SMPTE são estáticas: o quadro é o mesmo em qualquer instante, então duas capturas só diferem no que a interface desenhou."""
    b = Path(work) / '_B'
    if not (b / 'tube360-replay').exists():
        subprocess.run([sys.executable, str(root / 'client/src/yt/bench/search-account/prepare.py'), str(b)], check=True, stdout=subprocess.DEVNULL)
    if long_video and not (b / 'replay/.long-video').exists():
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'lavfi', '-i', 'smptebars=size=1920x800:rate=24:duration=120', '-an', '-c:v', 'libx264', '-threads', '2',
                        '-preset', 'ultrafast', '-g', '24', '-pix_fmt', 'yuv420p', '-movflags', '+faststart', str(b / 'replay/wide.mp4')], check=True)
        player = json.loads((b / 'replay/wide-player.json').read_text())
        player['videoDetails']['lengthSeconds'] = '120'
        (b / 'replay/wide-player.json').write_text(json.dumps(player))
        (b / 'replay/.long-video').write_text('smptebars 120 s\n')
    return b


def shoot(root, b, folder, name, *, lang='en', size=0, height=720, sd=False, style=None, keys='', ms=3500, signed=True, settings='', binary=None, keep=False, refresh='fixture-refresh', local=None, **env_extra):
    """Uma captura. `style`: None = settings.txt sem a linha button_icons (instalação antiga), 'series' ou '360'. `settings` acrescenta linhas ao settings.txt.
    Devolve dict(image, log, audit, assets, settings). XT_KEYS_MS=300: uma tecla a cada 300 ms (a 1ª depois de 300 ms)."""
    assets = Path(folder) / name
    if assets.exists() and not keep:
        shutil.rmtree(assets)
    assets.mkdir(parents=True, exist_ok=True)
    for font in (root / 'client/assets').glob('*.ttf'):
        shutil.copyfile(font, assets / font.name)
    lines = f'lang={lang}\nsound=tv\ncols=4\nvideo_mode=auto\ntext_size={size}\noutput_height={height}\n' + (f'button_icons={style}\n' if style else '') + 'ambient_light=off\n' + settings
    (assets / 'settings.txt').write_text(lines)
    if sd:
        (assets / 'board-sim.txt').write_text(SD)
    if local is not None:
        (assets / 'local-library.json').write_text(json.dumps(local))
    if signed:
        (assets / 'yt-console-account.json').write_text(json.dumps({'access_token': 'console-fixture-token', 'refresh_token': refresh, 'expires_at': 4070908800,
            'client': {'client_id': 'fixture-client', 'client_secret': 'fixture-secret'}, 'name': 'Demo'}))
    env = {k: v for k, v in os.environ.items() if not k.startswith(('XT_', 'F47_'))}
    env.update(HOME=str(assets / 'home'), XDG_CONFIG_HOME=str(assets / 'config'), XDG_CACHE_HOME=str(assets / 'cache'), SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy',
               LP_NUM_THREADS='2', XT_CAST_DISABLE='1', XT_ASSETS=str(assets), XT_KEYS=keys, XT_KEYS_MS='300', XT_SHOT=str(assets / 'screen.ppm'), XT_SHOT_MS=str(ms),
               XT_SHOT_FRAME='2147483647', F47_REPLAY=str(b / 'replay'), XT_ACCOUNT_FIXTURES=str(b / 'accounts'), F47_AUDIT=str(assets / 'audit.txt'))
    env.update({k: str(v) for k, v in env_extra.items()})
    with (assets / 'log.txt').open('w') as log:
        subprocess.run([str(binary or b / 'tube360-replay')], env=env, cwd=assets, stdout=log, stderr=subprocess.STDOUT, timeout=int(os.environ.get('OFFSCREEN_TIMEOUT', '90')), check=True)
    image = Image.open(assets / 'screen.ppm').convert('RGB')
    return dict(image=image, log=(assets / 'log.txt').read_text(), audit=(assets / 'audit.txt').read_text() if (assets / 'audit.txt').exists() else '',
                assets=assets, settings=(assets / 'settings.txt').read_text())
