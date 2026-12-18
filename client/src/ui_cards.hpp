// Peças de desenho compartilhadas entre as telas: botões do controle, marca, ícones, selos e duração, e os cartões
// (miniatura, andamento, duração, selo de membros e textos) da Home e das páginas de navegação. Vem depois de Thumbs,
// Worker e das páginas (navigation.hpp), que os cartões desenham.
#pragma once
#include "card_preview.hpp"
#include "music_shortcut_art.hpp"
#include "controls.hpp"
#include <optional>

static std::string fmtTime(double s) {
  if (s < 0) s = 0;
  int t = (int)s, h = t / 3600, m = (t / 60) % 60, sec = t % 60;
  char b[32];
  if (h) std::snprintf(b, sizeof(b), "%d:%02d:%02d", h, m, sec); else std::snprintf(b, sizeof(b), "%d:%02d", m, sec);
  return b;
}

// Estrela de cinco pontas (leque de triângulos) e o "verificado" (círculo com o visto), pequenos, para a linha de texto do cartão.
static void starShape(gfx::Gfx& g, float cx, float cy, float r, Color c) {
  float px[10], py[10];
  for (int i = 0; i < 10; i++) { float a = -1.5707963f + i * 0.6283185f, k = i % 2 ? r * .42f : r; px[i] = cx + std::cos(a) * k; py[i] = cy + std::sin(a) * k; }
  for (int i = 0; i < 10; i++) gfx::triangle(g, cx, cy, px[i], py[i], px[(i + 1) % 10], py[(i + 1) % 10], c);
}
static bool cardRtl(gfx::Gfx& g, const std::string& s, int font) { return g.rtlText || gfx::visualLine(g, s, font).rtl; }
// Selo de verificado como o do YouTube de TV: círculo cinza claro com um check escuro. Tudo em pixels inteiros (círculo par) e o check
// é um traço grosso feito de pontos redondos sobrepostos (a borda sai suave, sem triângulos finos e serrilhados).
static float verifiedSize(gfx::Gfx& g, int font) { return std::max(12.f, 2 * std::round(g.fonts[(size_t)font].size * .70f / 2)); }
// y do selo para o texto da fonte `font` que começa em `ty`: o selo fica centrado na altura das maiúsculas, na linha de base do nome.
static float verifiedY(gfx::Gfx& g, int font, float ty, float d) { const auto& f = g.fonts[(size_t)font]; return std::round(ty + f.ascent - f.size * .36f - d / 2); }
static void verifiedMark(gfx::Gfx& g, float x, float y, float d, Color c, Color ink) {
  d = std::max(12.f, 2 * std::round(d / 2)); x = std::round(x); y = std::round(y);
  gfx::rect(g, x, y, d, d, c, d / 2);
  const float t = std::max(1.8f, d * .14f), r = t / 2;
  auto stroke = [&](float u0, float v0, float u1, float v1) {
    float x0 = x + u0 * d, y0 = y + v0 * d, dx = (u1 - u0) * d, dy = (v1 - v0) * d;
    int n = std::max(2, int(std::hypot(dx, dy) / (t * .3f)));
    for (int i = 0; i <= n; ++i) { float k = float(i) / n; gfx::rect(g, x0 + dx * k - r, y0 + dy * k - r, t, t, ink, r); }
  };
  stroke(.28f, .52f, .44f, .67f);
  stroke(.44f, .67f, .73f, .35f);
}
static const Color MEMBER_GREEN = rgb(0x3ddc84);

// Linha "Só para membros" (verde, com estrela) sob o texto do cartão. Só para quem tem Membership; o vídeo já liberado diz "Membro".
static void memberLine(gfx::Gfx& g, yt::Membership members, i18n::Lang lang, float x, float y, float w) {
  if (members == yt::Membership::None) return;
  const char* label = i18n::get(lang, members == yt::Membership::Accessible ? K::Member : K::MembersOnly);
  float r = g.fonts[ui::F_TINY].size * .62f;
  std::string shown = gfx::ellipsize(g, ui::F_TINY, label, w - 2 * r - 8);
  if (cardRtl(g, shown, ui::F_TINY)) {  // árabe: estrela na ponta direita, texto alinhado à direita junto com título e meta
    starShape(g, x + w - r, y + g.fonts[ui::F_TINY].lineH / 2, r, MEMBER_GREEN);
    gfx::text(g, ui::F_TINY, shown, x + w - 2 * r - 6, y, MEMBER_GREEN, 2);
    return;
  }
  starShape(g, x + r, y + g.fonts[ui::F_TINY].lineH / 2, r, MEMBER_GREEN);
  gfx::text(g, ui::F_TINY, shown, x + 2 * r + 6, y, MEMBER_GREEN);
}
// ---------------------------------------------------------------- peças de desenho
static const Color XA = rgb(0x7ed957), XB = rgb(0xff5a52), XX = rgb(0x4ea8ff), XY = rgb(0xffd23f), XG = rgb(0xd4d4d8);

// Botões do controle. Padrão: estilo do Xbox One/Series (pedido do Pedro: nada do padrão colorido do 360): botão escuro com
// aro fino e a letra colorida; View e Menu como ícones; LB/RB, setas e afins numa pílula escura com texto branco.
// Opção Configurações → Ícones dos botões (ui::buttons360): o desenho do 360, com esferas coloridas, Back/Start, bumpers e gatilhos.
// y lógico que cai em pixel inteiro da saída: as emendas de degradês e faixas empilhadas ficam nele, porque a borda suavizada das formas
// deixa um fio claro entre duas formas coladas num pixel fracionário (acontece na TV SD, onde há margem de overscan).
static float snapY(const gfx::Gfx& g, float y) { return (std::round(y * g.scale + g.insetY) - g.insetY) / g.scale; }
// Diâmetro do botão: acompanha a fonte (letra de 19 px já não cabe num círculo de 24), com o piso de 36 nos modos de texto grande.
static float glyphD(gfx::Gfx& g) { return std::max(ui::large ? 36.f : 24.f, g.fonts[ui::F_TINY].size + 10); }
using ctl::GlyphKind; using ctl::glyphKind; using ctl::pairPart;
// Bumper e gatilho do 360 (um só): a largura é a do texto mais o respiro; o par "LB RB" são dois, com um vão entre eles.
static float shoulderWidth(gfx::Gfx& g, const std::string& l) { return gfx::textWidth(g, ui::F_TINY, l) + 20; }
static const float PAIR_GAP = 4;
// Largura que o botão de rótulo `l` ocupa no estilo em uso: buttonGlyph desenha e devolve exatamente isto, e os rodapés medem com isto
// antes de desenhar (ctlHintWidth, painel de comentários).
static float glyphWidth(gfx::Gfx& g, const std::string& l) {
  const float d = glyphD(g);
  const GlyphKind kind = glyphKind(l);
  if (ui::buttons360) {
    switch (kind) {
      case GlyphKind::Face: case GlyphKind::Center: case GlyphKind::Horizontal: case GlyphKind::Vertical: return d;
      case GlyphKind::Bumper: case GlyphKind::Trigger: return shoulderWidth(g, l);
      case GlyphKind::Bumpers: case GlyphKind::Triggers: return shoulderWidth(g, pairPart(l, 0)) + PAIR_GAP + shoulderWidth(g, pairPart(l, 1));
      default: break;
    }
  } else {
    if (kind == GlyphKind::Face || kind == GlyphKind::Center) return d;
    if (kind == GlyphKind::Horizontal) return 40 * d / 24;
  }
  return gfx::textWidth(g, ui::F_TINY, l) + 18;
}

