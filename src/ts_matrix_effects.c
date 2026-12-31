#include "tapesister/matrix_effects.h"
#include "tapesister/profile.h"
#include "tapesister/fx_rack.h"
#include "tapesister/matrix_modulation.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "ts_spectral_filter.inc"
#include "ts_attraction.inc"
#include "ts_negative_space.inc"

#include "ts_band_follower.inc"
#include "tapesister/sister_machine.h"
#include "ts_ppooll.inc"
#include "ts_canvas_voices.inc"
typedef struct TsMatrixModulation {
    TsMatrixEffectControls authored,modulated;
    float light[TS_MOD_LANES],change[TS_MOD_LANES];
    float tap[TS_MOD_LANES];
    unsigned step_index[TS_MOD_LANES];
    uint32_t hit,cue,home;
    unsigned key_trigger,key_high,key_edge;
    TsModState state; double step[TS_MOD_LANES];
    unsigned running,owned,elapsed,active,previous;float envelope,attack,release;
} TsMatrixModulation;
struct TsMatrixEffectNode {
    TsProfileEffectIdentity profile;
    uint32_t id;int type;unsigned rate;
    SpFilter *photo;
    Attraction *attraction;
    NegativeSpace *negative;
    TsOrbit *orbit;
    TsCwRender game;
    TsSisterSingleFx *pedal;
    TsPedalboard *board;
    TsSunVoxEngine *sunvox;uint64_t sunvox_patch;unsigned sunvox_quantum;
    TsMetaEngine *meta;float gain,gain_target,smooth;
    TsCompressor compressor;
    float recall_peak;uint32_t recall_hits;
    float recall_fast,recall_slow,recall_attack,recall_release;
    unsigned recall_cooldown;int recall_latched;
    float transition,mix_target;
    float gate,target,start,mix;unsigned remaining,total;
    TsStereoFrame *trace;
    uint32_t trace_serial,trace_left;
    CanvasVoice *voice;
    BandFollower *bands;
    TsMatrixModulation *mod;
};
/* Engine construction happens on control/offline threads, never in process.
   IDs survive project saves; this process-local generation must not. */
static atomic_uint_least64_t profile_generation;
static TsSisterFxType pedal_type(int type)
{return type==TS_MATRIX_FX_FERRITE?TS_SISTER_FX_FERRITE:type==TS_MATRIX_FX_EQ?TS_SISTER_FX_EQ:type==TS_MATRIX_FX_AUTOPAN?TS_SISTER_FX_AUTOPAN:type==TS_MATRIX_FX_FILTER?TS_SISTER_FX_FILTER:type==TS_MATRIX_FX_DISPERSION?TS_SISTER_FX_DISPERSION:type==TS_MATRIX_FX_RESONATOR?TS_SISTER_FX_RESONATOR:(TsSisterFxType)type;}
const char *ts_matrix_effect_name(int type)
{
    if(type==TS_MATRIX_FX_ORBIT)return "ORBIT REVERB";
    if(type==TS_MATRIX_FX_TESSA_SEND)return "TESSA SEND";
    if(ts_act_default_id(type))return ts_act(ts_act_default_id(type))->name;
    if(ts_matrix_voice(type)){
        static const char *const names[]={"PARTIAL CHOIR","CHORD GRAIN","WAVESETS","TILE SCAN","BEAST","BEAUTY",
            "RING MOD","PLUCKED STRING","SHUTTLE","SPECTRAL MORPH","LIVING BUFFER","BUFFER HEAD","kafka2","flop","chorus@","overdrive@",
            "chebyshev@","lpg@","brown","noize@","abl.crackle@","distort@","prdelay@","svf2@","limi"};
        return names[type-TS_MATRIX_FX_PARTIALS];
    }
    return type==TS_MATRIX_FX_NEGATIVE_SPACE?"NEGATIVE SPACE":type==TS_MATRIX_FX_ATTRACTION?"ATTRACTION":type==TS_MATRIX_FX_COUNTERWEIGHT?"COUNTERWEIGHT":type==TS_MATRIX_FX_SPECTRAL?"SPECTRAL RETURN":type==TS_MATRIX_FX_RECALL?"HOSTILE RECALL SEND":type==TS_MATRIX_FX_MODULATOR?"MODULATOR":type==TS_MATRIX_FX_PEDALBOARD?"PEDALBOARD":type==TS_MATRIX_FX_SUNVOX?"SUNVOX FX":type==TS_MATRIX_FX_META?"META FX":type==TS_MATRIX_FX_COMPRESSOR?"COMPRESSOR":ts_sister_fx_type_name(pedal_type(type));}
