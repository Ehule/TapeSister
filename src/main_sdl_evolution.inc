#include "main_sdl_evolution_audio.inc"

typedef struct {
    EvoRecipe recipe;
    TsSample a,b,state;
    SDL_Thread *thread;
    SDL_atomic_t done;
    int ok;
} EvoJob;
typedef struct {
    char root[900],message[104];
    EvoRecipe current;
    int open,chosen,a,b,locks,distance,vote[9];
    unsigned seed;
    TsSample preview,donor;
    EvoJob job;
} EvolutionLibrary;
static EvolutionLibrary evo;

static void evo_notice(const char *s)
{
    snprintf(evo.message,sizeof evo.message,"%s",s);
}

static int evo_visit(int id)
{
    if(!evo_recipe(evo.root,id,&evo.current))return 0;
    evo.chosen=0;
    memset(evo.vote,0,sizeof evo.vote);
    char path[1024];
    evo_path(path,evo.root,id,12);
    FILE *f=fopen(path,"r");
    if(f){
        int i,v;
        while(fscanf(f,"%1d %1d",&i,&v)==2)
            if(i>=1 && i<=8 && v>=1 && v<=4)evo.vote[i]=v;
        fclose(f);
    }
    evo_notice("PLAY A NUMBER THEN SET PARENT A OR B. CHOOSE ACROSS GENERATIONS.");
    return 1;
}

static void evo_browse(int step)
{
    DIR *dir=opendir(evo.root);
    if(!dir)return;
    int best=0;
    struct dirent *entry;
    while((entry=readdir(dir))){
        int id;
        if(strlen(entry->d_name)!=6 || sscanf(entry->d_name,"G%5d",&id)!=1 || id<1)continue;
        if(step>0 ? (id<=evo.current.id || (best && id>=best)):
            (id<=best || (step<0 && id>=evo.current.id)))continue;
        EvoRecipe check;
        if(evo_recipe(evo.root,id,&check))best=id;
    }
    closedir(dir);
    if(best)evo_visit(best);
    else evo_notice("SELECT UP TO 15 SECONDS IN A SAMPLE TILE AND PRESS NEW FAMILY.");
}

static int evo_open(void)
{
    if(!*evo.root){
        char *base=SDL_GetPrefPath("TapeSister","Evolution");
        if(!base || strlen(base)>=sizeof evo.root){SDL_free(base);return 0;}
        strcpy(evo.root,base);
        SDL_free(base);
        evo.seed=1;evo.distance=50;evo.locks=EVO_GAPS;
        evo_browse(0);
    }
    return 1;
}

static void evo_stop(SDL_AudioDeviceID device,AudioState *audio)
{
    if(device)SDL_LockAudioDevice(device);
    for(int i=0;i<TS_NOTE_BANK_VOICE_CAPACITY;i++){
        TsNoteVoice *v=&audio->notes.voices[i];
        if(v->preview && v->sample==&evo.preview)memset(v,0,sizeof *v);
    }
    if(device)SDL_UnlockAudioDevice(device);
    ts_sample_free(&evo.preview);
}

static int evo_load(TsSample *s,int ref)
{
    char path[1024];
    evo_path(path,evo.root,ref/10,ref%10);
    return ref>=10 && evo_read(s,path);
}

static int evo_play(SDL_AudioDeviceID device,AudioState *audio,int slot)
{
    evo_stop(device,audio);
    if(!evo_load(&evo.preview,evo.current.id*10+slot)){
        evo_notice("MISSING AUDIO / START A FAMILY OR RESTORE ITS FOLDER");return 0;
    }
    TsNoteEvent event={.origin=TS_NOTE_ORIGIN_QWERTY,.key=62,.midi_note=60,.velocity=100};
    TsTuning tuning={60,0};
    if(device)SDL_LockAudioDevice(device);
    TsNoteStartResult result=ts_note_bank_start_preview_event(&audio->notes,&evo.preview,
        &tuning,&event,0,evo.preview.frames,0,audio->output_rate);
    if(device)SDL_UnlockAudioDevice(device);
    if(result!=TS_NOTE_STARTED){evo_notice("NO PREVIEW VOICE AVAILABLE");return 0;}
    evo.chosen=slot;
    evo_notice(slot?"PLAYING CHILD / PICK A PARENT OR LOG A LISTENING DECISION":"SOURCE / UNCHANGED LEVEL");
    return 1;
}

