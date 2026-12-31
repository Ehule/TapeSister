/* Start with the capture device closed, no hardware-row cable and no
   injected duplex block. Exercise the same ownership poll as the UI. */
static void test_input_card_capture(void)
{
    AudioState *a=routing_audio(0);
    ExternalInputState *input=calloc(1,sizeof(*input));assert(input);
    ts_input_ownership_init(&input->ownership);ts_input_monitor_init(&input->monitor);
    ts_input_activity_init(&input->activity);ts_performance_inputs_init(&input->performance);
    ts_loop_capture_init(&input->loop_capture);ts_external_recorder_init(&input->recorder);
    atomic_init(&input->record_source,TS_RECORD_SOURCE_EXT);
    atomic_init(&input->direct_monitor,0);atomic_init(&input->loop_tap,-1);
    input->insert=&a->sister.insert;input->range=(TsAudioChannelRange){1,0};
    SDL_AudioDeviceID device=0;
    TsMatrixControls controls;ts_matrix_default(&controls);controls.enabled=1;
    assert(ts_matrix_set(&a->sister.matrix,&controls,48000));
    TsMosaic *m=a->mosaic;m->playing=0;
    TsMosaicEvent *tiles=ts_mosaic_add(m,ts_mosaic_input_source(m,TS_MOSAIC_TILES,2),0,0);
    TsMosaicEvent *loop=ts_mosaic_add(m,ts_mosaic_input_source(m,TS_MOSAIC_CARD,2),0,0);
    loop->routing.donor=m->events[0].id;
    tiles->output_route.matrix_gain[TS_MATRIX_MAIN]=loop->output_route.matrix_gain[TS_MATRIX_MAIN]=1000;
    TsMosaicEvent *card=ts_mosaic_add(m,ts_mosaic_input_source(m,1,2),10,0);
    sync_sister_ext_consumer(&device,a,input,&ui,NULL);
    assert(!device && !input->ownership.requests);
    card->output_route.matrix_gain[TS_MATRIX_MAIN]=1000;
    sync_sister_ext_consumer(&device,a,input,&ui,NULL);
    assert(device && input->ownership.available && input->channels>=2);
    assert(input->ownership.requests==TS_INPUT_CONSUMER_MOSAIC);
    assert(!ts_input_monitor_enabled(&input->monitor) && !atomic_load(&input->direct_monitor));
    /* Drive the host's separate capture and playback callbacks. Feed the
       same stereo signal through a gap and D, with monitoring still off. */
    SDL_AudioDeviceID opened=device;
    SDL_PauseAudioDevice(device,1);
    int channels=input->channels;
    float *in=calloc(256*channels,sizeof(*in)),out[2*256];assert(in);
    for(int i=0;i<256;++i){in[i*channels]=.1f;in[i*channels+1]=-.05f;}
    a->output_device_channels=2;a->mixer.program_gain=m->gain=1;
    m->events[0].muted=tiles->muted=loop->muted=1;
    for(int on=0;on<=1;++on){
        ts_mosaic_seek(m,on?10.1:4);m->playing=1;
        for(int i=0;i<12;++i){
            external_input_callback(input,(Uint8 *)in,256*channels*sizeof(float));
            audio_callback(a,(Uint8 *)out,sizeof(out));
        }
        if(on)assert(out[510]>.01f && out[511]<-.005f);
        else assert(!out[510] && !out[511]);
    }
    free(in);card->muted=1;
    sync_sister_ext_consumer(&device,a,input,&ui,NULL);
    assert(device==opened && input->ownership.available);
    /* Hand off to a previous project's plain input cable and back. */
    card->output_route.matrix_gain[TS_MATRIX_MAIN]=0;
    controls.row[ts_matrix_input_row(0)].matrix_gain[TS_MATRIX_MAIN]=1000;
    assert(ts_matrix_set(&a->sister.matrix,&controls,48000));
    sync_sister_ext_consumer(&device,a,input,&ui,NULL);
    assert(device==opened && input->ownership.requests==TS_INPUT_CONSUMER_SISTER_EXT);
    controls.row[ts_matrix_input_row(0)].matrix_gain[TS_MATRIX_MAIN]=0;
    assert(ts_matrix_set(&a->sister.matrix,&controls,48000));
    card->output_route.matrix_gain[TS_MATRIX_MAIN]=1000;
    sync_sister_ext_consumer(&device,a,input,&ui,NULL);
    assert(device==opened && input->ownership.requests==TS_INPUT_CONSUMER_MOSAIC);
    assert(!ts_input_monitor_enabled(&input->monitor));
    ts_mosaic_delete(m,card->id);
    sync_sister_ext_consumer(&device,a,input,&ui,NULL);
    assert(!device && !input->ownership.requests);
    /* Even an upcoming movement can require a different input pair. */
    char error[160];
    TsMosaic *later=ts_mosaic_create();assert(later);
    a->gallery=ts_gallery_create(m);assert(a->gallery);
    assert(ts_gallery_append_prepared(a->gallery,later,error,sizeof(error)));
    card=ts_mosaic_add(later,ts_mosaic_input_source(later,5,2),0,0);assert(card);
    card->output_route.matrix_gain[TS_MATRIX_MAIN]=1000;
    controls.enabled=0;assert(ts_matrix_set(&a->sister.matrix,&controls,48000));
    sync_sister_ext_consumer(&device,a,input,&ui,NULL);
    assert(!device);
    controls.enabled=1;assert(ts_matrix_set(&a->sister.matrix,&controls,48000));
    sync_sister_ext_consumer(&device,a,input,&ui,NULL);
    assert(device && input->ownership.requests==TS_INPUT_CONSUMER_MOSAIC);
    external_input_request(input,TS_INPUT_CONSUMER_PERFORMANCE,1);
    card->output_route.matrix_gain[TS_MATRIX_MAIN]=0;
    sync_sister_ext_consumer(&device,a,input,&ui,NULL);
    assert(device && input->ownership.requests==TS_INPUT_CONSUMER_PERFORMANCE);
    external_input_request(input,TS_INPUT_CONSUMER_PERFORMANCE,0);
    assert(sync_external_input_consumers(&device,a,input,&ui.config,error,sizeof(error)) && !device);
    ts_gallery_free(a->gallery);a->gallery=NULL;ts_capture_userdata=NULL;
    ts_loop_capture_free(&input->loop_capture);ts_external_recorder_free(&input->recorder);
    free(input);routing_free(a);
}

