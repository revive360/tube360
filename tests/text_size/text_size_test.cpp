// Tamanho do texto (Normal / Grande / Maior): escala por layout e a preferência no settings.txt, com o `large_text=on` antigo.
// Build: g++ -std=c++20 -Iclient/src tests/text_size/text_size_test.cpp   (ou tests/text_size/run.py)
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <unistd.h>
#include "display_layout.hpp"
#include "settings.hpp"
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FALHOU: %s (linha %d)\n", #c, __LINE__); ++fails; } } while (0)
static bool near(float a, float b) { return std::fabs(a - b) < 1e-4f; }
int main() {
  // Tela larga: Normal não é "large"; Grande e Maior são, e a fonte cresce 1,25x e 1,5x sobre o piso de 19 px.
  for (int size = 0; size <= 2; ++size) {
    auto l = display::layout(1280, 720, size);
    CHECK(l.textSize == size && l.large == (size > 0) && !l.sd && near(l.fontScale, size == 0 ? 1.f : size == 1 ? 1.25f : 1.5f));
    CHECK(l.columns(4) == (size == 0 ? 4 : 3));
  }
  // O bool antigo continua valendo como Normal/Grande.
  CHECK(display::layout(1280, 720, true).textSize == 1 && display::layout(1280, 720, false).textSize == 0);
  // 1080p só muda a nitidez, nunca o layout lógico.
  CHECK(display::layout(1920, 1080, 2).large && near(display::layout(1920, 1080, 2).fontScale, 1.5f) && near(display::layout(1920, 1080, 2).scale, 1.5f));
  // TV SD (480p): nunca Normal; o padrão é Grande (1,5x porque o canvas vai a 0,6x) e o Maior sobe um passo.
  CHECK(display::layout(640, 480, 0).textSize == 1 && display::layout(640, 480, 1).textSize == 1 && display::layout(640, 480, 2).textSize == 2);
  CHECK(near(display::layout(640, 480, 0).fontScale, 1.5f) && near(display::layout(640, 480, 1).fontScale, 1.5f) && near(display::layout(640, 480, 2).fontScale, 1.75f));
  CHECK(display::layout(640, 480, 0).large && display::layout(640, 480, 0).narrow && display::layout(640, 576, 0, 4.f / 3).textSize == 1);
  // valor fora da faixa não passa
  CHECK(display::layout(1280, 720, 9).textSize == 2 && display::layout(1280, 720, -3).textSize == 0);

  // settings.txt
  auto root = std::filesystem::temp_directory_path() / ("tube360-textsize-" + std::to_string(::getpid()));
  std::filesystem::create_directory(root);
  const std::string dir = root.string() + "/";
  auto write = [&](const char* text) { std::ofstream(dir + "settings.txt") << text; };
  auto load = [&]() { Settings s; s.load(dir); return s.textSize; };
  for (int size = 0; size <= 2; ++size) {
    Settings s; s.textSize = size; CHECK(s.save(dir));
    Settings back; back.load(dir); CHECK(back.textSize == size);
  }
  { Settings s; s.textSize = 2; s.save(dir); std::ifstream in(dir + "settings.txt"); std::string all((std::istreambuf_iterator<char>(in)), {});
    CHECK(all.find("text_size=2\n") != std::string::npos && all.find("large_text=on\n") != std::string::npos);  // quem volta a uma versão antiga continua com o texto grande
    Settings n; n.textSize = 0; n.save(dir); std::ifstream in2(dir + "settings.txt"); std::string off((std::istreambuf_iterator<char>(in2)), {});
    CHECK(off.find("text_size=0\n") != std::string::npos && off.find("large_text=off\n") != std::string::npos); }
  // arquivo da 0.4 e anteriores: só large_text (liga/desliga)
  write("lang=pt\nlarge_text=on\n"); CHECK(load() == 1);
  write("lang=pt\nlarge_text=off\n"); CHECK(load() == 0);
  write("lang=pt\n"); CHECK(load() == 0);
  // text_size manda quando existe, em qualquer ordem
  write("large_text=on\ntext_size=0\n"); CHECK(load() == 0);
  write("text_size=2\nlarge_text=off\n"); CHECK(load() == 2);
  write("large_text=on\ntext_size=2\n"); CHECK(load() == 2);
  // inválido: ignora e cai no legado (ou no padrão)
  write("text_size=9\n"); CHECK(load() == 0);
  write("text_size=abc\nlarge_text=on\n"); CHECK(load() == 1);
  write("text_size=-1\n"); CHECK(load() == 0);
  std::filesystem::remove_all(root);
  std::printf(fails ? "%d falhas\n" : "text_size: ok\n", fails);
  return fails != 0;
}
