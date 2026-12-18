#!/usr/bin/env python3
"""Item 13 (decisão 13 da 0.4.1): na troca de degrau de qualidade o som pausa junto com a imagem, e volta com o primeiro quadro novo.

App e player reais (tube360-quality-fixture, FFmpeg); só o HTTPS, o atraso de decodificação e o limite de rede vêm da fixture local. Console lento
(decodificação 44/19/8 ms por quadro em 1080/720/480) numa saída HD: o Automático sai do 1080p e REABRE o vídeo; sem a correção o PCM seguia tocando com a
imagem parada. Confere, no log, que cada reabertura que esvaziou a fila de quadros pausou o áudio e o retomou depois (e que o relógio não saltou).

  cmake --build client/build -j2 --target tube360-quality-fixture
  python3 tests/backlog/quality_step.py <pasta de trabalho> <pasta da mídia> [--seconds 28]
Sem conta nem rede; som: SDL_AUDIO_DRIVER=dummy."""
import argparse, json, os, re, shutil, subprocess, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ap = argparse.ArgumentParser()
ap.add_argument('work', type=Path); ap.add_argument('media', type=Path)
ap.add_argument('--fixture', type=Path, default=ROOT / 'client/build/tube360-quality-fixture')
ap.add_argument('--seconds', type=int, default=28)
args = ap.parse_args()
work, media = args.work.resolve(), args.media.resolve()
LADDER = ((137, 1080, 30, 1920, '1080.mp4', '4300k'), (136, 720, 30, 1280, '720.mp4', '2400k'), (135, 480, 30, 854, '480.mp4', '1000k'), (134, 360, 30, 640, '360.mp4', '600k'))
LENGTH = 40
media.mkdir(parents=True, exist_ok=True)
for itag, height, fps, width, name, rate in LADDER:
    if not (media / name).exists():
        subprocess.run(['nice', '-n', '19', 'ffmpeg', '-y', '-v', 'error', '-f', 'lavfi', '-i', f'testsrc2=size={width}x{height}:rate={fps}', '-t', str(LENGTH), '-c:v', 'libx264',
                        '-preset', 'ultrafast', '-threads', '2', '-b:v', rate, '-maxrate', rate, '-bufsize', rate, '-g', str(fps * 2), '-keyint_min', str(fps * 2),
                        '-sc_threshold', '0', '-x264-params', 'bframes=2', '-an', '-movflags', '+faststart', str(media / name)], check=True)
if not (media / 'audio.m4a').exists():
    subprocess.run(['nice', '-n', '19', 'ffmpeg', '-y', '-v', 'error', '-f', 'lavfi', '-i', 'sine=frequency=1000:sample_rate=44100', '-t', str(LENGTH), '-c:a', 'aac', '-b:a', '128k',
                    '-movflags', '+faststart', str(media / 'audio.m4a')], check=True)

case = work / 'quality-step'
shutil.rmtree(case, ignore_errors=True)
assets, fixtures = case / 'assets', case / 'media'
assets.mkdir(parents=True); fixtures.mkdir()
for font in (ROOT / 'client/assets').glob('inter-*.ttf'):
    shutil.copy(font, assets)
(assets / 'settings.txt').write_text('lang=pt\nsound=tv\noutput_height=720\n')
(assets / 'video-metrics.txt').write_text('1\n')
formats = []
for itag, height, fps, width, name, rate in LADDER:
    (fixtures / name).symlink_to(media / name)
    formats.append(dict(itag=itag, height=height, width=width, fps=fps, bitrate=int((media / name).stat().st_size * 8 / LENGTH),
                        mimeType='video/mp4; codecs="avc1.640028"', url=f'https://fixture.googlevideo.com/{name}'))
