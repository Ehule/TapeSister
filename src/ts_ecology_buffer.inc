/* Shared rolling stereo memory. A direct non-delayed writer -> reader edge
   makes the audio scheduler run the writer first. Keep the pre-span count so
   each read sees exactly the history a scalar callback would have seen. */
static TsMatrixEffectNode *buffer_node(TsMatrixEffects *fx,int slot)
{
    const RackVoice *r=rack_voice(fx,slot);
    return r?r->node:slot>=0 && slot<TS_MATRIX_EFFECT_CAPACITY?fx->current[slot]:NULL;
}
static unsigned buffer_available(const CanvasVoice *v)
{
    unsigned cap=v->size-TS_MATRIX_DELAY;
    return v->written<cap?(unsigned)v->written:cap;
}
unsigned ts_matrix_buffer_copy(TsMatrixEffects *f,int slot,uint32_t id,unsigned first,
                              unsigned frames,float *stereo)
{
    TsMatrixEffectNode *n=f?buffer_node(f,slot):NULL;
    if(!n || n->id!=id || n->type!=TS_MATRIX_FX_BUFFER || !n->voice->hold)return 0;
    const CanvasVoice *v=n->voice;
    unsigned count=buffer_available(v);
    if(!stereo)return count;
    if(first>=count || frames>count-first)return 0;
    unsigned index=(unsigned)((v->written-count+first)%v->size);
    for(unsigned j=0;j<frames;j++){
        stereo[2*j]=v->ring[index].l;stereo[2*j+1]=v->ring[index].r;
        if(++index==v->size)index=0;
    }
    return frames;
}
static void buffer_links(TsMatrixEffects *fx,const TsMatrixControls *c)
{
    int limit=ts_fx_limit(c);
    for(int slot=0;slot<limit;slot++){
        TsMatrixEffectNode *head=buffer_node(fx,slot);
        if(!head || (head->type!=TS_MATRIX_FX_HEAD && head->type!=TS_MATRIX_FX_FLOP))continue;
        int src=-1,gain=0;uint32_t id=0;
        for(int j=0;j<limit;j++){
            const TsMatrixEffectControls *w=ts_matrix_effect_at(c,j);
            if(!w || !w->id || w->type!=TS_MATRIX_FX_BUFFER)continue;
            int send=ts_fx_gain(c,ts_fx_port(j),ts_fx_port(slot));
            if(!send || ts_fx_delayed(c,ts_fx_port(j),ts_fx_port(slot)))continue;
            if(src>=0){src=-1;id=0;break;} /* Mixed live inputs use the local ring. */
            src=j;id=w->id;gain=send;
        }
        CanvasVoice *v=head->voice;
        if(v->buffer_id!=id){v->window_frames=0;v->written=0;v->cursor=0;}
        v->buffer_slot=src;v->buffer_id=id;v->send_gain=.001f*gain;
    }
}
static TsStereoFrame buffer_write(CanvasVoice *v,TsStereoFrame in)
{
    if(v->hold)return in;
    unsigned index=(unsigned)(v->written%v->size);
    unsigned delay=(unsigned)((.05+59.95*v->c*v->c)*v->rate);
    TsStereoFrame old=v->written>=delay?v->ring[(index+v->size-delay)%v->size]:(TsStereoFrame){0};
    float feed=.98f*v->b,level=2*v->a;
    TsStereoFrame next={level*in.l+feed*old.l,level*in.r+feed*old.r};
    next.l=fmaxf(-4,fminf(4,next.l));next.r=fmaxf(-4,fminf(4,next.r));
    v->ring[index]=next;++v->written;
    if(v->act==101 && v->written>=v->size-TS_MATRIX_DELAY)v->hold=1;
    return next;
}
static TsStereoFrame buffer_read(CanvasVoice *head,const CanvasVoice *writer,uint64_t written)
{
    unsigned cap=writer->size-TS_MATRIX_DELAY;
    unsigned have=written<cap?(unsigned)written:cap;
    unsigned minimum=writer->rate/50;
    if(have<minimum){head->window_frames=0;return (TsStereoFrame){0};}
    double speed=4.*head->b-2.;
    /* Re-anchor only at a wrap. The address inside a sounding slice is
       absolute so its pitch does not change when the tape is held. */
    if(!head->window_frames || head->cursor<0 || head->cursor>=head->window_frames ||
       head->window_start<written-have || head->window_start+head->window_frames>written){
        unsigned window=(unsigned)(writer->rate*(.025+14.975*head->c*head->c));
        if(window>have)window=have;
        /* Leave room for the selected window to finish before the oldest
           frame is overwritten. Held tape exposes its entire range. */
        unsigned range=cap-window;
        if(!writer->hold){
            unsigned margin=(unsigned)(window/fmax(.01,fabs(speed)));
            range=margin>=range?0:range-margin;
        }
        unsigned back=(unsigned)(range*head->a*head->a);
        if(back>have-window)back=have-window;
        head->window_start=written-window-back;head->window_frames=window;
        head->cursor=fabs(speed)<.001?window*.5:speed<0?window-1:0;
    }
    unsigned a=(unsigned)head->cursor;
    uint64_t abspos=head->window_start+a;
    unsigned b=a+1<head->window_frames?1:0;
    float frac=(float)(head->cursor-a);
    TsStereoFrame x=writer->ring[abspos%writer->size],y=writer->ring[(abspos+b)%writer->size];
    float fade=fminf(1,fminf((float)head->cursor+1,(float)(head->window_frames-head->cursor))/
                     fmaxf(1,writer->rate*.003f));
    head->cursor+=speed;
    return (TsStereoFrame){(x.l+(y.l-x.l)*frac)*fade,(x.r+(y.r-x.r)*frac)*fade};
}
/* flop addresses a selected interval on a tile or the visible part of a
   rolling buffer. Anchor absolute positions at wrap, then move the start
   and length within that interval without resetting the playback phase. */
