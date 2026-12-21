#pragma once
// RGB565 -> RGB8 PNG, one scanline at a time. A single fixed-Huffman
// DEFLATE block uses distance 3 for repeated pixels (large flat UI fills).
#define SHOTDIR LOGDIR "/screenshots"
enum { SHOT_W=1280,SHOT_H=720 };
typedef void (*GetLine)(void*,unsigned,uint16_t*);
typedef struct {
    FILE *out;
    u32 crc[256],bits,nbit,a,b;
    size_t used;
    unsigned char buf[16384];
    uint16_t row[SHOT_W];
    bool bad;
} Png;
static void be32(unsigned char*p,u32 x){p[0]=x>>24;p[1]=x>>16;p[2]=x>>8;p[3]=x;}
static void pngChunk(Png*p,const char*name,const unsigned char*data,size_t n){
    unsigned char head[8],tail[4];be32(head,n);memcpy(head+4,name,4);
    u32 c=~0u;
    for(int i=4;i<8;i++)c=(c>>8)^p->crc[(c^head[i])&255];
    for(size_t i=0;i<n;i++)c=(c>>8)^p->crc[(c^data[i])&255];
    be32(tail,~c);
    if(fwrite(head,1,8,p->out)!=8||(n&&fwrite(data,1,n,p->out)!=n)||fwrite(tail,1,4,p->out)!=4)p->bad=true;
}
static void pngByte(Png*p,unsigned x){
    p->buf[p->used++]=(unsigned char)x;
    if(p->used==sizeof p->buf){pngChunk(p,"IDAT",p->buf,p->used);p->used=0;}
}
static void putBits(Png*p,unsigned x,unsigned n){
    p->bits|=x<<p->nbit;p->nbit+=n;
    while(p->nbit>=8){pngByte(p,p->bits);p->bits>>=8;p->nbit-=8;}
}
static void huff(Png*p,unsigned s){
    unsigned n=8,x;
    if(s<144)x=48+s;
    else if(s<256){n=9;x=400+s-144;}
    else if(s<280){n=7;x=s-256;}
    else x=192+s-280;
    unsigned r=0;
    for(unsigned i=0;i<n;i++){r=(r<<1)|(x&1);x>>=1;}
    putBits(p,r,n);
}
static void repeatRGB(Png*p,unsigned n){
    static const unsigned short baseLen[]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
    unsigned i=28;
    while(baseLen[i]>n)i--;
    huff(p,257+i);
    if(i>=8&&i<28)putBits(p,n-baseLen[i],i/4-1);
    putBits(p,8,5); // distance code 2, bit reversed
}
static bool writePng(FILE*out,GetLine get,void*src){
    Png*p=calloc(1,sizeof *p);if(!p){errno=ENOMEM;return false;}
    p->out=out;p->a=1;
    for(unsigned i=0;i<256;i++){
        u32 v=i;
        for(int j=0;j<8;j++)v=(v>>1)^((v&1)?0xedb88320u:0);
        p->crc[i]=v;
    }
    unsigned char header[13]={0};be32(header,SHOT_W);be32(header+4,SHOT_H);header[8]=8;header[9]=2;
    p->bad=fwrite("\x89PNG\r\n\x1a\n",1,8,out)!=8;
    pngChunk(p,"IHDR",header,13);
    pngByte(p,0x78);pngByte(p,1);putBits(p,3,3);
    for(unsigned y=0;y<SHOT_H&&!p->bad;y++){
        get(src,y,p->row);
        huff(p,0);p->b+=p->a; // filter None
        for(unsigned i=0;i<SHOT_W;){
            unsigned c=p->row[i++],k=1;
            while(i<SHOT_W&&p->row[i]==c){i++;k++;}
            unsigned r=(c>>11)*255/31,g=((c>>5)&63)*255/63,b=(c&31)*255/31;
            huff(p,r);huff(p,g);huff(p,b);
            // Sum all k copies into Adler-32 without materializing the RGB row.
            unsigned sum=r+g+b;
            p->b+=k*(3*p->a+3*r+2*g+b)+3*sum*(k*(k-1)/2);
            p->a+=k*sum;
            for(unsigned j=k-1;j;){
                unsigned run=j>86?86:j;
                repeatRGB(p,3*run);j-=run;
            }
        }
        p->a%=65521;p->b%=65521; // at most 3841 bytes per reduction
    }
    if(!p->bad){
        huff(p,256);
        if(p->nbit)pngByte(p,p->bits);
        pngByte(p,p->b>>8);pngByte(p,p->b);pngByte(p,p->a>>8);pngByte(p,p->a);
        if(p->used)pngChunk(p,"IDAT",p->buf,p->used);
        pngChunk(p,"IEND",NULL,0);
    }
    bool ok=!p->bad&&!ferror(out);
    free(p);return ok;
}
// Return zero only after a complete close. Never truncate a previous image.
static int saveShot(GetLine get,void*src,bool internal,bool history,char*name,size_t cap){
#ifdef __SWITCH__
    if(mkdir("sdmc:/switch",0777)&&errno!=EEXIST)return errno;
#endif
    if(mkdir(LOGDIR,0777)&&errno!=EEXIST)return errno;
    if(mkdir(SHOTDIR,0777)&&errno!=EEXIST)return errno;
    time_t t=time(NULL);struct tm cal;char stamp[32];
    if(t<=0||!localtime_r(&t,&cal)||!strftime(stamp,sizeof stamp,"%Y%m%d-%H%M%S",&cal))
        snprintf(stamp,sizeof stamp,"%016llX",(unsigned long long)ns());
    char path[160];int fd=-1;
    for(unsigned i=0;i<1000;i++){
        int n=snprintf(name,cap,"%s-%s-%s-%03u.png",stamp,internal?"eMMC":"SD",history?"History":"Mark",i);
        if(n<0||(size_t)n>=cap)return ENAMETOOLONG;
        n=snprintf(path,sizeof path,SHOTDIR "/%s",name);
        if(n<0||(size_t)n>=sizeof path)return ENAMETOOLONG;
        fd=open(path,O_WRONLY|O_CREAT|O_EXCL,0666);
        if(fd>=0)break;
        if(errno!=EEXIST)return errno?errno:EIO;
    }
    if(fd<0)return EEXIST;
    FILE*out=fdopen(fd,"wb");int err=0;
    if(!out){err=errno?errno:EIO;close(fd);}
    else{
        errno=0;
        if(!writePng(out,get,src)||fflush(out)||fsync(fd))err=errno?errno:EIO;
        if(fclose(out)&&!err)err=errno?errno:EIO;
    }
    if(err)unlink(path);
    return err;
}
