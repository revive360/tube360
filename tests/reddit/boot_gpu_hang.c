// Keep the font worker in a TTF read it started after the main thread entered Vulkan.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <vulkan/vulkan.h>

static pthread_t main_thread;
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t gpu_entered=PTHREAD_COND_INITIALIZER;
static int in_gpu;

__attribute__((constructor)) static void remember_main(void) { main_thread=pthread_self(); }

VKAPI_ATTR VkResult VKAPI_CALL vkCreateInstance(const VkInstanceCreateInfo* create,
                                                const VkAllocationCallbacks* allocator,
                                                VkInstance* instance) {
    (void)create;(void)allocator;(void)instance;
    pthread_mutex_lock(&lock);
    in_gpu=1;
    pthread_cond_signal(&gpu_entered);
    pthread_mutex_unlock(&lock);
    for(;;)pause();
}

FILE* fopen(const char* path,const char* mode) {
    FILE* (*real_fopen)(const char*,const char*)=dlsym(RTLD_NEXT,"fopen");
    if(!pthread_equal(pthread_self(),main_thread) && !strcmp(mode,"rb")) {
        const char* name=strrchr(path,'/');
        if(name && !strcmp(name,"/inter-400.ttf")) {
            pthread_mutex_lock(&lock);
            while(!in_gpu)pthread_cond_wait(&gpu_entered,&lock);
            pthread_mutex_unlock(&lock);
        }
        if(name && !strcmp(name,"/inter-600.ttf")) {
            int fd=atoi(getenv("BOOT_TEST_READY_FD"));
            if(write(fd,"R",1)!=1)_Exit(2);
            for(;;)pause();
        }
    }
    return real_fopen(path,mode);
}
