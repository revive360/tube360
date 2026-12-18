#!/usr/bin/env bash
# B1 + D6 (revisões da frente P): tools/build-ffmpeg-x360.sh xbox preparado 3 vezes seguidas passa, e NADA fora da árvore do
# script é apagado quando .work/src é um link para uma pasta compartilhada (como em r044-abertura/backlog/canal).
# Roda numa raiz FALSA temporária (cópia de tools/, tarball copiada, .work/src -> "compartilhada" falsa com sentinelas); não toca
# em .work da worktree, nem em árvore compartilhada real, nem no build do Xbox (só extrai e aplica os patches): sem trava.
set -euo pipefail
here=$(cd "$(dirname "$0")/../.." && pwd)
tarball=${FFMPEG_TARBALL:-$here/.work/src/ffmpeg-7.1.5.tar.xz}
[[ -f $tarball ]] || tarball=$HOME/Documentos/VS/tube360/.work/src/ffmpeg-7.1.5.tar.xz
[[ -f $tarball ]] || { echo "falta ffmpeg-7.1.5.tar.xz (FFMPEG_TARBALL=...)"; exit 2; }
tmp=$(mktemp -d "${TMPDIR:-/tmp}/ffprep.XXXXXX"); trap 'rm -rf -- "$tmp"' EXIT
[[ $(realpath "$tmp") != $(realpath "$here")/* ]] || { echo "temporária dentro da worktree: use TMPDIR fora dela"; exit 2; }
root=$tmp/root; shared=$tmp/shared
mkdir -p "$root/.work" "$shared"; cp -r "${TOOLS_SRC:-$here/tools}" "$root/tools"; cp --reflink=never "$tarball" "$shared/"
ln -s "$shared" "$root/.work/src"                       # a mesma armadilha das outras worktrees
mkdir -p "$shared/ffmpeg-7.1.5-xbox/libavcodec"          # árvore "de outra frente" que NÃO pode sumir
echo outra-frente > "$shared/SENTINELA-RAIZ"; echo outra-frente > "$shared/ffmpeg-7.1.5-xbox/SENTINELA-ARVORE"
[[ -n ${SKIP_STATIC:-} || -z $(grep -n 'rm -rf[^#]*\$src\|rm -r[^#]*"\$work"' "${TOOLS_SRC:-$here/tools}/build-ffmpeg-x360.sh" || true) ]] || { echo "FAIL o script apaga \$src/\$work"; exit 1; }
. "${TUBE360_BUILD_ENV:-$HOME/.config/tube360/build.env}" 2>/dev/null || true
export XSDK_DIR=${XSDK_DIR:-/nonexistent} XSDK_TOOLCHAIN=${XSDK_TOOLCHAIN:-/nonexistent}
for run in 1 2 3; do
    TUBE360_PREPARE_ONLY=1 bash "$root/tools/build-ffmpeg-x360.sh" xbox > /dev/null 2> "$tmp/err-$run" \
        && echo "PASS preparo $run" || { echo "FAIL preparo $run: $(tail -1 "$tmp/err-$run")"; exit 1; }
    [[ -f $shared/SENTINELA-RAIZ && -f $shared/ffmpeg-7.1.5-xbox/SENTINELA-ARVORE ]] \
        && echo "PASS sentinelas intactas apos $run" || { echo "FAIL o preparo $run apagou arquivo da pasta compartilhada falsa"; exit 1; }
done
[[ $(realpath "$shared/ffmpeg-7.1.5-xbox/libavcodec/h264-fastmc.c") == "$(realpath "$shared")"/* ]] && echo "PASS arvore final tem h264-fastmc.c"
grep -c "h->droppable" "$shared/ffmpeg-7.1.5-xbox/libavcodec/h264_mb_template.c" | grep -qx 2 && echo "PASS patch aplicado uma vez (2 chamadas com h->droppable)"
