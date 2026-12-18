// Fila dos Shorts sem fim: o estado e as contas da reposição, sem SDL nem rede (o main.cpp pede as levas, os testes alimentam à mão).
// O YouTube entrega os Shorts em levas, cada uma com o token da seguinte; a fila pede a próxima
// antes de acabar (reserva), nunca repete um Short já na fila e desiste só quando o YouTube para de mandar Short novo.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace shortsfeed {
constexpr size_t RESERVE = 8;        // pede a próxima leva quando restam menos que isto à frente do Short atual
constexpr size_t MAX_QUEUE = 500;    // teto da fila (só ids e títulos): passado dele a fila para de crescer
constexpr int MAX_DRY = 6;           // levas seguidas sem nenhum Short novo: o YouTube está repetindo, a fila acabou
constexpr uint64_t WAIT_MS = 15000;  // o ↓ sem Short pronto espera a leva; passado isto, deixa de esperar (a leva ainda entra se vier)

struct Feed {
  std::string seed, token;   // seed: o Short de onde a fila nasceu; token: a continuação devolvida pela última leva
  uint64_t generation = 0;   // cada fila nova ganha a sua: leva de uma fila antiga é descartada
  bool pending = false;      // há uma leva a caminho
  bool ended = false;        // sem continuação, ou só repetição: não adianta pedir mais
  bool waiting = false;      // o usuário apertou ↓ (ou o Short acabou) sem Short pronto: avança quando a leva chegar
  uint64_t waitingSince = 0, retryAt = 0;
  int dry = 0, failures = 0;

  void reset(const std::string& first) {
    seed = first; token.clear(); ++generation;
    pending = ended = waiting = false; waitingSince = retryAt = 0; dry = failures = 0;
  }
  // `ahead`: Shorts que faltam depois do atual. O pedido automático respeita a espera depois de uma falha; o do usuário (`user`) não.
  bool wants(size_t ahead, size_t queueSize, uint64_t now, bool user = false) const {
    return !pending && !ended && !seed.empty() && queueSize < MAX_QUEUE && (user || (ahead < RESERVE && now >= retryAt));
  }
  // Devolve true na 1ª vez (para o log): a espera começa.
  bool beginWait(uint64_t now) { if (waiting) return false; waiting = true; waitingSince = now; return true; }
  void expire(uint64_t now) { if (waiting && now - waitingSince > WAIT_MS) waiting = false; }

  // Chegou uma leva da fila `gen` (ids na ordem do YouTube). Devolve quantos Shorts novos entraram em `queue`;
  // `make(id)` monta o item da fila. Leva de outra fila ou sem pedido em andamento é ignorada (-1).
  template<class Queue, class Make>
  long arrived(uint64_t gen, Queue& queue, const std::vector<std::string>& ids, const std::string& next, bool ok, uint64_t now, Make make) {
    if (gen != generation || !pending) return -1;
    pending = false;
    if (!ok) { waiting = false; ++failures; retryAt = now + std::min<uint64_t>(30000, 2000ull << std::min(failures - 1, 4)); return 0; }
    failures = 0; retryAt = 0;
    size_t added = 0;
    for (const auto& id : ids) {
      if (queue.size() >= MAX_QUEUE) break;
      if (std::none_of(queue.begin(), queue.end(), [&](const auto& item) { return item.id == id; })) { queue.push_back(make(id)); ++added; }
    }
    token = next;
    dry = added ? 0 : dry + 1;
    // Fila no teto também acaba: sem isso o ↓ no último esperava uma leva que nunca seria pedida e o Short não repetia mais.
    if (token.empty() || dry >= MAX_DRY || queue.size() >= MAX_QUEUE) { ended = true; waiting = false; }
    return (long)added;
  }
};
}
