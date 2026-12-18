#!/usr/bin/env python3
"""Miniplayer: um vídeo que TERMINA de verdade (3 s de vídeo e 3 s de áudio, duração 3) com o quadro aberto. O app tem de ampliar para o player cheio
(a lógica de fim, fila e "a seguir" só vale lá) e seguir exatamente como no player cheio sem o quadro.
Mede: (1) o log do quadro aberto traz "miniplayer: ampliado" sem tecla, depois do fim; (2) a captura mostra a tela PLAYER; (3) a
tela de captura igual à do controle (mesmo vídeo, sem o quadro).
uso: mini_end.py <raiz> <pasta B (offscreen.prepare)> <saida>. Sai com 1 se algum passo falha."""
import json, re, subprocess, sys
from pathlib import Path
ROOT, B, OUT = (Path(a).resolve() for a in sys.argv[1:4])
sys.path.insert(0, str(ROOT / 'tests')); import offscreen
OUT.mkdir(parents=True, exist_ok=True)
rp = B / 'replay'; vid = 'END00000001'
if not (rp / 'end.mp4').exists():
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'lavfi', '-i', 'testsrc2=size=640x360:rate=24:duration=3', '-an', '-c:v', 'libx264', '-threads', '2', '-preset', 'ultrafast',
                    '-g', '24', '-pix_fmt', 'yuv420p', '-movflags', '+faststart', str(rp / 'end.mp4')], check=True)
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-t', '3', '-i', str(rp / 'audio.m4a'), '-c', 'copy', str(rp / 'end-a.m4a')], check=True)
    player = json.loads((rp / 'wide-player.json').read_text())
    player['videoDetails'].update(videoId=vid, lengthSeconds='3', title='Fim de verdade')
    f = player['streamingData']['adaptiveFormats']; f[0].update(width=640, height=360, fps=24, url='https://fixture.googlevideo.com/end.mp4'); f[1]['url'] = 'https://fixture.googlevideo.com/end-a.m4a'
    (rp / 'end-player.json').write_text(json.dumps(player))
    m = json.loads((rp / 'responses.json').read_text())
    m['requests'][0:0] = [dict(url='https://www.youtube.com/watch?v=%s&bpctr=9999999999&has_verified=1' % vid, file='watch.html', fields={}),
                          dict(url='https://fixture.googlevideo.com/end.mp4', file='end.mp4', fields={}, range=True), dict(url='https://fixture.googlevideo.com/end-a.m4a', file='end-a.m4a', fields={}, range=True),
                          dict(url='https://www.youtube.com/youtubei/v1/player?prettyPrint=false', file='end-player.json', fields={'videoId': vid})]
    (rp / 'responses.json').write_text(json.dumps(m))
bad = []
def expect(ok, msg):
    print('ok   ' if ok else 'FALHA', msg, flush=True)
    if not ok: bad.append(msg)
kw = dict(lang='pt', ms=7000, XT_PLAY=vid)
ctl = offscreen.shoot(ROOT, B, OUT / '_work', 'fim-controle', keys='', **kw)
mini = offscreen.shoot(ROOT, B, OUT / '_work', 'fim-quadro', keys='....m', **kw)
ctl['image'].save(OUT / 'fim-controle.png'); mini['image'].save(OUT / 'fim-quadro.png')
expect('miniplayer: quadro aberto' in mini['log'], 'o quadro abriu com o vídeo tocando')
opened, expanded = mini['log'].find('miniplayer: quadro aberto'), mini['log'].find('miniplayer: ampliado')
expect(expanded > opened >= 0, 'o fim do vídeo amplia o quadro sozinho (sem tecla): "miniplayer: ampliado" depois de "quadro aberto"')
tela = lambda log: re.findall(r'captura: frame \d+, tempo \d+ ms, tela (\d+)', log)
expect(tela(mini['log']) and tela(mini['log']) == tela(ctl['log']), f'a captura do quadro mostra a mesma tela do controle (tela {tela(mini["log"])} x {tela(ctl["log"])})')
sys.exit(1 if bad else 0)
