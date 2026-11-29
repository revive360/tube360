"""Planos YUV no staging do caminho safe: o V4X só copia buffer para imagem em offsets múltiplos de 4 (relatório 35 da 0.3.3).

Compila as funções reais videoPlanes/videoCopyPlanes de client/src/gfx.hpp e confere offsets alinhados e pixels íntegros em fontes
de tamanhos comuns e ímpares. `--legacy` troca o layout pelo colado de antes e precisa reprovar em 854x468."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
p = argparse.ArgumentParser()
p.add_argument('--legacy', action='store_true')
a = p.parse_args()
source = (ROOT / 'client/src/gfx.hpp').read_text()


def extract(signature, start_text=None):
    start = source.index(signature)
    brace = source.index('{', start)
    depth, end = 1, brace + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


planes = extract('struct VideoPlanes') + ';\n' + extract('inline VideoPlanes videoPlanes(')
copy = extract('inline bool videoCopyPlanes(')
if a.legacy:
    planes = planes.replace('size_t cb = (y + 3) & ~size_t(3), cr = (cb + c + 3) & ~size_t(3);', 'size_t cb = y, cr = y + c;')
test = r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
namespace gfx {
''' + planes + '\n' + copy + r'''
}
int main() {
    const int sizes[][2] = {{854, 468}, {854, 480}, {1280, 720}, {1920, 1080}, {640, 360}, {426, 240}, {256, 144}, {853, 479}, {1920, 804}, {2, 2}, {1, 1}, {3, 5}};
    unsigned seed = 7;
    for (auto& s : sizes) {
        int w = s[0], h = s[1];
        auto p = gfx::videoPlanes(w, h);
        size_t y = (size_t)w * h, c = (size_t)((w + 1) / 2) * ((h + 1) / 2);
        // Cada cópia buffer->imagem começa em offset múltiplo de 4 (o V4X recusa o resto) e nenhum plano invade o seguinte.
        assert(p.cb % 4 == 0 && p.cr % 4 == 0 && "unaligned plane offset");
        assert(p.cb >= y && p.cr >= p.cb + c && p.bytes == p.cr + c);
        std::vector<uint8_t> in(y + 2 * c), out(p.bytes, 0xEE);
        for (auto& b : in) { seed = seed * 1664525u + 1013904223u; b = uint8_t(seed >> 24); }
        assert(gfx::videoCopyPlanes(out.data(), in.data(), in.size(), w, h));
        assert(!std::memcmp(out.data(), in.data(), y));
        assert(!std::memcmp(out.data() + p.cb, in.data() + y, c));
        assert(!std::memcmp(out.data() + p.cr, in.data() + y + c, c));
        assert(!gfx::videoCopyPlanes(out.data(), in.data(), in.size() - 1, w, h));
    }
    std::puts("PASS video planes: Y/Cb/Cr offsets multiples of 4 and contents intact for 12 source sizes (854x468 included)");
}
'''
with tempfile.TemporaryDirectory(prefix='tube360-video-planes-') as tmp:
    base = Path(tmp)
    (base / 'test.cpp').write_text(test)
    subprocess.run(['c++', '-std=c++17', '-Wall', '-Werror', str(base / 'test.cpp'), '-o', str(base / 'test')], check=True)
    result = subprocess.run([str(base / 'test')], capture_output=True, text=True)
    sys.stdout.write(result.stdout)
    if a.legacy:
        assert result.returncode != 0 and 'unaligned plane offset' in result.stderr, result.stderr
        print('PASS calibration: the pasted layout is rejected (' + result.stderr.strip().splitlines()[-1][-80:] + ')')
    elif result.returncode:
        sys.stderr.write(result.stderr)
        sys.exit(1)
