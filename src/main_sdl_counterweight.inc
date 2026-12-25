/* Modeless performance instrument. SDL, navigation, spring integration and
   storage belong to the host thread. The callback borrows only the prepared
   voice bank and optional SPSC recording sink under device exclusion. */
#include "main_sdl_counterweight_cue.inc"
enum { CW_W=1280, CW_H=720 };
enum { CW_STILL, CW_SYNC, CW_PER_PUSH, CW_SPINS };
enum { CW_DOOR_MS=460, CW_JUMP_MS=620, CW_EXIT_MS=700, CW_TURN_MS=620 };
enum { CW_CUE_NONE, CW_CUE_WALK, CW_CUE_PUSH, CW_CUE_DROP, CW_CUE_WEIGHT };
typedef struct {int kind,body,x,y;} CwHint;
typedef struct {
    int campaign,stage,floor;
    unsigned points;
    uint32_t seed;
} CwLevel;
typedef struct {
    TsCwBankRecipe recipe;
    TsCwBank bank;
    unsigned rate,make,replace;
    int restore,automatic;
    SDL_Thread *thread;
    SDL_atomic_t cancel,finished,done;
} CwBankJob;
/* Refreshed before dispatch. These are UI-only workspace references. */
static TsSamplePages *cw_pages;
static const TsInstrument *cw_library;
static TsInstrument *cw_destination;
typedef struct CwWindow {
    struct CwWindow *next_card;
    CwTrack track;
    CwScore score;
    TsCwBankRecipe recipe;
    TsCwBank materials;
    /* The fading view borrows any unchanged samples. Only retired owns
       replaced buffers, and only until the next transition or close. */
    TsCwBank fading,retired;
    int per_level,level_pending;
    CwBankJob *job;
    int material,route,balance;
    SDL_Window *window;
    SDL_Renderer *r;
    SDL_Texture *stage,*atlas,*elements,*gates,*frame,*shaft,*scene,*zoya;
    int software,cached;
    Uint32 id,tick,painted,next,until,started,retire,held_at;
    int pilot,pace,drag,dirty,help,fall,ready,held_x,held_y,mode,frame_failed;
    float peak[2],ring,excitation;
    Uint32 clear_time,rescue_at; /* Time this board asked for a reset, zero when closed. */
    int check_moves;
    unsigned clearing,card_seen;
    char tile_name[CW_PIECES][34],card_name[CW_PIECES][26];
    unsigned seconds;
    char message[75];
    TsCwBoard game;
    int actor,grid,flight,over,edge_dx,edge_dy,falling_layers;
    TsCwPiece falling;
    int falling_material[3];
    TsCwLayout landing;
    int burst_cell,blast;
    Uint32 edge_at,flight_at,clock_at;
    int hatch_cell,jump,spin;
    Uint32 hatch_at,turn_at,motion_at,lift_at;
    uint64_t lifting;
    float turn_from,turn_by;
    uint64_t spin_frame;
    CwHint hint;
    CwLevel levels[CW_CAMPAIGNS];
    char levels_path[TS_BROWSER_PATH_MAX];
    int last_campaign,practice,from_score;
    TsCwAction action;
    TsCwSynth sound,release;
    TsCwBinding bindings[2][TS_MOSAIC_EVENTS];
    int bank,binding_material,bound[CW_PLAYER],panel;
    /* Session-only links. The actual sound recipe belongs to Store Setup. */
    struct {
        uint32_t random;
        unsigned automatic,selected,pieces;
        int tab,pending;
        uint64_t epoch,revision;
    } links;
    unsigned step,fade_pct;
    TsUiState *ui;
    SDL_Thread *reader;
    SDL_atomic_t loaded;
    TsMosaicSource *take;
    uint64_t take_epoch;
    double take_at,take_x;
    Uint32 confirm;
    char take_error[75];
    TsPerformanceRecorder capture;
    SDL_Thread *writer;
} CwWindow;
static CwWindow cw;
static CwWindow *cw_cards,*cw_focus=&cw;
/* Only the UI event dispatcher selects a window. Workers receive their
   owner explicitly. The device uses CwTrack and never looks at focus. */
#define cw (*cw_focus)
static const unsigned cw_pace[]={500,1500,4000,10000};
static const char *const cw_speed[]={"0.5 S","1.5 S","4 S","10 S"};

enum { CW_DEAL_SOUNDS, CW_DEAL_PIECES, CW_DEAL_GROUPS, CW_DEALS };
#include "main_sdl_counterweight_draw.inc"

static void cw_note(const char *s)
{
    snprintf(cw.message,sizeof cw.message,"%.73s",s);
    cw.dirty=1;cw.until=SDL_GetTicks()+2800;
}

static void cw_clear_hint(void)
{
    if(!cw.hint.kind)return;
    cw.hint=(CwHint){0};cw.dirty=1;
    if(!strncmp(cw.message,"HINT / ",7) || !strncmp(cw.message,"ECHO / STEP",11))cw.until=0;
}

#include "main_sdl_counterweight_progress.inc"
#include "main_sdl_counterweight_bank.inc"

/* Retain a bounded copy of the published FM render. Jobs and the editor
   remain sole owners of their previews, even if the editor closes mid-note. */
static void cw_preview_one(SDL_AudioDeviceID device,const TsSample *preview)
{
    if(!cw.window || cw.game.tone!=CW_AUTO_TONE)return;
    TsCwTexture next={0};
    if(preview && !ts_cw_texture(&next,preview,0,preview->frames,cw.sound.program.rate)){
        cw_note("FM PREVIEW UNAVAILABLE / USING THE PLATE");
    }
    if(device)SDL_LockAudioDevice(device);
    TsCwTexture old=cw.sound.fm;
    cw.sound.fm=next;cw.sound.fm_position=0;
    cw.sound.fm_from=cw.sound.fm_value;cw.sound.fm_fade=1;
    if(device)SDL_UnlockAudioDevice(device);
    free(old.data);cw.dirty=1;
}

static void cw_score_end(uint64_t frames);
static void cw_finish_recording(SDL_AudioDeviceID device,AudioState *a)
{
    if(!cw.writer)return;
    if(device)SDL_LockAudioDevice(device);
    if(cw.track.id)cw.track.recorder=NULL;
    else a->cw_recorder=NULL;
    uint64_t end=cw.sound.frames;
    ts_performance_recorder_request_stop(&cw.capture);
    if(device)SDL_UnlockAudioDevice(device);
    SDL_WaitThread(cw.writer,NULL);cw.writer=NULL;
    int error=ts_performance_recorder_dropped(&cw.capture)>0 ||
              ts_performance_recorder_state(&cw.capture)==TS_PERFORMANCE_FILE_FAILED;
    cw.ready=ts_performance_recorder_frames(&cw.capture)>=2;
    cw_note(error?"RECORDING INTERRUPTED / CHECK WAV IN CAPTURES":
        cw.ready?"WAV IN CAPTURES / TO MOSAIC ADDS THIS TAKE":"NO AUDIO RECEIVED");
    free(cw.capture.ring);cw.capture.ring=NULL;
    if(cw.score.paired){
        cw.score.paired=0;
        cw_score_end(end);
        if(error)cw_note("WAV INTERRUPTED / CHECK CAPTURES AND SCORE");
    }
}

static void cw_score_finish(SDL_AudioDeviceID device);
static void cw_score_append(uint64_t frames,unsigned cleared,const TsCwAction *hit);

static void cw_stop(SDL_AudioDeviceID device,AudioState *a)
{
    cw_finish_recording(device,a);
    cw.pilot=0;cw.held_x=cw.held_y=cw.game.steps=0;
    if(device)SDL_LockAudioDevice(device);
    cw.sound.playing=0;cw.card_seen=cw.sound.card_seen=0;
    if(device)SDL_UnlockAudioDevice(device);
    cw_score_finish(device);
    cw.retire=(SDL_GetTicks()+120)|1u;cw.dirty=1;
}

/* Drain the 12 ms release when returning to the host. Project replacement,
   re-open and shutdown detach immediately, before any storage is retired. */
static void cw_release(SDL_AudioDeviceID device,AudioState *a)
{
    if(device)SDL_LockAudioDevice(device);
    if(cw.track.id){
        CwTrack **p=&a->cw_tracks;
        while(*p && *p!=&cw.track)p=&(*p)->next;
        if(*p)*p=cw.track.next;
        cw.track.sound=NULL;
    }else a->counterweight=NULL;
    cw.sound.gain=0;
    if(device)SDL_UnlockAudioDevice(device);
    cw.retire=0;
    if(!cw.window){
        for(int i=0;i<CW_PIECES;i++)free(cw.sound.texture[i].data);
        free(cw.sound.fm.data);
        cw_bank_discard();cw_bank_free(&cw.materials);cw_bank_free(&cw.retired);
        free(cw.score.cue);free(cw.score.home);
        ts_performance_recorder_free(&cw.capture);
        CwWindow *next=cw.next_card;
        memset(&cw,0,sizeof cw);
        cw.next_card=next;
    }
}

static void cw_close(SDL_AudioDeviceID device,AudioState *a,int immediate)
{
    if(!cw.window && !cw.retire)return;
    cw_stop(device,a);
    if(cw.window)cw_checkpoint();
    if(cw.reader){
        SDL_WaitThread(cw.reader,NULL);cw.reader=NULL;
        ts_mosaic_source_free(cw.take);cw.take=NULL;
    }
    if(cw.frame)SDL_DestroyTexture(cw.frame);
    if(cw.scene)SDL_DestroyTexture(cw.scene);
    if(cw.atlas)SDL_DestroyTexture(cw.atlas);
    if(cw.zoya)SDL_DestroyTexture(cw.zoya);
    if(cw.elements)SDL_DestroyTexture(cw.elements);
    if(cw.gates)SDL_DestroyTexture(cw.gates);
    if(cw.shaft)SDL_DestroyTexture(cw.shaft);
    if(cw.stage)SDL_DestroyTexture(cw.stage);
    if(cw.r)SDL_DestroyRenderer(cw.r);
    if(cw.window)SDL_DestroyWindow(cw.window);
    cw.window=NULL;cw.r=NULL;cw.atlas=cw.elements=cw.gates=cw.stage=cw.frame=cw.shaft=cw.scene=cw.zoya=NULL;cw.id=0;
    if(immediate || !device)cw_release(device,a);
}

static void cw_publish(SDL_AudioDeviceID device,AudioState *a,TsCwAction *action)
{
    if(cw.score.home)cw_clear_hint();
    if(!ts_cw_open(&cw.game))cw.hatch_cell=cw.hatch_at=0;
    TsCwProgram prepared;
    ts_cw_prepare(&cw.game,a->output_rate,&prepared);
    TsCwFilterPlan filter;
    if(cw.track.id && cw.route)ts_cw_filter_prepare(&cw.game,prepared.rate,&filter);
    /* Drop physics already resolved the match. Keep these voices live
       through the animation so the release begins on impact in cw_land. */
    if(cw.fall && cw.action.cleared && ts_cw_open(&cw.game))
        prepared.cleared&=~cw.action.cleared;
    if(device)SDL_LockAudioDevice(device);
    cw.sound.program=prepared;
    if(cw.track.id){
        TsCwFilter *fx=&cw.track.filter;
        fx->target=cw.route==CW_FILTER?1:cw.route==CW_HYBRID?cw.balance*.01f:0;
        if(cw.route)ts_cw_filter_set(fx,&filter);
    }
    if(action)ts_cw_strike(&cw.sound,*action);
    uint64_t frames=cw.sound.frames;
    if(device)SDL_UnlockAudioDevice(device);
    if(cw.score.recording)cw_score_append(frames,prepared.cleared,action);
    cw.dirty=1;
}

