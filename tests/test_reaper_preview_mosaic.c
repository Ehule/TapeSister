#include "tapesister/reaper_preview_mosaic.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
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
int main(void)
{
    float stereo[8]={.1f,.2f,.3f,.4f,.5f,.6f,.7f,.8f};
    TsRppPreviewAsset *a=calloc(1,sizeof(*a));TsRppPreviewCard *c=calloc(3,sizeof(*c));CHECK(a&&c);
    a->audio=(TsNativeAudio){stereo,4,8000,2,0,TS_NATIVE_UNKNOWN};strcpy(a->ref.original,"test.wav");
    for(int j=0;j<3;++j){
        c[j].item.track=1;c[j].item.position=.1+j*.0001;c[j].item.length=.00025;
        c[j].item.pan=-.2;c[j].gain=.75;c[j].fade_in=.00005;c[j].fade_out=.00005;
        c[j].first=1;c[j].last=3;c[j].color=0xff84729a;strcpy(c[j].item.name,"Trim");
    }
    c[2].status=TS_RPP_MISSING;c[2].asset=SIZE_MAX;strcpy(c[2].item.name,"Missing");
    TsRppPreview p={.assets=a,.cards=c,.asset_count=1,.card_count=3,.ready=2,.unavailable=1};
    char error[160]={0};CHECK(!ts_rpp_preview_scene(&p,0,error,sizeof(error)));
    TsMosaic *m=ts_rpp_preview_scene(&p,1,error,sizeof(error));CHECK(m);
    TsMosaicEvent *e=m->events;CHECK(e[0].source==e[1].source && e[0].source->sample.data!=stereo);
    CHECK(e[0].source->sample.channels==2 && !memcmp(e[0].source->sample.data,stereo,sizeof(stereo)));
    CHECK(e[0].first==1 && e[0].last==3 && !e[0].looping && e[0].start==.1);
    CHECK(e[0].x!=e[1].x && e[0].color==e[1].color);
    CHECK(e[2].muted && e[2].gain==0 && e[2].duration==c[2].item.length);
    CHECK(!MKDIR("rpp-scene-fixture"));CHECK(ts_mosaic_save(m,"rpp-scene-fixture",error,sizeof(error)));
    TsMosaic *loaded=ts_mosaic_create();CHECK(loaded && ts_mosaic_load(loaded,"rpp-scene-fixture",error,sizeof(error)));
    CHECK(loaded->events[0].first==1 && loaded->events[0].last==3 && loaded->events[2].muted);
    CHECK(loaded->events[0].color==e[0].color && loaded->events[0].start==e[0].start);
    ts_mosaic_free(loaded);ts_mosaic_free(m);free(a);free(c);
    CHECK(!remove("rpp-scene-fixture/mosaic.tsm"));CHECK(!remove("rpp-scene-fixture/mosaic-000.wav"));
    CHECK(!remove("rpp-scene-fixture/mosaic-001.wav"));CHECK(!RMDIR("rpp-scene-fixture"));
    puts("Native Mosaic preview creation and save/load: PASS");return 0;
}
