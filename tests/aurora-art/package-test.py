#!/usr/bin/env python3
"""Pacote do Xbox e a arte do Aurora, sem precisar de um build do console: o empacotador lê da pasta certa, nenhum membro cai nos
filtros de caminho do usuário/IP privado, e o START-HERE explica a arte e o desligador. O pacote de verdade é conferido por
tests/update/package-test.py (precisa do build do Xbox, não roda aqui)."""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / 'tools/package-xbox.py').read_text()
failures = []


def expect(ok, what):
    print(('ok     ' if ok else 'FALHOU ') + what)
    if not ok:
        failures.append(what)


home = re.search(r'HOME_PREFIX = re\.compile\(rb"(.+)"\)', source)
private = re.search(r'PRIVATE_IP = re\.compile\(rb"(.+)"\)', source)
home_re, private_re = re.compile(home[1].encode()), re.compile(private[1].encode())
names = ['GC58545542.asset', 'BK58545542.asset', 'GL58545542.asset', 'README.txt']
for name in names:
    data = (ROOT / 'art/aurora' / name).read_bytes()
    expect(not home_re.search(data) and not private_re.search(data), f'art/aurora/{name} passa nos filtros de /home/<usuario>/ e 192.168.x.x do empacotador')
    expect(f'"{name}"' in source, f'package-xbox.py empacota {name}')
expect('files["aurora-art/" + name] = read_file(ROOT / "art/aurora" / name)' in source, 'o empacotador le de art/aurora e grava em aurora-art/')
start = source[source.index('files["START-HERE.txt"]'):source.index('if args.test_package:\n        files["TEST-ONLY')]
expect(start.count('no-aurora-art.txt') == 2 and start.count('aurora-art/README.txt') == 2, 'START-HERE em ingles e portugues cita aurora-art/README.txt e no-aurora-art.txt')
expect(not home_re.search(start.encode()), 'o START-HERE nao tem caminho de usuario')
readme = (ROOT / 'art/aurora/README.txt').read_text()
expect('no-aurora-art.txt' in readme and '2048' in readme and 'EN:' in readme and 'PT:' in readme, 'o README da pasta explica o que faz, o desligador e vem nos dois idiomas')
expect(all(not any(ord(c) > 127 for c in line) for line in readme.splitlines()), 'o README e ASCII puro (abre em qualquer leitor do console)')
print(f'{len(failures)} falhas' if failures else 'OK')
sys.exit(1 if failures else 0)
