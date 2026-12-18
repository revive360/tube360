/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Tube360, 2026-12-16 (frente P, 1080p60): MC de luma bilinear para quadros que nenhum outro quadro referencia
 * (h->droppable, fixado por imagem; nunca h->nal_ref_idc, que cada NAL sobrescreve e com threads de fatia pode ser o de um NAL filler). O erro fica só naquele quadro, sem deriva. As funções de croma do FFmpeg (VMX no Xbox) fazem
 * a conta: posição de 1/4 de pixel (dx,dy) = croma em 1/8 com x=2*dx, y=2*dy. Só as posições com dx e dy não nulos (as de
 * dois passes do filtro de 6 taps) trocam; as de um passe e a cópia inteira ficam com o kernel normal. Desligado por padrão.
 */
#include <stddef.h>
#include <stdint.h>
#include "libavcodec/h264chroma.h"
#include "libavcodec/h264qpel.h"

void ff_tube360_set_fast_nonref(int on);
void ff_tube360_fastmc_bind(const H264ChromaContext *c, int bit_depth);
void ff_tube360_fastmc_bind_qpel(const H264QpelContext *q, int bit_depth);
volatile int ff_tube360_fast_nonref;
void ff_tube360_set_fast_nonref(int on) { ff_tube360_fast_nonref = on != 0; }

static h264_chroma_mc_func tube_c_put[3], tube_c_avg[3];
qpel_mc_func ff_tube360_fast_put[4][16], ff_tube360_fast_avg[4][16];

#define TUBE_FAST(op, w, cw, ci, xy)                                                                   \
    static void op##_fast##w##_##xy(uint8_t *dst, const uint8_t *src, ptrdiff_t stride)                  \
    {                                                                                                    \
        const int x = 2 * ((xy) & 3), y = 2 * ((xy) >> 2);                                               \
        tube_c_##op[ci](dst, src, stride, w, x, y);                                           \
        if (w == 16)                                                                                     \
            tube_c_##op[ci](dst + 8, src + 8, stride, w, x, y);                               \
    }
#define TUBE_ALL(op, w, cw, ci) \
    TUBE_FAST(op, w, cw, ci, 0)  TUBE_FAST(op, w, cw, ci, 1)  TUBE_FAST(op, w, cw, ci, 2)  TUBE_FAST(op, w, cw, ci, 3)  \
    TUBE_FAST(op, w, cw, ci, 4)  TUBE_FAST(op, w, cw, ci, 5)  TUBE_FAST(op, w, cw, ci, 6)  TUBE_FAST(op, w, cw, ci, 7)  \
    TUBE_FAST(op, w, cw, ci, 8)  TUBE_FAST(op, w, cw, ci, 9)  TUBE_FAST(op, w, cw, ci, 10) TUBE_FAST(op, w, cw, ci, 11) \
    TUBE_FAST(op, w, cw, ci, 12) TUBE_FAST(op, w, cw, ci, 13) TUBE_FAST(op, w, cw, ci, 14) TUBE_FAST(op, w, cw, ci, 15)
#define TUBE_ROW(op, w) { op##_fast##w##_0, op##_fast##w##_1, op##_fast##w##_2, op##_fast##w##_3, \
    op##_fast##w##_4, op##_fast##w##_5, op##_fast##w##_6, op##_fast##w##_7, op##_fast##w##_8, op##_fast##w##_9, \
    op##_fast##w##_10, op##_fast##w##_11, op##_fast##w##_12, op##_fast##w##_13, op##_fast##w##_14, op##_fast##w##_15 }
/* Largura 16 = duas chamadas de croma de 8; a altura da chamada é a largura do bloco (qpel é quadrado). */
TUBE_ALL(put, 16, 8, 0) TUBE_ALL(put, 8, 8, 0) TUBE_ALL(put, 4, 4, 1) TUBE_ALL(put, 2, 2, 2)
TUBE_ALL(avg, 16, 8, 0) TUBE_ALL(avg, 8, 8, 0) TUBE_ALL(avg, 4, 4, 1) TUBE_ALL(avg, 2, 2, 2)

/* Chamada ao fim de ff_h264chroma_init: copia as funções de croma finais (C, AltiVec ou VMX do Tube360). Idempotente. */
void ff_tube360_fastmc_bind(const H264ChromaContext *c, int bit_depth)
{
    static const qpel_mc_func put_t[4][16] = { TUBE_ROW(put, 16), TUBE_ROW(put, 8), TUBE_ROW(put, 4), TUBE_ROW(put, 2) };
    static const qpel_mc_func avg_t[4][16] = { TUBE_ROW(avg, 16), TUBE_ROW(avg, 8), TUBE_ROW(avg, 4), TUBE_ROW(avg, 2) };
    if (bit_depth != 8) return;
    for (int i = 0; i < 3; ++i) { tube_c_put[i] = c->put_h264_chroma_pixels_tab[i]; tube_c_avg[i] = c->avg_h264_chroma_pixels_tab[i]; }
    for (int s = 0; s < 4; ++s) for (int p = 0; p < 16; ++p) if ((p & 3) && (p >> 2)) { ff_tube360_fast_put[s][p] = put_t[s][p]; ff_tube360_fast_avg[s][p] = avg_t[s][p]; }
}

/* Chamada ao fim de ff_h264qpel_init: as posições de um passe e a cópia ficam com o kernel final (C, AltiVec ou VMX do Tube360). */
void ff_tube360_fastmc_bind_qpel(const H264QpelContext *q, int bit_depth)
{
    if (bit_depth != 8) return;
    for (int s = 0; s < 4; ++s) for (int p = 0; p < 16; ++p) if (!((p & 3) && (p >> 2))) { ff_tube360_fast_put[s][p] = q->put_h264_qpel_pixels_tab[s][p]; ff_tube360_fast_avg[s][p] = q->avg_h264_qpel_pixels_tab[s][p]; }
}
