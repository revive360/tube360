// Player de Shorts: vertical (altura toda), título/canal embaixo, ações ao lado (curtir, não gostei, comentários, canal)
// e ↑ ↓ para o Short anterior/seguinte. Abre no mesmo player (`playing.shortForm`); os painéis (comentários) são os do player.
#pragma once
#include "ui_context.hpp"

// Onde o título (1 ou 2 linhas) e o canal ficam embaixo do Short: o canal sempre acima da 1ª linha do título,
// qualquer que seja o número de linhas (antes ele ficava num y fixo e o título de 2 linhas subia por cima dele).
struct ShortsText { float titleY, channelY; };
inline ShortsText shortsTextLayout(size_t titleLines, float bodyLineH, float channelLineH) {
  const float titleY = ui::H - 36 - (float)titleLines * (bodyLineH + 2);
  return {titleY, titleY - channelLineH - 8};
}

// Botão redondo de ação, no mesmo sprite dos ícones do player (cy = centro vertical).
static void shortsIcon(gfx::Gfx& g, icons::PlayerIcon iconId, float cx, float cy, bool focused, bool marked) {
  int level = g.scale > 1 ? 1 : 0;
  const auto& sprite = icons::PLAYER[level][iconId];
  float size = sprite.size / std::max(1.f, g.scale), y = focused || marked ? icons::FILL_Y[level] : icons::REGULAR_Y[level];
  gfx::rect(g, cx - 29, cy - 29, 58, 58, focused ? rgb(0xf5f5f7) : ui::SURFACE2, 29);
  gfx::imagePart(g, iconTex, cx - size / 2, cy - size / 2, size, size,
      float(sprite.x) / icons::W, y / icons::H, float(sprite.x + sprite.size) / icons::W, (y + sprite.size) / icons::H,
      focused ? ui::INK : rgb(0xf4f4f5));
}

// Posição do Short atual na fila (−1 se não está).
inline int UiContext::shortsIndex() const {
  for (size_t i = 0; i < shortsQueue.size(); ++i) if (shortsQueue[i].id == playing.id) return (int)i;
  return -1;
}

// Fim da fila: entram os Shorts relacionados ao que está tocando (o ↓ não para no último da lista de origem).
inline void UiContext::shortsExtend() {
  size_t before = shortsQueue.size();
  for (const auto& r : related)
    if (r.shortForm && std::none_of(shortsQueue.begin(), shortsQueue.end(), [&](const Video& s) { return s.id == r.id; })) shortsQueue.push_back(r);
  if (shortsQueue.size() != before) LOG("shorts: fila %zu (+%zu relacionados)", shortsQueue.size(), shortsQueue.size() - before);
}

inline void UiContext::shortsStep(int direction) {
  int at = shortsIndex(), to = at + direction;
  if (at >= 0 && to >= (int)shortsQueue.size()) shortsExtend();
  if (at >= 0 && to >= 0 && to < (int)shortsQueue.size()) { Video v = shortsQueue[(size_t)to]; shelf.shortsFocus = 0; shelf.shortOpenedAt = SDL_GetTicks(); startVideo(v, 0, false); }
}

// O Short acabou: vai para o seguinte da fila; no último, repete (como o Short no celular).
inline void UiContext::shortsEnded() {
  uint64_t now = SDL_GetTicks();
  if (shelf.shortOpenedAt && now - shelf.shortOpenedAt < 1000) return;  // Short curtíssimo: espera 1 s para não virar laço de pedidos
  shelf.shortOpenedAt = now;
  int at = shortsIndex();
  if (at >= 0 && at + 1 >= (int)shortsQueue.size()) shortsExtend();
  if (at >= 0 && at + 1 < (int)shortsQueue.size()) { Video v = shortsQueue[(size_t)at + 1]; shelf.shortsFocus = 0; startVideo(v, 0, false); }
  else { LOG("shorts: fim da fila, repetindo %s", playing.id.c_str()); startVideo(playing, 0, false); }
}

