#!/usr/bin/env python3
"""Gera um .c com os .asset do Aurora comprimidos (zlib) e tube360_aurora_art(nome, &comprimido, &tamanho, &fnv1a): a arte que o app grava no Aurora.

A atualização automática só troca o tube360.xex, então a arte viaja dentro dele (src/aurora_art.hpp, docs/AURORA-ART.md).
O DXT5 de uma arte chapada comprime ~14x: 1,7 MB de .asset viram ~120 KB no xex.

Uso: embed-aurora-art.py saida.c arquivo.asset [arquivo.asset ...]"""
from pathlib import Path
import sys
import zlib

out, assets = Path(sys.argv[1]), [Path(p) for p in sys.argv[2:]]
if not assets:
    raise SystemExit('no assets given')
lines = ['// Gerado por tools/embed-aurora-art.py a partir de art/aurora/*.asset (arte do Tube360, MIT).',
         '#include <stddef.h>', '#include <string.h>', '']
table = []
for index, path in enumerate(sorted(assets, key=lambda p: p.name)):
    data = path.read_bytes()
    if len(data) < 2048 or data[:4] != b'RXEA':
        raise SystemExit(f'{path}: not an Aurora RXEA asset')
    packed = zlib.compress(data, 9)
    if zlib.decompress(packed) != data:
        raise SystemExit(f'{path}: compression did not round-trip')
    lines.append(f'static const unsigned char art_{index}[] = {{')
    for start in range(0, len(packed), 24):
        lines.append(','.join(str(b) for b in packed[start:start + 24]) + ',')
    lines.append('};')
    fnv = 2166136261
    for byte in data:
        fnv = (fnv ^ byte) * 16777619 & 0xFFFFFFFF
    table.append((path.name, index, len(data), fnv))
lines += ['', 'typedef struct { const char* name; const unsigned char* packed; size_t packed_size; size_t size; unsigned hash; } AuroraArt;',
          'static const AuroraArt art[] = {']
lines += [f'    {{"{name}", art_{index}, sizeof art_{index}, {size}, {fnv}u}},' for name, index, size, fnv in table]
lines += ['};', '',
          'const unsigned char* tube360_aurora_art(const char* name, size_t* packed_size, size_t* size, unsigned* hash) {',
          '    for (size_t i = 0; i < sizeof art / sizeof art[0]; ++i)',
          '        if (!strcmp(art[i].name, name)) { *packed_size = art[i].packed_size; *size = art[i].size; *hash = art[i].hash; return art[i].packed; }',
          '    return NULL;', '}', '']
out.write_text('\n'.join(lines))
