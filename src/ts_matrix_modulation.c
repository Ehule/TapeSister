#include "tapesister/fx_rack.h"
#include <stdlib.h>
#include "tapesister/matrix_modulation.h"
#include <string.h>
#include <math.h>
static int child_at(const TsMatrixEffectControls *c,uint32_t child)
{
    if(!child || c->type!=TS_MATRIX_FX_PEDALBOARD)return -1;
    for(int i=0;i<c->board.count;++i)if(c->board.slot[i].id==child)return i;
    return -1;
}
static int native_type(int type)
{return type==TS_MATRIX_FX_AUTOPAN?TS_SISTER_FX_AUTOPAN:type==TS_MATRIX_FX_FILTER?TS_SISTER_FX_FILTER:type==TS_MATRIX_FX_DISPERSION?TS_SISTER_FX_DISPERSION:type==TS_MATRIX_FX_RESONATOR?TS_SISTER_FX_RESONATOR:type>0 && type<6?type:0;}
unsigned ts_mod_target_type(const TsMatrixEffectControls *c,uint32_t child)
{int i=child_at(c,child);return child?(i<0?0:c->board.slot[i].type):(unsigned)c->type;}
static int filter_field(unsigned f)
{
    return f==TS_CF_L_CUT || f==TS_CF_L_RES || f==TS_CF_L_DRIVE || f==TS_CF_L_HP || f==TS_CF_L_HP_RES || f==TS_CF_L_TRIM ||
        f==TS_CF_R_CUT || f==TS_CF_R_RES || f==TS_CF_R_DRIVE || f==TS_CF_R_HP || f==TS_CF_R_HP_RES || f==TS_CF_R_TRIM ||
        f==TS_CF_SPREAD_AMOUNT || f==TS_CF_LFO_RATE || f==TS_CF_LFO_DEPTH || f==TS_CF_LFO_PHASE ||
        f==TS_CF_ENV_AMOUNT || f==TS_CF_ENV_ATTACK || f==TS_CF_ENV_RELEASE;
}
static const TsSunVoxControls *mod_sun(const TsMatrixEffectControls *v,uint32_t child)
{
    if(!child)return v->type==TS_MATRIX_FX_SUNVOX?&v->sunvox:NULL;
    int i=child_at(v,child);
    return i>=0 && v->board.slot[i].type==TS_SISTER_FX_SUNVOX?&v->board.slot[i].sunvox:NULL;
}
static int mod_sun_parameter(const TsMatrixEffectControls *v,uint32_t child,unsigned field,TsSunVoxParameter *p)
{
    const TsSunVoxControls *s=mod_sun(v,child);
    return s && field>=TS_MOD_SUNVOX && field<TS_MOD_FIELDS &&
        ts_sunvox_parameter(s,field-TS_MOD_SUNVOX,p) && p->maximum>p->minimum && !p->discrete;
}
int ts_mod_bind(const TsMatrixEffectControls *v,TsModMap *m)
{
    m->initial=0;m->patch=0;
    if(m->field<TS_MOD_SUNVOX)return ts_mod_field_available(v,m->child,m->field);
    TsSunVoxParameter p;
    if(!mod_sun_parameter(v,m->child,m->field,&p))return 0;
    m->patch=mod_sun(v,m->child)->patch;
    m->initial=fmin(1,fmax(0,((double)p.initial-p.minimum)/((double)p.maximum-p.minimum)));
    return 1;
}
int ts_mod_matches(const TsMatrixEffectControls *v,const TsModMap *m)
{
    if(!v || v->id!=m->target || ts_mod_target_type(v,m->child)!=m->type)return 0;
    if(m->field<TS_MOD_SUNVOX)return ts_mod_field_available(v,m->child,m->field);
    const TsSunVoxControls *s=mod_sun(v,m->child);
    return s && m->field<TS_MOD_FIELDS && m->patch && s->patch==m->patch;
}
/* Reserve 5..15 for continuous parameters. Binary performance commands
   and discrete choices remain deliberate card edits. */