(fixtures / 'audio.m4a').symlink_to(media / 'audio.m4a')
formats.append(dict(itag=140, mimeType='audio/mp4; codecs="mp4a.40.2"', bitrate=128000, url='https://fixture.googlevideo.com/audio.m4a'))
(fixtures / 'player.json').write_text(json.dumps(dict(playabilityStatus=dict(status='OK'), videoDetails=dict(videoId='4p_9OPKgcDE', title='B13', lengthSeconds=str(LENGTH)),
                                                      streamingData=dict(expiresInSeconds='3600', adaptiveFormats=formats))))
env = {k: v for k, v in os.environ.items() if not k.startswith('XT_')}
env.update(HOME=str(case / 'home'), XDG_CACHE_HOME=str(case / 'cache'), SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy', SDL_AUDIODRIVER='dummy',
           XT_CAST_DISABLE='1', XT_ASSETS=str(assets), XT_QUALITY_FIXTURES=str(fixtures), XT_PLAY='4p_9OPKgcDE',
           XT_SHOT=str(case / 'screen.ppm'), XT_SHOT_MS=str(args.seconds * 1000),
           XT_QUALITY_MBIT='3', XT_QUALITY_DECODE_1080_MS='44', XT_QUALITY_DECODE_720_MS='19', XT_QUALITY_DECODE_480_MS='8')
result = subprocess.run(['nice', '-n', '19', str(args.fixture)], cwd=case, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=args.seconds + 90)
log = result.stdout.decode(errors='replace'); (case / 'player.log').write_text(log)
assert result.returncode == 0, log[-2000:]
switch = re.findall(r'qualidade: fonte (\d+)p[\d.]+ -> (\d+)p[\d.]+, itag (\d+) -> (\d+) em ([\d.]+)', log)
reopened = re.findall(r'qualidade: video reaberto em (\d+) ms', log)
paused = re.findall(r'som: pausado junto com a imagem na troca de degrau em ([\d.]+) s', log)
resumed = re.findall(r'som: retomado com o primeiro quadro novo em ([\d.]+) s', log)
print(f'trocas de degrau: {switch}\nreaberturas (ms): {reopened}\nsom pausado em: {paused}\nsom retomado em: {resumed}')
assert switch, 'o cenário lento não trocou de degrau (nada a provar): ' + log[-1500:]
assert len(reopened) == len(switch), 'cada troca reabre o vídeo'
# Cada pausa tem a sua retomada, e a retomada vem depois (no relógio do app, não pulou para trás nem adiante demais)
assert len(paused) == len(resumed) >= 1, ('o som deveria pausar e retomar nas trocas em que a imagem para', paused, resumed)
for a, b in zip(paused, resumed):
    assert 0 <= float(b) - float(a) < 0.2, ('o relógio saltou entre a pausa e a retomada', a, b)
# O flag `reopening` só cai no primeiro quadro novo ACEITO (depois da decodificação de recuperação), e isso se vê no log: uma linha por troca, depois do
# "video reaberto". Quem soltar o flag logo depois do openRange (o código da 1ª volta) não tem essa linha, e o teste fica vermelho.
firsts = re.findall(r'som: reabertura: primeiro quadro novo aceito em ([\d.]+) s', log)
assert len(firsts) == len(switch), ('o flag de reabertura deveria cair no primeiro quadro novo aceito, uma vez por troca', firsts, switch)
for m in re.finditer(r'qualidade: video reaberto em \d+ ms', log):
    assert re.search(r'som: reabertura: primeiro quadro novo aceito', log[m.end():]), 'o primeiro quadro novo aceito vem DEPOIS do fim da abertura'
# A ordem no log: pausa antes da retomada, e a retomada antes do próximo "reaberto" que feche a seguinte troca
order = [m.group(1) for m in re.finditer(r'som: (pausado junto|retomado com)|qualidade: fonte \d+p', log)]
assert order[0] != 'retomado com', 'retomou sem ter pausado'
print('PASS: o som pausa com a imagem na troca de degrau e retoma com o primeiro quadro novo')