static int cw_play(SDL_AudioDeviceID device,AudioState *a)
{
    if(a->engine_stopped || !device || !ts_audio_output_is_available()){
        cw_note("RESUME TAPESISTER AUDIO BEFORE PLAY");return 0;
    }
    if(!cw.sound.playing){
        cw_publish(device,a,NULL);
        SDL_LockAudioDevice(device);
        if(!cw.track.id)a->counterweight=&cw.sound;
        else if(!cw.track.sound){
            cw.track.sound=&cw.sound;
            cw.track.next=a->cw_tracks;a->cw_tracks=&cw.track;
        }
        if(cw.track.id){
            cw.track.filter.amount=cw.track.filter.target;
            memset(cw.track.filter.state,0,sizeof cw.track.filter.state);
        }
        ts_cw_start(&cw.sound);cw.clock_at=SDL_GetTicks();cw.spin_frame=cw.sound.frames;
        SDL_UnlockAudioDevice(device);
        cw.retire=0;
    }
    return 1;
}

static void cw_links_room(SDL_AudioDeviceID device);
static void cw_record_from(SDL_AudioDeviceID,AudioState *,const TsCwBoard *);
#include "main_sdl_counterweight_score.inc"
#include "main_sdl_counterweight_session.inc"

/* Keep a turn in deck coordinates. Rapid pushes extend the current turn
   from the visible angle, without snapping the board to a new quadrant. */
static void cw_turn(int dir,Uint32 now)
{
    float left=cw.turn_by?cw.turn_from+cw.turn_by-cw.game.yaw:0;
    cw.turn_from=cw.game.yaw;
    cw.turn_by=dir?fmodf(left+90*dir,360.f):remainderf(-cw.game.yaw,360.f);
    cw.turn_at=now;cw.dirty=1;
}

static void cw_spin_mode(SDL_AudioDeviceID device,int dir,Uint32 now)
{
    cw.spin=dir?(cw.spin+dir+CW_SPINS)%CW_SPINS:CW_STILL;
    cw.spin_frame=cw_frame_count(device);
    if(cw.spin==CW_STILL)cw_turn(0,now);
    cw_note(cw.spin==CW_SYNC?(cw.game.bpm?"ONE TURN EVERY 32 BEATS / L FOR TEMPO":"SET BPM IN L SOUND TO TURN"):
        cw.spin==CW_PER_PUSH?"QUARTER TURN PER PUSH / G FOR FIXED GRID":"SPIN OFF / RETURN TO HOME");
}

static void cw_gravity_toggle(void)
{
    TsCwBoard *b=&cw.game;
    if(!ts_cw_free_deck(b)){cw_note("FALL IS FOR FREE PLAY WITH LOOSE CUBES");return;}
    b->free_gravity^=1;
    b->slip_ms=b->stress_ms=b->under_load=0;
    cw_note(b->free_gravity?"FALL ON / 11 DEGREES FOR 5 SECONDS":"FALL OFF / MANUAL PUSHES ONLY");
}

/* One revolution per eight 4/4 bars. Read the instrument's clock so a
   stopped device or late redraw cannot advance the music independently. */
static void cw_motion(SDL_AudioDeviceID device,AudioState *a,Uint32 now)
{
    if(now-cw.motion_at<30 || (!cw.turn_by && cw.spin!=CW_SYNC))return;
    cw.motion_at=now;
    uint64_t frame=cw_frame_count(device);
    uint64_t delta=frame>=cw.spin_frame?frame-cw.spin_frame:0;
    cw.spin_frame=frame;
    if(cw.score.home)return;
    float angle=cw.game.yaw;
    if(cw.turn_by){
        float t=fminf(1,(now-cw.turn_at)/(float)CW_TURN_MS);
        angle=cw.turn_from+cw.turn_by*t*t*(3-2*t);
        if(t>=1){cw.turn_by=0;angle=remainderf(angle,360);}
    }else if(cw.sound.playing && cw.game.bpm && a->output_rate>0){
        angle=remainderf(angle+delta*(double)cw.game.bpm*360/(60.*32*a->output_rate),360);
    }
    if(angle!=cw.game.yaw){cw.game.yaw=angle;cw_publish(device,a,NULL);}
}

static void cw_record_from(SDL_AudioDeviceID device,AudioState *a,const TsCwBoard *pose)
{
    if(cw.reader){cw_note("WAIT FOR THE CURRENT IMPORT TO FINISH");return;}
    if(cw.writer){cw_finish_recording(device,a);return;}
    cw.confirm=0;
    if(!cw_play(device,a))return;
    char path[1200],error[160]="CANNOT START RECORDER";
    if(!ts_capture_archive_unique_path(capture_archive_directory(),"COUNTERWEIGHT",path,sizeof path,error,sizeof error)){
        cw_note(error);return;
    }
    ts_performance_recorder_free(&cw.capture);
    ts_performance_recorder_init(&cw.capture);cw.ready=0;
    if(!ts_performance_recorder_start(&cw.capture,path,a->output_rate,2,a->output_rate,error,sizeof error)){
        cw_note(error);return;
    }
    cw.writer=SDL_CreateThread(sister_performance_writer_main,"cw-wav",&cw.capture);
    if(!cw.writer){
        ts_performance_recorder_request_stop(&cw.capture);
        while(ts_performance_recorder_pump(&cw.capture,8192)){}
        ts_performance_recorder_free(&cw.capture);
        cw_note("CANNOT START WAV WRITER");return;
    }
    /* Keep the original position until the new WAV is open. Publish the
       branch before attaching its sink, so no earlier pose is recorded. */
    if(pose){
        cw.from_score=1;cw_clear_hint();
        cw.game=*pose;cw.pilot=cw.held_x=cw.held_y=cw.started=cw.clearing=cw.over=0;
        cw.check_moves=cw.game.match;cw.clock_at=cw.tick=SDL_GetTicks();
        cw_publish(device,a,NULL);
    }
    SDL_LockAudioDevice(device);
    /* Sample the same board clock at the exact attachment boundary. */
    if(cw.score.paired)cw.score.origin=cw.sound.frames;
    if(cw.track.id)cw.track.recorder=&cw.capture;
    else a->cw_recorder=&cw.capture;
    SDL_UnlockAudioDevice(device);
    cw_note("RECORDING COUNTERWEIGHT ONLY / PRE FX");
}

static void cw_record(SDL_AudioDeviceID device,AudioState *a)
{cw_record_from(device,a,NULL);}

static const char *cw_import_blocked(const AudioState *a,const TsUiState *ui)
{
    /* A standalone FM editor owns its own preview. It is safe to leave
       open, unlike a card edit, a modal operation or a scene change. */
    if(!ui || !ui->mosaic)return "OPEN A MOSAIC SCENE / WAV IN CAPTURES";
    if(project_save_worker)return "PROJECT SAVING / RETRY TO MOSAIC WHEN DONE";
    if(ui->mosaic_editing)return "FINISH THE CARD EDIT / THEN RETRY TO MOSAIC";
    if(ui->mosaic_recording)return "STOP MOSAIC RECORDING / THEN RETRY TO MOSAIC";
    if(a->gallery && a->gallery->player.running)return "STOP THE GALLERY SEQUENCE / THEN RETRY TO MOSAIC";
    if(ui_blocking_dialog_open_except_fm(ui) || ui->fm_bank_choice_open || ui->fm_full_choice_open)
        return "CLOSE THE DIALOG OR BROWSER / RETRY TO MOSAIC";
    if(!mosaic_record_has_space(ui->mosaic))return "SCENE FULL / CHOOSE ANOTHER SCENE OR FREE A CARD";
    return NULL;
}

/* Only this worker reads the finished recorder. The controller prevents
   reuse until join. Never borrow a pointer to a project on the worker. */
static int cw_read_take(void *context)
{
    CwWindow *owner=context;
    TsSample sample={0};char error[160]="";
    if(ts_performance_recorder_load(&owner->capture,&sample,error,sizeof error)){
        snprintf(sample.name,sizeof sample.name,"Counterweight %llu",
                 (unsigned long long)ts_performance_recorder_frames(&owner->capture));
        owner->take=ts_mosaic_source_prepare(&sample);
        ts_sample_free(&sample);
    }
    if(!owner->take)snprintf(owner->take_error,sizeof owner->take_error,"%.70s",
                        error[0]?error:"NOT ENOUGH MEMORY / WAV KEPT");
    SDL_AtomicSet(&owner->loaded,1);
    return 0;
}

static void cw_place_take(SDL_AudioDeviceID device,AudioState *a,TsUiState *ui)
{
    if(cw.reader){SDL_WaitThread(cw.reader,NULL);cw.reader=NULL;}
    TsMosaicSource *src=cw.take;cw.take=NULL;
    if(!src){cw_note(cw.take_error);return;}
    const char *reason=cw_import_blocked(a,ui);
    if(reason || ui->mosaic->epoch!=cw.take_epoch){
        ts_mosaic_source_free(src);
        cw_note(reason?reason:"SCENE CHANGED / CHOOSE DESTINATION AND RETRY");return;
    }
    TsMosaic *m=ui->mosaic;
    if(device)SDL_LockAudioDevice(device);
    ts_mosaic_checkpoint(m);
    TsMosaicEvent *e=ts_mosaic_add(m,src,cw.take_at,cw.take_x);
    if(e){ts_mosaic_source_attach(m,src);e->looping=0;}
    if(device)SDL_UnlockAudioDevice(device);
    if(!e){ts_mosaic_source_free(src);cw_note("NO SPACE ON MOSAIC / WAV KEPT");return;}
    mosaic_select_only(ui,e->id);cw.ready=0;
    cw_note("TAKE ADDED / EVENT ONCE / CTRL+M IN TAPESISTER");
}

static void cw_mosaic(SDL_AudioDeviceID device,AudioState *a,TsUiState *ui)
{
    if(cw.reader){cw_note("LOADING WAV INTO MOSAIC / PLEASE WAIT");return;}
    cw_finish_recording(device,a);
    if(!cw.ready){cw_note("USE REC TO RECORD A TAKE FIRST");return;}
    const char *reason=cw_import_blocked(a,ui);
    if(reason){cw_note(reason);return;}
    uint64_t frames=ts_performance_recorder_frames(&cw.capture);
    if(frames>UINT64_C(16777216) && (!cw.confirm || SDL_TICKS_PASSED(SDL_GetTicks(),cw.confirm))){
        char text[75];cw.confirm=SDL_GetTicks()+10000;
        snprintf(text,sizeof text,"LOAD %llu MB / CLICK TO MOSAIC AGAIN WITHIN 10 S",
            (unsigned long long)(frames/125000+1));
        cw_note(text);cw.until=cw.confirm;return;
    }
    cw.confirm=0;
    if(device)SDL_LockAudioDevice(device);
    cw.take_epoch=ui->mosaic->epoch;cw.take_at=ui->mosaic->time;cw.take_x=ui->mosaic_xscroll;
    if(device)SDL_UnlockAudioDevice(device);
    SDL_AtomicSet(&cw.loaded,0);
    if(frames>262144){
        cw.reader=SDL_CreateThread(cw_read_take,"cw-import",&cw);
        cw_note(cw.reader?"LOADING WAV INTO MOSAIC":"CANNOT START IMPORT / WAV IN CAPTURES");
    }else{
        cw_read_take(&cw);
        cw_place_take(device,a,ui);
    }
}