/* Compare the real host callback with and without span batching. The always-on
   hardware row on OUT 7/8 is an independent reference for every input frame. */
static void test_input_callback(TsMosaic *scene,int chronological,int post)
{
    AudioState *a=routing_audio(0);ts_mosaic_free(a->mosaic);a->mosaic=scene;
    a->output_device_channels=8;a->force_chronological=chronological;
    TsMatrixControls controls;ts_matrix_default(&controls);controls.enabled=1;
    controls.row[ts_matrix_input_row(0)].matrix_gain[ts_matrix_output_destination(3)]=1000;
    if(post)for(int i=0;i<2;++i){
        assert(ts_matrix_effect_add(&controls,TS_MATRIX_FX_PEDALBOARD)==i);
        assert(ts_fx_connect(&controls,ts_fx_port(i),ts_matrix_output_destination(i+1),1000)==1);
    }
    if(post)assert(ts_matrix_effects_restore(&a->sister.matrix_effects,&controls,48000));
    assert(ts_matrix_set(&a->sister.matrix,&controls,48000));
    a->mixer.program_gain=1;
    scene->gain=1;scene->playing=1;
    TsMosaicEvent *first=&scene->events[0],*second=&scene->events[1];
    first->start=0;first->duration=.15;second->start=.05;second->duration=.15;
    for(int i=0;i<2;++i){
        TsMosaicEvent *e=&scene->events[i];
        e->output_route=(TsSourceRoute){.matrix_enabled=TS_ROUTE_MATRIX};
        e->output_route.matrix_gain[post?ts_fx_port(i):ts_matrix_output_destination(i+1)]=1000;
        e->routing=(TsMosaicRouting){.post=post};++e->revision;
    }
    ts_mosaic_seek(scene,0);
    float input[2*127],out[8*127];double energy[2]={0};
    for(int block=0;block<90;++block){
        for(int i=0;i<127;++i){
            int n=block*127+i;
            input[2*i]=.13f+.02f*sinf(n*.07f);
            input[2*i+1]=-.08f+.01f*cosf(n*.13f);
        }
        ts_insert_duplex_block(&a->sister.insert,1,input,127,2);
        audio_callback(a,(Uint8 *)out,sizeof(out));
        assert(a->sister.insert.duplex_position==127);
        for(int i=0;i<127;++i){
            int n=block*127+i;
            if(n<1200)continue;
            const float *f=out+8*i;
            assert(!f[0] && !f[1]);
            for(int side=0;side<2;++side){
                float raw=f[6+side],x=f[2+side],y=f[4+side];
                assert(fabsf(raw-input[2*i+side]*a->sister.master_output_gain.current)<1e-5f);
                if(n<9400){
                    float t=fmaxf(0,fminf(1,(n-2400)/4800.f));
                    assert(fabsf(x-raw*(1-t))<.0002f && fabsf(y-raw*t)<.0002f);
                    energy[0]+=fabs(x);energy[1]+=fabs(y);
                }else if(n>9800)assert(!x && !y);
            }
        }
    }
    assert(energy[0]>100 && energy[1]>100 && !scene->playing);
    if(!chronological)assert(a->span_frames>100);
    a->mosaic=NULL;routing_free(a);
}
/* Exercise the real Live Tile Bus. Unpatched windows leave the ordinary
   path alone. A patched one takes the bus for the score, including gaps. */