static int act_knob(const TsMatrixEffectControls *c,unsigned field)
{
    static const int kafka[]={K_VOL1,K_FB1,K_VOL2,K_FB2,K_VOL3,K_WOW,K_DROP,K_SENS,K_CUTOFF,K_Q,K_GAIN};
    if(!c || field<TS_MOD_ACT || field>=TS_MOD_FILTER)return -1;
    if(ts_act_program(c->type) && field<TS_MOD_ACT+3)return field-TS_MOD_ACT;
    if(c->type==TS_MATRIX_FX_KAFKA)return kafka[field-TS_MOD_ACT];
    if(c->type==TS_MATRIX_FX_FLOP && field-TS_MOD_ACT<4)return F_FADE+field-TS_MOD_ACT;
    return -1;
}
int ts_mod_field_available(const TsMatrixEffectControls *c,uint32_t child,unsigned field)
{
    if(!c || !c->id)return 0;
    if(field>=TS_MOD_SUNVOX){TsSunVoxParameter p;return mod_sun_parameter(c,child,field,&p);}
    if(c->type==TS_MATRIX_FX_MODULATOR)return !child && (field==TS_MOD_MIX ||
        (field>=TS_MOD_RATE && field<TS_MOD_RATE+c->modulation.count));
    int i=child_at(c,child),type=child?(i<0?0:c->board.slot[i].type):native_type(c->type);
    if(child && (i<0 || !type))return 0;
    if(field==TS_MOD_MIX)return 1;
    if(field==TS_MOD_GAIN)return child || c->type!=TS_MATRIX_FX_COMPRESSOR;
    if(c->type==TS_MATRIX_FX_ORBIT){
        const TsOrbitPreset *p=ts_orbit_preset(c->orbit.preset);
        return !child && p && (field==TS_MOD_ORBIT_MORPH ||
            (field>=TS_MOD_ORBIT && field<TS_MOD_ORBIT+ts_orbit_count(p->algorithm)-1));
    }
    if(!child && c->type==TS_MATRIX_FX_PARTIALS && field>=TS_MOD_PAIR && field<TS_MOD_PART_FADE+8)
        return field<TS_MOD_PART_LEVEL || c->tuning.custom;
    if(!child && ts_matrix_voice(c->type))return field<3 || act_knob(c,field)>=0;
    if(!child && (c->type==TS_MATRIX_FX_ATTRACTION || c->type==TS_MATRIX_FX_NEGATIVE_SPACE))return field<3;
    if(!child && c->type==TS_MATRIX_FX_META)return field>=TS_MOD_MACRO && field<TS_MOD_MORPH;
    if(!child && c->type==TS_MATRIX_FX_COMPRESSOR)return field>=TS_MOD_COMP && field<TS_MOD_COMP+5;
    if(type==TS_SISTER_FX_FILTER)return field>=TS_MOD_FILTER && field<TS_MOD_FILTER+TS_CF_COUNT && filter_field(field-TS_MOD_FILTER);
    if(type==TS_SISTER_FX_SUNVOX || type==TS_SISTER_FX_FERRITE || !type)return 0; /* Host Mix/Output only; no arbitrary SDK buffer edits. */
    return field<3 && *ts_meta_parameter_name(type,field);
}
int ts_mod_target(const TsMatrixControls *c,const TsModMap *m)
{
    int slot=ts_fx_find(c,m->target);
    const TsMatrixEffectControls *v=ts_matrix_effect_at(c,slot);
    if(ts_mod_matches(v,m))return slot;
    return -1;
}
/* Control links form a DAG, including bypassed assignments. Audio-key
   feedback is causal through the detector and the next 150 Hz control tick. */
int ts_mod_order(const TsMatrixControls *c,unsigned char *order)
{
    unsigned incoming[TS_MATRIX_EFFECT_CAPACITY]={0},pending=0;int count=0;
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)if(c->effect[i].id && c->effect[i].type==TS_MATRIX_FX_MODULATOR){
        pending|=1u<<i;const TsModControls *m=&c->effect[i].modulation;
        for(unsigned k=0;k<m->map_count;++k){int j=ts_mod_target(c,&m->map[k]);
            if(j>=0 && j<TS_MATRIX_EFFECT_CAPACITY && c->effect[j].type==TS_MATRIX_FX_MODULATOR)incoming[j]|=1u<<i;}}
    while(pending){int i=0;while(i<TS_MATRIX_EFFECT_CAPACITY && (!(pending&(1u<<i)) || (incoming[i]&pending)))++i;
        if(i==TS_MATRIX_EFFECT_CAPACITY)return -1;if(order)order[count]=(unsigned char)i;++count;pending&=~(1u<<i);}
    return count;
}
/* Topologically order control links at preparation time. The callback
   reads this schedule, including references in either direction across
   a legacy project boundary. */
