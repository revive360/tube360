#!/usr/bin/env python3
"""Exercise the real GOD installer against unprivileged POSIX filesystems."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import stat
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
STAMP = '.tube360-god-installed.json'
SUFFIX = Path('Apps/Tube360GOD')


def payload(revision):
    data = {
        'default.xex': b'XEX2\0launcher-' + str(revision).encode() + b'\xff',
        'tube360.xex': b'XEX2\0app-' + str(revision).encode() + b'\xfe',
    }
    for family in ('inter', 'noto-sans-arabic'):
        for weight in (300, 400, 600, 700):
            data[f'{family}-{weight}.ttf'] = f'{family}-{weight}-v{revision}\0'.encode()
    # More than two copy-buffer lengths: a truncated tail must not pass.
    data['inter-300.ttf'] += bytes(range(256)) * 257
    data['docs/PRIVACY.md'] = f'known nested privacy bytes {revision}\n'.encode()
    data['settings.example.txt'] = f'example only {revision}\n'.encode()
    if revision == 2:
        data['licenses/new-notice.txt'] = b'new late-published notice\0\xff'
    return data


def source(directory, revision=1):
    expected = payload(revision)
    directory.mkdir()
    for name, contents in expected.items():
        path = directory / 'payload' / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(contents)
    # hashlib is independent of the installer's updates::fileHash implementation.
    manifest = json.dumps(dict(schema=1, version=f'0.3.3-fixture.{revision}',
        source_commit=str(revision) * 40,
        files=[dict(path=name, size=len(contents), sha256=hashlib.sha256(contents).hexdigest())
               for name, contents in expected.items()]), separators=(',', ':')).encode()
    (directory / 'god-payload.json').write_bytes(manifest)
    seal(directory)
    return expected, manifest, hashlib.sha256(manifest).hexdigest()


def seal(directory):
    for path in directory.rglob('*'):
        path.chmod(0o555 if path.is_dir() else 0o444)
    directory.chmod(0o555)


def snapshot(directory):
    return {str(path.relative_to(directory)): (stat.S_IMODE(path.stat().st_mode),
        path.stat().st_mtime_ns, None if path.is_dir() else path.read_bytes()) for path in directory.rglob('*')}


def exercise(binary, base):
    assert os.geteuid() != 0, 'permission failures must run unprivileged'
    checks = 0

    def invoke(src, digest, roots, fault='none', fault_path=''):
        before = snapshot(src)
        result = subprocess.run([str(binary), str(src), digest, fault, fault_path,
            *(str(path) for path in roots)], capture_output=True, text=True)
        assert snapshot(src) == before, 'installer wrote or changed the read-only GOD source'
        if fault == 'crash-publish':
            assert result.returncode == 86, (result.returncode, result.stdout, result.stderr)
            return
        assert result.returncode == 0, (result.returncode, result.stdout, result.stderr)
        data = json.loads(result.stdout)
        if fault != 'none':
            assert data['fault_triggered'], (fault, 'injection did not reach its real operation boundary', data)
        return data

    def device(case, name):
        path = case / name
        path.mkdir()
        return path

    def installed(result, root, expected, manifest):
        directory = root / SUFFIX
        assert result['ok'] and result['directory'].rstrip('/') == str(directory), result
        assert result['executable'] == str(directory / 'default.xex'), result
        for name, contents in expected.items():
            assert (directory / name).read_bytes() == contents, ('bundled byte mismatch', name)
        assert (directory / STAMP).read_bytes() == manifest
        return directory

    def failed(result, directory, prior=None, old_stamp=None):
        assert not result['ok'] and not result['executable'], result
        if prior:
            for name, contents in prior.items():
                assert (directory / name).read_bytes() == contents, ('prior owned file destroyed', name, result)
            assert (directory / STAMP).read_bytes() == old_stamp, ('prior stamp replaced', result)
        else:
            assert not (directory / STAMP).is_file(), ('partial installation stamped', result)
            assert not (directory / 'default.xex').exists() and not (directory / 'tube360.xex').exists(), result

    def case(name):
        nonlocal checks
        checks += 1
        path = base / name
        path.mkdir()
        return path

    c = case('fresh-hdd')
    src = c / 'source'; known, manifest, digest = source(src)
    hdd, usb = device(c, 'Hdd'), device(c, 'Usb0')
    result = invoke(src, digest, [hdd, usb])
    destination = installed(result, hdd, known, manifest)
    assert not result['reused'] and not (usb / SUFFIX).exists()
    # Same verified disc stamp must preserve both executables installed by updates.
    updated = {'default.xex': b'XEX2new-native-launcher', 'tube360.xex': b'XEX2new-native-app'}
    for name, contents in updated.items():
        (destination / name).write_bytes(contents)
    user = {'settings.txt': b'lang=en\nsafe_margin_sd_steps=7\n',
        'youtube-account.json': b'account sentinel\0', 'local-library.json': b'history sentinel',
        'tube360.next.xex': b'pending update sentinel', 'private/unknown.bin': b'user extension\xff'}
    for name, contents in user.items():
        path = destination / name; path.parent.mkdir(exist_ok=True); path.write_bytes(contents)
    result = invoke(src, digest, [hdd, usb])
    assert result['ok'], result
    for name, contents in {**known, **updated, **user}.items():
        assert (destination / name).read_bytes() == contents, ('reuse overwrite', name)
    assert result['reused'] and not any(e['phase'] in ('stage', 'publish') for e in result['events']), result
    # Repair immutable assets, retaining newer runtime executables and user state.
    (destination / 'inter-400.ttf').unlink()
    (destination / 'docs/PRIVACY.md').write_bytes(b'broken immutable asset')
    result = invoke(src, digest, [hdd, usb])
    assert result['ok'], result
    for name, contents in {**known, **updated, **user}.items():
        assert (destination / name).read_bytes() == contents, ('repair overwrite or missing asset', name)
    newer = c / 'source-v2'; new_bytes, new_manifest, new_digest = source(newer, 2)
    installed(invoke(newer, new_digest, [hdd, usb]), hdd, new_bytes, new_manifest)
    for name, contents in user.items():
        assert (destination / name).read_bytes() == contents, ('new disc erased user data', name)
    print('PASS GOD: bundled bytes, read-only source, reuse/repair, updated runtime and upgrade user data', flush=True)

    c = case('usb-fallback')
    src = c / 'source'; known, manifest, digest = source(src)
    hdd, usb = device(c, 'Hdd'), device(c, 'Usb0'); hdd.chmod(0o555)
    installed(invoke(src, digest, [hdd, usb]), usb, known, manifest)
    hdd.chmod(0o755)
    # Moving the GOD to another device must not silently create a fresh HDD profile.
    result = invoke(src, digest, [hdd, usb])
    assert result['ok'] and result['reused'] and result['directory'].rstrip('/') == str(usb / SUFFIX), result
    assert not (hdd / SUFFIX).exists()
    state = {'settings.txt': b'USB settings sentinel', 'local-library.json': b'USB history sentinel'}
    for name, contents in state.items():
        (usb / SUFFIX / name).write_bytes(contents)
    newer = c / 'source-v2'; new_bytes, new_manifest, new_digest = source(newer, 2)
    installed(invoke(newer, new_digest, [hdd, usb]), usb, new_bytes, new_manifest)
    assert not (hdd / SUFFIX).exists(), 'new GOD abandoned the USB profile for an empty HDD'
    for name, contents in state.items():
        assert (usb / SUFFIX / name).read_bytes() == contents, ('new GOD lost USB user state', name)
    # Valid cached payload is insufficient when the selected app directory can
    # no longer save settings/history. Do not bypass it with an empty HDD profile.
    usb_install = usb / SUFFIX
    before_readonly = snapshot(usb_install)
    usb_install.chmod(0o555)
    result = invoke(newer, new_digest, [hdd, usb])
    assert not result['ok'] and not result['executable'] and result['error'] == 'install_readonly', result
    assert snapshot(usb_install) == before_readonly and not (hdd / SUFFIX).exists(), 'read-only reuse damaged data or silently changed profile'
    usb_install.chmod(0o755)
    print('PASS GOD: USB profile survives new HDD/bundle; read-only installed profile fails closed', flush=True)

    for defect in ('corrupt', 'missing', 'manifest'):
        c = case(defect)
        old = c / 'old'; prior, old_stamp, old_hash = source(old)
        root = device(c, 'Hdd'); directory = installed(invoke(old, old_hash, [root]), root, prior, old_stamp)
        src = c / 'source'; _, _, digest = source(src, 2)
        path = src / ('god-payload.json' if defect == 'manifest' else 'payload/inter-400.ttf')
        if defect == 'missing':
            path.parent.chmod(0o755); path.unlink(); path.parent.chmod(0o555)
        else:
            path.chmod(0o644)
            data = path.read_bytes()
            path.write_bytes(data + b'\n' if defect == 'manifest' else bytes([data[0] ^ 1]) + data[1:])
            path.chmod(0o444)
        failed(invoke(src, digest, [root]), directory, prior, old_stamp)
        print('PASS GOD: rejected', defect, 'disc without changing prior install', flush=True)

    for fault, fault_path in (('copy-denied', 'tube360.xex'),
                              ('cancel-stage', 'tube360.xex'),
                              ('cancel-publish', 'tube360.xex'),
                              ('publish-directory', 'licenses/new-notice.txt')):
        c = case(fault)
        old = c / 'old'; prior, old_stamp, old_hash = source(old)
        root = device(c, 'Hdd'); directory = installed(invoke(old, old_hash, [root]), root, prior, old_stamp)
        src = c / 'source'; _, _, digest = source(src, 2)
        result = invoke(src, digest, [root], fault, fault_path)
        if fault in ('cancel-publish', 'publish-directory'):
            assert result['launcher_at_fault_hex'] == payload(2)['default.xex'].hex(), ('fault did not occur after a real core replacement', result)
        failed(result, directory, prior, old_stamp)
        if fault == 'publish-directory':
            assert (directory / fault_path / 'user-sentinel').read_bytes() == b'user data introduced at publish boundary'
        print('PASS GOD:', fault, 'returns no executable and preserves prior install', flush=True)

    c = case('stamp-failure')
    src = c / 'source'; _, _, digest = source(src)
    root = device(c, 'Hdd')
    result = invoke(src, digest, [root], 'stamp-directory')
    failed(result, root / SUFFIX)
    assert (root / SUFFIX / STAMP / 'user-sentinel').exists()
    print('PASS GOD: final stamp publication failure rolls back fresh core', flush=True)

    c = case('process-death')
    old = c / 'old'; prior, old_stamp, old_hash = source(old)
    root = device(c, 'Hdd'); directory = installed(invoke(old, old_hash, [root]), root, prior, old_stamp)
    src = c / 'source'; new_bytes, _, digest = source(src, 2)
    invoke(src, digest, [root], 'crash-publish', 'tube360.xex')
    assert (directory / 'default.xex').read_bytes() == new_bytes['default.xex'], 'crash did not follow a real publication'
    assert (directory / 'tube360.xex').read_bytes() == prior['tube360.xex']
    assert (directory / STAMP).read_bytes() == old_stamp, 'process death committed a partial install'
    # Cancel the new attempt after recovery, so a successful overwrite cannot
    # conceal a missing restoration of the previous core and stamp.
    failed(invoke(src, digest, [root], 'cancel-stage', 'default.xex'), directory, prior, old_stamp)
    print('PASS GOD: actual process death is recovered before another staging attempt', flush=True)

    for corrupt in (False, True):
        c = case('cross-version-' + ('bad-journal' if corrupt else 'pending'))
        old = c / 'old'; prior, old_stamp, old_hash = source(old, 0)
        usb = device(c, 'Usb0'); directory = installed(invoke(old, old_hash, [usb]), usb, prior, old_stamp)
        state = {'settings.txt': b'pending USB settings', 'local-library.json': b'pending USB history',
            'youtube-account.json': b'pending USB account', 'private/unknown.bin': b'pending user extension'}
        for name, contents in state.items():
            path = directory / name; path.parent.mkdir(exist_ok=True); path.write_bytes(contents)
        interrupted = c / 'v1'; _, _, v1_hash = source(interrupted, 1)
        invoke(interrupted, v1_hash, [usb], 'crash-publish', 'tube360.xex')
        if corrupt:
            journal = directory / '.tube360-god-transaction.json'
            data = json.loads(journal.read_text())
            data['manifest'] += '\n'  # Valid JSON/manifest, inconsistent pinned target SHA.
            journal.write_text(json.dumps(data))
        prior_state = snapshot(directory)
        newer = c / 'v2'; new_bytes, new_manifest, v2_hash = source(newer, 2)
        hdd = device(c, 'new-Hdd')
        result = invoke(newer, v2_hash, [hdd, usb])
        assert not (hdd / SUFFIX).exists(), 'pending USB transaction silently created a new HDD profile'
        if corrupt:
            assert not result['ok'] and not result['executable'], ('malformed pending journal must fail closed', result)
            assert snapshot(directory) == prior_state, 'bad journal damaged prior core or user state'
        else:
            installed(result, usb, new_bytes, new_manifest)
        for name, contents in state.items():
            assert (directory / name).read_bytes() == contents, ('cross-version recovery lost USB user data', name)
        print('PASS GOD: cross-version USB', 'corrupt journal fails closed' if corrupt else 'pending transaction recovers and installs new GOD', flush=True)
    print(f'{checks} POSIX GOD scenarios passed; native launch/GPU behavior is not simulated.', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=ROOT / 'client/build')
    parser.add_argument('--header-root', type=Path, default=ROOT / 'client/src', help='disposable header copy for a focused mutation')
    parser.add_argument('--exercise', nargs=2, metavar=('BINARY', 'DIRECTORY'), help=argparse.SUPPRESS)
    args = parser.parse_args()
    if args.exercise:
        exercise(*(Path(value).resolve() for value in args.exercise))
        return
    libraries = []
    for name in ('libtube360-update-core.a', 'libmbedcrypto.a'):
        paths = list(args.build.resolve().rglob(name))
        assert len(paths) == 1, (name, paths)
        libraries.append(str(paths[0]))
    with tempfile.TemporaryDirectory(prefix='tube360-god-posix-') as temporary:
        base = Path(temporary); base.chmod(0o755)
        binary = base / 'installer'
        subprocess.run(['c++', '-std=c++20', '-O2', '-Wall', '-Wextra',
            '-I' + str(args.header_root.resolve()), '-I' + str(ROOT / 'client/src'),
            '-I' + str(ROOT / 'client/third_party'), str(ROOT / 'tests/god/install.cpp'),
            '-Wl,--start-group', *libraries, '-Wl,--end-group', '-o', str(binary)], check=True)
        fixtures = base / 'fixtures'; fixtures.mkdir(); fixtures.chmod(0o777)

        def unprivileged():
            if os.geteuid() == 0:
                os.setgroups([]); os.setgid(65534); os.setuid(65534)

        try:
            subprocess.run([sys.executable, str(Path(__file__).resolve()), '--exercise', str(binary), str(fixtures)],
                check=True, preexec_fn=unprivileged)
        finally:
            # Harness cleanup is outside installer observations; sealed sources remain
            # immutable throughout each call, including in root-run CI containers.
            for path in fixtures.rglob('*'):
                path.chmod(0o700 if path.is_dir() else 0o600)


if __name__ == '__main__':
    main()
