#!/usr/bin/env python3
"""Gera e confere os .asset (RXEA) que o Aurora mostra para o Tube360: capa (GC), fundo (BK) e ícone + faixa (GL).

  aurora-art.py build [PASTA]   PNG -> .asset; precisa do ImageMagick (`magick`), só aqui: o build do app não usa
  aurora-art.py check [PASTA]   confere tamanho, cabeçalho e o conteúdo contra os PNG, só com Python + Pillow

PASTA é art/aurora por padrão. Formato (medido nos .asset que o Aurora baixa e que o console do Pedro aceitou):
cabeçalho de 2048 bytes, 25 entradas de 0x40, depois as texturas DXT5 lineares com troca de bytes 8in16.
Só as quatro dimensões abaixo foram vistas no console; outra exige medir um .asset do Aurora antes."""
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
from PIL import Image

TITLE = '58545542'
HEADER = 2048
# arquivo -> (ponteiro da entrada 0 no .asset de origem, {entrada: (PNG, largura, altura)})
KINDS = {
    'GC': (0x4156B664, {2: ('gc.png', 900, 600)}),
    'BK': (0x4172F404, {4: ('bk.png', 1280, 720)}),
    'GL': (0x415C7CE4, {0: ('icone64.png', 64, 64), 1: ('banner.png', 420, 95)}),
}
PIXEL_TOLERANCE = 6.0  # erro médio absoluto por canal (0-255) que o DXT5 de um degradê pode ter


def align(value, step=128):
    return (value + step - 1) // step * step


def layout(kind):
    """{entrada: (deslocamento, tamanho, pitch, linhas, largura, altura, png)} e o total de bytes de textura."""
    slots, total = {}, 0
    for index, (png, width, height) in sorted(KINDS[kind][1].items()):
        pitch, rows = align(width), align(height)
        slots[index] = (total, pitch * rows, pitch, rows, width, height, png)
        total += pitch * rows
    return slots, total


def header(kind):
    base = KINDS[kind][0]
    slots, total = layout(kind)
    data = bytearray(HEADER)
    struct.pack_into('>4sIII', data, 0, b'RXEA', 1, total, sum(1 << i for i in slots))
    for index in range(25):
        entry = 0x14 + index * 0x40
        offset, size = (slots[index][0], slots[index][1]) if index in slots else (0, 0)
        struct.pack_into('>III', data, entry, offset, size, base + index * 0x40)
        if index in slots:
            _, _, pitch, _, width, height, _ = slots[index]
            struct.pack_into('>IIIIIIIIIIII', data, entry + 0x0C, 3, 1, 0, 0, 0, 0xFFFF0000, 0xFFFF0000,
                             pitch // 32 << 22 | 2, 0x54, (height - 1) << 13 | (width - 1), 0x0D10, 0)
            struct.pack_into('>I', data, entry + 0x3C, 0x0A00)
    return bytes(data)


def swap16(data):
    swapped = bytearray(data)
    swapped[0::2], swapped[1::2] = data[1::2], data[0::2]
    return bytes(swapped)


def dxt5(image, pitch, rows):
    canvas = Image.new('RGBA', (pitch, rows), (0, 0, 0, 255))
    canvas.paste(image.convert('RGBA'), (0, 0))
    magick = shutil.which('magick')
    if not magick:
        raise SystemExit('build precisa do ImageMagick (magick); check não precisa')
    with tempfile.TemporaryDirectory(prefix='aurora-art-') as folder:
        png, dds = Path(folder) / 'a.png', Path(folder) / 'a.dds'
        canvas.save(png)
        # cluster-fit: menos bloco e faixa no DXT5
        # uma thread só: com várias, o ImageMagick já trocou 1 byte entre duas execuções do mesmo PNG
        subprocess.run([magick, '-limit', 'thread', '1', str(png), '-define', 'dds:compression=dxt5', '-define', 'dds:cluster-fit=true',
                        '-define', 'dds:mipmaps=0', 'DXT5:' + str(dds)], check=True)
        raw = dds.read_bytes()[128:]
    if len(raw) != pitch * rows:
        raise SystemExit(f'DXT5 com {len(raw)} bytes, esperado {pitch * rows}')
    return swap16(raw)


def source(folder, png, width, height):
    image = Image.open(folder / png)
    if image.size != (width, height):
        raise SystemExit(f'{png}: {image.size[0]}x{image.size[1]}, esperado {width}x{height} (a arte nasce no tamanho exato)')
    return image


def build(folder):
    for kind in KINDS:
        slots, _ = layout(kind)
        body = b''.join(dxt5(source(folder, png, width, height), pitch, rows)
                        for _, (_, _, pitch, rows, width, height, png) in sorted(slots.items()))
        path = folder / f'{kind}{TITLE}.asset'
        path.write_bytes(header(kind) + body)
        print(f'{path.name}: {path.stat().st_size} bytes')


def decode(payload, pitch, rows, width, height):
    """DXT5 (já sem a troca 8in16) -> RGBA do tamanho da arte, só com o Pillow."""
    dds = struct.pack('<4sIIIIIII44sII4s20sIIIII', b'DDS ', 124, 0x81007, rows, pitch, len(payload), 0, 1, b'\0' * 44,
                      32, 4, b'DXT5', b'\0' * 20, 0x1000, 0, 0, 0, 0) + payload
    with tempfile.TemporaryDirectory(prefix='aurora-art-') as folder:
        path = Path(folder) / 'a.dds'
        path.write_bytes(dds)
        image = Image.open(path)
        image.load()
    return image.convert('RGBA').crop((0, 0, width, height))


def check(folder):
    for kind in KINDS:
        path = folder / f'{kind}{TITLE}.asset'
        data = path.read_bytes()
        slots, total = layout(kind)
        assert len(data) == HEADER + total, f'{path.name}: {len(data)} bytes, esperado {HEADER + total}'
        assert data[:HEADER] == header(kind), f'{path.name}: cabeçalho diferente do que o formato pede'
        for index, (offset, size, pitch, rows, width, height, png) in sorted(slots.items()):
            texture = decode(swap16(data[HEADER + offset:HEADER + offset + size]), pitch, rows, width, height)
            expected = source(folder, png, width, height).convert('RGBA')
            error = sum(sum(abs(a - b) for a, b in zip(p, q)) for p, q in zip(texture.getdata(), expected.getdata())) \
                / (width * height * 3)
            assert error <= PIXEL_TOLERANCE, f'{path.name} entrada {index}: não bate com {png} (erro médio {error:.1f})'
            print(f'{path.name} entrada {index}: {width}x{height} bate com {png} (erro médio {error:.2f})')
    print('ok')


if __name__ == '__main__':
    command = sys.argv[1] if len(sys.argv) > 1 else ''
    if command not in ('build', 'check'):
        raise SystemExit(__doc__)
    folder = Path(sys.argv[2]) if len(sys.argv) > 2 else Path(__file__).resolve().parents[1] / 'art/aurora'
    (build if command == 'build' else check)(folder)
