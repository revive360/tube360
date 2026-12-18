// Cache em disco, ao lado do default.xex (como o local-library.json): a última Home (home-cache.txt) e as miniaturas (thumb-cache/).
// Tudo é descartável: apagar os arquivos só faz a abertura voltar a esperar a rede. Gravação por arquivo temporário + rename (desligar o
// console no meio deixa o arquivo antigo inteiro), numa thread própria: nem a abertura nem o quadro esperam o disco.
#pragma once
#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <deque>
#include <string>
#include <vector>

#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "boot_log.h"
#include "storage_notice.hpp"
#include "yt/thread.hpp"

namespace diskcache {
inline constexpr size_t homeLimit = 96 * 1024;              // a Home guardada: ~50 cartões cabem em ~10 KB
inline constexpr uint64_t thumbBudget = 24u * 1024 * 1024;  // miniaturas: ~1000 JPEGs de sddefault; passou disso, as mais antigas saem
inline constexpr size_t thumbFileLimit = 320 * 1024 + 7;
inline constexpr time_t thumbMaxAge = 7 * 24 * 3600;  // miniatura guardada vale 7 dias (o canal pode trocá-la); depois, rede de novo
inline constexpr int failuresBeforeOff = 3;           // erro de gravação isolado não desliga o cache (rename contra arquivo em leitura, por exemplo)
inline constexpr size_t queueBytesLimit = 4u * 1024 * 1024;

inline std::string dir;                  // pasta do app, com a barra final
inline std::atomic<bool> disabled{false};
inline std::atomic<int> failures{0};  // disco cheio ou com falha: nenhuma gravação nova nesta sessão (a leitura segue)

struct Item { std::string path, data; bool thumb = false; };

struct State {
  SDL_Mutex* mu = nullptr; SDL_Condition* cv = nullptr; SDL_Thread* thread = nullptr;
  std::deque<Item> queue; bool quit = false, loadHome = false; size_t queued = 0;
  std::string homePath;
  // resultado da leitura da Home guardada (preenchido pela thread, lido pelo laço principal)
  std::string homeRaw; std::atomic<bool> homeReady{false};
  uint64_t thumbTotal = 0; bool scanned = false;
  std::atomic<uint64_t> submitted{0}, finished{0};  // itens aceitos e itens já gravados (ou descartados): o teste espera os dois se igualarem
};
inline State& state() { static State s; return s; }

inline bool readFile(const std::string& path, std::string& out, size_t limit) {
  FILE* f = std::fopen(path.c_str(), "rb"); if (!f) return false;
  char block[8192]; size_t n; out.clear();
  while ((n = std::fread(block, 1, sizeof(block), f)) > 0) { if (out.size() + n > limit) { std::fclose(f); out.clear(); return false; } out.append(block, n); }
  const bool ok = !std::ferror(f); std::fclose(f); if (!ok) out.clear(); return ok;
}
// 0 = gravado inteiro. O rename só acontece depois de o arquivo temporário estar completo.
inline int atomicWrite(const std::string& path, const std::string& raw) {
  const std::string tmp = path + ".tmp";
  int flags = O_WRONLY | O_CREAT | O_TRUNC;
#ifdef O_NOFOLLOW
  flags |= O_NOFOLLOW;
#endif
  int fd = ::open(tmp.c_str(), flags, 0600); if (fd < 0) return errno;
  int error = 0; size_t at = 0;
  while (at < raw.size()) {
    auto n = ::write(fd, raw.data() + at, raw.size() - at);
    if (n < 0 && errno == EINTR) continue;
    if (n <= 0) { error = n < 0 ? errno : EIO; break; }
    at += size_t(n);
  }
#ifndef __XSDK__
  if (!error && ::fsync(fd)) error = errno;
#endif
  if (::close(fd) && !error) error = errno;
  if (!error && std::rename(tmp.c_str(), path.c_str())) error = errno;
  if (error) std::remove(tmp.c_str());
  return error;
}

inline bool validId(const std::string& id) {
  if (id.size() != 11) return false;
  for (char c : id) if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
  return true;
}
// Rodapé de cada miniatura guardada: CRC32 do JPEG + "TC1". Meio zerado, cluster velho no lugar do novo (FATX sem fsync) ou corte: o CRC não confere.
inline uint32_t crc32(const uint8_t* p, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; i++) { c ^= p[i]; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u))); }
  return ~c;
}
inline std::string thumbDir() { return dir + "thumb-cache/"; }
inline std::string thumbPath(const std::string& id, const char* source) { return thumbDir() + id + "." + source; }

