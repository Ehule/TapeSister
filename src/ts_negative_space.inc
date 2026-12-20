/* Streaming WOLA. Each complex transform packs L in the real part and R
   in the imaginary part. Even, real mask gains preserve both channels'
   phases. Only the synthetic media use the random generator. */
enum { NS_N=TS_NS_WINDOW, NS_HALF=NS_N/2, NS_HOP=NS_N/4 };
typedef struct {float re,im;} NsComplex;
typedef struct {
    TsNegativeControls p;
    const TsTessaShape *tessa;
    TsNegativeMeter meter;
    unsigned rate,write,seed;
    float resolution,depth,attack,release;
    double phase,time;
    uint16_t reverse[NS_N];
    uint8_t band[NS_HALF+1];
    NsComplex roots[NS_HALF],fft[NS_N];
    float win[NS_N],color[TS_NS_EXTERNAL][NS_HALF+1];
    TsStereoFrame input[NS_N],medium[NS_N],output[NS_N];
    float envelope[NS_HALF+1],mask[NS_HALF+1];
} NegativeSpace;

static NegativeSpace *negative_new(unsigned rate,uint32_t id)
{
    NegativeSpace *s=calloc(1,sizeof *s);
    if(!s)return NULL;
    s->rate=rate;s->seed=id*UINT32_C(0x9e3779b9);
    for(unsigned k=0;k<NS_N;k++){
        float a=6.28318530718f*k/NS_N;
        s->win[k]=.5f-.5f*cosf(a);
        if(k<NS_HALF)s->roots[k]=(NsComplex){cosf(a),-sinf(a)};
        if(k)s->reverse[k]=(s->reverse[k>>1]>>1)|((k&1)*NS_HALF);
        if(k>NS_HALF)continue;
        float f=fmaxf(30,(float)rate*k/NS_N),r=f/1000;
        s->color[TS_NS_WHITE][k]=1;s->color[TS_NS_PINK][k]=1/sqrtf(r);
        s->color[TS_NS_BROWN][k]=1/r;s->color[TS_NS_BLUE][k]=sqrtf(r);
        s->color[TS_NS_VIOLET][k]=r;
        s->band[k]=(uint8_t)fminf(TS_NS_BANDS-1,TS_NS_BANDS*log1pf(k*.125f)/log1pf(NS_HALF*.125f));
    }
    return s;
}
static void negative_set(NegativeSpace *s,const TsMatrixEffectControls *c)
{
    if(s->p.tessa!=c->negative.tessa)s->tessa=ts_tessa_get(c->negative.tessa);
    if(c->negative.shape==TS_NS_TESSA &&
       (s->p.tessa!=c->negative.tessa || s->p.shape!=TS_NS_TESSA))s->phase=0;
    s->p=c->negative;s->resolution=c->a;s->depth=c->c;
    float dt=(float)NS_HOP/s->rate;
    s->attack=1-expf(-dt/ts_negative_attack(s->p.exposure));
    s->release=1-expf(-dt/ts_negative_decay(c->b));
}
static void ns_fft(NegativeSpace *s,int inverse)
{
    NsComplex *x=s->fft;
    for(unsigned i=0;i<NS_N;i++){
        unsigned j=s->reverse[i];
        if(j>i){NsComplex tmp=x[i];x[i]=x[j];x[j]=tmp;}
    }
    for(int h=1;h<NS_N;h*=2){
        int step=NS_HALF/h;
        for(int base=0;base<NS_N;base+=2*h)for(int i=base,k=0;i<base+h;i++,k+=step){
            NsComplex w=s->roots[k],a=x[i],b=x[i+h];
            if(inverse)w.im=-w.im;
            float r=w.re*b.re-w.im*b.im,t=w.re*b.im+w.im*b.re;
            x[i]=(NsComplex){a.re+r,a.im+t};x[i+h]=(NsComplex){a.re-r,a.im-t};
        }
    }
}
/* Scan only up to the first live sample. An entirely empty window needs
   no FFT. Retain sub-threshold tails and both sides of anti-phase input. */
static int ns_analyze(NegativeSpace *s,const TsStereoFrame *ring)
{
    unsigned n=0;
    while(n<NS_N && ring[n].l==0 && ring[n].r==0)++n;
    if(n==NS_N)return 0;
    for(unsigned i=0;i<NS_N;i++){
        TsStereoFrame y=ring[(s->write+i)&(NS_N-1)];
        s->fft[i]=(NsComplex){y.l*s->win[i],y.r*s->win[i]};
    }
    ns_fft(s,0);
    return 1;
}
static float ns_level(const NegativeSpace *s,int k)
{
    NsComplex a=s->fft[k],b=s->fft[NS_N-k];
    return (2.f/NS_N)*sqrtf(a.re*a.re+a.im*a.im+b.re*b.re+b.im*b.im);
}
static float ns_random(NegativeSpace *s)
{
    uint32_t x=s->seed;x^=x<<13;x^=x>>17;x^=x<<5;s->seed=x;
    return (x>>8)*(1.f/8388608)-1.f;
}
/* A slowly changing bank of resonances, used as a shape only. There is
   no voice, oscillator or sample summed into the signal path. */
