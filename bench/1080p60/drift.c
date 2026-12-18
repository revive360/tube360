/* B2 (revisão da frente P): o MC rápido NÃO pode mudar quadro de referência, em nenhum tipo de thread.
 * Decodifica o clipe com ff_tube360_set_fast_nonref(0) e (1) em dois contextos e compara os pixels de cada quadro entregue;
 * classifica pelo nal_ref_idc das fatias do pacote (sem B, entrega na ordem dos pacotes). Saída: REF_DIFF=<n> de <total>.
 * Uso: drift arquivo.mp4 frame|slice threads [skip_loop] */
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void ff_tube360_set_fast_nonref(int on);
static int packet_ref_idc(const AVPacket* p, int lensize) {
    int best = 0; size_t i = 0;
    while (i + lensize < (size_t)p->size) {
        size_t n = 0; for (int k = 0; k < lensize; ++k) n = (n << 8) | p->data[i + k];
        int hdr = p->data[i + lensize], type = hdr & 31, ref = (hdr >> 5) & 3;
        if ((type == 1 || type == 5) && ref > best) best = ref;
        i += lensize + n;
    }
    return best;
}
static AVCodecContext* open(AVCodecParameters* par, int slice, int threads, int skip) {
    const AVCodec* c = avcodec_find_decoder(AV_CODEC_ID_H264); AVCodecContext* x = avcodec_alloc_context3(c);
    avcodec_parameters_to_context(x, par); x->thread_count = threads; x->thread_type = slice ? FF_THREAD_SLICE : FF_THREAD_FRAME; x->skip_loop_filter = skip;
    avcodec_open2(x, c, NULL); return x;
}
int main(int argc, char** argv) {
    if (argc < 4) return 2;
    int slice = !strcmp(argv[2], "slice"), threads = atoi(argv[3]), skip = argc > 4 ? atoi(argv[4]) : 48;
    AVFormatContext* f = NULL; if (avformat_open_input(&f, argv[1], NULL, NULL) < 0 || avformat_find_stream_info(f, NULL) < 0) return 2;
    int vi = av_find_best_stream(f, AVMEDIA_TYPE_VIDEO, -1, -1, NULL, 0);
    int lensize = (f->streams[vi]->codecpar->extradata[4] & 3) + 1;
    AVCodecContext *a = open(f->streams[vi]->codecpar, slice, threads, skip), *b = open(f->streams[vi]->codecpar, slice, threads, skip);
    AVPacket* p = av_packet_alloc(); AVFrame *fa = av_frame_alloc(), *fb = av_frame_alloc();
    int refs[1 << 16] = {0}, npk = 0; long total = 0, refTotal = 0, refDiff = 0, nonrefDiff = 0, nonref = 0, idx = 0;
    while (av_read_frame(f, p) >= 0) {
        if (p->stream_index == vi && npk < (1 << 16)) {
            refs[npk++] = packet_ref_idc(p, lensize);
            ff_tube360_set_fast_nonref(0); avcodec_send_packet(a, p);
            ff_tube360_set_fast_nonref(1); avcodec_send_packet(b, p);
            ff_tube360_set_fast_nonref(0);
            while (avcodec_receive_frame(a, fa) == 0) {
                if (avcodec_receive_frame(b, fb) != 0) { fprintf(stderr, "dessincronizou\n"); return 3; }
                int same = 1;
                for (int pl = 0; pl < 3 && same; ++pl) { int w = pl ? (fa->width + 1) / 2 : fa->width, h = pl ? (fa->height + 1) / 2 : fa->height;
                    for (int y = 0; y < h; ++y) if (memcmp(fa->data[pl] + (size_t)y * fa->linesize[pl], fb->data[pl] + (size_t)y * fb->linesize[pl], w)) { same = 0; break; } }
                int isref = idx < npk ? refs[idx] > 0 : 1; ++idx; ++total;
                if (isref) { ++refTotal; refDiff += !same; } else { ++nonref; nonrefDiff += !same; }
                av_frame_unref(fa); av_frame_unref(fb);
            }
        }
        av_packet_unref(p);
    }
    printf("%s threads=%d skip=%d: quadros %ld, referencia %ld, REF_DIFF=%ld, nao-ref %ld (mudaram %ld)\n", slice ? "slice" : "frame", threads, skip, total, refTotal, refDiff, nonref, nonrefDiff);
    return refDiff != 0;
}