// Miniatura guardada (os bytes do JPEG, como vieram do YouTube): lida nas threads de miniatura, antes de pedir à rede.
// `stale` (opcional): arquivo válido mas com mais de 7 dias; devolve os bytes e marca, para o chamador tentar a rede e só usar este se ela falhar.
inline bool readThumb(const std::string& id, const char* source, std::vector<uint8_t>& out, bool* stale = nullptr) {
  if (dir.empty() || !validId(id)) return false;
  const std::string path = thumbPath(id, source);
  struct stat st{}; if (::stat(path.c_str(), &st)) return false;
  const time_t now = std::time(nullptr);
  const bool old = now > st.st_mtime && now - st.st_mtime > thumbMaxAge;
  if (old && !stale) return false;
  std::string raw; if (!readFile(path, raw, thumbFileLimit)) return false;
  // JPEG inteiro: abre com FFD8 e fecha com FFD9. Zerado, cortado ou lixo (desligar o console no meio da gravação) é apagado e a rede busca de novo.
  const auto* p = reinterpret_cast<const unsigned char*>(raw.data());
  const size_t body = raw.size() >= 7 ? raw.size() - 7 : 0;  // JPEG + CRC32 (4) + "TC1"
  uint32_t want = 0; if (body) std::memcpy(&want, p + body, 4);
  if (raw.size() < 128 + 7 || std::memcmp(p + body + 4, "TC1", 3) || p[0] != 0xFF || p[1] != 0xD8 || p[body - 2] != 0xFF || p[body - 1] != 0xD9 || crc32(p, body) != want) { std::remove(path.c_str()); return false; }
  out.assign(raw.begin(), raw.begin() + (long)body); if (stale) *stale = old; return true;
}

inline void drop(const std::string& id, const char* source) { if (validId(id)) std::remove(thumbPath(id, source).c_str()); }

// Da pasta com mais de `thumbBudget`, apaga as mais antigas (mtime) até sobrar espaço para `incoming`. Só na thread de gravação.
inline void evict(State& s, uint64_t incoming) {
  if (!s.scanned) {
    s.scanned = true; s.thumbTotal = 0;
    if (DIR* d = ::opendir(thumbDir().c_str())) {
      while (auto* e = ::readdir(d)) { struct stat st{}; if (e->d_name[0] != '.' && !::stat((thumbDir() + e->d_name).c_str(), &st)) s.thumbTotal += uint64_t(st.st_size); }
      ::closedir(d);
    }
  }
  if (s.thumbTotal + incoming <= thumbBudget) return;
  struct Entry { time_t when; uint64_t size; std::string name; };
  std::vector<Entry> list;
  if (DIR* d = ::opendir(thumbDir().c_str())) {
    while (auto* e = ::readdir(d)) { struct stat st{}; if (e->d_name[0] != '.' && !::stat((thumbDir() + e->d_name).c_str(), &st)) list.push_back({st.st_mtime, uint64_t(st.st_size), e->d_name}); }
    ::closedir(d);
  }
  std::sort(list.begin(), list.end(), [](const Entry& a, const Entry& b) { return a.when < b.when; });
  // Folga de 1/4 do teto: não varre a pasta a cada miniatura nova.
  for (const auto& e : list) {
    if (s.thumbTotal + incoming <= thumbBudget - thumbBudget / 4) break;
    if (!std::remove((thumbDir() + e.name).c_str())) s.thumbTotal -= std::min(s.thumbTotal, e.size);
  }
}

