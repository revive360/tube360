"""Troca de saída em Configurações e partida em 480p (relatórios da 0.3.3): present/display/swapchain reais, kernel simulado.

Prepara o SDK/V4X como tools/build-xbox.sh e abre/fecha o swapchain de cada cenário de tests/reddit/output_switch.c.
`--tools` aponta outra pasta de prepare-*.py (a da 0.3.3 reproduz a queda `describe_image` do relatório); `--mutant 848`
volta a largura SD wide de 864 para 848 nos dois pontos e precisa falhar com a regra de 32 do resolve."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import v4x_tree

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


with tempfile.TemporaryDirectory(prefix='tube360-output-switch-') as tmp:
    work = Path(tmp)
    tree = v4x_tree.build(work, a.source_sdk, a.source_v4x, a.tools, a.mutant)
    v4x_tree.run([*tree.common, ROOT / 'tests/reddit/output_switch.c', tree.display_v4x, tree.swapchain_c, tree.present_c, tree.display_obj,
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
