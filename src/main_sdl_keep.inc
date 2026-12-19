#include "ts_pcm_cache.h"

/* Controller owns live and at most one detached writer. Only the immutable
   request (including its ring) crosses to the worker. */
typedef struct {
    OutHistory *ring;
    uint64_t end;
    size_t frames;
    int seconds;
    char directory[1200],path[1200],error[160];
    TsInstrument *tile;
    atomic_int done;
} KeepJob;

static struct {
    OutHistory *live;
    KeepJob job;
    SDL_Thread *thread;
    int duration;
    Uint32 until;
    char result[1280];
} keep_out;
static const int keep_lengths[]={30,60,300};

static void keep_notice(TsUiState *ui,const char *message)
{
    snprintf(ui->status,sizeof ui->status,"%.*s",(int)sizeof(ui->status)-1,message);
    snprintf(keep_out.result,sizeof keep_out.result,"%s",message);
    keep_out.until=SDL_GetTicks()+10000;
    ui->project_check_ms=0;
}

static int SDLCALL keep_write(void *arg)
{
    KeepJob *j=arg;
    TsSample s={0};
    s.frames=j->frames;s.channels=2;s.sample_rate=j->ring->rate;
    snprintf(s.name,sizeof s.name,"KEEP OUT");
    size_t bytes=s.frames*2*sizeof(float);
    s.data=malloc(bytes);
    if(!s.data){snprintf(j->error,sizeof j->error,"OUT OF MEMORY");goto done;}
    if(!history_copy(j->ring,j->end,j->frames,s.data)){
        snprintf(j->error,sizeof j->error,"HISTORY OVERRUN / NO WAV SAVED");
        goto done;
    }
    if(!ts_capture_archive_write_channels(j->directory,TS_CAPTURE_ARCHIVE_KEEP,
        s.data,s.frames,s.sample_rate,2,j->path,sizeof j->path,j->error,sizeof j->error))goto done;

    /* Share large imports through the existing copy-on-write PCM cache.
       No editor view is ever backed by the archive itself. */
    if(bytes>=16u*1024*1024){
        FILE *tmp=ts_pcm_temp();
        float *view=tmp && fwrite(s.data,1,bytes,tmp)==bytes?ts_pcm_map(tmp,bytes):NULL;
        if(tmp)fclose(tmp);
        if(!view)goto done;
        free(s.data);s.data=view;
    }
    j->tile=malloc(sizeof(*j->tile));
    if(j->tile){
        ts_instrument_init(j->tile);
        if(!ts_instrument_import_sample(j->tile,&s,0,0,0,TS_LOOP_FORWARD,j->error,sizeof j->error)){
            ts_instrument_free(j->tile);free(j->tile);j->tile=NULL;
        }
    }
done:
    ts_sample_free(&s);
    atomic_store_explicit(&j->done,1,memory_order_release);
    return 0;
}

static void keep_detach(SDL_AudioDeviceID device,AudioState *audio)
{
    if(device)SDL_LockAudioDevice(device);
    audio->history=NULL;
    if(device)SDL_UnlockAudioDevice(device);
    if(!keep_out.thread || keep_out.job.ring!=keep_out.live)free(keep_out.live);
    keep_out.live=NULL;
}

static void keep_action(int command,SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui)
{
    OutHistory *h=audio->history;
    if(keep_out.live!=h || (h && h->rate!=audio->output_rate)){
        keep_detach(device,audio);h=NULL;
    }
    if(command==0){
        if(h){
            keep_detach(device,audio);
            keep_notice(ui,"HISTORY OFF / MEMORY CLEARED");
        }else{
            h=history_create(audio->output_rate);
            if(!h){keep_notice(ui,"HISTORY UNAVAILABLE / CHECK DEVICE RATE AND MEMORY");return;}
            keep_out.live=h;
            if(device)SDL_LockAudioDevice(device);
            audio->history=h;
            if(device)SDL_UnlockAudioDevice(device);
            keep_notice(ui,"HISTORY ON / CTRL SHIFT K TO KEEP OUT");
        }
        return;
    }
    if(command==1){
        keep_out.duration=(keep_out.duration+1)%3;
        keep_notice(ui,"KEEP LENGTH CHANGED");
        return;
    }
    if(keep_out.thread){keep_notice(ui,"KEEP BUSY / PRESS AGAIN AFTER SAVE");return;}
    if(!h){keep_notice(ui,"ENABLE HISTORY IN F11 OR CTRL SHIFT H");return;}
    uint64_t end=history_end(h);
    if(!end){keep_notice(ui,"NO OUT FRAMES YET");return;}
    KeepJob *j=&keep_out.job;
    memset(j,0,sizeof *j);atomic_init(&j->done,0);
    j->ring=h;j->end=end;j->seconds=keep_lengths[keep_out.duration];
    j->frames=history_count(h,end,j->seconds);
    const char *dir=capture_archive_directory();
    if(strlen(dir)>=sizeof j->directory){keep_notice(ui,"CAPTURE DIRECTORY TOO LONG");return;}
    strcpy(j->directory,dir);
    keep_out.thread=SDL_CreateThread(keep_write,"KEEP OUT",j);
    keep_notice(ui,keep_out.thread?"SAVING KEEP / PLAYBACK CONTINUES":"KEEP WRITER FAILED TO START");
}

