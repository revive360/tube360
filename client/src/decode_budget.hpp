#pragma once
#include <cstddef>
#include <cstdint>
#include "h264_policy.hpp"
#ifdef __XSDK__
#include "xsdk/kernel.h"
#endif

namespace video {
inline size_t titleFreeBytes() {
#ifdef __XSDK__
  MM_QUERY_STATISTICS_RESULT memory{}; memory.size = sizeof(memory);
  if (!NT_SUCCESS(MmQueryStatistics(&memory))) return 0;
  return size_t(memory.title.available_pages) * 4096;
#else
  return SIZE_MAX;
#endif
}
struct QueueBudget { int capacity = 10, startup = 6; };
inline QueueBudget decodeQueue(int height, double fps, size_t freeBytes, int presentFps = 0) {
  // Oito superfícies extras de até 4 MiB; retém pelo menos 64 MiB livres.
  // O-player: 1080p30 começa com 6 quadros (p95 de entrega ~88 ms com os 6 workers espalhados; 6 quadros cobrem 200 ms).
  if (height >= 1080 && fps > 0 && fps <= 30.1 && freeBytes >= (96u << 20)) return {18,6};
  // P: 1080p60 (aposta, mesmo interruptor `spread1080p60`): fila 24/12 (400 ms a 60 fps); 14 superfícies extras de 4 MiB + 64 MiB retidos.
  if (playback::spread1080p60 && playback::source1080p60(height,fps,presentFps) && freeBytes >= (128u << 20)) return {24,12};
  // O-player: 720p60 apresentado a 60 fps usa a fila 16/8 junto da política espalhada (mesmo interruptor).
  if (presentFps > 30 && playback::spread720p60 && playback::source720p60(height,fps,presentFps) && freeBytes >= (96u << 20)) return {16,8};
  return {};
}
}
