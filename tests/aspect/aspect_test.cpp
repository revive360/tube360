// Formato da tela em SD (issue #43): proporção física do painel, pixel não quadrado, opção manual Auto/16:9/4:3 e vídeo em faixa ou cheio.
// Tudo sobre as funções puras de display_layout.hpp e sobre as chaves de settings.hpp; o app real é exercitado por client/src/yt/tests/aspect/run.py.
#include "display_layout.hpp"
#include "settings.hpp"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>

using display::AspectMode;
int checks = 0;
void check(bool value, const char* message) { ++checks; if (!value) { std::cerr << "FAIL " << message << '\n'; std::exit(1); } }
bool near(float a, float b, float eps = .01f) { return std::abs(a - b) < eps; }

// O que o app faz com um framebuffer `w`x`h`, o que o painel informa e a escolha do usuário (a mesma conta de gfx::updatePixelAspect e main.cpp).
struct Screen {
  unsigned w, h; float aspect, pixel; display::Layout layout;
  Screen(unsigned width, unsigned height, float panel, AspectMode mode = AspectMode::Auto, int textSize = 0)
      : w(width), h(height), aspect(display::effectiveAspect(mode, panel, width, height)), pixel(display::pixelAspectOf(aspect, width, height)),
        layout(display::layout(width, height, textSize, aspect)) {}
  // Retângulo do vídeo no framebuffer (tela inteira, como o player).
  display::VideoRect video(float sw, float sh, bool fill = false) const { return display::videoRect(float(w), float(h), sw, sh, fill, pixel); }
  // Proporção física do vídeo na tela: largura física / altura física.
  float shown(const display::VideoRect& r) const { return r.w * pixel / r.h; }
};

