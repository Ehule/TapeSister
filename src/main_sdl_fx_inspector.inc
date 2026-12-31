/* One paged inspector for added effects and fixed processor controls. */
enum { FX_INSPECT_MAX=1024 };
static TsSpectralRecipe sp_tuning_recipe(void);
/* Keep the drag IDs below the macro gesture range. */
#define FX_INSPECT_ROWS SDL_clamp((FX_BOTTOM-FX_INSPECT_FIRST-84)/TS_UI_PARAMETER_WRAPPED_HEIGHT,1,16)
#define FX_INSPECT_FIRST (FX_TOP+112+(mx_effect_slot()>=0 && fx_inspector_width()<202?34:0))
#define FX_INSPECT_PAGER (FX_BOTTOM-76)
#define FX_INSPECT_ACTION (FX_BOTTOM-38)
static TsUiRect fx_inspector_replace_rect(void)
{return ts_ui_control_rect(fx_inspector_x()+(fx_inspector_width()<202?0:98),FX_TOP+62+(fx_inspector_width()<202?34:0),"REPLACE",2,0);}
enum { FX_CONTROL_ORBIT,FX_CONTROL_AUTOPAN,FX_CONTROL_EFFECT, FX_CONTROL_MACRO, FX_CONTROL_SUNVOX, FX_CONTROL_FILTER,
    FX_CONTROL_POWER, FX_CONTROL_VOICE, FX_CONTROL_TUNING, FX_CONTROL_ACT, FX_CONTROL_EXTERNAL, FX_CONTROL_EQ, FX_CONTROL_EQ_SOLO,
    FX_CONTROL_LIMITER, FX_CONTROL_COMPRESSOR, FX_CONTROL_PARAMETER,
    FX_CONTROL_INTEGER, FX_CONTROL_BYTE, FX_CONTROL_HEADROOM, FX_CONTROL_BOARD_MODE,
    FX_CONTROL_EQ_MODE, FX_CONTROL_PROGRAM_DIAL };
