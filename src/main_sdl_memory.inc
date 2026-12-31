/* Shared Memory controls are common to the panel and the opt-in local
   SampleSister session. No input from a set file can enable the session. */
static int memory_hold_phrase(TsMosaic *m,TsMosaicEvent *a,TsMosaicEvent *b)
{
    if(!ts_memory_pair(a,b) || m->section_transport || m->repeat ||
       m->marker_loop || a->id==m->memory_skip)return 0;
    double begin=b->start+b->fade_in/3, end=begin+a->memory_out.loop_ms*.001;
    if(m->time>=begin || m->memory_hold)return 0;
    dj_auto(m);
    m->memory_hold=a->id;m->memory_begin=begin;m->memory_end=end;m->memory_release=0;m->memory_elapsed=0;
    return 1;
}
static void memory_release_phrase(TsMosaic *m)
{
    if(m->time<m->memory_begin)m->memory_hold=0;
    else m->memory_release=1;
}

typedef struct {
    char dir[1024];
    uint64_t epoch;
    Uint32 next;
    unsigned serial;
    int accepted;
} DjLiveSession;
static DjLiveSession dj_session;

/* All filesystem activity runs on the UI thread. A sender atomically posts
   a single typed command, then waits for its matching serial in state.txt. */
static int dj_live_poll(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui)
{
    DjLiveSession *s=&dj_session;
    if(!*s->dir || (Sint32)(SDL_GetTicks()-s->next)<0)return 0;
    s->next=SDL_GetTicks()+100;
    TsMosaic *m=ui->mosaic;
    if(!m || m->epoch!=s->epoch){*s->dir=0;return 0;}
    char path[1100],tmp[1100],line[128],op[20]={0},junk;
    snprintf(path,sizeof(path),"%s/command.txt",s->dir);
    FILE *file=fopen(path,"rb");
    unsigned serial=0;int pair=0,value=0,command=0;
    if(file){
        command=fgets(line,sizeof(line),file) && fgetc(file)==EOF &&
            sscanf(line,"%u %d %19s %d %c",&serial,&pair,op,&value,&junk)==4 &&
            serial>s->serial && pair>=0 && pair<=DJ_MAX_SONGS;
        fclose(file);remove(path);
    }
    if(device)SDL_LockAudioDevice(device);
    TsDjList list;ts_dj_list(&list,m,pair?pair-1:-1,m->time);
    int i=list.index;
    TsMosaicEvent *a=list.count?list.song[i]:NULL,*b=i+1<list.count?list.song[i+1]:NULL;
    int bridge=ts_memory_pair(a,b);
    int allowed=ui->mosaic_open && !ui->tracker_open && !ui_dialog_open(ui) &&
        !ui->router_open && !ui->dj_drag && !ui->mosaic_recording && !ui->mosaic_live_recording &&
        !ui->master_eq_open && !ui->mosaic_live_open && !m->section_transport &&
        !(audio->gallery && audio->gallery->player.running);
    int start=0;
    if(command){
        s->serial=serial;s->accepted=0;
        if(allowed && a && pair<=list.count){
            s->accepted=1;
            if(!strcmp(op,"play"))start=!m->playing;
            else if(!strcmp(op,"pause"))start=!!m->playing;
            else if(!strcmp(op,"cue") && b)dj_seek(ui,fmax(a->start,b->start-5));
            else if(!strcmp(op,"next") && b)dj_seek(ui,b->start);
            else if(!strcmp(op,"auto")){dj_auto(m);memory_release_phrase(m);}
            else if(!strcmp(op,"hold"))s->accepted=memory_hold_phrase(m,a,b);
            else if(!strcmp(op,"release") && a->id==m->memory_hold)memory_release_phrase(m);
            else if(bridge && !strcmp(op,"arm") && m->time<=b->start)m->memory_skip=0;
            else if(bridge && !strcmp(op,"plain") && m->time<=b->start){
                m->memory_skip=a->id;m->memory_hold=0;dj_auto(m);
            }else if(!strcmp(op,"mix") && b && value>=0 && value<=100 &&
                b->start<a->start+a->duration && b->start+b->duration>=a->start+a->duration){
                m->dj_left=a->id;m->dj_right=b->id;m->dj_begin=b->start;
                m->dj_end=a->start+a->duration;m->dj_fader=value*.01f;
            }else if(!strcmp(op,"mute-a") || !strcmp(op,"mute-b") ||
                     !strcmp(op,"open-a") || !strcmp(op,"open-b")){
                TsMosaicEvent *e=op[5]=='a'?a:b;
                if(!e || value<1 || value>e->source->pattern->score.channel_count)s->accepted=0;
                else {
                    uint32_t bit=UINT32_C(1)<<(value-1);
                    ts_mosaic_checkpoint(m);
                    if(op[0]=='m')e->dj_mute|=bit;else e->dj_mute&=~bit;
                    ui->project_modified=1;
                }
            }else s->accepted=0;
        }
    }
    if(device)SDL_UnlockAudioDevice(device);
    if(start)mosaic_transport(device,audio,ui,0);
    if(device)SDL_LockAudioDevice(device);
    if(command && start)s->accepted=!!m->playing==!strcmp(op,"play");
    ts_dj_list(&list,m,-1,m->time);i=list.index;
    a=list.count?list.song[i]:NULL;b=i+1<list.count?list.song[i+1]:NULL;
    double at=m->time,begin=b?b->start:0,end=a?a->start+a->duration:0;
    int playing=m->playing,hold=m->memory_hold!=0,active=ts_memory_pair(a,b) && a->id!=m->memory_skip;
    if(device)SDL_UnlockAudioDevice(device);
    snprintf(path,sizeof(path),"%s/state.txt",s->dir);
    snprintf(tmp,sizeof(tmp),"%s/state.tmp",s->dir);
    file=fopen(tmp,"wb");
    if(file){
        fprintf(file,"%u %d %d %d %d %d %d %.0f %.0f %.0f\n",s->serial,s->accepted,playing,
            i+1,list.count,active,hold,at*1000,begin*1000,end*1000);
        if(!fclose(file)){
#ifdef _WIN32
            remove(path);
#endif
            rename(tmp,path);
        }
    }
    return command;
}
