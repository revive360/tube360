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
  // Perfis e alturas escolhidos pela pessoa não são limitados pela saída.
  for (int mode : {FAST, DETAIL, FIXED480, FIXED360, FIXED240, FIXED144})
    if (sourceCeiling(720, mode, 480) != 720) { std::printf("FAIL modo %s foi limitado\n", modeName(mode)); return 1; }
  std::printf("PASS source ceiling: only Automatic on an SD framebuffer is capped at 480p\n");
  return 0;
}