int ts_mod_schedule(const TsMatrixControls *c,int *order)
{
    int n=ts_fx_limit(c),count=0,remaining=0;
    if(!c->rack){
        unsigned char ids[TS_MATRIX_EFFECT_CAPACITY];
        count=ts_mod_order(c,ids);if(order)for(int i=0;i<count;++i)order[i]=ids[i];
        return count;
    }
    int *degree=calloc((size_t)n,sizeof(*degree));if(!degree)return -1;
    for(int i=0;i<n;++i){
        const TsMatrixEffectControls *v=ts_matrix_effect_at(c,i);
        if(!v->id || v->type!=TS_MATRIX_FX_MODULATOR){degree[i]=-1;continue;}
        ++remaining;
        for(unsigned k=0;k<v->modulation.map_count;++k){
            int j=ts_mod_target(c,&v->modulation.map[k]);
            if(j>=0 && ts_matrix_effect_at(c,j)->type==TS_MATRIX_FX_MODULATOR)++degree[j];
        }
    }
    while(remaining--){
        int i=0;while(i<n && degree[i])++i;
        if(i==n){count=-1;break;}
        if(order)order[count]=i;
        ++count;degree[i]=-1;
        const TsModControls *m=&ts_matrix_effect_at(c,i)->modulation;
        for(unsigned k=0;k<m->map_count;++k){
            int j=ts_mod_target(c,&m->map[k]);
            if(j>=0 && degree[j]>0)--degree[j];
        }
    }
    free(degree);return count;
}
int ts_mod_can_connect(const TsMatrixControls *c,uint32_t source,uint32_t target)
{
    if(source==target)return 0;
    int at=ts_fx_find(c,target),n=ts_fx_limit(c);
    if(at<0 || ts_matrix_effect_at(c,at)->type!=TS_MATRIX_FX_MODULATOR)return 1;
    unsigned char *seen=calloc(n,1);if(!seen)return 0;
    seen[at]=1;int changed=1;
    while(changed){
        changed=0;
        for(int i=0;i<n;++i)if(seen[i]==1){
            const TsMatrixEffectControls *v=ts_matrix_effect_at(c,i);seen[i]=2;
            if(v->id==source){free(seen);return 0;}
            for(unsigned k=0;k<v->modulation.map_count;++k){
                int j=ts_mod_target(c,&v->modulation.map[k]);
                if(j>=0 && !seen[j] && ts_matrix_effect_at(c,j)->type==TS_MATRIX_FX_MODULATOR){seen[j]=1;changed=1;}
            }
        }
    }
    free(seen);return 1;
}
int ts_mod_assignments_valid(const TsMatrixControls *c)
{
    if(ts_mod_schedule(c,NULL)<0)return 0;
    for(int i=0;i<ts_fx_limit(c);++i)if(ts_matrix_effect_at(c,i)->type==TS_MATRIX_FX_MODULATOR && ts_matrix_effect_at(c,i)->id) {
        const TsModControls *a=&ts_matrix_effect_at(c,i)->modulation;
        for(unsigned m=0;m<a->map_count;++m)for(int j=0;j<i;++j)if(ts_matrix_effect_at(c,j)->type==TS_MATRIX_FX_MODULATOR && ts_matrix_effect_at(c,j)->id) {
            const TsModControls *b=&ts_matrix_effect_at(c,j)->modulation;
            for(unsigned n=0;n<b->map_count;++n)if(a->map[m].target==b->map[n].target && a->map[m].child==b->map[n].child &&
                a->map[m].type==b->map[n].type && a->map[m].field==b->map[n].field && a->map[m].patch==b->map[n].patch)return 0;
        }
    }
    return 1;
}
void ts_mod_parameter_name(const TsMatrixEffectControls *c,uint32_t child,unsigned field,char *s,size_t size)
{
    if(!child && c && ts_act_program(c->type) && (field<3 || act_knob(c,field)>=0)){
        const TsAct *p=ts_act(c->act);
        snprintf(s,size,"%s",p?p->control[field<3?(int)field:3+act_knob(c,field)]:"");return;
    }
    if(!child && act_knob(c,field)>=0){
        snprintf(s,size,"%s",ts_act_label(c->type,act_knob(c,field)));return;
    }
    if(field>=TS_MOD_SUNVOX){
        TsSunVoxParameter p;
        if(mod_sun_parameter(c,child,field,&p))snprintf(s,size,"%02u %.16s",field-TS_MOD_SUNVOX+1,p.name);
        else snprintf(s,size,"UNAVAILABLE");
        return;
    }
    if(c->type==TS_MATRIX_FX_MODULATOR && field>=TS_MOD_RATE && field<TS_MOD_RATE+TS_MOD_LANES){
        snprintf(s,size,"RATE %02u",field-TS_MOD_RATE+1);return;
    }
    if(field==TS_MOD_MIX){snprintf(s,size,c->type==TS_MATRIX_FX_MODULATOR?"INFLUENCE":"MIX");return;}
    if(field==TS_MOD_GAIN){snprintf(s,size,"OUTPUT");return;}
    if(c->type==TS_MATRIX_FX_ORBIT && ts_mod_field_available(c,child,field)){
        snprintf(s,size,"%s",field==TS_MOD_ORBIT_MORPH?"A/B MORPH":
            ts_orbit_label(ts_orbit_preset(c->orbit.preset)->algorithm,field-TS_MOD_ORBIT+1));return;
    }
    if(!child && c->type==TS_MATRIX_FX_PARTIALS && field>=TS_MOD_PART_LEVEL && field<TS_MOD_PART_FADE+8){
        const char *label=field>=TS_MOD_PART_FADE?"FADE":field>=TS_MOD_PART_PAN?"PAN":"LEVEL";
        snprintf(s,size,"PARTIAL %u %s",1+(field-TS_MOD_PART_LEVEL)%8,label);return;
    }
    if(!child && c->type==TS_MATRIX_FX_PARTIALS && field>=TS_MOD_PAIR && field<TS_MOD_PAIR+4){
        snprintf(s,size,"SING PAIR %u",1+field-TS_MOD_PAIR);return;
    }
    if(!child && ts_matrix_voice(c->type) && field<3){
        snprintf(s,size,"%s",ts_matrix_voice_label(c->type,field));return;
    }
    if(!child && c->type==TS_MATRIX_FX_NEGATIVE_SPACE && field<3){
        snprintf(s,size,"%s",((const char*[]){"RESOLUTION","DECAY","EROSION"})[field]);return;
    }
    if(!child && c->type==TS_MATRIX_FX_ATTRACTION && field<3){
        snprintf(s,size,"%s",((const char*[]){"STRENGTH","GLIDE","MIN GAP"})[field]);return;
    }
    int at=child_at(c,child),type=child && at>=0?c->board.slot[at].type:native_type(c->type);
    if(type==TS_SISTER_FX_FILTER && field>=TS_MOD_FILTER && field<TS_MOD_FILTER+TS_CF_COUNT) {
        const char *names[]={"ROUTE","L MODEL","L MODE","L CUTOFF","L RESONANCE","L DRIVE","L HIGH PASS","L HP RES","L TRIM",
            "R MODEL","R MODE","R CUTOFF","R RESONANCE","R DRIVE","R HIGH PASS","R HP RES","R TRIM","SPREAD","LFO RATE","LFO DEPTH","LFO PHASE","ENV AMOUNT","ENV ATTACK","ENV RELEASE","FOCUS"};
        snprintf(s,size,"%s",names[field-TS_MOD_FILTER]);
    } else if(!child && c->type==TS_MATRIX_FX_META && field>=TS_MOD_MACRO && field<TS_MOD_MORPH)snprintf(s,size,"%s",c->meta.label[field-TS_MOD_MACRO]);
    else if(!child && c->type==TS_MATRIX_FX_META && field==TS_MOD_MORPH)snprintf(s,size,"A/B MORPH");
    else if(!child && c->type==TS_MATRIX_FX_COMPRESSOR && field>=TS_MOD_COMP && field<TS_MOD_COMP+5)
        snprintf(s,size,"%s",(const char*[]){"THRESHOLD","RATIO","ATTACK","RELEASE","OUTPUT"}[field-TS_MOD_COMP]);
    else snprintf(s,size,"%s",type && field<3?ts_meta_parameter_name(type,field):"UNAVAILABLE");
}
void ts_mod_parameter_value(const TsMatrixEffectControls *c,uint32_t child,unsigned field,float value,char *s,size_t size)
{
    if(c && !child && ts_act_program(c->type) && (field<3 || act_knob(c,field)>=0)){
        ts_act_format(ts_act(c->act),field<3?(int)field:act_knob(c,field)+3,value,s,size);return;
    }
    if(c && !child && c->type==TS_MATRIX_FX_HEAD && field==TS_MOD_B){
        snprintf(s,size,"%+.2fx",4*value-2);return;
    }
    if(c && !child && c->type==TS_MATRIX_FX_HEAD && field==TS_MOD_C){
        snprintf(s,size,"%.3f s",.025+14.975*value*value);return;
    }
    if(c && !child && c->type==TS_MATRIX_FX_BUFFER && field<3){
        if(field==TS_MOD_C)snprintf(s,size,"%.2f s",.05+59.95*value*value);
        else snprintf(s,size,"%.0f%%",value*(field==TS_MOD_A?200:98));
        return;
    }
    if(c && !child && c->type==TS_MATRIX_FX_MODULATOR && field>=TS_MOD_RATE && field<TS_MOD_RATE+TS_MOD_LANES){
        snprintf(s,size,"%.2fx",exp2f(4*value-2));return;
    }
    if(c && c->type==TS_MATRIX_FX_ORBIT && field>=TS_MOD_ORBIT && field<TS_MOD_ORBIT_MORPH &&
       ts_mod_field_available(c,child,field)){
        ts_orbit_format(s,size,ts_orbit_preset(c->orbit.preset)->algorithm,field-TS_MOD_ORBIT+1,value);return;
    }
    if(c && !child && c->type==TS_MATRIX_FX_NEGATIVE_SPACE && field==1){
        snprintf(s,size,"%.3f s",ts_negative_decay(value));return;
    }
    if(c && !child && c->type==TS_MATRIX_FX_ATTRACTION && (field==1 || field==2)){
        snprintf(s,size,field==1?"%.2f s":"%.2f Hz",field==1?fmaxf(.1f,60*value):5*value);return;
    }
    if(field==TS_MOD_GAIN)snprintf(s,size,"%+.1f dB",value*24-12);
    else if(field==TS_MOD_FILTER+TS_CF_L_CUT || field==TS_MOD_FILTER+TS_CF_R_CUT || field==TS_MOD_FILTER+TS_CF_L_HP || field==TS_MOD_FILTER+TS_CF_R_HP) {
        float hz=ts_character_filter_cutoff(value);if(hz>=1000)snprintf(s,size,"%.2f kHz",hz/1000);else snprintf(s,size,"%.0f Hz",hz);
    } else snprintf(s,size,"%.1f%%",value*100);
}
float ts_mod_parameter_normalized(const TsMatrixEffectControls *c,const TsModMap *m)
{
    unsigned f=m->field;
    if(!m->child && act_knob(c,f)>=0)return c->knob[act_knob(c,f)]*.01f;
    if(f>=TS_MOD_SUNVOX){
        const TsSunVoxControls *s=mod_sun(c,m->child);
        if(!s || f>=TS_MOD_FIELDS || s->patch!=m->patch)return 0;
        int x=s->value[f-TS_MOD_SUNVOX];return x<0?m->initial:x/32768.f;
    }
    if(m->child){int at=child_at(c,m->child);if(at<0)return 0;const TsSisterFxSlotControls *s=&c->board.slot[at];
        if(f==TS_MOD_MIX)return s->mix;if(f==TS_MOD_GAIN)return (s->gain_db+12)/24;
        if(f>=TS_MOD_FILTER)return s->filter.value[f-TS_MOD_FILTER];return f==0?s->parameter_a:f==1?s->parameter_b:s->parameter_c;}
    if(c->type==TS_MATRIX_FX_MODULATOR && f>=TS_MOD_RATE && f<TS_MOD_RATE+TS_MOD_LANES)return .5f;
    if(c->type==TS_MATRIX_FX_ORBIT && f>=TS_MOD_ORBIT && f<=TS_MOD_ORBIT_MORPH)
        return f==TS_MOD_ORBIT_MORPH?c->orbit.morph:c->orbit.a[f-TS_MOD_ORBIT];
    if(f==TS_MOD_MIX)return c->mix;if(f==TS_MOD_GAIN)return (c->gain_db+12)/24;
    if(f>=TS_MOD_PART_FADE && f<TS_MOD_PART_FADE+8)return c->tuning.fade[f-TS_MOD_PART_FADE]/100.f;
    if(f>=TS_MOD_PART_PAN && f<TS_MOD_PART_PAN+8)return (100+c->tuning.pan[f-TS_MOD_PART_PAN])/200.f;
    if(f>=TS_MOD_PART_LEVEL && f<TS_MOD_PART_LEVEL+8)return c->tuning.weight[f-TS_MOD_PART_LEVEL]/100.f;
    if(f>=TS_MOD_PAIR && f<TS_MOD_PAIR+4)return c->tuning.pair[f-TS_MOD_PAIR];
    if(f>=TS_MOD_COMP)return ts_compressor_normalized(&c->compressor,f-TS_MOD_COMP);
    if(f==TS_MOD_MORPH)return c->meta.morph;
    if(f>=TS_MOD_MACRO){unsigned i=f-TS_MOD_MACRO;return c->meta.scene_mode && c->meta.captured==3?c->meta.scene[0][i]+(c->meta.scene[1][i]-c->meta.scene[0][i])*c->meta.morph:c->meta.macro[i];}
    if(f>=TS_MOD_FILTER)return c->filter.value[f-TS_MOD_FILTER];return f==0?c->a:f==1?c->b:c->c;
}
int ts_mod_apply(TsMatrixEffectControls *c,const TsModMap *m,float value)
{
    if(!ts_mod_matches(c,m))return 0;
    unsigned f=m->field;float v=fmaxf(0,fminf(1,value));
    if(!m->child && act_knob(c,f)>=0){c->knob[act_knob(c,f)]=(uint8_t)lroundf(v*100);return 1;}
    if(c->type==TS_MATRIX_FX_MODULATOR && f>=TS_MOD_RATE && f<TS_MOD_RATE+TS_MOD_LANES){
        TsModLane *l=&c->modulation.lane[f-TS_MOD_RATE];
        float factor=exp2f(2-4*v);
        l->seconds*=factor;l->beats*=factor;return 1;
    }
    if(f>=TS_MOD_SUNVOX){
        TsSunVoxControls *s=m->child?&c->board.slot[child_at(c,m->child)].sunvox:&c->sunvox;
        s->value[f-TS_MOD_SUNVOX]=(int)lroundf(v*32768);
        return 1;
    }
    if(m->child) {
        TsSisterFxSlotControls *s=&c->board.slot[child_at(c,m->child)];
        if(f==TS_MOD_MIX)s->mix=v;else if(f==TS_MOD_GAIN)s->gain_db=v*24-12;
        else if(f>=TS_MOD_FILTER)s->filter.value[f-TS_MOD_FILTER]=v;
        else {if(f==0)s->parameter_a=v;if(f==1)s->parameter_b=v;if(f==2)s->parameter_c=v;
            /* A moving external assignment takes precedence over a captured
               transient/grain state, without changing the authored state. */
            if(s->type==TS_SISTER_FX_TRANSIENT)s->transient_states.selected=0;
            if(s->type==TS_SISTER_FX_GRAIN)s->grain_states.selected=0;}
    } else if(f==TS_MOD_MIX)c->mix=v;
    else if(f==TS_MOD_GAIN)c->gain_db=v*24-12;
    else if(c->type==TS_MATRIX_FX_ORBIT && f==TS_MOD_ORBIT_MORPH)c->orbit.morph=v;
    else if(c->type==TS_MATRIX_FX_ORBIT && f>=TS_MOD_ORBIT && f<TS_MOD_ORBIT_MORPH)c->orbit.a[f-TS_MOD_ORBIT]=v;
    else if(f>=TS_MOD_PART_FADE && f<TS_MOD_PART_FADE+8)c->tuning.fade[f-TS_MOD_PART_FADE]=(uint8_t)lroundf(100*v);
    else if(f>=TS_MOD_PART_PAN && f<TS_MOD_PART_PAN+8)c->tuning.pan[f-TS_MOD_PART_PAN]=(int)lroundf(200*v)-100;
    else if(f>=TS_MOD_PART_LEVEL && f<TS_MOD_PART_LEVEL+8)c->tuning.weight[f-TS_MOD_PART_LEVEL]=(uint8_t)lroundf(100*v);
    else if(f>=TS_MOD_PAIR && f<TS_MOD_PAIR+4)c->tuning.pair[f-TS_MOD_PAIR]=v;
    else if(f>=TS_MOD_COMP)ts_compressor_set_normalized(&c->compressor,f-TS_MOD_COMP,v);
    else if(f==TS_MOD_MORPH){c->meta.morph=v;c->meta.scene_mode=1;}
    else if(f>=TS_MOD_MACRO)ts_meta_macro_set(&c->meta,f-TS_MOD_MACRO,v);
    else if(f>=TS_MOD_FILTER)c->filter.value[f-TS_MOD_FILTER]=v;
    else {if(f==0)c->a=v;if(f==1)c->b=v;if(f==2)c->c=v;c->transient_states.selected=0;}
    return 1;
}
