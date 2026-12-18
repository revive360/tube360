#!/usr/bin/env python3
"""Capa do Aurora no app de PC de verdade (offscreen, sem rede): numa árvore falsa de Aurora o app troca só placeholders de 2048 bytes
por arte igual à commitada, a segunda execução não toca em nada, a espera inicial e o no-aurora-art.txt seguram a gravação, e a
saída do app não demora por causa da thread. Uso: tests/aurora-art/e2e-test.py   (precisa de client/build/tube360; pasta temporária pelo TMPDIR)"""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[2]
BINARY = ROOT / 'client/build/tube360'
ART = ROOT / 'art/aurora'
KINDS = ['GC58545542.asset', 'BK58545542.asset', 'GL58545542.asset']
PLACEHOLDER = b'RXEA\x00\x00\x00\x01' + bytes(2040)  # o placeholder do Aurora: os 27 medidos no console do Pedro (2026-12-06) são estes bytes
OTHER_2048 = bytes(range(256)) * 8  # 2048 bytes que não são o placeholder: ficam
REAL = b'arte de verdade do usuario' * 100
fails = []


def check(ok, what):
    print(('ok     ' if ok else 'FALHOU ') + what, flush=True)
    if not ok:
        fails.append(what)


def snapshot(folder):
    out = {}
    for path in sorted(folder.rglob('*')):
        info = path.stat()
        out[str(path.relative_to(folder))] = (path.is_dir(), 0 if path.is_dir() else info.st_size, info.st_mtime_ns)
    return out


def tree(case):
    games = case / 'aurora/Data/GameData'
    for kind in KINDS:
        (games / '58545542_00000001').mkdir(parents=True, exist_ok=True)
        (games / '58545542_00000001' / kind).write_bytes(PLACEHOLDER)
    (games / '58545542_0000000A').mkdir()
    (games / '58545542_0000000A' / KINDS[0]).write_bytes(REAL)
    (games / '58545542_0000000B').mkdir()
    (games / '58545542_0000000B' / KINDS[0]).write_bytes(OTHER_2048)
    (games / '58545542_0000000B' / KINDS[1]).write_bytes((ART / KINDS[1]).read_bytes()[:2048])  # arte cortada no cabeçalho
    (games / '58545542_0000000B' / KINDS[2]).write_bytes(OTHER_2048)
    (games / '4D530919_00000001').mkdir()
    for kind in KINDS:
        (games / '4D530919_00000001' / kind).write_bytes(PLACEHOLDER)
    (case / 'aurora/Data/Databases').mkdir(parents=True)
    (case / 'aurora/Data/Databases/content.db').write_bytes(b'banco do Aurora' * 50)
    return games


def assets(case, off=False):
    folder = case / 'assets'
    folder.mkdir(parents=True, exist_ok=True)
    for font in (ROOT / 'client/assets').glob('*.ttf'):
        shutil.copy(font, folder)
    (folder / 'settings.txt').write_text('lang=pt\ncols=4\nsound=tv\nvideo_mode=auto\noutput_height=720\n')
    if off:
        (folder / 'no-aurora-art.txt').write_text('')
    return folder


def run(case, root=True, delay='0', off=False, shot_ms=3500):
    folder = assets(case, off)
    env = {k: v for k, v in os.environ.items() if not k.startswith(('XT_', 'F47_'))}
    env.update(HOME=str(case / 'home'), XDG_CONFIG_HOME=str(case / 'config'), XDG_CACHE_HOME=str(case / 'cache'), SDL_VIDEO_DRIVER='offscreen',
               SDL_AUDIO_DRIVER='dummy', LP_NUM_THREADS='2', XT_CAST_DISABLE='1', XT_ASSETS=str(folder) + '/', XT_SHOT=str(case / 'screen.ppm'),
               XT_SHOT_MS=str(shot_ms), XT_SHOT_FRAME='2147483647', ALL_PROXY='http://127.0.0.1:9', HTTPS_PROXY='http://127.0.0.1:9', HTTP_PROXY='http://127.0.0.1:9',
               NO_PROXY='')
    env['XT_AURORA_DELAY_MS'] = delay
    if root:
        env['XT_AURORA_ROOT'] = str(case / 'aurora')
    log = case / 'app.log'
    started = time.monotonic()
    with log.open('w') as out:
        done = subprocess.run([str(BINARY)], env=env, cwd=case, stdout=out, stderr=subprocess.STDOUT, timeout=120)
    return log.read_text(errors='replace'), time.monotonic() - started, done.returncode


