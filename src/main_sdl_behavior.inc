#include "main_sdl_behavior_analysis.inc"

static struct {
    BehaviorPassage source;
    TsModLane lane[BEHAVIOR_COUNT];
    int target,page,first,last,reverse,invert,drag,hover;
    char message[108];
} behavior;

/* Audition a neutral tone via a normal preview voice. Stop only this voice
   before reusing its fixed storage. The device never reads the editor. */
static TsSample behavior_tone;
static void behavior_stop(SDL_AudioDeviceID device,AudioState *a)
{
    if(device)SDL_LockAudioDevice(device);
    for(int i=0;i<TS_NOTE_BANK_VOICE_CAPACITY;i++){
        TsNoteVoice *voice=&a->notes.voices[i];
        if(voice->preview && voice->sample==&behavior_tone)memset(voice,0,sizeof *voice);
    }
    if(device)SDL_UnlockAudioDevice(device);
}

static void behavior_listen(SDL_AudioDeviceID device,AudioState *a,int kind)
{
    enum { rate=8000 };
    static float pcm[60*rate*2];
    behavior_stop(device,a);
    TsModLane *l=&behavior.lane[kind];
    int n=(int)lround(l->seconds*rate);
    if(n<2 || n>60*rate)return;
    for(int i=0;i<n;i++){
        float value=ts_mod_value(l,(double)i/(n-1));
        float fade=fminf(1,SDL_min(i,n-1-i)/40.f);
        float tone=.16f*fade*sinf(6.28318530718f*220*(i%rate)/rate);
        pcm[2*i]=tone*(kind==2?1-value:value);
        pcm[2*i+1]=tone*value;
    }
    behavior_tone=(TsSample){.data=pcm,.frames=n,.sample_rate=rate,.channels=2};
    TsNoteEvent event={.origin=TS_NOTE_ORIGIN_QWERTY,.key=63,.midi_note=60,.velocity=100};
    TsTuning tuning={60,0};
    if(device)SDL_LockAudioDevice(device);
    TsNoteStartResult result=ts_note_bank_start_preview_event(&a->notes,&behavior_tone,
        &tuning,&event,0,n,0,a->output_rate);
    if(device)SDL_UnlockAudioDevice(device);
    snprintf(behavior.message,sizeof behavior.message,"%s",result==TS_NOTE_STARTED?
        "PREVIEW / 220 HZ    STOP ENDS ONLY THIS VOICE":"PREVIEW UNAVAILABLE / CHECK VOICE LIMIT");
}

static void behavior_refresh(void)
{
    for(int i=0;i<BEHAVIOR_COUNT;i++)
        behavior_curve(&behavior.lane[i],&behavior.source,i,behavior.first,behavior.last,
                       behavior.reverse,behavior.invert);
    snprintf(behavior.message,sizeof behavior.message,
        "LISTEN TO A GUIDE TONE OR DRAG A GRAPH TO A PARAMETER BELOW. ESC CANCELS.");
}

/* Reuse the editor's stable destinations, including individual pedals.
   Only the current lane's own mappings and unowned controls are eligible. */
typedef struct {
    char name[48];
    TsModMap map[TS_MOD_FIELDS];
    int count;
} BehaviorTargets;

static void behavior_targets(const TsModControls *c,BehaviorTargets *t)
{
    memset(t,0,sizeof *t);
    int capacity=0;
    ModChoice *choices=mod_choice_storage(&capacity);
    int assigned=mod_map_count(c);
    int n=assigned?assigned:mod_choices(choices,capacity,c);
    if(!n)return;
    behavior.target=SDL_clamp(behavior.target,0,n-1);
    int at=behavior.target;
    if(assigned){
        for(unsigned i=0;i<c->map_count;i++){
            const TsModMap *m=&c->map[i];
            if(m->lane!=(unsigned)modulation_window.lane || at--!=0)continue;
            int slot=ts_mod_target(&matrix_window.controls,m);
            if(slot<0)return;
            mod_target_label(ts_matrix_effect_at(&matrix_window.controls,slot),m->child,t->name,sizeof t->name);
            t->map[t->count++]=*m;
            break;
        }
    }else if(c->map_count<TS_MOD_MAPS){
        ModChoice d=choices[at];
        snprintf(t->name,sizeof t->name,"%s",d.name);
        int slot=ts_fx_find(&matrix_window.controls,d.target);
        if(slot<0)return;
        const TsMatrixEffectControls *v=ts_matrix_effect_at(&matrix_window.controls,slot);
        for(unsigned f=0;f<TS_MOD_FIELDS;f++){
            if(!ts_mod_field_available(v,d.child,f))continue;
            TsModMap m={.target=d.target,.child=d.child,.type=ts_mod_target_type(v,d.child),
                .field=f,.enabled=1,.lane=modulation_window.lane,.low=0,.high=1};
            if(ts_mod_bind(v,&m) && !mod_owned(&m,-1))t->map[t->count++]=m;
        }
    }
    behavior.page=SDL_clamp(behavior.page,0,SDL_max(0,t->count-1)/8);
}

