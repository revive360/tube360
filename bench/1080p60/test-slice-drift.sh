#!/usr/bin/env bash
# B2: caso do revisor. x264 CBR com NAL filler (nal_ref_idc=0) DEPOIS das fatias P, 2 fatias por quadro, sem B.
# Uso: test-slice-drift.sh <inst do FFmpeg de PC> <clipe 1080p60.mp4> <pasta temporária>
set -euo pipefail
inst=$1; clip=$2; tmp=$3; mkdir -p "$tmp"
here=$(cd "$(dirname "$0")" && pwd)
ffmpeg -v error -y -ss 2 -i "$clip" -t 2.5 -vf scale=640:360 -an -c:v libx264 -threads 1 -b:v 8M -maxrate 8M -bufsize 1M \
    -x264-params "bframes=0:slices=2:nal-hrd=cbr:filler=1" "$tmp/filler-p.mp4"
gcc -O2 -no-pie -I "$inst/include" "$here/drift.c" -o "$tmp/drift" "$inst/lib/libavformat.a" "$inst/lib/libavcodec.a" "$inst/lib/libavutil.a" -lpthread -lm
rc=0
for cfg in "frame 6" "slice 1" "slice 2" "slice 4" "slice 6"; do "$tmp/drift" "$tmp/filler-p.mp4" $cfg 48 || rc=1; done
"$tmp/drift" "$tmp/filler-p.mp4" slice 6 0 || rc=1
exit $rc
