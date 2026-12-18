// Player: capítulos (C1), prévia ao buscar (C2) e retomada da reprodução (C3). Métodos do UiContext chamados por ganchos de uma linha
// em ui_player.hpp (marcados // C1, // C2, // C3). O estado mora em `p123` (player_c123.hpp).
#pragma once
#include "ui_context.hpp"

// Dados novos do player (pl.media pronto): capítulos da descrição e o spec do storyboard. Shorts e música não têm barra de busca.
inline void UiContext::p123MediaReady() {
  if (playing.shortForm || pl.playingAudio || nav.musicNow) { p123.chapters.clear(); p123.preview.reset(g); return; }
  p123.chapters.set(playing.id, pl.media.chapters);
  p123.preview.load(g, playing.id, pl.media.storyboardSpec, pl.media.duration);
  LOG("player: %u capitulos, storyboard %s", (unsigned)pl.media.chapters.size(), p123.preview.ready() ? "pronto" : "sem prévia");
}

// Uma vez por quadro, com o player na tela: capítulos para a barra, folhas da prévia e a retomada de uma falha.
inline void UiContext::p123Update(uint64_t now) {
  if ((screen != PLAYER && !miniOn) || playing.shortForm || nav.musicNow) { p123.recovery = playback::Recovery{}; return; }
  // As marcas e o nome do capítulo na barra já saem de `captions.chapters`; o carregador de legendas troca esse vetor, então ele é recopiado.
  if (captions.chapters.size() != p123.chapters.marks.size()) {
    captions.chapters.clear();
    for (const auto& m : p123.chapters.marks) captions.chapters.push_back({m.start, m.title});
  }
  if (pl.state == player::FAILED && playerUI.panel == PlayerUI::CHAPTERS) playerUI.panel = PlayerUI::NONE;  // o cartão de falha fica por cima
  p123.preview.tick(g, frame, now, seekHold.active, seekHold.target);
  const bool failed = pl.state == player::FAILED, playingNow = pl.state == player::PLAYING || pl.state == player::BUFFERING;
  double resume = 0;
  auto action = p123.recovery.update(now, playing.id, failed, playingNow, pl.position(), pl.error, pl.live, pl.nestFailed, resume, playerUI.panel != PlayerUI::NONE);
  if (p123.recovery.scheduled) {
    p123.recovery.scheduled = false;
    LOG("recuperacao: %s falhou (%s) em %.1f, tentativa %d/%d em %llu ms", playing.id.c_str(), pl.error.c_str(), pl.position(), p123.recovery.attempts,
        playback::Recovery::kMaxAttempts, (unsigned long long)(p123.recovery.retryAt - now));
  }
  if (action == playback::Recovery::RETRY) {
    LOG("recuperacao: tentativa %d/%d, retoma %s em %.1f", p123.recovery.attempts, playback::Recovery::kMaxAttempts, playing.id.c_str(), resume);
    startVideo(playing, resume, playerFromRemote);
  } else if (action == playback::Recovery::NONE && failed && p123.recovery.attempts >= playback::Recovery::kMaxAttempts && !p123.recovery.exhaustedLogged) {
    p123.recovery.exhaustedLogged = true;
    LOG("recuperacao: %s sem sucesso apos %d tentativas (%s), cartao de falha", playing.id.c_str(), p123.recovery.attempts, pl.error.c_str());
  }
}

// C1: ↑ na barra de progresso (controles à mostra, sem foco na fileira de ícones) abre a lista de capítulos. Só se o vídeo tem capítulos.
inline bool UiContext::p123OpenChapters(uint64_t now) {
  if (!p123.chapters.available() || pl.live || pl.state == player::FAILED || pl.state == player::CONNECTING || seekHold.active) return false;
  if (!playerUI.visible(now) || playerUI.options || playerUI.panel != PlayerUI::NONE) return false;
  playerUI.panel = PlayerUI::CHAPTERS; p123.chapters.open(pl.position());
  LOG("capitulos: lista aberta (%u), atual %d", (unsigned)p123.chapters.marks.size(), p123.chapters.sel);
  return true;
}

// C1: ↑ ↓ escolhem, A pula para o início do capítulo (a pausa é mantida, como ao soltar a busca), B fecha (tratado antes, em playerPanelInput).
inline void UiContext::p123ChaptersInput(uint64_t now) {
  auto& list = p123.chapters;
  if (in.hit(Input::UP) || in.hit(Input::LEFT)) list.move(-1);
  if (in.hit(Input::DOWN) || in.hit(Input::RIGHT)) list.move(1);
  if (in.hit(Input::A)) {
    const double to = list.target(pl.duration); const bool paused = pl.paused;
    LOG("capitulos: salto para %d (%s) em %.1f", list.sel, list.marks[(size_t)list.sel].title.c_str(), to);
    playerUI.panel = PlayerUI::NONE; playerUI.touch(now);
    if (pl.state == player::CONNECTING) { toast = tr(K::PlayerSeekWait); toastUntil = now + 2500; return; }
    startVideo(playing, to, playerFromRemote); pl.setPaused(paused);
  }
  overlayUntil = now + 4000;
}