const char *ts_matrix_effect_short_name(int type)
{
    static const char *names[]={"EMPTY","REV","DLY","DIST","GRAIN","TRANS","COMP","FILTER","DISP","RESON","META","SUNVOX","BOARD","MOD","PAN","EQ","HR SEND","FERRITE","SPECTRAL","WEIGHT","ATTRACT","NEG SPACE","CHOIR","CHORD","WAVES","SCAN","BEAST","BEAUTY","RING","STRING","SHUTTLE","MORPH","BUFFER","HEAD","KAFKA","FLOP","CHORUS","DRIVE","CHEBY","LPG","BROWN","NOIZE","CRACKLE","DISTORT","PRDELAY","SVF","LIMI"};
    if(type==TS_MATRIX_FX_ORBIT)return "ORBIT";
    if(type==TS_MATRIX_FX_TESSA_SEND)return "TESSA SEND";
    if(ts_act_default_id(type))return ts_matrix_effect_name(type);
    return type>=0 && type<TS_MATRIX_FX_TYPES?names[type]:"FX";
}
void ts_matrix_effect_default(TsMatrixEffectControls *c,int type,uint32_t id)
{
    memset(c,0,sizeof(*c));c->id=id;c->type=type;c->enabled=1;c->a=c->b=c->c=.5f;c->mix=1;
    c->transition=ts_sister_fx_transition_normalized(12);
    if(ts_matrix_voice(type)){c->a=.33f;c->b=.5f;c->c=.5f;c->mix=.8f;}
    if(type==TS_MATRIX_FX_PARTIALS || type==TS_MATRIX_FX_CHORD_GRAIN)c->tuning=ts_voice_tuning_default(type);
    if(ts_act_default_id(type))ts_act_setup(c,ts_act_default_id(type));
    else if(type>=TS_MATRIX_FX_KAFKA && ts_matrix_voice(type))act_defaults(c);
    if(type==TS_MATRIX_FX_BUFFER){c->a=.5f;c->b=0;c->c=.25f;c->mix=1;}
    if(type==TS_MATRIX_FX_HEAD){c->a=0;c->b=.75f;c->c=.31f;c->mix=1;}
    if(type==TS_MATRIX_FX_SHUTTLE){c->a=.72f;c->b=.37f;c->c=.5f;}
    if(type==TS_MATRIX_FX_RING){c->a=.4f;c->b=1;c->c=.25f;}
    if(type==TS_MATRIX_FX_MORPH){c->a=.5f;c->b=.2f;c->c=.33f;}
    if(type==TS_MATRIX_FX_TILE_SCAN){c->a=0;c->c=1;c->mix=1;}
    if(type==TS_MATRIX_FX_ORBIT)ts_orbit_load(&c->orbit,&c->mix,71);
    if(type==TS_MATRIX_FX_NEGATIVE_SPACE){c->a=1;c->b=.3f;c->c=0;c->negative=ts_negative_default();}
    if(type==TS_MATRIX_FX_ATTRACTION){c->a=1;c->b=.2f;c->c=0;c->attraction=ts_attraction_default();}
    if(type==TS_MATRIX_FX_COUNTERWEIGHT)ts_cw_patch_default(&c->counterweight);
    if(type==TS_MATRIX_FX_SPECTRAL){c->a=1;c->b=.23f;c->c=0;}
    if(type==TS_SISTER_FX_REVERB){c->a=.58f;c->b=.42f;}
    if(type==TS_SISTER_FX_DELAY){c->a=.38f;c->b=.32f;}
    if(type==TS_SISTER_FX_DISTORTION){c->a=.25f;c->b=.55f;}
    if(type==TS_SISTER_FX_GRAIN){c->a=.46f;c->b=.42f;}
    if(type==TS_MATRIX_FX_SUNVOX)ts_sunvox_default(&c->sunvox);
    if(type==TS_MATRIX_FX_META)ts_meta_preset(&c->meta,0);
    if(type==TS_MATRIX_FX_PEDALBOARD)ts_pedalboard_default(&c->board);
    if(type==TS_MATRIX_FX_MODULATOR) {
        c->a=.25f;c->b=.4f;c->c=0;ts_mod_default(&c->modulation);
        for(unsigned i=0;i<c->modulation.count;++i)c->modulation.lane[i].seed^=id*UINT32_C(0x85ebca6b);
    }
    if(type==TS_MATRIX_FX_FERRITE)ts_ferrite_default(&c->ferrite);
    if(type==TS_MATRIX_FX_EQ){ts_master_eq_default(&c->eq);c->eq.enabled=1;}
    if(type==TS_MATRIX_FX_AUTOPAN){c->a=ts_autopan_default_rate();c->b=1;c->c=.5f;ts_autopan_settings_default(&c->autopan);}
    if(type==TS_MATRIX_FX_RESONATOR)c->a=.25f;
    ts_character_filter_default(&c->filter);
    ts_compressor_default(&c->compressor);c->compressor.enabled=1;
}
int ts_matrix_effect_valid(const TsMatrixEffectControls *c)
{
    if(!c->id)return c->type==0;
    if(c->hit_exciter>1)return 0;
    for(int j=0;j<4;j++)if(c->line_time[j] && (c->line_time[j]<50 || c->line_time[j]>124))return 0;
    if(c->type==TS_MATRIX_FX_PARTIALS || c->type==TS_MATRIX_FX_CHORD_GRAIN){
        const TsVoiceTuning *t=&c->tuning;
        if(t->custom>1)return 0;
        for(int i=0;i<8;i++)if(t->weight[i]>100 || t->pitch[i]<-24 || t->pitch[i]>36 ||
            t->pan[i]<-100 || t->pan[i]>100 || t->fade[i]>100)return 0;
        for(int i=0;i<4;i++)if(!isfinite(t->pair[i]) || t->pair[i]<0 || t->pair[i]>1)return 0;
    }
    if(ts_act_default_id(c->type) && !c->act)return 0;
    if(c->act==83 && !memchr(c->note,0,sizeof c->note))return 0;
    if(c->act && (!ts_act(c->act) || ts_act(c->act)->type!=c->type))return 0;
    for(int i=0;i<ts_act_fields(c->type);i++)if(c->knob[i]>ts_act_steps(c->type,i))return 0;
    return c->type>0 && c->type<TS_MATRIX_FX_TYPES && (c->enabled==0 || c->enabled==1) &&
        isfinite(c->a) && c->a>=0 && c->a<=1 && isfinite(c->b) && c->b>=0 && c->b<=1 &&
        isfinite(c->c) && c->c>=0 && c->c<=1 && isfinite(c->mix) && c->mix>=0 && c->mix<=1 &&
        isfinite(c->gain_db) && c->gain_db>=-12 && c->gain_db<=12 &&
        isfinite(c->transition) && c->transition>=0 && c->transition<=1 && ts_compressor_valid(&c->compressor) &&
        ts_transient_states_valid(c->transient_power,&c->transient_states) &&
        (c->type!=TS_MATRIX_FX_ORBIT || ts_orbit_valid(&c->orbit)) &&
        (c->type!=TS_MATRIX_FX_NEGATIVE_SPACE || ts_negative_valid(&c->negative)) &&
        (c->type!=TS_MATRIX_FX_ATTRACTION || ts_attraction_valid(&c->attraction)) &&
        (c->type!=TS_MATRIX_FX_COUNTERWEIGHT || ts_cw_patch_valid(&c->counterweight)) &&
        (c->type!=TS_MATRIX_FX_FERRITE || ts_ferrite_valid(&c->ferrite)) &&
        (c->type!=TS_MATRIX_FX_EQ || ts_eq_curve_valid(&c->eq)) &&
        (c->type!=TS_MATRIX_FX_AUTOPAN || ts_autopan_settings_valid(&c->autopan)) &&
        (c->type!=TS_MATRIX_FX_FILTER || ts_character_filter_valid(&c->filter)) &&
        (c->type!=TS_MATRIX_FX_META || ts_meta_valid(&c->meta)) &&
        (c->type!=TS_MATRIX_FX_PEDALBOARD || ts_pedalboard_valid(&c->board)) &&
        (c->type!=TS_MATRIX_FX_MODULATOR || ts_mod_valid(&c->modulation)) &&
        (c->type!=TS_MATRIX_FX_SUNVOX || ts_sunvox_valid(&c->sunvox));
}
static void node_free(TsMatrixEffectNode *n)
{if(n){ts_sister_single_fx_free(n->pedal);ts_pedalboard_free(n->board);ts_meta_free(n->meta);ts_sunvox_free(n->sunvox);free(n->photo);free(n->attraction);ts_orbit_free(n->orbit);free(n->negative);voice_free(n->voice);free(n->bands);free(n->mod);free(n->trace);free(n);}}
static void node_set(TsMatrixEffectNode *n,const TsMatrixEffectControls *c,int cold)
{
    if(!n)return;
    unsigned frames=(unsigned)fmaxf(1,ts_sister_fx_transition_ms(c->transition)*.001f*n->rate);
    if(cold){n->gain=n->gain_target=powf(10,c->gain_db*.05f);n->gate=n->target=(float)c->enabled;n->remaining=0;n->mix=c->mix;}
    else if(n->target!=(float)c->enabled || (n->remaining && n->transition!=c->transition)) {
        n->target=(float)c->enabled;n->remaining=n->total=frames;n->start=n->gate;
    }
    n->transition=c->transition;n->mix_target=c->mix;
    if(n->orbit){
        ts_orbit_set(n->orbit,&c->orbit);
        n->mix_target+=(c->orbit.b[0]-c->mix)*c->orbit.morph;
        if(cold)n->mix=n->mix_target;
        n->gain_target=powf(10,c->gain_db*.05f);return;
    }
    if(n->voice){voice_set(n->voice,c,cold);n->gain_target=powf(10,c->gain_db*.05f);return;}
    if(n->type==TS_MATRIX_FX_COUNTERWEIGHT || n->type==TS_MATRIX_FX_TESSA_SEND){n->gain_target=powf(10,c->gain_db*.05f);return;}
    if(n->negative){negative_set(n->negative,c);n->gain_target=powf(10,c->gain_db*.05f);return;}
    if(n->attraction){attraction_set(n->attraction,c);n->gain_target=powf(10,c->gain_db*.05f);return;}
    if(n->photo){
        n->gain_target=powf(10,c->gain_db*.05f);
        n->photo->depth=c->a;n->photo->mask=c->c>=.5f;
        n->photo->slew=1-expf(-1.f/(n->rate*(.008f+.492f*c->b*c->b)));
        return;
    }
    if(n->type==TS_MATRIX_FX_RECALL){
        n->recall_attack=1-expf(-1.f/(n->rate*.004f));
        n->recall_release=1-expf(-1.f/(n->rate*.100f));
        if(!c->enabled){n->recall_peak=0;n->recall_hits=0;n->recall_fast=n->recall_slow=0;n->recall_cooldown=0;n->recall_latched=0;}
        return;
    }
    if(n->type==TS_MATRIX_FX_MODULATOR){
        if(n->mod){
            n->mod->key_trigger=0;
            for(unsigned i=0;i<c->modulation.count;i++)
                n->mod->key_trigger|=c->modulation.lane[i].restart==TS_RESTART_KEY;
            if(!n->mod->key_trigger || !c->enabled)n->mod->key_edge=n->mod->key_high=0;
        }
        if(n->bands)bands_configure(n->bands,c,n->rate);
        if(n->mod){n->mod->attack=1-expf(-1.f/(n->rate*.001f*powf(1000,c->a)));n->mod->release=1-expf(-1.f/(n->rate*.01f*powf(1000,c->b)));}return;}
    if(n->sunvox){ts_sunvox_set(n->sunvox,&c->sunvox);n->gain_target=powf(10,c->gain_db*.05f);}
    else if(n->board){ts_pedalboard_set(n->board,&c->board);n->gain_target=powf(10,c->gain_db*.05f);}
    else if(n->type==TS_MATRIX_FX_META){ts_meta_set(n->meta,&c->meta);n->gain_target=powf(10,c->gain_db*.05f);}
    else if(n->type==TS_MATRIX_FX_COMPRESSOR) {
        TsCompressorControls comp=c->compressor;comp.enabled=1;ts_compressor_set(&n->compressor,&comp);
        if(cold) {
            TsCompressor *k=&n->compressor;k->wet=1;k->external=comp.external;
            k->threshold=comp.threshold_db;k->slope=1-1/comp.ratio;
            k->attack=k->target_attack;k->release=k->target_release;k->output=k->target_output;
        }
    } else {
        TsSisterFxSlotControls slot={pedal_type(c->type),1,TS_SISTER_FX_PLACE_POST,c->gain_db,c->a,c->b,c->c,c->mix,0};
        slot.ferrite=c->ferrite;slot.eq=c->eq;slot.autopan=c->autopan;slot.filter=c->filter;slot.transient_power=c->transient_power;slot.transient_states=c->transient_states;
        ts_sister_single_fx_set(n->pedal,&slot);
    }
}
static int modulation_needed(const TsMatrixControls *c,int slot)
{
    const TsMatrixEffectControls *v=ts_matrix_effect_at(c,slot);
    if(!v || !v->id)return 0;
    if(v->type==TS_MATRIX_FX_MODULATOR)return 1;
    for(int i=0;i<ts_fx_limit(c);++i){
        const TsMatrixEffectControls *src=ts_matrix_effect_at(c,i);
        if(!src->id || src->type!=TS_MATRIX_FX_MODULATOR)continue;
        for(unsigned k=0;k<src->modulation.count;k++)if(src->modulation.lane[k].driver==TS_DRIVER_KNOB &&
            src->modulation.lane[k].read_id==v->id)return 1;
        for(unsigned m=0;m<src->modulation.map_count;++m)if(src->modulation.map[m].target==v->id)return 1;
    }
    return 0;
}
static TsMatrixEffectNode *node_new(const TsMatrixEffectControls *c,unsigned rate,int modulation)
{
    TsMatrixEffectNode *n=calloc(1,sizeof(*n));if(!n)return NULL;
    n->id=c->id;n->type=c->type;n->rate=rate;n->smooth=1-expf(-1.f/(rate*.02f));
    if(c->type==TS_MATRIX_FX_SUNVOX){
        n->sunvox_patch=c->sunvox.patch;n->sunvox_quantum=ts_sunvox_quantum(&c->sunvox);
        if(!(n->sunvox=ts_sunvox_new(&c->sunvox,rate))){free(n);return NULL;}
    }
    else if(c->type==TS_MATRIX_FX_PEDALBOARD){if(!(n->board=ts_pedalboard_new(&c->board,rate,c->id))){free(n);return NULL;}}
    else if(c->type==TS_MATRIX_FX_META){if(!(n->meta=ts_meta_new(&c->meta,rate,c->id))){free(n);return NULL;}}
    else if(c->type==TS_MATRIX_FX_COMPRESSOR){ts_compressor_init(&n->compressor);ts_compressor_prepare(&n->compressor,rate);}
    else if(ts_matrix_voice(c->type)){
        n->voice=voice_new(c->type,rate,c->id);
        if(!n->voice){free(n);return NULL;}
    }
    else if(c->type==TS_MATRIX_FX_ORBIT){
        n->orbit=ts_orbit_new(rate);
        if(!n->orbit){free(n);return NULL;}
    }
    else if(c->type==TS_MATRIX_FX_NEGATIVE_SPACE){
        n->negative=negative_new(rate,c->id);
        if(!n->negative){free(n);return NULL;}
    }
    else if(c->type==TS_MATRIX_FX_ATTRACTION){
        n->attraction=attraction_new(rate);
        if(!n->attraction){free(n);return NULL;}
    }
    else if(c->type==TS_MATRIX_FX_SPECTRAL){
        n->photo=sp_filter_new(rate);
        if(!n->photo){free(n);return NULL;}
    }
    else if(c->type!=TS_MATRIX_FX_COUNTERWEIGHT && c->type!=TS_MATRIX_FX_MODULATOR && !ts_matrix_terminal(c->type) && !(n->pedal=ts_sister_single_fx_new(pedal_type(c->type),rate,c->id*UINT32_C(0x9e3779b9)))){free(n);return NULL;}
    n->profile = (TsProfileEffectIdentity){
        .generation=atomic_fetch_add_explicit(&profile_generation,1,memory_order_relaxed)+1,
        .patch=n->sunvox_patch,.id=c->id,.type=(uint32_t)c->type,.quantum=n->sunvox_quantum};
    if(c->type==TS_MATRIX_FX_MODULATOR && !(n->bands=bands_new(rate))){node_free(n);return NULL;}
    if(modulation) {
        n->mod=calloc(1,sizeof(*n->mod));if(!n->mod){node_free(n);return NULL;}
        n->mod->authored=n->mod->modulated=*c;
    }
    node_set(n,c,1);return n;
}
static inline void trace_push(TsMatrixEffectNode *n,TsStereoFrame sample)
{
    if(!n || !n->trace_left)return;
    --n->trace_left;
    uint32_t at=n->trace_serial++;
    TsStereoFrame *peak=n->trace+((at/16)%TS_PANEL_TRACE);
    if(!(at%16))*peak=sample;
    else{
        if(fabsf(sample.l)>fabsf(peak->l))peak->l=sample.l;
        if(fabsf(sample.r)>fabsf(peak->r))peak->r=sample.r;
    }
}
#include "ts_fx_rack_dsp.inc"
#include "ts_ecology_buffer.inc"
int ts_matrix_trace(TsMatrixEffects *f,int slot,uint32_t id,TsStereoFrame trace[TS_PANEL_TRACE],
                    uint32_t *serial,TsStereoFrame **spare)
{
    TsMatrixEffectNode *n=f?buffer_node(f,slot):NULL;
    if(!n || !id || n->id!=id || !trace || !serial)return 0;
    if(!n->trace){
        if(!spare || !*spare)return -1;
        n->trace=*spare;*spare=NULL;
    }
    if(!n->trace_left)memset(n->trace,0,TS_PANEL_TRACE*sizeof *n->trace);
    n->trace_left=n->rate/4;
    unsigned first=((n->trace_serial+15u)/16)%TS_PANEL_TRACE;
    unsigned part=TS_PANEL_TRACE-first;
    memcpy(trace,n->trace+first,part*sizeof *trace);
    memcpy(trace+part,n->trace,first*sizeof *trace);
    *serial=n->trace_serial;
    return 1;
}
int ts_matrix_voice_swap(TsMatrixEffects *f,int slot,uint32_t id,TsVoiceBank **bank)
{
    if(!f || !bank || slot<0)return 0;
    const RackVoice *r=rack_voice(f,slot);
    TsMatrixEffectNode *n=r?r->node:slot<TS_MATRIX_EFFECT_CAPACITY?f->current[slot]:NULL;
    if(!n || n->id!=id || (n->type!=TS_MATRIX_FX_CHORD_GRAIN && n->type!=TS_MATRIX_FX_TILE_SCAN &&
       n->type!=TS_MATRIX_FX_FLOP && n->type!=TS_MATRIX_FX_READER &&
       n->type!=TS_MATRIX_FX_SHUTTLE && n->type!=TS_MATRIX_FX_BEAST && n->type!=TS_MATRIX_FX_WAVESET))return 0;
    CanvasVoice *v=n->voice;
    if(n->type==TS_MATRIX_FX_BEAST){
        if(!*bank)return 0;
        unsigned count=(*bank)->size[0];
        if(count>v->size)count=v->size;
        memcpy(v->ring,(*bank)->frames,count*sizeof(*v->ring));
        while(count<v->size){
            unsigned fill=count<v->size-count?count:v->size-count;
            memcpy(v->ring+count,v->ring,fill*sizeof(*v->ring));count+=fill;
        }
        v->pos=v->writer=0;v->filter[0]=v->filter[1]=0;
        return 1; /* Caller retains the bank. The write head now owns its copy. */
    }
    TsVoiceBank *old=v->tiles;
    v->tiles=*bank;*bank=old;
    v->reader=0;
    if(n->type==TS_MATRIX_FX_READER){
        v->head=v->age=v->valid=v->length=v->start=v->repeat=v->hold=0;
        v->written=0;v->cursor=0;v->fire=1;
        memset(v->phase,0,sizeof v->phase);
        memset(v->state1,0,sizeof v->state1);
        memset(v->filter,0,sizeof v->filter);
        memset(v->dc,0,sizeof v->dc);
    }
    if(n->type==TS_MATRIX_FX_FLOP){
        v->cursor=0;v->window_frames=0;v->written=0;v->hold=0;
    }
    if(n->type==TS_MATRIX_FX_SHUTTLE){
        v->head=v->age=v->cooldown=0;v->prev=0;
        v->shuttle[0]=0;v->shuttle[1]=.5;v->shuttle_flip=0;
    }
    if(n->type==TS_MATRIX_FX_WAVESET){
        v->crossings=v->length=v->repeat=v->age=0;
        v->prev=0;
    }
    v->pos=0;v->until=0;memset(v->grain,0,sizeof(v->grain));
    return 1;
}
int ts_matrix_voice_command(TsMatrixEffects *f,int slot,uint32_t id,int action,TsStereoFrame *copy)
{
    if(!f || slot<0 || !id)return -1;
    const RackVoice *r=rack_voice(f,slot);
    TsMatrixEffectNode *n=r?r->node:slot<TS_MATRIX_EFFECT_CAPACITY?f->current[slot]:NULL;
    if(!n || n->id!=id || !n->voice)return -1;
    CanvasVoice *v=n->voice;
    if(ts_act_program(n->type)){
        if(action==TS_VOICE_STRIKE)v->fire=1;
        else if(action!=TS_VOICE_STATUS)return -1;
        return v->tiles?2:0;
    }
    if(n->type==TS_MATRIX_FX_KAFKA){
        if(action==TS_VOICE_HOLD_A){v->hold^=1;ts_sister_machine_set_hold(v->kafka,v->hold);}
        else if(action==TS_VOICE_CLEAR)ts_kafka_clear(v->kafka);
        else if(action!=TS_VOICE_STATUS)return -1;
        return (int)v->hold;
    }
    if(n->type==TS_MATRIX_FX_FLOP){
        if(action==TS_VOICE_STRIKE){v->cursor=0;v->hold=0;v->window_frames=0;}
        else if(action!=TS_VOICE_STATUS)return -1;
        return (int)v->hold|(v->tiles?2:v->buffer_id?4:0);
    }
    if(n->type==TS_MATRIX_FX_BUFFER){
        if(action==TS_VOICE_HOLD_A){
            if(v->act==101 && v->hold && v->written>=v->size-TS_MATRIX_DELAY)return 121;
            v->hold^=1;
        }
        else if(action==TS_VOICE_CLEAR){v->written=v->prior_write=0;v->epoch=UINT64_MAX;}
        else if(action!=TS_VOICE_STATUS)return -1;
        return (int)v->hold|((int)(buffer_available(v)/v->rate)<<1);
    }
    if(n->type==TS_MATRIX_FX_HEAD && action==TS_VOICE_STATUS)return v->buffer_id?1:0;
    if(action==TS_VOICE_HOLD_A && (n->type==TS_MATRIX_FX_MORPH || n->type==TS_MATRIX_FX_BEAST))v->hold^=1;
    else if(action==TS_VOICE_HOLD_B && n->type==TS_MATRIX_FX_MORPH)v->hold^=2;
    else if(action==TS_VOICE_STRIKE && n->type==TS_MATRIX_FX_STRING)v->burst=v->rate/180;
    else if(action==TS_VOICE_CLEAR && n->type==TS_MATRIX_FX_BEAUTY){
        v->valid=0;memset(v->filter,0,sizeof v->filter);
    }else if(action==TS_VOICE_COPY_TABLE && n->type==TS_MATRIX_FX_BEAST && copy){
        memcpy(copy,v->ring,v->size*sizeof(*copy));
    }else if(action!=TS_VOICE_STATUS)return -1;
    return (int)v->hold;
}
int ts_matrix_negative_meter(const TsMatrixEffects *fx,int slot,uint32_t id,TsNegativeMeter *out)
{
    if(!fx || !out || slot<0 || !id)return 0;
    const RackVoice *v=rack_voice(fx,slot);
    const TsMatrixEffectNode *n=v?v->node:slot<TS_MATRIX_EFFECT_CAPACITY?fx->current[slot]:NULL;
    if(!n || !n->negative || n->id!=id)return 0;
    *out=n->negative->meter;return 1;
}
int ts_matrix_attraction_meter(const TsMatrixEffects *fx,int slot,uint32_t id,TsAttractionMeter *out)
{
    if(!fx || !out || slot<0 || !id)return 0;
    const RackVoice *v=rack_voice(fx,slot);
    const TsMatrixEffectNode *n=v?v->node:slot>=0 && slot<TS_MATRIX_EFFECT_CAPACITY?fx->current[slot]:NULL;
    if(!n || !n->attraction || n->id!=id)return 0;
    *out=n->attraction->meter;return 1;
}
int ts_matrix_counterweight_bind(TsMatrixEffects *fx,int slot,uint32_t id,TsCwRender live)
{
    const RackVoice *v=rack_voice(fx,slot);
    TsMatrixEffectNode *n=v?v->node:slot>=0 && slot<TS_MATRIX_EFFECT_CAPACITY?fx->current[slot]:NULL;
    if(!n || n->type!=TS_MATRIX_FX_COUNTERWEIGHT || n->id!=id)return 0;
    n->game=live;
    return 1;
}
void ts_matrix_effects_init(TsMatrixEffects *f)
{
    memset(f,0,sizeof(*f));for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i){atomic_init(&f->remaining[i],0);f->activity[i]=1;}
}
void ts_matrix_effects_suspend(TsMatrixEffects *f,unsigned mask)
{
    /* A dormant/unrouted board cannot finish its child replacement fade by
       rendering. Retire only the discarded children; keep current DSP history.
       The UI detaches/frees retired engines under the usual device exclusion. */
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)if(!(f->rendered&(1u<<i))) {
        if(f->current[i])ts_pedalboard_finish_edits(f->current[i]->board);
        atomic_store_explicit(&f->remaining[i],0,memory_order_relaxed);f->fading&=~(1u<<i);
    }
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)if((mask&~f->suspended)&(1u<<i)){
        TsMatrixEffectNode *n=f->current[i];if(n && n->type==TS_MATRIX_FX_MODULATOR)n->mod->envelope=0;}
    f->rendered=0;if(f->suspended!=mask)f->mod_remaining=0;f->suspended=mask;
}
static int effect_asleep(const TsMatrixEffects *f,int i)
{return (f->suspended&(1u<<i)) && f->activity[i]<=0;}
static float effect_activity(TsMatrixEffects *f,int i)
{
    float target=(f->suspended&(1u<<i))?0:1;
    if(f->activity[i]==target)return target;
    float step=f->rate?1.f/(.005f*f->rate):1;
    f->activity[i]=target?fminf(1,f->activity[i]+step):fmaxf(0,f->activity[i]-step);
    return f->activity[i];
}
void ts_matrix_effects_free(TsMatrixEffects *f)
{
    rack_program_free(f->rack);rack_program_free(f->retired);
    ts_sunvox_batch_free(f->worker);
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i){node_free(f->current[i]);node_free(f->previous[i]);}
    ts_matrix_effects_init(f);
}
void ts_matrix_effects_discard(TsMatrixEffectPlan *p)
{ts_pedalboard_discard(&p->retired_children);rack_program_free(p->rack);for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i){node_free(p->node[i]);free(p->modulation[i]);ts_pedalboard_discard(&p->board[i]);}ts_sunvox_batch_free(p->worker);memset(p,0,sizeof(*p));}
static TsSunVoxBatch *prepare_worker(const TsMatrixEffects *f,const TsMatrixEffectPlan *plan)
{
    if(!ts_sunvox_workers_configured())return NULL;
    unsigned count=0,eligible=0;
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i) {
        const TsMatrixEffectNode *n=plan && (plan->changed&(1u<<i))?plan->node[i]:f->current[i];
        if(n && n->sunvox){++count;eligible+=ts_sunvox_parallel_cost(n->sunvox)>=16;}
    }
    return count>1 && eligible?ts_sunvox_batch_new(1):NULL;
}
int ts_matrix_effects_stage(const TsMatrixEffects *f,const TsMatrixControls *c,unsigned rate,TsMatrixEffectPlan *p)
{
    memset(p,0,sizeof(*p));if(rate<1000 || rate>384000 || !ts_matrix_valid(c))return 0;
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i) {
        const TsMatrixEffectControls *v=&c->effect[i];const TsMatrixEffectNode *n=f->current[i];
        if(n && n->board && v->type==TS_MATRIX_FX_PEDALBOARD && n->id==v->id && n->rate==rate) {
            if(!ts_pedalboard_stage(n->board,&v->board,&p->board[i])){ts_matrix_effects_discard(p);return 0;}continue;
        }
        if((!v->id && !n) || (v->id && n && n->id==v->id && n->type==v->type && n->rate==rate &&
            (v->type!=TS_MATRIX_FX_META || ts_meta_topology_matches(n->meta,&v->meta)) &&
            (v->type!=TS_MATRIX_FX_PEDALBOARD || ts_pedalboard_topology_matches(n->board,&v->board)) &&
            (v->type!=TS_MATRIX_FX_SUNVOX || (n->sunvox_patch==v->sunvox.patch &&
                n->sunvox_quantum==ts_sunvox_quantum(&v->sunvox)))))continue;
        /* A short in-flight lifecycle crossfade cannot be overwritten. */
        if(f->previous[i]){ts_matrix_effects_discard(p);return 0;}
        p->changed|=1u<<i;
        if(v->id && !(p->node[i]=node_new(v,rate,modulation_needed(c,i)))){ts_matrix_effects_discard(p);return 0;}
    }
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)if(!(p->changed&(1u<<i)) && f->current[i] && !f->current[i]->mod && modulation_needed(c,i)) {
        p->modulation[i]=calloc(1,sizeof(TsMatrixModulation));
        if(!p->modulation[i]){ts_matrix_effects_discard(p);return 0;}
    }
    if(!rack_stage(&p->rack,f->rack,c,rate)){ts_matrix_effects_discard(p);return 0;}
    if(!f->worker)p->worker=prepare_worker(f,p);
    return 1;
}
void ts_matrix_effects_commit(TsMatrixEffects *f,const TsMatrixControls *c,unsigned rate,TsMatrixEffectPlan *p)
{
    rack_commit(f,p);
    if(p->worker){f->worker=p->worker;p->worker=NULL;}
    f->recall_mask=f->tessa_mask=0;
    for(int j=0;j<TS_MATRIX_EFFECT_CAPACITY;++j)
        if(c->effect[j].type==TS_MATRIX_FX_TESSA_SEND && c->effect[j].enabled)f->tessa_mask|=1u<<j;
    f->mod_mask=0;f->mod_remaining=0;
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i) {
        if(p->changed&(1u<<i)) {
            f->previous[i]=f->current[i];f->current[i]=p->node[i];p->node[i]=NULL;
            f->total[i]=rate*12/1000;if(!f->total[i])f->total[i]=1;
            /* Let a newly buffered processor fill before moving the crossfade.
               Its wet and dry outputs are initially silent for one quantum. */
            unsigned warmup=f->current[i] && f->current[i]->sunvox?f->current[i]->sunvox_quantum:f->current[i] && f->current[i]->board?ts_pedalboard_latency(f->current[i]->board):0;
            atomic_store_explicit(&f->remaining[i],f->total[i]+warmup,memory_order_relaxed);f->fading|=1u<<i;
        }
        if(f->current[i] && f->current[i]->board){
            ts_pedalboard_profile_owner(f->current[i]->board,i+1,c->effect[i].id);
            ts_pedalboard_commit(f->current[i]->board,&c->effect[i].board,&p->board[i]);
        }
        node_set(f->current[i],&c->effect[i],0);
        if(f->current[i]) {
            if(p->modulation[i]){f->current[i]->mod=p->modulation[i];p->modulation[i]=NULL;}
            if(f->current[i]->mod)f->current[i]->mod->authored=c->effect[i];
            if(c->effect[i].type==TS_MATRIX_FX_RECALL && c->effect[i].enabled)f->recall_mask|=1u<<i;
            if(c->effect[i].type==TS_MATRIX_FX_MODULATOR)f->mod_mask|=1u<<i;
        }
    }
    buffer_links(f,c);
    f->mod_count=f->rack?f->rack->mod_count:(unsigned)ts_mod_order(c,f->mod_order);p->changed=0;f->rate=rate;
}
void ts_matrix_effects_collect(TsMatrixEffects *f,TsMatrixEffectPlan *p)
{
    memset(p,0,sizeof(*p));p->rack=f->retired;f->retired=NULL;
    /* Collect a completed child transition without allocating or destroying
       under audio exclusion. Remaining boards are picked up on the next tick. */
    if(f->rack)for(int i=0;i<f->rack->graph->count;++i){
        TsPedalboard *b=f->rack->voice[i].node->board;
        if(ts_pedalboard_collect_ready(b)){ts_pedalboard_collect(b,&p->retired_children,0);break;}
    }
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i) {
        if(f->current[i] && f->current[i]->board)ts_pedalboard_collect(f->current[i]->board,&p->board[i],0);
        if(f->previous[i] && !atomic_load_explicit(&f->remaining[i],memory_order_relaxed)) {
        p->node[i]=f->previous[i];f->previous[i]=NULL;
        }
    }
}
int ts_matrix_effects_collect_ready(const TsMatrixEffects *f)
{
    if(f->retired)return 1;
    if(f->rack)for(int i=0;i<f->rack->graph->count;++i)
        if(ts_pedalboard_collect_ready(f->rack->voice[i].node->board))return 1;
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)if((f->previous[i] && !atomic_load(&f->remaining[i])) ||
        (f->current[i] && ts_pedalboard_collect_ready(f->current[i]->board)))return 1;return 0;
}
void ts_matrix_effects_finish_edits(TsMatrixEffects *f)
{
    if(f->rack)for(int i=0;i<f->rack->graph->count;++i)ts_pedalboard_finish_edits(f->rack->voice[i].node->board);
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i){atomic_store(&f->remaining[i],0);if(f->current[i])ts_pedalboard_finish_edits(f->current[i]->board);}f->fading=0;
}
int ts_matrix_effects_restore(TsMatrixEffects *f,const TsMatrixControls *c,unsigned rate)
{
    /* Transactional cold replacement: allocate all new nodes before disposing
       the previous project/device bank. Called only while audio is excluded. */
    TsMatrixEffects next;ts_matrix_effects_init(&next);
    if(!ts_matrix_valid(c) || rate<1000 || rate>384000)return 0;
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)if(c->effect[i].id && !(next.current[i]=node_new(&c->effect[i],rate,modulation_needed(c,i)))) {
        ts_matrix_effects_free(&next);return 0;
    }
    if(!rack_stage(&next.rack,NULL,c,rate)){ts_matrix_effects_free(&next);return 0;}
    next.worker=prepare_worker(&next,NULL);
    ts_matrix_effects_free(f);f->rate=rate;f->worker=next.worker;f->rack=next.rack;
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i){f->current[i]=next.current[i];next.current[i]=NULL;if(f->current[i])ts_pedalboard_profile_owner(f->current[i]->board,i+1,c->effect[i].id);if(c->effect[i].id && c->effect[i].type==TS_MATRIX_FX_MODULATOR)f->mod_mask|=1u<<i;}
    f->recall_mask=f->tessa_mask=0;
    for(int j=0;j<TS_MATRIX_EFFECT_CAPACITY;++j)
        if(c->effect[j].type==TS_MATRIX_FX_TESSA_SEND && c->effect[j].enabled)f->tessa_mask|=1u<<j;
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)
        if(c->effect[i].type==TS_MATRIX_FX_RECALL && c->effect[i].enabled)f->recall_mask|=1u<<i;
    buffer_links(f,c);
    f->mod_count=f->rack?f->rack->mod_count:(unsigned)ts_mod_order(c,f->mod_order);return 1;
}
void ts_matrix_effects_tick(TsMatrixEffects *f)
{
    if(!f->fading)return;
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)if(f->fading&(1u<<i)) {
        unsigned n=atomic_load_explicit(&f->remaining[i],memory_order_relaxed);
        if(n)--n;atomic_store_explicit(&f->remaining[i],n,memory_order_relaxed);
        if(!n)f->fading&=~(1u<<i);
    }
}
static void node_transport(TsMatrixEffects *f,TsMatrixEffectNode *n)
{
    if(!n)return;
    if(n->orbit)ts_orbit_clock(n->orbit,f->mod_quarter);
    if(n->pedal)ts_sister_single_fx_transport(n->pedal,f->mod_quarter,f->transport_serial);
    if(n->board)ts_pedalboard_transport(n->board,f->mod_quarter,f->transport_serial);
    if(n->meta)ts_meta_transport(n->meta,f->mod_quarter,f->transport_serial);
}
void ts_matrix_effects_observe_eq(TsMatrixEffects *f,uint32_t node,uint32_t child,TsEqSpectrum *spectrum)
{ f->eq_spectrum=spectrum;f->eq_spectrum_node=node;f->eq_spectrum_child=child; }
static TsEqSpectrum *node_spectrum(TsMatrixEffects *f,const TsMatrixEffectNode *n)
{ return n && n->id==f->eq_spectrum_node?f->eq_spectrum:NULL; }
/* An inherited lane can have a parallel tap without changing any tile route.
   Explicit matrix routes already carry the voice through the normal graph. */
