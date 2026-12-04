#include "tapesister/spatial_source.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(c) do { if(!(c)){fprintf(stderr,"line %d: %s\n",__LINE__,#c);exit(1);} } while(0)
#define PI 3.14159265358979323846
static int near(double a,double b){return fabs(a-b)<1e-6;}
static void put(FILE *f,uint32_t n,unsigned bytes){while(bytes--){CHECK(fputc(n&255,f)!=EOF);n>>=8;}}
/* Two frames, channels differ; WAVEX B-format tag is explicit, not guessed. */
static FILE *fixture(unsigned ch,unsigned bits,int tag,int truncated)
{
    static const unsigned char guid[12]={33,7,211,17,134,68,200,193,202,0,0,0};
    FILE *f=tmpfile(); CHECK(f);
    unsigned fmt=tag?40:16, align=ch*(bits/8), n=2*align;
    CHECK(fwrite("RIFF",1,4,f)==4);put(f,4+8+fmt+8+n,4);CHECK(fwrite("WAVEfmt ",1,8,f)==8);
    put(f,fmt,4);put(f,tag?65534:bits==32?3:1,2);put(f,ch,2);put(f,48000,4);put(f,48000*align,4);put(f,align,2);put(f,bits,2);
    if(tag){put(f,22,2);put(f,bits,2);put(f,0,4);put(f,bits==32?3:1,4);CHECK(fwrite(guid,1,12,f)==12);}
    CHECK(fwrite("data",1,4,f)==4);put(f,n,4);
    for(unsigned i=0;i<2*ch-(unsigned)truncated;++i){
        float v=(float)(i+1)/16;
        if(bits==32){uint32_t u;memcpy(&u,&v,4);put(f,u,4);}
        else put(f,(i+1)*(1u<<(bits-5)),bits/8);
    }
    rewind(f);return f;
}
int main(void)
{
    for(int m=TS_NATIVE_PRESERVE;m<=TS_NATIVE_STEREO;++m){
        CHECK(ts_native_playback_channels(1,TS_NATIVE_UNKNOWN,m)==1);
        CHECK(ts_native_playback_channels(2,TS_NATIVE_UNKNOWN,m)==2);
        CHECK(ts_native_playback_channels(4,TS_NATIVE_FUMA,m)==(m==TS_NATIVE_PRESERVE?4:m==TS_NATIVE_MONO?1:2));
        CHECK(ts_native_playback_channels(4,TS_NATIVE_UNKNOWN,m)==(m==TS_NATIVE_PRESERVE?4:0));
    }
    /* Probe mixed imports before the legacy decoder can collapse channels. */
    const unsigned counts[]={1,2,4,6};
    for(unsigned i=0;i<sizeof(counts)/sizeof(counts[0]);++i){
        unsigned ch=counts[i];
        FILE *f=fixture(ch,24,0,0);TsNativeWavInfo info={0};
        CHECK(ts_native_wav_probe(f,&info));
        CHECK(info.channels==ch && info.rate==48000 && info.bits==24 && info.frames==2);
        CHECK(info.layout==TS_NATIVE_UNKNOWN && info.speaker_mask==0);
        CHECK(ftell(f)==44); /* No sample bytes consumed. */
        fclose(f);
    }
    FILE *probe=fixture(4,32,1,0);TsNativeWavInfo info={0};
    CHECK(ts_native_wav_probe(probe,&info));
    CHECK(info.layout==TS_NATIVE_FUMA && info.channels==4 && info.bits==32);
    CHECK(ftell(probe)==68);fclose(probe);
    probe=tmpfile();CHECK(probe);CHECK(fputs("bad header",probe)>=0);rewind(probe);
    CHECK(!ts_native_wav_probe(probe,&info));
    CHECK(info.layout==TS_NATIVE_FUMA && info.channels==4 && info.bits==32);fclose(probe);
    /* Header-only probing is not a claim that the complete payload is valid. */
    probe=fixture(4,24,0,1);CHECK(ts_native_wav_probe(probe,&info));fclose(probe);
    TsNativeAudio a={0};
    for(unsigned bits=16;bits<=32;bits+=8){
        FILE *f=fixture(4,bits,1,0);CHECK(ts_native_wav_read(f,1024,&a));fclose(f);
        CHECK(a.channels==4 && a.frames==2 && a.rate==48000 && a.layout==TS_NATIVE_FUMA);
        for(unsigned i=0;i<8;++i)CHECK(near(a.data[i],(i+1)/16.));
    }
    float *saved=a.data;
    FILE *f=fixture(4,24,1,1);CHECK(!ts_native_wav_read(f,1024,&a));fclose(f);CHECK(a.data==saved);
    f=fixture(4,24,1,0);CHECK(!ts_native_wav_read(f,31,&a));fclose(f);CHECK(a.data==saved);
    f=fixture(4,24,0,0);CHECK(ts_native_wav_read(f,1024,&a));fclose(f);CHECK(a.layout==TS_NATIVE_UNKNOWN);
    for(unsigned ch=1;ch<=2;++ch){
        f=fixture(ch,24,0,0);CHECK(ts_native_wav_read(f,1024,&a));fclose(f);
        CHECK(a.channels==ch);for(unsigned i=0;i<2*ch;++i)CHECK(near(a.data[i],(i+1)/16.));
    }
    ts_native_audio_free(&a);
    f=fixture(4,32,1,0);CHECK(ts_native_wav_read(f,1024,&a));fclose(f);
    TsFoaCardTransform identity,yaw,pitch,roll,ambi;
    CHECK(ts_foa_card_prepare(&identity,TS_NATIVE_FUMA,0,0,0,1));
    CHECK(ts_foa_card_prepare(&yaw,TS_NATIVE_FUMA,PI/2,0,0,1));
    CHECK(ts_foa_card_prepare(&pitch,TS_NATIVE_FUMA,0,PI/2,0,1));
    CHECK(ts_foa_card_prepare(&roll,TS_NATIVE_FUMA,0,0,PI/2,1));
    CHECK(ts_foa_card_prepare(&ambi,TS_NATIVE_AMBIX,0,0,0,1));
    double x[4],y[4],bus[4]={0};
    CHECK(ts_foa_card_frame(&a,&identity,.5,1,x));
    for(unsigned i=0;i<4;++i)CHECK(near(x[i],(i+3)/16.));
    CHECK(ts_foa_card_frame(&a,&yaw,.5,.5,y));
    CHECK(near(y[0],x[0]*.5)&&near(y[1],-x[2]*.5)&&near(y[2],x[1]*.5)&&near(y[3],x[3]*.5));
    CHECK(ts_foa_bus_add(bus,x)&&ts_foa_bus_add(bus,y));
    for(unsigned i=0;i<4;++i)CHECK(near(bus[i],x[i]+y[i]));
    CHECK(ts_foa_card_frame(&a,&pitch,.5,1,y));CHECK(near(y[1],-x[3])&&near(y[3],x[1]));
    CHECK(ts_foa_card_frame(&a,&roll,.5,1,y));CHECK(near(y[2],-x[3])&&near(y[3],x[2]));
    CHECK(!ts_foa_card_frame(&a,&ambi,0,1,y));CHECK(!ts_foa_card_frame(&a,&identity,2,1,y));
    CHECK(near(a.data[0],1./16));
    TsFoaMonitor mono,stereo;float out[2]={0,99};
    CHECK(ts_foa_monitor_prepare(&mono,1,0,0,0));CHECK(ts_foa_monitor_frame(&mono,bus,out));
    CHECK(near(out[0],(sqrt(2)*bus[0]+bus[1])*.5)&&out[1]==99);
    CHECK(ts_foa_monitor_prepare(&stereo,2,0,0,PI));CHECK(ts_foa_monitor_frame(&stereo,bus,out));
    CHECK(near(out[0],(sqrt(2)*bus[0]+bus[2])*.5)&&near(out[1],(sqrt(2)*bus[0]-bus[2])*.5));
    ts_native_audio_free(&a);
    float av[4]={1,.2f,.3f,.4f};TsNativeAudio b={av,1,48000,4,0,TS_NATIVE_AMBIX};
    CHECK(ts_foa_card_frame(&b,&ambi,0,1,y));
    CHECK(near(y[0],1/sqrt(2))&&near(y[1],.4)&&near(y[2],.2)&&near(y[3],.3));
    CHECK(!ts_foa_monitor_prepare(&stereo,2,0,0,-1));
    CHECK(ts_foa_monitor_frame(&stereo,y,out));
    puts("native channel preservation, WAVEX, per-card transforms and FOA bus: PASS");
    return 0;
}
