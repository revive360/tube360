"""Home direto da conta (sem o feed anônimo), cache da Home no disco, troca de conta e cache de miniaturas, no app de PC (replay, rede fechada).
Uso: home_cache.py <pasta de trabalho> <tube360-replay> <_B do prepare.py>"""
import re
import shutil
import subprocess
import sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'tests'))
import offscreen
work=Path(sys.argv[1]).resolve();work.mkdir(parents=True,exist_ok=True)
binary=Path(sys.argv[2]);b=Path(sys.argv[3])
sys.path.insert(0,str(ROOT/'tests/startup'))
import thumb_fixture
thumb_fixture.add(b)
def boot(r):
    text=(r['assets']/'boot-app.log').read_text();return text[text.rfind('begin entry'):]
slow=work/'slow_file.so'
if not slow.exists():subprocess.run(['cc','-shared','-fPIC','-O1',str(ROOT/'tests/startup/slow_file.c'),'-ldl','-o',str(slow)],check=True)
def go(name,**kw):
    kw.setdefault('LD_PRELOAD',str(slow));kw.setdefault('SLOW_FILE','yt-console-account.json');kw.setdefault('SLOW_MS','1200')
    r=offscreen.shoot(ROOT,b,work,name,binary=binary,ms=4500,**kw);r['boot']=boot(r);return r
def ready(r):
    m=re.search(r'info home\.ready loop_ms=(\d+) feed_ms=(\d+) source=(\w+) thumbs_uploaded=(\d+)',r['boot']);assert m,r['boot'][-1500:];return int(m[1]),m[3],int(m[4])
# 1) conta salva, disco vazio: só o feed da conta, e a Home pronta tem miniaturas (antes: Home anônima descartada, thumbs_uploaded=0)
r=go('cold');feeds=re.findall(r'^feed home: (\d+) itens',r['log'],re.M)
assert len(feeds)==1,(feeds,r['log'][-800:])
ms,src,thumbs=ready(r);assert src=='net' and thumbs>0,(src,thumbs)
assert (r['assets']/'home-cache.txt').exists(),'a Home chegada deveria ter sido guardada'
assert not list(r['assets'].glob('*.tmp')),'sobrou arquivo temporário da gravação'
assert list((r['assets']/'thumb-cache').glob('*')),'as miniaturas deveriam ter sido guardadas'
first_net=ms
# 2) segunda abertura: a Home guardada aparece e as miniaturas vêm do disco
r=go('cold',keep=True)
assert re.search(r'info home\.cache items=\d+',r['boot']),r['boot'][-1500:]
ms,src,thumbs=ready(r);print('segunda abertura: Home pronta em',ms,'ms, fonte',src,'(rede:',first_net,'ms)')
assert 'fonte=sd (disco)' in r['log'] or 'fonte=hq720 (disco)' in r['log'] or 'fonte=fallback' in r['log'] or '(disco)' in r['log'],'miniatura do disco não apareceu no log'
assert re.search(r'^feed home: \d+ itens',r['log'],re.M),'a rede ainda atualiza a Home por trás'
# 3) conta diferente: nunca mostra a Home da outra
r=go('cold',keep=True,refresh='fixture-other-account')
assert 'state=ignored' in r['boot'] or 'info home.cache items=' not in r['boot'],r['boot'][-1200:]
assert 'info home.cache items=' not in r['boot'],'Home de outra conta apareceu'
# 4) sem conta: também não usa a Home da conta
(r['assets']/'yt-console-account.json').unlink()
r=go('cold',keep=True,signed=False)
assert 'info home.cache items=' not in r['boot'],'Home da conta apareceu sem conta'
# 5) arquivo danificado: ignorado, sem travar
(r['assets']/'home-cache.txt').write_text('lixo\n\x00\x01')
r=go('cold',keep=True)
assert 'info home.cache items=' not in r['boot'] and re.search(r'info home\.ready',r['boot'])
print('PASS home cache, account switch, damaged file, thumb cache')
