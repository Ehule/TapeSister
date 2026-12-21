/* Tessellation Sister / Rehearsal 00. One state per input, no global DSP state.
   The listener is given one frame block, never the source, event horizon or split. */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { DU_HISTORY = 768 };
typedef struct {
    int rate, channels, stride, n, dec;
    float past[DU_HISTORY], low[2], sum;
    double prior, floor;
    int cooldown;
} DuListener;

static DuListener *du_new(int rate, int channels) {
    if(rate<16000 || rate>96000 || channels<1 || channels>2) return NULL;
    DuListener *s=calloc(1,sizeof *s);
    if(s) {
        s->rate=rate; s->channels=channels; s->stride=(rate+4000)/8000;
        s->prior=-120; s->floor=-76;
    }
    return s;
}
static void du_free(DuListener *s) { free(s); }


static double du_db(double amp) { return amp<=0.000001 ? -120:20*log10(amp); }

/* Normalized correlation on approximately 90 ms of decimated history.
   Keep the first strong peak near the maximum to reduce octave errors. */
static void du_pitch(const DuListener *s, double *out) {
    double rate=(double)s->rate/s->stride, corr[DU_HISTORY]={0}, best=0;
    int lo=(int)(rate/1100), hi=(int)(rate/36);
    if(hi>s->n/2-1) hi=s->n/2-1;
    if(hi<=lo+1) return;
    const float *p=s->past+DU_HISTORY-s->n;
    double mean=0;
    for(int j=0;j<s->n;j++) mean+=p[j];
    mean/=s->n;
    for(int k=lo-1;k<=hi+1;k++) {
        double aa=0,bb=0,ab=0;
        for(int j=k;j<s->n;j++) {
            double a=p[j]-mean,b=p[j-k]-mean;
            aa+=a*a; bb+=b*b; ab+=a*b;
        }
        if(aa*bb>1e-16) corr[k]=ab/sqrt(aa*bb);
        if(k>=lo && k<=hi && corr[k]>best) best=corr[k];
    }
    for(int k=lo;k<=hi;k++) {
        if(corr[k]<best*.92 || corr[k]<.10 || corr[k]<=corr[k-1] || corr[k]<corr[k+1]) continue;
        double denom=2*(2*corr[k]-corr[k-1]-corr[k+1]);
        double delta=denom>1e-12?(corr[k+1]-corr[k-1])/denom:0;
        out[4]=fmin(1,corr[k]);
        if(out[4]>=.65) out[3]=rate/(k+delta);
        return;
    }
}

static void du_observe(DuListener *s, const float *x, int frames, double *out) {
    double sq[2]={0},high=0, peak=0;
    const double pole=exp(-6.283185307179586*1600/s->rate);
    const int ch=s->channels;
    memset(out,0,sizeof(double)*8);
    for(int i=0;i<frames;i++) {
        for(int c=0;c<ch;c++) {
            const double v=x[ch*i+c];
            sq[c]+=v*v;
            s->low[c]=(float)((1-pole)*v+pole*s->low[c]);
            double hp=v-s->low[c];
            high+=hp*hp;
            if(fabs(v)>peak) peak=fabs(v);
        }
    }
    int strongest=sq[1]>sq[0];
    /* Use one channel for pitch so antiphase stereo doesn't cancel. */
    float tail[DU_HISTORY]; int n=0;
    for(int i=0;i<frames;i++) {
        s->sum+=x[ch*i+strongest];
        if(++s->dec==s->stride) {
            tail[n++]=s->sum/s->stride;
            s->sum=0; s->dec=0;
            if(n==DU_HISTORY) break;
        }
    }
    memmove(s->past,s->past+n,(DU_HISTORY-n)*sizeof(float));
    memcpy(s->past+DU_HISTORY-n,tail,n*sizeof(float));
    s->n=s->n+n>DU_HISTORY ? DU_HISTORY:s->n+n;
    double energy=sq[0]+sq[1];
    out[0]=du_db(sqrt(energy/(frames*ch)));
    out[1]=du_db(peak);
    out[2]=energy>1e-10 ? sqrt(high/energy):0;
    if(out[0]>-72) du_pitch(s,out);
    double delta=out[0]-s->prior;
    out[5]=delta;
    out[6]=(delta>=7 && out[0]>fmax(-54,s->floor+13) && s->cooldown==0);
    if(out[6]) s->cooldown=4;
    else if(s->cooldown) s->cooldown--;
    s->prior=out[0];
    if(out[0]<-42) s->floor+=.04*(fmax(-90,out[0])-s->floor);
    out[7]=s->floor;
}
