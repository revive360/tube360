#!/usr/bin/env python3
"""Pré-carga do próximo vídeo (client/src/preload_next.hpp), no app de PC com rede fechada.
Um vídeo de 50 s e um "a seguir" (video000002) cujo pedido do player demora SLOW_MS (modela o YouTube no console). Sem a pré-carga o vídeo seguinte espera
esse pedido; com ela o pedido já foi feito nos últimos 30 s do anterior. Mede `abertura_ms` do 2º vídeo no executável novo e no de antes.
uso: preload.py <pasta de trabalho> <bundle novo> [<bundle base>]"""
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tests'))
import offscreen
work = Path(sys.argv[1]).resolve(); work.mkdir(parents=True, exist_ok=True)
NEW = Path(sys.argv[2]).resolve()
BASE = Path(sys.argv[3]).resolve() if len(sys.argv) > 3 else None
SLOW_MS = int(os.environ.get('SLOW_MS', '1500'))
slow = work / 'slow_file.so'
if not slow.exists():
    subprocess.run(['cc', '-shared', '-fPIC', '-O1', str(ROOT / 'tests/startup/slow_file.c'), '-ldl', '-o', str(slow)], check=True)

b = work / 'bundle'
if b.exists():
    shutil.rmtree(b)
shutil.copytree(NEW, b)
replay = b / 'replay'
subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'lavfi', '-i', 'smptebars=size=1920x800:rate=24:duration=50', '-an', '-c:v', 'libx264', '-threads', '2', '-preset', 'ultrafast',
                '-g', '24', '-pix_fmt', 'yuv420p', '-movflags', '+faststart', str(replay / 'wide.mp4')], check=True)
subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'lavfi', '-i', 'sine=frequency=440:sample_rate=44100:duration=55', '-ac', '2', '-c:a', 'aac', '-movflags', '+faststart', str(replay / 'audio.m4a')], check=True)
player = json.loads((replay / 'wide-player.json').read_text())
player['videoDetails']['lengthSeconds'] = '50'
player['streamingData']['expiresInSeconds'] = '21600'  # sem validade o link já nasce vencido e todo vídeo resolve de novo
(replay / 'wide-player.json').write_text(json.dumps(player))
second = json.loads(json.dumps(player)); second['videoDetails']['videoId'] = 'video000002'
(replay / 'second-player.json').write_text(json.dumps(second))
nxt = {'contents': {'twoColumnWatchNextResults': {'secondaryResults': {'secondaryResults': {'results': [{'compactVideoRenderer': {
    'videoId': 'video000002', 'title': {'simpleText': 'Proximo video'}, 'longBylineText': {'runs': [{'text': 'Canal'}]}, 'lengthText': {'simpleText': '0:50'}}}]}}}}}
(replay / 'next-fixture.json').write_text(json.dumps(nxt))
m = json.loads((replay / 'responses.json').read_text())
base = 'https://www.youtube.com/'
extra = [dict(url=base + 'youtubei/v1/player?prettyPrint=false', file='second-player.json', fields={'videoId': 'video000002'}),
         dict(url=base + 'watch?v=video000002&bpctr=9999999999&has_verified=1', file='watch.html')]
m['requests'] = extra + m['requests']
(replay / 'responses.json').write_text(json.dumps(m))


def run(label, binary):
    r = offscreen.shoot(ROOT, b, work, label, binary=binary, signed=False, keep=False, ms=66000, XT_PLAY='R6MlUcmOul8',
                        LD_PRELOAD=str(slow), SLOW_FILE='second-player.json', SLOW_MS=str(SLOW_MS))
    log = r['log']
    opens = [(int(x), '') for x in re.findall(r'abertura_ms=(\d+)', log)]
    print(label, 'a seguir:', re.findall(r'player: a seguir=(\S+)', log)[:2])
    print(label, 'preload:', re.findall(r'^preload: .*$', log, re.M))
    print(label, 'aberturas (ms):', [o[0] for o in opens])
    print(label, 'navegacao/videos:', re.findall(r'^console: MP4 .*$', log, re.M))
    return log, [o[0] for o in opens]


nlog, nopen = run('preload-novo', NEW / 'tube360-replay')
assert 'preload: video000002 pronto' in nlog, 'a pré-carga não ficou pronta nos últimos 30 s'
assert 'preload: video000002 adotado' in nlog, 'o 2º vídeo não adotou o que estava pronto'
assert len(nopen) >= 2, 'o 2º vídeo não abriu'
if BASE:
    blog, bopen = run('preload-base', BASE / 'tube360-replay')
    assert len(bopen) >= 2, 'o 2º vídeo não abriu no executável de antes'
    print(f'abertura do 2º vídeo: antes {bopen[1]} ms, depois {nopen[1]} ms (pedido do player atrasado {SLOW_MS} ms)')
    assert bopen[1] - nopen[1] >= SLOW_MS * 0.6, 'a pré-carga não tirou o pedido do player do caminho da troca'