static void cw_tile(SDL_AudioDeviceID device,const TsInstrument *bank)
{
    int i=cw.game.board.selected,slot=i;
    TsCwTexture old=cw.sound.texture[slot],next={0};
    if(!old.data){
        if(!bank || !ts_cw_texture(&next,&bank->current,0,bank->current.frames,cw.sound.program.rate)){
            cw_note("SELECT A TILE ON THE MAIN CANVAS THEN CLICK + TILE");return;
        }
        unsigned n=0;
        while(n<next.frames && fabsf(next.data[n])<.00001f)n++;
        if(n==next.frames){free(next.data);cw_note("TILE START IS SILENT / CHOOSE A TILE WITH AUDIO IN THE FIRST 4 S");return;}
        snprintf(cw.tile_name[slot],sizeof cw.tile_name[slot],"T%02d %.20s",bank->selected_slot+1,bank->current.name);
    }
    if(device)SDL_LockAudioDevice(device);
    cw.sound.texture[slot]=next;cw.sound.voice[i].pos=0;cw.sound.voice[i].excitation=0;
    if(device)SDL_UnlockAudioDevice(device);
    free(old.data);
    cw_note(next.data?"TILE ENVELOPE MODULATES THIS PIECE / PLAY TO HEAR":"TILE DETACHED");
}

static void cw_link(SDL_AudioDeviceID device,TsUiState *ui)
{
    int i=cw.game.board.selected;
    TsMosaic *m=ui->mosaic;
    uint64_t id=cw.sound.link[i].id?0:ui->mosaic_selected;
    if(!cw.sound.link[i].id && (!m || !id || !ts_mosaic_find(m,id))){
        cw_note("SELECT A CARD IN MOSAIC THEN CLICK + CARD HERE");return;
    }
    if(id){
        TsMosaicEvent *e=ts_mosaic_find(m,id);
        if(!e->source || e->source->video_path[0]){
            cw_note("CHOOSE A MOSAIC AUDIO CARD / VIDEO HAS NO SOUND");return;
        }
        snprintf(cw.card_name[i],sizeof cw.card_name[i],"#%llu %.13s",(unsigned long long)id,e->name);
    }
    cw.links.pieces&=~(1u<<i);
    if(device)SDL_LockAudioDevice(device);
    if(id)for(int j=0;j<CW_PIECES;j++)
        if(cw.sound.link[j].id==id && cw.sound.link[j].epoch==m->epoch){
            cw.sound.link[j].id=0;cw.links.pieces&=~(1u<<j);
        }
    cw.sound.link[i].id=id;cw.sound.link[i].epoch=id?m->epoch:0;
    cw.card_seen=cw.sound.card_seen=0;
    if(device)SDL_UnlockAudioDevice(device);
    cw_note(id?"PLAY THE CARD IN MOSAIC + RUN THIS BOARD / MOVE TO PAN AND TRIM":"CARD RETURNED TO ORIGINAL MIX");
}

static int cw_compare_binding(const void *a,const void *b)
{
    uint64_t i=((const TsCwBinding *)a)->id,j=((const TsCwBinding *)b)->id;
    return (i>j)-(i<j);
}

static const TsCwBinding *cw_binding(const TsMosaic *m,uint64_t id)
{
    if(!cw.sound.binding_count || cw.sound.binding_epoch!=m->epoch)return NULL;
    TsCwBinding key={.id=id};
    return bsearch(&key,cw.sound.bindings,cw.sound.binding_count,sizeof key,cw_compare_binding);
}

/* Build on the inactive side so the callback always sees one sorted table. */
static void cw_publish_groups(SDL_AudioDeviceID device,uint64_t epoch,int n)
{
    TsCwBinding *list=cw.bindings[cw.bank^1];
    memset(cw.bound,0,sizeof cw.bound);
    for(int j=0;j<n;j++)cw.bound[list[j].material]++;
    qsort(list,n,sizeof *list,cw_compare_binding);
    if(device)SDL_LockAudioDevice(device);
    cw.bank^=1;cw.sound.bindings=list;cw.sound.binding_count=n;cw.sound.binding_epoch=epoch;
    if(device)SDL_UnlockAudioDevice(device);
    cw.dirty=1;
}

#include "main_sdl_counterweight_links.inc"

static void cw_bind_material(SDL_AudioDeviceID device,TsUiState *ui)
{
    TsMosaic *m=ui->mosaic;int mat=cw.binding_material;
    if(!m)return;
    TsCwBinding *list=cw.bindings[cw.bank^1];
    int remove=cw.sound.binding_epoch==m->epoch && cw.bound[mat];
    int n=0,added=0;
    for(int i=0;i<TS_MOSAIC_EVENTS;i++){
        TsMosaicEvent *e=&m->events[i];
        if(!e->id || !e->source || e->source->video_path[0])continue;
        const TsCwBinding *entry=cw_binding(m,e->id);
        if(!remove && mosaic_chosen(ui,i)){list[n++]=(TsCwBinding){e->id,mat,0};added++;}
        else if(entry && entry->material!=mat)list[n++]=*entry;
    }
    cw_publish_groups(device,m->epoch,n);
    if(remove)cw_note("MATERIAL LINK OFF / ORIGINAL MIX RESTORED");
    else if(!added)cw_note("SELECT ONE OR MORE AUDIO CARDS IN MOSAIC FIRST");
    else{
        char line[74];snprintf(line,sizeof line,"%d CARD%s FOLLOW %s / PLAY MOSAIC AND BOARD",
            added,added==1?"":"S",ts_cw_material[mat]);
        cw_note(line);
    }
}

static void cw_load_patch(const TsCwPatch *p)
{
    if(!ts_cw_patch_valid(p))return;
    TsCwBoard *b=&cw.game;
    cw.recipe=p->bank;cw.route=p->route;cw.balance=p->balance;cw.per_level=p->per_level;
    b->puzzle_seed=p->puzzle_seed;b->campaign=p->campaign;b->match=p->match;
    b->clock_mode=p->clock_mode;cw.pace=p->pace;
    b->root=p->root;b->scale=p->scale;b->octave=p->octave;b->fm_octave=p->fm_octave;
    b->tone=p->tone;b->floor=p->floor;b->bpm=p->bpm;b->fade_seconds=p->fade;
    b->pin_floor=p->pin;b->quiet_robot=p->quiet;b->clean=p->clean;
    b->level=.01f*p->level;b->resonance=.01f*p->resonance;b->fm_blend=.01f*p->blend;
    ts_cw_stage(b,(int)p->stage,0);
}
static void cw_store_patch(SDL_AudioDeviceID device,AudioState *a,TsUiState *ui)
{
    const TsCwBoard *b=&cw.game;
    if(!cw.track.id)return;
    if(cw.job){cw_note("WAIT FOR THE BANK BEFORE STORING");return;}
    if(b->warehouse<0){cw_note("CUSTOM ROOM / STORE A CAMPAIGN START INSTEAD");return;}
    if(!mx_editable()){cw_note("RETURN TO EDITED IN FX CANVAS FIRST");return;}
    TsMatrixControls *c=&a->sister.matrix.controls;
    int slot=ts_fx_find(c,cw.track.id);
    const TsMatrixEffectControls *old=ts_matrix_effect_at(c,slot);
    if(!old || old->type!=TS_MATRIX_FX_COUNTERWEIGHT){cw_note("CARD NO LONGER EXISTS");return;}
    TsMatrixEffectControls v=*old;
    v.counterweight=(TsCwPatch){.per_level=cw.per_level,.route=cw.route,.balance=cw.balance,.bank=cw.recipe,.puzzle_seed=b->puzzle_seed,.stage=b->stage,.campaign=b->campaign,
        .match=b->match,.clock_mode=b->clock_mode,.pace=cw.pace,.root=b->root,.scale=b->scale,
        .octave=b->octave,.fm_octave=b->fm_octave,.tone=b->tone,.floor=b->floor,.bpm=b->bpm,
        .fade=b->fade_seconds,.pin=b->pin_floor,.quiet=b->quiet_robot,.clean=b->clean,
        .level=lroundf(100*b->level),.resonance=lroundf(100*b->resonance),.blend=lroundf(100*b->fm_blend)};
    matrix_window.controls=*c;
    if(!ts_fx_set(&matrix_window.controls,slot,&v)){cw_note("CANNOT STORE THIS SETUP");return;}
    mx_commit_controls(device,a,ui);
    if(memcmp(&ts_matrix_effect_at(c,slot)->counterweight,&v.counterweight,sizeof v.counterweight)){
        cw_note("CARD SETUP UNCHANGED / CHECK FX CANVAS");return;
    }
    ui->project_modified=1;cw_note("STORED SOUND AND ROOM START / SAVE THE PROJECT TO KEEP");
}

static int cw_allowed(TsUiState *ui)
{
    if(!ui->config.counterweight_disabled)return 1;
    snprintf(ui->status,sizeof ui->status,"COUNTERWEIGHT DISABLED IN TAPESISTER.INI");
    return 0;
}

static void cw_show(SDL_Window *host,SDL_AudioDeviceID device,AudioState *a,TsUiState *ui)
{
    if(!cw_allowed(ui))return;
    if(cw.window){
        if(SDL_GetWindowFlags(cw.window)&SDL_WINDOW_MINIMIZED)SDL_RestoreWindow(cw.window);
        SDL_RaiseWindow(cw.window);return;
    }
    if(cw.retire)cw_release(device,a);
    ts_performance_recorder_init(&cw.capture);ts_cw_init(&cw.game);
    cw.game.puzzle_seed=(uint32_t)fm_session_seed_root();
    cw.ui=ui;cw.binding_material=CW_COPPER;
    cw.game.tone=SDL_clamp(ui->config.counterweight_tone,0,CW_TONES-1);
    cw.game.quiet_robot=SDL_clamp(ui->config.counterweight_quiet_robot,0,CW_HIT_MODES-1);
    cw.actor=SDL_clamp(ui->config.counterweight_actor,0,CW_ACTORS-1);
    if(!cw.track.id)cw.per_level=SDL_clamp(ui->config.counterweight_per_level,0,CW_LEVEL_MODES-1);
    if(cw.track.id){
        const TsMatrixControls *c=&a->sister.matrix.controls;
        const TsMatrixEffectControls *v=ts_matrix_effect_at(c,ts_fx_find(c,cw.track.id));
        if(v && v->type==TS_MATRIX_FX_COUNTERWEIGHT)cw_load_patch(&v->counterweight);
    }
    int d=host?SDL_GetWindowDisplayIndex(host):0;
    if(d<0)d=0;
    SDL_Rect area;float scale=1;
    if(!SDL_GetDisplayUsableBounds(d,&area))
        scale=SDL_clamp(fminf((area.w-20.f)/CW_W,(area.h-56.f)/CW_H),.5f,1.f);
    cw.window=SDL_CreateWindow("TapeSister - Counterweight",SDL_WINDOWPOS_CENTERED_DISPLAY(d),
        SDL_WINDOWPOS_CENTERED_DISPLAY(d),(int)(CW_W*scale),(int)(CW_H*scale),
        SDL_WINDOW_RESIZABLE|SDL_WINDOW_ALLOW_HIGHDPI);
    if(cw.window){
        SDL_SetWindowMinimumSize(cw.window,640,360);
        cw.r=SDL_CreateRenderer(cw.window,-1,SDL_RENDERER_ACCELERATED);
        if(!cw.r)cw.r=SDL_CreateRenderer(cw.window,-1,SDL_RENDERER_SOFTWARE);
    }
    if(!cw.r){
        cw_close(device,a,1);snprintf(ui->status,sizeof ui->status,"CANNOT OPEN COUNTERWEIGHT");return;
    }
    SDL_RenderSetLogicalSize(cw.r,CW_W,CW_H);SDL_SetRenderDrawBlendMode(cw.r,SDL_BLENDMODE_BLEND);
    SDL_RendererInfo info;
    cw.software=!SDL_GetRendererInfo(cw.r,&info) && (info.flags&SDL_RENDERER_SOFTWARE);
    if(cw.software && SDL_RenderTargetSupported(cw.r)){
        cw.scene=SDL_CreateTexture(cw.r,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_TARGET,968,658);
        if(cw.scene)SDL_SetTextureBlendMode(cw.scene,SDL_BLENDMODE_NONE);
    }
    cw.id=SDL_GetWindowID(cw.window);cw.dirty=1;
    if(cw.track.id){
        char title[96];snprintf(title,sizeof title,"TapeSister - Counterweight / FX #%u",(unsigned)cw.track.id);
        SDL_SetWindowTitle(cw.window,title);
        cw_note("FX CANVAS / CONNECT THIS CARD TO AN EFFECT OR OUT AND PRESS PLAY");
    }else{
        cw.pace=1;
        cw_resume();
    }
    int w,h;
    cw.stage=load_presentation_texture(cw.r,"assets/counterweight-stage.png",&w,&h);
    cw.shaft=load_presentation_texture(cw.r,"assets/counterweight-shaft.png",&w,&h);
    if(cw.shaft)SDL_SetTextureScaleMode(cw.shaft,SDL_ScaleModeLinear);
    cw.atlas=load_presentation_texture(cw.r,"assets/counterweight-pieces.png",&w,&h);
    cw.zoya=load_presentation_texture(cw.r,"assets/counterweight-zoya.png",&w,&h);
    if(cw.zoya)SDL_SetTextureScaleMode(cw.zoya,SDL_ScaleModeLinear);
    else if(cw.actor==CW_ACTOR_ZOYA)cw.actor=CW_ACTOR_CAT;
    cw.elements=load_presentation_texture(cw.r,"assets/counterweight-elements.png",&w,&h);
    cw.gates=load_presentation_texture(cw.r,"assets/counterweight-gates.png",&w,&h);
    if(cw.gates)SDL_SetTextureScaleMode(cw.gates,SDL_ScaleModeLinear);
    if(cw.elements)SDL_SetTextureScaleMode(cw.elements,SDL_ScaleModeLinear);
    if(cw.stage){SDL_SetTextureScaleMode(cw.stage,SDL_ScaleModeLinear);SDL_SetTextureBlendMode(cw.stage,SDL_BLENDMODE_NONE);}
    if(cw.atlas)SDL_SetTextureScaleMode(cw.atlas,SDL_ScaleModeLinear);
    cw.clock_at=cw.tick=SDL_GetTicks();
    cw_publish(device,a,NULL);
    if(ui->fm_preview_sample)cw_preview_one(device,ui->fm_preview_sample);
    if(cw.recipe.seed)cw_bank_request(device,cw.recipe,~0u,cw_library,1);
    else if(cw.per_level && cw.game.match)cw_bank_level(device);
    cw_draw(cw.tick);SDL_RaiseWindow(cw.window);
}