static double flop_position(const CanvasVoice *v,double t)
{
    switch(v->knob[F_LOOKUP]){
    case 0:return 1-fabs(2*t-1);
    case 2:return 1-t;
    case 3:return .5-.5*voice_sine(v,t+.25);
    case 4:return .5*t+.25-.25*voice_sine(v,t*.5+.25);
    case 5:return .5-.5*voice_sine(v,t*.5+.25);
    case 6:return 1-voice_sine(v,t*.25+.25);
    case 7:return voice_sine(v,t*.25);
    default:return t;
    }
}
static TsStereoFrame flop_sample(const CanvasVoice *v,const TsStereoFrame *data,
                                  unsigned size,unsigned count,uint64_t begin,double t)
{
    double pos=fmin(count-1.,fmax(0,flop_position(v,t)*count));
    if(v->knob[F_REVERSE])pos=count-1.-pos;
    unsigned i=(unsigned)pos;
    uint64_t at=begin+i;
    TsStereoFrame x=data[at%size],y=data[(at+(i+1<count))%size];
    return (TsStereoFrame){x.l+(y.l-x.l)*(pos-i),x.r+(y.r-x.r)*(pos-i)};
}
static TsStereoFrame flop_read(CanvasVoice *v,const CanvasVoice *writer,uint64_t written)
{
    if(v->hold)return (TsStereoFrame){0};
    const TsVoiceBank *b=v->tiles;
    const TsStereoFrame *data=b?b->frames:writer->ring;
    unsigned size=b?b->size[0]:writer->size,rate=b?b->rate[0]:writer->rate;
    unsigned cap=b?size:size-TS_MATRIX_DELAY;
    unsigned have=b || written>=cap?cap:(unsigned)written;
    if(!b && have<rate/12){v->window_frames=0;return (TsStereoFrame){0};}
    uint64_t oldest=b?0:written-have;
    int mode=v->knob[F_MODE],smooth=mode==1 || mode==2 || mode==5;
    if(!v->window_frames || (!b && v->window_start+v->window_frames>written)){
        v->window_start=oldest;v->window_frames=have;
        v->start=0;v->length=0;
    }
    /* Smooth modes latch a region at wrap. Quick modes follow the live
       sliders. Moving beyond what is still on tape cannot expose stale data. */
    if(!smooth || !v->length){
        v->start=(unsigned)((v->window_frames-1.)*v->a);
        float fraction=v->knob[F_END]?fmaxf(0,v->b-v->a):v->b;
        v->length=1+(unsigned)((v->window_frames-1.)*fraction);
        if(v->length>v->window_frames-v->start)v->length=v->window_frames-v->start;
    }
    unsigned start=v->start,count=v->length;
    if(v->window_start+start<oldest)v->window_start=oldest-start;
    if(v->cursor>=count)v->cursor=fmod(v->cursor,count);
    double t=v->cursor/count;
    uint64_t begin=v->window_start+start;
    TsStereoFrame y=flop_sample(v,data,size,count,begin,t);
    double edge=count*.005*v->knob[F_FADE];
    if(mode>=5 && !v->knob[F_ONCE]){
        if(edge>=1 && v->cursor>count-edge){
            float weight=(float)((v->cursor+edge-count)/edge);
            TsStereoFrame other=flop_sample(v,data,size,count,begin,weight*edge/count);
            y.l+=(other.l-y.l)*weight;y.r+=(other.r-y.r)*weight;
        }
    }else if(mode==1 || mode==3 || mode>=5){
        float fade=(float)fmin(1,fmin(1+v->cursor,count-v->cursor)/fmax(1,edge));
        y.l*=fade;y.r*=fade;
    }
    double step=exp2(4*v->c-2)/v->rate;
    v->cursor+=step*(v->knob[F_KEEP]?2.*count:rate);
    if(v->cursor>=count){
        if(v->knob[F_ONCE])v->hold=1;
        v->cursor=fmod(v->cursor,count);
        if(mode>=5 && edge>=1 && !v->hold)v->cursor+=edge;
        v->window_frames=0;
    }
    return y;
}
static TsStereoFrame buffer_process(TsMatrixEffects *f,TsMatrixEffectNode *n,TsStereoFrame in)
{
    CanvasVoice *v=n->voice;
    int flop=n->type==TS_MATRIX_FX_FLOP;
    v->a+=(flop?v->ramp[0]:v->smooth)*(v->target[0]-v->a);
    v->b+=(flop?v->ramp[1]:v->smooth)*(v->target[1]-v->b);
    v->c+=(flop?v->ramp[2]:v->smooth)*(v->target[2]-v->c);
    if(flop && v->tiles)return flop_read(v,v,0);
    if(v->epoch!=f->buffer_epoch){v->prior_write=v->written;v->offset=0;v->epoch=f->buffer_epoch;}
    if(n->type==TS_MATRIX_FX_BUFFER)return n->target?buffer_write(v,in):in;
    if(!v->buffer_id){
        v->ring[v->written%v->size]=in;v->written++;
        return flop?flop_read(v,v,v->written):buffer_read(v,v,v->written);
    }
    TsMatrixEffectNode *other=buffer_node(f,v->buffer_slot);
    if(!other || other->type!=TS_MATRIX_FX_BUFFER || other->id!=v->buffer_id || !other->target)
        return (TsStereoFrame){0};
    const CanvasVoice *writer=other->voice;
    uint64_t until=writer->written;
    if(writer->epoch==f->buffer_epoch && writer->prior_write+v->offset+1<until)
        until=writer->prior_write+v->offset+1;
    ++v->offset;
    TsStereoFrame y=flop?flop_read(v,writer,until):buffer_read(v,writer,until);
    float gain=v->send_gain*other->gain;
    return (TsStereoFrame){gain*y.l,gain*y.r};
}