inline int run(void*) {
  State& s = state();
  for (;;) {
    SDL_LockMutex(s.mu);
    while (s.queue.empty() && !s.loadHome && !s.quit) SDL_WaitCondition(s.cv, s.mu);
    if (s.queue.empty() && !s.loadHome && s.quit) { SDL_UnlockMutex(s.mu); return 0; }
    const bool load = s.loadHome; s.loadHome = false;
    Item item; const bool has = !s.queue.empty();
    if (has) { item = std::move(s.queue.front()); s.queue.pop_front(); s.queued -= std::min(s.queued, item.data.size()); }
    SDL_UnlockMutex(s.mu);
    if (load) {
      std::string raw; readFile(s.homePath, raw, homeLimit);
      SDL_LockMutex(s.mu); s.homeRaw = std::move(raw); SDL_UnlockMutex(s.mu);
      s.homeReady.store(true);
    }
    if (!has) continue;
    if (disabled.load() || (s.quit && item.thumb)) { s.finished++; continue; }  // desligado, ou saindo: miniatura pendente não vale a espera (a Home guardada, sim)
    int error = 0;
    if (item.thumb) {
      if (!s.scanned) ::mkdir(thumbDir().c_str(), 0700);
      evict(s, item.data.size());
      error = atomicWrite(item.path, item.data);
      if (!error) s.thumbTotal += item.data.size();
    } else error = atomicWrite(item.path, item.data);
    if (!error) { failures.store(0); if (!item.thumb) storage::writeSucceeded(); }
    else if (error == ENOSPC || error == EDQUOT) {  // disco cheio: para já e acende o aviso que já existe
      disabled.store(true); storage::writeFailed(error);
      boot_event("info", "cache.disabled", "errno=%d; disk full, no more cache writes this session", error);
    } else if (failures.fetch_add(1) + 1 >= failuresBeforeOff) {
      disabled.store(true);
      boot_event("info", "cache.disabled", "errno=%d; %d failures in a row, no more cache writes this session", error, failuresBeforeOff);
    } else boot_event("info", "cache.write-failed", "errno=%d; kept going (%d/%d)", error, failures.load(), failuresBeforeOff);
    s.finished++;
  }
}

// Chamar depois de o log de boot abrir e antes do primeiro pedido de miniatura. `directory`: pasta do app.
inline void start(const std::string& directory, const std::string& homeFile) {
  State& s = state(); dir = directory; s.homePath = dir + homeFile;
  s.mu = SDL_CreateMutex(); s.cv = SDL_CreateCondition(); s.loadHome = true;
  s.thread = yt::worker(run, "cache", nullptr);
}
inline void put(Item item) {
  State& s = state(); if (!s.thread || disabled.load()) return;
  SDL_LockMutex(s.mu);
  // Só a Home mais recente importa; miniaturas ficam enfileiradas, com teto (a rede é mais rápida que o disco em rajada).
  if (!item.thumb) for (auto it = s.queue.begin(); it != s.queue.end();) { if (!it->thumb && it->path == item.path) { s.queued -= std::min(s.queued, it->data.size()); s.finished++; it = s.queue.erase(it); } else ++it; }
  if (!item.thumb || (s.queue.size() < 96 && s.queued + item.data.size() <= queueBytesLimit)) { s.queued += item.data.size(); s.submitted++; s.queue.push_back(std::move(item)); }
  SDL_SignalCondition(s.cv); SDL_UnlockMutex(s.mu);
}
inline void putThumb(const std::string& id, const char* source, const std::vector<uint8_t>& bytes) {
  if (dir.empty() || !validId(id) || bytes.size() < 128 || bytes.size() > thumbFileLimit) return;
  if (bytes[bytes.size() - 2] != 0xFF || bytes[bytes.size() - 1] != 0xD9) return;  // só grava o que o disco vai aceitar de volta
  std::string data(bytes.begin(), bytes.end()); const uint32_t crc = crc32(bytes.data(), bytes.size());
  data.append(reinterpret_cast<const char*>(&crc), 4); data.append("TC1", 3);
  put({thumbPath(id, source), std::move(data), true});
}
inline void putHome(const std::string& raw) { if (!dir.empty() && raw.size() <= homeLimit) put({state().homePath, raw, false}); }
// Texto da Home guardada, ou vazio. Só vale depois de homeReady.
inline std::string takeHome() { State& s = state(); SDL_LockMutex(s.mu); std::string raw = std::move(s.homeRaw); s.homeRaw.clear(); SDL_UnlockMutex(s.mu); return raw; }
inline void stop() {
  State& s = state(); if (!s.thread) return;
  SDL_LockMutex(s.mu); s.quit = true; SDL_SignalCondition(s.cv); SDL_UnlockMutex(s.mu);
  SDL_WaitThread(s.thread, nullptr); s.thread = nullptr;
}
}  // namespace diskcache