inline void UiContext::shortsInput(uint64_t now) {
  int vertical = in.hit(Input::DOWN) ? 1 : in.hit(Input::UP) ? -1 : 0;
  int horizontal = in.hit(Input::LEFT) ? -1 : in.hit(Input::RIGHT) ? 1 : 0;
  if (g.rtlText) horizontal = -horizontal;  // árabe: as ações ficam à esquerda do vídeo
  constexpr int actions = 4;  // curtir, não gostei, comentários, canal
  int& focus = shelf.shortsFocus;  // 0 = vídeo, 1..4 = ações
  const int focusBefore = focus;
  if (horizontal > 0 && !focus) focus = 1;
  else if (horizontal < 0 && focus) focus = 0;
  if (vertical) {
    if (focus) focus = std::clamp(focus + vertical, 1, actions);
    else shortsStep(vertical);
  }
  if (!playerFromRemote && !phonePlaybackSerial) {
    if (ctl::hit(in, ctl::Ctx::Shorts, ctl::Act::NextItem)) shortsStep(1);
    if (ctl::hit(in, ctl::Ctx::Shorts, ctl::Act::PrevItem)) shortsStep(-1);
  }
  // View (Opções) leva o foco às ações ao lado e de volta; Menu (Start) pausa e retoma de onde o foco estiver; LT/RT ajustam o volume.
  if (ctl::hit(in, ctl::Ctx::Shorts, ctl::Act::Options)) focus = focus ? 0 : 1;
  if (ctl::hit(in, ctl::Ctx::Shorts, ctl::Act::Pause)) togglePause();
  if (ctl::hit(in, ctl::Ctx::Shorts, ctl::Act::VolumeDown)) adjustVolume(now, -1);
  if (ctl::hit(in, ctl::Ctx::Shorts, ctl::Act::VolumeUp)) adjustVolume(now, 1);
  if (ctl::hit(in, ctl::Ctx::Shorts, ctl::Act::PlayPause)) {
    if (!focus) togglePause();
    else if (focus <= 2) {
      if (account.signedIn()) {
        const char* want = focus == 1 ? "LIKE" : "DISLIKE";
        control.add({5, "/api/video/" + playing.id + "/rate?r=" + (likeState == want ? "none" : focus == 1 ? "like" : "dislike"), 0});
      } else { toast = tr(K::RateSignIn); toastUntil = now + 3500; }
    } else if (focus == 3) { playerUI.panel = PlayerUI::COMMENTS_PANEL; if (!extras.loaded) extras.request(); }
    else openPlayerChannel(captions.channelId, playing.id);
  }
  if (ctl::hit(in, ctl::Ctx::Shorts, ctl::Act::WatchLater)) playerWatchLater(now);
  in.hit(Input::Y);
  if (ctl::hit(in, ctl::Ctx::Shorts, ctl::Act::Back)) { if (focus) focus = 0; else stopVideo(); }
  if (focus != focusBefore) LOG("shorts: foco %d", focus);
  if (pl.state == player::FAILED && pl.nestFailed && !nestSkip) {
    nestSkip = true; toast = tr(K::SpeakerFallback); toastUntil = now + 5000;
    startVideo(playing, pl.position(), playerFromRemote);
  }
}