int ts_matrix_act_view(TsMatrixEffects *fx,int slot,uint32_t id,TsActView *view)
{
    TsMatrixEffectNode *n=fx?buffer_node(fx,slot):NULL;
    if(!n || !view || n->id!=id || !ts_act_fields(n->type))return 0;
    const CanvasVoice *v=n->voice;
    const TsSisterMachine *m=v->kafka;
    const TsVoiceBank *b=v->tiles;
    const TsStereoFrame *frames=NULL;
    unsigned size=0,count=0,rate=v->rate;
    uint64_t first=0;
    *view=(TsActView){.id=id};
    if(ts_act_program(n->type)){
        if(v->act==118)memcpy(view->position,v->time,sizeof view->position);
        if(v->spectral){
            const PpSpectrum *s=v->spectral;
            memcpy(view->position,s->meter,sizeof s->meter);
            if(v->act==113)for(int i=0;i<TS_ACT_PIXELS;i++)
                memcpy(view->history[i],s->image[(s->column+i)%TS_ACT_PIXELS],TS_ACT_ROWS);
        }
        if(b)view->seconds=b->size[0]/(float)b->rate[0];
        unsigned first=v->act==105 && v->aux[1]>.5f?0:v->trace_cursor;
        for(unsigned j=0;j<TS_ACT_PIXELS;j++)view->peak[j]=v->trace[(first+j)%TS_ACT_PIXELS];
        return 1;
    }
    if(m){
        size=(unsigned)m->buffer.storage_frames;count=(unsigned)m->buffer.capacity_frames;
        first=m->master_clock+size-count;
        view->position[0]=1-m->head[0].current_delay_frames/count;
        for(int i=1;i<3;i++)view->position[i]=1-m->head[i].logical_age/count;
    }else{
        if(b){frames=b->frames;count=size=b->size[0];rate=b->rate[0];}
        else{
            const CanvasVoice *src=v;
            if(v->buffer_id){
                TsMatrixEffectNode *w=buffer_node(fx,v->buffer_slot);
                if(!w || w->type!=TS_MATRIX_FX_BUFFER || w->id!=v->buffer_id)return 0;
                src=w->voice;
            }
            frames=src->ring;size=src->size;count=buffer_available(src);first=src->written-count;
        }
        if(count){
            double t=v->length?flop_position(v,fmin(1,v->cursor/v->length)):0;
            view->position[0]=v->window_frames?(v->start+(v->knob[F_REVERSE]?1-t:t)*v->length)/v->window_frames:v->a;
        }
    }
    view->seconds=(float)count/rate;
    if(!count)return 1;
    for(unsigned i=0;i<TS_ACT_PIXELS*4;i++){
        unsigned off=(unsigned)((uint64_t)i*count/(TS_ACT_PIXELS*4));
        if(m && count-off>m->buffer.valid_history_frames)continue;
        size_t k=(first+off)%size;
        TsStereoFrame x=m?(TsStereoFrame){m->buffer.data[2*k],m->buffer.data[2*k+1]}:frames[k];
        view->peak[i/4]=fmaxf(view->peak[i/4],fmaxf(fabsf(x.l),fabsf(x.r)));
    }
    return 1;
}
