#pragma once
#include "bench.h"
#include <math.h>
#include <stdarg.h>


#define W 1280
#define H 720
typedef uint16_t Pixel;
static Pixel *pixels;
static int pitch;

static const u32 base=0x0c1320,panel=0x162233,raised=0x203044,white=0xf3f7fc,
    muted=0x9bb0c8,green=0x53edbd,blue=0x77b6ff,amber=0xffc56a,dim=0x657a95;
static Pixel rgba(u32 c){return (Pixel)(((c>>8)&0xf800)|((c>>5)&0x7e0)|((c>>3)&31));}
static Pixel blend(Pixel a,Pixel b,unsigned f){
    const unsigned inv=255-f;
    unsigned red=((a>>11)*inv+(b>>11)*f+127)/255;
    unsigned grn=(((a>>5)&63)*inv+((b>>5)&63)*f+127)/255;
    unsigned blu=((a&31)*inv+(b&31)*f+127)/255;
    return (Pixel)((red<<11)|(grn<<5)|blu);
}
static void rect(int x,int y,int w,int h,int radius,u32 color){
    if(w<1 || h<1)return;
    if(radius>w/2)radius=w/2;
    if(radius>h/2)radius=h/2;
    u32 c=rgba(color);
    for(int j=0;j<h;j++){
        int dy=radius-(j<h/2?j:h-1-j);
        int edge=dy>0?radius-(int)sqrtf(radius*radius-(dy-.5f)*(dy-.5f)):0;
        if(y+j<0 || y+j>=H)continue;
        for(int i=edge;i<w-edge;i++)if((unsigned)(x+i)<W)pixels[(y+j)*pitch+x+i]=c;
    }
}
static void line(int x,int y,int w,int h,u32 color){rect(x,y,w,h,0,color);}
static void logo(int x,int y,int k){
    rect(x,y,48*k,48*k,10*k,green);
    for(int i=0;i<3;i++)rect(x+(10+10*i)*k,y+(26-7*i)*k,7*k,(12+7*i)*k,2*k,base);
}
typedef struct {u32 key,offset;uint8_t w,h;int8_t dx,dy,advance;} Glyph;
#include "glyphs.inc"
static const Glyph *glyph(int cp,int size){
    const u32 key=(u32)size*65536u+(u32)cp;
    int lo=0,hi=COUNT(table);
    while(lo<hi){
        int mid=(hi+lo)/2;
        if(table[mid].key<key)lo=mid+1;else hi=mid;
    }
    if(lo<COUNT(table)&&table[lo].key==key)return &table[lo];
#ifndef __SWITCH__
    fprintf(stderr,"missing U+%04x size %d\n",cp,size);abort();
#endif
    return &table[0];
}
static int decode(const unsigned char**t){
    const unsigned char*s=*t;unsigned a=*s++;
    if(a>=224&&s[0]&&s[1]){a=((a&15)<<12)|((s[0]&63)<<6)|(s[1]&63);s+=2;}
    else if(a>=192&&*s)a=((a&31)<<6)|(*s++&63);
    *t=s;return a;
}
static void text(int x,int baseline,int size,u32 color,int align,const char *fmt,...){
    char buf[256];va_list args;va_start(args,fmt);vsnprintf(buf,sizeof buf,fmt,args);va_end(args);
    const unsigned char*s=(const unsigned char*)buf;const Glyph*run[256];int n=0,w=0;
    while(*s){run[n]=glyph(decode(&s),size);w+=run[n++]->advance;}
    if(align==1)x-=w/2;
    if(align==2)x-=w;
    for(int i=0;i<n;i++){
        const Glyph*g=run[i];
        for(int j=0;j<g->h;j++)for(int k=0;k<g->w;k++){
            int px=x+g->dx+k,py=baseline+g->dy+j;
            if((unsigned)px>=W||(unsigned)py>=H)continue;
            unsigned pos=j*g->w+k;
            unsigned a=((coverage[g->offset+pos/2]>>((pos&1)*4))&15)*17;
            if(a){Pixel*p=pixels+py*pitch+px;*p=blend(*p,rgba(color),a);}
        }
        x+=g->advance;
    }
}
static void field(int x,int y,int w,int h,bool focus,u32 normal){
    if(focus)rect(x,y,w,h,11,green);
    rect(x+2,y+2,w-4,h-4,9,focus?0x17453f:normal);
}
static const char *modes[]={SD_TEXT("读写", "Read + Write"),SD_TEXT("仅读取", "Read only"),SD_TEXT("仅写入", "Write only")};
static void drawScores(const Plan*c,const Report*r,int selection,int col){
    text(46,198,18,muted,0,SD_TEXT("测试项目    %d / 4", "Tests    %d / 4"),selected(c));
    text(294,198,18,muted,1,SD_TEXT("块大小", "Block size"));text(440,198,18,muted,1,SD_TEXT("队列", "Queue"));
    text(522,198,20,green,0,SD_TEXT("读取   READ", "READ"));text(850,198,16,muted,2,"MB/s");
    text(892,198,20,blue,0,SD_TEXT("写入   WRITE", "WRITE"));text(1220,198,16,muted,2,"MB/s");
    double maximum=0;
    for(int i=0;i<ROWS;i++)for(int j=0;j<2;j++)maximum=fmax(maximum,mbps(r->score[i][j]));
    for(int i=0;i<ROWS;i++){
        int y=211+i*89;Row row=c->row[i];bool active=r->state==MEASURING&&r->row==i;
        bool sel=selection==i+1;
        u32 ink=row.enabled?white:dim;
        field(36,y,166,80,sel&&!col,panel);
        rect(53,y+28,24,24,6,row.enabled?green:dim);
        if(row.enabled){
            for(int t=0;t<6;t++)line(57+t,y+38+t,3,3,base);
            for(int t=0;t<10;t++)line(62+t,y+43-t,3,3,base);
        }else rect(55,y+30,20,20,4,panel);
        text(92,y+35,23,ink,0,"%s",i<2?"SEQ":"RND");
        text(92,y+60,16,row.enabled?muted:dim,0,"%s",i<2?SD_TEXT("顺序", "Sequential"):SD_TEXT("随机", "Random"));
        field(208,y,172,80,sel&&col==1,panel);
        unsigned kib=blocks[row.block];
        if(kib==1024)text(294,y+49,23,ink,1,"1 MiB");
        else text(294,y+49,23,ink,1,"%u KiB",kib);
        field(386,y,108,80,sel&&col==2,panel);
        text(440,y+49,24,ink,1,"Q%u",depths[row.q]);
        for(int j=0;j<2;j++){
            int x=500+370*j;u32 tint=j?blue:green;
            Score s=r->score[i][j];bool current=active&&r->action==j;
            rect(x+2,y+2,362,76,10,current?(j?0x1a3655:0x123e39):panel);
            if(s.passes){
                text(x+19,y+49,35,tint,0,"%.2f",mbps(s));
                text(x+342,y+33,16,white,2,"%.0f IOPS",iops(s));
                text(x+342,y+56,15,muted,2,SD_TEXT("软件 Q%u", "Peak Q%u"),s.peak);
                if(maximum>0)rect(x+19,y+66,(int)(325*mbps(s)/maximum)+1,4,2,tint);
            }else if(current)text(x+183,y+48,19,tint,1,SD_TEXT("测试中", "Running"));
            else text(x+183,y+47,22,dim,1,"—");
        }
    }
}
static void renderTest(const UI*u){
    const Plan*c=&u->config;const Report*r=&u->data;
    bool edit=!u->running&&!u->confirm;
    line(0,0,W,H,base);logo(38,24,1);
    text(101,59,32,white,0,"SwitchSD Mark");
    text(352,57,17,muted,0,"v1.4.1");
    if(edit){
        field(488,17,280,62,false,raised);
        text(628,55,20,green,1,SD_TEXT("−   测速历史", "−   History"));
    }
    if(u->running){
        unsigned t=elapsedTenths(u);
        text(628,55,20,green,1,"%02u:%02u.%u",t/600,t/10%60,t%10);
    }
    field(788,17,456,62,false,c->internal?0x3b3025:raised);
    text(808,55,20,c->internal?amber:blue,0,"%s%s",edit?"ZR   ":"",
        c->internal?SD_TEXT("机身 eMMC","eMMC USER"):"microSD");
    if(u->access.code)text(1222,55,18,amber,2,"%s",SD_TEXT("不可用","Unavailable"));
    else if(u->available>0)text(1222,55,18,muted,2,SD_TEXT("可用 %.2f GiB","%.2f GiB free"),u->available/(1024.0*MIB));
    else text(1222,55,18,muted,2,"%s",edit?SD_TEXT("切换存储","Change storage"):c->internal?"USER":SD_TEXT("SD 卡","SD card"));
    const char*labels[]={SD_TEXT("文件大小", "File size"),SD_TEXT("测试轮数", "Passes"),SD_TEXT("测试模式", "Mode")};
    for(int j=0;j<3;j++){
        int x=36+j*296;bool on=edit&&!u->row&&u->col==j;
        field(x,94,286,64,on,panel);text(x+18,133,18,on?green:muted,0,"%s",labels[j]);
        if(!j)text(x+263,134,23,white,2,"%u MiB",sizes[c->size]);
        if(j==1)text(x+263,134,23,white,2,SD_TEXT("%u 次", "%u"),repeats[c->rounds]);
        if(j==2)text(x+263,134,22,white,2,"%s",modes[c->mode-BOTH]);
    }
    bool can=selected(c)>0&&!u->access.code;
    field(924,94,320,64,edit&&!u->row&&u->col==3,u->running?0x473526:can?green:raised);
    u32 fg=u->running?amber:!can?muted:edit&&!u->row&&u->col==3?green:base;
    text(1084,134,22,fg,1,"%s",u->access.code?SD_TEXT("无法测试","Unavailable"):u->running?r->state==SAVING?SD_TEXT("保存历史", "Saving"):u->stopping?SD_TEXT("正在停止", "Stopping"):SD_TEXT("B   停止测试", "B   Stop"):SD_TEXT("X   开始测试", "X   Start"));
    drawScores(c,r,edit?u->row:-1,u->col);
    line(39,577,1202,1,raised);
    if(u->running){
        double fraction=r->blockCount?(double)r->blocksDone/r->blockCount:0;
        double total=r->total?(r->step+fraction)/r->total:0;
        if(r->state==SAVING)text(40,614,19,white,0,SD_TEXT("测速完成，正在保存历史记录", "Test complete. Saving history"));
        else if(r->state==CHECKING)text(40,614,19,muted,0,SD_TEXT("正在核对 SD 协议", "Checking SD mode"));
        else if(r->flushing)text(40,614,19,white,0,SD_TEXT("正在同步写入数据", "Flushing writes"));
        else if(r->state==MEASURING&&r->action!=PREP)
            text(40,614,19,white,0,SD_TEXT("%s    %s    第 %d / %u 轮     ·     本轮 %.0f%%", "%s   %s    ·    Pass %d / %u    ·    %.0f%%"),r->row<2?SD_TEXT("顺序", "Sequential"):SD_TEXT("随机", "Random"),r->action==READ?SD_TEXT("读取", "Read"):SD_TEXT("写入", "Write"),r->round+1,repeats[c->rounds],100*fraction);
        else text(40,614,19,muted,0,"%s",r->state==ALLOCATING?SD_TEXT("创建临时文件", "Creating temporary file"):r->state==MEASURING?SD_TEXT("准备读取数据（不计时）", "Preparing read data (untimed)"):SD_TEXT("正在清理", "Cleaning up"));
        text(1240,614,20,green,2,SD_TEXT("总进度 %.1f%%", "Overall %.1f%%"),100*total);
        rect(40,631,1200,6,3,raised);rect(40,631,(int)(1200*total),6,3,green);
    }else if(u->access.code){
        const char*why=u->access.reason==EMULATED?
            SD_TEXT("当前为 emuMMC。请在大气层 sysMMC 中测试机身存储。","emuMMC detected. Run in Atmosphere sysMMC to test the internal drive."):
            u->access.reason==DETECTION_FAILED?SD_TEXT("无法确认 sysMMC，已禁止写入。","Cannot verify sysMMC. Writes blocked."):
            u->access.reason==USER_DENIED?SD_TEXT("无法打开机身 USER 分区。","Cannot open the eMMC USER filesystem."):
            SD_TEXT("无法查询机身可用空间。","Cannot query eMMC free space.");
        text(39,616,19,amber,0,"%s   0x%08X",why,u->access.code);
    }else if(r->state==FAILED){
        if(r->cleanupError)text(39,616,18,amber,0,SD_TEXT("清理失败 0x%08X   请检查 %s    测试码 0x%08X", "Cleanup failed 0x%08X    Check %s    Test code 0x%08X"),r->cleanupError,r->path,r->error);
        else if(r->error==NO_SPACE)text(39,616,19,amber,0,"%s",c->internal?SD_TEXT("机身空间不足，需额外保留 1 GiB。","Not enough space. Leave 1 GiB free on eMMC."):SD_TEXT("可用空间不足，请减小文件大小。需额外保留 64 MiB。", "Not enough space. Choose a smaller file and leave 64 MiB free."));
        else text(39,616,19,amber,0,c->internal?SD_TEXT("机身测试失败  0x%08X    请检查 USER 权限和可用空间","eMMC test failed  0x%08X    Check USER permissions and free space."):SD_TEXT("测试失败   0x%08X     请检查 SD 卡或减小队列深度", "Test failed 0x%08X    Check the card or reduce queue depth."),r->error);
    }else {
        text(39,616,19,u->saveFailed?amber:r->state==COMPLETE?green:muted,0,"%s",u->saveFailed?SD_TEXT("测试完成，历史保存失败", "Test complete. Could not save history."):r->state==COMPLETE?SD_TEXT("测试完成   ·   已存入历史", "Complete   ·   Saved to history"):r->state==CANCELLED?SD_TEXT("已取消   ·   临时文件已删除", "Cancelled   ·   Temporary file removed"):!can?SD_TEXT("请先选择测试项目", "Select a test first"):SD_TEXT("选择测试项目，按 X 开始", "Select tests and press X to start"));
        if(r->cacheError)text(1240,616,17,amber,2,SD_TEXT("清缓存未成功 0x%08X    读速可能偏高", "Cache error 0x%08X    Read speed may be inflated"),r->cacheError);
        else text(1240,616,17,muted,2,SD_TEXT("本组写入量  %u MiB      /      队列为软件并发", "Planned writes  %u MiB    /    Q is software concurrency"),writeMiB(c));
    }
    line(0,652,W,68,0x111d2d);
    if(u->running&&r->state==SAVING)text(640,694,20,white,1,SD_TEXT("请勿拔卡或待机","Keep the console awake and the card inserted"));
    else if(u->running)text(640,694,20,white,1,SD_TEXT("B   停止并清理      ·      请勿拔卡或待机", "B   Stop and clean up      ·      Keep the console awake and the card inserted"));
    else {
        field(36,658,223,55,false,raised);
        text(147,692,18,white,1,"%s",selected(c)==4?SD_TEXT("Y   取消全选", "Y   Deselect all"):SD_TEXT("Y   全选", "Y   Select all"));
        text(527,693,17,muted,1,SD_TEXT("左右滑动调参    /    A 选择    L / R 调整", "Swipe to adjust    /    A Select    L / R Adjust"));
        field(797,658,194,55,false,raised);
        text(894,692,18,green,1,SD_TEXT("ZL   截屏","ZL   Screenshot"));
        field(1005,658,239,55,false,raised);
        text(1124,692,18,white,1,SD_TEXT("+   退出", "+   Exit"));
    }
    if(u->confirm){
        for(int i=0;i<H;i++)for(int j=0;j<W;j++)pixels[i*pitch+j]=blend(pixels[i*pitch+j],rgba(base),183);
        rect(268,198,744,324,20,raised);rect(270,200,740,320,18,panel);
        text(310,256,27,c->internal?amber:white,0,"%s",c->internal?
            SD_TEXT("确认写入机身 eMMC  /  USER","Write to eMMC USER?"):
            SD_TEXT("确认测试 microSD","Benchmark microSD?"));
        text(310,309,21,green,0,SD_TEXT("临时文件  %u MiB       预计写入  %u MiB", "Temporary file  %u MiB       Planned writes  %u MiB"),sizes[c->size],writeMiB(c));
        text(310,353,18,white,0,"%s",c->mode==READ_ONLY?SD_TEXT("仅读取也会先写入一次临时文件，准备时间不计入读速。", "Read only writes a test file once before timing begins."):SD_TEXT("每轮覆盖整个临时文件，写入计时包含刷新。", "Each pass rewrites the file. Write time includes flushing."));
        text(310,393,18,c->internal?amber:muted,0,"%s",c->internal?SD_TEXT("请先备份机身数据。测试仅创建临时文件，请勿待机或关机。","Back up your data. Keep the console awake until cleanup finishes."):SD_TEXT("请使用已备份的卡。测试中不要切换协议、拔卡或待机。", "Back up the card. Avoid sleep, card removal and SD mode changes."));
        line(309,427,658,1,raised);
        rect(297,446,203,49,9,raised);text(398,479,20,white,1,SD_TEXT("B   返回", "B   Back"));
        rect(774,446,192,49,9,green);text(870,479,20,base,1,SD_TEXT("A   开始", "A   Start"));
    }
}

#include "records_ui.inc"
