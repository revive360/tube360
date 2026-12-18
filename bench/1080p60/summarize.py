#!/usr/bin/env python3
"""Resume um ou mais p60.log (um por caso): mediana dos passes e veredito. Uso: summarize.py caso1=p60.log caso2=outro.log"""
import re, statistics, sys

def parse(path):
    text = open(path, errors="replace").read()
    start = re.search(r"P60 START .*", text)
    passes = [dict(re.findall(r"(\w+)=([^\s]+)", l)) for l in re.findall(r"P60 PASS .*", text)]
    return start.group(0) if start else "", passes, "P60 SELFTEST fastmc PASS" in text, "P60 FAIL" in text

for arg in sys.argv[1:]:
    name, path = arg.split("=", 1)
    start, passes, selftest, failed = parse(path)
    if not passes:
        print(f"{name}: SEM RESULTADO (FAIL={failed})"); continue
    med = lambda k: statistics.median(float(p[k]) for p in passes)
    under = sum(int(p["paced_underruns"]) for p in passes); late = sum(int(p["paced_late"]) for p in passes)
    cfg = re.search(r"workers=\d+ affinity=\d+ skip=\d+ copy=\d+ vmx=\d+ .*?fastnr=\d", start)
    print(f"{name}: free_mean {med('free_mean_ms'):.2f} ms | block60 p50 {med('free_block60_p50_ms'):.2f} p95 {med('free_block60_p95_ms'):.2f} | gap p95 {med('free_gap_p95_ms'):.2f} | "
          f"copia p50 {med('copy_p50_ms'):.2f} p95 {med('copy_p95_ms'):.2f} | perdas pacing: fila vazia {under}, atrasados {late} | veredito {[p['verdict'] for p in passes]} | selftest {'ok' if selftest else 'AUSENTE'}")
    print("   ", cfg.group(0) if cfg else start[:200])