static void cw_manual(void)
{cw_clear_hint();cw.pilot=0;cw.game.steps=0;cw.held_x=cw.held_y=0;cw.dirty=1;}

/* Release only retired identities. A mode change never touches a link. */
static void cw_forget(SDL_AudioDeviceID device,unsigned mask)
{
    float *data[CW_PIECES]={0};
    cw.links.pieces&=~mask;
    if(device)SDL_LockAudioDevice(device);
    cw.card_seen&=~mask;cw.sound.card_seen&=~mask;
    for(int i=0;i<CW_PIECES;i++)if(mask&(1u<<i)){
        data[i]=cw.sound.texture[i].data;
        cw.sound.texture[i]=(TsCwTexture){0};cw.sound.link[i].id=0;
        cw.sound.voice[i].pos=0;cw.sound.voice[i].excitation=0;
        cw.sound.voice[i].hit=cw.sound.voice[i].rub=cw.sound.voice[i].ring=0;
        cw.sound.voice[i].release=0;
    }
    if(device)SDL_UnlockAudioDevice(device);
    for(int i=0;i<CW_PIECES;i++)free(data[i]);
}

static void cw_show_clear(const TsCwAction *action,Uint32 now)
{
    cw.blast=action->blast!=0;
    cw.burst_cell=action->blast?action->blast:action->patched?action->patched:action->unlocked;
    cw.clearing=action->cleared;cw.clear_time=now;cw.until=0;
    if(cw.game.board.credited && cw.game.board.earned<=cw.game.board.credited){
        cw_note("REPLAY / SCORE KEPT");return;
    }
    if(action->stack_bonus){
        char line[64];
        snprintf(line,sizeof line,"STACK BONUS  +%u PTS",action->stack_bonus);
        cw_note(line);
    }
}

/* Opening under the actor is a distinct finish from walking into a shaft
   that was open already. A dropped cube only counts once it lands. */
static void cw_check_hatch(Uint32 now)
{
    const TsCwLayout *a=&cw.game.board;
    if(cw.fall || cw.flight || !ts_cw_open(&cw.game) || a->hatch<0)return;
    int opened=cw.hatch_cell!=a->hatch+1;
    if(opened){
        cw.hatch_cell=a->hatch+1;cw.hatch_at=now?now:1;cw.dirty=1;
    }
    if(a->piece[0].x+8*a->piece[0].y==a->hatch){
        cw_clear_hint();
        cw.jump=opened;cw.flight=1;cw.flight_at=now;
        cw.held_x=cw.held_y=0;cw.until=cw.rescue_at=0;
        cw_checkpoint();
    }
}

static void cw_action(SDL_AudioDeviceID device,AudioState *a,TsCwAction action,int fall,Uint32 now)
{
    cw_clear_hint();
    if(cw.game.board.echo.mode && cw.game.board.echo.count==CW_ECHO_BEATS && cw.pilot)
        cw_manual();
    if(action.reused)cw_forget(device,1u<<action.body);
    if(action.reset){
        cw.rescue_at=0;cw.check_moves=0;cw.held_x=cw.held_y=0;
        cw.action=action;cw.clock_at=now;
        cw.clearing=cw.over=cw.started=cw.fall=0;
        if(action.reset==2){cw_forget(device,~1u);cw_links_fill(device);}
        cw_note(action.reset==2?"ROOM RESTARTED / SCORE KEPT":"LAST SOLVABLE POSITION / SCORE KEPT");
        cw_publish(device,a,NULL);return;
    }
    if(fall && !action.stacked)cw_links_fill(device);
    if(action.ballast){
        if(action.ballast<0)cw_note("SAFETY BRAKE / SLIDE WOULD BLOCK THE ROUTE");
        cw_publish(device,a,NULL);return;
    }
    if(!cw.pilot && cw.game.match && (fall || action.slid || action.cleared ||
        (action.body && (action.dx || action.dy)))){
        cw.check_moves=1;cw.rescue_at=0;
    }
    if(fall && action.peeled && cw.game.history){
        /* Hold the original cap under the falling twin until impact. */
        cw.landing=cw.game.undo[cw.game.history-1];
        int i=action.body;
        if(action.stacked)cw.landing.upper[i][cw.landing.extra[i]++]=action.arrival;
        else{
            cw.landing.cleared&=~(1u<<i);
            cw.landing.count=cw.game.board.count;
            cw.landing.extra[i]=0;cw.landing.piece[i]=cw.game.board.piece[i];
        }
    }
    cw.action=action;cw.started=now;cw.fall=fall;
    if(action.unlocked && cw.game.campaign==CW_ADVENTURE && cw.game.history){
        uint64_t raised=cw.game.undo[cw.game.history-1].voids&~cw.game.board.voids;
        if(raised){
            cw.lifting=raised;cw.lift_at=now;
            cw_note("BRIDGE UP / YOU CAN MOVE THE CUBE OFF THE REEL");
        }
    }
    if(cw.spin==CW_PER_PUSH && action.pushed)cw_turn(1,now);
    cw_check_hatch(now);
    if(action.over){
        cw.over=1;cw.falling=cw.game.board.piece[action.body];cw.edge_at=now;
        cw.falling_layers=ts_cw_units(&cw.game.board,action.body);
        for(int k=0;k<cw.falling_layers;k++)cw.falling_material[k]=ts_cw_layer(&cw.game.board,action.body,k);
        cw.edge_dx=action.dx;cw.edge_dy=action.dy;
        cw.held_x=cw.held_y=0;
        char line[64];
        snprintf(line,sizeof line,"OVERBOARD / -%u PTS / LOW PASS",action.penalty);
        cw_note(!cw.game.match && action.slid?"OVERBOARD / Z UNDO":
                action.penalty?line:"OVERBOARD / SCORE AT ZERO / LOW PASS");
    }else if(!cw.flight && action.body && (action.dx || action.dy) && !fall){
        TsCwPiece piece=cw.game.board.piece[action.body];
        if(ts_cw_at(&cw.game.board,piece.x+action.dx,piece.y+action.dy)==CW_RIM)
            cw.held_x=cw.held_y=0; /* Require a fresh push over the edge. */
    }
    if(action.cleared && !fall)cw_show_clear(&action,now);
    if(action.jammed){
        cw.held_x=cw.held_y=0;
        cw_note("JAMMED / MATCH THE TOP FROM THE SIDE");
    }else if(action.delivered && ts_cw_hinged(&cw.game.board)){
        cw_note("HINGE FREE / RAISE THE LAST LOAD WITH + UNTIL IT SLIDES");
    }else if(action.delivered && cw.game.board.credited &&
             cw.game.board.earned<=cw.game.board.credited){
        cw_note("PAD FILLED / SCORE KEPT");
    }else if(action.delivered){
        char line[64];snprintf(line,sizeof line,"%s LOCKED / %s",ts_cw_material[action.delivered-1],
            action.stack_bonus?"PUSH THE TOP CUBE ONWARD  +350":"PAD FILLED  +250");
        cw_note(line);
    }else if(action.slid && !action.over)cw_note("OVERLOAD / CUBE SLID DOWNHILL");
    else if(action.returned)cw_note("CARGO RETURNED TO THE LOADING BAY");
    cw_publish(device,a,fall?NULL:&action);
}

static void cw_land(SDL_AudioDeviceID device,AudioState *a)
{
    if(!cw.fall)return;
    cw.fall=0;cw.started=0;
    TsCwPiece obj=cw.game.board.piece[cw.action.body];
    if(cw.action.cleared)cw_show_clear(&cw.action,SDL_GetTicks());
    if(cw.action.peeled && !cw.action.cleared)cw_note("CAP PAIR CLEARED / BASE RELEASED");
    obj.kg=ts_cw_load(cw.action.peeled?&cw.landing:&cw.game.board,cw.action.body);
    cw.game.speed[0]+=.02f*obj.kg*(obj.x-obj.y);
    cw.game.speed[1]+=.02f*obj.kg*(obj.x+obj.y-7);
    cw_check_hatch(SDL_GetTicks());
    cw_publish(device,a,&cw.action);
}

static void cw_walk(SDL_AudioDeviceID device,AudioState *a,int dx,int dy,int mode,Uint32 now)
{
    if(cw.flight)return;
    if(cw.game.board.echo.mode && mode!=CW_PRESS)mode=CW_STEP;
    if(ts_cw_fixed_loads(&cw.game.board) && cw.game.match && mode==CW_PULL){
        cw.held_x=cw.held_y=0;cw_note("PUSH ONLY / Z TO UNDO");return;
    }
    if(cw.game.push_only && mode==CW_PULL){
        cw.held_x=cw.held_y=0;cw_note("PUSH ONLY / K TO ALLOW PULLS");return;
    }
    if(mode==CW_PULL){
        const TsCwLayout *board=&cw.game.board;
        TsCwPiece p=board->piece[0];
        if(ts_cw_stack_locked(&cw.game,ts_cw_at(board,p.x-dx,p.y-dy))){
            cw.held_x=cw.held_y=0;cw_note("STACKS ARE PUSH ONLY IN MATCH");return;
        }
    }
    TsCwAction act;
    cw_land(device,a);
    if(!cw.flight && ts_cw_move(&cw.game,dx,dy,mode,&act))cw_action(device,a,act,0,now);
}

