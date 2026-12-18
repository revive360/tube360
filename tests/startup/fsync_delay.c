// LD_PRELOAD de medição: cada fsync leva SYNC_DELAY_MS a mais e é contado em SYNC_COUNT_FILE. Modela o disco do console, onde o fsync do log
// de boot custa ~22 ms por chamada (boot-app.log de 2026-12-08), sem o qual o PC (NVMe) esconde o custo.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
static int count;
static void report(void){const char* f=getenv("SYNC_COUNT_FILE");if(!f)return;FILE* o=fopen(f,"w");if(o){fprintf(o,"%d\n",count);fclose(o);}}
int fsync(int fd){
    static int (*real)(int);
    if(!real){real=(int(*)(int))dlsym(RTLD_NEXT,"fsync");atexit(report);}
    const char* d=getenv("SYNC_DELAY_MS");
    if(d){struct timespec t={0,atoi(d)*1000000L};nanosleep(&t,NULL);}
    count++;
    return real(fd);
}
