#pragma once
#include "platform.h"
typedef struct {u32 mode,seq,error,reason;} Protocol;
enum {VALID=0, UNAVAILABLE, STALE, SWITCHING, INVALID, UNVERIFIED};
static const char*modeName(unsigned m){
    switch(m){
        case 104:return "SDR104";
        case 166:return "DDR166";
        case 200:return "DDR200";
        default:return "--";
    }
}
// Match the raw 512-byte status page emitted by DDR166 Offline's panel_read.
// A static INI, a request or a cached reply cannot confirm live link speed.
static Protocol parsePage(const char *page){
    const Protocol bad={.reason=INVALID};
    if(memcmp(page,"S166/1 ",7)||page[511]!='\n')return bad;
    const char*p=page+7,*end=page+511;
    unsigned v[14]={0};
    for(int i=0;i<14;i++){
        if(p>=end||*p<'0'||*p>'9')return bad;
        while(p<end && *p>='0'&&*p<='9'){
            unsigned d=*p++-'0';
            if(v[i]>(UINT32_MAX-d)/10)return bad;
            v[i]=10*v[i]+d;
        }
        if(p>=end||*p++!=' ')return bad;
    }
    if(end-p<4||memcmp(p,"END\n",4))return bad;
    for(p+=4;p<end;p++)if(*p!=' ')return bad;
    const u32 why=v[4]%100;
    bool fault166=v[4]>=16001 && v[4]<=16614 &&
        ((why>=1 && why<=7)||(why>=11&&why<=14));
    if(!v[0]||v[3]>1||v[5]>128||v[6]>255||v[7]>31||(v[4]>999&&!fault166))return bad;
    Protocol a={.seq=v[0],.error=v[4]};
    if(v[3])a.reason=SWITCHING;
    else if((v[2]!=104 && v[2]!=166 && v[2]!=200)||v[4]==15||v[4]==16||fault166||
        (v[2]==166&&(v[5]<8||v[11]!=4)))a.reason=UNVERIFIED;
    else a.mode=v[2];
    return a;
}
static Protocol matchPages(Protocol a,Protocol b){
    if(a.reason)return a;
    if(b.reason)return b;
    if(a.seq==b.seq)return (Protocol){.reason=STALE};
    if(a.mode!=b.mode)return (Protocol){.reason=SWITCHING};
    return b;
}
#ifdef __SWITCH__
static Protocol queryPage(FsFileSystem*fs){
    FsFile f;
    if(fsFsOpenFile(fs,"/S166.INI",FsOpenMode_Read,&f))return (Protocol){.reason=UNAVAILABLE};
    s64 size=0;u64 got=0;
    _Alignas(64) char page[512];
    FsRangeInfo info={0};
    bool ok=!fsFileGetSize(&f,&size) && size==512;
    if(ok){
        fsFileOperateRange(&f,FsOperationId_InvalidateCache,0,512,&info);
        ok=!fsFileRead(&f,0,page,512,0,&got)&&got==512;
    }
    fsFileClose(&f);
    if(!ok)return (Protocol){.reason=UNAVAILABLE};
    return parsePage(page);
}
static Protocol sampleProtocol(FsFileSystem*fs){
    Protocol a=queryPage(fs);
    if(a.reason)return a;
    return matchPages(a,queryPage(fs));
}
#else
static unsigned fakeMode=104;
static Protocol sampleProtocol(FsFileSystem*fs){
    (void)fs;return (Protocol){.mode=fakeMode,.seq=3};
}
#endif