static int behavior_hit(int x,int y)
{
    if(x<300 || x>=1244 || y<587 || y>=675 || (y-587)%44>=36 || (x-300)%236>=226)return -1;
    return (y-587)/44*4+(x-300)/236;
}

static void behavior_paint(const TsModControls *c)
{
    BehaviorTargets t;
    behavior_targets(c,&t);
    char s[96];
    /* Hide inactive editor controls while the passage is staged. */
    mod_rect(0,0,1280,800,MOD_BG);
    mod_rect(0,0,1280,65,0xff302736u);
    mod_text(24,20,"BEHAVIOR",mod_ink[0],3);
    mod_text(300,26,"CURRENT SAMPLE / FX CANVAS",MOD_TEXT,2);
    mod_rect(16,80,248,678,MOD_PANEL);
    mod_text(32,100,"01 / PREVIEW",mod_ink[0],2);
    mod_text(32,138,"HEAR THE RHYTHM ON A GUIDE TONE.",MOD_TEXT,1);
    mod_text(32,162,"STOP LEAVES OTHER NOTES PLAYING.",MOD_TEXT,1);
    mod_text(32,258,"02 / EDIT",mod_ink[1],2);
    mod_text(32,296,"TRIM BY DRAGGING EITHER END.",MOD_TEXT,1);
    mod_text(32,320,"RESET RESTORES ALL THREE GRAPHS.",MOD_TEXT,1);
    mod_text(32,416,"03 / ASSIGN",mod_ink[2],2);
    mod_text(32,454,"USE THE ARROWS TO CHANGE TARGET.",MOD_TEXT,1);
    mod_text(32,478,"DRAG A GRAPH TO A CONTROL.",MOD_TEXT,1);
    mod_text(32,574,"04 / PLAY",mod_ink[3],2);
    mod_text(32,612,"RETRIGGER TO REPLAY THE LANE.",MOD_TEXT,1);
    mod_text(32,636,"ADJUST LOW AND HIGH TO LIMIT IT.",MOD_TEXT,1);
    mod_text(32,660,"CTRL+Z UNDOES THE DROP.",MOD_TEXT,1);
    snprintf(s,sizeof s,"SAMPLE BEHAVIOR / LANE %d / %.3f S",modulation_window.lane+1,behavior.lane[0].seconds);
    mod_text(300,90,s,MOD_TEXT,2);
    mod_button(900,80,144,"STOP",0);
    mod_button(1060,80,182,"CANCEL",0);
    for(int i=0;i<3;i++){
        int y=132+96*i;
        mod_text(300,y+4,behavior.lane[i].name,mod_ink[i],2);
        mod_button(300,y+34,122,"LISTEN",0);
        mod_rect(448,y,792,80,MOD_PANEL);
        mod_curve(&behavior.lane[i],452,y+4,784,70,mod_ink[i],1);
    }
    float scale=784.f/behavior.source.bins;
    mod_text(300,436,"TRIM",MOD_TEXT,2);
    mod_rect(452,428,784,28,MOD_PANEL);
    int left=452+(int)(scale*behavior.first),right=452+(int)(scale*behavior.last);
    mod_rect(left,439,SDL_max(1,right-left),5,mod_ink[1]);
    mod_rect(left-3,428,7,28,MOD_TEXT);mod_rect(right-3,428,7,28,MOD_TEXT);
    snprintf(s,sizeof s,"%.3f - %.3f S",behavior.source.seconds*behavior.first/behavior.source.bins,
             behavior.source.seconds*behavior.last/behavior.source.bins);
    mod_text(452,480,s,MOD_DIM,2);
    mod_button(758,472,146,"REVERSE",behavior.reverse);
    mod_button(914,472,146,"INVERT",behavior.invert);
    mod_button(1070,472,170,"RESET",0);
    mod_button(300,532,48,"<",0);mod_button(768,532,48,">",0);
    mod_text(364,540,t.name,MOD_TEXT,2);
    mod_button(1000,532,48,"<",0);mod_button(1192,532,48,">",0);
    snprintf(s,sizeof s,"%d / %d",t.count?behavior.page+1:0,(t.count+7)/8);
    mod_text(1070,540,s,MOD_DIM,2);
    for(int i=0;i<8 && i+8*behavior.page<t.count;i++){
        TsModMap *m=&t.map[i+8*behavior.page];
        int slot=ts_mod_target(&matrix_window.controls,m);
        if(slot<0)continue;
        ts_mod_parameter_name(ts_matrix_effect_at(&matrix_window.controls,slot),m->child,m->field,s,sizeof s);
        s[17]=0;
        mod_button(300+i%4*236,587+i/4*44,226,s,behavior.drag>0 && behavior.hover==i);
    }
    if(!t.count)mod_text(300,600,"NO TARGET / ADD AN EFFECT OR CHOOSE A FREE LANE",MOD_YELLOW,2);
    mod_text(300,700,mod_map_count(c)?"SHARED LANE / REPLACES THE CURVE FOR ALL ITS ASSIGNMENTS":"DROP TO REPLACE THE SELECTED LANE AND ASSIGN IT",MOD_YELLOW,1);
    mod_text(300,734,behavior.message,MOD_TEXT,1);
}

