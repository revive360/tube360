// Prévia do cartão, parte pura: cache de spec (sai o mais antigo, não o menor id) e liberação adiada de recursos de GPU. Sem GPU nem rede.
// g++ -std=c++20 -O1 -I client/src tests/player/card_preview_test.cpp -o card-preview-test && ./card-preview-test [legacy]
// `legacy` roda a mesma conta com a regra antiga (std::map, erase(begin())): tem de falhar.
#include "card_preview_core.hpp"
#include <cstdio>
#include <cstring>
using namespace cardpreview;
static int checks = 0, failed = 0;
#define CHECK(c, m) do { ++checks; if (!(c)) { ++failed; std::printf("FALHA: %s\n", m); } } while (0)

int main(int argc, char** argv) {
  const bool legacy = argc > 1 && !std::strcmp(argv[1], "legacy");
  // Insere kSpecCache ids em ordem decrescente de nome (o mais antigo é o "zz"), depois mais um: tem de sair "zz".
  std::map<std::string, std::pair<std::string, double>> old;
  SpecCache cache;
  auto id = [](int i) { char b[16]; std::snprintf(b, sizeof b, "v%03d", 999 - i); return std::string(b); };  // v999, v998, ... (o mais antigo é o MAIOR)
  for (int i = 0; i < (int)kSpecCache; ++i) { if (legacy) { if (old.size() >= kSpecCache) old.erase(old.begin()); old[id(i)] = {"s", 1}; } else cache.put(id(i), {"s", 1}); }
  const std::string oldest = id(0), newest = id((int)kSpecCache - 1);
  if (legacy) { if (old.size() >= kSpecCache) old.erase(old.begin()); old["novo"] = {"s", 1}; }
  else cache.put("novo", {"s", 1});
  const bool oldestKept = legacy ? old.count(oldest) : cache.find(oldest) != nullptr;
  const bool newestKept = legacy ? old.count(newest) : cache.find(newest) != nullptr;
  CHECK(!oldestKept, "o mais antigo (primeiro inserido) tem de sair quando o cache enche");
  CHECK(newestKept, "o inserido por último tem de ficar");
  if (!legacy) {
    CHECK(cache.size() == kSpecCache, "o cache fica no teto");
    cache.put("novo", {"outra", 2}); CHECK(cache.size() == kSpecCache && cache.find("novo")->first == "outra", "reescrever o mesmo id atualiza sem expulsar ninguém");

    // Liberação adiada: nada some antes de kRetireMs, tudo some depois, e cada recurso é destruído uma vez.
    Retire<int> retired; int destroyed = 0, sum = 0;
    auto kill = [&](int& v) { ++destroyed; sum += v; };
    retired.push(1, 1000); retired.push(2, 1200);
    CHECK(retired.collect(1000 + kRetireMs - 1, kill) == 0 && destroyed == 0, "antes do prazo nada é liberado (a GPU ainda pode estar usando)");
    CHECK(retired.collect(1000 + kRetireMs, kill) == 1 && sum == 1, "no prazo sai só o primeiro");
    CHECK(retired.collect(1200 + kRetireMs, kill) == 1 && sum == 3 && retired.pending() == 0, "o segundo sai depois, e nada fica");
    CHECK(retired.collect(99999, kill) == 0 && destroyed == 2, "ninguém é destruído duas vezes");

    Focus f; CHECK(f.note("a", 100) && !f.note("a", 200) && !f.dwelled(100 + kDwellMs - 1) && f.dwelled(100 + kDwellMs), "foco: 1,5 s parado no mesmo cartão");
    CHECK(tileAt(0, 0, 25) == 0 && tileAt(0, kFrameMs * 26, 25) == 1 && tileAt(0, 5, 1) == 0, "quadrinho pelo relógio");
  }
  std::printf("card-preview-test%s: %d verificacoes, %d falhas\n", legacy ? " (legacy)" : "", checks, failed);
  return failed ? 1 : 0;
}
