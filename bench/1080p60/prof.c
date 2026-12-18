/* Perfil por função do decode H.264 no PC (amostragem SIGPROF de 1 ms) + tempo por quadro e hash dos pixels.
 * Uso: prof arquivo.mp4 [laços=3] [skip_loop=0|48] [pcs.txt]
 * Os PCs vão para pcs.txt; resolve.py os converte em funções com nm. Thread única: perfil sem ruído de concorrência. */
#define _GNU_SOURCE
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/adler32.h>
#include <libavutil/time.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <ucontext.h>
#include <time.h>
#include <linux/perf_event.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <unistd.h>
static int perf_open(unsigned cfg) { struct perf_event_attr a = {0}; a.type = PERF_TYPE_HARDWARE; a.size = sizeof a; a.config = cfg; a.exclude_kernel = 1; a.exclude_hv = 1; return (int)syscall(SYS_perf_event_open, &a, 0, -1, -1, 0); }
static long long perf_read(int fd) { long long v = 0; if (fd >= 0 && read(fd, &v, sizeof v) != sizeof v) v = -1; return v; }
static int64_t cpu_us(void) { struct timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return t.tv_sec * 1000000LL + t.tv_nsec / 1000; }

static void* pcs[4000000];
static volatile size_t npc;
static volatile int sampling;
static void onprof(int s, siginfo_t* i, void* c) {
    (void)s; (void)i;
    if (sampling && npc < sizeof pcs / sizeof *pcs) pcs[npc++] = (void*)((ucontext_t*)c)->uc_mcontext.gregs[REG_RIP];
}
void ff_tube360_set_fast_nonref(int on);
static int cmp(const void* a, const void* b) { double x = *(const double*)a, y = *(const double*)b; return (x > y) - (x < y); }
int main(int argc, char** argv) {
    if (argc < 2) return 2;
    int loops = argc > 2 ? atoi(argv[2]) : 3, skip = argc > 3 ? atoi(argv[3]) : 0;
    const char* out = argc > 4 ? argv[4] : NULL;
    AVFormatContext* f = NULL;
    if (avformat_open_input(&f, argv[1], NULL, NULL) < 0 || avformat_find_stream_info(f, NULL) < 0) return 3;
    int vi = av_find_best_stream(f, AVMEDIA_TYPE_VIDEO, -1, -1, NULL, 0);
    AVStream* st = f->streams[vi];
    int n = 0, cap = 4096; AVPacket** pk = malloc(cap * sizeof *pk);
    AVPacket* p = av_packet_alloc();
    while (av_read_frame(f, p) >= 0) { if (p->stream_index == vi) { if (n == cap) pk = realloc(pk, (cap *= 2) * sizeof *pk); pk[n++] = av_packet_clone(p); } av_packet_unref(p); }
    const AVCodec* codec = avcodec_find_decoder(AV_CODEC_ID_H264);
    struct sigaction sa = {0}; sa.sa_sigaction = onprof; sa.sa_flags = SA_SIGINFO | SA_RESTART; sigaction(SIGPROF, &sa, NULL);
    struct itimerval it = {{0, 1000}, {0, 1000}}; setitimer(ITIMER_PROF, &it, NULL);
    double* ms = malloc(sizeof(double) * n * loops); int nms = 0;
    double byType[4] = {0}; int cntType[4] = {0};
    uint32_t hash = 1;
    int fdi = perf_open(PERF_COUNT_HW_INSTRUCTIONS), fdc = perf_open(PERF_COUNT_HW_CPU_CYCLES);
    long long instr = 0, cyc = 0, instr_packets = 0, hi = 0, hc = 0, delivered = 0, loop_us = 0, hash_us = 0;
    for (int l = 0; l < loops; ++l) {
        AVCodecContext* c = avcodec_alloc_context3(codec);
        avcodec_parameters_to_context(c, st->codecpar);
        c->thread_count = 1; c->skip_loop_filter = skip;
        ff_tube360_set_fast_nonref(getenv("PROF_FASTNR") != NULL);
        avcodec_open2(c, codec, NULL);
        AVFrame* fr = av_frame_alloc();
        sampling = l > 0 || loops == 1;  /* o primeiro laço aquece */
        int64_t t0 = cpu_us(), frames = 0;
        long long i0 = perf_read(fdi), c0 = perf_read(fdc); int64_t l0 = cpu_us(); long long d0 = 0;
        for (int i = 0; i <= n; ++i) {
            if (i < n) avcodec_send_packet(c, pk[i]); else avcodec_send_packet(c, NULL);
            while (avcodec_receive_frame(c, fr) == 0) {
                int64_t t1 = cpu_us();
                if (l == loops - 1 || loops == 1) {
                    int was = sampling; sampling = 0; int64_t hu0 = cpu_us(); long long hi0 = perf_read(fdi), hc0 = perf_read(fdc);
                    for (int pl = 0; pl < 3; ++pl) { int w = pl ? (fr->width + 1) / 2 : fr->width, h = pl ? (fr->height + 1) / 2 : fr->height;
                        for (int y = 0; y < h; ++y) hash = av_adler32_update(hash, fr->data[pl] + (size_t)y * fr->linesize[pl], w); }
                    hi += perf_read(fdi) - hi0; hc += perf_read(fdc) - hc0; hash_us += cpu_us() - hu0; sampling = was;
                }
                int t = fr->pict_type > 3 ? 0 : fr->pict_type;
                byType[t] += (t1 - t0) / 1000.0; cntType[t]++;
                ++d0; ms[nms++] = (t1 - t0) / 1000.0; t0 = cpu_us(); ++frames;
                av_frame_unref(fr);
            }
        }
        sampling = 0;
        if (l > 0 || loops == 1) { instr += perf_read(fdi) - i0; cyc += perf_read(fdc) - c0; instr_packets += n; delivered += d0; loop_us += cpu_us() - l0; }
        avcodec_free_context(&c); av_frame_free(&fr);
    }
    qsort(ms, nms, sizeof *ms, cmp);
    double sum = 0; for (int i = 0; i < nms; ++i) sum += ms[i];
    printf("frames %d loops %d skip_loop %d mean_ms %.3f p50 %.3f p95 %.3f adler %08x samples %zu\n", n, loops, skip, sum / nms, ms[nms / 2], ms[(int)(nms * .95)], hash, npc);
    if (fdi >= 0 && instr_packets) printf("instr_por_quadro %.3f M  ciclos_por_quadro %.3f M  ipc %.2f\n", (instr - hi) / (double)instr_packets / 1e6, (cyc - hc) / (double)instr_packets / 1e6, cyc - hc ? (double)(instr - hi) / (cyc - hc) : 0.0);
    if (instr_packets) printf("por_pacote: pacotes_decodificados %lld quadros_entregues %lld mean_cpu_ms_por_pacote %.3f (instr e ciclos acima tambem sao por PACOTE: o pre-roll do edit list e decodificado e nao entregue)\n", instr_packets, delivered, (loop_us - hash_us) / 1000.0 / instr_packets);
    const char* tn[] = {"?", "I", "P", "B"};
    for (int t = 1; t < 4; ++t) if (cntType[t]) printf("tipo %s n %d mean_ms %.3f\n", tn[t], cntType[t], byType[t] / cntType[t]);
    if (out) { FILE* o = fopen(out, "w"); for (size_t i = 0; i < npc; ++i) fprintf(o, "%lx\n", (unsigned long)pcs[i]); fclose(o); }
    return 0;
}
