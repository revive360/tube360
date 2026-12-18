// Abre uma faixa em outro thread enquanto o thread do player abre a outra.
#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <SDL3/SDL.h>
#include "yt/thread.hpp"

namespace player {
struct ParallelOpen {
  std::function<int()> work;
  std::function<void()> cancel;
  SDL_Thread* thread = nullptr;
  int result = 0;
  uint64_t startedMs = 0, finishedMs = 0;
  ParallelOpen() = default;
  ParallelOpen(const ParallelOpen&) = delete;
  ParallelOpen& operator=(const ParallelOpen&) = delete;
  ~ParallelOpen() { abort(); }
  // false: sem thread (o chamador abre em série, como antes).
  bool start(std::function<int()> job, std::function<void()> stop) {
    work = std::move(job); cancel = std::move(stop); startedMs = SDL_GetTicks();
    thread = yt::worker([](void* p) {
      auto& self = *static_cast<ParallelOpen*>(p);
      self.result = self.work();
      self.finishedMs = SDL_GetTicks();
      return 0;
    }, "range", this);
    return thread != nullptr;
  }
  bool started() const { return thread != nullptr; }
  // Espera o fim natural e devolve o resultado da abertura.
  int join() {
    if (thread) { SDL_WaitThread(thread, nullptr); thread = nullptr; }
    return result;
  }
  // Interrompe a abertura em curso (o transporte devolve erro) e espera o thread.
  void abort() {
    if (!thread) return;
    if (cancel) cancel();
    join();
  }
};
}
