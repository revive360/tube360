#!/usr/bin/env python3
"""Ed25519 sobre bytes exatos; --key é obrigatório e nunca é copiado para a publicação."""
import argparse
import hashlib
import ipaddress
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile
from urllib.parse import urlsplit


def run(*args):
    return subprocess.run(args, check=True, stdout=subprocess.PIPE).stdout


def public_url(url):
    if any(ord(c) < 33 or ord(c) > 126 for c in url):
        return False
    parsed = urlsplit(url)
    if (parsed.scheme != 'https' or parsed.username or parsed.password or parsed.port
            or parsed.fragment or any(c in url for c in ('%', '\\', '/./', '/../'))):
        return False
    return any(url.startswith(prefix) for owner in ('revive360', 'PedroHenrique0713')
               for prefix in (f'https://raw.githubusercontent.com/{owner}/tube360/',
                              f'https://github.com/{owner}/tube360/releases/'))


def test_url(url):
    if any(ord(c) < 33 or ord(c) > 126 for c in url):
        return False
    parsed = urlsplit(url)
    try:
        address = ipaddress.IPv4Address(parsed.hostname)
    except (ValueError, TypeError):
        return False
    return (parsed.scheme == 'http' and (address.is_private or address.is_loopback)
            and parsed.port is not None and not parsed.username and not parsed.password
            and not parsed.query and not parsed.fragment
            and not any(c in url for c in ('%', '\\', '/./', '/../')))


def atomic(path, data):
    fd, temporary = tempfile.mkstemp(prefix=path.name + '.', dir=path.parent)
    try:
        with os.fdopen(fd, 'wb') as stream:
            stream.write(data)
        os.replace(temporary, path)
    finally:
        if os.path.exists(temporary):
            os.unlink(temporary)


# Chaves de regras que só existem a partir de uma versão do app (client/src/yt/rules.cpp: addedStrings/addedLimits).
# Um app mais antigo RECUSA regras que tragam chave que ele não conhece e fica congelado na regra anterior até atualizar.
NEW_RULE_KEYS = {('strings', 'tvPlayerPath'): '0.4.0', ('limits', 'nsig'): '0.4.0', ('strings', 'myVideosId'): '0.4.1',
                 ('strings', 'lyricsName'): '0.4.3', ('strings', 'lyricsCode'): '0.4.3', ('strings', 'lyricsVersion'): '0.4.3',
                 ('strings', 'lyricsAgent'): '0.4.3', ('strings', 'lyricsFields'): '0.4.3'}


def version_key(v):
    parts = [int(x) for x in re.findall(r'\d+', v)[:3]]
    return tuple(parts + [0] * (3 - len(parts)))  # '0.4' == '0.4.0'


def rules_compat(data, min_app):
    """Recusa assinar regras com chave nova para apps mais antigos que --min-app (ou sem --min-app)."""
    try:
        doc = json.loads(data)
    except ValueError:
        return None
    if not isinstance(doc, dict) or doc.get('kind') != 'tube360-rules':
        return None
    found = [(sec, key, ver) for (sec, key), ver in NEW_RULE_KEYS.items() if isinstance(doc.get(sec), dict) and key in doc[sec]]
    if not found:
        return None
    if not min_app:
        return ('estas regras trazem chave nova (' + ', '.join(f'{s}.{k} desde {v}' for s, k, v in found) +
                '): apps mais antigos as recusam. Remova as chaves ou diga a versão mínima com --min-app')
    late = [(s, k, v) for s, k, v in found if version_key(v) > version_key(min_app)]
    if late:
        return ('--min-app ' + min_app + ' não conhece ' + ', '.join(f'{s}.{k} (desde {v})' for s, k, v in late) +
                ': esses apps recusariam as regras. Remova as chaves ou suba --min-app')
    return None


RULES_KEY_DEFAULT = Path.home() / '.config/tube360/rules-v2.key'
RULES_MAGIC = b'T3R2'


def hchacha20(key, nonce16):
    def rotl(v, n):
        return ((v << n) & 0xffffffff) | (v >> (32 - n))

    def quarter(x, a, b, c, d):
        x[a] = (x[a] + x[b]) & 0xffffffff; x[d] = rotl(x[d] ^ x[a], 16)
        x[c] = (x[c] + x[d]) & 0xffffffff; x[b] = rotl(x[b] ^ x[c], 12)
        x[a] = (x[a] + x[b]) & 0xffffffff; x[d] = rotl(x[d] ^ x[a], 8)
        x[c] = (x[c] + x[d]) & 0xffffffff; x[b] = rotl(x[b] ^ x[c], 7)
    x = list(struct.unpack('<4I', b'expand 32-byte k')) + list(struct.unpack('<8I', key)) + list(struct.unpack('<4I', nonce16))
    for _ in range(10):
        quarter(x, 0, 4, 8, 12); quarter(x, 1, 5, 9, 13); quarter(x, 2, 6, 10, 14); quarter(x, 3, 7, 11, 15)
        quarter(x, 0, 5, 10, 15); quarter(x, 1, 6, 11, 12); quarter(x, 2, 7, 8, 13); quarter(x, 3, 4, 9, 14)
    return struct.pack('<8I', *(x[0:4] + x[12:16]))