static void cw_echo_toggle(SDL_AudioDeviceID device,AudioState *a,int memory)
{
    if(cw.flight || cw.score.home || cw.panel || cw.help)return;
    if(cw.game.match || ts_cw_fixed_loads(&cw.game.board)){
        cw_note("ECHO TRAIL / START FROM AN OPEN FREE PLAY BOARD");return;
    }
    cw_manual();cw_land(device,a);
    int mode=memory?CW_ECHO_MEMORY:cw.game.board.echo.mode?CW_ECHO_OFF:CW_ECHO_GUIDED;
    if(!ts_cw_echo_start(&cw.game,mode)){
        cw_note("ECHO TRAIL / NEED FOUR REACHABLE EMPTY SQUARES");return;
    }
    cw_publish(device,a,NULL);
    if(mode && !cw_play(device,a))return;
    cw_note(!mode?"ECHO ENDED / CUBES UNLOCKED":memory?
        "MEMORY / PICK FOUR STARS THEN RETURN WITHOUT MARKERS":
        "ECHO / WALK TO FOUR STARS IN ANY ORDER THEN FOLLOW AMBER HOME");
}

static void cw_auto(SDL_AudioDeviceID device,AudioState *a)
{
    if(cw.game.board.echo.mode && cw.game.board.echo.count==CW_ECHO_BEATS){
        cw_note("ECHO COMPLETE / SHIFT+F3 NEW MEMORY TRAIL OR F3 END");return;
    }
    if(cw.pilot){cw_manual();return;}
    if(!cw_play(device,a))return;
    cw_manual();cw.pilot=1;cw.next=SDL_GetTicks()+240;
}

static void cw_drop_here(SDL_AudioDeviceID device,AudioState *a,Uint32 now)
{
    if(cw.flight)return;
    cw_manual();cw_land(device,a);
    TsCwAction act;
    if(cw.game.board.echo.mode){cw_note("WALK ONLY / F3 ENDS ECHO TRAIL");return;}
    if(cw.game.board.form){cw_note("SHAPES / USE THE FOUR CUBES ALREADY ON THE DECK");return;}
    if(cw.game.board.goals){cw_note("WAREHOUSE / TAKE ALL CUBES TO THE PADS");return;}
    if(!ts_cw_drop(&cw.game,&act)){
        cw_note(ts_cw_full(&cw.game.board)?"FULL / MATCH OR PUSH A CUBE OFF THE EDGE":"CHOOSE AN EMPTY SQUARE");return;
    }
    cw_play(device,a);cw_action(device,a,act,1,now);
}

static void cw_undo(SDL_AudioDeviceID device,AudioState *a)
{
    if(cw.flight)return;
    cw_manual();cw.fall=cw.started=0;
    unsigned old=cw.game.board.cleared;
    if(!ts_cw_undo(&cw.game)){cw_note("NO PUSH OR DROP TO UNDO");return;}
    cw.clearing=cw.over=cw.until=cw.rescue_at=0;cw.check_moves=1;
    cw_forget(device,(~0u<<cw.game.board.count) | (cw.game.board.cleared&~old));
    cw_publish(device,a,NULL);
}

static void cw_reset(SDL_AudioDeviceID device,AudioState *a,int new_room)
{
    if(cw.flight)return;
    cw_manual();cw.fall=cw.started=cw.over=cw.clearing=cw.until=cw.rescue_at=0;
    cw.check_moves=0;
    cw_forget(device,~1u);
    if(cw.game.warehouse<0){
        cw.game.board=cw.game.custom;cw.game.board.remaining=0;cw.game.history=0;
        cw.game.slip_ms=cw.game.stress_ms=cw.game.under_load=0;
    }else ts_cw_stage(&cw.game,cw.game.stage,cw.game.stage_start);
    if(new_room)cw_links_room(device);else cw_links_fill(device);
    cw.clock_at=SDL_GetTicks();cw_publish(device,a,NULL);
}

static void cw_switch_mode(SDL_AudioDeviceID device,AudioState *a,Uint32 now)
{
    if(cw.flight)return;
    cw_clear_hint();
    /* A free-play drop already occupies its destination. Finish the fall
       first so the landing cannot overwrite the combined clear animation. */
    if(!cw.game.match)cw_land(device,a);
    unsigned before=cw.game.board.points;
    TsCwAction act=ts_cw_match(&cw.game);
    if(cw.game.match){
        cw_checkpoint();
        if(!cw.recipe.seed && !cw.job)cw_bank_level(device);
    }
    cw.rescue_at=0;cw.check_moves=cw.game.match;
    cw.clock_at=now;
    if(act.cleared || act.peeled){
        cw_action(device,a,act,0,now);
        cw.started=0; /* No player step on a stationary match. */
        if(!act.escape){
            char line[64];
            if(act.stack_bonus)
                snprintf(line,sizeof line,"AUTO MATCH +%u INCL STACK BONUS +%u",cw.game.board.points-before,act.stack_bonus);
            else snprintf(line,sizeof line,"AUTO MATCH  +%u PTS    Z UNDO",cw.game.board.points-before);
            cw_note(line);
        }
        return;
    }
    cw_note(!cw.game.match?"FREE PLAY / MATCHES AND CLOCK PAUSED":
        cw.game.board.form?"SHAPES / COPY THE OUTLINE ANYWHERE ON THE DECK":
        cw.game.board.goals && cw.game.board.advanced?"DELIVER THE BOTTOM MATERIAL FIRST":
        cw.game.board.goals?"WAREHOUSE / COVER THE AMBER PADS":"MATCH / JOIN LIKE CUBES THEN WALK TO THE HATCH");
}

static void cw_clock_mode(void)
{
    if(ts_cw_fixed_loads(&cw.game.board)){cw_note("NO TIMED DROPS IN THIS ROOM");return;}
    cw.game.clock_mode=(cw.game.clock_mode+1)%CW_CLOCKS;
    cw.game.clock_ms=ts_cw_interval(&cw.game);cw.game.forecast.material=-1;cw.clock_at=SDL_GetTicks();
    static const char *const text[]={"DROPS / LEVEL PACE","SLOW DROPS / 45 S","RUSH DROPS / 8 S","DROPS OFF / NO TIME PRESSURE"};
    cw_note(text[cw.game.clock_mode]);
}

static void cw_push_only(void)
{
    if(cw.game.board.echo.mode){cw_note("WALK ONLY / F3 ENDS ECHO TRAIL");return;}
    if(ts_cw_fixed_loads(&cw.game.board) && cw.game.match){cw_note("THIS ROOM IS PUSH ONLY");return;}
    if(ts_cw_stack_locked(&cw.game,cw.game.board.selected)){
        cw_note("STACKS ARE PUSH ONLY IN MATCH");return;
    }
    cw.game.push_only^=1;cw.game.steps=0;
    cw_note(cw.game.push_only?"PUSH ONLY / NO PULLS":"PUSH AND PULL");
}

static void cw_tone(SDL_AudioDeviceID device,TsUiState *ui,int dir)
{
    cw.game.tone=(cw.game.tone+CW_TONES+dir)%CW_TONES;
    if(!cw.track.id)ui->config.counterweight_tone=cw.game.tone;
    if(cw.game.tone==CW_AUTO_TONE){
        if(ui->fm_preview_sample)cw_preview_one(device,ui->fm_preview_sample);
        cw_note("AUTO / OPEN FM LOGIC TO PLAY AND EDIT THE FM LAYER");
    }else cw_note("FIXED VOICE / CHOOSE AUTO TO FOLLOW FM LOGIC");
}

static void cw_cycle_actor(TsUiState *ui,int dir)
{
    int count=cw.zoya?CW_ACTORS:CW_ACTOR_ZOYA;
    cw.actor=(cw.actor+count+dir)%count;
    if(!cw.track.id)ui->config.counterweight_actor=cw.actor;
}

static void cw_cycle_hits(TsUiState *ui,int dir)
{
    static const char *const messages[CW_HIT_MODES]={
        "HITS ON / AVATAR AND BOARD",
        "AVATAR OFF / SCRAPES AND FALLS STILL SOUND",
        "ALL HITS OFF / DRONES AND SEQUENCED METALS"
    };
    cw.game.quiet_robot=(cw.game.quiet_robot+CW_HIT_MODES+dir)%CW_HIT_MODES;
    if(!cw.track.id)ui->config.counterweight_quiet_robot=cw.game.quiet_robot;
    cw_note(messages[cw.game.quiet_robot]);
}

static void cw_slider(SDL_AudioDeviceID device,AudioState *a,int x)
{
    float value=SDL_clamp((x-1002)/244.f,0,1);
    if(cw.drag==1)cw.game.resonance=value;
    else if(cw.drag==3)cw.game.fm_blend=SDL_clamp((x-430)/350.f,0,1);
    else cw.game.level=value;
    cw_publish(device,a,NULL);
}

static void cw_campaign(SDL_AudioDeviceID device,AudioState *a,int dir)
{
    if(cw.flight)return;
    /* Persistent IDs never change. Preserve both Mixed shortcuts. */
    static const int order[]={CW_MIXED,CW_WAREHOUSE,CW_MATCH_ROOMS,CW_ENDLESS,
                              CW_SHAPES,CW_ADVENTURE,CW_ADVANCED};
    int pos=0;
    while(pos<CW_CAMPAIGNS && order[pos]!=cw.game.campaign)pos++;
    int campaign=order[(pos+CW_CAMPAIGNS+dir)%CW_CAMPAIGNS];
    cw_enter_level(cw_campaign_level(campaign));
    cw_reset(device,a,1);
    cw_note(cw.game.campaign==CW_ADVENTURE?"ADVENTURE / PUSH ONTO A REEL TO RAISE ITS BRIDGE":
        cw.game.campaign==CW_ENDLESS?"ENDLESS / I HINT / R RESCUE / CTRL+C COPIES ROOM":
        cw.game.campaign==CW_SHAPES?"SHAPES / COPY THE OUTLINE ANYWHERE / G FOR TOP VIEW":
        cw.game.campaign==CW_ADVANCED?(cw.game.board.goals?
        "ADVANCED / DELIVER THE BOTTOM MATERIAL FIRST":"ADVANCED / MATCH THE EXPOSED TOP TO FREE THE BASE"):
        cw.game.campaign==CW_WAREHOUSE?"WAREHOUSE / PUSH ALL CUBES ONTO THE PADS":
        cw.game.campaign?"MATCH ROOMS / NO WAREHOUSE INTERLUDES":"MIXED / MATCH AND WAREHOUSE ROOMS");
    cw_checkpoint();
}

static void cw_rescue(SDL_AudioDeviceID device,AudioState *a,Uint32 now,int restart)
{
    if(cw.flight)return;
    if(!cw.game.match){cw_note("M ENABLES MATCH / SHIFT+R RETRIES THE ROOM");return;}
    cw_manual();cw_land(device,a);
    TsCwAction act;
    if(ts_cw_recover(&cw.game,&act,restart))cw_action(device,a,act,0,now);
}

/* Losing a planned route is not proof that the room is blocked. Ask once
   for a changed position and leave the recorder and other boards running. */
static int cw_check_position(Uint32 now)
{
    cw.check_moves=0;
    if(ts_cw_check(&cw.game)!=CW_BLOCKED)return 0;
    cw_manual();
    cw.drag=0;
    cw.rescue_at=now?now:1;
    cw.painted=0;
    return 1;
}