static int SDLCALL evo_worker(void *ptr)
{
    EvoJob *j=ptr;
    j->ok=evo_render(evo.root,&j->recipe,&j->a,j->recipe.b?&j->b:&j->a,
                     j->state.data?&j->state:NULL);
    SDL_AtomicSet(&j->done,1);
    return 0;
}

static void evo_finish(void)
{
    EvoJob *j=&evo.job;
    if(j->thread)SDL_WaitThread(j->thread,NULL);
    if(j->ok){
        evo_visit(j->recipe.id);
        evo.a=evo.b=0;
        evo.seed=j->recipe.seed+1;
        ts_sample_free(&evo.donor);
    }else evo_notice("CHECK PASSAGE, PARENTS AND DISK SPACE / NEED 0.05 TO 15 SECONDS OF AUDIBLE MONO OR STEREO");
    ts_sample_free(&j->a);ts_sample_free(&j->b);ts_sample_free(&j->state);
    memset(j,0,sizeof *j);
}

static void evo_grow(const TsInstrument *bank,int fresh)
{
    EvoJob *j=&evo.job;
    if(j->thread)return;
    j->recipe=(EvoRecipe){.id=evo.current.id,.locks=evo.locks,.distance=evo.distance,.seed=evo.seed};
    char err[160];
    if(fresh){
        if(!bank || !bank->current.data)goto fail;
        TsSample view=bank->current;
        if(bank->has_selection){
            if(bank->selection_first>=bank->selection_last || bank->selection_last>view.frames)goto fail;
            view.data+=bank->selection_first*view.channels;
            view.frames=bank->selection_last-bank->selection_first;
        }
        if(!evo_valid(&view) || !ts_sample_clone(&j->a,&view,err,sizeof err))goto fail;
    }else{
        if(!evo.a || !evo.b || evo.a==evo.b){evo_notice("PICK TWO DIFFERENT PARENTS FIRST");return;}
        j->recipe.a=evo.a;j->recipe.b=evo.b;
        if(!evo_load(&j->a,evo.a) || !evo_load(&j->b,evo.b))goto fail;
    }
    if(evo.donor.data && !ts_sample_clone(&j->state,&evo.donor,err,sizeof err))goto fail;
    j->thread=SDL_CreateThread(evo_worker,"Evolution",j);
    if(j->thread){evo_notice("GROWING EIGHT / PLAYBACK CONTINUES");return;}
fail:
    evo_finish();
}

static void evo_drop(const char *file)
{
    if(evo.job.thread){evo_notice("WAIT FOR THIS GENERATION BEFORE DROPPING A STATE");return;}
    TsSample state={0};
    double peak;
    if(evo_read(&state,file) && evo_rms(&state,&peak)>0){
        ts_sample_free(&evo.donor);evo.donor=state;
        evo_notice("EXTERNAL STATE READY FOR THE NEXT GENERATION / CLEAR TO BYPASS");
    }else{
        ts_sample_free(&state);
        evo_notice("DROP AN AUDIBLE WAV / MONO OR STEREO / 8 TO 96 KHZ / 0.05 TO 15 SECONDS");
    }
}

static void evo_vote(int vote)
{
    if(!evo.chosen){evo_notice("AUDITION A CHILD FIRST");return;}
    char path[1024];
    evo_path(path,evo.root,evo.current.id,12);
    FILE *f=fopen(path,"a");
    int ok=f && fprintf(f,"%d %d\n",evo.chosen,vote)>0;
    if(f && fclose(f))ok=0;
    if(ok)evo.vote[evo.chosen]=vote;
    evo_notice(ok?"LISTENING DECISION APPENDED / ALL AUDIO RETAINED":"COULD NOT SAVE DECISION");
}