int main(int argc, char** argv) {
  // 1. 640x480 com painel "normal": pixel quadrado, interface 4:3, vídeo 16:9 com 60 px de faixa e vídeo 4:3 cheio.
  {
    Screen tv(640, 480, 4.f / 3);
    check(near(tv.pixel, 1) && near(tv.aspect, 4.f / 3), "640x480 on a normal panel has square pixels");
    check(near(tv.layout.width, 960) && tv.layout.narrow && tv.layout.sd && tv.layout.large, "normal panel gets the 960x720 narrow layout");
    check(near(tv.layout.scale, tv.layout.scaleX), "square pixel: the interface scales evenly on both axes");
    auto wide = tv.video(1280, 720);
    check(near(wide.x, 0) && near(wide.y, 60) && near(wide.w, 640) && near(wide.h, 360), "16:9 video on a 4:3 TV: bars above and below, not squeezed");
    check(near(tv.shown(wide), 16.f / 9), "16:9 video keeps 16:9 on a 4:3 TV");
    auto narrow = tv.video(640, 480);
    check(near(narrow.x, 0) && near(narrow.y, 0) && near(narrow.w, 640) && near(narrow.h, 480), "4:3 video fills a 4:3 TV");
    auto cinema = tv.video(2560, 1080);
    check(near(tv.shown(cinema), 2560.f / 1080) && cinema.y > 60, "21:9 video gets deeper bars, still undistorted");
    auto fill = tv.video(1280, 720, true);
    check(near(fill.u0, .125f) && near(fill.u1, .875f) && near(fill.v0, 0) && near(fill.v1, 1), "fill crops the 16:9 sides without stretching");
  }
  // 2. 480i com pixel não quadrado: o raster 720x480 do NTSC e o 720x576 do PAL, painel normal e widescreen.
  {
    Screen ntsc(720, 480, 4.f / 3), ntscWide(720, 480, 16.f / 9), pal(720, 576, 4.f / 3), palWide(720, 576, 16.f / 9);
    check(near(ntsc.pixel, 8.f / 9, .001f) && near(ntscWide.pixel, 32.f / 27, .001f), "NTSC 480i pixel is 8:9 on 4:3 and 32:27 on 16:9");
    check(near(pal.pixel, 16.f / 15, .001f) && near(palWide.pixel, 64.f / 45, .001f), "PAL 576i pixel is 16:15 on 4:3 and 64:45 on 16:9");
    for (const Screen* s : {&ntsc, &ntscWide, &pal, &palWide}) {
      check(near(s->layout.scaleX * s->pixel, s->layout.scale, .001f), "non-square pixel: the interface keeps square physical units");
      auto sixteenNine = s->video(1280, 720), fourThree = s->video(640, 480);
      check(near(s->shown(sixteenNine), 16.f / 9) && near(s->shown(fourThree), 4.f / 3), "non-square pixel: both video shapes keep their aspect on screen");
    }
    auto bars = ntsc.video(1280, 720);
    check(near(bars.x, 0) && near(bars.y, 60) && near(bars.w, 720) && near(bars.h, 360), "16:9 video on NTSC 4:3 leaves 60-line bars");
    auto full = ntscWide.video(1280, 720);
    check(near(full.x, 0) && near(full.y, 0) && near(full.w, 720) && near(full.h, 480), "16:9 video on NTSC widescreen fills the frame");
    auto side = ntscWide.video(640, 480);
    check(near(side.x, 90) && near(side.w, 540) && near(side.h, 480), "4:3 video on NTSC widescreen is pillarboxed");
  }
  // 3. 640x480 com painel widescreen (anamórfico): pixel largo; o 16:9 enche o quadro e o 4:3 ganha barras laterais.
  {
    Screen wide(640, 480, 16.f / 9);
    check(near(wide.pixel, 4.f / 3) && near(wide.layout.width, 1280) && !wide.layout.narrow, "widescreen panel on 640x480: wide pixel and the 1280x720 layout");
    auto sixteenNine = wide.video(1280, 720), fourThree = wide.video(640, 480);
    check(near(sixteenNine.w, 640) && near(sixteenNine.h, 480), "16:9 video fills an anamorphic 640x480");
    check(near(fourThree.w, 480) && near(fourThree.x, 80) && near(wide.shown(fourThree), 4.f / 3), "4:3 video is pillarboxed on a widescreen panel");
    check(near(wide.layout.scaleX * wide.pixel, wide.layout.scale, .001f), "anamorphic: the interface keeps square physical units");
  }
  // 4. VGA 4:3: 640x480 a partir de 1024x768 (raster 4:3) e monitor 5:4 (1280x1024).
  {
    Screen vga(640, 480, 1024.f / 768), monitor(640, 480, 1280.f / 1024);
    check(near(vga.pixel, 1) && near(vga.layout.width, 960), "VGA 4:3 behaves like a normal TV");
    check(near(monitor.pixel, 1.25f * 480 / 640) && near(monitor.shown(monitor.video(1280, 720)), 16.f / 9), "5:4 monitor: narrow pixel, 16:9 video still 16:9");
    check(monitor.video(1280, 720).h < vga.video(1280, 720).h, "5:4 monitor needs deeper bars than 4:3");
  }
  // 5. Opção manual: Auto segue o painel; 16:9 e 4:3 mandam em SD e são ignoradas em HD.
  {
    for (float panel : {0.f, 4.f / 3, 16.f / 9}) {
      check(near(display::effectiveAspect(AspectMode::Auto, panel, 640, 480), panel), "Auto follows the panel");
      check(near(display::effectiveAspect(AspectMode::Wide, panel, 640, 480), 16.f / 9), "16:9 overrides the panel in SD");
      check(near(display::effectiveAspect(AspectMode::Standard, panel, 640, 480), 4.f / 3), "4:3 overrides the panel in SD");
      check(near(display::effectiveAspect(AspectMode::Wide, panel, 1280, 720), panel) && near(display::effectiveAspect(AspectMode::Standard, panel, 1920, 1080), panel),
            "manual choice never touches an HD framebuffer");
    }
    check(near(display::effectiveAspect(AspectMode::Wide, 4.f / 3, 640, 576), 16.f / 9) && near(display::effectiveAspect(AspectMode::Wide, 4.f / 3, 640, 577), 4.f / 3), "SD means up to 576 lines");
    // Painel mente "normal" mas a TV mostra o quadro numa janela 16:9 (issue #43): 16:9 corrige a conta.
    Screen lying(640, 480, 4.f / 3, AspectMode::Wide);
    check(near(lying.pixel, 4.f / 3) && near(lying.layout.width, 1280), "panel says normal, user picks 16:9: wide pixel and layout");
    check(near(lying.video(1280, 720).w, 640) && near(lying.video(1280, 720).h, 480), "after picking 16:9 the 16:9 video fills the 16:9 window");
    // Painel diz widescreen numa tela 4:3: 4:3 desfaz o pixel largo.
    Screen mistaken(864, 480, 16.f / 9, AspectMode::Standard);
    check(near(mistaken.aspect, 4.f / 3) && near(mistaken.pixel, 4.f / 3 * 480 / 864) && near(mistaken.layout.width, 960), "panel says widescreen, user picks 4:3");
    check(near(mistaken.layout.scaleX * mistaken.pixel, mistaken.layout.scale, .001f), "4:3 forced on 864x480 keeps square physical units");
    check(display::aspectMode(0) == AspectMode::Auto && display::aspectMode(1) == AspectMode::Wide && display::aspectMode(2) == AspectMode::Standard &&
          display::aspectMode(3) == AspectMode::Auto && display::aspectMode(-1) == AspectMode::Auto, "aspectMode maps unknown values to Auto");
  }
  // 6. HD intacto: o mesmo que antes da opção, em todos os formatos de quadro.
  {
    for (auto [w, h] : {std::pair{1280u, 720u}, std::pair{1920u, 1080u}}) {
      Screen hd(w, h, 0);
      check(near(hd.pixel, 1) && near(hd.layout.width, 1280) && near(hd.layout.scale, hd.layout.scaleX), "HD frame is unchanged");
      auto sixteenNine = hd.video(1280, 720), fourThree = hd.video(640, 480);
      check(near(sixteenNine.w, w) && near(sixteenNine.h, h) && near(fourThree.h, h) && near(fourThree.w, h * 4.f / 3), "HD video: 16:9 fills, 4:3 pillarboxed");
    }
  }
  // 7. A chave de configuração: grava, relê e cai em Auto quando ausente ou inválida.
  {
    std::string dir = (std::filesystem::temp_directory_path() / "tube360-aspect-XXXXXX").string();
    std::vector<char> path(dir.begin(), dir.end()); path.push_back(0);
    check(mkdtemp(path.data()), "isolated settings directory"); dir = std::string(path.data()) + "/";
    Settings s; check(s.displayAspect == AspectMode::Auto, "default is Auto");
    for (auto mode : {AspectMode::Wide, AspectMode::Standard, AspectMode::Auto}) {
      s.displayAspect = mode; check(s.save(dir), "save"); Settings loaded; loaded.load(dir);
      check(loaded.displayAspect == mode, "display_aspect survives a restart");
    }
    for (const char* bad : {"21:9", "", "wide", "16:9 ", "4:3x"}) {
      { std::ofstream out(dir + "settings.txt"); out << "lang=pt\ndisplay_aspect=" << bad << "\ntext_size=1\n"; }
      Settings loaded; loaded.load(dir);
      bool fine = std::string(bad) == "16:9 " ? loaded.displayAspect == AspectMode::Wide : loaded.displayAspect == AspectMode::Auto;  // o espaço final é aparado
      check(fine && loaded.textSize == 1, "invalid display_aspect falls back to Auto without hurting other keys");
    }
    { std::ofstream out(dir + "settings.txt"); out << "lang=pt\ntext_size=2\n"; }
    Settings absent; absent.load(dir); check(absent.displayAspect == AspectMode::Auto && absent.textSize == 2, "missing key keeps Auto");
    { std::ofstream out(dir + "settings.txt"); out << "display_aspect=16:9\n"; }
    Settings once; once.load(dir); check(once.displayAspect == AspectMode::Wide, "16:9 is read"); { std::ofstream out(dir + "settings.txt"); out << "display_aspect=4:3\n"; }
    once.load(dir); check(once.displayAspect == AspectMode::Standard, "4:3 is read");
    std::filesystem::remove_all(dir);
  }
  // 8. Todo texto novo existe nos quatro idiomas.
  for (auto key : {i18n::Key::SettingScreenShape, i18n::Key::ScreenShapeAuto, i18n::Key::ScreenShapeWide, i18n::Key::ScreenShapeStandard, i18n::Key::ScreenShapeHelp})
    for (auto lang : {i18n::Lang::EN, i18n::Lang::PT, i18n::Lang::ES, i18n::Lang::AR}) check(i18n::get(lang, key)[0] != 0, "screen shape text in every language");
  (void)argc; (void)argv;
  std::cout << checks << " checks passed\n";
}
