#include "boot_log.h"
#include <assert.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static atomic_uint syncs;
static atomic_long elapsed_ms;
static atomic_int realtime;
static int notify_sync;
static struct timespec epoch;
int __real_fsync(int fd);
int __wrap_fsync(int fd){
    int result=__real_fsync(fd);
    ++syncs;
    if(!result && notify_sync && atomic_load(&realtime))assert(write(STDOUT_FILENO,"S",1)==1);
    return result;
}
int __real_clock_gettime(clockid_t clock,struct timespec* time);
int __wrap_clock_gettime(clockid_t clock,struct timespec* time) {
    assert(clock==CLOCK_MONOTONIC);
    if(atomic_load(&realtime))return __real_clock_gettime(clock,time);
    long ns=epoch.tv_nsec+atomic_load(&elapsed_ms)*1000000;
    *time=(struct timespec){.tv_sec=epoch.tv_sec+ns/1000000000,.tv_nsec=ns%1000000000};
    return 0;
}
int main(int argc,char** argv){
    if(argc!=3)return 2;
    assert(!__real_clock_gettime(CLOCK_MONOTONIC,&epoch));
    notify_sync=!strcmp(argv[2],"hang");
    // Keep the timer out of the immediate-stop and batch checks.
    if(!notify_sync)epoch.tv_sec+=60;
    boot_open(argv[1],"app");
    if(!strcmp(argv[2],"batch")){
        unsigned initial=syncs;
        for(int i=0;i<200;++i)boot_event("info","fixture.batch","line %d",i);
        assert(syncs==initial);
        elapsed_ms=249;boot_event("end","fixture.batch","window still open");
        assert(syncs==initial);
        elapsed_ms=250;boot_event("info","fixture.batch","next safe point");
        assert(syncs==initial+1);
        boot_event("info","fixture.batch","last ordinary line");
        boot_close();
        assert(syncs==initial+2);
        return 0;
    }
    unsigned initial=syncs;
    if(!strcmp(argv[2],"kill") || !strcmp(argv[2],"abort") || notify_sync){
        boot_event("begin","gpu.fixture-stop","previous checkpoint");
        assert(syncs==initial+1);
        boot_event("begin","network.init","ordinary stage before abrupt stop");
        assert(syncs==initial+1);
        assert(write(STDOUT_FILENO,"R",1)==1);
        if(!strcmp(argv[2],"abort"))abort();
        if(notify_sync)atomic_store(&realtime,1);
        for(;;)pause();
    }
    if(!strcmp(argv[2],"error"))boot_event("error","fixture.stop","failed before abrupt exit");
    else if(!strcmp(argv[2],"display"))boot_event("detect","display.fixture-stop","mode saved before abrupt exit");
    else boot_event("begin","gpu.fixture-stop","saved before abrupt stop; no normal close");
    assert(syncs==initial+1);
    _Exit(23);
}
