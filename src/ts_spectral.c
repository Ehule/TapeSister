#include "tapesister/spectral.h"
#include <math.h>
#include <string.h>

static uint32_t roll(uint32_t *seed)
{
    *seed=*seed*1664525u+1013904223u;
    return *seed>>8;
}
static float unit(uint32_t *seed){return roll(seed)*(1.f/16777216.f);}
static float clip(float x){return x<0?0:x>1?1:x;}

unsigned ts_spectral_mask(int root,int scale)
{
    static const unsigned mask[]={0x4a9,0x5ad,0xab5,0x6ad,0x5ab,0x081,1};
    if(root<0 || root>11 || scale<0 || scale>=TS_SP_SCALES)return 0;
    unsigned v=mask[scale];
    return ((v<<root)|(v>>(12-root)))&4095u;
}
TsSpectralRecipe ts_spectral_default(void)
{
    return (TsSpectralRecipe){0x736c850du,ts_spectral_mask(7,0),7,0,
        TS_SP_OVERLAY,TS_SP_HARMONIC,50,22,45,10,1};
}
int ts_spectral_valid(const TsSpectralRecipe *p)
{
    return p && p->mask && p->mask<=4095 && (unsigned)p->root<12 &&
        (p->scale==TS_SP_CUSTOM || p->mask==ts_spectral_mask(p->root,p->scale)) &&
        (unsigned)p->blend<TS_SP_BLENDS && (unsigned)p->fm<=TS_SP_OFF &&
        (unsigned)p->mix<=100 && (unsigned)p->projector<=65 &&
        (unsigned)p->volume<=100 && p->seconds>=3 && p->seconds<=90 &&
        (unsigned)p->automatic<=1;
}
int ts_spectral_anchor(const TsSpectralRecipe *p)
{
    for(int i=0;i<12;i++)if(p->mask&(1u<<((p->root+i)%12)))return (p->root+i)%12;
    return -1;
}
uint8_t ts_spectral_blend(int mode,uint8_t base,uint8_t image,int amount)
{
    int a=base,b=image,v=b;
    switch(mode) {
    case TS_SP_SCREEN:v=255-((255-a)*(255-b)+127)/255;break;
    case TS_SP_MULTIPLY:v=(a*b+127)/255;break;
    case TS_SP_OVERLAY:v=a<128?(2*a*b+127)/255:255-(2*(255-a)*(255-b)+127)/255;break;
    case TS_SP_DARKEN:v=a<b?a:b;break;
    case TS_SP_LIGHTEN:v=a>b?a:b;break;
    case TS_SP_DIFFERENCE:v=a>b?a-b:b-a;break;
    }
    return (uint8_t)(((100-amount)*a+amount*v+50)/100);
}

/* A reproducible multiscale stripe texture. Each pitch class gets four
   adjacent bins. The same masked grid is played, displayed and projected. */
