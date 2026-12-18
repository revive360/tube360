// Prévia animada do cartão em foco: depois de ~1,5 s parado no mesmo cartão, os quadrinhos do storyboard do vídeo rodam sobre a miniatura.
// Rede: um pedido de /player por vídeo (só para ler o `spec` do storyboard; guardado na sessão) e uma folha de 5x5 quadrinhos; um pedido por vez, o
// mais novo substitui o que ainda não começou e o que chega depois de o foco mudar é jogado fora. Nunca com vídeo tocando e desligável nas Configurações.
#pragma once
#include <atomic>
#include <deque>
#include <string>
#include <vector>
#include "yt/client.hpp"
#include "yt/storyboard.hpp"

#include "card_preview_core.hpp"

namespace cardpreview {
struct Job { uint64_t gen = 0; std::string id, spec, language = "en"; double duration = 0; };
struct Done {
  uint64_t gen = 0; std::string id, spec; double duration = 0;
  int w = 0, h = 0; std::vector<uint8_t> rgba;
  unsigned specRequests = 0, sheetRequests = 0;
};

struct Worker {
  SDL_Mutex* mu = SDL_CreateMutex(); SDL_Condition* cv = SDL_CreateCondition(); SDL_Thread* thread = nullptr;
  Job job; bool hasJob = false, quit = false;
  std::deque<Done> done;
  std::atomic<uint64_t> generation{1};
  std::atomic_bool stopping{false};
  std::string cacheBase;  // o mesmo yt-base do player: o signatureTimestamp já está em disco, sem baixar a página do vídeo nem o base.js
  void submit(Job j) {
    SDL_LockMutex(mu); job = std::move(j); hasJob = true; generation = job.gen; SDL_SignalCondition(cv); SDL_UnlockMutex(mu);
    if (!thread) thread = yt::worker([](void* p) -> int { ((Worker*)p)->loop(); return 0; }, "card-preview", this);
  }
  void cancel(uint64_t gen) { SDL_LockMutex(mu); generation = gen; hasJob = false; done.clear(); SDL_UnlockMutex(mu); }
  bool pop(Done& d) { SDL_LockMutex(mu); bool ok = !done.empty(); if (ok) { d = std::move(done.front()); done.pop_front(); } SDL_UnlockMutex(mu); return ok; }
  void loop() {
#ifdef __XSDK__
    xsdk_thread_move(5);
#endif
    auto https = yt::https(&stopping);
    yt::Client client(*https, cacheBase);
    for (;;) {
      SDL_LockMutex(mu);
      while (!hasJob && !quit) SDL_WaitCondition(cv, mu);
      if (quit) { SDL_UnlockMutex(mu); return; }
      Job j = std::move(job); hasJob = false; SDL_UnlockMutex(mu);
      client.setLanguage(j.language);
      Done d; d.gen = j.gen; d.id = j.id; d.spec = j.spec; d.duration = j.duration;
      if (j.gen == generation.load() && d.spec.empty()) {  // o /player só existe para ler o storyboard
        ++d.specRequests;
        auto v = client.player(j.id, 360);
        if (v.status == "OK" && !v.live) { d.spec = v.storyboardSpec; d.duration = v.duration; }
        else LOG("previa: %s /player sem storyboard (status %s, live %d, motivo %s, falha %d, tentativas %u, rastro %s)", j.id.c_str(), v.status.c_str(), (int)v.live, v.reason.c_str(), (int)v.failure, v.playerAttempts, v.playerTrace.c_str());
        if (d.spec.empty()) d.spec = "-";  // sem storyboard: lembra para não perguntar de novo
      }
      yt::Storyboard board;
      if (j.gen == generation.load() && d.spec != "-" && yt::parseStoryboard(d.spec, d.duration, board)) {
        const int level = board.pick(160);
        if (level >= 0) {
          ++d.sheetRequests;
          auto reply = https->request(board.sheetUrl(level, 0));
          if (reply.status == 200 && reply.error.empty() && !reply.body.empty() && reply.body.size() <= (4u << 20) && j.gen == generation.load()) {
            int w = 0, h = 0, n = 0; const auto* data = (const unsigned char*)reply.body.data();
            if (stbi_info_from_memory(data, (int)reply.body.size(), &w, &h, &n) && w >= 16 && h >= 9 && w <= 2048 && h <= 2048 && int64_t(w) * h <= 1500000) {
              unsigned char* px = stbi_load_from_memory(data, (int)reply.body.size(), &w, &h, &n, 4);
              if (px) { d.w = w; d.h = h; d.rgba.assign(px, px + (size_t)w * h * 4); stbi_image_free(px); }
            }
          }
        }
      }
      SDL_LockMutex(mu);
      if (!quit && j.gen == generation.load()) done.push_back(std::move(d));
      SDL_UnlockMutex(mu);
    }
  }
  ~Worker() {
    stopping = true;
    SDL_LockMutex(mu); quit = true; SDL_SignalCondition(cv); SDL_UnlockMutex(mu);
    if (thread) SDL_WaitThread(thread, nullptr);
    SDL_DestroyCondition(cv); SDL_DestroyMutex(mu);
  }
};

struct Preview {
  Focus focus;
  Worker worker;
  uint64_t generation = 1;
  bool inFlight = false;
  std::string attempted;  // o vídeo do foco já pedido (ou que falhou): não pede de novo no mesmo foco
  SpecCache specs;  // id -> (spec ou "-", duração): cache da sessão
  Retire<gfx::Tex> retired;
  // O que está animando: o quadro de uma folha na GPU.
  std::string showing; gfx::Tex sheet; yt::Storyboard board; int level = -1, frames = 0; uint64_t readyAt = 0;
  unsigned specRequests = 0, sheetRequests = 0, started = 0, specHits = 0;
  std::string noted;  // o cartão em foco desenhado no quadro anterior
  bool enabled = true;

