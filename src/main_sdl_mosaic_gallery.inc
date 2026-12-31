static Uint32 gallery_main_window_id;
/* Gallery owns scene navigation only. Audio sees two published scene pointers;
   allocation/destruction and UI cache disposal stay outside the output lock. */
static void mosaic_gallery_snapshot(TsUiState *ui,const TsMosaicGallery *g)
{
    ui->mosaic_gallery_count=g?g->count:0;
    if(!g)return;
    ui->mosaic_gallery_active=g->active;ui->mosaic_gallery_fading=g->outgoing>=0;
    ui->mosaic_gallery_progress=g->outgoing>=0 && g->fade_length>0?g->fade_position/g->fade_length:1;
    if(g->sequence_fade && g->player.fade_end>g->player.fade_start)
        ui->mosaic_gallery_progress=fmax(0,fmin(1,(ts_gallery_outgoing(g)->time-g->player.fade_start)/(g->player.fade_end-g->player.fade_start)));
    ui->mosaic_gallery_fade=g->fade_seconds;
    for(int i=0;i<g->count;++i) {
        snprintf(ui->mosaic_gallery_names[i],48,"%s",g->canvas[i].name);
        ui->mosaic_gallery_entry[i]=g->canvas[i].entry;ui->mosaic_gallery_marker[i]=g->canvas[i].marker;
        ui->mosaic_gallery_marker_valid[i]=g->canvas[i].marker>=0 && g->canvas[i].marker<TS_MOSAIC_MARKERS && g->canvas[i].scene->markers[g->canvas[i].marker].stored;
    }
    TsGallerySetsUi *sets=&ui->gallery_sets;
    sets->count=g->set_count;sets->index=g->set_index;sets->preview=g->preview;
    snprintf(sets->active,sizeof(sets->active),"%s",g->sets[g->set_index].name);
    if(sets->open && ui->gallery_sequence_open) {
        for(int i=0;i<TS_SET_ROWS;++i) {
            int k=sets->page*TS_SET_ROWS+i;
            snprintf(sets->names[i],sizeof(sets->names[i]),"%s",k<g->set_count?g->sets[k].name:"");
        }
        sets->duration=ts_gallery_duration(g,&g->sequence);
    }
    ui->gallery_sequence=g->sequence;ui->gallery_player=g->player;
    ui->gallery_step_progress=g->player.end>g->player.start?
        fmax(0,fmin(1,(ts_gallery_active(g)->time-g->player.start)/(g->player.end-g->player.start))):0;
    sets->form_position=-1;
    if(g->sequence.form.mode==TS_FORM_TAKE && g->player.running && g->player.step>=0){
        TsGalleryTiming t=g->timing[g->player.step];
        sets->form_position=fmin(1,t.at+t.stride*(g->player.visit-1)+t.span*ui->gallery_step_progress);
    }
    if(ui->gallery_sequence_open)for(int i=0;i<g->sequence.length;++i) {
        int canvas=-1;double in=0,out=0;
        for(int j=0;j<g->count;++j)if(g->canvas[j].id==g->sequence.step[i].canvas_id)canvas=j;
        ui->gallery_step_canvas[i]=canvas;
        ui->gallery_step_valid[i]=ts_gallery_step_bounds(g,&g->sequence.step[i],NULL,&in,&out,NULL,0);
        ui->gallery_step_start[i]=in;ui->gallery_step_end[i]=out;
    }
    if(g->sequence_fade)ui->mosaic_gallery_fade=g->fade_length;
}
static void movement_navigator_open(TsUiState *ui,TsSamplePages *pages)
{
    if(!ts_sample_pages_enable_gallery(pages,ui->status,sizeof(ui->status)))return;
    ui->mosaic_open=1;ui->tracker_open=0;ui->mosaic_gallery_open=1;ui->gallery_sequence_open=0;
    ui->mosaic_gallery_selected=pages->gallery->active;
    mosaic_gallery_snapshot(ui,pages->gallery);
    snprintf(ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status),"FX: FOCUS ROUTING / DOUBLE-CLICK NAME: ENTER MOSAIC / PIN LIST: KEEP OPEN");
}
static void movement_focus_fx(SDL_AudioDeviceID device,AudioState *a,TsUiState *ui,
    TsSamplePages *pages,TsInstrument *bank,int index)
{
    TsMosaicGallery *g=pages->gallery;if(!g || index<0 || index>=g->count)return;
    if(!matrix_window.visible && !matrix_show(device,a,ui,pages,bank,-1,-1))return;
    fx_view(1,pages,bank);fx_focus_movement(g->canvas[index].id,0,pages,bank);
    SDL_ShowWindow(matrix_window.window);SDL_RaiseWindow(matrix_window.window);
    snprintf(ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status),"FX VIEW: %.47s / PLAYBACK UNCHANGED",g->canvas[index].name);
}
static int mosaic_gallery_rename_movement(SDL_AudioDeviceID device,AudioState *audio,
    TsUiState *ui,TsSamplePages *pages,TsInstrument *bank,int index,const char *name)
{
    mx_bind_mosaic(ui,pages);matrix_window.layout=&audio->sister.matrix_layout;
    MatrixSnapshot *before=mx_snapshot(device,audio,pages,bank);
    if(!before) {
        snprintf(ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status),"RENAME CANCELLED: NOT ENOUGH MEMORY FOR UNDO");return 0;
    }
    if(device)SDL_LockAudioDevice(device);
    int ok=ts_matrix_layout_rename_movement(matrix_window.layout,pages->gallery,index,name,
        ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status));
    if(device)SDL_UnlockAudioDevice(device);
    if(ok) {
        MatrixSnapshot *after=mx_snapshot(device,audio,pages,bank);
        if(!after || !mx_equal(before,after))mx_push(before);else free(before);
        free(after);mosaic_gallery_snapshot(ui,pages->gallery);
        ui->project_modified=1;matrix_window.dirty=1;mx_rows(pages,bank);
    } else free(before);
    return ok;
}
static int mosaic_gallery_busy(AudioState *a,TsUiState *ui,MosaicController *c)
{
    if((a->loop_capture && atomic_load_explicit(&a->loop_capture->active,memory_order_acquire)) || ui->file_busy || ui->mosaic_recording || ui->mosaic_live_recording || ui->mosaic_live_finishing || ui->quick_capture_active ||
       c->active || c->drag || c->mix_drag || c->volume_drag || ui->mosaic_edit_choice || ui->mosaic_pattern_choice) {
        snprintf(ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status),"FINISH THE TILE/LOOP TAKE OR EDIT FIRST / REC FILE CAN CONTINUE");return 1;
    }
    return 0;
}
#include "main_sdl_gallery_sequence.inc"
static int mosaic_gallery_enter(SDL_AudioDeviceID device,AudioState *a,TsUiState *ui,TsInstrument *bank,MosaicController *c,int index)
{
    TsSamplePages *pages=c->pages;TsMosaicGallery *g=pages?pages->gallery:NULL;
    if(!g || index<0 || index>=g->count || mosaic_gallery_busy(a,ui,c))return 0;
    if(index==g->active)return 1;
    if(device)SDL_LockAudioDevice(device);
    int fading=g->outgoing>=0;
    if(device)SDL_UnlockAudioDevice(device);
    if(fading){snprintf(ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status),"WAIT FOR THE CURRENT CROSSFADE");return 0;}
    TsMosaicCanvas *to=&g->canvas[index];
    if(to->entry==TS_GALLERY_MARKER && (to->marker<0 || to->marker>=TS_MOSAIC_MARKERS || !to->scene->markers[to->marker].stored)) {
        snprintf(ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status),"CHOOSE A STORED MARKER ON THE DESTINATION CANVAS");return 0;
    }
    if(!runtime_note_preserve_workspace(device,a,ui))return 0;
    TsMosaicCanvas *from=&g->canvas[g->active];
    from->scroll=ui->mosaic_scroll;from->xscroll=ui->mosaic_xscroll;
    from->scale=ui->mosaic_scale;from->hscale=ui->mosaic_hscale;
    /* Release UI pins before changing the epoch; old PCM remains owned by its
       scene or the already sounding immutable performance generations. */
    mosaic_drag_end(ui,c);mosaic_picks_clear(ui,c);
    for(int i=0;i<256;++i)if(c->pattern_sources[i] && c->pattern_sources[i]->pins)--c->pattern_sources[i]->pins;
    if(device)SDL_LockAudioDevice(device);
    int ok=ts_gallery_switch(g,index,ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status));
    if(ok) {
        a->gallery_external_roots=ts_sample_pages_external_effect_roots(pages,bank);
        dj_auto(ui->mosaic);ui->dj_drag=0;ui->dj_index=-1;
        ui->mosaic=a->mosaic=pages->mosaic=ts_gallery_active(g);a->gallery=ui->mosaic_gallery=g;
        a->mosaic_keyboard_sample=NULL;ui->mosaic_live_key_valid=0;
        ui->mosaic_source_keys=ui->mosaic_source_key_count=0;
        mosaic_gallery_snapshot(ui,g);
    }
    if(device)SDL_UnlockAudioDevice(device);
    if(!ok)return 0;
    runtime_mosaic_sources_clear_selection(a);
    mosaic_controller_change_scene(c);c->pages=pages;
    mosaic_select_only(ui,0);ui->mosaic_source_selected=-1;ui->mosaic_live_status[0]=0;
    ui->mosaic_scroll=to->scroll;ui->mosaic_xscroll=to->xscroll;
    ui->mosaic_scale=to->scale>0?to->scale:24;ui->mosaic_hscale=to->hscale>0?to->hscale:1;
    ui->mosaic_loaded_view_epoch=ui->mosaic->epoch;
    mosaic_sources_refresh(ui,bank,c);
    snprintf(ui->status,sizeof(ui->status),"CANVAS %02d / %.47s / %s",index+1,to->name,ui->mosaic_gallery_fading?"CROSSFADING":"ACTIVE");
    snprintf(ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status),"%s",ui->status);
    return 1;
}
static void gallery_window_raise(TsUiState *ui);
/* Navigation waits for release so the outgoing button can be seen while held.
   Transport and all editing controls still act on the initial press. */