float ts_matrix_tessa_track_gain(const TsMatrixEffects *f,const TsSourceRoute *route)
{
    if(!f || !route)return 0;
    float gain=0;
    for(unsigned i=0,mask=f->tessa_mask;mask;++i,mask>>=1)
        if((mask&1) && f->current[i])gain+=route->matrix_gain[TS_MATRIX_EFFECT_BASE+i]*.001f*f->current[i]->gain_target;
    if(route->fx && f->rack)for(unsigned j=0;j<route->fx->count;++j){
        TsSourceFxSend send=route->fx->send[j];if(send.key)continue;
        int at=ts_rack_find(f->rack->graph,ts_rack_port(send.id));if(at<0)continue;
        TsMatrixEffectNode *n=f->rack->voice[at].node;
        if(n && n->type==TS_MATRIX_FX_TESSA_SEND && n->target)gain+=send.gain*.001f*n->gain_target;
    }
    return gain;
}
static void recall_track(TsMatrixEffects *f,const TsSourceRoute *route,float peak,int hit)
{
    if(!f)return;
    /* A sounding tracker lane remains an independent source when a parked
       Gallery movement also owns this send. The matrix handles its own audio. */
    if(route->fx && f->rack)for(unsigned j=0;j<route->fx->count;++j){
        TsSourceFxSend send=route->fx->send[j];if(send.key)continue;
        int at=ts_rack_find(f->rack->graph,ts_rack_port(send.id));if(at<0)continue;
        TsMatrixEffectNode *n=f->rack->voice[at].node;
        if(n->type!=TS_MATRIX_FX_RECALL || !n->target)continue;
        if(hit){++n->recall_hits;n->recall_cooldown=n->rate/5;}
        else n->recall_peak=fmaxf(n->recall_peak,peak*send.gain*.001f);
    }
    unsigned mask=f->recall_mask;
    for(int i=0;mask;++i,mask>>=1) {
        unsigned gain=route->matrix_gain[TS_MATRIX_EFFECT_BASE+i];
        if(!(mask&1) || !gain)continue;
        TsMatrixEffectNode *n=f->current[i];
        if(hit){++n->recall_hits;n->recall_cooldown=n->rate/5;}
        else n->recall_peak=fmaxf(n->recall_peak,peak*gain*.001f);
    }
}
void ts_matrix_recall_note(TsMatrixEffects *f,const TsSourceRoute *route)
{if(f)++f->hit_serial;recall_track(f,route,0,1);}
void ts_matrix_recall_tracker_level(TsMatrixEffects *f,const TsSourceRoute *route,float peak)
{recall_track(f,route,peak,0);}
TsRecallReading ts_matrix_recall_take(TsMatrixEffects *f,int i)
{
    TsRecallReading reading={0};
    if(i>=TS_MATRIX_EFFECT_CAPACITY && f->rack && i-TS_MATRIX_EFFECT_CAPACITY<f->rack->graph->count) {
        TsMatrixEffectNode *n=f->rack->voice[i-TS_MATRIX_EFFECT_CAPACITY].node;
        if(n && n->type==TS_MATRIX_FX_RECALL && n->target) {
            reading=(TsRecallReading){n->id,n->recall_hits,fminf(1,n->recall_peak),n->profile.generation};
            n->recall_hits=0;n->recall_peak=0;
        }
        return reading;
    }
    if(i>=0 && i<TS_MATRIX_EFFECT_CAPACITY && (f->recall_mask&(1u<<i))) {
        TsMatrixEffectNode *n=f->current[i];
        reading=(TsRecallReading){n->id,n->recall_hits,fminf(1,n->recall_peak),n->profile.generation};
        n->recall_hits=0;n->recall_peak=0;
    }
    return reading;
}
/* The audio envelope supplies cues for Mosaic and processed audio. A latch
   and 200-ms refractory interval prevent a sustained tone from firing each
   OSC poll; tracker and Mosaic voice starts remain explicit. */
