"""#79: em framebuffer SD o Automático escolhe a fonte pelo tamanho da tela e a imagem não para para trocar de degrau.

App e player reais (tube360-quality-fixture, FFmpeg, Vulkan); só o HTTPS, o atraso de decodificação e o limite de rede
vêm da fixture local. Nenhuma conta, nenhum pedido ao YouTube. A mídia sintética (bitrates parecidos com os do YouTube) é
gerada com o ffmpeg do PATH na primeira execução.

  cmake --build client/build -j2 --target tube360-quality-fixture
  python3 tests/player/sd_source.py <pasta de trabalho> <pasta da mídia> [--fixture BIN] [--cases select,small-missing,slow-xbox]
"""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser()
parser.add_argument('work', type=Path)
parser.add_argument('media', type=Path)
parser.add_argument('--fixture', type=Path, default=ROOT / 'client/build/tube360-quality-fixture')
parser.add_argument('--cases', default='select,small-missing,vertical,slow-xbox')
parser.add_argument('--seconds', type=int, default=40, help='duração do caso slow-xbox')
args = parser.parse_args()
work = args.work.resolve()
media = args.media.resolve()
LADDER = ((137, 1080, 30, 1920, '1080.mp4'), (136, 720, 30, 1280, '720.mp4'), (298, 720, 60, 1280, '72060.mp4'),
          (135, 480, 30, 854, '480.mp4'), (134, 360, 30, 640, '360.mp4'))
# Short vertical como o YouTube lista (UQylIKBqqts, 2026-11-29): height é o lado maior, 480p = 480x854.
VERTICAL = ((137, 1920, 30, 1080, 'v1080.mp4'), (136, 1280, 30, 720, 'v720.mp4'), (135, 854, 30, 480, 'v480.mp4'),
            (134, 640, 30, 360, 'v360.mp4'), (133, 426, 30, 240, 'v240.mp4'))


def prepare():
    media.mkdir(parents=True, exist_ok=True)
    for name, height, fps, width, rate in (('1080.mp4', 1080, 30, 1920, '4300k'), ('720.mp4', 720, 30, 1280, '2400k'),
                                           ('72060.mp4', 720, 60, 1280, '3700k'), ('480.mp4', 480, 30, 854, '1000k'),
                                           ('360.mp4', 360, 30, 640, '600k')):
        if not (media / name).exists():
            subprocess.run(['ffmpeg', '-y', '-v', 'error', '-f', 'lavfi', '-i', f'testsrc2=size={width}x{height}:rate={fps}', '-t', '80',
                            '-c:v', 'libx264', '-preset', 'ultrafast', '-threads', '2', '-b:v', rate, '-maxrate', rate, '-bufsize', rate,
                            '-g', str(fps * 2), '-keyint_min', str(fps * 2), '-sc_threshold', '0', '-x264-params', 'bframes=2', '-an',
                            '-movflags', '+faststart', str(media / name)], check=True)
    for _, height, fps, width, name in VERTICAL:
        if not (media / name).exists():
            subprocess.run(['ffmpeg', '-y', '-v', 'error', '-f', 'lavfi', '-i', f'testsrc2=size={width}x{height}:rate={fps}', '-t', '80',
                            '-c:v', 'libx264', '-preset', 'ultrafast', '-threads', '2', '-g', str(fps * 2), '-an', '-movflags', '+faststart',
                            str(media / name)], check=True)
    if not (media / 'audio.m4a').exists():
        subprocess.run(['ffmpeg', '-y', '-v', 'error', '-f', 'lavfi', '-i', 'sine=frequency=1000:sample_rate=44100', '-t', '80', '-c:a', 'aac',
                        '-b:a', '128k', '-movflags', '+faststart', str(media / 'audio.m4a')], check=True)


