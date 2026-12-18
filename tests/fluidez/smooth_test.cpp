// Rolagem por tempo (client/src/smooth.hpp): a conta pura, sem SDL nem GPU.
// O que isto prova: (1) a mesma curva em 20, 30, 60, 120 e 240 quadros por segundo (o passo antigo, uma fração fixa POR QUADRO, andava duas vezes mais
// devagar a 30); (2) sem repique; (3) sai do repouso devagar e para exatamente no alvo; (4) com a seta segurada (alvo andando uma fileira a cada 90 ms)
// a rolagem acompanha em vez de ficar para trás; (5) a lista de janela não desliza em salto grande nem depois de um quadro sem aparecer.
#include "../../client/src/smooth.hpp"
#include "../../client/src/playback_mode.hpp"
#include <cstdio>
#include <cstdlib>
#include <vector>

static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; std::printf("FALHOU %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

// posição em t segundos de um degrau 0 -> target a `fps`
static float glideAt(float fps, float seconds, float target, float unit) {
  ui::Glide g; float pos = 0; const float dt = 1.f / fps;
  for (int i = 0; i < (int)std::lround(seconds * fps); ++i) pos = g.step(pos, target, unit, dt);
  return pos;
}
static float legacyAt(float fps, float seconds, float target) {  // o antigo: pos += (alvo - pos) * 0.2 por quadro
  float pos = 0;
  for (int i = 0; i < (int)std::lround(seconds * fps); ++i) pos += (target - pos) * .2f;
  return pos;
}

int main() {
  const float target = 300, unit = 300;
  const float rates[] = {20, 30, 60, 120, 240};
  for (float t : {0.1f, 0.2f, 0.3f, 0.5f}) {
    float lo = 1e9f, hi = -1e9f, legacyLo = 1e9f, legacyHi = -1e9f;
    for (float fps : rates) {
      const float p = glideAt(fps, t, target, unit); lo = std::min(lo, p); hi = std::max(hi, p);
      const float l = legacyAt(fps, t, target); legacyLo = std::min(legacyLo, l); legacyHi = std::max(legacyHi, l);
    }
    std::printf("t=%.1fs  novo: %.1f..%.1f px (dif %.2f%% do percurso)   antigo: %.1f..%.1f px (dif %.1f%%)\n", t, lo, hi, 100 * (hi - lo) / target, legacyLo, legacyHi, 100 * (legacyHi - legacyLo) / target);
    CHECK((hi - lo) / target < 0.02f, "em t=%.1f a diferenca entre taxas de quadro passou de 2%% (%.2f%%)", t, 100 * (hi - lo) / target);
    if (t == 0.2f) CHECK((legacyHi - legacyLo) / target > 0.15f, "o passo antigo deveria depender da taxa (controle do teste)");
  }
  // sem repique, monotônico, para no alvo
  for (float fps : rates) {
    ui::Glide g; float pos = 0, prev = 0; const float dt = 1.f / fps; bool settled = false; int frames = 0;
    for (; frames < (int)(2 * fps); ++frames) {
      pos = g.step(pos, target, unit, dt);
      CHECK(pos <= target + 0.01f, "passou do alvo a %.0f fps: %.3f", fps, pos);
      CHECK(pos + 1e-4f >= prev, "andou para tras a %.0f fps", fps);
      prev = pos;
      if (pos == target) { settled = true; break; }
    }
    CHECK(settled, "nao parou no alvo em 2 s a %.0f fps (pos %.3f)", fps, pos);
    std::printf("%.0f fps: parou no alvo em %.0f ms\n", fps, 1000.f * (frames + 1) / fps);
    CHECK(frames / fps < 0.8f, "demorou %.0f ms para parar", 1000.f * frames / fps);
  }
  // sai do repouso devagar: o 1o quadro anda menos que o 2o
  {
    ui::Glide g; float p0 = 0, p1 = g.step(p0, target, unit, 1.f / 60), p2 = g.step(p1, target, unit, 1.f / 60);
    CHECK(p1 > 0 && (p2 - p1) > (p1 - p0), "nao ha aceleracao inicial: %.2f depois %.2f", p1 - p0, p2 - p1);
  }
  // seta segurada: o alvo avanca 1 fileira (unit) a cada 90 ms por 2 s; a lacuna fica curta e, solta a seta, para rapido
  {
    const float row = 300; ui::Glide g; float pos = 0, tgt = 0, worst = 0; const float dt = 1.f / 60; float next = 0.f;
    for (float t = 0; t < 2.f; t += dt) { if (t >= next) { tgt += row; next += .09f; } pos = g.step(pos, tgt, row, dt); worst = std::max(worst, tgt - pos); }
    float lag = tgt - pos; int frames = 0;
    while (tgt - pos > 1.f && frames < 120) { pos = g.step(pos, tgt, row, dt); ++frames; }  // a 1 px do alvo (ninguem ve menos)
    std::printf("seta segurada 2 s (22 fileiras): lacuna maxima %.2f fileiras, ao soltar chega a 1 px em %d ms\n", worst / row, (int)(frames * 1000 / 60));
    CHECK(worst / row < 4.f, "a rolagem ficou %.1f fileiras para tras", worst / row);
    CHECK(frames * 1000 / 60 < 450, "levou %d ms para parar depois de soltar", frames * 1000 / 60);
    (void)lag;
    // sem a aceleracao por distancia (so o tempo de perto) a lacuna seria maior: controle de que o `far` faz diferenca
    ui::Glide slow; float p = 0, t2 = 0, worstSlow = 0, nx = 0;
    for (float t = 0; t < 2.f; t += dt) { if (t >= nx) { t2 += row; nx += .09f; } p = slow.step(p, t2, row, dt, .11f, .11f); worstSlow = std::max(worstSlow, t2 - p); }
    std::printf("mesma conta sem acelerar pela distancia: lacuna maxima %.2f fileiras\n", worstSlow / row);
    CHECK(worstSlow > worst, "a aceleracao por distancia nao reduziu a lacuna");
  }
  // salto de VARIAS fileiras de uma vez (B do fim da lista): o tempo de suavizacao muda no caminho, e nunca pode passar do alvo, em nenhuma taxa
  // nem com um quadro lento no meio (achado 2 da revisao F)
  {
    const float row = 300; float worstOver = 0;
    for (int rows : {1, 3, 10, 30}) for (float fps : {15.f, 30.f, 60.f, 120.f}) for (float stall : {0.f, 0.05f, 0.1f}) {
      const float tgt = rows * row; ui::Glide g; float pos = 0; const float dt = 1.f / fps; int n = 0;
      for (float t = 0; t < 3.f; t += dt, ++n) {
        const bool slow = stall > 0 && n == (int)(0.1f * fps) + 2;  // um quadro lento no meio do movimento
        pos = g.step(pos, tgt, row, slow ? stall : dt);
        worstOver = std::max(worstOver, pos - tgt);
        CHECK(pos <= tgt + 0.01f, "repique: %d fileiras a %.0f fps, quadro lento %.2f s: passou %.2f px", rows, fps, stall, pos - tgt);
        if (pos <= tgt + 0.01f) continue;
        break;
      }
      CHECK(pos == tgt, "salto de %d fileiras a %.0f fps nao parou no alvo em 3 s (%.2f)", rows, fps, pos);
    }
    // alvo que volta para tras no meio do movimento (sobe, desce, sobe), como um B logo depois de DDDD
    for (float fps : {15.f, 30.f, 60.f}) {
      ui::Glide g; float pos = 0, tgt = 10 * row; const float dt = 1.f / fps; int n = 0; float low = 0;
      for (float t = 0; t < 3.f; t += dt, ++n) { if (n == (int)(0.15f * fps)) tgt = 0; pos = g.step(pos, tgt, row, dt); low = std::min(low, pos); }
      CHECK(low >= -0.01f, "alvo invertido a %.0f fps: foi a %.2f px (abaixo do topo)", fps, low);
    }
    std::printf("saltos de 1/3/10/30 fileiras em 15..120 qps, com quadro lento: passou do alvo no maximo %.3f px\n", worstOver);
  }
  // posicao mexida por fora (rolagem zerada) nao herda velocidade
  {
    ui::Glide g; float pos = 0; for (int i = 0; i < 10; ++i) pos = g.step(pos, 500, 100, 1.f / 60);
    pos = 0; const float after = g.step(pos, 0, 100, 1.f / 60);
    CHECK(after == 0.f, "a velocidade velha empurrou a posicao zerada: %.3f", after);
  }
  // follow(): a mesma curva por tempo
  {
    float a = 0, b = 0; for (int i = 0; i < 6; ++i) a = ui::follow(a, 1, .058f, 1.f / 60); for (int i = 0; i < 12; ++i) b = ui::follow(b, 1, .058f, 1.f / 120);
    CHECK(std::fabs(a - b) < 1e-4f, "follow depende da taxa: %.5f x %.5f", a, b);
    float legacy = 0; for (int i = 0; i < 6; ++i) legacy += (1 - legacy) * .25f;
    CHECK(std::fabs(a - legacy) < 0.01f, "follow(0,058 s) nao equivale ao 0,25 por quadro a 60: %.4f x %.4f", a, legacy);
  }
  // lista de janela
  {
    ui::ListGlide l; CHECK(l.at(3, 1) == 3.f, "a primeira vez nao abre parada");
    CHECK(l.at(4, 2) > 3.f && l.at(4, 3) < 4.f, "nao desliza de uma linha");
    CHECK(l.at(30, 4, 8.f) == 30.f, "salto grande deveria aparecer no lugar");
    float p = l.at(31, 5, 8.f); CHECK(p > 30.f && p < 31.f, "ficou parada em passo de 1 linha: %.3f", p);
    CHECK(l.at(31, 20, 8.f) == 31.f, "depois de quadros sem aparecer deveria abrir parada");
  }
  // pre-carga so quando o proximo video vai tocar (achado 6): repetir, timer "no fim do video" e timer de minutos que vence antes do fim a desligam
  {
    CHECK(playback::nextWillPlay(false, false, false, 0, 20), "sem repetir nem timer deveria pre-carregar");
    CHECK(!playback::nextWillPlay(true, false, false, 0, 20), "com repetir ligado nao deveria pre-carregar");
    CHECK(!playback::nextWillPlay(false, true, true, -1, 20), "com o timer no fim do video nao deveria pre-carregar");
    CHECK(!playback::nextWillPlay(false, true, false, 12, 20), "timer de minutos que vence antes do fim nao deveria pre-carregar");
    CHECK(playback::nextWillPlay(false, true, false, 600, 20), "timer de minutos longe do fim deveria pre-carregar");
  }
  if (failures) { std::printf("%d falhas\n", failures); return 1; }
  std::printf("smooth_test: ok\n");
  return 0;
}
