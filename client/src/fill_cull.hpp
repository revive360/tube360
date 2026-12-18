// Menos pixels escritos por quadro: tira da lista de desenho o que um retângulo opaco desenhado depois cobre por inteiro, e vira cor de limpeza
// do render pass o retângulo opaco que cobre a tela toda. A GPU do 360 é limitada por pixel escrito (~17 ns/px), então cada camada de tela cheia
// em 1080p custa ~35 ms. Sem Vulkan nem SDL aqui: os tipos do vértice e do comando entram por template, para o teste de bancada (tests/fill).
// O resultado em pixels é idêntico ao da lista inteira: só sai triângulo cujos pixels um retângulo OPACO de alfa exatamente 1 sobrescreve.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace fillcull {

struct Stats { double px = 0, byPipe[8] = {}; unsigned draws = 0, tris = 0; };
struct Result { bool cover = false; float clear[3] = {0, 0, 0}; unsigned culled = 0, occluders = 0; };

// Fração mínima da tela (área da caixa interna) para um retângulo valer como oclusor: os pequenos (botões, cartões) custariam mais teste que o que escondem.
inline constexpr float MIN_OCCLUDER = 0.20f;

struct Box { float x0, y0, x1, y1; };

// O retângulo opaco de shape.frag: seis vértices {x,y,u,v,r,g,b,a} no padrão de gfx::quad(), com uv (0,0)-(1,1), cor única de alfa 1 e esfumado <= 1.
// `inner`: caixa de onde a distância assinada garante alfa 1 em todo centro de pixel (afasta 0,5 unidade da forma, o canto arredondado e 1 px de folga).
// `cover`: a caixa pega o framebuffer inteiro com alfa 1 nos centros de pixel das bordas (precisa de px por unidade <= 1: o retângulo em pixel cru).
template <class V>
inline bool opaqueRect(const V* v, const float params[4], float fbW, float fbH, Box& inner, bool& cover) {
  const float x0 = v[0].x, y0 = v[0].y, x1 = v[2].x, y1 = v[2].y;
  if (!(x1 > x0 && y1 > y0) || !(params[0] > 0) || !(params[1] > 0) || params[3] > 1.f || params[2] < 0) return false;
  if (v[3].x != x0 || v[3].y != y0 || v[4].x != x1 || v[4].y != y1 || v[1].x != x1 || v[1].y != y0 || v[5].x != x0 || v[5].y != y1) return false;
  if (v[0].u != 0 || v[0].v != 0 || v[2].u != 1 || v[2].v != 1 || v[1].u != 1 || v[1].v != 0 || v[5].u != 0 || v[5].v != 1 || v[3].u != 0 || v[3].v != 0 || v[4].u != 1 || v[4].v != 1) return false;
  for (int i = 0; i < 6; ++i)
    if (v[i].a != 1.f || v[i].r != v[0].r || v[i].g != v[0].g || v[i].b != v[0].b) return false;
  const float ux = (x1 - x0) / params[0], uy = (y1 - y0) / params[1], u = std::max(ux, uy);
  const float margin = (0.5f + params[2] * 0.2929f) * u + 1.f;
  inner = {x0 + margin, y0 + margin, x1 - margin, y1 - margin};
  cover = params[2] == 0 && ux <= 1.f && uy <= 1.f && x0 <= 0 && y0 <= 0 && x1 >= fbW && y1 >= fbH;
  return true;
}

