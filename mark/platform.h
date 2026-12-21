#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <malloc.h>
#ifdef __SWITCH__
#include <switch.h>
// Use libnx default FS sessions. Q is an application-side concurrency limit.
static u64 ns(void){return armTicksToNs(armGetSystemTick());}
static void pauseBriefly(void){svcSleepThread(50000);}
// Benchmark threads share the application core. Give the UI first
// chance to service a frame even with a full queue of ready workers.
static int benchPriority=0x2d;
static void configurePriority(void){
    s32 priority=0;
    if(!svcGetThreadPriority(&priority,CUR_THREAD_HANDLE) && priority>=0 && priority<0x3f)
        benchPriority=priority+1;
}
static Result launch(Thread *t,void (*fn)(void*),void *arg){
    Result r=threadCreate(t,fn,arg,NULL,0x10000,benchPriority,-2);
    if(r)return r;
    r=threadStart(t);
    if(r)threadClose(t);
    return r;
}
static void join(Thread *t){threadWaitForExit(t);threadClose(t);}
#else
#include <errno.h>
#include <pthread.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/statvfs.h>
#include <time.h>
typedef uint64_t u64;
typedef int64_t s64;
typedef uint32_t u32, Result;
typedef struct { pthread_t id; void (*fn)(void*); void *arg; } Thread;
static u64 ns(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (u64)t.tv_sec*1000000000+t.tv_nsec;}
static void pauseBriefly(void){usleep(50);}
static void *call(void *p){Thread*t=p;t->fn(t->arg);return NULL;}
static Result launch(Thread *t,void (*fn)(void*),void *arg){t->fn=fn;t->arg=arg;return pthread_create(&t->id,NULL,call,t);}
static void join(Thread*t){pthread_join(t->id,NULL);}
typedef int FsFile,FsFileSystem,FsRangeInfo;
enum {FsOpenMode_Read=1,FsOpenMode_Write,FsOperationId_InvalidateCache};
static int fault;
// Host-only gates: leave an operation in flight until the UI test releases it.
enum {HOLD_WRITE=1,HOLD_READ,HOLD_SYNC,HOLD_DELETE,HOLD_SAVE};
static atomic_int hold,waiting;
static void ioGate(int op){
    if(atomic_load(&hold)!=op)return;
    atomic_store(&waiting,op);
    while(atomic_load(&hold)==op)usleep(500);
    atomic_store(&waiting,0);
}
static Result fsFsGetFreeSpace(FsFileSystem*f,const char*p,s64*n){
    if(*f==1&&fault==9)return EIO;
    if(*f==1&&fault==10){*n=1024LL*1024*1024;return 0;}
    (void)p;struct statvfs s;if(statvfs(".",&s))return errno;
    *n=fault==1?1:(s64)s.f_bavail*s.f_frsize;return 0;
}
static Result fsFsCreateFile(FsFileSystem*f,const char*p,s64 len,u32 options){
    if(strncmp(p,*f==1?"/SSBM":"/SDM",*f==1?5:4))return EINVAL;
    (void)options;if(fault==7)return EEXIST;int fd=open(p+1,O_CREAT|O_EXCL|O_RDWR,0600);
    if(fd<0)return errno;
    int rc=ftruncate(fd,len)?errno:0;close(fd);if(rc)unlink(p+1);return rc;
}
static Result fsFsOpenFile(FsFileSystem*f,const char*p,u32 mode,FsFile*out){
    (void)f;*out=open(p+1,mode==FsOpenMode_Read?O_RDONLY:O_WRONLY);return *out<0?errno:0;
}
static Result fsFsDeleteFile(FsFileSystem*f,const char*p){(void)f;ioGate(HOLD_DELETE);return fault==8?EACCES:unlink(p+1)?errno:0;}
static Result fsFileOperateRange(FsFile*f,int op,s64 off,s64 len,FsRangeInfo*i){
    (void)op;(void)i;return fault==5?99:posix_fadvise(*f,off,len,POSIX_FADV_DONTNEED);
}
static Result fsFileRead(FsFile*f,s64 off,void*b,u64 n,u32 flags,u64*got){
    (void)flags;ioGate(HOLD_READ);ssize_t ret=pread(*f,b,n,off);if(ret<0)return errno;*got=fault==2?0:(u64)ret;return 0;
}
static Result fsFileWrite(FsFile*f,s64 off,const void*b,u64 n,u32 flags){
    (void)flags;ioGate(HOLD_WRITE);if(fault==3)return 123;if(fault==6)usleep(2000);
    ssize_t ret=pwrite(*f,b,n,off);return ret==(ssize_t)n?0:ret<0?errno:EIO;
}
static Result fsFileFlush(FsFile*f){ioGate(HOLD_SYNC);return fault==4?456:fsync(*f)?errno:0;}
static void fsFileClose(FsFile*f){close(*f);}
#endif
