// Música (0.4.5 M) com o music::Player REAL do app, o leitor por faixas de bytes e o decoder AAC do produto; só a rede é de fixture
// (fixture_transport.cpp). O PCM que sai para a TV é gravado no pós-mix do dispositivo SDL "dummy" e analisado: silêncio entre faixas,
// crossfade, tom e relógio com velocidade, qualidade do áudio.
//   music-player-test <restart|follow|crossfade|speed|quality> <pasta-de-fixtures>
// A pasta é gerada por tests/music/run.py (seno de 440, 660 e 880 Hz em AAC, HE-AAC e AAC de 256 kbps).
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <atomic>
#include <string>
#include <thread>
#include <vector>
#define LOG(...) SDL_Log(__VA_ARGS__)
#include "player.hpp"
#include "music_player.hpp"

static int failures = 0;
#define CHECK(c, ...) do { if (!(c)) { ++failures; std::printf("FAIL %s:%d %s  ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::puts(""); } } while (0)

static std::mutex pcmMu; static std::vector<float> pcm; static int pcmRate = 44100;
static std::vector<std::pair<size_t, uint64_t>> stamps;   // (índice da 1ª amostra do bloco, relógio de parede): o dispositivo pausado não gera blocos, então o vão de parede só se vê aqui
static void SDLCALL postmix(void*, const SDL_AudioSpec* spec, float* buf, int len) {
  std::lock_guard<std::mutex> l(pcmMu);
  pcmRate = spec->freq; stamps.push_back({pcm.size(), SDL_GetTicks()});
  const int n = len / int(sizeof(float)), ch = spec->channels;
  for (int i = 0; i + ch <= n; i += ch) pcm.push_back(buf[i]);   // canal esquerdo
}
static std::vector<float> capture() { std::lock_guard<std::mutex> l(pcmMu); return pcm; }
static void resetCapture() { std::lock_guard<std::mutex> l(pcmMu); pcm.clear(); stamps.clear(); }
static double wallAt(size_t sample) { std::lock_guard<std::mutex> l(pcmMu); uint64_t ms = 0; for (auto& s : stamps) { if (s.first > sample) break; ms = s.second; } return double(ms); }

// amplitude do seno de `hz` em x[from, from+n)
static double goertzel(const std::vector<float>& x, size_t from, size_t n, double hz, double rate) {
  if (from + n > x.size() || !n) return 0;
  const double w = 2 * M_PI * hz / rate, c = 2 * std::cos(w); double s1 = 0, s2 = 0;
  for (size_t i = 0; i < n; ++i) { double s = x[from + i] + c * s1 - s2; s2 = s1; s1 = s; }
  return 2 * std::sqrt(std::max(0.0, s1 * s1 + s2 * s2 - c * s1 * s2)) / double(n);
}
// maior corrida de amostras quase nulas entre a primeira e a última amostra audível (um seno de .5 não fica 1 ms perto de zero)
static double longestSilenceMs(const std::vector<float>& x, double rate, size_t& at) {
  size_t first = 0, last = 0;
  for (size_t i = 0; i < x.size(); ++i) if (std::fabs(x[i]) > .02f) { first = i; break; }
  for (size_t i = x.size(); i-- > 0;) if (std::fabs(x[i]) > .02f) { last = i; break; }
  size_t run = 0, best = 0; at = 0;
  for (size_t i = first; i <= last; ++i) {
    if (std::fabs(x[i]) < .005f) { ++run; if (run > best) { best = run; at = i - run + 1; } } else run = 0;
  }
  return best * 1000.0 / rate;
}
static double maxStep(const std::vector<float>& x, size_t from, size_t to) {
  double m = 0; for (size_t i = std::max<size_t>(from, 1); i < std::min(to, x.size()); ++i) m = std::max(m, double(std::fabs(x[i] - x[i-1]))); return m;
}
// primeiro e último instante (s) em que `hz` é dominante (amplitude > .2), em janelas de 20 ms
static void toneSpan(const std::vector<float>& x, double rate, double hz, double& first, double& last) {
  const size_t win = size_t(rate * .02); first = -1; last = -1;
  for (size_t i = 0; i + win <= x.size(); i += win) if (goertzel(x, i, win, hz, rate) > .2) { if (first < 0) first = i / rate; last = (i + win) / rate; }
}

