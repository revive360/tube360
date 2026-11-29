// Kernel/MMIO/GPU simulados de sd_swapchain.c, oferecidos ao teste C++ do retry de gfx::makeSwapchain (gfx_retry.cpp).
#define main sd_swapchain_main
#define REAL_PRESENT_CLOSE
#include "sd_swapchain.c"
#undef main

void fixture_start(int is_native, unsigned dash_w, unsigned dash_h, int interlaced, int wide, unsigned viewport_w, unsigned viewport_h,
                   unsigned expect_w, unsigned expect_h) {
    native = is_native; allow_splash_probe = 1;
    video = (VIDEO_MODE){.display_width = dash_w, .display_height = dash_h, .is_interlaced = interlaced, .is_widescreen = wide, .refresh_rate = 59.94f};
    void* mmio = mmap((void*)0x7fc80000, 0x20000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    assert(mmio == (void*)0x7fc80000);
    gpu_registers[0x1961] = viewport_w << 16 | viewport_h;
    gpu_registers[0x194c] = 2000; // contador de linhas além da altura: o scaler próprio não espera
    gpu_registers[0x1844] = 0x100000; gpu_registers[0x1848] = viewport_w; gpu_registers[0x184d] = viewport_w; gpu_registers[0x184e] = viewport_h;
    width = expect_w; height = expect_h;
}
void fixture_viewport(unsigned w, unsigned h) { gpu_registers[0x1961] = w << 16 | h; }
void fixture_expect(unsigned w, unsigned h) { width = w; height = h; }
int fixture_installs(void) { return interrupts; }
int fixture_removals(void) { return removed; }
