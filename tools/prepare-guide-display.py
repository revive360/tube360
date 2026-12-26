"""Keep the Xbox Guide system slice reachable across sized flips."""
from pathlib import Path
import sys
sdk = Path(sys.argv[1])

# XAM's priorities are scheduled only during the kernel's display-line system
# slices. A sized flip to its 480-line Guide surface must move that line too.
# Upstream diagnosis/fix: xenosworks/xsdk PR11, commit
# b0251b8dd48608fedeb998bf64b9cc295beb7023 (jessenic, 2026-12-06).
display_path = sdk / "src/display.c"
display = display_path.read_text()
slice_marker = "TUBE360_GUIDE_SYSTEM_SLICE_V1"
# Some newer SDK revisions already relocate the system slice. Avoid a second writer.
if slice_marker not in display and "D1MODE_VLINE_START_END" in display:
    print("SDK already references D1MODE_VLINE_START_END, leaving native implementation intact")
    sys.exit(0)
if slice_marker not in display:
    def slice_replace(before, after):
        global display
        if display.count(before) != 1:
            raise RuntimeError(f"Incompatible xsdk system-slice anchor: {before[:80]!r}")
        display = display.replace(before, after)

    slice_replace("\tR500_D1MODE_V_COUNTER = 0x194C,",
        "\tR500_D1MODE_V_COUNTER = 0x194C,\n\tD1MODE_VLINE_START_END = 0x194E,")
    slice_replace("static uint32_t old_scaler[SCALER_REGISTERS];",
        "static uint32_t old_scaler[SCALER_REGISTERS];\n"
        "// " + slice_marker + ": keep the kernel's system time in each viewport.\n"
        "static uint32_t tube360_old_vline, tube360_old_vline_height;")
    slice_replace("\toutput_width = video.display_width;",
        "\ttube360_old_vline = gpu_registers[D1MODE_VLINE_START_END];\n"
        "\ttube360_old_vline_height = old_scaler[VIEWPORT_SIZE] & 0xffff;\n"
        "\toutput_width = video.display_width;")
    slice_replace("static void write_scaler(const uint32_t *values)", """// Preserve the kernel's relative slice position, on an even line. With a
// 720-line viewport/line676, XAM's480-line surface needs line450, not676.
// Kernel/interlaced address-only flips never call this or change their scaler.
static void tube360_place_system_slice(uint32_t height)
{
    const uint32_t line = tube360_old_vline & 0xffff;
    if (!tube360_old_vline_height || !line) return;
    const uint32_t placed = (uint32_t)((uint64_t)line * height / tube360_old_vline_height) & ~1u;
    gpu_registers[D1MODE_VLINE_START_END] = ((placed + 1) << 16) | placed;
}

static void write_scaler(const uint32_t *values)""")
    slice_replace("\tgpu_registers[AVIVO_D1SCL_UPDATE] = 0;",
        "\tgpu_registers[AVIVO_D1SCL_UPDATE] = 0;\n"
        "\ttube360_place_system_slice(values[VIEWPORT_SIZE] & 0xffff);")
    slice_replace("\tif (scaler_applied)\n\t\twrite_scaler(old_scaler);",
        "\tif (scaler_applied) {\n\t\twrite_scaler(old_scaler);\n"
        "\t\tgpu_registers[D1MODE_VLINE_START_END] = tube360_old_vline;\n\t}")
    display_path.write_text(display)
