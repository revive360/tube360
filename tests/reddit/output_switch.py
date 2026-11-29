"""Troca de saída em Configurações e partida em 480p (relatórios 0.3.3): present/display/swapchain reais, kernel simulado.

Prepara o SDK/V4X como tools/build-xbox.sh e abre/fecha o swapchain de cada cenário de tests/reddit/output_switch.c.
`--tools` aponta outra pasta de prepare-*.py (a da 0.3.3 reproduz a queda `describe_image` do relatório); `--mutant 848`
volta a largura SD wide de 864 para 848 nos dois pontos e precisa falhar com a regra de 32 do resolve."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SCENARIOS = ('native-1080p-wide-cycle', 'native-720p-wide-cycle', 'native-vga1360-wide-cycle', 'native-1080p-wide-start480',
             'native-720p-wide-start480', 'native-vga1360-wide-start480', 'native-1080p-43-cycle', 'safe-1080p-wide-fixed',
             'safe-480i-wide-viewport-shift', 'native-480i-wide-viewport-shift')
p = argparse.ArgumentParser()
p.add_argument('--source-sdk', type=Path, required=True)
p.add_argument('--source-v4x', type=Path, required=True)
p.add_argument('--tools', type=Path, default=ROOT / 'tools')
p.add_argument('--mutant', choices=('848',))
p.add_argument('--expect-fail', action='store_true', help='sai com 0 só se algum cenário abortar na regra de largura do resolve (a mensagem do xsdk)')
a = p.parse_args()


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


with tempfile.TemporaryDirectory(prefix='tube360-output-switch-') as tmp:
    work = Path(tmp)
    (work / 'tools').mkdir()
    for name in ('prepare-native-display.py', 'prepare-video-memory.py', 'prepare-boot-diagnostics.py', 'prepare-video-policy.py'):
        shutil.copy(a.tools / name, work / 'tools' / name)
    sdk, v4x = work / '.work/native-display/xsdk', work / '.work/native-display/vulkan4xenon'
    run(['python3', work / 'tools/prepare-native-display.py', a.source_sdk.resolve(), a.source_v4x.resolve()], stdout=subprocess.DEVNULL)
    run(['python3', work / 'tools/prepare-video-memory.py', v4x])
    run(['python3', work / 'tools/prepare-boot-diagnostics.py', sdk, v4x])
    run(['python3', work / 'tools/prepare-video-policy.py', sdk, v4x])
    display_sdk, display_v4x = sdk / 'src/display.c', v4x / 'src/display.c'
    if a.mutant:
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
        'VKAPI_ATTR void VKAPI_CALL vkDestroySwapchainKHR('))
    (work / 'swapchain.c').write_text('#include <assert.h>\n#include "host.h"\n#include "objects.h"\n#include "xsdk/present.h"\n#include "xsdk/log.h"\n'
                                      'static bool swapchain_exists;\nenum {FIFO_SWAP_INTERVAL=1};\n' + functions)
    run([*common, ROOT / 'tests/reddit/output_switch.c', display_v4x, work / 'swapchain.c', work / 'present.c', work / 'display.o',
         '-Wl,--gc-sections', '-o', work / 'switch'])
    failures = resolve_failures = 0
    environment = {**os.environ, 'OUTPUT_SWITCH_RULES_ONLY': '1'} if a.expect_fail else None
    for name in SCENARIOS:
        result = subprocess.run([str(work / 'switch'), name], capture_output=True, text=True, env=environment)
        if result.returncode == 0:
            print(result.stdout.strip().splitlines()[-1], flush=True)
        else:
            failures += 1
            # Só a regra de largura do resolve é a queda do relatório; outro abort (fixture, OUT_OF_DATE) não calibra nada.
            resolve_failures += 'resolve width must be a multiple of 32' in result.stderr
            print(f'ABORT output switch {name} (exit {result.returncode}): ' + (result.stderr.strip().splitlines() or ['no stderr'])[-1], flush=True)
    if a.expect_fail:
        sys.exit(0 if resolve_failures else 1)
    sys.exit(1 if failures else 0)
