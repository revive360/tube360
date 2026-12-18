#!/usr/bin/env python3
"""Gera o rules-default.hpp com as regras embutidas cifradas (envelope T3R2, mesma chave do build). Chave em TUBE360_RULES_KEY_HEX."""
import hashlib
import importlib.util
import os
from pathlib import Path
import re
import sys

spec = importlib.util.spec_from_file_location('sign_updates', Path(__file__).with_name('sign-updates.py'))
signer = importlib.util.module_from_spec(spec)
spec.loader.exec_module(signer)

rules, output = Path(sys.argv[1]), Path(sys.argv[2])
hexkey = os.environ.get('TUBE360_RULES_KEY_HEX', '')
if not re.fullmatch(r'[0-9a-fA-F]{64}', hexkey):
    sys.exit('TUBE360_RULES_KEY_HEX must be 64 hexadecimal digits')
key, plain = bytes.fromhex(hexkey), rules.read_bytes()
# Nonce derivado do texto claro e da chave (SHA-256), como sealBytes em C++: o mesmo build gera os mesmos bytes (build reproduzível).
blob = signer.seal_bytes(plain, key, hashlib.sha256(key + plain).digest()[:24])
lines = [', '.join(str(b) for b in blob[i:i + 24]) for i in range(0, len(blob), 24)]
output.write_text('#pragma once\n#define TUBE360_DEFAULT_RULES_SEALED 1\nnamespace updates {\ninline constexpr unsigned char defaultRulesBlob[] = {\n'
                  + ',\n'.join(lines) + f'\n}};\ninline constexpr unsigned long defaultRulesBlobSize = {len(blob)};\n}}\n')