inline void UiContext::p123ChaptersDraw(uint64_t now) {
  (void)now;
  auto& list = p123.chapters;
  const float w = 720, h = 490, x = (ui::W - w) / 2, y = 100;
  gfx::rect(g, 0, 0, ui::W, ui::H, {0, 0, 0, 0.55f});
  gfx::shadow(g, x, y + 10, w, h, 24, 32, 0.6f);
  gfx::rect(g, x, y, w, h, ui::SURFACE, 24);
  gfx::text(g, ui::F_BIG, tr(K::Chapters), x + 36, y + 28, ui::TEXT);
  gfx::text(g, ui::F_H2, std::to_string(list.sel + 1) + " / " + std::to_string(list.marks.size()), x + w - 36, y + 35, ui::A2, 2);
  const int current = chapters::at(list.marks, pl.position());
  const bool hours = !list.marks.empty() && list.marks.back().start >= 3600;
  const float timeW = gfx::textWidth(g, ui::F_BODY, hours ? "0:00:00" : "00:00");
  for (int i = list.top; i < std::min((int)list.marks.size(), list.top + chapters::List::kRows); ++i) {
    const float ry = y + 90 + (i - list.top) * 58;
    const bool focused = i == list.sel;
    gfx::rect(g, x + 30, ry, w - 60, 50, focused ? ui::TEXT : ui::SURFACE2, 10);
    if (i == current) gfx::rect(g, x + 42, ry + 21, 8, 8, focused ? ui::INK : ui::A1, 4);
    const float ty = ry + (50 - g.fonts[ui::F_BODY].size) / 2 - 1;
    gfx::text(g, ui::F_BODY, fmtTime(list.marks[(size_t)i].start), x + 62, ty, focused ? ui::INK : ui::MUTED);
    gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, list.marks[(size_t)i].title, w - 60 - 32 - timeW - 62 - 24), x + 62 + timeW + 20, ty, focused ? ui::INK : ui::TEXT);
  }
  float hx = hint(g, x + 36, y + h - 42, tr(K::BtnVertical), XG, tr(K::ChooseRow));
  hx = hint(g, hx, y + h - 42, "A", XA, tr(K::ChaptersGo));
  hint(g, hx, y + h - 42, "B", XB, tr(K::Back));
}

// C1: dica "↑ Capítulos" ao lado do nome do capítulo atual (só aparece se couber antes dos ícones da direita).
inline void UiContext::p123ChapterHint(float x, float y, float limit) {
  if (!p123.chapters.available()) return;
  const float w = glyphWidth(g, "↑") + 8 + gfx::textWidth(g, ui::F_SMALL, tr(K::Chapters)) + 26;
  if (x + w > limit) return;
  hint(g, x, y - glyphD(g) / 2, "↑", XG, tr(K::Chapters), ui::TEXT);
}

// C2: prévia do ponto da busca (LT/RT seguro), acima do tempo; centrada na posição do alvo na barra.
inline void UiContext::p123SeekPreview(float bottom, float barX, float barW) {
  if (!p123.preview.ready() || pl.duration <= 0) return;
  const double target = seekHold.target;
  std::string title;
  const int at = chapters::at(p123.chapters.marks, target);
  if (at >= 0) title = p123.chapters.marks[(size_t)at].title;
  const float cx = barX + barW * (float)std::clamp(target / pl.duration, 0.0, 1.0);
  p123.preview.draw(g, frame, target, cx, bottom, title, ui::F_SMALL, 240);
}

// C3: enquanto a retomada espera ou refaz o pedido, o cartão de falha fica escondido e aparece o carregando, com a tentativa.
inline void UiContext::p123RecoveryDraw(uint64_t now, double t) {
  if (pl.state != player::FAILED || !p123.recovery.active(now)) return;
  gfx::rect(g, ui::W / 2 - 170, ui::H / 2 - 62, 340, 188, {0, 0, 0, 0.72f}, 20);  // o último quadro fica parado atrás: fundo para o texto ler
  spinner(g, ui::W / 2, ui::H / 2, 26, t);
  gfx::text(g, ui::F_BODY, std::string(tr(K::PlayerReconnecting)) + " " + std::to_string(p123.recovery.attempts) + "/" + std::to_string(playback::Recovery::kMaxAttempts),
            ui::W / 2, ui::H / 2 + 46, ui::TEXT, 1);
  hint(g, ui::W / 2 - 40, ui::H / 2 + 100, "B", XB, tr(K::Back));
}
