// Player de Shorts: vertical (altura toda), título/canal embaixo, ações ao lado (curtir, não gostei, comentários, canal)
// e ↑ ↓ para o Short anterior/seguinte. Abre no mesmo player (`playing.shortForm`); os painéis (comentários) são os do player.
#pragma once
#include "ui_context.hpp"

// Onde o título (1 ou 2 linhas) e o canal ficam embaixo do Short: o canal sempre acima da 1ª linha do título,
// qualquer que seja o número de linhas (antes ele ficava num y fixo e o título de 2 linhas subia por cima dele).
struct ShortsText { float titleY, channelY; };
inline ShortsText shortsTextLayout(size_t titleLines, float bodyLineH, float channelLineH, float bottom = ui::H) {
  const float titleY = bottom - 36 - (float)titleLines * (bodyLineH + 2);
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

// Pede a próxima leva de Shorts ao worker: a primeira semeada pelo Short de origem da fila, as outras pelo token da anterior.
inline void UiContext::shortsRequestMore(uint64_t now) {
  Job job{9, "/api/shorts/sequence", shortsFeed.generation}; job.native = true; job.query = shortsFeed.seed; job.token = shortsFeed.token;
  control.add(job, shortsFeed.waiting);  // reposição de reserva vai no fim da fila do worker (não atrasa o "a seguir" do Short que acabou de abrir); só passa na frente com alguém esperando
  shortsFeed.pending = true;
  LOG("shorts: pedindo leva (%s, fila %zu)", shortsFeed.token.empty() ? "primeira" : "continuacao", shortsQueue.size());
  (void)now;
}

inline void UiContext::shortsFeedTick(uint64_t now) {
  shortsFeed.expire(now);
  int at = shortsIndex();
  if (at < 0) return;
  if (shortsFeed.wants(shortsQueue.size() - 1 - (size_t)at, shortsQueue.size(), now)) shortsRequestMore(now);
}

inline void UiContext::shortsStep(int direction) {
  int at = shortsIndex(), to = at + direction;
  if (at >= 0 && to >= (int)shortsQueue.size()) shortsExtend();
  if (at >= 0 && to >= 0 && to < (int)shortsQueue.size()) {
    shortsFeed.waiting = false;  // andou (↑ depois de um ↓ que esperava): o círculo não fica sobre outro Short nem a leva puxa um salto depois
    Video v = shortsQueue[(size_t)to]; shelf.shortsFocus = 0; shelf.shortOpenedAt = SDL_GetTicks(); startVideo(v, 0, false);
  }
  else if (at >= 0 && to >= (int)shortsQueue.size() && !shortsFeed.ended) {
    // Fim da fila com leva a caminho (ou por pedir): o ↓ espera a leva em vez de morrer calado; o círculo girando mostra que está vindo.
    uint64_t now = SDL_GetTicks();
    if (shortsFeed.beginWait(now)) LOG("shorts: fim da fila, esperando a proxima leva (%s)", shortsFeed.pending ? "a caminho" : "por pedir");
    if (shortsFeed.wants(0, shortsQueue.size(), now, true)) shortsRequestMore(now);
  }
}

// O Short acabou: vai para o seguinte da fila; no último, espera a próxima leva e só repete se o YouTube não tem mais (como o Short no celular).
inline void UiContext::shortsEnded() {
  uint64_t now = SDL_GetTicks();
  if (shelf.shortOpenedAt && now - shelf.shortOpenedAt < 1000) return;  // Short curtíssimo: espera 1 s para não virar laço de pedidos
  shelf.shortOpenedAt = now;
  if (playerUI.panel == PlayerUI::COMMENTS_PANEL) {  // lendo comentários: o Short repete no lugar, os comentários são deste e não podem trocar por baixo
    LOG("shorts: comentarios abertos, repetindo %s", playing.id.c_str()); startVideo(playing, 0, false);
    playerUI.panel = PlayerUI::COMMENTS_PANEL;  // o startVideo fecha os painéis do player; mesmo vídeo, então lista, foco e respostas seguem como estavam
    return;
  }
  int at = shortsIndex();
  if (at >= 0 && at + 1 >= (int)shortsQueue.size()) shortsExtend();
  if (at >= 0 && at + 1 < (int)shortsQueue.size()) { Video v = shortsQueue[(size_t)at + 1]; shelf.shortsFocus = 0; startVideo(v, 0, false); }
  else if (at >= 0 && !shortsFeed.ended && (shortsFeed.pending || now >= shortsFeed.retryAt)) {
    if (shortsFeed.beginWait(now)) LOG("shorts: acabou o ultimo da fila, esperando a proxima leva");  // a leva chega e o main.cpp avança; enquanto isso o último fica parado no fim (sem recomeçar a cada segundo)
    if (shortsFeed.wants(0, shortsQueue.size(), now)) shortsRequestMore(now);
  }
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
    } else if (focus == 3) { playerUI.panel = PlayerUI::COMMENTS_PANEL; }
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
  // Com os comentários abertos o Short encolhe para a esquerda (caixa 9:16 do painel) e segue tocando; sem ações nem dicas ao lado.
  const bool compact = playerUI.panel == PlayerUI::COMMENTS_PANEL;
  const auto box = display::commentsLayout(ui::W, true, g.rtlText);
  gfx::rect(g, 0, 0, ui::W, ui::H, rgb(0x000000), 0);
  float scale = g.scale, scaleX = g.scaleX, insetX = g.insetX, insetY = g.insetY;
  g.scaleX = g.scale = 1; g.insetX = g.insetY = 0;
  gfx::rect(g, 0, 0, g.extent.width, g.extent.height, rgb(0x000000));
  if (!compact) { ambientDraw(); gfx::videoQuad(g, 0, 0, g.extent.width, g.extent.height, 1, false); }
  g.scale = scale; g.scaleX = scaleX; g.insetX = insetX; g.insetY = insetY;
  if (compact) gfx::videoQuad(g, box.vx, box.vy, box.vw, box.vh, 1, false);

  // Largura do Short em unidades do canvas: 9:16 em pé, mas um Short 4:3 ou quadrado ocupa mais da tela, e as colunas ao lado partem da
  // proporção real do vídeo (a mesma conta de gfx::videoQuad), não de 9:16.
  float contentW = std::floor(ui::H * 9 / 16);
  if (!compact && g.video && g.video->ready && g.video->w > 0 && g.video->h > 0) {
    const auto fit = display::videoRect((float)g.extent.width, (float)g.extent.height, (float)g.video->w, (float)g.video->h, false, g.pixelAspect);
    contentW = std::clamp(fit.w / scaleX, 120.f, (float)ui::W * 1.25f);
  }
  const bool wideShort = !compact && contentW > std::floor(ui::H * 9 / 16) + 2;
  const float vw = compact ? box.vw : std::min(contentW, (float)ui::W), vx = compact ? box.vx : (ui::W - vw) / 2;
  const float vy = compact ? box.vy : 0, vb = compact ? box.vy + box.vh : ui::H;  // topo e base do Short
  // Bordas reais do Short em unidades do canvas. O Short em tela cheia ocupa a altura do framebuffer e o canvas só a área segura (a TV SD tira 5%
  // de cada borda): a borda real fica além de vx. O degradê do título e a barra de progresso vão até ela, não até vx+vw (sobrava faixa sem degradê).
  const float realHalf = compact ? vw / 2 : contentW / 2;
  const float edgeL = compact ? vx : std::min(vx, ui::W / 2 - realHalf), edgeR = compact ? vx + vw : std::max(vx + vw, ui::W / 2 + realHalf);
  const int focus = compact ? 0 : shelf.shortsFocus;
  const std::string& title = dearrow::title(playing.id, !captions.title.empty() ? captions.title : pl.title.empty() ? playing.title : pl.title, !nav.musicNow);
  const std::string& channel = captions.channel.empty() ? playing.channel : captions.channel;
  gfx::vgrad(g, edgeL, vb - 220, edgeR - edgeL, 220, {0, 0, 0, 0}, {0, 0, 0, 0.85f});
  static float shortWidth = -1;  // o Short encolhe com os comentários abertos: a quebra do título muda com a largura
  if (shortTitle != title || shortLang != settings.lang || shortWidth != vw) {
    shortTitle = title; shortLang = settings.lang; shortWidth = vw;
    shortLines = gfx::wrap(g, ui::F_BODY, title, vw - 44, 2);
  }
  const ShortsText text = shortsTextLayout(shortLines.size(), g.fonts[ui::F_BODY].lineH, g.fonts[ui::F_H2].lineH, vb);
  float y = text.titleY;
  for (const auto& line : shortLines) { gfx::textBox(g, ui::F_BODY, line, vx + 22, y, vw - 44, ui::TEXT); y += g.fonts[ui::F_BODY].lineH + 2; }
  if (!channel.empty()) gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, channel, vw - 44), vx + 22, text.channelY, ui::TEXT);
  double dur = pl.duration, pos = pl.position();
  float frac = dur > 0 ? (float)std::clamp(pos / dur, 0.0, 1.0) : 0;
  gfx::rect(g, edgeL, vb - 4, edgeR - edgeL, 4, {1, 1, 1, 0.25f});
  if (frac > 0) gfx::rect(g, edgeL, vb - 4, (edgeR - edgeL) * frac, 4, ui::A1);
  const float mx = vx + vw / 2, my = vy + (vb - vy) / 2;  // centro do Short
  if (pl.paused && !pl.waiting()) {
    gfx::rect(g, mx - 36, my - 36, 72, 72, {0, 0, 0, 0.6f}, 36);
    gfx::rect(g, mx - 14, my - 17, 9, 34, rgb(0xffffff), 3);
    gfx::rect(g, mx + 5, my - 17, 9, 34, rgb(0xffffff), 3);
  }
  if (compact) { if (pl.waiting()) spinner(g, mx, my, 26, t); return; }
  const bool rtl = g.rtlText;
  // Dicas ao lado do vídeo, depois da coluna de ações (como na proposta A4); no árabe, espelhadas para o lado esquerdo.
  const float hy = ui::H / 2 - 110, hw0 = 290;
  float hx = rtl ? std::max(16.f, vx - 150 - hw0) : vx + vw + 150;
  using ctl::Act; const auto C = ctl::Ctx::Shorts;
  float hintL = 0, hintR = 0;
  // Ações ao lado, como no celular.
  float labelW = 58;  // largura do rótulo mais comprido da coluna de ações
  for (K k : {K::Like, K::Dislike, K::Comments, K::Channel}) labelW = std::max(labelW, gfx::textWidth(g, ui::F_TINY, tr(k)));
  float cx = rtl ? vx - 56 : vx + vw + 56;
  const bool sdWide = (!ui::narrow && g.insetX > 0) || wideShort;  // 480 em 16:9 (anamórfico ou 480w) tem o recuo da área segura, como o 4:3; Short largo, a borda mais fora
  if (ui::narrow || sdWide) {
    // Com a conta em vx o fundo das dicas cobria 4 px do Short em 640x480 (medido no pixel), e a coluna de ações cobria a faixa do Short do
    // lado dela (bolinhas e rótulos, até ~30 px com texto Maior). Em HD sem recuo e com Short em pé nada muda.
    const float need = labelW / 2 + 12 + 4;  // o fundo da coluna encosta a 4 da borda real
    cx = rtl ? std::min(cx, edgeL - need) : std::max(cx, edgeR + need);
    // Short que ocupa a tela inteira (4:3 num 4:3, quadrado em tela estreita): não há lado de fora. A coluna fica sobre a borda do Short, dentro da tela.
    const float room = labelW / 2 + 12 + 8;
    cx = rtl ? std::max(cx, room) : std::min(cx, ui::W - room);
  }
  float hintsW = 0; int hintRows = 0;
  const float hintPad = ui::narrow ? 10 : 14;  // folga do fundo escuro em volta das dicas (4:3 aperta 4 px de cada lado)
  const int hf = ui::narrow ? ui::F_HINT : ui::F_SMALL;  // 4:3: rótulos menores, para as dicas caberem ao lado do Short sem cobri-lo
  {  // Medida do fundo escuro atrás das dicas: um Short deitado (ou claro) passa por trás delas e o cinza das dicas some (2,3:1 medido sobre vídeo claro).
    // Alfa .82 deixa o texto acima de 4,5:1 até sobre branco; sobre o preto de um Short em pé o fundo não aparece.
    const float d = ui::large ? std::max(36.f, g.fonts[ui::F_TINY].size + 10) : 24;
    float wMax = 40 * d / 24 + 8 + gfx::textWidth(g, hf, focus ? tr(K::ChooseRow) : tr(K::ShortsStep)) + 26;
    hintRows = 1 + (focus ? 1 : 0);
    if (focus) wMax = std::max(wMax, ctlHintWidth(g, C, Act::PlayPause, settings.lang, K::Open, hf));
    for (Act a : {Act::WatchLater, Act::Pause, Act::Options, Act::Back, Act::VolumeDown}) {
      wMax = std::max(wMax, ctlHintWidth(g, C, a, settings.lang, a == Act::Pause ? (pl.paused ? K::Resume : K::Pause) : a == Act::Back && focus ? K::Close : K::None, hf)); ++hintRows;
    }
    hintsW = wMax - 26 + 2 * hintPad;
  }
  // Tela estreita (4:3): depois da coluna de ações sobram ~140 px e as dicas não cabem ali. Elas vão para o outro lado do Short, com o rótulo
  // menor (F_HINT), e só entram se couberem FORA dele: nunca cobrem o Short (decisão de 2026-12-14; antes cobriam até um quarto dele).
  // Se nem assim couberem (tradução muito longa), somem; os botões seguem valendo. Em tela larga nada muda.
  bool hintsBesideActions = true, hintsShown = true;
  if (ui::narrow) {
    float left = rtl ? std::max(2.f, cx - 398) : cx + 80;
    if (rtl ? left + hintsW > cx - 58 - 8 : left + hintsW > ui::W - 16) {
      hintsBesideActions = false;
      // O fundo encosta a 4 da borda real (o texto fica a 4 + hintPad dela) e pode passar da área segura, onde é preto sobre preto; o texto não passa.
      left = rtl ? edgeR + 4 : edgeL - 4 - hintsW;
      hintsShown = rtl ? left + hintsW - hintPad <= ui::W : left + hintPad >= 0;
    }
    hx = left + hintPad;
    static float loggedW = -1; static bool loggedShown = true;
    if (hintsW != loggedW || hintsShown != loggedShown) {
      loggedW = hintsW; loggedShown = hintsShown;
      LOG("shorts: dicas 4:3 %s, fundo %.0f px de %.0f livres ao lado do Short", hintsShown ? "visiveis" : "ocultas (nao cabem fora do Short)", hintsW,
          rtl ? ui::W + hintPad - (edgeR + 4) : edgeL - 4 + hintPad);
    }
  } else if (sdWide) {
    // A coluna andou para fora do Short; as dicas vêm junto, a 10 do fundo dela. Se assim passarem da área segura (texto Maior),
    // vão para o outro lado do Short, que em 16:9 tem espaço de sobra.
    const float colEdge = labelW / 2 + 12 + 10;
    float left = rtl ? cx - colEdge - hintsW : cx + colEdge;
    if (rtl ? left < 0 : left + hintsW > ui::W) {
      hintsBesideActions = false;
      left = rtl ? edgeR + 4 : edgeL - 4 - hintsW;
      hintsShown = rtl ? left + hintsW <= ui::W : left >= 0;
    }
    hx = left + hintPad;
  }
  if (hintsShown) {
    hintL = hx - hintPad; hintR = hintL + hintsW;
    gfx::rect(g, hintL, hy - 12, hintR - hintL, (float)hintRows * 40 - 16 + 24, {0, 0, 0, 0.82f}, 16);
  }
  if (!hintsShown || !hintsBesideActions) { hintL = ui::W; hintR = 0; }  // o fundo das dicas não limita a coluna de ações
  // Espaço entre ações pelo tamanho real do rótulo (480p e texto grande não encostam no botão de baixo).
  const float step = 58 + g.fonts[ui::F_TINY].lineH + 26, top = ui::H / 2 - step * 1.5f;
  const bool liked = likeState == "LIKE", disliked = likeState == "DISLIKE";
  struct Action { icons::PlayerIcon icon; const char* label; bool marked; };
  const Action actions[] = {{icons::THUMBS_UP, tr(K::Like), liked}, {icons::THUMBS_DOWN, tr(K::Dislike), disliked},
                            {icons::CHAT_CIRCLE_TEXT, tr(K::Comments), false}, {icons::USER_CIRCLE, tr(K::Channel), false}};
  {  // O mesmo fundo atrás da coluna de ações: os rótulos em cinza ficavam a 2,3:1 sobre vídeo claro. Fica entre o Short e o fundo das dicas;
    // em tela larga só entra no Short o que um rótulo comprido (Maior) já ocupa dele; no 4:3 a coluna inteira fica fora.
    float l = cx - labelW / 2 - 12, r = cx + labelW / 2 + 12;
    if (rtl) { l = std::max(l, hintR); r = std::min(r, std::max(edgeL, cx + labelW / 2 + 4)); }
    else { l = std::max(l, std::min(edgeR, cx - labelW / 2 - 4)); r = std::min(r, hintL); }
    const float colTop = top - 29 - 10, colBottom = top + 3 * step + 34 + g.fonts[ui::F_TINY].lineH + 8;
    gfx::rect(g, l, colTop, r - l, colBottom - colTop, {0, 0, 0, 0.82f}, 16);
  }
  for (int i = 0; i < 4; ++i) {
    float cy = top + (float)i * step;
    shortsIcon(g, actions[i].icon, cx, cy, focus == i + 1, actions[i].marked);
    gfx::text(g, ui::F_TINY, actions[i].label, cx, cy + 34, focus == i + 1 ? ui::TEXT : ui::MUTED, 1);
  }
  if (hintsShown) {
    const Color ink = ui::narrow ? ui::TEXT : ui::MUTED;  // 4:3: rótulo menor em branco, que a TV de tubo borra menos que o cinza
    hint(g, hx, hy, tr(K::BtnVertical), XG, focus ? tr(K::ChooseRow) : tr(K::ShortsStep), ink, hf);
    // A só aparece com o foco nas ações (abrir); no vídeo ele pausa como o Menu, que já tem a dica de pausar/retomar.
    float ry = hy + 40;
    if (focus) { ctlHint(g, hx, ry, C, Act::PlayPause, settings.lang, K::Open, ink, hf); ry += 40; }
    for (Act a : {Act::WatchLater, Act::Pause, Act::Options, Act::Back, Act::VolumeDown}) {
      ctlHint(g, hx, ry, C, a, settings.lang, a == Act::Pause ? (pl.paused ? K::Resume : K::Pause) : a == Act::Back && focus ? K::Close : K::None, ink, hf);
      ry += 40;
    }
  }
  volumeHud(now);
  if (pl.waiting()) {
    spinner(g, mx, my, 26, t);
  } else if (shortsFeed.waiting) spinner(g, mx, my, 26, t);  // ↓ no último Short da fila: a próxima leva está vindo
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
