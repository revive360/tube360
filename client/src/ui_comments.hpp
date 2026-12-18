// Comentários: painel ao lado do vídeo (Short à esquerda; no vídeo normal ele encolhe e segue tocando), lista em que o comentário em foco
// cresce e mostra as ações, e as respostas no mesmo painel. Os dados, a ordem e a rede são do PlayerExtras; aqui ficam entrada e desenho.
// O mapa de botões é o do contexto Comments (controls.hpp): LB RB trocam Principais / Mais recentes, A escolhe, B volta.
#pragma once
#include "ui_context.hpp"
#ifndef __XSDK__
#include "ui_comments_fixture.hpp"
#endif

namespace commentsui {
using yt::extras::Comment;
using yt::extras::Vote;
using yt::extras::Sort;

enum class Action { LIKE, DISLIKE, REPLIES };
enum class Tail { NONE, LOADING, ERROR, MORE };      // linha depois do último comentário
enum class Body { LIST, LOADING, FAILED, EMPTY };    // o que ocupa a lista

// O que o painel mostra neste quadro, lido de PlayerExtras e CommentsUI (a entrada e o desenho olham a mesma foto).
struct Snap {
  bool replies = false, account = false;
  const yt::extras::Comments* data = nullptr;
  const Comment* parent = nullptr;
  CommentsUI::Level* level = nullptr;
  int count = 0, sel = 0;  // sel pode valer count: a linha do fim
  Body body = Body::LOADING;
  Tail tail = Tail::NONE;
  std::vector<Action> actions;
  int action = 0;
};

inline Snap snapshot(UiContext& u) {
  Snap s;
  const auto& page = u.extras.page;
  s.replies = u.extras.repliesOf >= 0 && u.extras.repliesOf < (int)page.items.size();
  s.account = page.account;
  s.data = s.replies ? &u.extras.replies : &page;
  s.parent = s.replies ? &page.items[(size_t)u.extras.repliesOf] : nullptr;
  s.level = s.replies ? &u.commentsUi.replies : &u.commentsUi.list;
  s.count = (int)s.data->items.size();
  const bool loading = s.replies ? u.extras.repliesLoading : u.extras.loading, failed = !s.data->error.empty();
  const bool loaded = s.replies ? u.extras.repliesLoaded : u.extras.loaded;
  if (!s.count) s.body = loading ? Body::LOADING : failed ? Body::FAILED : loaded ? Body::EMPTY : Body::LOADING;
  else {
    s.body = Body::LIST;
    s.tail = loading ? Tail::LOADING : failed ? Tail::ERROR : !s.data->continuation.empty() ? Tail::MORE : Tail::NONE;
  }
  const int last = std::max(0, s.count - 1 + (s.tail != Tail::NONE ? 1 : 0));
  s.sel = std::clamp(s.replies ? s.level->sel : u.extras.selected, 0, last);
  if (!s.count) s.level->top = 0;
  if (s.sel < s.count) {
    const Comment& c = s.data->items[(size_t)s.sel];
    if (s.level->focus != c.id) { s.level->focus = c.id; s.level->action = -1; s.level->line = 0; }
    if (s.account) { s.actions.push_back(Action::LIKE); s.actions.push_back(Action::DISLIKE); }
    const bool canOpen = !s.replies && c.replyCount > 0 && !c.repliesToken.empty();
    if (canOpen) s.actions.push_back(Action::REPLIES);
    const int standard = canOpen ? (int)s.actions.size() - 1 : 0;
    s.action = s.actions.empty() ? 0 : s.level->action < 0 ? standard : std::min(s.level->action, (int)s.actions.size() - 1);
  }
  return s;
}

// ---------------------------------------------------------------- medidas e peças
struct Metrics {
  float k = 1, padY = 12, padX = 14, gap = 14, nameH = 0, lineT = 0, statH = 0, pillH = 0, icon = 22;
};
inline Metrics metrics(gfx::Gfx& g) {
  Metrics m;
  m.k = std::clamp(ui::textScale, 1.f, 1.5f);
  m.nameH = g.fonts[ui::F_CARD].lineH + 2; m.lineT = g.fonts[ui::F_BODY].lineH + 3;
  m.statH = g.fonts[ui::F_SMALL].lineH + 4; m.pillH = g.fonts[ui::F_TINY].lineH + 12; m.icon = 22 * m.k;
  return m;
}

// Ícone do atlas do player (ver playerIcon): a rasterização 1x ou 1,5x que fica mais perto do tamanho final; `flip` espelha (voltar no árabe).
inline void drawIcon(gfx::Gfx& g, icons::PlayerIcon id, float cx, float cy, float k, Color tint, bool fill = false, bool flip = false) {
  const int level = g.scale * k > 1.2f ? 1 : 0;
  const auto& sprite = icons::PLAYER[level][id];
  const float size = sprite.size / (level ? 1.5f : 1.f) * k, y = fill ? icons::FILL_Y[level] : icons::REGULAR_Y[level];
  float u0 = float(sprite.x) / icons::W, u1 = float(sprite.x + sprite.size) / icons::W;
  if (flip) std::swap(u0, u1);
  gfx::imagePart(g, iconTex, cx - size / 2, cy - size / 2, size, size, u0, y / icons::H, u1, (y + sprite.size) / icons::H, tint);
}

inline Color avatarColor(const std::string& name) {
  static const unsigned palette[8] = {0x7ed957, 0x4ea8ff, 0xffd23f, 0xff8a65, 0xc792ea, 0x5eead4, 0xf9a8d4, 0xfdba74};
  unsigned h = 2166136261u;
  for (unsigned char c : name) h = (h ^ c) * 16777619u;
  return rgb(palette[h % 8]);
}
// Primeira letra do nome que a fonte desenha, sem o @ (sem baixar foto): emoji e símbolos sem glifo são pulados, senão o avatar fica vazio.
inline std::string initial(gfx::Gfx& g, int font, const std::string& name) {
  for (size_t i = !name.empty() && name[0] == '@' ? 1 : 0; i < name.size();) {
    const unsigned char c = (unsigned char)name[i];
    const size_t n = std::min(name.size() - i, c >= 0xf0 ? 4 : c >= 0xe0 ? 3 : c >= 0xc0 ? 2 : (size_t)1);
    std::string s = name.substr(i, n);
    i += n;
    if (n == 1 && !std::isalnum(c)) continue;  // "_", "." e afins não são letra de avatar
    if (gfx::textWidth(g, font, s) <= 0) continue;
    if (n == 1) s[0] = (char)std::toupper(c);
    return s;
  }
  return "?";
}

inline std::string repliesLabel(i18n::Lang lang, int64_t n) {
  using K = i18n::Key;
  if (lang == i18n::Lang::AR) return std::string(i18n::get(lang, K::CommentsReplies)) + ": " + std::to_string(n);  // sem concordância de plural
  return std::to_string(n) + " " + i18n::get(lang, n == 1 ? K::CommentsReplyOne : K::CommentsReplyMany);
}

// Uma dica do rodapé: a do mapa único (act != None, botão e rótulo vêm de controls.hpp) ou uma dica solta (setas, que não têm botão no mapa).
struct HintSpec { ctl::Act act = ctl::Act::None; K text = K::None; const char* glyph = ""; };
inline float hintWidth(gfx::Gfx& g, const HintSpec& h, i18n::Lang lang) {
  if (h.act != ctl::Act::None) return ctlHintWidth(g, ctl::Ctx::Comments, h.act, lang, h.text);
  return glyphWidth(g, h.glyph) + 8 + gfx::textWidth(g, ui::F_SMALL, i18n::get(lang, h.text)) + 26;
}
inline float drawHint(gfx::Gfx& g, float x, float y, const HintSpec& h, i18n::Lang lang) {
  if (h.act != ctl::Act::None) return ctlHint(g, x, y, ctl::Ctx::Comments, h.act, lang, h.text);
  return hint(g, x, y, h.glyph, XG, i18n::get(lang, h.text));
}

struct Texts {
  const char* title = "";
  std::string count;
  const char* top = "";
  const char* newest = "";
  std::vector<HintSpec> hints;
};

// Geometria do painel: cabeçalho, lista e rodapé de dicas (que quebra em linhas quando não cabe). A mesma conta serve a entrada e o desenho.
struct Geo {
  display::CommentsLayout box;
  Metrics m;
  float pad = 24, headerH = 0, footerH = 0, listY = 0, listH = 0, itemX = 0, itemW = 0;
  float chipH = 0, chipA = 0, chipB = 0, chipsW = 0, titleW = 0;
  bool chipsBelow = false;
  int focusLines = 3;
  std::vector<std::vector<size_t>> hintRows;
};
inline Geo geometry(gfx::Gfx& g, const display::CommentsLayout& box, bool replies, const Texts& t, i18n::Lang lang) {
  Geo o; o.box = box; o.m = metrics(g);
  const float inner = box.w - 2 * o.pad;
  const float titleLine = g.fonts[ui::F_H2].lineH;
  o.chipH = g.fonts[ui::F_TINY].lineH + 12;
  o.titleW = (replies ? o.m.icon + 14 : 0) + gfx::textWidth(g, ui::F_H2, t.title) + (t.count.empty() ? 0 : 12 + gfx::textWidth(g, ui::F_SMALL, t.count));
  if (!replies) {
    o.chipA = gfx::textWidth(g, ui::F_TINY, t.top) + 32; o.chipB = gfx::textWidth(g, ui::F_TINY, t.newest) + 32;
    o.chipsW = o.chipA + 8 + o.chipB;
    o.chipsBelow = o.titleW + 16 + o.chipsW > inner;
  }
  o.headerH = 22 + std::max(titleLine, o.chipsBelow || replies ? 0.f : o.chipH) + (o.chipsBelow ? 10 + o.chipH : 0) + 10;
  const float d = glyphD(g);
  float x = 0;
  o.hintRows.assign(1, {});
  for (size_t i = 0; i < t.hints.size(); ++i) {
    const float w = hintWidth(g, t.hints[i], lang);
    if (x > 0 && x + w - 26 > inner) { o.hintRows.emplace_back(); x = 0; }
    o.hintRows.back().push_back(i); x += w;
  }
  o.footerH = 10 + (float)o.hintRows.size() * (d + 8) - 8 + 16;
  o.listY = box.y + o.headerH; o.listH = box.h - o.headerH - o.footerH;
  o.itemX = box.x + 16; o.itemW = box.w - 32;
  // Quanto texto do comentário em foco cabe: o resto rola por linha (↑ ↓), sem esconder os vizinhos de vez.
  const float overhead = 2 * o.m.padY + o.m.nameH + 10 + (o.m.k > 1.2f ? 2 * o.m.pillH + 8 : o.m.pillH);  // com texto grande as ações podem quebrar em duas fileiras
  o.focusLines = std::clamp((int)((o.listH * .85f - overhead) / o.m.lineT), 2, 8);
  return o;
}

// ---------------------------------------------------------------- um comentário
enum class Mode { PLAIN, FOCUS, PARENT };
struct ItemOut { float h = 0; int total = 0, shown = 0; };
struct ItemArgs {
  Mode mode = Mode::PLAIN;
  bool small = false, account = false, canOpen = false, rtl = false, paint = true;
  const std::string* threadAuthor = nullptr;  // autor do comentário original: quem responde no próprio tópico leva o selo "Autor"
  int action = 0, line = 0;
  const std::vector<Action>* actions = nullptr;
  i18n::Lang lang = i18n::Lang::EN;
};

struct Pill { Action act; float w; std::string text; };
inline std::vector<Pill> pillsOf(gfx::Gfx& g, const Metrics& m, const Comment& c, const ItemArgs& a, float maxW, std::vector<float>& rowX, std::vector<int>& rowOf) {
  std::vector<Pill> pills;
  if (a.actions) for (Action act : *a.actions) {
    Pill p{act, 0, ""};
    if (act == Action::LIKE) p.text = c.likes;
    else if (act == Action::REPLIES) p.text = repliesLabel(a.lang, c.replyCount);
    p.w = 32 + m.icon + (p.text.empty() ? 0 : 8 + gfx::textWidth(g, ui::F_TINY, p.text)) + (act == Action::REPLIES ? 8 + m.icon * .7f : 0);
    if (p.w > maxW) { p.text = gfx::ellipsize(g, ui::F_TINY, p.text, std::max(20.f, maxW - (p.w - gfx::textWidth(g, ui::F_TINY, p.text)))); p.w = maxW; }
    pills.push_back(std::move(p));
  }
  float x = 0; int row = 0;
  for (auto& p : pills) {
    if (x > 0 && x + p.w > maxW) { ++row; x = 0; }
    rowX.push_back(x); rowOf.push_back(row); x += p.w + 8;
  }
  return pills;
}

// Mede (paint=false) ou desenha um comentário na caixa (x, y, w). A lista usa a medida para rolar sem desenhar fora do painel.
inline ItemOut item(gfx::Gfx& g, const Geo& o, const Comment& c, float x, float y, float w, const ItemArgs& a) {
  const Metrics& m = o.m;
  ItemOut out;
  const bool focus = a.mode == Mode::FOCUS, parent = a.mode == Mode::PARENT;
  const float avatar = a.small ? std::max(32.f, std::round(g.fonts[ui::F_CARD].lineH * 1.2f)) : std::max(40.f, std::round(g.fonts[ui::F_CARD].lineH * 1.55f));
  const float textW = w - 2 * m.padX - avatar - m.gap;
  auto X = [&](float off, float width) { return a.rtl ? x + w - off - width : x + off; };
  const float tx = X(m.padX + avatar + m.gap, textW);
  std::vector<std::string> lines = gfx::wrap(g, ui::F_BODY, c.text, textW, focus ? 500 : parent ? 1 : 2);
  out.total = (int)lines.size();
  out.shown = focus ? std::min(out.total, o.focusLines) : out.total;
  const float body = m.padY + m.nameH + (float)out.shown * m.lineT;
  std::vector<float> rowX; std::vector<int> rowOf; std::vector<Pill> pills;
  int pillRows = 0;
  if (focus) {
    pills = pillsOf(g, m, c, a, textW, rowX, rowOf);
    for (int r : rowOf) pillRows = std::max(pillRows, r + 1);
  }
  const bool plainStats = focus && !a.account;  // sem conta, as curtidas são só um número ao lado das ações
  out.h = body + (focus ? 10 + (pillRows ? (float)pillRows * (m.pillH + 8) - 8 : m.statH * (plainStats ? 1 : 0)) + m.padY : 6 + m.statH + m.padY);
  if (!a.paint) return out;

  if (focus) { gfx::rect(g, x - 3, y - 3, w + 6, out.h + 6, ui::TEXT, 19); gfx::rect(g, x, y, w, out.h, ui::SURFACE2, 16); }
  else if (parent) gfx::rect(g, x, y, w, out.h, rgb(0x1f1f25), 16);
  // avatar de letra
  const float ay = y + m.padY, ax = X(m.padX, avatar);
  gfx::rect(g, ax, ay, avatar, avatar, avatarColor(c.author), avatar / 2);
  gfx::text(g, a.small ? ui::F_TINY : ui::F_CARD, initial(g, a.small ? ui::F_TINY : ui::F_CARD, c.author), ax + avatar / 2, ay + (avatar - g.fonts[a.small ? ui::F_TINY : ui::F_CARD].lineH) / 2, ui::INK, 1);
  // nome · tempo e selos: o nome cede primeiro, o tempo sai antes de cortar o nome
  const float nameY = y + m.padY, badgeH = g.fonts[ui::F_TINY].lineH + 2;
  struct Badge { icons::PlayerIcon icon; const char* label; bool strong, hasIcon; float w; };
  std::vector<Badge> badges;
  if (c.pinned) badges.push_back({icons::PUSH_PIN, i18n::get(a.lang, i18n::Key::CommentsPinned), false, true, 0});
  if (c.byOwner) badges.push_back({icons::SEAL_CHECK, i18n::get(a.lang, i18n::Key::CommentsCreator), true, true, 0});
  else if (a.threadAuthor && c.author == *a.threadAuthor) badges.push_back({icons::SEAL_CHECK, i18n::get(a.lang, i18n::Key::CommentsAuthor), false, false, 0});
  float badgesW = 0;
  for (auto& b : badges) { b.w = 10 + (b.hasIcon ? m.icon * .7f + 4 : 0) + gfx::textWidth(g, ui::F_TINY, b.label) + 10; badgesW += b.w + 6; }
  // o "·" é desenhado à parte: colado ao tempo, ele seguiria a direção do texto do tempo e, no árabe com tempo em latim ("11 days ago",
  // como a conta devolve), ia parar na ponta de fora em vez de ficar entre o nome e o tempo
  const float dotW = gfx::textWidth(g, ui::F_SMALL, "·"), timeW = c.time.empty() ? 0 : gfx::textWidth(g, ui::F_SMALL, c.time);
  const float nameFull = gfx::textWidth(g, ui::F_CARD, c.author), timeFull = c.time.empty() ? 0 : 8 + dotW + 5 + timeW;  // o 8 é o vão depois do nome
  float cur = 0;  // quanto da linha já foi usado, a partir do lado em que o texto começa (o direito, no árabe)
  auto put = [&](float width, float gap) { const float ex = a.rtl ? tx + textW - cur - width : tx + cur; cur += width + gap; return ex; };
  const std::string name = gfx::ellipsize(g, ui::F_CARD, c.author, std::max(60.f, std::min(nameFull, textW - badgesW)));
  gfx::text(g, ui::F_CARD, name, put(gfx::textWidth(g, ui::F_CARD, name), 8), nameY, ui::TEXT);
  for (const auto& b : badges) {
    const float bx = put(b.w, 6), by = nameY + (g.fonts[ui::F_CARD].lineH - badgeH) / 2;
    gfx::rect(g, bx, by, b.w, badgeH, b.strong ? ui::TEXT : rgb(0x33333b), badgeH / 2);
    const Color ink = b.strong ? ui::INK : ui::TEXT;
    const float lead = b.hasIcon ? m.icon * .7f + 4 : 0;  // o ícone e o vão antes do rótulo
    if (b.hasIcon) drawIcon(g, b.icon, a.rtl ? bx + b.w - 10 - m.icon * .35f : bx + 10 + m.icon * .35f, by + badgeH / 2, m.k * .7f, ink, b.strong);
    gfx::text(g, ui::F_TINY, b.label, a.rtl ? bx + b.w - 10 - lead - gfx::textWidth(g, ui::F_TINY, b.label) : bx + 10 + lead, by + (badgeH - g.fonts[ui::F_TINY].lineH) / 2, ink);
  }
  if (timeFull && cur + timeFull - 8 <= textW) {
    const float timeY = nameY + (g.fonts[ui::F_CARD].lineH - g.fonts[ui::F_SMALL].lineH) / 2;
    gfx::text(g, ui::F_SMALL, "·", put(dotW, 5), timeY, ui::MUTED);
    gfx::text(g, ui::F_SMALL, c.time, put(timeW, 0), timeY, ui::MUTED);
  }
  // texto
  const float ty = y + m.padY + m.nameH;
  const int from = focus ? std::clamp(a.line, 0, std::max(0, out.total - out.shown)) : 0;
  for (int i = 0; i < out.shown; ++i) gfx::textBox(g, ui::F_BODY, lines[(size_t)(from + i)], tx, ty + (float)i * m.lineT, textW, ui::TEXT);
  if (focus && out.total > out.shown) {  // barra de rolagem do texto
    const float th = (float)out.shown * m.lineT, bx = a.rtl ? x + 7 : x + w - 9;
    gfx::rect(g, bx, ty, 3, th, {1, 1, 1, .12f}, 1.5f);
    gfx::rect(g, bx, ty + th * (float)from / (float)out.total, 3, std::max(14.f, th * (float)out.shown / (float)out.total), ui::MUTED, 1.5f);
  }
  const float below = ty + (float)out.shown * m.lineT;
  auto statIcon = [&](icons::PlayerIcon id, float cx, float cy, bool on, Color idle) { drawIcon(g, id, cx, cy, m.k * .82f, on ? ui::A1 : idle, on); };
  if (!focus) {  // curtidas, não gostei, coração do criador e respostas, em cinza (também no comentário original, em cima das respostas)
    const float fy = below + 6, cy = fy + m.statH / 2, ic = m.icon * .82f;
    float sc = 0;
    auto at = [&](float width) { const float ex = a.rtl ? tx + textW - sc - width : tx + sc; sc += width; return ex; };
    const float lead = a.rtl ? 18 : 0;  // o vão de 18 vem depois de cada grupo na leitura: no árabe ele fica à esquerda do grupo
    const bool liked = c.vote == Vote::LIKE, disliked = c.vote == Vote::DISLIKE;
    const float lw = gfx::textWidth(g, ui::F_SMALL, c.likes);
    float ex = at(ic + 6 + lw + 18);
    statIcon(icons::THUMBS_UP, a.rtl ? ex + lead + lw + 6 + ic / 2 : ex + ic / 2, cy, liked, ui::MUTED);
    gfx::text(g, ui::F_SMALL, c.likes, a.rtl ? ex + lead : ex + ic + 6, fy + (m.statH - g.fonts[ui::F_SMALL].lineH) / 2, liked ? ui::A1 : ui::MUTED);
    ex = at(ic + 18);
    statIcon(icons::THUMBS_DOWN, ex + lead + ic / 2, cy, disliked, ui::MUTED);
    if (c.creatorHeart) { ex = at(ic + 18); statIcon(icons::HEART, ex + lead + ic / 2, cy, true, ui::A1); }
    if (c.replyCount > 0) {
      const std::string label = repliesLabel(a.lang, c.replyCount);
      const float rw = gfx::textWidth(g, ui::F_SMALL, label);
      ex = at(ic + 6 + rw);
      statIcon(icons::CHAT_CIRCLE_TEXT, a.rtl ? ex + rw + 6 + ic / 2 : ex + ic / 2, cy, false, ui::MUTED);
      gfx::text(g, ui::F_SMALL, label, a.rtl ? ex : ex + ic + 6, fy + (m.statH - g.fonts[ui::F_SMALL].lineH) / 2, ui::MUTED);
    }
    return out;
  }
  // em foco: as ações (Gostei, Não gostei, N respostas); sem conta só as respostas, com as curtidas ao lado como número
  const float ay0 = below + 10;
  float stat = 0;
  if (plainStats) {
    const float ic = m.icon * .82f, lw = gfx::textWidth(g, ui::F_SMALL, c.likes);
    stat = ic + 6 + lw + 18;
    const float ex = a.rtl ? tx + textW - stat + 18 : tx;
    drawIcon(g, icons::THUMBS_UP, a.rtl ? ex + lw + 6 + ic / 2 : ex + ic / 2, ay0 + m.statH / 2, m.k * .82f, ui::MUTED);
    gfx::text(g, ui::F_SMALL, c.likes, a.rtl ? ex : ex + ic + 6, ay0 + (m.statH - g.fonts[ui::F_SMALL].lineH) / 2, ui::MUTED);
  }
  float heartX = a.rtl ? tx + textW - stat : tx + stat, heartY = ay0 + m.statH / 2;  // o coração do criador vai depois da última ação
  for (size_t i = 0; i < pills.size(); ++i) {
    const Pill& p = pills[i];
    const bool on = (int)i == a.action;
    float px = a.rtl ? tx + textW - rowX[i] - p.w : tx + rowX[i];
    const float py = ay0 + (float)rowOf[i] * (m.pillH + 8);
    if (plainStats && rowOf[i] == 0) px += a.rtl ? -stat : stat;
    const bool voted = (p.act == Action::LIKE && c.vote == Vote::LIKE) || (p.act == Action::DISLIKE && c.vote == Vote::DISLIKE);
    gfx::rect(g, px, py, p.w, m.pillH, on ? ui::TEXT : rgb(0x34343c), m.pillH / 2);
    const Color ink = on ? ui::INK : ui::TEXT;
    const icons::PlayerIcon icon = p.act == Action::LIKE ? icons::THUMBS_UP : p.act == Action::DISLIKE ? icons::THUMBS_DOWN : icons::CHAT_CIRCLE_TEXT;
    const float iy = py + m.pillH / 2;
    float cx = a.rtl ? px + p.w - 16 - m.icon / 2 : px + 16 + m.icon / 2;
    drawIcon(g, icon, cx, iy, m.k, voted ? ui::A1 : ink, voted);
    if (!p.text.empty()) {
      const float tw = gfx::textWidth(g, ui::F_TINY, p.text);
      gfx::text(g, ui::F_TINY, p.text, a.rtl ? px + p.w - 16 - m.icon - 8 - tw : px + 16 + m.icon + 8, py + (m.pillH - g.fonts[ui::F_TINY].lineH) / 2, ink);
    }
    if (p.act == Action::REPLIES) drawIcon(g, icons::CARET_DOWN, a.rtl ? px + 16 + m.icon * .35f : px + p.w - 16 - m.icon * .35f, iy, m.k * .7f, ink);
    heartX = a.rtl ? px - 8 : px + p.w + 8; heartY = iy;
  }
  if (c.creatorHeart) {
    const float room = a.rtl ? heartX - tx : tx + textW - heartX;
    if (room >= m.icon) drawIcon(g, icons::HEART, a.rtl ? heartX - m.icon / 2 : heartX + m.icon / 2, heartY, m.k, ui::A1, true);
  }
  return out;
}

// Linha do fim da lista (carregando, erro ou "mostrar mais") com a mesma moldura de foco dos comentários.
inline float tailRow(gfx::Gfx& g, const Geo& o, Tail kind, bool replies, bool focused, bool rtl, float x, float y, float w, bool paint, double t, i18n::Lang lang, int64_t left = 0) {
  const Metrics& m = o.m;
  const float h = std::max(g.fonts[ui::F_CARD].lineH, m.icon) + 2 * m.padY;
  if (!paint) return h;
  using K = i18n::Key;
  const char* label = kind == Tail::LOADING ? i18n::get(lang, K::Loading) : kind == Tail::ERROR ? i18n::get(lang, replies ? K::CommentsRepliesFailed : K::CommentsMoreFailed)
                                                                                                : i18n::get(lang, replies ? K::CommentsMoreReplies : K::CommentsMore);
  if (focused) { gfx::rect(g, x - 3, y - 3, w + 6, h + 6, ui::TEXT, 19); gfx::rect(g, x, y, w, h, ui::SURFACE2, 16); }
  const float cy = y + h / 2;
  const std::string shown = gfx::ellipsize(g, ui::F_CARD, label, w - 2 * m.padX - m.icon - 12);
  const float tw = gfx::textWidth(g, ui::F_CARD, shown);
  const float lead = m.icon + 12, total = lead + tw, ox = rtl ? x + w - m.padX - total : x + m.padX;
  if (kind == Tail::LOADING) spinner(g, ox + m.icon / 2 + (rtl ? tw + 12 : 0), cy, std::min(m.icon * .45f, 10.f), t);
  else drawIcon(g, kind == Tail::ERROR ? icons::CHAT_CIRCLE_TEXT : icons::CARET_DOWN, ox + m.icon / 2 + (rtl ? tw + 12 : 0), cy, m.k, ui::MUTED);
  gfx::text(g, ui::F_CARD, shown, ox + (rtl ? 0 : lead), y + (h - g.fonts[ui::F_CARD].lineH) / 2, kind == Tail::ERROR ? ui::MUTED : ui::TEXT);
  if (kind == Tail::MORE && replies && left > 0) {  // quantas respostas ainda faltam, em cinza depois do rótulo (sem plural: serve ao árabe)
    const std::string rest = std::to_string(left);
    const float rw = gfx::textWidth(g, ui::F_SMALL, rest);
    if (total + 12 + rw <= w - 2 * m.padX)
      gfx::text(g, ui::F_SMALL, rest, rtl ? ox - 12 - rw : ox + total + 12, y + (h - g.fonts[ui::F_SMALL].lineH) / 2 + 1, ui::MUTED);
  }
  return h;
}

// Textos do cabeçalho e dicas do rodapé do que está na tela.
inline Texts textsFor(UiContext& u, const Snap& s) {
  using Act = ctl::Act;
  Texts t;
  t.title = u.tr(s.replies ? K::CommentsReplies : K::Comments);
  t.count = s.replies ? std::to_string(s.parent->replyCount) : u.extras.page.countText;
  t.top = u.tr(K::CommentsTop); t.newest = u.tr(K::CommentsNewest);
  if (s.count) t.hints.push_back({Act::None, s.replies ? K::CommentsReplies : K::CommentsNavigate, u.tr(K::BtnVertical)});  // sem linhas não há o que navegar nem escolher
  if (s.actions.size() > 1) t.hints.push_back({Act::None, K::CommentsAction, u.tr(K::BtnHorizontal)});
  const bool onTail = s.count && s.sel >= s.count;  // a linha da cauda é a única em que o A tenta de novo ou carrega mais
  // o A só aparece quando faz algo: comentário sem ação (sem conta e sem respostas) e cauda carregando não têm o que escolher
  if (s.body == Body::FAILED || (onTail && s.tail != Tail::LOADING) || (s.count && !onTail && !s.actions.empty()))
    t.hints.push_back({Act::Open, s.body == Body::FAILED || (onTail && s.tail == Tail::ERROR) ? K::TryAgain : onTail ? K::Open : K::ChooseRow});
  if (!s.replies) t.hints.push_back({Act::PrevTab, K::CommentsSort});
  t.hints.push_back({Act::Back, s.replies ? K::Comments : K::Close});
  return t;
}

// As respostas ficam recuadas sob o comentário original, com um filete à esquerda.
constexpr float kIndent = 40;
inline ItemArgs argsFor(UiContext& u, const Snap& s, Mode mode, bool paint) {
  ItemArgs a;
  a.mode = mode; a.small = s.replies && mode != Mode::PARENT; a.account = s.account; a.rtl = u.g.rtlText; a.paint = paint;
  a.actions = &s.actions; a.action = s.action; a.line = s.level->line; a.lang = u.settings.lang;
  if (s.replies && mode != Mode::PARENT) a.threadAuthor = &s.parent->author;
  return a;
}
inline void itemBox(const Geo& o, const Snap& s, bool rtl, float& x, float& w) {
  x = s.replies ? (rtl ? o.itemX : o.itemX + kIndent) : o.itemX;
  w = s.replies ? o.itemW - kIndent : o.itemW;
}

// A rede é do PlayerExtras; no PC, a bancada (ui_comments_fixture.hpp) troca só ela por dados de arquivo.
inline void fetch(UiContext& u, bool more) {
#ifndef __XSDK__
  if (fixture::on()) { fixture::fetch(u.extras, more); return; }
#endif
  u.extras.request(more);
}
inline void sortTo(UiContext& u, Sort want) {
#ifndef __XSDK__
  if (fixture::on()) { fixture::sort(u.extras, want); return; }
#endif
  u.extras.setSort(want);
}
inline void openRepliesOf(UiContext& u, int index) {
#ifndef __XSDK__
  if (fixture::on()) { fixture::openReplies(u.extras, index); return; }
#endif
  u.extras.openReplies(index);
}
inline void moreRepliesOf(UiContext& u) {
#ifndef __XSDK__
  if (fixture::on()) { fixture::moreReplies(u.extras); return; }
#endif
  u.extras.moreReplies();
}
inline void rateOf(UiContext& u, bool reply, int index, Vote v) {
#ifndef __XSDK__
  if (fixture::on()) { fixture::rate(u.extras, reply, index, v); return; }
#endif
  u.extras.rate(reply, index, v);
}
}  // namespace commentsui

