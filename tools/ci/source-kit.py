#!/usr/bin/env python3
"""Collect corresponding sources and replayable link inputs from this CI build."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import tarfile
import tempfile

ROOT = Path(__file__).resolve().parents[2]


# Entradas do link que são código do projeto (fora o fribidi, LGPL, que o usuário precisa poder trocar): objetos do próprio build e
# as bibliotecas libtube360-*. Elas viram UM objeto sem símbolos internos (veja combine_app); o núcleo nunca sai como fonte nem como API.
LGPL_ARCHIVES = ('libtube360-text.a',)


def is_app_input(path):
    if path.suffix in ('.o', '.obj'):
        return True
    return path.name.startswith('libtube360-') and path.name not in LGPL_ARCHIVES


def collect_link(command, build, kit, app=None):
    """Copia as entradas do link para o kit. `app` (lista) recebe as entradas do projeto."""
    args = shlex.split(command)
    result = [Path(args[0]).name]
    output = False
    for arg in args[1:]:
        if output:
            result.append(Path(arg).name + '.elf')
            output = False
            continue
        if arg == '-o':
            output = True
        path = (build / arg).resolve()
        if not arg.startswith('-') and path.is_file():
            folder = 'ffmpeg-lib' if path.name in ('libavformat.a', 'libavcodec.a', 'libswresample.a', 'libavutil.a') else 'inputs'
            name = path.name if folder == 'ffmpeg-lib' else hashlib.sha256(str(path).encode()).hexdigest()[:16] + '-' + path.name
            relative = Path(folder) / name
            (kit / folder).mkdir(exist_ok=True)
            shutil.copy2(path, kit / relative)
            result.append(relative.as_posix())
            if app is not None and is_app_input(path):
                app.append(relative.as_posix())
        else:
            if arg.startswith('/'):
                raise ValueError('Uncollected absolute linker input: ' + arg)
            result.append(arg)
    if output:
        raise ValueError('Link command is missing its output')
    return result


def toolchain(name):
    return str(Path(os.environ['XSDK_TOOLCHAIN']) / 'bin' / ('powerpc-xsdk-elf-' + name))


def undefined_symbols(path):
    names = set()
    for line in subprocess.run([toolchain('nm'), '--undefined-only', str(path)], check=True, stdout=subprocess.PIPE, text=True).stdout.splitlines():
        parts = line.split()
        if len(parts) == 2 and parts[0] == 'U':
            names.add(parts[1])
    return names


def forced_symbols(command):
    """Símbolos que o próprio comando de link exige: -u, --undefined, --wrap (e o __real_), -e."""
    names = {'main'}
    items = [x for arg in command[1:] for x in (arg.split(',') if arg.startswith('-Wl,') else [arg])]
    for i, arg in enumerate(items):
        value = items[i + 1] if i + 1 < len(items) else ''
        if arg in ('-u', '--undefined', '-e', '--entry'):
            names.add(value)
        for flag in ('--undefined=', '--entry=', '-u'):
            if arg.startswith(flag) and len(arg) > len(flag) and not arg.startswith('-un'):
                names.add(arg[len(flag):])
        if arg.startswith('--wrap='):
            wrapped = arg[len('--wrap='):]
            names.update({wrapped, '__wrap_' + wrapped, '__real_' + wrapped})
        if arg == '--wrap':
            names.update({value, '__wrap_' + value, '__real_' + value})
    return names


def combine_app(command, app, kit, target):
    """Junta o código do projeto num único objeto (ld -r) que só exporta o que o resto do link usa (FFmpeg, fribidi, xsdk, SDL, os
    --wrap), sem informação de depuração: o kit permite religar com outra FFmpeg/fribidi, mas não é uma API do núcleo."""
    app = list(dict.fromkeys(app))
    others = sorted({a for a in command[1:] if a.endswith(('.a', '.o', '.obj')) and a not in app and (kit / a).is_file()})
    needed = set(forced_symbols(command))
    for other in others:
        needed |= undefined_symbols(kit / other)
    # Bibliotecas do sistema (-lc, -lstdc++...) também pedem símbolos ao projeto (newlib chama times, por exemplo).
    for lib in sorted({a for a in command if a.startswith('-l')}):
        found = Path(subprocess.run([toolchain('gcc'), '-print-file-name=lib' + lib[2:] + '.a'], check=True, stdout=subprocess.PIPE, text=True).stdout.strip())
        if found.is_absolute() and found.is_file():
            needed |= undefined_symbols(found)
    combined = f'app-{target}.o'
    subprocess.run([toolchain('ld'), '-r', '-o', combined, *[x for x in app if x.endswith(('.o', '.obj'))],
                    '--start-group', *[x for x in app if x.endswith('.a')], '--end-group'], cwd=kit, check=True)
    defined = subprocess.run([toolchain('nm'), '--extern-only', '--defined-only', combined], cwd=kit, check=True,
                             stdout=subprocess.PIPE, text=True).stdout.split('\n')
    exported = {line.split()[-1] for line in defined if len(line.split()) == 3} & needed
    (kit / 'keep.txt').write_text(''.join(name + '\n' for name in sorted(exported)))
    subprocess.run([toolchain('objcopy'), '--keep-global-symbols=keep.txt', '--strip-unneeded', '--strip-debug', combined], cwd=kit, check=True)
    (kit / 'keep.txt').unlink()
    # Os símbolos que viraram locais ainda carregam o nome (as relocações apontam para eles): troca por nomes anônimos.
    local = subprocess.run([toolchain('nm'), combined], cwd=kit, check=True, stdout=subprocess.PIPE, text=True).stdout.split('\n')
    names = sorted({line.split(None, 2)[2] for line in local if len(line.split(None, 2)) == 3 and line.split(None, 2)[1].islower()
                    and line.split(None, 2)[2] != 'GCC_except_table'})
    (kit / 'rename.txt').write_text(''.join(f'{name} s{i}\n' for i, name in enumerate(names)))
    subprocess.run([toolchain('objcopy'), '--redefine-syms=rename.txt', combined], cwd=kit, check=True)
    (kit / 'rename.txt').unlink()
    # -ffunction-sections deixa o nome da função no nome da seção (.text._ZN2yt...): volta tudo para o nome base. Ficam de fora as seções
    # com significado no nome (unlikely/startup/..., .init_array.NNNNN, strings e constantes mescláveis).
    base = re.compile(r'^(\.rela?)?(\.(?:text|data|rodata|bss|sdata|sbss|sdata2|sbss2|eh_frame|gcc_except_table|data\.rel\.ro|data\.rel\.ro\.local|tdata|tbss))\.(.+)$')
    special = re.compile(r'^(unlikely|startup|hot|exit|cold|[0-9]+|str[0-9].*|cst[0-9]+)$')
    renames = {}
    for line in subprocess.run([toolchain('objdump'), '-h', combined], cwd=kit, check=True, stdout=subprocess.PIPE, text=True).stdout.split('\n'):
        parts = line.split()
        if len(parts) >= 7 and parts[0].isdigit():
            found = base.match(parts[1])
            if found and not special.match(found.group(3)) and not found.group(3).startswith('rel.ro'):
                renames[parts[1]] = (found.group(1) or '') + found.group(2)
    (kit / 'sections.txt').write_text(''.join(f'--rename-section\n{old}={new}\n' for old, new in sorted(renames.items())))
    subprocess.run([toolchain('objcopy'), '@sections.txt', combined], cwd=kit, check=True)
    (kit / 'sections.txt').unlink()
    replaced, rebuilt = False, []
    for arg in command:
        if arg in app:
            if not replaced:
                rebuilt.append(combined)
                replaced = True
            continue
        rebuilt.append(arg)
    for x in app:
        (kit / x).unlink(missing_ok=True)
    return rebuilt, len(exported)


def sections(path):
    """Seções alocadas (nome, tamanho) do ELF: o relink a partir do app-*.o reordena e realinha um pouco, então a prova é estrutural."""
    text = subprocess.run([toolchain('objdump'), '-h', str(path)], check=True, stdout=subprocess.PIPE, text=True).stdout.split('\n')
    result = {}
    for line in text:
        parts = line.split()
        if len(parts) >= 7 and parts[0].isdigit():
            result[parts[1]] = int(parts[2], 16)
    return result


def same_program(relinked, original):
    a, b = sections(relinked), sections(original)
    return set(a) == set(b) and all(abs(a[n] - b[n]) <= max(0x400, b[n] // 100) for n in b)


def make_kit(build, kit):
    commands, exported = {}, {}
    for target in ('tube360', 'tube360-launcher'):
        app = []
        command = collect_link((build / f'CMakeFiles/{target}.dir/link.txt').read_text(), build, kit, app)
        commands[target], exported[target] = combine_app(command, app, kit, target)
    (kit / 'commands.json').write_text(json.dumps(commands, indent=2) + '\n')
    shutil.copy2(ROOT / 'tools/ci/relink.py', kit)
    (kit / 'README.txt').write_text('Use the exact attested devkit image recorded in CI-BUILD.json.\nXSDK_TOOLCHAIN=<prefix> python3 relink.py\nReplace ffmpeg-lib/*.a (FFmpeg) or inputs/*libtube360-text.a (fribidi) to relink with your modified library.\nThe project code is one relocatable object per program (app-*.o); its private core is not distributed as source and exports only the symbols the libraries need.\nThe rules key library is merged into app-*.o exactly as in the published XEX (it is already in the binary users run).\nrelink.py writes tube360.elf and tube360-launcher.elf; convert them with the xsdk elf2xex tool as the build does.\n')
    subprocess.run(['python3', str(kit / 'relink.py')], cwd=kit, check=True)
    return exported


def source_filter(info):
    if any(part in ('.git', 'build', 'build-xsdk', '__pycache__') for part in Path(info.name).parts):
        return None
    return info


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('output', type=Path)
    a = p.parse_args()
    a.output.mkdir(parents=True, exist_ok=True)
    subprocess.run(['git', 'archive', '--format=tar.gz', '-o', str(a.output.resolve() / 'tube360-source.tar.gz'), 'HEAD'], cwd=ROOT, check=True)
    build = ROOT / 'client/build-x360'
    # O kit religa o programa publicado: mesmos objetos (a biblioteca da chave vai fundida no app-*.o, como no XEX), seções e tamanhos
    # dentro de 1% do build. Os ELF religados não entram no pacote.
    with tempfile.TemporaryDirectory() as folder:
        kit = Path(folder)
        exported = make_kit(build, kit)
        for target in exported:
            if not same_program(kit / (target + '.elf'), build / target):
                raise ValueError('Relinked program does not match the build layout: ' + target)
            (kit / (target + '.elf')).unlink()
        print('kit exports', exported)
        with tarfile.open(a.output / 'tube360-relink.tar.gz', 'w:gz') as archive:
            archive.add(kit, arcname='relink')
    with tarfile.open(a.output / 'tube360-dependencies-source.tar.gz', 'w:gz') as archive:
        for name in ('xsdk', 'vulkan4xenon'):
            archive.add(ROOT / '.work/native-display' / name, arcname=name, filter=source_filter)
        sdl = Path(os.environ['SDL3_XENON_DIR']).parent
        archive.add(sdl, arcname='SDL-xenon', filter=source_filter)
        for pattern in ('ffmpeg-*.tar.xz', 'mbedtls-*.tar.bz2', 'curl-xenon.tar.gz'):
            matches = list((ROOT / '.work/src').glob(pattern))
            if not matches:
                if pattern.startswith('ffmpeg'):
                    matches = list(Path('/opt/devkit/.deps/tube360/.work/src').glob(pattern))
                if not matches:
                    raise ValueError('Missing corresponding source: ' + pattern)
            for source in matches:
                archive.add(source, arcname=source.name)


if __name__ == '__main__':
    main()
