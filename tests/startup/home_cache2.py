"""Terceira volta: layout da Home guardada (B4), sem rede com conta salva (B5), miniatura corrompida/velha no disco (B6).
Uso: home_cache2.py <pasta de trabalho> <tube360-replay> <_B do prepare.py>  (rode antes home_cache.py na mesma pasta de trabalho: ele cria a fixture de miniaturas)"""
import json
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path
from PIL import ImageChops
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'tests'))
import offscreen
work=Path(sys.argv[1]).resolve();work.mkdir(parents=True,exist_ok=True)
binary=Path(sys.argv[2]);b=Path(sys.argv[3])
slow=work/'slow_file.so'
if not slow.exists():subprocess.run(['cc','-shared','-fPIC','-O1',str(ROOT/'tests/startup/slow_file.c'),'-ldl','-o',str(slow)],check=True)
empty_replay=work/'empty-replay';empty_acc=work/'empty-acc'
for d in (empty_replay,empty_acc):d.mkdir(exist_ok=True)
def boot(a):
    t=(a/'boot-app.log').read_text();return t[t.rfind('begin entry'):]
def go(name,online=True,**kw):
    kw.setdefault('ms',4500);kw.setdefault('keep',True)
    if online:kw.setdefault('LD_PRELOAD',str(slow));kw.setdefault('SLOW_FILE','yt-console-account.json');kw.setdefault('SLOW_MS','1200')
    else:kw.update(F47_REPLAY=str(empty_replay),XT_ACCOUNT_FIXTURES=str(empty_acc))
    r=offscreen.shoot(ROOT,b,work,name,binary=binary,**kw);r['boot']=boot(r['assets']);return r
# fixture: abertura online que cria a Home e as miniaturas guardadas (com as 8 miniaturas de sddefault do replay)
seed=work/'seed'
shutil.rmtree(seed,ignore_errors=True)
for p in (b/'replay/sd.jpg',):assert p.exists(),'rode home_cache.py antes (cria o sd.jpg do replay)'
r=go('seed',SLOW_MS='0');seed=r['assets']
assert (seed/'home-cache.txt').exists() and len(list((seed/'thumb-cache').glob('*.sd')))>=4,'sem cache de semente'
def clone(name):
    d=work/name;shutil.rmtree(d,ignore_errors=True);shutil.copytree(seed,d);return d
def expired(d):
    (d/'yt-console-account.json').write_text(json.dumps({'access_token':'console-fixture-token','refresh_token':'fixture-refresh','expires_at':1000,'client':{'client_id':'fixture-client','client_secret':'fixture-secret'},'name':'Demo'}))
fails=[]
def check(name):
    def wrap(fn):
        try:fn()
        except AssertionError as e:fails.append(f'{name}: {str(e)[:300]}');print('FALHOU',name,flush=True)
    return wrap
# B4: mesma quantidade, formato diferente: depois que a rede troca a lista, a tela é a mesma de quando o cache era igual
def run_layout(name,mutate):
    d=clone(name);lines=(d/'home-cache.txt').read_text().split('\n');(d/'home-cache.txt').write_text('\n'.join(mutate(lines)))
    return go(name)
@check('B4')
def _():
    same=run_layout('b4same',lambda l:l)
    def shorts(l):
        out=[l[0]]
        for i,x in enumerate(l[1:]):
            f=x.split('\t')
            if len(f)>=10 and i in (1,2,3,4):f[7]='short'
            out.append('\t'.join(f))
        return out
    st=run_layout('b4shorts',shorts)
    assert re.search(r'feed home: 8 itens',st['log']),st['log'][-600:]
    diff=ImageChops.difference(same['image'],st['image']).getbbox()
    assert diff is None,f'layout velho ficou depois da rede: {diff}'
