#pragma once
#include "platform.h"

// Only the mounted USER filesystem is eligible. On emuMMC it is redirected.
enum {ACCESS_OK, DETECTION_FAILED, EMULATED, USER_DENIED, SPACE_QUERY_FAILED};
typedef struct {unsigned reason;Result code;s64 available;} Access;
#ifndef __SWITCH__
static Result mockDetectError,mockOpenError;
static u64 mockEmu;
static unsigned mockUserOpens,mockUserCloses,mockUserCreates;
#endif
static Result currentMapping(u64*type){
#ifdef __SWITCH__
    // Atmosphere ExosphereEmummcType, also queried by Daybreak.
    Result rc=splInitialize();
    if(rc)return rc;
    rc=splGetConfig((SplConfigItem)65007,type);
    splExit();
    return rc;
#else
    *type=mockEmu;return mockDetectError;
#endif
}
static void closeTarget(FsFileSystem*fs){
#ifdef __SWITCH__
    fsFsClose(fs);
#else
    if(*fs==1)mockUserCloses++;
    *fs=-1;
#endif
}
static Access openTarget(FsFileSystem*fs,bool internal){
    Result rc=0;
    if(internal){
        u64 mapping=~(u64)0;
        rc=currentMapping(&mapping);
        if(rc)return (Access){DETECTION_FAILED,rc,-1};
        if(mapping)return (Access){EMULATED,0xd006,-1};
#ifdef __SWITCH__
        rc=fsOpenBisFileSystem(fs,FsBisPartitionId_User,"");
#else
        mockUserOpens++;*fs=1;rc=mockOpenError;
#endif
        if(rc)return (Access){USER_DENIED,rc,-1};
    }else{
#ifdef __SWITCH__
        rc=fsOpenSdCardFileSystem(fs);
#else
        *fs=0;
#endif
        if(rc)return (Access){ACCESS_OK,rc,-1};
    }
    s64 available=0;
    rc=fsFsGetFreeSpace(fs,"/",&available);
    if(rc){
        closeTarget(fs);
        return (Access){internal?SPACE_QUERY_FAILED:ACCESS_OK,rc,-1};
    }
    return (Access){ACCESS_OK,0,available};
}
static Access probeUser(void){
    FsFileSystem fs;
    Access a=openTarget(&fs,true);
    if(!a.code)closeTarget(&fs);
    return a;
}