/* Shared rectangles for drawing and hit testing. */
static int evo_panel(int x,int y,Uint32 text,Uint32 dim,Uint32 accent)
{
    int paint=x<0;
    const char *labels[]={"NEW FAMILY","SOURCE","STOP","FOLDER","< PREV","NEXT >","CLEAR WAV","GROW 8",
        "SET A","SET B","GO TO A","GO TO B","KEEP","REJECT","SKIP","REVISIT",
        "LOCK GAPS","LOCK IMAGE","DIST -","DIST +","SEED -","SEED +","RECIPE","STATE WAV"};
    for(int i=0;i<32;i++){
        int left=20+(i%8)*115,top=(int[]){184,238,311,399}[i/8];
        if(!paint){
            if(x>=left && x<left+109 && y>=top && y<top+36)return i;
            continue;
        }
        int active=(i==16 && (evo.locks&EVO_GAPS)) || (i==17 && (evo.locks&EVO_IMAGE)) ||
                   (i==23 && evo.donor.data);
        if(i>=24){
            const char *names[]={"PLAY","KEEP","REJECT","SKIP","REVISIT"};
            char label[16];
            snprintf(label,sizeof label,"%d %s",i-23,names[evo.vote[i-23]]);
            perf_button(left,top,109,36,label,160+i,evo.current.id && evo.chosen==i-23,1);
        }else perf_button(left,top,109,36,labels[i],160+i,active,0);
    }
    if(!paint)return x>=815 && x<935 && y>=359 && y<391?32:-1;
    perf_button(815,359,120,32,"COPY TO TILE",192,0,0);
    char line[128];
    EvoRecipe r=evo.current;
    snprintf(line,sizeof line,"EVOLUTION / G%05d    FROM %05d.%d + %05d.%d    SEED %u    %s",
        r.id,r.a/10,r.a%10,r.b/10,r.b%10,r.seed,r.state?"EXTERNAL WAV":"LOCAL DSP");
    perf_small(20,154,line,accent);
    if(collect_library[0])perf_small(810,154,"SET LIBRARY",accent);
    snprintf(line,sizeof line,"PARENTS   A %05d.%d   B %05d.%d      NEXT   DISTANCE %d%%   SEED %u   %s",
        evo.a/10,evo.a%10,evo.b/10,evo.b%10,evo.distance,evo.seed,evo.donor.data?"WAV ARMED":"LOCAL");
    perf_small(20,286,line,text);
    perf_small(20,368,"COMPARE / MATCHED RMS     1 TO 8 PLAY    0 SOURCE    STOP RELEASES ONLY THIS PREVIEW",dim);
    perf_small(20,457,evo.message,accent);
    perf_small(20,487,"TESSA / OPEN SOURCE.WAV AND REFERENCE.WAV IN STATE STUDIO. DROP ITS WAV HERE BEFORE GROW.",text);
    perf_small(20,513,"FOLDER COPIES THE GENERATION PATH. RECIPE RESTORES SETTINGS. STATE WAV REARMS ITS RETURN.",dim);
    return -1;
}

