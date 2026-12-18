#!/usr/bin/env python3
"""Ferramentas da capa do Aurora: o cabeçalho .asset é o dos arquivos que o console do Pedro aceitou, `check` pega arte estragada,
`build` é determinístico e o embutidor recusa o que não é .asset. Uso: tests/aurora-art/tools-test.py (pasta temporária pelo TMPDIR)."""
from pathlib import Path
import importlib.util
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / 'art/aurora'
spec = importlib.util.spec_from_file_location('aurora_art', ROOT / 'tools/aurora-art.py')
tool = importlib.util.module_from_spec(spec)
spec.loader.exec_module(tool)

failures = []


def expect(ok, what):
    print(('ok     ' if ok else 'FALHOU ') + what)
    if not ok:
        failures.append(what)


def fails(function, *args):
    try:
        function(*args)
    except (AssertionError, SystemExit):
        return True
    return False


def quiet(function, *args):
    import contextlib, io
    with contextlib.redirect_stdout(io.StringIO()):
        return function(*args)


# 1. o cabeçalho gerado é byte a byte o dos .asset que o Aurora baixou e o console aceitou (tamanhos idem)
for kind, size in {'GC': 657408, 'BK': 985088, 'GL': 83968}.items():
    data = (ART / f'{kind}58545542.asset').read_bytes()
    expect(len(data) == size and data[:2048] == tool.header(kind) and data[:4] == b'RXEA', f'{kind}58545542.asset: {size} bytes, cabecalho igual ao do formato')
expect(all(len((ART / f'{k}58545542.asset').read_bytes()) != 2048 for k in tool.KINDS), 'nenhuma arte tem 2048 bytes (seria trocada de novo a cada execucao)')

# 1b. o que vai para dentro do xex (zlib) não cai nos filtros do empacotador, que troca /home/<usuario>/ e recusa 192.168.x.x no ELF
import re, zlib
for kind in tool.KINDS:
    packed = zlib.compress((ART / f'{kind}58545542.asset').read_bytes(), 9)
    expect(not re.search(rb'/home/[A-Za-z0-9_.-]+/', packed) and not re.search(rb'\b192\.168\.[0-9]{1,3}\.[0-9]{1,3}\b', packed), f'{kind}: a arte comprimida nao casa com os filtros de caminho do empacotador')
# 1c. icone64.png é o icone.png reduzido com o Lanczos do Pillow (a receita do docs/AURORA-ART.md)
from PIL import Image, ImageChops
derived = Image.open(ART / 'icone.png').convert('RGBA').resize((64, 64), Image.LANCZOS).convert('RGB')
expect(ImageChops.difference(derived, Image.open(ART / 'icone64.png').convert('RGB')).getbbox() is None, 'icone64.png == icone.png reduzido com Image.LANCZOS')

# 2. check passa na arte commitada e cai quando ela é estragada de cada jeito
expect(quiet(tool.check, ART) is None, 'check passa na arte commitada')
with tempfile.TemporaryDirectory(prefix='aurora-tools-') as tmp:
    def copy(name):
        folder = Path(tmp) / name
        shutil.copytree(ART, folder)
        return folder

    folder = copy('cabecalho')
    data = bytearray((folder / 'GC58545542.asset').read_bytes()); data[0x2C] ^= 0x01
    (folder / 'GC58545542.asset').write_bytes(data)
    expect(fails(quiet, tool.check, folder), 'check cai com um byte do cabecalho trocado')

    folder = copy('cortada')
    data = (folder / 'BK58545542.asset').read_bytes()
    (folder / 'BK58545542.asset').write_bytes(data[:-1])
    expect(fails(quiet, tool.check, folder), 'check cai com a textura cortada em 1 byte')

    folder = copy('apagada')
    data = bytearray((folder / 'GC58545542.asset').read_bytes()); data[2048:] = bytes(len(data) - 2048)
    (folder / 'GC58545542.asset').write_bytes(data)
    expect(fails(quiet, tool.check, folder), 'check cai com a textura zerada')

    folder = copy('sem-troca')
    data = bytearray((folder / 'BK58545542.asset').read_bytes())
    body = tool.swap16(bytes(data[2048:]))  # esquecer a troca 8in16 é o erro clássico: a imagem sai embaralhada
    (folder / 'BK58545542.asset').write_bytes(bytes(data[:2048]) + body)
    expect(fails(quiet, tool.check, folder), 'check cai sem a troca de bytes 8in16')

    folder = copy('png-trocado')
    from PIL import Image
    Image.new('RGBA', (900, 600), (200, 30, 30, 255)).save(folder / 'gc.png')
    expect(fails(quiet, tool.check, folder), 'check cai quando o PNG nao e a arte do .asset')

    folder = copy('png-tamanho')
    Image.new('RGBA', (901, 600), (0, 0, 0, 255)).save(folder / 'gc.png')
    expect(fails(quiet, tool.check, folder), 'check cai com PNG de outro tamanho')

    # 3. build: sai do PNG, é determinístico e passa no check (precisa do ImageMagick)
    if shutil.which('magick'):
        first, second = copy('build1'), copy('build2')
        for folder in (first, second):
            for kind in tool.KINDS:
                (folder / f'{kind}58545542.asset').unlink()
            quiet(tool.build, folder)
        for kind in tool.KINDS:
            name = f'{kind}58545542.asset'
            expect((first / name).read_bytes() == (second / name).read_bytes(), f'build de {name} e deterministico (duas execucoes iguais)')
        expect(quiet(tool.check, first) is None, 'o que o build gera passa no check')
        expect(all((first / f'{k}58545542.asset').read_bytes()[:2048] == tool.header(k) for k in tool.KINDS), 'o build usa o cabecalho do formato')
    else:
        print('PULOU  build (sem ImageMagick)')

    # 4. embutidor: gera o .c da arte commitada e recusa o que não é .asset
    out = Path(tmp) / 'embedded.c'
    done = subprocess.run([sys.executable, str(ROOT / 'tools/embed-aurora-art.py'), str(out), *sorted(map(str, ART.glob('*.asset')))], capture_output=True, text=True)
    expect(done.returncode == 0 and 'tube360_aurora_art' in out.read_text(), 'embed gera o .c da arte commitada')
    junk = Path(tmp) / 'GC58545542.asset'
    junk.write_bytes(b'NOPE' + bytes(5000))
    done = subprocess.run([sys.executable, str(ROOT / 'tools/embed-aurora-art.py'), str(Path(tmp) / 'junk.c'), str(junk)], capture_output=True, text=True)
    expect(done.returncode != 0 and not (Path(tmp) / 'junk.c').exists(), 'embed recusa arquivo que nao e RXEA')

print(f'{len(failures)} falhas' if failures else 'OK')
sys.exit(1 if failures else 0)