static void stripes(TsSpectral *s)
{
    uint32_t seed=s->recipe.seed;
    float coarse=.5f,mid=.5f;
    for(int x=0;x<TS_SP_W;x++){
        if(x%8==0)coarse=unit(&seed);
        if(x%3==0)mid=unit(&seed);
        s->base[x]=(uint8_t)(22+228*(.26f*coarse+.27f*mid+.47f*unit(&seed)));
    }
}
void ts_spectral_configure(TsSpectral *s,const TsSpectralRecipe *p,const uint8_t *frame)
{
    if(!ts_spectral_valid(p))return;
    int retune=p->mask!=s->recipe.mask || p->root!=s->recipe.root || p->seed!=s->recipe.seed;
    s->recipe=*p;
    if(retune){
        stripes(s);s->random=p->seed;s->wait[0]=0;s->wait[1]=.37f;
        for(int i=0;i<TS_SP_VOICES;i++)s->voice[i].held=0;
    }
    for(int i=0;i<TS_SP_N;i++){
        int x=i%TS_SP_W;
        uint8_t a=s->base[x];
        s->grid[i]=!(p->mask&(1u<<(x/4)))?0:frame?ts_spectral_blend(p->blend,a,frame[i],p->mix):a;
    }
    if(retune)s->frames_left=0;
}
void ts_spectral_run(TsSpectral *s,int on)
{
    if(!on){
        if(s->running){
            s->running=0;s->release=1;
            for(int i=0;i<TS_SP_VOICES;i++)s->voice[i].target=0;
        }
        return;
    }
    if(!ts_spectral_valid(&s->recipe))return;
    memset(s->voice,0,sizeof s->voice);
    s->running=1;s->release=s->reverse=s->frames_left=s->samples=0;
    s->cycles=0;s->row=s->rms=s->brightness=s->previous=0;
    s->dc[0]=s->dc[1]=s->power=s->difference=0;
    s->random=s->recipe.seed;s->alt[0]=s->alt[1]=0;
    s->wait[0]=0;s->wait[1]=.37f;
}
static void strike(TsSpectralVoice *v,int note)
{
    v->note=note;v->held=1;
    v->hz=440.f*exp2f((note-69)/12.f);
}
static int choose(TsSpectral *s,const float *energy,int previous)
{
    float best=-1;int key=0;
    for(int k=0;k<12;k++)if(s->recipe.mask&(1u<<k)){
        float weight=(.015f+energy[k]*energy[k])*(.15f+unit(&s->random));
        if(k==previous)weight*=.42f;
        if(weight>best){best=weight;key=k;}
    }
    return key;
}
static void control(TsSpectral *s,int rate)
{
    const TsSpectralRecipe *p=&s->recipe;
    float dt=(float)s->samples/rate;
    if(s->samples){
        float rms=sqrtf(s->power/s->samples);
        float bright=clip(sqrtf(s->difference/(s->power+1e-9f))*rate/3400.f);
        s->rms+=.11f*(rms-s->rms);s->brightness+=.05f*(bright-s->brightness);
        s->samples=0;s->power=s->difference=0;
    }
    /* Silence cannot stall the pool. RMS shapes dwell, brightness shapes phrasing. */
    float speed=(.72f+.65f*clip(s->rms*12.f))/p->seconds;
    s->row+=(s->reverse?-dt:dt)*speed;
    if(s->row>=1 || (s->reverse && s->row<=0)){
        s->row=clip(s->row);s->reverse=!s->reverse;s->cycles++;
    }
    float y=s->row*(TS_SP_H-1);int first=(int)y;
    int second=first<TS_SP_H-1?first+1:first;
    float energy[12]={0},edge[12]={0},color[12]={0};
    for(int x=0;x<TS_SP_W;x++){
        int k=x/4;
        float a=s->grid[first*TS_SP_W+x],b=s->grid[second*TS_SP_W+x];
        float v=a+(b-a)*(y-first);
        energy[k]+=v/1020.f;
        edge[k]+=fabsf(v-s->base[x])/1020.f;
        if(x%4>=2)color[k]+=v/510.f;
    }
    int root=ts_spectral_anchor(p);
    if(!s->voice[0].held)strike(&s->voice[0],24+root);
    for(int i=0;i<2;i++){
        s->wait[i]-=dt;
        if(s->wait[i]>0)continue;
        int current=1+i*2+s->alt[i];
        int k=choose(s,energy,s->voice[current].note%12);
        s->voice[current].held=0;s->alt[i]^=1;
        int next=1+i*2+s->alt[i];
        strike(&s->voice[next],36+i*12+root+(12+k-root)%12);
        s->wait[i]=(i?1.3f:2.5f)*(.7f+unit(&s->random))*(1.28f-.55f*s->brightness);
    }
    for(int i=0;i<TS_SP_VOICES;i++){
        TsSpectralVoice *v=&s->voice[i];
        int k=v->note%12;
        v->target=v->held?energy[k]*(i==0?.47f:i<=2?.34f:.26f)*p->volume*.01f:0;
        v->index=p->fm==TS_SP_OFF?0:clip(edge[k]*2.6f)*(p->fm==TS_SP_FREE?3.6f:1.5f);
        v->target_color=color[k];
    }
    s->frames_left=rate/80;
}
void ts_spectral_sample(TsSpectral *s,int rate,float *l,float *r)
{
    *l=*r=0;
    if((!s->running && !s->release) || rate<8000)return;
    if(s->running && --s->frames_left<=0)control(s,rate);
    const float tau=6.28318530718f, step=tau/rate;
    float peak=0,left=0,right=0;
    for(int i=0;i<TS_SP_VOICES;i++){
        TsSpectralVoice *v=&s->voice[i];
        int muted=!(s->recipe.mask&(1u<<(v->note%12)));
        float slew=s->release || muted?140.f:v->target>v->gain?13.f:5.f;
        v->color+=(v->target_color-v->color)*(25.f/rate);
        v->gain+=(v->target-v->gain)*(slew/rate);
        v->depth+=(v->index-v->depth)*(25.f/rate);
        if(v->gain<.000001f)continue;
        if(v->gain>peak)peak=v->gain;
        float ratio=s->recipe.fm==TS_SP_FREE?(i>2?1.414214f:1.731f):(i>2?2.f:1.f);
        float delta=v->hz*step;
        v->phase+=delta;v->mod+=delta*ratio;
        if(v->phase>=tau)v->phase-=tau;
        if(v->mod>=tau)v->mod-=tau;
        float signal=(sinf(v->phase+v->depth*sinf(v->mod))
            +v->color*(.33f*sinf(2*v->phase)+.17f*sinf(3*v->phase)))*v->gain;
        float pan=i==0?0:i<=2?-.25f:.25f;
        left+=signal*(1-pan);right+=signal*(1+pan);
    }
    if(s->release && peak<.000001f){s->release=0;return;}
    s->dc[0]+=(left-s->dc[0])*(64.f/rate);
    s->dc[1]+=(right-s->dc[1])*(64.f/rate);
    *l=.74f*tanhf(left-s->dc[0]);*r=.74f*tanhf(right-s->dc[1]);
    if(s->running){
        float mid=.5f*(*l+*r),diff=mid-s->previous;
        s->power+=mid*mid;s->difference+=diff*diff;s->previous=mid;s->samples++;
    }
}
