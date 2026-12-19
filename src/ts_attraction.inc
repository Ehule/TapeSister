/* Two stable, independently routed tones. Each voice keeps its own stereo
   waveform. A cycle-synchronous read head moves through the last two periods
   while the other voice can remain sample-exact. No analysis on the UI clock. */
typedef struct {
    float dc,low,previous,peak,left,right;
    int channel,armed,cycles;
    double age,period,phase,delay,shift;
    float blend;
    TsStereoFrame *ring;
} AttractionVoice;

typedef struct {
    TsAttractionControls control;
    TsAttractionMeter meter;
    AttractionVoice voice[2];
    double rate,ratio,advance,progress,arrival,osc[2];
    unsigned cursor,length;
    float dc,low,decay,slew,source,carve,lo,hi;
    TsStereoFrame bass,body;
    TsStereoFrame history[];
} Attraction;

static size_t attraction_bytes(unsigned rate)
{
    return sizeof(Attraction)+2*(size_t)(rate/16+8)*sizeof(TsStereoFrame);
}

static Attraction *attraction_new(unsigned rate)
{
    if(rate<8000 || rate>384000)return NULL;
    Attraction *s=calloc(1,attraction_bytes(rate));
    if(!s)return NULL;
    s->rate=rate;s->length=rate/16+8;
    s->voice[0].ring=s->history;s->voice[1].ring=s->history+s->length;
    s->dc=1-exp(-6.283185307*12/rate);
    s->low=1-exp(-6.283185307*1400/rate);
    s->decay=exp(-1./(.025*rate));
    s->slew=1-exp(-1./(.008*rate));
    s->lo=1-exp(-6.283185307*180/rate);
    s->hi=1-exp(-6.283185307*1500/rate);
    return s;
}

static void attraction_set(Attraction *s,const TsMatrixEffectControls *c)
{
    const TsAttractionControls *a=&c->attraction;
    if(s->control.pair!=a->pair || s->control.pull!=a->pull || s->control.move!=a->move ||
       s->control.interval!=a->interval)s->progress=0;
    s->control=*a;
    s->ratio=exp2(a->interval/12.);
    s->meter.strength=c->a;s->meter.seconds=fmaxf(.1f,60*c->b);s->meter.gap=5*c->c;
    s->advance=1./(s->rate*s->meter.seconds);
}

/* Use one dominant channel for timing, including anti-phase stereo.
   Qualify consecutive positive crossings and interpolate their sample times.
   A missing or unstable tone cannot pull the remaining voice. */
static double attraction_track(const Attraction *s,AttractionVoice *v,TsStereoFrame in)
{
    v->left=fmaxf(fabsf(in.l),v->left*s->decay);
    v->right=fmaxf(fabsf(in.r),v->right*s->decay);
    int channel=v->right>v->left*1.5f?1:v->left>v->right*1.5f?0:v->channel;
    if(channel!=v->channel){
        v->channel=channel;v->cycles=v->armed=0;v->age=v->period=0;
        v->dc=v->low=v->previous=v->peak=0;
    }
    float x=channel?in.r:in.l;
    v->dc+=s->dc*(x-v->dc);
    v->low+=s->low*(x-v->dc-v->low);
    v->peak=fmaxf(fabsf(v->low),v->peak*s->decay);
    if(v->low < -fmaxf(.00002f,.17f*v->peak))v->armed=1;
    v->age+=1;
    if(v->armed && v->previous<0 && v->low>=0){
        double fraction=v->low/(v->low-v->previous);
        double p=v->age-fraction;
        v->armed=0;v->age=fraction;
        if(p>=s->rate/2000 && p<=s->rate/32){
            if(v->period>0 && fabs(p-v->period)<.018*v->period){
                v->period+=.25*(p-v->period);
                if(v->cycles<4)v->cycles++;
            }else{v->period=p;v->cycles=1;}
        }else v->cycles=0;
    }
    v->previous=v->low;
    if(v->cycles && v->age>v->period*1.6)v->cycles=0;
    /* Leave the detector armed across a long rest. The next rising edge
       starts a new measurement instead of counting the silent interval. */
    if(v->age>s->rate/30)v->age=s->rate/30;
    if(v->cycles<4)return 0;
    v->phase=v->age/v->period;
    return s->rate/v->period;
}

static TsStereoFrame attraction_read(const Attraction *s,const AttractionVoice *v,double delay)
{
    unsigned i=(unsigned)delay;
    float f=(float)(delay-i);
    unsigned a=s->cursor>=i?s->cursor-i:s->cursor+s->length-i;
    TsStereoFrame x=v->ring[a],y=v->ring[a?a-1:s->length-1];
    return (TsStereoFrame){x.l+f*(y.l-x.l),x.r+f*(y.r-x.r)};
}

static double attraction_wrap(double x){return x-floor(x);}

static TsStereoFrame attraction_voice(const Attraction *s,AttractionVoice *v,TsStereoFrame in,
                                       double freq,double shift,int move,int pair)
{
    v->ring[s->cursor]=in;
    v->blend+=s->slew*((float)move-v->blend);
    v->shift+=s->slew*(shift-v->shift);
    if(!move && v->blend<.00001f){v->blend=0;v->delay=v->shift=0;return in;}
    v->delay=attraction_wrap(v->delay-v->shift/s->rate);
    TsStereoFrame y;
    if(pair){
        float tone=.12f*sinf((float)(6.283185307179586*(v->phase-v->delay)));
        y=(TsStereoFrame){tone,tone};
    }else{
        /* Crossfade the two taps by their distance to the middle period.
           The same tap is at full weight on both sides of a wrap. */
        double p=freq>0?s->rate/freq:v->period;
        if(p<=0 || p>s->rate/32)return in;
        TsStereoFrame a=attraction_read(s,v,p*v->delay),b=attraction_read(s,v,p*(1+v->delay));
        y=(TsStereoFrame){b.l+v->delay*(a.l-b.l),b.r+v->delay*(a.r-b.r)};
    }
    return (TsStereoFrame){in.l+v->blend*(y.l-in.l),in.r+v->blend*(y.r-in.r)};
}

