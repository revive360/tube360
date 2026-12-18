// Prévia animada do cartão: a parte pura (sem GPU nem rede), testada em tests/player/card_preview_test.cpp.
#pragma once
#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace cardpreview {
constexpr uint64_t kDwellMs = 1500, kFrameMs = 200, kRetireMs = 500;  // a GPU tem até 3 quadros em voo: meio segundo cobre mesmo a 10 fps
constexpr size_t kSpecCache = 64;

// Parte pura (testada sem GPU): o relógio do foco e a escolha do quadrinho.
struct Focus {
  std::string id; uint64_t since = 0;
  // Devolve true quando o foco mudou (quem chama cancela o que estava pedido).
  bool note(const std::string& now_id, uint64_t now) { if (now_id == id) return false; id = now_id; since = now; return true; }
  bool dwelled(uint64_t now) const { return !id.empty() && now - since >= kDwellMs; }
};
inline int tileAt(uint64_t sinceReady, uint64_t now, int frames) { return frames <= 1 ? 0 : int(((now - sinceReady) / kFrameMs) % (uint64_t)frames); }

// Cache de spec por vídeo na sessão: quando enche, sai o mais antigo (ordem de inserção), não o menor id.
class SpecCache {
public:
  const std::pair<std::string, double>* find(const std::string& id) const { auto it = map.find(id); return it == map.end() ? nullptr : &it->second; }
  void put(const std::string& id, std::pair<std::string, double> value) {
    if (!map.count(id)) {
      while (map.size() >= kSpecCache && !order.empty()) { map.erase(order.front()); order.pop_front(); }
      order.push_back(id);
    }
    map[id] = std::move(value);
  }
  size_t size() const { return map.size(); }
private:
  std::map<std::string, std::pair<std::string, double>> map; std::deque<std::string> order;
};

// Recursos de GPU soltos agora e liberados `kRetireMs` depois: sem vkDeviceWaitIdle a cada troca de foco (parava a GPU inteira).
template <class T> class Retire {
public:
  void push(T item, uint64_t now) { list.push_back({std::move(item), now}); }
  template <class F> size_t collect(uint64_t now, F&& destroy) {
    size_t n = 0;
    for (auto it = list.begin(); it != list.end();) { if (now - it->at >= kRetireMs) { destroy(it->item); it = list.erase(it); ++n; } else ++it; }
    return n;
  }
  size_t pending() const { return list.size(); }
private:
  struct Entry { T item; uint64_t at; };
  std::vector<Entry> list;
};


}  // namespace cardpreview
