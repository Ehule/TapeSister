/* One staged render plan per patch. A retained card transfers its engine
   during commit, so changing a cable cannot reset a delay or filter. */
typedef struct {
    TsMatrixEffectNode *node;
    TsPedalboardPlan *board;
    int prior,next_insert,first,ran;
    _Atomic float input_peak,output_peak,reduction,progress;
    TsStereoFrame input[TS_MATRIX_DELAY],key[TS_MATRIX_DELAY];
} RackVoice;
typedef struct {int next,target,port,key,prior;float gain,left,right,wide,cross;TsStereoFrame *history;} RackSend;
typedef struct TsRackProgram {
    struct TsRackProgram *next;
    const TsFxRack *graph;
    TsFxMixScratch *scratch;
    RackVoice *voice;
    int *mod_order;unsigned mod_count;
    RackSend *send;
    int first[TS_MATRIX_ROWS],insert[TS_MATRIX_ROWS];
    uint64_t done,waiting;
    int pending;
    unsigned phase,offset;
} TsRackProgram;

TsFxMixScratch *ts_rack_scratch(const TsMatrixEffects *f)
{return f && f->rack?f->rack->scratch:NULL;}
static void rack_program_free(TsRackProgram *p)
{
    while(p) {
        TsRackProgram *next=p->next;
        if(p->voice)for(int i=0;i<p->graph->count;++i){
            if(p->voice[i].board){ts_pedalboard_discard(p->voice[i].board);free(p->voice[i].board);}
            node_free(p->voice[i].node);
        }
        if(p->send)for(int i=0;i<p->graph->links;++i)free(p->send[i].history);
        free(p->scratch);free(p->mod_order);free(p->voice);free(p->send);free(p);p=next;
    }
}
static int rack_stage(TsRackProgram **prepared,const TsRackProgram *old,
                      const TsMatrixControls *controls,unsigned rate)
{
    const TsFxRack *g=controls->rack;
    if(!g)return 1;
    TsRackProgram *p=calloc(1,sizeof(*p));if(!p)return 0;
    p->graph=g;
    ts_profile_prepare_cards(ts_fx_limit(controls));
    if(!old && !(p->scratch=ts_source_fx_scratch_new()))goto fail;
    p->mod_order=calloc((size_t)ts_fx_limit(controls),sizeof(int));
    if(!p->mod_order)goto fail;
    int mod_count=ts_mod_schedule(controls,p->mod_order);if(mod_count<0)goto fail;
    p->mod_count=(unsigned)mod_count;
    p->voice=calloc((size_t)g->count,sizeof(*p->voice));
    if(g->links)p->send=calloc((size_t)g->links,sizeof(*p->send));
    if(!p->voice || (g->links && !p->send))goto fail;
    for(int i=0;i<TS_MATRIX_ROWS;++i)p->first[i]=p->insert[i]=-1;
    for(int i=g->count-1;i>=0;--i) {
        const TsRackCard *r=&g->card[i];
        const TsMatrixEffectControls *v=r->fx;
        RackVoice *voice=&p->voice[i];voice->first=voice->prior=-1;
        atomic_init(&voice->input_peak,0);atomic_init(&voice->output_peak,0);
        atomic_init(&voice->reduction,0);atomic_init(&voice->progress,1);
        if(r->insert>=0) {
            voice->next_insert=p->insert[r->insert];p->insert[r->insert]=i;
        }
        int j=old?ts_rack_find(old->graph,ts_rack_port(v->id)):-1;
        const TsMatrixEffectNode *n=j>=0?old->voice[j].node:NULL;
        /* Compare immutable controls, never callback-owned DSP memory. */
        int mod=modulation_needed(controls,i+TS_MATRIX_EFFECT_CAPACITY);
        if(n && n->rate==rate && n->type==v->type && (!mod || n->mod) &&
           (v->type!=TS_MATRIX_FX_SUNVOX || (n->sunvox_patch==v->sunvox.patch &&
            n->sunvox_quantum==ts_sunvox_quantum(&v->sunvox))) &&
           (v->type!=TS_MATRIX_FX_META || ts_meta_topology_matches(n->meta,&v->meta))) {
            if(n->board && !ts_pedalboard_topology_matches(n->board,&v->board)){
                voice->board=calloc(1,sizeof(*voice->board));
                if(!voice->board || !ts_pedalboard_stage(n->board,&v->board,voice->board))goto fail;
            }
            voice->prior=j;
        } else {
            voice->node=node_new(v,rate,mod);if(!voice->node)goto fail;
            ts_pedalboard_profile_owner(voice->node->board,TS_MATRIX_EFFECT_CAPACITY+i+1,v->id);
        }
    }
    for(int j=g->links-1;j>=0;--j) {
        TsRackCable e=g->cable[j];
        int src=ts_rack_find(g,e.from),dst=ts_rack_find(g,e.to);
        int *first=src<0?&p->first[(int)e.from]:&p->voice[src].first;
        RackSend *send=&p->send[j];
        int pan=src<0?controls->row[e.from].pan:g->card[src].pan;
        int width=src<0?controls->row[e.from].width:g->card[src].width;
        *send=(RackSend){.next=*first,.target=dst,.port=dst<0?(int)e.to:-1,.key=e.key,.prior=-1,
            .gain=.001f*e.gain,.left=pan>0?1-.01f*pan:1,.right=pan<0?1+.01f*pan:1,
            .wide=1+.005f*width,.cross=-.005f*width};
        if(e.delayed) {
            send->history=calloc(TS_MATRIX_DELAY,sizeof(*send->history));if(!send->history)goto fail;
            if(old)for(int k=0;k<old->graph->links;++k) {
                TsRackCable prev=old->graph->cable[k];
                if(prev.delayed && prev.from==e.from && prev.to==e.to && prev.key==e.key){send->prior=k;break;}
            }
        }
        *first=j;
    }
    *prepared=p;return 1;
fail:
    rack_program_free(p);return 0;
}
static void rack_commit(TsMatrixEffects *f,TsMatrixEffectPlan *plan)
{
    TsRackProgram *p=plan->rack,*old=f->rack;
    if(p && old) {
        p->scratch=old->scratch;old->scratch=NULL;
        p->phase=old->phase;
        for(int j=0;j<p->graph->links;++j)if(p->send[j].prior>=0)
            memcpy(p->send[j].history,old->send[p->send[j].prior].history,TS_MATRIX_DELAY*sizeof(TsStereoFrame));
    }
    if(p)for(int i=0;i<p->graph->count;++i) {
        RackVoice *v=&p->voice[i];
        if(v->prior>=0) {
            RackVoice *prev=&old->voice[v->prior];
            v->node=prev->node;prev->node=NULL;
            ts_pedalboard_profile_owner(v->node->board,TS_MATRIX_EFFECT_CAPACITY+i+1,v->node->id);
            if(v->board)ts_pedalboard_commit(v->node->board,&p->graph->card[i].fx->board,v->board);
            if(v->node->mod)v->node->mod->authored=*p->graph->card[i].fx;
            if(p->graph->card[i].fx!=old->graph->card[v->prior].fx)
                node_set(v->node,p->graph->card[i].fx,0);
        }
    }
    if(old){old->next=f->retired;f->retired=old;}
    f->rack=p;plan->rack=NULL;
}
static TsStereoFrame node_process(TsMatrixEffects *,int,TsMatrixEffectNode *,
    TsStereoFrame,TsStereoFrame,int,int);

