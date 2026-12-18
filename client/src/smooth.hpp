// Animação por tempo: a mesma curva em 30, 60 ou 120 quadros por segundo (antes cada passo era uma fração fixa POR QUADRO).
// Sem SDL nem gfx, para a bancada de PC (tests/fluidez/smooth_test.cpp) rodar a conta pura.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ui {

// Segundos do quadro anterior; main.cpp atualiza uma vez por volta do laço (`frame(ns)`). Um engasgo grande não vira salto: teto de 100 ms.
inline float frameDt = 1.f / 60.f;
inline void frame(double nowMs) {
  static double last = 0;
  if (last > 0) frameDt = std::clamp((float)((nowMs - last) / 1000.0), 0.0001f, 0.1f);
  last = nowMs;
}

// Aproximação exponencial por tempo: `tau` é o tempo (s) para cobrir 63% do caminho. 0,058 s equivale ao antigo `+= (alvo - x) * 0.25f` a 60 quadros.
inline float follow(float value, float target, float tau, float dt = frameDt) {
  return value + (target - value) * (1.f - std::exp(-dt / std::max(tau, 1e-4f)));
}

// Rolagem: mola criticamente amortecida (sem repique) com tempo de suavização que cai quando o alvo está longe. Sai do repouso devagar, chega devagar
// e, com a seta segurada (o alvo corre à frente), anda mais depressa em vez de ficar para trás. Estável para qualquer `dt`.
struct Glide {
  float vel = 0, last = 0;
  bool placed = false;
  // `unit`: o passo natural da lista (altura de uma fileira); `nearTime`/`farTime`: tempos de suavização para a distância de 3/4 de passo e de 3 passos ou mais.
  // A posição andou `delta` por fora de propósito (a janela da lista saltou uma linha): a velocidade continua, em vez de zerar.
  void shifted(float delta) { last += delta; }
  float step(float pos, float target, float unit, float dt = frameDt, float nearTime = 0.11f, float farTime = 0.04f) {
    if (!placed || pos != last) vel = 0;  // alguém mexeu na posição por fora (troca de aba, rolagem zerada): a velocidade velha não vale
    placed = true;
    const float distance = std::fabs(target - pos) / std::max(unit, 1.f);
    const float time = nearTime - (nearTime - farTime) * std::clamp((distance - 0.75f) / 2.25f, 0.f, 1.f);
    const float omega = 2.f / time, x = omega * dt, e = 1.f / (1.f + x + 0.48f * x * x + 0.235f * x * x * x);
    const float change = pos - target;
    // O amortecimento crítico só garante "sem passar do alvo" com `omega` fixo: se o tempo de suavização cresce no caminho (salto de várias
    // fileiras, ou o alvo que muda de sentido) a velocidade ganha com `omega` alto passa do alvo com o `omega` baixo. Limita a velocidade para
    // a mola de agora ainda alcançar o alvo sem cruzá-lo (|vel| <= omega * distância, o mesmo critério de v + omega * x >= 0).
    const float room = omega * std::fabs(change);
    if (change > 0) vel = std::max(vel, -room); else vel = std::min(vel, room);
    const float temp = (vel + omega * change) * dt;
    vel = (vel - omega * temp) * e;
    float out = target + (change + temp) * e;
    if ((out - target) * change < 0) { out = target; vel = 0; }  // rede de segurança: o passo discreto nunca cruza o alvo
    if (std::fabs(target - out) < 0.2f && std::fabs(vel) < 4.f) { out = target; vel = 0; }
    last = out;
    return out;
  }
};

// Lista de janela (configurações, fila do Music, comentários): `first` é o índice da 1ª linha inteira e salta de uma em uma; `at(first)` devolve o
// índice fracionário que o desenho usa (a parte fracionária × o passo vira o deslocamento em pixels). `drawn` é o número do quadro de quem desenha:
// a lista que ficou um quadro sem aparecer (outra tela, outra seção) volta a começar parada em vez de deslizar desde a posição velha.
struct ListGlide {
  Glide glide;
  float pos = 0;
  uint64_t seen = 0;
  bool placed = false;
  // `limit`: um salto maior que isto (lista nova, volta ao topo) não desliza: aparece no lugar.
  float at(int first, uint64_t drawn, float limit = 10.f, float dt = frameDt) {
    if (!placed || drawn > seen + 1 || std::fabs((float)first - pos) > limit) reset(first);
    seen = drawn;
    pos = glide.step(pos, (float)first, 1.f, dt);
    return pos;
  }
  void reset(int first) { pos = (float)first; glide = {}; placed = true; }
};

}  // namespace ui
