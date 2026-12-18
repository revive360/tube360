#!/usr/bin/env python3
"""Patch v10 do xsdk (Guide no modo kernel): aplicação, idempotência, incompatibilidade e comportamento do código gerado.

O caminho de apresentação do xsdk não roda no PC. Por isso o teste (1) aplica o patch num trecho fiel do present.c original
(tests/guide/present_original.c) e, se existir, no present.c real da cópia preparada (XSDK_PREPARED=<dir>/src/present.c);
(2) compila o xsdk_present_end GERADO com um harness de PC (stubs no lugar do kernel) e confere o que ele decide em cada caso."""
import importlib.util, os, subprocess, sys, tempfile, textwrap
from pathlib import Path
root = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location('policy', root / 'tools/prepare-video-policy.py')
policy = importlib.util.module_from_spec(spec); spec.loader.exec_module(policy)
checks = 0
def check(ok, msg):
    global checks; checks += 1
    if not ok: print('FAIL', msg); sys.exit(1)

def make(tmp, source):
    sdk, v4x = Path(tmp) / 'sdk', Path(tmp) / 'v4x'
    (sdk / 'src').mkdir(parents=True); v4x.mkdir()
    (sdk / 'src/present.c').write_text(source)
    return sdk, v4x

orig = (root / 'tests/guide/present_original.c').read_text()
with tempfile.TemporaryDirectory(dir=os.environ.get('TMPDIR')) as tmp:
    sdk, v4x = make(tmp, orig)
    policy.finish_guide_kernel(sdk, v4x)
    patched = (sdk / 'src/present.c').read_text()
    check((sdk / 'tube360-video-policy-v10').exists() and (v4x / 'tube360-video-policy-v10').exists(), 'stamps in both copies')
    check(patched.count('tube360_kernel_can_show(') == 2, 'helper defined once and used once')
    check(patched.index('tube360_kernel_can_show') < patched.index('static void on_interrupt'), 'helper declared before use')
    check('if (present.sized) {\n\t\t\tshown->address = system.address;\n\t\t\tshown->system = true;\n\t\t\t(void)xsdk_display_plan' in patched, 'HD (sized) branch untouched')
    check("can't show on the kernel's display mode, so the Guide doesn't" in patched, 'old warning kept for other sizes')
    policy.finish_guide_kernel(sdk, v4x)
    check((sdk / 'src/present.c').read_text() == patched, 'second run is a no-op (idempotent)')
    (v4x / 'tube360-video-policy-v10').unlink()
    try: policy.finish_guide_kernel(sdk, v4x); check(False, 'mismatched copies must raise')
    except RuntimeError: check(True, 'mismatched copies raise')

with tempfile.TemporaryDirectory(dir=os.environ.get('TMPDIR')) as tmp:
    sdk, v4x = make(tmp, orig.replace('unshown_logged', 'renamed_flag'))
    try: policy.finish_guide_kernel(sdk, v4x); check(False, 'incompatible source must raise')
    except RuntimeError as e: check('Incompatible Guide kernel hook' in str(e), 'incompatible source raises')
    check(not (sdk / 'tube360-video-policy-v10').exists(), 'no stamp after failure')

real = os.environ.get('XSDK_PREPARED')
if real and Path(real).exists():
    with tempfile.TemporaryDirectory(dir=os.environ.get('TMPDIR')) as tmp:
        sdk, v4x = make(tmp, Path(real).read_text())
        policy.finish_guide_kernel(sdk, v4x)
        check('tube360_kernel_can_show(system.width' in (sdk / 'src/present.c').read_text(), 'applies to the real prepared present.c')
        print('real present.c patched too:', real)

