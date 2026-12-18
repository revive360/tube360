#!/usr/bin/env bash
# Bancada P: pc (teste de lógica com o FFmpeg do PC já preparado) ou xbox (XEX). Xbox só sob a trava compartilhada, JOBS=2.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
target=${1:-pc}
[[ ${JOBS:-2} -le 2 ]] || { echo 'P: use JOBS <= 2'; exit 2; }
export JOBS=${JOBS:-2}
flags=()
case $target in
  xbox)
    bash "$root/tools/build-ffmpeg-x360.sh" xbox
    prefix="$root/.work/ffmpeg-xbox"
    flags+=(-DCMAKE_TOOLCHAIN_FILE="${XSDK_DIR:?}/cmake/xsdk.cmake" -DXSDK_TOOLCHAIN="${XSDK_TOOLCHAIN:?}") ;;
  pc) prefix=${FFMPEG_PREFIX:?aponte FFMPEG_PREFIX para um FFmpeg 7.1.5 com prepare-fastmc.py aplicado} ;;
  *) echo "uso: $0 [pc|xbox]" >&2; exit 2 ;;
esac
cmake -S "$root/bench/1080p60" -B "$root/bench/1080p60/build-$target" -DCMAKE_BUILD_TYPE=Release -DFFMPEG_PREFIX="$prefix" "${flags[@]}"
cmake --build "$root/bench/1080p60/build-$target" -j"$JOBS"