// ---------------------------------------------------------------- entrada
inline void UiContext::commentsInput(uint64_t now) {
  using namespace commentsui;
  const auto C = ctl::Ctx::Comments;
  if (pl.state == player::FAILED || nextAt) { playerUI.panel = PlayerUI::NONE; return; }  // o cartão de falha e a contagem do próximo ficam por cima
  if (extras.actionFailed) { extras.actionFailed = false; toast = tr(K::RateFailed); toastUntil = now + 3500; }
  Snap s = snapshot(*this);
  if (!s.replies && !extras.loaded && !extras.loading) fetch(*this, false);
  if (!s.replies && s.tail == Tail::MORE && s.sel >= s.count - 4) fetch(*this, true);  // a próxima página vem antes de chegar ao fim
  const auto box = display::commentsLayout(ui::W, playing.shortForm, g.rtlText);
  const Texts texts = textsFor(*this, s);
  const Geo o = geometry(g, box, s.replies, texts, settings.lang);
  CommentsUI::Level& lv = *s.level;
  const int last = std::max(0, s.count - 1 + (s.tail != Tail::NONE ? 1 : 0));
  auto select = [&](int v) { if (s.replies) lv.sel = v; else extras.selected = v; };
  if (ctl::hit(in, C, ctl::Act::Back)) {
    if (s.replies) { extras.closeReplies(); commentsUi.replies = {}; LOG("comentarios: voltou a lista sel=%d", extras.selected); }
    else { playerUI.panel = PlayerUI::NONE; LOG("comentarios: fechou"); }
    return;
  }
  const int vertical = in.hit(Input::DOWN) ? 1 : in.hit(Input::UP) ? -1 : 0;
  int horizontal = in.hit(Input::LEFT) ? -1 : in.hit(Input::RIGHT) ? 1 : 0;
  if (g.rtlText) horizontal = -horizontal;  // as ações seguem a ordem de leitura; a seta acompanha o lado do olhar
  if (vertical && s.body == Body::LIST) {
    int total = 0, shown = 0;
    if (s.sel < s.count) {
      float x, w; itemBox(o, s, g.rtlText, x, w);
      const ItemOut m = item(g, o, s.data->items[(size_t)s.sel], x, 0, w, argsFor(*this, s, Mode::FOCUS, false));
      total = m.total; shown = m.shown;
    }
    if (vertical < 0) { if (lv.line > 0) --lv.line; else if (s.sel > 0) select(s.sel - 1); }
    else if (s.sel < s.count && lv.line + shown < total) ++lv.line;
    else if (s.sel < last) select(s.sel + 1);
  }
  if (horizontal && !s.actions.empty() && s.sel < s.count) lv.action = std::clamp(s.action + horizontal, 0, (int)s.actions.size() - 1);
  if (ctl::hit(in, C, ctl::Act::Open)) {
    if (s.body == Body::FAILED) { if (s.replies) openRepliesOf(*this, extras.repliesOf); else fetch(*this, false); }
    else if (s.count && s.sel >= s.count) { if (s.replies) moreRepliesOf(*this); else fetch(*this, true); }
    else if (s.sel < s.count && !s.actions.empty()) {
      const Comment& c = s.data->items[(size_t)s.sel];
      switch (s.actions[(size_t)s.action]) {
        case Action::LIKE: case Action::DISLIKE: {
          const Vote mine = s.actions[(size_t)s.action] == Action::LIKE ? Vote::LIKE : Vote::DISLIKE;
          LOG("comentarios: %s %d%s", mine == Vote::LIKE ? "curtir" : "nao gostei", s.sel, s.replies ? " (resposta)" : "");
          rateOf(*this, s.replies, s.sel, c.vote == mine ? Vote::NONE : mine);
          break;
        }
        case Action::REPLIES:
          LOG("comentarios: respostas de %d", s.sel);
          openRepliesOf(*this, s.sel); commentsUi.replies = {};
          break;
      }
    }
  }
  if (!s.replies) {
    const bool top = ctl::hit(in, C, ctl::Act::PrevTab), newest = ctl::hit(in, C, ctl::Act::NextTab);
    const Sort want = top ? Sort::TOP : Sort::NEWEST;
    if ((top || newest) && extras.sort != want) {
      LOG("comentarios: ordem %s", top ? "principais" : "recentes");
      sortTo(*this, want); commentsUi.list = {};
    }
  }
}

