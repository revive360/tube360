// Teto da fonte pelo tamanho da saída: só o Automático em framebuffer SD (<= 576 linhas) é limitado a 480p. Sem SDL.
#include "../../client/src/playback_mode.hpp"
#include <cstdio>

int main() {
  using namespace playback;
  // SD (480i/480p, 576i/p): o Automático para em 480p, mesmo com o teto normal de 720.
  static_assert(sourceCeiling(720, AUTO, 480) == 480);
  static_assert(sourceCeiling(720, AUTO, 576) == 480);
  static_assert(sourceCeiling(360, AUTO, 480) == 360);  // um teto menor do que 480 continua valendo
  // HD, saída desconhecida: política de sempre.
  static_assert(sourceCeiling(720, AUTO, 577) == 720);
  static_assert(sourceCeiling(720, AUTO, 720) == 720);
  static_assert(sourceCeiling(720, AUTO, 1080) == 720);
  static_assert(sourceCeiling(720, AUTO, 0) == 720);
  // O lado menor decide: Short 480x854 cabe em 480p, 720x1280 não; 4:3 640x480 cabe, 960x720 não; largura desconhecida usa a altura.
  static_assert(withinCeiling(480, 854, 480) && !withinCeiling(720, 1280, 480));
  static_assert(withinCeiling(640, 480, 480) && !withinCeiling(960, 720, 480) && withinCeiling(0, 480, 480) && !withinCeiling(0, 854, 480));
  // Perfis e alturas escolhidos pela pessoa não são limitados pela saída.
  for (int mode : {FAST, DETAIL, FIXED720, FIXED480, FIXED360, FIXED240, FIXED144})
    if (sourceCeiling(720, mode, 480) != 720) { std::printf("FAIL modo %s foi limitado\n", modeName(mode)); return 1; }
  std::printf("PASS source ceiling: only Automatic on an SD framebuffer is capped at 480p\n");
  return 0;
}