template <class V, class C, class S>
inline Result run(std::vector<C>& cmds, const std::vector<V>& verts, int shapePipe, S white, float fbW, float fbH) {
  Result res;
  const size_t tris = verts.size() / 3;
  std::vector<uint8_t> dead(tris, 0);
  struct Occ { size_t at; Box box; bool cover; };
  std::vector<Occ> occ;
  for (const C& c : cmds) {
    if ((int)c.pipe != shapePipe || c.set != white || c.sc[2]) continue;  // recortado: não vale como oclusor
    for (size_t k = c.first; k + 6 <= (size_t)c.first + c.count; k += 6) {
      Box inner; bool cover = false;
      if (!opaqueRect(&verts[k], c.params, fbW, fbH, inner, cover)) continue;
      const float w = std::max(0.f, std::min(inner.x1, fbW) - std::max(inner.x0, 0.f)), h = std::max(0.f, std::min(inner.y1, fbH) - std::max(inner.y0, 0.f));
      if (cover) { inner = {-1e30f, -1e30f, 1e30f, 1e30f}; }
      else if (w * h < MIN_OCCLUDER * fbW * fbH) continue;
      occ.push_back({k, inner, cover});
    }
  }
  res.occluders = (unsigned)occ.size();
  for (const Occ& o : occ) {
    const size_t end = o.at / 3;
    for (size_t t = 0; t < end; ++t) {
      if (dead[t]) continue;
      const V* p = &verts[t * 3];
      const float minx = std::min({p[0].x, p[1].x, p[2].x}), maxx = std::max({p[0].x, p[1].x, p[2].x});
      const float miny = std::min({p[0].y, p[1].y, p[2].y}), maxy = std::max({p[0].y, p[1].y, p[2].y});
      if (minx >= o.box.x0 && maxx <= o.box.x1 && miny >= o.box.y0 && maxy <= o.box.y1) { dead[t] = 1; ++res.culled; }
    }
  }
  // O último retângulo que cobre a tela vira a limpeza: ele e tudo antes dele saem da lista.
  for (size_t i = occ.size(); i-- > 0;) {
    if (!occ[i].cover) continue;
    const size_t at = occ[i].at;
    res.cover = true; res.clear[0] = verts[at].r; res.clear[1] = verts[at].g; res.clear[2] = verts[at].b;
    for (size_t t = 0; t < at / 3 + 2 && t < tris; ++t) if (!dead[t]) { dead[t] = 1; ++res.culled; }
    // Nada desenhado depois dela: ela fica (opaca, da cor da limpeza: mesmo pixel), para o render pass nunca sair sem draw, caminho que o app não usava no vulkan4xenon.
    if (std::find(dead.begin(), dead.end(), (uint8_t)0) == dead.end()) { dead[at / 3] = dead[at / 3 + 1] = 0; }
    break;
  }
  if (!res.culled) return res;
  std::vector<C> out;
  out.reserve(cmds.size());
  for (const C& c : cmds) {
    size_t t = c.first / 3, last = (size_t)(c.first + c.count) / 3;
    while (t < last) {
      while (t < last && dead[t]) ++t;
      size_t s = t;
      while (t < last && !dead[t]) ++t;
      if (t > s) { C n = c; n.first = (uint32_t)(s * 3); n.count = (uint32_t)((t - s) * 3); out.push_back(n); }
    }
  }
  cmds.swap(out);
  return res;
}

// Pixels que os triângulos vivos escrevem (área recortada à tela) e número de draws, por pipeline.
template <class V, class C>
inline Stats measure(const std::vector<C>& cmds, const std::vector<V>& verts, float fbW, float fbH) {
  Stats s;
  s.draws = (unsigned)cmds.size();
  for (const C& c : cmds) {
    // recorte do comando (o fundo da borda): só o que cai dentro conta
    const float lx = c.sc[2] ? (float)c.sc[0] : 0.f, ly = c.sc[2] ? (float)c.sc[1] : 0.f;
    const float hx = c.sc[2] ? std::min(fbW, (float)(c.sc[0] + c.sc[2])) : fbW, hy = c.sc[2] ? std::min(fbH, (float)(c.sc[1] + c.sc[3])) : fbH;
    for (size_t k = c.first; k + 3 <= (size_t)c.first + c.count; k += 3) {
      float px[8] = {verts[k].x, verts[k + 1].x, verts[k + 2].x}, py[8] = {verts[k].y, verts[k + 1].y, verts[k + 2].y};
      int n = 3;
      // Sutherland-Hodgman contra os quatro lados da tela
      for (int side = 0; side < 4 && n > 0; ++side) {
        float ox[8], oy[8]; int m = 0;
        auto in = [&](float x, float y) { return side == 0 ? x >= lx : side == 1 ? x <= hx : side == 2 ? y >= ly : y <= hy; };
        auto cut = [&](float ax, float ay, float bx, float by, float& rx, float& ry) {
          float t = side < 2 ? ((side == 0 ? lx : hx) - ax) / (bx - ax) : ((side == 2 ? ly : hy) - ay) / (by - ay);
          rx = ax + (bx - ax) * t; ry = ay + (by - ay) * t;
        };
        for (int i = 0; i < n; ++i) {
          const int j = (i + 1) % n;
          const bool a = in(px[i], py[i]), b = in(px[j], py[j]);
          float rx, ry;
          if (a && b) { ox[m] = px[j]; oy[m++] = py[j]; }
          else if (a && !b) { cut(px[i], py[i], px[j], py[j], rx, ry); ox[m] = rx; oy[m++] = ry; }
          else if (!a && b) { cut(px[i], py[i], px[j], py[j], rx, ry); ox[m] = rx; oy[m++] = ry; ox[m] = px[j]; oy[m++] = py[j]; }
        }
        for (int i = 0; i < m; ++i) { px[i] = ox[i]; py[i] = oy[i]; }
        n = m;
      }
      double area = 0;
      for (int i = 0; i < n; ++i) { const int j = (i + 1) % n; area += (double)px[i] * py[j] - (double)px[j] * py[i]; }
      area = std::fabs(area) * 0.5;
      s.px += area; s.byPipe[(int)c.pipe & 7] += area; ++s.tris;
    }
  }
  return s;
}

}  // namespace fillcull