// ---- Botões do 360: esferas e peças com aro escuro, corpo em degradê e um brilho na metade de cima.
static Color shade(Color c, float t) { return t >= 0 ? ui::mix(c, rgb(0xffffff), t) : ui::mix(c, rgb(0x000000), -t); }
static void glossy(gfx::Gfx& g, float x, float y, float w, float h, Color base, float r) {
  const float k = h / 24;
  gfx::rect(g, x, y, w, h, shade(base, -.62f), r);
  gfx::vgrad(g, x + k, y + k, w - 2 * k, h - 2 * k, shade(base, .28f), shade(base, -.20f), r - k);
  const float inset = r * .30f + 1.5f * k;
  gfx::vgrad(g, x + inset, y + 2 * k, w - 2 * inset, h * .42f, {1, 1, 1, .60f}, {1, 1, 1, .05f}, h * .21f);
}
// A letra branca com um contorno de 1 px escuro: lê em cima do verde e do amarelo, que sozinhos não dão contraste com o branco.
static void outlined(gfx::Gfx& g, const std::string& s, float cx, float y, Color ink, Color edge) {
  for (const auto& o : {std::pair<float, float>{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {0, 2}}) gfx::text(g, ui::F_TINY, s, cx + o.first, y + o.second, edge, 1);
  gfx::text(g, ui::F_TINY, s, cx, y, ink, 1);
}
static const Color BALL_A = rgb(0x4fae1c), BALL_B = rgb(0xdb3a2f), BALL_X = rgb(0x2f74da), BALL_Y = rgb(0xf0b10d), BALL_GRAY = rgb(0xb4b9bf),
                   BUMPER = rgb(0xc3c8ce), TRIGGER = rgb(0x4c5158), PAD_DIM = rgb(0x8b9199), PAD_LIT = rgb(0xe6e9ec), PAD_ARROW = rgb(0x24272c);
// A cruz do direcional com as pontas do eixo em uso acesas e as setas nelas.
static void dpad(gfx::Gfx& g, float x, float y, float d, bool horizontal) {
  const float t = d * .42f, k = d / 24, r = d * .12f, cx = x + d / 2, cy = y + d / 2;
  const Color edge = shade(PAD_DIM, -.62f);
  gfx::rect(g, x, cy - t / 2, d, t, edge, r); gfx::rect(g, cx - t / 2, y, t, d, edge, r);
  gfx::rect(g, x + k, cy - t / 2 + k, d - 2 * k, t - 2 * k, PAD_DIM, r - k); gfx::rect(g, cx - t / 2 + k, y + k, t - 2 * k, d - 2 * k, PAD_DIM, r - k);
  if (horizontal) gfx::rect(g, x + k, cy - t / 2 + k, d - 2 * k, t - 2 * k, PAD_LIT, r - k);
  else gfx::rect(g, cx - t / 2 + k, y + k, t - 2 * k, d - 2 * k, PAD_LIT, r - k);
  const float a = d * .19f, e = d * .08f;  // meia largura das setas e o recuo da ponta
  if (horizontal) {
    gfx::triangle(g, x + e, cy, x + e + a * 1.1f, cy - a, x + e + a * 1.1f, cy + a, PAD_ARROW);
    gfx::triangle(g, x + d - e, cy, x + d - e - a * 1.1f, cy - a, x + d - e - a * 1.1f, cy + a, PAD_ARROW);
  } else {
    gfx::triangle(g, cx, y + e, cx - a, y + e + a * 1.1f, cx + a, y + e + a * 1.1f, PAD_ARROW);
    gfx::triangle(g, cx, y + d - e, cx - a, y + d - e - a * 1.1f, cx + a, y + d - e - a * 1.1f, PAD_ARROW);
  }
}
static float glyph360(gfx::Gfx& g, float x, float y, const std::string& l) {
  const float d = glyphD(g), textY = y + (d - g.fonts[ui::F_TINY].lineH) / 2 + 1;
  const GlyphKind kind = glyphKind(l);
  switch (kind) {
    case GlyphKind::Face: {
      const Color base = l == "A" ? BALL_A : l == "B" ? BALL_B : l == "X" ? BALL_X : BALL_Y;
      glossy(g, x, y, d, d, base, d / 2);
      outlined(g, l, x + d / 2, textY, rgb(0xffffff), shade(base, -.72f));
      return d;
    }
    case GlyphKind::Center: {  // Back (◀) e Start (▶): botões cinza pequenos do meio do controle
      glossy(g, x, y, d, d, BALL_GRAY, d / 2);
      const float cx = x + d / 2, cy = y + d / 2, h = d * .22f, w = d * .30f, dir = l == "Menu" ? 1.f : -1.f;
      gfx::triangle(g, cx + dir * w * .55f, cy, cx - dir * w * .45f, cy - h, cx - dir * w * .45f, cy + h, PAD_ARROW);
      return d;
    }
    case GlyphKind::Horizontal: case GlyphKind::Vertical: dpad(g, x, y, d, kind == GlyphKind::Horizontal); return d;
    case GlyphKind::Bumper: case GlyphKind::Trigger: {
      const float w = shoulderWidth(g, l);
      if (kind == GlyphKind::Bumper) { glossy(g, x, y, w, d, BUMPER, d * .34f); gfx::text(g, ui::F_TINY, l, x + w / 2, textY, rgb(0x15181c), 1); }
      else { glossy(g, x, y, w, d, TRIGGER, d * .28f); gfx::text(g, ui::F_TINY, l, x + w / 2, textY, rgb(0xf4f5f6), 1); }
      return w;
    }
    case GlyphKind::Bumpers: case GlyphKind::Triggers: {
      const std::string a = pairPart(l, 0), b = pairPart(l, 1);
      const float first = glyph360(g, x, y, a);
      return first + PAIR_GAP + glyph360(g, x + first + PAIR_GAP, y, b);
    }
    default: {
      const float w = glyphWidth(g, l);
      glossy(g, x, y, w, d, BUMPER, d / 2);
      gfx::text(g, ui::F_TINY, l, x + w / 2, textY, rgb(0x15181c), 1);
      return w;
    }
  }
}
static float buttonGlyph(gfx::Gfx& g, float x, float y, const char* label, Color c) {
  if (ui::buttons360) return glyph360(g, x, y, label);
  const Color body = rgb(0x18181b), ring = ui::alpha(rgb(0xffffff), 0.22f);
  float d=glyphD(g), k=d/24;
  float textY=y+(d-g.fonts[ui::F_TINY].lineH)/2+1;
  std::string l = label;
  const K buttons[] = {K::BtnA, K::BtnB, K::BtnX, K::BtnY, K::BtnView, K::BtnMenu, K::BtnShoulders, K::BtnTriggers, K::BtnHorizontal, K::BtnVertical};
  for (K key : buttons) if (l == i18n::get(i18n::Lang::EN, key)) { label = i18n::get(i18n::Lang::EN, key); break; }
  if (l == i18n::get(i18n::Lang::EN, K::BtnHorizontal)) {
    gfx::rect(g, x, y, 40*k, d, ring, d/2);
    gfx::rect(g, x + 1.2f*k, y + 1.2f*k, 37.6f*k, 21.6f*k, body, 10.8f*k);
    gfx::triangle(g, x + 9*k, y + 12*k, x + 15*k, y + 7*k, x + 15*k, y + 17*k, XG);
    gfx::triangle(g, x + 31*k, y + 12*k, x + 25*k, y + 7*k, x + 25*k, y + 17*k, XG);
    return 40*k;
  }
  if (l == "A" || l == "B" || l == "X" || l == "Y") {
    gfx::rect(g, x, y, d, d, ring, d/2);
    gfx::rect(g, x + 1.2f*k, y + 1.2f*k, 21.6f*k, 21.6f*k, body, 10.8f*k);
    gfx::text(g, ui::F_TINY, label, x + d/2, textY, c, 1);
    return d;
  }
  if (l == "View" || l == "Menu") {
    gfx::rect(g, x, y, d, d, ring, d/2);
    gfx::rect(g, x + 1.2f*k, y + 1.2f*k, 21.6f*k, 21.6f*k, body, 10.8f*k);
    Color w = rgb(0xf4f4f5);
    if (l == "Menu") for (int i = 0; i < 3; i++) gfx::rect(g, x + 7*k, y + (7.5f+i*4)*k, 10*k, 1.6f*k, w, 0.8f*k);
    else { gfx::rect(g, x + 6*k, y + 6*k, 8*k, 7*k, w, 1.2f*k); gfx::rect(g, x + 7.3f*k, y + 7.3f*k, 5.4f*k, 4.4f*k, body, 0.5f*k);
           gfx::rect(g, x + 10*k, y + 10*k, 8*k, 7*k, w, 1.2f*k); gfx::rect(g, x + 11.3f*k, y + 11.3f*k, 5.4f*k, 4.4f*k, body, 0.5f*k); }
    return d;
  }
  float w = gfx::textWidth(g, ui::F_TINY, label) + 18;
  gfx::rect(g, x, y, w, d, ring, d/2);
  gfx::rect(g, x + 1.2f, y + 1.2f, w - 2.4f, d - 2.4f, body, d/2 - 1.2f);
  gfx::text(g, ui::F_TINY, label, x + w / 2, textY, rgb(0xf4f4f5), 1);
  return w;
}
// `ink` troca a cor do rótulo (o player, sobre o vídeo, usa um tom mais claro que o cinza das outras telas).
static float hint(gfx::Gfx& g, float x, float y, const char* btn, Color bc, const char* label, Color ink = ui::MUTED, int font = ui::F_SMALL) {
  float w = buttonGlyph(g, x, y, btn, bc);
  return x + w + 8 + gfx::text(g, font, label, x + w + 8, y + (glyphD(g) - g.fonts[font].lineH) / 2, ink) + 26;
}
// Dica do mapa único (controls.hpp): botão e rótulo vêm da tabela do contexto; `text` troca o rótulo (ex.: "Tocar tudo").
// A ação sem botão no contexto não desenha nada e devolve o x. A 2ª metade de um par (RB, RT) não tem dica própria.
static float ctlHint(gfx::Gfx& g, float x, float y, ctl::Ctx c, ctl::Act a, i18n::Lang lang, K text = K::None, Color ink = ui::MUTED, int font = ui::F_SMALL) {
  ctl::Btn b = ctl::button(c, a);
  if (b == ctl::Btn::Count || ctl::pairSecond(a)) return x;
  const char* glyph = ctl::glyphLabel(b);
  Color color = b == ctl::Btn::A ? XA : b == ctl::Btn::B ? XB : b == ctl::Btn::X ? XX : b == ctl::Btn::Y ? XY : XG;
  return hint(g, x, y, glyph, color, i18n::get(lang, text != K::None ? text : ctl::label(a)), ink, font);
}
// Largura que `ctlHint` ocupa (0 se a ação não tem dica no contexto): o rodapé usa para decidir o que cabe antes de desenhar.
static float ctlHintWidth(gfx::Gfx& g, ctl::Ctx c, ctl::Act a, i18n::Lang lang, K text = K::None, int font = ui::F_SMALL) {
  ctl::Btn b = ctl::button(c, a);
  if (b == ctl::Btn::Count || ctl::pairSecond(a)) return 0;
  const char* glyph = ctl::glyphLabel(b);
  return glyphWidth(g, glyph) + 8 + gfx::textWidth(g, font, i18n::get(lang, text != K::None ? text : ctl::label(a))) + 26;
}
// Uma fileira de dicas, na ordem dada.
[[maybe_unused]] static float ctlFooter(gfx::Gfx& g, float x, float y, ctl::Ctx c, i18n::Lang lang, std::initializer_list<ctl::Act> acts) {
  for (ctl::Act a : acts) x = ctlHint(g, x, y, c, a, lang);
  return x;
}

// Marca: o logo "Órbita" (anel fino em degradê em volta do play) com o nome ao lado; o "360" no fim sai em peso leve.
// Padrão: "Tube360" com play em círculo. marca.txt ao lado do .xex troca: 1ª linha o nome, 2ª linha "retangulo" para o
// play num retângulo arredondado.
static bool brandRect = false;
static std::string brandName = "Tube360";
static float wordmark(gfx::Gfx& g, float x, float y, float a, Color bg) {
  const float d = 40;
  gfx::rectGrad(g, x, y, d, d, ui::alpha(rgb(0xffffff), 0.9f * a), ui::alpha(rgb(0xffffff), 0.12f * a), ui::alpha(rgb(0xff0033), 0.95f * a),
                ui::alpha(rgb(0xffffff), 0.12f * a), d / 2);
  gfx::rect(g, x + 1.5f, y + 1.5f, d - 3, d - 3, bg, d / 2 - 1.5f);
  if (brandRect) {
    float pw = 25, ph = 17.5f, px = x + (d - pw) / 2, py = y + (d - ph) / 2;
    gfx::rect(g, px, py, pw, ph, ui::alpha(rgb(0xff0033), a), 5);
    gfx::triangle(g, px + pw * 0.40f, py + ph * 0.28f, px + pw * 0.40f, py + ph * 0.72f, px + pw * 0.67f, py + ph * 0.5f, ui::alpha(rgb(0xffffff), a));
  } else {
    float c = 22, cx = x + (d - c) / 2, cy = y + (d - c) / 2;
    gfx::rectGrad(g, cx, cy, c, c, ui::alpha(ui::A2, a), ui::alpha(ui::A1, a), ui::alpha(ui::A1, a), ui::alpha(ui::A1, a), c / 2);
    gfx::triangle(g, cx + c * 0.38f, cy + c * 0.27f, cx + c * 0.38f, cy + c * 0.73f, cx + c * 0.75f, cy + c * 0.5f, ui::alpha(rgb(0xffffff), a));
  }
  float tx = x + d + 14;
  std::string main = brandName, tail;
  if (main.size() > 3 && main.compare(main.size() - 3, 3, "360") == 0) { tail = "360"; main.resize(main.size() - 3); }
  bool gap = !main.empty() && main.back() == ' ';
  while (!main.empty() && main.back() == ' ') main.pop_back();
  float w = gfx::text(g, ui::F_LOGO, main, tx, y + 4, ui::alpha(ui::TEXT, a));
  float w2 = tail.empty() ? 0 : gfx::text(g, ui::F_LOGOL, tail, tx + w + (gap ? 12 : 4), y + 4, ui::alpha(ui::TEXT, 0.85f * a), 0, gap ? 3 : 1);
  return d + 14 + w + 12 + w2;
}

// Ícones do Phosphor (icons.hpp): atlas branco com o alfa do SVG, tingido na hora. big = 48 px, senão 24 px; desenhados
// no tamanho exato do atlas e em pixel inteiro, para não borrar.
static gfx::Tex iconTex;
static void loadIcons(gfx::Gfx& g) {
  std::vector<unsigned char> rgba((size_t)icons::W * icons::H * 4, 255);
  for (int i = 0; i < icons::W * icons::H; i++) rgba[(size_t)i * 4 + 3] = icons::ALPHA[i];
  iconTex = gfx::makeImage(g, icons::W, icons::H, VK_FORMAT_R8G8B8A8_UNORM, true);
  gfx::upload(g, iconTex, rgba.data(), rgba.size());
}
static void glyph(gfx::Gfx& g, int which, bool big, float x, float y, Color c) {
  int row=(g.scale > 1 ? 2 : 0) + (big ? 0 : 1), top=0;
  for (int i=0;i<row;++i) top+=icons::SIZES[i];
  const float s = (float)icons::SIZES[row], u = (float)(which * icons::CELL), v = (float)top;
  gfx::imagePart(g, iconTex, std::round(x), std::round(y), s / std::max(1.f,g.scale), s / std::max(1.f,g.scale), u / icons::W, v / icons::H, (u + s) / icons::W, (v + s) / icons::H, c);
}

// O UV usa a linha do peso escolhido; o tamanho do quad é o da rasterização vezes `k` (a barra cresce com o tamanho do texto).
// Há duas rasterizações (1x e 1,5x): escolhe a que fica mais perto do tamanho físico final, para não esticar o ícone pequeno.
static void playerIcon(gfx::Gfx& g, icons::PlayerIcon iconId, float cx, bool focused, bool marked = false, float k = 1, float cy = 666) {
  int level = g.scale * k > 1.2f ? 1 : 0;
  const auto& sprite = icons::PLAYER[level][iconId];
  float size = sprite.size / (level ? 1.5f : 1.f) * k, y = focused || marked ? icons::FILL_Y[level] : icons::REGULAR_Y[level];
  if (focused) gfx::rect(g, cx - 22 * k, cy - 22 * k, 44 * k, 44 * k, rgb(0xf4f4f5), 22 * k);
  gfx::imagePart(g, iconTex, cx - size / 2, cy - size / 2, size, size,
      float(sprite.x) / icons::W, y / icons::H, float(sprite.x + sprite.size) / icons::W, (y + sprite.size) / icons::H,
      focused ? ui::INK : rgb(0xf4f4f5));
}

// Dica do ícone em foco, acima da ilha (`top` = borda de cima dela); a altura vem das fontes, não de números fixos.
static void playerTip(gfx::Gfx& g, float cx, const PlayerText& label, const PlayerText& value, bool transport, float top = 640) {
  const float lh = g.fonts[ui::F_CARD].lineH, vh = g.fonts[ui::F_DETAIL].lineH;
  float w = std::max(label.width, value.width) + 24, h = transport || value.text.empty() ? lh + 12 : lh + vh + 20;
  float x = std::clamp(cx - w / 2, 32.f, ui::W - 32 - w), y = top - (transport ? 4 : 8) - h;
  gfx::rect(g, x, y, w, h, ui::alpha(rgb(0x18181b), 0.94f), 10);
  gfx::text(g, ui::F_CARD, label.text, x + w / 2, y + 6, ui::TEXT, 1);
  if (!value.text.empty()) gfx::text(g, ui::F_DETAIL, value.text, x + w / 2, y + 6 + lh + 6, ui::MUTED, 1);
}

// A mesma dica, à direita de x e centrada na altura cy (o botão de pausar, ao lado da sua ilha).
static void playerTipBeside(gfx::Gfx& g, float x, float cy, const PlayerText& label) {
  const float w = label.width + 24, h = g.fonts[ui::F_CARD].lineH + 12;
  gfx::rect(g, x, cy - h / 2, w, h, ui::alpha(rgb(0x18181b), 0.94f), 10);
  gfx::text(g, ui::F_CARD, label.text, x + w / 2, cy - h / 2 + 6, ui::TEXT, 1);
}

// Ícones desenhados com formas (24 px), centrados em (cx, cy).
static void icon(gfx::Gfx& g, int which, float cx, float cy, Color c, Color bg) {
  if (which == 0) {  // início: casa
    gfx::triangle(g, cx - 12, cy - 1, cx, cy - 12, cx + 12, cy - 1, c);
    gfx::rect(g, cx - 8, cy - 2, 16, 13, c, 2);
    gfx::rect(g, cx - 3, cy + 3, 6, 8, bg, 1);
  } else if (which == 1) {  // buscar: lupa
    gfx::rect(g, cx - 11, cy - 11, 17, 17, c, 8.5f);
    gfx::rect(g, cx - 8, cy - 8, 11, 11, bg, 5.5f);
    gfx::triangle(g, cx + 2, cy + 5, cx + 5, cy + 2, cx + 12, cy + 9, c);
    gfx::triangle(g, cx + 2, cy + 5, cx + 12, cy + 9, cx + 9, cy + 12, c);
  } else if (which == 2) {  // celular
    gfx::rect(g, cx - 8, cy - 12, 16, 24, c, 4);
    gfx::rect(g, cx - 5.5f, cy - 9, 11, 16, bg, 2);
    gfx::rect(g, cx - 2, cy + 8, 4, 2, bg, 1);
  } else if (which == 3) {  // engrenagem: aro e oito dentes
    for (int i = 0; i < 8; i++) {
      float a = i * 6.2831853f / 8;
      gfx::rect(g, cx + std::cos(a) * 10 - 3, cy + std::sin(a) * 10 - 3, 6, 6, c, 1.5f);
    }
    gfx::rect(g, cx - 10, cy - 10, 20, 20, c, 10);
    gfx::rect(g, cx - 4, cy - 4, 8, 8, bg, 4);
  } else if (which == 5) {
    gfx::rect(g, cx + 4, cy - 12, 3, 20, c, 1); gfx::rect(g, cx - 4, cy - 12, 11, 4, c, 1);
    gfx::rect(g, cx - 8, cy + 2, 14, 9, c, 4.5f);
  } else if (which == 6) {
    for (int i = 0; i < 3; i++) gfx::rect(g, cx - 12 + i * 8, cy - 11, 5, 22, c, 1);
  } else if (which == 7) {
    gfx::rect(g, cx - 11, cy - 7, 22, 17, c, 3); gfx::rect(g, cx - 7, cy - 12, 14, 2, c, 1);
    gfx::triangle(g, cx - 3, cy - 3, cx - 3, cy + 6, cx + 5, cy + 1.5f, bg);
  } else {  // sair: liga/desliga
    gfx::rect(g, cx - 11, cy - 10, 22, 22, c, 11);
    gfx::rect(g, cx - 8, cy - 7, 16, 16, bg, 8);
    gfx::rect(g, cx - 4.5f, cy - 13, 9, 9, bg, 0);
    gfx::rect(g, cx - 1.5f, cy - 13, 3, 11, c, 1.5f);
  }
}

// Recorte retangular em coordenadas lógicas, só dentro do escopo: a fileira ou a lista que desliza passa pela borda da área sem sujar o que está fora
// (o recorte vale para todos os desenhos, texto e imagem inclusive). Só se abre com a lista em movimento; parada, nada muda no quadro.
struct Clip {
  gfx::Gfx& g;
  Clip(gfx::Gfx& gfx, float x, float y, float w, float h) : g(gfx) {
    const float x0 = std::max(0.f, std::floor(x * g.scaleX + g.insetX)), y0 = std::max(0.f, std::floor(y * g.scale + g.insetY));
    const float x1 = std::min((float)g.extent.width, std::ceil((x + w) * g.scaleX + g.insetX)), y1 = std::min((float)g.extent.height, std::ceil((y + h) * g.scale + g.insetY));
    g.scissor[0] = (uint32_t)x0; g.scissor[1] = (uint32_t)y0; g.scissor[2] = (uint32_t)std::max(1.f, x1 - x0); g.scissor[3] = (uint32_t)std::max(1.f, y1 - y0);
  }
  ~Clip() { g.scissor[0] = g.scissor[1] = g.scissor[2] = g.scissor[3] = 0; }
  Clip(const Clip&) = delete; Clip& operator=(const Clip&) = delete;
};

// Fileira rolável na horizontal (prateleira do Início, Shorts): `first` é a 1ª coluna que o foco deixa à vista e salta de uma em uma; o desenho
// anda até ela por tempo. `from` é a 1ª coluna a desenhar e `shift` quantos pixels ela fica à esquerda do lugar de repouso; parada, from == first e shift == 0.
struct Slide { int from; float shift; bool moving; };
static Slide slideRow(ItemGrid::GridRow& row, int first, float pitch) {
  if (!row.slid) { row.slide = (float)first; row.slid = true; }
  row.slide = row.slideGlide.step(row.slide, (float)first, 1.f);
  if (std::fabs(row.slide - (float)first) <= .002f) { row.slide = (float)first; return {first, 0.f, false}; }
  const int from = std::max(0, (int)std::floor(row.slide));
  return {from, (row.slide - (float)from) * pitch, true};
}

static void spinner(gfx::Gfx& g, float cx, float cy, float r, double t) {
  for (int i = 0; i < 12; i++) {
    float a = (float)(i / 12.0 * 6.2831853 + t * 4.5);
    float k = (float)i / 11.f;
    Color c = ui::mix(ui::A1, ui::A2, k); c.a = 0.15f + 0.85f * k;
    gfx::rect(g, cx + std::cos(a) * r - 4, cy + std::sin(a) * r - 4, 8, 8, c, 4);
  }
}

// Esqueleto de carregamento (como o YouTube TV): cartões cinza no molde do cartão real (miniatura de raio 12, duas barras de texto) no lugar do spinner.
// O brilho é uma onda diagonal que só muda a COR do bloco: nenhum pixel a mais é escrito por quadro, e o relógio manda (`t` em segundos), não o quadro.
static void skeletonCard(gfx::Gfx& g, float x, float y, float w, float h, double t, float phase, float bottom) {
  if (y + 8 >= bottom) return;
  const float glow = 0.5f + 0.5f * std::sin((float)(t * 3.2) - phase);
  gfx::rect(g, x, y, w, std::min(h, bottom - y), ui::mix(ui::SURFACE, ui::SURFACE2, 0.18f + 0.55f * glow), 12);
  const Color bar = ui::mix(ui::SURFACE, ui::SURFACE2, 0.12f + 0.4f * glow);
  const float ty = y + h + 16;
  if (ty + 16 < bottom) gfx::rect(g, x, ty, w * 0.92f, 16, bar, 8);
  if (ty + 40 < bottom) gfx::rect(g, x, ty + 26, w * 0.60f, 14, bar, 7);
}
// Grade de esqueletos: `rowH` é a altura de uma fileira (miniatura + bloco de texto), como a do cartão real, para o conteúdo entrar no mesmo lugar.
static void skeletonGrid(gfx::Gfx& g, int cols, float x0, float top, float cw, float th, float gap, float rowH, double t, float bottom) {
  for (int row = 0; top + row * rowH < bottom; ++row)
    for (int col = 0; col < cols; ++col) skeletonCard(g, x0 + col * (cw + gap), top + row * rowH, cw, th, t, 0.9f * (float)col + 0.7f * (float)row, bottom);
}

// ---------------------------------------------------------------- cartões
// Miniatura recortada para o formato do cartão (retrato para Shorts, quadrada para música); sem imagem, um bloco liso (cortado pela borda de baixo, ele esmaece).
// Chave de cache e pedido da foto redonda de diâmetro w (lógico): "^lado:endereço". O lado é o menor degrau de {48, 80, 128, 180} que cobre
// ~1,25× o tamanho físico: poucos degraus para a mesma foto (cabeçalho, faixa de inscrições, busca) cair numa vaga só em cada saída.
static std::string avatarKey(const gfx::Gfx& g, const Thumbs& thumbs, float w, const std::string& id, int* sideOut = nullptr) {
  const int phys = (int)std::lround(w * std::max(g.scaleX, g.scale) * 1.25f), cap = std::min(thumbs.width, thumbs.height) & ~1;
  int side = cap;
  for (int step : {48, 80, 128, 180}) if (phys <= step) { side = step; break; }
  side = std::min(side, cap);
  if (sideOut) *sideOut = side;
  return "^" + std::to_string(side) + ":" + id;
}
// Avatar (round): sempre um círculo de diâmetro min(w,h), centrado na caixa; a caixa 16:9 de um canal na grade não vira pílula esticada.
// A foto vem do Worker já recortada em círculo (alfa por cobertura, na CPU, ver roundAvatar) no lado ≈ 1,25× o tamanho físico, pedida com a
// chave "^lado:endereço"; o desenho é só a textura (sem distância assinada no shader). Sem a foto ainda, o bloco liso redondo de sempre.
static void artwork(gfx::Gfx& g, Thumbs& thumbs, Worker& worker, const std::string& id, uint64_t frame, float x, float y, float w, float h, bool square = false, bool round = false, bool direct = false, bool portrait = false, float bottom = 1e9f) {
  if (round && w != h) {
    const float d = std::min(w, h);
    artwork(g, thumbs, worker, id, frame, x + (w - d) / 2, y + (h - d) / 2, d, d, square, round, direct, portrait, bottom);
    return;
  }
  float visibleH=std::min(h,bottom-y);
  if (visibleH <= 0) return;
  if (visibleH == h && musicShortcutArt(g,id,x,y,w,h)) return;
  float radius = round ? w / 2 : square ? 6 : 12;
  if (round && !direct && !id.empty()) {
    int side = 0;
    if (const auto* c = thumbs.get(worker, avatarKey(g, thumbs, w, id, &side), frame)) {
      const float W = (float)thumbs.width, H = (float)thumbs.height, u0 = ((W - side) / 2) / W, v0 = ((H - side) / 2) / H, u1 = u0 + side / W, v1 = v0 + side / H;
      const float q = w * side / (side - 4), qx = x - (q - w) / 2, qy = y - (q - w) / 2, shown = std::min(q, bottom - qy);  // o círculo tem 2 texels de folga por lado
      if (shown > 0) gfx::imagePart(g, c->tex, qx, qy, q, shown, u0, v0, u1, v0 + (v1 - v0) * shown / q, {1,1,1,1});
    } else gfx::rect(g, x, y, w, visibleH, ui::SURFACE2, radius);  // visibleH < h: o bloco fica cortado pela borda de baixo
    return;
  }
  const auto* s = id.empty() ? nullptr : thumbs.get(worker, id, frame, direct);
  if (s) {
    float crop = portrait ? (float)thumbs.height / thumbs.width * 9/16 : square ? (float)thumbs.height / thumbs.width : 1;
    if (visibleH < h) gfx::imagePart(g,s->tex,x,y,w,visibleH,.5f-crop/2,0,.5f+crop/2,visibleH/h,{1,1,1,1});
    else gfx::image(g, s->tex, x, y, w, h, radius, {1,1,1,1}, crop);
  } else if (visibleH >= h) gfx::rect(g, x, y, w, visibleH, ui::SURFACE2, radius);
  else gfx::vgrad(g, x, y, w, visibleH, ui::SURFACE2, ui::alpha(ui::SURFACE2, 0));  // cortado pela borda de baixo e sem imagem: esmaece até o fundo (uma tira cinza lisa parecia defeito)
}

// ---- Cartão de vídeo (API da F61, usada por Home, coleções, busca, canal e player) ----
// CardMeta é tudo o que um cartão mostra. Campos que a tela não tem ficam no padrão e a peça não desenha nada para eles.
//   duration: segundos (0 ou menos = desconhecida, sem selo); live: selo vermelho "AO VIVO", só com a marca de live
//   progress: 0 a 1 (barra vermelha no pé da miniatura; 0 = sem barra)
//   members:  selo "Só para membros" verde com estrela na LINHA DE BAIXO, nunca na miniatura (decisão do Pedro)
//   verified: marca de verificado ao lado do canal (a F62 preenche); date: "há 2 dias" etc. (vazio = some)
struct CardMeta {
  std::string title, channel, views, date;
  int duration = 0;   // segundos; 0 ou menos = sem selo de duração
  bool live = false;  // só com marca de transmissão ao vivo (duração 0 é "desconhecida", não "ao vivo")
  float progress = 0;
  yt::Membership members = yt::Membership::None;
  bool verified = false;
};

// Selo de duração (ou AO VIVO) no canto da miniatura; (ix,iy,w,h) é o retângulo da miniatura.
static void cardDuration(gfx::Gfx& g, i18n::Lang lang, int duration, bool live, float ix, float iy, float w, float h) {
  if ((duration <= 0 && !live) || iy + h > ui::bottom) return;
  std::string d = live ? i18n::get(lang, K::Live) : fmtTime(duration);
  float dw = gfx::textWidth(g, ui::F_TINY, d) + 12, badgeH = ui::large ? 36 : 20, badgeY = iy + h - badgeH - 7;
  gfx::rect(g, ix + w - dw - 7, badgeY, dw, badgeH, live ? ui::A1 : Color{0,0,0,.8f}, 5);
  gfx::text(g, ui::F_TINY, d, ix + w - dw / 2 - 7, badgeY + (badgeH - g.fonts[ui::F_TINY].size) / 2, rgb(0xffffff), 1);
}

// Selo "Privado" / "Não listado" no canto de cima da miniatura (cartões de "Seus vídeos"); o canto de baixo é da duração.
static void cardPrivacy(gfx::Gfx& g, i18n::Lang lang, const std::string& privacy, float ix, float iy, float w, float h) {
  if (privacy.empty() || iy + h > ui::bottom) return;
  std::string label = i18n::get(lang, privacy == "private" ? K::BadgePrivate : K::BadgeUnlisted);
  float dw = gfx::textWidth(g, ui::F_TINY, label) + 14, badgeH = ui::large ? 36 : 22, bx = g.rtlText ? ix + w - dw - 7 : ix + 7, by = iy + 7;
  gfx::rect(g, bx, by, dw, badgeH, {0,0,0,.82f}, 5);
  gfx::text(g, ui::F_TINY, label, bx + dw / 2, by + (badgeH - g.fonts[ui::F_TINY].size) / 2, rgb(0xffffff), 1);
}

// Miniatura + barra de andamento + duração. A miniatura é pedida em HD e reduzida ao tamanho do cartão pelo Worker.
static void cardThumb(gfx::Gfx& g, Thumbs& thumbs, Worker& worker, uint64_t frame, i18n::Lang lang, const std::string& id, const CardMeta& m,
                      bool direct, bool shorts, float ix, float iy, float w, float h, bool focused = false) {
  artwork(g, thumbs, worker, id, frame, ix, iy, w, h, false, false, direct, shorts, ui::bottom);
  // Prévia animada do cartão em foco (card_preview.hpp): só vídeo comum inteiro na tela; a barra de andamento e a duração ficam por cima.
  if (focused && !shorts && cardpreview::active && id.size() == 11 && iy + h <= ui::bottom) cardpreview::active->overlay(g, id, ix, iy, w, h, SDL_GetTicks());
  if (m.progress > 0 && !m.live && iy + h <= ui::bottom) {  // ao vivo não tem andamento: o histórico da conta traz 100 para a live vista
    gfx::rect(g, ix + 4, iy + h - 5, w - 8, 4, {0,0,0,.6f}, 2);
    gfx::rect(g, ix + 4, iy + h - 5, std::max(4.f, (w - 8) * std::clamp(m.progress, 0.f, 1.f)), 4, ui::A1, 2);
  }
  if (!shorts) cardDuration(g, lang, m.duration, m.live, ix, iy, w, h);
}

// Texto do cartão: título (até 2 linhas), canal (+ verificado), visualizações · data e a linha de membros. Devolve o y logo abaixo.
// ty = topo do título; w = largura; titleFont/metaFont = fontes (Shorts usam as menores).
static float cardText(gfx::Gfx& g, i18n::Lang lang, const CardMeta& m, float x, float ty, float w, int titleFont, int metaFont, bool focused, bool shorts) {
  for (const auto& line : gfx::wrap(g, titleFont, m.title, w, 2)) {
    if (ty + g.fonts[titleFont].lineH <= ui::bottom) gfx::textBox(g, titleFont, line, x, ty, w, focused ? ui::TEXT : rgb(0xe4e4e7));
    ty += ui::large ? (shorts ? 34 : 31) : shorts ? 27 : 23;
  }
  ty += 3;
  float lh = g.fonts[metaFont].lineH;
  if (ty + lh <= ui::bottom) {
    const float markD = verifiedSize(g, metaFont), mark = m.verified ? markD + 6 : 0;
    std::string tail = m.views.empty() ? "" : m.views;
    if (!m.date.empty()) tail += (tail.empty() ? "" : "  \xC2\xB7  ") + m.date;
    std::string head = m.channel;
    if (!shorts && !tail.empty() && !head.empty()) {
      // canal e "visualizações · data" na mesma linha quando cabem; senão o canal ocupa a linha e o resto desce
      std::string both = head + "  \xC2\xB7  " + tail;
      if (gfx::textWidth(g, metaFont, both) + mark <= w) { head = both; tail.clear(); }
    } else if (shorts && !tail.empty()) { head += (head.empty() ? "" : "  \xC2\xB7  ") + tail; tail.clear(); }
    std::string shown = gfx::ellipsize(g, metaFont, head, w - mark);
    gfx::textBox(g, metaFont, shown, x, ty, w, ui::MUTED);
    if (m.verified) {
      float shownW = gfx::textWidth(g, metaFont, shown), mx = cardRtl(g, shown, metaFont) ? x + w - shownW - 6 - markD : x + shownW + 6;
      verifiedMark(g, mx, verifiedY(g, metaFont, ty, markD), markD, ui::MUTED, ui::BG);
    }
    ty += lh + 2;
    if (!tail.empty() && ty + lh <= ui::bottom) { gfx::textBox(g, metaFont, gfx::ellipsize(g, metaFont, tail, w), x, ty, w, ui::MUTED); ty += lh + 2; }
  }
  if (m.members != yt::Membership::None && ty + g.fonts[ui::F_TINY].lineH <= ui::bottom) { memberLine(g, m.members, lang, x, ty, w); ty += g.fonts[ui::F_TINY].lineH + 2; }
  return ty;
}

// Altura que o texto de um cartão ocupa no pior caso (título de 2 linhas, canal e "views · data" em linhas separadas, linha de membros):
// as fileiras reservam isso para o selo de membros nunca ser cortado, em nenhum modo de fonte.
static float cardTextBlock(gfx::Gfx& g, bool shorts) {
  int metaFont = shorts ? ui::F_TINY : ui::F_SMALL;
  float title = 2 * (ui::large ? (shorts ? 34.f : 31.f) : shorts ? 27.f : 23.f);
  return (shorts ? 16.f : 14.f) + title + 3 + (shorts ? 1 : 2) * (g.fonts[metaFont].lineH + 2) + g.fonts[ui::F_TINY].lineH + 2 + 8;
}
// O mesmo para o cartão das páginas de navegação (título F_KEY em 2 linhas, byline, membros).
static float navTextBlock(gfx::Gfx& g) {
  return 16.f + 2 * (ui::large ? 34.f : 27.f) + 4 + g.fonts[ui::F_CHAN].lineH + 2 + g.fonts[ui::F_TINY].lineH + 2 + 8;
}

// Cartão de vídeo completo: realce de foco, miniatura, andamento, duração e texto. (x,y) é o canto da miniatura em repouso,
// artW×artH o tamanho em repouso, an a animação de foco (0 a 1). Quem desenha em grade usa este; a F62 pode montar o dela com
// cardThumb + cardText.
static void videoCard(gfx::Gfx& g, Thumbs& thumbs, Worker& worker, uint64_t frame, i18n::Lang lang, const std::string& id, const CardMeta& m, bool direct,
                      bool shorts, bool focused, float x, float y, float artW, float artH, float an) {
  float s=shorts ? 1 : 1+.045f*an, w=artW*s, h=artH*s, ix=x-(w-artW)/2, iy=y-(h-artH)/2;
  if (shorts && focused && iy-5<ui::bottom) gfx::rect(g,ix-5,iy-5,w+10,std::min(h+10,ui::bottom-iy+5),ui::TEXT,12);
  else if (!shorts && an>.02f && iy-4<ui::bottom) {
    if (iy-24>=140 && iy+h+32<=ui::bottom) gfx::shadow(g,ix,iy+10,w,h,14,22,.6f*an);
    gfx::rect(g,ix-4,iy-4,w+8,std::min(h+8,ui::bottom-iy+4),ui::alpha(rgb(0xffffff),an),16);
  }
  cardThumb(g, thumbs, worker, frame, lang, id, m, direct, shorts, ix, iy, w, h, focused);
  cardText(g, lang, m, x, y+artH+(shorts ? 16 : 14), artW, shorts ? ui::F_SMALL : ui::F_CARD, shorts ? ui::F_TINY : ui::F_SMALL, focused, shorts);
}

// Cartão de vídeo da Home (fina camada sobre videoCard). progress = local::progress (0 a 1; o histórico local, depois a conta, depois o item).
static void homeCard(gfx::Gfx& g, Thumbs& thumbs, Worker& worker, uint64_t frame, i18n::Lang lang, const Video& v, bool direct, bool shorts,
                     bool focused, float x, float y, float artW, float artH, float an, float progress) {
  CardMeta m; m.title = dearrow::title(v.id, v.title); m.channel = v.channel; m.views = v.views; m.date = v.date; m.members = v.members;
  m.duration = std::max(0, v.dur); m.live = v.live;
  m.progress = progress;
  videoCard(g, thumbs, worker, frame, lang, v.id, m, direct, shorts, focused, x, y, artW, artH, an);
}

// Medidas da grade de uma página de navegação; ao calcular, já monta as linhas e anima a rolagem.
struct NavMetrics { int cols; float cw, art, h, rowH, shortW, shortH, shortHeading, shortRowH, groupH; };
// Altura de uma fileira da grade, com o título do grupo (dia do Histórico) quando ela abre um.
static float navRowHeight(const NavMetrics& m, const ItemGrid::GridRow& row) { return (row.shorts ? m.shortRowH : m.rowH) + (row.heading.empty() ? 0.f : m.groupH); }
static NavMetrics navMetrics(NavDraw& d, float lead = 0) {  // lead: o que fica ACIMA da 1ª fileira e rola junto (o cartão de canal da busca)
  auto& g = d.g; auto& p = d.p;
  NavMetrics m;
  m.cols=ui::columns(d.nav.columnsSetting); m.cw=std::floor((ui::W-200-(m.cols-1)*24)/m.cols); m.art=p.music ? std::min(m.cw,246.f) : m.cw; m.h=p.music ? m.art : m.cw*9/16;
  m.rowH=m.h+(p.kind=="library" ? 28 : navTextBlock(g));
  p.grid(m.cols,d.hideShorts);
  m.shortW=std::min(m.cw*.5f,112.f); m.shortH=m.shortW*16/9; m.shortHeading=std::max(30.f,g.fonts[ui::F_KEY].lineH+8); m.shortRowH=m.shortHeading+m.shortH+(ui::large ? 124 : 100); m.groupH=std::max(40.f,g.fonts[ui::F_KEY].lineH+14);
  float want = 0;
  if (p.zone == 3) { if (p.gridRow() > 0) want = lead; for (int row=0; row<p.gridRow(); ++row) want += navRowHeight(m,p.rows[row]); }
  p.scroll = p.scrollGlide.step(p.scroll, want, m.rowH);
  return m;
}

// Cartão da grade de navegação (coleções, canal, busca e música). A Biblioteca usa o ladrilho com o título sobre a capa.
static void navCard(NavDraw& d, const NavMetrics& m, const NavItem& item, bool shorts, bool focused, float x, float y, float artW, float artH) {
  auto& g = d.g; auto& p = d.p; auto& nav = d.nav;
  auto tr = [&](K k) { return d.tr(k); };
  const float cw = m.cw, art = m.art, h = m.h;
  const float disc = std::min(artW, artH);
  if (focused && y-5 < 646) {
    if (item.type == "channel" || item.type == "artist") {  // avatar: anel redondo (recortado na borda de baixo), não a caixa
      const float rx = x + (artW - disc) / 2 - 5, ry = y + (artH - disc) / 2 - 5;
      if (ry + disc + 10 > 646) {  // cartão cortado embaixo: o mesmo anel, com o recorte da tela
        const float ux = g.scaleX, uy = g.scale;
        g.scissor[0] = (uint32_t)std::max(0.f, std::floor(rx * ux + g.insetX)); g.scissor[1] = (uint32_t)std::max(0.f, std::floor(ry * uy + g.insetY));
        g.scissor[2] = (uint32_t)std::ceil((disc + 10) * ux) + 1; g.scissor[3] = (uint32_t)std::max(1.f, std::ceil((646 - ry) * uy));
        gfx::rect(g, rx, ry, disc + 10, disc + 10, ui::TEXT, disc / 2 + 5);
        g.scissor[0] = g.scissor[1] = g.scissor[2] = g.scissor[3] = 0;
      } else gfx::rect(g, rx, ry, disc + 10, disc + 10, ui::TEXT, disc / 2 + 5);
    } else gfx::rect(g, x - 5, y - 5, artW + 10, std::min(artH+10,646-y+5), ui::TEXT, 12);
  }
  artwork(g, d.thumbs, d.worker, item.image, d.frame, x, y, artW, artH, p.music || item.type == "channel" || item.type == "artist", item.type == "channel" || item.type == "artist", p.direct, shorts, 646);
  if (item.type == "video" && !shorts && !p.music && p.kind != "library") cardDuration(g, d.lang, item.duration, item.duration == 0, x, y, artW, artH);
  if (item.type == "video" && !item.privacy.empty() && !shorts) cardPrivacy(g, d.lang, item.privacy, x, y, artW, artH);
  const float watched=item.type=="video" && item.duration!=0 ? local::progress(nav.local,p.music ? nullptr : nav.marks,item.id,0,item.duration,shorts) : 0.f;
  if(watched>0 && y+artH <= 646){gfx::rect(g,x+4,y+artH-6,artW-8,4,ui::SURFACE2,2);gfx::rect(g,x+4,y+artH-6,std::max(4.f,(artW-8)*watched),4,ui::A1,2);}
  if (p.kind == "library" && !shorts) {
    gfx::vgrad(g, x, y, art, h, {0,0,0,0}, {0,0,0,0.94f}, 12);
    float labelY = y + h - 12 - 27 * item.titleLines.size();
    for (const auto& line : item.titleLines) { gfx::textBox(g, ui::F_KEY, line, x + 12, labelY, art-24, ui::TEXT); labelY += 27; }
    return;
  }
  if (item.image.empty()) {
    K k = item.type == "history" ? K::History : item.type == "later" ? K::WatchLater : item.type == "mixes" ? K::Mixes : item.type == "uploads" ? K::YourVideos : K::Playlists;
    if (y+h/2-12+g.fonts[ui::F_H2].lineH <= 646) gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, tr(k), art - 32), x + 16, y + h / 2 - 12, ui::MUTED);
  }
  float ty = y + artH + 16, textW=shorts ? m.shortW : cw;
  int titleFont=shorts ? ui::F_SMALL : ui::F_KEY, bylineFont=shorts ? ui::F_TINY : ui::F_CHAN;
  // Com o DeArrow ligado e um título da comunidade para este vídeo, a quebra é refeita aqui (as linhas de `format` são do original).
  const std::string& community = item.type == "video" && !p.music ? dearrow::title(item.id, item.title) : item.title;
  const bool swapped = &community != &item.title;
  const std::vector<std::string> communityLines = swapped ? gfx::wrap(g, titleFont, community, textW, 2) : std::vector<std::string>{};
  for (const auto& line : swapped ? communityLines : item.titleLines) {
    if (ty+g.fonts[titleFont].lineH <= 646) gfx::textBox(g, titleFont, line, x, ty, textW, ui::TEXT);
    ty += ui::large ? 34 : 27;
  }
  // Página de canal: "visualizações · data" (a contagem de vídeos, na playlist) no lugar do nome do canal, que já é o título da página.
  // Coluna estreita: as visualizações na linha do canal e a data na linha de baixo (a reserva dos membros), como o cartão da Home; o Short mostra só as visualizações.
  std::string metaLine = item.byline, metaLine2; int metaFont = bylineFont;
  if (p.kind == "channel" && !p.music && (item.type == "video" || item.type == "playlist")) {
    std::string tail = item.views;
    if (!shorts && !item.date.empty()) tail += (tail.empty() ? "" : "  \xC2\xB7  ") + item.date;
    if (!tail.empty()) {
      metaLine = tail;
      if (!shorts && gfx::textWidth(g, metaFont, metaLine) > textW && !item.views.empty() && !item.date.empty() && item.members == yt::Membership::None) { metaLine = item.views; metaLine2 = item.date; }
      metaLine = gfx::ellipsize(g, metaFont, metaLine, textW);
      if (!metaLine2.empty()) metaLine2 = gfx::ellipsize(g, metaFont, metaLine2, textW);
    }
  }
  if (ty+4+g.fonts[metaFont].lineH <= 646) gfx::textBox(g, metaFont, metaLine, x, ty + 4, textW, ui::MUTED);
  if (!metaLine2.empty() && ty+6+2*g.fonts[metaFont].lineH <= 646) gfx::textBox(g, metaFont, metaLine2, x, ty + 6 + g.fonts[metaFont].lineH, textW, ui::MUTED);
  ty += 4 + g.fonts[bylineFont].lineH + 2;
  if (item.members != yt::Membership::None && ty + g.fonts[ui::F_TINY].lineH <= 646) memberLine(g, item.members, d.lang, x, ty, textW);
}

