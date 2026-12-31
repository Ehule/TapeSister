/* A patch point is just a physical channel or pair. No PCM, capture state or
   device handles live in the arrangement. Both Gallery engines borrow the
   same immutable frame, including when an input has other FX Canvas cables. */
static _Thread_local const TsStereoFrame *input_pairs;
static _Thread_local unsigned input_channels;

void ts_mosaic_input_frame(const TsStereoFrame *pairs,unsigned channels)
{
    input_pairs=pairs;
    input_channels=pairs && channels<=TS_AUDIO_CHANNEL_CAPACITY?channels:0;
}

static int mosaic_input_valid(unsigned first,unsigned channels)
{
    return first && first<=TS_AUDIO_CHANNEL_CAPACITY && (channels==1 ||
        (channels==2 && (first&1) && first<TS_AUDIO_CHANNEL_CAPACITY));
}

TsMosaicSource *ts_mosaic_input_source(TsMosaic *m,unsigned first,unsigned channels)
{
    if(!m || !mosaic_input_valid(first,channels))return NULL;
    for(TsMosaicSource *s=m->sources;s;s=s->next)
        if(s->input_first==first && s->input_channels==channels)return s;
    TsMosaicSource *s=calloc(1,sizeof(*s));
    if(!s)return NULL;
    s->input_first=first;s->input_channels=channels;
    s->hash=UINT64_C(0x494e505554000000) | (first<<8) | channels;
    if(channels==2)snprintf(s->sample.name,sizeof(s->sample.name),"IN %u/%u",first,first+1);
    else snprintf(s->sample.name,sizeof(s->sample.name),"IN %u",first);
    ts_mosaic_source_attach(m,s);
    return s;
}

static TsStereoFrame mosaic_input_read(const TsMosaicSource *s)
{
    unsigned ch=s->input_first-1;
    if(ch+s->input_channels>input_channels)return (TsStereoFrame){0};
    TsStereoFrame pair=input_pairs[ch/2];
    if(s->input_channels==1)pair.l=pair.r=ch&1?pair.r:pair.l;
    return ts_stereo_frame_sanitize_inline(pair);
}

/* New instances keep a stable A..Z, AA.. label even after moving and
   sorting. A user-supplied name is preserved on duplication. */
static unsigned mosaic_input_suffix(const char *name,const char *base)
{
    size_t len=strlen(base);
    if(strncmp(name,base,len) || name[len]!=' ')return 0;
    unsigned index=0;
    for(const char *p=name+len+1;*p;++p){
        if(*p<'A' || *p>'Z')return 0;
        index=index*26+(unsigned)(*p-'A'+1);
        if(index>TS_MOSAIC_EVENTS)return 0;
    }
    return index;
}

void ts_mosaic_input_label(const TsMosaic *m,TsMosaicEvent *e)
{
    if(!e->source->input_first)return;
    const char *base=e->source->sample.name;
    if(e->name[0] && strcmp(e->name,base) && !mosaic_input_suffix(e->name,base))return;
    unsigned char used[TS_MOSAIC_EVENTS+1]={0};
    for(int i=0;i<TS_MOSAIC_EVENTS;++i){
        const TsMosaicEvent *other=&m->events[i];
        if(other!=e && other->id && other->source->input_first==e->source->input_first &&
            other->source->input_channels==e->source->input_channels)
            used[mosaic_input_suffix(other->name,base)]=1;
    }
    unsigned n=1;
    while(n<=TS_MOSAIC_EVENTS && used[n])++n;
    char suffix[8]={0};int at=sizeof(suffix)-1;
    while(n){--n;suffix[--at]=(char)('A'+n%26);n/=26;}
    snprintf(e->name,sizeof(e->name),"%.24s %s",base,suffix+at);
}

void ts_mosaic_input_defaults(TsMosaicEvent *e)
{
    e->duration=8;e->width=108;e->looping=0;
    /* A new microphone path is silent until the player patches it. */
    e->output_route.matrix_enabled=TS_ROUTE_MATRIX;
}

static int mosaic_input_before(const TsMosaicEvent *a,const TsMosaicEvent *b)
{
    if(a->source->hash!=b->source->hash)return a->source->hash<b->source->hash;
    if(a->start!=b->start)return a->start<b->start;
    return a->duration<b->duration;
}

/* Sort only active input slots when membership changes. Storage order still
   governs the actual mix and Gallery layer budget. Bottom-up mergesort needs
   no allocation or implementation-dependent qsort on the audio thread. */