static int gallery_navigation_at(const TsUiState *ui,int x,int y)
{
    if(ui->gallery_sequence_open)
        return !ui->gallery_sequence_edit && !ui->gallery_sets.edit && ts_ui_rect_contains((TsUiRect){16,16,82,24},x,y)?1:0;
    if(ui->mosaic_gallery_rename)return 0;
    if(ts_ui_gallery_hit(TS_GALLERY_CLOSE,x,y))return 2;
    if(ts_ui_gallery_hit(TS_GALLERY_ENTER,x,y) && (ui->mosaic_canvas_import_count || !ui->mosaic_gallery_pinned))return 3;
    if(ui->mosaic_canvas_import_count)return 0;
    if(ts_ui_gallery_hit(TS_GALLERY_IMPORT,x,y))return 4;
    if(ts_ui_gallery_hit(TS_GALLERY_EXPORT,x,y))return 5;
    if(ts_ui_rect_contains((TsUiRect){438,349,160,24},x,y))return 6;
    return 0;
}
static void gallery_present_press(Uint32 window_id,TsUiState *ui);
static void gallery_capture_press(TsUiState *ui,int x,int y)
{
    ui->gallery_press_view=ts_ui_gallery_view(ui);
    ui->gallery_press_x=x;ui->gallery_press_y=y;ui->gallery_press_at=SDL_GetTicks();
}
static int mosaic_gallery_event(const SDL_Event *event,SDL_AudioDeviceID device,AudioState *a,TsUiState *ui,
    TsInstrument *bank,MosaicController *c,int x,int y,SDL_Keymod mod)
{
    if(!ui->mosaic_open || !c->pages)return 0;
    /* Native Gallery events enter through their shell; Mosaic remains usable. */
    if(ui->mosaic_gallery_detached) {
        int open=(event->type==SDL_KEYDOWN && (mod&KMOD_CTRL) && event->key.keysym.sym==SDLK_g) ||
            (event->type==SDL_MOUSEBUTTONDOWN && event->button.button==SDL_BUTTON_LEFT && x>=164 && x<210 && y>=4 && y<20);
        if(open){gallery_window_raise(ui);return 1;}return 0;
    }
    int key=event->type==SDL_KEYDOWN,left=event->type==SDL_MOUSEBUTTONDOWN && event->button.button==SDL_BUTTON_LEFT;
    SDL_Keycode k=key?event->key.keysym.sym:0;
    int shortcut=key && !event->key.repeat && (mod&KMOD_CTRL) && k==SDLK_g;
    if(!ui->mosaic_gallery_open) {
        if(ui_dialog_open(ui))return 0;
        if(key && !event->key.repeat && (mod&KMOD_CTRL) && (k==SDLK_PAGEUP || k==SDLK_PAGEDOWN)) {
            TsMosaicGallery *g=c->pages->gallery;
            if(g) {
                int next=g->active+(k==SDLK_PAGEUP?-1:1);
                if(next>=0 && next<g->count)mosaic_gallery_enter(device,a,ui,bank,c,next);
                else snprintf(ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status),"END OF GALLERY / CTRL+G TO CHOOSE A CANVAS");
                snprintf(ui->status,sizeof(ui->status),"%s",ui->mosaic_gallery_status);
            }
            return 1;
        }
        if(!(left && x>=164 && x<210 && y>=4 && y<20) && !shortcut)return 0;
        if(!ts_sample_pages_enable_gallery(c->pages,ui->status,sizeof(ui->status)))return 1;
        a->gallery=c->pages->gallery;
        ui->mosaic_gallery_open=1;ui->mosaic_gallery_selected=a->gallery->active;
        ui->mosaic_gallery_rename=ui->mosaic_gallery_delete=0;ui->mosaic_canvas_import_count=0;
        snprintf(ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status),"SELECT A CANVAS / ENTRY SETTING / ENTER TO TURN THE PAGE");
        mosaic_gallery_snapshot(ui,a->gallery);return 1;
    }
    TsMosaicGallery *g=c->pages->gallery;if(!g){ui->mosaic_gallery_open=0;return 1;}
    SDL_Event release;
    if(left || (ui->gallery_sequence_open && event->type==SDL_MOUSEBUTTONDOWN && event->button.button==SDL_BUTTON_RIGHT)){
        gallery_capture_press(ui,x,y);gallery_present_press(event->button.windowID,ui);
        ui->gallery_release_action=left?gallery_navigation_at(ui,x,y):0;
        if(ui->gallery_release_action)return 1;
    } else if(event->type==SDL_MOUSEBUTTONUP && event->button.button==SDL_BUTTON_LEFT && ui->gallery_release_action) {
        int action=ui->gallery_release_action;ui->gallery_release_action=0;
        if(ui->gallery_press_view!=ts_ui_gallery_view(ui) || action!=gallery_navigation_at(ui,x,y))return 1;
        release=*event;release.type=SDL_MOUSEBUTTONDOWN;event=&release;left=1;
    } else if(key)ui->gallery_release_action=0;
    if(ui->gallery_sequence_open)return gallery_sequence_event(event,device,a,ui,bank,c,x,y,mod);
    if(ui->mosaic_canvas_import_count) {
        int *selected=&ui->mosaic_canvas_import_selected,count=ui->mosaic_canvas_import_count;
        if((key && k==SDLK_ESCAPE) || (left && ts_ui_gallery_hit(TS_GALLERY_CLOSE,x,y))) {
            ui->mosaic_canvas_import_count=0;snprintf(ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status),"CANVAS IMPORT CANCELLED");return 1;
        }
        if(key && !event->key.repeat && (k==SDLK_UP || k==SDLK_DOWN)){*selected=(*selected+(k==SDLK_UP?-1:1)+count)%count;ui->mosaic_canvas_import_confirm=0;}
        if(left && y>=105 && y<265 && x>=126 && x<610){int index=(x>=370)*8+(y-105)/20;if(index<count){*selected=index;ui->mosaic_canvas_import_confirm=0;}}
        if(left && y>=273 && y<297 && x>=128 && x<598) {
            ui->mosaic_canvas_import_replace=x>=282;ui->mosaic_canvas_import_confirm=0;
        }
        if((key && !event->key.repeat && (k==SDLK_RETURN || k==SDLK_KP_ENTER)) || (left && ts_ui_gallery_hit(TS_GALLERY_ENTER,x,y))) {
            if(!mosaic_gallery_busy(a,ui,c)) {
                int replacing=ui->mosaic_canvas_import_replace,target=-1;
                for(int i=0;i<g->count;++i)if(g->canvas[i].id==ui->mosaic_canvas_import_target)target=i;
                if(ui->mosaic_gallery_fading)snprintf(ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status),"WAIT FOR THE CURRENT CROSSFADE");
                else if(!replacing && g->count>=TS_GALLERY_LIMIT)snprintf(ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status),"GALLERY FULL / CHOOSE REPLACE SELECTED");
                else if(replacing && target<0)snprintf(ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status),"DESTINATION CANVAS IS NO LONGER AVAILABLE");
                else {
                    TsMosaic *old=replacing?g->canvas[target].scene:NULL;int populated=0;
                    if(old)for(int i=0;i<TS_MOSAIC_EVENTS;++i)populated|=old->events[i].id!=0;
                    if(old && target==g->active && (old->playing || old->audition_id || (ts_mosaic_live_count(old) && !old->live_paused)))
                        snprintf(ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status),"STOP PLAYBACK, AUDITION AND LIVE LOOPS BEFORE REPLACING ACTIVE CANVAS");
                    else if(populated && !ui->mosaic_canvas_import_confirm) {
                        ui->mosaic_canvas_import_confirm=1;
                        snprintf(ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status),"REPLACE %02d %.47s? CLICK CONFIRM; EXISTING CARDS WILL BE REMOVED",target+1,g->canvas[target].name);
                    } else {ui->mosaic_canvas_import_pending=1;ui->file_busy=1;snprintf(ui->file_busy_label,sizeof(ui->file_busy_label),"IMPORTING CANVAS");}
                }
            }
        }
        return event->type==SDL_KEYDOWN || event->type==SDL_KEYUP || event->type==SDL_TEXTINPUT || event->type==SDL_MOUSEWHEEL ||
            event->type==SDL_MOUSEBUTTONDOWN || event->type==SDL_MOUSEBUTTONUP || event->type==SDL_MOUSEMOTION;
    }
    if(key && k==SDLK_ESCAPE) {
        if(ui->mosaic_gallery_rename){ui->mosaic_gallery_rename=0;SDL_StopTextInput();}
        else ui->mosaic_gallery_open=0;
        return 1;
    }
    if(left && x>=438 && x<598 && y>=349 && y<373 && !ui->mosaic_gallery_rename) {
        ui->gallery_sets.open=ui->gallery_sets.edit=ui->gallery_sets.confirm=0;
        ui->gallery_sequence_open=1;ui->gallery_sequence_selected=SDL_clamp(ui->gallery_sequence_selected,0,g->sequence.length-1);
        ui->gallery_sequence_page=ui->gallery_sequence_selected/16;
        if(device)SDL_LockAudioDevice(device);
        mosaic_gallery_snapshot(ui,g);
        if(device)SDL_UnlockAudioDevice(device);
        return 1;
    }
    if(key && !event->key.repeat && (mod&KMOD_CTRL) && k==SDLK_z && !ui->mosaic_gallery_rename) {
        mx_bind_mosaic(ui,c->pages);matrix_window.layout=&a->sister.matrix_layout;
        mx_undo(device,a,ui,c->pages,bank,(mod&KMOD_SHIFT)!=0);
        mosaic_gallery_snapshot(ui,g);snprintf(ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status),"%s",matrix_window.status);
        return 1;
    }
    int selected=ui->mosaic_gallery_selected;
    if(selected<0 || selected>=g->count)selected=ui->mosaic_gallery_selected=g->active;
    if(ui->mosaic_gallery_rename) {
        size_t n=strlen(ui->mosaic_gallery_name);
        if(event->type==SDL_TEXTINPUT)for(const unsigned char *p=(const unsigned char *)event->text.text;*p && n<47;++p)
            if(*p>=32 && *p<=126){ui->mosaic_gallery_name[n++]=(char)*p;ui->mosaic_gallery_name[n]=0;}
        if(key && k==SDLK_BACKSPACE && n)ui->mosaic_gallery_name[n-1]=0;
        if(key && k==SDLK_a && (mod&KMOD_CTRL))ui->mosaic_gallery_name[0]=0;
        if(key && (k==SDLK_RETURN || k==SDLK_KP_ENTER)) {
            if(mosaic_gallery_rename_movement(device,a,ui,c->pages,bank,selected,ui->mosaic_gallery_name)) {
                ui->mosaic_gallery_rename=0;SDL_StopTextInput();mosaic_gallery_snapshot(ui,g);
            }
        }
        return 1;
    }
    if(left && (ts_ui_gallery_hit(TS_GALLERY_IMPORT,x,y) || ts_ui_gallery_hit(TS_GALLERY_EXPORT,x,y))) {
        if(mosaic_gallery_busy(a,ui,c))return 1;
        int importing=ts_ui_gallery_hit(TS_GALLERY_IMPORT,x,y);
        ui->mosaic_gallery_open=0;
        browser_open(ui,importing?TS_BROWSER_IMPORT_CANVAS:TS_BROWSER_EXPORT_CANVAS);
        if(!importing) {
            char filename[64];size_t at=0;
            for(const unsigned char *p=(const unsigned char *)g->canvas[selected].name;*p && at<47;++p)
                filename[at++]=isalnum(*p) || *p==' ' || *p=='-' || *p=='_'?(char)*p:'_';
            if(!at)filename[at++]='C';memcpy(filename+at,".tsr",5);ts_browser_set_filename(&ui->browser,filename);
        }
        return 1;
    }
    if((key && !event->key.repeat && (mod&KMOD_ALT) && (k==SDLK_UP || k==SDLK_DOWN)) ||
       (left && (ts_ui_gallery_hit(TS_GALLERY_EARLIER,x,y) || ts_ui_gallery_hit(TS_GALLERY_LATER,x,y)))) {
        if(mosaic_gallery_busy(a,ui,c))return 1;
        int to=selected+(key?(k==SDLK_UP?-1:1):(ts_ui_gallery_hit(TS_GALLERY_EARLIER,x,y)?-1:1));
        if(device)SDL_LockAudioDevice(device);
        int ok=ts_gallery_move(g,selected,to,ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status));
        if(ok)ui->mosaic_gallery_selected=to;
        mosaic_gallery_snapshot(ui,g);
        if(device)SDL_UnlockAudioDevice(device);
        if(ok)snprintf(ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status),"MOVED TO POSITION %02d / PLAYBACK UNCHANGED",to+1);
        ui->mosaic_gallery_delete=0;matrix_window.dirty=1;return 1;
    }
    if(key && !event->key.repeat && (k==SDLK_UP || k==SDLK_DOWN)) {
        selected=(selected+(k==SDLK_UP?-1:1)+g->count)%g->count;
        ui->mosaic_gallery_selected=selected;ui->mosaic_gallery_delete=0;
    }
    if(left && y>=319 && y<335 && !ui->mosaic_gallery_rename) {
        if(x>=312 && x<378){ui->mosaic_gallery_pinned=!ui->mosaic_gallery_pinned;return 1;}
        if(x>=388 && x<472){movement_focus_fx(device,a,ui,c->pages,bank,selected);return 1;}
    }
    if(left && y>=105 && y<265 && x>=126 && x<610) {
        int col=x>=370,row=(y-105)/20;int index=col*8+row;
        if(index<g->count) {
            ui->mosaic_gallery_selected=index;ui->mosaic_gallery_delete=0;
            if(x>=126+col*244+212)movement_focus_fx(device,a,ui,c->pages,bank,index);
            else if(event->button.clicks==2 && mosaic_gallery_enter(device,a,ui,bank,c,index)) {
                ui->mosaic_gallery_open=ui->mosaic_gallery_pinned;
                SDL_Window *main=SDL_GetWindowFromID(gallery_main_window_id);
                if(main && matrix_window.visible)fx_return_mosaic(main,ui);
            }
        }
    }
    if((key && !event->key.repeat && (k==SDLK_RETURN || k==SDLK_KP_ENTER)) || (left && ts_ui_gallery_hit(TS_GALLERY_ENTER,x,y))) {
        if(mosaic_gallery_enter(device,a,ui,bank,c,ui->mosaic_gallery_selected)) {
            ui->mosaic_gallery_open=ui->mosaic_gallery_pinned;
            SDL_Window *main=SDL_GetWindowFromID(gallery_main_window_id);
            if(main && matrix_window.visible)fx_return_mosaic(main,ui);
        }
        return 1;
    }
    if(left && ts_ui_gallery_hit(TS_GALLERY_CLOSE,x,y)){ui->mosaic_gallery_open=0;return 1;}
    if(left && ts_ui_gallery_hit(TS_GALLERY_NEW,x,y)) {
        if(mosaic_gallery_busy(a,ui,c))return 1;
        TsMosaic *made=ts_mosaic_create();if(!made){snprintf(ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status),"NOT ENOUGH MEMORY FOR ANOTHER CANVAS");return 1;}
        if(device)SDL_LockAudioDevice(device);
        int ok=ts_gallery_append_prepared(g,made,ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status));
        if(ok)ui->mosaic_gallery_selected=g->count-1;
        mosaic_gallery_snapshot(ui,g);
        if(device)SDL_UnlockAudioDevice(device);
        if(!ok)ts_mosaic_free(made);
    }
    if(left && ts_ui_gallery_hit(TS_GALLERY_RENAME,x,y)) {
        ui->mosaic_gallery_rename=1;
        snprintf(ui->mosaic_gallery_name,48,"%s",g->canvas[selected].name);SDL_StartTextInput();
    }
    if(left && ts_ui_gallery_hit(TS_GALLERY_DELETE,x,y)) {
        if(mosaic_gallery_busy(a,ui,c))return 1;
        if(!ui->mosaic_gallery_delete){ui->mosaic_gallery_delete=1;snprintf(ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status),"CLICK DELETE AGAIN TO REMOVE THE SELECTED INACTIVE CANVAS");return 1;}
        TsMosaic *retired=NULL;
        if(device)SDL_LockAudioDevice(device);
        int ok=ts_gallery_detach(g,selected,&retired,ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status));
        if(ok)ui->mosaic_gallery_selected=g->active;
        mosaic_gallery_snapshot(ui,g);
        if(device)SDL_UnlockAudioDevice(device);
        ts_mosaic_free(retired);ui->mosaic_gallery_delete=0;
    }
    if(left && y>=273 && y<297 && x>=128 && x<275) {
        g->canvas[selected].entry=(g->canvas[selected].entry+1)%3;mosaic_gallery_snapshot(ui,g);
    }
    if((left && y>=273 && y<297 && x>=282 && x<425) || event->type==SDL_MOUSEWHEEL) {
        int delta=event->type==SDL_MOUSEWHEEL?(event->wheel.y<0?-1:1):1;
        if(x>=282 && x<425 && y>=273 && y<297)g->canvas[selected].marker=(g->canvas[selected].marker+delta+16)%16;
        else if(x>=438 && x<598 && y>=273 && y<297)g->fade_seconds=fmax(0,fmin(30,g->fade_seconds+delta*.25));
        mosaic_gallery_snapshot(ui,g);
    }
    if(left && y>=273 && y<297 && x>=438 && x<598) {
        g->fade_seconds=fmax(0,fmin(30,g->fade_seconds+(x<518?-.25:.25)));mosaic_gallery_snapshot(ui,g);
    }
    return event->type==SDL_KEYDOWN || event->type==SDL_KEYUP || event->type==SDL_TEXTINPUT || event->type==SDL_MOUSEWHEEL ||
        event->type==SDL_MOUSEBUTTONDOWN || event->type==SDL_MOUSEBUTTONUP || event->type==SDL_MOUSEMOTION;
}

#include "main_sdl_gallery_windows.inc"