inline void UiContext::shortsDraw(uint64_t now, double t) {
  gfx::rect(g, 0, 0, ui::W, ui::H, rgb(0x000000), 0);
  float scale = g.scale, scaleX = g.scaleX, insetX = g.insetX, insetY = g.insetY;
  g.scaleX = g.scale = 1; g.insetX = g.insetY = 0;
  gfx::rect(g, 0, 0, g.extent.width, g.extent.height, rgb(0x000000));
  gfx::videoQuad(g, 0, 0, g.extent.width, g.extent.height, 1, false);
  g.scale = scale; g.scaleX = scaleX; g.insetX = insetX; g.insetY = insetY;

  const float vw = std::floor(ui::H * 9 / 16), vx = (ui::W - vw) / 2;
  const int focus = shelf.shortsFocus;
  const std::string& title = !captions.title.empty() ? captions.title : pl.title.empty() ? playing.title : pl.title;
  const std::string& channel = captions.channel.empty() ? playing.channel : captions.channel;
  gfx::vgrad(g, vx, ui::H - 220, vw, 220, {0, 0, 0, 0}, {0, 0, 0, 0.85f});
  if (shortTitle != title || shortLang != settings.lang) {
    shortTitle = title; shortLang = settings.lang;
    shortLines = gfx::wrap(g, ui::F_BODY, title, vw - 44, 2);
  }
  const ShortsText text = shortsTextLayout(shortLines.size(), g.fonts[ui::F_BODY].lineH, g.fonts[ui::F_H2].lineH);
  float y = text.titleY;
  for (const auto& line : shortLines) { gfx::textBox(g, ui::F_BODY, line, vx + 22, y, vw - 44, ui::TEXT); y += g.fonts[ui::F_BODY].lineH + 2; }
  if (!channel.empty()) gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, channel, vw - 44), vx + 22, text.channelY, ui::TEXT);
  double dur = pl.duration, pos = pl.position();
  float frac = dur > 0 ? (float)std::clamp(pos / dur, 0.0, 1.0) : 0;
  gfx::rect(g, vx, ui::H - 4, vw, 4, {1, 1, 1, 0.25f});
  if (frac > 0) gfx::rect(g, vx, ui::H - 4, vw * frac, 4, ui::A1);
  if (pl.paused && !pl.waiting()) {
    gfx::rect(g, ui::W / 2 - 36, ui::H / 2 - 36, 72, 72, {0, 0, 0, 0.6f}, 36);
    gfx::rect(g, ui::W / 2 - 14, ui::H / 2 - 17, 9, 34, rgb(0xffffff), 3);
    gfx::rect(g, ui::W / 2 + 5, ui::H / 2 - 17, 9, 34, rgb(0xffffff), 3);
  }
  const bool rtl = g.rtlText;
  // Dicas ao lado do vídeo, depois da coluna de ações (como na proposta A4); no árabe, espelhadas para o lado esquerdo.
  const float hy = ui::H / 2 - 110, hw0 = 290, hx = rtl ? std::max(16.f, vx - 150 - hw0) : vx + vw + 150, hw = std::min(hw0, ui::W - hx - 24);
  using ctl::Act; const auto C = ctl::Ctx::Shorts;
  float hintL = 0, hintR = 0;
  {  // Fundo escuro atrás das dicas: um Short deitado (ou claro) passa por trás delas e o cinza das dicas some (2,3:1 medido sobre vídeo claro).
    // Alfa .82 deixa o texto acima de 4,5:1 até sobre branco; sobre o preto de um Short em pé o fundo não aparece.
    const float d = ui::large ? std::max(36.f, g.fonts[ui::F_TINY].size + 10) : 24;
    float wMax = 40 * d / 24 + 8 + gfx::textWidth(g, ui::F_SMALL, focus ? tr(K::ChooseRow) : tr(K::ShortsStep)) + 26;
    int rows = 1 + (focus ? 1 : 0);
    if (focus) wMax = std::max(wMax, ctlHintWidth(g, C, Act::PlayPause, settings.lang, K::Open));
    for (Act a : {Act::WatchLater, Act::Pause, Act::Options, Act::Back, Act::VolumeDown}) {
      wMax = std::max(wMax, ctlHintWidth(g, C, a, settings.lang, a == Act::Pause ? (pl.paused ? K::Resume : K::Pause) : a == Act::Back && focus ? K::Close : K::None)); ++rows;
    }
    hintL = hx - 14; hintR = hintL + wMax - 26 + 28;
    gfx::rect(g, hintL, hy - 12, hintR - hintL, (float)rows * 40 - 16 + 24, {0, 0, 0, 0.82f}, 16);
  }
  // Ações ao lado, como no celular.
  const float cx = rtl ? vx - 56 : vx + vw + 56;
  // Espaço entre ações pelo tamanho real do rótulo (480p e texto grande não encostam no botão de baixo).
  const float step = 58 + g.fonts[ui::F_TINY].lineH + 26, top = ui::H / 2 - step * 1.5f;
  const bool liked = likeState == "LIKE", disliked = likeState == "DISLIKE";
  struct Action { icons::PlayerIcon icon; const char* label; bool marked; };
  const Action actions[] = {{icons::THUMBS_UP, tr(K::Like), liked}, {icons::THUMBS_DOWN, tr(K::Dislike), disliked},
                            {icons::CHAT_CIRCLE_TEXT, tr(K::Comments), false}, {icons::USER_CIRCLE, tr(K::Channel), false}};
  {  // O mesmo fundo atrás da coluna de ações: os rótulos em cinza ficavam a 2,3:1 sobre vídeo claro. Fica entre o Short e o fundo das dicas;
    // só entra no Short o que um rótulo comprido (Maior) já ocupa dele.
    float labelW = 58;
    for (const auto& a : actions) labelW = std::max(labelW, gfx::textWidth(g, ui::F_TINY, a.label));
    float l = cx - labelW / 2 - 12, r = cx + labelW / 2 + 12;
    if (rtl) { l = std::max(l, hintR); r = std::min(r, std::max(vx, cx + labelW / 2 + 4)); }
    else { l = std::max(l, std::min(vx + vw, cx - labelW / 2 - 4)); r = std::min(r, hintL); }
    const float colTop = top - 29 - 10, colBottom = top + 3 * step + 34 + g.fonts[ui::F_TINY].lineH + 8;
    gfx::rect(g, l, colTop, r - l, colBottom - colTop, {0, 0, 0, 0.82f}, 16);
  }
  for (int i = 0; i < 4; ++i) {
    float cy = top + (float)i * step;
    shortsIcon(g, actions[i].icon, cx, cy, focus == i + 1, actions[i].marked);
    gfx::text(g, ui::F_TINY, actions[i].label, cx, cy + 34, focus == i + 1 ? ui::TEXT : ui::MUTED, 1);
  }
  hint(g, hx, hy, tr(K::BtnVertical), XG, focus ? tr(K::ChooseRow) : tr(K::ShortsStep));
  // A só aparece com o foco nas ações (abrir); no vídeo ele pausa como o Menu, que já tem a dica de pausar/retomar.
  float ry = hy + 40;
  if (focus) { ctlHint(g, hx, ry, C, Act::PlayPause, settings.lang, K::Open); ry += 40; }
  for (Act a : {Act::WatchLater, Act::Pause, Act::Options, Act::Back, Act::VolumeDown}) {
    ctlHint(g, hx, ry, C, a, settings.lang, a == Act::Pause ? (pl.paused ? K::Resume : K::Pause) : a == Act::Back && focus ? K::Close : K::None);
    ry += 40;
  }
  volumeHud(now);
  if (pl.waiting()) {
    spinner(g, ui::W / 2, ui::H / 2, 26, t);
  }
  if (pl.state == player::FAILED) {
    const auto lines = gfx::wrap(g, ui::F_SMALL, tr(i18n::playerError(pl.error)), vw - 80, 3);
    const float lineH = g.fonts[ui::F_SMALL].lineH + 2, h = 96 + lineH * (float)lines.size() + 44, top = (ui::H - h) / 2;
    gfx::rect(g, vx + 20, top, vw - 40, h, ui::SURFACE, 18);
    gfx::text(g, ui::F_H2, tr(K::VideoFailed), ui::W / 2, top + 22, ui::TEXT, 1);
    float ly = top + 66;
    for (const auto& line : lines) { gfx::text(g, ui::F_SMALL, line, ui::W / 2, ly, ui::MUTED, 1); ly += lineH; }
    // as mesmas ações do cartão do player: A tenta de novo (quando adianta) e B volta
    float hx = vx + 40, hy = top + h - 44;
    if (failureRetryOwnsA()) hx = hint(g, hx, hy, "A", XA, tr(K::TryAgain));
    hint(g, hx, hy, "B", XB, tr(K::Back));
  }
  (void)now;
}
