#!/usr/bin/env python3
"""Media Remote (#13) no app de PC de verdade (offscreen, rede fechada, sem conta): a fila do XAM simulada (XT_XAM) com as teclas do log da issue, num vídeo de 120 s.
Play/Pause alternam, FF e Rew buscam pelo gatilho (toque, quadro lento, segurado), volume, saltos, Stop, painel por cima, Shorts e Início sem vídeo.
uso: media_bench.py [raiz da árvore com client/build pronto] [pasta de trabalho]   (a unidade e os mutantes das teclas estão em tests/input/run.py)"""
import os
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else Path(__file__).resolve().parents[2]
WORK = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else Path(os.environ.get('TUBE360_TEST_WORK') or tempfile.mkdtemp(prefix='tube360-media-'))
WORK.mkdir(parents=True, exist_ok=True)
sys.path.insert(0, str(ROOT / 'tests'))
import offscreen

B = offscreen.prepare(ROOT, WORK, long_video=True)
fails = []


def expect(cond, msg, log=None):
    print(('ok    ' if cond else 'FALHA ') + msg)
    if not cond:
        fails.append(msg)
        if log is not None:
            print('      ...' + log[-1200:].replace('\n', '\n      '))


def run(name, xam, keys='', ms=16000, after=5500, every=120, **extra):
    r = offscreen.shoot(ROOT, B, WORK / 'runs', name, signed=False, keys=keys, ms=ms, XT_PLAY='R6MlUcmOul8', XT_XAM=xam, XT_XAM_AFTER=after, XT_XAM_MS=every, **extra)
    return r['log']


def key(vk, *phases):
    return ' '.join(f'{vk:x}:0:{fl:x}' for fl in phases)


D, R, U = 0x8001, 0x8005, 0x8002
lines = lambda log, s: [l for l in log.splitlines() if s in l]

# 1) Play e Pause alternam; o segundo aperto despausa
log = run('play-pause', key(0xFA, D, U) + ' ' + key(0x13, D, U) + ' ' + key(0xFA, D, R, R, U))
pauses = re.findall(r'player: pause=(\d)', log)
expect(pauses == ['1', '0', '1'], f'Play, Pause, Play (segurado) alternam: pausa {pauses}', log)
expect(len(lines(log, 'remote: tecla Play')) == 2 and len(lines(log, 'remote: tecla Pause')) == 1, 'cada aperto loga uma vez (o REPEAT do Play não age de novo)', log)

# 2) FF/Rew: um toque = um salto de 10 s pela busca por segurar do gatilho
log = run('ff-tap', key(0x5878, D, U) + ' ' + key(0x5879, D, U))
seg = re.findall(r'busca: segurando (-?\d) desde ([\d.]+)', log)
sol = re.findall(r'busca: soltou em ([\d.]+)', log)
expect(len(seg) == 2 and len(sol) == 2 and seg[0][0] == '1' and seg[1][0] == '-1', f'FF e Rew seguram o gatilho: {seg} soltou {sol}', log)
if len(seg) == 2 and len(sol) == 2:
    d1 = float(sol[0]) - float(seg[0][1]); d2 = float(sol[1]) - float(seg[1][1])
    expect(abs(d1 - 10) < 1.5 and abs(d2 + 10) < 1.5, f'um toque pula 10 s: FF {d1:+.1f} s, Rew {d2:+.1f} s', log)

# 3) aperto e soltura no MESMO quadro (quadro lento) ainda buscam
log = run('ff-mesmo-quadro', key(0x5878, D) + ',' + key(0x5878, U))
sol = re.findall(r'busca: soltou em ([\d.]+)', log)
expect(len(sol) == 1, f'FF apertado e solto no mesmo quadro busca uma vez: {sol}', log)

# 4) segurar o FF: acelera como o gatilho e solta uma vez
log = run('ff-segurado', key(0x5878, D) + ' ' + ' '.join([key(0x5878, R)] * 12) + ' ' + key(0x5878, U), every=100)
seg = re.findall(r'busca: segurando (-?\d) desde ([\d.]+)', log); sol = re.findall(r'busca: soltou em ([\d.]+)', log)
expect(len(seg) == 1 and len(sol) == 1, f'segurar abre uma busca e solta uma vez: {seg} {sol}', log)
if seg and sol:
    d = float(sol[0]) - float(seg[0][1])
    expect(d > 14, f'segurado ~1,3 s anda mais que um toque: {d:+.1f} s', log)