static int keep_shortcut(const SDL_Event *e,SDL_AudioDeviceID device,AudioState *a,TsUiState *ui)
{
    /* Do not let the release of a consumed shortcut reach the note keyboard. */
    static unsigned consumed;
    if(e->type!=SDL_KEYDOWN && e->type!=SDL_KEYUP)return 0;
    SDL_Keycode key=e->key.keysym.sym;
    unsigned mask=key==SDLK_h?1u:key==SDLK_j?2u:key==SDLK_k?4u:0u;
    if(!mask)return 0;
    if(e->type==SDL_KEYUP){
        int owned=(consumed&mask)!=0;
        consumed&=~mask;
        return owned;
    }
    if(e->key.repeat)return (consumed&mask)!=0;
    consumed&=~mask;
    SDL_Keymod mod=e->key.keysym.mod;
    if(!(mod&KMOD_CTRL) || !(mod&KMOD_SHIFT) || (mod&(KMOD_ALT|KMOD_GUI)))return 0;
    consumed|=mask;
    keep_action(key==SDLK_h?0:key==SDLK_j?1:2,device,a,ui);
    return 1;
}

static int keep_place(SDL_AudioDeviceID device,TsUiState *ui,TsSamplePages *pages,
                      TsInstrument *bank,TsInstrument **tile)
{
    if(!pages || !pages->active_live || ui->external_record_bank || ui->mosaic_editing ||
       ui->quick_capture_active || !*tile)return 0;
    int page,slot,fresh;
    char error[160];
    TsBankSlot *dest=mosaic_bank_destination(pages,bank,&page,&slot,&fresh,error,sizeof error);
    if(!dest)return 0;
    TsInstrument *made=*tile;
    if(device)SDL_LockAudioDevice(device);
    if(fresh){
        *tile=pages->pages[page];pages->pages[page]=made;
    }else{
        *dest=made->bank[made->selected_slot];
        memset(&made->bank[made->selected_slot],0,sizeof *dest);
    }
    if(device)SDL_UnlockAudioDevice(device);
    ui->sample_page_count=(int)ts_sample_pages_count(pages);
    ui->captured_tile_page=page;ui->captured_tile_slot=slot;
    ui->captured_tile_until_ms=SDL_GetTicks()+8000;
    return 1;
}

static void keep_finish(SDL_AudioDeviceID device,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    KeepJob *j=&keep_out.job;
    SDL_WaitThread(keep_out.thread,NULL);
    keep_out.thread=NULL;
    char line[1280];
    if(!j->path[0])snprintf(line,sizeof line,"KEEP FAILED / %s",j->error);
    else if(j->ring==keep_out.live && keep_place(device,ui,pages,bank,&j->tile))
        snprintf(line,sizeof line,"%s %.3f S / SAMPLE %02d:%02d",
            j->frames<(size_t)j->seconds*j->ring->rate?"KEPT AVAILABLE":"KEPT",
            (double)j->frames/j->ring->rate,ui->captured_tile_page+1,ui->captured_tile_slot+1);
    else snprintf(line,sizeof line,"WAV ONLY / %s",j->path);
    keep_notice(ui,line);
    ts_session_log_event("history_keep","%s path=%s",line,j->path);
    if(j->tile){ts_instrument_free(j->tile);free(j->tile);j->tile=NULL;}
    if(j->ring!=keep_out.live)free(j->ring);
    j->ring=NULL;
}

static int keep_available(const AudioState *a)
{
    OutHistory *h=a->history;
    return h?(int)(history_count(h,history_end(h),300)/h->rate):0;
}

static void keep_poll(SDL_AudioDeviceID device,AudioState *a,TsUiState *ui,
                      TsSamplePages *pages,TsInstrument *bank,int busy)
{
    if(keep_out.live!=a->history || (a->history && a->history->rate!=a->output_rate)){
        keep_detach(device,a);
        keep_notice(ui,"SESSION CHANGED / HISTORY OFF");
    }
    if(keep_out.thread && atomic_load_explicit(&keep_out.job.done,memory_order_acquire))
        keep_finish(device,ui,busy?NULL:pages,bank);
    int available=keep_available(a);
    history_title[0]=0;
    if(a->history)snprintf(history_title,sizeof history_title," / OUT %d:%02d / KEEP %d S",
        available/60,available%60,keep_lengths[keep_out.duration]);
    if(keep_out.thread || !strncmp(keep_out.result,"WAV ONLY",8) ||
       (keep_out.until && !SDL_TICKS_PASSED(SDL_GetTicks(),keep_out.until))){
        size_t used=strlen(history_title);
        snprintf(history_title+used,sizeof history_title-used," / %s",keep_out.result);
    }
}

static void keep_shutdown(AudioState *a,TsUiState *ui)
{
    keep_detach(0,a);
    if(keep_out.thread)keep_finish(0,ui,NULL,NULL);
}
