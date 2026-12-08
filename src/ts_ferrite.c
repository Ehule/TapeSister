#include "tapesister/ferrite.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>

static const float og[8][2]={{200,400},{300,600},{450,900},{600,1200},
    {900,1800},{1200,2400},{1800,3600},{2600,5000}};
/* Creative extended range, not a claim about the vintage hardware. */
static const float exp_range[8][2]={{20,160},{60,400},{150,900},{300,1800},
    {600,3600},{1200,7200},{2400,14400},{5000,20000}};
static float unit(float v){return isfinite(v)?fminf(1,fmaxf(0,v)):0;}
static int valid_unit(float v){return isfinite(v) && v>=0 && v<=1;}
void ts_ferrite_default(TsFerriteControls *c)
{
    memset(c,0,sizeof(*c));c->initialized=1;
    for(int ch=0;ch<2;++ch)for(int b=0;b<8;++b){
        float *v=c->value[ch][b];v[TS_FE_OG_FREQ]=v[TS_FE_OG_GAIN]=v[TS_FE_BOOST_FREQ]=.5f;
        v[TS_FE_CUT_FREQ]=.58f;v[TS_FE_BOOST_Q]=.25f;v[TS_FE_CUT_Q]=.65f;
    }
}
int ts_ferrite_valid(const TsFerriteControls *c)
{
    if(!c || c->initialized!=1 || (c->mode!=0 && c->mode!=1) || (c->dual!=0 && c->dual!=1))return 0;
    if(c->bypass!=0 && c->bypass!=1)return 0;
    for(int m=0;m<2;++m)for(int ch=0;ch<2;++ch)if(c->bypass_bands[m][ch]>255u)return 0;
    for(int ch=0;ch<2;++ch){
        if(!valid_unit(c->drive[ch]))return 0;
        for(int b=0;b<8;++b)for(int p=0;p<8;++p)if(!valid_unit(c->value[ch][b][p]))return 0;
    }
    return 1;
}
int ts_ferrite_band_bypassed(const TsFerriteControls *c,int side,int band)
{
    if(!c || band<0 || band>=TS_FERRITE_BANDS)return 0;
    return !!(c->bypass_bands[c->mode==TS_FERRITE_EXPERIMENTAL][c->dual && side!=0] & (1u<<band));
}
float ts_ferrite_value(int band,int field,float x)
{
    if(band<0 || band>=8 || field<0 || field>=8)return 0;
    x=unit(x);
    switch(field){
    case TS_FE_OG_GAIN:return 20*x-10;
    case TS_FE_BOOST_GAIN:return 18*x;
    case TS_FE_CUT_GAIN:return -18*x;
    case TS_FE_BOOST_Q:case TS_FE_CUT_Q:return .5f*powf(16,x);
    default:{const float *r=field==TS_FE_OG_FREQ?og[band]:exp_range[band];return r[0]*powf(r[1]/r[0],x);}
    }
}
void ts_ferrite_label(char *s,size_t size,int band,int field,float x)
{
    float v=ts_ferrite_value(band,field,x);
    if(field==TS_FE_OG_GAIN || field==TS_FE_BOOST_GAIN || field==TS_FE_CUT_GAIN)snprintf(s,size,"%+.1f DB",v);
    else if(field==TS_FE_BOOST_Q || field==TS_FE_CUT_Q)snprintf(s,size,"Q %.2f",v);
    else if(v>=1000)snprintf(s,size,"%.2f K",v/1000);
    else snprintf(s,size,"%.0f HZ",v);
}
int ts_ferrite_write(FILE *f,const char *key,const TsFerriteControls *c)
{
    if(!ts_ferrite_valid(c) || fprintf(f,"%s=2,%d,%d,%.9g,%.9g",key,c->mode,c->dual,c->drive[0],c->drive[1])<0)return 0;
    for(int ch=0;ch<2;++ch)for(int b=0;b<8;++b)for(int p=0;p<8;++p)
        if(fprintf(f,",%.9g",c->value[ch][b][p])<0)return 0;
    return fprintf(f,",%u,%u,%u,%u,%d\n",c->bypass_bands[0][0],c->bypass_bands[0][1],
                   c->bypass_bands[1][0],c->bypass_bands[1][1],c->bypass)>=0;
}
int ts_ferrite_read(TsFerriteControls *c,const char *s)
{
    if(!c || !s)return 0;TsFerriteControls next;ts_ferrite_default(&next);
    enum { N=5+2*8*8 };double v[N+5];char *end;
    errno=0;v[0]=strtod(s,&end);
    if(errno || end==s || *end!=',' || (v[0]!=1 && v[0]!=2))return 0;
    int count=N+(v[0]==2?5:0);s=end+1;
    for(int i=1;i<count;++i){errno=0;v[i]=strtod(s,&end);
        if(errno || end==s || !isfinite(v[i]) || (i<count-1?*end!=',':*end!='\0'))return 0;
        s=end+(i<count-1);
    }
    if((v[1]!=0 && v[1]!=1) || (v[2]!=0 && v[2]!=1))return 0;
    next.mode=(int)v[1];next.dual=(int)v[2];
    for(int i=3;i<N;++i)if(v[i]<0 || v[i]>1)return 0;
    next.drive[0]=(float)v[3];next.drive[1]=(float)v[4];
    int n=5;for(int ch=0;ch<2;++ch)for(int b=0;b<8;++b)for(int p=0;p<8;++p)next.value[ch][b][p]=(float)v[n++];
    if(v[0]==2){
        for(int m=0;m<2;++m)for(int ch=0;ch<2;++ch){
            if(v[n]<0 || v[n]>255 || floor(v[n])!=v[n])return 0;
            next.bypass_bands[m][ch]=(unsigned)v[n++];
        }
        if(v[n]!=0 && v[n]!=1)return 0;next.bypass=(int)v[n];
    }
    if(!ts_ferrite_valid(&next))return 0;*c=next;return 1;
}
/* Bilinear-transform peaking sections (minimum phase). Unity is explicit.
   During edits the denominator moves within the convex Schur-stable region;
   independent coefficients and histories for L/R and every resonance. */
