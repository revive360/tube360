// C2: contas do cache e dos pedidos da prévia ao buscar. Sem SDL nem GPU, para testar à parte: o que baixar, o que já está na memória,
// qual vaga reaproveitar e quando um resultado atrasado deve ser jogado fora (o usuário soltou o botão ou o vídeo mudou).
#pragma once
#include <cstdint>

namespace storyboard {
// Poucas folhas na GPU de cada vez (uma folha 5x5 de 160x90 tem ~1,4 MB em RGBA).
struct SheetCache {
  static constexpr int kSlots = 3;
  struct Slot { int sheet = -1; uint64_t used = 0; };
  Slot slots[kSlots];
  int find(int sheet) const { for (int i = 0; i < kSlots; ++i) if (slots[i].sheet == sheet) return i; return -1; }
  // Vaga vazia, senão a menos usada. -1 quando todas foram desenhadas há menos de 3 quadros (a GPU ainda pode estar lendo).
  int victim(uint64_t frame) const {
    int best = -1;
    for (int i = 0; i < kSlots; ++i) {
      if (slots[i].sheet < 0) return i;
      if (slots[i].used + 3 > frame) continue;
      if (best < 0 || slots[i].used < slots[best].used) best = i;
    }
    return best;
  }
  void put(int slot, int sheet, uint64_t frame) { slots[slot].sheet = sheet; slots[slot].used = frame; }
  void touch(int slot, uint64_t frame) { slots[slot].used = frame; }
  void clear() { for (auto& s : slots) s = {}; }
};

// Um pedido por vez, o mais novo vence. `generation` sobe quando o usuário solta o botão ou o vídeo muda: o que ainda estiver
// baixando chega com geração velha e é descartado.
struct Requests {
  uint64_t generation = 1;
  int wanted = -1, inFlight = -1, failedSheet = -1;
  uint64_t failedUntil = 0;
  // true se é preciso mandar o worker baixar `sheet` agora. Uma folha que falhou espera 3 s antes de ser pedida de novo.
  bool want(int sheet, bool resident, uint64_t now) {
    wanted = sheet;
    if (resident || inFlight == sheet || (sheet == failedSheet && now < failedUntil)) return false;
    inFlight = sheet; return true;
  }
  void arrived(int sheet) { if (inFlight == sheet) inFlight = -1; }
  void failed(int sheet, uint64_t now) { arrived(sheet); failedSheet = sheet; failedUntil = now + 3000; }
  bool current(uint64_t gen) const { return gen == generation; }
  void cancel() { ++generation; wanted = inFlight = -1; }
};
}  // namespace storyboard
