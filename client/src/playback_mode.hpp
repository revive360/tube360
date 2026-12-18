#pragma once
#include <algorithm>
#include <array>
#include "quality_label.hpp"
#include <cstring>

namespace playback {
enum Mode { AUTO, FAST, DETAIL, FIXED720, FIXED480, FIXED360, FIXED240, FIXED144, COUNT };
inline bool manual(int mode){return mode>=FIXED720 && mode<COUNT;}
inline int fixedHeight(int mode){return mode==FIXED720?720:mode==FIXED480?480:mode==FIXED360?360:mode==FIXED240?240:mode==FIXED144?144:0;}
inline int ceiling(int mode) { return manual(mode)?fixedHeight(mode):mode == FAST ? 720 : 1080; }
inline int rate(int mode) { return mode == DETAIL || manual(mode) ? 30 : 60; }
// Teto da fonte no Automático em framebuffer SD (480i/480p/576): 720p/1080p seriam reduzidos para 640x480 e cada troca de degrau
// reabre o vídeo (imagem parada, áudio seguindo). Perfis e alturas escolhidos pela pessoa não mudam; saída desconhecida (0) não limita.
constexpr int sourceCeiling(int quality,int mode,int outputHeight) {
  return mode==AUTO && outputHeight>0 && outputHeight<=576 ? std::min(quality,480) : quality;
}
// Fonte dentro do teto pelo lado menor: o Short 480x854 é 480p como o 854x480. Pela altura o Short caía para 240x426 na saída SD.
constexpr bool withinCeiling(int width,int height,int ceiling) {
  return (width>0 && height>0 ? std::min(width,height) : height)<=ceiling;
}
// A pré-carga do próximo vídeo só vale se ele vai tocar: com "repetir" o fim repete o atual; o timer "no fim do vídeo" desliga depois dele e o de minutos
// que vence antes do fim também (`sleepSeconds` restantes contra `videoLeft` segundos de vídeo).
constexpr bool nextWillPlay(bool loop, bool sleepActive, bool sleepAtEnd, double sleepSeconds, double videoLeft) {
  return !loop && !(sleepActive && (sleepAtEnd || sleepSeconds <= videoLeft));
}
inline const char* modeName(int mode){static const char* names[]={"auto","720p60","1080p30","720p30","480p","360p","240p","144p"};return mode>=0 && mode<COUNT?names[mode]:names[AUTO];}
inline int modeFromName(const char* name){for(int i=0;i<COUNT;++i)if(!std::strcmp(name,modeName(i)))return i;return AUTO;}
inline unsigned offeredMode(int height,double fps,int width=0){
  unsigned out=1u<<AUTO;
  if(labelHeight(width,height)==720 && fps>30.1)out|=1u<<FAST;
  if(labelHeight(width,height)==1080 && fps>0 && fps<=30.1)out|=1u<<DETAIL;
  // 720p30 é uma fonte própria (itag 136): o 720p60 continua no perfil FAST e não aparece como 720p30.
  for(int i=FIXED720;i<COUNT;++i)if(fixedHeight(i)==height && (i!=FIXED720 || (fps>0 && fps<=30.1)))out|=1u<<i;
  return out;
}
struct QualityChoices {
  std::array<int,COUNT> modes{};int count=0;
  explicit QualityChoices(unsigned mask=(1u<<COUNT)-1){assign(mask);}
  void assign(unsigned mask){count=0;mask|=1u<<AUTO;for(int i=0;i<COUNT;++i)if(mask&(1u<<i))modes[count++]=i;}
  int index(int mode)const{for(int i=0;i<count;++i)if(modes[i]==mode)return i;return 0;}
  int cycle(int mode,int direction)const{return modes[(index(mode)+direction+count)%count];}
};
}