static void coefficients(float out[5],unsigned rate,float hz,float db,float q)
{
    if(db==0){out[0]=1;for(int i=1;i<5;++i)out[i]=0;return;}
    double w=6.2831853071795864769*fmin((double)hz,.45*rate)/rate;
    double a=pow(10,db/40.0), alpha=sin(w)/(2*q), c=cos(w), a0=1+alpha/a;
    out[0]=(float)((1+alpha*a)/a0);out[1]=(float)(-2*c/a0);out[2]=(float)((1-alpha*a)/a0);
    out[3]=(float)(-2*c/a0);out[4]=(float)((1-alpha/a)/a0);
}
static void band_coeff(float out[5],const TsFerriteControls *c,int side,int stage,unsigned rate)
{
    int b=stage/2;const float *v=c->value[c->dual?side:0][b];
    if(c->mode==TS_FERRITE_OG)coefficients(out,rate,ts_ferrite_value(b,TS_FE_OG_FREQ,v[0]),
        stage%2?0:ts_ferrite_value(b,TS_FE_OG_GAIN,v[1]),1.5f);
    else {int p=stage%2?TS_FE_CUT_FREQ:TS_FE_BOOST_FREQ;
        coefficients(out,rate,ts_ferrite_value(b,p,v[p]),ts_ferrite_value(b,p+1,v[p+1]),ts_ferrite_value(b,p+2,v[p+2]));}
}
void ts_ferrite_init(TsFerrite *f,unsigned rate)
{
    memset(f,0,sizeof(*f));f->rate=rate>=1000 && rate<=384000?rate:48000;
    f->gain=f->gain_target=1;f->smooth=1-expf(-1.f/(.020f*f->rate));
    f->bypass_step=1.f/fmaxf(1.f,f->rate*.0125f);f->master_wet=1;
    for(int ch=0;ch<2;++ch)for(int b=0;b<8;++b)f->band_wet[ch][b]=1;
    for(int ch=0;ch<2;++ch)for(int i=0;i<16;++i){
        TsFerriteSection *s=&f->filter[ch][i];s->current[0]=s->target[0]=1;s->flat=1;
    }
}
static void prepare(TsFerrite *f,const TsFerriteControls *c)
{
    if(f->cached.initialized && !memcmp(&f->cached,c,sizeof(*c)))return;
    int cold=!f->cached.initialized;f->cached=*c;
    unsigned frames=f->rate/80;if(!frames)frames=1;
    for(int ch=0;ch<2;++ch)for(int i=0;i<16;++i){
        TsFerriteSection *s=&f->filter[ch][i];float target[5];band_coeff(target,c,ch,i,f->rate);
        if(!memcmp(s->target,target,sizeof(target)))continue;
        memcpy(s->target,target,sizeof(target));
        if(cold){memcpy(s->current,target,sizeof(target));s->flat=target[0]==1 && target[1]==0;continue;}
        s->remaining=frames;s->flat=0;
        for(int k=0;k<5;++k)s->step[k]=(target[k]-s->current[k])/frames;
    }
}
static float tick(TsFerriteSection *s,float x)
{
    if(s->flat)return x;
    if(s->remaining){
        for(int k=0;k<5;++k)s->current[k]+=s->step[k];
        if(!--s->remaining){
            memcpy(s->current,s->target,sizeof(s->current));
            if(s->target[0]==1 && s->target[1]==0){s->flat=1;s->z1=s->z2=0;return x;}
        }
    }
    const float *b=s->current;float y=b[0]*x+s->z1;
    float z1=b[1]*x-b[3]*y+s->z2,z2=b[2]*x-b[4]*y;
    if(!isfinite(y) || !isfinite(z1) || !isfinite(z2)){s->z1=s->z2=0;return 0;}
    s->z1=fabsf(z1)<1e-25f?0:z1;s->z2=fabsf(z2)<1e-25f?0:z2;
    return y;
}
/* Exact endpoints, bounded 12.5 ms transitions. The filters continue to
   receive audio while bypassed, so re-engaging keeps their histories warm. */
