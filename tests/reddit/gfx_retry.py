"""Retry de gfx::makeSwapchain: o código real de client/src/gfx.hpp (-D__XSDK__) sobre o V4X/xsdk reais, kernel simulado.

`--gfx` aponta outro gfx.hpp; o de `dev-041` (sem o retry) precisa reprovar o cenário `shift`."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import v4x_tree

ROOT = Path(__file__).resolve().parents[2]
SCENARIOS = ('stable', 'shift', 'out-of-date-again', 'init-failed')
p = argparse.ArgumentParser()
p.add_argument('--source-sdk', type=Path, required=True)
p.add_argument('--source-v4x', type=Path, required=True)
p.add_argument('--tools', type=Path, default=ROOT / 'tools')
p.add_argument('--gfx', type=Path, default=ROOT / 'client/src/gfx.hpp')
p.add_argument('--expect-fail', action='store_true', help='sai com 0 só se o cenário shift reprovar')
a = p.parse_args()
source = a.gfx.read_text()
with tempfile.TemporaryDirectory(prefix='tube360-gfx-retry-') as tmp:
    work = Path(tmp)
    tree = v4x_tree.build(work, a.source_sdk, a.source_v4x, a.tools,
                          swapchain_extra=('VKAPI_ATTR VkResult VKAPI_CALL vkGetSwapchainImagesKHR(',))
    # As macros VK e VK_FAIL e as duas funções, como estão em gfx.hpp.
    macros = '\n'.join(line for line in source.splitlines() if line.startswith(('#define VK(', '#define VK_FAIL(')))
    functions = v4x_tree.extract(source, 'inline VkSurfaceKHR displaySurface(') + '\n' + v4x_tree.extract(source, 'inline void makeSwapchain(')
    (work / 'gfx_extract.hpp').write_text(macros + '\nnamespace gfx {\n' + functions + '\n}\n')
    objects = []
    for source_c, name in ((work / 'present.c', 'present'), (work / 'swapchain.c', 'swapchain'), (tree.display_v4x, 'v4x_display'),
                           (ROOT / 'tests/reddit/gfx_retry_fixture.c', 'fixture')):
        obj = work / (name + '.o')
        v4x_tree.run([*tree.common, '-I' + str(ROOT / 'tests/reddit'), '-c', source_c, '-o', obj])
        objects.append(obj)
    v4x_tree.run(['c++', '-std=c++17', '-D__XSDK__', '-DVK_USE_64_BIT_PTR_DEFINES=0', '-DGFX_EXTRACT="' + str(work / 'gfx_extract.hpp') + '"',
                  '-I' + str(tree.v4x / 'third_party/vulkan-headers/include'), ROOT / 'tests/reddit/gfx_retry.cpp', *objects, tree.display_obj,
                  '-Wl,--wrap=vkCreateSwapchainKHR', '-Wl,--gc-sections', '-o', work / 'retry'])
    failed = []
    for name in SCENARIOS:
        result = subprocess.run([str(work / 'retry'), name], capture_output=True, text=True)
        if result.returncode == 0:
            print(result.stdout.strip().splitlines()[-1], flush=True)
        else:
            failed.append(name)
            print(f'FAIL gfx retry {name} (exit {result.returncode}): ' + ((result.stderr or result.stdout).strip().splitlines() or ['no output'])[-1][:200], flush=True)
    if a.expect_fail:
        sys.exit(0 if 'shift' in failed else 1)
    sys.exit(1 if failed else 0)