static const char* A = "aaaaaaaaaaa"; static const char* B = "bbbbbbbbbbb"; static const char* C = "ccccccccccc"; static const char* Q = "qqqqqqqqqqq";
static const char* F = "fffffffffff"; static const char* K = "kkkkkkkkkkk";   // F: arquivo cortado em ~1 s; K: 24 s a 320 kbps
static const double lengthSec = 10;   // cada faixa de fixture dura 10 s

static void begin(music::Player& p, const std::string& cache) {
  p.cacheBase = cache; p.init();
  if (!p.audio) { std::puts("sem audio"); std::exit(2); }
  SDL_SetAudioPostmixCallback(SDL_GetAudioStreamDevice(p.audio), postmix, nullptr);
  p.audioOnly = true;
}
static void startTrack(music::Player& p, const char* id) { p.start(id, 0, id, lengthSec, 720, false); }
static uint64_t now() { return SDL_GetTicks(); }

// O que a tela (main.cpp) faz: no ENDED reabre a seguinte (antes) / ao cruzar adota a seguinte e avisa quem vem depois (depois)
struct Session { std::vector<const char*> order; size_t index = 0; bool follow = false; int adopted = 0; double adoptPos = -1; std::vector<double> adoptAt; };
static void tell(music::Player& p, Session& s) {
  if (s.follow && s.index + 1 < s.order.size()) p.setNext({s.order[s.index + 1], true, true}); else p.setNext({});
}
static void run(music::Player& p, Session& s, double limitSec) {
  startTrack(p, s.order[0]); tell(p, s);
  const uint64_t t0 = now();
  while (double(now() - t0) < limitSec * 1000) {
    p.take();
    if (s.follow && p.crossed.load() && s.index + 1 < s.order.size()) {
      ++s.index; startTrack(p, s.order[s.index]); ++s.adopted; s.adoptPos = p.position(); s.adoptAt.push_back((now() - t0) / 1000.0); tell(p, s);
    } else if (p.state == player::ENDED) {
      if (s.index + 1 < s.order.size()) { ++s.index; startTrack(p, s.order[s.index]); tell(p, s); }
      else break;
    } else if (p.state == player::FAILED) { std::printf("FAILED state, error '%s'\n", p.error.c_str()); break; }
    SDL_Delay(8);
  }
  // deixa o resto do PCM da última faixa sair
  for (int i = 0; i < 40 && p.state != player::ENDED; ++i) { p.take(); SDL_Delay(8); }
}

