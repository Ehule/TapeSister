#include "tapesister/save_io.h"

typedef struct {
    char name[13];
    int target,lo,hi,curve,value;
} PersonalMap;
typedef struct {
    char name[21];
    PersonalMap map[4];
} PersonalPatch;
typedef struct {
    char root[900],message[100],entry[21];
    int open,id,drag,edit,bypass,key;
    PersonalPatch patch,initial;
    TsSample source;
} PersonalLibrary;
static PersonalLibrary personal;
static const char *personal_targets[]={"LEVEL","TONE","DRIVE","BALANCE","SPEED","WIDTH"};

static void personal_notice(const char *s)
{
    snprintf(personal.message,sizeof personal.message,"%s",s);
}

static float personal_value(PersonalMap m)
{
    float x=.01f*m.value;
    if(m.curve==1)x*=x;
    if(m.curve==2)x=x*(2-x);
    return .01f*(m.lo+(m.hi-m.lo)*x);
}

/* Compute the expensive part only on control changes. */
static void personal_apply(SDL_AudioDeviceID device,AudioState *audio)
{
    float a[PI_TARGETS]={1,1,0,.5f,.5f,.5f};
    if(!personal.bypass)for(int i=0;i<4;i++){
        PersonalMap m=personal.patch.map[i];
        a[m.target]=personal_value(m);
    }
    a[PI_TONE]=.005f+.995f*a[PI_TONE]*a[PI_TONE];
    a[PI_DRIVE]*=12;
    a[PI_BALANCE]=a[PI_BALANCE]*2-1;
    a[PI_SPEED]=exp2f(2*a[PI_SPEED]-1);
    a[PI_WIDTH]*=2;
    if(device)SDL_LockAudioDevice(device);
    memcpy(audio->personal.target,a,sizeof a);
    if(device)SDL_UnlockAudioDevice(device);
}

static void personal_gate(SDL_AudioDeviceID device,AudioState *audio,int key)
{
    double ratio=key>0?exp2((key-1)/12.):1;
    if(device)SDL_LockAudioDevice(device);
    PersonalVoice *v=&audio->personal;
    if(key && v->source){
        if(v->env==0){
            v->position=0;v->low=(TsStereoFrame){0};
            memcpy(v->now,v->target,sizeof v->now);
        }
        v->ratio=ratio;v->gate=1;
    }else v->gate=0;
    if(device)SDL_UnlockAudioDevice(device);
    personal.key=key;
}

static void personal_install(SDL_AudioDeviceID device,AudioState *audio,TsSample source,
                             PersonalPatch patch,int id)
{
    TsSample old=personal.source;
    if(device)SDL_LockAudioDevice(device);
    personal.source=source;
    audio->personal=(PersonalVoice){.source=&personal.source};
    if(device)SDL_UnlockAudioDevice(device);
    ts_sample_free(&old);
    personal.id=id;personal.bypass=personal.key=personal.drag=personal.edit=0;
    personal.initial=personal.patch=patch;
    personal_apply(device,audio);
}

static int personal_capture(SDL_AudioDeviceID device,AudioState *audio,const TsInstrument *bank)
{
    if(!bank || !bank->current.data)return 0;
    TsSample view=bank->current,copy={0};
    if(bank->has_selection){
        if(bank->selection_last>view.frames || bank->selection_first>=bank->selection_last)return 0;
        view.frames=bank->selection_last-bank->selection_first;
        view.data+=view.channels*bank->selection_first;
    }
    double peak;char err[160];
    if(!evo_valid(&view) || !evo_rms(&view,&peak) || peak>1 ||
       !ts_sample_clone(&copy,&view,err,sizeof err))return 0;
    PersonalPatch patch={"NEW INSTRUMENT",{
        {"WEIGHT",PI_LEVEL,0,100,0,75},{"LIGHT",PI_TONE,5,100,1,80},
        {"GRAIN",PI_DRIVE,0,90,1,15},{"DRIFT",PI_SPEED,25,75,0,50}}};
    personal_install(device,audio,copy,patch,0);
    return 1;
}

static int personal_root(void)
{
    if(*personal.root)return 1;
    char *s=SDL_GetPrefPath("TapeSister","Instruments");
    if(s && strlen(s)<sizeof personal.root)strcpy(personal.root,s);
    SDL_free(s);
    return *personal.root!=0;
}

static uint64_t personal_signature(const TsSample *s)
{
    uint64_t h=ts_save_io_hash(UINT64_C(14695981039346656037),&s->sample_rate,4);
    h=ts_save_io_hash(h,&s->channels,1);
    return ts_save_io_hash(h,s->data,sizeof(float)*s->frames*s->channels);
}