def formats(heights, ladder=LADDER):
    out = []
    for itag, height, fps, width, name in ladder:
        if height in heights:
            out.append(dict(itag=itag, height=height, width=width, fps=fps, bitrate=int((media / name).stat().st_size * 8 / 80),
                            mimeType='video/mp4; codecs="avc1.640028"', url=f'https://fixture.googlevideo.com/{name}'))
    out.append(dict(itag=140, mimeType='audio/mp4; codecs="mp4a.40.2"', bitrate=128000, url='https://fixture.googlevideo.com/audio.m4a'))
    return out


def run(name, settings, heights, ms, extra=None, metrics=False, ladder=LADDER):
    """Uma sessão do app numa pasta própria. Devolve o log inteiro."""
    case = work / name
    shutil.rmtree(case, ignore_errors=True)
    assets, fixtures = case / 'assets', case / 'media'
    assets.mkdir(parents=True)
    fixtures.mkdir()
    for font in (ROOT / 'client/assets').glob('inter-*.ttf'):
        shutil.copy(font, assets)
    (assets / 'settings.txt').write_text('lang=pt\nsound=tv\n' + settings)
    if metrics:
        (assets / 'video-metrics.txt').write_text('1\n')
    fmts = formats(heights, ladder)
    for fmt in fmts:
        target = fixtures / fmt['url'].rsplit('/', 1)[1]
        if not target.exists():
            target.symlink_to(media / target.name)
    (fixtures / 'player.json').write_text(json.dumps(dict(
        playabilityStatus=dict(status='OK'), videoDetails=dict(videoId='4p_9OPKgcDE', title='F82 SD', lengthSeconds='80'),
        streamingData=dict(expiresInSeconds='3600', adaptiveFormats=fmts))))
    env = {k: v for k, v in os.environ.items() if not k.startswith('XT_')}
    env.update(HOME=str(case / 'home'), XDG_CACHE_HOME=str(case / 'cache'), SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy',
               XT_CAST_DISABLE='1', XT_ASSETS=str(assets), XT_QUALITY_FIXTURES=str(fixtures), XT_PLAY='4p_9OPKgcDE',
               XT_SHOT=str(case / 'screen.ppm'), XT_SHOT_MS=str(ms), **(extra or {}))
    result = subprocess.run([str(args.fixture)], cwd=case, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=ms / 1000 + 60)
    log = result.stdout.decode(errors='replace')
    (case / 'player.log').write_text(log)
    assert result.returncode == 0, (name, result.returncode, log[-2000:])
    assert 'decod: falha' not in log and 'get_buffer() failed' not in log, (name, log[-2000:])
    assert log.count('console: MP4') >= 1, (name, 'o vídeo não abriu', log[-2000:])
    return log


def source(log):
    found = re.search(r'qualidade: selecao (\S+) fixa=(\d) fonte=(\d+)p itag=(\d+)', log)
    assert found, log[-2000:]
    return int(found[3])


def freezes(log, warmup=8000):
    """Paradas da imagem depois da abertura: intervalos entre quadros novos (render-quadro) acima de 250 ms."""
    ticks = [float(m[2]) for m in re.finditer(r'render-quadro: pts ([\d.]+),.*monotonic-ms ([\d.]+)', log)]
    assert ticks, 'sem render-quadro: video-metrics.txt não ligou'
    gaps = [(a - ticks[0], b - a) for a, b in zip(ticks, ticks[1:]) if b - a > 250 and a - ticks[0] >= warmup]
    return len(ticks), gaps


def switches(log):
    return re.findall(r'qualidade: fonte (\d+)p[\d.]+ -> (\d+)p', log)


cases = args.cases.split(',')
work.mkdir(parents=True, exist_ok=True)
prepare()

