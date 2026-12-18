#!/usr/bin/env python3
"""Testa o worker real contra HTTP local, sem chave de produção, conta, YouTube ou console."""
import argparse
from functools import partial
from http.server import ThreadingHTTPServer
import importlib.util
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile
import threading

ROOT = Path(__file__).resolve().parents[2]


def load(name, file):
    spec = importlib.util.spec_from_file_location(name, file)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def run(*args, **kwargs):
    subprocess.run([str(x) for x in args], check=True, **kwargs)


def compile_probe(build, folder, header, name='service-probe', ui=True):
    link = shlex.split((build / 'CMakeFiles/tube360.dir/link.txt').read_text())
    libs = [x if x.startswith(('/', '-')) else str(build / x)
            for x in link if x.endswith('.a') or '.so' in x or x.startswith('-l')]
    flags = (build / 'CMakeFiles/tube360-update.dir/flags.make').read_text()
    definitions = shlex.split(flags.split('CXX_DEFINES = ', 1)[1].splitlines()[0])
    includes = shlex.split(flags.split('CXX_INCLUDES = ', 1)[1].splitlines()[0])
    includes += ['-I' + str(ROOT / 'client/third_party/monocypher'),
                 '-I' + str(next((ROOT / '.work/src').glob('curl-xenon-*/include')))]
    objects = []
    for name in ('common', 'app', 'service'):
        output = folder / (name + '.o')
        run(link[0], '-std=c++20', '-O2', *definitions, '-DTUBE360_UPDATE_TEST_CONFIG="' + str(header) + '"',
            *includes, '-c', ROOT / f'client/src/update/{name}.cpp', '-o', output)
        objects.append(output)
    binary = folder / name
    run(link[0], '-std=c++20', '-O2', *definitions, *includes, '-DTUBE360_UPDATE_TEST_CONFIG="' + str(header) + '"',
        ROOT / 'tests/update/service.cpp', *objects, *libs, '-o', binary)
    # O renderer e os objetos de produção permanecem intactos; só este binário usa a chave descartável.
    if ui:
        run(link[0], build / 'CMakeFiles/tube360-main.dir/src/main.cpp.o', *objects, *libs,
            '-o', folder / 'tube360-ui')
    return binary


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--build', type=Path, default=ROOT / 'client/build')
    p.add_argument('--output', type=Path, default=ROOT / '.work/update-service')
    a = p.parse_args()
    folder = a.output.resolve()
    folder.mkdir(parents=True, exist_ok=True)
    key = folder / 'test-key.pem'
    sign = [sys.executable, str(ROOT / 'tools/sign-updates.py'), '--key', str(key)]
    if not key.exists():
        run(*sign, 'keygen')
    public = subprocess.check_output(['openssl', 'pkey', '-in', str(key), '-pubout', '-outform', 'DER'])[-32:].hex()
    kit = load('console_kit', ROOT / 'tests/update/console-kit.py')
    server = ThreadingHTTPServer(('127.0.0.1', 0), partial(kit.Handler, root=folder, delay=0.03))
    server.daemon_threads = True
    base = f'http://127.0.0.1:{server.server_port}/'
    header = folder / 'test-config.hpp'
    header.write_text('#define TUBE360_UPDATE_TEST_KEY "' + public + '"\n#define TUBE360_UPDATE_TEST_BASE "' + base + '"\n')
    binary = compile_probe(a.build.resolve(), folder, header)
    # Segunda sonda: build com a chave das regras v2 (descartável), para o pacote cifrado servido em /rules/v2/.
    rules_key = os.urandom(32).hex()
    (folder / 'rules-v2.key').write_text(rules_key + '\n')
    keyed_folder = folder / 'keyed'
    keyed_folder.mkdir(exist_ok=True)
    keyed_header = keyed_folder / 'test-config.hpp'
    keyed_header.write_text(header.read_text() + '#define TUBE360_UPDATE_TEST_RULES_KEY "' + rules_key + '"\n')
    keyed_binary = compile_probe(a.build.resolve(), keyed_folder, keyed_header, ui=False)
    defaults = json.loads((ROOT / 'client/src/yt/rules-default.json').read_text())
    defaults['version'] = 5
    (folder / 'rules5.json').write_text(json.dumps(defaults, ensure_ascii=False, indent=2) + '\n')
    run(*sign, 'rules-v2', folder / 'rules5.json', '--min-app', '0.4.3', '--rules-key', folder / 'rules-v2.key', '--output-dir', folder / 'v2out')
    (folder / 'v2out/rules.v2.bin').replace(folder / 'rules.v2.bin')
    payload = folder / 'good.xex'
    payload.write_bytes(b'XEX2' + b'candidate' * (250*1024))
    run(*sign, 'manifest', payload, '--build', 6000, '--version', '0.3.2-test', '--url', base + 'good.xex',
        '--allow-test-url', '--notes-en', 'HTTP fixture.', '--notes-pt', 'Bancada HTTP.', '--output', folder / 'good.json')
    (folder / 'requests.log').unlink(missing_ok=True)
    thread = threading.Thread(target=server.serve_forever)
    thread.start()
    try:
        with tempfile.TemporaryDirectory(prefix='scenarios-', dir=folder) as run_folder:
            for scenario, mode in [('good', 'auto'), ('good', 'download'), ('good', 'cancel'), ('bad-hash', 'error'), ('bad-range', 'error'), ('redirect-out', 'error'),
                                   ('bad-signature', 'reject'), ('good', 'legacy'), ('good', 'corrupt')]:
                (folder / 'scenario.txt').write_text(scenario)
                target = Path(run_folder) / (scenario + '-' + mode)
                target.mkdir()
                if mode != 'legacy':
                    (target / 'tube360.xex').write_bytes(b'XEX2original')
                if mode == 'auto':
                    (target / 'update-auto.txt').write_text('on\n')
                if mode == 'corrupt':
                    (target / 'update-app-state.json').write_text('broken journal')
                run(binary, target, mode, timeout=20)
                print('PASS HTTP service:', scenario, mode, flush=True)
            # Sem chave o app nunca pede /rules/v2/; com a chave, o pacote cifrado e assinado é aceito.
            requests = (folder / 'requests.log').read_text()
            assert '/rules/v2/' not in requests, requests
            (folder / 'scenario.txt').write_text('bad-signature')
            target = Path(run_folder) / 'nokey'
            target.mkdir()
            (target / 'tube360.xex').write_bytes(b'XEX2original')
            run(binary, target, 'nokey', timeout=20)
            assert '/rules/v2/' not in (folder / 'requests.log').read_text()
            print('PASS no key: remote rules disabled, v2 never requested', flush=True)
            (folder / 'scenario.txt').write_text('bad-signature')
            target = Path(run_folder) / 'keyed'
            target.mkdir()
            (target / 'tube360.xex').write_bytes(b'XEX2original')
            run(keyed_binary, target, 'rules', timeout=20)
            assert '/rules/v2/rules.v2.bin' in (folder / 'requests.log').read_text()
            print('PASS keyed build: sealed rules fetched from /rules/v2/ and activated', flush=True)
        # A build pública continua sem a chave e sem a origem HTTP compiladas na bancada.
        production = (a.build / 'tube360').read_bytes()
        assert public.encode() not in production
        assert b'TUBE360-DISPOSABLE-UPDATE-TEST' not in production
        assert base.encode() not in production
        assert b'update-auto.txt' not in production and b'TEST auto-download requested' not in production
        print('PASS production trust and file-trigger isolation; 9 worker HTTP scenarios', flush=True)
    finally:
        server.shutdown()
        server.server_close()
        thread.join()
    # Fixture visual assinada com a mesma chave descartável. HTTP será servido por um processo separado no QA.
    run(sys.executable, ROOT / 'tests/update/ui-fixture.py', folder / 'ui', '--key', key,
        '--build', 6000, '--version', '0.3.2-f26-candidate')
    print('Visual binary:', folder / 'tube360-ui')
    print('Visual origin:', base)


if __name__ == '__main__':
    main()
