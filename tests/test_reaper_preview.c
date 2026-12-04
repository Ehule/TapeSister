#include "tapesister/reaper_preview.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#define RMDIR(p) _rmdir(p)
#else
#include <unistd.h>
#define MKDIR(p) mkdir(p,0700)
#define RMDIR(p) rmdir(p)
#endif
#define CHECK(x) do{if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void put(FILE *f,unsigned n,unsigned b){while(b--){CHECK(fputc(n&255,f)!=EOF);n>>=8;}}
static void wav(const char *path,unsigned channels)
{
    FILE *f=fopen(path,"wb");CHECK(f);unsigned bytes=8000*channels*2;
    CHECK(fwrite("RIFF",1,4,f)==4);put(f,36+bytes,4);CHECK(fwrite("WAVEfmt ",1,8,f)==8);
    put(f,16,4);put(f,1,2);put(f,channels,2);put(f,8000,4);put(f,16000*channels,4);put(f,2*channels,2);put(f,16,2);
    CHECK(fwrite("data",1,4,f)==4);put(f,bytes,4);
    for(unsigned i=0;i<8000;++i)for(unsigned j=0;j<channels;++j)put(f,(i%128)*8+4096*(j+1),2);
    CHECK(!fclose(f));
}
static void item(FILE *f,const char *name,double start,double length,double offset,int loop)
{
    fprintf(f," <ITEM\n POSITION %.17g\n LENGTH %.17g\n SOFFS %.17g\n LOOP %d\n FADEIN 1.5 0.1 0\n FADEOUT 1 0.05 0\n <SOURCE WAVE\n FILE \"%s\"\n >\n >\n",start,length,offset,loop,name);
}
int main(void)
{
    CHECK(!MKDIR("rpp-preview-fixture"));CHECK(!MKDIR("rpp-preview-fixture/archive"));
    wav("rpp-preview-fixture/mono.wav",1);wav("rpp-preview-fixture/stereo.wav",2);wav("rpp-preview-fixture/bformat.wav",4);wav("rpp-preview-fixture/archive/moved.wav",2);
    FILE *f=fopen("rpp-preview-fixture/song.rpp","wb");CHECK(f);fputs("<REAPER_PROJECT 0.1\n <TRACK\n NAME One\n",f);
    item(f,"mono.wav",.05,.25,.125,0);item(f,"mono.wav",.35,.25,.25,1);fputs(" >\n <TRACK\n NAME Two\n",f);
    item(f,"stereo.wav",.1,.5,0,0);item(f,"moved.wav",.5,.2,0,0);fputs(" >\n <TRACK\n",f);
    item(f,"bformat.wav",.2,.3,0,0);item(f,"missing.wav",.8,.1,0,0);item(f,"stereo.wav",1,1.25,.25,1);fputs(" >\n>\n",f);CHECK(!fclose(f));
    char error[160];TsRppPreview *p=ts_rpp_preview_open("rpp-preview-fixture/song.rpp",error,sizeof(error));CHECK(p && p->card_count==7 && p->asset_count==5);
    CHECK(p->cards[0].asset==p->cards[1].asset);
    ts_rpp_preview_inspect(p);CHECK(p->multichannel==1 && p->unknown_four==1);
    CHECK(ts_rpp_preview_scan_folder(p,"rpp-preview-fixture/archive",0,error,sizeof(error)));
    CHECK(p->assets[p->cards[3].asset].ref.state==TS_MEDIA_CANDIDATE);
    CHECK(ts_rpp_preview_scan_folder(p,"rpp-preview-fixture/archive",1,error,sizeof(error)));
    TsRppPreviewOptions o={TS_NATIVE_PRESERVE,TS_NATIVE_UNKNOWN,1024*1024};
    CHECK(ts_rpp_preview_prepare(p,&o,error,sizeof(error)) && p->ready==4 && p->unavailable==3);
    CHECK(p->cards[0].first==1000 && p->cards[0].last==3000 && p->cards[0].item.position==.05);
    CHECK(p->cards[0].color==p->cards[1].color && p->cards[1].color!=p->cards[2].color);
    CHECK(fabs(p->cards[0].fade_in-.1)<1e-9 && p->cards[0].item.fade_in_shape==1.5);
    size_t mono=p->cards[0].asset,stereo=p->cards[2].asset,foa=p->cards[4].asset;
    float m=p->assets[mono].audio.data[0],l=p->assets[stereo].audio.data[0],r=p->assets[stereo].audio.data[1];
    o.multichannel=TS_NATIVE_MONO;CHECK(ts_rpp_preview_prepare(p,&o,error,sizeof(error)) && p->ready==4); /* unknown never guessed */
    o.untagged_four=TS_NATIVE_FUMA;CHECK(ts_rpp_preview_prepare(p,&o,error,sizeof(error)) && p->ready==5);
    CHECK(p->assets[mono].audio.channels==1 && p->assets[stereo].audio.channels==2 && p->assets[foa].audio.channels==1);
    CHECK(m==p->assets[mono].audio.data[0] && l==p->assets[stereo].audio.data[0] && r==p->assets[stereo].audio.data[1]);
    o.multichannel=TS_NATIVE_STEREO;CHECK(ts_rpp_preview_prepare(p,&o,error,sizeof(error)) && p->ready==5);
    CHECK(p->assets[foa].audio.channels==2 && p->assets[foa].info.channels==4);
    CHECK(p->cards[5].status==TS_RPP_MISSING && p->cards[6].status==TS_RPP_UNSUPPORTED);
    o.memory_budget=32;CHECK(ts_rpp_preview_prepare(p,&o,error,sizeof(error)) && p->ready==0);
    ts_rpp_preview_free(p);
    CHECK(!remove("rpp-preview-fixture/mono.wav"));CHECK(!remove("rpp-preview-fixture/stereo.wav"));CHECK(!remove("rpp-preview-fixture/bformat.wav"));CHECK(!remove("rpp-preview-fixture/archive/moved.wav"));CHECK(!remove("rpp-preview-fixture/song.rpp"));CHECK(!RMDIR("rpp-preview-fixture/archive"));CHECK(!RMDIR("rpp-preview-fixture"));
    puts("RPP staging: timing, shared sources, relink, channel preservation, FOA preview and partial cases PASS");return 0;
}
