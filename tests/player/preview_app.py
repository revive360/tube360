#!/usr/bin/env python3
"""Previa animada do cartao no app real (offscreen, rede fechada, sem som). uso: preview_app.py <raiz> <pasta B (offscreen.prepare)> <saida> [--binary <tube360-replay>]
O transporte grava um pedido por linha em F47_REQUEST_LOG: o teste conta o que a previa pede numa navegacao tipica (e prova que nao baixa o base.js
quando o player ja deixou o cache em disco). Sem rede alem do transporte gravado, sem som."""
import json, os, shutil, subprocess, sys
from pathlib import Path
ROOT, B, OUT = (Path(a).resolve() for a in sys.argv[1:4])
BINARY = Path(sys.argv[sys.argv.index('--binary') + 1]).resolve() if '--binary' in sys.argv else B / 'tube360-replay'
OUT.mkdir(parents=True, exist_ok=True)
def run(name, keys, ms, extra=None, settings='lang=pt\ncols=4\nsound=tv\nvideo_mode=auto\n', assets_dir=None):
    assets = OUT / '_work' / (assets_dir or name); assets.mkdir(parents=True, exist_ok=True)
    for f in ROOT.joinpath('client/assets').glob('*.ttf'): shutil.copyfile(f, assets / f.name)
    (assets / 'settings.txt').write_text(settings)
    (assets / 'local-library.json').unlink(missing_ok=True)
    (assets / 'yt-console-account.json').write_text(json.dumps({'access_token': 'console-fixture-token', 'refresh_token': 'fixture-refresh',
        'expires_at': 4070908800, 'client': {'client_id': 'fixture-client', 'client_secret': 'fixture-secret'}, 'name': 'Demo'}))
    env = {k: v for k, v in os.environ.items() if not k.startswith(('XT_', 'F47_'))}
    env.update(HOME=str(assets / 'home'), XDG_CONFIG_HOME=str(assets / 'config'), XDG_CACHE_HOME=str(assets / 'cache'), SDL_VIDEO_DRIVER='offscreen',
               SDL_AUDIO_DRIVER='dummy', SDL_AUDIODRIVER='dummy', LP_NUM_THREADS='2', XT_CAST_DISABLE='1', XT_ASSETS=str(assets), XT_KEYS=keys, XT_KEYS_MS='180',
               XT_SHOT=str(OUT / (name + '.ppm')), XT_SHOT_MS=str(ms), XT_SHOT_FRAME='2147483647', XT_FILL_STATS='1',
               F47_REPLAY=str(B / 'replay'), XT_ACCOUNT_FIXTURES=str(B / 'accounts'), XT_PLAY='R6MlUcmOul8')
    env.update(extra or {})
    if env.get('XT_PLAY') == '': del env['XT_PLAY']
    with (OUT / (name + '.log')).open('w') as log:
        subprocess.run([str(BINARY)], env=env, cwd=assets, stdout=log, stderr=subprocess.STDOUT, timeout=90, check=True)
    return (OUT / (name + '.log')).read_text(errors='replace')
def has(log, s): return s in log
fails = []
def expect(c, m):
    print(('ok   ' if c else 'FALHA'), m); 
    if not c: fails.append(m)
import re
from PIL import Image
rp = B / 'replay'
search = json.loads((rp / 'search.json').read_text())
def vids(n):
    if isinstance(n, dict):
        for k, v in n.items():
            if k == 'videoId' and isinstance(v, str) and len(v) == 11: yield v
            yield from vids(v)
    elif isinstance(n, list):
        for v in n: yield from vids(v)