# --- saída SD (480i): a pré-carga tem de abrir a faixa que vai tocar (achado 5) e não pode rodar quando o próximo não vai tocar (achado 6)
sd = work / 'bundle-sd'
if sd.exists():
    shutil.rmtree(sd)
sd.mkdir(); (sd / 'accounts').symlink_to(NEW / 'accounts'); shutil.copytree(replay, sd / 'replay')
rep = sd / 'replay'
subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'lavfi', '-i', 'testsrc2=size=854x480:rate=30:duration=50', '-an', '-c:v', 'libx264', '-threads', '2', '-preset', 'ultrafast',
                '-g', '30', '-movflags', '+faststart', str(rep / '480.mp4')], check=True)
for name in ('wide-player.json', 'second-player.json'):
    pj = json.loads((rep / name).read_text())
    pj['streamingData']['adaptiveFormats'].insert(1, {'itag': 135, 'width': 854, 'height': 480, 'fps': 30, 'mimeType': 'video/mp4; codecs="avc1.64001e"', 'url': 'https://fixture.googlevideo.com/480.mp4'})
    (rep / name).write_text(json.dumps(pj))


def run_sd(label, binary, **extra):
    try:
        return offscreen.shoot(ROOT, sd, work, label, binary=binary, signed=False, height=480, sd=True, ms=66000, XT_PLAY='R6MlUcmOul8',
                               LD_PRELOAD=str(slow), SLOW_FILE='second-player.json', SLOW_MS=str(SLOW_MS), **extra)['log']
    except FileNotFoundError:  # o timer de dormir encerra o app antes da captura: o log basta
        return (work / label / 'log.txt').read_text()


want = min((rep / '480.mp4').stat().st_size, 512 * 1024) + 128 * 1024
log = run_sd('preload-sd', NEW / 'tube360-replay')
m = re.search(r'^preload: video000002 pronto, .*?(\d+) bytes do comeco', log, re.M)
print('SD: bytes pré-carregados', m and m[1], ' esperado (faixa 480p + áudio):', want)
assert m and int(m[1]) == want, f'a pré-carga abriu a faixa errada na saída SD: {m and m[1]} bytes, esperava {want} (a faixa 480p)'
assert 'preload: video000002 adotado' in log
for sleep_path in ('/api/sleep/set?what=xbox&end=1', '/api/sleep/set?what=xbox&min=0.5'):
    slog = run_sd('preload-sleep', NEW / 'tube360-replay', XT_SLEEP_PATH=sleep_path)
    got = re.findall(r'^preload: .*$', slog, re.M)
    print('timer', sleep_path, '-> preload:', got)
    assert not got, f'pré-carga rodou com o timer {sleep_path}: {got}'
print('preload SD e timer: ok')

# --- integração com a L (miniplayer e estatísticas)
# Miniplayer aberto (L3 = tecla 'm'): a tela de baixo é a Início, mas o vídeo segue tocando, então a pré-carga dos últimos 30 s tem de acontecer
# e não pode ser cancelada por `screen != PLAYER`.
mlog = offscreen.shoot(ROOT, b, work, 'preload-mini', binary=NEW / 'tube360-replay', signed=False, keys='....m', ms=66000, XT_PLAY='R6MlUcmOul8',
                       LD_PRELOAD=str(slow), SLOW_FILE='second-player.json', SLOW_MS=str(SLOW_MS))['log']
print('mini: ', re.findall(r'^(?:miniplayer|preload): .*$', mlog, re.M)[:6])
assert 'miniplayer: quadro aberto' in mlog, 'o miniplayer não abriu no teste'
assert 'preload: video000002 pronto' in mlog, 'com o miniplayer aberto a pré-carga não ficou pronta'
assert 'preload: video000002 adotado' in mlog, 'com o miniplayer aberto a pré-carga não foi adotada na troca'
print('preload com miniplayer: ok')

# O vídeo adotado da pré-carga tem de publicar o cliente e os itags para as estatísticas (painel do miniplayer/Qualidade, tecla Y): com o 2º vídeo tocando
# (depois dos ~50 s do 1º) abre o painel e as linhas "stats:" não podem estar vazias.
os.environ['OFFSCREEN_TIMEOUT'] = '150'  # o 1º vídeo (50 s) mais a abertura lenta do ambiente cheio: o 2º só toca depois de ~60 s
slog = offscreen.shoot(ROOT, b, work, 'preload-stats', binary=NEW / 'tube360-replay', signed=False, keys='.' * 230 + 'VRRAY', ms=78000, XT_PLAY='R6MlUcmOul8',
                       LD_PRELOAD=str(slow), SLOW_FILE='second-player.json', SLOW_MS=str(SLOW_MS))['log']
st = re.findall(r'^stats: .*$', slog, re.M)
print('stats:', st)
assert 'preload: video000002 adotado' in slog
assert st, 'o painel de estatísticas não abriu depois da troca'
codec = [l for l in st if 'itag' in l.lower() or 'codec' in l.lower()]
print('linha do codec:', codec)
assert codec and not all(l.rstrip().endswith('-') for l in codec), 'estatísticas sem cliente/itag no vídeo adotado da pré-carga'

print('preload: ok')
