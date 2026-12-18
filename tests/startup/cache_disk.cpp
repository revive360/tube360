// Gravação do cache em disco: atômica (o arquivo antigo fica inteiro se a gravação falhar) e, com disco cheio, para de gravar e acende o aviso existente.
#include "disk_cache.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <utime.h>

static std::atomic<int> failWrites{0};
static std::atomic<int> failErrno{ENOSPC};
extern "C" ssize_t __real_write(int fd, const void* buf, size_t n);
extern "C" ssize_t __wrap_write(int fd, const void* buf, size_t n) {
  if (failWrites.load() && fd > 2) { if (failWrites.load() > 0 && failWrites.load() < 1000) failWrites--; errno = failErrno; return -1; }
  return __real_write(fd, buf, n);
}
static std::vector<uint8_t> jpeg(size_t n, uint8_t v) { std::vector<uint8_t> b(n, v); b[0] = 0xFF; b[1] = 0xD8; b[n - 2] = 0xFF; b[n - 1] = 0xD9; return b; }
static std::string slurp(const std::string& path) { std::string s; diskcache::readFile(path, s, 1 << 20); return s; }
// Determinístico: espera todos os itens aceitos terminarem (gravados ou descartados), não só a fila esvaziar.
static void waitIdle() { auto& st = diskcache::state(); for (int i = 0; i < 3000; i++) { if (st.finished.load() == st.submitted.load()) return; SDL_Delay(10); } assert(false); }
int main(int argc, char** argv) {
  assert(argc == 2);
  std::string dir = std::string(argv[1]) + "/";
  boot_open(argv[1], "app");
  diskcache::start(dir, "home-cache.txt");
  diskcache::putHome("primeira Home inteira\n");
  waitIdle();
  assert(slurp(dir + "home-cache.txt") == "primeira Home inteira\n");
  diskcache::putThumb("abcdefghijk", "sd", jpeg(500, 7));
  waitIdle();
  assert(slurp(diskcache::thumbPath("abcdefghijk", "sd")).size() == 507);
  // erro isolado (EIO uma vez): o cache continua; só 3 seguidos o desligam
  failErrno = EIO; failWrites = 1;
  diskcache::putHome("falha isolada\n"); waitIdle();
  assert(!diskcache::disabled.load());
  diskcache::putHome("depois da falha\n"); waitIdle();
  assert(slurp(dir + "home-cache.txt") == "depois da falha\n");
  failWrites = 1000;
  for (int i = 0; i < 3; i++) { diskcache::putHome("x" + std::to_string(i) + "\n"); waitIdle(); }
  assert(diskcache::disabled.load()); failWrites = 0; diskcache::disabled = false; diskcache::failures = 0;
  diskcache::putHome("primeira Home inteira\n"); waitIdle();
  failErrno = ENOSPC;
  // disco cheio no meio da gravação: o arquivo antigo continua inteiro, não sobra .tmp, o cache se desliga e o aviso de disco cheio acende
  failWrites = 1000;
  diskcache::putHome("segunda Home que nao cabe\n");
  waitIdle();
  assert(slurp(dir + "home-cache.txt") == "primeira Home inteira\n");
  assert(!std::fopen((dir + "home-cache.txt.tmp").c_str(), "r"));
  assert(diskcache::disabled.load());
  assert(storage::state.load() & storage::Full);
  failWrites = 0;
  diskcache::putHome("terceira (ignorada: o cache ficou desligado)\n");
  waitIdle();
  assert(slurp(dir + "home-cache.txt") == "primeira Home inteira\n");
  // teto de miniaturas: passa de 24 MB, as mais antigas saem
  diskcache::disabled = false;
  for (int i = 0; i < 90; i++) {
    char id[16]; std::snprintf(id, sizeof(id), "t%010d", i);
    diskcache::putThumb(id, "sd", jpeg(300 * 1024, uint8_t(i)));
    if (i % 10 == 9) waitIdle();
  }
  waitIdle();
  uint64_t total = 0; int count = 0;
  if (DIR* d = opendir((dir + "thumb-cache").c_str())) { while (auto* e = readdir(d)) { struct stat st{}; if (e->d_name[0] != '.' && !stat((dir + "thumb-cache/" + e->d_name).c_str(), &st)) { total += uint64_t(st.st_size); count++; } } closedir(d); }
  assert(total <= diskcache::thumbBudget && count > 40);
  // validação na leitura: JPEG cortado/zerado é apagado e vira "não tem"; velho (> 7 dias) vira "não tem" sem apagar
  std::vector<uint8_t> good(400, 1); good[0] = 0xFF; good[1] = 0xD8; good[398] = 0xFF; good[399] = 0xD9;
  diskcache::putThumb("goodgoodgoo", "sd", good); waitIdle();
  std::vector<uint8_t> got; assert(diskcache::readThumb("goodgoodgoo", "sd", got) && got == good);
  { FILE* f = std::fopen(diskcache::thumbPath("badbadbadba", "sd").c_str(), "wb"); std::vector<uint8_t> z(400, 0); std::fwrite(z.data(), 1, z.size(), f); std::fclose(f); }
  assert(!diskcache::readThumb("badbadbadba", "sd", got)); assert(!std::fopen(diskcache::thumbPath("badbadbadba", "sd").c_str(), "r"));
  { struct utimbuf t{std::time(nullptr) - 8 * 86400, std::time(nullptr) - 8 * 86400}; utime(diskcache::thumbPath("goodgoodgoo", "sd").c_str(), &t); }
  assert(!diskcache::readThumb("goodgoodgoo", "sd", got));
  { bool st = false; assert(diskcache::readThumb("goodgoodgoo", "sd", got, &st) && st && got == good); }  // vencida: vem marcada, não apagada
  { std::string raw = slurp(diskcache::thumbPath("goodgoodgoo", "sd")); for (size_t i = 100; i < 300; i++) raw[i] = 0;  // meio zerado: abre com FFD8 e fecha com FFD9, mas o CRC não confere
    FILE* f = std::fopen(diskcache::thumbPath("midzeromidz", "sd").c_str(), "wb"); std::fwrite(raw.data(), 1, raw.size(), f); std::fclose(f);
    assert(!diskcache::readThumb("midzeromidz", "sd", got)); assert(!std::fopen(diskcache::thumbPath("midzeromidz", "sd").c_str(), "r")); }
  std::string cut; assert(!diskcache::readThumb("../../../et", "sd", *new std::vector<uint8_t>()));  // id inválido nunca vira caminho
  diskcache::stop();
  std::puts("PASS cache disk: atomic write, full disk disables and warns, thumb budget");
  return 0;
}
