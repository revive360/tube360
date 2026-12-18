"""Classificação das falhas da conta por tipo e rede que volta (core de produção). Uso: account_classify.py <pasta de trabalho> [raiz com client/build]"""
import subprocess
import sys
from pathlib import Path
SRC=Path(__file__).resolve().parents[2]
work=Path(sys.argv[1]).resolve();work.mkdir(parents=True,exist_ok=True)
B=(Path(sys.argv[2]).resolve() if len(sys.argv)>2 else SRC)/'client/build'
exe=work/'account_classify'
libs=[str(B/'yt/libtube360-yt.a'),str(B/'yt/libtube360-update-core.a'),str(B/'yt/libtube360-rules-key.a'),str(B/'yt/libtube360-boot.a')]
tls=sorted(str(p) for p in (B/'yt/tls/library').glob('*.a'))+sorted(str(p) for p in (B/'yt/curl/lib').glob('*.a'))
ff=Path.home()/'Documentos/VS/tube360/.work/ffmpeg-pc'
cmd=['c++','-std=c++20','-I'+str(SRC/'client/src'),'-I'+str(SRC/'client/third_party'),str(SRC/'tests/startup/account_classify.cpp'),'-Wl,--start-group',*libs,*tls,'-Wl,--end-group','-pthread','-lz','-o',str(exe)]
subprocess.run(cmd,check=True)
run=work/'run';subprocess.run(['rm','-rf',str(run)],check=True);run.mkdir()
out=subprocess.run([str(exe),str(run)],capture_output=True,text=True,timeout=60)
print(out.stdout.strip(),out.stderr.strip()[-400:])
assert out.returncode==0 and 'PASS account classify' in out.stdout,out.returncode
