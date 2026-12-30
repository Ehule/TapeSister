static int ts_audio_health_show(TsUiState *ui);
/* Embedded tracker workspace: host-level commands only. Upstream owns input. */
static struct { SDL_Window *window; SDL_Renderer *renderer; SDL_Texture *texture,*logo_texture; unsigned logo_revision;
                SDL_AudioDeviceID *device; MosaicController *mosaic; int mouse_x,mouse_y; } embedded_host;
/* Overlay only the artwork at display resolution. Text, button geometry and
   mouse coordinates keep the same full-window 640x400 transform. */
static void embedded_logo_copy(SDL_Renderer *renderer,int allowed) {
    const uint32_t *pixels;SDL_Rect rect;unsigned revision;
    if(!allowed || !(revision=ts_tapehead_logo(&pixels,&rect)))return;
    if(!embedded_host.logo_texture) {
        embedded_host.logo_texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STATIC,128,128);
        if(!embedded_host.logo_texture)return;
        SDL_SetTextureScaleMode(embedded_host.logo_texture,SDL_ScaleModeLinear);
        embedded_host.logo_revision=0;
    }
    if(embedded_host.logo_revision!=revision) {
        if(SDL_UpdateTexture(embedded_host.logo_texture,NULL,pixels,128*sizeof(uint32_t)))return;
        embedded_host.logo_revision=revision;
    }
    int w,h;if(SDL_GetRendererOutputSize(renderer,&w,&h))return;
    rect.x+=4;
    SDL_Rect dest={rect.x*w/640,rect.y*h/400,0,0};
    dest.w=(rect.x+rect.w)*w/640-dest.x;dest.h=(rect.y+rect.h)*h/400-dest.y;
    SDL_RenderCopy(renderer,embedded_host.logo_texture,NULL,&dest);
}
static void embedded_lock(void *context) {
    (void)context;if(embedded_host.device && *embedded_host.device)SDL_LockAudioDevice(*embedded_host.device);
}
static void embedded_unlock(void *context) {
    (void)context;if(embedded_host.device && *embedded_host.device)SDL_UnlockAudioDevice(*embedded_host.device);
}
static void embedded_present(void *context,const uint32_t *pixels) {
    (void)context;
    if(!embedded_host.renderer || !embedded_host.texture || !window_drawable(embedded_host.window))return;
    SDL_UpdateTexture(embedded_host.texture,NULL,pixels,632*(int)sizeof(uint32_t));
    /* Dialogs run the imported event loop. Present its framebuffer with the
       same 640x400 host transform as the normal workspace, including margins. */
    int width,height;
    if(SDL_GetRendererOutputSize(embedded_host.renderer,&width,&height))return;
    SDL_Rect rect={width*4/640,0,0,height};rect.w=width*636/640-rect.x;
    Uint8 r,g,b,a;SDL_GetRenderDrawColor(embedded_host.renderer,&r,&g,&b,&a);
    SDL_SetRenderDrawColor(embedded_host.renderer,0,0,0,255);
    SDL_RenderClear(embedded_host.renderer);
    SDL_SetRenderDrawColor(embedded_host.renderer,r,g,b,a);
    SDL_RenderCopy(embedded_host.renderer,embedded_host.texture,NULL,&rect);
    SDL_RenderPresent(embedded_host.renderer);
}
static int embedded_preferences_path(char *path,size_t size) {
    char directory[TS_RUNTIME_PATH_MAX];
    return runtime_path_parent(config_file_path(),directory,sizeof(directory))?
        runtime_join_path(path,size,directory,"sistertracker.cfg"):
        snprintf(path,size,"sistertracker.cfg")>0;
}
static int embedded_open(SDL_Window *window,SDL_AudioDeviceID device,AudioState *audio,
                         TsUiState *ui,TsSamplePages *pages,const TsInstrument *instrument,int rate) {
    if(!ts_tapehead_frame()) {
        embedded_host.window=window;
        embedded_host.renderer=SDL_GetRenderer(window);
        if(embedded_host.renderer)embedded_host.texture=SDL_CreateTexture(embedded_host.renderer,
            SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,632,400);
        TsTapeHeadHost host={window,NULL,embedded_lock,embedded_unlock,embedded_present};
        if(!ts_tapehead_init(&host,rate,ui->status,sizeof(ui->status)))return 0;
        char path[TS_RUNTIME_PATH_MAX];
        if(embedded_preferences_path(path,sizeof(path)))ts_tapehead_preferences_load(path,ui->status,sizeof(ui->status));
    }
    if(device)SDL_LockAudioDevice(device);
    ts_tracker_playback_stop(&audio->tracker);
    if(device)SDL_UnlockAudioDevice(device);
    if(!ts_tapehead_sync(pages,instrument,rate,ui->status,sizeof(ui->status)))return 0;
    int ok=ts_tapehead_export(&pages->tracker,ui->status,sizeof(ui->status));
    if(!ok)return 0;
    ui->tracker_embedded_frame=ts_tapehead_frame();return 1;
}
#include "main_sdl_tracker_card.inc"

