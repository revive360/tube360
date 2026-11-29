// Troca de saída em tempo de execução (Configurações → Saída) e partida direta em 480p, nos relatórios da 0.3.3:
// display/present do xsdk e surface/swapchain do V4X reais, abrindo, destruindo e reabrindo como gfx::output() faz.
// Kernel, MMIO e GPU são simulados; a regra de largura múltipla de 32 do resolve é a do xsdk (stub de sd_swapchain.c).
#define main sd_swapchain_main
#define REAL_PRESENT_CLOSE
#include "sd_swapchain.c"
#undef main

typedef struct {
    const char* name;
    int native;
    VIDEO_MODE dashboard;
    unsigned viewport_width, viewport_height;
    int steps;
    struct {int request; unsigned width, height; float aspect;} step[6];
    // Viewport do kernel depois da escolha da saída (um relatório da 0.3.3: 640x480 e, na abertura do display, 852x480) e a extensão que o retry deve alcançar.
    unsigned shift_width, retry_width, retry_height;
} Scenario;

#define HD(w, h, wide) {.display_width = w, .display_height = h, .is_widescreen = wide, .is_hi_def = 1, .refresh_rate = 60}
static const Scenario scenarios[] = {
    // Os layouts dos relatórios `describe_image` da 0.3.3: HDMI 1080p/720p e VGA 1360x768, tudo wide, Corona/Winchester (native).
    {"native-1080p-wide-cycle", 1, HD(1920, 1080, 1), 1280, 720, 5,
        {{1080, 1920, 1080, 0}, {480, 864, 480, 16.f / 9}, {720, 1280, 720, 0}, {480, 864, 480, 16.f / 9}, {1080, 1920, 1080, 0}}},
    {"native-720p-wide-cycle", 1, HD(1280, 720, 1), 1280, 720, 4,
        {{720, 1280, 720, 0}, {480, 864, 480, 16.f / 9}, {1080, 1280, 720, 0}, {480, 864, 480, 16.f / 9}}},
    {"native-vga1360-wide-cycle", 1, HD(1360, 768, 1), 1280, 720, 3,
        {{720, 1280, 720, 0}, {480, 864, 480, 16.f / 9}, {720, 1280, 720, 0}}},
    // Partir já com output_height=480 salvo, em tela HD: o primeiro swapchain já é o SD.
    {"native-1080p-wide-start480", 1, HD(1920, 1080, 1), 1280, 720, 1, {{480, 864, 480, 16.f / 9}}},
    {"native-720p-wide-start480", 1, HD(1280, 720, 1), 1280, 720, 1, {{480, 864, 480, 16.f / 9}}},
    {"native-vga1360-wide-start480", 1, HD(1360, 768, 1), 1280, 720, 1, {{480, 864, 480, 16.f / 9}}},
    // HDMI em 4:3 (sem a flag wide): SD é 640x480 e o resolve já aceitava.
    {"native-1080p-43-cycle", 1, HD(1920, 1080, 0), 1280, 720, 3,
        {{1080, 640, 480, 4.f / 3}, {480, 640, 480, 4.f / 3}, {720, 640, 480, 4.f / 3}}},
    // Safe (Trinity e demais): saída fixa em 720p; Configurações recusa a troca antes de chegar aqui (fixedOutput).
    {"safe-1080p-wide-fixed", 0, HD(1920, 1080, 1), 1280, 720, 2, {{1080, 1280, 720, 0}, {480, 1280, 720, 0}}},
    // Trinity safe, painel SD wide: a escolha viu 640 e a abertura vê 852. O swapchain devolve OUT_OF_DATE com a saída já reescolhida em 864x480.
    {"safe-480i-wide-viewport-shift", 0, {.display_width = 720, .display_height = 480, .is_interlaced = 1, .is_widescreen = 1, .refresh_rate = 59.94f},
        640, 480, 1, {{720, 640, 480, 16.f / 9}}, 852, 864, 480},
    {"native-480i-wide-viewport-shift", 1, {.display_width = 720, .display_height = 480, .is_interlaced = 1, .is_widescreen = 1, .refresh_rate = 59.94f},
        640, 480, 1, {{720, 640, 480, 16.f / 9}}, 852, 864, 480},
};

static VkSurfaceKHR make_surface(struct VkInstance_T* instance) {
    VkDisplayPropertiesKHR props; uint32_t n = 1;
    assert(vkGetPhysicalDeviceDisplayPropertiesKHR(0, &n, &props) == VK_SUCCESS);
    VkDisplayModePropertiesKHR mode; n = 1;
    assert(vkGetDisplayModePropertiesKHR(0, props.display, &n, &mode) == VK_SUCCESS);
    VkDisplaySurfaceCreateInfoKHR info = {.displayMode = mode.displayMode, .transform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR,
        .alphaMode = VK_DISPLAY_PLANE_ALPHA_OPAQUE_BIT_KHR, .imageExtent = mode.parameters.visibleRegion};
    VkSurfaceKHR surface;
    assert(vkCreateDisplayPlaneSurfaceKHR(instance, &info, 0, &surface) == VK_SUCCESS);
    return surface;
}