// Fileiras da grade de uma página de navegação (a partir do y = top), com a fileira de Shorts quando existe.
static void navGrid(NavDraw& d, float top, const NavMetrics& m) {
  auto& g = d.g; auto& p = d.p;
  float rowY = top-p.scroll;
  for (auto& row : p.rows) {
    float y=rowY, artW=row.shorts ? m.shortW : m.art, artH=row.shorts ? m.shortH : m.h;
    rowY += navRowHeight(m,row);
    // Pré-carrega as miniaturas das duas fileiras logo abaixo da tela, para já estarem prontas ao rolar (#28).
    if (y >= 646 && y < 646 + 2 * m.rowH && !row.shorts)
      for (int i : row.items) if (!p.items[i].image.empty() && p.items[i].image.rfind("local:",0) && p.items[i].type != "channel" && p.items[i].type != "artist") d.thumbs.get(d.worker, p.items[i].image, d.frame, p.direct);
    if (y < top-2 || y >= 646 - std::min(60.f, m.h * .4f)) continue;  // sem tira de miniatura sobre a barra de dicas
    if (!row.heading.empty()) {
      if (y+g.fonts[ui::F_KEY].lineH <= 646) gfx::textBox(g,ui::F_KEY,gfx::ellipsize(g,ui::F_KEY,row.heading,ui::W-200),136,y,ui::W-200,ui::TEXT);
      y += m.groupH;
    }
    if (p.kind == "library" && !row.shorts && y+m.h > 656) continue;
    int first=0, visible=(int)row.items.size();
    if (row.shorts) {
      if (y+g.fonts[ui::F_KEY].lineH <= 646) gfx::text(g,ui::F_KEY,d.tr(K::ChannelShorts),136,y,ui::TEXT);
      y+=m.shortHeading;
      visible=std::max(1,(int)((ui::W-200+24)/(m.shortW+24)));
      int selected=p.gridRow()>=0 && p.rows[p.gridRow()].shorts ? p.gridPosition() : p.shortColumn;
      first=std::clamp(selected-visible+1,0,std::max(0,(int)row.items.size()-visible));
    }
    Slide slide{first, 0.f, false};
    if (row.shorts) slide = slideRow(row, first, m.shortW + 24);
    std::optional<Clip> clip;
    if (slide.moving) clip.emplace(g, ui::RAIL, y - 14, ui::W - ui::RAIL, artH + 72);
    for (int col=slide.from; col<std::min((int)row.items.size(),std::max(first,slide.from)+visible+(slide.moving ? 1 : 0)); ++col) {
      int i=row.items[col];
      float x = 136 + (col-slide.from) * ((row.shorts ? m.shortW : m.cw) + 24) - slide.shift;
      bool f = d.contentFocus && p.zone == 3 && (int)i == p.sel;
      navCard(d, m, p.items[i], row.shorts, f, x, y, artW, artH);
    }
  }
}

// Abas de uma página (Vídeos/Shorts/Ao vivo/Playlists, Início/Paradas/Mixes...): a ativa sublinhada, a focada em branco.
static void navTabs(NavDraw& d, const K* keys, int count, float x, float tabY) {
  auto& g = d.g; auto& p = d.p;
  for (int i = 0; i < count; i++) {
    K key = keys[i];
    float w = gfx::textWidth(g, ui::F_KEY, d.tr(key)) + 40;
    bool active = i == p.tabSel, focus = d.contentFocus && active && p.zone == 1;
    gfx::rect(g, x, tabY, w, 42, focus ? ui::TEXT : active ? ui::SURFACE2 : ui::BG, 23);
    gfx::text(g, ui::F_KEY, d.tr(key), x + w / 2, tabY + 11, focus ? ui::INK : ui::TEXT, 1);
    if (active && !focus) gfx::hgrad(g, x + 20, tabY + 43, w - 40, 3, ui::A1, ui::A2, 1.5f);
    x += w + 14;
  }
}

