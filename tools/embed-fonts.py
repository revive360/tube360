#!/usr/bin/env python3
"""Gera um .c com as fontes (byte a byte, sem alterar) e tube360_embedded_font(nome): a reserva usada quando o TTF não está ao lado do xex.

Uso: embed-fonts.py saida.c fonte.ttf [fonte.ttf ...]"""
from pathlib import Path
import sys

out, fonts = Path(sys.argv[1]), [Path(p) for p in sys.argv[2:]]
if not fonts:
    raise SystemExit('no fonts given')
lines = ['// Gerado por tools/embed-fonts.py a partir de client/assets/*.ttf (SIL OFL 1.1, cópias sem alteração; licenças em client/assets/OFL-*.txt).',
         '#include <stddef.h>', '#include <string.h>', '']
table = []
for index, path in enumerate(sorted(fonts, key=lambda p: p.name)):
    data = path.read_bytes()
    if len(data) < 12 or data[:4] not in (b'\x00\x01\x00\x00', b'OTTO'):
        raise SystemExit(f'{path}: not a TrueType/OpenType file')
    lines.append(f'static const unsigned char font_{index}[] = {{')
    for start in range(0, len(data), 24):
        lines.append(','.join(str(b) for b in data[start:start + 24]) + ',')
    lines.append('};')
    table.append((path.name, index))
lines += ['', 'typedef struct { const char* name; const unsigned char* data; size_t size; } EmbeddedFont;', 'static const EmbeddedFont fonts[] = {']
lines += [f'    {{"{name}", font_{index}, sizeof font_{index}}},' for name, index in table]
lines += ['};', '',
          'const unsigned char* tube360_embedded_font(const char* name, size_t* size) {',
          '    for (size_t i = 0; i < sizeof fonts / sizeof fonts[0]; ++i)',
          '        if (!strcmp(fonts[i].name, name)) { *size = fonts[i].size; return fonts[i].data; }',
          '    return NULL;', '}', '']
out.write_text('\n'.join(lines))
