#pragma once
// Hit regions use the Switch handheld's 1280x720 HID coordinates.
typedef enum {NONE,EDIT,ALL,START,BACK,OK,HISTORY,NEWER,OLDER,REFRESH,QUIT,TARGET,SHOT} Action;
typedef struct {Action action;int row,col,delta;} Hit;
typedef struct {int x,y;unsigned finger;bool active,blocked,dragged;Hit hit;} Gesture;
static Hit hitTest(const UI*u,int x,int y){
    Hit none={0};
    if(x<0||y<0||x>=1280||y>=720)return none;
    if(!u->running&&!u->confirm&&y>=652&&
        (u->history?(x>=549&&x<722):(x>=797&&x<991)))return (Hit){.action=SHOT};
    if(u->history){
        if(y>=649){
            if(x>=35&&x<265)return (Hit){.action=BACK};
            if(x>=334&&x<537)return (Hit){.action=NEWER};
            if(x>=735&&x<936)return (Hit){.action=OLDER};
            if(x>=1010&&x<1245)return (Hit){.action=REFRESH};
        }
        return none;
    }
    if(u->running)return ((x>=924&&x<1244&&y>=94&&y<158)||y>=652)?(Hit){.action=BACK}:none;
    if(u->confirm){
        if(y>=440&&y<503){
            if(x>=774&&x<966)return (Hit){.action=OK};
            if(x>=297&&x<500)return (Hit){.action=BACK};
        }
        return none;
    }
    if(y>=17&&y<80&&x>=788&&x<1245)return (Hit){.action=TARGET};
    if(y>=17&&y<80&&x>=488&&x<=768)return (Hit){.action=HISTORY};
    if(y>=94&&y<158){
        if(x>=924&&x<1244)return (Hit){.action=START};
        if(x>=36&&x<924&&(x-36)%296<286)return (Hit){EDIT,0,(x-36)/296,1};
    }
    if(y>=211&&y<567&&(y-211)%89<80&&x>=36&&x<494){
        int col=x<202?0:x>=208&&x<380?1:x>=386?2:-1;
        if(col>=0)return (Hit){EDIT,1+(y-211)/89,col,1};
    }
    if(y>=652){
        if(x>=36&&x<259)return (Hit){.action=ALL};
        if(x>=1005&&x<1244)return (Hit){.action=QUIT};
    }
    return none;
}
static Hit gesture(Gesture*g,const UI*u,int count,unsigned finger,int x,int y){
    Hit none={0};
    if(count==0){
        Hit h=g->active&&!g->blocked?g->hit:none;
        *g=(Gesture){0};return h;
    }
    if(count!=1 || g->blocked){g->blocked=true;return none;}
    if(!g->active){
        g->active=true;g->x=x;g->y=y;g->finger=finger;g->hit=hitTest(u,x,y);
        return none;
    }
    if(finger!=g->finger||abs(y-g->y)>36){g->blocked=true;return none;}
    int dx=x-g->x;
    if(abs(dx)>=65){
        g->dragged=true;
        if(u->history && g->y>=90 && g->y<640)
            g->hit=(Hit){.action=dx<0?OLDER:NEWER};
        else if(g->hit.action==EDIT && (!g->hit.row||g->hit.col))g->hit.delta=dx<0?-1:1;
        else g->blocked=true;
    }else if(!g->dragged){
        Hit end=hitTest(u,x,y);
        if(end.action!=g->hit.action||end.row!=g->hit.row||end.col!=g->hit.col||
           (abs(dx)>30&&end.action!=EDIT))g->blocked=true;
    }
    return none;
}
#ifdef __SWITCH__
// Same request as libnx hidInitializeTouchScreen, but allow controllers
// to keep working when touch activation returns a service error.
static bool enableTouch(void){
    u64 aruid=appletGetAppletResourceUserId();
    Result rc=serviceDispatchIn(hidGetServiceSession(),11,aruid,.in_send_pid=true);
    return R_SUCCEEDED(rc);
}
static Hit readTouch(Gesture*g,const UI*u,u64 buttons){
    HidTouchScreenState s={0};
    if(!hidGetTouchScreenStates(&s,1))return (Hit){0};
    if(buttons)g->blocked=true;
    HidTouchState t=s.touches[0];
    return gesture(g,u,s.count,t.finger_id,t.x,t.y);
}
#endif
