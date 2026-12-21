#pragma once
#include "png.h"
#ifdef LITE
// Record only the cells for one redraw. Keep libnx's native renderer intact.
typedef struct {unsigned char glyph,colour;} ShotCell;
typedef struct {ShotCell cell[45][80];const uint16_t *tiles;} TextFrame;
static TextFrame *recording;
static PrintConsole *screen;
static void recordChar(PrintConsole *c,int x,int y,int code){
    if((unsigned)x>=80||(unsigned)y>=45||(unsigned)code>=c->font.numChars)return;
    recording->cell[y][x]=(ShotCell){(unsigned char)code,(unsigned char)c->fg};
}
static void recordScroll(PrintConsole*c){
    (void)c;
    memmove(recording->cell,recording->cell+1,44*sizeof recording->cell[0]);
    memset(recording->cell[44],0,sizeof recording->cell[0]);
}
static void recordFlush(PrintConsole*c){(void)c;}
static void liteLine(void*src,unsigned y,uint16_t*row){
    const TextFrame*t=src;
    for(unsigned j=0;j<80;j++){
        ShotCell c=t->cell[y/16][j];
        unsigned bits=t->tiles[c.glyph*16+(y%16)];
        // Lite uses the default black background and regular ANSI colours.
        static const uint16_t palette[]={0,0x8000,0x0400,0x8400,0x0010,0x8010,0x0410,0xc618};
        for(unsigned i=0;i<16;i++)row[16*j+i]=(bits&(0x8000>>i))?palette[c.colour&7]:0;
    }
}
static int takeShot(const UI*u,char*file,size_t cap){
    if(!screen||!screen->font.gfx||screen->font.tileWidth!=16||screen->font.tileHeight!=16)return EINVAL;
    TextFrame *t=calloc(1,sizeof *t);
    if(!t)return ENOMEM;
    t->tiles=screen->font.gfx;
    ConsoleRenderer mirror={.drawChar=recordChar,.scrollWindow=recordScroll,.flushAndSwap=recordFlush};
    fflush(stdout);
    PrintConsole original=*screen;
    recording=t;
    screen->renderer=&mirror;
    liteUI(u);
    fflush(stdout);
    *screen=original;
    recording=NULL;
    int rc=saveShot(liteLine,t,u->config.internal,u->history,file,cap);
    free(t);return rc;
}
#else
_Static_assert(W==SHOT_W && H==SHOT_H,"PNG dimensions match UI");
static void graphicLine(void*src,unsigned y,uint16_t*row){
    memcpy(row,(const Pixel*)src+y*pitch,W*sizeof(Pixel));
}
static int takeShot(const UI*u,char*file,size_t cap){
    if(!pixels||pitch<W)return EINVAL;
    return saveShot(graphicLine,pixels,u->config.internal,u->history,file,cap);
}
#endif
