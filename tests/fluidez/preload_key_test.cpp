// A chave da pré-carga inclui o "Volume estável": o pedido do player escolhe (ou descarta) a faixa DRC por ele, então um vídeo pré-carregado com a opção
// num estado não pode ser adotado com a opção no outro.
#define LOG(...) (std::printf(__VA_ARGS__), std::printf("\n"))
#include <cstdio>
#include "../../client/src/preload_next.hpp"
#include <cassert>
#include <cstdio>
int main() {
  player::Preload::Key on{"video000002", "original", 1080, 0, 0, true}, off = on; off.stable = false;
  assert(on == on && off == off);
  assert(!(on == off));
  player::Preload p;                       // want() com a chave de uma opção e take() com a da outra não entregam nada
  assert(!p.take(on) && !p.take(off));
  std::puts("PASS preload key (stable volume)");
}
