// C3: retomada sozinha de uma reprodução que falhou no meio (rede que caiu, link que expirou, erro de decodificação). Lógica pura, sem
// SDL: o player diz o estado a cada quadro e esta máquina responde se espera, tenta de novo (e de onde) ou deixa o cartão de falha aparecer.
// O cartão de falha continua sendo a saída final: acabadas as tentativas, ele aparece com a causa, e o A tenta de novo como sempre.
#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include "i18n.hpp"

namespace playback {
struct Recovery {
  enum Action { NONE, WAIT, RETRY };
  static constexpr int kMaxAttempts = 3;
  static constexpr uint64_t kBackoffMs[kMaxAttempts] = {1500, 3000, 6000};
  static constexpr double kHealthySeconds = 20;  // tocar isto depois de uma retomada devolve as tentativas
  static constexpr double kRewindSeconds = 2;    // volta um pouco: o que estava no buffer quando caiu não foi visto inteiro

  std::string video;
  int attempts = 0;
  bool waiting = false, ours = false, wasFailed = false, exhaustedLogged = false, scheduled = false;
  uint64_t retryAt = 0, settleUntil = 0;
  double lastGood = 0, retriedFrom = -1;

  // Falhas que tentar de novo não resolve (ou que têm tratamento próprio): o cartão aparece na hora.
  // `played`: o vídeo já tocou antes de falhar. Recusa na abertura (login, robô, idade, indisponível) chega como `console`, igual a um erro
  // de decodificação, e não passa tentando de novo: só `offline` ou um vídeo que já tocava justificam a retomada.
  static bool eligible(const std::string& error, bool live, bool nestFailed, bool played) {
    if (nestFailed || !i18n::playerRetryable(error)) return false;
    if (error != "offline" && !played) return false;
    if (error == "clock" || error == "live_waiting" || error == "manual_quality_unavailable" || error == "manual_quality_failed") return false;
    if (error.find("Nest") != std::string::npos) return false;
    (void)live;
    return true;
  }
  // O cartão fica escondido enquanto a retomada está em curso (espera ou pedido recém-feito).
  bool active(uint64_t now) const { return waiting || now < settleUntil; }
  int attempt() const { return attempts; }

  // Chamado a cada quadro com o estado do player. `failed`: state==FAILED. `playing`: tocando ou carregando mais quadros.
  // Devolve o que fazer; em RETRY, `resumeAt` é de onde recomeçar.
  Action update(uint64_t now, const std::string& id, bool failed, bool playing, double position, const std::string& error, bool live,
                bool nestFailed, double& resumeAt, bool blocked = false) {
    if (id != video) { *this = Recovery{}; video = id; }
    if (playing && !failed) {
      lastGood = position; exhaustedLogged = false;
      if (retriedFrom >= 0 && position - retriedFrom >= kHealthySeconds) { attempts = 0; retriedFrom = -1; }
    }
    if (!failed) {
      // Saiu do cartão sem ser pela retomada (A manual, outro vídeo): recomeça a contagem.
      if (wasFailed && !ours && !waiting) { attempts = 0; retriedFrom = -1; }
      if (wasFailed) { ours = false; settleUntil = 0; }
      wasFailed = false; waiting = false;
      return NONE;
    }
    wasFailed = true;
    if (now < settleUntil) return WAIT;
    if (!eligible(error, live, nestFailed, lastGood > 0)) { waiting = false; return NONE; }
    if (!waiting) {
      // Sem rede ao ABRIR (nunca tocou): 2 tentativas (1,5 s + 3 s), o cartão em ~5 s em vez de ~10,5 s; o erro "offline" também cobre rede lenta que
      // estoura o prazo, então não cortamos para 1. Já tocando, as 3 de sempre.
      if (attempts >= (lastGood > 0 ? kMaxAttempts : 2)) return NONE;
      waiting = true; retryAt = now + kBackoffMs[attempts]; ++attempts; scheduled = true;
      return WAIT;
    }
    if (now < retryAt || blocked) return WAIT;  // `blocked`: painel aberto pelo usuário; o RETRY o fecharia (startVideo reinicia a interface)
    waiting = false; ours = true; settleUntil = now + 1000;
    double at = live ? 0 : std::max(lastGood, position);
    if (!live && at > 10) at -= kRewindSeconds;
    retriedFrom = at; resumeAt = at;
    return RETRY;
  }
};
}  // namespace playback
