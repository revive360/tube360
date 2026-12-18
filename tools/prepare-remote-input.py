#!/usr/bin/env python3
"""Acrescenta à cópia privada do xsdk o XamInputGetKeystrokeEx, a fila de teclas do XAM (controle, Media Remote,
chatpad, teclado USB). O app lê a fila todo quadro para digitar na busca (client/src/text_input.hpp)."""
from pathlib import Path
import sys

sdk = Path(sys.argv[1])
imports, kernel = sdk / "imports/imports.txt", sdk / "include/xsdk/kernel.h"


def replace(path, before, after):
    text = path.read_text()
    if text.count(before) != 1:
        raise RuntimeError(f"Fonte incompatível: {path}: {before[:70]!r}")
    path.write_text(text.replace(before, after))


if "XamInputGetKeystrokeEx" not in imports.read_text():
    replace(imports, "xam.xex       0x191  XamInputGetState\n",
            "xam.xex       0x191  XamInputGetState\nxam.xex       0x198  XamInputGetKeystrokeEx\n")
if "XamInputGetKeystrokeEx" not in kernel.read_text():
    replace(kernel, "} INPUT_VIBRATION;\n", """} INPUT_VIBRATION;

// One press or release queued by XAM (xenia:src/xenia/hid/input.h, X_INPUT_KEYSTROKE)
typedef struct {
	uint16_t virtual_key;
	uint16_t unicode;
	uint16_t flags;
	uint8_t user_index;
	uint8_t hid_code;
} INPUT_KEYSTROKE;
""")
    replace(kernel, "uint32_t XamInputGetState(uint32_t user_index, uint32_t flags, INPUT_STATE *state);\n",
            """uint32_t XamInputGetState(uint32_t user_index, uint32_t flags, INPUT_STATE *state);
// The next queued keystroke. *user_index is the user to read (0xFF any) and, on return, the one it came from;
// ERROR_EMPTY when the queue is empty (xenia:src/xenia/kernel/xam/xam_input.cc, XamInputGetKeystrokeEx).
uint32_t XamInputGetKeystrokeEx(uint32_t *user_index, uint32_t flags, INPUT_KEYSTROKE *keystroke);
""")
print(sdk)
