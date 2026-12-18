"""Logs do app real, relatórios de travamento e persistência dos marcadores."""
import json
import os
from pathlib import Path
import re
import resource
import select
import shutil
import signal
import subprocess
import sys
import time
from PIL import Image
ROOT=Path(__file__).resolve().parents[2]
BUILD=ROOT/'client/build'
base=Path(sys.argv[1]).resolve();base.mkdir(parents=True,exist_ok=True)
resource.setrlimit(resource.RLIMIT_CORE,(0,0))
for name in ('normal','missing-fonts','embedded-fonts','video-fail','sdl-fail','long-path','stale-probe'):
    folder=base/name
    if name=='long-path':folder=folder/('USB external with spaces '+('x'*90))/('folder '+('y'*90))
    assets=folder/'assets';assets.mkdir(parents=True,exist_ok=True)
    for old in assets.glob('boot-*.log'):old.unlink()
    (assets/'settings.txt').write_text('lang=pt\nsound=tv\n')
    probe=assets/'.startup-write-test'
    if name=='stale-probe':probe.write_text('left by a previous run')
    if name not in ('missing-fonts','embedded-fonts'):
        for font in (ROOT/'client/assets').glob('inter-*.ttf'):shutil.copy(font,assets)
    (folder/'error.txt').write_text('network')
    shot=folder/'screen.ppm';shot.unlink(missing_ok=True)
    env={k:v for k,v in os.environ.items() if not k.startswith('XT_')}
    env.update(HOME=str(folder),XDG_CACHE_HOME=str(folder/'cache'),SDL_VIDEO_DRIVER='offscreen',SDL_AUDIO_DRIVER='dummy',XT_CAST_DISABLE='1',XT_ASSETS=str(assets),XT_YT_REPLAY=str(folder),XT_SHOT=str(shot),XT_SHOT_MS='1000',XT_KEYS='B' if name.endswith('fail') or name=='missing-fonts' else '')
    if name=='video-fail':env['XT_STARTUP_ERROR']='video'
    if name=='missing-fonts':env['XT_NO_EMBEDDED_FONTS']='1'  # sem a reserva embutida, o preflight de fontes ainda reprova
    if name=='sdl-fail':env['SDL_AUDIO_DRIVER']='tube360-missing'
    run=subprocess.run([str(BUILD/'tube360')],cwd=folder,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=15)
    (folder/'stdout.log').write_bytes(run.stdout)
    expected=0 if name in ('normal','long-path','embedded-fonts','stale-probe') else 1
    assert run.returncode==expected,(name,run.returncode,run.stdout[-1500:])
    text=(assets/'boot-app.log').read_text()
    assert 'begin entry' in text and 'info main' in text and 'info storage.paths' in text,text
    if name=='stale-probe':
        assert 'info storage.writable state=end ok=1 errno=0' in text and not probe.exists(),text
    if expected==0:
        stages=['settings','sdl.init','fonts.preflight','gpu.instance','gpu.device','gpu.swapchain','gpu.resources','gpu.white-texture','gpu.init','fonts.upload','fonts.atlas','icons','video.memory','audio.init','network.init','network.workers','phone.start','frame.fence','frame.acquire','frame.submit','frame.present','frame.complete','app.first-frame','app.exit']
        for stage in stages:
            end=text.find(f'end {stage} ')
            assert end>=0,(name,stage,text[-3000:])
            if stage!='app.exit':assert 0<=text.find(f'begin {stage} ')<end,(name,stage,'unordered checkpoints')
        assert text.count('begin frame.acquire ')==1,'steady-state frames should not write boot checkpoints'
        # O teste de gravação roda numa thread própria e não pode virar o último `begin` do relatório.
        assert 'info storage.writable state=begin;' in text and 'info storage.writable state=end ok=1 errno=0' in text,text
        assert 'begin storage.' not in text and 'end storage.' not in text,text
        for state in ('begin','end'):
            assert re.search(rf'\+\d+ms info fonts\.pack state={state};',text),text
        assert re.search(r'\+\d+ms end fonts.upload ',text),text
        reads=[line for line in text.splitlines() if 'fonts.read state=end ' in line]
        assert reads,text
        if name=='embedded-fonts':assert 'detect fonts.header file=inter-400.ttf valid=0 embedded=1' in text and 'error fonts.header' not in text and all('embedded=1' in line for line in reads),text
        assert 'desktop recorded responses; no TLS request made' in text,text
    else:
        assert 'error startup.fail' in text,text
        if name=='missing-fonts':assert 'begin gpu.init' not in text,text
        if name=='video-fail':assert 'end gpu.cleanup' in text,text
        if name=='sdl-fail':assert 'error sdl.init' in text and 'begin fonts.preflight' not in text,text
    assert shot.exists(),name
    with Image.open(shot) as im:im.save(folder/'screen.png')
    shot.unlink()
    print('PASS app boot',name,'rows',len(text.splitlines()),flush=True)

