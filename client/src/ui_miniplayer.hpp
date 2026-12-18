// Miniplayer: o vídeo segue tocando num quadro no canto enquanto Início, busca, canais e Configurações continuam navegáveis por baixo.
// Só o desenho e a geometria moram aqui; o estado (`mini`) e a entrada (L3 amplia, R3 fecha, Menu pausa) ficam no main.cpp.
#pragma once
#include <algorithm>
#include <string>
#include <vector>

namespace miniplayer {
// Caixa do quadro em unidades lógicas (1280x720 ou a largura 4:3 de `ui::W`): canto inferior direito (esquerdo em árabe, depois do trilho), acima da faixa
// de dicas. A altura vem das métricas da fonte e das dicas: texto Grande/Maior e rótulos longos descem para outra fileira, nunca saem do quadro.
struct Hint { const char* glyph; std::string label; float w = 0, x = 0; int row = 0; };
struct Box { float x, y, w, h, vx, vy, vw, vh, titleY, hintsY, rowH; int rows; };
constexpr float margin = 32, pad = 8, videoW = 304, videoH = 171, bottom = 660, gap = 18;
// Distribui as dicas em fileiras de largura `inner`; devolve o número de fileiras.
inline int flow(std::vector<Hint>& hints, float inner) {
  float x = 0; int row = 0;
  for (auto& h : hints) {
    if (x > 0 && x + h.w > inner) { x = 0; ++row; }
    h.x = x; h.row = row; x += h.w + gap;
  }
  return row + 1;
}
// `leftEdge`: onde acaba o trilho (em árabe o quadro fica à esquerda e não pode cobri-lo).
inline Box box(float width, bool rtl, float leftEdge, float titleH, float rowH, int rows) {
  Box b{};
  b.vw = videoW; b.vh = videoH; b.rowH = rowH; b.rows = rows;
  b.w = videoW + 2 * pad;
  b.h = pad + videoH + 8 + titleH + 4 + rows * rowH + pad - 4;
  b.x = rtl ? std::max(margin, leftEdge + 16) : width - margin - b.w;
  b.y = bottom - b.h;
  b.vx = b.x + pad; b.vy = b.y + pad;
  b.titleY = b.vy + videoH + 8; b.hintsY = b.titleY + titleH + 4;
  return b;
}
// 0..1, 220 ms de entrada (o YouTube leva o vídeo ao canto em ~250 ms).
inline float appear(uint64_t now, uint64_t since) { return std::clamp(float(now - since) / 220.f, 0.f, 1.f); }
}

