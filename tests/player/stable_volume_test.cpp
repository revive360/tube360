// Volume estável: o ganho (só atenuação), a chave de configuração e o ganho realmente aplicado ao áudio, medido no buffer do SDL (driver dummy, sem som).
#include "../../client/src/stable_volume.hpp"
#include <SDL3/SDL.h>
#include <cassert>
#include <string>
#include <cmath>
#include <cstdio>
#include <vector>
using namespace stablevol;
static bool near(double a, double b, double tol = 1e-6) { return std::fabs(a - b) <= tol; }
// Passa `seconds` de uma senoide de amplitude 0.5 por um stream com `gain` e devolve o pico medido na saída.
static double peakThrough(SDL_AudioStream* s, float gain, int frames = 4096) {
  std::vector<float> pcm(frames * 2);
  for (int i = 0; i < frames; ++i) pcm[2 * i] = pcm[2 * i + 1] = 0.5f * std::sin(i * 0.05f);
  SDL_SetAudioStreamGain(s, gain);
  SDL_PutAudioStreamData(s, pcm.data(), (int)(pcm.size() * sizeof(float)));
  SDL_FlushAudioStream(s);
  std::vector<float> out(pcm.size());
  int got = SDL_GetAudioStreamData(s, out.data(), (int)(out.size() * sizeof(float)));
  assert(got == (int)(out.size() * sizeof(float)));
  float peak = 0; for (float v : out) peak = std::max(peak, std::fabs(v));
  return peak;
}
int main() {
  // 1) Regra do ganho: só abaixa o que passa do alvo.
  assert(near(gainFor(true, true, 0), 1) && near(gainFor(true, true, -7.2), 1) && near(gainFor(true, true, -16), 1));   // baixo ou no alvo: nunca amplifica
  assert(near(gainFor(true, true, 6), std::pow(10, -6 / 20.0)) && near(gainFor(true, true, 7), std::pow(10, -7 / 20.0)));
  assert(near(gainFor(true, true, 3.84), std::pow(10, -3.84 / 20)) && near(gainFor(true, true, -0.42), 1));   // dublagem alta atenua, a baixa não
  assert(near(gainFor(true, true, 100), std::pow(10, -24 / 20.0)));                                          // teto do corte
  assert(near(gainFor(false, true, 6), 1) && near(gainFor(true, false, 6), 1) && near(gainFor(true, true, NAN), 1) && near(gainFor(true, true, INFINITY), 1));
  // 2) Chave `stable_volume`: ausente, vazia ou inválida = ligado; só "off" desliga.
  assert(parse("on") && parse("") && parse("garbage") && parse("ON") && parse("1") && !parse("off"));
  // 3) Rampa: ligar/desligar com som tocando anda em passos de 0,1 dB, sem degrau.
  Slew s; s.set(gainFor(true, true, 6), true); assert(near(s.current, s.target));
  s.set(1, false); assert(s.current < 1);
  int ticks = 0; double prev = s.current, worst = 0;
  while (s.tick()) { worst = std::max(worst, 20 * std::log10(s.current / prev)); prev = s.current; ++ticks; assert(ticks < 100); }
  assert(near(s.current, 1) && (ticks == 60 || ticks == 61) && worst <= rampDbPerTick + 1e-9);   // 6 dB / 0,1 dB
  // 4) Ganho aplicado ao áudio, medido na saída do stream do SDL (sem placa de som).
  SDL_setenv_unsafe("SDL_AUDIODRIVER", "dummy", 1);
  assert(SDL_Init(SDL_INIT_AUDIO));
  SDL_AudioSpec spec{SDL_AUDIO_F32, 2, 44100};
  SDL_AudioStream* device = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
  assert(device && near(SDL_GetAudioStreamGain(device), 1));   // o dispositivo dummy abre como no Player::init, ganho inicial 1
  SDL_AudioStream* mix = SDL_CreateAudioStream(&spec, &spec); assert(mix);
  const double ref = peakThrough(mix, 1.0f);
  assert(near(ref, 0.5, 0.01));
  struct Case { const char* name; double db; double expectedRatio; } cases[] = {
    {"alto +6 dB (atenua 6 dB)", 6, std::pow(10, -6 / 20.0)}, {"muito alto +7 dB", 7, std::pow(10, -7 / 20.0)},
    {"no alvo 0 dB", 0, 1}, {"baixo -6 dB (nao amplifica)", -6, 1}, {"Music -7,2 dB (conteudo abaixo do alvo)", -7.2, 1}, {"dublagem +3,84 dB", 3.84, std::pow(10, -3.84 / 20)}};
  for (const auto& c : cases) {
    const double g = gainFor(true, true, c.db);
    const double measured = peakThrough(mix, (float)g) / ref;   // normalGain 1 * fade 1 * volume 100% * estável
    std::printf("  %-42s ganho %.4f, medido no buffer %.4f (esperado %.4f)\n", c.name, g, measured, c.expectedRatio);
    assert(near(measured, c.expectedRatio, 0.003));
  }
  // Trocar de vídeo com o ganho anterior ainda no stream: a rampa nunca passa de 0,1 dB entre blocos.
  Slew sw; sw.set(gainFor(true, true, 6), true); sw.set(1, false);
  double last = peakThrough(mix, (float)sw.current), jump = 0;
  while (sw.tick()) { double now = peakThrough(mix, (float)sw.current); jump = std::max(jump, std::fabs(20 * std::log10(now / last))); last = now; }
  assert(jump <= rampDbPerTick + 0.02);
  std::printf("  rampa de 6 dB -> 0 dB: maior degrau entre blocos %.3f dB (teto %.1f)\n", jump, rampDbPerTick);
  // Log: ganho 1 sai "0.0 dB" (antes "--0.0 dB", o -0.0 do log10 com o "-" do formato).
  char text[32]; std::snprintf(text, sizeof text, "%.1f", loggedDb(1)); assert(std::string(text) == "0.0");
  std::snprintf(text, sizeof text, "%.1f", loggedDb(gainFor(true, true, 6))); assert(std::string(text) == "-6.0");
  SDL_DestroyAudioStream(mix); SDL_DestroyAudioStream(device); SDL_Quit();
  std::puts("PASS stable volume");
}