/* Resolve the stable tile before leaving the tracker; page/alias numbers can move. */
static int tracker_open_canvas(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,
    TsSamplePages *pages,TsInstrument *bank,TsTileId tile)
{
    TsTileLocation loc;
    if(!ts_sample_pages_find_tile(pages,bank,tile,&loc)) {
        snprintf(ui->status,sizeof(ui->status),"THIS TRACKER TILE IS NO LONGER AVAILABLE");return 0;
    }
    if(!pages->active_live || pages->mosaic_bank || audio->capture.state!=TS_CAPTURE_IDLE || ui->input_meter_active) {
        snprintf(ui->status,sizeof(ui->status),"RETURN TO SAMPLE PAGES AND FINISH CAPTURE TO OPEN THIS TILE");return 0;
    }
    if(!runtime_note_preserve_workspace(device,audio,ui))return 0;
    lock_edit(device,audio);
    int ok=ts_sample_pages_switch(pages,bank,loc.page,ui->status,sizeof(ui->status)) &&
        ts_instrument_select_bank(bank,loc.slot,ui->status,sizeof(ui->status));
    if(ok) {
        ts_sister_runtime_set_page(&audio->sister,loc.page,bank);
        ui->sample_page=loc.page;ui->sample_page_count=pages->page_count;
        ui->audition_source=TS_AUDITION_CURRENT;ui->bank_view_slot=-1;
        ui->mosaic_open=ui->tracker_open=0;
        ts_ui_reset_parent_view(ui,bank->parent.frames);
    }
    unlock_edit(device,audio,ui,bank);
    if(ok) {
        ts_tapehead_focus_lost();
        snprintf(ui->status,sizeof(ui->status),"TILE %02d / SAMPLE PAGE %u - CANVAS / F10 RETURNS TO TRACKSISTER",loc.slot+1,(unsigned)loc.page+1);
    }
    return ok;
}
static void tracker_refresh(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,
                             TsSamplePages *pages,const TsInstrument *instrument,int rate,SisterWindow *sister) {
#ifdef TAPESISTER_LEGACY_TRACKER_FIXTURE
    tracker_native_refresh(device,audio,ui,pages,instrument,rate);return;
#endif
    (void)device;
    if(card_editor){
        if(ui->tracker_card_loading && ui->browser.mode==TS_BROWSER_CLOSED && !ui->file_busy){
            ui->tracker_open=1;ui->tracker_card_loading=0;
        }
        if(!ui->tracker_open && !ui->tracker_card_loading && !ui_dialog_open(ui)){
            if(!tracker_card_finish(device,audio,ui,pages,instrument))ui->tracker_open=1;
        }
    }
    int clock_source=audio->sister.performance_mixer.arp_sync ||
        (audio->sister.clock_controls.enabled && audio->sister.clock_controls.source==TS_CLOCK_TRACKER_SOURCE);
    if(!ts_tapehead_frame() && clock_source && embedded_host.window)
        embedded_open(embedded_host.window,device,audio,ui,pages,instrument,rate);
    if(!ts_tapehead_frame())return;
    /* Reopening explicitly syncs in embedded_open. Hidden playback still
       follows tile edits, but a closed, stopped workspace needs no score
       hashing or alias scan on every service tick. */
    if(ui->tracker_open || ts_tapehead_running() || ts_tapehead_interpolation_active() || clock_source) {
        if(!ts_tapehead_refresh(card_editor?&card_editor->pages:pages,card_editor?card_editor->pages.pages[card_editor->pages.active_page]:instrument,rate,ui->status,sizeof(ui->status))) {
            ui->tracker_open=0;ui->tracker_embedded_frame=NULL;return;
        }
    } else ts_tapehead_suspend_sync();
    unsigned capturing=atomic_load(&audio->tracker_capture);
    if(sister && ts_performance_recorder_state(&sister->performance_recorder)==TS_PERFORMANCE_FILE_RECORDING)capturing=1;
    ts_tapehead_status(ui,capturing);
    ts_tapehead_service(ui->tracker_open && window_drawable(embedded_host.window));
    ui->tracker_running=ts_tapehead_running();
    int action=ts_tapehead_action();
    if(card_editor && action==TS_TH_KEEP_CARD_INSTRUMENT){
        tracker_card_keep(device,ui,pages,instrument);return;
    }
    if(card_editor && action==TS_TH_OPEN_PROJECT){
        ui->tracker_card_loading=1;ui->tracker_open=0;browser_open(ui,TS_BROWSER_LOAD_WAV);return;
    }
    if(card_editor && (action==TS_TH_CANVAS || action==TS_TH_TILES || action==TS_TH_TILE_CANVAS ||
        action==TS_TH_SAVE_PROJECT || action==TS_TH_ROUTER || action>=TS_TH_TRACK_ROUTE)){
        if(!tracker_card_finish(device,audio,ui,pages,instrument))return;
        if(action!=TS_TH_SAVE_PROJECT)return;
    }
    /* Host views and project commands need a persisted snapshot. Playing,
       typing, MIDI and ordinary service ticks keep the live editor in charge. */
    if((action==TS_TH_TILE_CANVAS || action==TS_TH_CANVAS || action==TS_TH_TILES || action==TS_TH_SAVE_PROJECT || action==TS_TH_OPEN_PROJECT ||
        (action>=TS_TH_TRACK_ROUTE && action<TS_TH_TRACK_ROUTE+TS_TRACKER_LANES)) &&
       !ts_tapehead_export(&pages->tracker,ui->status,sizeof(ui->status)))return;
    if(action==TS_TH_TILE_CANVAS)tracker_open_canvas(device,audio,ui,pages,(TsInstrument *)instrument,ts_tapehead_canvas_tile());
    if(action>=TS_TH_TRACK_ROUTE && action<TS_TH_TRACK_ROUTE+TS_TRACKER_LANES) {
        ts_tapehead_focus_lost();
        matrix_show(device,audio,ui,pages,(TsInstrument *)instrument,action-TS_TH_TRACK_ROUTE,-1);
    }
    if(action==TS_TH_CANVAS || action==TS_TH_TILES) {
        ts_tapehead_focus_lost();ui->tracker_open=0;
        snprintf(ui->status,sizeof(ui->status),action==TS_TH_TILES?
            "SELECT A TILE ON THE CANVAS - F10 RETURNS TO SISTERTRACKER":"CANVAS - SISTERTRACKER CONTINUES / F10 RETURNS");
    }
    if(action==TS_TH_FX || action==TS_TH_PRISM || action==TS_TH_SISTER || action==TS_TH_FALLOUT) {
        if(sister_window_ensure(sister,&ui->config)) {
            ts_tapehead_focus_lost();
            sister->model.fx_page=action==TS_TH_FX?1:action==TS_TH_PRISM?3:action==TS_TH_FALLOUT?2:0;
            sister->model.fallout_lfo_open=0;
            sister->model.preset_manage_open=sister->model.preset_editing=sister->model.preset_confirmation=0;
            snprintf(sister->model.status,sizeof(sister->model.status),"%s - SISTERTRACKER CONTINUES",
                action==TS_TH_FX?"FX PEDALBOARD":action==TS_TH_PRISM?"PRISM":action==TS_TH_FALLOUT?"FALLOUT":"SISTER MACHINE");
            sister_window_show(sister,&ui->palette);
        } else snprintf(ui->status,sizeof(ui->status),"SISTER WINDOW UNAVAILABLE: %.112s",SDL_GetError());
    }
    if(action==TS_TH_SAVE_PROJECT || action==TS_TH_OPEN_PROJECT) {
        ts_tapehead_focus_lost();
        ui->tracker_open=0; /* Show the normal host load/save page. Transport continues. */
        ui->load_bank_slot=instrument->selected_slot;
        browser_open(ui,action==TS_TH_SAVE_PROJECT?TS_BROWSER_SAVE_RECIPE:TS_BROWSER_LOAD_WAV);
    }
    if(action==TS_TH_CAPTURE && sister) {
        main_file_capture_toggle(audio,ui,sister,(uint32_t)rate);
    }
    if(action==TS_TH_PALETTE_IMPORT || action==TS_TH_PALETTE_EXPORT) {
        ts_tapehead_focus_lost();
        browser_open(ui,action==TS_TH_PALETTE_IMPORT?TS_BROWSER_TRACKER_PALETTE_IMPORT:TS_BROWSER_TRACKER_PALETTE_EXPORT);
    }
    if(action==TS_TH_SAVE_DEFAULTS) {
        char path[TS_RUNTIME_PATH_MAX];
        if(embedded_preferences_path(path,sizeof(path)) && ts_tapehead_preferences_save(path,ui->status,sizeof(ui->status)))
            snprintf(ui->status,sizeof(ui->status),"TRACKER DEFAULTS SAVED");
    }
    if(action==TS_TH_PALETTE_EDITOR){ts_tapehead_focus_lost();palette_window_show(ui);}
    if(action==TS_TH_AUDIO)ts_audio_health_show(ui);
    if(action==TS_TH_ROUTER) {
        if(device)SDL_LockAudioDevice(device);router_sync(audio,ui);if(device)SDL_UnlockAudioDevice(device);
        ts_tapehead_focus_lost();matrix_show(device,audio,ui,pages,(TsInstrument *)instrument,-1,-1);ui->master_eq_open=0;
    }
}
static int tracker_event(const SDL_Event *event,SDL_Window *window,SDL_AudioDeviceID device,
    AudioState *audio,TsUiState *ui,TsSamplePages *pages,TsInstrument *instrument,int rate) {
#ifdef TAPESISTER_LEGACY_TRACKER_FIXTURE
    return tracker_native_event(event,window,device,audio,ui,pages,instrument,rate);
#endif
    if(!tracker_workspace_event_source(event,window))return 0;
    if(event->type==SDL_WINDOWEVENT && event->window.event==SDL_WINDOWEVENT_FOCUS_LOST) {
        ts_tapehead_focus_lost();return 0;
    }
    int key=event->type==SDL_KEYDOWN;
    SDL_Keymod mod=key?(SDL_Keymod)event->key.keysym.mod:SDL_GetModState();
    if(key && event->key.keysym.sym==SDLK_F10 && !(mod&(KMOD_CTRL|KMOD_ALT|KMOD_SHIFT|KMOD_GUI))) {
        if(event->key.repeat)return 1;
        if(ui_dialog_open(ui) || ui->mosaic_editing || ui->fm_open || ui->selecting ||
           ui->tape_dragging || ui->dragging_loop_endpoint || ui->wave_pointer_pending)return 1;
        release_mouse_note_before_keyboard_move(device,audio,ui);
        if(ui->tracker_open && card_editor){tracker_card_finish(device,audio,ui,pages,instrument);return 1;}
        if(ui->tracker_open){
            if(!ts_tapehead_export(&pages->tracker,ui->status,sizeof(ui->status)))return 1;
            ts_tapehead_focus_lost();tracker_workspace_leave(ui);
        }
        else if(embedded_open(window,device,audio,ui,pages,instrument,rate)) {tracker_workspace_enter(ui,window,event_window_id(event));snprintf(ui->status,sizeof(ui->status),"TRACKSISTER / F10: RETURN TO PREVIOUS WORKSPACE");}
        return 1;
    }
    if(event->type==SDL_KEYUP && ts_tapehead_frame()) {
        int owned=ts_tapehead_event(event,embedded_host.mouse_x,embedded_host.mouse_y);
        if(ui->tracker_open && owned)return 1;
    }
    if(!ui->tracker_open || !ui->tracker_embedded_frame || ui_dialog_open(ui) ||
       ui->router_open || ui->master_eq_open || ui->midi_learn_active)return 0;
    if(key && event->key.keysym.sym==SDLK_ESCAPE && !ts_tapehead_config_visible() && !ts_tapehead_interpolation_active()) {
        if(card_editor){tracker_card_finish(device,audio,ui,pages,instrument);return 1;}
        if(!ts_tapehead_export(&pages->tracker,ui->status,sizeof(ui->status)))return 1;
        ts_tapehead_focus_lost();tracker_workspace_leave(ui);return 1;
    }
    if(key && event->key.keysym.sym==SDLK_m && (mod&KMOD_CTRL) && (mod&KMOD_SHIFT))return 0;
    if(key && event->key.keysym.sym==SDLK_TAB && (mod&KMOD_CTRL))return 0;
    if(key && (mod&KMOD_CTRL) && (event->key.keysym.sym==SDLK_s || event->key.keysym.sym==SDLK_o)) {
        if(!ts_tapehead_export(&pages->tracker,ui->status,sizeof(ui->status)))return 1;
        if(card_editor){
            if(event->key.keysym.sym==SDLK_o){ui->tracker_card_loading=1;ui->tracker_open=0;browser_open(ui,TS_BROWSER_LOAD_WAV);return 1;}
            if(!tracker_card_finish(device,audio,ui,pages,instrument))return 1;
        }
        return 0; /* The host's existing project save/open flow owns these keys. */
    }
    int x=embedded_host.mouse_x,y=embedded_host.mouse_y;
    if(event->type==SDL_MOUSEMOTION)logical_mouse(window,event->motion.x,event->motion.y,&x,&y);
    if(event->type==SDL_MOUSEBUTTONDOWN || event->type==SDL_MOUSEBUTTONUP)logical_mouse(window,event->button.x,event->button.y,&x,&y);
    if(event->type==SDL_MOUSEWHEEL) {int rx,ry;wheel_event_mouse(event,&rx,&ry);logical_mouse(window,rx,ry,&x,&y);}
    if(event->type==SDL_MOUSEMOTION || event->type==SDL_MOUSEBUTTONDOWN ||
       event->type==SDL_MOUSEBUTTONUP || event->type==SDL_MOUSEWHEEL)x-=4;
    embedded_host.mouse_x=x;embedded_host.mouse_y=y;
    return ts_tapehead_event(event,x,y);
}

