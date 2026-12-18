#pragma once
#include <algorithm>
#include <cmath>

namespace playback {
inline bool source1080p30(int height,double fps) {
  return height==1080 && std::isfinite(fps) && fps>0 && fps<=30.1;
}
struct H264Policy {
  int threads;
  bool spread, skipLoop;
};
// O-player: 720p/50-60 apresentado a mais de 30 fps usa os mesmos 6 workers espalhados do 1080p30, com filtro completo.
// Previsão por escala (~13-14 ms/quadro contra 16,7), ainda NÃO medida no console (roteiro M3). Para voltar aos 4 workers
// presos em HW 2,4,3,5, troque para false.
inline constexpr bool spread720p60 = false;
inline bool source720p60(int height,double fps,int presentFps) {
  return height==720 && std::isfinite(fps) && fps>30.1 && fps<=60.1 && presentFps>30;
}
// P (1080p60, aposta de 2026-12-16): fonte 1080p com mais de 30 fps apresentada a mais de 30 fps usa o mesmo perfil do 1080p30
// (6 workers espalhados, loop filter ALL). NÃO MEDIDO no console; fica desligado até a bancada bench/1080p60 provar p95 < 16,7 ms.
#ifndef TUBE_SPREAD1080P60
#define TUBE_SPREAD1080P60 0
#endif
inline constexpr bool spread1080p60 = TUBE_SPREAD1080P60;  // -DTUBE_SPREAD1080P60=1 só para a bancada/teste
inline bool source1080p60(int height,double fps,int presentFps) {
  return height==1080 && std::isfinite(fps) && fps>30.1 && fps<=60.1 && presentFps>30;
}
// presentFps: taxa que o player apresentará (0 = desconhecida: nunca ativa o perfil 720p60).
inline H264Policy h264Policy(int height,double fps,bool fullFilter,int threads=4,int presentFps=0) {
  bool profile=source1080p30(height,fps);
  if (spread1080p60 && !profile && source1080p60(height,fps,presentFps)) return {6,true,!fullFilter};
  if (spread720p60 && !profile && source720p60(height,fps,presentFps)) return {6,true,false};
  return {profile ? 6 : threads,profile,profile && !fullFilter};
}
// F39, 137 real, máscara 7/ALL/6 FRAME/0,2,4,1,3,5. É uma previsão,
// não um gate: pressão real, falhas anteriores e banda continuam mandando.
inline constexpr double measured1080p30Ms=22.567982;
inline double projectedDecodeFraction(double measured,double pixelScale,bool nextFast1080,
                                      double nextFps,double observed1080Ms=0) {
  if (!nextFast1080) return measured*pixelScale;
  // Com a fila cheia, os workers executam durante a espera do produtor; send/receive
  // podem medir quase zero. Essa amostra não reduz o custo isolado medido no Xenon.
  double cost=std::max(measured1080p30Ms,observed1080Ms);
  return cost*nextFps/1000.0;
}
}