# Harness: o xsdk_present_end gerado, com o resto do xsdk trocado por stubs.
with tempfile.TemporaryDirectory(dir=os.environ.get('TMPDIR')) as tmp:
    sdk, v4x = make(tmp, orig); policy.finish_guide_kernel(sdk, v4x)
    text = (sdk / 'src/present.c').read_text()
    helper = text[text.index('static bool tube360_kernel_shown_logged'):text.index('// Runs in the kernel')]
    end = text[text.index('void xsdk_present_end(void)'):]
    end = '\n'.join(l for l in end.splitlines() if '__asm__' not in l)
    harness = textwrap.dedent('''
        #include <assert.h>
        #include <stdbool.h>
        #include <stdint.h>
        #include <stdio.h>
        #include <string.h>
        #define QUEUE_SLOTS 8
        typedef struct { uint32_t pitch, width, height; } DisplaySize;
        typedef struct { uint32_t address; DisplaySize size; bool system; } Shown;
        typedef struct { uint32_t address, width, height, pitch; } GpuSurface;
        static struct { uint32_t buffer_count, width, height, addresses[4], queued, fences[QUEUE_SLOTS], system_frames; volatile uint32_t *buffers[4];
                        DisplaySize own_size; bool sized, unshown_logged, open; Shown shown[QUEUE_SLOTS]; } present;
        static bool swap_result; static GpuSurface swap_surface; static int logs, plans; static char last_log[160];
        static bool xsdk_gpu_swap(volatile const uint32_t *b, uint32_t w, uint32_t h, GpuSurface *s) { (void)b;(void)w;(void)h; *s = swap_surface; return swap_result; }
        static uint32_t xsdk_gpu_fence(void) { return 7; }
        static int xsdk_display_plan(uint32_t w, uint32_t h, uint32_t p, DisplaySize *s) { (void)w;(void)h;(void)p;(void)s; ++plans; return 1; }
        static void xsdk_log_write(const char *f, ...) { ++logs; strncpy(last_log, f, sizeof last_log - 1); }
        ''') + helper + end + textwrap.dedent('''
        static void reset(bool sized, uint32_t w, uint32_t h) {
            memset(&present, 0, sizeof present); present.open = true; present.buffer_count = 2; present.width = w; present.height = h; present.sized = sized;
            present.addresses[0] = 0x1000; present.addresses[1] = 0x2000; logs = plans = 0; swap_result = true; tube360_kernel_shown_logged = false;
        }
        int main(void) {
            // 640x480 em modo kernel, XAM entrega 640x480 (pitch 640): troca o endereço, sem scaler.
            reset(false, 640, 480); swap_surface = (GpuSurface){ 0x9000, 640, 480, 640 }; xsdk_present_end();
            assert(present.shown[0].address == 0x9000 && present.shown[0].system && present.system_frames == 1 && plans == 0 && logs == 1);
            xsdk_present_end(); assert(present.shown[1].address == 0x9000 && present.system_frames == 2 && logs == 1);   // loga uma vez só
            // XAM fecha o Guide: volta o quadro do app.
            swap_result = false; xsdk_present_end(); assert(present.shown[2].address == present.addresses[2 % 2] && !present.shown[2].system && present.system_frames == 2);
            // Tamanho diferente (ou pitch diferente): mantém o aviso antigo e o endereço do app.
            reset(false, 640, 480); swap_surface = (GpuSurface){ 0x9000, 1280, 720, 1280 }; xsdk_present_end();
            assert(present.shown[0].address == 0x1000 && !present.shown[0].system && present.system_frames == 0 && logs == 1 && strstr(last_log, "can't show"));
            reset(false, 640, 480); swap_surface = (GpuSurface){ 0x9000, 640, 480, 672 }; xsdk_present_end(); assert(!present.shown[0].system);
            reset(false, 640, 480); swap_surface = (GpuSurface){ 0x9000, 640, 360, 640 }; xsdk_present_end(); assert(!present.shown[0].system);
            // Caminho escalado (HD): igual a antes (plano do scaler, sem o helper).
            reset(true, 1280, 720); swap_surface = (GpuSurface){ 0x9000, 640, 480, 640 }; xsdk_present_end();
            assert(present.shown[0].address == 0x9000 && present.shown[0].system && plans == 1 && present.system_frames == 1 && logs == 0);
            // D3: cada linha de log tem a sua flag. A superficie que cabe (toast/Guide) nao cala a que nao cabe, e vice-versa.
            reset(false, 640, 480); swap_surface = (GpuSurface){ 0x9000, 640, 480, 640 }; xsdk_present_end();
            assert(logs == 1 && strstr(last_log, "shown on the kernel"));
            swap_surface = (GpuSurface){ 0x9000, 852, 480, 852 }; xsdk_present_end();
            assert(logs == 2 && strstr(last_log, "can't show"));                    // 2a linha sai mesmo depois da 1a
            xsdk_present_end(); assert(logs == 2);                                  // cada uma uma vez so
            reset(false, 640, 480); swap_surface = (GpuSurface){ 0x9000, 852, 480, 852 }; xsdk_present_end();
            assert(logs == 1 && strstr(last_log, "can't show"));
            swap_surface = (GpuSurface){ 0x9000, 640, 480, 640 }; xsdk_present_end();
            assert(logs == 2 && strstr(last_log, "shown on the kernel") && present.shown[1].system);   // aparece e agora a linha diz
            xsdk_present_end(); assert(logs == 2);
            puts("harness ok"); return 0;
        }
        ''')
    src = Path(tmp) / 'h.c'; src.write_text(harness)
    out = Path(tmp) / 'h'
    r = subprocess.run(['gcc', '-std=gnu11', '-Wall', '-Werror', '-O1', '-o', str(out), str(src)], capture_output=True, text=True)
    check(r.returncode == 0, 'generated present_end compiles on the PC:\n' + r.stderr)
    r = subprocess.run([str(out)], capture_output=True, text=True)
    check(r.returncode == 0 and 'harness ok' in r.stdout, 'generated present_end behaves:\n' + r.stdout + r.stderr)
print(f'PASS guide patch v10 ({checks} checks)')