if 'select' in cases:
    # Saída SD: o Automático para em 480p e o menu de qualidade continua oferecendo tudo o que o vídeo tem.
    log = run('select-sd', 'output_height=480\n', (1080, 720, 480, 360), 6000)
    assert 'tela 640x480' in log and source(log) == 480, ('SD automático deveria abrir 480p', source(log))
    assert re.search(r'selecao auto fixa=0 fonte=480p itag=135 disponiveis=1f', log), log[-3000:]
    # Controle: saída HD segue a política de sempre (1080p30 primeiro).
    log = run('select-hd', 'output_height=720\n', (1080, 720, 480, 360), 6000)
    assert 'tela 1280x720' in log and source(log) == 1080, ('HD automático deveria seguir em 1080p', source(log))
    # Perfil escolhido de propósito (1080p30) vale mesmo em SD.
    log = run('select-sd-1080p30', 'output_height=480\nvideo_mode=1080p30\n', (1080, 720, 480, 360), 6000)
    assert source(log) == 1080, ('perfil explícito 1080p30 em SD deve ser respeitado', source(log))
    # Altura fixa também vale.
    log = run('select-sd-360p', 'output_height=480\nvideo_mode=360p\n', (1080, 720, 480, 360), 6000)
    assert source(log) == 360, source(log)
    print('PASS select: SD automático 480p; HD 1080p; perfil 1080p30 e 360p fixo respeitados em SD', flush=True)

if 'small-missing' in cases:
    # Vídeo sem nenhuma fonte AVC até 480p: o teto SD não pode virar erro.
    log = run('small-missing', 'output_height=480\n', (1080, 720), 6000)
    assert source(log) in (1080, 720), source(log)
    assert 'sem fonte ate 480p' in log, log[-3000:]
    print(f'PASS small-missing: sem fonte <= 480p toca {source(log)}p em vez de falhar', flush=True)

if 'vertical' in cases:
    # Short 9:16: "480p" é o lado menor (480x854). Em HD o Automático abre 480x854 (o cliente não aceita altura > 1080);
    # em SD o teto de 480p não pode derrubar o Short para 240x426 só porque a altura dele é 854.
    heights = (1920, 1280, 854, 640, 426)
    log = run('vertical-hd', 'output_height=720\n', heights, 6000, ladder=VERTICAL)
    hd = re.search(r'qualidade: selecao auto fixa=0 fonte=(\d+)p itag=(\d+)', log)
    log = run('vertical-sd', 'output_height=480\n', heights, 6000, ladder=VERTICAL)
    sd = re.search(r'qualidade: selecao auto fixa=0 fonte=(\d+)p itag=(\d+)', log)
    print(f'vertical: HD itag {hd[2]} ({hd[1]} de altura), SD itag {sd[2]} ({sd[1]} de altura)', flush=True)
    assert hd[2] == '135' and sd[2] == '135', ('Short 480x854 deveria abrir em HD e em SD', hd[2], sd[2])
    print('PASS vertical: Short abre 480x854 (480p) em HD e em SD', flush=True)

if 'slow-xbox' in cases:
    # Console lento (rede ~3 Mbit/s, decodificação 44/19/8 ms por quadro em 1080/720/480) numa saída SD. A fonte nunca sobe
    # acima da tela e não há troca de degrau, logo nenhuma parada da imagem.
    slow = dict(XT_QUALITY_MBIT='3', XT_QUALITY_DECODE_1080_MS='44', XT_QUALITY_DECODE_720_MS='19', XT_QUALITY_DECODE_480_MS='8')
    log = run('slow-xbox-sd', 'output_height=480\n', (1080, 720, 480, 360), args.seconds * 1000, slow, metrics=True)
    frames, gaps = freezes(log)
    changes = switches(log)
    longest, total = max((g for _, g in gaps), default=0), sum(g for _, g in gaps)
    print(f'slow-xbox SD: fonte inicial {source(log)}p, trocas {changes}, quadros novos {frames}, paradas>250ms (apos 8 s) {len(gaps)}, '
          f'maior {longest:.0f} ms, soma {total:.0f} ms', flush=True)
    for at, gap in gaps:
        print(f'  parada de {gap:.0f} ms em +{at / 1000:.1f} s', flush=True)
    assert source(log) == 480 and not changes, (source(log), changes)
    assert longest < 400, f'imagem parou {longest:.0f} ms'
    print('PASS slow-xbox: SD sem troca de degrau e sem parada da imagem', flush=True)
