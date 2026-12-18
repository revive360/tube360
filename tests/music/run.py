#!/usr/bin/env python3
"""Frente M (0.4.5): a Música com o player real do app e a rede de fixture.
  tempo      velocidade: nove degraus no esticador de tempo (duração, tom, emenda)           (g++, sem SDL)
  rules      regras da tela: velocidade separada, qualidade sem Alta, histórico do podcast, anterior, fila por programa (g++)
  settings   chaves music_speed, crossfade e music_quality: padrão quando ausente/inválida   (g++, sem SDL)
  player     antes/depois do vão entre faixas, crossfade, velocidade com o relógio e qualidade (cmake alvo music-player-test)
Uso: tests/music/run.py [tempo|settings|player ...]  (BUILD=client/build, LATENCY=1 liga latência de rede de campo)"""
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BUILD = Path(os.environ.get('BUILD', ROOT / 'client/build'))
ids = {'a': 440, 'b': 660, 'c': 880, 'q': 440, 'f': 550, 'k': 770}
# f: o arquivo corta depois de ~1 s de áudio (rede que cai no começo da faixa); k: faixa longa de 24 s a 320 kbps (3 faixas de bytes de 512 KB)
length = {'k': 24}


def tone(path, hz, codec, bitrate, seconds=10):
    cmd = ['ffmpeg', '-v', 'error', '-y', '-f', 'lavfi', '-i', f'sine=frequency={hz}:duration={seconds}:sample_rate=44100', '-af', 'volume=4', '-ac', '2',
           '-c:a', codec] + (['-profile:a', 'aac_he'] if codec == 'libfdk_aac' else []) + ['-b:a', bitrate,
           '-movflags', 'frag_keyframe+empty_moov+default_base_moof+global_sidx', '-f', 'mp4', str(path)]
    subprocess.run(cmd, check=True)


def fixtures(folder):
    folder.mkdir(parents=True, exist_ok=True)
    for letter, hz in ids.items():
        vid = letter * 11
        formats = []
        tone(folder / f'{vid}-140.m4a', hz, 'aac', '320k' if letter == 'k' else '128k', length.get(letter, 10))
        if letter == 'f':
            data = (folder / f'{vid}-140.m4a').read_bytes()
            (folder / f'{vid}-140.m4a').write_bytes(data[:len(data) // 10])
        formats.append((140, 'mp4a.40.2', 130000))
        if letter == 'q':
            tone(folder / f'{vid}-141.m4a', hz, 'aac', '256k'); formats.append((141, 'mp4a.40.2', 260000))
            # HE-AAC (itag 139, SBR): o fdk-aac do Fedora não tem SBR; use HE_AAC_SAMPLE=<arquivo itag 139 público> (yt-dlp -f 139) para provar a Baixa
            if os.environ.get('HE_AAC_SAMPLE'):
                shutil.copy(os.environ['HE_AAC_SAMPLE'], folder / f'{vid}-139.m4a'); formats.append((139, 'mp4a.40.5', 50000))
        adaptive = [{'itag': itag, 'url': f'https://fixture.googlevideo.com/{vid}-{itag}.m4a', 'mimeType': f'audio/mp4; codecs="{codec}"',
                     'bitrate': bitrate, 'contentLength': str((folder / f'{vid}-{itag}.m4a').stat().st_size)} for itag, codec, bitrate in formats]
        (folder / f'player-{vid}.json').write_text(json.dumps({
            'playabilityStatus': {'status': 'OK'},
            'videoDetails': {'videoId': vid, 'title': f'Tom {hz} Hz', 'lengthSeconds': str(length.get(letter, 10)), 'isLive': False, 'author': 'Fixture', 'channelId': 'UCfixture'},
            'streamingData': {'expiresInSeconds': '21540', 'adaptiveFormats': adaptive}}))


def build(target):
    cmd = ['systemd-run', '--user', '--scope', '-q', '-p', 'MemoryMax=3G', 'nice', '-n', '19', 'ionice', '-c3', 'cmake', '--build', str(BUILD), '--target', target, '-j1']
    subprocess.run(cmd, check=True)


def host(name, tmp):
    subprocess.run(['g++', '-std=c++20', '-O2', '-Wall', '-Wextra', '-I' + str(ROOT / 'client/src'), str(ROOT / f'tests/music/{name}.cpp'), '-o', f'{tmp}/{name}'], check=True)
    subprocess.run([f'{tmp}/{name}'], check=True)


def main():
    wanted = sys.argv[1:] or ['tempo', 'settings', 'rules', 'player']
    with tempfile.TemporaryDirectory() as tmp:
        if 'tempo' in wanted: host('tempo_test', tmp)
        if 'settings' in wanted: host('settings_test', tmp)
        if 'rules' in wanted: host('rules_test', tmp)
    if 'player' in wanted:
        if os.environ.get('SKIP_BUILD') != '1': build('music-player-test')
        folder = Path(os.environ.get('FIXTURES', tempfile.mkdtemp(prefix='music-fixtures-')))
        fixtures(folder)
        env = {**os.environ, 'SDL_AUDIODRIVER': 'dummy', 'SDL_AUDIO_DRIVER': 'dummy', 'XT_MUSIC_HE': '1' if os.environ.get('HE_AAC_SAMPLE') else '0'}
        if os.environ.get('LATENCY') == '1':   # rede de campo no console: o pedido do player e cada faixa de bytes
            env.update(XT_MUSIC_PLAYER_MS='700', XT_MUSIC_RANGE_MS='250')
        failed = False
        for scenario in os.environ.get('SCENARIOS', 'restart follow crossfade speed quality sleepend failmid prepcancel renew403').split():
            print(f'== {scenario}', flush=True)
            r = subprocess.run([str(BUILD / 'music-player-test'), scenario, str(folder)], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=240)
            out = r.stdout.decode(errors='replace')
            print('\n'.join(l for l in out.splitlines() if l.startswith(('  ', 'FAIL', 'PASS', 'RESULT'))))
            failed |= r.returncode != 0
        shutil.rmtree(folder, ignore_errors=True)
        sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
