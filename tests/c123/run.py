#!/usr/bin/env python3
"""C1 capítulos, C2 storyboard e C3 retomada: compila e roda os testes de lógica pura desta pasta (dados sintéticos, sem SDL, sem rede).
Uso: tests/c123/run.py"""
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory() as tmp:
    for source in sorted((ROOT / 'tests/c123').glob('*_test.cpp')):
        binary = Path(tmp) / source.stem
        subprocess.run(['g++', '-std=c++20', '-Wall', '-Wextra', '-I' + str(ROOT / 'client/src'), str(source), '-o', str(binary)], check=True)
        subprocess.run([str(binary)], check=True)