def aurora_lines(log):
    return [l for l in log.splitlines() if 'aurora-art:' in l]


with tempfile.TemporaryDirectory(prefix='aurora-e2e-') as tmp:
    work = Path(tmp)

    # 1. primeira execução: troca só os placeholders, de cada tipo a sua arte; o resto fica como estava
    case = work / 'grava'
    games = tree(case)
    before = snapshot(case / 'aurora')
    log, wall, code = run(case)
    check(code == 0 and 'captura:' in log, f'o app abriu e saiu sozinho (codigo {code}, {wall:.1f} s)')
    for kind in KINDS:
        check((games / '58545542_00000001' / kind).read_bytes() == (ART / kind).read_bytes(), f'58545542_00000001/{kind} ficou igual a art/aurora/{kind}')
    check((games / '58545542_0000000A' / KINDS[0]).read_bytes() == REAL, 'arte de verdade na capa de 58545542_0000000A fica intacta')
    check(all((games / '58545542_0000000A' / k).read_bytes() == (ART / k).read_bytes() for k in KINDS[1:]), 'fundo e icone ausentes de 58545542_0000000A entram')
    check(all((games / '4D530919_00000001' / k).read_bytes() == PLACEHOLDER for k in KINDS), 'pasta de outro titulo fica intacta')
    check((games / '58545542_0000000B' / KINDS[0]).read_bytes() == OTHER_2048 and (games / '58545542_0000000B' / KINDS[2]).read_bytes() == OTHER_2048
          and (games / '58545542_0000000B' / KINDS[1]).read_bytes() == (ART / KINDS[1]).read_bytes()[:2048],
          '2048 bytes sem a cara do placeholder (outro conteudo, arte cortada) ficam intactos')
    check((case / 'aurora/Data/Databases/content.db').read_bytes() == b'banco do Aurora' * 50, 'o banco do Aurora fica intacto')
    after = snapshot(case / 'aurora')
    mudou = {k for k in set(before) | set(after) if before.get(k) != after.get(k) and k.split('/')[-1] != 'GameData'}
    esperado = {f'Data/GameData/58545542_00000001/{k}' for k in KINDS} | {f'Data/GameData/58545542_0000000A/{k}' for k in KINDS[1:]}
    check(mudou - {'Data/GameData/58545542_00000001', 'Data/GameData/58545542_0000000A', 'Data/GameData', 'Data'} == esperado, f'so 5 arquivos mudaram em toda a arvore ({sorted(mudou)})')
    check(not list((case / 'aurora').rglob('*.tmp')), 'nenhum .tmp sobrou')
    lines = aurora_lines(log)
    check(any('pastas=3 gravou=5 manteve=4 falhou=0' in l for l in lines), 'o log diz pastas=3 gravou=5 manteve=4 falhou=0')
    print('\n'.join('   ' + l for l in lines))

    # 2. segunda execução: nada é gravado, trocado ou tocado (nem a data)
    snap = snapshot(case / 'aurora')
    log, wall, code = run(case)
    check(code == 0 and snapshot(case / 'aurora') == snap, 'a segunda execucao nao muda nada (tamanho e data iguais em toda a arvore)')
    check(any('gravou=0 manteve=9 falhou=0' in l for l in aurora_lines(log)), 'o log da segunda execucao diz gravou=0 manteve=9')

    # 3. espera inicial: a thread dorme, nada é gravado e a saída do app não espera por ela
    case = work / 'espera'
    games = tree(case)
    log_off, wall_off, _ = run(work / 'desligado', off=True)  # mesma tela, sem a thread
    shutil.rmtree(work / 'desligado' / 'assets')
    log_wait, wall_wait, code = run(case, delay='60000')
    check(code == 0 and all((games / '58545542_00000001' / k).read_bytes() == PLACEHOLDER for k in KINDS), 'com espera de 60 s nada e gravado antes de o app sair')
    check(wall_wait - wall_off < 1.5, f'a thread dormindo nao atrasa a saida ({wall_wait:.1f} s com a thread, {wall_off:.1f} s sem)')
    check(not aurora_lines(log_wait), 'a thread solta nao escreve no log depois da saida')

    # 4. no-aurora-art.txt desliga
    case = work / 'desligado2'
    games = tree(case)
    log, wall, code = run(case, off=True)
    check(code == 0 and all((games / '58545542_00000001' / k).read_bytes() == PLACEHOLDER for k in KINDS), 'no-aurora-art.txt: nada e gravado')
    check(any('desligado por no-aurora-art.txt' in l for l in aurora_lines(log)), 'no-aurora-art.txt: o log diz que esta desligado')

    # 5. no PC sem XT_AURORA_ROOT não existe Aurora (usb0:/Aurora...): o app não cria pasta nenhuma
    case = work / 'sem-raiz'
    case.mkdir()
    log, wall, code = run(case, root=False)
    check(code == 0 and any('GameData=0' in l for l in aurora_lines(log)), 'sem Aurora (PC): o log diz GameData=0')
    check(not [p for p in case.rglob('*') if 'Aurora' in p.name or 'usb0' in p.name or 'GameData' in p.name], 'sem Aurora (PC): nenhuma pasta Aurora/usb0/GameData criada')

    # 6. o caminho do console, sem XT_AURORA_ROOT: no Linux "usb0:/launch.ini" é relativo, então uma pasta "usb0:" no cwd faz o papel
    # do pendrive. O launch.ini do DashLaunch (CRLF, Default = Usb:\...) leva a um Aurora fora de \Aurora.
    case = work / 'console'
    usb = case / 'usb0:'
    usb.mkdir(parents=True)
    (usb / 'launch.ini').write_bytes(b'; DashLaunch\r\n[Paths]\r\nBUT_A = \r\nDefault = Usb:\\Apps\\Aurora\\Aurora.xex\r\n\r\n[Settings]\r\npingpatch = true\r\n')
    games = usb / 'Apps/Aurora/Data/GameData'
    for kind in KINDS:
        (games / '58545542_0000003F').mkdir(parents=True, exist_ok=True)
        (games / '58545542_0000003F' / kind).write_bytes(PLACEHOLDER)
    (games / '4D530919_0000003F').mkdir()
    (games / '4D530919_0000003F' / KINDS[0]).write_bytes(PLACEHOLDER)
    log, wall, code = run(case, root=False)
    check(code == 0 and all((games / '58545542_0000003F' / k).read_bytes() == (ART / k).read_bytes() for k in KINDS),
          'console: o launch.ini leva a usb0:/Apps/Aurora e o placeholder real vira a arte')
    check((games / '4D530919_0000003F' / KINDS[0]).read_bytes() == PLACEHOLDER, 'console: outro titulo intacto')
    check(any('usb0:/Apps/Aurora/58545542_0000003F GC=gravou BK=gravou GL=gravou' in l for l in aurora_lines(log)), 'console: o log cita usb0:/Apps/Aurora')
    check(not (usb / 'Aurora').exists() and not list(case.glob('hdd:*')), 'console: nada criado nas raizes comuns que nao existem')

print(f'\n{len(fails)} falha(s)' if fails else '\naurora-art e2e: tudo certo')
sys.exit(1 if fails else 0)
