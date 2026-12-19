#include <errno.h>

/* Score I/O and scheduling run on the UI thread. The board's own rendered
   frames supply the clock, even with the window hidden or FX bypassed. */
static uint64_t cw_frame_count(SDL_AudioDeviceID device)
{
    if(device)SDL_LockAudioDevice(device);
    uint64_t frames=cw.sound.frames;
    if(device)SDL_UnlockAudioDevice(device);
    return frames;
}
static unsigned cw_elapsed(const CwScore *s,uint64_t frames)
{
    uint64_t ms=frames>s->origin?(frames-s->origin)*1000/s->rate:0;
    return ms>UINT32_MAX?UINT32_MAX:(unsigned)ms;
}
static int cw_score_save(void)
{
    CwScore *s=&cw.score;
    char path[sizeof s->path],error[120];
    if(!s->count || !s->duration)return 0;
    unsigned char header[16]="CWSCORE\1";
    cw_put(header+8,s->count,4);cw_put(header+12,s->duration,4);
    if(!ts_capture_archive_unique_path(capture_archive_directory(),"COUNTERWEIGHT-SCORE",
        path,sizeof path-12,error,sizeof error)){cw_note(error);return 0;}
    char *suffix=strrchr(path,'.');
    FILE *f=NULL;
    for(int n=0;n<100 && !f;n++){
        if(n)snprintf(suffix,16,"-%02d.cwscore",n);
        else strcpy(suffix,".cwscore");
        f=fopen(path,"wbx");
        if(!f && errno!=EEXIST)break;
    }
    int ok=0;
    if(f){
        ok=fwrite(header,1,sizeof header,f)==sizeof header &&
            fwrite(s->cue,CW_CUE_SIZE,s->count,f)==s->count;
        if(fclose(f))ok=0;
        if(!ok)remove(path);
    }
    if(ok){
        s->unsaved=0;
        SDL_strlcpy(s->path,path,sizeof s->path);
        cw_note("SCORE SAVED IN CAPTURES / F2 TO REPLAY");
    }else cw_note("SAVE FAILED / SCORE IN MEMORY / F2 TO RETRY");
    return ok;
}
static int cw_score_load(const char *path)
{
    CwScore *s=&cw.score;
    if(s->recording || s->home || s->unsaved){
        cw_note("FINISH OR SAVE THIS SCORE FIRST");return 0;
    }
    FILE *f=fopen(path,"rb");
    unsigned char header[16];
    CwCue *cue=NULL;
    int ok=0;
    if(f && fread(header,1,16,f)==16 && !memcmp(header,"CWSCORE\1",8)){
        unsigned count=(unsigned)cw_get(header+8,4),duration=(unsigned)cw_get(header+12,4);
        if(count && count<=CW_SCORE_MAX && duration && !fseek(f,0,SEEK_END) &&
           ftell(f)==16L+CW_CUE_SIZE*(long)count && !fseek(f,16,SEEK_SET)){
            cue=malloc(count*sizeof *cue);
            ok=cue && fread(cue,CW_CUE_SIZE,count,f)==count;
            unsigned last=0;
            for(unsigned i=0;ok && i<count;i++){
                unsigned ms=cw_cue_time(cue+i);
                ok=(!ms || i) && ms>=last && ms<=duration && cw_unpack(cue+i,NULL,NULL);
                last=ms;
            }
            if(ok){
                free(s->cue);s->cue=cue;s->capacity=s->count=count;
                s->duration=duration;s->position=s->cursor=0;
                SDL_strlcpy(s->path,path,sizeof s->path);
                cw.panel=3;cw.help=0;
            }
        }
    }
    if(f)fclose(f);
    if(!ok)free(cue);
    cw_note(ok?"SCORE LOADED / REPLAY WITH CURRENT SOUNDS":"INVALID OR INCOMPLETE COUNTERWEIGHT SCORE");
    return ok;
}
static void cw_score_append(uint64_t frames,unsigned cleared,const TsCwAction *hit)
{
    CwScore *s=&cw.score;
    unsigned time=s->count?cw_elapsed(s,frames):0;
    CwCue next;
    cw_pack(&next,time,&cw.game,cleared,hit);
    if(!hit && s->count && !memcmp(next.bytes+4,s->cue[s->count-1].bytes+4,CW_CUE_SIZE-4))return;
    if(s->count==s->capacity){
        unsigned cap=s->capacity?2*s->capacity:512;
        CwCue *more=cap<=CW_SCORE_MAX?realloc(s->cue,cap*sizeof *more):NULL;
        if(!more){
            s->recording=0;s->duration=SDL_max(time,1u);s->unsaved=s->count>0;
            cw_note("SCORE MEMORY FULL / F2 TO SAVE THE RECORDED PART");return;
        }
        s->cue=more;s->capacity=cap;
    }
    s->cue[s->count++]=next;
}
static void cw_score_finish(SDL_AudioDeviceID device)
{
    CwScore *s=&cw.score;
    if(s->recording){
        s->recording=0;
        s->duration=cw_elapsed(s,cw_frame_count(device));
        if(!s->duration){s->count=0;cw_note("NO AUDIO RECEIVED / CHECK PLAY AND FX BYPASS");return;}
        s->unsaved=1;cw_score_save();
    }
    if(s->home){
        /* Keep the sound edits. The puzzle, undo history and outstanding
           route belong to the player and were never advanced by playback. */
        TsCwBoard *h=s->home,*b=&cw.game;
        h->root=b->root;h->scale=b->scale;h->tone=b->tone;h->level=b->level;
        h->resonance=b->resonance;h->clean=b->clean;h->quiet_robot=b->quiet_robot;
        h->octave=b->octave;h->fm_octave=b->fm_octave;h->fm_blend=b->fm_blend;
        h->bpm=b->bpm;h->fade_seconds=b->fade_seconds;h->pin_floor=b->pin_floor;
        cw.game=*h;free(h);s->home=NULL;
        cw.started=cw.clearing=0;cw.tick=cw.clock_at=SDL_GetTicks();cw.check_moves=cw.game.match;
        cw_note("SCORE ENDED / ORIGINAL BOARD RESTORED");
    }
}
static void cw_score_tick(SDL_AudioDeviceID device,AudioState *a,Uint32 now)
{
    CwScore *s=&cw.score;
    uint64_t frames=cw_frame_count(device);
    unsigned time=cw_elapsed(s,frames);
    s->position=SDL_min(time,s->duration);
    /* Bound catch-up after a delayed UI frame. Always keep event order. */
    for(unsigned n=0;n<64 && s->cursor<s->count;n++){
        const CwCue *cue=s->cue+s->cursor;
        if(cw_cue_time(cue)>time)return;
        int stage=cw.game.stage;
        TsCwAction hit;
        if(!cw_unpack(cue,&cw.game,&hit)){
            cw_stop(device,a);cw_note("CANNOT REPLAY THIS SCORE");return;
        }
        if(s->cursor && cw.game.stage!=stage){
            SDL_LockAudioDevice(device);
            ts_cw_transition(&cw.sound,&cw.release,cw.game.fade_seconds);
            SDL_UnlockAudioDevice(device);
            cw_links_room(device);
        }
        if(hit.body>=0){
            cw.action=hit;cw.started=(hit.dx || hit.dy)?now:0;
            if(hit.cleared){cw.clearing=hit.cleared;cw.clear_time=now;}
        }
        cw_publish(device,a,hit.body<0?NULL:&hit);
        s->cursor++;
    }
    if(time<s->duration || s->cursor<s->count)return;
    if(!s->loop){cw_stop(device,a);return;}
    s->cursor=s->position=0;cw.started=cw.clearing=0;
    /* Anchor to the score, so the UI refresh period can't lengthen a loop. */
    uint64_t period=SDL_max(UINT64_C(1),((uint64_t)s->duration*s->rate+500)/1000);
    s->origin+=SDL_max(UINT64_C(1),(frames-s->origin)/period)*period;
    /* The first cue is always at zero. */
    TsCwAction first;
    cw_unpack(s->cue,&cw.game,&first);s->cursor=1;
    cw_links_room(device);
    cw_publish(device,a,first.body<0?NULL:&first);
}
static void cw_score_action(int action,SDL_AudioDeviceID device,AudioState *a)
{
    CwScore *s=&cw.score;
    if(action==CW_SCORE_LOOP){s->loop^=1;return;}
    if(action==CW_SCORE_SAVE){
        if(s->unsaved)cw_score_save();
        else cw_note(s->count?"SCORE ALREADY SAVED":"RECORD A PERFORMANCE FIRST");
        return;
    }
    if(s->home){
        if(action==CW_SCORE_REPLAY)cw_stop(device,a);
        return;
    }
    if(s->recording){
        if(action==CW_SCORE_RECORD)cw_score_finish(device);
        return;
    }
    if(action==CW_SCORE_RECORD){
        if(s->unsaved){cw_note("SAVE THE PREVIOUS SCORE BEFORE RECORDING");return;}
        if(!cw_play(device,a))return;
        s->rate=cw.sound.program.rate;s->origin=cw_frame_count(device);
        s->position=s->count=s->duration=s->cursor=0;s->path[0]=0;
        s->recording=1;cw.panel=0;
        cw_score_append(s->origin,cw.sound.program.cleared,NULL);
        if(s->recording)cw_note("RECORDING MOVES / F2 TO FINISH");
        return;
    }
    if(!s->count || !s->duration){cw_note("RECORD MOVES OR DROP A .CWSCORE FILE");return;}
    if(cw.flight || cw.fall){cw_note("WAIT FOR LANDING BEFORE REPLAY");return;}
    s->home=malloc(sizeof *s->home);
    if(!s->home){cw_note("OUT OF MEMORY");return;}
    *s->home=cw.game;
    TsCwAction first;
    if(!cw_unpack(s->cue,&cw.game,&first) || !cw_play(device,a)){
        cw.game=*s->home;free(s->home);s->home=NULL;return;
    }
    cw.pilot=cw.held_x=cw.held_y=cw.rescue_at=cw.check_moves=0;
    cw.started=cw.over=cw.clearing=cw.panel=cw.drag=0;
    cw.game.speed[0]=cw.game.speed[1]=0;
    s->cursor=s->position=0;s->rate=cw.sound.program.rate;s->origin=cw_frame_count(device);
    cw_score_tick(device,a,SDL_GetTicks());
    cw_note("REPLAY / U MATERIALS / STOP TO RETURN TO YOUR BOARD");
}