static void mosaic_input_order(const TsMosaic *m,TsMosaicInputPlan *p)
{
    int tmp[TS_MOSAIC_EVENTS];
    for(int width=1;width<p->count;width*=2){
        for(int lo=0;lo<p->count;lo+=2*width){
            int mid=lo+width<p->count?lo+width:p->count;
            int hi=mid+width<p->count?mid+width:p->count;
            int a=lo,b=mid;
            for(int j=lo;j<hi;++j)
                tmp[j]=b<hi && (a==mid || mosaic_input_before(&m->events[p->slot[b]],&m->events[p->slot[a]]))?
                    p->slot[b++]:p->slot[a++];
        }
        memcpy(p->slot,tmp,(size_t)p->count*sizeof(*tmp));
    }
    double reach=0;
    for(int j=0;j<p->count;){
        const TsMosaicEvent *e=&m->events[p->slot[j]];
        if(!j || e->source->hash!=m->events[p->slot[j-1]].source->hash)reach=0;
        int end=j+1;
        while(end<p->count){
            const TsMosaicEvent *other=&m->events[p->slot[end]];
            if(other->source->hash!=e->source->hash || other->start!=e->start || other->duration!=e->duration)break;
            ++end;
        }
        p->previous_end[end-1]=reach;
        p->copies[end-1]=end-j;
        reach=fmax(reach,e->start+e->duration);
        j=end;
    }
}

/* Each new window takes a share of the earlier mix, before the effects.
   Coincident cards split that share. Nested windows return to the earlier
   route in the second half. The renderer uses this exact same curve. */
static void mosaic_input_at(const TsMosaic *m,TsMosaicInputPlan *p,double time)
{
    float left=1;
    for(int j=p->count;j>0;){
        int k=j-1,first=j-p->copies[k];
        const TsMosaicEvent *e=&m->events[p->slot[k]];
        if(j==p->count || e->source->hash!=m->events[p->slot[j]].source->hash)left=1;
        double reach=p->previous_end[k],finish=e->start+e->duration,elapsed=time-e->start;
        double take=1;
        if(time>=finish || elapsed<0)take=0;
        else if(reach>time){
            if(finish<reach)take=2*fmin(elapsed,finish-time)/e->duration;
            else take=elapsed/(reach-e->start);
        }
        float share=left*(float)take;
        left-=share;
        while(j>first)p->gain[p->slot[--j]]=share/p->copies[k];
    }
}

static void mosaic_input_weights(TsMosaic *m,int budget)
{
    TsMosaicSchedule *s=&m->schedule;
    TsMosaicInputPlan *p=&s->inputs;
    if(p->dirty || p->budget!=budget){
        p->count=0;p->budget=budget;p->dirty=0;
        for(int j=0;j<s->active_count && budget>0;++j){
            int i=s->active[j];const TsMosaicEvent *e=&m->events[i];
            if(m->time>=e->start+e->duration || e->muted || (s->any_solo && !e->solo))continue;
            --budget;
            if(e->source->input_first)p->slot[p->count++]=i;
        }
        mosaic_input_order(m,p);
    }
    mosaic_input_at(m,p,m->time);
}

void ts_mosaic_input_plot(const TsMosaic *m,int solo,double start,double step,int rows,uint8_t *plot)
{
    TsMosaicInputPlan p;
    p.count=0;
    for(int i=0;i<TS_MOSAIC_EVENTS;++i){
        const TsMosaicEvent *e=&m->events[i];
        if(!e->id || !e->source->input_first || e->muted || (solo && !e->solo))continue;
        if(e->start<=start+step*rows && e->start+e->duration>=start)p.slot[p.count++]=i;
    }
    if(!p.count)return;
    mosaic_input_order(m,&p);
    for(int y=0;y<rows;++y){
        mosaic_input_at(m,&p,start+y*step);
        for(int j=0;j<p.count;++j){
            int i=p.slot[j];
            plot[(size_t)i*rows+y]=(uint8_t)(255*p.gain[i]+.5f);
        }
    }
}

int ts_mosaic_input_patched(const TsMosaicEvent *e)
{
    const TsSourceRoute *r=&e->output_route;
    if(r->matrix_enabled!=TS_ROUTE_MATRIX || (r->fx && r->fx->count))return 1;
    for(int d=0;d<TS_MATRIX_DESTINATIONS;++d)if(r->matrix_gain[d])return 1;
    return 0;
}