static float bypass_ramp(float x,int bypass,float step)
{
    return bypass?fmaxf(0,x-step):fminf(1,x+step);
}
void ts_ferrite_process(TsFerrite *f,const TsFerriteControls *c,float *l,float *r,
                       float mix,float gain_db,float gate,float *dry)
{
    if(!f->rate)ts_ferrite_init(f,48000);
    if(!f->countdown){
        if(ts_ferrite_valid(c)){
            int cold=!f->cached.initialized;prepare(f,c);
            if(cold || f->gain_db!=gain_db){f->gain_db=gain_db;f->gain_target=powf(10,.05f*fmaxf(-12,fminf(12,gain_db)));}
            if(cold){
                f->mix=unit(mix);f->gain=f->gain_target;f->master_wet=c->bypass?0:1;
                for(int ch=0;ch<2;++ch){
                    f->drive[ch]=c->drive[c->dual?ch:0];
                    for(int b=0;b<8;++b)f->band_wet[ch][b]=ts_ferrite_band_bypassed(c,ch,b)?0:1;
                }
            }
        }
        f->countdown=32;
    }
    --f->countdown;
    f->mix+=(unit(mix)-f->mix)*f->smooth;f->gain+=(f->gain_target-f->gain)*f->smooth;
    f->master_wet=bypass_ramp(f->master_wet,f->cached.bypass,f->bypass_step);
    float amount=unit(gate)*f->mix*f->master_wet;float *sample[2]={l,r};
    if(dry)*dry=1-amount;
    for(int ch=0;ch<2;++ch){
        float input=isfinite(*sample[ch])?*sample[ch]:0, x=input;
        for(int b=0;b<8;++b){
            float before=x;
            float wet=tick(&f->filter[ch][2*b+1],tick(&f->filter[ch][2*b],before));
            float k=f->band_wet[ch][b]=bypass_ramp(f->band_wet[ch][b],ts_ferrite_band_bypassed(&f->cached,ch,b),f->bypass_step);
            x=k==0?before:k==1?wet:before+(wet-before)*k;
        }
        float target=f->cached.drive[f->cached.dual?ch:0];f->drive[ch]+=(target-f->drive[ch])*f->smooth;
        /* Optional soft saturation, unity small-signal gain. Not a measured
           hysteresis/transformer model. Zero drive is truly linear. */
        if(f->drive[ch]>1e-6f){float d=4*f->drive[ch];x=tanhf(x*d)/d;}
        float y=amount==0?input:input+(x*f->gain-input)*amount;*sample[ch]=isfinite(y)?y:0;
    }
}
static double section_db(const float b[5],double cr,double si,double cr2,double si2)
{
    double nr=b[0]+b[1]*cr+b[2]*cr2,ni=b[1]*si+b[2]*si2;
    double dr=1+b[3]*cr+b[4]*cr2,di=b[3]*si+b[4]*si2;
    return 10*log10(fmax(1e-30,(nr*nr+ni*ni)/fmax(1e-30,dr*dr+di*di)));
}
float ts_ferrite_response_db(const TsFerriteControls *c,int side,unsigned rate,float hz)
{
    if(!ts_ferrite_valid(c) || c->bypass || rate<1000 || !isfinite(hz) || hz<0 || hz>=rate*.5f)return 0;
    double w=6.2831853071795864769*hz/rate,cr=cos(w),si=-sin(w),cr2=cos(2*w),si2=sin(2*-w),sum=0;
    for(int i=0;i<16;++i){
        if(ts_ferrite_band_bypassed(c,side,i/2))continue;
        float b[5];band_coeff(b,c,side!=0,i,rate);
        sum+=section_db(b,cr,si,cr2,si2);
    }
    return (float)sum;
}
void ts_ferrite_response_plot(const TsFerriteControls *c,int side,unsigned rate,float lo,float hi,
                              float *total,float *boost,float *cut,unsigned count)
{
    if(!count)return;
    int valid=ts_ferrite_valid(c) && !c->bypass && rate>=1000 &&
              isfinite(lo) && isfinite(hi) && lo>0 && hi>=lo && hi<rate*.5f;
    float coeff[16][5];unsigned active=0,positive=0;
    if(valid)for(int i=0;i<16;++i){
        if(ts_ferrite_band_bypassed(c,side,i/2))continue;
        band_coeff(coeff[i],c,side!=0,i,rate);
        if(coeff[i][0]==1 && coeff[i][1]==0)continue;
        active|=1u<<i;
        if(c->mode==TS_FERRITE_EXPERIMENTAL?!(i%2):c->value[c->dual && side!=0][i/2][TS_FE_OG_GAIN]>.5f)positive|=1u<<i;
    }
    for(unsigned j=0;j<count;++j){
        double p=0,n=0;
        if(active){
            double hz=lo*pow((double)hi/lo,count>1?(double)j/(count-1):0);
            double w=6.2831853071795864769*hz/rate,cr=cos(w),si=-sin(w),cr2=cos(2*w),si2=-sin(2*w);
            for(int i=0;i<16;++i)if(active&(1u<<i)){
                double v=section_db(coeff[i],cr,si,cr2,si2);
                if(positive&(1u<<i))p+=v;else n+=v;
            }
        }
        if(total)total[j]=(float)(p+n);
        if(boost)boost[j]=(float)p;
        if(cut)cut[j]=(float)n;
    }
}
