#!/usr/bin/env python3
"""Converte PCs amostrados em fração por função usando nm -n (binário não-PIE). Uso: resolve.py binario pcs.txt [topo]"""
import bisect, subprocess, sys, collections
binary, pcs = sys.argv[1], sys.argv[2]
top = int(sys.argv[3]) if len(sys.argv) > 3 else 25
syms = []
for line in subprocess.run(["nm", "-n", "--defined-only", binary], capture_output=True, text=True).stdout.splitlines():
    p = line.split()
    if len(p) == 3 and p[1] in "tTwW": syms.append((int(p[0], 16), p[2]))
addrs = [a for a, _ in syms]
count = collections.Counter()
total = 0
for l in open(pcs):
    pc = int(l, 16); i = bisect.bisect_right(addrs, pc) - 1
    count[syms[i][1] if i >= 0 else "?"] += 1; total += 1
for name, c in count.most_common(top):
    print(f"{100*c/total:6.2f}%  {c:7d}  {name}")
print("amostras", total)

# Partição por categoria (uso: resolve.py binario pcs.txt --cat)
if "--cat" in sys.argv:
    cats = [("entropia (CABAC, parse, caches)", ("cabac", "decode_mb", "fill_decode", "decode_residual", "mvd", "pred_motion", "ref_idx", "decode_cabac")),
            ("MC luma (qpel)", ("qpel", "put_pixels", "avg_pixels", "mc_dir_part")),
            ("MC croma", ("chroma_mc",)),
            ("pesos (weight/biweight)", ("weight",)),
            ("IDCT e resíduo", ("idct", "add_pixels", "dequant")),
            ("predição intra", ("pred", "intra")),
            ("despacho de MB (mc_part, hl_decode_mb, direct)", ("mc_part", "hl_decode_mb", "direct", "hl_motion")),
            ("loop filter", ("filter_mb", "loop_filter", "deblock"))]
    agg = collections.Counter()
    for name, c in count.items():
        for label, keys in cats:
            if any(k in name for k in keys):
                agg[label] += c; break
        else:
            agg["outros (memcpy, DPB, runtime)"] += c
    print("--- categorias")
    for label, c in agg.most_common():
        print(f"{100*c/total:6.2f}%  {label}")