report=base/'report'
libraries=[]
for name in ('libtube360-update-core.a','libmbedcrypto.a'):
    matches=list(BUILD.rglob(name))
    assert len(matches)==1,(name,matches)
    libraries.append(str(matches[0]))
subprocess.run(['c++','-std=c++20','-I'+str(ROOT/'client/src'),'-I'+str(ROOT/'client/third_party'),
                str(ROOT/'tests/reddit/boot_report.cpp'),*libraries,'-o',str(report)],check=True)

def reported_checkpoint(folder, stage):
    document=json.loads(subprocess.check_output([str(report),str(folder)],timeout=5))
    error=document['error'].strip()
    assert error==f'startup.incomplete last checkpoint: {stage}',error
    return error

def expect_byte(fd, byte):
    assert select.select([fd],[],[],5)[0],f'timed out waiting for {byte!r}'
    assert os.read(fd,1)==byte,byte

# Mesmo logger C, sem a UI ou uma saída normal que pudesse esconder falta de flush.
exe=base/'stop'
subprocess.run(['cc','-std=c11','-D_POSIX_C_SOURCE=200809L','-I'+str(ROOT/'client/src'),str(ROOT/'tests/reddit/boot_stop.c'),str(ROOT/'client/src/boot_log.c'),str(ROOT/'client/src/boot_early.c'),str(ROOT/'client/src/video_policy.c'),str(ROOT/'client/src/board_sim.c'),'-pthread','-Wl,--wrap=fsync','-Wl,--wrap=clock_gettime','-o',str(exe)],check=True)
for mode in ('exit','kill','abort','hang','error','display','batch'):
    folder=base/('abrupt-'+mode);folder.mkdir(exist_ok=True)
    log=folder/'boot-app.log';log.unlink(missing_ok=True)
    (folder/'session.txt').unlink(missing_ok=True)
    marker={'error':'error fixture.stop','display':'detect display.fixture-stop'}.get(mode,'begin gpu.fixture-stop')
    with subprocess.Popen([str(exe),str(folder),mode],stdout=subprocess.PIPE) as proc:
        try:
            if mode=='batch':
                assert proc.wait(timeout=5)==0
                assert 'last ordinary line' in log.read_text()
                print('PASS 200 ordinary lines batched, sync at 250 ms and on close',flush=True)
            elif mode in ('kill','abort','hang'):
                expect_byte(proc.stdout.fileno(),b'R')
                if mode=='hang':
                    expect_byte(proc.stdout.fileno(),b'S')
                    assert proc.poll() is None
                    assert 'begin network.init ' in log.read_text()
                    assert reported_checkpoint(folder,'network.init')
                if mode!='abort':
                    proc.kill()
                assert proc.wait(timeout=5)==-(signal.SIGABRT if mode=='abort' else signal.SIGKILL)
                text=log.read_text()
                assert 'begin network.init ' in text and 'end network.init ' not in text,text
                print(f'PASS ordinary begin after {mode}: {reported_checkpoint(folder,"network.init")}'
                      + (' (fsync completed while stalled)' if mode=='hang' else ''),flush=True)
            else:
                assert proc.wait(timeout=5)==23
                assert marker in log.read_text() and 'end gpu.fixture-stop' not in log.read_text()
                print('PASS durable marker survives',mode,'without normal close',flush=True)
        finally:
            if proc.poll() is None:proc.kill();proc.wait(timeout=5)

