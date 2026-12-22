/* Runs independently of audio graph order. Native processors already slew
   their parameters at audio rate; this layer only publishes control targets. */
static double modulation_phase(const TsMatrixModulation *m,unsigned lane)
{
    double p=m->state.phase[lane]+((m->running&(1u<<lane))?m->step[lane]*m->elapsed:0);
    return m->authored.modulation.lane[lane].mode==TS_MOD_LOOP?p-floor(p):fmin(1,p);
}
static TsMatrixEffectNode *mod_node(const TsMatrixEffects *f,int slot)
{
    return slot<TS_MATRIX_EFFECT_CAPACITY?f->current[slot]:f->rack->voice[slot-TS_MATRIX_EFFECT_CAPACITY].node;
}
static int mod_slot(const TsMatrixEffects *f,int order)
{return f->rack?f->rack->mod_order[order]:f->mod_order[order];}
static int mod_suspended(const TsMatrixEffects *f,int i)
{return i<TS_MATRIX_EFFECT_CAPACITY && (f->suspended&(1u<<i));}
/* Read the previous control quantum before clearing ownership. A signal
   never depends on which card is painted or scheduled first. A loop has
   one explicit tick of latency and all public values stay normalized. */
static float modulation_read(const TsMatrixEffects *f,const TsModLane *l,int limit)
{
    if(!l->read_id)return -1;
    TsModMap m={.target=l->read_id,.child=l->read_child,.type=l->read_type,.field=l->read_field,
                .patch=l->read_patch,.initial=l->read_initial/32768.f};
    for(int j=0;j<limit;j++){
        TsMatrixEffectNode *n=mod_node(f,j);
        if(!n || n->id!=m.target || !n->mod || !n->target || mod_suspended(f,j))continue;
        const TsMatrixEffectControls *a=&n->mod->authored;
        if(!a->enabled || !ts_mod_matches(a,&m))return -1;
        if(m.child){
            int enabled=0;
            for(int k=0;k<a->board.count;k++)if(a->board.slot[k].id==m.child)enabled=a->board.slot[k].enabled;
            if(!enabled)return -1;
        }
        const TsMatrixEffectControls *v=&n->mod->modulated;
        if(!n->mod->owned || !ts_mod_matches(v,&m))v=a;
        return fmaxf(0,fminf(1,ts_mod_parameter_normalized(v,&m)));
    }
    return -1;
}
void ts_matrix_modulation_begin(TsMatrixEffects *f)
{
    if(!f || f->mod_remaining || (!f->mod_count && !f->mod_targets))return;
    int limit=TS_MATRIX_EFFECT_CAPACITY+(f->rack?f->rack->graph->count:0);
    f->mod_targets=0;
    for(unsigned k=0;k<f->mod_count;k++){
        TsMatrixEffectNode *n=mod_node(f,mod_slot(f,k));
        if(!n || !n->mod || !n->mod->authored.enabled)continue;
        const TsModControls *c=&n->mod->authored.modulation;
        for(unsigned i=0;i<c->count;i++)
            if(c->lane[i].driver==TS_DRIVER_KNOB)n->mod->tap[i]=modulation_read(f,c->lane+i,limit);
    }
    for(int i=0;i<limit;++i){
        TsMatrixEffectNode *n=mod_node(f,i);if(!n || !n->mod)continue;
        TsMatrixModulation *m=n->mod;
        m->previous=m->owned;m->owned=0;
        if(m->previous)m->modulated=m->authored;
        m->active=n->type!=TS_MATRIX_FX_MODULATOR && !mod_suspended(f,i) && n->target;
    }
    for(unsigned k=f->mod_count;k-->0;){
        int i=mod_slot(f,k);TsMatrixEffectNode *source=mod_node(f,i);
        if(!source || !source->mod->authored.enabled)continue;
        const TsModControls *c=&source->mod->authored.modulation;
        for(unsigned m=0;m<c->map_count;++m)if(c->map[m].enabled && c->lane[c->map[m].lane].enabled)
            for(int j=0;j<limit;++j){
                TsMatrixEffectNode *dest=mod_node(f,j);
                if(dest && dest->mod && dest->mod->active && dest->id==c->map[m].target &&
                   ts_mod_matches(&dest->mod->authored,c->map+m))source->mod->active=1;
            }
    }
    for(unsigned order=0;order<f->mod_count;++order){
        int i=mod_slot(f,order);TsMatrixEffectNode *source=mod_node(f,i);if(!source)continue;
        const TsModControls *c=&source->mod->authored.modulation;
        /* Integer elapsed frames make scalar and arbitrary block partitioning
           reach exactly the same phase at every control tick. */
        for(unsigned lane=0;lane<c->count;++lane)source->mod->state.phase[lane]=modulation_phase(source->mod,lane);
        source->mod->elapsed=0;
        source->mod->running=0;
        int retrigger=source->mod->state.retrigger!=c->retrigger;
        if(retrigger) {
            memset(source->mod->step_index,0,sizeof(source->mod->step_index));
            memset(source->mod->state.phase,0,sizeof(source->mod->state.phase));source->mod->state.retrigger=c->retrigger;
        }
        TsMatrixModulation *mod=source->mod;
        unsigned restart[]={0,mod->key_edge,mod->hit!=f->hit_serial,
                            mod->cue!=f->cue_serial,mod->home!=f->transport_serial};
        for(unsigned lane=0;lane<c->count;lane++){
            const TsModLane *l=&c->lane[lane];
            unsigned delta=l->driver==TS_DRIVER_HITS?f->hit_serial-mod->hit:
                           l->driver==TS_DRIVER_CUES?f->cue_serial-mod->cue:0;
            if(l->driver==TS_DRIVER_HITS || l->driver==TS_DRIVER_CUES){
                if(retrigger || restart[TS_RESTART_HOME] || mod->state.take[lane]!=c->take[lane])mod->step_index[lane]=0;
                else mod->step_index[lane]=(mod->step_index[lane]+delta%l->count)%l->count;
            }
        }
        mod->key_edge=0;mod->hit=f->hit_serial;mod->cue=f->cue_serial;mod->home=f->transport_serial;
        if(mod->authored.enabled)for(unsigned lane=0;lane<c->count;lane++)
            if(restart[c->lane[lane].restart] || mod->state.take[lane]!=c->take[lane]){
                mod->state.phase[lane]=0;mod->state.take[lane]=c->take[lane];
            }
        if(source->bands && source->bands->active)bands_tick(source->bands,mod_suspended(f,i));
        if(!source->mod->authored.enabled || !source->mod->active)continue;
        float values[TS_MOD_LANES];unsigned evaluated=0;
        for(unsigned m=0;m<c->map_count;++m) {
            const TsModMap *map=&c->map[m];
            if(!map->enabled || !c->lane[map->lane].enabled)continue;
            for(int j=0;j<limit;++j) {
                TsMatrixEffectNode *dest=mod_node(f,j);
                if(!dest || !dest->mod || dest->id!=map->target || !dest->mod->active || !dest->mod->authored.enabled ||
                   !ts_mod_matches(&dest->mod->authored,map))continue;
                if(map->child) {
                    int enabled=0;
                    for(int k=0;k<dest->mod->authored.board.count;++k)if(dest->mod->authored.board.slot[k].id==map->child)
                        enabled=dest->mod->authored.board.slot[k].enabled;
                    if(!enabled)continue;
                }
                if(!(evaluated&(1u<<map->lane))) {
                    unsigned lane=map->lane;
                    const TsModLane *l=c->lane+lane;
                    if(l->driver==TS_DRIVER_FADER)values[lane]=l->manual;
                    else if(l->driver==TS_DRIVER_KNOB){
                        if(mod->tap[lane]<0)continue;
                        values[lane]=mod->tap[lane];
                    }else if(l->driver==TS_DRIVER_HITS || l->driver==TS_DRIVER_CUES)
                        values[lane]=l->point[mod->step_index[lane]].y;
                    else if(l->driver>=TS_DRIVER_LIGHT){
                        if(!f->photo_valid)continue;
                        float light=ts_mod_image(l,f->photo_row,mod->light+lane);
                        if(l->driver==TS_DRIVER_CHANGE){
                            mod->change[lane]=fmaxf(light,.94f*mod->change[lane]);
                            light=mod->change[lane];
                        }
                        values[lane]=light;
                    }else if(l->band && source->bands){
                        values[lane]=source->bands->value[lane];
                        if(values[lane]<=0)continue; /* Silence releases live targets to their authored values. */
                    }
                    else values[lane]=ts_mod_value(l,mod->state.phase[lane]);
                    evaluated|=1u<<lane;
                }
                if(!dest->mod->previous && !dest->mod->owned)dest->mod->modulated=dest->mod->authored;
                float value=map->low+(map->high-map->low)*values[map->lane];
                float base=ts_mod_parameter_normalized(&dest->mod->authored,map);
                const TsMatrixEffectControls *control=source->mod->owned?&source->mod->modulated:&source->mod->authored;
                float env=mod_suspended(f,i)?0:source->mod->envelope;
                float influence=control->mix*(1-control->modulation.audio_amount+control->modulation.audio_amount*env);
                value=base+(value-base)*influence;
                if(ts_mod_apply(&dest->mod->modulated,map,value)){f->mod_targets=1;dest->mod->owned=1;source->mod->running|=1u<<map->lane;}
                break;
            }
        }
        double quarter=isfinite(f->mod_quarter) && f->mod_quarter>0?f->mod_quarter:.5;
        for(unsigned lane=0;lane<c->count;++lane) {
            const TsModLane *l=mod->owned?&mod->modulated.modulation.lane[lane]:&c->lane[lane];
            source->mod->step[lane]=1/((l->timing==TS_MOD_TEMPO?l->beats*quarter:l->seconds)*f->rate);
        }
    }
    for(int i=0;i<limit;++i){
        TsMatrixEffectNode *n=mod_node(f,i);
        if(!n || !n->mod || (!n->mod->previous && !n->mod->owned))continue;
        const TsMatrixEffectControls *c=&n->mod->modulated;
        if(n->board) {
            ts_pedalboard_modulate(n->board,&c->board);
            n->mix_target=c->mix;n->gain_target=powf(10,c->gain_db*.05f);
        } else node_set(n,c,0);
    }
    f->mod_remaining=f->mod_count?(f->rate/150?f->rate/150:1):0;
}
void ts_matrix_modulation_end(TsMatrixEffects *f,unsigned frames)
{
    if(!f || !f->mod_count)return;
    for(unsigned i=0;i<f->mod_count;++i){
        TsMatrixEffectNode *n=mod_node(f,mod_slot(f,i));if(!n)continue;
        n->mod->elapsed+=frames;
    }
    f->mod_remaining=frames>=f->mod_remaining?0:f->mod_remaining-frames;
}
double ts_matrix_modulation_phase(const TsMatrixEffects *f,uint32_t id,unsigned lane)
{
    if(!f || lane>=TS_MOD_LANES)return 0;
    for(unsigned i=0;i<f->mod_count;++i){TsMatrixEffectNode *n=mod_node(f,mod_slot(f,i));if(n && n->id==id)return modulation_phase(n->mod,lane);}
    return 0;
}

int ts_matrix_band_history(const TsMatrixEffects *f,uint32_t id,TsBandHistory *out)
{
    if(!f || !out || !id)return 0;
    for(unsigned i=0;i<f->mod_count;i++){
        TsMatrixEffectNode *n=mod_node(f,mod_slot(f,i));
        if(n && n->id==id && n->bands && n->bands->active){
            *out=n->bands->history;
            return 1;
        }
    }
    return 0;
}
