// Política 1080p60 (P): compilar com -DTUBE_SPREAD1080P60=1 (liga) e sem (desliga). Não precisa de FFmpeg nem de console.
#include "decode_budget.hpp"
#include <cstdio>
#include <cstdlib>
static void check(bool v,const char* why){ if(!v){std::fprintf(stderr,"FAIL %s\n",why);std::exit(1);} }
int main() {
  const bool on=playback::spread1080p60;
  for(bool full:{false,true}) {
    auto p=playback::h264Policy(1080,60,full,4,60);
    check(on ? p.threads==6 && p.spread && p.skipLoop==!full : p.threads==4 && !p.spread && !p.skipLoop,"1080p60 a 60 fps");
    p=playback::h264Policy(1080,59.94,full,4,60);check(on ? p.spread : !p.spread,"59,94 fps");
    for(int present:{0,30}){p=playback::h264Policy(1080,60,full,4,present);check(p.threads==4 && !p.spread && !p.skipLoop,"1080p60 mostrado a 30 ou desconhecido: perfil antigo");}
    p=playback::h264Policy(1080,30,full,4,60);check(p.spread && p.threads==6 && p.skipLoop==!full,"1080p30 inalterado");
    for (int present : {0,30,60}) {
      p=playback::h264Policy(720,60,full,4,present);
      check(p.threads==6 && p.spread && p.skipLoop==!full,"720p60 source profile");
      auto budget=video::decodeQueue(720,60,size_t(256)<<20,present);
      check(budget.capacity==(present>30?16:10) && budget.startup==(present>30?8:6),"720p queue follows presentation");
    }
    for(int h:{144,240,360,480,720})for(double f:{30.,60.}){p=playback::h264Policy(h,f,full,4,60);check(!p.spread || (h==720 && playback::spread720p60),"alturas menores inalteradas");}
  }
  auto q=video::decodeQueue(1080,60,size_t(256)<<20,60);
  check(on ? q.capacity==24 && q.startup==12 : q.capacity==10 && q.startup==6,"fila 1080p60");
  q=video::decodeQueue(1080,60,size_t(100)<<20,60);check(q.capacity==10,"pouca memória cai na fila padrão");
  q=video::decodeQueue(1080,30,size_t(100)<<20,60);check(q.capacity==18 && q.startup==6,"fila 1080p30 inalterada");
  std::printf("PASS policy 1080p60 on=%d\n",int(on));
}
