#include "tapesister/spatial_encoder.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define PI 3.14159265358979323846
#define CHECK(c) do { if(!(c)){fprintf(stderr,"line %d: %s\n",__LINE__,#c);exit(1);} } while(0)
static int near(double a,double b){return fabs(a-b)<1e-6;}
static int collect(const TsRppItem *item,void *data)
{
    TsRppEncoder *p=data;
    CHECK(item->track>=1 && item->track<=6);
    p[item->track-1]=item->encoder_hint;
    return 1;
}
int main(void)
{
    /* Deliberately place FX after ITEM on track 1. Ignore bypassed/offline
       encoders, recognize quoted names, and refuse unsupported/ambiguous ones. */
    const char *item="<ITEM\n POSITION 0\n LENGTH 2\n <SOURCE WAVE\n FILE test.wav\n >\n >\n";
    const char *fx[]={
        "<FXCHAIN\n BYPASS 0 0 0\n <JS \"ATK/FOA/Encode/Stereo\" \"\"\n >\n >\n",
        "<FXCHAIN\n BYPASS 1 0 0\n <JS ATK/FOA/Encode/Stereo\n >\n BYPASS 0 0 0\n <JS ATK/FOA/Encode/Planewave\n >\n >\n",
        "FX 0\n <FXCHAIN\n BYPASS 0 0 0\n <JS ATK/FOA/Encode/Omni\n >\n >\n",
        "<FXCHAIN\n BYPASS 0 1 0\n <JS ATK/FOA/Encode/Omni\n >\n >\n",
        "<FXCHAIN\n BYPASS 0 0 0\n <JS ATK/FOA/Encode/Omni\n >\n BYPASS 0 0 0\n <JS ATK/FOA/Encode/Planewave\n >\n >\n",
        "<FXCHAIN\n <JS ATK/FOA/Encode/Unknown\n >\n >\n"
    };
    FILE *f=tmpfile();CHECK(f);fputs("<REAPER_PROJECT 0.1\n",f);
    for(unsigned i=0;i<6;++i){fputs("<TRACK\n",f);fputs(item,f);fputs(fx[i],f);fputs(">\n",f);}
    fputs(">\n",f);rewind(f);TsRppEncoder hints[6]={0};CHECK(ts_rpp_scan(f,collect,hints));fclose(f);
    CHECK(hints[0]==TS_RPP_ENCODER_STEREO && hints[1]==TS_RPP_ENCODER_POINT);
    CHECK(hints[2]==TS_RPP_ENCODER_NONE && hints[3]==TS_RPP_ENCODER_NONE);
    CHECK(hints[4]==TS_RPP_ENCODER_REVIEW && hints[5]==TS_RPP_ENCODER_REVIEW);
    for(int mode=TS_NATIVE_PRESERVE;mode<=TS_NATIVE_STEREO;++mode){
        TsFoaAssignment a=ts_foa_assignment(2,TS_NATIVE_UNKNOWN,hints[0],mode,1,1);
        CHECK(a.enabled && a.route_bus && !a.review && a.suggested==TS_RPP_ENCODER_STEREO);
        CHECK(ts_native_playback_channels(2,TS_NATIVE_UNKNOWN,mode)==2);
        CHECK(ts_foa_assignment_toggle(&a,2,0,1) && !a.enabled && !a.route_bus);
        CHECK(a.suggested==TS_RPP_ENCODER_STEREO);
        CHECK(ts_foa_assignment_toggle(&a,2,1,1) && a.enabled && a.route_bus);
        a=ts_foa_assignment(1,TS_NATIVE_UNKNOWN,hints[1],mode,0,1);
        CHECK(!a.enabled && !a.route_bus && a.suggested==TS_RPP_ENCODER_POINT);
        CHECK(ts_native_playback_channels(1,TS_NATIVE_UNKNOWN,mode)==1);
        a=ts_foa_assignment(2,TS_NATIVE_UNKNOWN,hints[1],mode,1,1);
        CHECK(a.review && !a.enabled && !ts_foa_assignment_toggle(&a,2,1,1));
        a=ts_foa_assignment(4,TS_NATIVE_FUMA,TS_RPP_ENCODER_NONE,mode,1,1);
        CHECK(!a.enabled && !a.review && a.route_bus==(mode==TS_NATIVE_PRESERVE));
        CHECK(!ts_foa_assignment_toggle(&a,4,1,1));
        a=ts_foa_assignment(4,TS_NATIVE_UNKNOWN,hints[0],mode,1,1);
        CHECK(a.review && !a.enabled && !a.route_bus);
    }
    TsFoaEncoder point,omni,stereo,other;
    CHECK(ts_foa_encoder_prepare(&point,TS_RPP_ENCODER_POINT,1,PI/2,0,0));
    CHECK(ts_foa_encoder_prepare(&omni,TS_RPP_ENCODER_OMNI,1,0,0,0));
    CHECK(ts_foa_encoder_prepare(&stereo,TS_RPP_ENCODER_STEREO,2,0,0,PI));
    CHECK(ts_foa_encoder_prepare(&other,TS_RPP_ENCODER_STEREO,2,PI/2,0,PI));
    float mono=.5f,lr[]={.8f,-.2f},saved[2];memcpy(saved,lr,sizeof(lr));
    double a[4],b[4],bus[4]={0};
    CHECK(ts_foa_encoder_frame(&point,&mono,1,a));CHECK(near(a[0],.5/sqrt(2)) && near(a[1],0) && near(a[2],.5) && near(a[3],0));
    CHECK(ts_foa_encoder_frame(&omni,&mono,1,b));CHECK(near(b[0],a[0]) && near(b[1],0) && near(b[2],0) && near(b[3],0));
    CHECK(ts_foa_bus_add(bus,a));CHECK(ts_foa_encoder_frame(&stereo,lr,1,b));
    CHECK(near(b[0],.3/sqrt(2)) && near(b[1],0) && near(b[2],.5));CHECK(ts_foa_bus_add(bus,b));
    CHECK(near(bus[2],1));CHECK(ts_foa_encoder_frame(&other,lr,1,b));CHECK(near(b[1],-.5) && near(b[2],0));
    CHECK(!memcmp(lr,saved,sizeof(lr)) && mono==.5f);
    CHECK(!ts_foa_encoder_prepare(&stereo,TS_RPP_ENCODER_POINT,2,0,0,0));
    CHECK(ts_foa_encoder_frame(&stereo,lr,1,b) && near(b[2],.5));
    CHECK(!ts_foa_encoder_frame(&stereo,lr,NAN,b) && near(b[2],.5));
    puts("encoder assignment, bypass, source preservation and FOA mix: PASS");return 0;
}
