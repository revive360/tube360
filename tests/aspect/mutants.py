#!/usr/bin/env python3
"""Mutantes do formato da tela: cada um quebra UMA regra de display_layout.hpp/settings.hpp e o aspect-test tem que falhar.
uso: mutants.py <raiz do repo> [pasta de trabalho]   (compila com g++ direto; só cabeçalhos, sem o build do app)"""
import os, shutil, subprocess, sys, tempfile
from pathlib import Path

root = Path(sys.argv[1]).resolve()
work = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else Path(tempfile.mkdtemp(prefix='tube360-aspect-mutants-'))
work.mkdir(parents=True, exist_ok=True)
src = root / 'client/src'
test = root / 'tests/aspect/aspect_test.cpp'

MUTANTS = [
    ('pixel-aspect-invertido', 'display_layout.hpp', 'aspect * height / width : 1.f', 'aspect * width / height : 1.f'),
    ('manual-vale-em-hd', 'display_layout.hpp', 'height <= 576) return mode == AspectMode::Wide', 'height <= 1080) return mode == AspectMode::Wide'),
    ('manual-troca-16x9-por-4x3', 'display_layout.hpp', 'mode == AspectMode::Wide ? 16.f / 9 : 4.f / 3;', 'mode == AspectMode::Wide ? 4.f / 3 : 16.f / 9;'),
    ('auto-ignora-o-painel', 'display_layout.hpp', '  return panel;\n}\n// Largura/altura física', '  return 0;\n}\n// Largura/altura física'),
    ('video-ignora-pixel-nao-quadrado', 'display_layout.hpp', 'float boxW = w * pixelAspect;', 'float boxW = w;'),
    ('layout-ignora-aspecto-do-painel', 'display_layout.hpp', 'out.width = outputAspect>0 ? outputAspect*720 : float(width)*720/height;', 'out.width = float(width)*720/height;'),
    ('faixa-do-16x9-some', 'display_layout.hpp', 'float scale = std::min(boxW / sourceW, h / sourceH);', 'float scale = std::max(boxW / sourceW, h / sourceH);'),
    ('chave-4x3-nao-le', 'settings.hpp', 'val == "4:3" ? display::AspectMode::Standard', 'val == "4x3" ? display::AspectMode::Standard'),
    ('chave-16x9-nao-grava', 'settings.hpp', 'displayAspect == display::AspectMode::Wide ? "16:9"', 'displayAspect == display::AspectMode::Wide ? "auto"'),
    ('texto-em-portugues-vazio', 'i18n.hpp', 'X(ScreenShapeAuto, "Auto", "Auto", "Auto")', 'X(ScreenShapeAuto, "Auto", "", "Auto")'),
]

def run(directory):
    exe = directory / 'aspect-test'
    build = subprocess.run(['g++', '-std=c++20', '-O0', '-I', str(directory), '-I', str(src), '-I', str(root / 'client/third_party'), str(test), '-o', str(exe)],
                           capture_output=True, text=True)
    if build.returncode: return 'build', build.stderr[-600:]
    done = subprocess.run([str(exe)], capture_output=True, text=True, env=dict(os.environ, TMPDIR=str(work)))
    return ('pass' if done.returncode == 0 else 'fail'), (done.stdout + done.stderr).strip()[-300:]

clean = work / 'clean'
shutil.rmtree(clean, ignore_errors=True); clean.mkdir()
state, note = run(clean)
print(f'limpo: {state} ({note})')
assert state == 'pass', 'o teste precisa passar sem mutante'
killed = 0
for name, header, before, after in MUTANTS:
    d = work / name
    shutil.rmtree(d, ignore_errors=True); d.mkdir()
    # keyboard_layout.hpp vem junto: o settings.hpp o inclui e ele inclui o i18n.hpp pelo próprio diretório (senão entram dois i18n.hpp)
    for h in ('display_layout.hpp', 'settings.hpp', 'i18n.hpp', 'keyboard_layout.hpp'):
        shutil.copyfile(src / h, d / h)
    text = (d / header).read_text()
    assert text.count(before) == 1, (name, 'o trecho a mutar mudou', before)
    (d / header).write_text(text.replace(before, after))
    state, note = run(d)
    status = 'MORTO' if state in ('fail', 'build') else 'SOBREVIVEU'
    killed += status == 'MORTO'
    print(f'{status:10} {name:36} ({state}: {note.splitlines()[-1] if note else ""})')
    shutil.rmtree(d, ignore_errors=True)
print(f'{killed}/{len(MUTANTS)} mutantes mortos')
shutil.rmtree(clean, ignore_errors=True)
sys.exit(0 if killed == len(MUTANTS) else 1)
