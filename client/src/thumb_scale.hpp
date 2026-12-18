#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

// Reduz uma imagem RGBA tirando a média dos pixels de origem de cada pixel de destino (fonte maior que o destino);
// o vizinho mais próximo serrilhava a miniatura HD reduzida para o tamanho do cartão (#15).
// Diagnóstico: o sddefault.jpg (640x480) de um vídeo 16:9 traz 60 px de preto em cima e embaixo (média de brilho das bordas quase zero).
// O decodificador corta essas 60 linhas sempre; vídeo vertical vem com fundo desfocado e perde só o excesso de altura, como no YouTube.
inline bool letterboxed640x480(const unsigned char* src, int w, int h) {
  if (w != 640 || h != 480) return false;
  auto band = [&](int y0, int y1) {
    unsigned long sum = 0; unsigned n = 0;
    for (int y = y0; y < y1; ++y) for (int x = 0; x < w; x += 4) { const unsigned char* p = src + 4 * ((size_t)y * w + x); sum += p[0] + p[1] + p[2]; n += 3; }
    return n ? double(sum) / n : 255.0;
  };
  return band(8, 52) < 20 && band(428, 472) < 20;
}
inline void boxScale(const unsigned char* src, int w, int h, int cropX, int cropY, int cropW, int cropH, unsigned char* dst, int dstStride, int dw, int dh) {
  for (int y = 0; y < dh; ++y) {
    int y0 = cropY + y * cropH / dh, y1 = std::max(y0 + 1, cropY + (y + 1) * cropH / dh);
    for (int x = 0; x < dw; ++x) {
      int x0 = cropX + x * cropW / dw, x1 = std::max(x0 + 1, cropX + (x + 1) * cropW / dw);
      unsigned sum[4] = {0, 0, 0, 0}; unsigned n = 0;
      for (int yy = y0; yy < y1 && yy < h; ++yy) for (int xx = x0; xx < x1 && xx < w; ++xx) {
        const unsigned char* p = src + 4 * ((size_t)yy * w + xx);
        sum[0] += p[0]; sum[1] += p[1]; sum[2] += p[2]; sum[3] += p[3]; n++;
      }
      unsigned char* o = dst + (size_t)y * dstStride + 4 * x;
      if (!n) { o[0] = o[1] = o[2] = 0; o[3] = 255; continue; }
      for (int c = 0; c < 4; ++c) o[c] = (unsigned char)((sum[c] + n / 2) / n);
    }
  }
}

// Foto de avatar recortada em círculo na CPU: o centro da imagem (quadrado) vira `side` x `side`, o círculo ganha alfa por cobertura
// (borda de ~1 texel, calculada pela distância ao centro) e a janela fica no centro de `dst` (dw x dh RGBA, já zerado). O círculo deixa
// 2 texels de folga em cada borda da janela: a amostragem linear nunca puxa a vizinhança da vaga. `side` par e <= min(dw, dh).
// Não depende do shader: o desenho é a textura com o alfa já pronto.
inline void roundAvatar(const unsigned char* src, int w, int h, int side, unsigned char* dst, int dw, int dh) {
  const int s = std::min(w, h), cropX = (w - s) / 2, cropY = (h - s) / 2;
  const int ox = (dw - side) / 2, oy = (dh - side) / 2;
  std::vector<unsigned char> square((size_t)side * side * 4);
  if (s > side) boxScale(src, w, h, cropX, cropY, s, s, square.data(), 4 * side, side, side);
  else for (int y = 0; y < side; ++y) for (int x = 0; x < side; ++x) {  // foto menor que a janela: vizinho mais próximo (já vem em tamanho de cartão)
    const unsigned char* p = src + 4 * ((size_t)(cropY + y * s / side) * w + cropX + x * s / side);
    std::copy(p, p + 4, square.data() + 4 * ((size_t)y * side + x));
  }
  const float c = side * 0.5f, radius = c - 2.f;
  for (int y = 0; y < side; ++y) for (int x = 0; x < side; ++x) {
    const float dx = x + 0.5f - c, dy = y + 0.5f - c;
    const float cover = std::clamp(radius - std::sqrt(dx * dx + dy * dy) + 0.5f, 0.f, 1.f);
    const unsigned char* p = square.data() + 4 * ((size_t)y * side + x);
    unsigned char* o = dst + 4 * ((size_t)(oy + y) * dw + ox + x);
    o[0] = p[0]; o[1] = p[1]; o[2] = p[2]; o[3] = (unsigned char)(p[3] * cover + 0.5f);
  }
}
