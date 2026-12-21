#pragma once
#include "bench.h"
#include <errno.h>
#include <time.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#ifdef __SWITCH__
#define LOGDIR "sdmc:/switch/SwitchSD-Mark"
#else
#define LOGDIR "test-history"
#endif
#define LOGNAME LOGDIR "/history-v1.bin"
#define USERLOG LOGDIR "/history-emmc-v1.bin"
enum {LIMIT=32,RECORD_SIZE=512};
typedef struct {
    u64 serial;
    char stamp[24];
    u32 start,end,cacheError;
    int size,rounds,mode;
    struct {u32 block,q,enabled;} row[ROWS];
    Score scores[ROWS][2];
} Entry;
typedef struct {
    u32 tag,check;
    Entry data;
    unsigned char reserved[RECORD_SIZE-8-sizeof(Entry)];
} Slot;
_Static_assert(sizeof(Slot)==RECORD_SIZE,"history record layout");
typedef struct {
    bool internal;
    Entry item[LIMIT];
    int count,pos;
    unsigned warning;
    Protocol current;
    u64 next;
} Book;
static Book book;
static const char*logPath(void){return book.internal?USERLOG:LOGNAME;}
static u32 recordTag(void){return book.internal?0x314d4d45:0x314d4453;}
static u32 checksum(const Slot*s){
    const unsigned char*p=(const unsigned char*)s;
    u32 z=2166136261u;
    for(unsigned i=8;i<sizeof(Slot);i++)z=(z^p[i])*16777619u;
    return z;
}
static bool modeValid(unsigned m){return !m||m==104||m==166||m==200;}
static bool validSlot(const Slot*s,unsigned index){
    const Entry*e=&s->data;
    if(s->tag!=recordTag() || (book.internal && (e->start||e->end)) || s->check!=checksum(s) || !e->serial ||
        (e->serial-1)%LIMIT!=index || !memchr(e->stamp,0,sizeof(e->stamp)) ||
        !modeValid(e->start)||!modeValid(e->end)||(unsigned)e->size>=COUNT(sizes)||
        (unsigned)e->rounds>=COUNT(repeats)||(unsigned)e->mode>WRITE_ONLY)return false;
    for(const unsigned char*p=(const unsigned char*)e->stamp;*p;p++)
        if(*p<32||*p>126)return false;
    int n=0;
    for(int i=0;i<ROWS;i++){
        if(e->row[i].enabled>1||e->row[i].block>=COUNT(blocks)||e->row[i].q>=COUNT(depths))return false;
        n+=e->row[i].enabled;
        for(int j=0;j<2;j++){
            Score v=e->scores[i][j];
            bool expected=e->row[i].enabled && (e->mode==BOTH || e->mode==j+1);
            if(!expected){if(v.passes)return false;continue;}
            if(v.passes!=repeats[e->rounds]||v.bytes!=(u64)sizes[e->size]*MIB*v.passes||
              v.ops!=v.bytes/(1024*blocks[e->row[i].block])||!v.duration||
              !v.peak||v.peak>depths[e->row[i].q])return false;
        }
    }
    return n>0;
}
static bool loadBook(void){
    book.count=book.pos=book.warning=0;
    FILE*f=fopen(logPath(),"rb");
    if(!f)return errno==ENOENT;
    bool ok=!fseek(f,0,SEEK_END);
    long length=ftell(f);
    if(!ok||length<0||length>LIMIT*RECORD_SIZE||length%RECORD_SIZE||fseek(f,0,SEEK_SET)){
        fclose(f);return false;
    }
    for(int n=0;n<length/RECORD_SIZE;n++){
        Slot slot;
        if(fread(&slot,sizeof slot,1,f)!=1){fclose(f);return false;}
        if(!validSlot(&slot,n)){book.warning++;continue;}
        int i=book.count++;
        while(i>0&&book.item[i-1].serial<slot.data.serial){book.item[i]=book.item[i-1];--i;}
        book.item[i]=slot.data;
    }
    fclose(f);
    return !book.warning||book.count;
}
static void unpackEntry(const Entry*e,Plan*c,Report*r){
    *c=(Plan){.internal=book.internal,.size=e->size,.rounds=e->rounds,.mode=e->mode};
    *r=(Report){.cacheError=e->cacheError};
    memcpy(r->score,e->scores,sizeof r->score);
    for(int i=0;i<ROWS;i++)c->row[i]=(Row){e->row[i].block,e->row[i].q,e->row[i].enabled};
}
static bool recordRun(const Plan*c,const Report*r){
    if(c->internal!=r->internal)return false;
    book.internal=c->internal;
    if(r->state!=COMPLETE||r->error||r->cleanupError||r->total!=r->step)return false;
    if(mkdir(LOGDIR,0777)&&errno!=EEXIST)return false;
    if(!loadBook())return false;
    Slot slot={.tag=recordTag()};
    Entry*e=&slot.data;
    e->serial=book.count?book.item[0].serial+1:1;
    if(!e->serial)return false;
    time_t now=time(NULL);struct tm tm;
    if(now>0&&localtime_r(&now,&tm))strftime(e->stamp,sizeof e->stamp,"%Y-%m-%d %H:%M:%S",&tm);
    else strcpy(e->stamp,"--");
    e->start=r->before.mode;e->end=r->after.mode;e->cacheError=r->cacheError;
    e->size=c->size;e->rounds=c->rounds;e->mode=c->mode;
    for(int i=0;i<ROWS;i++){
        e->row[i].enabled=c->row[i].enabled;
        e->row[i].block=c->row[i].block;e->row[i].q=c->row[i].q;
    }
    memcpy(e->scores,r->score,sizeof e->scores);slot.check=checksum(&slot);
    unsigned index=(e->serial-1)%LIMIT;
    if(!validSlot(&slot,index))return false;
    int fd=open(logPath(),O_WRONLY|O_CREAT,0666);
    if(fd<0)return false;
    off_t offset=index*RECORD_SIZE;
    bool ok=lseek(fd,offset,SEEK_SET)==offset&&write(fd,&slot,sizeof slot)==sizeof slot;
#ifndef __SWITCH__
    ioGate(HOLD_SAVE);
#endif
    if(ok&&fsync(fd))ok=false;
    if(close(fd))ok=false;
    return ok&&loadBook()&&book.count&&book.item[0].serial==e->serial;
}
static void refreshProtocol(void){
    if(book.internal){book.current=(Protocol){0};book.next=UINT64_MAX;return;}
#ifdef __SWITCH__
    FsFileSystem *fs=fsdevGetDeviceFileSystem("sdmc");
    book.current=fs?sampleProtocol(fs):(Protocol){.reason=UNAVAILABLE};
#else
    book.current=sampleProtocol(&targetFs);
#endif
    book.next=ns()+2000000000ULL;
}
static const Entry*currentEntry(void){return book.count?&book.item[book.pos]:NULL;}
static void browse(int delta){
    if(book.count)book.pos=(book.pos+book.count+delta)%book.count;
}
static void openHistory(bool internal){
    book.internal=internal;
    if(!loadBook()){book.warning=1;book.count=0;}
    refreshProtocol();
}
