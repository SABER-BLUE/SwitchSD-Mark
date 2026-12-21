// Linux regression test and screenshot renderer. No device paths are opened.
#include <assert.h>
#include "lite.h"
static void dump(const char*file,int width,int height){
    FILE*f=fopen(file,"wb");assert(f);
    for(int i=0;i<height;i++)for(int j=0;j<width;j++){
        Pixel c=pixels[i*pitch+j];fputc((c>>11)*255/31,f);fputc(((c>>5)&63)*255/63,f);fputc((c&31)*255/31,f);fputc(255,f);
    }
    fclose(f);
}
static void checkCapture(UI*u,const char*label){
    char name[64],second[64],path[160];
    assert(!takeShot(u,name,sizeof name));
    assert(strstr(name,u->config.internal?"-eMMC-":"-SD-"));
    assert(strstr(name,u->history?"-History-":"-Mark-"));
    assert(!takeShot(u,second,sizeof second)&&strcmp(name,second));
    snprintf(path,sizeof path,SHOTDIR "/%s",second);assert(!unlink(path));
    snprintf(path,sizeof path,SHOTDIR "/%s",name);assert(!rename(path,label));
    assert(!rmdir(SHOTDIR)&&!rmdir(LOGDIR));
}
static void preview(void){
    for(unsigned i=0;i<=65535;i++){
        assert(blend(0,i,255)==i && blend(i,0,0)==i);
    }
    pitch=W+16;pixels=calloc(pitch*H,sizeof(Pixel));assert(pixels);
    UI u={.config=defaults};
    render(&u);dump("idle.rgba",W,H);
    u.confirm=true;render(&u);dump("confirm.rgba",W,H);
    u.confirm=false;u.data.state=COMPLETE;
    double demo[4][2]={{122.73,82.61},{113.42,75.83},{18.19,6.34},{9.84,4.22}};
    for(int i=0;i<4;i++)for(int j=0;j<2;j++){
        Score*s=&u.data.score[i][j];s->passes=1;s->bytes=64*MIB;
        s->ops=s->bytes/(blocks[u.config.row[i].block]*1024);
        s->duration=(u64)(1000*s->bytes/demo[i][j]);s->peak=depths[u.config.row[i].q];
    }
    u.row=3;u.col=2;render(&u);
    rect(477,19,301,50,9,0x453624);text(627,51,19,amber,1,SD_TEXT("界面示例   /   模拟数据", "Preview   /   Sample data"));
    dump("sample.rgba",W,H);checkCapture(&u,"sample.png");
    liteUI(&u);u.history=true;
    render(&u);liteUI(&u);
    book.count=1;
    Entry*e=&book.item[0];e->serial=14;e->start=e->end=166;e->size=2;
    strcpy(e->stamp,"2026-12-20 11:25:00");
    memcpy(e->scores,u.data.score,sizeof(e->scores));
    for(int i=0;i<4;i++){
        e->row[i].block=defaults.row[i].block;e->row[i].q=defaults.row[i].q;e->row[i].enabled=1;
    }
    book.current.mode=104;render(&u);liteUI(&u);
    rect(36,15,209,65,9,0x453624);text(140,55,17,amber,1,SD_TEXT("历史   /   模拟数据", "History   /   Sample"));
    dump("history.rgba",W,H);checkCapture(&u,"history.png");
    for(int i=0;i<=UNVERIFIED;i++){
        book.current=(Protocol){.reason=i,.error=i==UNVERIFIED?16501:0};
        e->end=i%2?104:0;e->cacheError=i%2;book.warning=1;render(&u);
    }
    book=(Book){0};u.history=false;
    line(0,0,256,256,base);logo(32,32,4);dump("icon.rgba",256,256);
    for(int mode=BOTH;mode<=WRITE_ONLY;mode++){
        u.config.mode=mode;u.available=1024*MIB;u.confirm=true;render(&u);u.confirm=false;
        u.data.state=FAILED;u.data.error=NO_SPACE;render(&u);u.data.error=1;render(&u);u.data.cleanupError=1;render(&u);
        u.data=(Report){.state=CANCELLED,.cacheError=1};render(&u);
        u.running=true;
        for(int act=READ;act<=PREP;act++){
            u.data=(Report){.state=MEASURING,.row=0,.action=act,.total=8};render(&u);
        }
        u.data.state=ALLOCATING;render(&u);u.data.state=CLEANUP;u.stopping=true;render(&u);
        u.running=u.stopping=false;
    }
    u=(UI){.config=defaults};u.config.internal=true;u.available=8LL*1024*MIB;
    render(&u);dump("user.rgba",W,H);checkCapture(&u,"user.png");liteUI(&u);
    u.confirm=true;render(&u);dump("write.rgba",W,H);liteUI(&u);
    u.confirm=false;
    for(int reason=DETECTION_FAILED;reason<=SPACE_QUERY_FAILED;reason++){
        u.access=(Access){reason,0xd006,-1};render(&u);liteUI(&u);
        if(reason==EMULATED)dump("blocked.rgba",W,H);
    }
    u.access=(Access){0};
    u.history=true;book.internal=true;render(&u);liteUI(&u);
    book.count=1;*e=(Entry){.serial=1};render(&u);liteUI(&u);
    book=(Book){0};
    char fname[64];
    assert(!mkdir(LOGDIR,0700));int fd=open(SHOTDIR,O_CREAT|O_WRONLY|O_EXCL,0600);assert(fd>=0&&!close(fd));
    assert(takeShot(&u,fname,sizeof fname)==ENOTDIR);
    assert(!unlink(SHOTDIR)&&!rmdir(LOGDIR));
    FILE*full=fopen("/dev/full","wb");assert(full);
    assert(!writePng(full,graphicLine,pixels));fclose(full);
    free(pixels);pixels=NULL;
    assert(takeShot(&u,fname,sizeof fname)==EINVAL);
    puts("PASS PNG main/history/eMMC, padded pitch, unique files, invalid folder, full disk, invalid frame");
}
static Report run(Plan cfg,int inject){
    fault=inject;assert(!beginRun(cfg,NULL));
    if(fault==6){
        while(snapshot().blocksDone==0&&!atomic_load(&finished))pauseBriefly();
        atomic_store(&cancelRun,true);
    }
    while(!atomic_load(&finished)){Report z=snapshot();assert(z.step<=z.total);usleep(250);}
    join(&monitor);Report r=snapshot();assert(!r.cleanupError);
    if(*r.path)assert(access(r.path+1,F_OK)!=0);
    return r;
}
static void testResponsive(void){
    // If a publish is interrupted, keep the last frame. Never spin in the UI.
    Report prior={.step=17};
    assert(!atomic_flag_test_and_set(&guard));
    assert(!trySnapshot(&prior)&&prior.step==17);
    atomic_flag_clear(&guard);
    fault=0;
    UI u={.running=true,.config=defaults};
    Plan *c=&u.config;c->size=0;c->mode=WRITE_ONLY;
    for(int i=1;i<ROWS;i++)c->row[i].enabled=false;
    pitch=W;pixels=calloc(W*H,sizeof(Pixel));assert(pixels);
    const int states[]={0,MEASURING,MEASURING,MEASURING,CLEANUP,SAVING};
    for(int op=HOLD_WRITE;op<=HOLD_SAVE;op++){
        c->internal=op==HOLD_DELETE;
        c->mode=op==HOLD_READ?BOTH:WRITE_ONLY;
        atomic_store(&hold,op);u.startedAt=ns();
        assert(!beginRun(*c,recordRun));
        while(atomic_load(&waiting)!=op){
            assert(!atomic_load(&finished)&&ns()-u.startedAt<10000000000ULL);
            pauseBriefly();
        }
        unsigned before=elapsedTenths(&u);
        Pixel lastTimer[40][270];
        unsigned changes=0;
        for(int frame=0;frame<9;frame++){
            assert(trySnapshot(&u.data)&&u.data.state==states[op]);
            assert(u.data.flushing==(op==HOLD_SYNC));
            if(op==HOLD_SYNC)assert(u.data.blocksDone==u.data.blockCount);
            if(op>=HOLD_DELETE)assert(u.data.score[0][WRITE].passes==1);
            assert(!atomic_load(&finished));
            render(&u);liteUI(&u);
            bool changed=false;
            for(int y=0;y<40;y++){
                const Pixel *src=pixels+(y+25)*pitch+490;
                if(frame&&memcmp(lastTimer[y],src,sizeof lastTimer[y]))changed=true;
                memcpy(lastTimer[y],src,sizeof lastTimer[y]);
            }
            if(changed)changes++;
            usleep(125000);
        }
        unsigned ticks=elapsedTenths(&u)-before;
        assert(ticks>=10&&changes==8);
        printf("\nPASS responsive UI at gate %d, 9 frames in %u tenths\n",op,ticks);
        if(op==HOLD_WRITE)atomic_store(&cancelRun,true);
        atomic_store(&hold,0);join(&monitor);
        Report r=snapshot();
        assert(atomic_load(&finished)&&!r.saveFailed&&!r.cleanupError);
        assert(!atomic_load(&waiting)&&access(r.path+1,F_OK)!=0);
        if(op==HOLD_WRITE)assert(r.state==CANCELLED&&access(LOGNAME,F_OK)!=0);
        else{
            assert(r.state==COMPLETE&&book.count==(op==HOLD_SAVE?3:op==HOLD_SYNC?2:1));
            if(op==HOLD_READ)assert(r.score[0][READ].passes==1);
        }
    }
    // A history write failure must not lose the completed scores.
    assert(!unlink(LOGNAME)&&!unlink(USERLOG)&&!rmdir(LOGDIR));
    FILE *block=fopen(LOGDIR,"w");assert(block&&!fclose(block));
    assert(!beginRun(*c,recordRun));join(&monitor);
    Report r=snapshot();assert(r.state==COMPLETE&&r.saveFailed&&r.score[0][WRITE].passes==1);
    assert(!unlink(LOGDIR));book=(Book){0};
    u.data=(Report){.state=CHECKING};render(&u);liteUI(&u);
    free(pixels);pixels=NULL;
    puts("\nPASS nonblocking snapshot, stalled Q8 cancellation, slow flush, cleanup, history verification and failed save");
}
static void testProtocol(void){
    char page[512];memset(page,' ',511);page[511]='\n';
    const char*raw="S166/1 10 31 166 0 0 14 89 14 14 14 14 4 1536 166 END\n";
    memcpy(page,raw,strlen(raw));
    Protocol a=parsePage(page);assert(a.mode==166 && a.seq==10);
    assert(matchPages(a,a).reason==STALE);
    page[8]='1';assert(matchPages(a,parsePage(page)).mode==166);
    page[17]='1';assert(parsePage(page).reason==SWITCHING);
    memset(page,' ',511);
    raw="S166/1 22 31 104 0 104 0 0 0 0 0 0 0 0 166 END\n";
    memcpy(page,raw,strlen(raw));Protocol b=parsePage(page);
    assert(b.mode==104 && b.error==104 && matchPages(a,b).reason==SWITCHING);
    memset(page,' ',511);raw="S166/1 24 31 200 0 0 0 0 0 0 0 0 0 0 0 END\n";
    memcpy(page,raw,strlen(raw));assert(parsePage(page).mode==200);
    memset(page,' ',511);raw="S166/1 26 31 166 0 0 6 89 14 14 14 14 2 1536 166 END\n";
    memcpy(page,raw,strlen(raw));assert(parsePage(page).reason==UNVERIFIED);
    memset(page,' ',511);raw="S166/1 26 31 104 0 16501 0 0 0 0 0 0 0 0 104 END\n";
    memcpy(page,raw,strlen(raw));Protocol x=parsePage(page);
    assert(!x.mode&&x.error==16501&&x.reason==UNVERIFIED);
    memset(page,' ',511);raw="S166/1 26 31 104 0 16699 0 0 0 0 0 0 0 0 104 END\n";
    memcpy(page,raw,strlen(raw));assert(parsePage(page).reason==INVALID);
    page[511]=0;assert(parsePage(page).reason==INVALID);
    memset(page,0,512);strcpy(page,"[S166]\nversion=1\nstatus=offline\n");page[511]='\n';
    assert(!parsePage(page).mode);
}
static void testTouch(void){
    UI screen={0};
    assert(hitTest(&screen,890,682).action==SHOT);
    screen.confirm=true;assert(hitTest(&screen,890,682).action==NONE);
    screen.confirm=false;screen.running=true;assert(hitTest(&screen,890,682).action==BACK);
    screen.running=false;screen.history=true;assert(hitTest(&screen,620,682).action==SHOT);
    Gesture g={0};UI u={.config=defaults};
    for(int i=0;i<30;i++)assert(!gesture(&g,&u,1,1,90,121).action);
    handleEdit(&u,gesture(&g,&u,0,0,0,0));assert(u.config.size==3);
    gesture(&g,&u,1,1,220,126);gesture(&g,&u,1,1,104,121);
    handleEdit(&u,gesture(&g,&u,0,0,0,0));assert(u.config.size==2);
    gesture(&g,&u,1,1,1000,120);gesture(&g,&u,2,1,1000,120);
    assert(!gesture(&g,&u,0,0,0,0).action);
    for(int i=0;i<4;i++){
        int y=250+89*i;
        handleEdit(&u,hitTest(&u,90,y));assert(!u.config.row[i].enabled);
        handleEdit(&u,hitTest(&u,280,y));assert(u.config.row[i].block!=defaults.row[i].block);
        handleEdit(&u,hitTest(&u,420,y));assert(u.config.row[i].q!=defaults.row[i].q);
    }
    handleEdit(&u,hitTest(&u,1040,124));assert(!u.confirm);
    handleEdit(&u,hitTest(&u,123,685));assert(selected(&u.config)==4);
    handleEdit(&u,hitTest(&u,1040,124));assert(u.confirm);
    assert(hitTest(&u,866,477).action==OK && hitTest(&u,332,479).action==BACK && !hitTest(&u,640,119).action);
    u.confirm=false;u.running=true;assert(hitTest(&u,1120,120).action==BACK);
    u.running=false;handleEdit(&u,hitTest(&u,620,50));assert(u.history&&!book.count);
    assert(hitTest(&u,120,680).action==BACK && hitTest(&u,1090,680).action==REFRESH);
    gesture(&g,&u,1,1,890,300);gesture(&g,&u,1,1,491,290);
    assert(gesture(&g,&u,0,0,0,0).action==OLDER);
    puts("PASS single tap, multi-touch rejection, swipe, history, confirmation, stop and protocol states");
}
static void testHistory(Plan p,Report r){
    assert(r.before.mode==104&&r.after.mode==104);
    r.after.mode=166;
    for(int i=0;i<35;i++)assert(recordRun(&p,&r));
    book=(Book){0};fakeMode=200;openHistory(false);
    assert(book.count==32 && currentEntry()->serial==35 && currentEntry()->start==104&&currentEntry()->end==166 && book.current.mode==200);
    browse(-1);assert(currentEntry()->serial==4);browse(1);assert(currentEntry()->serial==35);
    r.state=CANCELLED;assert(!recordRun(&p,&r));
    r.state=FAILED;assert(!recordRun(&p,&r));
    int fd=open(LOGNAME,O_WRONLY);assert(fd>=0 && write(fd,"bad",3)==3);assert(!close(fd));
    assert(loadBook()&&book.warning==1&&book.count==31);
    assert(!truncate(LOGNAME,1));r.state=COMPLETE;
    assert(!loadBook()&&!recordRun(&p,&r));
    assert(!unlink(LOGNAME)&&!rmdir(LOGDIR));
    puts("PASS history save, reopen, 32-slot limit, wrap, timestamps, live vs saved, corrupt record, truncated file");
}
static void testInternal(void){
    fault=0;
    UI u={.config=defaults};Hit select=hitTest(&u,990,46);
    assert(select.action==TARGET&&!u.config.internal);
    mockEmu=1;handleEdit(&u,select);
    assert(u.config.internal&&u.access.reason==EMULATED);
    handleEdit(&u,(Hit){.action=START});assert(!u.confirm);
    Plan p=u.config;p.size=0;
    assert(run(p,0).blocked==EMULATED);mockEmu=2;
    assert(run(p,0).blocked==EMULATED);mockEmu=0;
    mockDetectError=0x56;assert(run(p,0).blocked==DETECTION_FAILED);
    assert(!mockUserOpens&&!mockUserCreates);mockDetectError=0;
    mockOpenError=0x77;Report r=run(p,0);
    assert(r.blocked==USER_DENIED&&r.error==0x77&&!mockUserCreates);mockOpenError=0;
    assert(run(p,1).error==NO_SPACE&&!mockUserCreates);
    assert(run(p,9).blocked==SPACE_QUERY_FAILED&&!mockUserCreates);
    assert(run(p,10).error==NO_SPACE&&!mockUserCreates);
    fault=0;handleEdit(&u,select);assert(!u.config.internal&&!u.access.code);
    handleEdit(&u,select);handleEdit(&u,(Hit){.action=START});assert(u.confirm);
    assert(!hitTest(&u,990,46).action);
    handleEdit(&u,select);assert(u.config.internal);
    mockEmu=1;assert(run(p,0).blocked==EMULATED&&!mockUserCreates);mockEmu=0;
    r=run(p,0);
    assert(r.state==COMPLETE&&r.internal&&r.step==8&&r.total==8);
    assert(!r.before.mode&&!r.after.mode&&!strncmp(r.path,"/SSBM",5));
    assert(recordRun(&p,&r)&&!access(USERLOG,F_OK)&&access(LOGNAME,F_OK)!=0);
    openHistory(true);assert(book.count==1&&book.internal&&!book.current.mode);
    openHistory(false);assert(!book.count&&!book.internal&&book.current.mode);
    Plan onSD=p;onSD.internal=false;assert(!recordRun(&onSD,&r));
    Report card=run(onSD,0);assert(recordRun(&onSD,&card)&&book.count==1);
    p.mode=READ_ONLY;r=run(p,0);
    assert(r.state==COMPLETE&&r.step==5&&!r.score[0][1].passes&&recordRun(&p,&r));
    assert(book.count==2&&book.internal);
    openHistory(false);assert(book.count==1&&book.current.mode);
    p.mode=WRITE_ONLY;
    assert(run(p,3).error==123);assert(run(p,4).error==456);
    assert(run(p,7).error==EEXIST);assert(run(p,6).state==CANCELLED);
    assert(run(p,0).state==COMPLETE);
    fault=8;assert(!beginRun(p,NULL));join(&monitor);r=snapshot();
    assert(r.state==FAILED&&r.cleanupError==EACCES&&!recordRun(&p,&r)&&!unlink(r.path+1));
    assert(mockUserOpens==mockUserCloses+1); // one denied open
    assert(!unlink(LOGNAME)&&!unlink(USERLOG)&&!rmdir(LOGDIR));book=(Book){0};
    puts("PASS eMMC sequential/random, modes, preflight, emuMMC, query failure, denial, 1 GiB reserve, cancel, file isolation and independent histories");
}
int main(int argc,char**argv){
    if(argc==3){
        FILE *f=fopen(argv[1],"rb");assert(f);
        char page[513]={};unsigned n=0,bad=0;
        while(fread(page,512,1,f)==1){
            unsigned mode,error;
            assert(sscanf(page,"S166/1 %*u %*u %u %*u %u",&mode,&error)==2);
            Protocol a=parsePage(page);assert(a.error==error);
            if(error){assert(!a.mode && a.reason==UNVERIFIED);bad++;}
            else assert(a.mode==mode);
            n++;
        }
        assert(n>2000&&bad>=20);fclose(f);
        printf("PASS %u R3 pages, %u protected faults\n",n,bad);return 0;
    }
    if(argc==2){
        FILE *frames=fopen(argv[1],"rb");assert(frames);
        char page[512];int n=0;
        while(fread(page,512,1,frames)==1){
            Protocol p=parsePage(page);
            assert(p.mode==((n<=40&&n%2)?166:104));
            assert((p.error!=0)==(n>40));
            n++;
        }
        fclose(frames);assert(n==49);puts("PASS 49 DDR166 Direct R2 mock pages");return 0;
    }
    preview();puts("PASS embedded fonts and RGB565 rendering");
    char tmp[]="/tmp/sdmark-XXXXXX";assert(mkdtemp(tmp)&&!chdir(tmp));
    testProtocol();testTouch();testInternal();testResponsive();
    UI u={.config=defaults};
    change(&u,-1);assert(u.config.size==1);
    u.row=1;u.col=2;change(&u,1);assert(u.config.row[0].q==0);
    u.col=0;change(&u,1);assert(selected(&u.config)==3);
    assert(mbps((Score){.bytes=1000000,.duration=1000000000})==1);
    assert(iops((Score){.ops=5000,.duration=500000000})==10000);
    for(unsigned count=16;count<=524288;count*=2)for(unsigned round=0;round<5;round++){
        unsigned char*seen=calloc(count,1);assert(seen);unsigned different=0;
        for(unsigned i=0;i<count;i++){
            unsigned j=permute(i,count,0xe1c753u+round*0x63b31u);
            assert(j<count&&!seen[j]);seen[j]=1;different+=j!=i;
        }
        assert(different>count/2);free(seen);
    }
    puts("PASS random full coverage, units and editable settings");
    Plan p=defaults;p.size=0;p.rounds=1;p.row[1].q=1;
    Report r=run(p,0);assert(r.state==COMPLETE && r.step==16 && r.total==16);
    for(int i=0;i<4;i++)for(int j=0;j<2;j++){
        Score s=r.score[i][j];assert(s.passes==2&&s.bytes==32*MIB&&s.duration);
        assert(s.ops==s.bytes/(blocks[p.row[i].block]*1024)&&s.peak>=1&&s.peak<=depths[p.row[i].q]);
        printf("%s %s configured Q%u, peak Q%u, ops %lu\n",i<2?"SEQ":"RND",j?"write":"read",depths[p.row[i].q],s.peak,(unsigned long)s.ops);
    }
    testHistory(p,r);
    p.rounds=0;for(int i=1;i<4;i++)p.row[i].enabled=false;
    p.mode=READ_ONLY;r=run(p,0);
    assert(writeMiB(&p)==16&&r.state==COMPLETE&&r.total==2&&r.score[0][0].passes==1&&!r.score[0][1].passes);
    r=run(p,5);assert(r.cacheError==99&&r.state==COMPLETE);
    assert(run(p,2).error==SHORT_READ);
    p.mode=WRITE_ONLY;r=run(p,0);assert(r.total==1&&r.score[0][1].passes==1&&!r.score[0][0].passes);
    assert(run(p,1).error==NO_SPACE);assert(run(p,3).error==123);assert(run(p,4).error==456);
    p.row[0].q=0;r=run(p,6);assert(r.state==CANCELLED&&!r.score[0][1].passes);
    r=run(p,7);assert(r.error==EEXIST && !r.cleanupError);
    fault=8;assert(!beginRun(p,NULL));join(&monitor);r=snapshot();
    assert(r.state==FAILED && r.cleanupError==EACCES && !unlink(r.path+1));
    p.row[0].enabled=false;assert(run(p,0).error==BAD_PLAN);
    assert(!chdir("/")&&!rmdir(tmp));
    puts("PASS read/write, repeats, cache warning, low space, short read, write/flush errors, cancellation, collision, cleanup and deletion failure");
    return 0;
}
