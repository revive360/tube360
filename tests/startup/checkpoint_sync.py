"""Política de fsync do boot_log: begin de display/GPU durável só no primeiro de cada passo, end e repetição fora. Usa o logger C real."""
import subprocess
import sys
import tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
work=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else Path(tempfile.mkdtemp())
work.mkdir(parents=True,exist_ok=True)
exe=work/'checkpoint_sync'
subprocess.run(['cc','-std=c11','-D_POSIX_C_SOURCE=200809L','-I'+str(ROOT/'client/src'),str(ROOT/'tests/startup/checkpoint_sync.c'),str(ROOT/'client/src/boot_log.c'),str(ROOT/'client/src/boot_early.c'),
                str(ROOT/'client/src/video_policy.c'),str(ROOT/'client/src/board_sim.c'),'-pthread','-Wl,--wrap=fsync','-Wl,--wrap=clock_gettime','-o',str(exe)],check=True)
folder=work/'run';folder.mkdir(exist_ok=True)
for old in folder.glob('*'):old.unlink()
out=subprocess.run([str(exe),str(folder)],check=True,capture_output=True,text=True).stdout
assert 'PASS checkpoint policy' in out,out
print(out.strip())
