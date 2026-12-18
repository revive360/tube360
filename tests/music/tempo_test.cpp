// Velocidade da Música (0.4.5 M): os nove degraus passam pelo esticador de tempo do vídeo (WSOLA). Duração certa, tom preservado
// (um seno de 440 Hz continua em 440 Hz), nenhum estalo na emenda das janelas.   tests/music/run.py
#include <cmath>
#include <cstdio>
#include <vector>
#include "audio_tempo.hpp"
static int failures = 0;
#define CHECK(c, ...) do { if (!(c)) { ++failures; std::printf("FAIL %s:%d %s  ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::puts(""); } } while (0)
int main() {
  static_assert(audio::musicSpeedCount == 9, "nine steps");
  const double expected[] = {.5,.8,1,1.2,1.5,1.8,2,2.5,3};
  for (int i = 0; i < 9; ++i) CHECK(audio::musicSpeeds[i] == expected[i] && audio::musicSpeedStep(expected[i]) == i, "step %d", i);
  CHECK(audio::musicSpeedStep(1.1) == -1 && audio::musicSpeedStep(.25) == -1 && audio::musicSpeedStep(4) == -1, "invalid values are not steps");
  CHECK(audio::videoSpeed(1.75) && !audio::videoSpeed(.8) && !audio::videoSpeed(3), "video keeps its own eight steps");
  const double hz = 440, seconds = 12;
  const int total = int(seconds * 44100);
  for (int i = 0; i < audio::musicSpeedCount; ++i) {
    const double speed = audio::musicSpeeds[i];
    audio::Tempo tempo; tempo.reset(speed);
    std::vector<float> out;
    auto sink = [&](const float* pcm, int frames) { out.insert(out.end(), pcm, pcm + 2 * frames); return true; };
    std::vector<float> chunk(2 * 1024);
    bool ok = true;
    for (int at = 0; at < total && ok; at += 1024) {
      const int n = std::min(1024, total - at);
      for (int k = 0; k < n; ++k) chunk[2*k] = chunk[2*k+1] = float(.5 * std::sin(2 * M_PI * hz * (at + k) / 44100.0));
      ok = tempo.push(chunk.data(), n, sink);
    }
    ok = ok && tempo.push(nullptr, 0, sink, true);
    CHECK(ok, "%.1fx: push refused", speed);
    const double frames = out.size() / 2.0, want = total / speed;
    CHECK(std::fabs(frames - want) / want < .02, "%.1fx: %.0f frames out, wanted about %.0f", speed, frames, want);
    // tom: cruzamentos por zero no miolo (sem as pontas) -> frequência
    const size_t from = out.size() / 2 / 4, to = out.size() / 2 * 3 / 4;
    int crossings = 0; double maxStep = 0;
    for (size_t k = from + 1; k < to; ++k) {
      if ((out[2*(k-1)] < 0) != (out[2*k] < 0)) ++crossings;
      maxStep = std::max(maxStep, double(std::fabs(out[2*k] - out[2*(k-1)])));
    }
    const double measured = crossings / 2.0 / ((to - from) / 44100.0);
    CHECK(std::fabs(measured - hz) < 6, "%.1fx: pitch %.1f Hz, wanted %.0f", speed, measured, hz);
    CHECK(maxStep < .2, "%.1fx: step %.3f between neighbouring samples (click)", speed, maxStep);
    std::printf("  %.1fx: %.2f s -> %.2f s (esperado %.2f), tom %.1f Hz, maior degrau %.3f\n", speed, seconds, frames / 44100.0, want / 44100.0, measured, maxStep);
  }
  std::puts(failures ? "FAIL tempo" : "PASS tempo: nove degraus, duração, tom e emenda");
  return failures ? 1 : 0;
}
