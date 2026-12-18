// Luz ambiente: cor média das bordas do quadro de vídeo, suavizada no tempo, para pintar as barras (laterais do Short 9:16 e do 4:3 em tela 16:9,
// topo e base do filme largo). Sem GPU nem SDL, para testar à parte. Custo: 8 pontos de cada borda, 5 vezes por segundo; nada por pixel.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ambientlight {
struct Rgb { float r = 0, g = 0, b = 0; };
// Planos Y, Cb e Cr (4:2:0) do quadro decodificado; `ys` e `cs` em bytes por linha.
struct Planes { const uint8_t *y = nullptr, *cb = nullptr, *cr = nullptr; int ys = 0, cs = 0, w = 0, h = 0; bool bt709 = false, fullRange = false; };
// Oito cores: esquerda (topo, base), direita (topo, base), cima (esquerda, direita), baixo (esquerda, direita).
struct Edges { Rgb c[8]; };
enum Slot { LeftTop, LeftBottom, RightTop, RightBottom, TopLeft, TopRight, BottomLeft, BottomRight };

inline Rgb rgbAt(const Planes& p, int x, int y) {
  x = std::clamp(x, 0, p.w - 1); y = std::clamp(y, 0, p.h - 1);
  const float Y = p.y[(size_t)y * p.ys + x], cb = p.cb[(size_t)(y / 2) * p.cs + x / 2] - 128.f, cr = p.cr[(size_t)(y / 2) * p.cs + x / 2] - 128.f;
  const float luma = p.fullRange ? Y : (Y - 16.f) * (255.f / 219.f), scale = p.fullRange ? 1.f : 255.f / 224.f;
  const float kr = p.bt709 ? 1.5748f : 1.402f, kb = p.bt709 ? 1.8556f : 1.772f;
  const float kg1 = p.bt709 ? .187324f : .344136f, kg2 = p.bt709 ? .468124f : .714136f;
  Rgb o{luma + kr * cr * scale, luma - kg1 * cb * scale - kg2 * cr * scale, luma + kb * cb * scale};
  o.r = std::clamp(o.r, 0.f, 255.f) / 255.f; o.g = std::clamp(o.g, 0.f, 255.f) / 255.f; o.b = std::clamp(o.b, 0.f, 255.f) / 255.f;
  return o;
}

// 6 pontos por metade de borda: 3 ao longo, em 2 profundidades dentro dos primeiros ~4% do quadro.
inline Edges sample(const Planes& p) {
  Edges e;
  if (!p.y || !p.cb || !p.cr || p.w < 16 || p.h < 16) return e;
  const float along[3] = {.12f, .25f, .38f};
  const int dx[2] = {std::max(1, p.w / 100), std::max(2, p.w * 4 / 100)}, dy[2] = {std::max(1, p.h / 100), std::max(2, p.h * 4 / 100)};
  auto mean = [&](bool horizontalEdge, bool farSide, bool secondHalf) {
    Rgb sum; int n = 0;
    for (float a : along) for (int d = 0; d < 2; ++d) {
      const float t = secondHalf ? 1.f - a : a;
      int x, y;
      if (!horizontalEdge) { x = farSide ? p.w - 1 - dx[d] : dx[d]; y = int(t * p.h); }  // borda vertical (esquerda ou direita)
      else { y = farSide ? p.h - 1 - dy[d] : dy[d]; x = int(t * p.w); }                 // borda horizontal (cima ou baixo)
      const Rgb c = rgbAt(p, x, y); sum.r += c.r; sum.g += c.g; sum.b += c.b; ++n;
    }
    return Rgb{sum.r / n, sum.g / n, sum.b / n};
  };
  e.c[LeftTop] = mean(false, false, false);     e.c[LeftBottom] = mean(false, false, true);
  e.c[RightTop] = mean(false, true, false);     e.c[RightBottom] = mean(false, true, true);
  e.c[TopLeft] = mean(true, false, false);      e.c[TopRight] = mean(true, false, true);
  e.c[BottomLeft] = mean(true, true, false);    e.c[BottomRight] = mean(true, true, true);
  return e;
}

// Estado: o alvo vem da amostra (até 5 por segundo) e a cor mostrada o persegue com constante de tempo `tauMs`, para a luz não piscar a cada corte.
struct Light {
  static constexpr uint64_t kSampleEveryMs = 200;
  static constexpr float kTauMs = 700.f;
  Edges target, shown;
  uint64_t lastSample = 0, lastStep = 0;
  bool primed = false;
  bool due(uint64_t now) const { return !primed || now - lastSample >= kSampleEveryMs; }
  void feed(const Edges& e, uint64_t now) {
    target = e; lastSample = now;
    if (!primed) { shown = e; primed = true; lastStep = now; }
  }
  void step(uint64_t now) {
    if (!primed) return;
    const float dt = lastStep ? float(now - lastStep) : 0.f; lastStep = now;
    const float k = 1.f - std::exp(-dt / kTauMs);
    for (int i = 0; i < 8; ++i) {
      shown.c[i].r += (target.c[i].r - shown.c[i].r) * k;
      shown.c[i].g += (target.c[i].g - shown.c[i].g) * k;
      shown.c[i].b += (target.c[i].b - shown.c[i].b) * k;
    }
  }
  void reset() { *this = Light{}; }
};
}  // namespace ambientlight
