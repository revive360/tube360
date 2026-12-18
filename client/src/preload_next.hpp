// Pré-carga do próximo vídeo (A seguir, fila, reprodução automática): perto do fim do vídeo atual resolve o próximo (o pedido do player e a assinatura)
// e abre a conexão com o começo dele (primeira janela do vídeo e do áudio) numa thread própria; quando o Player abre o vídeo seguinte, adota o que
// já está pronto e a troca não espera a rede. Limites: ~0,7 MB de memória, dois pedidos de bytes (nunca o vídeo inteiro), uma pré-carga por vez, e
// cancela ao sair do player, ao trocar o "a seguir" ou ao abrir outro vídeo. Quem decide quando é main.cpp (ver `preloadStep`).
#pragma once
#include <SDL3/SDL.h>

#include <atomic>
#include <memory>
#include <mutex>
#include <string>

#include "yt/console_account.hpp"
#include "playback_mode.hpp"
#include "yt/media.hpp"
#include "yt/thread.hpp"
#ifdef __XSDK__
#include "xsdk/thread.h"
#endif

namespace player {

// O teto da saída SD corta a escada pedida com o teto normal. É a mesma conta na abertura do vídeo (player_h264.hpp) e na pré-carga: a URL que a
// pré-carga abre tem de ser a que vai tocar, senão o começo baixado é jogado fora na troca.
inline void capLadder(yt::Video& media, int quality, int sourceLimit, int outputHeight) {
  if (sourceLimit >= quality || media.status != "OK" || media.muxed || media.videoLadder.empty()) return;
  auto& ladder = media.videoLadder;
  auto first = std::find_if(ladder.begin(), ladder.end(), [&](const yt::Format& f) { return playback::withinCeiling(f.width, f.height, sourceLimit); });
  if (first == ladder.end()) { LOG("qualidade: saida %dp sem fonte ate %dp neste video; teto %dp", outputHeight, sourceLimit, quality); return; }
  ladder.erase(ladder.begin(), first);
  media.video = ladder.front();
  media.lowerVideo.assign(ladder.begin() + 1, ladder.end());
  media.fallbackVideo = media.lowerVideo.empty() ? yt::Format{} : media.lowerVideo.front();
}

struct Preload {
  struct Key {
    std::string id, audio; int quality = 0, mode = 0, outputHeight = 0;  // outputHeight: o teto da fonte na saída SD (capLadder)
    bool stable = true;  // "Volume estável" na hora do pedido: a escolha da faixa DRC depende dele
    bool operator==(const Key& o) const { return id == o.id && audio == o.audio && quality == o.quality && mode == o.mode && outputHeight == o.outputHeight && stable == o.stable; }
  };
  struct Ready {
    Key key; yt::Video media; uint64_t validUntil = 0, resolveMs = 0, warmMs = 0, bytes = 0;
    std::unique_ptr<yt::RangeFile> video, sound;
  };
  // Tudo o que a thread usa fica aqui, num bloco compartilhado: cancelar solta o bloco e a thread, que ninguém espera, termina e o libera sozinha.
  struct Context {
    std::atomic_bool cancel{false}, done{false};
    Key key; std::string language, cacheBase;
    SDL_Mutex* mu = SDL_CreateMutex();
    std::unique_ptr<Ready> ready;
    std::string failure;
    ~Context() { if (mu) SDL_DestroyMutex(mu); }
  };
  static constexpr uint64_t maxBytes = 1u << 20;  // a primeira janela do vídeo (512 KiB) e a do áudio (128 KiB) cabem com folga
  std::mutex guard;  // `current` muda pela thread da UI (want, cancel) e pela de decodificação (take)
  std::shared_ptr<Context> current;
  std::string attempted;  // chave já tentada (com ou sem sucesso): não repete até cancelar
  Key attemptedKey;
  std::atomic<unsigned> started{0}, adopted{0};

