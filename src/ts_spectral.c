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
        TS_SP_OVERLAY,TS_SP_HARMONIC,50,22,45,10,1,1,TS_SP_DETAIL-1};
}
int ts_spectral_valid(const TsSpectralRecipe *p)
{
    return p && p->mask && p->mask<=4095 && (unsigned)p->root<12 &&
        (p->scale==TS_SP_CUSTOM || p->mask==ts_spectral_mask(p->root,p->scale)) &&
        (unsigned)p->blend<TS_SP_BLENDS && (unsigned)p->fm<=TS_SP_OFF &&
        (unsigned)p->mix<=100 && (unsigned)p->projector<=65 &&
        (unsigned)p->volume<=100 && p->seconds>=3 && p->seconds<=90 &&
        (unsigned)p->automatic<=1 && (unsigned)p->drone<=1 && (unsigned)p->detail<TS_SP_DETAIL;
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
static void stripes(TsSpectralField *s,uint32_t seed)
{
    float coarse=.5f,mid=.5f;
    for(int x=0;x<TS_SP_W;x++){
        if(x%8==0)coarse=unit(&seed);
        if(x%3==0)mid=unit(&seed);
        s->base[x]=(uint8_t)(22+228*(.26f*coarse+.27f*mid+.47f*unit(&seed)));
    }
}
void ts_spectral_dimensions(int detail,int *width,int *height)
{
    static const int heights[]={6,12,24,54,108,216};
    if((unsigned)detail>=TS_SP_DETAIL)detail=2;
    *width=12<<detail;*height=heights[detail];
}

/* Resample within each pitch class. No averaging across note boundaries.
   Keep the vertical resolution for the scanner and average down only for
   the 48 x 24 projection and the small pad thumbnails. */
void ts_spectral_prepare(TsSpectralField *f,const TsSpectralRecipe *p,
                         const TsSpectralPhoto *input,TsSpectralPhoto *view)
{
    int w,h;
    ts_spectral_dimensions(p->detail,&w,&h);
    if(!input || !((input->width==384 && input->height==216) ||
                   (input->width==48 && input->height==24)))input=NULL;
    if(!input){w=48;h=24;}
    else if(w>input->width){w=input->width;h=input->height;}
    if(view){view->width=input?w:0;view->height=input?h:0;}
    stripes(f,p->seed);
    f->rows=input && p->mix?h:24;f->photo_rows=input?h:0;
    for(int y=0;y<h;y++){
        uint8_t line[TS_SP_PHOTO_W];
        if(input)for(int x=0;x<w;x++){
            unsigned r=0,g=0,b=0,n=0;
            for(int j=y*input->height/h;j<(y+1)*input->height/h;j++)
                for(int i=x*input->width/w;i<(x+1)*input->width/w;i++){
                    uint32_t c=input->rgb[j*input->width+i];
                    r+=(c>>16)&255;g+=(c>>8)&255;b+=c&255;n++;
                }
            r/=n;g/=n;b/=n;
            if(view)view->rgb[y*w+x]=0xff000000u|(r<<16)|(g<<8)|b;
            line[x]=(uint8_t)((54*r+183*g+19*b+128)>>8);
        }
        if(!input && !p->mix)continue;
        for(int x=0;x<48;x++){
            int a=f->base[x],v=a;
            if(input){
                int start=x*w/48,count=w>48?w/48:1;
                /* RMS preserves the energy of fine bright details. */
                unsigned sum=0;
                for(int j=0;j<count;j++){unsigned q=line[start+j];sum+=q*q;}
                f->photo[y*48+x]=(uint8_t)(sqrtf((float)sum/count)+.5f);
                v=ts_spectral_blend(p->blend,a,f->photo[y*48+x],p->mix);
            }
            f->fine[y*48+x]=(p->mask&(1u<<(x/4)))?v:0;
        }
    }
    if(!p->mix)for(int i=0;i<TS_SP_N;i++)
        f->fine[i]=p->mask&(1u<<((i%48)/4))?f->base[i%48]:0;
    for(int y=0;y<24;y++)for(int x=0;x<48;x++){
        int start=y*f->rows/24,end=(y+1)*f->rows/24,sum=0;
        if(end==start)end++;
        for(int j=start;j<end;j++)sum+=f->fine[j*48+x];
        f->grid[y*48+x]=(uint8_t)(sum/(end-start));
    }
}

void ts_spectral_attach(TsSpectral *s,const TsSpectralRecipe *p,const TsSpectralField *f)
{
    if(!ts_spectral_valid(p))return;
    int retune=p->mask!=s->recipe.mask || p->root!=s->recipe.root ||
               p->seed!=s->recipe.seed || p->drone!=s->recipe.drone;
    s->recipe=*p;s->field=*f;
    if(retune){
        s->random=p->seed;s->wait[0]=0;s->wait[1]=.37f;
        for(int i=0;i<TS_SP_VOICES;i++)s->voice[i].held=0;
        s->frames_left=0;
    }
}

void ts_spectral_configure(TsSpectral *s,const TsSpectralRecipe *p,const uint8_t *frame)
{
    if(!ts_spectral_valid(p))return;
    TsSpectralField f={0};
    if(!frame)ts_spectral_prepare(&f,p,NULL,NULL);
    else {
        stripes(&f,p->seed);f.rows=24;
        for(int i=0;i<TS_SP_N;i++){
            int x=i%48;
            f.grid[i]=f.fine[i]=p->mask&(1u<<(x/4))?ts_spectral_blend(p->blend,f.base[x],frame[i],p->mix):0;
        }
    }
    ts_spectral_attach(s,p,&f);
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
    float y=s->row*(s->field.rows-1);int first=(int)y;
    int second=first<s->field.rows-1?first+1:first;
    float energy[12]={0},edge[12]={0},color[12]={0};
    for(int x=0;x<TS_SP_W;x++){
        int k=x/4;
        float a=s->field.fine[first*TS_SP_W+x],b=s->field.fine[second*TS_SP_W+x];
        float v=a+(b-a)*(y-first);
        energy[k]+=v/1020.f;
        edge[k]+=fabsf(v-s->field.base[x])/1020.f;
        if(x%4>=2)color[k]+=v/510.f;
    }
    int root=ts_spectral_anchor(p);
    float chord_gain=0;
    if(p->drone){
        /* One oscillator per allowed key. Crossing a row or wrapping the
           scanner never picks another pitch or restarts a phase. */
        int count=0;
        for(int k=0;k<12;k++)if(p->mask&(1u<<k)){
            count++;
            if(!s->voice[k].held)
                strike(&s->voice[k],k==root?24+root:36+root+(12+k-root)%12);
        }
        chord_gain=.74f/sqrtf((float)count);
    }else{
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
    }
    for(int i=0;i<TS_SP_VOICES;i++){
        TsSpectralVoice *v=&s->voice[i];
        int k=v->note%12;
        float weight=p->drone?chord_gain*(k==root?1.2f:.93f):(i==0?.47f:i<=2?.34f:.26f);
        v->target=v->held?energy[k]*weight*p->volume*.01f:0;
        v->ratio=p->fm==TS_SP_FREE?(i>2?1.414214f:1.731f):(i>2?2.f:1.f);
        v->index=p->fm==TS_SP_OFF?0:clip(edge[k]*2.6f)*(p->fm==TS_SP_FREE?3.6f:1.5f);
        v->target_color=color[k];
        if(p->drone){
            /* Seeded harmonic profiles give a pad its own tone offline. */
            unsigned shape=(p->seed>>((k*3)%24))&255;
            if(p->fm==TS_SP_HARMONIC)v->ratio=1.f+(shape&3);
            if(p->fm!=TS_SP_OFF)v->index+=.08f+.75f*(shape>>2)/63.f;
            v->target_color*=.2f+1.35f*(shape&15)/15.f;
        }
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

        float delta=v->hz*step;
        v->phase+=delta;v->mod+=delta*v->ratio;
        if(v->phase>=tau)v->phase-=tau;
        if(v->mod>=tau)v->mod-=tau;
        float signal=(sinf(v->phase+v->depth*sinf(v->mod))
            +v->color*(.33f*sinf(2*v->phase)+.17f*sinf(3*v->phase)))*v->gain;
        float pan=s->recipe.drone?(i==ts_spectral_anchor(&s->recipe)?0:(i%2?.25f:-.25f)):
            (i==0?0:i<=2?-.25f:.25f);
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

void ts_spectral_play(TsSpectralMixer *m,unsigned playing)
{
    unsigned count=0;
    m->playing=0;
    for(int i=0;i<TS_SP_PADS;i++){
        unsigned bit=1u<<i;
        TsSpectral *s=&m->pad[i];
        if(!!(playing&bit)!=s->running)ts_spectral_run(s,!!(playing&bit));
        if(s->running){count++;m->playing|=bit;}
    }
    m->target=count?1.f/sqrtf((float)count):0;
    if(!m->sounding)m->gain=m->target;
    m->sounding|=m->playing;
}
void ts_spectral_mix(TsSpectralMixer *m,int rate,float *l,float *r)
{
    *l=*r=0;
    if(!m->sounding || rate<8000)return;
    for(int i=0;i<TS_SP_PADS;i++)if(m->sounding&(1u<<i)){
        TsSpectral *s=&m->pad[i];float x,y;
        ts_spectral_sample(s,rate,&x,&y);
        *l+=x;*r+=y;
        if(!s->running && !s->release)m->sounding&=~(1u<<i);
    }
    m->gain+=(m->target-m->gain)*(32.f/rate);
    *l=tanhf(*l*m->gain);*r=tanhf(*r*m->gain);
}