static void cw_reset_choice(SDL_AudioDeviceID device,AudioState *a,int choice,Uint32 now)
{
    if(choice!=CW_CANCEL_RESET && choice!=CW_CONFIRM_RESET && choice!=CW_UNDO)return;
    cw.rescue_at=0;
    cw.clock_at=cw.tick=now;
    cw.dirty=1;
    if(choice==CW_CONFIRM_RESET)cw_rescue(device,a,now,1);
    else if(choice==CW_UNDO)cw_undo(device,a);
}

/* Ask on a private board. Selecting a suggested drop is reversible and
   leaves the player, history, score and live audio alone. */
static void cw_hint(void)
{
    if(cw.flight || cw.fall)return;
    if(cw.hint.kind){cw_clear_hint();return;}
    const TsCwLayout *board=&cw.game.board;
    if(cw.game.board.echo.mode){
        static const int dx[]={1,0,-1,0},dy[]={0,1,0,-1};
        cw_manual();
        int d=ts_cw_echo_direction(board);
        if(d<0){cw_note("PHRASE COMPLETE / F3 ENDS ECHO");return;}
        cw.hint=(CwHint){CW_CUE_WALK,0,board->piece[0].x+dx[d],board->piece[0].y+dy[d]};
        cw_note("ECHO / STEP INTO THE LIGHT");return;
    }
    if(!cw.game.match){cw_note("M ENABLES PUZZLE HINTS");return;}
    if(cw.game.board.pending){cw_note("WAIT FOR THE LOADING BAY");return;}
    if(cw.pilot)cw_manual();
    TsCwAction act;TsCwPiece drop;
    if(!ts_cw_hint(&cw.game,&act,&drop)){
        cw_note(ts_cw_fixed_loads(&cw.game.board)?"NO VERIFIED PATH / Z UNDO OR R RESCUE":
            "TRY A DROP OR RIM PUSH / R RETURNS TO A SOLVABLE POSITION");
        return;
    }
    if(act.ballast){
        int i=board->chute;
        cw.game.board.selected=i;
        cw.hint=(CwHint){CW_CUE_WEIGHT,i,board->piece[i].x,board->piece[i].y};
        cw_note("HINT / ADD WEIGHT TO THE OUTLINED LOAD");return;
    }
    if(act.arrival){
        cw.game.x=drop.x;cw.game.y=drop.y;cw.game.drop=drop.material;
        cw.hint=(CwHint){CW_CUE_DROP,0,drop.x,drop.y};
        cw_note("HINT / DROP ON THE LIT SQUARE");return;
    }
    TsCwPiece source=board->piece[act.body];
    cw.hint=(CwHint){act.body?CW_CUE_PUSH:CW_CUE_WALK,act.body,source.x+act.dx,source.y+act.dy};
    cw_note(act.body?"HINT / PUSH ALONG THE ARROW":"HINT / STEP INTO THE LIGHT");
}

enum { CW_ENTER_RUN, CW_REROLL, CW_COPY_CODE, CW_PASTE_CODE };
static void cw_run(SDL_AudioDeviceID device,AudioState *a,int campaign,int mode)
{
    if(cw.flight)return;
    TsCwBoard *b=&cw.game;
    CwLevel level=cw_current_level();
    char line[72];
    if(mode==CW_COPY_CODE){
        if(b->warehouse<0){cw_note("LOCAL ROOM / KEEP THE ORIGINAL ROOM FILE");return;}
        char code[48];cw_level_code(level,code,sizeof code);
        snprintf(line,sizeof line,"COPIED %s / CTRL+V TO PLAY",code);
        cw_note(SDL_SetClipboardText(code)?"CANNOT COPY ROOM CODE":line);
        return;
    }
    if(mode==CW_PASTE_CODE){
        char *code=SDL_GetClipboardText();
        int valid=cw_level_parse(code,0,&level);
        SDL_free(code);
        if(!valid){cw_note("USE A LEVEL CODE / WH-20 OR CS-1234ABCD-1");return;}
        campaign=level.campaign;
    }else if(mode==CW_REROLL){
        level.campaign=campaign;level.seed=(uint32_t)fm_session_seed_root();level.floor=b->floor;
    }else if(b->campaign==campaign && b->warehouse>=0 && b->match){
        if(campaign==CW_ADVENTURE){cw_note("ADVENTURE / LIGHT THE REELS THEN COVER THE PADS");return;}
        snprintf(line,sizeof line,"%s-%08X-%d / CTRL+C TO COPY / SHIFT+%c REROLL",
            cw_prefix[campaign],(unsigned)level.seed,level.stage,campaign==CW_SHAPES?'Y':'N');
        cw_note(line);return;
    }else level=cw_campaign_level(campaign);
    cw_enter_level(level);
    CwLevel prior=cw.levels[campaign];
    cw.practice=prior.stage>level.stage || (mode==CW_PASTE_CODE &&
        prior.stage==level.stage && prior.points>level.points);
    cw_reset(device,a,1);
    if(cw.practice){cw_note("PRACTICE / YOUR LATER CHECKPOINT IS SAFE");return;}
    if(mode==CW_PASTE_CODE){
        snprintf(line,sizeof line,"LOADED %s-%d / %u POINTS / I HINT",cw_prefix[campaign],b->stage,b->stage_start);
        cw_note(line);cw_checkpoint();return;
    }
    if(campaign==CW_ADVENTURE){
        cw_note("PUSH ONTO A REEL / THE BRIDGE STAYS UP");
    }else if(campaign==CW_SHAPES){
        cw_note(b->board.labels[0]?"MATCH THE MATERIALS AND ORIENTATION / G FOR TOP VIEW":
                "BUILD THE SHAPE ANYWHERE AS SHOWN / G FOR TOP VIEW");
    }else{
        snprintf(line,sizeof line,"ENDLESS / CW-%08X-%d / I HINT / R RESCUE",(unsigned)b->puzzle_seed,b->stage);
        cw_note(line);
    }
    cw_checkpoint();
}

static int cw_score_path(const char *path)
{
    const char *ext=path?strrchr(path,'.'):NULL;
    return ext && !SDL_strcasecmp(ext,".cwscore");
}