static void behavior_input(TsModControls *c,const SDL_Event *e,int x,int y,SDL_AudioDeviceID device,
                           AudioState *a,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    if(e->type==SDL_MOUSEBUTTONDOWN && e->button.button==SDL_BUTTON_LEFT){
        if(y>=80 && y<110 && x>=900){
            behavior_stop(device,a);
            if(x>=1060)behavior_open=0;
        }else if(y>=132 && y<420 && (y-132)%96<80){
            int kind=(y-132)/96;
            if(x>=448 && x<1240)behavior.drag=kind+1;
            else if(x>=300 && x<422 && (y-132)%96>=34 && (y-132)%96<64)
                behavior_listen(device,a,kind);
        }else if(y>=428 && y<456 && x>=444 && x<=1244){
            behavior.drag=(x-452)*behavior.source.bins*2<784*(behavior.first+behavior.last)?-1:-2;
        }else if(y>=472 && y<502 && x>=758 && x<1240){
            if(x<904)behavior.reverse^=1;
            else if(x>=914 && x<1060)behavior.invert^=1;
            else if(x>=1070){
                behavior.first=behavior.reverse=behavior.invert=0;
                behavior.last=behavior.source.bins;
            }
            behavior_refresh();
        }else if(y>=532 && y<562){
            if((x>=300 && x<348) || (x>=768 && x<816)){
                behavior.target+=x<348?-1:1;
                behavior.page=0;
            }else if((x>=1000 && x<1048) || (x>=1192 && x<1240))behavior.page+=x<1048?-1:1;
            BehaviorTargets t;
            behavior_targets(c,&t);
        }
        if(behavior.drag)SDL_CaptureMouse(SDL_TRUE);
    }
    if(e->type!=SDL_MOUSEMOTION && e->type!=SDL_MOUSEBUTTONUP)return;
    behavior.hover=behavior_hit(x,y);
    if(behavior.drag<0){
        int min_bins=(int)ceil(.05*behavior.source.bins/behavior.source.seconds-1e-8);
        int bin=(int)lround((x-452)*behavior.source.bins/784.);
        if(behavior.drag==-1)behavior.first=SDL_clamp(bin,0,behavior.last-min_bins);
        else behavior.last=SDL_clamp(bin,behavior.first+min_bins,behavior.source.bins);
        behavior_refresh();
    }
    if(e->type!=SDL_MOUSEBUTTONUP || e->button.button!=SDL_BUTTON_LEFT)return;
    int kind=behavior.drag-1;
    behavior.drag=0;
    SDL_CaptureMouse(SDL_FALSE);
    if(kind<0 || behavior.hover<0 || !mx_editable())return;
    BehaviorTargets t;
    behavior_targets(c,&t);
    int index=behavior.page*8+behavior.hover;
    if(index>=t.count)return;
    modulation_window.before=mx_snapshot(device,a,pages,bank);
    if(!modulation_window.before)return;
    if(!mod_map_count(c))c->map[c->map_count++]=t.map[index];
    c->lane[modulation_window.lane]=behavior.lane[kind];
    ++c->retrigger;
    behavior_stop(device,a);
    behavior_open=0;
    modulation_window.draw=0;
    mx_editor_commit(modulation_window.node,&mod_edit,device,a,ui);
    ui->project_modified=1;
    modulation_history_finish(device,a,pages,bank);
    snprintf(modulation_window.status,sizeof modulation_window.status,
        "SAMPLED / RETRIGGER TO PLAY AGAIN / LOW AND HIGH LIMIT THE RANGE / ON TO BYPASS / CTRL+Z UNDO");
}
