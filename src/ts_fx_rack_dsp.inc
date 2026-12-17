/* One staged render plan per patch. A retained card transfers its engine
   during commit, so changing a cable cannot reset a delay or filter. */
typedef struct {
    TsMatrixEffectNode *node;
    int prior,next_insert,first,ran;
    TsStereoFrame input[TS_MATRIX_DELAY],key[TS_MATRIX_DELAY];
} RackVoice;
typedef struct {int next,target,port,key;float gain;} RackSend;
typedef struct TsRackProgram {
    struct TsRackProgram *next;
    const TsFxRack *graph;
    RackVoice *voice;
    RackSend *send;
    int first[TS_MATRIX_ROWS],insert[TS_MATRIX_ROWS];
    uint64_t done,waiting;
    int pending;
} TsRackProgram;

static void rack_program_free(TsRackProgram *p)
{
    while(p) {
        TsRackProgram *next=p->next;
        if(p->voice)for(int i=0;i<p->graph->count;++i)node_free(p->voice[i].node);
        free(p->voice);free(p->send);free(p);p=next;
    }
}
static int rack_stage(TsRackProgram **prepared,const TsRackProgram *old,
                      const TsFxRack *g,unsigned rate)
{
    if(!g)return 1;
    TsRackProgram *p=calloc(1,sizeof(*p));if(!p)return 0;
    p->graph=g;
    p->voice=calloc((size_t)g->count,sizeof(*p->voice));
    if(g->links)p->send=calloc((size_t)g->links,sizeof(*p->send));
    if(!p->voice || (g->links && !p->send))goto fail;
    for(int i=0;i<TS_MATRIX_ROWS;++i)p->first[i]=p->insert[i]=-1;
    for(int i=g->count-1;i>=0;--i) {
        const TsRackCard *r=&g->card[i];
        const TsMatrixEffectControls *v=r->fx;
        RackVoice *voice=&p->voice[i];voice->first=voice->prior=-1;
        if(r->insert>=0) {
            voice->next_insert=p->insert[r->insert];p->insert[r->insert]=i;
        }
        int j=old?ts_rack_find(old->graph,ts_rack_port(v->id)):-1;
        const TsMatrixEffectNode *n=j>=0?old->voice[j].node:NULL;
        /* Compare immutable controls, never callback-owned DSP memory. */
        if(n && n->rate==rate && n->type==v->type &&
           (v->type!=TS_MATRIX_FX_SUNVOX || (n->sunvox_patch==v->sunvox.patch &&
            n->sunvox_quantum==ts_sunvox_quantum(&v->sunvox))) &&
           (v->type!=TS_MATRIX_FX_META || ts_meta_topology_matches(n->meta,&v->meta)) &&
           (v->type!=TS_MATRIX_FX_PEDALBOARD || ts_pedalboard_topology_matches(n->board,&v->board))) {
            voice->prior=j;
        } else if(!(voice->node=node_new(v,rate,0)))goto fail;
    }
    for(int j=g->links-1;j>=0;--j) {
        TsRackCable e=g->cable[j];
        int src=ts_rack_find(g,e.from),dst=ts_rack_find(g,e.to);
        int *first=src<0?&p->first[(int)e.from]:&p->voice[src].first;
        p->send[j]=(RackSend){*first,dst,dst<0?(int)e.to:-1,e.key,.001f*e.gain};
        *first=j;
    }
    *prepared=p;return 1;
fail:
    rack_program_free(p);return 0;
}
static void rack_commit(TsMatrixEffects *f,TsMatrixEffectPlan *plan)
{
    TsRackProgram *p=plan->rack,*old=f->rack;
    if(p)for(int i=0;i<p->graph->count;++i) {
        RackVoice *v=&p->voice[i];
        if(v->prior>=0) {
            RackVoice *prev=&old->voice[v->prior];
            v->node=prev->node;prev->node=NULL;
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
    if(!f->eq_spectrum_child && n->type==TS_MATRIX_FX_EQ && node_spectrum(f,n))
        ts_eq_spectrum_push(f->eq_spectrum,out,f->rate);
    return out;
}
static int rack_feeds_output(const TsRackProgram *p,int slot)
{
    int row=TS_MATRIX_EFFECT_BASE+slot;
    return p && (p->first[row]>=0 || p->insert[row]>=0);
}
void ts_rack_start(TsMatrixEffects *f,unsigned frames)
{
    TsRackProgram *p=f->rack;if(!p)return;
    p->done=p->waiting=0;p->pending=0;
    for(int i=0;i<p->graph->count;++i) {
        const TsRackCard *c=&p->graph->card[i];RackVoice *v=&p->voice[i];
        v->ran=c->insert>=0 || v->first<0;
        if(c->fx->type==TS_MATRIX_FX_RECALL)v->ran=0;
        if(!v->ran){++p->pending;p->waiting|=c->needs;}
        memset(v->input,0,frames*sizeof(TsStereoFrame));
        memset(v->key,0,frames*sizeof(TsStereoFrame));
    }
}
static void rack_emit(TsRackProgram *p,int head,const TsStereoFrame *in,
                      TsSourceRouteMix *sums,unsigned frames)
{
    for(int j=head;j>=0;j=p->send[j].next) {
        RackSend e=p->send[j];
        if(e.target>=0) {
            RackVoice *v=&p->voice[e.target];TsStereoFrame *out=e.key?v->key:v->input;
            for(unsigned k=0;k<frames;++k){out[k].l+=in[k].l*e.gain;out[k].r+=in[k].r*e.gain;}
        } else {
            for(unsigned k=0;k<frames;++k) {
                TsStereoFrame *out=&sums[k].graph[e.port];
                out->l+=in[k].l*e.gain;out->r+=in[k].r*e.gain;
                ts_source_route_graph_mark(&sums[k],(unsigned)e.port);
            }
        }
    }
}
void ts_rack_row(TsMatrixEffects *f,int row,TsStereoFrame *in,unsigned frames)
{
    TsRackProgram *p=f->rack;if(!p)return;
    for(int i=p->insert[row];i>=0;i=p->voice[i].next_insert)
        for(unsigned k=0;k<frames;++k)
            in[k]=rack_sample(f,p->voice[i].node,in[k],(TsStereoFrame){0});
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
        for(unsigned k=0;k<frames;++k)
            out[k]=rack_sample(f,v->node,ts_stereo_frame_sanitize_inline(v->input[k]),
                ts_stereo_frame_sanitize_inline(v->key[k]));
        rack_emit(p,v->first,out,sums,frames);
    }
}
