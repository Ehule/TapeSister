/* One index for everything insertable. Factory and instrument identities
   stay separate from the filtered row so a search never changes a patch. */
enum { FX_ECO_BROWSER=6, ECO_X=(MATRIX_W-900)/2, ECO_Y=(MATRIX_H-578)/2, ECO_ROWS=10 };
enum { ECO_ALL,ECO_FX,ECO_VOICE,ECO_SUN,ECO_ACT,ECO_STARTER,ECO_SAVED,ECO_PIN };
static const char *const eco_kind[]={"ALL","EFFECTS","VOICES","SUNVOX","PPOOLL","STARTERS","SAVED","PINNED"};
typedef struct { int kind,index;FxInstrumentEntry patch; } EcoItem;
static struct {
    EcoItem *item;int *list;
    int count,hits,first,selected,kind,tile,inventory,ready,family;
    char query[60],notice[112];
    float shape[260];
} eco_browser;
static const char *eco_name(const EcoItem *p)
{
    return p->kind==ECO_ACT?ts_act(p->index)->name:
           p->kind==ECO_SAVED?p->patch.name:
           p->kind==ECO_STARTER?starter_names[p->index]:
           p->kind==ECO_SUN?ts_sunvox_factory_name(p->index):ts_matrix_effect_name(p->index);
}
static int eco_pinned(EcoItem p)
{return p.kind==ECO_ACT?fx_shelf.act[p.index]:p.kind==ECO_SUN && p.index<512 && fx_shelf.pin[p.index];}
static int eco_pending(const EcoItem *p)
{return p && p->kind==ECO_ACT && !ts_act(p->index)->type;}
static EcoItem *eco_selected(void)
{return eco_browser.hits?&eco_browser.item[eco_browser.list[eco_browser.selected]]:NULL;}
enum { ECO_ANY,ECO_SOURCES,ECO_TONE,ECO_ECHOES,ECO_SAMPLES,ECO_PAIRS,ECO_SPECTRA,
       ECO_SPACE,ECO_CONTROL,ECO_TOOLS,ECO_FAMILIES };
static const char *const eco_family_name[]={"ALL FAMILIES","SOURCES","TONE","ECHOES","SAMPLES",
                                          "TWO INPUTS","SPECTRAL","SPATIAL","CONTROL","TOOLS"};
