"""Quadro YUV de tamanho ímpar pelo shader real no PC: Cb e Cr precisam continuar nos planos certos com o staging alinhado.

Usa o alvo video-quality-test (Vulkan do PC, janela offscreen). 854x468 é a fonte do relatório 35 da 0.3.3 (Cr em 499590 no layout
colado). Cb e Cr de valores diferentes: se os planos trocassem de lugar, a cor mudaria de vermelho para azul."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
tool = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'client/build/video-quality-test'
cases = [(854, 468), (854, 480), (426, 240), (1280, 720)]
Y, CB, CR = 126, 64, 192
# BT.709, faixa limitada, o mesmo que o shader (videoQuad usa hd=true).
expected = [max(0, min(255, round(v))) for v in (
    1.164383 * (Y - 16) + 1.792741 * (CR - 128),
    1.164383 * (Y - 16) - 0.213249 * (CB - 128) - 0.532909 * (CR - 128),
    1.164383 * (Y - 16) + 2.112402 * (CB - 128))]
with tempfile.TemporaryDirectory(prefix='tube360-planes-render-') as tmp:
    base = Path(tmp)
    for w, h in cases:
        (base / 'frame.yuv').write_bytes(bytes([Y]) * (w * h) + bytes([CB]) * (w // 2 * h // 2) + bytes([CR]) * (w // 2 * h // 2))
        shot = base / f'{w}x{h}.ppm'
        env = {**os.environ, 'SDL_VIDEO_DRIVER': 'offscreen', 'XT_OUTPUT_HEIGHT': '720', 'XT_QUALITY_FRAMES': '4'}
        subprocess.run([str(tool), str(base / 'frame.yuv'), str(w), str(h), '0', str(shot)], check=True, env=env, capture_output=True, timeout=60)
        data = shot.read_bytes()
        header, rest = data.split(b'\n255\n', 1)
        width, height = map(int, header.split(b'\n')[1].split())
        pixel = rest[(height // 2 * width + width // 2) * 3:][:3]
        assert all(abs(a - b) <= 3 for a, b in zip(pixel, expected)), f'{w}x{h}: centre pixel {list(pixel)} expected {expected}'
        print(f'PASS video render {w}x{h}: centre pixel {list(pixel)} matches BT.709 {expected} (Cb and Cr in the right planes)', flush=True)
