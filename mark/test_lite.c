// Verify font indices, screen edges, colour and renderer restoration on host.
#include <assert.h>
#include <sys/stat.h>
#include <time.h>
#include "platform.h"
#define LITE 1
#define LOGDIR "lite-sim"
typedef struct PrintConsole PrintConsole;
typedef struct {
    void (*drawChar)(PrintConsole*,int,int,int);
    void (*scrollWindow)(PrintConsole*);
    void (*flushAndSwap)(PrintConsole*);
} ConsoleRenderer;
struct PrintConsole {
    ConsoleRenderer*renderer;
    struct {const uint16_t *gfx;unsigned tileWidth,tileHeight,numChars;}font;
    unsigned fg;
};
typedef struct {struct {bool internal;} config;bool history;} UI;
static void liteUI(const UI*u);
#include "capture.h"
static void liteUI(const UI*u){
    (void)u;
    screen->fg=6;screen->renderer->drawChar(screen,0,0,128);
    screen->fg=7;screen->renderer->drawChar(screen,79,44,65);
}
int main(void){
    static uint16_t tiles[256][16];
    tiles[128][0]=0x8000;tiles[65][15]=1;
    ConsoleRenderer orig={0};
    PrintConsole con={.renderer=&orig,.font={&tiles[0][0],16,16,256},.fg=5};
    screen=&con;
    UI u={0};char name[64],path[180];
    assert(!takeShot(&u,name,sizeof name));
    assert(screen->renderer==&orig&&con.fg==5&&!recording);
    snprintf(path,sizeof path,SHOTDIR "/%s",name);
    assert(!rename(path,"lite.png"));assert(!rmdir(SHOTDIR)&&!rmdir(LOGDIR));
}
