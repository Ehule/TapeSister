/* Orbit: original stereo algorithms. Shared parameter scales for preset loads,
   the live editor, modulation and offline playback. */
#include "tapesister/orbit.h"
#include <stdlib.h>
#include <string.h>
#include <errno.h>

static const TsOrbitPreset bank[]={
#include "ts_orbit_presets.inc"
};
_Static_assert(sizeof bank/sizeof *bank==TS_ORBIT_PRESETS,"Incomplete Orbit bank");
const TsOrbitPreset *ts_orbit_preset(unsigned n)
{return n>=1 && n<=TS_ORBIT_PRESETS?bank+n-1:NULL;}
const char *ts_orbit_name(unsigned alg)
{return alg<TS_ORB_COUNT?bank[alg].name:"-";}
unsigned ts_orbit_count(unsigned alg)
{return alg==TS_ORB_DUAL?12:10;}

typedef struct {const char *label,*format;float lo,hi;int curved;} Knob;
#define P(n) {n,"%.0f",0,100,0}
#define E(n) {n,"%+.0f",-100,100,0}
#define T(n) {n,"%.2f S",0,60,1}
#define D(n) {n,"%.1f MS",0,2000,1}
#define F(n) {n,"%.2f HZ",.02f,24,1}
#define H {"HIGH FREQ","%.0f HZ",50,16000,1}
#define M {"MIX","%.0f%%",0,100,0}
#define S P("SIZE")
#define L E("LOW"),E("HIGH")
#define DC T("DECAY")
#define PD D("PREDELAY")
#define MD P("MOD DEPTH")
static const Knob knobs[TS_ORB_COUNT][TS_ORBIT_KNOBS]={
    {M,DC,S,PD,L,{"LOW DECAY","%.1fx",0,5,0},{"HIGH DECAY","%.1fx",0,5,0},MD,E("MID")},
    {M,DC,S,PD,L,P("EARLY / LATE"),P("DIFFUSION"),MD,H},
    {M,DC,S,PD,E("LOW KEEP"),E("HIGH KEEP"),P("DISTANCE"),P("DIFFUSION"),MD,E("TONE")},
    {M,DC,P("TENSION"),{"SPRINGS","%.1f",1,3,0},P("LOW KEEP"),P("HIGH KEEP"),
        P("TREM DEPTH"),F("TREM RATE"),MD,P("RESONANCE")},
    {M,T("DECAY A"),{"SIZE A","%.1f",0,10,0},D("PRE A"),E("TONE A"),E("TONE B"),
        T("DECAY B"),D("PRE B"),P("A / B"),{"RES A","%.1f",0,10,0},
        {"SIZE B","%.1f",0,10,0},{"RES B","%.1f",0,10,0}},
    {M,D("RISE"),P("FORWARD"),P("FEEDBACK"),L,P("DIFFUSION"),P("LATE DRY"),MD,P("CONTOUR")},
    {M,DC,S,D("ECHO"),L,P("MOD RATE"),P("ECHO FB"),P("MOD TYPE"),E("ECHO TONE")},
    {M,E("GRAVITY"),S,PD,L,MD,P("MOD RATE"),P("FEEDBACK"),P("RESONANCE")},
    {M,P("DECAY"),S,PD,L,P("DRIVE"),{"TRIM","%+.1f DB",-36,12,0},P("WOBBLE"),E("MID")},
    {M,DC,S,PD,L,{"WAVE","",0,6,0},F("SPEED"),P("DEPTH"),H},
    {M,DC,S,{"ATTACK","%.3f S",.001f,1,1},L,{"RATIO","%+.2f",-11,12,0},
        {"RELEASE","%.3f S",.002f,2,1},{"THRESHOLD","%.1f DB",-90,0,0},P("IN / VERB")},
    {M,P("DECAY"),S,D("PITCH DELAY"),P("LOW KEEP"),P("HIGH KEEP"),{"SHIFT A","%+.0f CT",-2410,2410,0},
        {"SHIFT B","%+.0f CT",-2410,2410,0},P("PITCH FB"),P("MID KEEP")}
};
#undef P
#undef E
#undef T
#undef D
#undef F
#undef H
#undef M
#undef S
#undef L
#undef DC
#undef PD
#undef MD
const char *ts_orbit_label(unsigned alg,unsigned k)
{return alg<TS_ORB_COUNT && k<ts_orbit_count(alg)?knobs[alg][k].label:"-";}
static float clamp(float x,float low,float high)
{return x<low?low:x>high?high:x;}
static float norm(unsigned alg,unsigned k,float u)
{
    const Knob *d=&knobs[alg][k];
    float v=clamp((u-d->lo)/(d->hi-d->lo),0,1);
    return d->curved?sqrtf(v):v;
}
float ts_orbit_units(unsigned alg,unsigned k,float v)
{
    if(alg>=TS_ORB_COUNT || k>=ts_orbit_count(alg))return 0;
    const Knob *d=&knobs[alg][k];
    return d->lo+(d->hi-d->lo)*(d->curved?v*v:v);
}
void ts_orbit_format(char *out,size_t len,unsigned alg,unsigned k,float v)
{
    if(alg>=TS_ORB_COUNT || k>=ts_orbit_count(alg)){snprintf(out,len,"-");return;}
    float u=ts_orbit_units(alg,k,clamp(v,0,1));
    if(alg==TS_ORB_TREMOLO && k==6){
        static const char *const wave[]={"SINE","TRIANGLE","SQUARE","PEAK","RAMP","RANDOM","S&H"};
        snprintf(out,len,"%s",wave[(int)(u+.5f)]);
    }else if(alg==TS_ORB_ECHO && k==8)
        snprintf(out,len,"%s %.0f",u<50?"SWEEP":u<75?"FLANGE":"CHORUS",u);
    else if(alg==TS_ORB_DYNA && k==6 && u< -10.5f)snprintf(out,len,"GATE");
    else snprintf(out,len,knobs[alg][k].format,u);
}
int ts_orbit_load(TsOrbitControls *p,float *mix,unsigned number)
{
    const TsOrbitPreset *r=ts_orbit_preset(number);
    if(!r || !p || !mix)return 0;
    *p=(TsOrbitControls){.preset=(uint8_t)number,.hold=(uint8_t)r->hold};
    unsigned alg=r->algorithm;
    for(unsigned k=0;k<ts_orbit_count(alg);k++){
        p->b[k]=norm(alg,k,r->value[k]);
        if(k)p->a[k-1]=p->b[k];else *mix=p->b[k];
    }
    /* Original, editable second positions; the chart gives one snapshot. */
    switch(alg){
    case TS_ORB_HALL:p->b[1]=norm(alg,1,9);p->b[2]=.95f;break;
    case TS_ORB_ROOM:p->b[1]=norm(alg,1,3);p->b[7]=.9f;break;
    case TS_ORB_PLATE:p->b[1]=norm(alg,1,18);p->b[2]=.35f;break;
    case TS_ORB_SPRING:p->b[6]=.92f;break;
    case TS_ORB_DUAL:p->b[8]=1;break;
    case TS_ORB_REVERSE:p->b[1]*=.65f;break;
    case TS_ORB_ECHO:
        if(number==21)p->b[2]=.36f;
        else {p->b[8]=.68f;p->b[7]=.71f;}
        break;
    case TS_ORB_BLACK:p->b[1]=1-p->b[1];p->b[6]=.72f;break;
    case TS_ORB_MANGLED:p->b[6]=.94f;p->b[8]=.78f;break;
    case TS_ORB_TREMOLO:
        p->b[6]=norm(alg,6,2);
        if(number==85){
            p->b[0]=.85f;p->b[1]=norm(alg,1,5);p->b[2]=.6f;
            p->b[4]=p->b[5]=.5f;p->b[6]=0;p->b[8]=.99f;
        }
        break;
    case TS_ORB_DYNA:p->b[6]=norm(alg,6,2);p->b[8]=norm(alg,8,-22);break;
    case TS_ORB_SHIMMER:
        p->b[2]=.3f;
        if(number!=97)p->b[8]=.45f;
        break;
    }
    return 1;
}
static int legal(float v){return isfinite(v) && v>=0 && v<=1;}
int ts_orbit_valid(const TsOrbitControls *p)
{
    const TsOrbitPreset *r=ts_orbit_preset(p->preset);
    if(!r || p->sync>1 || p->stereo>1 || !legal(p->morph) ||
       p->hold>(r->algorithm==TS_ORB_DUAL?TS_ORB_FREEZE_A:TS_ORB_FREEZE))return 0;
    for(int k=0;k<TS_ORBIT_KNOBS;k++)if(!legal(p->b[k]) || (k && !legal(p->a[k-1])))return 0;
    return 1;
}
int ts_orbit_write(FILE *f,const char *key,const TsOrbitControls *p)
{
    if(!ts_orbit_valid(p) || fprintf(f,"%s=1,%u,%u,%u,%u,%.9g",key,p->preset,p->hold,p->sync,p->stereo,p->morph)<0)return 0;
    for(int j=0;j<11;j++)if(fprintf(f,",%.9g",p->a[j])<0)return 0;
    for(int j=0;j<12;j++)if(fprintf(f,",%.9g",p->b[j])<0)return 0;
    return fputc('\n',f)!=EOF;
}
int ts_orbit_read(TsOrbitControls *p,const char *s)
{
    float v[29];
    for(int i=0;i<29;i++){
        char *end;errno=0;double d=strtod(s,&end);
        if(errno || end==s || *end!=(i==28?0:',') || !isfinite(d) || d<0 ||
           (i<5?(d>100 || floor(d)!=d):d>1))return 0;
        v[i]=(float)d;s=end+(i<28);
    }
    if(v[0]!=1)return 0;
    TsOrbitControls q={.preset=(uint8_t)v[1],.hold=(uint8_t)v[2],.sync=(uint8_t)v[3],
                       .stereo=(uint8_t)v[4],.morph=v[5]};
    memcpy(q.a,v+6,sizeof q.a);memcpy(q.b,v+17,sizeof q.b);
    if(!ts_orbit_valid(&q))return 0;
    *p=q;return 1;
}

#include "ts_orbit_dsp.inc"