static int eco_family(int id)
{
    if(id==115)return ECO_SPACE;
    if(id==162 || id==173)return ECO_SOURCES;
    switch(ts_act(id)->type){
    case TS_MATRIX_FX_MODULATOR:return ECO_CONTROL;
    case TS_MATRIX_FX_PARTIALS:case TS_MATRIX_FX_STRING:case TS_MATRIX_FX_BEAST:
    case TS_MATRIX_FX_BROWN:case TS_MATRIX_FX_CRACKLE:case TS_MATRIX_FX_NOIZE:
    case TS_MATRIX_FX_SOURCE:return ECO_SOURCES;
    case TS_MATRIX_FX_ROOM:case TS_MATRIX_FX_CHORUS:case TS_MATRIX_FX_PRDELAY:
    case TS_MATRIX_FX_BEAUTY:case TS_MATRIX_FX_KAFKA:return ECO_ECHOES;
    case TS_MATRIX_FX_CHORD_GRAIN:case TS_MATRIX_FX_WAVESET:case TS_MATRIX_FX_SHUTTLE:
    case TS_MATRIX_FX_TILE_SCAN:case TS_MATRIX_FX_FLOP:case TS_MATRIX_FX_READER:
    case TS_MATRIX_FX_BUFFER:case TS_MATRIX_FX_HEAD:return ECO_SAMPLES;
    case TS_MATRIX_FX_MORPH:case TS_MATRIX_FX_PAIRED:case TS_MATRIX_FX_RING:return ECO_PAIRS;
    case TS_MATRIX_FX_SPECTRA:return ECO_SPECTRA;
    case TS_MATRIX_FX_FIELD:return ECO_SPACE;
    case TS_MATRIX_FX_UTILITY:return ECO_TOOLS;
    case 0:return ECO_ANY;
    default:return ECO_TONE;
    }
}
static void eco_filter(void)
{
    eco_browser.first=eco_browser.selected=eco_browser.hits=0;
    for(int i=0;i<eco_browser.count;i++){
        EcoItem *p=eco_browser.item+i;
        if(eco_browser.kind && eco_browser.kind!=p->kind &&
           !(eco_browser.kind==ECO_PIN && eco_pinned(*p)))continue;
        if(eco_pending(p) && !(eco_browser.kind==ECO_ACT && eco_browser.inventory))continue;
        if(eco_browser.kind==ECO_ACT && eco_browser.family &&
           eco_browser.family!=eco_family(p->index))continue;
        char label[320];
        snprintf(label,sizeof label,"%s %s %s %s",eco_kind[p->kind],eco_name(p),
                 p->kind==ECO_ACT?(p->index>TS_ACT_CORE?"community":"core"):"",
                 p->kind==ECO_ACT?(eco_pending(p)?"pending":ts_act(p->index)->detail):
                 p->kind==ECO_SUN?ts_sunvox_factory_category(p->index):
                 p->kind==ECO_STARTER?starter_notes[p->index]:"");
        if(p->kind==ECO_ACT && !eco_pending(p)){
            size_t end=strlen(label);
            snprintf(label+end,sizeof label-end," %s",eco_family_name[eco_family(p->index)]);
        }
        if(p->kind==ECO_ACT && ts_act_program(ts_act(p->index)->type)){
            const TsAct *act=ts_act(p->index);
            size_t used=strlen(label);
            snprintf(label+used,sizeof label-used," %s %s %s %s %s %s %s",
                     fx_program_group(act->type),act->control[0],act->control[1],act->control[2],
                     act->control[3],act->control[4],act->control[5]);
        }
        int ok=1;
        for(const char *s=eco_browser.query;*s;){
            if(*s==' '){s++;continue;}
            size_t n=strcspn(s," ");char token[sizeof eco_browser.query];
            memcpy(token,s,n);token[n]=0;
            if(!svfx_contains(label,token)){ok=0;break;}
            s+=n;
        }
        if(ok)eco_browser.list[eco_browser.hits++]=i;
    }
    /* A short name such as op@ may also occur in a longer name. Prefer
       the exact name, then prefixes, while preserving the remaining order. */
    if(*eco_browser.query && eco_browser.kind==ECO_ACT){
        int first=0;
        for(int rank=0;rank<2;rank++){
            for(int j=first;j<eco_browser.hits;j++){
                int row=eco_browser.list[j];
                const char *name=eco_name(eco_browser.item+row);
                size_t n=strlen(eco_browser.query);
                int priority=SDL_strncasecmp(name,eco_browser.query,n)?2:strlen(name)==n?0:1;
                if(priority!=rank)continue;
                memmove(eco_browser.list+first+1,eco_browser.list+first,(j-first)*sizeof(int));
                eco_browser.list[first++]=row;
            }
        }
    }
}
static void eco_browser_dispose(void)
{
    free(eco_browser.item);free(eco_browser.list);memset(&eco_browser,0,sizeof eco_browser);
}
static void eco_index(void)
{
    eco_browser_dispose();fx_shelf_ensure();
    int n=0,*ids=fx_library_ids(&n);
    int total=n+TS_ACT_COUNT+TS_MATRIX_FX_TYPES+TS_STARTER_COUNT+ts_sunvox_factory_count();
    eco_browser.item=calloc(total,sizeof *eco_browser.item);
    eco_browser.list=calloc(total,sizeof *eco_browser.list);
    if(!eco_browser.item || !eco_browser.list){
        free(ids);eco_browser_dispose();strcpy(matrix_window.status,"CANNOT OPEN BROWSER / MEMORY");return;
    }
    for(int j=0;j<TS_STARTER_COUNT;j++)eco_browser.item[eco_browser.count++]=(EcoItem){ECO_STARTER,j};
    for(int j=0;j<n;j++){
        char path[1024];snprintf(path,sizeof path,"%sC%05d/Patch.tsfx",fx_library.root,ids[j]);
        FILE *f=fopen(path,"rb");FxInstrumentEntry p={.id=ids[j]};
        if(f && fx_instrument_header(f,&p))eco_browser.item[eco_browser.count++]=(EcoItem){ECO_SAVED,ids[j],p};
        if(f)fclose(f);
    }
    free(ids);
    for(int id=1;id<=TS_ACT_COUNT;id++){
        eco_browser.item[eco_browser.count++]=(EcoItem){ECO_ACT,id};
        if(ts_act(id)->type)eco_browser.ready++;
    }
    for(int i=TS_MATRIX_FX_PARTIALS;i<=TS_MATRIX_FX_HEAD;i++)
        eco_browser.item[eco_browser.count++]=(EcoItem){ECO_VOICE,i};
    eco_browser.item[eco_browser.count++]=(EcoItem){ECO_FX,TS_MATRIX_FX_TESSA_SEND};
    eco_browser.item[eco_browser.count++]=(EcoItem){ECO_FX,TS_MATRIX_FX_ORBIT};
    for(int i=1;i<TS_MATRIX_FX_PARTIALS;i++)if(i!=TS_MATRIX_FX_SUNVOX)
        eco_browser.item[eco_browser.count++]=(EcoItem){ECO_FX,i};
    for(int i=0;i<ts_sunvox_factory_count();i++)
        eco_browser.item[eco_browser.count++]=(EcoItem){ECO_SUN,i};
    eco_filter();fx_canvas.popup=FX_ECO_BROWSER;matrix_window.dirty=1;
}
static void eco_browser_open(void)
{fx_library_open();eco_index();}

