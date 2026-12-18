// Estado e trabalhadores dos três recursos novos do player: C1 capítulos, C2 prévia ao buscar (storyboard) e C3 retomada da reprodução.
// A lógica pura mora em chapters.hpp, storyboard_preview.hpp e playback_recovery.hpp (testadas sem SDL); aqui ficam a thread que baixa e
// decodifica as folhas e a vaga delas na GPU. O desenho e a entrada são métodos do UiContext em ui_player_c123.hpp.
#pragma once
#include <atomic>
#include <deque>
#include <memory>
#include "chapters.hpp"
#include "playback_recovery.hpp"
#include "storyboard_preview.hpp"
#include "yt/storyboard.hpp"

namespace p123 {
// Baixa e decodifica uma folha por vez, fora da thread de desenho. O pedido mais novo substitui o que ainda não começou; o que já
// está em andamento termina, mas só entrega se a geração ainda for a atual.
struct SheetWorker {
  struct Job { uint64_t gen = 0; int sheet = -1; std::string url; };
  struct Done { uint64_t gen = 0; int sheet = -1, w = 0, h = 0; std::vector<uint8_t> rgba; };
  SDL_Mutex* mu = SDL_CreateMutex(); SDL_Condition* cv = SDL_CreateCondition(); SDL_Thread* thread = nullptr;
  Job job; bool hasJob = false, quit = false;
  std::deque<Done> done;
  std::atomic<uint64_t> generation{1};
  std::atomic_bool stopping{false};
  void submit(uint64_t gen, int sheet, const std::string& url) {
    SDL_LockMutex(mu); job = {gen, sheet, url}; hasJob = true; generation = gen; SDL_SignalCondition(cv); SDL_UnlockMutex(mu);
    if (!thread) thread = yt::worker([](void* p) -> int { ((SheetWorker*)p)->loop(); return 0; }, "storyboard", this);
  }
  // O usuário soltou o botão ou o vídeo mudou: nada do que está pendente ou chegando vale mais.
  void cancel(uint64_t gen) {
    SDL_LockMutex(mu); generation = gen; hasJob = false; done.clear(); SDL_UnlockMutex(mu);
  }
  bool pop(Done& d) { SDL_LockMutex(mu); bool ok = !done.empty(); if (ok) { d = std::move(done.front()); done.pop_front(); } SDL_UnlockMutex(mu); return ok; }
  void loop() {
#ifdef __XSDK__
    xsdk_thread_move(5);
#endif
    auto https = yt::https(&stopping);
    for (;;) {
      SDL_LockMutex(mu);
      while (!hasJob && !quit) SDL_WaitCondition(cv, mu);
      if (quit) { SDL_UnlockMutex(mu); return; }
      Job j = std::move(job); hasJob = false; SDL_UnlockMutex(mu);
      Done d; d.gen = j.gen; d.sheet = j.sheet;
      if (j.gen == generation.load()) {
        auto reply = https->request(j.url);
        if (reply.status == 200 && reply.error.empty() && !reply.body.empty() && reply.body.size() <= (4u << 20) && j.gen == generation.load()) {
          int w = 0, h = 0, n = 0;
          const auto* data = (const unsigned char*)reply.body.data();
          // Folhas de 160x90 em grade 5x5 têm 800x450; limite folgado, mas nunca uma dimensão arbitrária vinda da rede.
          if (stbi_info_from_memory(data, (int)reply.body.size(), &w, &h, &n) && w >= 16 && h >= 9 && w <= 2048 && h <= 2048 && int64_t(w) * h <= 1500000) {
            unsigned char* px = stbi_load_from_memory(data, (int)reply.body.size(), &w, &h, &n, 4);
            if (px) { d.w = w; d.h = h; d.rgba.assign(px, px + (size_t)w * h * 4); stbi_image_free(px); }
          }
        }
      }
      SDL_LockMutex(mu);
      if (!quit && j.gen == generation.load()) done.push_back(std::move(d));
      SDL_UnlockMutex(mu);
    }
  }
  ~SheetWorker() {
    stopping = true;
    SDL_LockMutex(mu); quit = true; SDL_SignalCondition(cv); SDL_UnlockMutex(mu);
    if (thread) SDL_WaitThread(thread, nullptr);
    SDL_DestroyCondition(cv); SDL_DestroyMutex(mu);
  }
};

struct Preview {
  yt::Storyboard board;
  std::string video;
  int level = -1;
  storyboard::SheetCache cache;
  storyboard::Requests requests;
  gfx::Tex tex[storyboard::SheetCache::kSlots];
  SheetWorker worker;
  // Último quadrinho desenhado: fica na tela enquanto a folha do ponto novo ainda não chegou.
  int shownSheet = -1; float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
  bool wasSeeking = false;
  bool ready() const { return level >= 0; }
  // Esvazia o que foi pedido e solta as vagas na próxima oportunidade segura (vídeo novo ou fim da busca).
  void cancel() { requests.cancel(); worker.cancel(requests.generation); shownSheet = -1; }
  void reset(gfx::Gfx& g) {
    cancel();
    bool any = false; for (auto& t : tex) if (t.img) any = true;
    if (any) vkDeviceWaitIdle(g.dev);
    for (int i = 0; i < storyboard::SheetCache::kSlots; ++i) release(g, i);
    cache.clear(); board = {}; level = -1; video.clear();
  }
  void release(gfx::Gfx& g, int i) {
    gfx::Tex& t = tex[i];
    if (!t.img) return;
    vkFreeDescriptorSets(g.dev, g.pool, 1, &t.set);
    vkDestroyImageView(g.dev, t.view, nullptr); vkDestroyImage(g.dev, t.img, nullptr); vkFreeMemory(g.dev, t.mem, nullptr);
    t = {};
  }
  // Vídeo novo (ou os dados do player renovados): `spec` vazio ou inválido deixa a prévia desligada.
  void load(gfx::Gfx& g, const std::string& id, const std::string& spec, double duration) {
    if (id == video && !spec.empty() && level >= 0) return;
    reset(g);
    video = id;
    yt::Storyboard b;
    if (spec.empty() || duration <= 0 || !yt::parseStoryboard(spec, duration, b)) return;
    int l = b.pick(160);
    if (l < 0) return;
    board = std::move(b); level = l;
  }
  // Uma vez por quadro: guarda as folhas que chegaram e, com a busca em andamento, pede a folha do ponto alvo.
  void tick(gfx::Gfx& g, uint64_t frame, uint64_t now, bool seeking, double target) {
    if (wasSeeking && !seeking) cancel();
    wasSeeking = seeking;
    SheetWorker::Done d;
    int budget = 1;
    while (budget > 0 && worker.pop(d)) {
      if (!requests.current(d.gen)) continue;
      if (d.rgba.empty()) { requests.failed(d.sheet, now); continue; }
      requests.arrived(d.sheet);
      int slot = cache.find(d.sheet);
      if (slot < 0) slot = cache.victim(frame);
      if (slot < 0) continue;  // todas em uso agora: perde esta, o pedido sai de novo no próximo quadro
      gfx::Tex& t = tex[slot];
      if (t.img && (t.w != d.w || t.h != d.h)) { vkDeviceWaitIdle(g.dev); release(g, slot); }
      else if (t.img) vkDeviceWaitIdle(g.dev);
      if (!t.img) t = gfx::makeImage(g, d.w, d.h, VK_FORMAT_R8G8B8A8_UNORM, true);
      gfx::upload(g, t, d.rgba.data(), d.rgba.size());
      cache.put(slot, d.sheet, frame);
      --budget;
    }
    if (!seeking || level < 0) return;
    auto tile = board.locate(level, target);
    if (requests.want(tile.sheet, cache.find(tile.sheet) >= 0, now)) worker.submit(requests.generation, tile.sheet, board.sheetUrl(level, tile.sheet));
  }
  // Desenha a prévia do ponto `target` acima de `bottom`, centrada em `cx`. Sem folha para mostrar, não desenha nada (a busca segue normal).
  // Devolve true se desenhou.
  bool draw(gfx::Gfx& g, uint64_t frame, double target, float cx, float bottom, const std::string& title, int titleFont, float width) {
    if (level < 0) return false;
    const auto& lv = board.levels[(size_t)level];
    auto tile = board.locate(level, target);
    int slot = cache.find(tile.sheet), use = slot;
    if (slot >= 0) {
      const gfx::Tex& t = tex[slot];
      shownSheet = tile.sheet;
      u0 = float(tile.col * lv.width) / t.w; u1 = float((tile.col + 1) * lv.width) / t.w;
      v0 = float(tile.row * lv.height) / t.h; v1 = float((tile.row + 1) * lv.height) / t.h;
      if (u1 > 1 || v1 > 1) return false;  // folha menor do que o spec dizia
    } else if (shownSheet >= 0) use = cache.find(shownSheet);
    if (use < 0) return false;
    cache.touch(use, frame);
    const float h = std::round(width * lv.height / lv.width), x = std::clamp(cx - width / 2, 40.f, ui::W - 40 - width), y = bottom - h;
    gfx::rect(g, x - 3, y - 3, width + 6, h + 6, {0, 0, 0, 0.85f}, 10);
    gfx::imagePart(g, tex[use], x, y, width, h, u0, v0, u1, v1, slot >= 0 ? gfx::Color{1, 1, 1, 1} : gfx::Color{1, 1, 1, 0.55f});
    if (!title.empty()) {
      const float strip = g.fonts[titleFont].lineH + 8;
      gfx::vgrad(g, x, y + h - strip, width, strip, {0, 0, 0, 0}, {0, 0, 0, 0.8f});
      gfx::text(g, titleFont, gfx::ellipsize(g, titleFont, title, width - 16), x + 8, y + h - strip + 6, ui::TEXT);
    }
    return true;
  }
};

struct State {
  chapters::List chapters;
  Preview preview;
  playback::Recovery recovery;
};
}  // namespace p123
