#!/usr/bin/env python3
"""Tamanho do texto (Normal / Grande / Maior): compila e roda text_size_test.cpp e confere que o piso de fonte de 19 px (canvas de 720) vale
na tabela de fontes do main.cpp (só o selo de resolução do player, F_BADGE, fica abaixo). Uso: tests/text_size/run.py"""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory() as tmp:
    binary = Path(tmp) / 'text_size_test'
    subprocess.run(['g++', '-std=c++20', '-Wall', '-I' + str(ROOT / 'client/src'), str(ROOT / 'tests/text_size/text_size_test.cpp'), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)

# Ordem de ui::F_* (ui_theme.hpp) x entradas de fontSpecs (main.cpp)
theme = (ROOT / 'client/src/ui_theme.hpp').read_text()
names = re.search(r'enum \{([^}]*)\}', theme[theme.index('F_BODY') - 20:]).group(1).replace(' ', '').split(',')
main = (ROOT / 'client/src/main.cpp').read_text()
block = main[main.index('fontSpecs={'):]
block = block[:block.index('};')]
sizes = [float(n) for n in re.findall(r'\{"inter-\d+\.ttf",\s*([0-9.]+)f?\}', block)]
assert len(sizes) == len(names), (len(sizes), len(names))
below = {n: s for n, s in zip(names, sizes) if s < 19 and n != 'F_BADGE'}
if below:
    print('fonte abaixo do piso de 19 px:', below)
    sys.exit(1)
print('text_size: piso de 19 px na tabela de fontes (exceto F_BADGE):', {n: s for n, s in zip(names, sizes) if s < 20})