/* Reserve a new folder even for a revision. The recipe is the commit marker. */
static int personal_save(void)
{
    if(!personal.source.data || !personal_root())return 0;
    char path[1024],tmp[1024],err[160];
    int id=personal.id;
    for(;;){
        if(++id>99999)return 0;
        snprintf(path,sizeof path,"%sI%05d",personal.root,id);
        if(!archive_mkdir(path))break;
        if(errno!=EEXIST)return 0;
    }
    snprintf(path,sizeof path,"%sI%05d/Source.wav",personal.root,id);
    if(!ts_sample_save_wav32f(&personal.source,path,err,sizeof err))return 0;
    snprintf(tmp,sizeof tmp,"%sI%05d/patch.tmp",personal.root,id);
    snprintf(path,sizeof path,"%sI%05d/patch.txt",personal.root,id);
    FILE *f=fopen(tmp,"wb");
    if(!f)return 0;
    int ok=fprintf(f,"Personal1 %llu\n%s\n",(unsigned long long)personal_signature(&personal.source),
                   personal.patch.name)>0;
    for(int i=0;i<4;i++){
        PersonalMap m=personal.patch.map[i];
        ok&=fprintf(f,"%d %d %d %d %d %s\n",m.target,m.lo,m.hi,m.curve,m.value,m.name)>0;
    }
    if(fclose(f) || !ok || rename(tmp,path))return 0;
    personal.id=id;personal.initial=personal.patch;
    return 1;
}

static int personal_read_at(const char *root,int id,PersonalPatch *patch,unsigned long long *signature)
{
    char path[1024];
    snprintf(path,sizeof path,"%sI%05d/patch.txt",root,id);
    FILE *f=fopen(path,"rb");
    if(!f)return 0;
    PersonalPatch p={0};
    int ok=fscanf(f,"Personal1 %20llu\n%20[A-Z0-9 -]\n",signature,p.name)==2;
    unsigned used=0;
    for(int i=0;ok && i<4;i++){
        PersonalMap *m=&p.map[i];
        ok=fscanf(f,"%2d %4d %4d %2d %4d %12[A-Z0-9 -]\n",&m->target,&m->lo,&m->hi,
                  &m->curve,&m->value,m->name)==6 && (unsigned)m->target<PI_TARGETS &&
            (unsigned)m->lo<=100 && (unsigned)m->hi<=100 && (unsigned)m->curve<=2 &&
            (unsigned)m->value<=100 && !(used&(1u<<m->target));
        if(ok)used|=1u<<m->target;
    }
    ok=ok && feof(f);
    fclose(f);
    if(ok)*patch=p;
    return ok;
}

static int personal_read(int id,PersonalPatch *patch,unsigned long long *signature)
{return personal_read_at(personal.root,id,patch,signature);}

static int personal_load(SDL_AudioDeviceID device,AudioState *audio,int id)
{
    PersonalPatch p;unsigned long long hash;
    if(!personal_root() || !personal_read(id,&p,&hash))return 0;
    char path[1024];
    snprintf(path,sizeof path,"%sI%05d/Source.wav",personal.root,id);
    TsSample s={0};
    double peak;
    if(!evo_read(&s,path) || !evo_rms(&s,&peak) || peak>1 || personal_signature(&s)!=hash){ts_sample_free(&s);return 0;}
    personal_install(device,audio,s,p,id);
    return 1;
}

static void personal_browse(SDL_AudioDeviceID device,AudioState *audio,int step)
{
    DIR *dir=personal_root()?opendir(personal.root):NULL;
    if(!dir){personal_notice("CANNOT OPEN INSTRUMENT LIBRARY");return;}
    int best=0;
    struct dirent *entry;
    while((entry=readdir(dir))){
        int id;
        if(strlen(entry->d_name)!=6 || sscanf(entry->d_name,"I%5d",&id)!=1 || id<1)continue;
        if(step>0?(id<=personal.id || (best && id>=best)):
           (id<=best || (step<0 && personal.id && id>=personal.id)))continue;
        PersonalPatch p;unsigned long long hash;
        if(personal_read(id,&p,&hash))best=id;
    }
    closedir(dir);
    if(!best)personal_notice("NO FURTHER SAVE / SELECT A PASSAGE IN SAMPLE AND CLICK USE TILE");
    else personal_notice(personal_load(device,audio,best)?"RECALLED / HOLD Z TO PLAY":"SOURCE MISSING OR CHANGED / CURRENT SOUND KEPT");
}

