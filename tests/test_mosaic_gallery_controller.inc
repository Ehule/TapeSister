static void gallery_pointer(SDL_Window *window,SDL_AudioDeviceID device,AudioState *a,ExternalInputState *s,
    TsUiState *u,MosaicController *c,int x,int y)
{live_performance_click(window,device,a,s,u,&instrument,c,x,y);}
static void gallery_key(SDL_Window *window,SDL_AudioDeviceID device,AudioState *a,ExternalInputState *s,
    TsUiState *u,MosaicController *c,SDL_Keycode key,SDL_Keymod mod)
{live_performance_key(window,device,a,s,u,&instrument,c,key,1,mod);}
/* The browser must actually be painted after a Gallery button opens it.
   Compare its opaque dialog with the same browser over the ordinary canvas;
   inspecting browser.mode alone misses an invisible, input-owning dialog. */
static void gallery_browser_visible(TsUiState *u,const char *shot,const char *name)
{
    assert(u->mosaic_open && u->browser.mode!=TS_BROWSER_CLOSED);
    TsFramebuffer *actual=malloc(sizeof(*actual)),*reference=malloc(sizeof(*reference));assert(actual && reference);
    ts_ui_render(actual,u,&instrument);
    u->mosaic_open=0;ts_ui_render(reference,u,&instrument);u->mosaic_open=1;
    for(int y=34;y<376;++y)assert(!memcmp(actual->pixels+y*640+20,reference->pixels+y*640+20,600*sizeof(uint32_t)));
    free(actual);free(reference);
    assert(!main_waveform_detail_allowed(u));
    if(shot){char path[1200];snprintf(path,sizeof(path),"%s-%s-browser.ppm",shot,name);live_controller_screenshot_size(u,path,1280,800);}
}
static void test_mosaic_engine_stop(SDL_Window *window,SDL_AudioDeviceID device)
{
    AudioState *a=routing_audio(0);TsUiState *u=mosaic_record_ui_fixture(a);
    ExternalInputState *input=mosaic_record_input_fixture(a);MosaicController *c=calloc(1,sizeof(*c));assert(c);
    float output[512];audio_callback(a,(Uint8 *)output,sizeof(output));
    double position=a->mosaic->time;assert(position>0);
    gallery_key(window,device,a,input,u,c,SDLK_SPACE,KMOD_NONE);
    assert(!a->mosaic->playing && !a->engine_stopped);
    uint64_t frames=a->span_frames+a->chronological_frames;
    audio_callback(a,(Uint8 *)output,sizeof(output));assert(a->mosaic->time==position && a->span_frames+a->chronological_frames>frames);
    gallery_key(window,device,a,input,u,c,SDLK_ESCAPE,KMOD_NONE);
    assert(!a->engine_stopped && a->mosaic->time==position);

    /* Plain Backspace does not change playback, selection, or callback state,
       even when pressed repeatedly during playback. */
    uint64_t selected=a->mosaic->events[0].id;mosaic_select_only(u,selected);
    gallery_key(window,device,a,input,u,c,SDLK_SPACE,KMOD_NONE);
    assert(a->mosaic->playing && !a->engine_stopped);
    gallery_key(window,device,a,input,u,c,SDLK_BACKSPACE,KMOD_NONE);
    gallery_key(window,device,a,input,u,c,SDLK_BACKSPACE,KMOD_NONE);
    assert(ts_mosaic_find(a->mosaic,selected));
    assert(!a->engine_stopped && a->mosaic->playing && a->mosaic->time==position);
    frames=a->span_frames+a->chronological_frames;
    for(int i=0;i<3;++i)audio_callback(a,(Uint8 *)output,sizeof(output));
    assert(a->span_frames+a->chronological_frames>frames && a->mosaic->time>position);

    gallery_key(window,device,a,input,u,c,SDLK_BACKSPACE,KMOD_SHIFT);
    assert(a->engine_stopped && u->mosaic_engine_stopped && !a->mosaic->playing && a->mosaic->time==0);
    for(int i=0;i<3;++i)audio_callback(a,(Uint8 *)output,sizeof(output));
    assert(a->engine_stopped && a->engine_was_stopped && a->mosaic->time==0);
    gallery_key(window,device,a,input,u,c,SDLK_SPACE,KMOD_NONE);
    audio_callback(a,(Uint8 *)output,sizeof(output));assert(!a->engine_stopped && a->mosaic->playing && a->mosaic->time>0);

    /* The existing on-screen Stop remains local; panic is a separate chord. */
    position=a->mosaic->time;gallery_pointer(window,device,a,input,u,c,180,47);
    assert(!a->engine_stopped && !a->mosaic->playing && a->mosaic->time==position);
    gallery_key(window,device,a,input,u,c,SDLK_BACKSPACE,KMOD_SHIFT);
    assert(a->engine_stopped && a->mosaic->time==0);
    a->mosaic->playing=1; /* MIDI/automation transport starts resume the engine too. */
    audio_callback(a,(Uint8 *)output,sizeof(output));assert(!a->engine_stopped && a->mosaic->time>0);
    ts_external_recorder_free(&input->recorder);free(input);free(u);mosaic_controller_free(c);free(c);routing_free(a);
}
#include "test_gallery_sequence_controller.inc"
static void native_gallery_click(int index,int x,int y,SDL_AudioDeviceID device,AudioState *a,TsUiState *u,MosaicController *c)
{
    GalleryWindow *w=&gallery_windows[index];SDL_Rect crop=gallery_window_content(index);int width,height;
    SDL_GetWindowSize(w->window,&width,&height);SDL_Event e;SDL_zero(e);e.type=SDL_MOUSEBUTTONDOWN;
    e.button.windowID=w->id;e.button.button=SDL_BUTTON_LEFT;e.button.x=x*width/crop.w;e.button.y=y*height/(crop.h+32);
    assert(gallery_windows_event(&e,device,a,u,&instrument,c));
    e.type=SDL_MOUSEBUTTONUP;assert(gallery_windows_event(&e,device,a,u,&instrument,c));
}
static void native_gallery_editor_click(int index,int x,int y,SDL_AudioDeviceID device,AudioState *a,TsUiState *u,MosaicController *c)
{SDL_Rect crop=gallery_window_content(index);native_gallery_click(index,x-crop.x,y-crop.y+32,device,a,u,c);}
static void native_gallery_key(int index,SDL_Keycode key,SDL_AudioDeviceID device,AudioState *a,TsUiState *u,MosaicController *c)
{SDL_Event e;SDL_zero(e);e.type=SDL_KEYDOWN;e.key.windowID=gallery_windows[index].id;e.key.keysym.sym=key;assert(gallery_windows_event(&e,device,a,u,&instrument,c));}
static void test_native_gallery_windows(SDL_AudioDeviceID device,AudioState *a,TsUiState *u,MosaicController *c)
{
    TsMosaicGallery *g=c->pages->gallery;u->mosaic_gallery_open=1;u->gallery_sequence_open=0;mosaic_gallery_snapshot(u,g);
    gallery_windows_sync(u);assert(gallery_windows[0].visible && u->mosaic_gallery_detached && !ui_dialog_open(u));
    assert(SDL_GetWindowFlags(gallery_windows[0].window)&SDL_WINDOW_RESIZABLE);
    SDL_SetWindowSize(gallery_windows[0].window,1024,708);
    native_gallery_click(0,50,16,device,a,u,c);assert(gallery_windows[0].top);
    native_gallery_editor_click(0,500,360,device,a,u,c);
    uint32_t press=ts_theme_color(&u->palette,TS_THEME_MOSAIC,TS_COLOR_DATA2,0xff81cec8);
    assert(gallery_windows[0].frame->pixels[351*TS_UI_WIDTH+440]==press);
    assert(gallery_windows[1].visible && !gallery_windows[0].visible && u->gallery_sequence_open);
    const int sizes[][2]={{624,416},{1248,832},{1400,900}};
    for(int i=0;i<3;++i){SDL_SetWindowSize(gallery_windows[1].window,sizes[i][0],sizes[i][1]);int count=g->sequence.length;
        native_gallery_editor_click(1,40,326,device,a,u,c);assert(g->sequence.length==count+1);}
    native_gallery_editor_click(1,200,24,device,a,u,c);
    native_gallery_editor_click(1,371,24,device,a,u,c);assert(u->gallery_sets.open==2);
    native_gallery_editor_click(1,26,122,device,a,u,c);
    native_gallery_editor_click(1,122,72,device,a,u,c);
    assert(g->sequence.form.density[2]>=98);
    native_gallery_key(1,SDLK_ESCAPE,device,a,u,c);assert(u->gallery_sets.open==1);
    native_gallery_key(1,SDLK_ESCAPE,device,a,u,c);assert(!u->gallery_sets.open);
    native_gallery_editor_click(1,40,60,device,a,u,c);assert(g->player.running);
    int count=g->sequence.length;native_gallery_editor_click(1,40,326,device,a,u,c);assert(g->sequence.length==count+1 && g->player.running);
    native_gallery_key(1,SDLK_SPACE,device,a,u,c);assert(g->player.paused);
    native_gallery_editor_click(1,120,326,device,a,u,c);assert(g->sequence.length==count+2 && g->player.paused);
    native_gallery_click(1,50,16,device,a,u,c);assert(gallery_windows[1].top);
    native_gallery_click(1,275,16,device,a,u,c);assert(SDL_GetWindowFlags(gallery_windows[1].window)&SDL_WINDOW_FULLSCREEN);
    SDL_Event full;SDL_zero(full);full.type=SDL_KEYDOWN;full.key.windowID=gallery_windows[1].id;full.key.keysym.sym=SDLK_RETURN;full.key.keysym.mod=KMOD_ALT;
    assert(application_fullscreen_event(&full,NULL,NULL,u));assert(!(SDL_GetWindowFlags(gallery_windows[1].window)&SDL_WINDOW_FULLSCREEN));
    gallery_windows[1].painted=SDL_GetTicks()-40;gallery_windows_paint(u);
    const char *shot=getenv("TS_TEST_GALLERY_NATIVE");if(shot){int w,h;SDL_GetRendererOutputSize(gallery_windows[1].renderer,&w,&h);
        SDL_Surface *surface=SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_ARGB8888);assert(surface);
        assert(!SDL_RenderReadPixels(gallery_windows[1].renderer,NULL,SDL_PIXELFORMAT_ARGB8888,surface->pixels,surface->pitch));assert(!SDL_SaveBMP(surface,shot));SDL_FreeSurface(surface);}
    native_gallery_key(1,SDLK_ESCAPE,device,a,u,c);assert(gallery_windows[0].visible && !gallery_windows[1].visible && g->player.running);
    native_gallery_editor_click(0,520,87,device,a,u,c);assert(u->browser.mode==TS_BROWSER_IMPORT_CANVAS && !gallery_windows[0].visible);
    ts_browser_close(&u->browser);u->mosaic_gallery_open=1;gallery_windows_sync(u);assert(gallery_windows[0].visible);
    SDL_Event close;SDL_zero(close);close.type=SDL_WINDOWEVENT;close.window.windowID=gallery_windows[0].id;close.window.event=SDL_WINDOWEVENT_CLOSE;
    assert(gallery_windows_event(&close,device,a,u,&instrument,c));assert(!u->mosaic_gallery_open && !u->mosaic_gallery_detached && g->player.running);
    ts_gallery_sequence_stop(g);gallery_windows_close();
}
static void test_mosaic_gallery_controller(SDL_Window *window,SDL_AudioDeviceID device)
{
    SDL_SetWindowSize(window,640,400);
    test_mosaic_engine_stop(window,device);
    AudioState *a=routing_audio(0);TsUiState *u=mosaic_record_ui_fixture(a);
    ExternalInputState *s=mosaic_record_input_fixture(a);MosaicController *c=calloc(1,sizeof(*c));assert(c);
    TsSamplePages pages;char error[256];assert(ts_sample_pages_init(&pages,error,sizeof(error)));
    pages.mosaic=a->mosaic;assert(ts_sample_pages_enable_gallery(&pages,error,sizeof(error)));
    TsMosaicGallery *g=pages.gallery;a->gallery=g;u->mosaic_gallery=g;c->pages=&pages;
    g->fade_seconds=.1;u->mosaic_follow=0;u->mosaic_scroll=3;u->mosaic_xscroll=22;u->mosaic_scale=31;u->mosaic_hscale=1.2;
    TsMosaic *first=a->mosaic;
    TsMosaicEvent *bg=ts_mosaic_copy(first,first->events[0].id,0,150);assert(bg);bg->live=1;bg->live_order=-1;
    assert(ts_mosaic_live_launch(first,bg->id,0));
    mosaic_poll(device,u,&instrument,c);
    /* A held selected-source layer stays owned until physical key-up. */
    source_keys_click(window,device,a,s,u,&instrument,c,instrument.selected_slot,KMOD_NONE);
    gallery_pointer(window,device,a,s,u,c,TS_MOSAIC_SOURCE_KEYS_X+5,TS_MOSAIC_SOURCE_KEYS_Y+5);assert(u->mosaic_source_keys);
    gallery_key(window,device,a,s,u,c,SDLK_z,KMOD_NONE);assert(ts_performance_count(&a->mosaic_source_performance)>0);
    gallery_pointer(window,device,a,s,u,c,184,12);assert(u->mosaic_gallery_open && ts_ui_foreground_panel_open(u));
    /* The gap beside New is not a stretched, invisible New hit target. */
    gallery_pointer(window,device,a,s,u,c,184,327);assert(g->count==1 && !u->mosaic_gallery_rename);
    gallery_pointer(window,device,a,s,u,c,156,330);assert(g->count==2 && g->active==0 && u->mosaic_gallery_selected==1);
    /* Momentary feedback is visible even when a command has no latched state. */
    TsFramebuffer *feedback=malloc(sizeof(*feedback));assert(feedback);
    ts_ui_render_gallery(feedback,u);TsUiRect new_button=ts_ui_gallery_action(TS_GALLERY_NEW);
    int pixel=(new_button.y+2)*TS_UI_WIDTH+new_button.x+2;uint32_t pressed=feedback->pixels[pixel];
    assert(pressed==ts_theme_color(&u->palette,TS_THEME_MOSAIC,TS_COLOR_DATA2,0xff81cec8));
    u->gallery_press_at=SDL_GetTicks()-TS_GALLERY_PRESS_MS;mosaic_poll(device,u,&instrument,c);
    ts_ui_render_gallery(feedback,u);assert(!u->gallery_press_view && feedback->pixels[pixel]!=pressed);free(feedback);
    gallery_pointer(window,device,a,s,u,c,215,327);assert(u->mosaic_gallery_rename);
    gallery_key(window,device,a,s,u,c,SDLK_a,KMOD_CTRL);
    SDL_Event text;SDL_zero(text);text.type=SDL_TEXTINPUT;snprintf(text.text.text,sizeof(text.text.text),"Blue room");
    assert(live_performance_event(&text,window,device,a,s,u,&instrument,c));
    gallery_key(window,device,a,s,u,c,SDLK_RETURN,KMOD_NONE);
    assert(!u->mosaic_gallery_rename && !strcmp(g->canvas[1].name,"Blue room"));
    TsMosaic *second=g->canvas[1].scene;
    TsMosaicSource *source=ts_mosaic_source(second,&instrument.current,error,sizeof(error));assert(source);
    TsMosaicEvent *card=ts_mosaic_add(second,source,0,200);assert(card);card->live=1;card->duration=60;
    second->live_envelope=1;second->markers[3]=(TsMosaicMarker){.stored=1,.time=.5};
    mosaic_poll(device,u,&instrument,c);
    assert(!main_waveform_detail_allowed(u));
    TsUiLooperCircle hidden_circle={0};u->mosaic_live_open=1;
    assert(!ts_ui_mosaic_looper_circle(&hidden_circle,u,1280,800));
    ts_ui_mosaic_looper_circle_free(&hidden_circle);
    live_controller_screenshot_size(u,NULL,1637,947);u->mosaic_live_open=0;
    const char *shot=getenv("TS_TEST_GALLERY");if(shot){char path[1200];snprintf(path,sizeof(path),"%s-gallery.ppm",shot);live_controller_screenshot_size(u,path,1280,800);}
    u->mosaic_recording=1;gallery_pointer(window,device,a,s,u,c,511,327);
    assert(g->active==0 && u->mosaic_gallery_open && strstr(u->mosaic_gallery_status,"TAKE"));u->mosaic_recording=0;
    /* The actual file recorder remains active across the crossfade. */
    SisterWindow *rec=calloc(1,sizeof(*rec));assert(rec);ts_performance_recorder_init(&rec->performance_recorder);
    a->sister_file_recorder=&rec->performance_recorder;
    char folder[128],recorded[1200];snprintf(folder,sizeof(folder),"gallery-record-%lu",(unsigned long)SDL_GetTicks());SDL_setenv("TAPESISTER_CAPTURES",folder,1);
    assert(begin_file_capture(a,rec,48000,TS_SISTER_TAP_MIX,2));poll_file_capture_ui(u,rec);
    snprintf(recorded,sizeof(recorded),"%s",rec->performance_recorder.path);
    gallery_pointer(window,device,a,s,u,c,511,327);
    assert(!u->mosaic_gallery_open && g->active==1 && a->mosaic==second && u->mosaic==second && pages.mosaic==second);
    assert(g->outgoing==0 && second->time==0 && !u->mosaic_source_keys && ts_performance_count(&a->mosaic_source_performance)>0);
    float output[512];int callbacks=0;
    audio_callback(a,(Uint8 *)output,sizeof(output));++callbacks;
    assert(first->time>.1 && second->time>0 && second->live[0].elapsed>0);
    /* Mosaic and F11 controls reach both audible canvases during a fade. */
    mosaic_transport(device,a,u,0);double old_time=first->time,new_time=second->time;
    audio_callback(a,(Uint8 *)output,sizeof(output));++callbacks;
    assert(first->time==old_time && second->time==new_time);
    assert(performance_command_for(PERF_LOOPS,0,window,device,a,u,&pages,&instrument,NULL,48000));
    assert(first->live_paused && second->live_paused);
    assert(performance_command_for(PERF_LOOPS,1,window,device,a,u,&pages,&instrument,NULL,48000));
    mosaic_transport(device,a,u,0);assert(first->playing && second->playing);
    for(int i=0;i<24;++i){audio_callback(a,(Uint8 *)output,sizeof(output));++callbacks;}
    assert(g->outgoing<0 && first->live_paused && !first->playing);
    double parked=first->time,loop=first->live[bg-first->events].elapsed;
    for(int i=0;i<4;++i){audio_callback(a,(Uint8 *)output,sizeof(output));++callbacks;}
    assert(first->time==parked && first->live[bg-first->events].elapsed==loop);
    live_performance_key(window,device,a,s,u,&instrument,c,SDLK_z,0,KMOD_NONE);
    assert(!ts_performance_count(&a->mosaic_source_performance));
    gallery_key(window,device,a,s,u,c,SDLK_g,KMOD_CTRL);assert(u->mosaic_gallery_open);
    gallery_pointer(window,device,a,s,u,c,185,113);gallery_pointer(window,device,a,s,u,c,190,284);
    assert(g->canvas[0].entry==TS_GALLERY_RESUME);
    gallery_pointer(window,device,a,s,u,c,511,327);
    assert(g->active==0 && first->time==parked && first->live[bg-first->events].elapsed==loop);
    assert(u->mosaic_scroll==3 && u->mosaic_xscroll==22 && u->mosaic_scale==31 && u->mosaic_hscale==1.2);
    for(int i=0;i<24;++i){audio_callback(a,(Uint8 *)output,sizeof(output));++callbacks;}
    assert(g->outgoing<0 && first->time>parked);
    g->canvas[1].entry=TS_GALLERY_MARKER;g->canvas[1].marker=3;
    gallery_key(window,device,a,s,u,c,SDLK_PAGEDOWN,KMOD_CTRL);
    assert(g->active==1 && second->time==.5 && second->marker_active==4);
    for(int i=0;i<24;++i){audio_callback(a,(Uint8 *)output,sizeof(output));++callbacks;}
    assert(g->outgoing<0);
    /* Deletion confirmation cannot remove the active canvas. */
    gallery_key(window,device,a,s,u,c,SDLK_g,KMOD_CTRL);
    gallery_pointer(window,device,a,s,u,c,275,327);gallery_pointer(window,device,a,s,u,c,275,327);
    assert(g->count==2 && strstr(u->mosaic_gallery_status,"SWITCH AWAY"));
    mosaic_gallery_snapshot(u,g);
    if(shot){char path[1200];snprintf(path,sizeof(path),"%s-marker-entry.ppm",shot);live_controller_screenshot_size(u,path,1280,800);}
    gallery_key(window,device,a,s,u,c,SDLK_ESCAPE,KMOD_NONE);
    assert(ts_performance_recorder_state(&rec->performance_recorder)==TS_PERFORMANCE_FILE_RECORDING);
    ts_performance_recorder_request_stop(&rec->performance_recorder);
    SDL_WaitThread(rec->performance_writer,NULL);rec->performance_writer=NULL;poll_file_capture_ui(u,rec);
    TsSample captured={0};assert(ts_sample_load_wav(&captured,recorded,error,sizeof(error)));
    assert(captured.frames==(size_t)callbacks*256 && captured.channels==2);
    double energy=0;for(size_t i=0;i<captured.frames*2;++i)energy+=fabsf(captured.data[i]);assert(energy>1);
    ts_sample_free(&captured);ts_performance_recorder_free(&rec->performance_recorder);free(rec);a->sister_file_recorder=NULL;
    remove(recorded);SDL_setenv("TAPESISTER_CAPTURES","",1);
    /* Real Gallery buttons and browser/pending-file pipeline: export a page,
       then import it without changing the running canvas, banks or effects. */
    uint64_t scene_hash=ts_mosaic_hash(second),bank_hash=ts_sample_hash(&instrument.current);
    TsSisterParameters parameters=a->sister.parameters;char project_path[1024];strcpy(project_path,u->project_path);
    char directory[128];snprintf(directory,sizeof(directory),"canvas-transfer-ui-%llu",(unsigned long long)SDL_GetPerformanceCounter());
#ifdef _WIN32
    assert(!_mkdir(directory));
#else
    assert(!mkdir(directory,0700));
#endif
    gallery_key(window,device,a,s,u,c,SDLK_g,KMOD_CTRL);
    gallery_pointer(window,device,a,s,u,c,550,90);assert(u->browser.mode==TS_BROWSER_EXPORT_CANVAS && !u->mosaic_gallery_open);
    ui_sync_dialog_workspaces(u);assert(u->mosaic_open);gallery_browser_visible(u,shot,"export");
    snprintf(u->browser.directory,sizeof(u->browser.directory),"%s",directory);ts_browser_set_filename(&u->browser,"Room.tsr");
    PendingFileOperation pending={0};
    browser_action(device,a,u,&instrument,NULL,&pages,NULL,0,&pending,0);assert(pending.active && u->file_busy);
    run_pending_file_operation(device,a,u,&instrument,NULL,NULL,&pages,NULL,0,&pending,c);
    assert(!u->file_busy && u->mosaic_gallery_open && strstr(u->status,"EXPORTED CANVAS"));
    assert(a->mosaic==second && !strcmp(project_path,u->project_path));
    gallery_pointer(window,device,a,s,u,c,520,87);assert(u->browser.mode==TS_BROWSER_IMPORT_CANVAS);
    ui_sync_dialog_workspaces(u);gallery_browser_visible(u,shot,"import");
    snprintf(u->browser.directory,sizeof(u->browser.directory),"%s/Room",directory);assert(ts_browser_refresh(&u->browser));
    int found=-1;for(int i=0;i<u->browser.entry_count;++i)if(!strcmp(u->browser.entries[i].name,"Room.tsr"))found=i;
    assert(found>=0);ts_browser_select(&u->browser,found);
    browser_action(device,a,u,&instrument,NULL,&pages,NULL,0,&pending,0);assert(pending.active);
    run_pending_file_operation(device,a,u,&instrument,NULL,NULL,&pages,NULL,0,&pending,c);
    assert(u->mosaic_gallery_open && u->mosaic_canvas_import_count==1 && g->count==2);
    if(shot){char path[1200];snprintf(path,sizeof(path),"%s-import.ppm",shot);live_controller_screenshot_size(u,path,1280,800);}
    gallery_pointer(window,device,a,s,u,c,511,327);assert(u->mosaic_canvas_import_pending && u->file_busy);
    mosaic_canvas_queue_import(u,&pending);assert(pending.active && !pending.presented);
    run_pending_file_operation(device,a,u,&instrument,NULL,NULL,&pages,NULL,0,&pending,c);
    assert(!u->file_busy && !u->mosaic_canvas_import_count && g->count==3 && g->active==1);
    assert(ts_mosaic_hash(g->canvas[2].scene)==scene_hash && !strcmp(g->canvas[2].name,"Blue room"));
    assert(ts_sample_hash(&instrument.current)==bank_hash && !memcmp(&parameters,&a->sister.parameters,sizeof(parameters)));
    assert(a->mosaic==second && !strcmp(project_path,u->project_path));
    assert(g->canvas[2].entry==TS_GALLERY_MARKER && g->canvas[2].marker==3);
    gallery_pointer(window,device,a,s,u,c,190,284);assert(g->canvas[2].entry==TS_GALLERY_START && g->canvas[1].entry==TS_GALLERY_MARKER);
    gallery_pointer(window,device,a,s,u,c,511,327);assert(g->active==2 && !u->mosaic_gallery_open);
    for(int i=0;i<24;++i)audio_callback(a,(Uint8 *)output,sizeof(output));
    assert(g->outgoing<0 && a->mosaic==g->canvas[2].scene && a->mosaic->time>0 && ts_mosaic_live_count(a->mosaic)>0);
    /* Moving the active page preserves its scene, time, identity and view. */
    gallery_key(window,device,a,s,u,c,SDLK_g,KMOD_CTRL);
    TsMosaic *playing=a->mosaic;uint64_t playing_id=g->canvas[2].id;double time=playing->time;
    gallery_key(window,device,a,s,u,c,SDLK_UP,KMOD_ALT);
    assert(g->active==1 && g->canvas[1].id==playing_id && a->mosaic==playing && playing->time==time);
    gallery_pointer(window,device,a,s,u,c,248,358);
    assert(g->active==2 && g->canvas[2].id==playing_id && playing->time==time);
    /* A full Gallery still opens import, and an empty selected slot can be
       overwritten without appending or disturbing the active transport. */
    while(g->count<TS_GALLERY_LIMIT)assert(ts_gallery_add(g,error,sizeof(error)));
    u->mosaic_gallery_selected=3;mosaic_gallery_snapshot(u,g);
    uint64_t empty_id=g->canvas[3].id;char saved_import[1024];strcpy(saved_import,u->mosaic_canvas_import_path);
    gallery_pointer(window,device,a,s,u,c,520,87);assert(u->browser.mode==TS_BROWSER_IMPORT_CANVAS);
    pending=(PendingFileOperation){.active=1,.mode=TS_BROWSER_IMPORT_CANVAS};strcpy(pending.path,saved_import);
    run_pending_file_operation(device,a,u,&instrument,NULL,NULL,&pages,NULL,0,&pending,c);
    assert(u->mosaic_canvas_import_count==1 && u->mosaic_canvas_import_target==empty_id);
    gallery_pointer(window,device,a,s,u,c,511,327);
    assert(!u->mosaic_canvas_import_pending && strstr(u->mosaic_gallery_status,"FULL"));
    gallery_pointer(window,device,a,s,u,c,400,284);assert(u->mosaic_canvas_import_replace);
    gallery_pointer(window,device,a,s,u,c,511,327);assert(u->mosaic_canvas_import_pending);
    mosaic_canvas_queue_import(u,&pending);run_pending_file_operation(device,a,u,&instrument,NULL,NULL,&pages,NULL,0,&pending,c);
    assert(g->count==16 && g->active==2 && g->canvas[3].id!=empty_id && u->mosaic_gallery_selected==3);
    assert(ts_mosaic_hash(g->canvas[3].scene)==scene_hash && a->mosaic==playing && playing->time==time);
    /* Populated active replacement first refuses playback, then requires a
       second confirmation, rebinds UI/audio and clears stale source pins. */
    u->mosaic_gallery_selected=2;
    pending=(PendingFileOperation){.active=1,.mode=TS_BROWSER_IMPORT_CANVAS};strcpy(pending.path,saved_import);
    run_pending_file_operation(device,a,u,&instrument,NULL,NULL,&pages,NULL,0,&pending,c);
    gallery_pointer(window,device,a,s,u,c,400,284);gallery_pointer(window,device,a,s,u,c,511,327);
    assert(!u->mosaic_canvas_import_pending && strstr(u->mosaic_gallery_status,"STOP"));
    playing->playing=0;playing->live_paused=1;
    gallery_pointer(window,device,a,s,u,c,511,327);assert(u->mosaic_canvas_import_confirm && !u->mosaic_canvas_import_pending);
    gallery_pointer(window,device,a,s,u,c,511,327);assert(u->mosaic_canvas_import_pending);
    mosaic_canvas_queue_import(u,&pending);run_pending_file_operation(device,a,u,&instrument,NULL,NULL,&pages,NULL,0,&pending,c);
    assert(g->active==2 && g->count==16 && g->canvas[2].id!=playing_id);
    assert(a->mosaic==g->canvas[2].scene && a->mosaic!=playing && u->mosaic==a->mosaic && pages.mosaic==a->mosaic);
    assert(ts_mosaic_hash(a->mosaic)==scene_hash && !a->mosaic->playing && !c->clipboard && !u->mosaic_source_keys);
    mosaic_poll(device,u,&instrument,c);audio_callback(a,(Uint8 *)output,sizeof(output));
    if(shot){char path[1200];snprintf(path,sizeof(path),"%s-reordered.ppm",shot);live_controller_screenshot_size(u,path,1280,800);}
    test_gallery_sequence_controls(window,device,a,s,u,c,shot);
    test_native_gallery_windows(device,a,u,c);
    matrix_history_clear();matrix_window.gallery=NULL;matrix_window.mosaic=NULL;matrix_window.layout=NULL;
    mosaic_controller_free(c);free(c);ts_external_recorder_free(&s->recorder);free(s);free(u);
    a->gallery=NULL;a->mosaic=ts_sample_pages_mosaic_root(&pages);ts_sample_pages_free(&pages);routing_free(a);
}
