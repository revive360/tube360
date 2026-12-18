// Bancada P (1080p60): decodifica um clipe real 1080p60 (itag 299) com a configuração do app e mede o que o quadro custa
// ao ritmo de apresentação de 60 Hz: intervalo de entrega, blocos de 60 quadros, fila com consumidor a 59,94 Hz (perdas) e,
// opcionalmente, a cópia para o staging que os consoles `safe` fazem no thread de render. Sem som, GPU, rede ou conta.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>
#ifndef __XSDK__
#include <unistd.h>
#endif
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/cpu.h>
}
extern "C" void ff_tube360_set_fast_nonref(int on);
#ifdef __XSDK__
#include <xsdk/log.h>
#include <xsdk/thread.h>
extern "C" void ffmpeg_workers(int active);
extern "C" void p60_affinity(unsigned policy);
extern "C" void ff_tube360_set_vmx(unsigned mask);
#define LOG(...) xsdk_log_write(__VA_ARGS__)
static constexpr const char* PLATFORM = "xbox";
#else
#define LOG(...) do { std::printf(__VA_ARGS__); std::puts(""); std::fflush(stdout); } while (0)
static constexpr const char* PLATFORM = "pc";
static void ffmpeg_workers(int) {}
#endif
static double nowMs() { timespec t{}; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000.0 + t.tv_nsec / 1e6; }
static void fail(const char* what, int e = 0) { LOG("P60 FAIL %s error=%d", what, e); std::exit(1); }
static double pct(std::vector<double> v, double p) { if (v.empty()) return 0; std::sort(v.begin(), v.end()); return v[std::min(v.size() - 1, size_t(v.size() * p))]; }

extern "C" void (*ff_tube360_fast_put[4][16])(uint8_t*, const uint8_t*, ptrdiff_t);
extern "C" void (*ff_tube360_fast_avg[4][16])(uint8_t*, const uint8_t*, ptrdiff_t);
// Os kernels de MC rápido (VMX no Xbox, C no PC) contra a fórmula bilinear escrita aqui, bit a bit: 2 operações x 4 tamanhos x 9 posições.
static bool selfTest() {
    static const int sizes[4] = {16, 8, 4, 2};
    uint32_t seed = 12345; auto rnd = [&]() { seed = seed * 1664525u + 1013904223u; return uint8_t(seed >> 24); };
    alignas(16) uint8_t src[64 * 40], got[16 * 64], want[16 * 64], base[16 * 64];
    unsigned checked = 0;
    for (int round = 0; round < 40; ++round) {
        for (auto& v : src) v = rnd();
        for (auto& v : base) v = rnd();
        for (int s = 0; s < 4; ++s) for (int p = 0; p < 16; ++p) {
            if (!(p & 3) || !(p >> 2)) continue;
            const int x = 2 * (p & 3), y = 2 * (p >> 2), n = sizes[s], stride = 64;
            const uint8_t* origin = src + stride + 4;
            for (int op = 0; op < 2; ++op) {
                auto fn = op ? ff_tube360_fast_avg[s][p] : ff_tube360_fast_put[s][p];
                if (!fn) { LOG("P60 SELFTEST fastmc FAIL funcao ausente s=%d p=%d op=%d", s, p, op); return false; }
                memcpy(got, base, sizeof got); memcpy(want, base, sizeof want);
                fn(got, origin, stride);
                for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) {
                    const uint8_t* q = origin + j * stride + i;
                    int v = ((8 - x) * (8 - y) * q[0] + x * (8 - y) * q[1] + (8 - x) * y * q[stride] + x * y * q[stride + 1] + 32) >> 6;
                    want[j * 64 + i] = op ? uint8_t((want[j * 64 + i] + v + 1) >> 1) : uint8_t(v);
                }
                for (int j = 0; j < n; ++j) if (memcmp(got + j * 64, want + j * 64, n)) { LOG("P60 SELFTEST fastmc FAIL size=%d pos=%d op=%s linha=%d", n, p, op ? "avg" : "put", j); return false; }
                ++checked;
            }
        }
    }
    LOG("P60 SELFTEST fastmc PASS blocos=%u", checked);
    return true;
}
struct Mem { const uint8_t* data; size_t size, pos; };
static int memRead(void* o, uint8_t* b, int n) { auto* m = (Mem*)o; if (m->pos >= m->size) return AVERROR_EOF; n = int(std::min<size_t>(n, m->size - m->pos)); memcpy(b, m->data + m->pos, n); m->pos += n; return n; }
static int64_t memSeek(void* o, int64_t off, int wh) { auto* m = (Mem*)o; if (wh == AVSEEK_SIZE) return int64_t(m->size); if (wh == SEEK_SET) m->pos = size_t(off); else if (wh == SEEK_CUR) m->pos += size_t(off); else m->pos = m->size + size_t(off); return int64_t(m->pos); }