static void personal_copy(SDL_AudioDeviceID device,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    TsInstrument *tile=malloc(sizeof *tile);
    if(!tile){personal_notice("OUT OF MEMORY");return;}
    ts_instrument_init(tile);
    char err[160];TsSample copy={0};
    if(personal.source.data && ts_sample_clone(&copy,&personal.source,err,sizeof err)){
        snprintf(copy.name,sizeof copy.name,"%s",personal.patch.name);
        if(ts_instrument_import_sample(tile,&copy,0,0,0,TS_LOOP_FORWARD,err,sizeof err) &&
           keep_place(device,ui,pages,bank,&tile)){
            ui->project_modified=1;
            snprintf(personal.message,sizeof personal.message,"EDIT SOURCE COPY IN SAMPLE %02d:%02d / ORIGINAL UNCHANGED",
                     ui->captured_tile_page+1,ui->captured_tile_slot+1);
        }else personal_notice("OPEN SAMPLE AND CHECK FOR A FREE TILE");
    }else personal_notice("NO SOURCE TO COPY");
    if(tile){ts_instrument_free(tile);free(tile);}
    ts_sample_free(&copy);
}

static void personal_panel(Uint32 text,Uint32 dim,Uint32 accent)
{
    char line[96];
    const char *cmd[]={"USE TILE","PREV","NEXT","SAVE NEW","RESET","BYPASS","PLAY","RELEASE","TO TILE"};
    for(int i=0;i<9;i++)perf_button(20+103*i,148,96,30,cmd[i],160+i,
        (i==5 && personal.bypass)||(i==6 && personal.key==-1),i==6 || i==3);
    snprintf(line,sizeof line,"I%05d  %s",personal.id,personal.edit==1?personal.entry:personal.patch.name);
    perf_button(20,190,300,30,personal.source.data?line:"PERSONAL INSTRUMENTS",170,personal.edit==1,0);
    if(personal.source.data){
        snprintf(line,sizeof line,"%.2f S / %u HZ / %s",personal.source.frames/(double)personal.source.sample_rate,
                 personal.source.sample_rate,personal.source.channels==1?"MONO":"STEREO");
        perf_small(343,199,line,text);
    }
    perf_small(670,199,collect_library[0]?"SET LIBRARY / LEFT + RIGHT":"LEFT / RIGHT TO RECALL",dim);
    const char *curve[]={"LINEAR","SLOW","FAST"};
    perf_small(22,237,"NAME             MAP           FROM     TO       CURVE        PLAY",dim);
    for(int i=0;i<4 && personal.source.data;i++){
        int y=258+49*i,id=180+i*8;
        PersonalMap m=personal.patch.map[i];
        perf_button(20,y,142,34,personal.edit==i+2?personal.entry:m.name,id,personal.edit==i+2,0);
        perf_button(170,y,114,34,personal_targets[m.target],id+1,0,0);
        snprintf(line,sizeof line,"%d%%",m.lo);perf_button(292,y,72,34,line,id+2,0,0);
        snprintf(line,sizeof line,"%d%%",m.hi);perf_button(372,y,72,34,line,id+3,0,0);
        perf_button(452,y,92,34,curve[m.curve],id+4,0,0);
        perf_rect(558,y,314,34,dim);
        perf_rect(558,y,314*m.value/100,34,accent);
        perf_rect(558+310*m.value/100,y,4,34,text);
        snprintf(line,sizeof line,"%3d%%",m.value);perf_small(884,y+11,line,accent);
    }
    perf_small(22,460,"CLICK A NAME TO TYPE / CLICK MAP OR CURVE TO CYCLE / DRAG RANGES AND LEVELS",dim);
    perf_small(22,486,"HOLD Z-M OR Q-U / PLAY LATCHES / RELEASE STOPS THIS VOICE / F9 ROUTING",text);
    perf_small(22,514,personal.edit?"TYPE A NAME / ENTER ACCEPTS / ESC CANCELS":personal.message,accent);
}

static void personal_drag(SDL_AudioDeviceID device,AudioState *audio,int x)
{
    int row=(personal.drag-1)/3,field=(personal.drag-1)%3;
    PersonalMap *m=&personal.patch.map[row];
    int *value=field==0?&m->lo:field==1?&m->hi:&m->value;
    int start=field==2?558:292+80*field;
    *value=SDL_clamp((x-start)*100/(field==2?310:70),0,100);
    personal_apply(device,audio);
}

