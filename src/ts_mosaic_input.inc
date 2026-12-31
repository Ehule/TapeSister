/* A patch point names a channel, pair, tile bus or card. No PCM, capture state or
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
    if(first==TS_MOSAIC_TILES || first==TS_MOSAIC_CARD)return channels==2;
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
    if(first>TS_AUDIO_CHANNEL_CAPACITY)snprintf(s->sample.name,sizeof(s->sample.name),"%s",
        first==TS_MOSAIC_TILES?"TILES":"CARD");
    else if(channels==2)snprintf(s->sample.name,sizeof(s->sample.name),"IN %u/%u",first,first+1);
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
    char card[32];
    if(e->source->input_first==TS_MOSAIC_CARD){
        snprintf(card,sizeof(card),"CARD %llu",(unsigned long long)e->routing.donor);base=card;
    }
    if(e->name[0] && strcmp(e->name,base) && !mosaic_input_suffix(e->name,base))return;
    unsigned char used[TS_MOSAIC_EVENTS+1]={0};
    for(int i=0;i<TS_MOSAIC_EVENTS;++i){
        const TsMosaicEvent *other=&m->events[i];
        if(other!=e && other->id && other->source->input_first==e->source->input_first &&
            other->source->input_channels==e->source->input_channels && other->routing.donor==e->routing.donor)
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

/* The arriving card shapes both sides. Curves share the same endpoint
   rules in playback, the vertical gain bands and the curve editor. */
void ts_mosaic_fade_pair(const TsMosaicRouting *r,float t,float *in,float *out)
{
    if(t<=0){*in=0;*out=1;return;}
    if(t>=1){*in=1;*out=0;return;}
    switch(r->curve){
    case TS_FADE_POWER:
        *in=sinf(t*1.570796327f);*out=cosf(t*1.570796327f);return;
    case TS_FADE_EXP:t=expm1f(t*4)/53.59815003f;break;
    case TS_FADE_S:t=t*t*(3-2*t);break;
    case TS_FADE_DRAW:{
        float x=t*(TS_MOSAIC_DRAW_POINTS-1);int i=(int)x;
        t=(r->draw[i]+(x-i)*(r->draw[i+1]-r->draw[i]))/255.f;break;
    }}
    *in=t;*out=1-t;
}

static int mosaic_input_compare(const TsMosaicEvent *a,const TsMosaicEvent *b)
{
    if(a->routing.group!=b->routing.group)return (int)a->routing.group-b->routing.group;
    if(a->routing.group)return 0;
    if(a->source->hash!=b->source->hash)return a->source->hash<b->source->hash?-1:1;
    return (a->routing.donor>b->routing.donor)-(a->routing.donor<b->routing.donor);
}

static int mosaic_input_before(const TsMosaicEvent *a,const TsMosaicEvent *b)
{
    int order=mosaic_input_compare(a,b);
    if(order)return order<0;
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
        if(!j || mosaic_input_compare(e,&m->events[p->slot[j-1]]))reach=0;
        int end=j+1;
        while(end<p->count){
            const TsMosaicEvent *other=&m->events[p->slot[end]];
            if(mosaic_input_compare(other,e) || other->start!=e->start || other->duration!=e->duration)break;
            ++end;
        }
        p->previous_end[end-1]=reach;
        p->copies[end-1]=end-j;
        reach=fmax(reach,e->start+e->duration);
        j=end;
    }
}

/* Each new window takes a share of the earlier mix.
   Coincident cards split that share. Nested windows return to the earlier
   route in the second half. The renderer uses this exact same curve. */
