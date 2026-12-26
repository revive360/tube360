#include "playback_activity.hpp"
#include <xsdk/log.h>
#include <xsdk/kernel.h>

namespace playback_activity {
void KeepAwake::update(uint64_t now, bool videoActive) {
  if (videoActive && !initialized_) {
    initialized_ = true;
    HANDLE module = 0;
    void* address = nullptr;
    const uint32_t moduleStatus = XexGetModuleHandle("xam.xex", &module);
    // Xenia's xam_table.inc identifies ordinal1A1; xam_input.cc declares void().
    const NTSTATUS status = moduleStatus == 0
        ? XexGetProcedureAddress(module, 0x1a1, &address) : NTSTATUS(-1);
    if (status >= 0 && address) reset_ = reinterpret_cast<void(*)()>(address);
    xsdk_log_write("inactivity: reset_available=%d module_status=%08x export_status=%08x interval_ms=30000",
        int(reset_ != nullptr), unsigned(moduleStatus), unsigned(status));
  }
  if (videoActive && reset_ && (!active_ || now - last_ >= 30000)) {
    reset_();
    last_ = now;
  }
  if (videoActive != active_) {
    xsdk_log_write("inactivity: video_active=%d keep_awake=%d", int(videoActive), int(videoActive && reset_));
    active_ = videoActive;
  }
}
}
