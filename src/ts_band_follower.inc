/* Four stereo band-pass detectors. Power is measured separately on L/R so
   inverse-polarity signals still animate the instrument. Only Modulators own
   the rolling storage. No allocations, locks or editor dependencies here. */
typedef struct {
    TsBandHistory history;
    float b[TS_BANDS],a1[TS_BANDS],a2[TS_BANDS];
    float d1[TS_BANDS][2],d2[TS_BANDS][2];
    float power[TS_MOD_LANES],value[TS_MOD_LANES];
    float attack[TS_MOD_LANES],release[TS_MOD_LANES];
    unsigned band[TS_MOD_LANES],lanes[TS_MOD_LANES];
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
/* Each filter runs once, even if many lanes follow it at different speeds. */
static void bands_configure(BandFollower *s,const TsMatrixEffectControls *c,unsigned rate)
{
    s->active=0;
    for(unsigned i=0;i<TS_MOD_LANES;i++){
        const TsModLane *l=&c->modulation.lane[i];
        unsigned band=c->enabled && i<c->modulation.count && l->enabled && !l->driver?l->band:0;
        if(s->band[i]!=band){
            s->history.valid[i]=0;
            s->value[i]=s->power[i]=0;
            s->band[i]=band;
        }
        if(!band)continue;
        s->lanes[s->active++]=i;
        s->attack[i]=1-expf(-1.f/(rate*.001f*powf(1000,l->response?l->attack:c->a)));
        s->release[i]=1-expf(-1.f/(rate*.01f*powf(1000,l->response?l->release:c->b)));
    }
    if(!s->active){
        s->history.cursor=s->history.count=0;
        memset(s->d1,0,sizeof(s->d1));
        memset(s->d2,0,sizeof(s->d2));
    }
}
static void bands_frame(BandFollower *s,TsStereoFrame in)
{
    float power[TS_BANDS];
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
        power[i]=p;
    }
    for(unsigned j=0;j<s->active;j++){
        unsigned i=s->lanes[j];
        float p=power[s->band[i]-1];
        s->power[i]+=(p-s->power[i])*(p>s->power[i]?s->attack[i]:s->release[i]);
        if(s->power[i]<1e-20f)s->power[i]=0;
    }
}
static void bands_tick(BandFollower *s,int silent)
{
    TsBandHistory *h=&s->history;
    for(unsigned j=0;j<s->active;j++){
        unsigned i=s->lanes[j];
        if(h->valid[i]<TS_BAND_HISTORY)h->valid[i]++;
        if(silent)s->power[i]=0;
        s->value[i]=fminf(1,3*sqrtf(s->power[i]));
        if(s->value[i]<.0003f)s->value[i]=0;
        h->data[i][h->cursor]=s->value[i];
    }
    h->cursor=(h->cursor+1)%TS_BAND_HISTORY;
    if(h->count<TS_BAND_HISTORY)h->count++;
}
