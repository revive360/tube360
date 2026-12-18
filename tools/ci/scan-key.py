#!/usr/bin/env python3
"""Procura a chave das regras v2 (TUBE360_RULES_KEY_HEX no ambiente) nos arquivos dados: em hexadecimal ASCII (qualquer caixa), em bytes
contíguos (a chave inteira ou qualquer trecho de 8 bytes) Sai com 1 se achar a chave. Conta as demais sequências de 64 hex (constantes de bibliotecas) só como informação."""
import os
import pathlib
import re
import sys

hexkey = os.environ.get('TUBE360_RULES_KEY_HEX', '').lower()
if len(hexkey) != 64:
    sys.exit('TUBE360_RULES_KEY_HEX (64 hex) is required')
key = bytes.fromhex(hexkey)
# A chave pública Ed25519 do app (64 hex) é pública e fica no binário de propósito.
public = {m.lower() for m in re.findall(r'[0-9a-fA-F]{64}', (pathlib.Path(__file__).resolve().parents[2] / 'client/src/update/public_key.hpp').read_text())}
bad = 0
for path in sys.argv[1:]:
    data = open(path, 'rb').read()
    found = []
    if hexkey.encode() in data.lower():
        found.append('key as hexadecimal text')
    for i in range(0, 32 - 7):
        if key[i:i + 8] in data:
            found.append(f'key bytes {i}..{i + 8} contiguous')
            break
    hex64 = [h for h in re.findall(rb'(?<![0-9A-Fa-f])[0-9A-Fa-f]{64}(?![0-9A-Fa-f])', data) if h.decode().lower() not in public and h.decode().lower() != hexkey]
    # Outras sequências de 64 hex são constantes de bibliotecas (vetores de teste, curvas); só contam se forem a chave, e isso já foi checado.
    print(f"{path}: {'; '.join(found) if found else 'no key material'} ({len(hex64)} unrelated 64-hex library constants, none equal to the key)")
    bad += bool(found)
sys.exit(1 if bad else 0)