typedef struct {
    int kind,index,field,steps;size_t offset;
    float value,reset;char label[192];
} FxInspectorControl;
static struct { FxInspectorControl control[FX_INSPECT_MAX];int count,node,slot; } fx_inspector;
static FxInspectorControl *fx_control(int kind,int index,int field,float value,float reset,int steps,const char *label)
{
    if(fx_inspector.count==FX_INSPECT_MAX)return NULL;
    FxInspectorControl *c=&fx_inspector.control[fx_inspector.count++];
    *c=(FxInspectorControl){.kind=kind,.index=index,.field=field,.value=SDL_clamp(value,0,1),.reset=reset,.steps=steps};
    snprintf(c->label,sizeof(c->label),"%s",label);return c;
}
static void fx_eq_mode_controls(const TsMasterEqControls *c,int slot)
{
    fx_control(FX_CONTROL_EQ_MODE,slot,0,c->mode,0,1,
        c->mode==TS_EQ_PROGRAM?"MODE PROGRAM EQ":"MODE FIVE BAND");
    if(c->mode!=TS_EQ_PROGRAM)return;
    for(int i=0;i<TS_PROGRAM_COUNT;++i) {
        char label[40];
        int count=ts_program_eq_detents(i);
        ts_program_eq_label(label,sizeof(label),i,c->program[i]);
        fx_control(FX_CONTROL_PROGRAM_DIAL,slot,i,c->program[i]/ts_program_eq_max(i),
            0,count?count-1:0,label);
    }
}
static void fx_integer(const TsSisterParameters *p,const TsSisterParameters *defaults,size_t offset,int maximum,const char *name)
{
    int value=0,reset=0;char label[160];memcpy(&value,(const char *)p+offset,sizeof(value));memcpy(&reset,(const char *)defaults+offset,sizeof(reset));
    if(offset==offsetof(TsSisterParameters,prism.mode))snprintf(label,sizeof(label),"%s %s",name,ts_prism_mode_name(value));
    else if(offset==offsetof(TsSisterParameters,prism.input_shape) || offset==offsetof(TsSisterParameters,prism.output_shape))snprintf(label,sizeof(label),"%s %s",name,ts_prism_shape_name(value));
    else if(offset==offsetof(TsSisterParameters,fx.fallout.noise_type))snprintf(label,sizeof(label),"%s %s",name,ts_sister_fallout_noise_type_name(value));
    else if(maximum==1)snprintf(label,sizeof(label),"%s %s",name,value?"ON":"OFF");
    else snprintf(label,sizeof(label),"%s %d",name,value);
    FxInspectorControl *c=fx_control(FX_CONTROL_INTEGER,0,0,value/(float)maximum,reset/(float)maximum,maximum,label);
    if(c)c->offset=offset;
}
#define FX_INT(member,maximum,label) fx_integer(p,&defaults,offsetof(TsSisterParameters,member),maximum,label)
static void fx_parameter(const TsSisterParameters *p,const TsSisterParameters *defaults,int parameter,const char *name)
{
    float value=sister_parameter_normalized(p,parameter);char label[192];
    snprintf(label,sizeof(label),"%s %.1f%%",name?name:sister_parameter_name(parameter),value*100);
    if(parameter==TS_DARK_PARAM_MODE)snprintf(label,sizeof(label),"MEMORY %s",p->memory_mode==TS_SISTER_MEMORY_DARK?"DARK MATTER":"TAPE");
    else if(parameter==TS_DARK_PARAM_ALGORITHM)snprintf(label,sizeof(label),"ALGORITHM %s",ts_dark_matter_algorithm_name(p->dark.algorithm));
    else if(parameter==TS_DARK_PARAM_SIZE)snprintf(label,sizeof(label),"SIZE %s",ts_dark_matter_size_name(p->dark.size));
    else if(parameter==TS_SISTER_UI_PARAM_FILTER_TYPE)snprintf(label,sizeof(label),"FILTER %s",ts_sister_filter_type_name(p->filter_type));
    else if(parameter==TS_SISTER_UI_PARAM_PRISM_LENSES)snprintf(label,sizeof(label),"LENSES %d",p->prism.lenses);
    else if(parameter==TS_SISTER_UI_PARAM_PRISM_OCTAVE)snprintf(label,sizeof(label),"OCTAVE %+d",p->prism.group_octave);
    else if(parameter==TS_SISTER_UI_PARAM_BUFFER_SECONDS)snprintf(label,sizeof(label),"BUFFER %.0f S",p->buffer_seconds);
    fx_control(FX_CONTROL_PARAMETER,0,parameter,value,sister_parameter_normalized(defaults,parameter),0,label);
}
static float fx_sunvox_value(const TsSunVoxControls *c,int at,const TsSunVoxParameter *p)
{return c->value[at]>=0?c->value[at]/32768.f:p->maximum==p->minimum?0:(p->initial-p->minimum)/(float)(p->maximum-p->minimum);}
static void fx_sunvox_label(char *label,size_t size,const TsSunVoxParameter *p,float value)
{
    int raw=p->minimum+(int)lroundf(value*(p->maximum-p->minimum));
    if(p->discrete && strchr(p->unit,';')) {
        const char *option=p->unit;int n=raw-p->minimum;
        while(n-->0 && strchr(option,';'))option=strchr(option,';')+1;
        const char *end=strchr(option,';');
        snprintf(label,size,"%s: %.*s",p->name,(int)(end?end-option:strlen(option)),option);
    } else snprintf(label,size,"%s: %d %s",p->name,raw+p->offset,p->unit);
}
static void fx_utility_open(const TsMatrixEffectControls *c);
static int fx_act_visible(void)
{return fx_canvas.popup==FX_ACT_PANEL;}
static void fx_act_open(uint32_t id)
{
    matrix_window.effect_open=id;matrix_window.dirty=1;matrix_window.drag=0;
    fx_canvas.popup=FX_ACT_PANEL;
}
static void fx_act_label(const TsMatrixEffectControls *c,int i,char *label,size_t size)
{
    int t=c->type,k=c->knob[i];
    if(ts_act_program(t)){ts_act_format(ts_act(c->act),i+3,k*.01f,label,size);return;}
    const char *name=ts_act_label(t,i);
    if(ts_act_steps(t,i)==1)snprintf(label,size,"%s  %s",name,k?"ON":"OFF");
    else if(t==TS_MATRIX_FX_KAFKA && (i==K_RATE2 || i==K_RATE3))
        snprintf(label,size,"%s  %+.3fX",name,ts_sister_rate_value(k));
    else if(t==TS_MATRIX_FX_KAFKA && i==K_FILTER)
        snprintf(label,size,"%s  %s",name,ts_sister_filter_type_name((TsSisterFilterType)k));
    else if(t==TS_MATRIX_FX_KAFKA && i==K_CUTOFF)
        snprintf(label,size,"%s  %.0f HZ",name,20*exp2f(.1f*k));
    else if(t==TS_MATRIX_FX_KAFKA && i==K_Q)snprintf(label,size,"Q  %.2f",.1+.05*k);
    else if(t==TS_MATRIX_FX_KAFKA && i==K_GAIN)snprintf(label,size,"%s  %+.1f DB",name,(k-50)*.4);
    else if(t==TS_MATRIX_FX_FLOP && i==F_LOOKUP)
        snprintf(label,size,"LOOKUP  %s",((const char*[]){"TRI","SAW","ISA","COS","SACO","COSA","CO","ICO"})[k]);
    else if(t==TS_MATRIX_FX_FLOP && i==F_MODE)
        snprintf(label,size,"%s",((const char*[]){"LOP","FLOP SMOOTH","FLOP SM ENV0","FLOP QUICK","FLOP QU ENV0","LLOOPP SMOOTH","LLOOPP QUICK"})[k]);
    else if(t==TS_MATRIX_FX_FLOP && i>=F_START_RAMP)snprintf(label,size,"%s  %.0f MS",name,2+.2*k*k);
    else snprintf(label,size,"%s  %d%%",name,k);
}
static int fx_inspector_build(void)
{
    MatrixWindow *w=&matrix_window;int slot=mx_effect_slot(),node=-1;char label[192];
    if(slot<0 && w->selection_count==1 && w->selection[0].kind==2)node=w->selection[0].index;
    uint64_t key=slot>=0?(UINT64_C(1)<<32)|ts_matrix_effect_at(&w->controls,slot)->id:(uint64_t)(node+1);
    if(key!=fx_canvas.inspector_key){fx_canvas.inspector_key=key;fx_canvas.inspector_page=0;}
    fx_inspector.count=0;fx_inspector.slot=slot;fx_inspector.node=node;
    if(slot>=0) {
        const TsMatrixEffectControls *c=ts_matrix_effect_at(&w->controls,slot);TsMatrixEffectControls defaults;
        ts_matrix_effect_default(&defaults,c->type,c->id);
        if(c->act)ts_act_setup(&defaults,c->act);
        if(c->type==TS_MATRIX_FX_ORBIT){
            ts_orbit_load(&defaults.orbit,&defaults.mix,c->orbit.preset);
            unsigned a=ts_orbit_preset(c->orbit.preset)->algorithm;
            snprintf(label,sizeof label,"A/B MORPH %.0f%%",100*c->orbit.morph);
            fx_control(FX_CONTROL_ORBIT,slot,0,c->orbit.morph,0,0,label);
            for(unsigned j=1;j<ts_orbit_count(a);j++){
                char value[32];ts_orbit_format(value,sizeof value,a,j,c->orbit.a[j-1]);
                snprintf(label,sizeof label,"A  %s %s",ts_orbit_label(a,j),value);
                fx_control(FX_CONTROL_ORBIT,slot,j,c->orbit.a[j-1],defaults.orbit.a[j-1],
                           a==TS_ORB_TREMOLO && j==6?6:0,label);
            }
        }else if(c->type==TS_MATRIX_FX_SUNVOX) {
            for(int i=0;i<ts_sunvox_parameter_count(&c->sunvox);++i) {
                TsSunVoxParameter p;if(!ts_sunvox_parameter(&c->sunvox,i,&p))continue;
                float v=fx_sunvox_value(&c->sunvox,i,&p);fx_sunvox_label(label,sizeof(label),&p,v);
                fx_control(FX_CONTROL_SUNVOX,slot,i,v,0,p.discrete?p.maximum-p.minimum:0,label);
            }
        } else if(c->type==TS_MATRIX_FX_META) {
            for(int i=0;i<4;++i) {
                float v=c->meta.scene_mode && c->meta.captured==3?c->meta.scene[0][i]+(c->meta.scene[1][i]-c->meta.scene[0][i])*c->meta.morph:c->meta.macro[i];
                snprintf(label,sizeof(label),"%s %.0f%%",c->meta.label[i],v*100);
                fx_control(FX_CONTROL_MACRO,slot,i,v,defaults.meta.macro[i],0,label);
            }
        } else if(c->type==TS_MATRIX_FX_AUTOPAN) {
            for(int i=3;i<TS_AP_COUNT;++i){ts_autopan_label(label,sizeof(label),i,c->autopan.value[i-3]);
                fx_control(FX_CONTROL_AUTOPAN,slot,i,c->autopan.value[i-3],defaults.autopan.value[i-3],ts_autopan_steps(i),label);}
        } else if(c->type==TS_MATRIX_FX_FILTER) {
            for(int i=0;i<TS_CF_COUNT;++i) {
                ts_character_filter_label(&c->filter,i,label,sizeof(label));
                int steps=i==TS_CF_ROUTE?2:i==TS_CF_L_MODEL || i==TS_CF_R_MODEL || i==TS_CF_L_MODE || i==TS_CF_R_MODE || i==TS_CF_FOCUS?1:0;
                fx_control(FX_CONTROL_FILTER,slot,i,c->filter.value[i],defaults.filter.value[i],steps,label);
            }
        }
        int first=c->type==TS_MATRIX_FX_META || c->type==TS_MATRIX_FX_FILTER || c->type==TS_MATRIX_FX_ORBIT?3:0;
        for(int i=first;i<mx_effect_controls(c);++i) {
            mx_effect_label(label,sizeof(label),c,i);
            fx_control(FX_CONTROL_EFFECT,slot,i,mx_effect_value(c,i),mx_effect_value(&defaults,i),c->type==TS_MATRIX_FX_SPECTRAL && i==2?1:0,label);
        }
        for(int i=0;i<ts_act_fields(c->type);i++){
            int steps=ts_act_steps(c->type,i);
            fx_act_label(c,i,label,sizeof label);
            fx_control(FX_CONTROL_ACT,slot,i,c->knob[i]/(float)steps,defaults.knob[i]/(float)steps,steps,label);
        }
        if(c->type==TS_MATRIX_FX_BEAUTY)for(int i=0;i<4;i++){
            int percent=c->line_time[i]?c->line_time[i]:100;
            float ms=((float[]){53,89,127,193})[i]*(.3f+1.7f*c->a)*percent*.01f;
            snprintf(label,sizeof label,"LOOP %d   %.1f MS",i+1,ms);
            fx_control(FX_CONTROL_VOICE,slot,i,(percent-50)/74.f,50.f/74,74,label);
        }
        if(c->type==TS_MATRIX_FX_STRING)
            fx_control(FX_CONTROL_VOICE,slot,4,c->hit_exciter,0,1,c->hit_exciter?"FOLLOW HITS ON":"FOLLOW HITS OFF");
        if(c->type==TS_MATRIX_FX_PARTIALS || c->type==TS_MATRIX_FX_CHORD_GRAIN){
            const TsVoiceTuning *t=&c->tuning,*d=&defaults.tuning;
            fx_control(FX_CONTROL_TUNING,slot,0,t->custom,0,1,t->custom?"TUNING CUSTOM":"TUNING PRESET");
            fx_control(FX_CONTROL_TUNING,slot,21,0,0,1,"SNAP TO SPECTRAL");
            if(c->type==TS_MATRIX_FX_PARTIALS)for(int i=0;i<4;i++){
                snprintf(label,sizeof(label),"SING PAIR %d   %.0f%%",i+1,t->pair[i]*100);
                fx_control(FX_CONTROL_TUNING,slot,17+i,t->pair[i],0,0,label);
            }
            if(t->custom)for(int i=0;i<8;i++){
                snprintf(label,sizeof(label),"%d   PITCH %+d ST",i+1,t->pitch[i]);
                fx_control(FX_CONTROL_TUNING,slot,1+2*i,(24+t->pitch[i])/60.f,(24+d->pitch[i])/60.f,60,label);
                snprintf(label,sizeof(label),"%d   %s %u",i+1,c->type==TS_MATRIX_FX_PARTIALS?"LEVEL":"WEIGHT",t->weight[i]);
                fx_control(FX_CONTROL_TUNING,slot,2+2*i,t->weight[i]/100.f,d->weight[i]/100.f,100,label);
                if(c->type==TS_MATRIX_FX_PARTIALS){
                    snprintf(label,sizeof(label),"%d   PAN %+d",i+1,t->pan[i]);
                    fx_control(FX_CONTROL_TUNING,slot,22+i,(100+t->pan[i])/200.f,(100+d->pan[i])/200.f,200,label);
                    snprintf(label,sizeof(label),"%d   FADE %.2fX",i+1,exp2f((t->fade[i]-50)*.04f));
                    fx_control(FX_CONTROL_TUNING,slot,30+i,t->fade[i]/100.f,.5f,100,label);
                }
            }
        }
        if(c->type==TS_MATRIX_FX_EQ)fx_eq_mode_controls(&c->eq,slot);
        if(c->type==TS_MATRIX_FX_COMPRESSOR)fx_control(FX_CONTROL_EXTERNAL,slot,0,c->compressor.external,0,1,c->compressor.external?"SIDECHAIN EXTERNAL":"SIDECHAIN INTERNAL");
        if(c->type==TS_SISTER_FX_TRANSIENT) {
            snprintf(label,sizeof(label),"POWER %uX",1+c->transient_power);
            fx_control(FX_CONTROL_POWER,slot,0,c->transient_power/3.f,0,3,label);
        }
    } else {
        const FxProcessorState *f=&w->fixed;const TsSisterParameters *p=&f->parameters;
        static TsSisterParameters defaults;static unsigned defaults_rate;
        if(defaults_rate!=w->sample_rate){ts_sister_parameters_default(&defaults,w->sample_rate);defaults_rate=w->sample_rate;}
        if(node==TS_MATRIX_EQ) {
            if(w->live_eq.mode==TS_EQ_FIVE_BAND) {
                TsMasterEqControls flat;ts_master_eq_default(&flat);

                for(int b=0;b<TS_MASTER_EQ_BANDS;++b)for(int k=0;k<5;++k) {
                    const TsEqBand *q=&w->live_eq.band[b];float v=k==0?q->enabled:k==1?q->type/(float)(TS_EQ_TYPE_COUNT-1):ts_master_eq_normalized(q,k-2,w->sample_rate);
                    float reset=k==0?flat.band[b].enabled:k==1?flat.band[b].type/(float)(TS_EQ_TYPE_COUNT-1):ts_master_eq_normalized(&flat.band[b],k-2,w->sample_rate);
                    if(k==0)snprintf(label,sizeof(label),"BAND %d %s",b+1,q->enabled?"ON":"OFF");
                    else if(k==1)snprintf(label,sizeof(label),"BAND %d %s",b+1,ts_master_eq_type_name(q->type));
                    else if(k==2)snprintf(label,sizeof(label),"BAND %d FREQ %.0f HZ",b+1,q->frequency);
                    else if(k==3)snprintf(label,sizeof(label),"BAND %d GAIN %+.1f DB",b+1,q->gain_db);
                    else snprintf(label,sizeof(label),"BAND %d Q %.2f",b+1,q->q);
                    fx_control(FX_CONTROL_EQ,b,k,v,reset,k==0?1:k==1?TS_EQ_TYPE_COUNT-1:0,label);
                }
                snprintf(label,sizeof(label),"SOLO BAND %d (0 = ALL)",w->live_eq.solo_band);
                fx_control(FX_CONTROL_EQ_SOLO,0,0,w->live_eq.solo_band/(float)TS_MASTER_EQ_BANDS,0,TS_MASTER_EQ_BANDS,label);
            }
            fx_eq_mode_controls(&w->live_eq,-1);
        } else if(node==TS_MATRIX_LIMITER) {
            snprintf(label,sizeof(label),"CEILING %+.1f DB",f->ceiling);fx_control(FX_CONTROL_LIMITER,0,0,(f->ceiling+12)/12,11.f/12,0,label);
            snprintf(label,sizeof(label),"LOOKAHEAD %.2f MS",f->lookahead);fx_control(FX_CONTROL_LIMITER,0,1,logf(f->lookahead/.1f)/logf(100),.5f,0,label);
            snprintf(label,sizeof(label),"RELEASE %.1f MS",f->release);fx_control(FX_CONTROL_LIMITER,0,2,logf(f->release/10)/logf(200),logf(12)/logf(200),0,label);
        } else if(node==TS_MATRIX_COMPRESSOR) {
            TsMatrixEffectControls c={.type=TS_MATRIX_FX_COMPRESSOR,.compressor=w->compressor};TsCompressorControls d;ts_compressor_default(&d);
            for(int k=0;k<5;++k){mx_effect_label(label,sizeof(label),&c,k);fx_control(FX_CONTROL_COMPRESSOR,0,k,ts_compressor_normalized(&w->compressor,k),ts_compressor_normalized(&d,k),0,label);}
            fx_control(FX_CONTROL_EXTERNAL,-1,0,w->compressor.external,0,1,w->compressor.external?"SIDECHAIN EXTERNAL":"SIDECHAIN INTERNAL");
        } else if(node==TS_MATRIX_PRISM) {
            FX_INT(prism.mode,TS_PRISM_MODE_COUNT-1,"MODE");
            for(int i=TS_SISTER_UI_PARAM_PRISM_LENSES;i<=TS_SISTER_UI_PARAM_PRISM_SEQ_RATE;++i)fx_parameter(p,&defaults,i,NULL);
            FX_INT(prism.input_shape,TS_PRISM_SHAPE_COUNT-1,"INPUT SHAPE");FX_INT(prism.output_shape,TS_PRISM_SHAPE_COUNT-1,"OUTPUT SHAPE");
            FX_INT(prism.seq_enabled,1,"LENS SEQUENCE");
        } else if(node==TS_MATRIX_SISTER) {
            for(int i=TS_DARK_PARAM_MODE;i<TS_DARK_PARAM_END;++i)fx_parameter(p,&defaults,i,NULL);
            fx_parameter(p,&defaults,TS_MEMORY_PARAM_BLEND,"TAPE / DARK BLEND");fx_parameter(p,&defaults,TS_MEMORY_PARAM_FADE,"MODE FADE");
            for(int i=TS_SISTER_UI_PARAM_H1_LEVEL;i<=TS_SISTER_UI_PARAM_INPUT_GAIN;++i)fx_parameter(p,&defaults,i,NULL);
            for(int i=TS_SISTER_UI_PARAM_MONITOR_DRY;i<=TS_SISTER_UI_PARAM_BLEED;++i)fx_parameter(p,&defaults,i,NULL);
            fx_parameter(p,&defaults,TS_SISTER_UI_PARAM_BUFFER_SECONDS,NULL);
        } else if(node==TS_MATRIX_FALLOUT) {
            FX_INT(fx.fallout.noise_type,TS_SISTER_FALLOUT_NOISE_COUNT-1,"NOISE TYPE");
            FX_INT(fx.fallout.drop_enabled,1,"DROP");FX_INT(fx.fallout.pan_enabled,1,"PAN");FX_INT(fx.fallout.skip_enabled,1,"SKIP");
            FX_INT(fx.fallout.bit_enabled,1,"BITS");FX_INT(fx.fallout.pitch_enabled,1,"PITCH");
            for(int i=TS_SISTER_UI_PARAM_FALLOUT_MIX;i<=TS_SISTER_UI_PARAM_FALLOUT_RISE_INTENSITY;++i)fx_parameter(p,&defaults,i,NULL);
            fx_parameter(p,&defaults,TS_SISTER_UI_PARAM_FALLOUT_MASTER_TRANSITION,NULL);
        } else if(node==TS_MATRIX_BOARD) {
            fx_control(FX_CONTROL_BOARD_MODE,0,0,w->controls.board_insert,0,1,w->controls.board_insert?"MODE INSERT":"MODE SEND");
            fx_parameter(p,&defaults,TS_SISTER_UI_PARAM_FX_TRANSITION,NULL);fx_parameter(p,&defaults,TS_SISTER_UI_PARAM_MASTER_FX_TRANSITION,NULL);
            fx_parameter(p,&defaults,TS_SISTER_UI_PARAM_MASTER_FX_FEEDBACK,NULL);
            for(int i=0;i<p->fx.slot_count;++i) {
                const TsSisterFxSlotControls *s=&p->fx.slot[i];if(!s->type)continue;
                snprintf(label,sizeof(label),"SLOT %d %s",i+1,ts_sister_fx_type_name(s->type));
                fx_integer(p,&defaults,offsetof(TsSisterParameters,fx.slot)+i*sizeof(*s)+offsetof(TsSisterFxSlotControls,enabled),1,label);
                for(int k=0;k<5;++k) {
                    if(s->type==TS_SISTER_FX_FILTER && k>=1 && k<=3)continue;
                    if(s->type<=TS_SISTER_FX_DISTORTION && k==3)continue;
                    snprintf(label,sizeof(label),"SLOT %d %s",i+1,k==0?"OUTPUT":k==4?"MIX":ts_meta_parameter_name(s->type,k-1));fx_parameter(p,&defaults,TS_SISTER_UI_SLOT_PARAMETER(i,k),label);
                }
                if(s->type==TS_SISTER_FX_FILTER)for(int k=0;k<TS_CF_COUNT;++k) {
                    ts_character_filter_label(&s->filter,k,label,sizeof(label));fx_parameter(p,&defaults,TS_CF_MIDI_BASE+i*32+k,label);
                }
            }
        } else if(node==TS_MATRIX_MAIN) {
            const char *names[]={"HEADROOM AUTO","HEADROOM FLOAT","HEADROOM CLIP"};
            fx_control(FX_CONTROL_HEADROOM,0,0,w->controls.main_headroom/2.f,0,2,names[SDL_clamp(w->controls.main_headroom,0,2)]);
        }
    }
    fx_canvas.inspector_page=SDL_clamp(fx_canvas.inspector_page,0,SDL_max(0,(fx_inspector.count-1)/FX_INSPECT_ROWS));
    return fx_inspector.count;
}
#undef FX_INT
static int fx_inspector_enabled(void)
{
    const MatrixWindow *w=&matrix_window;
    if(fx_inspector.slot>=0)return ts_matrix_effect_at(&w->controls,fx_inspector.slot)->enabled;
    switch(fx_inspector.node) {
    case TS_MATRIX_EQ:return w->live_eq.enabled;
    case TS_MATRIX_LIMITER:return w->fixed.limiter_enabled;
    case TS_MATRIX_COMPRESSOR:return w->compressor.enabled;
    case TS_MATRIX_PRISM:return w->fixed.parameters.prism.enabled;
    case TS_MATRIX_BOARD:return w->fixed.parameters.fx.enabled;
    case TS_MATRIX_FALLOUT:return w->fixed.parameters.fx.fallout.enabled;
    default:return -1;
    }
}
static void fx_inspector_controls_paint(void)
{
    MatrixWindow *w=&matrix_window;char label[192];int slot=fx_inspector.slot;
    int x=fx_inspector_x(),width=fx_inspector_width();
    const TsMatrixEffectControls *c=slot>=0?ts_matrix_effect_at(&w->controls,slot):NULL;
    const char *title=c?(c->type==TS_MATRIX_FX_SUNVOX?ts_sunvox_name(&c->sunvox):c->type==TS_MATRIX_FX_META?c->meta.name:ts_matrix_effect_title(c)):ts_matrix_node_name(fx_inspector.node);
    uint32_t color=c?fx_color(c->type):FX_CABLE;
    fx_panel_text(x,FX_TOP+9,width+5,47,title,FX_FOCUS,2,2);
    int enabled=fx_inspector_enabled();
    if(fx_inspector.node==TS_MATRIX_EQ && w->eq_morph_owned)fx_button(x,FX_TOP+62,width,"STOP MORPH",1);
    else if(enabled>=0)fx_button(x,FX_TOP+62,ts_ui_control_width("BYPASS",2,0),enabled?"ACTIVE":"BYPASS",enabled);
    else fx_panel_text(x,FX_TOP+62,width,36,"PARAMETERS",FX_DIM,2,1);
    if(c){TsUiRect r=fx_inspector_replace_rect();fx_button(r.x,r.y,r.w,"REPLACE",0);}
    int start=fx_canvas.inspector_page*FX_INSPECT_ROWS;
    for(int row=0;row<FX_INSPECT_ROWS && start+row<fx_inspector.count;++row) {
        const FxInspectorControl *p=&fx_inspector.control[start+row];int y=FX_INSPECT_FIRST+row*TS_UI_PARAMETER_WRAPPED_HEIGHT;
        if(p->kind==FX_CONTROL_TUNING && p->field==21){
            fx_button(x,y+6,width,width<215?"SNAP SCALE":p->label,0);continue;
        }
        fx_panel_text(x,y,width,38,p->label,FX_TEXT,2,2);
        mx_rect(x,y+39,width,7,FX_EDGE);mx_rect(x,y+39,(int)(width*p->value),7,color);mx_rect(x+(int)((width-4)*p->value),y+36,4,13,FX_CABLE);
    }
    if(fx_inspector.count>FX_INSPECT_ROWS) {
        fx_button(x,FX_INSPECT_PAGER,56,"<",0);fx_button(x+width-56,FX_INSPECT_PAGER,56,">",0);
        snprintf(label,sizeof(label),"%d / %d",fx_canvas.inspector_page+1,(fx_inspector.count+FX_INSPECT_ROWS-1)/FX_INSPECT_ROWS);
        fx_panel_text(x+62,FX_INSPECT_PAGER+7,width-122,24,label,FX_DIM,1,1);
    }
    int flags=c && c->id==mx_voice_id?mx_voice_flags:0;
    if(c && c->type==TS_MATRIX_FX_UTILITY){
        fx_button(x,FX_INSPECT_ACTION,width,c->act==83?"EDIT NOTE":"BROWSE ACTS",1);
    }else if(c && ts_act_fields(c->type)){
        fx_button(x,FX_INSPECT_ACTION,width,ts_act_program(c->type)?"OPEN ACT":c->type==TS_MATRIX_FX_KAFKA?"OPEN KAFKA2":"OPEN FLOP",1);
    }else if(c && c->type==TS_MATRIX_FX_BUFFER){
        int third=width/3;
        const char *cmd=c->act==101?(flags&1?"REC":"STOP"):(flags&1?"RUN":"HOLD");
        snprintf(label,sizeof label,"%s %dS",cmd,flags>>1);
        fx_button(x,FX_INSPECT_ACTION,third-2,label,flags&1);
        fx_button(x+third,FX_INSPECT_ACTION,third-2,"CLEAR",0);
        fx_button(x+2*third,FX_INSPECT_ACTION,third,"KEEP",0);
    }else if(c && c->type==TS_MATRIX_FX_HEAD){
        fx_panel_text(x,FX_INSPECT_ACTION,width,24,flags?"SHARED / LIVING BUFFER":"LOCAL / 2 SECOND LOOP",FX_FOCUS,2,1);
    }else if(c && c->type==TS_MATRIX_FX_MORPH){
        fx_button(x,FX_INSPECT_ACTION,width/2-2,"HOLD A",flags&1);
        fx_button(x+width/2+2,FX_INSPECT_ACTION,width/2-2,"HOLD B",flags&2);
    }else if(c && c->type==TS_MATRIX_FX_BEAST){
        int third=width/3;
        fx_button(x,FX_INSPECT_ACTION,third-2,"LOAD",0);
        fx_button(x+third,FX_INSPECT_ACTION,third-2,"HOLD",flags&1);
        fx_button(x+2*third,FX_INSPECT_ACTION,third,"KEEP",0);
    }else if(c && (c->type==TS_MATRIX_FX_STRING || c->type==TS_MATRIX_FX_BEAUTY)){
        fx_button(x,FX_INSPECT_ACTION,width,c->type==TS_MATRIX_FX_STRING?"PLUCK":"CLEAR TAIL",0);
    }else if(c && (c->type==TS_MATRIX_FX_TILE_SCAN || c->type==TS_MATRIX_FX_SHUTTLE || c->type==TS_MATRIX_FX_WAVESET || c->type==TS_MATRIX_FX_CHORD_GRAIN)){
        fx_button(x,FX_INSPECT_ACTION,width-78,c->type==TS_MATRIX_FX_TILE_SCAN?"LOAD TILES":"LOAD TILE",0);
        fx_button(x+width-74,FX_INSPECT_ACTION,74,"LIVE",0);
    }else if(c && c->type==TS_MATRIX_FX_SUNVOX)fx_button(x,FX_INSPECT_ACTION,SDL_min(width,ts_ui_control_width("BROWSE SUNVOX",2,0)),"BROWSE SUNVOX",0);
    else if(c && c->type==TS_MATRIX_FX_PEDALBOARD)fx_button(x,FX_INSPECT_ACTION,SDL_min(width,ts_ui_control_width("OPEN BOARD",2,0)),"OPEN BOARD",0);
    else if(c && c->type==TS_MATRIX_FX_COUNTERWEIGHT)fx_button(x,FX_INSPECT_ACTION,SDL_min(width,ts_ui_control_width("OPEN BOARD",2,0)),"OPEN BOARD",0);
    else if(c && c->type==TS_MATRIX_FX_ORBIT)fx_button(x,FX_INSPECT_ACTION,SDL_min(width,ts_ui_control_width("EDIT ORBIT",2,0)),"EDIT ORBIT",0);
    else if(c && c->type==TS_MATRIX_FX_NEGATIVE_SPACE)fx_button(x,FX_INSPECT_ACTION,SDL_min(width,ts_ui_control_width("EDIT CARVE",2,0)),"EDIT CARVE",0);
    else if(c && c->type==TS_MATRIX_FX_ATTRACTION)fx_button(x,FX_INSPECT_ACTION,SDL_min(width,ts_ui_control_width("EDIT ATTRACTION",2,0)),"EDIT ATTRACTION",0);
    else if(c && c->type==TS_MATRIX_FX_SPECTRAL)fx_button(x,FX_INSPECT_ACTION,SDL_min(width,ts_ui_control_width("OPEN SPECTRAL",2,0)),"OPEN SPECTRAL",0);
    else if(c && c->type==TS_MATRIX_FX_FERRITE)fx_button(x,FX_INSPECT_ACTION,SDL_min(width,ts_ui_control_width("EDIT FERRITE",2,0)),"EDIT FERRITE",0);
    else if(c && c->type==TS_MATRIX_FX_META)fx_button(x,FX_INSPECT_ACTION,SDL_min(width,ts_ui_control_width("OPEN CHAIN",2,0)),"OPEN CHAIN",0);
    else fx_panel_text(x,FX_INSPECT_ACTION,width,32,"Wheel: edit / Shift: fine / RMB: reset",FX_DIM,1,2);
}
static void fx_inspector_set(const FxInspectorControl *control,float value,int reset,int wheel,
    SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui)
{
    MatrixWindow *w=&matrix_window;if(!mx_editable())return;
    float v=SDL_clamp(reset?control->reset:value,0,1);
    if(control->steps)v=roundf(v*control->steps)/control->steps;
    int kind=control->kind,k=control->field,at=control->index;
    if(kind==FX_CONTROL_SUNVOX) {
        TsSunVoxParameter p;
        if(!ts_sunvox_parameter(&ts_matrix_effect_at(&w->controls,at)->sunvox,k,&p) || p.maximum==p.minimum)return;
    }
    if(kind==FX_CONTROL_HEADROOM || kind==FX_CONTROL_BOARD_MODE) {
        if(kind==FX_CONTROL_HEADROOM)w->controls.main_headroom=(int)lroundf(v*2);else w->controls.board_insert=v>=.5f;
        mx_commit_controls(device,audio,ui);return;
    }
    int program_edit=kind==FX_CONTROL_EQ_MODE || kind==FX_CONTROL_PROGRAM_DIAL;
    if((kind<=FX_CONTROL_EXTERNAL || program_edit) && at>=0) {
        TsMatrixEffectControls copy=*ts_matrix_effect_at(&w->controls,at),*c=&copy;
        if(program_edit) {
            if(c->type!=TS_MATRIX_FX_EQ)return;
            if(kind==FX_CONTROL_EQ_MODE)c->eq.mode=(int)lroundf(v);
            else ts_program_eq_set(&c->eq,k,v*ts_program_eq_max(k));
        }else if(kind==FX_CONTROL_ORBIT){
            if(!k)c->orbit.morph=v;
            else c->orbit.a[k-1]=v;
        }else if(kind==FX_CONTROL_EFFECT)mx_effect_value_set(c,k,v);
        else if(kind==FX_CONTROL_MACRO)ts_meta_macro_set(&c->meta,k,v);
        else if(kind==FX_CONTROL_SUNVOX)c->sunvox.value[k]=reset?-1:(int)lroundf(v*32768);
        else if(kind==FX_CONTROL_AUTOPAN)c->autopan.value[k-3]=v;
        else if(kind==FX_CONTROL_FILTER)ts_character_filter_set(&c->filter,k,v);
        else if(kind==FX_CONTROL_ACT && k>=0 && k<ts_act_fields(c->type)){
            if(c->type==TS_MATRIX_FX_FLOP && k==F_END && c->knob[k]!=(v>=.5f))
                c->b=c->knob[k]?fmaxf(0,c->b-c->a):fminf(1,c->a+c->b);
            c->knob[k]=(uint8_t)lroundf(v*ts_act_steps(c->type,k));
        }
        else if(kind==FX_CONTROL_VOICE){
            if(k==4 && c->type==TS_MATRIX_FX_STRING)c->hit_exciter=v>=.5f;
            else if(k>=0 && k<4 && c->type==TS_MATRIX_FX_BEAUTY)
                c->line_time[k]=reset?0:(uint8_t)(50+lroundf(74*v));
            else return;
        }
        else if(kind==FX_CONTROL_TUNING){
            if(c->type!=TS_MATRIX_FX_PARTIALS && c->type!=TS_MATRIX_FX_CHORD_GRAIN)return;
            if(!k)c->tuning.custom=v>=.5f;
            else if(k>=17 && k<21)c->tuning.pair[k-17]=v;
            else if(k==21){
                TsSpectralRecipe scale=sp_tuning_recipe();
                if(!ts_voice_snap_scale(c,scale.mask,scale.root))return;
                snprintf(w->status,sizeof w->status,"PITCHES FITTED TO SPECTRAL / %s",
                         c->type==TS_MATRIX_FX_PARTIALS?"ROOT AND NOTES":"TILE ASSUMED AT SCALE ROOT");
            }
            else if(k>=22 && k<30)c->tuning.pan[k-22]=(int)lroundf(200*v)-100;
            else if(k>=30 && k<38)c->tuning.fade[k-30]=(uint8_t)lroundf(100*v);
            else if(k>=1 && k<=16){
                if(k&1)c->tuning.pitch[(k-1)/2]=(int)lroundf(60*v)-24;
                else c->tuning.weight[(k-1)/2]=(int)lroundf(100*v);
            }
        }
        else if(kind==FX_CONTROL_POWER)c->transient_power=(uint8_t)lroundf(v*3);
        else if(kind==FX_CONTROL_EXTERNAL)c->compressor.external=v>=.5f;
        if(!ts_fx_set(&w->controls,at,c))return;
        mx_commit_controls(device,audio,ui);return;
    }
    if(device)SDL_LockAudioDevice(device);
    FxProcessorState next;mx_processor_read(audio,&next);
    if((kind==FX_CONTROL_EQ || kind==FX_CONTROL_EQ_SOLO || program_edit) && w->eq_morph_owned) {
        if(device)SDL_UnlockAudioDevice(device);
        snprintf(w->status,sizeof(w->status),"EQ MORPH OWNS THIS CURVE / CLICK STOP MORPH TO HOLD IT AND EDIT.");return;
    }
    if(kind==FX_CONTROL_EQ_MODE)next.eq.mode=(int)lroundf(v);
    else if(kind==FX_CONTROL_PROGRAM_DIAL)ts_program_eq_set(&next.eq,k,v*ts_program_eq_max(k));
    else if(kind==FX_CONTROL_EQ) {
        TsEqBand *b=&next.eq.band[at];
        if(k==0)b->enabled=v>=.5f;else if(k==1)b->type=(int)lroundf(v*(TS_EQ_TYPE_COUNT-1));
        else ts_master_eq_set_normalized(b,k-2,v,w->sample_rate);
    } else if(kind==FX_CONTROL_EQ_SOLO)next.eq.solo_band=(int)lroundf(v*TS_MASTER_EQ_BANDS);
    else if(kind==FX_CONTROL_LIMITER) {
        if(k==0)next.ceiling=-12+12*v;else if(k==1)next.lookahead=.1f*powf(100,v);else next.release=10*powf(200,v);
    } else if(kind==FX_CONTROL_COMPRESSOR || kind==FX_CONTROL_EXTERNAL) {
        TsCompressorControls c=audio->sister.compressor.controls;
        if(kind==FX_CONTROL_EXTERNAL)c.external=v>=.5f;else ts_compressor_set_normalized(&c,k,v);
        ts_compressor_set(&audio->sister.compressor,&c);w->compressor=ui->config.compressor=audio->sister.compressor.controls;
    } else if(kind==FX_CONTROL_PARAMETER || kind==FX_CONTROL_INTEGER || kind==FX_CONTROL_BYTE) {
        int allowed=1;
        if(fx_inspector.node==TS_MATRIX_PRISM && audio->sister.prism.matrix.active) {
            snprintf(w->status,sizeof(w->status),"PRISM MATRIX ACTIVE: EDIT ITS BANK LETTER OR STOP THE MATRIX TO EDIT LIVE CONTROLS.");allowed=0;
        }
        if(kind==FX_CONTROL_PARAMETER) {
            static TsSisterUiModel model;
            model.parameters=next.parameters;model.parameter_locks=audio->sister.parameter_locks;model.parameter_locks_high=audio->sister.parameter_locks_high;
            if(ts_sister_ui_parameter_locked(&model,k)) {
                snprintf(w->status,sizeof(w->status),"%s IS LOCKED IN ITS PROCESSOR EDITOR.",sister_parameter_name(k));allowed=0;
            }
            if(next.parameters.prism.morph_enabled &&
               ((k>=TS_SISTER_UI_PARAM_PRISM_LENSES && k<=TS_SISTER_UI_PARAM_PRISM_COLOR) ||
                k==TS_SISTER_UI_PARAM_PRISM_RATE || k==TS_SISTER_UI_PARAM_PRISM_OCTAVE)) {
                snprintf(w->status,sizeof(w->status),"PRISM MORPH ACTIVE: EDIT ITS CAPTURED STATE IN THE PRISM EDITOR.");allowed=0;
            }
            if(allowed) {
                if(wheel && !reset)v=sister_parameter_wheel_normalized(&next.parameters,k,wheel,(SDL_GetModState()&KMOD_SHIFT)!=0);
                sister_set_parameter(&next.parameters,k,v);
            }
        } else if(allowed) {
            int n=(int)lroundf(v*control->steps);
            if(kind==FX_CONTROL_BYTE)*((uint8_t *)&next.parameters+control->offset)=(uint8_t)n;
            else memcpy((char *)&next.parameters+control->offset,&n,sizeof(n));
        }
    }
    mx_processor_apply(audio,ui,&next);
    if(device)SDL_UnlockAudioDevice(device);
    w->dirty=1;
}
static void fx_inspector_toggle(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui)
{
    MatrixWindow *w=&matrix_window;if(!mx_editable())return;
    if(fx_inspector.slot>=0){TsMatrixEffectControls v=*ts_matrix_effect_at(&w->controls,fx_inspector.slot);v.enabled=!v.enabled;if(!ts_fx_set(&w->controls,fx_inspector.slot,&v))return;mx_commit_controls(device,audio,ui);return;}
    if(device)SDL_LockAudioDevice(device);
    FxProcessorState next;mx_processor_read(audio,&next);
    switch(fx_inspector.node) {
    case TS_MATRIX_EQ:
        if(w->eq_morph_owned){ts_master_eq_morph_stop(&audio->sister.master_eq);mx_processor_read(audio,&next);}
        else next.eq.enabled=!next.eq.enabled;
        break;
    case TS_MATRIX_LIMITER:next.limiter_enabled=!next.limiter_enabled;break;
    case TS_MATRIX_PRISM:next.parameters.prism.enabled=!next.parameters.prism.enabled;break;
    case TS_MATRIX_BOARD:next.parameters.fx.enabled=!next.parameters.fx.enabled;break;
    case TS_MATRIX_FALLOUT:next.parameters.fx.fallout.enabled=!next.parameters.fx.fallout.enabled;break;
    case TS_MATRIX_COMPRESSOR: {
        TsCompressorControls c=audio->sister.compressor.controls;c.enabled=!c.enabled;
        ts_compressor_set(&audio->sister.compressor,&c);w->compressor=ui->config.compressor=audio->sister.compressor.controls;break;
    }
    }
    mx_processor_apply(audio,ui,&next);if(device)SDL_UnlockAudioDevice(device);
}
static int fx_tile_selection(const TsInstrument *bank,TsSample *view)
{
    *view=bank->current;
    if(!view->frames || !view->data || !ts_sample_valid_channels(view->channels))return 0;
    if(bank->has_selection){
        size_t a=bank->selection_first,b=bank->selection_last;
        if(a>=b || b>view->frames)return 0;
        view->frames=b-a;view->data+=view->channels*a;
    }
    return 1;
}
static void fx_load_tiles(const TsMatrixEffectControls *c,int live,SDL_AudioDeviceID device,AudioState *audio,
                          TsSamplePages *pages,TsInstrument *bank)
{
    const TsSample *samples[24];
    unsigned count=0;
    TsSample selection;
    int whole=c->type==TS_MATRIX_FX_FLOP || (c->type==TS_MATRIX_FX_READER &&
        c->act!=109 && c->act!=160);
    if(!live && bank && (whole || c->type==TS_MATRIX_FX_CHORD_GRAIN || c->type==TS_MATRIX_FX_WAVESET ||
                          c->type==TS_MATRIX_FX_SHUTTLE || c->type==TS_MATRIX_FX_BEAST)){
        if(fx_tile_selection(bank,&selection))samples[count++]=&selection;
    }else if(!live && bank && pages){
        size_t n=ts_sample_pages_count(pages),active=ts_sample_pages_active(pages);
        for(size_t j=0;j<n && count<24;j++){
            const TsInstrument *p=ts_sample_pages_page(pages,bank,(active+j)%n);
            if(!p)continue;
            for(int k=0;k<TS_BANK_SLOT_COUNT && count<24;k++){
                const TsBankSlot *s=&p->bank[k];
                if(p==bank && k==p->selected_slot && p->current.frames)samples[count++]=&p->current;
                else if(s->occupied && s->sample.frames)samples[count++]=&s->sample;
            }
        }
    }
    if(!live && whole && count && selection.frames>600ull*selection.sample_rate){
        strcpy(matrix_window.status,"SELECT UP TO TEN MINUTES IN SAMPLE");return;
    }
    TsVoiceBank *b=live?NULL:whole?(count?ts_flop_bank_new(&selection):NULL):ts_voice_bank_new(samples,count);
    int ok=0;
    if(live || b){
        if(device)SDL_LockAudioDevice(device);
        ok=ts_matrix_voice_swap(&audio->sister.matrix_effects,fx_inspector.slot,c->id,&b);
        if(device)SDL_UnlockAudioDevice(device);
        free(b);
    }
    snprintf(matrix_window.status,sizeof(matrix_window.status),!ok?"NO USABLE TILES / SOURCE UNCHANGED":
             live?"LISTENING TO LIVE INPUT":"%u TILES IN PERFORMANCE MEMORY / CAP TO KEEP AUDIO / RELOAD AFTER OPENING PROJECT",count);
}
static int keep_place(SDL_AudioDeviceID,TsUiState *,TsSamplePages *,TsInstrument *,TsInstrument **);
static void fx_keep_buffer(const TsMatrixEffectControls *c,SDL_AudioDeviceID device,AudioState *audio,
                           TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    TsMatrixEffects *f=&audio->sister.matrix_effects;int slot=fx_inspector.slot;
    if(device)SDL_LockAudioDevice(device);
    unsigned count=ts_matrix_buffer_copy(f,slot,c->id,0,0,NULL);
    if(device)SDL_UnlockAudioDevice(device);
    if(!count){strcpy(matrix_window.status,"RECORD AND HOLD THE BUFFER BEFORE KEEP");return;}
    TsSample s={.channels=2,.sample_rate=audio->output_rate,.frames=count};
    strcpy(s.name,"Living Buffer");
    s.data=malloc(2*count*sizeof(float));
    /* HOLD makes the tape immutable. Never allocate or copy a minute under one audio lock. */
    for(unsigned first=0;s.data && first<count;){
        unsigned part=SDL_min(4096u,count-first);
        if(device)SDL_LockAudioDevice(device);
        unsigned done=ts_matrix_buffer_copy(f,slot,c->id,first,part,s.data+2*first);
        if(device)SDL_UnlockAudioDevice(device);
        if(done!=part){ts_sample_free(&s);strcpy(matrix_window.status,"BUFFER CHANGED / TRY KEEP AGAIN");return;}
        first+=part;
    }
    TsInstrument *tile=malloc(sizeof *tile);
    if(tile)ts_instrument_init(tile);
    char error[160];
    int ok=s.data && tile && ts_instrument_import_sample(tile,&s,1,0,s.frames,TS_LOOP_FORWARD,error,sizeof error) &&
           keep_place(device,ui,pages,bank,&tile);
    if(tile){ts_instrument_free(tile);free(tile);}
    ts_sample_free(&s);
    if(ok)ui->project_modified=1;
    strcpy(matrix_window.status,ok?"BUFFER KEPT AS A LOOP / SAVE THE PROJECT":"CANNOT KEEP BUFFER / CHECK FREE TILE SPACE");
}
static void fx_perform_voice(const TsMatrixEffectControls *c,int action,SDL_AudioDeviceID device,AudioState *audio,
                             TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    TsStereoFrame *table=NULL;
    if(action==TS_VOICE_COPY_TABLE){
        table=malloc(TS_VOICE_TABLE_SIZE*sizeof *table);
        if(!table){strcpy(matrix_window.status,"UNABLE TO ALLOCATE TABLE");return;}
    }
    if(device)SDL_LockAudioDevice(device);
    int flags=ts_matrix_voice_command(&audio->sister.matrix_effects,fx_inspector.slot,c->id,action,table);
    if(device)SDL_UnlockAudioDevice(device);
    if(flags<0){free(table);strcpy(matrix_window.status,"VOICE NO LONGER AVAILABLE");return;}
    mx_voice_flags=flags;mx_voice_id=c->id;
    matrix_window.dirty=1;
    if(!table){
        if(ts_act_program(c->type)){snprintf(matrix_window.status,sizeof matrix_window.status,"%s / TRIGGER",ts_matrix_effect_title(c));return;}
        if(c->type==TS_MATRIX_FX_FLOP){strcpy(matrix_window.status,"FLOP / TRIGGER");return;}
        if(c->type==TS_MATRIX_FX_KAFKA){
            strcpy(matrix_window.status,action==TS_VOICE_CLEAR?"KAFKA / TAPE CLEARED":flags?"KAFKA / HELD":"KAFKA / CAPTURING");return;
        }
        if(c->type==TS_MATRIX_FX_BUFFER){
            if(c->act==101){
                strcpy(matrix_window.status,action==TS_VOICE_CLEAR?"TAKE CLEARED":flags==121?
                       "FULL / KEEP YOUR TAKE THEN CLEAR TO START AGAIN":flags&1?
                       "STOPPED / KEEP COPIES THE TAKE TO A TILE":"RECORDING / AUTO STOP AT 60 SECONDS");
                return;
            }
            strcpy(matrix_window.status,action==TS_VOICE_CLEAR?"TAPE CLEARED":(flags&1)?"BUFFER HELD / KEEP TO COPY TO A TILE":"RECORDING INTO BUFFER");
            return;
        }
        strcpy(matrix_window.status,action==TS_VOICE_CLEAR?"DELAY TAIL CLEARED":
               action==TS_VOICE_STRIKE?"STRING EXCITED":flags?"HELD IN PERFORMANCE MEMORY / CAP TO KEEP":"FOLLOWING LIVE INPUT");
        return;
    }
    TsSample s={.channels=2,.frames=TS_VOICE_TABLE_SIZE,.sample_rate=audio->output_rate};
    s.data=malloc(2*s.frames*sizeof(float));
    if(s.data)for(size_t i=0;i<s.frames;i++){s.data[i*2]=table[i].l;s.data[i*2+1]=table[i].r;}
    free(table);
    strcpy(s.name,"Beast table");
    TsInstrument *tile=malloc(sizeof *tile);
    if(tile)ts_instrument_init(tile);
    char err[160];
    int ok=s.data && tile && ts_instrument_import_sample(tile,&s,0,0,0,TS_LOOP_FORWARD,err,sizeof err) &&
           keep_place(device,ui,pages,bank,&tile);
    if(tile){ts_instrument_free(tile);free(tile);}
    ts_sample_free(&s);
    if(ok)ui->project_modified=1;
    strcpy(matrix_window.status,ok?"BEAST TABLE COPIED TO TILE / SAVE THE PROJECT":"UNABLE TO KEEP TABLE / CHECK FREE TILE SPACE");
}
static int fx_inspector_event(SDL_Event *e,int x,int y,int wheel,SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    MatrixWindow *w=&matrix_window;int dragging=w->drag>=FX_DRAG_CONTROL && w->drag<FX_DRAG_CONTROL+FX_INSPECT_ROWS;
    int left_x=fx_inspector_x(),width=fx_inspector_width();
    if(!dragging && (x<fx_split()+8 || y<FX_TOP || y>=FX_BOTTOM))return 0;
    int count=fx_inspector_build();if(!count)return 1;
    int click=e->type==SDL_MOUSEBUTTONDOWN,left=click && e->button.button==SDL_BUTTON_LEFT;
    if(left && fx_inspector.slot>=0 && ts_ui_rect_contains(fx_inspector_replace_rect(),x,y)) {
        fx_replace_request(ts_matrix_effect_at(&w->controls,fx_inspector.slot)->id);return 1;
    }
    if(dragging) {
        if(e->type==SDL_MOUSEMOTION && fx_canvas.inspector_drag<count)
            fx_inspector_set(&fx_inspector.control[fx_canvas.inspector_drag],(x-left_x)/(float)width,0,0,device,audio,ui);
        return 1;
    }
    if(left && y>=FX_TOP+62 && y<FX_TOP+90 && x>=left_x && x<left_x+(fx_inspector.node==TS_MATRIX_EQ && w->eq_morph_owned?width:ts_ui_control_width("BYPASS",2,0))){fx_inspector_toggle(device,audio,ui);return 1;}
    if(y>=FX_INSPECT_PAGER && y<FX_INSPECT_PAGER+28 && count>FX_INSPECT_ROWS) {
        if(wheel)fx_canvas.inspector_page-=wheel;
        else if(left && x>=left_x && x<left_x+56)--fx_canvas.inspector_page;
        else if(left && x>=left_x+width-56 && x<left_x+width)++fx_canvas.inspector_page;
        fx_canvas.inspector_page=SDL_clamp(fx_canvas.inspector_page,0,(count-1)/FX_INSPECT_ROWS);return 1;
    }
    if(left && y>=FX_INSPECT_ACTION && y<FX_INSPECT_ACTION+28 && fx_inspector.slot>=0) {
        const TsMatrixEffectControls *c=ts_matrix_effect_at(&w->controls,fx_inspector.slot);
        if(x<left_x || x>=left_x+width)return 1;
        if(c->type==TS_MATRIX_FX_UTILITY){fx_utility_open(c);return 1;}
        if(ts_act_fields(c->type)){fx_act_open(c->id);return 1;}
        if(c->type==TS_MATRIX_FX_BUFFER){
            if(!mx_editable())return 1;
            int dx=x-left_x;
            if(dx>=2*(width/3))fx_keep_buffer(c,device,audio,ui,pages,bank);
            else fx_perform_voice(c,dx<width/3?TS_VOICE_HOLD_A:TS_VOICE_CLEAR,device,audio,ui,pages,bank);
            return 1;
        }
        if(c->type==TS_MATRIX_FX_BEAST || c->type==TS_MATRIX_FX_MORPH ||
           c->type==TS_MATRIX_FX_STRING || c->type==TS_MATRIX_FX_BEAUTY){
            if(!mx_editable())return 1;
            int dx=x-left_x;
            if(c->type==TS_MATRIX_FX_BEAST && dx<width/3)fx_load_tiles(c,0,device,audio,pages,bank);
            else{
                int action=c->type==TS_MATRIX_FX_STRING?TS_VOICE_STRIKE:
                           c->type==TS_MATRIX_FX_BEAUTY?TS_VOICE_CLEAR:
                           c->type==TS_MATRIX_FX_MORPH?(dx<width/2?TS_VOICE_HOLD_A:TS_VOICE_HOLD_B):
                           dx<2*(width/3)?TS_VOICE_HOLD_A:TS_VOICE_COPY_TABLE;
                fx_perform_voice(c,action,device,audio,ui,pages,bank);
            }
            return 1;
        }
        if(c->type==TS_MATRIX_FX_TILE_SCAN || c->type==TS_MATRIX_FX_SHUTTLE ||
           c->type==TS_MATRIX_FX_WAVESET || c->type==TS_MATRIX_FX_CHORD_GRAIN){
            if(x>=left_x && x<left_x+width && mx_editable())fx_load_tiles(c,x>=left_x+width-74,device,audio,pages,bank);
            return 1;
        }
        int action_width=SDL_min(width,ts_ui_control_width(c->type==TS_MATRIX_FX_SUNVOX?"BROWSE SUNVOX":c->type==TS_MATRIX_FX_COUNTERWEIGHT?"OPEN BOARD":c->type==TS_MATRIX_FX_ORBIT?"EDIT ORBIT":c->type==TS_MATRIX_FX_NEGATIVE_SPACE?"EDIT CARVE":c->type==TS_MATRIX_FX_ATTRACTION?"EDIT ATTRACTION":c->type==TS_MATRIX_FX_SPECTRAL?"OPEN SPECTRAL":c->type==TS_MATRIX_FX_FERRITE?"EDIT FERRITE":"OPEN CHAIN",2,0));
        if(x<left_x || x>=left_x+action_width)return 1;
        if(c->type==TS_MATRIX_FX_PEDALBOARD)sister_board_open(c->id);else if(c->type==TS_MATRIX_FX_SUNVOX)svfx_open(c->id);else if(c->type==TS_MATRIX_FX_META)fx_canvas.meta=c->id;
        else if(c->type==TS_MATRIX_FX_COUNTERWEIGHT)cw_open_card(w->window,device,audio,ui,c->id);
        else if(c->type==TS_MATRIX_FX_ORBIT)fx_orbit_open(c->id);
        else if(c->type==TS_MATRIX_FX_NEGATIVE_SPACE)fx_negative_open(c->id);
        else if(c->type==TS_MATRIX_FX_ATTRACTION)fx_attraction_open(c->id);
        else if(c->type==TS_MATRIX_FX_SPECTRAL)spectral_show(w->window);
        else if(c->type==TS_MATRIX_FX_FERRITE)ferrite_editor_open(audio,ui,1,c->id,0,w->id);
        return 1;
    }
    int row=(y-FX_INSPECT_FIRST)/TS_UI_PARAMETER_WRAPPED_HEIGHT,at=fx_canvas.inspector_page*FX_INSPECT_ROWS+row;
    if(x>=left_x && x<left_x+width && y>=FX_INSPECT_FIRST && row<FX_INSPECT_ROWS && at<count && (y-FX_INSPECT_FIRST)%TS_UI_PARAMETER_WRAPPED_HEIGHT<49) {
        FxInspectorControl c=fx_inspector.control[at];
        if(left && c.kind==FX_CONTROL_ACT && c.steps==1){
            fx_inspector_set(&c,1-c.value,0,0,device,audio,ui);return 1;
        }
        if(c.kind==FX_CONTROL_TUNING && c.field==21){
            if(left)fx_inspector_set(&c,1,0,0,device,audio,ui);
            return 1;
        }
        if(wheel) {
            float step=c.steps?1.f/c.steps:(SDL_GetModState()&KMOD_SHIFT)?.002f:.02f;
            fx_inspector_set(&c,c.value+wheel*step,0,wheel,device,audio,ui);
        } else if(click && e->button.button==SDL_BUTTON_RIGHT)fx_inspector_set(&c,0,1,0,device,audio,ui);
        else if(left) {
            fx_canvas.inspector_drag=at;w->drag=FX_DRAG_CONTROL+row;
            fx_inspector_set(&c,(x-left_x)/(float)width,0,0,device,audio,ui);SDL_CaptureMouse(SDL_TRUE);
        }
    }
    return 1;
}