static void test_tile_routing(int powered)
{
    AudioState *a=routing_audio(powered);a->output_device_channels=6;
    TsMosaic *m=a->mosaic;m->events[0].muted=1;m->gain=1;
    TsMatrixControls controls;ts_matrix_default(&controls);controls.enabled=1;
    controls.row[TS_MATRIX_TILES].matrix_gain[ts_matrix_output_destination(1)]=1000;
    assert(ts_matrix_set(&a->sister.matrix,&controls,48000));
    a->mixer.program_gain=1;
    TsMosaicEvent *tiles=ts_mosaic_add(m,ts_mosaic_input_source(m,TS_MOSAIC_TILES,2),0,120);assert(tiles);
    ts_mosaic_seek(m,0);m->playing=1;
    if(powered){
        assert(ts_performance_trigger_group(&a->sister.performance,&instrument,
            (uint16_t)(1u<<instrument.selected_slot),instrument.selected_slot,60,0,48000)==1);
    }else{
        sample_bank_audition_selected(0,a,&ui,&instrument,instrument.selected_slot,48000);
        assert(ts_performance_count(&a->tile_launchers)>0);
    }
    for(int stage=0;stage<4;++stage){
        if(stage==1)tiles->output_route.matrix_gain[ts_matrix_output_destination(2)]=1000;
        if(stage==2)tiles->start=10;
        if(stage==3)m->playing=0;
        float out[6*512];audio_callback(a,(Uint8 *)out,sizeof(out));
        double ordinary=0,timed=0;
        for(int n=256;n<512;++n){
            ordinary+=fabs(out[6*n+2])+fabs(out[6*n+3]);
            timed+=fabs(out[6*n+4])+fabs(out[6*n+5]);
        }
        assert((ordinary>.0001)==(stage==0 || stage==3));
        assert((timed>.0001)==(stage==1));
    }
    routing_free(a);
}
static void test_mosaic_input_controller(SDL_Window *window)
{
    SDL_SetWindowSize(window,640,400);SDL_SetModState(KMOD_NONE);
    ui.mosaic_hscale=1;ui.mosaic_scale=16;ui.mosaic_follow=0;ui.mosaic_input_channels=8;
    ts_mosaic_free(ui.mosaic);ui.mosaic=audio.mosaic=ts_mosaic_create();assert(ui.mosaic);
    TsMosaic *m=ui.mosaic;
    mosaic_poll(0,&ui,&instrument,&mosaic);
    browser_mouse(window,&audio,&ui,&instrument,&mosaic,&portal,&transform,SDL_MOUSEBUTTONDOWN,23,67,1);
    assert(ui.mosaic_source_filter==TS_MOSAIC_BROWSER_INPUTS && !m->sources);
    for(int j=0;j<2;++j){
        browser_mouse(window,&audio,&ui,&instrument,&mosaic,&portal,&transform,SDL_MOUSEBUTTONDOWN,24,85,1);
        browser_mouse(window,&audio,&ui,&instrument,&mosaic,&portal,&transform,SDL_MOUSEBUTTONUP,168+j*127,74+j*80,1);
        assert(m->events[j].id && m->events[j].source->input_first==1 && m->events[j].source->input_channels==2);
        assert(!m->events[j].source->sample.data && !ts_mosaic_input_patched(&m->events[j]));
    }
    assert(!strcmp(m->events[0].name,"IN 1/2 A") && !strcmp(m->events[1].name,"IN 1/2 B"));
    mosaic_clipboard_copy(0,&ui,&mosaic);ui.mosaic_time=10.5;ui.mosaic_xscroll=271;
    mosaic_clipboard_paste(0,&ui,&mosaic);ui.mosaic_xscroll=0;
    assert(!strcmp(m->events[2].name,"IN 1/2 C") && m->events[2].source==m->events[0].source);
    ts_matrix_default(&ui.config.matrix);ui.config.matrix.enabled=1;
    for(int j=0;j<3;++j){
        assert(ts_matrix_effect_add(&ui.config.matrix,TS_MATRIX_FX_PEDALBOARD)==j);
        m->events[j].output_route.matrix_gain[TS_MATRIX_EFFECT_BASE+j]=1000;
    }
    ui.mosaic_time=7;ui.mosaic_playing=1;ui.mosaic_scale=14;
    snprintf(ui.status,sizeof(ui.status),"F9 / PATCH EACH INPUT CARD TO ITS OWN EFFECT");
    static TsFramebuffer fb;ts_ui_render(&fb,&ui,&instrument);
    if(getenv("TS_INPUT_SCREENSHOT"))assert(ts_ui_write_ppm(&fb,getenv("TS_INPUT_SCREENSHOT")));
    TsUiWaveformDetail details[2]={0};
    SDL_Renderer *renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);assert(renderer);
    SDL_SetWindowSize(window,1280,800);
    native_waveform_prepare(renderer,details,1);ts_audio_ui_render(&fb,&ui,&instrument);
    assert(details[0].valid);native_waveform_prepare(renderer,details,0);
    for(int i=0;i<2;++i)ts_ui_waveform_detail_free(&details[i]);
    SDL_DestroyRenderer(renderer);SDL_SetWindowSize(window,640,400);
    /* Blank D is a normal card. Cancel, Apply and undo must never change
       the three wet routes or create a permanent hardware cable. */
    browser_mouse(window,&audio,&ui,&instrument,&mosaic,&portal,&transform,SDL_MOUSEBUTTONDOWN,24,85,1);
    browser_mouse(window,&audio,&ui,&instrument,&mosaic,&portal,&transform,SDL_MOUSEBUTTONUP,485,248,1);
    TsMosaicEvent *d=&m->events[3];
    assert(!strcmp(d->name,"IN 1/2 D") && !ts_mosaic_input_patched(d));
    assert(mosaic_enter(0,&audio,&ui,&instrument,&mosaic,d->id));
    click(window,150,344,1);assert(ui.mosaic_route_dry && !ts_mosaic_input_patched(d));
    click(window,380,344,1);assert(!ui.mosaic_route_id && !ts_mosaic_input_patched(d));
    assert(mosaic_enter(0,&audio,&ui,&instrument,&mosaic,d->id));
    assert(!ui.mosaic_route_dry);click(window,150,344,1);click(window,395,113,1);
    ts_ui_render(&fb,&ui,&instrument);
    if(getenv("TS_DRY_SCREENSHOT"))assert(ts_ui_write_ppm(&fb,getenv("TS_DRY_SCREENSHOT")));
    click(window,475,344,1);
    assert(!ui.mosaic_route_id && !d->routing.post && d->routing.curve==TS_FADE_S);
    assert(d->output_route.matrix_gain[TS_MATRIX_MAIN]==1000 && ts_mosaic_input_dry(d));
    assert(mosaic_enter(0,&audio,&ui,&instrument,&mosaic,d->id));
    click(window,465,82,1);assert(!ui.mosaic_route_draft.post);
    click(window,380,344,1);
    assert(!ui.config.matrix.row[ts_matrix_input_row(0)].matrix_gain[TS_MATRIX_MAIN]);
    for(int i=0;i<3;++i)assert(m->events[i].output_route.matrix_gain[TS_MATRIX_EFFECT_BASE+i]==1000);
    assert(ts_mosaic_undo(m,0) && !ts_mosaic_input_patched(d) && d->routing.curve==TS_FADE_LINEAR);
    assert(ts_mosaic_undo(m,1) && d->output_route.matrix_gain[TS_MATRIX_MAIN]==1000);
    assert(ts_mosaic_undo(m,0) && ts_mosaic_undo(m,0) && !d->id);
    assert(ts_mosaic_undo(m,0) && !m->events[2].id);
    assert(ts_mosaic_undo(m,1) && m->events[2].id);
    assert(ts_mosaic_undo(m,0));
    mosaic_source_filter_set(&ui,&instrument,&mosaic,TS_MOSAIC_BROWSER_EVENTS);
    for(int i=0;i<2;++i){
        m->events[i].output_route.matrix_gain[TS_MATRIX_EFFECT_BASE+i]=1000;
        m->events[i].routing.group=i?0:1;
    }
    assert(mosaic_enter(0,&audio,&ui,&instrument,&mosaic,m->events[1].id));
    assert(ui.mosaic_source_filter==TS_MOSAIC_BROWSER_INPUTS && !mosaic.active);
    assert(m->events[0].output_route.matrix_enabled==TS_ROUTE_MATRIX);
    assert(ui.mosaic_route_id==m->events[1].id);
    click(window,150,344,1);assert(!ui.mosaic_route_dry);
    click(window,249,80,1);click(window,465,82,1);
    click(window,395,113,1);assert(ui.mosaic_route_draft.curve==TS_FADE_S);
    /* A sweeping gesture, with a dip, a backwards stroke and no events
       in between. The original card is unchanged until Apply. */
    browser_mouse(window,&audio,&ui,&instrument,&mosaic,&portal,&transform,SDL_MOUSEBUTTONDOWN,112,276,1);
    int points[][2]={{183,264},{237,212},{272,203},{305,215},{332,214},{383,177},{368,184},{431,157},{528,148}};
    for(int i=0;i<9;++i){
        SDL_Event move={0};move.type=SDL_MOUSEMOTION;move.motion.x=points[i][0];move.motion.y=points[i][1];
        assert(mosaic_event(&move,window,0,&audio,&ui,&instrument,&mosaic,&portal,&sister,&transform,48000));
    }
    browser_mouse(window,&audio,&ui,&instrument,&mosaic,&portal,&transform,SDL_MOUSEBUTTONUP,528,148,1);
    assert(!m->events[1].routing.post && ui.mosaic_route_draft.post && ui.mosaic_route_draft.group==1);
    assert(ui.mosaic_route_draft.curve==TS_FADE_DRAW && ui.mosaic_route_draft.draw[32]>100);
    ts_ui_render(&fb,&ui,&instrument);
    if(getenv("TS_ROUTING_SCREENSHOT"))assert(ts_ui_write_ppm(&fb,getenv("TS_ROUTING_SCREENSHOT")));
    click(window,475,348,1);
    assert(!ui.mosaic_route_id && m->events[1].routing.post && m->events[1].routing.draw[64]==255);
    assert(ts_mosaic_undo(m,0) && !m->events[1].routing.post);
    for(int post=0;post<=1;++post)for(int chronological=0;chronological<=1;++chronological)
        test_input_callback(m,chronological,post);
    TsMosaicSource *sample=ts_mosaic_source(m,&instrument.current,ui.status,sizeof(ui.status));assert(sample);
    TsMosaicEvent *feed=ts_mosaic_add(m,sample,0,0);assert(feed);feed->live=1;
    for(int i=0;i<2;++i){
        mosaic_select_only(&ui,feed->id);
        browser_mouse(window,&audio,&ui,&instrument,&mosaic,&portal,&transform,SDL_MOUSEBUTTONDOWN,25+i*49,290,1);
        browser_mouse(window,&audio,&ui,&instrument,&mosaic,&portal,&transform,SDL_MOUSEBUTTONUP,220,110,1);
        TsMosaicEvent *route=ts_mosaic_find(m,ui.mosaic_selected);
        assert(route && route->source->input_first==(i?TS_MOSAIC_CARD:TS_MOSAIC_TILES));
        assert(route->routing.donor==(i?feed->id:0));
    }
    mosaic_select_add(&ui,feed->id);mosaic_clipboard_copy(0,&ui,&mosaic);mosaic_clipboard_paste(0,&ui,&mosaic);
    assert(m->events[6].routing.donor==m->events[5].id && m->events[5].id!=feed->id);
    test_tile_routing(0);test_tile_routing(1);test_input_card_capture();
}
