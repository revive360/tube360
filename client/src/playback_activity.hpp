#pragma once
#include <cstdint>

namespace playback_activity {
// Pulse the existing console idle timer instead of changing its global policy.
// A paused, stopped or hidden video stops pulsing without requiring cleanup.
class KeepAwake {
public:
#ifdef __XSDK__
  void update(uint64_t now, bool videoActive);
private:
  void (*reset_)() = nullptr;
  uint64_t last_ = 0;
  bool initialized_ = false, active_ = false;
#else
  void update(uint64_t, bool) {}
#endif
};
}
