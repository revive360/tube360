#pragma once
#include <atomic>
#include <cerrno>
#include <cstdint>
#include <string_view>
#include <strings.h>

namespace storage {
enum Notice : unsigned { None=0, Full=1, WriteFailed=2, Usb=4 };
// Consumir o aviso preserva a falha até o próximo salvamento concluído.
inline constexpr unsigned failing=8;
// O logger do xsdk pode sinalizar antes dos construtores. O construtor do atomic já é constexpr em C++17.
#ifdef __cpp_constinit
constinit
#endif
inline std::atomic<unsigned> state{0};

inline void writeFailed(int error) {
  unsigned notice=error==ENOSPC || error==EDQUOT ? Full : WriteFailed;
  unsigned current=state.load(std::memory_order_relaxed);
  while(!(current & failing) &&
        !state.compare_exchange_weak(current,current | failing | notice,std::memory_order_relaxed)) {}
}
inline void writeSucceeded() { state.fetch_and(~failing,std::memory_order_relaxed); }
inline bool usbPath(std::string_view path) {
  auto starts=[&](std::string_view prefix) {
    return path.size()>=prefix.size() && !strncasecmp(path.data(),prefix.data(),prefix.size());
  };
  return starts("\\Device\\Mass") || starts("/Device/Mass") || starts("usb:") ||
         starts("usb0:") || starts("usb1:") || starts("usb2:");
}

class Toast {
  unsigned waiting=0;
  uint64_t until=0;
  Notice active=None;
  bool offerUsbAdvice;
public:
  explicit Toast(bool onUsb=false) : offerUsbAdvice(onUsb) {}
  Notice update(uint64_t now) {
    waiting |= state.fetch_and(failing,std::memory_order_relaxed) & ~failing;
    if((waiting & (Full | WriteFailed)) && (now>=until || active==Usb)) {
      active=(waiting & Full) ? Full : WriteFailed;
      waiting &= ~(Full | WriteFailed);
      if(offerUsbAdvice) {
        waiting |= Usb;
        offerUsbAdvice=false;
      }
      until=now+7000;
    } else if(now>=until) {
      active=(waiting & Usb) ? Usb : None;
      waiting &= ~Usb;
      until=active==Usb ? now+7000 : 0;
    }
    return now<until ? active : None;
  }
};
}
