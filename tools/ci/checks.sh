#!/usr/bin/env bash
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/../.." && pwd)
cd "$root"
python3 -m unittest discover -s tests/ci -v
# Contratos locais; os testes de integração de rede ficam fora deste conjunto.
cmake --build client/build -j2 --target search-test display-layout-test arabic-text-test reddit-contract-test cast-protocol-test aurora-art-test home-feed-test dearrow-test
client/build/search-test client/src/yt/bench/search/fixtures
client/build/display-layout-test client/src/yt
cmake --build client/build -j2 --target aspect-test
client/build/aspect-test
for test in arabic-text-test reddit-contract-test cast-protocol-test aurora-art-test; do
    "client/build/$test"
done
client/build/home-feed-test client/build
client/build/dearrow-test
python3 tests/aurora-art/package-test.py
JOBS=2 tools/build-standalone.sh pc
