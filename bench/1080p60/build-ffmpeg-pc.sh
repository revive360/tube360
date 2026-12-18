#!/usr/bin/env bash
# FFmpeg 7.1.5 do PC (C escalar, sem asm) com o patch de MC rápido, para o perfil, o PSNR, o teste de deriva e a bancada em modo PC.
# Uso: build-ffmpeg-pc.sh [pasta-de-saida]   (padrão: .work/ffmpeg-pc-fastmc; resultado em <saida>/inst)
# Árvore fonte NOVA extraída da tarball (nunca hardlink nem edição da árvore compartilhada). Regra de memória do CONTRATO:
# rode com `systemd-run --user --scope -p MemoryMax=3G nice -n 19 ionice -c3` e só com 5 GB livres (free -g).
# NOPATCH=1 monta a árvore sem prepare-fastmc.py (controle byte a byte).
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:-$root/.work/ffmpeg-pc-fastmc}
tar_xz=${FFMPEG_TARBALL:-$root/.work/src/ffmpeg-7.1.5.tar.xz}
digest=de668509caf9e35e3cd162473441fdb29538c6d96ed080292b3cf9e6fc5d558f
[[ -f $tar_xz ]] || { echo "falta $tar_xz (ffmpeg-7.1.5.tar.xz, sha256 $digest)"; exit 2; }
echo "$digest  $tar_xz" | sha256sum -c -
mkdir -p "$out"
# .work pode ser link para a pasta compartilhada de outras frentes: só apaga dentro desta worktree.
case "$(realpath "$out")/" in "$(realpath "$root")"/*) ;; *) echo "recuso: $out resolve para fora de $root; passe uma pasta de saída própria dentro da worktree"; exit 2 ;; esac
mkdir -p "$out/build"
rm -rf -- "$out/src"; mkdir -p "$out/src"
tar -C "$out/src" --strip-components=1 -xf "$tar_xz"
[[ -n ${NOPATCH:-} ]] || python3 "$root/tools/ffmpeg-x360/prepare-fastmc.py" "$out/src"
cd "$out/build"
[[ -f config.mak ]] || "$out/src/configure" --prefix="$out/inst" --disable-everything --disable-autodetect --disable-asm \
    --disable-programs --disable-doc --disable-debug --disable-avdevice --disable-avfilter --disable-swscale --disable-postproc \
    --disable-network --enable-static --disable-shared --enable-pthreads --enable-decoder=h264 --enable-parser=h264 \
    --enable-demuxer=mov --enable-protocol=file --extra-cflags='-O3 -fno-tree-vectorize -fno-omit-frame-pointer'
make -j1 install