#include "main_sdl_module_audition.inc"

static void module_resume_transport(void)
{
    ts_tapehead_host_lock();
    if(ts_tapehead_locate_locked(0,0))ts_tapehead_transport_locked(1);
    ts_tapehead_host_unlock();
}

static int load_module_instrument(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,
                              TsInstrument *instrument,TsSamplePages *pages,int record_active,const char *path) {
    if(card_editor)return tracker_card_load(device,audio,ui,pages,instrument,path);
    char error[160];TsSamplePages staged={0};
    if(record_active || ui->mosaic_editing || pages->mosaic_bank || !pages->active_live ||
       audio->capture.state!=TS_CAPTURE_IDLE) {
        snprintf(ui->status,sizeof(ui->status),"RETURN TO SAMPLE PAGES AND FINISH CAPTURE BEFORE IMPORTING A MODULE");return 0;
    }
    unsigned rate=audio->output_rate>0?(unsigned)audio->output_rate:48000;
    if(!embedded_open(embedded_host.window,device,audio,ui,pages,instrument,rate))return 0;
    if(!ts_tapehead_module_prepare(path,&staged,error,sizeof(error))) {
        snprintf(ui->status,sizeof(ui->status),"%s IMPORT FAILED: %.125s",ts_module_kind_name(ts_module_kind(path)),error);return 0;
    }
    int choice=module_keep_choice(embedded_host.window,&pages->tracker);
    if(choice==MODULE_CANCEL) {
        ts_sample_pages_free(&staged);
        snprintf(ui->status,sizeof(ui->status),"MODULE REPLACEMENT CANCELLED");return 0;
    }
    ModuleReplacement *plan=calloc(1,sizeof(*plan));
    if(!plan || !module_prepare_replacement(plan,pages,instrument,audio,ui,&staged,choice,path,error,sizeof(error))) {
        if(plan) {
            for(size_t p=0;p<pages->page_count;++p)module_free_page(plan->edited[p]);
            free(plan->list);free(plan);
        } else snprintf(error,sizeof(error),"Out of memory");
        ts_sample_pages_free(&staged);
        snprintf(ui->status,sizeof(ui->status),"MODULE IMPORT: %.125s",error);return 0;
    }
    size_t first=plan->first,total=plan->total;
    int resume=ts_tapehead_running();
    stop_all_force(device,audio,ui);
    lock_edit(device,audio);
    ts_sample_pages_park(pages,instrument,NULL,0);
    TsSamplePages previous=*pages;
    pages->tracker=staged.tracker;
    pages->pages=plan->list;pages->page_count=pages->page_capacity=total;pages->active_page=first;
    ts_sample_pages_unpark(pages,instrument,NULL,0);
    unlock_edit(device,audio,ui,instrument);
    ts_tapehead_project_replaced();
    if(!embedded_open(embedded_host.window,device,audio,ui,pages,instrument,rate)) {
        snprintf(error,sizeof(error),"%.150s",ui->status);
        lock_edit(device,audio);
        ts_sample_pages_park(pages,instrument,NULL,0);
        staged.tracker=pages->tracker;
        *pages=previous;ts_sample_pages_unpark(pages,instrument,NULL,0);
        unlock_edit(device,audio,ui,instrument);
        ts_tapehead_project_replaced();
        if(embedded_open(embedded_host.window,device,audio,ui,pages,instrument,rate) && resume)module_resume_transport();
        for(size_t p=0;p<previous.page_count;++p)module_free_page(plan->edited[p]);
        free(plan->list);free(plan);ts_sample_pages_free(&staged);
        snprintf(ui->status,sizeof(ui->status),"MODULE IMPORT FAILED: %.125s",error);return 0;
    }
    lock_edit(device,audio);
    module_refresh_page_keys(plan,previous.page_count,audio,ui,embedded_host.mosaic);
    memcpy(audio->sister.page_source_masks,plan->masks,sizeof(plan->masks));
    ts_sister_runtime_set_page(&audio->sister,first,instrument);
    ui->bank_view_slot=-1;ui->sample_page=first;ui->sample_page_count=total;ui->tracker=&pages->tracker;
    ui->tracker_solo=0;ui->tracker_scroll=0;ts_tracker_edit_reset(ui->tracker_edit);
    unlock_edit(device,audio,ui,instrument);
    for(size_t p=0;p<previous.page_count;++p)
        if(plan->remove[p] || plan->edited[p])module_free_page(previous.pages[p]);
    free(previous.pages);ts_sister_tracker_free(&previous.tracker);
    free(staged.pages);free(plan);
    matrix_history_clear();
    if(choice==MODULE_AUDITION)ts_tapehead_set_module_audition(1);
    if(resume){module_resume_transport();resume=ts_tapehead_running();}
    ui->tracker_open=1;ui->mosaic_open=0;ui->load_bank_slot=-1;
    ts_ui_reset_parent_view(ui,instrument->parent.frames);
    snprintf(ui->status,sizeof(ui->status),"IMPORTED %s: %u TRACKS / PAGES %u-%u%s%s",ts_module_kind_name(ts_module_kind(path)),pages->tracker.channel_count,(unsigned)first+1,(unsigned)total,ts_module_kind(path)==TS_MODULE_IT?" - APPROXIMATE IT CONVERSION":"",resume?" / PLAYING":"");
    return 1;
}
/* tapesister file.xm --tracker-jump ORDER PATTERN ROW CHANNEL
   Tracker positions are zero-based. Display channels start at 1. */