static void gaplessScenario(bool follow, double crossfade, const std::string& cache) {
  music::Player p; begin(p, cache); p.crossfade = crossfade;
  Session s; s.order = {A, B, C}; s.follow = follow;
  resetCapture();
  const uint64_t t0 = now();
  run(p, s, 70);
  const double wall = (now() - t0) / 1000.0;
  p.halt(); p.stopPrepare();
  auto x = capture(); const double rate = pcmRate;
  size_t at = 0; const double gap = longestSilenceMs(x, rate, at);
  double a0, a1, b0, b1, c0, c1; toneSpan(x, rate, 440, a0, a1); toneSpan(x, rate, 660, b0, b1); toneSpan(x, rate, 880, c0, c1);
  std::printf("  modo=%s crossfade=%.0f: PCM %.2f s, parede %.2f s, adoções %d, maior silêncio %.1f ms (em %.2f s)\n",
              follow ? "sem pausa" : "reabrindo", crossfade, x.size() / rate, wall, s.adopted, gap, at / rate);
  std::printf("  A %.2f-%.2f s   B %.2f-%.2f s   C %.2f-%.2f s\n", a0, a1, b0, b1, c0, c1);
  // vão de parede entre o fim da nota A e o começo da B (o relógio do bloco de PCM, não a contagem de amostras)
  const double wallGap = (a1 >= 0 && b0 >= 0) ? wallAt(size_t(b0 * rate) + 1) - wallAt(size_t(a1 * rate) - 1) - (b0 - a1) * 1000 : -1;
  std::printf("  vão de parede entre as faixas A e B: %.0f ms\n", wallGap);
  std::printf("RESULT gap_ms=%.1f wall_gap_ms=%.0f\n", gap, wallGap);
  CHECK(a0 >= 0 && b0 >= 0 && c0 >= 0, "the three tones are all heard");
  if (!follow) { CHECK(wallGap > 300, "reopening each track leaves an audible gap (got %.0f ms)", wallGap); return; }
  CHECK(s.adopted == 2, "the screen adopted B and C without restarting (%d)", s.adopted);
  CHECK(p.id == C && p.duration == lengthSec, "adopted track state: id %s duration %.1f", p.id.c_str(), p.duration);
  CHECK(s.adoptPos >= -.05 && s.adoptPos < 1.0, "position right after adopting is inside the new track (%.3f)", s.adoptPos);
  if (crossfade <= 0) {
    CHECK(gap < 25.0 && wallGap < 60, "no silence between tracks (%.1f ms silent run, %.0f ms wall)", gap, wallGap);
    CHECK(std::fabs((x.size() / rate) - 3 * lengthSec) < .6, "total PCM is the sum of the tracks (%.2f s)", x.size() / rate);
    CHECK(maxStep(x, 0, x.size()) < .12, "no click at the joins (step %.3f)", maxStep(x, 0, x.size()));
  } else {
    // as duas notas soam ao mesmo tempo no meio da transição e o total encolhe duas vezes `crossfade`
    const double expected = 3 * lengthSec - 2 * crossfade;
    CHECK(std::fabs((x.size() / rate) - expected) < .8, "total PCM shrinks by the overlaps (%.2f s, wanted about %.2f)", x.size() / rate, expected);
    const double mid = lengthSec - crossfade / 2 - .01;   // meio da 1ª transição, tempo do fluxo
    const size_t win = size_t(rate * .1), from = size_t((mid - .05) * rate);
    const double ga = goertzel(x, from, win, 440, rate), gb = goertzel(x, from, win, 660, rate);
    std::printf("  no meio da 1ª transição (%.2f s): 440 Hz %.3f, 660 Hz %.3f\n", mid, ga, gb);
    CHECK(ga > .08 && gb > .08, "both tones sound at the middle of the fade (%.3f %.3f)", ga, gb);
    CHECK(gap < 25.0, "no silence during the fade (%.1f ms)", gap);
    CHECK(maxStep(x, 0, x.size()) < .2, "no click in the fade (step %.3f)", maxStep(x, 0, x.size()));
  }
}

static void speedScenario(const std::string& cache) {
  for (double speed : {.8, 1.5, 3.0}) {
    music::Player p; begin(p, cache); p.speed = speed;
    resetCapture();
    startTrack(p, A);
    const uint64_t t0 = now(); double lastPos = 0; uint64_t lastAt = 0; double slopeFrom = -1; uint64_t slopeAt = 0; double slopeTo = 0; uint64_t slopeEnd = 0;
    while (now() - t0 < 30000 && p.state != player::ENDED && p.state != player::FAILED) {
      p.take();
      if (p.state == player::PLAYING) {
        if (slopeFrom < 0 && p.position() > .5) { slopeFrom = p.position(); slopeAt = now(); }
        slopeTo = p.position(); slopeEnd = now(); lastPos = p.position(); lastAt = now();
      }
      SDL_Delay(8);
    }
    (void)lastPos; (void)lastAt;
    const double wall = (now() - t0) / 1000.0;
    auto x = capture(); const double rate = pcmRate;
    const double slope = slopeEnd > slopeAt ? (slopeTo - slopeFrom) / ((slopeEnd - slopeAt) / 1000.0) : 0;
    const size_t from = size_t(rate * .5), n = size_t(rate * .5);
    const double hz = goertzel(x, from, n, 440, rate), other = std::max(goertzel(x, from, n, 440 * speed, rate), goertzel(x, from, n, 440 / speed, rate));
    std::printf("  %.1fx: parede %.2f s (esperado %.2f), relógio avança %.2fx, PCM %.2f s, 440 Hz %.2f, deslocado %.2f, estado %d\n",
                speed, wall, lengthSec / speed, slope, x.size() / rate, hz, other, (int)p.state.load());
    CHECK(p.state == player::ENDED, "%.1fx: track ended (state %d)", speed, (int)p.state.load());
    CHECK(std::fabs(x.size() / rate - lengthSec / speed) < .5, "%.1fx: PCM length %.2f s, wanted %.2f", speed, x.size() / rate, lengthSec / speed);
    CHECK(std::fabs(slope - speed) < .12 * speed, "%.1fx: position (and so the lyrics and the progress bar) advances at %.2fx", speed, slope);
    CHECK(hz > .3 && other < .1, "%.1fx: the pitch stays at 440 Hz (%.2f), not %.0f/%.0f (%.2f)", speed, hz, 440 * speed, 440 / speed, other);
    CHECK(std::fabs(p.position() - lengthSec) < .6, "%.1fx: position ends at the track length (%.2f)", speed, p.position());
    p.halt(); p.stopPrepare();
  }
}

