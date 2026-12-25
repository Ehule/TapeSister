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
    char path[sizeof s->path+16],error[120];
    if(!s->count || !s->duration)return 0;
    unsigned char header[16]="CWSCORE\2";
    TsCwPatch initial;ts_cw_patch_default(&initial);initial.bank=s->bank;
    cw_put(header+8,s->count,4);cw_put(header+12,s->duration,4);
    if(s->wav[0]){
        if(SDL_strlcpy(path,s->wav,sizeof path)>=sizeof path-12 || !strrchr(path,'.')){
            cw_note("WAV NAME TOO LONG / SCORE IN MEMORY");return 0;
        }
    }else if(!ts_capture_archive_unique_path(capture_archive_directory(),"COUNTERWEIGHT-SCORE",
        path,sizeof s->path-12,error,sizeof error)){cw_note(error);return 0;}
    char *suffix=strrchr(path,'.');
    FILE *f=NULL;
    for(int n=0;n<100 && !f;n++){
        if(n)snprintf(suffix,sizeof path-(size_t)(suffix-path),"-%02d.cwscore",n);
        else strcpy(suffix,".cwscore");
        if(strlen(path)>=sizeof s->path)break;
        f=fopen(path,"wbx");
        if(!f && errno!=EEXIST)break;
    }
    int ok=0;
    if(f){
        ok=fwrite(header,1,sizeof header,f)==sizeof header &&
            ts_cw_patch_write(f,"Bank",&initial) &&
            fwrite(s->cue,CW_CUE_SIZE,s->count,f)==s->count;
        if(fclose(f))ok=0;
        if(!ok)remove(path);
    }
    if(ok){
        s->unsaved=0;
        SDL_strlcpy(s->path,path,sizeof s->path);
        cw_note(s->wav[0]?"WAV + SCORE IN CAPTURES / F2 TO REPLAY":"SCORE SAVED IN CAPTURES / F2 TO REPLAY");
    }else cw_note("SAVE FAILED / SCORE IN MEMORY / F2 TO RETRY");
    return ok;
}
/* A null destination validates a collected file without changing the live board. */
static int cw_score_stream(FILE *f,const char *path,CwScore *s,TsCwPatch *setup)
{
    unsigned char header[16];
    CwCue *cue=NULL;
    int ok=0;
    if(f && fread(header,1,16,f)==16 && !memcmp(header,"CWSCORE",7) &&
       (header[7]==1 || header[7]==2)){
        int legacy=header[7]==1;
        TsCwPatch initial={0};
        char line[1024];
        if(!legacy){
            if(!fgets(line,sizeof line,f) || strncmp(line,"Bank=",5) || !strchr(line,'\n'))goto invalid;
            line[strcspn(line,"\n")]=0;
            if(!ts_cw_patch_read(&initial,line+5))goto invalid;
        }
        long offset=ftell(f),stride=legacy?CW_V1_SIZE:CW_CUE_SIZE;
        unsigned count=(unsigned)cw_get(header+8,4),duration=(unsigned)cw_get(header+12,4);
        if(offset>=16 && count && count<=CW_SCORE_MAX && duration && !fseek(f,0,SEEK_END) &&
           ftell(f)==offset+stride*(long)count && !fseek(f,offset,SEEK_SET)){
            cue=calloc(count,sizeof *cue);
            ok=cue!=NULL;
            unsigned last=0;
            for(unsigned i=0;ok && i<count;i++){
                if(fread(cue+i,1,stride,f)!=(size_t)stride || cue[i].bytes[255]!=(legacy?0:1)){ok=0;break;}
                unsigned ms=cw_cue_time(cue+i);
                ok=(!ms || i) && ms>=last && ms<=duration && cw_unpack(cue+i,NULL,NULL);
                last=ms;
            }
            if(ok && setup)*setup=initial;
            if(ok && s){
                free(s->cue);s->cue=cue;s->capacity=s->count=count;
                s->has_bank=!legacy;s->bank=initial.bank;s->fork=0;s->wav[0]=0;
                s->duration=duration;s->position=s->cursor=0;
                SDL_strlcpy(s->path,path,sizeof s->path);
                cue=NULL;
            }
        }
    }
invalid:
    free(cue);
    return ok;
}
static int cw_score_read(const char *path,CwScore *s)
{
    FILE *f=fopen(path,"rb");
    int ok=cw_score_stream(f,path,s,NULL);
    if(f)fclose(f);
    return ok;
}
static int cw_score_load(const char *path)
{
    CwScore *s=&cw.score;
    if(s->recording || s->home || s->unsaved){
        cw_note("FINISH OR SAVE THIS SCORE FIRST");return 0;
    }
    int ok=cw_score_read(path,s);
    if(ok){cw.panel=3;cw.help=0;}
    cw_note(ok?"SCORE LOADED / REPLAY WITH CURRENT SOUNDS":"INVALID OR INCOMPLETE COUNTERWEIGHT SCORE");
    return ok;
}
static void cw_score_append(uint64_t frames,unsigned cleared,const TsCwAction *hit)
{
    CwScore *s=&cw.score;
    unsigned time=s->count?cw_elapsed(s,frames):0;
    CwCue next;
    cw_pack(&next,time,&cw.game,cleared,hit);
    /* Elapsed time alone is a rest. Snapshot the countdown at actual changes. */
    if(!hit && s->count){
        const unsigned char *prev=s->cue[s->count-1].bytes;
        if(!memcmp(next.bytes+4,prev+4,272-4) &&
           !memcmp(next.bytes+276,prev+276,CW_CUE_SIZE-276))return;
    }
    if(s->count==s->capacity){
        unsigned cap=s->capacity>=CW_SCORE_MAX?0:SDL_min(CW_SCORE_MAX,SDL_max(512u,2*s->capacity));
        CwCue *more=cap?realloc(s->cue,cap*sizeof *more):NULL;
        if(!more){
            s->recording=0;s->duration=SDL_max(time,1u);s->unsaved=s->count>0;if(!s->count)s->has_bank=0;
            cw_note("SCORE MEMORY FULL / F2 TO SAVE THE RECORDED PART");return;
        }
        s->cue=more;s->capacity=cap;
    }
    s->cue[s->count++]=next;
}
static void cw_score_end(uint64_t frames)
{
    CwScore *s=&cw.score;
    if(s->recording){
        s->recording=0;
        s->duration=cw_elapsed(s,frames);
        if(!s->duration){s->count=0;s->has_bank=0;cw_note("NO AUDIO RECEIVED / CHECK PLAY AND FX BYPASS");return;}
        s->unsaved=1;cw_score_save();
    }
}
static void cw_score_finish(SDL_AudioDeviceID device)
{
    CwScore *s=&cw.score;
    cw_score_end(cw_frame_count(device));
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
        int stage=cw.game.stage,campaign=cw.game.campaign;
        TsCwAction hit;
        if(!cw_unpack(cue,&cw.game,&hit)){
            cw_stop(device,a);cw_note("CANNOT REPLAY THIS SCORE");return;
        }
        if(s->cursor && (cw.game.stage!=stage || cw.game.campaign!=campaign)){
            cw_crossfade(device);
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
/* Pick an action, not a spring update. Move zero is the opening pose. */
static void cw_score_seek(CwScore *s,int forward)
{
    unsigned i=s->fork;
    while(forward?i+1<s->count:i>0){
        if(forward)i++;else i--;
        if(!i || s->cue[i].bytes[75]){s->fork=i;break;}
    }
    cw.dirty=1;
}
static int cw_score_pose(TsCwBoard *b,const CwCue *cue)
{
    const unsigned char *p=cue->bytes;
    TsCwAction hit;
    if(!cw_unpack(cue,b,&hit))return 0;
    b->history=b->steps=b->rest=b->walking=b->turn=b->trim_ms=b->under_load=0;
    memset(b->visits,0,sizeof b->visits);memset(b->loading,0,sizeof b->loading);
    b->speed[0]=b->speed[1]=0;b->forecast.material=-1;
    b->reserved=b->opening_reserved=0;
    b->seed=(unsigned)cw_get(p+264,4);b->arrivals=(unsigned)cw_get(p+268,4);
    b->clock_ms=(unsigned)cw_get(p+272,4);b->stage_start=(unsigned)cw_get(p+276,4);
    b->drop=p[292];b->clock_mode=p[293];b->push_only=p[294];
    b->initial_count=SDL_min(p[295],b->board.count);
    b->warehouse=p[297]?-1:0;b->custom=b->board;b->shape=p[298];
    if(b->board.form && (b->board.count!=5 || b->board.hatch<0))return 0;
    if(b->board.goals || b->board.form){
        for(int i=1;i<b->board.count;i++)if(b->board.piece[i].material>=CW_PLAYER)return 0;
    }
    return 1;
}
static void cw_score_action(int action,SDL_AudioDeviceID device,AudioState *a)
{
    CwScore *s=&cw.score;
    if(action==CW_SCORE_LOOP){s->loop^=1;return;}
    if(action==CW_SCORE_SAVE){
        if(s->paired)cw_finish_recording(device,a);
        if(s->unsaved)cw_score_save();
        else cw_note(s->count?"SCORE ALREADY SAVED":"RECORD A PERFORMANCE FIRST");
        return;
    }
    if(action==CW_SCORE_BANK){
        if(s->has_bank && !s->recording)cw_bank_request(device,s->bank,~0u,cw_library,1);
        return;
    }
    if(s->home){
        if(action==CW_SCORE_REPLAY)cw_stop(device,a);
        return;
    }
    if(s->recording){
        if(action==CW_SCORE_RECORD){
            if(s->paired)cw_finish_recording(device,a);
            else cw_score_finish(device);
        }
        return;
    }
    if(action==CW_SCORE_PREV || action==CW_SCORE_NEXT){
        if(s->count)cw_score_seek(s,action==CW_SCORE_NEXT);
        return;
    }
    if(action==CW_SCORE_RECORD || action==CW_SCORE_PAIR || action==CW_SCORE_BRANCH){
        if(s->unsaved){cw_note("SAVE THE PREVIOUS SCORE BEFORE RECORDING");return;}
        if(s->paired || cw.job){cw_note("FINISH WAV OR BANK FIRST");return;}
        int branch=action==CW_SCORE_BRANCH;
        TsCwBoard pose=cw.game;
        if(branch && (!s->count || !s->has_bank || cw.flight || cw.fall ||
                      !cw_score_pose(&pose,s->cue+s->fork))){
            cw_note("BRANCH NEEDS A NEW FORMAT SCORE AND A LANDED BOARD");return;
        }
        if(action!=CW_SCORE_RECORD){
            if(cw.writer || cw.reader){cw_note("FINISH CURRENT WAV FIRST");return;}
            s->paired=1;
            cw_record_from(device,a,branch?&pose:NULL);
            if(!cw.writer){s->paired=0;return;}
            SDL_strlcpy(s->wav,cw.capture.path,sizeof s->wav);
        }else{
            if(!cw_play(device,a))return;
            s->origin=cw_frame_count(device);s->wav[0]=0;
        }
        s->bank=cw.recipe;s->has_bank=1;s->fork=0;
        s->rate=cw.sound.program.rate;
        s->position=s->count=s->duration=s->cursor=0;s->path[0]=0;
        s->recording=1;cw.panel=0;
        cw_score_append(s->origin,cw.sound.program.cleared,NULL);
        if(s->recording)cw_note(s->paired?"WAV + SCORE / P AUTOPILOT / F2 TO FINISH":"RECORDING MOVES / F2 TO FINISH");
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
