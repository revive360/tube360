// The storage worker finishes its probe only after the main thread entered Vulkan, which never returns.
// BOOT_TEST_STORAGE=late: statvfs waits for Vulkan; enospc: the write probe waits for Vulkan and then fails with ENOSPC.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include <vulkan/vulkan.h>

static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t gpu_entered=PTHREAD_COND_INITIALIZER;
static int in_gpu;

static int mode(const char* name) { const char* value=getenv("BOOT_TEST_STORAGE"); return value && !strcmp(value,name); }
static void wait_gpu(void) {
    pthread_mutex_lock(&lock);
    while(!in_gpu)pthread_cond_wait(&gpu_entered,&lock);
    pthread_mutex_unlock(&lock);
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreateInstance(const VkInstanceCreateInfo* create,
                                                const VkAllocationCallbacks* allocator,
                                                VkInstance* instance) {
    (void)create;(void)allocator;(void)instance;
    pthread_mutex_lock(&lock);
    in_gpu=1;
    pthread_cond_broadcast(&gpu_entered);
    pthread_mutex_unlock(&lock);
    int fd=atoi(getenv("BOOT_TEST_READY_FD"));
    if(write(fd,"R",1)!=1)_Exit(2);
    for(;;)pause();
}

int statvfs(const char* path,struct statvfs* volume) {
    int (*real)(const char*,struct statvfs*)=dlsym(RTLD_NEXT,"statvfs");
    if(mode("late"))wait_gpu();
    return real(path,volume);
}
int statvfs64(const char* path,struct statvfs64* volume) {
    int (*real)(const char*,struct statvfs64*)=dlsym(RTLD_NEXT,"statvfs64");
    if(mode("late"))wait_gpu();
    return real(path,volume);
}

static int probe(const char* path) {
    if(!mode("enospc") || !strstr(path,".startup-write-test"))return 0;
    wait_gpu();
    errno=ENOSPC;
    return 1;
}
int open(const char* path,int flags,...) {
    int (*real)(const char*,int,...)=dlsym(RTLD_NEXT,"open");
    mode_t permissions=0;
    if(flags & O_CREAT){va_list args;va_start(args,flags);permissions=(mode_t)va_arg(args,int);va_end(args);}
    if(probe(path))return -1;
    return real(path,flags,permissions);
}
int open64(const char* path,int flags,...) {
    int (*real)(const char*,int,...)=dlsym(RTLD_NEXT,"open64");
    mode_t permissions=0;
    if(flags & O_CREAT){va_list args;va_start(args,flags);permissions=(mode_t)va_arg(args,int);va_end(args);}
    if(probe(path))return -1;
    return real(path,flags,permissions);
}
