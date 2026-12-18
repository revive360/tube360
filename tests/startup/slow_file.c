// LD_PRELOAD de teste: abrir um arquivo cujo caminho termina em SLOW_FILE leva SLOW_MS a mais. Só fora da thread principal: modela a latência do feed da rede no replay (o trabalhador lê o token ao pedir).
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/syscall.h>
static void maybe(const char* p){if(syscall(SYS_gettid)==getpid())return;  /* só as threads de trabalho esperam; o laço principal não */
    const char* f=getenv("SLOW_FILE");const char* d=getenv("SLOW_MS");if(!f||!d||!p)return;size_t n=strlen(p),m=strlen(f);if(n>=m&&!strcmp(p+n-m,f))usleep((useconds_t)atoi(d)*1000);}
FILE* fopen(const char* p,const char* m){maybe(p);FILE*(*r)(const char*,const char*)=dlsym(RTLD_NEXT,"fopen");return r(p,m);}
FILE* fopen64(const char* p,const char* m){maybe(p);FILE*(*r)(const char*,const char*)=dlsym(RTLD_NEXT,"fopen64");return r(p,m);}
#include <fcntl.h>
#include <stdarg.h>
#define HOOK(name,sig,call) int name sig{maybe(p);int(*r)(const char*,int,mode_t)=dlsym(RTLD_NEXT,#name);mode_t mode=0;if(flags&(O_CREAT|O_TMPFILE)){va_list a;va_start(a,flags);mode=va_arg(a,mode_t);va_end(a);}return r call;}
HOOK(open,(const char* p,int flags,...),(p,flags,mode))
HOOK(open64,(const char* p,int flags,...),(p,flags,mode))
int openat(int dir,const char* p,int flags,...){maybe(p);int(*r)(int,const char*,int,mode_t)=dlsym(RTLD_NEXT,"openat");mode_t mode=0;if(flags&(O_CREAT|O_TMPFILE)){va_list a;va_start(a,flags);mode=va_arg(a,mode_t);va_end(a);}return r(dir,p,flags,mode);}
int openat64(int dir,const char* p,int flags,...){maybe(p);int(*r)(int,const char*,int,mode_t)=dlsym(RTLD_NEXT,"openat64");mode_t mode=0;if(flags&(O_CREAT|O_TMPFILE)){va_list a;va_start(a,flags);mode=va_arg(a,mode_t);va_end(a);}return r(dir,p,flags,mode);}