static void fx_utility_open(const TsMatrixEffectControls *c)
{
    if(c->act==2){
        eco_browser_open();
        eco_browser.kind=ECO_ACT;eco_browser.inventory=1;eco_filter();
    }else if(c->act==83){
        snprintf(fx_note_draft,sizeof fx_note_draft,"%s",c->note);
        fx_act_open(c->id);SDL_StartTextInput();
    }
}
static int eco_patch(FxClipboard *clip,const EcoItem *p)
{
    TsMatrixControls *c=&clip->controls;
    if(p->kind==ECO_STARTER)return starter_build(c,p->index);
    if(p->kind==ECO_SAVED){
        char path[1024];snprintf(path,sizeof path,"%sC%05d/Patch.tsfx",fx_library.root,p->index);
        FILE *f=fopen(path,"rb");int ok=f && fx_instrument_read(f,clip);if(f)fclose(f);
        return ok;
    }
    ts_matrix_default(c);c->enabled=1;
    int type=p->kind==ECO_SUN?TS_MATRIX_FX_SUNVOX:p->kind==ECO_ACT?ts_act(p->index)->type:p->index;
    if(!type || ts_matrix_port_add(c,type)!=0)return 0;
    if(p->kind==ECO_ACT && !ts_act_setup(c->effect,p->index))return 0;
    if(p->kind==ECO_SUN)return ts_sunvox_select(&c->effect[0].sunvox,p->index);
    if(type==TS_MATRIX_FX_MODULATOR){
        /* A control signal needs a destination to be heard. */
        if(ts_matrix_port_add(c,TS_MATRIX_FX_FILTER)!=1)return 0;
        TsModControls *m=&c->effect[0].modulation;m->map_count=1;
        m->map[0]=(TsModMap){.target=c->effect[1].id,.type=TS_MATRIX_FX_FILTER,
            .field=TS_MOD_FILTER+TS_CF_L_CUT,.enabled=1,.low=.12f,.high=.88f};
        return ts_mod_bind(c->effect+1,m->map);
    }
    return 1;
}
static int eco_route(TsMatrixControls *c)
{
    /* Patch only open ends. Keep internal audio, sidechains and delayed loops. */
    c->row[TS_MATRIX_NODES]=(TsSourceRoute){.matrix_enabled=1};
    int readers=0,outputs=0;
    for(int i=0;i<ts_fx_limit(c);i++){
        const TsMatrixEffectControls *v=ts_matrix_effect_at(c,i);
        if(!v || !v->id)continue;
        int port=ts_fx_port(i),source=0,sink=0,key=0;
        for(int j=0;j<ts_fx_limit(c);j++){
            const TsMatrixEffectControls *other=ts_matrix_effect_at(c,j);
            if(!other || !other->id)continue;
            int q=ts_fx_port(j);
            if(ts_fx_gain(c,q,port) && !ts_fx_delayed(c,q,port))source=1;
            if(ts_fx_gain(c,port,q) && !ts_fx_delayed(c,port,q))sink=1;
            if(ts_matrix_has_key(v->type) && ts_fx_gain(c,q,ts_fx_key(port)))key=1;
        }
        if(ts_matrix_has_key(v->type) && !key &&
           ts_fx_connect(c,TS_MATRIX_NODES,ts_fx_key(port),1000)!=1)return 0;
        if(v->type==TS_MATRIX_FX_MODULATOR)continue;
        if(!source){if(ts_fx_connect(c,TS_MATRIX_NODES,port,1000)!=1)return 0;readers++;}
        if(!sink){if(ts_fx_connect(c,port,TS_MATRIX_NODES,1000)!=1)return 0;outputs++;}
    }
    return readers && outputs && ts_matrix_valid(c);
}
static void eco_node(void *opaque,int node,const TsStereoFrame *in,const TsStereoFrame *key,
                     TsStereoFrame *out,unsigned frames)
{
    int slot=ts_matrix_effect_index(node);
    if(slot>=0)ts_matrix_effects_process_span(opaque,slot,in,key,out,frames,1);
    else memcpy(out,in,frames*sizeof *out);
}
typedef struct { TsMatrixEffects fx;TsRoutingMatrix matrix;TsMatrixSpan span; } EcoRender;
static int eco_render(EcoRender *r,TsMatrixControls *c,TsStereoFrame *track,const TsSample *sample)
{
    if(!eco_route(c) || !ts_matrix_effects_restore(&r->fx,c,ECO_RATE))return 0;
    if(sample){
        TsVoiceBank *b=ts_flop_bank_new(sample);
        int ok=b && ts_matrix_voice_swap(&r->fx,0,c->effect[0].id,&b);
        free(b);if(!ok)return 0;
    }
    ts_matrix_init(&r->matrix);r->matrix.effects=&r->fx;
    if(!ts_matrix_set(&r->matrix,c,ECO_RATE))return 0;
    ts_source_fx_bind(ts_rack_scratch(&r->fx));
    r->fx.mod_quarter=.5;
    for(unsigned i=0;i<ECO_FRAMES;){
        unsigned n=ts_matrix_span_limit(&r->matrix,SDL_min(TS_MATRIX_DELAY,ECO_FRAMES-i));
        n=ts_matrix_effects_span_limit(&r->fx,n);
        if(!n)return 0;
        for(unsigned j=0;j<n;j++){
            ts_source_route_mix_init(r->span.sums+j,NULL);
            r->span.live[j][0]=track[i+j];
        }
        ts_matrix_effects_begin_frame(&r->fx);ts_matrix_modulation_begin(&r->fx);
        ts_matrix_process_span(&r->matrix,&r->span,n,eco_node,&r->fx);
        ts_matrix_modulation_end(&r->fx,n);ts_matrix_effects_end_frame(&r->fx);
        for(unsigned j=0;j<n;j++)track[i+j]=r->span.result[j].output[0];
        i+=n;
    }
    return 1;
}