static void evo_action(int action,SDL_AudioDeviceID device,AudioState *audio,const TsInstrument *bank)
{
    if(action<0)return;
    if(action==32){evo_notice("COPY FROM SAMPLE WORKSPACE");return;}
    if(action>=24){evo_play(device,audio,action-23);return;}
    if(action==1){evo_play(device,audio,0);return;}
    if(action==2){evo_stop(device,audio);return;}
    if(evo.job.thread)return;
    int ref=evo.current.id*10+evo.chosen;
    switch(action){
    case 0:case 7:evo_grow(bank,action==0);break;
    case 3:{
        char path[1024];
        snprintf(path,sizeof path,"%sG%05d",evo.root,evo.current.id);
        evo_notice(evo.current.id && !SDL_SetClipboardText(path)?"FOLDER PATH COPIED":"NO PATH COPIED");
        break;
    }
    case 4:case 5:evo_browse(action==4?-1:1);break;
    case 6:ts_sample_free(&evo.donor);evo_notice("EXTERNAL STATE BYPASSED");break;
    case 8:if(evo.current.id)evo.a=ref;break;
    case 9:if(evo.current.id)evo.b=ref;break;
    case 10:case 11:{
        int parent=action==10?evo.current.a:evo.current.b;
        if(parent && evo_visit(parent/10))evo_play(device,audio,parent%10);
        else evo_notice("ROOT OR MISSING ANCESTOR / SOURCE REMAINS IN THIS FOLDER");
        break;
    }
    case 12:case 13:case 14:case 15:evo_vote(action-11);break;
    case 16:evo.locks^=EVO_GAPS;break;
    case 17:evo.locks^=EVO_IMAGE;break;
    case 18:case 19:evo.distance=SDL_clamp(evo.distance+(action==18?-10:10),10,100);break;
    case 20:case 21:evo.seed+=action==20?-1:1;break;
    case 22:
        if(evo.current.id){
            evo.seed=evo.current.seed;evo.locks=evo.current.locks;evo.distance=evo.current.distance;
            evo.a=evo.current.a;evo.b=evo.current.b;
            ts_sample_free(&evo.donor);
            if(!evo.current.state)break;
        }else break;
        /* fall through */
    case 23:{
        char path[1024];
        evo_path(path,evo.root,evo.current.id,10);evo_drop(path);break;
    }
    }
}

static void evo_copy(SDL_AudioDeviceID device,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    TsInstrument *tile=malloc(sizeof *tile);
    if(!tile){evo_notice("OUT OF MEMORY");return;}
    ts_instrument_init(tile);
    TsSample s={0};
    char err[160];
    int ref=evo.current.id*10+evo.chosen;
    if(evo_load(&s,ref)){
        snprintf(s.name,sizeof s.name,"G%05d.%d",evo.current.id,evo.chosen);
        if(ts_instrument_import_sample(tile,&s,0,0,0,TS_LOOP_FORWARD,err,sizeof err) &&
           keep_place(device,ui,pages,bank,&tile)){
            ui->project_modified=1;
            snprintf(evo.message,sizeof evo.message,"COPIED TO SAMPLE %02d:%02d / GENERATION UNCHANGED",
                     ui->captured_tile_page+1,ui->captured_tile_slot+1);
        }else evo_notice("CHECK FOR A FREE SAMPLE TILE / GENERATION UNCHANGED");
    }else evo_notice("NO AUDIO TO COPY");
    if(tile){ts_instrument_free(tile);free(tile);}
    ts_sample_free(&s);
}

/* Exercise both generations with disposable synthetic material. */
static int evo_audit(SDL_AudioDeviceID device,AudioState *audio)
{
    static float wave[24000];
    static TsInstrument test;
    if(!evo_open())return 0;
    evo.open=1;
    for(int i=0;i<24000;i++)
        wave[i]=(i%8000<6000)?.18f*sinf((float)(2*M_PI*(110+55*(i/8000))*i/8000)):0;
    test.current=(TsSample){.data=wave,.frames=24000,.channels=1,.sample_rate=8000};
    int initial=evo.current.id;
    evo_grow(&test,1);
    if(!evo.job.thread)return 0;
    evo_finish();
    if(evo.current.id<=initial || !evo_play(device,audio,2))return 0;
    evo_action(8,device,audio,NULL);
    if(!evo_play(device,audio,6))return 0;
    evo_action(9,device,audio,NULL);
    evo_stop(device,audio);
    int parent=evo.current.id;
    /* A synthetic WAV stands in for the manual State Studio return. */
    char path[1024];
    evo_path(path,evo.root,parent,7);
    evo_drop(path);
    if(!evo.donor.data)return 0;
    evo_grow(NULL,0);
    if(!evo.job.thread)return 0;
    evo_finish();
    printf("Evolution G%d / parents %d + %d / seed %u\n",evo.current.id,evo.current.a,evo.current.b,evo.current.seed);
    return evo.current.state && evo.current.a==parent*10+2 && evo.current.b==parent*10+6;
}
