/* Four stereo band-pass detectors. Power is measured separately on L/R so
   inverse-polarity signals still animate the instrument. Only Modulators own
   the rolling storage. No allocations, locks or editor dependencies here. */
typedef struct {
    TsBandHistory history;
    float b[TS_BANDS],a1[TS_BANDS],a2[TS_BANDS];
    float d1[TS_BANDS][2],d2[TS_BANDS][2],power[TS_BANDS],value[TS_BANDS];
    unsigned active;
} BandFollower;

static BandFollower *bands_new(unsigned rate)
{
    BandFollower *s=calloc(1,sizeof(*s));
    if(!s)return NULL;
    static const float hz[]={76,285,1080,4170};
    for(unsigned i=0;i<TS_BANDS;i++){
        double w=6.283185307179586*fmin(hz[i]/rate,.43);
        double k=sin(w)*.54;
        s->b[i]=k/(1+k);s->a1[i]=-2*cos(w)/(1+k);s->a2[i]=(1-k)/(1+k);
    }
    s->history.interval=(rate/150?rate/150:1)/(float)rate;
    return s;
}
static void bands_frame(BandFollower *s,TsStereoFrame in,float attack,float release)
{
    float x[2]={in.l,in.r};
    for(int ch=0;ch<2;ch++)x[ch]=isfinite(x[ch])?fmaxf(-4,fminf(4,x[ch])):0;
    for(int i=0;i<TS_BANDS;i++){
        float p=0;
        for(int ch=0;ch<2;ch++){
            float t=s->b[i]*x[ch],y=t+s->d1[i][ch];
            s->d1[i][ch]=s->d2[i][ch]-y*s->a1[i];
            s->d2[i][ch]=-t-y*s->a2[i];
            if(fabsf(s->d1[i][ch])+fabsf(s->d2[i][ch])<1e-20f)
                s->d1[i][ch]=s->d2[i][ch]=0;
            p+=y*y*.5f;
        }
        s->power[i]+=(p-s->power[i])*(p>s->power[i]?attack:release);
        if(s->power[i]<1e-20f)s->power[i]=0;
    }
}
static void bands_tick(BandFollower *s,int silent)
{
    TsBandHistory *h=&s->history;
    for(unsigned i=0;i<TS_BANDS;i++){
        if(silent)s->power[i]=0;
        s->value[i]=fminf(1,3*sqrtf(s->power[i]));
        h->data[i][h->cursor]=s->value[i];
    }
    h->cursor=(h->cursor+1)%TS_BAND_HISTORY;
    if(h->count<TS_BAND_HISTORY)h->count++;
}