preload=base/'gpu-hang.so'
subprocess.run(['cc','-shared','-fPIC',str(ROOT/'tests/reddit/boot_gpu_hang.c'),'-pthread','-ldl','-o',str(preload)],check=True)
folder=base/'gpu-hang'
assets=folder/'assets'
if folder.exists():shutil.rmtree(folder)
shutil.copytree(base/'normal/assets',assets,ignore=shutil.ignore_patterns('*.log','session.txt'))
env={k:v for k,v in os.environ.items() if not k.startswith('XT_')}
env.update(HOME=str(folder),XDG_CACHE_HOME=str(folder/'cache'),SDL_VIDEO_DRIVER='offscreen',SDL_AUDIO_DRIVER='dummy',
           XT_CAST_DISABLE='1',XT_ASSETS=str(assets),XT_YT_REPLAY=str(folder),LD_PRELOAD=str(preload))
ready,notify=os.pipe()
try:
    env['BOOT_TEST_READY_FD']=str(notify)
    with (folder/'stdout.log').open('wb') as out, subprocess.Popen([str(BUILD/'tube360')],cwd=folder,env=env,
             stdout=out,stderr=subprocess.STDOUT,pass_fds=(notify,)) as proc:
        try:
            expect_byte(ready,b'R')
            assert proc.poll() is None
            text=(assets/'boot-app.log').read_text()
            gpu=text.index('begin gpu.instance ')
            ttf=next(line for line in text[gpu:].splitlines()
                     if 'fonts.read ' in line and 'file=inter-600.ttf' in line)
            assert 'end gpu.instance ' not in text and 'state=end' not in ttf,text
            print(f'PASS GPU stalled with a later TTF read: {reported_checkpoint(assets,"gpu.instance")}',flush=True)
        finally:
            if proc.poll() is None:proc.kill();proc.wait(timeout=5)
finally:
    os.close(ready)
    os.close(notify)

storage_preload=base/'storage-hang.so'
subprocess.run(['cc','-shared','-fPIC',str(ROOT/'tests/reddit/boot_storage_hang.c'),'-pthread','-ldl','-o',str(storage_preload)],check=True)
for mode,last in (('late','state=end ok=1 errno=0'),('enospc','state=failed ok=0 errno=28')):
    folder=base/f'storage-{mode}'
    assets=folder/'assets'
    if folder.exists():shutil.rmtree(folder)
    shutil.copytree(base/'normal/assets',assets,ignore=shutil.ignore_patterns('*.log','session.txt'))
    env={k:v for k,v in os.environ.items() if not k.startswith('XT_')}
    env.update(HOME=str(folder),XDG_CACHE_HOME=str(folder/'cache'),SDL_VIDEO_DRIVER='offscreen',SDL_AUDIO_DRIVER='dummy',
               XT_CAST_DISABLE='1',XT_ASSETS=str(assets),XT_YT_REPLAY=str(folder),LD_PRELOAD=str(storage_preload),BOOT_TEST_STORAGE=mode)
    ready,notify=os.pipe()
    try:
        env['BOOT_TEST_READY_FD']=str(notify)
        with (folder/'stdout.log').open('wb') as out, subprocess.Popen([str(BUILD/'tube360')],cwd=folder,env=env,
                 stdout=out,stderr=subprocess.STDOUT,pass_fds=(notify,)) as proc:
            try:
                expect_byte(ready,b'R')
                log=assets/'boot-app.log'
                for _ in range(100):
                    if f'storage.writable {last}' in log.read_text():break
                    time.sleep(0.05)
                assert proc.poll() is None
                text=log.read_text()
                gpu=text.index('begin gpu.instance ')
                assert f'info storage.writable {last}' in text[gpu:] and 'end gpu.instance ' not in text,text
                print(f'PASS storage probe ({mode}) finished after the GPU stalled: {reported_checkpoint(assets,"gpu.instance")}',flush=True)
            finally:
                if proc.poll() is None:proc.kill();proc.wait(timeout=5)
    finally:
        os.close(ready)
        os.close(notify)
