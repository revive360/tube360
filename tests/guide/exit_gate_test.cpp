// Portão de saída do Guide: timer de desligamento, "Sair" e fechar a janela esperam o Guide fechar (sair com ele aberto trava o console),
// mas no máximo 5 min: depois disso saem mesmo assim (um "fechou" perdido não prende o console para sempre).
#include "../../client/src/guide_watch.hpp"
#include <cassert>
#include <cstdio>
int main() {
  GuideWatch g; GuideWatch::Gate gate; int reports = 0, held = 0, gaveUp = 0; bool guide = false; uint64_t now = 0, waited = 0;
  auto sample = [&] { g.sample(now, [&] { return guide; }, [&](bool) { ++reports; }); };
  auto hold = [&] { ++held; };
  auto giveUp = [&](uint64_t ms) { ++gaveUp; waited = ms; };
  auto ready = [&](GuideWatch::Gate& x, bool wanted) { return g.exitReady(x, wanted, now, hold, giveUp); };
  sample();
  assert(!ready(gate, false));                            // ninguém quer sair: nada
  assert(ready(gate, true) && held == 0);                 // Guide fechado: sai na hora
  guide = true; now += 300; sample(); assert(g.open && reports == 1);
  for (int i = 0; i < 40; ++i) { now += 250; sample(); assert(!ready(gate, true)); }   // 10 s de Guide aberto: segura
  assert(held == 1 && gaveUp == 0);                       // avisa uma vez só
  assert(!ready(gate, false));
  guide = false; now += 250; sample(); assert(!g.open && reports == 2);
  assert(ready(gate, true) && held == 1 && gaveUp == 0);  // fechou: sai
  guide = true; now += 250; sample(); assert(!ready(gate, true) && held == 2);   // outra abertura avisa de novo
  guide = false; now += 250; sample(); assert(ready(gate, true));
  // Sessão que já começa com o Guide aberto.
  GuideWatch h; bool open = true; int r = 0; h.sample(0, [&] { return open; }, [&](bool) { ++r; });
  assert(r == 1 && !h.exitReady(gate, true, 0, hold, giveUp));
  // Teto de 5 min: "fechou" perdido. Segura até 299,75 s e solta aos 300 s, uma vez, dizendo quanto esperou.
  {
    GuideWatch lost; GuideWatch::Gate x; bool o = true; int hs = 0, gs = 0; uint64_t waitedMs = 0;
    lost.sample(0, [&] { return o; }, [&](bool) {});
    auto step = [&](uint64_t t) { return lost.exitReady(x, true, t, [&] { ++hs; }, [&](uint64_t ms) { ++gs; waitedMs = ms; }); };
    assert(!step(1000) && hs == 1);                       // o relógio começa no primeiro aviso, não em 0
    assert(!step(1000 + 299750) && gs == 0);
    assert(step(1000 + 300000) && gs == 1 && waitedMs == 300000);
    assert(!step(2000000) && hs == 2);                    // gate zerado: uma saída nova (outra tentativa) espera de novo
  }
  // Duas saídas, dois relógios: o timer não é reiniciado pelo "Sair" que pergunta todo quadro com wanted=false.
  {
    GuideWatch w; GuideWatch::Gate quit, timer; bool o = true; int gs = 0;
    w.sample(0, [&] { return o; }, [&](bool) {});
    auto hold2 = [] {}; auto give2 = [&](uint64_t) { ++gs; };
    for (uint64_t t = 0; t < 300000; t += 16) { assert(!w.exitReady(quit, false, t, hold2, give2)); assert(!w.exitReady(timer, true, t, hold2, give2)); }
    assert(w.exitReady(timer, true, 300016, hold2, give2) && gs == 1);
  }
  std::puts("PASS guide exit gate");
}
