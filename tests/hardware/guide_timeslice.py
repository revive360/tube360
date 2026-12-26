"""Run the prepared display's scaler/close code against bounded fake MMIO.

Oracle: xsdk PR11's independently measured 720-line/676 -> 480-line/450
system slice. Existing Guide tests check surfaces/fences, not CPU scheduling.
This checks register programming, not actual kernel scheduling or visibility.
"""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--display", type=Path)
parser.add_argument("--sdk", type=Path, default=root / ".work/native-display/xsdk")
args = parser.parse_args()


def function(source, name):
    start = source.index(name)
    brace = source.index("{", start)
    end, depth = brace + 1, 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


with tempfile.TemporaryDirectory(prefix="tube360-guide-slice-") as tmp:
    tmp = Path(tmp)
    if args.display:
        source = args.display.read_text()
    else:
        sdk = tmp / "sdk"
        (sdk / "src").mkdir(parents=True)
        (sdk / "include/xsdk").mkdir(parents=True)
        for name in ("display.c",):
            shutil.copy2(args.sdk / "src" / name, sdk / "src" / name)
        prepare = ["python3", str(root / "tools/prepare-guide-display.py"), str(sdk)]
        subprocess.run(prepare, check=True)
        first = {p.name: p.read_bytes() for p in (sdk / "src").iterdir()}
        subprocess.run(prepare, check=True)
        assert first == {p.name: p.read_bytes() for p in (sdk / "src").iterdir()}, "preparation must be idempotent"
        source = (sdk / "src/display.c").read_text()

    # Keep production enum/register definitions and the actual changed call paths.
    registers = source[source.index("enum {"):source.index("};", source.index("enum {")) + 2]
    start = source.index("enum {\n\tSCALER_ENABLE,")
    scaler_enum = source[start:source.index("};", start) + 2]
    start = source.index("static const uint32_t scaler_registers[")
    scaler_registers = source[start:source.index(";", start) + 1]
    bodies = "\n".join(function(source, name) for name in (
        "static bool plan_scaler(", "static void tube360_place_system_slice(",
        "static void write_scaler(", "void xsdk_display_close("))
    fixture = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#define VIDEO_BOOT(...) ((void)0)
#define SCALER_UPDATE_LOCK 0x10000
typedef struct {uint32_t display_width,display_height,is_interlaced,is_widescreen;} VIDEO_MODE;
static volatile uint32_t gpu_registers[0x2000];
static bool is_open,scaler_applied,letterboxed,letterbox_forced;
static bool tube360_display_boot,tube360_sd_geometry_owned;
static uint32_t output_width,output_height,tube360_old_vline,tube360_old_vline_height;
static unsigned surfaces,geometry_restores;
static int old_surface;
static void VdQueryVideoMode(VIDEO_MODE* v){*v=(VIDEO_MODE){1280,720,0,1};}
static void xsdk_log_write(const char* text,...){(void)text;}
static void tube360_sd_geometry(bool restore){assert(restore);++geometry_restores;}
static int apply(const int* surface){assert(surface==&old_surface);++surfaces;return 0;}
'''
    state = r'''
static uint32_t old_scaler[SCALER_REGISTERS],new_scaler[SCALER_REGISTERS];
// Scaler coefficients are outside this test; viewport changes are its input.
static void plan_values(uint32_t w,uint32_t h,uint32_t* values){
    memset(values,0,SCALER_REGISTERS*sizeof(*values));values[VIEWPORT_SIZE]=w<<16|h;
}
'''
    checks = r'''
int main(void){
    gpu_registers[AVIVO_D1MODE_VIEWPORT_SIZE]=1280u<<16|720;
    gpu_registers[D1MODE_VLINE_START_END]=0x02a502a4;
    assert(plan_scaler(1280,720));
    assert(tube360_old_vline==0x02a502a4 && tube360_old_vline_height==720);
    uint32_t next[SCALER_REGISTERS]={0};
    next[VIEWPORT_SIZE]=852u<<16|480;write_scaler(next);
    assert(gpu_registers[D1MODE_VLINE_START_END]==0x01c301c2); // 450/451
    assert(gpu_registers[AVIVO_D1MODE_VIEWPORT_SIZE]==(852u<<16|480));
    assert(gpu_registers[AVIVO_D1SCL_UPDATE]==0);
    next[VIEWPORT_SIZE]=1280u<<16|720;write_scaler(next);
    assert(gpu_registers[D1MODE_VLINE_START_END]==0x02a502a4);
    next[VIEWPORT_SIZE]=1920u<<16|1080;write_scaler(next);
    assert(gpu_registers[D1MODE_VLINE_START_END]==0x03f703f6); // 1014/1015
    // Preserve the exact inherited interrupt window, including its end field.
    tube360_old_vline=0x02a602a4;is_open=scaler_applied=true;
    xsdk_display_close();
    assert(gpu_registers[D1MODE_VLINE_START_END]==0x02a602a4);
    assert(!is_open && surfaces==1 && geometry_restores==1);
    // An unsized SD/kernel session must not restore stale HD interrupt state.
    is_open=true;scaler_applied=false;gpu_registers[D1MODE_VLINE_START_END]=0x01c501c4;
    xsdk_display_close();assert(gpu_registers[D1MODE_VLINE_START_END]==0x01c501c4);
    // No inferred line if the inherited kernel description is unavailable.
    tube360_old_vline_height=0;write_scaler(next);
    assert(gpu_registers[D1MODE_VLINE_START_END]==0x01c501c4);
    tube360_old_vline_height=720;tube360_old_vline=0;write_scaler(next);
    assert(gpu_registers[D1MODE_VLINE_START_END]==0x01c501c4);
    return 0;
}
'''
    c, executable = tmp / "slice.c", tmp / "slice"
    c.write_text(fixture + registers + scaler_enum + scaler_registers + state + bodies + checks)
    subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", str(c), "-o", str(executable)], check=True)
    subprocess.run([str(executable)], check=True)
print("PASS prepared display: Guide system slice remains reachable; exact restoration and unsized SD preserved")