int main(int argc, char** argv) {
    assert(argc == 2);
    const Scenario* s = NULL;
    for (unsigned i = 0; i < sizeof scenarios / sizeof *scenarios; ++i) if (!strcmp(scenarios[i].name, argv[1])) s = &scenarios[i];
    assert(s && "unknown scenario");
    native = s->native; allow_splash_probe = 1; video = s->dashboard;
    void* mmio = mmap((void*)0x7fc80000, 0x20000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    assert(mmio == (void*)0x7fc80000);
    gpu_registers[0x1961] = s->viewport_width << 16 | s->viewport_height; // o que o painel HD já programou
    gpu_registers[0x194c] = 2000; // contador de linhas além da altura: o scaler próprio não espera pelo fixture
    gpu_registers[0x1844] = 0x100000; gpu_registers[0x1848] = s->viewport_width; gpu_registers[0x184d] = s->viewport_width; gpu_registers[0x184e] = s->viewport_height;
    struct VkInstance_T instance = {0};
    int retries = 0;
    for (int i = 0; i < s->steps; ++i) {
        width = s->step[i].width; height = s->step[i].height;
        int got = tube360_set_output(s->step[i].request);
        // Com OUTPUT_SWITCH_RULES_ONLY o teste não confere a extensão esperada: só as regras do xsdk (largura do resolve) pegam a queda,
        // como no console, que não sabia que 848 estava "errado" até o resolve recusar.
        if (getenv("OUTPUT_SWITCH_RULES_ONLY")) { width = tube360_display_width; height = tube360_display_height; }
        assert(got == (int)height && tube360_display_width == width && tube360_display_height == height);
        // Saída fixa: caminho safe, ou painel SD (kernel) — só tela HD no native deixa o app trocar a saída.
        assert(tube360_output_fixed() == (!s->native || s->dashboard.display_height <= 576));
        float aspect = tube360_output_aspect();
        assert(getenv("OUTPUT_SWITCH_RULES_ONLY") || aspect == s->step[i].aspect);
        VkSurfaceKHR surface = make_surface(&instance);
        VkSurfaceCapabilitiesKHR caps; assert(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(0, surface, &caps) == VK_SUCCESS);
        assert(caps.currentExtent.width == width && caps.currentExtent.height == height);
        VkSwapchainCreateInfoKHR info = {.surface = surface, .minImageCount = 2, .imageFormat = VK_FORMAT_B8G8R8A8_UNORM,
            .imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR, .imageExtent = caps.currentExtent, .imageArrayLayers = 1,
            .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, .preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR,
            .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, .presentMode = VK_PRESENT_MODE_FIFO_KHR};
        VkSwapchainKHR chain;
        if (s->shift_width) {
            gpu_registers[0x1961] = s->shift_width << 16 | s->viewport_height; // o kernel muda o viewport antes de o display abrir
            VkResult first = vkCreateSwapchainKHR(0, &info, 0, &chain);
            assert(first == VK_ERROR_OUT_OF_DATE_KHR && "the swapchain must ask for a new surface instead of failing the start");
            assert(tube360_display_width == s->retry_width && tube360_display_height == s->retry_height);
            // o display já foi fechado e os dois buffers devolvidos (no stub, a última devolução zera allocs: ver sd_swapchain.c)
            assert(interrupts == removed && live == 0 && allocs == 0);
            allocs = 0; trace_done = 0; retries++;
            // gfx::makeSwapchain: superfície nova, extensão nova, uma segunda tentativa.
            vkDestroySurfaceKHR(&instance, surface, 0);
            width = s->retry_width; height = s->retry_height;
            surface = make_surface(&instance);
            assert(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(0, surface, &caps) == VK_SUCCESS);
            assert(caps.currentExtent.width == width && caps.currentExtent.height == height);
            info.surface = surface; info.imageExtent = caps.currentExtent;
        }
        assert(vkCreateSwapchainKHR(0, &info, 0, &chain) == VK_SUCCESS);
        Swapchain* result = v4x_object(chain);
        assert(result->image_count == 2 && allocs == 2 && interrupts == i + 1 + retries && removed == i + retries);
        for (int b = 0; b < 2; ++b) assert(result->images[b].width == width && result->images[b].height == height);
        printf("step %d: request %dp -> surface=swapchain=present=%ux%u aspect=%.3f\n", i + 1, s->step[i].request, width, height, aspect);
        // gfx::output(): a swapchain sai antes de a saída ser reescolhida; o present real fecha o display e devolve o scaler.
        vkDestroySwapchainKHR(0, chain, 0);
        vkDestroySurfaceKHR(&instance, surface, 0);
        assert(removed == i + 1 + retries);
        allocs = 0; trace_done = 0;
    }
    munmap(mmio, 0x20000);
    printf("PASS output switch %s: %d swapchains opened and closed in turn, last %ux%u, interrupt installs=%d removals=%d\n",
           s->name, s->steps, width, height, interrupts, removed);
}