static void ns_storm(NegativeSpace *s)
{
    float t=(float)s->time,bin=(float)NS_N/s->rate;
    float vowel=530+210*sinf(.31f*t),air=1300+460*sinf(.19f*t+.6f);
    const float ratios[]={1,1.4983f,2.2449f,2.375f};
    for(int k=1;k<NS_HALF;k++){
        float f=k/bin;
        s->mask[k]=.04f/(1+f/1100);
    }
    for(int i=0;i<4;i++){
        float root=s->p.root_hz*ratios[i]*(1+.008f*sinf(t*(.41f+.13f*i)+i));
        float breath=.53f+.46f*sinf(t*(.32f+.04f*i)+i*1.75f);
        for(int h=1;h<=25;h++){
            float f=h*root,pos=f*bin;
            if(pos>NS_HALF+4)break;
            float u=(f-vowel)/150,v=(f-air)/215;
            float amp=breath*(.67f/h+.68f/(1+u*u)+.31f/(1+v*v));
            for(int k=(int)pos-3;k<=(int)pos+4;k++)if(k>0 && k<NS_HALF){
                float d=k-pos;
                float level=amp/(1+1.6f*d*d);
                if(level>s->mask[k])s->mask[k]=level;
            }
        }
    }
}
static void ns_shape(NegativeSpace *s)
{
    float peak=0;
    if(s->p.shape==TS_NS_INPUT){
        if(ns_analyze(s,s->input)){
            for(int k=1;k<NS_HALF;k++){
                s->mask[k]=ns_level(s,k);
                if(s->mask[k]>peak)peak=s->mask[k];
            }
            /* Keep a level reference for quiet material and reject skirts. */
            float scale=1/fmaxf(.1f,peak);
            for(int k=1;k<NS_HALF;k++){
                float v=(s->mask[k]*scale-.001f)*1.001001f;
                s->mask[k]=v>0?v:0;
            }
        }else memset(s->mask,0,sizeof s->mask);
    }else if(s->p.shape==TS_NS_TESSA){
        /* Interpolate time and physical frequency before applying the
           ordinary exposure, decay, erosion and medium constraints. */
        if(s->tessa){
            double pos=s->phase*TS_TESSA_FRAMES;
            int frame=(int)pos%TS_TESSA_FRAMES;
            const uint8_t *a=s->tessa->levels+frame*TS_TESSA_BINS;
            const uint8_t *b=s->tessa->levels+((frame+1)%TS_TESSA_FRAMES)*TS_TESSA_BINS;
            float t=(float)(pos-floor(pos));
            for(int k=1;k<NS_HALF;k++){
                float bin=k*(s->rate/48000.f);int j=(int)bin;
                float amp=0;
                if(j<TS_TESSA_BINS-1){
                    float x=a[j]+(b[j]-a[j])*t,y=a[j+1]+(b[j+1]-a[j+1])*t;
                    amp=(x+(y-x)*(bin-j))*(1.f/255.f);amp*=amp;
                }
                s->mask[k]=amp;if(amp>peak)peak=amp;
            }
        }else memset(s->mask,0,sizeof s->mask);
    }else{
        if(s->p.shape==TS_NS_STORM)ns_storm(s);
        else for(int k=1;k<NS_HALF;k++)s->mask[k]=1;
        peak=1;
    }
    s->meter.shape_present=peak>.0001f;
    for(int k=1;k<NS_HALF;k++){
        float x=s->mask[k],e=s->envelope[k];
        e+=(x-e)*(x>e?s->attack:s->release);
        s->envelope[k]=e<1e-7f?0:e;
    }
}
static void ns_carve(NegativeSpace *s)
{
    TsNegativeMeter *m=&s->meter;
    if(!s->p.freeze || !m->held){
        ns_shape(s);
        m->held=s->p.freeze && m->shape_present;
    }
    float pos=(float)s->phase*TS_NS_POINTS;
    int i=(int)pos%TS_NS_POINTS;
    float a=s->p.erosion[i],b=s->p.erosion[(i+1)%TS_NS_POINTS];
    m->phase=(float)s->phase;
    m->resolution=s->resolution*(1-.01f*s->depth*(a+(b-a)*(pos-floorf(pos))));
    float loss=1-m->resolution;
    /* Continuous bandwidth changes avoid FFT swaps and latency jumps.
       Spread the control peaks only. Never blur or copy the medium. */
    float radius=loss*loss*loss*36;
    m->band_hz=(1+radius)*s->rate/NS_N;
    float spread=radius>.001f?expf(-1/radius):0;
    float contrast=.02f*s->p.contrast;
    for(int k=1;k<NS_HALF;k++){
        float v=s->envelope[k];
        v=contrast<1?v*contrast+sqrtf(v)*(1-contrast):v*(1+(contrast-1)*(v-1));
        float neighbor=s->mask[k-1]*spread;
        s->mask[k]=v>neighbor?v:neighbor;
    }
    for(int k=NS_HALF-1;k>0;k--){
        float neighbor=s->mask[k+1]*spread;
        if(neighbor>s->mask[k])s->mask[k]=neighbor;
    }
    if(s->p.invert)for(int k=1;k<NS_HALF;k++)s->mask[k]=1-s->mask[k];
    /* Keep analysis and Freeze alive even at 0%. Blend gain per frequency
       before the inverse transform. A is never added to B by this control. */
    if(s->p.influence<100){
        float amount=.01f*s->p.influence;
        for(int k=1;k<NS_HALF;k++)s->mask[k]=1-amount+amount*s->mask[k];
    }
    double dt=(double)NS_HOP/s->rate;
    s->phase+=dt*10/s->p.cycle_ds;s->phase-=floor(s->phase);
    s->time+=dt;
}
static void ns_render(NegativeSpace *s)
{
    ns_carve(s);
    TsNegativeMeter *m=&s->meter;
    int external=s->p.medium==TS_NS_EXTERNAL;
    float norm=2.f/(3*NS_N);
    memset(m->mask,0,sizeof m->mask);memset(m->material,0,sizeof m->material);
    memset(m->result,0,sizeof m->result);m->medium_present=!external;
    if(external){
        if(!ns_analyze(s,s->medium)){
            /* Pending overlap-add samples still drain through negative_process.
               Keep the live or held aperture visible across silent gaps. */
            for(int k=1;k<NS_HALF;k++){
                int j=s->band[k];
                if(s->mask[k]>m->mask[j])m->mask[j]=s->mask[k];
            }
            return;
        }
    }else{
        /* Normalize only generated noise. A narrowing aperture should
           not make a single remaining partial inaudible. */
        float energy=0,peak=0;
        for(int k=1;k<NS_HALF;k++){
            float v=s->mask[k]*s->color[s->p.medium][k];
            energy+=v*v;if(s->mask[k]>peak)peak=s->mask[k];
        }
        norm=.083f*peak/sqrtf(fmaxf(energy,1e-8f));
    }
    s->fft[0]=s->fft[NS_HALF]=(NsComplex){0,0};
    for(int k=1;k<NS_HALF;k++){
        int j=s->band[k];
        float g=s->mask[k],material;
        if(external){
            material=ns_level(s,k);
            if(material>.00001f)m->medium_present=1;
            s->fft[k].re*=g;s->fft[k].im*=g;
            s->fft[NS_N-k].re*=g;s->fft[NS_N-k].im*=g;
        }else{
            float color=s->color[s->p.medium][k],v=g*color;
            float x=ns_random(s),y=ns_random(s),z=ns_random(s),w=ns_random(s);
            s->fft[k]=(NsComplex){x*v,y*v};s->fft[NS_N-k]=(NsComplex){z*v,w*v};
            material=.04f*color;
        }
        if(g>m->mask[j])m->mask[j]=g;
        if(material>m->material[j])m->material[j]=material;
        if(material*g>m->result[j])m->result[j]=material*g;
    }
    /* Advance the noise stream even with a closed aperture, so reopening
       it stays sample-identical. No synthesis transform is needed at zero. */
    if(norm==0)return;
    ns_fft(s,1);
    for(int k=0;k<NS_N;k++){
        TsStereoFrame *y=&s->output[(s->write+k)&(NS_N-1)];
        float gain=norm*s->win[k];
        y->l+=gain*s->fft[k].re;y->r+=gain*s->fft[k].im;
    }
}
static TsStereoFrame negative_process(NegativeSpace *s,TsStereoFrame input,TsStereoFrame medium)
{
    unsigned i=s->write;
    TsStereoFrame out=s->output[i];s->output[i]=(TsStereoFrame){0,0};
    s->input[i]=input;s->medium[i]=medium;
    s->write=(i+1)&(NS_N-1);
    if(s->write%NS_HOP==0)ns_render(s);
    return out;
}
