// Transporte de prova da Música: serve player-<id>.json e os arquivos de áudio de uma pasta (XT_MUSIC_FIXTURES), com latência de
// rede opcional (XT_MUSIC_PLAYER_MS para o pedido do player, XT_MUSIC_RANGE_MS para cada faixa de bytes). O player, o seletor de
// formato, o leitor por faixas de bytes e o decoder são os do produto; só a rede é daqui.
#include "yt/client.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
namespace yt {
namespace {
class Fixture final : public Transport {
  const std::atomic_bool* cancelFlag;
  std::atomic_bool aborted{false};
  static inline std::atomic_bool expired{false}, renewed{false};   // XT_MUSIC_403
  static int env(const char* name) { const char* v = std::getenv(name); return v ? std::max(0, std::atoi(v)) : 0; }
  // XT_MUSIC_CANCEL_LAG_MS: o cancelamento só é notado depois desse tempo (o curl do console confere a bandeira no próximo callback de progresso)
  void wait(int ms) { for (int i = 0; i < ms && !cancelled(); i += 5) SDL_Delay(5); if (cancelled()) SDL_Delay(env("XT_MUSIC_CANCEL_LAG_MS")); }
public:
  explicit Fixture(const std::atomic_bool* flag) : cancelFlag(flag) {}
  bool cancelled() const override { return aborted || (cancelFlag && cancelFlag->load()); }
  void cancel() override { aborted = true; }
  Response request(const string& url, const string& body, bool form) override { Request r; r.url = url; r.body = body; r.form = form; return send(r); }
  Response send(const Request& r) override {
    auto start = SDL_GetTicksNS(); auto response = sendRaw(r);
    response.seconds = std::max(.001, (SDL_GetTicksNS() - start) / 1e9); return response;
  }
  Response sendRaw(const Request& r) {
    if (cancelled()) return {0, "", "cancelled"};
    if (r.url.find("/watch?") != string::npos) return {200, R"(<script>ytcfg.set({"VISITOR_DATA":"fixture","jsUrl":"/s/player/fixture/base.js"})</script>)"};
    if (r.url.find("/base.js") != string::npos) return {200, "var a={signatureTimestamp:20775};"};
    const string dir = std::getenv("XT_MUSIC_FIXTURES") ? std::getenv("XT_MUSIC_FIXTURES") : "";
    if (r.url.find("/youtubei/v1/player?") != string::npos) {
      wait(env("XT_MUSIC_PLAYER_MS"));
      auto at = r.body.find("\"videoId\":\"");
      if (at == string::npos) return {400, "", "no videoId"};
      string id = r.body.substr(at + 11, 11);
      if (const char* only = std::getenv("XT_MUSIC_403")) if (expired.load() && string(only).compare(0, 11, id) == 0) renewed = true;
      if (const char* log = std::getenv("XT_MUSIC_AUDIT")) if (auto* f = std::fopen(log, "a")) { std::fprintf(f, "player\t%s\t%llu\n", id.c_str(), (unsigned long long)SDL_GetTicks()); std::fclose(f); }
      std::ifstream f(dir + "/player-" + id + ".json"); std::ostringstream out; out << f.rdbuf();
      return f ? Response{200, out.str()} : Response{404, "", "missing player fixture"};
    }
    const string base = "https://fixture.googlevideo.com/";
    if (r.url.find(base) == 0 && r.url.find("..", base.size()) == string::npos) {
      wait(env("XT_MUSIC_RANGE_MS"));
      string name = r.url.substr(base.size());
      std::ifstream f(dir + "/" + name, std::ios::binary);
      if (!f) return {404, "", "missing media fixture"};
      f.seekg(0, std::ios::end); auto size = (long long)f.tellg();
      long long first = 0, last = size - 1; bool range = false;
      for (const auto& h : r.headers) if (h.find("Range: bytes=") == 0) { range = true; std::sscanf(h.c_str(), "Range: bytes=%lld-%lld", &first, &last); }
      if (first < 0 || first >= size || last < first) return {416, "", "invalid range"};
      // XT_MUSIC_403=<arquivo>: as faixas de bytes depois da primeira de 512 KB dele (menos a sonda do fim do arquivo) voltam 403 (URL vencida no meio da faixa) até alguém pedir o /player
      // desse vídeo de novo (a URL renovada); a primeira faixa de 512 KB ele serve normalmente
      if (const char* only = std::getenv("XT_MUSIC_403")) if (name == only && first >= 400000 && first < size - 1000 && !renewed.load()) { expired = true; return {403, "", "forbidden"}; }
      last = std::min(last, size - 1); f.seekg(first);
      string data(size_t(last - first + 1), '\0'); f.read(data.data(), data.size());
      if (const char* log = std::getenv("XT_MUSIC_AUDIT")) if (auto* a = std::fopen(log, "a")) { std::fprintf(a, "range\t%s\t%lld\t%llu\n", name.c_str(), first, (unsigned long long)SDL_GetTicks()); std::fclose(a); }
      if (!range) return {200, std::move(data)};
      return {206, std::move(data), "", "bytes " + std::to_string(first) + "-" + std::to_string(last) + "/" + std::to_string(size)};
    }
    std::fprintf(stderr, "unexpected fixture URL: %s\n", r.url.c_str());
    return {400, "", "unexpected fixture URL"};
  }
};
}
std::unique_ptr<Transport> https(const std::atomic_bool* cancel) { return std::make_unique<Fixture>(cancel); }
}
