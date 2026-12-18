// C3 retomada: máquina de tentativas, backoff e ponto de retomada. Sem SDL.
#include "../../client/src/playback_recovery.hpp"
#include <cassert>
#include <cstdio>

static int checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { std::printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

static int testRecovery() {
  using playback::Recovery;
  Recovery r; double at = -1;
  auto upd = [&](uint64_t now, bool failed, bool playing, double pos, const char* err = "console", bool live = false, bool nest = false, const char* id = "v1") {
    return r.update(now, id, failed, playing, pos, err, live, nest, at);
  };
  // toca, falha no meio: espera o backoff e retoma 2 s antes
  CHECK(upd(0, false, true, 100) == Recovery::NONE);
  CHECK(upd(1000, false, true, 130) == Recovery::NONE);
  CHECK(upd(1100, true, false, 130) == Recovery::WAIT && r.active(1100) && r.attempts == 1 && r.scheduled);
  CHECK(upd(2000, true, false, 130) == Recovery::WAIT);                    // 1,5 s ainda não passou
  CHECK(upd(2600, true, false, 130) == Recovery::RETRY && at == 128);
  CHECK(r.active(2700));                                                    // pedido recém-feito: cartão segue escondido
  CHECK(upd(2800, true, false, 0) == Recovery::WAIT);                       // ainda FAILED por um instante, sem nova tentativa
  CHECK(upd(2900, false, false, 0) == Recovery::NONE && !r.active(2900));   // CONNECTING
  CHECK(upd(4000, false, true, 129) == Recovery::NONE);
  // falha de novo: segunda tentativa com backoff maior (3 s)
  CHECK(upd(5000, true, false, 135) == Recovery::WAIT && r.attempts == 2);
  CHECK(upd(7900, true, false, 135) == Recovery::WAIT);
  CHECK(upd(8100, true, false, 135) == Recovery::RETRY && at == 133);
  CHECK(upd(9300, false, true, 133) == Recovery::NONE);
  // tocar 20 s seguidos devolve as tentativas
  CHECK(upd(30000, false, true, 154) == Recovery::NONE && r.attempts == 0);
  // limite: três tentativas sem tocar e o cartão aparece
  uint64_t t = 40000;
  for (int i = 1; i <= 3; ++i) {
    CHECK(upd(t, true, false, 200) == Recovery::WAIT && r.attempts == i);
    t += Recovery::kBackoffMs[i - 1] + 1;
    CHECK(upd(t, true, false, 200) == Recovery::RETRY);
    t += 1200; CHECK(upd(t, false, false, 0) == Recovery::NONE); t += 100;
  }
  CHECK(upd(t, true, false, 200) == Recovery::NONE && !r.active(t));        // sem tentativas: cartão
  CHECK(upd(t + 5000, true, false, 200) == Recovery::NONE);
  // A manual no cartão (sai de FAILED sem ser pela retomada) devolve as tentativas
  CHECK(upd(t + 6000, false, false, 0) == Recovery::NONE && r.attempts == 0);
  // erros que não adiantam tentar de novo mostram o cartão na hora
  for (const char* e : {"members", "private", "age", "gone", "clock", "members_unsupported", "manual_quality_unavailable", "manual_quality_failed", "live_waiting", "Nest falhou"}) {
    Recovery q; CHECK(q.update(100, "v2", true, false, 50, e, false, false, at) == Recovery::NONE);
  }
  { Recovery q; CHECK(q.update(100, "v2", true, false, 50, "console", false, true, at) == Recovery::NONE); }   // Nest tem tratamento próprio
  // recusa na abertura (login, robô, idade, indisponível) chega como "console": sem ter tocado, só `offline` agenda retomada
  for (const char* e : {"console", "", "open"}) { Recovery q; CHECK(q.update(100, "v2", true, false, 0, e, false, false, at) == Recovery::NONE && !q.active(100)); }
  { Recovery q; CHECK(q.update(100, "v2", true, false, 0, "offline", false, false, at) == Recovery::WAIT); }
  // Relógio errado (certificado ainda não válido ou vencido) nunca é "sem rede": o cartão aparece na hora, tenha o vídeo tocado ou não.
  { Recovery q; CHECK(q.update(0, "vc", true, false, 0, "clock", false, false, at) == Recovery::NONE); }
  { Recovery q; q.update(0, "vd", false, true, 50, "", false, false, at); CHECK(q.update(100, "vd", true, false, 50, "clock", false, false, at) == Recovery::NONE); }
  // Sem rede ao ABRIR (nunca tocou): 2 tentativas (1,5 s + 3 s) e o cartão; já tocando, as 3 de sempre.
  { Recovery q; q.update(0, "v3", true, false, 0, "offline", false, false, at); CHECK(q.update(1600, "v3", true, false, 0, "offline", false, false, at) == Recovery::RETRY);
    CHECK(q.update(1700, "v3", true, false, 0, "offline", false, false, at) == Recovery::WAIT);   // settleUntil
    CHECK(q.update(3000, "v3", true, false, 0, "offline", false, false, at) == Recovery::WAIT);   // 2ª tentativa agendada
    CHECK(q.update(6100, "v3", true, false, 0, "offline", false, false, at) == Recovery::RETRY);
    CHECK(q.update(7200, "v3", true, false, 0, "offline", false, false, at) == Recovery::NONE); }
  for (const char* e : {"console", "", "open"}) {   // já tocou: erro de decodificação ou fluxo que caiu no meio merece retomada
    Recovery q; q.update(0, "v2", false, true, 40, "", false, false, at);
    CHECK(q.update(100, "v2", true, false, 40, e, false, false, at) == Recovery::WAIT);
  }
  { // painel aberto pelo usuário durante a espera: o RETRY só sai quando ele fecha (startVideo fecharia o painel)
    Recovery q; q.update(0, "P", false, true, 30, "", false, false, at);
    q.update(10, "P", true, false, 30, "console", false, false, at);
    CHECK(q.update(5000, "P", true, false, 30, "console", false, false, at, true) == Recovery::WAIT);
    CHECK(q.update(6000, "P", true, false, 30, "console", false, false, at, true) == Recovery::WAIT);
    CHECK(q.update(6100, "P", true, false, 30, "console", false, false, at, false) == Recovery::RETRY && at == 28);
  }
  { // live volta do começo da transmissão atual (posição 0), não do tempo antigo
    Recovery q; q.update(0, "L", false, true, 500, "", true, false, at);
    q.update(100, "L", true, false, 500, "offline", true, false, at);
    CHECK(q.update(1700, "L", true, false, 500, "offline", true, false, at) == Recovery::RETRY && at == 0);
  }
  { // início do vídeo: não rebobina abaixo de 10 s; falha de abertura (nunca tocou) retoma de 0
    Recovery q; q.update(0, "S", false, true, 6, "", false, false, at);
    q.update(10, "S", true, false, 6, "console", false, false, at);
    CHECK(q.update(1600, "S", true, false, 6, "console", false, false, at) == Recovery::RETRY && at == 6);
    Recovery z; z.update(0, "Z", true, false, 0, "offline", false, false, at);
    CHECK(z.update(1600, "Z", true, false, 0, "offline", false, false, at) == Recovery::RETRY && at == 0);
  }
  { // vídeo diferente zera tudo (a contagem é por vídeo)
    Recovery q; q.update(0, "A", true, false, 10, "offline", false, false, at); CHECK(q.attempts == 1);
    q.update(10, "B", false, true, 5, "", false, false, at); CHECK(q.attempts == 0 && q.video == "B");
  }
  return 0;
}

int main() {
  if (int e = testRecovery()) return e;
  std::printf("c3 retomada: %d verificacoes ok\n", checks);
  return 0;
}
