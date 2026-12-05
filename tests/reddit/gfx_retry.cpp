// gfx::makeSwapchain e gfx::displaySurface reais (extraídos de gfx.hpp com -D__XSDK__) contra o display/present/swapchain reais do xsdk e do V4X:
// o kernel muda o viewport entre a escolha da saída e a abertura do display, e a aplicação precisa refazer a superfície uma vez.
#include <vulkan/vulkan.h>
#include <algorithm>
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <vector>

extern "C" {
void fixture_start(int, unsigned, unsigned, int, int, unsigned, unsigned, unsigned, unsigned);
void fixture_viewport(unsigned, unsigned);
void fixture_expect(unsigned, unsigned);
int fixture_installs(void);
int fixture_removals(void);
int tube360_set_output(int);
VkResult __real_vkCreateSwapchainKHR(VkDevice, const VkSwapchainCreateInfoKHR*, const VkAllocationCallbacks*, VkSwapchainKHR*);
}

static std::vector<std::string> logLines;
#define LOG(...) do { char line_[512]; std::snprintf(line_, sizeof line_, __VA_ARGS__); logLines.push_back(line_); } while (0)
void boot_event(const char*, const char*, const char*, ...) {}

namespace gfx {
struct Gfx {
  VkInstance inst{}; VkPhysicalDevice phys{}; VkDevice dev{};
  VkSurfaceKHR surface{}; VkSwapchainKHR swap{}; VkExtent2D extent{}; float scale = 1, scaleX = 1; VkFormat format{}; bool readback = false;
  std::vector<VkImage> images; std::vector<VkImageView> views; std::vector<VkFramebuffer> fbs; VkRenderPass pass{};
};
[[noreturn]] inline void fail(const char* reason) { throw std::runtime_error(reason); }
}
#include GFX_EXTRACT

static int creates;
static int mode;  // 0 real; 1 sempre OUT_OF_DATE; 2 sempre INITIALIZATION_FAILED
extern "C" VkResult __wrap_vkCreateSwapchainKHR(VkDevice d, const VkSwapchainCreateInfoKHR* i, const VkAllocationCallbacks* a, VkSwapchainKHR* s) {
  ++creates;
  if (mode == 1) return VK_ERROR_OUT_OF_DATE_KHR;
  if (mode == 2) return VK_ERROR_INITIALIZATION_FAILED;
  return __real_vkCreateSwapchainKHR(d, i, a, s);
}
extern "C" VkResult vkCreateRenderPass(VkDevice, const VkRenderPassCreateInfo*, const VkAllocationCallbacks*, VkRenderPass* p) { *p = 1; return VK_SUCCESS; }
extern "C" VkResult vkCreateImageView(VkDevice, const VkImageViewCreateInfo*, const VkAllocationCallbacks*, VkImageView* p) { *p = 1; return VK_SUCCESS; }
extern "C" VkResult vkCreateFramebuffer(VkDevice, const VkFramebufferCreateInfo*, const VkAllocationCallbacks*, VkFramebuffer* p) { *p = 1; return VK_SUCCESS; }

static int surfaceLogs() {
  int n = 0;
  for (auto& l : logLines) n += l.rfind("tela: ", 0) == 0;
  return n;
}

int main(int argc, char** argv) {
  assert(argc == 2);
  std::string scenario = argv[1];
  gfx::Gfx g;
  g.inst = reinterpret_cast<VkInstance>(std::calloc(1, 4096)); g.phys = reinterpret_cast<VkPhysicalDevice>(1); g.dev = reinterpret_cast<VkDevice>(1);
  // Trinity safe, painel SD wide: o app escolhe a saída com o viewport 640x480 e o abre quando o kernel já mostra 852x480.
  fixture_start(0, 720, 480, 1, 1, 640, 480, 864, 480);
  assert(tube360_set_output(720) == 480);
  g.surface = gfx::displaySurface(g);
  assert(surfaceLogs() == 1 && logLines.back().rfind("tela: 640x480", 0) == 0);
  if (scenario != "stable") fixture_viewport(852, 480);
  else { fixture_viewport(640, 480); fixture_expect(640, 480); }
  mode = scenario == "out-of-date-again" ? 1 : scenario == "init-failed" ? 2 : 0;
  try {
    gfx::makeSwapchain(g, 640, 480);
  } catch (const std::runtime_error& error) {
    std::string text = error.what();
    if (scenario == "out-of-date-again") {
      assert(creates == 2 && surfaceLogs() == 2 && text == "-1000001004: vkCreateSwapchainKHR(g.dev, &si, nullptr, &g.swap)");
      std::puts("PASS gfx retry: a second OUT_OF_DATE ends in the usual error screen after exactly two attempts");
      return 0;
    }
    if (scenario == "init-failed") {
      assert(creates == 1 && surfaceLogs() == 1 && text == "-3: vkCreateSwapchainKHR(g.dev, &si, nullptr, &g.swap)");
      std::puts("PASS gfx retry: any other failure is not retried and keeps the original error text");
      return 0;
    }
    std::fprintf(stderr, "makeSwapchain failed: %s\n", text.c_str());
    return 1;
  }
  assert(scenario != "out-of-date-again" && scenario != "init-failed" && "the failure scenarios must reach the error screen");
  if (scenario == "stable") {
    assert(creates == 1 && surfaceLogs() == 1 && g.extent.width == 640 && g.extent.height == 480 && fixture_installs() == 1);
    std::puts("PASS gfx retry: a display that opens as chosen is created once, without a second surface");
    return 0;
  }
  assert(creates == 2 && surfaceLogs() == 2 && logLines.back().rfind("tela: 864x480", 0) == 0);
  assert(g.extent.width == 864 && g.extent.height == 480 && g.scale == 480 / 720.f && g.scaleX == g.scale);
  assert(g.images.size() == 2 && g.views.size() == 2 && g.fbs.size() == 2);
  assert(fixture_installs() == 2 && fixture_removals() == 1);
  std::puts("PASS gfx retry: viewport 640 then 852 -> surface rebuilt once, swapchain 864x480 with 2 images, display opened twice and closed once");
  return 0;
}
