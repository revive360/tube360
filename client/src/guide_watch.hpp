#pragma once
#include <cstdint>

// O Guide aberto aparece como quadros que o XAM desenha por baixo dele: xsdk_present_stats().system_frames cresce enquanto ele está na tela.
// A linha no log do app mostra, num relatório de sessão não fechada, se ela terminou com o Guide aberto (Xbox Home, desligar pelo Guide)
// ou sem ele (queda, botão de energia, cabo). Só observa; não decide se a sessão é limpa.
struct GuideWatch {
  static constexpr uint64_t intervalMs = 250, closeAfterMs = 600;
  uint32_t frames = 0;
  uint64_t checked = 0, moved = 0;
  bool primed = false, open = false;
  template <class Read, class Report> void sample(uint64_t nowMs, Read read, Report report) {
    if (primed && nowMs - checked < intervalMs) return;
    checked = nowMs;
    uint32_t value = read();
    if (!primed) { primed = true; frames = value; return; }
    if (value != frames) {
      frames = value; moved = nowMs;
      if (!open) { open = true; report(true, value); }
      return;
    }
    if (open && nowMs - moved >= closeAfterMs) { open = false; report(false, value); }
  }
};