ids = [f'video{n:06d}' for n in range(1, 9)]  # os cartoes da Home do replay (account-home) usam estes ids
print('    ids na Home de teste:', len(ids))
# folha 5x5 de 160x90, cada quadrinho de uma cor
sheet = Image.new('RGB', (800, 450))
for i in range(25):
    c = ((i * 53) % 256, (i * 97) % 256, (i * 29 + 80) % 256)
    sheet.paste(c, ((i % 5) * 160, (i // 5) * 90, (i % 5) * 160 + 160, (i // 5) * 90 + 90))
sheet.save(rp / 'sheet.png')
base = json.loads((rp / 'wide-player.json').read_text())
m = json.loads((rp / 'responses.json').read_text())
drop = lambda u: u.startswith('https://i.ytimg.com/sb/')
m['requests'] = [r for r in m['requests'] if not drop(r.get('url', '')) and r.get('file') != 'card-player.json' and not r.get('file', '').startswith('card-') and r.get('file') != 'sheet.png'
                 and not re.match(r'https://www\.youtube\.com/watch\?v=video0', r.get('url', ''))]  # a regravacao e idempotente: nao acumula entradas a cada rodada
for vid in ids:
    pj = json.loads(json.dumps(base)); pj['videoDetails'].update(videoId=vid, lengthSeconds='120')
    pj['storyboards'] = {'playerStoryboardSpecRenderer': {'spec': f'https://i.ytimg.com/sb/{vid}/storyboard3_L$L/$N.jpg?sqp=x|160#90#25#5#5#1000#M$M#sig'}}
    (rp / f'card-{vid}.json').write_text(json.dumps(pj))
    m['requests'].insert(0, dict(url='https://www.youtube.com/youtubei/v1/player?prettyPrint=false', file=f'card-{vid}.json', fields={'videoId': vid}))
    m['requests'].insert(0, dict(url=f'https://i.ytimg.com/sb/{vid}/storyboard3_L0/M0.jpg?sqp=x&sigh=sig', file='sheet.png'))
    m['requests'].insert(0, dict(url=f'https://www.youtube.com/watch?v={vid}&bpctr=9999999999&has_verified=1', file='watch.html'))
(rp / 'responses.json').write_text(json.dumps(m))
S = lambda on: f'lang=pt\ncols=4\nsound=tv\nvideo_mode=auto\ncard_preview={on}\n'
NOPLAY = {'XT_PLAY': ''}
def run2(name, keys, ms, on, ms_key='400'):
    return run(name, keys, ms, {'XT_KEYS_MS': ms_key, 'XT_SCREEN': 'home'} | {}, settings=S(on))
# navegacao tipica: 4 passos rapidos (sem parar), 3 paradas de ~2,4 s, mais um passo rapido
nav = 'RRRR' + 'R.....' + 'R.....' + 'D.....' + 'R'
env = dict(XT_PLAY='')
def go(name, on, ms=14000):
    assets = OUT / '_work' / name
    return run(name, nav, ms, {'XT_KEYS_MS': '400', 'XT_PLAY': '', 'XT_REPLAY_TRACE': str(OUT / 'sem-gravacao.txt')}, S(on))
# Pedidos: o player toca um video antes (deixa o cache do player JS em disco, como no app de verdade) e depois a previa roda na mesma pasta de dados.
# O manifesto desta parte NAO grava o base.js: se a previa pedir, o transporte registra no log e o replay devolve "sem gravacao".
log_path = OUT / 'pedidos.txt'
def go_requests(on):
    log_path.unlink(missing_ok=True)
    full = (rp / 'responses.json').read_text()
    run('previa-semente', '....', 6000, {'XT_KEYS_MS': '400'}, S('off'), assets_dir='previa-pedidos')   # abre o player de um video: o cache do player JS vai para o disco
    m2 = json.loads(full)
    if '--keep-base-js' not in sys.argv: m2['requests'] = [r for r in m2['requests'] if not r.get('url', '').endswith('/base.js')]  # --keep-base-js: so para medir um binario antigo, que nao usa o cache
    (rp / 'responses.json').write_text(json.dumps(m2))
    try:
        out = run('previa-pedidos', nav, 14000, {'XT_KEYS_MS': '400', 'XT_PLAY': '', 'F47_REQUEST_LOG': str(log_path)}, S(on), assets_dir='previa-pedidos')
    finally:
        (rp / 'responses.json').write_text(full)
    return out, (log_path.read_text().splitlines() if log_path.exists() else [])
import collections
out, lines = go_requests('on')
for l in out.splitlines():
    if l.startswith('previa:'): print('   ', l)
n_player = len(re.findall(r'^previa: ', out, re.M))
expect(n_player >= 2, 'paradas de mais de 1,5 s geram pedido; passos rapidos nao (%d previas concluidas)' % n_player)
kinds = collections.Counter('base.js' if u.endswith('base.js') else 'pagina do video' if '/watch?v=' in u else '/player' if '/youtubei/v1/player' in u else 'folha do storyboard' if '/sb/' in u else 'outro' for u in lines)
print('    pedidos da navegacao tipica (previa ligada, cache do player em disco):', dict(kinds))
expect(kinds['base.js'] == 0, 'a previa nao baixa o base.js: o signatureTimestamp vem do cache do player (%d pedidos)' % kinds['base.js'])
expect(kinds['pagina do video'] <= 1, 'a pagina do video (sessao de visitante) so uma vez por sessao do app (%d)' % kinds['pagina do video'])
expect(kinds['/player'] <= 3 and kinds['folha do storyboard'] <= 3, 'no maximo um /player e uma folha por parada (%d /player, %d folhas, 3 paradas)' % (kinds['/player'], kinds['folha do storyboard']))
off = go('previa-desligada', 'off')
expect('previa:' not in off, 'opcao desligada: nenhum pedido')
sys.exit(1 if fails else 0)