  static void destroy(gfx::Gfx& g, gfx::Tex& t) { vkFreeDescriptorSets(g.dev, g.pool, 1, &t.set); vkDestroyImageView(g.dev, t.view, nullptr); vkDestroyImage(g.dev, t.img, nullptr); vkFreeMemory(g.dev, t.mem, nullptr); }
  void release(uint64_t now) {
    if (sheet.img) { retired.push(sheet, now); sheet = {}; }
    showing.clear(); level = -1; frames = 0;
  }
  void cancel(uint64_t now) { ++generation; worker.cancel(generation); inFlight = false; release(now); }
  // Uma vez por quadro, antes do desenho. `eligible` = nenhum vídeo tocando (nem no miniplayer) e a opção ligada.
  void frame(gfx::Gfx& g, uint64_t now, bool eligible, const std::string& lang) {
    retired.collect(now, [&](gfx::Tex& t) { destroy(g, t); });
    const std::string id = eligible && enabled ? noted : std::string();
    if (focus.note(id, now)) { cancel(now); attempted.clear(); }
    noted.clear();
    Done d;
    while (worker.pop(d)) {
      if (d.gen != generation) continue;
      inFlight = false; specRequests += d.specRequests; sheetRequests += d.sheetRequests;
      specs.put(d.id, {d.spec, d.duration});
      LOG("previa: %s /player=%u folha=%u quadro=%s (total /player %u, folhas %u, iniciados %u, cache %u)", d.id.c_str(), d.specRequests, d.sheetRequests, d.rgba.empty() ? "nao" : "sim",
          specRequests, sheetRequests, started, specHits);
      if (d.id != focus.id || d.rgba.empty()) continue;
      yt::Storyboard b;
      if (!yt::parseStoryboard(d.spec, d.duration, b)) continue;
      const int l = b.pick(160); if (l < 0) continue;
      release(now);
      sheet = gfx::makeImage(g, d.w, d.h, VK_FORMAT_R8G8B8A8_UNORM, true, false);  // sem transição própria: a cópia faz tudo numa submissão e numa espera só
      gfx::UploadItem item{&sheet, d.rgba.data(), d.rgba.size(), true};
      gfx::uploadMany(g, &item, 1);
      board = std::move(b); level = l; showing = d.id; readyAt = now;
      frames = std::min(board.levels[(size_t)l].frames, board.levels[(size_t)l].perSheet());
    }
    if (focus.dwelled(now) && !inFlight && showing != focus.id && attempted != focus.id) {
      attempted = focus.id;
      Job j; j.gen = generation; j.id = focus.id; j.language = lang;
      const auto* known = specs.find(focus.id);
      if (known) { j.spec = known->first; j.duration = known->second; ++specHits; }
      if (!known || known->first != "-") { inFlight = true; ++started; worker.submit(std::move(j)); }
    }
  }
  // Chamado pelo cartão em foco a cada quadro. Desenha a prévia no lugar da miniatura quando há uma pronta.
  bool overlay(gfx::Gfx& g, const std::string& id, float x, float y, float w, float h, uint64_t now) {
    noted = id;
    if (!sheet.img || showing != id || level < 0 || !focus.dwelled(now)) return false;
    const auto& lv = board.levels[(size_t)level];
    const int i = tileAt(readyAt, now, frames), col = i % lv.cols, row = i / lv.cols;
    const float u0 = float(col * lv.width) / sheet.w, u1 = float((col + 1) * lv.width) / sheet.w, v0 = float(row * lv.height) / sheet.h, v1 = float((row + 1) * lv.height) / sheet.h;
    if (u1 > 1 || v1 > 1) return false;
    float p[4] = {w, h, 12, 1};
    gfx::quad(g, gfx::IMAGE, sheet.set, p, x, y, w, h, {1, 1, 1, 1}, u0, v0, u1, v1);
    return true;
  }
};
inline Preview* active = nullptr;
}  // namespace cardpreview
