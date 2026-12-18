#!/usr/bin/env python3
"""Exercita o verificador C++ com assinaturas reais de chaves descartáveis."""
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
ROOT = Path(__file__).resolve().parents[2]

def run(*args):
    return subprocess.run([str(x) for x in args], check=True, stdout=subprocess.PIPE).stdout

with tempfile.TemporaryDirectory(prefix='tube360-update-') as temp:
    base = Path(temp)
    key = base/'key.pem'
    run(sys.executable, ROOT/'tools/sign-updates.py', '--key', key, 'keygen')
    public = run('openssl','pkey','-in',key,'-pubout','-outform','DER')[-32:]
    (base/'public.txt').write_text(public.hex())
    defaults=json.loads((ROOT/'client/src/yt/rules-default.json').read_text())
    def sign(name, data):
        path=base/name
        path.write_text(json.dumps(data,ensure_ascii=False,indent=2)+'\n')
        run(sys.executable, ROOT/'tools/sign-updates.py','--key',key,'sign',path,'--min-app','0.4.3')
    for version in (2,3,4):
        rule=json.loads(json.dumps(defaults));rule['version']=version
        rule['players'][0]['name']='REMOTE_PLAYER'
        rule['players'][0]['code']='102'
        rule['players'][0]['version']='7.8'
        rule['players'][0]['agent']='RemoteFixture/7.8'
        rule['timestampMarkers']=['remoteTimestamp:']
        sign('rules'+str(version)+'.json',rule)
    # F67/F83/#80: regras assinadas para versões anteriores não trazem as chaves novas (tvPlayerPath, myVideosId, nsig, lyrics*): o app aceita e preenche.
    older=json.loads(json.dumps(defaults));older['version']=7
    del older['strings']['tvPlayerPath'];del older['strings']['myVideosId'];del older['limits']['nsig']
    for k in ('lyricsName','lyricsCode','lyricsVersion','lyricsAgent','lyricsFields'):del older['strings'][k]
    sign('rules-older.json',older)
    # Regras v2: chave simétrica descartável; os blobs saem do subcomando real e a abertura é testada em C++ (contracts.cpp).
    (base/'rules-v2.key').write_text(os.urandom(32).hex()+'\n')
    (base/'rules-v2-wrong.key').write_text(os.urandom(32).hex()+'\n')
    v2dir=base/'v2';v2dir.mkdir()
    for version in (2,3):
        out=base/f'v2-{version}';run(sys.executable,ROOT/'tools/sign-updates.py','--key',key,'rules-v2',base/f'rules{version}.json','--min-app','0.4.3',
            '--rules-key',base/'rules-v2.key','--output-dir',out)
        (out/'rules.v2.bin').replace(v2dir/f'rules{version}.v2.bin')
    # O envelope é aleatório (nonce novo a cada vez) e opaco: nada do JSON aparece nele.
    assert b'REMOTE_PLAYER' not in (v2dir/'rules2.v2.bin').read_bytes()
    # O comando recusa rodar sem a chave e recusa regras com chave nova sem --min-app, como o sign.
    missing_key=subprocess.run([sys.executable,ROOT/'tools/sign-updates.py','--key',key,'rules-v2',base/'rules2.json','--min-app','0.4.3',
        '--rules-key',base/'nao-existe.key','--output-dir',base/'v2-none'],capture_output=True)
    assert missing_key.returncode!=0 and not (base/'v2-none/rules.v2.bin').exists(),'rules-v2 must refuse to run without the key'
    no_min=subprocess.run([sys.executable,ROOT/'tools/sign-updates.py','--key',key,'rules-v2',base/'rules2.json','--rules-key',base/'rules-v2.key',
        '--output-dir',base/'v2-nomin'],capture_output=True)
    assert no_min.returncode!=0 and not (base/'v2-nomin/rules.v2.bin').exists(),'rules-v2 keeps the --min-app lock'
    signer=importlib.util.spec_from_file_location('sign_updates',ROOT/'tools/sign-updates.py');sign_updates=importlib.util.module_from_spec(signer);signer.loader.exec_module(sign_updates)
    rules_key=bytes.fromhex((base/'rules-v2.key').read_text().strip())
    defaults_text=(ROOT/'client/src/yt/rules-default.json').read_bytes()
    (v2dir/'default.sealed').write_bytes(sign_updates.seal_bytes(defaults_text,rules_key))
    # O passo do CMake do núcleo (regras embutidas cifradas) usa o mesmo selador e o mesmo envelope.
    header=base/'rules-default.hpp'
    subprocess.run([sys.executable,str(ROOT/'tools/seal-default-rules.py'),str(ROOT/'client/src/yt/rules-default.json'),str(header)],check=True,env={**os.environ,'TUBE360_RULES_KEY_HEX':rules_key.hex()})
    assert '#define TUBE360_DEFAULT_RULES_SEALED 1' in header.read_text() and 'tube360-rules' not in header.read_text()
    # Pure-Python XChaCha20-Poly1305 confere com a biblioteca de referência (e com o monocypher, no teste em C++).
    # A imagem do CI não traz o pacote `cryptography`; aí a referência é só o monocypher do teste em C++.
    try:
        from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
    except ImportError:
        print('signed-updates: cryptography ausente, comparação com a referência Python pulada (o teste em C++ confere com o monocypher)')
    else:
        nonce=os.urandom(24);sealed=sign_updates.seal_bytes(b'x'*1000,rules_key,nonce)
        box=ChaCha20Poly1305(sign_updates.hchacha20(rules_key,nonce[:16])).encrypt(b'\0'*4+nonce[16:],b'x'*1000,b'T3R2')
        assert sealed[44:]==box[:-16] and sealed[28:44]==box[-16:],'pure-Python AEAD differs from the reference'
    # Envelope válido com assinatura falsa, e com assinatura de OUTRA chave Ed25519: só quem tem a chave privada publica regras.
    sealed=(base/'rules2.json').read_bytes()
    (v2dir/'badsig.v2.bin').write_bytes(sign_updates.seal_rules(sealed,b'0'*128+b'\n',rules_key))
    other=base/'other.pem';run(sys.executable,ROOT/'tools/sign-updates.py','--key',other,'keygen')
    run(sys.executable,ROOT/'tools/sign-updates.py','--key',other,'rules-v2',base/'rules2.json','--min-app','0.4.3','--rules-key',base/'rules-v2.key','--output-dir',base/'v2-other')
    (base/'v2-other/rules.v2.bin').replace(v2dir/'other-signer.v2.bin')
    lyrics=json.loads(json.dumps(defaults));lyrics['version']=9
    (base/'lyrics.json').write_text(json.dumps(lyrics,ensure_ascii=False,indent=2)+'\n')
    run(sys.executable,ROOT/'tools/sign-updates.py','--key',key,'rules-v2',base/'lyrics.json','--min-app','0.4.3','--rules-key',base/'rules-v2.key','--output-dir',base/'v2-lyrics')
    (base/'v2-lyrics/rules.v2.bin').replace(v2dir/'lyrics.v2.bin')
    (base/'published.json').write_text((ROOT/'tests/update/fixtures/rules-published-v2.json').read_text())
    missing=json.loads(json.dumps(defaults));del missing['strings']['apiPath']
    (base/'missing.json').write_text(json.dumps(missing))
    extra=json.loads(json.dumps(defaults));extra['strings']['unknownKey']='x'
    (base/'extra.json').write_text(json.dumps(extra))
    invalid=json.loads(json.dumps(defaults));invalid['version']=5;invalid['limits']['retries']=100
    sign('limit.json',invalid)
    invalid['limits']['retries']=2;invalid['strings']['webOrigin']='https://www.youtube.com@evil.example'
    sign('domain.json',invalid)
    invalid['strings']['webOrigin']='https://www.youtube.com';invalid['script']='eval(1)'
    sign('script.json',invalid)
    payload=base/'download.xex';payload.write_bytes(b'XEX2'+b'A'*(10*1024*1024-4))
    run(sys.executable,ROOT/'tools/sign-updates.py','--key',key,'manifest',payload,
        '--build','2','--version','0.3.1','--url','https://github.com/PedroHenrique0713/tube360/releases/download/v0.3.1/tube360.xex',
        '--notes-en','Fixture update.','--notes-pt','Atualização de teste.','--output',base/'app.json')
    run(sys.executable,ROOT/'tools/sign-updates.py','--key',key,'manifest',payload,
        '--build','3','--version','0.3.2','--url','https://github.com/revive360/tube360/releases/download/v0.3.2/tube360.xex',
        '--notes-en','Organization fixture.','--notes-pt','Teste da organização.','--output',base/'org.json')
    print(run(sys.argv[1],base,ROOT/'client/src/yt/rules-default.json').decode(),end='')
    if len(sys.argv)>2:
        print(run(sys.argv[2],base).decode(),end='')
    print('Signed update contracts passed (OpenSSL → C++, disposable private key).')
