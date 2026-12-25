#include "tapesister/spatial_encoder.h"
#include <stdint.h>

/* The UI publishes one complete pose in a single word. A closing window can
   be freed immediately. The device owns oscillators, filtering and fades. */
static SDL_atomic_t listener;
static void publish_pose(const Market *m)
{
    if(!m){SDL_AtomicSet(&listener,0);return;}
    const Walker *p=&m->player;
    unsigned x=(unsigned)lroundf((p->x+6)*14),z=(unsigned)lroundf((p->z+6)*14);
    int heading=(int)lroundf(remainderf(p->angle,6.28318531f)*(512/6.28318531f));
    unsigned word=x|(z<<9)|(((unsigned)heading&511u)<<18)|
                  ((unsigned)m->muted<<27)|((unsigned)m->array<<30);
    SDL_AtomicSet(&listener,(int)word);
}
static float range_gain(float distance)
{
    return 1.f/(1.f+.012f*distance*distance);
}
int market_audio_begin(MarketAudio *s,unsigned rate,int canvas)
{
    unsigned word=(unsigned)SDL_AtomicGet(&listener);
    if((!word && !s->live) || rate<8000 || rate>384000)return 0;
    if(rate!=s->rate){
        s->rate=rate;s->filter=1.f-expf(-80.f/rate);
    }
    if(!s->live){
        s->random=0x5a7bde31u;s->beat=1;s->step=31;s->live=1;
        s->route=(float)(word>>30);
    }
    float x=(word&511)/14.f-6,z=((word>>9)&511)/14.f-6;
    float angle=((word>>18)&511)*(6.28318531f/512);
    if(word)s->to_array=(float)(word>>30);
    for(int i=0;i<3;i++){
        Block b=blocks[11+i];
        float dx=b.x-x,dz=b.z-z,d=hypotf(dx,dz);
        /* Listener +Z is forward, heading increases clockwise. FuMa Y is left. */
        float bearing=angle-atan2f(dx,dz);
        TsFoaEncoder e={0};
        ts_foa_encoder_prepare(&e,TS_RPP_ENCODER_POINT,1,bearing,0,0);
        float gain=range_gain(d);
        if(!word || (word&(1u<<(27+i))) || (s->to_array && !canvas))gain=0;
        for(int k=0;k<3;k++)s->target[i][k]=(float)e.matrix[k][0]*gain;
        float cutoff=(1900+13900*gain)*(.74f+.26f*cosf(bearing));
        s->target[i][3]=1-expf(-6.28318531f*cutoff/rate);
    }
    if(!word && s->current[0][0]+s->current[1][0]+s->current[2][0]<.00001f){
        memset(s,0,sizeof *s);return 0;
    }
    return 1;
}
static float osc(MarketAudio *s,int i,float hz,float mod)
{
    double a=s->phase[i]+hz*(6.283185307179586/s->rate);
    s->phase[i]=a>=6.283185307179586?a-6.283185307179586:a;
    return sinf((float)a+mod);
}
static float ring_decay(float hz,unsigned rate)
{
    return 1.f-hz/rate;
}
/* One free-running sixteenth-note clock at 92 BPM. Muting, walking and
   rotating change the mix without retriggering or seeking a source. */
static void voices(MarketAudio *s,float *v)
{
    unsigned r=s->rate;
    if(s->beat>=1){
        s->beat-=1;s->step=(s->step+1)&31;
        unsigned n=s->step;
        if((0x44410481u>>n)&1){s->kick=1;s->phase[6]=0;}
        if(n%16==4 || n%16==12)s->snare=n==20?.55f:1;
        if(n%4==2 || n==13 || n==29 || n==31)s->hat=n%4==2?.8f:.37f;
        if(n==0 || n==6 || n==11 || n==19 || n==26){
            int b=n==6 || n==19?1:n==11?2:0;
            s->bell[b]=n==26?.48f:1;
        }
    }
    s->beat+=368./(60*r);
    const float root=73.41619f;
    float slow=osc(s,0,.087f,0),tide=osc(s,1,.137f,.31f);
    float grain=osc(s,2,root*3.002f,slow);
    float bow=osc(s,3,root,grain*(.63f+.49f*slow));
    float edge=osc(s,4,root*2.008f,.6f*grain+tide);
    float fifth=osc(s,5,root*1.5f,.4f*edge);
    v[0]=(.23f*bow+.11f*edge+.13f*fifth)*(.62f+.11f*tide);
    s->random=s->random*1664525u+1013904223u;
    float noise=(s->random>>8)*(2.f/16777216.f)-1;
    s->noise_low+=.25f*(noise-s->noise_low);
    float k=s->kick;
    float kick=osc(s,6,root*.75f+122*k*k*k*k,0);
    float drum=osc(s,7,root*2.5f,1.8f*s->noise_low);
    v[1]=.58f*k*kick+s->snare*(.29f*drum+.35f*s->noise_low)
        +.13f*s->hat*(noise-s->noise_low);
    s->kick*=ring_decay(11,r);s->snare*=ring_decay(18,r);s->hat*=ring_decay(39,r);
    const float partial[]={4,6,9};
    v[2]=0;
    for(int b=0;b<3;b++){
        float f=root*partial[b],a=s->bell[b];
        float mod=osc(s,8+2*b,f*2.006f,.22f*slow);
        float tone=osc(s,9+2*b,f,(.24f+2.85f*a*a)*mod);
        v[2]+=.47f*a*(1.f-a*a*a*a*a*a)*tone;
        s->bell[b]*=ring_decay(1.05f+b*.27f,r);
    }
}
MarketFrame market_audio_frame(MarketAudio *s)
{
    float raw[3],field[3]={0};
    voices(s,raw);
    for(int i=0;i<3;i++){
        float *c=s->current[i];
        for(int j=0;j<4;j++)c[j]+=s->filter*(s->target[i][j]-c[j]);
        s->low[i]+=c[3]*(raw[i]-s->low[i]);
        for(int j=0;j<3;j++)field[j]+=c[j]*s->low[i];
    }
    s->route+=s->filter*(s->to_array-s->route);
    if(fabsf(s->to_array-s->route)<.00005f)s->route=s->to_array;
    float mid=.94f*field[0]+.17f*field[1],side=.47f*field[2];
    MarketFrame out={.left=(mid+side)*(1-s->route),.right=(mid-side)*(1-s->route)};
    for(int j=0;j<3;j++)out.field[j]=field[j]*s->route;
    return out;
}
void market_audio_callback(void *state,Uint8 *out,int bytes)
{
    MarketAudio *s=state;
    memset(out,0,(size_t)bytes);
    if(!market_audio_begin(s,48000,0))return;
    float *samples=(float *)out;
    for(int i=0;i+1<bytes/(int)sizeof(float);i+=2){
        MarketFrame f=market_audio_frame(s);
        samples[i]=SDL_clamp(f.left,-.98f,.98f);
        samples[i+1]=SDL_clamp(f.right,-.98f,.98f);
    }
}
