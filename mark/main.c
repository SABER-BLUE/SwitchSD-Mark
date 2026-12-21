#include "../language.h"
#include "history.h"
typedef struct {
    Plan config;
    int row,col;
    bool running,confirm,stopping,history,saveFailed;
    s64 available;
    u64 startedAt;
    Access access;
    Report data;
} UI;
static unsigned elapsedTenths(const UI*u){
    return u->startedAt?(unsigned)((ns()-u->startedAt)/100000000ULL):0;
}
#include "touch.h"
#ifdef LITE
#include "lite.h"
#else
#include "ui.h"
#endif

#include "capture.h"

static int cycle(int value,int delta,int length){return (value+delta+length)%length;}
static void change(UI*u,int delta){
    Plan*c=&u->config;
    if(!u->row){
        if(!u->col)c->size=cycle(c->size,delta,COUNT(sizes));
        else if(u->col==1)c->rounds=cycle(c->rounds,delta,COUNT(repeats));
        else if(u->col==2)c->mode=BOTH+cycle(c->mode-BOTH,delta,3);
        else return;
    }else{
        Row*r=&c->row[u->row-1];
        if(!u->col)r->enabled=!r->enabled;
        else if(u->col==1)r->block=cycle(r->block,delta,COUNT(blocks));
        else r->q=cycle(r->q,delta,COUNT(depths));
    }
    u->data=(Report){0};u->saveFailed=false;
}
static void handleEdit(UI*u,Hit h){
    if(u->running||u->confirm||u->history)return;
    if(h.action==TARGET){
        u->config.internal=!u->config.internal;
        u->access=u->config.internal?probeUser():(Access){0};
        u->available=u->access.available;
        u->data=(Report){0};u->saveFailed=false;
    }else if(h.action==EDIT){
        u->row=h.row;u->col=h.col;change(u,h.delta);
    }else if(h.action==ALL){
        bool all=selected(&u->config)<ROWS;
        for(int i=0;i<ROWS;i++)u->config.row[i].enabled=all;
        u->data=(Report){0};u->saveFailed=false;
    }else if(h.action==HISTORY){
        u->history=true;openHistory(u->config.internal);
    }else if(h.action==START&&!u->access.code&&selected(&u->config))u->confirm=true;
}
#ifdef __SWITCH__
#ifndef LITE
static Framebuffer fb;
#endif
static bool sleepChanged;
static void start(UI*u){
    u->confirm=false;u->stopping=false;u->saveFailed=false;
    bool disabled=true;
    if(!appletIsAutoSleepDisabled(&disabled)&&!disabled)
        sleepChanged=!appletSetAutoSleepDisabled(true);
    u->startedAt=ns();
    Result rc=beginRun(u->config,recordRun);
    if(rc){
        u->data=(Report){.state=FAILED,.error=rc};
        if(sleepChanged)appletSetAutoSleepDisabled(false);
        sleepChanged=false;
    }else{
        u->data=(Report){.state=ALLOCATING,.row=-1};
        u->running=true;
    }
}
static void stop(UI*u){
    if(u->data.state==SAVING||atomic_load(&finished))return;
    atomic_store(&cancelRun,true);u->stopping=true;
}
static void finish(UI*u){
    join(&monitor);u->data=snapshot();u->running=u->stopping=false;
    if(sleepChanged)appletSetAutoSleepDisabled(false);
    sleepChanged=false;
    u->available=u->data.available;
    if(u->data.blocked)u->access=(Access){u->data.blocked,u->data.error,-1};
    u->saveFailed=u->data.saveFailed;
}
static bool input(UI*u,u64 keys,Hit hit){
    if(u->running){
        if(hit.action==BACK||(keys&HidNpadButton_B))stop(u);
        return true;
    }
    if(u->confirm){
        if(hit.action==BACK||(keys&HidNpadButton_B))u->confirm=false;
        else if(hit.action==OK||(keys&HidNpadButton_A))start(u);
        return true;
    }
    if(keys&HidNpadButton_Plus)return false;
    if(u->history){
        if(hit.action==BACK||(keys&(HidNpadButton_B|HidNpadButton_Minus)))u->history=false;
        else if(hit.action==NEWER||(keys&(HidNpadButton_AnyLeft|HidNpadButton_L)))browse(-1);
        else if(hit.action==OLDER||(keys&(HidNpadButton_AnyRight|HidNpadButton_R)))browse(1);
        else if(hit.action==REFRESH||(keys&HidNpadButton_X)){
            if(book.internal)openHistory(true);else refreshProtocol();
        }
        return true;
    }
    if(hit.action==QUIT)return false;
    if(hit.action!=NONE)handleEdit(u,hit);
    else if(keys&HidNpadButton_ZR)handleEdit(u,(Hit){.action=TARGET});
    else if(keys&HidNpadButton_Minus)handleEdit(u,(Hit){.action=HISTORY});
    else if(keys&HidNpadButton_AnyUp)u->row=cycle(u->row,-1,5);
    else if(keys&HidNpadButton_AnyDown)u->row=cycle(u->row,1,5);
    else if(keys&HidNpadButton_AnyLeft)u->col=cycle(u->col,-1,u->row?3:4);
    else if(keys&HidNpadButton_AnyRight)u->col=cycle(u->col,1,u->row?3:4);
    else if((keys&HidNpadButton_X)||((keys&HidNpadButton_A)&&!u->row&&u->col==3))
        handleEdit(u,(Hit){.action=START});
    else if(keys&HidNpadButton_Y)handleEdit(u,(Hit){.action=ALL});
    else if(keys&HidNpadButton_L)change(u,-1);
    else if(keys&(HidNpadButton_R|HidNpadButton_A))change(u,1);
    if(u->row&&u->col==3)u->col=2;
    return true;
}
static char savedName[64];
static int shotError;
static u64 showUntil;
static void draw(const UI*u,bool capture){
#ifdef LITE
    if(capture){
        shotError=takeShot(u,savedName,sizeof savedName);
        showUntil=ns()+3000000000ULL;
    }
    liteUI(u);
    if(ns()<showUntil){
        if(shotError)printf(LITE_PNG_ERR,shotError);
        else printf(LITE_PNG_OK,savedName);
    }
    consoleUpdate(NULL);
#else
    u32 stride=0;
    pixels=framebufferBegin(&fb,&stride);pitch=stride/sizeof(Pixel);
    if(pixels && pitch>=W)render(u);
    // The linear buffer is valid only between Begin and End. Save before drawing feedback.
    if(capture){
        shotError=takeShot(u,savedName,sizeof savedName);
        showUntil=ns()+3000000000ULL;
    }
    if(pixels && pitch>=W && ns()<showUntil){
        line(0,579,W,69,base);
        rect(289,584,702,54,11,shotError?0x473526:0x17453f);
        if(shotError)text(640,618,18,amber,1,SD_TEXT("截屏保存失败 E%d，请检查 SD 卡","Screenshot failed E%d. Check the SD card."),shotError);
        else text(640,618,18,green,1,SD_TEXT("已保存   screenshots/%s","Saved   screenshots/%s"),savedName);
    }
    framebufferEnd(&fb);
#endif
}
int main(void){
    static UI ui;
    ui.config=defaults;
    configurePriority();
#if !defined(LITE) || defined(SD_ZH)
    static const char license[] =
#include "license.inc"
    ;
    __asm__ volatile("" :: "r"(license));
#endif
#ifdef LITE
    PrintConsole*con=consoleInit(NULL);
    if(!con || !con->consoleInitialised)return 1;
    screen=con;
#ifdef SD_ZH
    installLiteFont(con);
#endif
    printf(" SwitchSD Mark Lite 1.4.1  /  01 " LITE_DISPLAY "\n");
    consoleUpdate(NULL);
#else
    Result rc=framebufferCreate(&fb,nwindowGetDefault(),W,H,PIXEL_FORMAT_RGB_565,2);
    if(rc)return 1;
    rc=framebufferMakeLinear(&fb);
    if(rc){framebufferClose(&fb);return 1;}
    u32 stride=0;
    pixels=framebufferBegin(&fb,&stride);pitch=stride/sizeof(Pixel);
    if(pixels && pitch>=W){
        line(0,0,W,H,base);logo(616,292,1);
        text(640,392,24,white,1,SD_TEXT("SwitchSD Mark 1.4.1   /   01 显示正常","SwitchSD Mark 1.4.1   /   01 DISPLAY OK"));
    }
    framebufferEnd(&fb);
#endif
    svcSleepThread(250000000ULL);
    padConfigureInput(1,HidNpadStyleSet_NpadStandard);
    PadState pad;padInitializeDefault(&pad);
    // Consume the A button that launched the NRO before accepting input.
    padUpdate(&pad);
    bool touch=enableTouch();Gesture finger={.blocked=true};
    u64 nextFrame=0;
    while(appletMainLoop()){
        padUpdate(&pad);u64 keys=padGetButtonsDown(&pad);
        Hit hit=touch?readTouch(&finger,&ui,keys):(Hit){0};
        bool capture=!ui.running&&!ui.confirm&&
            (hit.action==SHOT||((keys&HidNpadButton_ZL)&&!(keys&HidNpadButton_Plus)));
        if(keys||hit.action!=NONE)showUntil=0;
        if(!capture&&!input(&ui,keys,hit))break;
        if(!capture && ui.history && ns()>=book.next){refreshProtocol();nextFrame=0;}
        if(ui.running && atomic_load(&finished) && !svcWaitSynchronizationSingle(monitor.handle,0)){
            finish(&ui);nextFrame=0;
        }
        if(keys || hit.action!=NONE || ns()>=nextFrame){
            if(ui.running)trySnapshot(&ui.data);
            draw(&ui,capture);
            nextFrame=ns()+(ui.running?125000000:500000000);
        }else svcSleepThread(12000000);
    }
    if(ui.running){stop(&ui);finish(&ui);}
#ifdef LITE
    consoleExit(NULL);
#else
    framebufferClose(&fb);
#endif
    return 0;
}
#else
#include "host.h"
#endif