// Desenha o quadro por cima da tela atual. `showPause`: Menu pausa o quadro nesta tela (nas outras o botão é de outra função).
// Custo de GPU: sem sombra (118 mil px), fundo que não passa por baixo do vídeo e sem retângulo preto sob ele (só as faixas do letterbox).
static void miniplayerDraw(gfx::Gfx& g, i18n::Lang lang, const std::string& title, double pos, double dur, bool paused, bool waiting, bool showPause,
                           uint64_t now, uint64_t since, double t, float leftEdge) {
  auto tr = [&](K k) { return i18n::get(lang, k); };
  std::vector<miniplayer::Hint> hints{{"L3", tr(K::MiniExpand)}, {"R3", tr(K::Close)}};
  if (showPause) hints.push_back({"Menu", tr(paused ? K::Resume : K::Pause)});
  for (auto& h : hints) h.w = glyphWidth(g, h.glyph) + 8 + gfx::textWidth(g, ui::F_TINY, h.label);
  const int rows = miniplayer::flow(hints, miniplayer::videoW);
  const float rowH = glyphD(g) + 6;
  const miniplayer::Box b = miniplayer::box(ui::W, g.rtlText, leftEdge, g.fonts[ui::F_SMALL].lineH, rowH, rows);
  static float lastLogged = -1;  // o teste mede a geometria no log: uma linha por mudança de caixa
  if (b.h != lastLogged) {
    lastLogged = b.h;
    float right = 0; for (auto& h : hints) right = std::max(right, h.x + h.w);
    LOG("miniplayer: caixa x=%.0f..%.0f y=%.0f..%.0f de %.0fx720, dicas %zu em %d fileira(s), largura das dicas %.0f de %.0f", b.x, b.x + b.w, b.y, b.y + b.h, ui::W, hints.size(), rows, right, b.vw);
  }
  const float p = miniplayer::appear(now, since), ease = 1 - (1 - p) * (1 - p), dy = (1 - ease) * 36;
  {  // fundo em 4 peças que não passam por baixo do vídeo (a caixa inteira gastava 52 mil px de overdraw): topo e base arredondados, duas tiras laterais
    const Color panel = ui::alpha(rgb(0x1b1c20), 0.97f * ease);
    const float r = 14, vBottom = b.vy + b.vh;
    gfx::rect(g, b.x, b.y + dy, b.w, miniplayer::pad + r, panel, r);
    gfx::rect(g, b.x, b.vy + dy, miniplayer::pad, b.vh, panel);
    gfx::rect(g, b.vx + b.vw, b.vy + dy, miniplayer::pad, b.vh, panel);
    gfx::rect(g, b.x, vBottom - r + dy, b.w, b.y + b.h - (vBottom - r), panel, r);
  }
  if (g.video && g.video->ready) {  // faixas do letterbox (o vídeo é encaixado como em videoQuad); 16:9 não pinta nada
    const float unitAspect = g.scale > 0 ? g.pixelAspect * g.scaleX / g.scale : g.pixelAspect;
    const auto r = display::videoRect(b.vw, b.vh, g.video->w, g.video->h, false, unitAspect);
    const Color black = ui::alpha(rgb(0x000000), ease);
    if (r.x > 0.5f) { gfx::rect(g, b.vx, b.vy + dy, r.x, b.vh, black); gfx::rect(g, b.vx + r.x + r.w, b.vy + dy, b.vw - r.x - r.w, b.vh, black); }
    if (r.y > 0.5f) { gfx::rect(g, b.vx, b.vy + dy, b.vw, r.y, black); gfx::rect(g, b.vx, b.vy + dy + r.y + r.h, b.vw, b.vh - r.y - r.h, black); }
  } else gfx::rect(g, b.vx, b.vy + dy, b.vw, b.vh, ui::alpha(rgb(0x000000), ease));
  gfx::videoQuad(g, b.vx, b.vy + dy, b.vw, b.vh, ease, false);
  if (waiting) spinner(g, b.vx + b.vw / 2, b.vy + dy + b.vh / 2, 14, t);
  else if (paused) {
    const float cx = b.vx + b.vw / 2, cy = b.vy + dy + b.vh / 2;
    gfx::rect(g, cx - 22, cy - 22, 44, 44, {0, 0, 0, 0.6f}, 22);
    gfx::rect(g, cx - 8, cy - 10, 6, 20, rgb(0xffffff), 2); gfx::rect(g, cx + 3, cy - 10, 6, 20, rgb(0xffffff), 2);
  }
  const float frac = dur > 0 ? (float)std::clamp(pos / dur, 0.0, 1.0) : 0.f, by = b.vy + dy + b.vh - 3;
  gfx::rect(g, b.vx, by, b.vw, 3, {1, 1, 1, 0.22f * ease});
  if (frac > 0) gfx::rect(g, b.vx, by, b.vw * frac, 3, ui::alpha(ui::A1, ease));
  gfx::textBox(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, title, b.vw), b.vx, b.titleY + dy, b.vw, ui::alpha(ui::TEXT, ease));
  for (const auto& h : hints) hint(g, b.vx + h.x, b.hintsY + dy + h.row * b.rowH, h.glyph, XG, h.label.c_str(), ui::alpha(ui::MUTED, ease), ui::F_TINY);
}