// ---------------------------------------------------------------- desenho do painel
inline void UiContext::commentsDraw(uint64_t now) {
  using namespace commentsui;
  const bool rtl = g.rtlText;
  const double t = (double)now / 1000.0;
  Snap s = snapshot(*this);
  const auto box = display::commentsLayout(ui::W, playing.shortForm, rtl);
  const Texts texts = textsFor(*this, s);
  const Geo o = geometry(g, box, s.replies, texts, settings.lang);
  const Metrics& m = o.m;
  gfx::shadow(g, box.x, box.y + 10, box.w, box.h, 24, 32, .6f);
  gfx::rect(g, box.x, box.y, box.w, box.h, ui::SURFACE, 24);
  // cabeçalho: título e total (ou voltar e respostas), e as duas ordens
  const float hy = box.y + 22, titleLine = g.fonts[ui::F_H2].lineH;
  {
    float cur = 0;  // a partir do lado em que o título começa (o direito, no árabe)
    auto put = [&](float width, float gap) { const float ex = rtl ? box.x + box.w - o.pad - cur - width : box.x + o.pad + cur; cur += width + gap; return ex; };
    if (s.replies) drawIcon(g, icons::ARROW_LEFT, put(m.icon, 14) + m.icon / 2, hy + titleLine / 2, m.k, ui::TEXT, false, rtl);
    gfx::text(g, ui::F_H2, texts.title, put(gfx::textWidth(g, ui::F_H2, texts.title), 12), hy, ui::TEXT);
    if (!texts.count.empty()) gfx::text(g, ui::F_SMALL, texts.count, put(gfx::textWidth(g, ui::F_SMALL, texts.count), 0), hy + (titleLine - g.fonts[ui::F_SMALL].lineH) / 2 + 1, ui::MUTED);
  }
  if (!s.replies) {
    const float rowY = o.chipsBelow ? hy + titleLine + 10 : hy + (std::max(titleLine, o.chipH) - o.chipH) / 2;
    // ao lado do título os chips ficam no lado oposto a ele; abaixo, no mesmo lado
    const float cx = (o.chipsBelow != rtl) ? box.x + o.pad : box.x + box.w - o.pad - o.chipsW;
    for (int i = 0; i < 2; ++i) {
      const float cw = i ? o.chipB : o.chipA;
      const float px = rtl ? (i ? cx : cx + o.chipB + 8) : (i ? cx + o.chipA + 8 : cx);  // no árabe "Principais" fica à direita
      const bool on = (extras.sort == Sort::NEWEST) == (i == 1);
      gfx::rect(g, px, rowY, cw, o.chipH, on ? ui::TEXT : ui::SURFACE2, o.chipH / 2);
      gfx::text(g, ui::F_TINY, i ? texts.newest : texts.top, px + cw / 2, rowY + (o.chipH - g.fonts[ui::F_TINY].lineH) / 2, on ? ui::INK : ui::TEXT, 1);
    }
  }
  // corpo
  const float bottom = o.listY + o.listH;
  float y = o.listY + 4;
  float ix, iw; itemBox(o, s, rtl, ix, iw);
  if (s.replies) {
    const ItemOut p = item(g, o, *s.parent, o.itemX, y, o.itemW, argsFor(*this, s, Mode::PARENT, true));
    y += p.h + 8;
  }
  if (s.body != Body::LIST) {
    using K = i18n::Key;
    const K text = s.body == Body::LOADING ? K::Loading : s.body == Body::FAILED ? (s.replies ? K::CommentsRepliesFailed : K::CommentsFailed)
                                                                                   : (s.replies ? K::CommentsRepliesEmpty : K::CommentsEmpty);
    const float cx = box.x + box.w / 2;
    if (s.body == Body::LOADING) spinner(g, cx, y + 40, 16, t);
    const auto& lines = gfx::wrap(g, ui::F_BODY, tr(text), box.w - 2 * o.pad - 16, 4);
    float ly = y + (s.body == Body::LOADING ? 76 : 30);
    for (const auto& line : lines) { gfx::text(g, ui::F_BODY, line, cx, ly, ui::MUTED, 1); ly += g.fonts[ui::F_BODY].lineH + 4; }
  } else {
    CommentsUI::Level& lv = *s.level;
    const int rows = s.count + (s.tail != Tail::NONE ? 1 : 0);
    const float gap = 4, avail = bottom - y;
    auto height = [&](int i) {
      return (i < s.count ? item(g, o, s.data->items[(size_t)i], ix, 0, iw, argsFor(*this, s, i == s.sel ? Mode::FOCUS : Mode::PLAIN, false)).h
                          : tailRow(g, o, s.tail, s.replies, false, rtl, ix, 0, iw, false, t, settings.lang)) + gap;
    };
    const int topBefore = lv.top;
    lv.top = std::clamp(lv.top, 0, std::max(0, std::min(lv.top, s.sel)));
    const int reach = s.sel == s.count - 1 && s.tail != Tail::NONE ? s.sel + 1 : s.sel;  // no último comentário a linha da cauda (carregando, erro, mais) entra na tela junto
    const float peek = reach == s.sel && s.sel < rows - 1 ? 44 : 0;  // o foco deixa um pedaço do próximo comentário à vista: a dica de que a lista continua
    while (lv.top < s.sel) {
      float sum = 0;
      for (int i = lv.top; i <= reach; ++i) sum += height(i);
      if (sum - gap + peek <= avail) break;
      ++lv.top;
    }
    // A janela saltou de uma linha para outra: o conteúdo continua onde estava e desliza até o lugar novo, por tempo (as alturas variam, então o passo é em pixels).
    static struct Sliding { float shift = 0; ui::Glide glide; uint64_t seen = 0; } slides[2];
    Sliding& slide = slides[s.replies ? 1 : 0];
    if (frame > slide.seen + 1) slide = Sliding{};  // o painel ficou fechado: reabre parado
    slide.seen = frame;
    if (lv.top != topBefore) {
      float jump = 0;
      for (int i = std::min(topBefore, lv.top); i < std::max(topBefore, lv.top) && i < rows; ++i) jump += height(i);
      if (lv.top < topBefore) jump = -jump;
      if (std::fabs(jump) <= avail * 1.5f) { slide.shift += jump; slide.glide.shifted(jump); }
      else slide = Sliding{.seen = frame};  // salto grande: sem deslizar
    }
    slide.shift = slide.glide.step(slide.shift, 0.f, 80.f);
    const bool sliding = std::fabs(slide.shift) > .01f;
    int from = lv.top; float shifted = slide.shift;
    while (shifted > 0.f && from > 0) { shifted -= height(from - 1); --from; }  // o conteúdo ainda está mais abaixo: as linhas de cima voltam à tela
    std::optional<Clip> clip;
    if (sliding) clip.emplace(g, box.x, y, box.w, bottom - y);
    if (s.replies) {  // filete das respostas
      const float rx = rtl ? ix + iw + 8 : ix - 10;
      gfx::rect(g, rx, y + 4, 2, std::max(0.f, bottom - y - 8), rgb(0x2c2c33), 1);
    }
    float yy = y + shifted;
    bool cut = false;  // o próximo comentário aparece pela metade, sumindo no rodapé: a dica de que há mais abaixo
    for (int i = from; i < rows; ++i) {
      const float h = height(i);
      const bool fits = yy + h - gap <= bottom;
      if (i > from && !fits) { cut = i != s.sel && yy < bottom - 36; if (!cut) break; }
      if (i < s.count) item(g, o, s.data->items[(size_t)i], ix, yy, iw, argsFor(*this, s, i == s.sel ? Mode::FOCUS : Mode::PLAIN, true));
      else tailRow(g, o, s.tail, s.replies, i == s.sel, rtl, ix, yy, iw, true, t, settings.lang, s.replies ? s.parent->replyCount - s.count : 0);
      if (cut) break;
      yy += h;
    }
    clip.reset();
    if (cut) {  // sem scissor: o que passou do fim da lista é coberto pelo fundo do painel (e, abaixo dele, pelo da cena), com um degradê por cima
      const float panelBottom = box.y + box.h, scene = playing.shortForm ? 0.f : 1.f;
      gfx::vgrad(g, box.x + 8, bottom - 56, box.w - 16, 56, {ui::SURFACE.r, ui::SURFACE.g, ui::SURFACE.b, 0}, ui::SURFACE);
      gfx::rect(g, box.x, bottom, box.w, std::max(0.f, panelBottom - 30 - bottom), ui::SURFACE);
      gfx::rect(g, box.x, panelBottom - 60, box.w, 60, ui::SURFACE, 24);
      gfx::rect(g, box.x - 12, panelBottom, box.w + 24, 220, scene ? ui::BG : rgb(0x000000));
    }
  }
  // dicas
#ifndef __XSDK__
  {  // bancada de PC: as dicas no log quando mudam, para tests/comments-ui conferir o que cada botão promete
    static std::string logged;
    std::string line;
    for (const auto& h : texts.hints) line += std::string(line.empty() ? "" : "|") + tr(h.text);
    if (line != logged) { logged = line; LOG("comentarios: dicas %s", line.c_str()); }
  }
#endif
  const float d = glyphD(g), fy0 = box.y + box.h - o.footerH + 10;
  for (size_t r = 0; r < o.hintRows.size(); ++r) {
    float hx = box.x + o.pad;
    for (size_t i : o.hintRows[r]) hx = drawHint(g, hx, fy0 + (float)r * (d + 8), texts.hints[i], settings.lang);
  }
}

