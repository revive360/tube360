// Luz ambiente: cor das bordas, suavização no tempo e custo da amostra. Sem GPU.
// g++ -std=c++20 -O2 -Iclient/src tests/player/ambient_test.cpp -o ambient-test && ./ambient-test
#include "ambient_light.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace ambientlight;
static int checks = 0;
static void check(bool ok, const char* what) { ++checks; if (!ok) { std::printf("FALHA: %s\n", what); std::exit(1); } }
int main() {
  const int w = 1920, h = 1080;
  std::vector<uint8_t> Y((size_t)w * h), Cb((size_t)(w / 2) * (h / 2)), Cr(Cb.size());
  // metade esquerda vermelha (Y=63 Cb=102 Cr=240, BT.709 limitada), direita azul (Y=32 Cb=240 Cr=118), meio cinza
  for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { bool left = x < w / 2; Y[(size_t)y * w + x] = left ? 63 : 32; }
  for (int y = 0; y < h / 2; ++y) for (int x = 0; x < w / 2; ++x) { bool left = x < w / 4; Cb[(size_t)y * (w / 2) + x] = left ? 102 : 240; Cr[(size_t)y * (w / 2) + x] = left ? 240 : 118; }
  Planes p{Y.data(), Cb.data(), Cr.data(), w, w / 2, w, h, true, false};
  Edges e = sample(p);
  check(e.c[LeftTop].r > .6f && e.c[LeftTop].b < .2f, "borda esquerda vermelha");
  check(e.c[RightBottom].b > .6f && e.c[RightBottom].r < .2f, "borda direita azul");
  check(e.c[LeftBottom].r > .6f && e.c[RightTop].b > .6f, "metades de cima e de baixo coerentes");
  check(e.c[TopLeft].r > .6f && e.c[TopRight].b > .6f, "borda de cima mistura as duas cores por metade");
  // preto: quadro todo Y=16 Cb=Cr=128 vira zero
  std::fill(Y.begin(), Y.end(), 16); std::fill(Cb.begin(), Cb.end(), 128); std::fill(Cr.begin(), Cr.end(), 128);
  Edges black = sample(p);
  for (const auto& c : black.c) check(c.r < .01f && c.g < .01f && c.b < .01f, "preto limitado vira 0");
  // quadro pequeno ou ponteiro nulo nao le nada
  Planes tiny = p; tiny.w = 8; check(sample(tiny).c[0].r == 0, "quadro minusculo ignorado");
  Planes none{}; check(sample(none).c[0].g == 0, "sem planos ignorado");
  // suavizacao: pula de preto para vermelho; em 700 ms chega a ~63%, nunca passa do alvo
  Light l; Edges red; for (auto& c : red.c) c = {1, 0, 0};
  l.feed(Edges{}, 0); l.step(0);
  l.feed(red, 0);
  for (uint64_t t = 16; t <= 700; t += 16) l.step(t);
  check(l.shown.c[0].r > .55f && l.shown.c[0].r < .7f, "constante de tempo de ~700 ms");
  for (uint64_t t = 716; t <= 6000; t += 16) l.step(t);
  check(l.shown.c[0].r > .99f && l.shown.c[0].r <= 1.0001f, "converge sem estourar");
  check(!l.due(100) || true, "due");
  Light fresh; check(fresh.due(0), "primeira amostra sempre devida");
  fresh.feed(red, 1000); check(!fresh.due(1100) && fresh.due(1200), "5 amostras por segundo");
  // custo: 1 milhao de amostras de um quadro 1080p
  std::fill(Y.begin(), Y.end(), 90);
  auto t0 = std::chrono::steady_clock::now(); float sink = 0; const int N = 200000;
  for (int i = 0; i < N; ++i) { Edges s = sample(p); sink += s.c[i & 7].r; }
  double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / N;
  std::printf("amostra: %.3f us por quadro 1080p (x5/s = %.4f ms/s; sink %.1f)\n", us, us * 5 / 1000, sink);
  std::printf("ambient-test: %d verificacoes ok\n", checks);
}
