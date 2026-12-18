"""Planos YUV no staging safe: o V4X exige offsets alinhados e o xsdk usa palavras quando o pitch também é alinhado.

Compila as funções reais videoPlanes/videoCopyPlanes de client/src/gfx.hpp e confere pitches, offsets e pixels íntegros em fontes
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


def extract(signature):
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
    aligned = 'size_t yPitch = (size_t(w) + 15) & ~size_t(15), cPitch = (size_t((w + 1) / 2) + 15) & ~size_t(15);'
    assert aligned in planes, 'mutation anchor missing'
    planes = planes.replace(aligned, 'size_t yPitch = w, cPitch = (w + 1) / 2;')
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
        int cw = (w + 1) / 2, ch = (h + 1) / 2;
        size_t y = (size_t)w * h, c = (size_t)cw * ch;
        assert(p.yPitch % 16 == 0 && p.cPitch % 16 == 0 && "unaligned row pitch");
        assert(p.yPitch >= (size_t)w && p.cPitch >= (size_t)cw);
        // Cada cópia buffer->imagem começa em offset múltiplo de 4 (o V4X recusa o resto) e nenhum plano invade o seguinte.
        assert(p.cb % 4 == 0 && p.cr % 4 == 0 && "unaligned plane offset");
        assert(p.cb == p.yPitch * h && p.cr == p.cb + p.cPitch * ch && p.bytes == p.cr + p.cPitch * ch);
        std::vector<uint8_t> in(y + 2 * c), out(p.bytes, 0xEE);
        for (auto& b : in) { seed = seed * 1664525u + 1013904223u; b = uint8_t(seed >> 24); }
        assert(gfx::videoCopyPlanes(out.data(), in.data(), in.size(), w, h));
        auto rows = [&](size_t dst, size_t src, size_t pitch, size_t width, int height) {
            for (int row = 0; row < height; ++row) {
                auto* data = out.data() + dst + row * pitch;
                assert(!std::memcmp(data, in.data() + src + row * width, width));
                for (size_t x = width; x < pitch; ++x) assert(data[x] == 0xEE);
            }
        };
        rows(0, 0, p.yPitch, w, h);
        rows(p.cb, y, p.cPitch, cw, ch);
        rows(p.cr, y + c, p.cPitch, cw, ch);
        assert(!gfx::videoCopyPlanes(out.data(), in.data(), in.size() - 1, w, h));
    }
    std::puts("PASS video planes: aligned pitches and offsets, exact pixels and intact padding for 12 source sizes (854x468 included)");
}
'''
with tempfile.TemporaryDirectory(prefix='tube360-video-planes-') as tmp:
    base = Path(tmp)
    (base / 'test.cpp').write_text(test)
    subprocess.run(['c++', '-std=c++17', '-Wall', '-Werror', str(base / 'test.cpp'), '-o', str(base / 'test')], check=True)
    result = subprocess.run([str(base / 'test')], capture_output=True, text=True)
    sys.stdout.write(result.stdout)
    if a.legacy:
        assert result.returncode != 0 and 'unaligned row pitch' in result.stderr, result.stderr
        print('PASS calibration: the pasted layout is rejected (' + result.stderr.strip().splitlines()[-1][-80:] + ')')
    elif result.returncode:
        sys.stderr.write(result.stderr)
        sys.exit(1)
