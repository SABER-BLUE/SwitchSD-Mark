#pragma once
#include "protocol.h"
#include "storage.h"

#define MIB (1024u*1024u)
enum {ROWS=4, MAX_Q=8};enum {BOTH, READ_ONLY, WRITE_ONLY};
enum {READ,WRITE,PREP};
enum {IDLE,ALLOCATING,MEASURING,CHECKING,CLEANUP,SAVING,COMPLETE,CANCELLED,FAILED};
enum {NO_SPACE=0xD001,NO_MEMORY,SHORT_READ,BAD_CLOCK,BAD_PLAN};
static const unsigned sizes[]={16,32,64,128,256,512,1024,2048};
static const unsigned blocks[]={4,8,16,32,64,128,256,512,1024};
static const unsigned repeats[]={1,2,3,5};
static const unsigned depths[]={1,2,4,8};
#define COUNT(a) ((int)(sizeof(a)/sizeof(a[0])))
typedef struct {int block,q;bool enabled;} Row;
typedef struct {int size,rounds,mode;Row row[ROWS];bool internal;} Plan;
static const Plan defaults={2,0,BOTH,{{8,3,true},{8,0,true},{0,2,true},{0,0,true}},false};
typedef struct {u64 bytes,duration,ops;unsigned peak,passes;} Score;
typedef struct {
    Score score[ROWS][2];
    int state,row,action,round;
    unsigned step,total,blocksDone,blockCount;
    Result error,cleanupError,cacheError;
    s64 available;
    char path[48];
    Protocol before,after;
    bool internal,flushing,saveFailed;
    unsigned blocked;
} Report;
static FsFileSystem targetFs;
static Thread monitor;
static Plan plan;
static Report published;
static atomic_flag guard=ATOMIC_FLAG_INIT;
static atomic_bool cancelRun,finished;
// One phase at a time. Workers only touch counters, never the UI lock.
// The coordinator resets them after all previous workers have exited.
static atomic_uint progress;
static atomic_bool flushing;
typedef bool (*SaveResult)(const Plan*,const Report*);
static SaveResult saveResult;
static void publish(const Report *r){
    while(atomic_flag_test_and_set(&guard))pauseBriefly();
    published=*r;
    atomic_store(&progress,r->blocksDone);
    atomic_store(&flushing,false);
    atomic_flag_clear(&guard);
}
// Never wait in a frame. A simultaneous phase change can cost one update.
static bool trySnapshot(Report *out){
    if(atomic_flag_test_and_set(&guard))return false;
    *out=published;
    out->flushing=atomic_load(&flushing);
    out->blocksDone=atomic_load(&progress);
    atomic_flag_clear(&guard);
    return true;
}
// Only after join or in the host test harness.
static Report snapshot(void){
    Report r;
    while(!trySnapshot(&r))pauseBriefly();
    return r;
}
static int selected(const Plan *p){
    int n=0;for(int i=0;i<ROWS;i++)n+=p->row[i].enabled;
    return n;
}
static unsigned writeMiB(const Plan *p){
    return sizes[p->size]*(p->mode==READ_ONLY?1:selected(p)*repeats[p->rounds]);
}
static double mbps(Score s){return s.duration?1000.0*s.bytes/s.duration:0;}
static double iops(Score s){return s.duration?1e9*s.ops/s.duration:0;}
// Every length is a power of two. Odd multiplication and triangular XOR
// shifts are bijections modulo 2^bits, so no LBA is visited twice per pass.
static unsigned permute(unsigned i,unsigned count,unsigned salt){
    unsigned mask=count-1;
    unsigned x=(i+salt)&mask;
    x=(x^(x>>3))*0x9e3779b1u&mask;
    x^=(x<<5)&mask;
    x=(x^(x>>7))*0x85ebca6bu&mask;
    return (x^(x>>4))&mask;
}
typedef struct {
    FsFile file;
    unsigned block,count,salt;
    bool random,write;
    atomic_uint ready,next,inFlight,peak,failed,exited;
    atomic_bool go;
    unsigned team;
    u64 end;
} Phase;
typedef struct {Phase*phase;void*data;Thread thread;} Worker;
static void worker(void*arg){
    Worker*w=arg;Phase*p=w->phase;
    atomic_fetch_add(&p->ready,1);
    while(!atomic_load(&p->go))pauseBriefly();
    while(!atomic_load(&cancelRun) && !atomic_load(&p->failed)){
        unsigned ticket=atomic_fetch_add(&p->next,1);
        if(ticket>=p->count)break;
        unsigned index=p->random?permute(ticket,p->count,p->salt):ticket;
        s64 offset=(s64)index*p->block;
        unsigned depth=atomic_fetch_add(&p->inFlight,1)+1;
        unsigned peak=atomic_load(&p->peak);
        while(depth>peak && !atomic_compare_exchange_weak(&p->peak,&peak,depth)){}
        u64 got=0;
        Result rc=p->write?fsFileWrite(&p->file,offset,w->data,p->block,0)
                          :fsFileRead(&p->file,offset,w->data,p->block,0,&got);
        atomic_fetch_sub(&p->inFlight,1);
        if(!rc && !p->write && got!=p->block)rc=SHORT_READ;
        if(rc){unsigned zero=0;atomic_compare_exchange_strong(&p->failed,&zero,rc);break;}
        atomic_fetch_add_explicit(&progress,1,memory_order_relaxed);
    }
    // Only the last worker may flush, once all in-flight requests are back.
    // Record the endpoint before thread teardown or any UI polling.
    if(atomic_fetch_add(&p->exited,1)+1==p->team){
        if(p->write){
            atomic_store(&flushing,true);
            Result flush=fsFileFlush(&p->file);
            if(flush){unsigned zero=0;atomic_compare_exchange_strong(&p->failed,&zero,flush);}
        }
        p->end=ns();
    }
}
static void fill(void*ptr,unsigned bytes,u32 seed){
    u32*p=ptr;
    for(unsigned i=0;i<bytes/4;i++){
        seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;p[i]=seed;
    }
}
static Result runPhase(Report*r,int row,int action,int round){
    const bool prep=action==PREP;
    unsigned q=prep?1:depths[plan.row[row].q];
    const u64 length=(u64)sizes[plan.size]*MIB;
    Phase p={0};Worker w[MAX_Q]={0};
    p.write=action!=READ;
    p.block=prep?MIB:blocks[plan.row[row].block]*1024;
    p.count=length/p.block;
    p.random=!prep && row>=2;
    p.salt=0xe1c753u+round*0x63b31u;
    r->state=MEASURING;r->row=row;r->action=action;r->round=round;
    r->blockCount=p.count;r->blocksDone=0;publish(r);
    Result rc=fsFsOpenFile(&targetFs,r->path,p.write?FsOpenMode_Write:FsOpenMode_Read,&p.file);
    if(rc)return rc;
    if(!p.write){
        FsRangeInfo info={0};
        Result inv=fsFileOperateRange(&p.file,FsOperationId_InvalidateCache,0,length,&info);
        if(inv)r->cacheError=inv;
    }
    unsigned started=0;
    for(unsigned i=0;i<q && !atomic_load(&cancelRun);i++){
        w[i].phase=&p;
        w[i].data=memalign(4096,p.block);
        if(!w[i].data){rc=NO_MEMORY;break;}
        if(p.write)fill(w[i].data,p.block,0x8bcd13u+3571*i+11*r->step);
        else memset(w[i].data,0,p.block);
        rc=launch(&w[i].thread,worker,&w[i]);
        if(rc)break;
        started++;
    }
    if(rc)atomic_store(&p.failed,rc);
    while(atomic_load(&p.ready)!=started)pauseBriefly();
    p.team=started;
    u64 start=ns();
    atomic_store(&p.go,true);
    for(unsigned i=0;i<started;i++)join(&w[i].thread);
    rc=atomic_load(&p.failed);
    u64 end=p.end;
    for(unsigned i=0;i<q;i++)free(w[i].data);
    fsFileClose(&p.file);
    if(!rc && !atomic_load(&cancelRun)){
        if(started!=q || atomic_load(&progress)!=p.count)return SHORT_READ;
        if(end<=start)return BAD_CLOCK;
        if(!prep){
            Score*s=&r->score[row][action];
            s->duration+=end-start;s->bytes+=length;s->ops+=p.count;s->passes++;
            if(s->peak<atomic_load(&p.peak))s->peak=atomic_load(&p.peak);
        }
        r->step++;r->blocksDone=r->blockCount=0;
        publish(r);
    }
    return rc;
}
static void coordinator(void*unused){
    (void)unused;
    Report r={.state=ALLOCATING,.row=-1,.internal=plan.internal};
    r.total=selected(&plan)*repeats[plan.rounds]*(plan.mode==BOTH?2:1)+(plan.mode==READ_ONLY);
    publish(&r);
    const s64 bytes=(s64)sizes[plan.size]*MIB;
    Access access=openTarget(&targetFs,plan.internal);
    const bool opened=!access.code;
    Result rc=access.code;
    r.available=access.available;r.blocked=access.reason;
    if(!rc && r.available<bytes+(plan.internal?1024:64)*MIB)rc=NO_SPACE;
    if(!rc && !selected(&plan))rc=BAD_PLAN;
    if(!rc && !atomic_load(&cancelRun)){
        snprintf(r.path,sizeof r.path,plan.internal?"/SSBM%016llX.tmp":"/SDM%016llX.tmp",(unsigned long long)ns());
        // Exclusive creation. Never open, truncate or remove an existing path.
#ifndef __SWITCH__
        if(targetFs==1)mockUserCreates++;
#endif
        rc=fsFsCreateFile(&targetFs,r.path,bytes,0);
        if(!rc){
            if(!plan.internal)r.before=sampleProtocol(&targetFs);
            if(plan.mode==READ_ONLY && !atomic_load(&cancelRun))rc=runPhase(&r,-1,PREP,0);
            for(int i=0;i<ROWS && !rc && !atomic_load(&cancelRun);i++){
                if(!plan.row[i].enabled)continue;
                for(unsigned pass=0;pass<repeats[plan.rounds] && !rc && !atomic_load(&cancelRun);pass++){
                    if(plan.mode!=READ_ONLY)rc=runPhase(&r,i,WRITE,pass);
                    if(!rc && plan.mode!=WRITE_ONLY && !atomic_load(&cancelRun))rc=runPhase(&r,i,READ,pass);
                }
            }
            if(!plan.internal&&!rc&&!atomic_load(&cancelRun)){
                r.state=CHECKING;publish(&r);
                r.after=sampleProtocol(&targetFs);
            }
            r.state=CLEANUP;publish(&r);
            r.cleanupError=fsFsDeleteFile(&targetFs,r.path);
        }
    }
    if(opened)closeTarget(&targetFs);
    r.error=rc;
    r.state=(rc||r.cleanupError)?FAILED:atomic_load(&cancelRun)?CANCELLED:COMPLETE;
    // History may block on directory access, fsync or verification. While the
    // coordinator owns the history book the UI remains on the benchmark page.
    if(r.state==COMPLETE && saveResult){
        Report saving=r;saving.state=SAVING;publish(&saving);
        r.saveFailed=!saveResult(&plan,&r);
    }
    publish(&r);atomic_store(&finished,true);
}
static Result beginRun(Plan config,SaveResult save){
    saveResult=save;
    plan=config;
    atomic_store(&cancelRun,false);atomic_store(&finished,false);
    Report initial={.state=ALLOCATING,.row=-1,.internal=config.internal};
    publish(&initial);
    return launch(&monitor,coordinator,NULL);
}