static void mosaic_input_at(const TsMosaic *m,TsMosaicInputPlan *p,double time)
{
    float left=1;
    for(int j=p->count;j>0;){
        int k=j-1,first=j-p->copies[k];
        const TsMosaicEvent *e=&m->events[p->slot[k]];
        if(j==p->count || mosaic_input_compare(e,&m->events[p->slot[j]]))left=1;
        double reach=p->previous_end[k],finish=e->start+e->duration,elapsed=time-e->start;
        double take=1;
        if(time>=finish || elapsed<0)take=0;
        else if(reach>time){
            if(finish<reach)take=2*fmin(elapsed,finish-time)/e->duration;
            else take=elapsed/(reach-e->start);
        }
        float in,out;
        ts_mosaic_fade_pair(&e->routing,(float)take,&in,&out);
        float share=left*in;
        left*=out;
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

/* Identify an exclusive direct route, whether made in F9 or in Mosaic.
   A parallel send to Main alongside an effect is not a dry-only card. */
int ts_mosaic_input_dry(const TsMosaicEvent *e)
{
    const TsSourceRoute *r=&e->output_route;
    if(r->matrix_enabled!=TS_ROUTE_MATRIX || !r->matrix_gain[TS_MATRIX_MAIN] ||
       (r->fx && r->fx->count))return 0;
    for(int d=0;d<TS_MATRIX_DESTINATIONS;++d)
        if(d!=TS_MATRIX_MAIN && r->matrix_gain[d])return 0;
    return 1;
}

int ts_mosaic_can_feed(const TsMosaicEvent *e)
{
    return e && e->id && e->source && !e->source->input_first &&
        !e->source->video_path[0] && !e->source->pattern;
}

/* A post fader owns one numbered insert's wet output. Never gate Main,
   a hardware port, a key, or a processor shared with another Mosaic card.
   Unsupported patch shapes retain the normal pre fade. */
int ts_mosaic_post_target(const TsMosaic *m,const TsMosaicEvent *e,TsTimelineReturn *out)
{
    const TsSourceRoute *r=&e->output_route;
    if(r->matrix_enabled!=TS_ROUTE_MATRIX)return 0;
    TsTimelineReturn target={0};
    if(r->fx){
        if(r->fx->count!=1 || r->fx->send[0].key)return 0;
        target.id=r->fx->send[0].id;
    }
    for(unsigned d=0;d<TS_MATRIX_DESTINATIONS;++d)if(r->matrix_gain[d]){
        if(target.node || target.id || d<TS_MATRIX_EFFECT_BASE || d>=TS_MATRIX_PROCESSOR_END)return 0;
        target.node=d;
    }
    if(!target.node && !target.id)return 0;
    for(int i=0;i<TS_MOSAIC_EVENTS;++i){
        const TsMosaicEvent *other=&m->events[i];
        if(!other->id || other==e)continue;
        const TsSourceRoute *patch=&other->output_route;
        if(target.id?ts_source_fx_gain(patch,target.id,0):patch->matrix_gain[target.node])return 0;
    }
    if(out)*out=target;
    return 1;
}

static void mosaic_routing_prepare(TsMosaic *m)
{
    TsMosaicRoutingPlan *p=&m->schedule.routing;
    for(int j=0;j<p->tap_count;++j){
        int i=p->tapped[j];p->claimed[i]=p->solo[i]=0;
    }
    p->tap_count=p->post_count=p->tiles=0;
    for(int i=0;i<TS_MOSAIC_EVENTS;++i){
        const TsMosaicEvent *e=&m->events[i];
        if(!e->id || !e->source->input_first)continue;
        p->post[i]=0;
        if(e->routing.post && ts_mosaic_post_target(m,e,&p->returns[p->post_count]))
            p->post[i]=++p->post_count;
        if(e->source->input_first==TS_MOSAIC_TILES)p->tiles|=ts_mosaic_input_patched(e);
        if(e->source->input_first!=TS_MOSAIC_CARD)continue;
        TsMosaicEvent *feed=ts_mosaic_find(m,e->routing.donor);
        p->donor[i]=-1;
        if(!ts_mosaic_can_feed(feed))continue;
        int at=p->donor[i]=(int)(feed-m->events);
        p->tapped[p->tap_count++]=at;
        p->claimed[at]|=ts_mosaic_input_patched(e);
        p->solo[at]|=e->solo;
    }
}

static void mosaic_routing_frame(TsMosaic *m,TsSourceRouteMix *routes)
{
    TsMosaicRoutingPlan *p=&m->schedule.routing;
    TsTimelineFrame *frame=routes?routes->timeline:NULL;
    p->time=m->time;
    for(int i=0;i<p->tap_count;++i)p->sample[p->tapped[i]]=(TsStereoFrame){0};
    if(!frame)return;
    if(p->tiles && m->playing)frame->tiles_taken=1;
    p->offset=frame->count;
    /* Include silent windows so a hidden tail never reappears after the
       card ends. The host reserves room for both sides of a Gallery fade. */
    if(p->post_count && frame->count+(unsigned)p->post_count<=frame->capacity){
        memcpy(frame->returns+frame->count,p->returns,p->post_count*sizeof(*p->returns));
        frame->count+=p->post_count;
    }
}