def chacha20_xor(key, nonce12, data, counter=0):
    def rotl(v, n):
        return ((v << n) & 0xffffffff) | (v >> (32 - n))
    out = bytearray()
    for block in range(0, len(data), 64):
        x = list(struct.unpack('<4I', b'expand 32-byte k')) + list(struct.unpack('<8I', key)) + [counter + block // 64] + list(struct.unpack('<3I', nonce12))
        w = x[:]
        for _ in range(10):
            for a, b, c, d in ((0, 4, 8, 12), (1, 5, 9, 13), (2, 6, 10, 14), (3, 7, 11, 15), (0, 5, 10, 15), (1, 6, 11, 12), (2, 7, 8, 13), (3, 4, 9, 14)):
                w[a] = (w[a] + w[b]) & 0xffffffff; w[d] = rotl(w[d] ^ w[a], 16)
                w[c] = (w[c] + w[d]) & 0xffffffff; w[b] = rotl(w[b] ^ w[c], 12)
                w[a] = (w[a] + w[b]) & 0xffffffff; w[d] = rotl(w[d] ^ w[a], 8)
                w[c] = (w[c] + w[d]) & 0xffffffff; w[b] = rotl(w[b] ^ w[c], 7)
        stream = struct.pack('<16I', *((w[i] + x[i]) & 0xffffffff for i in range(16)))
        out += bytes(c ^ k for c, k in zip(data[block:block + 64], stream))
    return bytes(out)


def poly1305(key, message):
    r = int.from_bytes(key[:16], 'little') & 0x0ffffffc0ffffffc0ffffffc0fffffff
    s_ = int.from_bytes(key[16:], 'little')
    p, acc = (1 << 130) - 5, 0
    for i in range(0, len(message), 16):
        chunk = message[i:i + 16]
        acc = (acc + int.from_bytes(chunk + b'\x01', 'little')) * r % p
    return ((acc + s_) & ((1 << 128) - 1)).to_bytes(16, 'little')


def seal_rules(rules, signature, key, nonce=None):
    """Envelope v2 (formato de client/src/update/rules_envelope.hpp): T3R2 | nonce[24] | mac[16] | ciphertext."""
    return seal_bytes(struct.pack('>I', len(rules)) + rules + signature, key, nonce)


def seal_bytes(plain, key, nonce=None):
    nonce = nonce or os.urandom(24)
    # XChaCha20-Poly1305 (RFC 8439 + HChaCha20), sem dependências: o CMake do núcleo também usa isto para cifrar as regras embutidas.
    sub, n12 = hchacha20(key, nonce[:16]), b'\0' * 4 + nonce[16:]
    otk = chacha20_xor(sub, n12, bytes(32))
    cipher = chacha20_xor(sub, n12, plain, 1)
    pad = lambda b: b + bytes(-len(b) % 16)
    mac = poly1305(otk, pad(RULES_MAGIC) + pad(cipher) + struct.pack('<QQ', len(RULES_MAGIC), len(cipher)))
    return RULES_MAGIC + nonce + mac + cipher


def read_rules_key(path):
    try:
        text = Path(path).expanduser().read_text().strip()
    except OSError as error:
        raise SystemExit(f'chave das regras v2 ilegível ({path}): {error}')
    if not re.fullmatch(r'[0-9a-fA-F]{64}', text):
        raise SystemExit(f'{path}: esperado 64 dígitos hexadecimais (32 bytes)')
    return bytes.fromhex(text)


def ed25519_sign(key, data):
    # pkeyutl exige arquivo regular para Ed25519.
    with tempfile.TemporaryDirectory(prefix='tube360-sign-') as folder:
        input_file = Path(folder) / 'document'
        input_file.write_bytes(data)
        sig = run('openssl', 'pkeyutl', '-sign', '-rawin', '-inkey', str(key), '-in', str(input_file))
    if len(sig) != 64:
        raise RuntimeError('assinatura Ed25519 inesperada')
    return sig


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--key', type=Path, required=True, help='Caminho explícito da chave privada Ed25519')
    sub = p.add_subparsers(dest='command', required=True)
    gen = sub.add_parser('keygen')
    gen.add_argument('--header', type=Path)
    sign = sub.add_parser('sign')
    sign.add_argument('file', type=Path)
    sign.add_argument('--min-app', help='Versão mais antiga do app que deve aceitar estas regras (ex.: 0.4.0); obrigatória quando o arquivo traz chave nova')
    v2 = sub.add_parser('rules-v2', formatter_class=argparse.RawDescriptionHelpFormatter,
        help='Assina o rules.json e grava rules.v2.bin (assinatura Ed25519 + cifra XChaCha20-Poly1305)',
        description="""Assina o rules.json como o subcomando sign (mesma trava --min-app) e grava <saida>/rules.v2.bin: o par
rules.json + rules.json.sig cifrado com a chave simétrica das regras v2. Publique o arquivo em https://tube360.hypermind.space/rules/v2/rules.v2.bin.

A chave (32 bytes, 64 dígitos hexadecimais) é lida de --rules-key (padrão ~/.config/tube360/rules-v2.key); sem ela o comando recusa rodar.
Para criar a chave UMA vez (a mesma vai para o secret TUBE360_RULES_KEY_HEX do CI; trocá-la deixa de fora os apps já instalados):
  mkdir -p ~/.config/tube360 && umask 077 && python3 -c "import os; print(os.urandom(32).hex())" > ~/.config/tube360/rules-v2.key""")
    v2.add_argument('file', type=Path)
    v2.add_argument('--min-app', help='Igual a sign: versão mais antiga do app que deve aceitar estas regras')
    v2.add_argument('--rules-key', type=Path, default=RULES_KEY_DEFAULT, help='Arquivo com a chave hexadecimal (padrão %(default)s)')
    v2.add_argument('--output-dir', type=Path, required=True, help='Pasta onde gravar rules.v2.bin')
    manifest = sub.add_parser('manifest')
    manifest.add_argument('xex', type=Path)
    manifest.add_argument('--build', type=int, required=True)
    manifest.add_argument('--version', required=True)
    manifest.add_argument('--url', required=True)
    manifest.add_argument('--allow-test-url', action='store_true', help='Só bancada descartável HTTP na LAN')
    manifest.add_argument('--notes-en', required=True)
    manifest.add_argument('--notes-pt', required=True)
    manifest.add_argument('--output', type=Path, required=True)
    a = p.parse_args()
    os.umask(0o077)
    if a.command == 'keygen':
        a.key.parent.mkdir(parents=True, exist_ok=True, mode=0o700)
        fd = os.open(a.key, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
        try:
            with os.fdopen(fd, 'wb') as stream:
                stream.write(run('openssl', 'genpkey', '-algorithm', 'ED25519'))
        except BaseException:
            a.key.unlink(missing_ok=True)
            raise
        if a.header:
            public = run('openssl', 'pkey', '-in', str(a.key), '-pubout', '-outform', 'DER')
            if len(public) != 44 or public[:12].hex() != '302a300506032b6570032100':
                raise RuntimeError('chave pública Ed25519 inesperada')
            atomic(a.header, ('#pragma once\nnamespace updates {\ninline constexpr const char* publicKeyHex = "'
                              + public[12:].hex() + '";\n}\n').encode())
        print('Chave criada:', a.key)
        return
    if a.command == 'manifest':
        raw = a.xex.read_bytes()
        if not raw.startswith(b'XEX2') or not 4 <= len(raw) <= 64*1024*1024:
            p.error('esperado XEX2 com até 64 MiB')
        if not 1 <= a.build <= 2147483647 or not re.fullmatch(r'[0-9A-Za-z.+-]{1,40}', a.version):
            p.error('build/versão fora do schema do app')
        if not public_url(a.url) and not (a.allow_test_url and test_url(a.url)):
            p.error('URL fora do repositório público; HTTP local exige --allow-test-url')
        for note in (a.notes_en, a.notes_pt):
            if not 1 <= len(note.encode()) <= 1200 or any(ord(c) < 32 or ord(c) == 127 for c in note):
                p.error('notas devem ter 1–1200 bytes sem controles')
        data = (json.dumps(dict(schema=1, kind='tube360-app', build=a.build,
            version=a.version, url=a.url, size=len(raw), sha256=hashlib.sha256(raw).hexdigest(),
            notes=dict(en=a.notes_en, pt=a.notes_pt)), ensure_ascii=False, indent=2)+'\n').encode()
        target = a.output
    elif a.command == 'rules-v2':
        rules_key = read_rules_key(a.rules_key)
        data = a.file.read_bytes()
        refuse = rules_compat(data, a.min_app)
        if refuse:
            p.error(refuse)
        if not data or len(data) > 65536:
            p.error('documento fora do limite de 64 KiB')
        a.output_dir.mkdir(parents=True, exist_ok=True)
        target = a.output_dir / 'rules.v2.bin'
        atomic(target, seal_rules(data, (ed25519_sign(a.key, data).hex() + '\n').encode(), rules_key))
        print(target)
        return
    else:
        target, data = a.file, a.file.read_bytes()
        refuse = rules_compat(data, a.min_app)
        if refuse:
            p.error(refuse)
    if not data or len(data) > 65536:
        p.error('documento fora do limite de 64 KiB')
    sig = ed25519_sign(a.key, data)
    if a.command == 'manifest':
        atomic(target, data)
    output = Path(str(target)+'.sig')
    atomic(output, (sig.hex()+'\n').encode())
    print(output)


if __name__ == '__main__':
    main()