static int tracker_startup_jump(TsUiState *state,int argc,char **argv)
{
    if(argc<3 || strcmp(argv[2],"--tracker-jump"))return 0;
    unsigned pos[4]={0};
    int valid=argc==7;
    for(int i=0;valid && i<4;++i) {
        const char *p=argv[i+3];
        if(!*p)valid=0;
        for(;*p;++p) {
            if(*p<'0' || *p>'9') {valid=0;break;}
            pos[i]=pos[i]*10u+(unsigned)(*p-'0');
            if(pos[i]>255u) {valid=0;break;}
        }
    }
    int landed=0;
    if(valid && pos[3]) {
        ts_tapehead_host_lock();
        landed=ts_tapehead_focus_cell_locked(pos[0],pos[1],pos[2],pos[3]-1);
        ts_tapehead_host_unlock();
    }
    if(landed) {
        snprintf(state->status,sizeof(state->status),
            "TRACKSISTER  ORDER %u  PATTERN %u  ROW %u  CHANNEL %u",pos[0],pos[1],pos[2],pos[3]);
        ts_session_log_event("tracker_jump","order=%u pattern=%u row=%u channel=%u",
                             pos[0],pos[1],pos[2],pos[3]);
    } else {
        snprintf(state->status,sizeof(state->status),"MODULE OPENED / TRACKSISTER LOCATION UNAVAILABLE");
        ts_session_log_event("tracker_jump","location unavailable");
    }
    return landed;
}

static int save_xm_song(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,
                        TsInstrument *instrument,TsSamplePages *pages,int record_active,
                        const char *path,char *error,size_t size) {
    if(record_active || ui->mosaic_editing) {
        snprintf(error,size,"Return to Sample pages before saving XM");return 0;
    }
    unsigned rate=audio->output_rate>0?(unsigned)audio->output_rate:48000;
    if(!embedded_open(embedded_host.window,device,audio,ui,pages,instrument,rate)) {
        snprintf(error,size,"%.150s",ui->status);return 0;
    }
    return ts_tapehead_xm_save(path,error,size);
}
