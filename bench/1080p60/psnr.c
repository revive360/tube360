/* Perda do MC bilinear em quadros não referenciados: decodifica o clipe duas vezes em passo (uma exata, uma com
 * ff_tube360_set_fast_nonref(1)), com thread única (decode síncrono, a chave global é por chamada) e compara pixel a pixel.
 * Quadros de referência saem idênticos por construção (nada os referencia errado); só os não referenciados diferem. */
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void ff_tube360_set_fast_nonref(int on);

static AVCodecContext* open(AVCodecParameters* par) {
    const AVCodec* c = avcodec_find_decoder(AV_CODEC_ID_H264); AVCodecContext* x = avcodec_alloc_context3(c);
    avcodec_parameters_to_context(x, par); x->thread_count = 1; x->skip_loop_filter = AVDISCARD_ALL;
    if (getenv("PSNR_FULLLF")) x->skip_loop_filter = AVDISCARD_DEFAULT;
    avcodec_open2(x, c, NULL); return x;
}
int main(int argc, char** argv) {
    AVFormatContext* f = NULL; if (avformat_open_input(&f, argv[1], NULL, NULL) < 0 || avformat_find_stream_info(f, NULL) < 0) return 2;
    int vi = av_find_best_stream(f, AVMEDIA_TYPE_VIDEO, -1, -1, NULL, 0);
    AVCodecContext *a = open(f->streams[vi]->codecpar), *b = open(f->streams[vi]->codecpar);
    AVPacket* p = av_packet_alloc(); AVFrame *fa = av_frame_alloc(), *fb = av_frame_alloc();
    long n = 0, same = 0, diff = 0; double minpsnr = 1e9, sumpsnr = 0, sse_all = 0, px_all = 0; long bytype[4] = {0}, difftype[4] = {0};
    while (av_read_frame(f, p) >= 0) {
        if (p->stream_index == vi) {
            ff_tube360_set_fast_nonref(0); avcodec_send_packet(a, p);
            ff_tube360_set_fast_nonref(1); avcodec_send_packet(b, p);
            ff_tube360_set_fast_nonref(0);
            while (avcodec_receive_frame(a, fa) == 0) {
                if (avcodec_receive_frame(b, fb) != 0) { fprintf(stderr, "dessincronizou\n"); return 3; }
                double sse = 0; long px = 0; int t = fa->pict_type > 3 ? 0 : fa->pict_type;
                for (int pl = 0; pl < 3; ++pl) { int w = pl ? (fa->width + 1) / 2 : fa->width, h = pl ? (fa->height + 1) / 2 : fa->height;
                    for (int y = 0; y < h; ++y) { const uint8_t *x = fa->data[pl] + (size_t)y * fa->linesize[pl], *z = fb->data[pl] + (size_t)y * fb->linesize[pl];
                        for (int i = 0; i < w; ++i) { int d = x[i] - z[i]; sse += d * d; } px += w; } }
                ++n; ++bytype[t]; sse_all += sse; px_all += px;
                if (sse == 0) ++same; else { ++diff; ++difftype[t]; double ps = 10 * log10(255.0 * 255.0 * px / sse); sumpsnr += ps; if (ps < minpsnr) minpsnr = ps; }
                av_frame_unref(fa); av_frame_unref(fb);
            }
        }
        av_packet_unref(p);
    }
    printf("frames %ld identicos %ld diferentes %ld (I %ld/%ld P %ld/%ld B %ld/%ld dif/total)\n", n, same, diff, difftype[1], bytype[1], difftype[2], bytype[2], difftype[3], bytype[3]);
    printf("psnr_dos_diferentes_mean %.2f dB min %.2f dB; psnr_do_clipe_inteiro %.2f dB\n", diff ? sumpsnr / diff : 0.0, minpsnr, 10 * log10(255.0 * 255.0 * px_all / (sse_all ? sse_all : 1)));
    return 0;
}