static float attraction_pulse(float cosine)
{
    float w=.5f+.5f*cosine;
    w*=w;w*=w;return w*w;
}

static TsStereoFrame attraction_process(Attraction *s,TsStereoFrame a,TsStereoFrame b)
{
    const TsAttractionControls *c=&s->control;
    TsAttractionMeter *m=&s->meter;
    TsStereoFrame input[2]={a,b},sum={0};
    double hz[2];
    s->source+=s->slew*(c->pair-s->source);
    if(fabsf(c->pair-s->source)<.0002f)s->source=c->pair;
    for(int k=0;k<2;k++){
        AttractionVoice *v=&s->voice[k];
        double detected=attraction_track(s,v,input[k]);
        hz[k]=c->pair?.1*c->base10+.01*k*c->spread100:detected;
        if(c->pair || s->source>.00001f){
            s->osc[k]=attraction_wrap(s->osc[k]+(.1*c->base10+.01*k*c->spread100)/s->rate);
            float tone=.12f*sinf((float)(6.283185307179586*s->osc[k]));
            input[k].l=(1-s->source)*input[k].l+s->source*tone;
            input[k].r=(1-s->source)*input[k].r+s->source*tone;
            if(c->pair)v->phase=s->osc[k];
        }
        m->input[k]=(float)hz[k];
    }
    double error=hz[1]-s->ratio*hz[0];
    double distance=copysign(fmax(0,fabs(error)-m->gap),error);
    int ready=hz[0]>0 && hz[1]>0;
    m->in_range=ready && fabs(error)<=ts_attraction_range(c->range);
    int engaged=m->in_range && c->pull && m->strength>0;
    double phase=attraction_wrap(s->voice[1].phase-s->voice[1].delay-s->voice[0].phase+s->voice[0].delay);
    int unison=engaged && !c->interval && !m->gap && m->strength==1;
    /* Aim for a constructive landing. Spread a fractional cycle of correction
       over the glide, with zero correction at both endpoints. Include the
       pitch smoother's group delay in the predicted phase. */
    double share=c->move==TS_ATTRACT_A?1:c->move==TS_ATTRACT_B?0:.5;
    if(engaged && !s->progress){
        double end=phase+error*(m->seconds*.5+(1/s->slew-1.5)/s->rate);
        double cycles=unison?floor(end+.5)-end:0;
        s->arrival=fmax(-fabs(error),fmin(fabs(error),cycles*6/m->seconds));
        /* For a very short glide the remaining phase cannot be covered
           without overshooting the pitch. Offset the silent read heads
           before fading them in. Never detune a held note to fix phase. */
        if(unison && !s->voice[0].blend && !s->voice[1].blend){
            double residual=cycles-s->arrival*m->seconds/6;
            s->voice[0].delay=attraction_wrap(s->voice[0].delay+share*residual);
            s->voice[1].delay=attraction_wrap(s->voice[1].delay-(1-share)*residual);
            phase=attraction_wrap(phase+residual);
        }
    }
    s->progress=engaged?fmin(1,s->progress+s->advance):0;
    m->progress=(float)s->progress;
    double amount=distance*m->strength*s->progress;
    if(unison){
        double limit=fabs(error);
        amount-=fmax(-limit,fmin(limit,s->arrival))*s->progress*(1-s->progress);
    }
    double shift[2]={amount*share/s->ratio,-amount*(1-share)};
    for(int k=0;k<2;k++){
        AttractionVoice *v=&s->voice[k];
        int moving=engaged && (k?share<1:share>0);
        TsStereoFrame y=attraction_voice(s,v,input[k],hz[k],shift[k],moving,c->pair);
        m->output[k]=hz[k]>0?(float)(hz[k]+v->shift):0;
        sum.l+=y.l;sum.r+=y.r;
    }
    if(++s->cursor==s->length)s->cursor=0;
    m->phase=(float)phase;
    /* The fundamental and the third and fourth partials open independent
       bands. At rest there is no gate holding the sound closed. */
    float beat=fabsf(m->output[1]-m->output[0]);
    float depth=ready?.01f*c->carve*fminf(1,beat*5)*fminf(1,fmaxf(0,(20-beat)*.1f)):0;
    s->carve+=s->slew*(depth-s->carve);
    if(s->carve>.00001f){
        float x=cosf(6.283185307f*m->phase),x2=2*x*x-1;
        float g[3]={attraction_pulse(x),attraction_pulse(x*(4*x*x-3)),attraction_pulse(2*x2*x2-1)};
        s->bass.l+=s->lo*(sum.l-s->bass.l);s->bass.r+=s->lo*(sum.r-s->bass.r);
        s->body.l+=s->hi*(sum.l-s->body.l);s->body.r+=s->hi*(sum.r-s->body.r);
        sum.l+=s->carve*((g[0]-g[1])*s->bass.l+(g[1]-g[2])*s->body.l+(g[2]-1)*sum.l);
        sum.r+=s->carve*((g[0]-g[1])*s->bass.r+(g[1]-g[2])*s->body.r+(g[2]-1)*sum.r);
    }else s->bass=s->body=(TsStereoFrame){0};
    return sum;
}