int main(int argc, char** argv) {
    std::string dir = ".", cfg = "p60-config.txt";
#ifdef __XSDK__
    dir = "game:\\"; cfg = "game:\\p60-config.txt";
    if (xsdk_thread_move(1) < 0) fail("main affinity");
#endif
    if (argc >= 2) dir = argv[1];
    if (argc >= 3) cfg = argv[2];
    // workers 1-6 | afinidade 0-3 | skip_loop_filter (0 FULL, 8 NONREF, 48 ALL) | cópia para staging 0/1 | vmx 0-7 | passes 1-5 | fila 6-40 | início 2-30 | MC rápido em não-ref 0/1
    int workers = 6, affinity = 1, skip = 48, copy = 0, vmx = 7, passes = 3, cap = 24, startup = 12, fastnr = 0;
    if (FILE* f = std::fopen(cfg.c_str(), "r")) {
        int n = std::fscanf(f, "%d %d %d %d %d %d %d %d %d", &workers, &affinity, &skip, &copy, &vmx, &passes, &cap, &startup, &fastnr);
        std::fclose(f);
        if (n != 9) fail("config precisa de 9 inteiros", n);
    }
    if (workers < 1 || workers > 6 || affinity < 0 || affinity > 3 || (skip != 0 && skip != 8 && skip != 48) || vmx < 0 || vmx > 7 ||
        fastnr < 0 || fastnr > 1 || passes < 1 || passes > 5 || cap < 6 || cap > 40 || startup < 2 || startup > cap) fail("config fora de faixa");
#ifdef __XSDK__
    p60_affinity(unsigned(affinity));
    ff_tube360_set_vmx(unsigned(vmx));
#endif
    av_log_set_level(AV_LOG_ERROR);
    std::string path = dir + (dir.back() == '\\' || dir.back() == '/' ? "" : "/") + "youtube299.mp4";
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) fail("youtube299.mp4 ausente");
    std::vector<uint8_t> blob;
    { uint8_t buf[1 << 16]; size_t n; while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) blob.insert(blob.end(), buf, buf + n); std::fclose(f); }
    Mem mem{blob.data(), blob.size(), 0};
    AVFormatContext* fmt = avformat_alloc_context();
    auto* io = avio_alloc_context((uint8_t*)av_malloc(1 << 16), 1 << 16, 0, &mem, memRead, nullptr, memSeek);
    fmt->pb = io;
    if (avformat_open_input(&fmt, "mem.mp4", nullptr, nullptr) < 0 || avformat_find_stream_info(fmt, nullptr) < 0) fail("abrir mp4");
    int vi = av_find_best_stream(fmt, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    if (vi < 0) fail("sem vídeo");
    AVCodecParameters* par = fmt->streams[vi]->codecpar;
    double fps = av_q2d(fmt->streams[vi]->avg_frame_rate);
    std::vector<AVPacket*> packets;
    { AVPacket* p = av_packet_alloc(); while (av_read_frame(fmt, p) >= 0) { if (p->stream_index == vi) packets.push_back(av_packet_clone(p)); av_packet_unref(p); } av_packet_free(&p); }
    LOG("P60 START schema=1 platform=%s clip=%dx%d fps=%.3f packets=%zu bytes=%zu profile=%d level=%d workers=%d affinity=%d skip=%d copy=%d vmx=%d passes=%d cap=%d startup=%d fastnr=%d ffmpeg=%s cpu_flags=%x",
        PLATFORM, par->width, par->height, fps, packets.size(), blob.size(), par->profile, par->level, workers, affinity, skip, copy, vmx, passes, cap, startup, fastnr, av_version_info(), av_get_cpu_flags());
    if (par->width != 1920 || par->height != 1080 || fps < 50) fail("o clipe precisa ser 1080p com mais de 50 fps");

    ff_tube360_set_fast_nonref(fastnr);
    const double period = 1000.0 / 59.94;
    std::vector<uint8_t> staging(size_t(1920) * 1088 * 3 / 2);
    struct Stats { std::vector<double> gap, copyMs; unsigned long delivered = 0, underruns = 0, late = 0; double total = 0; };
    // free: capacidade de decodificar (o consumidor esvazia na hora, o decoder nunca espera a fila);
    // paced: consumidor a 59,94 Hz com fila `cap` e partida com `startup` quadros: conta as vezes que faltou quadro.
    auto run = [&](bool paced) {
        const AVCodec* codec = avcodec_find_decoder(AV_CODEC_ID_H264);
        AVCodecContext* c = avcodec_alloc_context3(codec);
        avcodec_parameters_to_context(c, par);
        c->thread_count = workers; c->thread_type = FF_THREAD_FRAME; c->skip_loop_filter = AVDiscard(skip); c->max_pixels = 1920 * 1088;
        ffmpeg_workers(2);
        if (avcodec_open2(c, codec, nullptr) < 0) fail("abrir decoder");
        ffmpeg_workers(0);
        static bool tested = false;
        if (!tested) { tested = true; if (!selfTest()) fail("selftest do MC rapido"); }
        AVFrame* fr = av_frame_alloc();
        Stats st; int queued = 0; bool started = false; double tnext = 0, tstart = 0;
        const double begin = nowMs(); double last = begin;
        auto drain = [&]() {
            int r;
            while ((r = avcodec_receive_frame(c, fr)) == 0) {
                if (copy) {
                    double t0 = nowMs();
                    for (int p = 0, off = 0; p < 3; ++p) { int w = p ? 960 : 1920, h = p ? 540 : 1080; for (int y = 0; y < h; ++y) memcpy(&staging[size_t(off) + size_t(y) * w], fr->data[p] + size_t(y) * fr->linesize[p], w); off += w * h; }
                    st.copyMs.push_back(nowMs() - t0);
                }
                double t = nowMs(); st.gap.push_back(t - last); last = t;
                if (paced && started && t > tstart + double(st.delivered) * period) ++st.late;  // chegou depois do prazo dele
                ++st.delivered; if (paced) ++queued; av_frame_unref(fr);
            }
            if (r != AVERROR(EAGAIN) && r != AVERROR_EOF) fail("receive_frame", r);
        };
        auto consume = [&](bool final) {
            if (!paced) return;
            if (!started && (queued >= startup || (final && queued > 0))) { started = true; tnext = tstart = nowMs(); }
            while (started && nowMs() >= tnext && (queued > 0 || !final)) { if (queued > 0) --queued; else ++st.underruns; tnext += period; }
        };
        size_t next = 0;
        while (next < packets.size()) {
            if (nowMs() - begin > 120000) fail("passe passou de 120 s");
            consume(false); drain();  // prazos vencidos são cobrados ANTES de receber o quadro que chegou atrasado
            if (paced && queued >= cap - workers) {  // fila cheia: o decoder espera o consumidor (cede o HW em vez de girar)
#ifdef __XSDK__
                xsdk_thread_sleep(1);
#else
                usleep(500);
#endif
                continue;
            }
            int sres = avcodec_send_packet(c, packets[next]);
            if (sres == 0) ++next; else if (sres != AVERROR(EAGAIN)) fail("send_packet", sres);
        }
        avcodec_send_packet(c, nullptr);
        while (true) { consume(true); drain(); if (!paced || queued == 0) break; }
        if (!paced) drain();
        st.total = nowMs() - begin;
        av_frame_free(&fr); avcodec_free_context(&c);
        return st;
    };
    unsigned long totalUnder = 0;
    for (int pass = 0; pass < passes; ++pass) {
        Stats free = run(false), paced = run(true);
        const auto& g = free.gap;
        std::vector<double> body(g.begin() + std::min<size_t>(30, g.size()), g.end() - std::min<size_t>(12, g.size() > 42 ? 12 : 0));
        std::vector<double> block;  // médias de 60 entregas seguidas, em ms/quadro
        for (size_t i = 0; i + 60 <= body.size(); i += 30) { double s = 0; for (size_t j = i; j < i + 60; ++j) s += body[j]; block.push_back(s / 60); }
        double mean = 0; for (double v : body) mean += v; if (!body.empty()) mean /= body.size();
        double b95 = pct(block, .95);
        LOG("P60 PASS pass=%d frames=%lu free_mean_ms=%.3f free_gap_p50_ms=%.3f free_gap_p95_ms=%.3f free_block60_p50_ms=%.3f free_block60_p95_ms=%.3f copy_p50_ms=%.3f copy_p95_ms=%.3f paced_underruns=%lu paced_late=%lu paced_frames=%lu budget_ms=%.3f verdict=%s",
            pass + 1, free.delivered, mean, pct(body, .5), pct(body, .95), pct(block, .5), b95, pct(free.copyMs, .5), pct(free.copyMs, .95),
            paced.underruns, paced.late, paced.delivered, period, (b95 <= period * 0.9 && paced.late == 0 && paced.underruns == 0) ? "CABE" : (paced.late == 0 && paced.underruns == 0 && mean <= period) ? "SEM_FOLGA" : "NAO_CABE");
        totalUnder += paced.underruns + paced.late;
    }
    LOG("P60 DONE paced_underruns_plus_late=%lu", totalUnder);
    return 0;
}