  bool active() { std::lock_guard<std::mutex> lock(guard); return (bool)current; }
  // Idempotente: a mesma chave não reinicia (nem repete depois de uma falha); chave nova cancela a anterior.
  void want(const Key& key, const std::string& language, const std::string& cacheBase) {
    std::lock_guard<std::mutex> lock(guard);
    if (!attempted.empty() && attemptedKey == key) return;
    drop();
    auto ctx = std::make_shared<Context>();
    ctx->key = key; ctx->language = language; ctx->cacheBase = cacheBase;
    auto* holder = new std::shared_ptr<Context>(ctx);
    SDL_Thread* thread = yt::worker([](void* p) {
      std::shared_ptr<Context> context = *static_cast<std::shared_ptr<Context>*>(p); delete static_cast<std::shared_ptr<Context>*>(p);
      run(*context); return 0;
    }, "preload", holder);
    if (!thread) { delete holder; return; }
    SDL_DetachThread(thread);
    current = std::move(ctx); attempted = key.id; attemptedKey = key; ++started;
  }
  void cancel() { std::lock_guard<std::mutex> lock(guard); drop(); }
  void drop() {
    if (current) current->cancel = true;
    current.reset(); attempted.clear(); attemptedKey = {};
  }
  // O que está pronto para este vídeo, ou nada. Pedido para outro vídeo, ou ainda em curso, é abandonado: a abertura normal segue sem esperar.
  std::unique_ptr<Ready> take(const Key& key) {
    std::lock_guard<std::mutex> lock(guard);
    if (!current) return nullptr;
    std::unique_ptr<Ready> out;
    if (current->done && current->key == key) {
      SDL_LockMutex(current->mu); out = std::move(current->ready); SDL_UnlockMutex(current->mu);
      if (out && SDL_GetTicks() >= out->validUntil) out.reset();
    }
    if (out) ++adopted;
    else LOG("preload: %s nao adotado (pedido %s q%d m%d h%d %s, pronto=%d, este %s q%d m%d h%d %s)", key.id.c_str(), current->key.id.c_str(), current->key.quality, current->key.mode, current->key.outputHeight,
             current->key.audio.c_str(), (int)current->done, key.id.c_str(), key.quality, key.mode, key.outputHeight, key.audio.c_str());
    drop();
    return out;
  }
  ~Preload() { drop(); }

  static bool prime(yt::RangeFile& file, std::atomic_bool& cancel) {
    auto& lane = file.lanes[0];
    lane.window = {}; lane.window.base = 0; lane.window.total = -1;
    file.aheadEnabled = false;
    file.fetch(lane);
    if (cancel || lane.window.bytes.empty() || lane.window.total < 0) { lane.window = {}; return false; }
    file.current = std::move(lane.window); lane.window = {};
    file.length = file.current.total;
    return true;
  }
  static void run(Context& ctx) {
#ifdef __XSDK__
    xsdk_thread_move(5);  // núcleo 5: o das miniaturas e do Nest, longe da decodificação do vídeo que ainda toca
#endif
    const uint64_t began = SDL_GetTicks();
    auto net = yt::https(&ctx.cancel);
    yt::Client client(*net, ctx.cacheBase);
    client.setLanguage(ctx.language);
    auto ready = std::make_unique<Ready>();
    ready->key = ctx.key;
    ready->media = client.player(ctx.key.id, ctx.key.quality, nullptr, ctx.key.mode, ctx.key.audio, {}, ctx.key.stable);
    capLadder(ready->media, ctx.key.quality, playback::sourceCeiling(ctx.key.quality, ctx.key.mode, ctx.key.outputHeight), ctx.key.outputHeight);
    ready->resolveMs = SDL_GetTicks() - began;
    const yt::Video& media = ready->media;
    if (ctx.cancel) { ctx.failure = "cancelado"; ctx.done = true; return; }
    const bool live = !media.hls.empty() && (media.live || media.video.url.empty() || !media.duration);
    if (media.status != "OK" || live || media.video.url.empty()) { ctx.failure = media.status != "OK" ? media.status + "/" + media.reason : "sem faixa direta"; LOG("preload: %s nao pronto (%s)", ctx.key.id.c_str(), ctx.failure.c_str()); ctx.done = true; return; }
    ready->validUntil = SDL_GetTicks() + 1000ULL * uint64_t(std::max(0, media.ttl - std::min(30, media.ttl / 10)));
    const uint64_t warm = SDL_GetTicks();
    if (!media.muxed && !media.audio.url.empty()) {
      auto sound = std::make_unique<yt::RangeFile>(yt::https(&ctx.cancel), media.audio.url, nullptr);
      sound->firstChunk = 128 * 1024;
      if (prime(*sound, ctx.cancel)) { ready->bytes += sound->current.bytes.size(); ready->sound = std::move(sound); }
    }
    if (!ctx.cancel) {
      auto video = std::make_unique<yt::RangeFile>(yt::https(&ctx.cancel), media.video.url, nullptr, yt::https(&ctx.cancel));
      if (prime(*video, ctx.cancel)) { ready->bytes += video->current.bytes.size(); ready->video = std::move(video); }
    }
    ready->warmMs = SDL_GetTicks() - warm;
    if (ctx.cancel) { ctx.failure = "cancelado"; ctx.done = true; return; }
    if (ready->bytes > maxBytes) { ready->sound.reset(); ready->video.reset(); ready->bytes = 0; }
    LOG("preload: %s pronto, resolucao %llu ms, %llu bytes do comeco (video %s, audio %s) em %llu ms", ctx.key.id.c_str(), (unsigned long long)ready->resolveMs,
        (unsigned long long)ready->bytes, ready->video ? "sim" : "nao", ready->sound ? "sim" : "nao", (unsigned long long)ready->warmMs);
    SDL_LockMutex(ctx.mu); ctx.ready = std::move(ready); SDL_UnlockMutex(ctx.mu);
    ctx.done = true;
  }
};

}  // namespace player