static TsEqSpectrum *node_spectrum(TsMatrixEffects *,const TsMatrixEffectNode *);
static TsStereoFrame rack_sample(TsMatrixEffects *f,TsMatrixEffectNode *n,TsStereoFrame in,TsStereoFrame key)
{
    TsStereoFrame out=ts_stereo_frame_sanitize_inline(node_process(f,-1,n,in,key,1,0));
    trace_push(n,out);
    if(!f->eq_spectrum_child && n->type==TS_MATRIX_FX_EQ && node_spectrum(f,n))
        ts_eq_spectrum_push(f->eq_spectrum,out,f->rate);
    return out;
}
static int rack_feeds_output(const TsRackProgram *p,int slot)
{
    int row=TS_MATRIX_EFFECT_BASE+slot;
    return p && (p->first[row]>=0 || p->insert[row]>=0);
}
static void fx_send_add(TsRackProgram *p,RackSend *e,TsSourceRouteMix *sums,unsigned k,TsStereoFrame x)
{
    TsStereoFrame *out;
    if(e->target>=0) {
        RackVoice *v=&p->voice[e->target];out=e->key?v->key+k:v->input+k;
    } else {
        out=&sums[k].graph[e->port];ts_source_route_graph_mark(&sums[k],(unsigned)e->port);
    }
    out->l+=(x.l*e->wide+x.r*e->cross)*e->gain*e->left;
    out->r+=(x.r*e->wide+x.l*e->cross)*e->gain*e->right;
}
void ts_rack_start(TsMatrixEffects *f,unsigned frames,TsSourceRouteMix *sums)
{
    TsRackProgram *p=f->rack;if(!p)return;
    p->done=p->waiting=0;p->pending=0;
    for(int i=0;i<p->graph->count;++i) {
        const TsRackCard *c=&p->graph->card[i];RackVoice *v=&p->voice[i];
        v->ran=c->insert>=0 || v->first<0;
        if(ts_matrix_terminal(c->fx->type) || c->fx->type==TS_MATRIX_FX_MODULATOR)v->ran=0;
        if(!v->ran){++p->pending;p->waiting|=c->needs;}
        memset(v->input,0,frames*sizeof(TsStereoFrame));
        memset(v->key,0,frames*sizeof(TsStereoFrame));
    }
    for(unsigned k=0;k<frames;++k)for(unsigned i=0;i<sums[k].fx_count;++i) {
        const TsFxContribution *part=ts_source_fx_frame(&sums[k],i);if(!part)break;
        for(unsigned j=0;j<part->sends->count;++j){
            TsSourceFxSend send=part->sends->send[j];
            int at=ts_rack_find(p->graph,ts_rack_port(send.id));if(at<0)continue;
            TsStereoFrame *bus=send.key?&p->voice[at].key[k]:&p->voice[at].input[k];
            bus->l+=part->frame.l*(.001f*send.gain);bus->r+=part->frame.r*(.001f*send.gain);
        }
    }
    p->offset=p->phase;p->phase=(p->phase+frames)%TS_MATRIX_DELAY;
    for(int j=0;j<p->graph->links;++j)if(p->send[j].history) {
        RackSend *e=p->send+j;
        for(unsigned k=0;k<frames;++k) {
            TsStereoFrame *past=&e->history[(p->offset+k)%TS_MATRIX_DELAY];
            fx_send_add(p,e,sums,k,*past);*past=(TsStereoFrame){0};
        }
    }
}
static void rack_emit(TsRackProgram *p,int head,const TsStereoFrame *in,
                      TsSourceRouteMix *sums,unsigned frames)
{
    for(int j=head;j>=0;j=p->send[j].next) {
        RackSend *e=&p->send[j];
        for(unsigned k=0;k<frames;++k) {
            if(e->history)e->history[(p->offset+k)%TS_MATRIX_DELAY]=(TsStereoFrame){tanhf(in[k].l),tanhf(in[k].r)};
            else fx_send_add(p,e,sums,k,in[k]);
        }
    }
}
static const RackVoice *rack_voice(const TsMatrixEffects *f,int slot)
{
    if(!f || !f->rack || slot<TS_MATRIX_EFFECT_CAPACITY)return NULL;
    int i=slot-TS_MATRIX_EFFECT_CAPACITY;
    return i<f->rack->graph->count?&f->rack->voice[i]:NULL;
}
float ts_matrix_fx_level(const TsMatrixEffects *f,int slot,int input)
{
    const RackVoice *v=rack_voice(f,slot);if(!v)return 0;
    return atomic_load_explicit(input?&v->input_peak:&v->output_peak,memory_order_relaxed);
}
static void rack_meter(RackVoice *v,float input,float output,unsigned frames)
{
    float release=1-(float)frames/(.15f*v->node->rate);
    float old=atomic_load_explicit(&v->input_peak,memory_order_relaxed);
    atomic_store_explicit(&v->input_peak,fmaxf(old*release,input),memory_order_relaxed);
    old=atomic_load_explicit(&v->output_peak,memory_order_relaxed);
    atomic_store_explicit(&v->output_peak,fmaxf(old*release,output),memory_order_relaxed);
    const TsMatrixEffectNode *n=v->node;
    atomic_store_explicit(&v->reduction,n->compressor.reduction_db,memory_order_relaxed);
    atomic_store_explicit(&v->progress,n->total?1-(float)n->remaining/n->total:1,memory_order_relaxed);
}
void ts_rack_row(TsMatrixEffects *f,int row,TsStereoFrame *in,unsigned frames)
{
    TsRackProgram *p=f->rack;if(!p)return;
    for(int i=p->insert[row];i>=0;i=p->voice[i].next_insert){
        int slot=TS_MATRIX_EFFECT_CAPACITY+i;
        uint64_t started=ts_profile_effect_begin(slot);
        float peak=0,out=0;
        for(unsigned k=0;k<frames;++k){
            peak=fmaxf(peak,fmaxf(fabsf(in[k].l),fabsf(in[k].r)));
            in[k]=rack_sample(f,p->voice[i].node,in[k],(TsStereoFrame){0});
            out=fmaxf(out,fmaxf(fabsf(in[k].l),fabsf(in[k].r)));
        }
        if(started)ts_profile_effect_end(slot,&p->voice[i].node->profile,started,0);
        rack_meter(&p->voice[i],peak,out,frames);
    }
    /* A feed from an original row can only target an extension input. */
    rack_emit(p,p->first[row],in,NULL,frames);
}
void ts_rack_flush(TsMatrixEffects *f,int row,TsSourceRouteMix *sums,unsigned frames)
{
    TsRackProgram *p=f->rack;if(!p || !p->pending)return;
    if(row>=0) {
        uint64_t bit=UINT64_C(1)<<row;
        if(!(p->waiting&bit))return;
        p->done|=bit;
    }
    TsStereoFrame out[TS_MATRIX_DELAY];
    for(int at=0;at<p->graph->count;++at) {
        int i=p->graph->order[at];RackVoice *v=&p->voice[i];
        if(v->ran || (p->graph->card[i].needs&~p->done))continue;
        v->ran=1;--p->pending;
        int slot=TS_MATRIX_EFFECT_CAPACITY+i;
        uint64_t started=ts_profile_effect_begin(slot);
        float input=0,output=0;
        for(unsigned k=0;k<frames;++k){
            TsStereoFrame in=ts_stereo_frame_sanitize_inline(v->input[k]);
            out[k]=rack_sample(f,v->node,in,ts_stereo_frame_sanitize_inline(v->key[k]));
            out[k]=ts_timeline_output(sums[k].timeline,0,p->graph->card[i].fx->id,out[k]);
            input=fmaxf(input,fmaxf(fabsf(in.l),fabsf(in.r)));
            output=fmaxf(output,fmaxf(fabsf(out[k].l),fabsf(out[k].r)));
        }
        if(started)ts_profile_effect_end(slot,&v->node->profile,started,0);
        rack_meter(v,input,output,frames);
        rack_emit(p,v->first,out,sums,frames);
    }
}
