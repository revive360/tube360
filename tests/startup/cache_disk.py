"""Cache em disco (disk_cache.hpp) com disco cheio simulado e teto de miniaturas. Uso: cache_disk.py <pasta de trabalho>"""
import subprocess
import sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
work=Path(sys.argv[1]).resolve();work.mkdir(parents=True,exist_ok=True)
exe=work/'cache_disk';run=work/'run'
subprocess.run(['rm','-rf',str(run)],check=True);run.mkdir()
objs=[]
for name in ('boot_log','boot_early','video_policy','board_sim'):
    o=work/(name+'.o');objs.append(str(o))
    subprocess.run(['cc','-std=c11','-D_POSIX_C_SOURCE=200809L','-c','-I'+str(ROOT/'client/src'),str(ROOT/'client/src'/(name+'.c')),'-o',str(o)],check=True)
flags=subprocess.check_output(['pkg-config','--cflags','--libs','sdl3'],text=True).split()
subprocess.run(['c++','-std=c++20','-I'+str(ROOT/'client/src'),str(ROOT/'tests/startup/cache_disk.cpp'),*objs,*flags,'-pthread','-Wl,--wrap=write','-o',str(exe)],check=True)
out=subprocess.run([str(exe),str(run)],capture_output=True,text=True,timeout=120)
print(out.stdout.strip(),out.stderr.strip()[-500:])
assert out.returncode==0 and 'PASS cache disk' in out.stdout,out.returncode