# 5) volume: o passo do app (5), repete segurando, e sobe de volta
log = run('volume', key(0xAE, D, U) + ' ' + key(0xAE, D, R, R, U) + ' ' + key(0xAF, D, U))
vols = [int(v) for v in re.findall(r'player: volume (\d+)', log)]
expect(vols == [95, 90, 85, 80, 85], f'o volume anda de 5 em 5 e o REPEAT segura: {vols}', log)

# 6) próximo e anterior no player (LB/RB): aparecem no log; sem próximo vira aviso, nunca erro
log = run('skip', key(0x587A, D, U) + ' ' + key(0x587B, D, R, U))
expect(len(lines(log, 'remote: tecla proximo')) == 1 and len(lines(log, 'remote: tecla anterior')) == 1, 'os saltos agem uma vez por aperto', log)

# 7) Stop sai do vídeo; segurar não age de novo
log = run('stop', key(0x5876, D, R, R, U), ms=12000)
expect(len(lines(log, 'remote: tecla Stop')) == 1 and 'sai do video' in log, 'Stop sai do vídeo uma vez', log)
nav = lines(log, 'navegacao:')
expect(any('Player -> ' in l for l in nav), f'a tela deixa o player: {nav[-3:]}', log)

# 8) com o painel de qualidade aberto (Y), Play e volume esperam e Stop fecha o painel; o segundo Stop sai
log = run('painel', key(0xFA, D, U) + ' ' + key(0xAF, D, U) + ' ' + key(0x5876, D, U) + ' ' + key(0x5876, D, U), keys='.....Y', after=7500, ms=18000)
expect('remote: tecla Play' not in log and 'remote: tecla volume+' not in log, 'com o painel aberto Play e volume não agem', log)
expect(len(lines(log, 'fecha o painel')) == 1 and len(lines(log, 'sai do video')) == 1, f'Stop fecha o painel e o segundo sai: {lines(log, "remote: tecla Stop")}', log)

# 8b) Shorts (o mesmo vídeo aberto como Short): o volume vai pelo botão do contexto (LT/RT) e Play pausa
log = run('shorts', key(0xAE, D, U) + ' ' + key(0xFA, D, U), XT_PLAY_SHORT='1')
expect(re.findall(r'player: volume (\d+)', log) == ['95'] and re.findall(r'player: pause=(\d)', log) == ['1'], f'Shorts: volume {re.findall(r"player: volume (\d+)", log)} pausa {re.findall(r"player: pause=(\d)", log)}', log)

# 8c) sem controle, o FF não pode fazer o próprio remote parecer um controle ocupado: o OK logo depois vale
log = run('ff-ok', key(0x5878, D, U) + ' ' + key(0x5814, D, U), ms=12000)
expect(len(lines(log, 'vk=0x5814 flags=0x8001 classe=remote controle_ocupado=0')) == 1 and 'acao=A' in log, f'o OK logo depois do FF seleciona: {lines(log, "vk=0x5814")}', log)

# 8d) Play durante a busca não solta a pausa dela (o Menu do controle também não age)
log = run('ff-play', key(0x5878, D) + ' ' + key(0xFA, D, U) + ' ' + key(0x5878, R, U), ms=12000)
expect('remote: tecla Play' not in log and len(lines(log, 'busca: soltou')) == 1, 'Play com o FF segurado não age', log)

# 8e) aviso de desligamento por cima do painel de qualidade: o Stop espera; não pode virar o B do aviso (que cancela o timer)
log = run('stop-aviso', key(0x5876, D, U), keys='.....Y', after=11000, ms=14000, XT_SLEEP_PATH='/api/sleep/set?what=xbox&min=1.14')
expect('timer: on 68 s' in log and 'timer: off' not in log and 'remote: tecla Stop' not in log, 'o Stop não cancela o timer de desligar', log)

# 9) fora do player as teclas de mídia não fazem nada (Início, sem vídeo)
log = offscreen.shoot(ROOT, B, WORK / 'runs', 'inicio', signed=False, keys='', ms=9000, XT_XAM=key(0xFA, D, U) + ' ' + key(0x5876, D, U) + ' ' + key(0x587A, D, U) + ' ' + key(0xAF, D, U) + ' ' + key(0x5878, D, U), XT_XAM_AFTER=3000, XT_XAM_MS=150)['log']
expect('remote: tecla' not in log, 'na Início sem vídeo nenhuma tecla de mídia age', log)

print('\nFALHAS:' if fails else '\nPASS bancada do Media Remote', fails if fails else '')
sys.exit(1 if fails else 0)
