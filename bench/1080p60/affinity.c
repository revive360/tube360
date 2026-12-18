// Wrapper exclusivo da bancada 1080p60 (P): não altera afinidade nem política do produto.
#include <errno.h>
#include <stdatomic.h>
#include <sys/times.h>
#include <unistd.h>
#include <xsdk/thread.h>
#include <xsdk/log.h>
static atomic_uint owner;
static atomic_uint video_us, video_frames;
static unsigned worker, policy;
void ffmpeg_video_work(unsigned us, int frame) {
    atomic_fetch_add(&video_us,us);
    if (frame) atomic_fetch_add(&video_frames,1);
}
void ffmpeg_work_metrics(unsigned* us, unsigned* frames) {
    *us=atomic_exchange(&video_us,0);
    *frames=atomic_exchange(&video_frames,0);
}
static const unsigned placements[4][6] = {
    {2,4,3,5,2,4}, // Controle F33: quatro HW em dois núcleos; 5/6 repetem HW.
    {0,2,4,1,3,5}, // Um HW de cada núcleo antes de usar SMT; main fica em HW1.
    {2,3,4,5,2,4}, // Mesmo conjunto do controle, ordem agrupada por núcleo.
    {2,4,0,3,5,1}, // P: 2 workers por núcleo, UI (HW0) e áudio (HW1) por último, na ordem de pressão crescente.
};
void p60_affinity(unsigned value) { policy=value; }
void ffmpeg_workers(int active) {
    if (active) worker=0;
    atomic_store(&owner,active ? (unsigned)pthread_self() : 0);
}
int __real_pthread_create(pthread_t*,const pthread_attr_t*,void*(*)(void*),void*);
int __wrap_pthread_create(pthread_t* id,const pthread_attr_t* attr,void*(*fn)(void*),void* arg) {
    int result=__real_pthread_create(id,attr,fn,arg);
    unsigned parent=atomic_load(&owner);
    if (!result && parent && parent==(unsigned)pthread_self()) {
        unsigned hw=placements[policy][worker++ % 6];
        NTSTATUS status=xsdk_thread_place(xsdk_pthread_handle(*id),hw);
        xsdk_log_write("P60 AFFINITY worker=%u hw=%u status=%08x",worker,hw,(unsigned)status);
        if (status<0) {xsdk_log_write("P60 FAIL worker affinity");_exit(1);}
    }
    return result;
}
int rmdir(const char* path) {(void)path;errno=ENOSYS;return -1;}
clock_t times(struct tms* buf) {(void)buf;errno=ENOSYS;return (clock_t)-1;}