static void qualityScenario(const std::string& cache) {
  struct Case { const char* id; int quality; int itag; const char* what; };
  const bool he = std::getenv("XT_MUSIC_HE") && std::getenv("XT_MUSIC_HE")[0] == '1';
  std::vector<Case> cases = {Case{Q, 0, 140, "Automática"}, Case{Q, 2, 141, "Alta"}, Case{A, 2, 140, "Alta sem 141: fica a Automática"}, Case{A, 1, 140, "Baixa sem 139: fica a Automática"}};
  if (he) cases.insert(cases.begin() + 1, Case{Q, 1, 139, "Baixa (HE-AAC)"}); else std::puts("  SKIP Baixa (HE-AAC): sem HE_AAC_SAMPLE (o fdk-aac do Fedora nao tem SBR)");
  for (auto c : cases) {
    music::Player p; begin(p, cache); p.audioQuality = c.quality;
    resetCapture();
    startTrack(p, c.id);
    const uint64_t t0 = now();
    while (now() - t0 < 6000 && p.state != player::FAILED && !(p.state == player::PLAYING && p.position() > 2.0)) { p.take(); SDL_Delay(8); }
    auto x = capture(); const double rate = pcmRate;
    double hz = goertzel(x, size_t(rate * 1.0), size_t(rate * .5), 440, rate);
    if (c.itag == 139) { double e = 0; const size_t from = size_t(rate * 1.0), n = size_t(rate * .5); for (size_t i = from; i < from + n && i < x.size(); ++i) e += double(x[i]) * x[i]; hz = std::sqrt(e / double(n)) * 4; }   // a amostra 139 é fala, não seno: vale o nível
    std::printf("  %s: itag %d (pedido %d), 440 Hz %.2f, estado %d, 139 visto %d, 141 visto %d\n", c.what, p.audioItag.load(), c.itag, hz, (int)p.state.load(), (int)p.lowSeen.load(), (int)p.highSeen.load());
    CHECK(p.audioItag.load() == c.itag, "%s: itag %d, wanted %d", c.what, p.audioItag.load(), c.itag);
    CHECK(p.state != player::FAILED && hz > .3, "%s: decodes and plays (440 Hz %.2f, state %d)", c.what, hz, (int)p.state.load());
    if (c.id == Q) CHECK(p.highSeen.load() && (p.lowSeen.load() || !he), "the ladder offers 141 (and 139 when the sample is there)");
    else CHECK(!p.highSeen.load(), "a track without 141 never marks Alta as offered");
    p.halt(); p.stopPrepare();
  }
}

