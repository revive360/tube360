#!/usr/bin/env python3
"""Frente P: instala o MC de luma bilinear para quadros não referenciados (h264-fastmc.c) numa árvore do FFmpeg 7.1.5.
Uso: prepare-fastmc.py <árvore FFmpeg>. Idempotente por falha explícita: recusa árvore já preparada."""
from pathlib import Path
import shutil
import sys

root = Path(sys.argv[1]) / "libavcodec"
# A árvore chega aqui recém-extraída da tarball (arquivos originais sobrescritos); h264-fastmc.c, que a tarball não tem, pode
# sobrar de uma preparação anterior e é simplesmente sobrescrito. Recusa só se os arquivos PATCHADOS já tiverem o patch.
if "ff_tube360_fastmc_bind" in (root / "h264chroma.c").read_text():
    raise RuntimeError("h264chroma.c já tem o patch fastmc: extraia a tarball de novo antes de preparar")
shutil.copyfile(Path(__file__).with_name("h264-fastmc.c"), root / "h264-fastmc.c")

mk = root / "Makefile"
text = mk.read_text()
anchor = "OBJS-$(CONFIG_H264_DECODER)"
if anchor not in text:
    raise RuntimeError("Makefile do libavcodec incompatível")
mk.write_text(text + "\nOBJS-$(CONFIG_H264_DECODER) += h264-fastmc.o\n")

path = root / "h264chroma.c"
text = path.read_text()
at = text.rfind("\n}")
if at < 0 or text[at+2:].strip():
    raise RuntimeError("ff_h264chroma_init incompatível")
decl = "\nvoid ff_tube360_fastmc_bind(const H264ChromaContext *c, int bit_depth);\n"
anchor = '#include "h264chroma.h"'
if text.count(anchor) != 1:
    raise RuntimeError("header de h264chroma.c incompatível")
text = text[:at] + "\n    ff_tube360_fastmc_bind(c, bit_depth);" + text[at:]
path.write_text(text.replace(anchor, anchor + decl, 1))

path = root / "h264qpel.c"
text = path.read_text()
at = text.rfind("\n}")
if at < 0 or text[at+2:].strip() or "ff_h264qpel_init(" not in text:
    raise RuntimeError("ff_h264qpel_init incompatível")
anchor = '#include "h264qpel.h"'
if text.count(anchor) != 1:
    raise RuntimeError("header de h264qpel.c incompatível")
text = text[:at] + "\n    ff_tube360_fastmc_bind_qpel(c, bit_depth);" + text[at:]
path.write_text(text.replace(anchor, anchor + "\nvoid ff_tube360_fastmc_bind_qpel(const H264QpelContext *q, int bit_depth);\n", 1))

path = root / "h264_mb_template.c"
text = path.read_text()
old_put = "h->h264qpel.put_h264_qpel_pixels_tab,\n                              h->h264chroma.put_h264_chroma_pixels_tab,\n                              h->h264qpel.avg_h264_qpel_pixels_tab,"
if text.count(old_put) != 2:
    raise RuntimeError("chamadas hl_motion incompatíveis")
# Só a variante 4:2:0 (a segunda ocorrência); 4:2:2 fica exata.
first = text.index(old_put)
second = text.index(old_put, first + 1)
new_put = ("(PIXEL_SHIFT == 0 && ff_tube360_fast_nonref && h->droppable) ? ff_tube360_fast_put : h->h264qpel.put_h264_qpel_pixels_tab,\n"
           "                              h->h264chroma.put_h264_chroma_pixels_tab,\n"
           "                              (PIXEL_SHIFT == 0 && ff_tube360_fast_nonref && h->droppable) ? ff_tube360_fast_avg : h->h264qpel.avg_h264_qpel_pixels_tab,")
text = text[:second] + new_put + text[second + len(old_put):]
head = "extern volatile int ff_tube360_fast_nonref;\nextern qpel_mc_func ff_tube360_fast_put[4][16], ff_tube360_fast_avg[4][16];\n"
anchor = "#include \"mpegutils.h\""
if text.count(anchor) != 1:
    # o template é incluído várias vezes: o cabeçalho vai uma vez em h264_mb.c
    pass
path.write_text(text)
mb = root / "h264_mb.c"
text = mb.read_text()
anchor = '#include "h264_mb_template.c"'
at = text.index(anchor)
mb.write_text(text[:at] + head + text[at:])