static void personal_click(SDL_AudioDeviceID device,AudioState *audio,const TsInstrument *bank,int x,int y)
{
    personal.edit=0;
    if(y>=148 && y<178 && x>=20 && x<947 && (x-20)%103<96){
        int cmd=(x-20)/103;
        if(cmd==0)personal_notice(personal_capture(device,audio,bank)?"SOURCE COPIED / NAME AND SAVE YOUR INSTRUMENT":
            "SELECT 0.05 TO 15 S OF AUDIBLE AUDIO / 8 TO 96 KHZ / PEAK AT MOST 1");
        else if(cmd==1 || cmd==2)personal_browse(device,audio,cmd==1?-1:1);
        else if(!personal.source.data)personal_notice("USE TILE OR RECALL A SAVED INSTRUMENT FIRST");
        else if(cmd==3)personal_notice(personal_save()?"SAVED NEW INSTRUMENT / RESET RESTORES THESE SETTINGS":"SAVE FAILED / CHECK STORAGE");
        else if(cmd==4 || cmd==5){
            if(cmd==4){personal.patch=personal.initial;personal.bypass=0;}
            else personal.bypass=!personal.bypass;
            personal_apply(device,audio);
            personal_notice(personal.bypass?"DRY SOURCE / MAPPINGS BYPASSED":"MAPPINGS ACTIVE");
        }else if(cmd==6 || cmd==7)personal_gate(device,audio,cmd==6?-1:0);
        return;
    }
    if(!personal.source.data)return;
    if(y>=190 && y<220 && x>=20 && x<320)personal.edit=1;
    if(y>=258 && y<454 && (y-258)%49<34){
        int i=(y-258)/49;
        PersonalMap *m=&personal.patch.map[i];
        if(x>=20 && x<162)personal.edit=i+2;
        if(x>=170 && x<284){
            int next=(m->target+1)%PI_TARGETS;
            for(int j=0;j<4;j++)if(personal.patch.map[j].target==next)personal.patch.map[j].target=m->target;
            m->target=next;
        }
        if(x>=452 && x<544)m->curve=(m->curve+1)%3;
        if(x>=292 && x<364)personal.drag=1+i*3;
        if(x>=372 && x<444)personal.drag=2+i*3;
        if(x>=558 && x<872)personal.drag=3+i*3;
        if(personal.drag){SDL_CaptureMouse(SDL_TRUE);personal_drag(device,audio,x);}
        else personal_apply(device,audio);
    }
    personal.entry[0]=0;
}

static int personal_key(SDL_AudioDeviceID device,AudioState *audio,SDL_KeyboardEvent *e)
{
    SDL_Keycode k=e->keysym.sym;
    if(e->type==SDL_KEYUP){
        if(personal.key>0 && personal.key==note_for_key(k)+1)personal_gate(device,audio,0);
        return 0;
    }
    if(e->keysym.mod&(KMOD_CTRL|KMOD_ALT|KMOD_GUI))return 0;
    if(personal.edit && !(e->keysym.mod&KMOD_SHIFT && k==SDLK_BACKSPACE)){
        int length=(int)strlen(personal.entry),cap=personal.edit==1?20:12;
        if(k==SDLK_ESCAPE)personal.edit=0;
        else if(k==SDLK_RETURN){
            if(length)strcpy(personal.edit==1?personal.patch.name:personal.patch.map[personal.edit-2].name,personal.entry);
            personal.edit=0;
        }else if(k==SDLK_BACKSPACE && length)personal.entry[length-1]=0;
        else if(length<cap && ((k>='a' && k<='z') || (k>='0' && k<='9') || k=='-' || (k==' ' && length))){
            personal.entry[length]=(char)(k>='a'?k-'a'+'A':k);personal.entry[length+1]=0;
        }
        return 1;
    }
    if(k==SDLK_LEFT || k==SDLK_RIGHT){
        if(!e->repeat)personal_browse(device,audio,k==SDLK_LEFT?-1:1);
        return 1;
    }
    if(k==SDLK_BACKSPACE){personal_gate(device,audio,0);return 0;}
    int note=note_for_key(k);
    if(note<0 || note>=24)return 0;
    if(!e->repeat && personal.source.data)personal_gate(device,audio,note+1);
    return 1;
}

static void personal_leave(SDL_AudioDeviceID device,AudioState *audio)
{
    if(personal.key)personal_gate(device,audio,0);
    personal.edit=personal.drag=0;
}

static int personal_audit(SDL_AudioDeviceID device,AudioState *audio)
{
    static TsInstrument test;
    if(!evo_audit(device,audio))return 0;
    evo.open=0;
    if(!evo_load(&test.current,evo.current.id*10+3))return 0;
    int copied=personal_capture(device,audio,&test);
    ts_sample_free(&test.current);
    if(!copied)return 0;
    strcpy(personal.patch.name,"THREE BELLS");
    personal.patch.map[2].value=65;
    if(!personal_save() || !personal_load(device,audio,personal.id))return 0;
    personal.open=1;personal_gate(device,audio,-1);
    return 1;
}
