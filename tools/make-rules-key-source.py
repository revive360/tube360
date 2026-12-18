#!/usr/bin/env python3
"""Gera o fonte da biblioteca da chave das regras v2 (buildRulesKey). A chave (TUBE360_RULES_KEY_HEX, 64 hex) nunca vira texto nem
fica contígua no binário: 32 bytes embaralhados (permutação) e mascarados com SHA-256 da própria chave, remontados em execução.
É ofuscação, não segredo contra engenharia reversa do XEX: só impede achar a chave por `strings`/regex."""
import hashlib
import os
import re
import sys

out = sys.argv[1]
hexkey = os.environ.get('TUBE360_RULES_KEY_HEX', '')
if not hexkey:
    body = 'bool buildRulesKey(unsigned char*) { return false; }\n'
else:
    if not re.fullmatch(r'[0-9a-fA-F]{64}', hexkey):
        sys.exit('TUBE360_RULES_KEY_HEX must be 64 hexadecimal digits')
    key = bytes.fromhex(hexkey)
    mask = hashlib.sha256(b'tube360-rules-key-mask' + key).digest()
    order = sorted(range(32), key=lambda i: hashlib.sha256(b'tube360-rules-key-order' + key + bytes([i])).digest())
    stored = bytes(key[order[j]] ^ mask[j] for j in range(32))
    arr = lambda b: ', '.join(str(x) for x in b)
    body = ('namespace {\nconst unsigned char s[32] = {' + arr(stored) + '};\nconst unsigned char m[32] = {' + arr(mask)
            + '};\nconst unsigned char p[32] = {' + arr(order) + '};\n}\n'
            'bool buildRulesKey(unsigned char* key) { for (int j = 0; j < 32; j++) key[p[j]] = static_cast<unsigned char>(s[j] ^ m[j]); return true; }\n')
open(out, 'w').write('namespace updates {\n' + body + '}\n')
