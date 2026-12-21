// Generated from lite_utf8.h by glyphs.py
#pragma once
#define LITE_PNG_OK SD_TEXT("\x1b[41;4H\256\212\252 screenshots/%s","\x1b[41;4HSaved screenshots/%s")
#define LITE_PNG_ERR SD_TEXT("\x1b[41;4HPNG \212\252\250\347 E%d","\x1b[41;4HPNG save failed E%d")
#define LITE_DISPLAY SD_TEXT("\305\331\316\257", "DISPLAY OK")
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
    const char*modes[]={SD_TEXT("\345\220", "Read + Write"),SD_TEXT("\205\345\236", "Read only"),SD_TEXT("\205\220\216", "Write only")};
    Plan saved;Report result;
    printf("\x1b[2J\x1b[H");
    if(!u->running&&!u->confirm)
        printf("\x1b[43;%dH%s",u->history?36:52,SD_TEXT("[ZL \271\255]","[ZL PNG]"));
    if(u->history){
        const Entry*e=currentEntry();
        Protocol a=book.current;
        if(c->internal)printf(SD_TEXT("\x1b[3;3H\320\362\234\240  %d/%d   eMMC USER","\x1b[3;3HHISTORY  %d/%d   eMMC USER"),e?book.pos+1:0,book.count);
        else printf(SD_TEXT("\x1b[3;3H\x1b[36m\320\362\234\240   %d/%d    \265\227\232\341: %s   %s  E%u\x1b[0m", "\x1b[3;3H\x1b[36mHISTORY   %d/%d    Current SD: %s   %s  E%u\x1b[0m"),
            e?book.pos+1:0,book.count,modeName(a.mode),a.mode?SD_TEXT("\253\304", "LIVE"):a.reason==SWITCHING?SD_TEXT("\223\274\202", "SWITCHING"):SD_TEXT("\307\330\340", "UNCONFIRMED"),a.error);
        printf(SD_TEXT("\x1b[43;4H[B \356\244]\x1b[43;23H[L \354\300]\x1b[43;48H[R \354\303]\x1b[43;65H[X \226\300]", "\x1b[43;4H[B Back]\x1b[43;23H[L Newer]\x1b[43;48H[R Older]\x1b[43;65H[X Refresh]"));
        if(!e){printf("\x1b[20;20H%s",book.warning?SD_TEXT("\234\240\345\236\250\347", "Cannot read history"):SD_TEXT("\306\302\342\266", "No completed runs"));return;}
        unpackEntry(e,&saved,&result);c=&saved;r=&result;
        if(c->internal)printf("\x1b[5;3H#%llu  %s   sysMMC / USER",(unsigned long long)e->serial,e->stamp);
        else printf(SD_TEXT("\x1b[5;3H#%llu  %s   \320\362\227\242: %s -> %s", "\x1b[5;3H#%llu  %s   Before / After: %s -> %s"),(unsigned long long)e->serial,e->stamp,modeName(e->start),modeName(e->end));
        if(book.warning)printf(SD_TEXT("\x1b[37;4H\256\351\355 %u \311\302\275\342\266", "\x1b[37;4HSkipped %u invalid record(s)"),book.warning);
    }else{
        printf("\x1b[3;3H\x1b[36mSwitchSD Mark Lite 1.4.1\x1b[0m");
        if(!u->confirm&&!u->running)printf(SD_TEXT("\x1b[3;33H[ - \320\362\234\240 ]", "\x1b[3;33H[ - History ]"));
        printf("\x1b[3;53H[%s%s]",u->running||u->confirm?"":"ZR  ",c->internal?"eMMC USER":"microSD");
    }
    printf(SD_TEXT("\x1b[8;4H%c %4u MiB\x1b[8;22H%c %u \352\x1b[8;41H%c %s", "\x1b[8;4H%c %4u MiB\x1b[8;22H%c %u pass(es)\x1b[8;41H%c %s"),
        focus(u,0,0),sizes[c->size],focus(u,0,1),repeats[c->rounds],focus(u,0,2),modes[c->mode]);
    if(!u->history)printf("\x1b[8;61H%c [%s]",focus(u,0,3),u->access.code?"--":u->running&&r->state==SAVING?SD_TEXT("\212\252", "Saving"):u->running?SD_TEXT("B \214\315", "B Stop"):SD_TEXT("X \263\251", "X Start"));
    printf(SD_TEXT("\x1b[12;3H\370\327          \246         \366\224       \345\236 MB/s IOPS Q      \220\216 MB/s IOPS Q", "\x1b[12;3HTest        Block     Queue      READ MB/s IOPS Q     WRITE MB/s IOPS Q"));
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
    if(r->cacheError)printf(SD_TEXT("\x1b[39;4H\335\252\264\257 %08X\373\345\362\237\336\213\372", "\x1b[39;4HCache warning %08X. Read results may be cached."),r->cacheError);
    if(u->history)return;
    printf("\x1b[35;4H");
    if(u->running){
        unsigned t=elapsedTenths(u);
        printf("\x1b[3;34H%02u:%02u.%u\x1b[35;4H",t/600,t/10%60,t%10);
        if(r->state==SAVING){
            printf(SD_TEXT("\316\245\212\252\234\240    \344\231\267\310\270\272\233", "Saving history. Do not sleep or eject SD."));
            return;
        }
        if(u->stopping)printf(SD_TEXT("\316\245\214\315", "Stopping. Waiting for I/O."));
        else if(r->state==CHECKING)printf(SD_TEXT("\313\312 SD \232\341","Checking SD mode"));
        else if(r->flushing)printf(SD_TEXT("\316\245\241\317\220\216","Flushing writes"));
        else if(r->state==MEASURING)printf(SD_TEXT("%s   \357\261 %u/%u   %u/%u \246", "%s   Step %u/%u   %u/%u blocks"),
            r->action==READ?SD_TEXT("\345\236", "READ"):r->action==WRITE?SD_TEXT("\220\216", "WRITE"):SD_TEXT("\221\247", "PREP"),r->step<r->total?r->step+1:r->total,r->total,r->blocksDone,r->blockCount);
        else printf("%s",r->state==ALLOCATING?SD_TEXT("\313\312\333\365\260\225\262\277\207", "Checking space and creating file"):SD_TEXT("\316\245\322\323", "Cleaning up"));
        printf(SD_TEXT("\x1b[43;17H[B \214\315]    \344\231\267\310\270\272\233", "\x1b[43;17H[B Stop]    Do not sleep or eject SD."));
    }else if(u->confirm){
        if(c->internal)printf(SD_TEXT("\x1b[25;1H\x1b[J\x1b[26;6H\330\340\220\216 eMMC USER  %u MiB\373\344\215\247\210","\x1b[25;1H\x1b[J\x1b[26;6HWrite %u MiB to eMMC USER? Back up data first."),writeMiB(c));
        else printf(SD_TEXT("\x1b[25;1H\x1b[J\x1b[26;6H\330\340\220\216 %u MiB\373\344\211\324\256\247\210\326\233", "\x1b[25;1H\x1b[J\x1b[26;6HConfirm writes: %u MiB. Use a backed-up card."),writeMiB(c));
        printf(SD_TEXT("\x1b[30;21H[B \356\244]\x1b[30;50H[A \330\340]", "\x1b[30;21H[B Back]\x1b[30;50H[A Confirm]"));
        if(c->mode==READ_ONLY)printf(SD_TEXT("\x1b[34;4H\205\345\236\206\367\220\216\200\314\203\304\277\207", "\x1b[34;4HRead only includes one file preparation write."));
    }else{
        if(u->access.code){
            const char*why=u->access.reason==EMULATED?SD_TEXT("\265\227\204 emuMMC\373\344\324 sysMMC","emuMMC active. Use Atmosphere sysMMC."):
                u->access.reason==DETECTION_FAILED?SD_TEXT("\307\330\340 sysMMC","Cannot verify sysMMC"):
                SD_TEXT("eMMC USER \201\237\324","eMMC USER unavailable");
            printf("%s  0x%08X",why,u->access.code);
        }else if(r->state==FAILED&&r->error==NO_SPACE&&c->internal)
            printf(SD_TEXT("\333\365\201\350\373\344\212\325 1 GiB","Keep 1 GiB free on eMMC."));
        else if(r->state==FAILED)printf(SD_TEXT("\363\343 %08X  \322\323 %08X  %s", "Error %08X  Cleanup %08X  %s"),r->error,r->cleanupError,r->path);
        else printf(SD_TEXT("%s    \371\337\220\216 %u MiB   Q \204\353\207\260\235", "%s    Planned writes %u MiB   Q = software concurrency"),
            u->saveFailed?SD_TEXT("\234\240\212\252\250\347", "History write failed"):r->state==CANCELLED?SD_TEXT("\256\236\321", "Cancelled"):r->state==COMPLETE?SD_TEXT("\256\212\252", "Saved"):SD_TEXT("\254\334", "Ready"),writeMiB(c));
        printf(SD_TEXT("\x1b[43;4H[Y %s]\x1b[43;20H\301\243\364\332\230  A \361\273  L/R \346\276\x1b[43;66H[+ \360\222]", "\x1b[43;4H[Y %s]\x1b[43;20HD-pad Move  A Toggle  L/R Edit\x1b[43;66H[+ Exit]"),selected(c)==4?SD_TEXT("\236\321\217\361","Clear all"):SD_TEXT("\217\361","Select all"));
    }
}