// B1: o timer "no fim da faixa" (ou a faixa seguinte sair da fila) muda DEPOIS de a decodificação anunciar a troca e ANTES de a posição cruzar.
// A tela antiga só zerava `crossed` e a B tocava inteira com o título da A; agora a faixa termina na emenda e a B não soa.
static void sleependScenario(const std::string& cache) {
  music::Player p; begin(p, cache); resetCapture();
  startTrack(p, A); p.setNext({B, true, true});
  const uint64_t t0 = now(); bool revoked = false; double revokedAt = -1, maxPos = 0;
  while (now() - t0 < 25000) {
    p.take();
    if (!revoked && p.handover.load() == 1) { p.setNext({}); revoked = true; revokedAt = p.position(); }
    if (p.crossed.load()) p.crossed = false;   // a tela (main.cpp, `else pl.crossed = false`) quando não há o que adotar
    maxPos = std::max(maxPos, p.position());
    if (p.state == player::ENDED || p.state == player::FAILED) break;
    SDL_Delay(8);
  }
  for (int i = 0; i < 30; ++i) { p.take(); SDL_Delay(8); }
  const std::string idAt = p.id; const int st = p.state.load(); p.halt(); p.stopPrepare();
  auto x = capture(); const double rate = pcmRate;
  double a0, a1, b0, b1; toneSpan(x, rate, 440, a0, a1); toneSpan(x, rate, 660, b0, b1);
  std::printf("  armado em %.2f s; fim: id=%s estado=%d, posição máxima %.2f s (faixa de %.0f s); A %.2f-%.2f s, B %.2f-%.2f s\n", revokedAt, idAt.c_str(), st, maxPos, lengthSec, a0, a1, b0, b1);
  CHECK(revoked && revokedAt > 0 && revokedAt < lengthSec - 1, "the join was announced before the end of A (%.2f)", revokedAt);
  CHECK(st == player::ENDED && idAt == A, "the track ends on its own (state %d, id %s)", st, idAt.c_str());
  CHECK(maxPos < lengthSec + .6, "the position never runs past the track (%.2f s of %.0f)", maxPos, lengthSec);
  CHECK(a1 >= lengthSec - .3, "A is heard to the end (%.2f s)", a1);
  CHECK(b0 < 0 || b1 - b0 < .25, "B does not sound (%.2f-%.2f s)", b0, b1);
}

// B2: a seguinte já anunciada (tem PCM na fila) e o arquivo dela corta logo no começo. A atual tem de tocar inteira; o erro é da seguinte.
static void failmidScenario(const std::string& cache) {
  music::Player p; begin(p, cache); resetCapture();
  Session s; s.order = {A, F}; s.follow = true;
  run(p, s, 40);
  const std::string idAt = p.id; const int st = p.state.load(); const std::string err = p.error;
  p.halt(); p.stopPrepare();
  auto x = capture(); const double rate = pcmRate;
  double a0, a1, f0, f1; toneSpan(x, rate, 440, a0, a1); toneSpan(x, rate, 550, f0, f1);
  std::printf("  fim: id=%s estado=%d erro '%s'; A soou %.2f-%.2f s (de %.0f), F %.2f-%.2f s; adoções %d\n", idAt.c_str(), st, err.c_str(), a0, a1, lengthSec, f0, f1, s.adopted);
  CHECK(a0 >= 0 && a1 >= lengthSec - .3, "A plays to the end before the failure shows (%.2f-%.2f s)", a0, a1);
  CHECK(st == player::FAILED && idAt == F, "the failure belongs to the next track (state %d, id %s)", st, idAt.c_str());
}

