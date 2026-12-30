/* Compare the real host callback with and without span batching. The always-on
   hardware row on OUT 7/8 is an independent reference for every input frame. */
static void test_input_callback(TsMosaic *scene,int chronological)
{
    AudioState *a=routing_audio(0);ts_mosaic_free(a->mosaic);a->mosaic=scene;
    a->output_device_channels=8;a->force_chronological=chronological;
    TsMatrixControls controls;ts_matrix_default(&controls);controls.enabled=1;
    controls.row[ts_matrix_input_row(0)].matrix_gain[ts_matrix_output_destination(3)]=1000;
    assert(ts_matrix_set(&a->sister.matrix,&controls,48000));
    a->mixer.program_gain=1;
    scene->gain=1;scene->playing=1;
    TsMosaicEvent *first=&scene->events[0],*second=&scene->events[1];
    first->start=0;first->duration=.15;second->start=.05;second->duration=.15;
    first->output_route.matrix_gain[ts_matrix_output_destination(1)]=1000;
    second->output_route.matrix_gain[ts_matrix_output_destination(2)]=1000;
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
    ts_matrix_default(&ui.config.matrix);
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
    assert(ts_mosaic_undo(m,0) && !m->events[2].id);
    assert(ts_mosaic_undo(m,1) && m->events[2].id);
    assert(ts_mosaic_undo(m,0));
    mosaic_source_filter_set(&ui,&instrument,&mosaic,TS_MOSAIC_BROWSER_EVENTS);
    assert(mosaic_enter(0,&audio,&ui,&instrument,&mosaic,m->events[1].id));
    assert(ui.mosaic_source_filter==TS_MOSAIC_BROWSER_INPUTS && !mosaic.active);
    assert(m->events[0].output_route.matrix_enabled==TS_ROUTE_MATRIX);
    test_input_callback(m,0);test_input_callback(m,1);
}
