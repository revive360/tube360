// Quantos fsync o boot_log faz num trecho de display/GPU parecido com o do console (log real de 2026-12-08):
// o laço de escritas de superfície repete o mesmo `begin` dezenas de vezes; só o primeiro precisa estar em disco.
#include "boot_log.h"
#include <assert.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static atomic_uint syncs;
int __real_fsync(int fd);
int __wrap_fsync(int fd){++syncs;return __real_fsync(fd);}
int __real_clock_gettime(clockid_t clock,struct timespec* time);
static struct timespec epoch;
int __wrap_clock_gettime(clockid_t clock,struct timespec* time){  // relógio parado: nenhum prazo de 250 ms vence durante a contagem
    (void)clock;*time=epoch;return 0;
}
static unsigned mark(void){return atomic_load(&syncs);}
int main(int argc,char** argv){
    if(argc!=2)return 2;
    assert(!__real_clock_gettime(CLOCK_MONOTONIC,&epoch));
    boot_open(argv[1],"app");
    unsigned base=mark();
    boot_event("begin","gpu.engines","VdInitializeEngines");
    assert(mark()==base+1);                       // um passo de hardware novo: o `begin` vai a disco
    boot_event("end","gpu.engines","returned");
    assert(mark()==base+1);                       // o `end` sai junto com o próximo checkpoint
    boot_event("begin","display.surface-write","MMIO");
    assert(mark()==base+2);
    boot_event("end","display.surface-write","applied");
    for(int i=0;i<40;i++){
        boot_event("begin","display.surface-write","MMIO");
        boot_event("end","display.surface-write","applied");
    }
    assert(mark()==base+2);                       // o mesmo passo repetido 40 vezes não pede mais nenhum fsync
    boot_event("begin","display.scaler-write","regs");
    assert(mark()==base+3);                       // outro passo volta a ser checkpoint...
    boot_event("begin","display.surface-write","MMIO");
    assert(mark()==base+4);                       // ...e o primeiro depois dele também
    boot_event("detect","display.raster","viewport");
    assert(mark()==base+5);                       // `detect` de display continua durável (o teste de abertura abrupta depende disso)
    boot_event("error","gpu.fixture","falhou");
    assert(mark()==base+6);                       // erro é sempre durável
    boot_event("info","home.ready","loop_ms=1");
    assert(mark()==base+6);                       // carimbo de worker/UI em `info`: nunca fsync por linha
    boot_event("begin","display.fonts","runtime");
    assert(mark()==base+7);
    boot_event("begin","settings.gpu-idle","reason=x");
    assert(mark()==base+8);                       // outro checkpoint encerra a sequência de hardware...
    boot_event("begin","display.fonts","runtime again");
    assert(mark()==base+9);                       // ...então o mesmo passo, tempo depois, volta a ser durável
    boot_close();
    FILE* f=fopen(boot_log_path(),"r");char text[8192]={0};size_t n=fread(text,1,sizeof(text)-1,f);fclose(f);(void)n;
    assert(strstr(text,"begin gpu.engines") && strstr(text,"end gpu.engines") && strstr(text,"info home.ready"));
    puts("PASS checkpoint policy");
    return 0;
}
