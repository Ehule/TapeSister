static void test_gallery_sequence_controls(SDL_Window *window,SDL_AudioDeviceID device,AudioState *a,
    ExternalInputState *input,TsUiState *u,MosaicController *c,const char *shot)
{
    TsMosaicGallery *g=c->pages->gallery;char error[160];
    TsMosaic *m=ts_gallery_active(g);m->playing=0;
    ts_gallery_sequence_default(&g->sequence,g->canvas[g->active].id);
    m->markers[2]=(TsMosaicMarker){.stored=1,.time=.1};
    m->markers[3]=(TsMosaicMarker){.stored=1,.time=.2};
    g->sequence.step[0]=(TsGalleryStep){.canvas_id=g->canvas[g->active].id,.in_marker=2,.out_marker=3,.fade_seconds=.02,.repeats=2};
    u->mosaic_gallery_open=1;u->mosaic_canvas_import_count=0;u->mosaic_gallery_rename=0;
    gallery_pointer(window,device,a,input,u,c,510,360);assert(u->gallery_sequence_open);
    /* The same editor handles audition, named copies and recall. */
    gallery_pointer(window,device,a,input,u,c,200,26);assert(u->gallery_sets.open);
    gallery_pointer(window,device,a,input,u,c,370,84);assert(u->gallery_sets.edit==TS_SET_LENGTH);
    SDL_Event entry={0};entry.type=SDL_TEXTINPUT;strcpy(entry.text.text,"0:00.100");
    gallery_sequence_event(&entry,device,a,u,&instrument,c,0,0,KMOD_NONE);
    gallery_key(window,device,a,input,u,c,SDLK_RETURN,KMOD_NONE);
    assert(fabs(u->gallery_sets.shuffle.seconds-.1)<1e-8);
    gallery_pointer(window,device,a,input,u,c,530,114);assert(u->gallery_sets.variable);
    gallery_pointer(window,device,a,input,u,c,380,166);assert(u->gallery_sets.shuffle.pin_first);
    for(int j=0;j<2;++j)gallery_pointer(window,device,a,input,u,c,160,235);
    gallery_pointer(window,device,a,input,u,c,473,235);
    assert(u->gallery_sets.shuffle.in_mode==TS_GALLERY_MARKERS_ONLY);
    assert(u->gallery_sets.shuffle.out_mode==TS_GALLERY_MARKER_AWARE);
    gallery_pointer(window,device,a,input,u,c,530,202);assert(g->preview && g->set_count==1);
    assert(g->sequence.step[0].in_marker>=0 && fabs(u->gallery_sets.duration-.1)<1e-7);
    gallery_pointer(window,device,a,input,u,c,473,235);
    assert(u->gallery_sets.shuffle.out_mode==TS_GALLERY_MARKERS_ONLY);
    gallery_pointer(window,device,a,input,u,c,530,202);
    assert(g->sequence.step[0].in_marker>=0 && g->sequence.step[0].out_marker>=0);
    gallery_pointer(window,device,a,input,u,c,44,304);assert(g->player.running);
    gallery_pointer(window,device,a,input,u,c,44,304);assert(!g->player.running);
    gallery_pointer(window,device,a,input,u,c,200,304);assert(u->gallery_sets.edit==TS_SET_KEEP);
    strcpy(entry.text.text,"Friday");
    gallery_sequence_event(&entry,device,a,u,&instrument,c,0,0,KMOD_NONE);
    gallery_key(window,device,a,input,u,c,SDLK_RETURN,KMOD_NONE);
    assert(!g->preview && g->set_count==2 && !strcmp(g->sets[1].name,"Friday"));
    gallery_pointer(window,device,a,input,u,c,210,84);assert(g->set_index==0 && g->sequence.step[0].in_marker==2);
    gallery_key(window,device,a,input,u,c,SDLK_ESCAPE,KMOD_NONE);assert(!u->gallery_sets.open && u->gallery_sequence_open);
    gallery_pointer(window,device,a,input,u,c,120,326);assert(g->sequence.length==2 && u->gallery_sequence_selected==1);
    /* Edit a form in the fixed-size overlay. The source stays audible until
       preview is requested. Close the form during playback and return. */
#define FORM_CLICK(X,Y) gallery_pointer(window,device,a,input,u,c,X,Y)
    FORM_CLICK(200,26);FORM_CLICK(370,24);assert(u->gallery_sets.open==2);
    FORM_CLICK(30,250);FORM_CLICK(300,250);FORM_CLICK(540,250);
    assert(g->sequence.step[0].role==(TS_FORM_MEMORY|TS_FORM_PIN));
    FORM_CLICK(220,250);FORM_CLICK(416,250);
    assert(g->sequence.step[1].role==TS_FORM_RETURN);
    FORM_CLICK(75,72);assert(g->sequence.form.density[1]==100);
    FORM_CLICK(470,110);assert(g->sequence.form.max_cards==5);
    FORM_CLICK(100,281);assert(g->sequence.form.seed==2);
    for(int j=0;j<TS_FORM_POINTS;j++)FORM_CLICK(26+j*48,160);
    assert(g->sequence.form.recurrence[0]==100 && g->sequence.form.recurrence[8]==100);
    if(shot){
        char path[1200];snprintf(path,sizeof path,"%s-form.ppm",shot);
        live_controller_screenshot_size(u,path,1280,800);
    }
    FORM_CLICK(206,312);assert(g->preview && g->sequence.step[1].returned==1);
    FORM_CLICK(40,312);assert(g->player.running);
    gallery_key(window,device,a,input,u,c,SDLK_ESCAPE,KMOD_NONE);
    assert(u->gallery_sets.open==1 && g->player.running);
    FORM_CLICK(370,24);FORM_CLICK(40,312);assert(!g->player.running);
    FORM_CLICK(206,312);assert(!g->preview && g->sequence.step[1].out_marker==3);
    FORM_CLICK(206,312);FORM_CLICK(355,312);
    assert(u->gallery_sets.edit==TS_SET_KEEP && g->preview);
    strcpy(entry.text.text,"Night");
    gallery_sequence_event(&entry,device,a,u,&instrument,c,0,0,KMOD_NONE);
    gallery_key(window,device,a,input,u,c,SDLK_RETURN,KMOD_NONE);
    assert(!g->preview && g->set_count==3 && g->sequence.form.mode==TS_FORM_TAKE);
    FORM_CLICK(175,85);assert(g->sequence.form.mode==TS_FORM_PLAN);
    FORM_CLICK(52,26);assert(!u->gallery_sets.open);
    FORM_CLICK(184,90);assert(u->gallery_sequence_selected==1);
#undef FORM_CLICK
    gallery_pointer(window,device,a,input,u,c,170,58);assert(g->sequence.loop);
    /* Enter an exact timestamp through the actual text-edit handler. */
    SDL_Event e={0};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_RIGHT;
    assert(gallery_sequence_event(&e,device,a,u,&instrument,c,460,265,KMOD_NONE));assert(u->gallery_sequence_edit==2);
    e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_a;
    gallery_sequence_event(&e,device,a,u,&instrument,c,0,0,KMOD_CTRL);
    e.type=SDL_TEXTINPUT;strcpy(e.text.text,"0:00.300");gallery_sequence_event(&e,device,a,u,&instrument,c,0,0,KMOD_NONE);
    e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_RETURN;gallery_sequence_event(&e,device,a,u,&instrument,c,0,0,KMOD_NONE);
    assert(!u->gallery_sequence_edit && g->sequence.step[1].out_marker==-1 && g->sequence.step[1].out_seconds==.3);
    gallery_pointer(window,device,a,input,u,c,30,90);assert(u->gallery_sequence_selected==0);
    gallery_pointer(window,device,a,input,u,c,40,58);assert(g->player.running && g->player.step==0 && !a->engine_stopped);
    /* Every arrangement button works while playing, preserving the visit. */
    double initial_time=ts_gallery_active(g)->time;
    gallery_pointer(window,device,a,input,u,c,40,326);assert(g->sequence.length==3 && u->gallery_sequence_selected==2 && g->player.running);
    gallery_pointer(window,device,a,input,u,c,185,90);assert(u->gallery_sequence_selected==1);
    gallery_pointer(window,device,a,input,u,c,490,295);assert(g->player.queued==1);
    gallery_pointer(window,device,a,input,u,c,30,90);
    gallery_pointer(window,device,a,input,u,c,120,326);assert(g->sequence.length==4 && g->player.step==0 && g->player.queued==2);
    gallery_pointer(window,device,a,input,u,c,280,326);assert(g->player.step==1 && u->gallery_sequence_selected==0);
    gallery_pointer(window,device,a,input,u,c,375,326);assert(g->player.step==0 && u->gallery_sequence_selected==1);
    gallery_pointer(window,device,a,input,u,c,200,326);assert(g->sequence.length==3 && g->player.queued==1);
    gallery_pointer(window,device,a,input,u,c,335,90);
    gallery_pointer(window,device,a,input,u,c,200,326);assert(g->sequence.length==2 && g->player.running && g->player.step==0);
    assert(ts_gallery_active(g)->time==initial_time && g->player.current.repeats==2);
    g->player.queued=-1;
    /* Selection is editing, never an implicit launch. */
    gallery_pointer(window,device,a,input,u,c,185,90);assert(u->gallery_sequence_selected==1 && g->player.step==0);
    float output[512*2];
    for(int i=0;i<9;++i)audio_callback(a,(Uint8 *)output,sizeof(output));
    assert(g->player.visit==2 && g->spare_active);
    gallery_key(window,device,a,input,u,c,SDLK_SPACE,KMOD_NONE);assert(g->player.paused);
    double time=ts_gallery_active(g)->time,old=ts_gallery_outgoing(g)->time;
    gallery_pointer(window,device,a,input,u,c,120,326);assert(g->sequence.length==3 && g->player.paused);
    gallery_pointer(window,device,a,input,u,c,200,326);assert(g->sequence.length==2 && g->player.paused && g->spare_active);
    audio_callback(a,(Uint8 *)output,sizeof(output));assert(ts_gallery_active(g)->time==time && ts_gallery_outgoing(g)->time==old);
    gallery_key(window,device,a,input,u,c,SDLK_SPACE,KMOD_NONE);assert(!g->player.paused);
    for(int i=0;i<11;++i)audio_callback(a,(Uint8 *)output,sizeof(output));
    assert(g->player.step==1);
    gallery_pointer(window,device,a,input,u,c,490,295);assert(g->player.queued==1);
    mosaic_poll(device,u,&instrument,c);
    if(shot) {
        char path[1200];snprintf(path,sizeof(path),"%s-sequencer.ppm",shot);
        live_controller_screenshot_size(u,path,1280,800);
    }
    gallery_key(window,device,a,input,u,c,SDLK_ESCAPE,KMOD_NONE);assert(!u->gallery_sequence_open && u->mosaic_gallery_open && g->player.running);
    gallery_key(window,device,a,input,u,c,SDLK_ESCAPE,KMOD_NONE);assert(!u->mosaic_gallery_open && g->player.running);
    mosaic_transport(device,a,u,0);assert(g->player.paused);mosaic_transport(device,a,u,0);assert(!g->player.paused);
    mosaic_transport(device,a,u,2);
    assert(!g->player.running && !ts_gallery_active(g)->playing && !a->engine_stopped);
    /* Audio switches independently of UI polling, then the editor follows. */
    int next=(g->active+1)%g->count;
    g->sequence.step[0]=(TsGalleryStep){.canvas_id=g->canvas[g->active].id,.in_marker=-1,.out_marker=-1,.out_seconds=.01,.repeats=1};
    g->sequence.step[1]=(TsGalleryStep){.canvas_id=g->canvas[next].id,.in_marker=-1,.out_marker=-1,.out_seconds=.05,.repeats=1};
    assert(gallery_sequence_start(device,a,u,&instrument,c,0));
    audio_callback(a,(Uint8 *)output,sizeof(output));assert(g->active==next && a->mosaic==ts_gallery_active(g) && u->mosaic!=a->mosaic);
    gallery_sequence_follow(device,a,u,&instrument,c);assert(u->mosaic==a->mosaic && c->pages->mosaic==a->mosaic);
    ts_gallery_sequence_stop(g);u->mosaic_gallery_open=u->gallery_sequence_open=0;
    (void)error;
}
