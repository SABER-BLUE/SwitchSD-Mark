static void render(const UI*u){
    if(!u->history){renderTest(u);return;}
    const Entry*e=currentEntry();
    line(0,0,W,H,base);logo(38,24,1);
    text(104,58,27,white,0,SD_TEXT("测速历史", "History"));
    text(258,56,17,muted,0,"SwitchSD Mark   /   1.4.0");
    if(u->config.internal){
        rect(848,19,394,55,12,0x3b3025);
        text(1045,55,20,amber,1,SD_TEXT("机身存储   /   eMMC USER","Internal storage   /   eMMC USER"));
    }else{
        Protocol a=book.current;
        text(830,54,18,muted,2,SD_TEXT("当前 SD 协议", "Current SD mode"));
        rect(849,19,164,55,12,a.mode?0x17453f:0x473526);
        text(931,55,22,a.mode?green:amber,1,"%s",a.mode?modeName(a.mode):a.reason==SWITCHING?SD_TEXT("切换中", "Switching"):SD_TEXT("未确认", "Unknown"));
        const char*why=a.reason==UNAVAILABLE?SD_TEXT("未连接驱动", "No driver"):a.reason==INVALID?SD_TEXT("无实时回执", "No live data"):
            a.reason==STALE?SD_TEXT("状态未刷新", "Stale status"):a.reason==SWITCHING?SD_TEXT("等待稳定", "Waiting"):a.reason==UNVERIFIED?SD_TEXT("无法核验", "Unverified"):SD_TEXT("驱动实时读取", "Live");
        if(a.error)text(1240,54,17,amber,2,"%s  E%u",why,a.error);
        else text(1240,54,17,muted,2,"%s",why);
    }
    if(e){
        Plan c;Report r;unpackEntry(e,&c,&r);
        rect(36,94,427,64,10,panel);
        text(53,134,18,muted,0,"#%llu",(unsigned long long)e->serial);
        text(444,134,20,white,2,"%s",e->stamp);
        rect(475,94,355,64,10,panel);
        text(652,134,19,white,1,SD_TEXT("%u MiB    /    %u 轮    /    %s", "%u MiB   /   %ux   /   %s"),sizes[c.size],repeats[c.rounds],modes[c.mode]);
        rect(842,94,402,64,10,panel);
        if(u->config.internal)text(1043,134,19,amber,1,"sysMMC    /    USER");
        else {
        text(862,134,17,muted,0,SD_TEXT("测速前后", "Before / after"));
        text(1226,134,19,e->start&&e->start==e->end?green:amber,2,"%s  →  %s",modeName(e->start),modeName(e->end));
        }
        drawScores(&c,&r,-1,0);
        line(39,577,1202,1,raised);
        const char*note=u->config.internal?SD_TEXT("机身 USER 文件测速   ·   队列为软件并发","eMMC file I/O   ·   Q is software concurrency"):!e->start||!e->end?SD_TEXT("-- 表示当时未取得有效协议", "-- means the mode was unavailable"):e->start!=e->end?SD_TEXT("测速前后档位不同，请分开复测", "SD mode changed. Repeat each mode separately."):SD_TEXT("测速前后档位一致", "Same mode at start and finish");
        text(40,614,18,u->config.internal||(e->start&&e->start==e->end)?muted:amber,0,"%s",note);
        if(e->cacheError)text(1239,614,17,amber,2,SD_TEXT("清缓存失败 0x%08X", "Cache error 0x%08X"),e->cacheError);
        else if(book.warning)text(1239,614,17,amber,2,SD_TEXT("已跳过 %u 条异常记录", "Skipped %u invalid entries"),book.warning);
        else text(1239,614,17,muted,2,SD_TEXT("左右滑动翻页    ·    最近 32 条", "Swipe to browse   ·   Last 32 runs"));
    }else{
        rect(36,100,1208,505,18,panel);
        text(640,326,27,white,1,"%s",book.warning?SD_TEXT("历史文件读取失败", "Could not read history"):SD_TEXT("还没有测速记录", "No results yet"));
        text(640,382,19,muted,1,"%s",book.warning?(u->config.internal?"history-emmc-v1.bin":SD_TEXT("请检查 SD 卡上的 history-v1.bin", "Check history-v1.bin on the SD card")):SD_TEXT("完整跑完一组测试后，成绩会自动保存到这里", "Completed runs are saved here automatically"));
    }
    line(0,649,W,71,0x111d2d);
    const int x[]={35,334,735,1010},w[]={230,203,201,235};
    const char*buttons[]={SD_TEXT("B   返回测速", "B   Benchmark"),SD_TEXT("L   较新", "L   Newer"),SD_TEXT("R   较早", "R   Older"),u->config.internal?SD_TEXT("X   刷新历史","X   Reload"):SD_TEXT("X   刷新协议", "X   Refresh")};
    for(int i=0;i<4;i++){
        field(x[i],656,w[i],56,false,raised);
        text(x[i]+w[i]/2,692,18,i==0||i==3?green:book.count>1?white:dim,1,"%s",buttons[i]);
    }
    text(557,55,18,white,1,"%d / %d",book.count?book.pos+1:0,book.count);
    field(549,656,173,56,false,raised);
    text(635,692,18,green,1,SD_TEXT("ZL   截屏","ZL   Screenshot"));
}