static int cw_event_one(SDL_Event *e,SDL_Window *host,SDL_AudioDeviceID device,
    AudioState *a,TsUiState *ui,const TsInstrument *bank)
{
    if(!cw.window || event_window_id(e)!=cw.id)return 0;
    if(e->type==SDL_DROPFILE || e->type==SDL_DROPTEXT){
        if(cw.rescue_at){SDL_free(e->drop.file);return 1;}
        const char *extension=e->drop.file?strrchr(e->drop.file,'.'):NULL;
        if(e->type==SDL_DROPFILE && extension && !SDL_strcasecmp(extension,".cwsession")){
            cw_import_session(e->drop.file,device,a);SDL_free(e->drop.file);return 1;
        }
        if(e->type==SDL_DROPFILE && cw_score_path(e->drop.file)){
            cw_score_load(e->drop.file);SDL_free(e->drop.file);return 1;
        }
        if(cw.score.home){SDL_free(e->drop.file);cw_note("STOP REPLAY TO CHANGE ROOMS");return 1;}
        char text[4096]={0};size_t n=0;
        if(e->type==SDL_DROPFILE){
            const char *ext=strrchr(e->drop.file,'.');
            if(!ext || (SDL_strcasecmp(ext,".xsb") && SDL_strcasecmp(ext,".sok") && SDL_strcasecmp(ext,".txt"))){
                SDL_free(e->drop.file);cw_note("DROP A ROOM FILE HERE / AUDIO GOES TO THE CANVAS");return 1;
            }
            FILE *f=fopen(e->drop.file,"rb");
            if(f){n=fread(text,1,sizeof text-1,f);fclose(f);}
        }else n=SDL_strlcpy(text,e->drop.file,sizeof text);
        SDL_free(e->drop.file);
        if(!cw.flight && n && n<sizeof(text)-1 && ts_cw_read_room(&cw.game,text)){
            cw_manual();cw.fall=cw.started=cw.clearing=cw.over=0;
            cw.rescue_at=cw.check_moves=0;
            cw_forget(device,~1u);cw_links_room(device);cw_publish(device,a,NULL);
            cw_note("LOCAL ROOM / PUSH ALL CUBES TO THE PADS");
        }else cw_note("USE SOLVABLE PLAIN XSB UP TO 10X10 INCLUDING WALLS");
        return 1;
    }
    Uint32 now=SDL_GetTicks();
    TsCwBoard *b=&cw.game;
    if(e->type==SDL_WINDOWEVENT){
        if(e->window.event==SDL_WINDOWEVENT_CLOSE)cw_close(device,a,0);
        else {
            if(e->window.event==SDL_WINDOWEVENT_FOCUS_LOST || e->window.event==SDL_WINDOWEVENT_MINIMIZED)
                cw.drag=cw.held_x=cw.held_y=0;
            cw.dirty=1;
        }
        return 1;
    }
    if(e->type==SDL_KEYUP){
        int x,y;
        if(cw_direction(e->key.keysym.sym,&x,&y) && x==cw.held_x && y==cw.held_y)
            cw.held_x=cw.held_y=0;
        return 1;
    }
    if(e->type==SDL_KEYDOWN){
        int k=e->key.keysym.sym,mod=e->key.keysym.mod,x,y;
        if(k==SDLK_SPACE && (mod&KMOD_SHIFT))return 0;
        if(e->key.repeat)return 1;
        if(k==SDLK_s && (mod&KMOD_CTRL) && (mod&KMOD_SHIFT)){
            char path[1200];cw_export_session(path,sizeof path);return 1;
        }
        if(ts_window_fullscreen_shortcut(e)){
            ts_window_fullscreen(cw.window,!(SDL_GetWindowFlags(cw.window)&SDL_WINDOW_FULLSCREEN));
            return 1;
        }
        if(k==SDLK_BACKSPACE && (mod&KMOD_SHIFT)){
            cw_stop(device,a);suspend_dsp_engine(device,a,ui);return 1;
        }
        if(cw.rescue_at && k!=SDLK_SPACE && k!=SDLK_BACKSPACE){
            if(k==SDLK_ESCAPE)cw_reset_choice(device,a,CW_CANCEL_RESET,now);
            else if(k==SDLK_z)cw_reset_choice(device,a,CW_UNDO,now);
            else if((k==SDLK_RETURN || k==SDLK_KP_ENTER) &&
                    (!e->key.timestamp || SDL_TICKS_PASSED(e->key.timestamp,cw.rescue_at)))
                cw_reset_choice(device,a,CW_CONFIRM_RESET,now);
            return 1;
        }
        if(k==SDLK_F2){cw.panel=cw.panel==3?0:3;cw.help=0;cw.dirty=1;return 1;}
        if(cw.score.home && k!=SDLK_SPACE && k!=SDLK_ESCAPE && k!=SDLK_BACKSPACE &&
           k!=SDLK_u && k!=SDLK_l && k!=SDLK_h && k!=SDLK_F1 && k!=SDLK_b &&
           k!=SDLK_g && k!=SDLK_x && k!=SDLK_o && k!=SDLK_c && k!=SDLK_v)return 1;
        if(!cw.score.home && (mod&KMOD_CTRL) && (k==SDLK_c || k==SDLK_v)){
            cw_run(device,a,b->campaign,k==SDLK_c?CW_COPY_CODE:CW_PASTE_CODE);return 1;
        }
        if(k==SDLK_u){cw.panel=cw.panel==2?0:2;cw.help=0;cw.dirty=1;return 1;}
        if(k==SDLK_l && (mod&KMOD_SHIFT)){
            cw.panel=cw.panel==4?0:4;cw.help=0;cw.dirty=1;return 1;
        }
        if(k==SDLK_l || (k==SDLK_ESCAPE && cw.panel)){
            cw.panel=k==SDLK_l && cw.panel!=1?1:0;cw.help=0;cw.dirty=1;return 1;
        }
        if(k==SDLK_h || k==SDLK_F1 || (k==SDLK_ESCAPE && cw.help)){
            cw.panel=0;
            cw.help^=1;cw.dirty=1;return 1;
        }
        if(k==SDLK_ESCAPE){cw_close(device,a,0);return 1;}
        if(k==SDLK_SPACE || k==SDLK_BACKSPACE){
            if(cw.sound.playing || k==SDLK_BACKSPACE)cw_stop(device,a);else cw_play(device,a);
        }else if(cw_direction(k,&x,&y)){
            cw_manual();cw_play(device,a);
            cw.held_x=x;cw.held_y=y;cw.held_at=now+300;
            cw.mode=(mod&KMOD_CTRL)?CW_PRESS:(mod&KMOD_ALT)?CW_PULL:(mod&KMOD_SHIFT)?CW_PUSH:CW_STEP;
            cw_walk(device,a,x,y,cw.mode,now);
        }else if(k==SDLK_F3)cw_echo_toggle(device,a,mod&KMOD_SHIFT);
        else if(k==SDLK_F4 && !(mod&KMOD_ALT))cw_spin_mode(device,mod&KMOD_SHIFT?-1:1,now);
        else if(k==SDLK_HOME)cw_spin_mode(device,0,now);
        else if(k==SDLK_LEFTBRACKET || k==SDLK_RIGHTBRACKET)cw_turn(k==SDLK_LEFTBRACKET?-1:1,now);
        else if(k==SDLK_F5)cw_gravity_toggle();
        else if(k==SDLK_F6)cw_run(device,a,CW_ADVENTURE,CW_ENTER_RUN);
        else if(k==SDLK_p)cw_auto(device,a);
        else if(k==SDLK_z)cw_undo(device,a);
        else if(k==SDLK_n || k==SDLK_y)
            cw_run(device,a,k==SDLK_y?CW_SHAPES:CW_ENDLESS,mod&KMOD_SHIFT?CW_REROLL:CW_ENTER_RUN);
        else if(k==SDLK_i)cw_hint();
        else if(k==SDLK_r && (mod&KMOD_SHIFT)){
            if((b->campaign==CW_ENDLESS || b->campaign==CW_SHAPES) && b->match)cw_rescue(device,a,now,1);
            else cw_reset(device,a,0);
        }else if(k==SDLK_r)cw_rescue(device,a,now,0);
        else if(k==SDLK_m)cw_switch_mode(device,a,now);
        else if(k==SDLK_b)cw_cycle_hits(ui,mod&KMOD_SHIFT?-1:1);
        else if(k==SDLK_c)cw_cycle_actor(ui,mod&KMOD_SHIFT?-1:1);
        else if(k==SDLK_t)cw_clock_mode();
        else if(k==SDLK_g)cw.grid^=1;
        else if(k==SDLK_j)cw_campaign(device,a,(mod&KMOD_SHIFT)?-1:1);
        else if(k==SDLK_o)b->fm_octave=1+(b->fm_octave+((mod&KMOD_SHIFT)?3:0))%5;
        else if(k==SDLK_k)cw_push_only();
        else if(k==SDLK_v)cw_tone(device,ui,1);
        else if(k==SDLK_x)b->clean^=1;
        else if(k==SDLK_e && !b->board.form && !b->board.echo.mode){
            if(cw.hint.kind==CW_CUE_DROP)cw_clear_hint();
            b->drop=(b->drop+1)%CW_PLAYER;
        }
        else if(k==SDLK_RETURN || k==SDLK_KP_ENTER)cw_drop_here(device,a,now);
        else if(k==SDLK_TAB){
            do b->board.selected=(b->board.selected+1)%b->board.count;
            while(b->board.cleared&(1u<<b->board.selected));
        }else if(k==SDLK_q || k==SDLK_f)b->floor=(b->floor+1)%CW_PLAYER;
        cw.dirty=1;cw_publish(device,a,NULL);return 1;
    }
    if(e->type==SDL_MOUSEBUTTONUP){cw.drag=0;return 1;}
    if(e->type==SDL_MOUSEMOTION && cw.drag){
        cw_slider(device,a,e->motion.x);return 1;
    }
    if(e->type!=SDL_MOUSEBUTTONDOWN)return 1;
    int x=e->button.x,y=e->button.y,dir=e->button.button==SDL_BUTTON_RIGHT?-1:1;
    int action=cw_hit(x,y);cw.dirty=1;
    if(cw.rescue_at){
        if(e->button.button==SDL_BUTTON_LEFT &&
           (!e->button.timestamp || SDL_TICKS_PASSED(e->button.timestamp,cw.rescue_at)))
            cw_reset_choice(device,a,action,now);
        return 1;
    }
    if(cw.help){cw.help=0;return 1;}
    if(dir<0 && action==CW_LINK){cw.panel=4;return 1;}
    if(dir<0 && action!=CW_KEY && action!=CW_FLOOR && action!=CW_SCALE &&
       action!=CW_NEXT && action!=CW_SPEED && action!=CW_TONE &&
       action!=CW_HITS && action!=CW_ACTOR && action<CW_CAMPAIGN)return 1;
    if(cw.panel && action<CW_PANEL && action!=CW_PLAY && action!=CW_REC && action!=CW_EXIT){
        cw.panel=0;return 1;
    }
    if(action==CW_SCORE_OPEN || (cw.score.home && action==CW_AUTO)){cw.panel=3;return 1;}
    if(action>=CW_SOUND_LINKS && action<CW_CONTROLS){
        cw_links_action(action,device);return 1;
    }
    if(action>=CW_SCORE_RECORD && action<CW_SOUND_LINKS){
        cw_score_action(action,device,a);return 1;
    }
    if(cw.score.home && (action==CW_STORE || (action<CW_PANEL &&
       action!=CW_EXIT && action!=CW_PLAY && action!=CW_REC && action!=CW_RES &&
       action!=CW_LEVEL && action!=CW_KEY && action!=CW_SCALE && action!=CW_HELP &&
       action!=CW_MOSAIC && action!=CW_HITS && action!=CW_TONE && action!=CW_GRID &&
       action!=CW_DRIVE && action!=CW_ACTOR))){
        cw_note("STOP REPLAY TO EDIT THE PUZZLE");return 1;
    }
    if(action==CW_ROUTE || action==CW_INPUT_BALANCE){
        if(action==CW_ROUTE)cw.route=(cw.route+dir+CW_ROUTES)%CW_ROUTES;
        else{cw.route=CW_HYBRID;cw.balance=(cw.balance+105+5*dir)%105;}
        cw_publish(device,a,NULL);
        cw_note(cw.route==CW_FILTER?"FILTER / CONNECT STEREO INPUT TO THIS FX CARD":
                cw.route==CW_HYBRID?"HYBRID / INPUT PERCENT PLUS BOARD":"INSTRUMENT / PLATE, FM OR MATERIAL BANK");
        return 1;
    }
    if(action==CW_MATERIAL_CHOSEN)return 1;
    if(action>=CW_SOURCE){
        cw_bank_action(action,dir,device,ui,bank);
        return 1;
    }
    switch(action){
    case CW_BANK_OPEN:cw.panel=2;break;
    case CW_ECHO:cw_echo_toggle(device,a,dir<0);return 1;
    case CW_TURN:cw_turn(dir,now);break;
    case CW_SPIN:cw_spin_mode(device,dir,now);break;
    case CW_GRAVITY:cw_gravity_toggle();break;
    case CW_ENTER_ADVENTURE:cw_run(device,a,CW_ADVENTURE,CW_ENTER_RUN);break;
    case CW_ENTER_SHAPES:cw_run(device,a,CW_SHAPES,CW_ENTER_RUN);break;
    case CW_ENTER_ENDLESS:cw_run(device,a,CW_ENDLESS,CW_ENTER_RUN);break;
    case CW_HINT:cw_hint();break;
    case CW_RESCUE:cw_rescue(device,a,now,0);break;
    case CW_CAMPAIGN:cw_campaign(device,a,dir);break;
    case CW_PANEL:cw.panel=cw.panel==1?0:1;break;
    case CW_DISMISS:cw.panel=0;break;
    case CW_FM_OCT:b->fm_octave=1+(b->fm_octave+4+dir)%5;break;
    case CW_FLOOR_OCT:b->octave=(b->octave+4+dir)%4;break;
    case CW_BLEND:cw.drag=3;cw_slider(device,a,x);break;
    case CW_BPM:
        b->bpm+=5*dir;
        if(b->bpm>160)b->bpm=0;
        else if(b->bpm<0)b->bpm=160;
        else if(b->bpm && b->bpm<30)b->bpm=dir>0?30:0;
        break;
    case CW_FADE:b->fade_seconds=(b->fade_seconds+13+dir)%13;break;
    case CW_PIN:b->pin_floor^=1;break;
    case CW_BIND_MAT:cw.binding_material=(cw.binding_material+CW_PLAYER+dir)%CW_PLAYER;break;
    case CW_BIND:cw_bind_material(device,ui);break;
    case CW_STORE:cw_store_patch(device,a,ui);break;
    case CW_EXIT:cw_close(device,a,0);if(host)SDL_RaiseWindow(host);return 1;
    case CW_AUTO:cw_auto(device,a);break;
    case CW_SPEED:cw.pace=(cw.pace+4+dir)%4;cw.next=now+cw_pace[cw.pace];break;
    case CW_PLAY:if(cw.sound.playing)cw_stop(device,a);else cw_play(device,a);break;
    case CW_REC:cw_record(device,a);break;
    case CW_MATCH:cw_switch_mode(device,a,now);break;
    case CW_HITS:cw_cycle_hits(ui,dir);break;
    case CW_TONE:if(cw.route || cw.sound.bank)cw.panel=2;else cw_tone(device,ui,dir);break;
    case CW_DRIVE:b->clean^=1;break;
    case CW_ACTOR:cw_cycle_actor(ui,dir);break;
    case CW_TIMER:cw_clock_mode();break;
    case CW_GRID:cw.grid^=1;break;
    case CW_LOCK:cw_push_only();break;
    case CW_FLOOR:b->floor=(b->floor+CW_PLAYER+dir)%CW_PLAYER;break;
    case CW_KEY:b->root=(b->root+12+dir)%12;break;
    case CW_SCALE:b->scale=(b->scale+CW_SCALES+dir)%CW_SCALES;break;
    case CW_RES:case CW_LEVEL:cw.drag=action==CW_RES?1:2;cw_slider(device,a,x);break;
    case CW_LESS:case CW_MORE:cw_manual();ts_cw_mass(b,action==CW_MORE?5:-5);break;
    case CW_TILE:cw_tile(device,bank);break;
    case CW_LINK:cw_link(device,ui);break;
    case CW_UNDO:cw_undo(device,a);break;
    case CW_NEXT:
        if(cw.hint.kind==CW_CUE_DROP)cw_clear_hint();
        if(b->board.echo.mode){cw_echo_toggle(device,a,1);return 1;}
        if(ts_cw_fixed_loads(&b->board) && b->warehouse>=0)cw_run(device,a,b->campaign,CW_COPY_CODE);
        else b->drop=(b->drop+CW_PLAYER+dir)%CW_PLAYER;
        break;
    case CW_DROP:
        if(b->board.echo.mode){cw_hint();return 1;}
        if(ts_cw_fixed_loads(&b->board) && b->warehouse>=0)cw_run(device,a,b->campaign,CW_PASTE_CODE);
        else cw_drop_here(device,a,now);
        break;
    case CW_HELP:cw.help=1;break;
    case CW_MOSAIC:cw_mosaic(device,a,ui);break;
    default:
        if(x>=8 && x<968 && y>57 && y<658){cw_manual();cw_pick(x,y);}
    }
    cw_publish(device,a,NULL);return 1;
}

