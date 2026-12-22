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
        if(!head || head->type!=TS_MATRIX_FX_HEAD)continue;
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
static TsStereoFrame buffer_process(TsMatrixEffects *f,TsMatrixEffectNode *n,TsStereoFrame in)
{
    CanvasVoice *v=n->voice;
    v->a+=v->smooth*(v->target[0]-v->a);
    v->b+=v->smooth*(v->target[1]-v->b);
    v->c+=v->smooth*(v->target[2]-v->c);
    if(v->epoch!=f->buffer_epoch){v->prior_write=v->written;v->offset=0;v->epoch=f->buffer_epoch;}
    if(n->type==TS_MATRIX_FX_BUFFER)return n->target?buffer_write(v,in):in;
    if(!v->buffer_id){
        v->ring[v->written%v->size]=in;v->written++;
        return buffer_read(v,v,v->written);
    }
    TsMatrixEffectNode *other=buffer_node(f,v->buffer_slot);
    if(!other || other->type!=TS_MATRIX_FX_BUFFER || other->id!=v->buffer_id || !other->target)
        return (TsStereoFrame){0};
    const CanvasVoice *writer=other->voice;
    uint64_t until=writer->written;
    if(writer->epoch==f->buffer_epoch && writer->prior_write+v->offset+1<until)
        until=writer->prior_write+v->offset+1;
    ++v->offset;
    TsStereoFrame y=buffer_read(v,writer,until);
    float gain=v->send_gain*other->gain;
    return (TsStereoFrame){gain*y.l,gain*y.r};
}
