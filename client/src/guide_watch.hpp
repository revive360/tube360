#pragma once
#include <cstdint>

// Vigia o Guide (e os diálogos do XAM) pela notificação XN_SYS_UI, que o XAM manda ao título quando abre e fecha (xsdk_system_ui_open).
// Não depende do display. No display do kernel (SD/entrelaçado) o Guide aparece pela troca de endereço da superfície do XAM (patch v10 do xsdk) e
// ninguém verificou no console que a notificação chega nesse modo: a ausência de linha "guide:" num relatório não prova que o Guide não foi usado.
// Saída por conta própria (timer de desligamento, "Sair", fechar a janela) espera o Guide fechar: sair com ele aberto trava o console (o thread do
// Guide gira esperando o fence; docs/HARDWARE.md do xsdk). exitReady() é o portão: devolve true com o Guide fechado (ou depois de maxWaitMs, 5 min) e avisa uma vez que está esperando.
// A linha mostra, numa sessão não fechada, se ela terminou com o Guide aberto (Xbox Home, desligar pelo Guide). Só observa; não decide
// se a sessão é limpa.
struct GuideWatch {
  static constexpr uint64_t intervalMs = 250;
  uint64_t checked = 0;
  bool primed = false, open = false;
  // Uma espera por tipo de saída (Gate): "Sair" e o timer de desligamento não compartilham o relógio. O Guide aberto por mais de maxWaitMs
  // (um "fechou" perdido, ou o ouvinte que nasceu com o Guide já aberto) não prende o console para sempre: depois do teto sai/desliga mesmo assim.
  struct Gate { bool reported = false; uint64_t since = 0; };
  static constexpr uint64_t maxWaitMs = 5 * 60 * 1000;
  template <class Hold, class GiveUp> bool exitReady(Gate& gate, bool wanted, uint64_t nowMs, Hold hold, GiveUp giveUp) {
    if (!wanted) return false;
    if (!open) { gate = {}; return true; }
    if (!gate.reported) { gate.reported = true; gate.since = nowMs; hold(); }
    if (nowMs - gate.since < maxWaitMs) return false;
    giveUp(nowMs - gate.since);
    gate = {};
    return true;
  }
  template <class Read, class Report> void sample(uint64_t nowMs, Read read, Report report) {
    if (primed && nowMs - checked < intervalMs) return;
    checked = nowMs;
    bool value = read();
    if (!primed) { primed = true; open = value; if (value) report(true); return; }
    if (value != open) { open = value; report(value); }
  }
};