static unsigned cw_interval(void)
{
    if(!window_drawable(cw.window))return 100;
    if(cw.lifting || cw.turn_by || cw.hatch_at || (cw.spin==CW_SYNC && cw.game.bpm && cw.sound.playing && !cw.score.home))return cw.software?50:33;
    if((cw.score.home && cw.dirty) || cw.started || cw.clearing || cw.over || cw.flight || cw.held_x || cw.held_y || cw.drag)return cw.software?50:33;
    if(fabsf(cw.game.speed[0])+fabsf(cw.game.speed[1])>.025f)return cw.software?66:50;
    if(cw.sound.playing)return 100;
    return 200;
}

static void cw_update_one(SDL_AudioDeviceID device,AudioState *a,Uint32 now)
{
    if(cw.retire && SDL_TICKS_PASSED(now,cw.retire))cw_release(device,a);
    if(!cw.window)return;
    if(cw.job)cw_bank_finish(device);
    cw_links_refresh(device);
    if(cw.reader && SDL_AtomicGet(&cw.loaded))cw_place_take(device,a,cw.ui);
    if((a->engine_stopped || !device || !ts_audio_output_is_available() || !cw.sound.playing) &&
       (cw.held_x || cw.held_y || cw.pilot || cw.writer || cw.sound.playing || cw.score.recording || cw.score.home))
        cw_stop(device,a);
    if(cw.writer && (ts_performance_recorder_state(&cw.capture)!=TS_PERFORMANCE_FILE_RECORDING ||
       (int)cw.capture.sample_rate!=a->output_rate)){
        cw_finish_recording(device,a);cw_note("RECORDING STOPPED / CHECK WAV IN CAPTURES");
    }
    if(cw.until && SDL_TICKS_PASSED(now,cw.until)){cw.until=0;cw.dirty=1;}
    if(cw.clearing && now-cw.clear_time>520){cw.clearing=0;cw.dirty=1;}
    if(cw.over && now-cw.edge_at>=670){cw.over=0;cw.dirty=1;}
    if((cw.score.recording || cw.score.home) && cw.score.rate!=(unsigned)a->output_rate)
        cw_stop(device,a);
    if(cw.score.home){
        if(cw.started && now-cw.started>220){cw.started=0;cw.dirty=1;}
        cw_score_tick(device,a,now);
        goto paint_board;
    }
    cw_check_hatch(now);
    if(cw.hatch_at){
        if(now-cw.hatch_at>=CW_DOOR_MS)cw.hatch_at=0;
        cw.dirty=1;
    }
    if(cw.flight==1 && now-cw.flight_at>=CW_EXIT_MS+(cw.jump?CW_JUMP_MS-150:0)){
        TsCwPiece player=cw.game.board.piece[0];
        CwLevel next=cw_next_level();
        cw.check_moves=cw.rescue_at=0;
        cw.game.floor=next.floor;cw.game.puzzle_seed=next.seed;
        ts_cw_stage(&cw.game,next.stage,next.points);
        cw_crossfade(device);
        cw_forget(device,~1u);
        cw_links_room(device);
        cw.game.board.piece[0].kg=player.kg;
        cw.started=cw.held_x=cw.held_y=cw.clearing=cw.over=0;cw.next=now+950;
        cw.flight=2;cw.flight_at=now;cw.jump=0;
        cw_checkpoint();
        cw_publish(device,a,NULL);
    }else if(cw.flight==2 && now-cw.flight_at>=420){
        cw.flight=0;cw_publish(device,a,&(TsCwAction){.hit=.68f});
    }
    Uint32 elapsed=now-cw.clock_at;cw.clock_at=now;
    /* Check changed positions once. Never poll the solver on idle frames. */
    if(cw.check_moves && cw.game.match && !cw.flight && !cw.fall && !cw.clearing &&
       !cw.over && !cw.pilot && !cw.rescue_at)cw_check_position(now);
    if(cw.sound.playing && !cw.flight && !cw.fall && !cw.clearing && !cw.over && !cw.rescue_at){
        TsCwAction drop;
        if(cw.pilot && ts_cw_trim(&cw.game,elapsed))cw_publish(device,a,NULL);
        unsigned stress=cw.game.stress_ms/100,slip=cw.game.slip_ms/100;
        int event=ts_cw_gravity(&cw.game,elapsed,&drop);
        if(event && !drop.restored)cw_action(device,a,drop,drop.returned,now);
        else{
            /* A stationary tilted deck still builds pressure. Publish
               the warning without moving the player or retriggering hits. */
            if(event)cw_publish(device,a,cw.game.clean?NULL:&drop);
            else if(stress!=cw.game.stress_ms/100 || slip!=cw.game.slip_ms/100)
                cw_publish(device,a,NULL);
            if(ts_cw_clock(&cw.game,elapsed,&drop))cw_action(device,a,drop,1,now);
        }
    }
    if(cw.fall && now-cw.started>=290)cw_land(device,a);
    if(cw.started && now-cw.started>220 && !cw.fall){cw.started=0;cw.dirty=1;}
    if(!cw.flight && !cw.fall && (cw.held_x || cw.held_y) && SDL_TICKS_PASSED(now,cw.held_at)){
        cw_walk(device,a,cw.held_x,cw.held_y,cw.mode,now);
        cw.held_at=now+(cw.mode==CW_PRESS?85:175);
    }
    if(cw.pilot && !cw.fall && !cw.over && !cw.game.board.pending && !cw.clearing && !cw.flight && SDL_TICKS_PASSED(now,cw.next)){
        TsCwAction act;
        if(ts_cw_pilot(&cw.game,&act))
            cw_action(device,a,act,act.hit==1.f,now);
        else if(!cw.game.match || !cw_check_position(now)){
            cw_manual();cw_note("AUTOPILOT STOPPED / NO VERIFIED PATH / Z UNDO OR R RESCUE");
        }
        cw.next=now+cw_pace[cw.pace];
    }
    if((int)cw.sound.program.rate!=a->output_rate && a->output_rate>0){
        cw_forget(device,~0u);
        if(device)SDL_LockAudioDevice(device);
        float *old=cw.sound.fm.data;
        cw.sound.fm=(TsCwTexture){0};cw.sound.fm_position=0;
        if(device)SDL_UnlockAudioDevice(device);
        free(old);
        cw_publish(device,a,NULL);
        cw_bank_discard();
        if(cw.recipe.seed)cw_bank_request(device,cw.recipe,~0u,cw_library,1);
        cw_note("RATE CHANGED / REFRESH FM AND REASSIGN TILE AND CARD LINKS");
    }
    if(now-cw.tick>=30){
        if(!cw.fall && !cw.rescue_at && ts_cw_tick(&cw.game,(now-cw.tick)*.001f))cw_publish(device,a,NULL);
        cw.tick=now;
    }
paint_board:
    if(cw.lifting){
        if(now-cw.lift_at>=390)cw.lifting=0;
        cw.dirty=1;
    }
    cw_motion(device,a,now);
    if(!window_drawable(cw.window) || (cw.painted && now-cw.painted<cw_interval()) ||
       (!cw.dirty && !cw.started && !cw.over && !cw.flight && !cw.sound.playing))return;
    if(cw.sound.playing){
        if(device)SDL_LockAudioDevice(device);
        for(int i=0;i<2;i++){
            cw.peak[i]=cw.sound.peak[i];cw.sound.peak[i]=0;
        }
        cw.step=cw.sound.step;
        cw.fade_pct=cw.sound.fade_left?100*cw.sound.fade_left/cw.sound.fade_length:0;
        cw.ring=cw.sound.voice[cw.game.board.selected].ring;
        cw.excitation=cw.sound.voice[cw.game.board.selected].excitation;
        cw.card_seen=cw.sound.card_seen;cw.sound.card_seen=0;
        cw.seconds=(unsigned)(cw.sound.frames/cw.sound.program.rate);
        if(cw.score.recording)cw.score.position=cw_elapsed(&cw.score,cw.sound.frames);
        if(device)SDL_UnlockAudioDevice(device);
    }else cw.peak[0]=cw.peak[1]=cw.ring=cw.excitation=0;
    cw_draw(now);
}

/* Do not wake a held note at the rate of a fast movement. */
static unsigned cw_next_service(void)
{
    const CwScore *s=&cw.score;
    unsigned interval=cw_interval();
    if(!s->home)return interval;
    unsigned next=s->cursor<s->count?cw_cue_time(s->cue+s->cursor):s->duration;
    unsigned wait=next>s->position?next-s->position:0;
    return SDL_clamp(wait,8u,interval);
}

#undef cw

static void cw_open_card(SDL_Window *host,SDL_AudioDeviceID device,AudioState *a,TsUiState *ui,uint32_t id)
{
    const TsMatrixControls *c=&a->sister.matrix.controls;
    const TsMatrixEffectControls *v=ts_matrix_effect_at(c,ts_fx_find(c,id));
    if(!v || v->type!=TS_MATRIX_FX_COUNTERWEIGHT || !cw_allowed(ui))return;
    CwWindow *p=cw_cards;
    while(p && p->track.id!=id)p=p->next_card;
    if(!p){
        p=calloc(1,sizeof(*p));
        if(!p){snprintf(ui->status,sizeof ui->status,"NOT ENOUGH MEMORY FOR COUNTERWEIGHT");return;}
        p->next_card=cw_cards;cw_cards=p;
    }
    cw_focus=p;
    if(p->retire && !p->window)cw_release(device,a);
    p->track.id=id;
    cw_show(host,device,a,ui);
    cw_focus=&cw;
}

static void cw_preview(SDL_AudioDeviceID device,const TsSample *preview)
{
    cw_preview_one(device,preview);
    for(CwWindow *p=cw_cards;p;p=p->next_card){
        cw_focus=p;cw_preview_one(device,preview);
    }
    cw_focus=&cw;
}

static int cw_event(SDL_Event *e,SDL_Window *host,SDL_AudioDeviceID device,
                    AudioState *a,TsUiState *ui,const TsInstrument *bank)
{
    Uint32 id=event_window_id(e);
    for(CwWindow *p=cw_cards;p;p=p->next_card)if(id && id==p->id){
        cw_focus=p;break;
    }
    int handled=cw_event_one(e,host,device,a,ui,bank);
    cw_focus=&cw;
    return handled;
}

static void cw_update(SDL_AudioDeviceID device,AudioState *a,Uint32 now)
{
    cw_update_one(device,a,now);
    CwWindow **link=&cw_cards;
    const TsMatrixControls *c=&a->sister.matrix.controls;
    while(*link){
        CwWindow *p=*link;cw_focus=p;
        const TsMatrixEffectControls *v=ts_matrix_effect_at(c,ts_fx_find(c,p->track.id));
        if(p->window && (!v || v->type!=TS_MATRIX_FX_COUNTERWEIGHT))cw_close(device,a,1);
        else cw_update_one(device,a,now);
        if(!p->window && !p->retire){*link=p->next_card;free(p);}
        else link=&p->next_card;
    }
    cw_focus=&cw;
}

static unsigned cw_service_interval(unsigned interval)
{
    if(cw.window)interval=SDL_min(interval,cw_next_service());
    for(CwWindow *p=cw_cards;p;p=p->next_card)if(p->window){
        cw_focus=p;interval=SDL_min(interval,cw_next_service());
    }
    cw_focus=&cw;
    return interval;
}

static void cw_close_all(SDL_AudioDeviceID device,AudioState *a)
{
    cw_close(device,a,1);
    while(cw_cards){
        cw_focus=cw_cards;cw_cards=cw_cards->next_card;
        cw_close(device,a,1);free(cw_focus);
    }
    cw_focus=&cw;
}
