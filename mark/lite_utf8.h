#pragma once
#define LITE_PNG_OK SD_TEXT("\x1b[41;4H已保存 screenshots/%s","\x1b[41;4HSaved screenshots/%s")
#define LITE_PNG_ERR SD_TEXT("\x1b[41;4HPNG 保存失败 E%d","\x1b[41;4HPNG save failed E%d")
#define LITE_DISPLAY SD_TEXT("显示正常", "DISPLAY OK")
#if defined(__SWITCH__) && defined(SD_ZH)
#include "lite_font.inc"
static void installLiteFont(PrintConsole *con){
    static _Alignas(16) uint16_t tiles[256][16];
    _Static_assert((char)255 > 0, "libnx console expects unsigned bytes");
    memcpy(tiles,con->font.gfx,128*sizeof tiles[0]);
    memcpy(tiles+128,hanTiles,sizeof hanTiles);
    ConsoleFont font={.gfx=tiles,.asciiOffset=0,.numChars=256,.tileWidth=16,.tileHeight=16};
    consoleSetFont(con,&font);
}
#endif
static char focus(const UI*u,int row,int col){return !u->history&&u->row==row&&u->col==col?'>':' ';}
static void liteUI(const UI*u){
    const Plan*c=&u->config;const Report*r=&u->data;
    const char*modes[]={SD_TEXT("读写", "Read + Write"),SD_TEXT("仅读取", "Read only"),SD_TEXT("仅写入", "Write only")};
    Plan saved;Report result;
    printf("\x1b[2J\x1b[H");
    if(!u->running&&!u->confirm)
        printf("\x1b[43;%dH%s",u->history?36:52,SD_TEXT("[ZL 截屏]","[ZL PNG]"));
    if(u->history){
        const Entry*e=currentEntry();
        Protocol a=book.current;
        if(c->internal)printf(SD_TEXT("\x1b[3;3H测速历史  %d/%d   eMMC USER","\x1b[3;3HHISTORY  %d/%d   eMMC USER"),e?book.pos+1:0,book.count);
        else printf(SD_TEXT("\x1b[3;3H\x1b[36m测速历史   %d/%d    当前协议: %s   %s  E%u\x1b[0m", "\x1b[3;3H\x1b[36mHISTORY   %d/%d    Current SD: %s   %s  E%u\x1b[0m"),
            e?book.pos+1:0,book.count,modeName(a.mode),a.mode?SD_TEXT("实时", "LIVE"):a.reason==SWITCHING?SD_TEXT("切换中", "SWITCHING"):SD_TEXT("未确认", "UNCONFIRMED"),a.error);
        printf(SD_TEXT("\x1b[43;4H[B 返回]\x1b[43;23H[L 较新]\x1b[43;48H[R 较早]\x1b[43;65H[X 刷新]", "\x1b[43;4H[B Back]\x1b[43;23H[L Newer]\x1b[43;48H[R Older]\x1b[43;65H[X Refresh]"));
        if(!e){printf("\x1b[20;20H%s",book.warning?SD_TEXT("历史读取失败", "Cannot read history"):SD_TEXT("暂无记录", "No completed runs"));return;}
        unpackEntry(e,&saved,&result);c=&saved;r=&result;
        if(c->internal)printf("\x1b[5;3H#%llu  %s   sysMMC / USER",(unsigned long long)e->serial,e->stamp);
        else printf(SD_TEXT("\x1b[5;3H#%llu  %s   测速前后: %s -> %s", "\x1b[5;3H#%llu  %s   Before / After: %s -> %s"),(unsigned long long)e->serial,e->stamp,modeName(e->start),modeName(e->end));
        if(book.warning)printf(SD_TEXT("\x1b[37;4H已跳过 %u 条无效记录", "\x1b[37;4HSkipped %u invalid record(s)"),book.warning);
    }else{
        printf("\x1b[3;3H\x1b[36mSwitchSD Mark Lite 1.4.1\x1b[0m");
        if(!u->confirm&&!u->running)printf(SD_TEXT("\x1b[3;33H[ - 测速历史 ]", "\x1b[3;33H[ - History ]"));
        printf("\x1b[3;53H[%s%s]",u->running||u->confirm?"":"ZR  ",c->internal?"eMMC USER":"microSD");
    }
    printf(SD_TEXT("\x1b[8;4H%c %4u MiB\x1b[8;22H%c %u 轮\x1b[8;41H%c %s", "\x1b[8;4H%c %4u MiB\x1b[8;22H%c %u pass(es)\x1b[8;41H%c %s"),
        focus(u,0,0),sizes[c->size],focus(u,0,1),repeats[c->rounds],focus(u,0,2),modes[c->mode]);
    if(!u->history)printf("\x1b[8;61H%c [%s]",focus(u,0,3),u->access.code?"--":u->running&&r->state==SAVING?SD_TEXT("保存", "Saving"):u->running?SD_TEXT("B 停止", "B Stop"):SD_TEXT("X 开始", "X Start"));
    printf(SD_TEXT("\x1b[12;3H项目          块         队列       读取 MB/s IOPS Q      写入 MB/s IOPS Q", "\x1b[12;3HTest        Block     Queue      READ MB/s IOPS Q     WRITE MB/s IOPS Q"));
    for(int i=0;i<ROWS;i++){
        Row row=c->row[i];int y=16+i*5;
        printf("\x1b[%d;3H%c[%c] %s\x1b[%d;15H%c%4u KiB\x1b[%d;26H%cQ%u\x1b[%d;33H",
            y,focus(u,i+1,0),row.enabled?'x':' ',i<2?"SEQ":"RND",y,focus(u,i+1,1),blocks[row.block],y,focus(u,i+1,2),depths[row.q],y);
        for(int j=0;j<2;j++){
            Score s=r->score[i][j];
            if(s.passes)printf("%8.2f %6.0f %u    ",mbps(s),iops(s),s.peak);
            else printf("      --     -- -    ");
        }
    }
    if(r->cacheError)printf(SD_TEXT("\x1b[39;4H缓存异常 %08X，读速可能偏高", "\x1b[39;4HCache warning %08X. Read results may be cached."),r->cacheError);
    if(u->history)return;
    printf("\x1b[35;4H");
    if(u->running){
        unsigned t=elapsedTenths(u);
        printf("\x1b[3;34H%02u:%02u.%u\x1b[35;4H",t/600,t/10%60,t%10);
        if(r->state==SAVING){
            printf(SD_TEXT("正在保存历史    请勿待机或拔卡", "Saving history. Do not sleep or eject SD."));
            return;
        }
        if(u->stopping)printf(SD_TEXT("正在停止", "Stopping. Waiting for I/O."));
        else if(r->state==CHECKING)printf(SD_TEXT("检查 SD 协议","Checking SD mode"));
        else if(r->flushing)printf(SD_TEXT("正在同步写入","Flushing writes"));
        else if(r->state==MEASURING)printf(SD_TEXT("%s   进度 %u/%u   %u/%u 块", "%s   Step %u/%u   %u/%u blocks"),
            r->action==READ?SD_TEXT("读取", "READ"):r->action==WRITE?SD_TEXT("写入", "WRITE"):SD_TEXT("准备", "PREP"),r->step<r->total?r->step+1:r->total,r->total,r->blocksDone,r->blockCount);
        else printf("%s",r->state==ALLOCATING?SD_TEXT("检查空间并创建文件", "Checking space and creating file"):SD_TEXT("正在清理", "Cleaning up"));
        printf(SD_TEXT("\x1b[43;17H[B 停止]    请勿待机或拔卡", "\x1b[43;17H[B Stop]    Do not sleep or eject SD."));
    }else if(u->confirm){
        if(c->internal)printf(SD_TEXT("\x1b[25;1H\x1b[J\x1b[26;6H确认写入 eMMC USER  %u MiB，请先备份","\x1b[25;1H\x1b[J\x1b[26;6HWrite %u MiB to eMMC USER? Back up data first."),writeMiB(c));
        else printf(SD_TEXT("\x1b[25;1H\x1b[J\x1b[26;6H确认写入 %u MiB，请使用已备份的卡", "\x1b[25;1H\x1b[J\x1b[26;6HConfirm writes: %u MiB. Use a backed-up card."),writeMiB(c));
        printf(SD_TEXT("\x1b[30;21H[B 返回]\x1b[30;50H[A 确认]", "\x1b[30;21H[B Back]\x1b[30;50H[A Confirm]"));
        if(c->mode==READ_ONLY)printf(SD_TEXT("\x1b[34;4H仅读取仍需写入一次临时文件", "\x1b[34;4HRead only includes one file preparation write."));
    }else{
        if(u->access.code){
            const char*why=u->access.reason==EMULATED?SD_TEXT("当前为 emuMMC，请用 sysMMC","emuMMC active. Use Atmosphere sysMMC."):
                u->access.reason==DETECTION_FAILED?SD_TEXT("未确认 sysMMC","Cannot verify sysMMC"):
                SD_TEXT("eMMC USER 不可用","eMMC USER unavailable");
            printf("%s  0x%08X",why,u->access.code);
        }else if(r->state==FAILED&&r->error==NO_SPACE&&c->internal)
            printf(SD_TEXT("空间不足，请保留 1 GiB","Keep 1 GiB free on eMMC."));
        else if(r->state==FAILED)printf(SD_TEXT("错误 %08X  清理 %08X  %s", "Error %08X  Cleanup %08X  %s"),r->error,r->cleanupError,r->path);
        else printf(SD_TEXT("%s    预计写入 %u MiB   Q 为软件并发", "%s    Planned writes %u MiB   Q = software concurrency"),
            u->saveFailed?SD_TEXT("历史保存失败", "History write failed"):r->state==CANCELLED?SD_TEXT("已取消", "Cancelled"):r->state==COMPLETE?SD_TEXT("已保存", "Saved"):SD_TEXT("就绪", "Ready"),writeMiB(c));
        printf(SD_TEXT("\x1b[43;4H[Y %s]\x1b[43;20H方向键移动  A 选择  L/R 调整\x1b[43;66H[+ 退出]", "\x1b[43;4H[Y %s]\x1b[43;20HD-pad Move  A Toggle  L/R Edit\x1b[43;66H[+ Exit]"),selected(c)==4?SD_TEXT("取消全选","Clear all"):SD_TEXT("全选","Select all"));
    }
}
