#!/usr/bin/env python3
"""Check native GOD drive configuration through the real SDK path resolver.

The console rejected raw device roots after POSIX normalization removed their
closing slash. SDK hardware results (milestone54) and the failing GOD log are
independent anchors: a device root must retain its closing backslash. The POSIX
installer fixtures use /tmp directories and cannot observe this boundary.
"""
import argparse
import os
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk', type=Path, default=Path(os.environ.get(
        'XSDK_DIR', ROOT / '.work/native-display/xsdk')))
    parser.add_argument('--source', type=Path, default=ROOT / 'client/src/god_x360.cpp',
                        help='native source, or a disposable pre-fix copy')
    args = parser.parse_args()
    sdk = args.sdk.resolve()
    # Compile the initializer actually assigned by the native entry point; a
    # separate test-owned list of aliases would miss a configuration regression.
    initializers = re.findall(r'options\.deviceRoots\s*=\s*(\{[^;]+\});', args.source.read_text())
    assert len(initializers) == 1, 'expected one native installer device-root assignment'
    source = (sdk / 'src/path.c').read_text()
    # Only the unchanged resolver is needed. Later functions have target32 ABI
    # assertions and kernel I/O; excluding those avoids faking native file I/O.
    boundary = '\nvoid xsdk_path_attributes('
    assert source.count(boundary) == 1, 'SDK resolver boundary changed'
    resolver = source.split(boundary)[0]
    driver = r'''
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <string>
#include <vector>
extern "C" int xsdk_path_resolve(int,const char*,char*);
extern "C" int xsdk_file_directory_path(int,char*) { return EBADF; }
int main() {
    const std::vector<std::string> roots = NATIVE_ROOTS;
    const char* expected[] = {
        "\\Device\\Harddisk0\\Partition1\\", "\\Device\\Mass0\\",
        "\\Device\\Mass1\\", "\\Device\\Mass2\\"
    };
    for (size_t i = 0; i < roots.size() && i < 4; ++i) {
        char actual[260]{};
        if (xsdk_path_resolve(AT_FDCWD, roots[i].c_str(), actual)) return 2;
        if (std::strcmp(actual, expected[i])) {
            std::fprintf(stderr, "native root loses kernel root semantics: %s -> [%s], expected [%s]\n",
                         roots[i].c_str(), actual, expected[i]);
            return 1;
        }
        // The selected root must also address the installer destination rather
        // than the read-only GOD game: drive. Expected bytes are literal paths.
        const std::string app = roots[i] + "Apps/Tube360GOD/default.xex";
        if (xsdk_path_resolve(AT_FDCWD, app.c_str(), actual)) return 2;
        if (std::string(actual) != std::string(expected[i]) + "Apps\\Tube360GOD\\default.xex") {
            std::fprintf(stderr, "native install path changed devices: %s -> [%s]\n", app.c_str(), actual);
            return 1;
        }
    }
    if (roots.size() != 4) return 3;
    std::puts("PASS GOD native roots: HDD and USB0-2 retain kernel root slash and writable install paths");
}
'''.replace('NATIVE_ROOTS', initializers[0])
    with tempfile.TemporaryDirectory(prefix='tube360-god-native-roots-') as temporary:
        base = Path(temporary)
        (base / 'resolver.c').write_text(resolver)
        (base / 'driver.cpp').write_text(driver)
        includes = ['-I' + str(sdk / 'include'), '-I' + str(sdk / 'src')]
        subprocess.run(['cc', '-std=gnu11', '-Wall', '-Wextra', '-Werror', *includes,
                        '-c', str(base / 'resolver.c'), '-o', str(base / 'resolver.o')], check=True)
        subprocess.run(['c++', '-std=c++17', '-Wall', '-Wextra', '-Werror',
                        str(base / 'driver.cpp'), str(base / 'resolver.o'), '-pthread',
                        '-o', str(base / 'native-roots')], check=True)
        subprocess.run([str(base / 'native-roots')], check=True)
    print('Resolver/configuration only; native writable media and launch still require console validation.')


if __name__ == '__main__':
    main()
