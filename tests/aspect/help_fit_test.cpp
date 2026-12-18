// A ajuda da linha "Formato da tela" (id 23) cabe inteira nas duas linhas do rodapé das Configurações, sem reticências, em todos os
// idiomas, tamanhos de texto e saídas (720p, 1080p, 480 4:3 e 480 largo, com a escolha manual 16:9/4:3). Mede com as mesmas fontes,
// o mesmo layout (display::layout, como o loadDisplay de main.cpp) e a mesma quebra (gfx::wrap, largura W-X0-64) do desenho real.
// Os avisos de armazenamento também cabem inteiros em duas linhas.
// Uso: help-fit-test <pasta client/assets>
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#undef STB_TRUETYPE_IMPLEMENTATION
#include "gfx.hpp"
#include "i18n.hpp"
using gfx::Color;
using gfx::rgb;
#include "ui_theme.hpp"
#include "display_layout.hpp"
#include <iostream>

int checks = 0, fails = 0;
void check(bool value, const std::string& name) { ++checks; if (!value) { ++fails; std::cerr << "FAIL " << name << '\n'; } }
int main(int argc, char** argv) {
  if (argc != 2) return 2;
  if (!SDL_Init(SDL_INIT_VIDEO)) { std::cerr << "SDL\n"; return 1; }
  gfx::Gfx g;
  if (!gfx::init(g, 1280, 720, "help fit")) { std::cerr << "Vulkan\n"; return 1; }
  const std::string assets = std::string(argv[1]) + "/";
  struct Out { unsigned w, h; float aspect; const char* name; };
  // 480: 640x480 (painel 4:3) e 864x480 (painel largo); a escolha manual troca o aspecto efetivo. HD: o painel manda.
  const Out outs[] = {{1280, 720, 16.f / 9, "720p"}, {1920, 1080, 16.f / 9, "1080p"}, {640, 480, 4.f / 3, "480 4:3"},
                      {640, 480, 16.f / 9, "480 4:3 manual 16:9"}, {864, 480, 16.f / 9, "480 largo"}, {864, 480, 4.f / 3, "480 largo manual 4:3"}};
  const i18n::Lang langs[] = {i18n::Lang::PT, i18n::Lang::EN, i18n::Lang::ES, i18n::Lang::AR};
  for (const auto& o : outs) for (int size = 0; size <= 2; ++size) {
    auto layout = display::layout(o.w, o.h, size, o.aspect);
    g.scale = layout.scale;
    const float px = 19 * (layout.large ? layout.fontScale : 1.f);  // F_SMALL = inter-400 19 px, escalada como no loadDisplay
    if (!gfx::loadFonts(g, assets, {{"inter-400.ttf", px}, {"inter-400.ttf", px}})) { std::cerr << "fontes\n"; return 1; }
    const float width = layout.width - ui::X0 - 64;
    for (auto lang : langs) {
      g.rtlText = i18n::rtl(lang);
      const std::string help = i18n::get(lang, i18n::Key::ScreenShapeHelp);
      const auto all = gfx::wrap(g, ui::F_SMALL, help, width, 99);
      const auto shown = gfx::wrap(g, ui::F_SMALL, help, width, 2);
      std::string tag = std::string(o.name) + " texto " + std::to_string(layout.textSize) + " " + i18n::code(lang);
      check(all.size() <= 2 && shown == all, "ajuda da linha 23 inteira em duas linhas: " + tag + " (" + std::to_string(all.size()) + " linhas)");
      if (all.size() > 2 || shown != all) for (const auto& line : shown) std::cerr << "   | " << line << '\n';
      for (auto key : {i18n::Key::StorageFull, i18n::Key::StorageWriteFailed, i18n::Key::StorageUsb}) {
        std::string warning = i18n::get(lang, key);
        float toastWidth = layout.width - 100;
        auto lines = gfx::wrap(g, ui::F_BODY, warning, toastWidth, 99);
        check(!warning.empty() && lines.size() <= 2 && lines == gfx::wrap(g, ui::F_BODY, warning, toastWidth, 2),
              "aviso de armazenamento inteiro em duas linhas: " + tag + " " + warning);
      }
    }
  }
  std::cout << checks << " verificações, " << fails << " falha(s)\n";
  SDL_Quit();
  return fails ? 1 : 0;
}