// B3: parar o preparo da seguinte (a fila mudou) não pode cancelar o arquivo da faixa que está tocando e veio justamente de um preparo.
static void prepcancelScenario(const std::string& cache) {
  setenv("XT_MUSIC_PLAYER_MS", "700", 1); setenv("XT_MUSIC_CANCEL_LAG_MS", "250", 1);   // o preparo da C fica no pedido do player e só nota o cancelamento 250 ms depois (como o curl do console)
  music::Player p; begin(p, cache); resetCapture();
  startTrack(p, A); p.setNext({B, true, true});
  const uint64_t t0 = now(); bool adopted = false, stopped = false; uint64_t adoptedAt = 0, stopMs = 0;
  std::atomic<int> sawCancelled{0}; std::atomic_bool sampling{false}, quit{false};
  std::thread sampler([&] {   // observa o transporte do arquivo que toca durante todo o stopPrepare
    while (!quit) { if (sampling) { std::lock_guard<std::mutex> l(p.fileMu); if (p.activeFile && p.activeFile->lanes[0].net->cancelled()) ++sawCancelled; } std::this_thread::yield(); }
  });
  while (now() - t0 < 40000) {
    p.take();
    if (!adopted && p.crossed.load()) { startTrack(p, B); adopted = true; adoptedAt = now(); p.setNext({C, true, true}); }
    if (adopted && !stopped && p.prepState.load() == 1 && now() - adoptedAt > 100) {   // a C está sendo preparada
      sampling = true; const uint64_t s0 = now();
      p.stopPrepare();   // a fila mudou: o preparo da C é cancelado
      stopMs = now() - s0; sampling = false; stopped = true; p.setNext({});
    }
    if (p.state == player::ENDED || p.state == player::FAILED) break;
    SDL_Delay(8);
  }
  quit = true; sampler.join();
  const int st = p.state.load(); const std::string err = p.error; p.halt(); p.stopPrepare();
  unsetenv("XT_MUSIC_PLAYER_MS"); unsetenv("XT_MUSIC_CANCEL_LAG_MS");
  auto x = capture(); const double rate = pcmRate;
  double b0, b1; toneSpan(x, rate, 660, b0, b1);
  std::printf("  adotada=%d, preparo parado=%d em %llu ms, transporte da B que toca visto cancelado %d vezes; B soou %.2f-%.2f s; estado %d erro '%s'\n",
              adopted, stopped, (unsigned long long)stopMs, sawCancelled.load(), b0, b1, st, err.c_str());
  CHECK(adopted && stopped, "B was adopted from the preparation and the preparation of the next one was stopped");
  CHECK(sawCancelled.load() == 0, "stopping the next preparation leaves the playing file's transport alone");
  CHECK(stopMs < 100, "stopPrepare does not wait for the network on the screen thread (%llu ms)", (unsigned long long)stopMs);
  CHECK(st == player::ENDED && b1 - b0 >= lengthSec - .5, "B plays through (%.2f s, state %d)", b1 - b0, st);
}

// M3: a URL vence (403) no meio de uma faixa adotada sem pausa: o player pede de novo e continua de onde parou.
static void renew403Scenario(const std::string& cache) {
  setenv("XT_MUSIC_403", "kkkkkkkkkkk-140.m4a", 1);
  music::Player p; begin(p, cache); resetCapture();
  Session s; s.order = {A, K}; s.follow = true;
  run(p, s, 60);
  const int st = p.state.load(); const std::string err = p.error; p.halt(); p.stopPrepare();
  unsetenv("XT_MUSIC_403");
  auto x = capture(); const double rate = pcmRate;
  double k0, k1; toneSpan(x, rate, 770, k0, k1);
  std::printf("  estado %d erro '%s'; K soou %.2f-%.2f s (de 24); PCM %.2f s\n", st, err.c_str(), k0, k1, x.size() / rate);
  CHECK(st == player::ENDED, "the track after a 403 in the middle finishes (state %d, error '%s')", st, err.c_str());
  CHECK(x.size() / rate > lengthSec + 24 - 1.0, "the whole of K is heard after the renewal (%.2f s)", x.size() / rate);
}

int main(int argc, char** argv) {
  if (argc < 3) { std::puts("uso: music-player-test <restart|follow|crossfade|speed|quality> <pasta>"); return 2; }
  SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy"); SDL_Init(SDL_INIT_AUDIO);
  setenv("XT_MUSIC_FIXTURES", argv[2], 1);
  const std::string scenario = argv[1], cache = std::string(argv[2]) + "/cache";
  std::system(("mkdir -p '" + cache + "'").c_str());
  if (scenario == "restart") gaplessScenario(false, 0, cache);
  else if (scenario == "follow") gaplessScenario(true, 0, cache);
  else if (scenario == "crossfade") gaplessScenario(true, argc > 3 ? std::atof(argv[3]) : 3, cache);
  else if (scenario == "speed") speedScenario(cache);
  else if (scenario == "quality") qualityScenario(cache);
  else if (scenario == "sleepend") sleependScenario(cache);
  else if (scenario == "failmid") failmidScenario(cache);
  else if (scenario == "prepcancel") prepcancelScenario(cache);
  else if (scenario == "renew403") renew403Scenario(cache);
  else { std::puts("cenário desconhecido"); return 2; }
  std::printf("%s %s\n", failures ? "FAIL" : "PASS", scenario.c_str());
  return failures ? 1 : 0;
}