static int eco_source(TsStereoFrame *track,const TsInstrument *bank)
{
    if(eco_browser.tile){
        if(!bank || !bank->current.data || !bank->current.sample_rate)return 0;
        const TsSample *s=&bank->current;
        size_t start=bank->has_selection?bank->selection_first:0;
        size_t end=bank->has_selection?bank->selection_last:s->frames;
        if(end<=start || end>s->frames)return 0;
        for(unsigned j=0;j<ECO_FRAMES;j++){
            size_t frame=start+(size_t)((uint64_t)j*s->sample_rate/ECO_RATE);
            track[j]=frame<end?ts_sample_read_frame(s,frame):(TsStereoFrame){0};
        }
    }else{
        /* Three plucked notes and a rest to expose the decay. */
        unsigned state=178;
        for(unsigned j=0;j<ECO_FRAMES;j++){
            int beat=j/(ECO_RATE/2);double t=(j%(ECO_RATE/2))/(double)ECO_RATE;
            double phase=6.28318530718*t*(beat==0?110:beat==1?164.81:220);
            state=state*1664525u+1013904223u;
            double noise=((state>>16)/32768.-1)*.21*exp(-55*t);
            double env=beat<3?.19*exp(-7*t):0;
            float v=(float)(env*(sin(phase)+.35*sin(3*phase)+.19*sin(7*phase))+(beat<3?noise:0));
            track[j]=(TsStereoFrame){v,(float)(v*.86+env*.22*sin(phase*2.008))};
        }
    }
    return 1;
}
static void eco_stop(SDL_AudioDeviceID device,AudioState *a)
{
    if(device)SDL_LockAudioDevice(device);
    a->eco_playing=0;
    if(device)SDL_UnlockAudioDevice(device);
    *eco_browser.notice=0;memset(eco_browser.shape,0,sizeof eco_browser.shape);
}
static int eco_hear(SDL_AudioDeviceID device,AudioState *a,const TsInstrument *bank,int dry)
{
    EcoItem *p=eco_selected();
    eco_stop(device,a);
    if(!p || eco_pending(p))return 0;
    unsigned side=1-a->eco_track;
    TsStereoFrame *track=eco_tracks[side];
    if(!eco_source(track,bank)){strcpy(eco_browser.notice,"CHOOSE AUDIO IN SAMPLE FIRST");return 0;}
    if(!dry){
        FxClipboard *clip=calloc(1,sizeof *clip);EcoRender *r=calloc(1,sizeof *r);
        int ok=clip && r && eco_patch(clip,p);
        if(ok){
            TsFxMixScratch *prior=ts_source_fx_bind(NULL);
            TsSample selection;
            int tile=eco_browser.tile && p->kind==ECO_ACT && (ts_act(p->index)->type==TS_MATRIX_FX_FLOP || ts_act(p->index)->type==TS_MATRIX_FX_READER);
            ok=(!tile || fx_tile_selection(bank,&selection)) &&
                eco_render(r,&clip->controls,track,tile?&selection:NULL);
            ts_source_fx_bind(prior);
        }
        if(r)ts_matrix_effects_free(&r->fx);
        if(clip)fx_release_clip(clip);
        free(r);free(clip);
        if(!ok){strcpy(eco_browser.notice,"PATCH UNAVAILABLE / CANNOT PREVIEW");return 0;}
    }
    float peak=0;
    for(int i=0;i<ECO_FRAMES;i++){
        TsStereoFrame s=ts_stereo_frame_sanitize_inline(track[i]);
        float gain=fminf(1,fminf(i,ECO_FRAMES-1-i)/440.f);
        track[i]=(TsStereoFrame){s.l*gain,s.r*gain};
        peak=fmaxf(peak,fmaxf(fabsf(s.l),fabsf(s.r))*gain);
    }
    if(peak<1e-6f){strcpy(eco_browser.notice,"NO SOUND / TRY ANOTHER SOURCE");return 0;}
    float trim=fminf(1,.22f/peak);
    for(int i=0;i<ECO_FRAMES;i++){
        int k=i*260/ECO_FRAMES;
        eco_browser.shape[k]=fmaxf(eco_browser.shape[k],fmaxf(fabsf(track[i].l),fabsf(track[i].r))/peak);
        track[i].l*=trim;track[i].r*=trim;
    }
    if(device)SDL_LockAudioDevice(device);
    a->eco_track=side;a->eco_position=0;a->eco_playing=!a->engine_stopped;
    int stopped=a->engine_stopped;
    if(device)SDL_UnlockAudioDevice(device);
    strcpy(eco_browser.notice,stopped?"DSP STOPPED / ENABLE OUTPUT":dry?"DRY / TWO SECONDS":"PATCH / TWO SECONDS");
    return 1;
}
static void eco_browser_paint(void)
{
    int x=ECO_X,y=ECO_Y,r=x+580;char s[156];
    mx_rect(x,y,900,578,FX_CABLE);mx_rect(x+2,y+2,896,574,FX_PANEL);
    fx_panel_text(x+24,y+17,510,25,eco_browser.kind==ECO_ACT?"ECOLOGY / PPOOLL":"ECOLOGY    /    MODULE BROWSER",FX_FOCUS,2,1);
    if(eco_browser.kind==ECO_ACT){
        fx_button(x+249,y+12,42,"<",0);
        fx_button(x+297,y+12,184,eco_family_name[eco_browser.family],eco_browser.family!=0);
        fx_button(x+487,y+12,42,">",0);
        snprintf(s,sizeof s,"%d READY",eco_browser.ready);
        fx_button(x+542,y+12,118,s,!eco_browser.inventory);
        snprintf(s,sizeof s,"ALL %d",TS_ACT_COUNT);
        fx_button(x+666,y+12,126,s,eco_browser.inventory);
    }
    fx_button(x+806,y+12,72,"ESC",0);
    mx_rect(x+22,y+58,854,36,FX_BG);
    snprintf(s,sizeof s,"%s%s",*eco_browser.query?eco_browser.query:"Type to search",*eco_browser.query?"_":"");
    fx_panel_text(x+34,y+65,710,26,s,*eco_browser.query?FX_TEXT:FX_DIM,2,1);
    snprintf(s,sizeof s,"%d MATCH%s",eco_browser.hits,eco_browser.hits==1?"":"ES");
    fx_panel_text(x+757,y+67,116,23,s,FX_CABLE,1,1);
    for(int i=0;i<=ECO_PIN;i++)fx_button(x+22+107*i,y+108,103,eco_kind[i],i==eco_browser.kind);
    mx_rect(x+22,y+152,534,361,FX_BG);
    if(!eco_browser.hits)fx_panel_text(x+44,y+189,490,32,"No matches. Change the filter or search.",FX_DIM,1,2);
    for(int i=0;i<ECO_ROWS && i+eco_browser.first<eco_browser.hits;i++){
        int j=eco_browser.first+i,py=y+153+i*36,hot=j==eco_browser.selected;
        const EcoItem *p=eco_browser.item+eco_browser.list[j];
        if(hot)mx_rect(x+22,py,534,35,FX_PANEL);
        mx_rect(x+23,py+2,4,31,hot?FX_FOCUS:fx_color(p->kind+1));
        fx_panel_text(x+38,py+6,378,27,eco_name(p),hot?FX_FOCUS:eco_pending(p)?FX_DIM:FX_TEXT,2,1);
        const char *group=p->kind==ECO_ACT?(eco_pending(p)?"PENDING":eco_family_name[eco_family(p->index)]):eco_kind[p->kind];
        snprintf(s,sizeof s,"%s%s",eco_pending(p)?"- ":eco_pinned(*p)?"* ":"",group);
        fx_panel_text(x+424,py+10,126,22,s,p->kind==ECO_ACT && !eco_pending(p)?FX_CABLE:FX_DIM,1,1);
    }
    const EcoItem *p=eco_selected();
    if(p){
        fx_panel_text(r,y+154,300,53,eco_name(p),FX_TEXT,2,2);
        if(p->kind==ECO_ACT){
            snprintf(s,sizeof s,"%s   /   %s",p->index>TS_ACT_CORE?"COMMUNITY":"CORE",
                     eco_pending(p)?"PENDING":eco_family_name[eco_family(p->index)]);
            fx_panel_text(r,y+183,292,21,s,FX_DIM,1,1);
        }
        if(p->kind==ECO_ACT)snprintf(s,sizeof s,"%s",eco_pending(p)?"Original ppooll act / port pending":ts_act(p->index)->detail);
        else if(p->kind==ECO_SAVED)snprintf(s,sizeof s,"%d cards in this saved patch",p->patch.cards);
        else snprintf(s,sizeof s,"%s",p->kind==ECO_STARTER?starter_notes[p->index]:p->kind==ECO_SUN?
                      ts_sunvox_factory_category(p->index):p->kind==ECO_VOICE?"Live voice / feed a tile or instrument":
                      p->index==TS_MATRIX_FX_MODULATOR?"Audition drives a filter":"Native Canvas processor");
        fx_panel_text(r,y+212,292,41,s,FX_CABLE,1,3);
        if(eco_pending(p)){
            fx_panel_text(r,y+278,292,56,"REFERENCE ONLY",FX_DIM,2,1);
            fx_panel_text(r,y+323,292,90,"Choose READY to see only playable cards. Dim rows are listed for reference.",FX_DIM,1,4);
        }else{
        mx_rect(r,y+263,292,76,FX_BG);mx_rect(r+16,y+301,260,1,FX_DIM);
        for(int i=0;i<260;i++){
            int h=(int)(33*eco_browser.shape[i]);
            if(h)mx_rect(r+16+i,y+301-h,1,2*h,FX_CABLE);
        }
        fx_panel_text(r,y+348,295,28,*eco_browser.notice?eco_browser.notice:"MONITOR ONLY / 2 SEC",FX_DIM,1,2);
        fx_button(r,y+383,143,eco_browser.tile?"SAMPLE":"PLUCKS",0);
        fx_button(r+149,y+383,143,"DRY",0);
        fx_button(r,y+419,143,"HEAR",1);fx_button(r+149,y+419,143,"STOP",0);
        if(p->kind==ECO_SUN || p->kind==ECO_ACT)fx_button(r,y+475,91,eco_pinned(*p)?"UNPIN":"PIN",eco_pinned(*p));
        fx_button(r+97,y+475,195,"+ ADD",1);
        }
    }
    if(eco_browser.kind==ECO_ACT)snprintf(s,sizeof s,"LEFT / RIGHT   FAMILY     UP / DOWN   ACT     TAB   HEAR     SHIFT+TAB   DRY     ENTER   ADD");
    else snprintf(s,sizeof s,"%d / %d     ARROWS SELECT     TAB HEAR     SHIFT+TAB DRY     ENTER ADD     ESC CLOSE",
             eco_browser.hits?eco_browser.selected+1:0,eco_browser.hits);
    fx_panel_text(x+26,y+537,842,28,s,FX_DIM,1,1);
}
static int eco_browser_event(SDL_Event *e,int x,int y,int wheel,SDL_AudioDeviceID device,
                             AudioState *a,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    int step=0,hear=0,dry=0,add=0,close=0,filter=0;
    x-=ECO_X;y-=ECO_Y;
    EcoItem *p=eco_selected();
    if(e->type==SDL_KEYDOWN){
        SDL_Keycode key=e->key.keysym.sym;int mod=e->key.keysym.mod;
        size_t len=strlen(eco_browser.query);
        if(key==SDLK_ESCAPE)close=1;
        else if(eco_browser.kind==ECO_ACT && (key==SDLK_LEFT || key==SDLK_RIGHT)){
            eco_browser.family=(eco_browser.family+(key==SDLK_LEFT?-1:1)+ECO_FAMILIES)%ECO_FAMILIES;
            filter=1;
        }
        else if(key==SDLK_TAB){hear=!e->key.repeat;dry=mod&KMOD_SHIFT;}
        else if(key==SDLK_RETURN || key==SDLK_KP_ENTER)add=!e->key.repeat;
        else if(key==SDLK_BACKSPACE && len){eco_browser.query[(mod&KMOD_CTRL)?0:len-1]=0;filter=1;}
        else if(key>=32 && key<=126 && !(mod&(KMOD_ALT|KMOD_GUI|KMOD_CTRL))){
            if(len+1<sizeof eco_browser.query){
                eco_browser.query[len]=(char)(key==SDLK_2 && (mod&KMOD_SHIFT)?'@':key==SDLK_MINUS && (mod&KMOD_SHIFT)?'_':key);eco_browser.query[len+1]=0;filter=1;
            }
        }else step=key==SDLK_UP?-1:key==SDLK_DOWN?1:key==SDLK_PAGEUP?-ECO_ROWS:key==SDLK_PAGEDOWN?ECO_ROWS:
                    key==SDLK_END?eco_browser.hits:key==SDLK_HOME?-eco_browser.hits:0;
    }else if(e->type==SDL_MOUSEWHEEL)step=-wheel;
    else if(e->type==SDL_MOUSEBUTTONDOWN && e->button.button==SDL_BUTTON_LEFT){
        if(x<0 || y<0 || x>=900 || y>=578 || (x>=806 && y<44))close=1;
        else if(eco_browser.kind==ECO_ACT && y>=12 && y<40 && x>=249 && x<529){
            eco_browser.family=x>=297 && x<481?0:
                (eco_browser.family+(x<297?-1:1)+ECO_FAMILIES)%ECO_FAMILIES;
            filter=1;
        }
        else if(eco_browser.kind==ECO_ACT && y>=12 && y<40 && x>=542 && x<792){
            eco_browser.inventory=x>=666;eco_browser.family=0;filter=1;
        }
        else if(y>=108 && y<136 && x>=22 && x<876){eco_browser.kind=(x-22)/107;filter=1;}
        else if(y>=153 && y<513 && x>=22 && x<556){
            int row=eco_browser.first+(y-153)/36;
            if(row<eco_browser.hits){step=row-eco_browser.selected;hear=e->button.clicks>=2;}
        }else if(p && !eco_pending(p) && x>=580 && x<872){
            if(y>=383 && y<411){
                if(x<729){eco_browser.tile^=1;eco_stop(device,a);}
                else hear=dry=1;
            }else if(y>=419 && y<447){if(x<729)hear=1;else eco_stop(device,a);}
            else if(y>=475 && y<503){
                if(x>=677)add=1;
                else if(p->kind==ECO_ACT){
                    fx_shelf.act[p->index]^=1;fx_shelf_save();filter=eco_browser.kind==ECO_PIN;
                }
                else if(p->kind==ECO_SUN){fx_shelf_toggle(p->index);filter=eco_browser.kind==ECO_PIN;}
            }
        }
    }
    if(step || filter || close || add)eco_stop(device,a);
    if(filter)eco_filter();
    if(step && eco_browser.hits){
        int at=eco_browser.selected=SDL_clamp(eco_browser.selected+step,0,eco_browser.hits-1);
        eco_browser.first=SDL_clamp(eco_browser.first,at-ECO_ROWS+1,at);
    }
    if(hear)eco_hear(device,a,bank,dry);
    if(add && p && !eco_pending(p) && mx_editable()){
        if(p->kind==ECO_SAVED || p->kind==ECO_STARTER){
            fx_library.starters=p->kind==ECO_STARTER;
            if(!fx_library.starters)fx_library.row[0]=p->patch;
            fx_library_add(fx_library.starters?p->index:0,device,a,ui,pages,bank);
            if(fx_canvas.popup)snprintf(eco_browser.notice,sizeof eco_browser.notice,"%s",fx_library.notice);
        }else if(p->kind==ECO_ACT){
            int type=ts_act(p->index)->type;
            TsVoiceBank *tile=NULL;
            if((type==TS_MATRIX_FX_FLOP || type==TS_MATRIX_FX_READER) && eco_browser.tile){
                TsSample selection;
                if(!bank || !fx_tile_selection(bank,&selection) || !(tile=ts_flop_bank_new(&selection))){
                    strcpy(eco_browser.notice,"SELECT UP TO 10 MIN IN SAMPLE");matrix_window.dirty=1;return 1;
                }
            }
            fx_insert(type,-1,p->index,device,a,ui,pages,bank);
            if(tile && !fx_canvas.popup){
                int slot=mx_effect_slot();
                if(device)SDL_LockAudioDevice(device);
                int ok=ts_matrix_voice_swap(&a->sister.matrix_effects,slot,matrix_window.effect_open,&tile);
                if(device)SDL_UnlockAudioDevice(device);
                strcpy(matrix_window.status,ok?"TILE IN PERFORMANCE MEMORY / RELOAD AFTER OPENING PROJECT":"CHOOSE LOAD TILE");
            }
            free(tile);
        }
        else fx_popup_add(p->kind==ECO_SUN?TS_MATRIX_FX_SUNVOX:p->index,
                          p->kind==ECO_SUN?p->index:-1,device,a,ui,pages,bank);
    }
    if(close)fx_canvas.popup=0;
    if(!fx_canvas.popup)eco_browser_dispose();
    matrix_window.dirty=1;return 1;
}