# B5: sem rede, conta salva, token vencido (o caso normal do console)
@check('B5')
def _():
    d=clone('b5cache');expired(d)
    r=go('b5cache',online=False,signed=False)
    n=r['log'].count('com erro')
    assert n<=3,f'laço de pedidos sem rede: {n} falhas em 4,5 s'
    assert 'No connection. Check your cable or Wi-Fi.' in r['log'],'aviso de sem conexão com texto errado: '+str([l for l in r['log'].splitlines() if 'com erro' in l][:1])
    assert re.search(r'info home\.cache items=\d+',r['boot']),'Home guardada não apareceu sem rede\n'+r['boot'][-800:]
    assert re.search(r'info home\.ready .*source=disk',r['boot']),r['boot'][-600:]
    d=clone('b5nocache');expired(d);(d/'home-cache.txt').unlink()
    r=go('b5nocache',online=False,signed=False)
    n=r['log'].count('com erro')
    assert 1<=n<=3,f'sem cache e sem rede: {n} falhas (esperado erro 1 vez, sem laço)'
    assert 'No connection. Check your cable or Wi-Fi.' in r['log'],'sem Home guardada o erro deveria ser "No connection": '+str([l for l in r['log'].splitlines() if 'com erro' in l][:1])
# B6: miniatura corrompida no disco é apagada e buscada de novo; "Home pronta" sai
@check('B6')
def _():
    d=clone('b6');tc=d/'thumb-cache'
    (tc/'video000001.sd').write_bytes(os.urandom(4000))
    raw=(tc/'video000002.sd').read_bytes();(tc/'video000002.sd').write_bytes(raw[:len(raw)//3])
    z=tc/'video000003.sd';z.write_bytes(b'\0'*len(z.read_bytes()))
    r=go('b6',SLOW_MS='0')
    assert re.search(r'info home\.ready',r['boot']),'Home pronta não saiu com miniatura ruim\n'+r['log'][-600:]
    import zlib
    m=tc/'video000005.sd';raw5=m.read_bytes();m.write_bytes(raw5[:1000]+b'\0'*1000+raw5[2000:])  # meio zerado: pontas boas, CRC errado
    r=go('b6',SLOW_MS='0')
    for i in (1,2,3,5):
        data=(tc/f'video{i:06d}.sd').read_bytes();body=data[:-7]
        assert data[-3:]==b'TC1' and body[:2]==b'\xff\xd8' and body[-2:]==b'\xff\xd9' and zlib.crc32(body)==int.from_bytes(data[-7:-3],'little'),f'video{i}: arquivo ruim continua no disco'
@check('B6-validade')
def _():
    # validade: miniatura guardada há mais de 7 dias é buscada de novo (e regravada)
    d=clone('b6old');old=d/'thumb-cache/video000004.sd';t=time.time()-8*86400;os.utime(old,(t,t))
    r=go('b6old',SLOW_MS='0');assert old.stat().st_mtime>time.time()-600,'miniatura velha não foi renovada'
@check('B8')
def _():
    d=clone('b8');t=time.time()-8*86400
    for f in (d/'thumb-cache').glob('*.sd'):os.utime(f,(t,t))
    expired(d)
    r=go('b8',online=False,signed=False)
    assert re.search(r'info home\.ready',r['boot']),'sem rede e miniaturas de 8 dias: a Home pronta não saiu\n'+r['log'][-500:]
    assert '0 sem miniatura' in r['log'],[l for l in r['log'].splitlines() if 'sem miniatura' in l][:2]
    assert all(f.exists() for f in (d/'thumb-cache').glob('*.sd')),'a velha não deveria ser apagada'
    # com rede de volta, a velha é buscada de novo e regravada
    r=go('b8',SLOW_MS='0');assert min(f.stat().st_mtime for f in (d/'thumb-cache').glob('*.sd'))>time.time()-900,'miniatura vencida não foi renovada com rede'
@check('B9')
def _():
    d=clone('b9');expired(d)
    r=go('b9',online=False,signed=False,keys='.A'+'.'*33+'B'+'....',ms=42000,XT_KEYS_MS='1000')  # abre um vídeo (falha sem rede), 33 s fora, volta: a volta à Home depois de 30 s atualiza sozinha
    feeds=re.findall(r'^feed home: (\d+) itens(, com erro.*)?$',r['log'],re.M)
    assert len(feeds)>=2,('a volta à Home depois de 30 s não pediu o feed de novo',feeds,[l for l in r['log'].splitlines() if 'navegacao' in l or 'home:' in l][:6])
    m=re.search(r'captura home: itens=(\d+)',r['log']);assert m and int(m[1])>0,'atualizar/voltar sem rede apagou a Home guardada: '+str(m and m[0])
@check('B11')
def _():
    # rede que falha DEVAGAR (8 s por pedido de miniatura): a Home guardada com miniaturas de 8 dias aparece inteira na hora, sem esperar a rede
    sr=work/'slow-replay';shutil.rmtree(sr,ignore_errors=True);shutil.copytree(b/'replay',sr)
    m=json.loads((sr/'responses.json').read_text())
    for q in m['requests']:
        if re.search(r'/vi/video0000\d\d/',q['url']):q['file']='missing.bin'
    (sr/'responses.json').write_text(json.dumps(m))
    d=clone('b11');t=time.time()-8*86400
    for f in (d/'thumb-cache').glob('*.sd'):os.utime(f,(t,t))
    expired(d)
    r=go('b11',signed=False,ms=6000,F47_REPLAY=str(sr),XT_ACCOUNT_FIXTURES=str(empty_acc),SLOW_FILE='missing.bin',SLOW_MS='8000')
    assert '0 sem miniatura' in r['log'] and re.search(r'info home\.ready loop_ms=(\d+)',r['boot']),[l for l in r['log'].splitlines() if 'sem miniatura' in l][:2]
    assert int(re.search(r'info home\.ready loop_ms=(\d+)',r['boot'])[1])<3000,'a Home pronta esperou a rede'
@check('B12')
def _():
    # Home guardada com 20 cartões, miniaturas de 8 dias, rede que falha devagar (8 s por pedido), rolando 3 fileiras: os cartões de baixo, que estão
    # no disco, não esperam atrás das revalidações dos de cima
    sr=work/'slow-replay20';shutil.rmtree(sr,ignore_errors=True);shutil.copytree(b/'replay',sr)
    m=json.loads((sr/'responses.json').read_text())
    for q in m['requests']:
        if re.search(r'/vi/video0000\d\d/',q['url']):q['file']='missing.bin'
    have={q['url'] for q in m['requests']}
    for i in range(1,21):
        for kind in ('sddefault','mqdefault','hq720'):
            u=f'https://i.ytimg.com/vi/video{i:06d}/{kind}.jpg'
            if u not in have:m['requests'].insert(0,dict(url=u,file='missing.bin',fields={}))
    (sr/'responses.json').write_text(json.dumps(m))
    d=clone('b12');lines=(d/'home-cache.txt').read_text().rstrip('\n').split('\n')
    head=lines[0].split('\t');items=lines[1:9];more=[]
    for i in range(9,21):
        f=items[(i-1)%8].split('\t');f[0]=f'video{i:06d}';f[4]=f'Cartao {i}';more.append('\t'.join(f))
    head[4]=str(len(items)+len(more));(d/'home-cache.txt').write_text('\n'.join(['\t'.join(head)]+items+more)+'\n')
    src=(d/'thumb-cache/video000001.sd').read_bytes()
    for i in range(9,21):(d/'thumb-cache'/f'video{i:06d}.sd').write_bytes(src)
    t=time.time()-8*86400
    for f in (d/'thumb-cache').iterdir():os.utime(f,(t,t))
    expired(d)
    r=go('b12',signed=False,ms=10000,keys='...DDD',XT_KEYS_MS='500',F47_REPLAY=str(sr),XT_ACCOUNT_FIXTURES=str(empty_acc),SLOW_FILE='missing.bin',SLOW_MS='8000')
    cards=[l for l in r['log'].splitlines() if 'cartoes na tela' in l]
    assert cards and ' 0 sem miniatura' in cards[-1],('cartões de baixo ficaram cinza esperando a rede',cards[-1:])
assert not fails,fails
print('PASS home cache round 3: layout, offline with saved account, corrupt/old thumbnails')
