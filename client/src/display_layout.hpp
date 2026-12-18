#pragma once
#include <algorithm>
#include <cmath>

namespace display {
// Formato da tela (Configurações): Auto segue o que o painel do console informa; Wide e Standard valem quando o painel mente
// (a TV mostra o quadro 640x480 numa janela 16:9, ou o painel diz widescreen numa tela 4:3).
enum class AspectMode { Auto = 0, Wide = 1, Standard = 2 };
inline AspectMode aspectMode(int value) { return value == 1 ? AspectMode::Wide : value == 2 ? AspectMode::Standard : AspectMode::Auto; }
// Proporção física (largura/altura) da tela em que o framebuffer `width`x`height` aparece. `panel` é o que o console informa (0 = nada).
// A escolha manual só vale em SD (até 576 linhas): em HD o xsdk já escolhe o quadro e a barra de acordo com o painel.
inline float effectiveAspect(AspectMode mode, float panel, unsigned width, unsigned height) {
  if (mode != AspectMode::Auto && width && height && height <= 576) return mode == AspectMode::Wide ? 16.f / 9 : 4.f / 3;
  return panel;
}
// Largura/altura física de um pixel do framebuffer (1 = quadrado) para uma tela de proporção `aspect`.
inline float pixelAspectOf(float aspect, unsigned width, unsigned height) {
  return aspect > 0 && width && height ? aspect * height / width : 1.f;
}
struct Layout {
  float width = 1280, scale = 1, scaleX = 1, insetX = 0, insetY = 0;
  bool sd = false, narrow = false, large = false;
  int textSize = 0;       // tamanho de texto em uso: 0 Normal, 1 Grande, 2 Maior (a TV SD nunca fica em Normal)
  float fontScale = 1;    // multiplicador das fontes de texto (as de marca e título grande ficam fora)
  int columns(int preferred) const { return narrow ? 2 : large ? std::min(3, preferred) : preferred; }
};
// Normal 1x; Grande e Maior crescem sobre o piso de 19 px. Na TV SD o canvas vai a 0,6x (480p): o mínimo é Grande e o Maior sobe um passo.
inline float fontScale(int textSize, bool sd) {
  static constexpr float wide[] = {1.f, 1.25f, 1.5f}, narrow[] = {1.5f, 1.5f, 1.75f};
  textSize = std::clamp(textSize, 0, 2);
  return sd ? narrow[textSize] : wide[textSize];
}
// `textSize` aceita bool (false/true = Normal/Grande) como antes.
inline Layout layout(unsigned width, unsigned height, int textSize = 0,float outputAspect = 0) {
  Layout out;
  if (!width || !height) return out;
  // PAL/NTSC podem usar pixels não quadrados; o painel informa o aspecto físico.
  out.width = outputAspect>0 ? outputAspect*720 : float(width)*720/height;
  out.sd = height <= 576; out.narrow = out.width < 1100;
  out.textSize = std::clamp(textSize, 0, 2);
  if (out.sd) out.textSize = std::max(out.textSize, 1);
  out.large = out.textSize > 0; out.fontScale = fontScale(out.textSize, out.sd);
  out.scale = height / 720.f;
  out.scaleX = width/out.width;
  // 5% em cada borda protege texto e foco do overscan; vídeo continua usando a tela inteira.
  if (out.sd) { out.scale *= .9f; out.scaleX *= .9f; out.insetX = width * .05f; out.insetY = height * .05f; }
  return out;
}
struct VideoRect { float x, y, w, h, u0 = 0, v0 = 0, u1 = 1, v1 = 1; };
// Painel de comentários à direita (ou à esquerda no árabe) e o vídeo encolhido ao lado: o Short inteiro em 9:16, o vídeo normal em 16:9.
// Tudo em coordenadas lógicas do canvas de 720 (o recuo de overscan da TV SD já está em `Layout`). O vídeo normal recebe `vy` ao ser
// desenhado, porque a altura do título embaixo dele muda com o tamanho do texto.
struct CommentsLayout {
  float x = 0, y = 24, w = 0, h = 672;  // painel
  float vx = 0, vy = 0, vw = 0, vh = 0;  // vídeo (Short: caixa 9:16; vídeo normal: caixa 16:9)
  bool shortForm = false;
};
inline CommentsLayout commentsLayout(float width, bool shortForm, bool rtl = false) {
  constexpr float M = 24;
  const bool narrow = width < 1100;
  CommentsLayout c; c.shortForm = shortForm;
  if (shortForm) {
    c.vh = narrow ? 560 : 720; c.vw = std::floor(c.vh * 9 / 16); c.vy = (720 - c.vh) / 2;
    c.w = std::min(735.f, width - c.vw - 3 * M); c.x = width - M - c.w;
    c.vx = std::max(M, c.x - (narrow ? M : 32) - c.vw);
  } else {
    c.w = narrow ? 560.f : 600.f; c.x = width - M - c.w;
    c.vx = 32; c.vw = c.x - M - c.vx; c.vh = std::floor(c.vw * 9 / 16); c.vy = (720 - c.vh) / 2;
  }
  if (rtl) { c.x = width - c.x - c.w; c.vx = width - c.vx - c.vw; }
  return c;
}
// Afastamento, em texels da fonte, das quatro leituras bilineares da luma ao reduzir `ratio` (fonte/saída) vezes.
// 1:1 fica em bilinear puro; em 1,5 (1080p→720p) são 0,45 (eram 0,375 fixos); acima disso cresce 0,3 por vez, até 0,9.
inline float downscaleTap(float ratio) {
  return ratio <= 1.5f ? std::max(0.f, .9f * (ratio - 1)) : std::min(.9f, .3f * ratio);
}
// `pixelAspect` é largura/altura física de cada pixel do framebuffer (1 = quadrado): o vídeo conserva a proporção na tela, não no framebuffer.
inline VideoRect videoRect(float w, float h, float sourceW, float sourceH, bool fill, float pixelAspect = 1) {
  if (sourceW <= 0 || sourceH <= 0) return {0, 0, w, h};
  if (!(pixelAspect > 0)) pixelAspect = 1;
  float boxW = w * pixelAspect;
  float scale = std::min(boxW / sourceW, h / sourceH);
  if (!fill) return {(boxW-sourceW*scale)/2/pixelAspect, (h-sourceH*scale)/2, sourceW*scale/pixelAspect, sourceH*scale};
  scale = std::max(boxW / sourceW, h / sourceH);
  float u = boxW / (sourceW*scale), v = h / (sourceH*scale);
  return {0, 0, w, h, (1-u)/2, (1-v)/2, (1+u)/2, (1+v)/2};
}
}