// ---------------------------------------------------------------- vídeo normal encolhido ao lado do painel
inline void UiContext::commentsScene(uint64_t now, double t) {
  (void)now;
  const auto box = display::commentsLayout(ui::W, false, g.rtlText);
  {  // fundo na tela inteira, margem de overscan inclusive
    const float scale = g.scale, scaleX = g.scaleX, insetX = g.insetX, insetY = g.insetY;
    g.scaleX = g.scale = 1; g.insetX = g.insetY = 0;
    gfx::rect(g, 0, 0, g.extent.width, g.extent.height, ui::BG);
    g.scale = scale; g.scaleX = scaleX; g.insetX = insetX; g.insetY = insetY;
  }
  const std::string& title = dearrow::title(playing.id, !captions.title.empty() ? captions.title : pl.title.empty() ? playing.title : pl.title, !nav.musicNow);
  const std::string& channel = captions.channel.empty() ? playing.channel : captions.channel;
  const float titleLine = g.fonts[ui::F_VIDEO_TITLE].lineH + 2, metaLine = g.fonts[ui::F_META].lineH;
  const std::vector<std::string> lines = gfx::wrap(g, ui::F_VIDEO_TITLE, title, box.vw, 2);
  const float block = box.vh + 14 + 4 + 14 + (float)lines.size() * titleLine + (channel.empty() ? 0 : metaLine + 4);
  const float vy = std::max(24.f, (ui::H - block) / 2 - 12);
  gfx::rect(g, box.vx, vy, box.vw, box.vh, rgb(0x000000));
  gfx::videoQuad(g, box.vx, vy, box.vw, box.vh, 1, false);
  if (pl.waiting()) spinner(g, box.vx + box.vw / 2, vy + box.vh / 2, 18, t);
  else if (pl.paused) {
    const float cx = box.vx + box.vw / 2, cy = vy + box.vh / 2;
    gfx::rect(g, cx - 28, cy - 28, 56, 56, {0, 0, 0, 0.6f}, 28);
    gfx::rect(g, cx - 11, cy - 13, 7, 26, rgb(0xffffff), 2); gfx::rect(g, cx + 4, cy - 13, 7, 26, rgb(0xffffff), 2);
  }
  const double dur = pl.duration, pos = pl.position();
  const float frac = pl.live ? 1.f : dur > 0 ? (float)std::clamp(pos / dur, 0.0, 1.0) : 0.f, by = vy + box.vh + 14;
  gfx::rect(g, box.vx, by, box.vw, 4, {1, 1, 1, 0.18f}, 2);
  if (frac > 0) gfx::rect(g, box.vx, by, box.vw * frac, 4, ui::A1, 2);
  float ty = by + 18;
  for (const auto& line : lines) { gfx::textBox(g, ui::F_VIDEO_TITLE, line, box.vx, ty, box.vw, ui::TEXT); ty += titleLine; }
  if (!channel.empty()) gfx::textBox(g, ui::F_META, gfx::ellipsize(g, ui::F_META, channel, box.vw), box.vx, ty + 2, box.vw, ui::MUTED);
}
