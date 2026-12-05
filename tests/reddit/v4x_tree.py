"""Árvore privada do SDK/V4X preparada como tools/build-xbox.sh, com display, present e swapchain reais extraídos para testes no host."""
from dataclasses import dataclass
from pathlib import Path
import shutil
import subprocess


def run(args, **kw):
    return subprocess.run(list(map(str, args)), check=True, **kw)


def extract(source, signature):
    start = source.index(signature)
    brace = source.index('{', start)
    depth, end = 1, brace + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


@dataclass
class Tree:
    sdk: Path
    v4x: Path
    common: list          # comando cc com os includes do SDK/V4X
    display_v4x: Path     # vulkan4xenon/src/display.c (set_output, superfície)
    display_obj: Path     # xsdk/src/display.c compilado
    present_c: Path       # xsdk_present_open e xsdk_present_close reais
    swapchain_c: Path     # funções reais de swapchain.c


def build(work, source_sdk, source_v4x, tools, mutant=None, swapchain_extra=()):
    work = Path(work)
    (work / 'tools').mkdir()
    for name in ('prepare-native-display.py', 'prepare-video-memory.py', 'prepare-boot-diagnostics.py', 'prepare-video-policy.py'):
        shutil.copy(Path(tools) / name, work / 'tools' / name)
    sdk, v4x = work / '.work/native-display/xsdk', work / '.work/native-display/vulkan4xenon'
    run(['python3', work / 'tools/prepare-native-display.py', Path(source_sdk).resolve(), Path(source_v4x).resolve()], stdout=subprocess.DEVNULL)
    run(['python3', work / 'tools/prepare-video-memory.py', v4x])
    run(['python3', work / 'tools/prepare-boot-diagnostics.py', sdk, v4x])
    run(['python3', work / 'tools/prepare-video-policy.py', sdk, v4x])
    display_sdk, display_v4x = sdk / 'src/display.c', v4x / 'src/display.c'
    if mutant:
        # 0.3.3: o preparo base punha 848 (não múltiplo de 32) como largura do SD wide.
        for path, before in ((display_sdk, 'mode == XSDK_DISPLAY_480W ? 864 : WIDTH_720P'), (display_v4x, 'video.is_widescreen ? 864 : 640')):
            text = path.read_text()
            assert text.count(before) == 1, (path, before)
            path.write_text(text.replace(before, before.replace('864', '848')))
    include = ['-idirafter', str(sdk / 'include'), '-I' + str(sdk / 'src'), '-I' + str(v4x / 'src'), '-I' + str(v4x / 'include'),
               '-I' + str(v4x / 'third_party/vulkan-headers/include')]
    common = ['cc', '-std=c11', '-D_POSIX_C_SOURCE=200809L', '-DVK_USE_64_BIT_PTR_DEFINES=0', '-ffunction-sections', '-fdata-sections', *include]
    run([*common, '-Dclock_gettime=fixture_clock_gettime', '-c', display_sdk, '-o', work / 'display.o'])
    present = (sdk / 'src/present.c').read_text()
    enum = present[present.index('enum {'):present.index('};', present.index('enum {')) + 2]
    structs = present[present.index('typedef struct {'):present.index('static Present present;') + len('static Present present;')]
    barrier = '__asm__ volatile("sync" ::: "memory");'
    prefix = ('#include <assert.h>\n#include "gpu_private.h"\n#include "xsdk/display.h"\n#include "xsdk/splash.h"\n#include "xsdk/present.h"\n'
              '#include "xsdk/gpu.h"\n#include "xsdk/kernel.h"\n#include "xsdk/thread.h"\n#include "xsdk/tube360_video.h"\n'
              'void fixture_barrier(void);\nstatic void on_interrupt(uint32_t s,void* p){(void)s;(void)p;}\n'
              'static void describe_display(uint32_t w,uint32_t h){(void)w;(void)h;}\n')
    opened, closed = extract(present, 'NTSTATUS xsdk_present_open('), extract(present, 'void xsdk_present_close(')
    assert opened.count(barrier) == 1
    (work / 'present.c').write_text(prefix + enum + '\n' + structs + '\n' + opened.replace(barrier, 'fixture_barrier();') + '\n' + closed)
    swapchain = (v4x / 'src/swapchain.c').read_text()
    functions = '\n'.join(extract(swapchain, sig) for sig in (
        'static VkResult check_create_info(', 'static void describe_image(', 'VKAPI_ATTR VkResult VKAPI_CALL vkCreateSwapchainKHR(',
        'VKAPI_ATTR void VKAPI_CALL vkDestroySwapchainKHR(', *swapchain_extra))
    (work / 'swapchain.c').write_text('#include <assert.h>\n#include "host.h"\n#include "objects.h"\n#include "xsdk/present.h"\n#include "xsdk/log.h"\n'
                                      'static bool swapchain_exists;\nenum {FIFO_SWAP_INTERVAL=1};\n' + functions)
    return Tree(sdk, v4x, common, display_v4x, work / 'display.o', work / 'present.c', work / 'swapchain.c')