static void recall_audio(TsMatrixEffectNode *n,TsStereoFrame in)
{
    float peak=fmaxf(fabsf(in.l),fabsf(in.r));
    if(!isfinite(peak))peak=0;
    n->recall_peak=fmaxf(n->recall_peak,peak);
    n->recall_fast+=(peak-n->recall_fast)*n->recall_attack;
    n->recall_slow+=(peak-n->recall_slow)*n->recall_release;
    if(n->recall_cooldown)--n->recall_cooldown;
    float rise=n->recall_fast-n->recall_slow;
    if(n->recall_fast<.002f || rise<fmaxf(.0005f,n->recall_slow*.08f))n->recall_latched=0;
    if(!n->recall_latched && n->recall_fast>.004f && rise>fmaxf(.002f,n->recall_slow*.30f)) {
        n->recall_latched=1;
        if(!n->recall_cooldown){++n->recall_hits;n->recall_cooldown=n->rate/5;}
    }
    if(n->recall_fast<1e-20f)n->recall_fast=0;
    if(n->recall_slow<1e-20f)n->recall_slow=0;
}
static TsStereoFrame node_process(TsMatrixEffects *f,int slot,TsMatrixEffectNode *n,TsStereoFrame in,TsStereoFrame key,int connected,int transitioning)
{
    if(!n)return (TsStereoFrame){0,0};
    if(n->type==TS_MATRIX_FX_TESSA_SEND) {
        if(n->target && (slot<0 || n==f->current[slot])){
            in=ts_stereo_frame_sanitize_inline(in);
            f->tessa_send.l+=in.l*n->gain_target;
            f->tessa_send.r+=in.r*n->gain_target;
        }
        return (TsStereoFrame){0,0};
    }
    if(n->type==TS_MATRIX_FX_RECALL) {
        if(n->target && (slot<0 || n==f->current[slot]))
            recall_audio(n,in);
        return (TsStereoFrame){0,0};
    }
    node_transport(f,n);
    if(n->type==TS_MATRIX_FX_MODULATOR){TsMatrixModulation *m=n->mod;
        if(m && m->key_trigger && m->authored.enabled){
            float p=fmaxf(fabsf(key.l),fabsf(key.r));
            if(!m->key_high && p>.12f)m->key_edge=1;
            if(p>.12f)m->key_high=n->rate/25;
            else if(m->key_high)--m->key_high;
        }
        if(m && n->bands && n->bands->active)bands_frame(n->bands,key);
        if(m && m->authored.modulation.audio_amount>0){float peak=fminf(1,fmaxf(fabsf(key.l),fabsf(key.r)));if(!isfinite(peak))peak=0;
            m->envelope+=(peak-m->envelope)*(peak>m->envelope?m->attack:m->release);if(m->envelope<1e-20f)m->envelope=0;}
        return (TsStereoFrame){0,0};}
    if(n->remaining){--n->remaining;n->gate=n->start+(n->target-n->start)*(1-(double)n->remaining/n->total);}
    if(n->orbit || n->negative || n->voice){
        in=ts_stereo_frame_sanitize_inline(in);
        if(n->voice && n->voice->act==13){
            PpSpectrum *s=n->voice->spectral;
            if((s->cursor+1)%PP_HOP==0){
                s->has_photo=f->photo_valid;
                if(s->has_photo)memcpy(s->photo,f->photo_row,sizeof s->photo);
            }
        }
        TsStereoFrame wet=n->orbit?ts_orbit_process(n->orbit,in):
            (n->type==TS_MATRIX_FX_BUFFER || n->type==TS_MATRIX_FX_FLOP || n->type==TS_MATRIX_FX_HEAD)?
            buffer_process(f,n,in):n->voice?voice_frame(n->voice,n->type,in,ts_stereo_frame_sanitize_inline(key),f->hit_serial):negative_process(n->negative,in,ts_stereo_frame_sanitize_inline(key));
        n->gain+=(n->gain_target-n->gain)*n->smooth;
        n->mix+=(n->mix_target-n->mix)*n->smooth;
        if(fabsf(n->mix-n->mix_target)<.00025f)n->mix=n->mix_target;
        float amount=n->gate*n->mix,dry=1-amount;
        return ts_stereo_frame_sanitize_inline((TsStereoFrame){in.l*dry+wet.l*n->gain*amount,
                                                              in.r*dry+wet.r*n->gain*amount});
    }
    if(n->attraction){
        in=ts_stereo_frame_sanitize_inline(in);key=ts_stereo_frame_sanitize_inline(key);
        TsStereoFrame dry={in.l+key.l,in.r+key.r};
        TsStereoFrame wet=attraction_process(n->attraction,in,key);
        n->gain+=(n->gain_target-n->gain)*n->smooth;
        n->mix+=(n->mix_target-n->mix)*n->smooth;
        float amount=n->gate*n->mix;
        return ts_stereo_frame_sanitize_inline((TsStereoFrame){dry.l+(wet.l*n->gain-dry.l)*amount,
                                                              dry.r+(wet.r*n->gain-dry.r)*amount});
    }
    if(n->type==TS_MATRIX_FX_COUNTERWEIGHT){
        if(!n->game.process)return in;
        n->gain+=(n->gain_target-n->gain)*n->smooth;
        n->mix+=(n->mix_target-n->mix)*n->smooth;
        float amount=n->gate*n->mix;
        if(amount<=0)return in;
        TsStereoFrame wet=n->game.process(n->game.context,ts_stereo_frame_sanitize_inline(in));
        return ts_stereo_frame_sanitize_inline((TsStereoFrame){in.l+(wet.l*n->gain-in.l)*amount,
                                                                in.r+(wet.r*n->gain-in.r)*amount});
    }
    if(!n->sunvox && !n->board && !connected && !in.l && !in.r && !key.l && !key.r)return (TsStereoFrame){0,0};
    if(n->sunvox) {
        float wet[2],dry[2];
        if(ts_sunvox_stage_frame(n->sunvox,in.l,in.r,wet,dry)) {
            if(slot>=0 && f->batching && f->jobs_count<2*TS_MATRIX_EFFECT_CAPACITY) {
                unsigned j=f->jobs_count++;
                f->jobs[j].node=n;f->jobs[j].slot=slot;f->jobs[j].transitioning=transitioning;
            } else ts_sunvox_render_pending(n->sunvox);
        }
        n->gain+=(n->gain_target-n->gain)*n->smooth;
        n->mix+=(n->mix_target-n->mix)*n->smooth;
        float mixed[2];
        ts_sunvox_mix_frame(n->sunvox,dry,wet,n->gain,n->gate*n->mix,mixed);
        return ts_stereo_frame_sanitize_inline((TsStereoFrame){mixed[0],mixed[1]});
    }
    if(n->pedal)return ts_sister_single_fx_process(n->pedal,in,n->gate);
    if(n->meta || n->board || n->photo){
        TsStereoFrame wet,dry=in;
        if(n->photo)wet=sp_filter_run(n->photo,f,ts_stereo_frame_sanitize_inline(in));
        else if(n->board)ts_pedalboard_process_observed(n->board,&in,&wet,&dry,1,f->eq_spectrum_child,
            (slot<0 || n==f->current[slot])?node_spectrum(f,n):NULL);else wet=ts_meta_process(n->meta,in);
        float k=n->smooth;n->gain+=(n->gain_target-n->gain)*k;
        n->mix+=(n->mix_target-n->mix)*k;float amount=n->gate*n->mix;
        return ts_stereo_frame_sanitize_inline((TsStereoFrame){dry.l+(wet.l*n->gain-dry.l)*amount,dry.r+(wet.r*n->gain-dry.r)*amount});
    }
    /* Keep the detector and the parallel dry path clean after an invalid cable frame. */
    in=ts_stereo_frame_sanitize_inline(in);
    key=ts_stereo_frame_sanitize_inline(key);
    TsStereoFrame wet=ts_compressor_process(&n->compressor,in,key);
    n->mix+=(n->mix_target-n->mix)*n->compressor.smooth;
    float amount=n->gate*n->mix;
    return (TsStereoFrame){in.l+(wet.l-in.l)*amount,in.r+(wet.r-in.r)*amount};
}
TsStereoFrame ts_matrix_effects_process(TsMatrixEffects *f,int i,TsStereoFrame in,TsStereoFrame key,int connected)
{
    if(i<0 || i>=TS_MATRIX_EFFECT_CAPACITY)return (TsStereoFrame){0,0};
    if(effect_asleep(f,i))return (TsStereoFrame){0,0};
    f->rendered|=1u<<i;
    uint64_t started=ts_profile_effect_begin(i);
    unsigned remaining=atomic_load_explicit(&f->remaining[i],memory_order_relaxed);
    /* An effect feeding just a rack cable still has an audible tail. */
    connected=connected || rack_feeds_output(f->rack,i);
    TsStereoFrame next=node_process(f,i,f->current[i],in,key,connected,remaining!=0);
    if(remaining) {
        TsStereoFrame old=node_process(f,i,f->previous[i],in,key,connected,1);
        float t=fmaxf(0,1-(float)remaining/f->total[i]);
        next=(TsStereoFrame){old.l+(next.l-old.l)*t,old.r+(next.r-old.r)*t};
    }
    if(started) {
        const TsMatrixEffectNode *n=f->current[i]?f->current[i]:f->previous[i];
        if(n)ts_profile_effect_end(i,&n->profile,started,remaining!=0);
        else ts_profile_end(TS_PROF_MATRIX_FX,started);
    }
    float activity=effect_activity(f,i);if(activity!=1){next.l*=activity;next.r*=activity;}
    TsMatrixEffectNode *n=f->current[i];
    trace_push(n,next);
    if(!f->eq_spectrum_child && n && n->type==TS_MATRIX_FX_EQ && node_spectrum(f,n))
        ts_eq_spectrum_push(f->eq_spectrum,next,f->rate);
    return next;
}
unsigned ts_matrix_effects_span_limit(const TsMatrixEffects *f,unsigned frames)
{
    if(f->mod_count) {
        unsigned limit=f->mod_remaining?f->mod_remaining:(f->rate/150?f->rate/150:1);
        if(frames>limit)frames=limit;
    }
    if(f->fading || f->jobs_count)return 1;
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i) {
        if(f->current[i] && f->current[i]->type==TS_MATRIX_FX_MODULATOR && !f->previous[i])continue;
        if(effect_asleep(f,i))continue;
        if(!f->current[i] && !f->previous[i])continue;
        if(f->activity[i]<1 || (f->suspended&(1u<<i)))return 1;
        const TsMatrixEffectNode *n=f->current[i];
        if(n && n->sunvox) {
            unsigned limit=ts_sunvox_span_limit(n->sunvox);
            if(limit<frames)frames=limit;
        }
    }
    return frames;
}
#include "ts_matrix_modulation.inc"
void ts_matrix_effects_process_span(TsMatrixEffects *f,int i,
    const TsStereoFrame *in,const TsStereoFrame *key,TsStereoFrame *out,
    unsigned frames,int connected)
{
    /* Lifecycle fades use the chronological path. A SunVox job may become
       ready only at the last frame; all jobs drain in graph order afterward,
       preserving SDK-global random state and the existing worker policy. */
    TsMatrixEffectNode *n=f->current[i];node_transport(f,n);
    if(effect_asleep(f,i)){memset(out,0,frames*sizeof(*out));return;}
    connected=connected || rack_feeds_output(f->rack,i);
    if(frames)f->rendered|=1u<<i;
    if(f->activity[i]<1 || (f->suspended&(1u<<i))) {
        for(unsigned j=0;j<frames;++j)out[j]=ts_matrix_effects_process(f,i,in[j],key?key[j]:(TsStereoFrame){0},connected);
        return;
    }
    uint64_t started=ts_profile_effect_begin(i);
    if(n && n->sunvox) {
        float input[TS_MATRIX_DELAY*2],wet[TS_MATRIX_DELAY*2],dry[TS_MATRIX_DELAY*2];
        for(unsigned j=0;j<frames;++j){input[j*2]=in[j].l;input[j*2+1]=in[j].r;}
        if(ts_sunvox_stage_span(n->sunvox,input,wet,dry,frames)) {
            unsigned job=f->jobs_count++;
            f->jobs[job].node=n;f->jobs[job].slot=i;f->jobs[job].transitioning=0;
        }
        for(unsigned j=0;j<frames;++j) {
            if(n->remaining){--n->remaining;n->gate=n->start+(n->target-n->start)*(1-(double)n->remaining/n->total);}
            n->gain+=(n->gain_target-n->gain)*n->smooth;
            n->mix+=(n->mix_target-n->mix)*n->smooth;
            float mixed[2];
            ts_sunvox_mix_frame(n->sunvox,dry+2*j,wet+2*j,n->gain,n->gate*n->mix,mixed);
            out[j]=ts_stereo_frame_sanitize_inline((TsStereoFrame){mixed[0],mixed[1]});
        }
    } else if(n && (n->board || n->meta) && connected) {
        TsStereoFrame dry[TS_MATRIX_DELAY];
        if(n->board)ts_pedalboard_process_observed(n->board,in,out,dry,frames,f->eq_spectrum_child,node_spectrum(f,n));
        else {
            /* Preserve the input even when the caller renders in place. */
            memcpy(dry,in,frames*sizeof(*dry));
            ts_meta_process_span(n->meta,in,out,frames);
        }
        for(unsigned j=0;j<frames;++j) {
            if(n->remaining){--n->remaining;n->gate=n->start+(n->target-n->start)*(1-(double)n->remaining/n->total);}
            n->gain+=(n->gain_target-n->gain)*n->smooth;n->mix+=(n->mix_target-n->mix)*n->smooth;
            float amount=n->gate*n->mix;
            out[j]=ts_stereo_frame_sanitize_inline((TsStereoFrame){
                dry[j].l+(out[j].l*n->gain-dry[j].l)*amount,dry[j].r+(out[j].r*n->gain-dry[j].r)*amount});
        }
    } else if(n && n->pedal && connected) {
        float gate[TS_MATRIX_DELAY];
        for(unsigned j=0;j<frames;++j) {
            if(n->remaining){--n->remaining;n->gate=n->start+(n->target-n->start)*(1-(double)n->remaining/n->total);}
            gate[j]=n->gate;
        }
        ts_sister_single_fx_process_span(n->pedal,in,gate,out,frames);
    } else for(unsigned j=0;j<frames;++j)out[j]=node_process(f,i,n,in[j],key?key[j]:(TsStereoFrame){0},connected,0);
    if(n && n->trace_left)for(unsigned j=0;j<frames;j++)trace_push(n,out[j]);
    if(!f->eq_spectrum_child && n && n->type==TS_MATRIX_FX_EQ && node_spectrum(f,n))
        for(unsigned j=0;j<frames;++j)ts_eq_spectrum_push(f->eq_spectrum,out[j],f->rate);
    if(started && n)ts_profile_effect_end(i,&n->profile,started,0);
}
void ts_matrix_effects_end_frame(TsMatrixEffects *f)
{
    ++f->buffer_epoch;
    if(f->worker && f->jobs_count) {
        TsSunVoxJob jobs[2*TS_MATRIX_EFFECT_CAPACITY];
        for(unsigned j=0;j<f->jobs_count;++j)
            jobs[j]=(TsSunVoxJob){.engine=f->jobs[j].node->sunvox,.timed=ts_profile_effect_begin(f->jobs[j].slot)!=0};
        ts_sunvox_batch_render(f->worker,jobs,f->jobs_count,ts_profile_clock);
        for(unsigned j=0;j<f->jobs_count;++j)if(jobs[j].timed) {
            int slot=f->jobs[j].slot;
            const TsMatrixEffectNode *n=f->current[slot]?f->current[slot]:f->previous[slot];
            if(n)ts_profile_effect_duration(slot,&n->profile,jobs[j].ticks,ts_profile_clock(),f->jobs[j].transitioning);
        }
        f->jobs_count=0;f->batching=0;return;
    }
    for(unsigned j=0;j<f->jobs_count;++j) {
        int slot=f->jobs[j].slot;
        uint64_t started=ts_profile_effect_begin(slot);
        ts_sunvox_render_pending(f->jobs[j].node->sunvox);
        /* Use the current slot identity even when rendering its retiring
           engine, matching the inclusive lifecycle timing in process(). */
        const TsMatrixEffectNode *n=f->current[slot]?f->current[slot]:f->previous[slot];
        if(started && n)ts_profile_effect_end(slot,&n->profile,started,f->jobs[j].transitioning);
    }
    f->jobs_count=0;f->batching=0;
}
void ts_matrix_effects_begin_frame(TsMatrixEffects *f)
{
    if(f->jobs_count)ts_matrix_effects_end_frame(f);
    f->tessa_send=(TsStereoFrame){0,0};
    f->batching=1;
}
float ts_matrix_effects_reduction(const TsMatrixEffects *f,int i)
{
    const RackVoice *v=rack_voice(f,i);if(v)return atomic_load_explicit(&v->reduction,memory_order_relaxed);
    return i>=0 && i<TS_MATRIX_EFFECT_CAPACITY && f->current[i]?f->current[i]->compressor.reduction_db:0;
}
float ts_matrix_effects_progress(const TsMatrixEffects *f,int i)
{
    const RackVoice *v=rack_voice(f,i);if(v)return atomic_load_explicit(&v->progress,memory_order_relaxed);
    const TsMatrixEffectNode *n=i>=0 && i<TS_MATRIX_EFFECT_CAPACITY?f->current[i]:NULL;
    return n && n->remaining && n->total?1-(float)n->remaining/n->total:1;
}
static size_t node_aux_bytes(const TsMatrixEffectNode *n)
{return ts_orbit_bytes(n->orbit)+(n->trace?TS_PANEL_TRACE*sizeof *n->trace:0);}
size_t ts_matrix_effects_memory(const TsMatrixEffects *f)
{
    size_t bytes=0;
    if(f->rack) {
        const TsFxRack *g=f->rack->graph;
        bytes+=sizeof(*f->rack)+g->count*sizeof(RackVoice)+g->links*sizeof(RackSend);
        bytes+=ts_source_fx_scratch_bytes()+((size_t)TS_MATRIX_EFFECT_CAPACITY+g->count)*sizeof(int);
        for(int j=0;j<g->links;++j)if(f->rack->send[j].history)bytes+=TS_MATRIX_DELAY*sizeof(TsStereoFrame);
        for(int i=0;i<g->count;++i) {
            TsMatrixEffectNode *n=f->rack->voice[i].node;
            bytes+=sizeof(*n)+node_aux_bytes(n)+voice_bytes(n->voice)+(n->bands?sizeof(BandFollower):0)+(n->mod?sizeof(TsMatrixModulation):0)+(n->photo?sizeof(SpFilter):0)+(n->negative?sizeof(NegativeSpace):0)+(n->attraction?attraction_bytes(n->rate):0)+ts_sister_single_fx_memory(n->pedal)+
                   ts_pedalboard_memory(n->board)+ts_meta_memory(n->meta)+ts_sunvox_memory(n->sunvox);
        }
    }
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i) {
        if(f->current[i])bytes+=sizeof(TsMatrixEffectNode)+node_aux_bytes(f->current[i])+(f->current[i]->photo?sizeof(SpFilter):0)+(f->current[i]->negative?sizeof(NegativeSpace):0)+(f->current[i]->attraction?attraction_bytes(f->current[i]->rate):0)+voice_bytes(f->current[i]->voice)+(f->current[i]->bands?sizeof(BandFollower):0)+(f->current[i]->mod?sizeof(TsMatrixModulation):0)+ts_sister_single_fx_memory(f->current[i]->pedal)+ts_pedalboard_memory(f->current[i]->board)+ts_meta_memory(f->current[i]->meta)+ts_sunvox_memory(f->current[i]->sunvox);
        if(f->previous[i])bytes+=sizeof(TsMatrixEffectNode)+node_aux_bytes(f->previous[i])+(f->previous[i]->photo?sizeof(SpFilter):0)+(f->previous[i]->negative?sizeof(NegativeSpace):0)+(f->previous[i]->attraction?attraction_bytes(f->previous[i]->rate):0)+voice_bytes(f->previous[i]->voice)+(f->previous[i]->bands?sizeof(BandFollower):0)+(f->previous[i]->mod?sizeof(TsMatrixModulation):0)+ts_sister_single_fx_memory(f->previous[i]->pedal)+ts_pedalboard_memory(f->previous[i]->board)+ts_meta_memory(f->previous[i]->meta)+ts_sunvox_memory(f->previous[i]->sunvox);
    }
    return bytes;
}
