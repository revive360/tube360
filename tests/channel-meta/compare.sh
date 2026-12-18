#!/bin/bash
# Compara a saída do parse da base (core ed1cc27, extraído em <base>/yt) com a do core atual em todos os .json de resposta do repo.
# Uso: compare.sh <pasta com yt/ da base> <pasta de trabalho> ; lista as diferenças por arquivo (esperadas: só página de canal e Shorts do canal).
set -e
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; BASE="$1"; W="$2"; mkdir -p "$W"
LIB="$ROOT/.work/channel-meta-build/yt/libtube360-yt.a"
LINK=$(grep -h "tube360-yt\|\.a" "$ROOT/.work/channel-meta-build/CMakeFiles/channel-meta-test.dir/link.txt" | sed 's/.*-o channel-meta-test//')
INC="-std=c++20 -O1 -DPICOJSON_USE_LOCALE=0 -I$ROOT/client/third_party"
(cd "$ROOT/.work/channel-meta-build" && c++ $INC -I"$BASE" -I"$ROOT/client/src" -c "$ROOT/tests/channel-meta/dump.cpp" -o "$W/dump-base.o" && c++ "$W/dump-base.o" -o "$W/dump-base" $LINK)
(cd "$ROOT/.work/channel-meta-build" && c++ $INC -I"$ROOT/client/src" -c "$ROOT/tests/channel-meta/dump.cpp" -o "$W/dump-new.o" && c++ "$W/dump-new.o" -o "$W/dump-new" $LINK)
FILES=$(grep -rl --include=*.json -E 'Renderer|ViewModel' "$ROOT/client/src/yt" "$ROOT/tests" "$ROOT/bench" 2>/dev/null | grep -v "/build" | sort)
n=0; d=0
for f in $FILES; do
  n=$((n+1)); "$W/dump-base" "$f" > "$W/a.txt" 2>&1 || true; "$W/dump-new" "$f" > "$W/b.txt" 2>&1 || true
  if ! cmp -s "$W/a.txt" "$W/b.txt"; then d=$((d+1)); echo "DIFF ${f#$ROOT/}"; fi
done
echo "arquivos=$n diferentes=$d"
