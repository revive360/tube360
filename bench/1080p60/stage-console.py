#!/usr/bin/env python3
"""Monta o pacote OFFLINE da bancada P (nunca fala com o console). Um único Title ID (0x58545036): o caso é escolhido pelo
arquivo p60-config.txt, não por pasta nova.
  common/default.xex + common/youtube299.mp4   -> vão UMA vez para uma pasta de teste que o Aurora já lista
  cases/<n>-<nome>/p60-config.txt              -> troca-se só este arquivo entre um caso e outro
Uso: stage-console.py --xex build-xbox/p60.xex --clip live299.mp4 --out DIR"""
import argparse, hashlib, json, shutil
from pathlib import Path

cli = argparse.ArgumentParser()
cli.add_argument("--xex", type=Path, required=True)
cli.add_argument("--clip", type=Path, required=True, help="clipe 1080p60 real (itag 299), High, sem áudio")
cli.add_argument("--out", type=Path, required=True)
args = cli.parse_args()
if args.out.exists() and any(args.out.iterdir()):
    cli.error("escolha uma pasta de saída NOVA e vazia")
# campos: workers afinidade skip_loop cópia vmx passes fila início mc_rápido_em_não_ref (2 passes: ~100 s por caso)
CASES = [
    ("1-base-6w-all",     "6 1 48 0 7 2 24 12 0"),   # controle: o perfil do 1080p30 aplicado ao 60 fps
    ("3-mcrapido-nonref", "6 1 48 0 7 2 24 12 1"),   # alavanca: MC bilinear nos quadros não referenciados
    ("2-base-copia",      "6 1 48 1 7 2 24 12 0"),   # + cópia de staging dos consoles `safe`
    ("4-mcrapido-copia",  "6 1 48 1 7 2 24 12 1"),
    ("5-afinidade-3",     "6 3 48 0 7 2 24 12 0"),   # 2 workers por núcleo, UI/áudio por último
    ("6-5workers",        "5 1 48 0 7 2 24 12 0"),   # liberar um HW para a UI
    ("7-sem-vmx",         "6 1 48 0 0 2 24 12 0"),   # quanto o VMX já rende neste clipe
    ("8-filtro-completo", "6 1 0 0 7 2 24 12 0"),    # custo do loop filter, para calibrar
]
files = {}
def put(src, rel):
    dst = args.out / rel; dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(src, dst); files[rel] = hashlib.sha256(dst.read_bytes()).hexdigest()
put(args.xex, "common/default.xex")
put(args.clip, "common/youtube299.mp4")
for name, config in CASES:
    d = args.out / "cases" / name; d.mkdir(parents=True)
    (d / "p60-config.txt").write_text(config + "\n")
    files[f"cases/{name}/p60-config.txt"] = hashlib.sha256((d / "p60-config.txt").read_bytes()).hexdigest()
(args.out / "manifest.json").write_text(json.dumps(files, indent=2, sort_keys=True) + "\n")
print(f"common + {len(CASES)} casos em {args.out}")
