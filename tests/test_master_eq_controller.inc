static SisterWindow eq_panel;
static int eq_click(int x,int y,int button)
{
    SDL_Event e;SDL_zero(e);e.type=SDL_MOUSEBUTTONDOWN;e.button.windowID=SDL_GetWindowID(window);
    e.button.button=button;e.button.x=x;e.button.y=y;
    int result=master_eq_event(&e,window,device,&audio,&ui,&eq_panel);
    e.type=SDL_MOUSEBUTTONUP;master_eq_event(&e,window,device,&audio,&ui,&eq_panel);
    return result;
}
/* The displayed bypass is one physical row even at non-integer UI scale. */
static void eq_program_display(TsUiState *view)
{
    static TsFramebuffer fb;
    TsUiWaveformDetail details[2]={0};
    ts_ui_eq_details_begin(details,960,600);
    ts_ui_render_eq(&fb,view);
    TsUiWaveformDetail *d=&details[0];
    assert(ts_ui_waveform_detail_finish(d,&fb) && d->width==828);
    uint32_t ink=ts_theme_color(&view->palette,TS_THEME_EQ,TS_COLOR_DATA1,0xfff7c45bu);
    int x=d->width/3,rows=0;
    for(int y=0;y<d->height;++y)if(d->pixels[y*d->width+x]==ink)++rows;
    assert(rows==1);
    int zero_row=-1;
    for(int y=0;y<d->height;++y)if(d->pixels[y*d->width+x]==ink)zero_row=y;
    view->config.master_eq.enabled=1;
    ts_ui_eq_details_begin(details,960,600);
    ts_ui_render_eq(&fb,view);
    assert(ts_ui_waveform_detail_finish(d,&fb));
    /* At 5 Hz the active response has moved well below the bypass line. */
    x=(int)lrint((d->width-1)*log(5/TS_EQ_GRAPH_MIN_HZ)/log(.5*view->master_eq_rate/TS_EQ_GRAPH_MIN_HZ));
    int brightest=-1,trace_row=0;
    for(int y=zero_row+1;y<d->height;++y) {
        int red=(d->pixels[y*d->width+x]>>16)&255;
        if(red>brightest){brightest=red;trace_row=y;}
    }
    assert(trace_row>zero_row+d->height/5 && brightest>80);
    view->config.master_eq.enabled=0;
    ts_ui_waveform_detail_free(d);
}
static void eq_preset_controls(void)
{
    int limiter=audio.sister.limiter.enabled;
    float gain=audio.sister.master_output_gain.target;
    for(int p=0;p<TS_EQ_PRESET_COUNT;++p) {
        ui.config.master_eq.solo_band=3;master_eq_commit(device,&audio,&ui);
        eq_click(250,55,SDL_BUTTON_LEFT);assert(ui.master_eq_presets_open);
        eq_click(260,102+p*20,SDL_BUTTON_LEFT);
        assert(!ui.master_eq_presets_open && !ui.master_eq_drag);
        assert(audio.sister.master_eq.controls.enabled && !audio.sister.master_eq.controls.solo_band);
        assert(ts_master_eq_preset_match(&audio.sister.master_eq.controls)==p);
        assert(audio.sister.limiter.enabled==limiter && audio.sister.master_output_gain.target==gain);
    }
    TsMasterEqControls saved=ui.config.master_eq;
    eq_click(250,55,SDL_BUTTON_LEFT);eq_click(220,120,SDL_BUTTON_LEFT);
    assert(!ui.master_eq_presets_open && !memcmp(&saved,&ui.config.master_eq,sizeof(saved)));
    eq_click(250,55,SDL_BUTTON_LEFT);
    SDL_Event e;SDL_zero(e);e.type=SDL_KEYDOWN;e.key.windowID=SDL_GetWindowID(window);e.key.keysym.sym=SDLK_ESCAPE;
    assert(master_eq_event(&e,window,device,&audio,&ui,&eq_panel));
    assert(!ui.master_eq_presets_open && ui.master_eq_open);
    ui.midi_learn_active=1;eq_click(250,55,SDL_BUTTON_LEFT);
    assert(!ui.master_eq_presets_open && !memcmp(&saved,&ui.config.master_eq,sizeof(saved)));
    ui.midi_learn_active=0;
    ts_master_eq_default(&ui.config.master_eq);master_eq_commit(device,&audio,&ui);
}
static void eq_morph_controller(void)
{
    reset_route(0);master_eq_open(device,&audio,&ui);
    TsEqMorph empty;ts_eq_morph_default(&empty);ts_master_eq_morph_set(&audio.sister.master_eq,&empty);
    eq_click(465,236,SDL_BUTTON_LEFT);assert(!audio.sister.master_eq.morph_running);
    TsMasterEqControls c;ts_master_eq_default(&c);c.enabled=1;
    c.band[0]=(TsEqBand){1,TS_EQ_LOW_PASS,200,0,.70710678f};
    ui.config.master_eq=c;master_eq_commit(device,&audio,&ui);
    eq_click(45,236,SDL_BUTTON_LEFT);
    assert(audio.sister.master_eq.morph.captured==1);
    c.band[0].frequency=12800;c.band[3].gain_db=-6;
    ui.config.master_eq=c;master_eq_commit(device,&audio,&ui);
    eq_click(140,236,SDL_BUTTON_LEFT);assert(audio.sister.master_eq.morph.captured==3);
    eq_click(98,236,SDL_BUTTON_LEFT);assert(ui.config.master_eq.band[0].frequency==200);
    eq_click(194,236,SDL_BUTTON_LEFT);assert(ui.config.master_eq.band[0].frequency==12800);
    assert(ui.eq_morph_selected==2 && ts_ui_eq_capture_visual(&ui,1)==TS_EQ_CAPTURE_EDITING);
    eq_click(45,236,SDL_BUTTON_RIGHT);
    assert(ui.eq_morph_selected==1 && ts_ui_eq_capture_visual(&ui,0)==TS_EQ_CAPTURE_EDITING);
    assert(ts_ui_eq_capture_visual(&ui,1)==TS_EQ_CAPTURE_READY);
    TsEqMorph captured=audio.sister.master_eq.morph;
    eq_click(100,310,SDL_BUTTON_LEFT); /* Low-pass has frequency/Q, no gain. */
    assert(ts_ui_eq_capture_visual(&ui,0)==TS_EQ_CAPTURE_CHANGED);
    assert(!memcmp(&captured,&audio.sister.master_eq.morph,sizeof(captured)));
    char help[160];ts_ui_eq_morph_status(&ui,help,sizeof(help));assert(strstr(help,"NOT CAPTURED"));
    ts_ui_performance_hover(&ui,45,236,100,0);ts_ui_performance_hover(&ui,45,236,700,0);
    assert(strstr(ui.performance_tooltip,"CHANGED") && strstr(ui.performance_tooltip,"middle clears"));
    eq_click(45,236,SDL_BUTTON_LEFT);
    assert(ts_ui_eq_capture_visual(&ui,0)==TS_EQ_CAPTURE_READY && !ui.performance_tooltip[0]);
    eq_click(140,236,SDL_BUTTON_MIDDLE);
    assert(ui.config.eq_morph.captured==1 && ui.eq_morph_selected==2 && strstr(ui.status,"CLEARED"));
    assert(ts_ui_eq_capture_visual(&ui,1)==TS_EQ_CAPTURE_EMPTY);
    ts_ui_eq_morph_status(&ui,help,sizeof(help));assert(strstr(help,"EMPTY"));
    TsMasterEqControls live=ui.config.master_eq;
    eq_click(140,236,SDL_BUTTON_RIGHT);assert(!memcmp(&live,&ui.config.master_eq,sizeof(live)));
    eq_click(465,236,SDL_BUTTON_LEFT);assert(!ui.eq_morph_running && strstr(ui.status,"WAIT"));
    /* Restore the original pair for transport tests, including the old A curve. */
    ts_master_eq_morph_set(&audio.sister.master_eq,&captured);master_eq_snapshot(&audio,&ui);
    ui.config.eq_morph_max_seconds=14400;
    eq_click(361,236,SDL_BUTTON_LEFT);assert(ui.config.eq_morph.seconds>13000);
    ui.config.eq_morph_max_seconds=240;
    audio.sister.master_eq.morph.seconds=.1;
    eq_click(400,236,SDL_BUTTON_LEFT);assert(ui.config.eq_morph.loop);
    eq_click(465,236,SDL_BUTTON_LEFT);assert(audio.sister.master_eq.morph_running);
    assert(!ui.eq_morph_selected);
    assert(!strstr(ui.status,"%")); /* Static action footer must not show a stale phase. */
    TsEqMorph playing_pair=audio.sister.master_eq.morph;
    eq_click(45,236,SDL_BUTTON_LEFT);
    assert(ui.eq_morph_running && strstr(ui.status,"STOP BEFORE SAVING"));
    assert(!memcmp(&playing_pair,&audio.sister.master_eq.morph,sizeof(playing_pair)));
    uint64_t saved=paged_project_state_hash(NULL,&instrument,NULL,&audio.sister,&audio.keyboard_sequence);
    /* Clock advances through the real native callback with the panel hidden. */
    ui.master_eq_open=0;
    float out[512];for(int i=0;i<25;++i)audio_callback(&audio,(Uint8 *)out,sizeof(out));
    assert(audio.sister.master_eq.morph_reverse && audio.sister.master_eq.morph_running);
    assert(saved==paged_project_state_hash(NULL,&instrument,NULL,&audio.sister,&audio.keyboard_sequence));
    TsMatrixControls previous_graph=audio.sister.matrix.controls,graph;
    ts_matrix_default(&graph);graph.enabled=1;
    ts_matrix_set(&audio.sister.matrix,&graph,44100);
    uint64_t clock=audio.sister.master_eq.morph_frames;
    audio_callback(&audio,(Uint8 *)out,sizeof(out));
    assert(audio.sister.master_eq.morph_frames==clock+256); /* Exactly one tick per matrix frame. */
    ts_matrix_set(&audio.sister.matrix,&previous_graph,44100);
    master_eq_open(device,&audio,&ui);
    clock=audio.sister.master_eq.morph_frames;
    eq_click(465,236,SDL_BUTTON_LEFT);assert(audio.sister.master_eq.morph_frames==clock);
    eq_click(540,236,SDL_BUTTON_LEFT);assert(!audio.sister.master_eq.morph_running);
    TsMasterEqControls frozen=ui.config.master_eq;
    audio_callback(&audio,(Uint8 *)out,sizeof(out));
    assert(!memcmp(&frozen,&audio.sister.master_eq.live,sizeof(frozen)));
    eq_click(465,236,SDL_BUTTON_LEFT);
    /* Ordinary curve edits take over, and never overwrite the saved pair. */
    TsEqMorph pair=audio.sister.master_eq.morph;
    eq_click(100,310,SDL_BUTTON_LEFT);assert(!audio.sister.master_eq.morph_running);
    assert(!memcmp(&pair,&audio.sister.master_eq.morph,sizeof(pair)));
    ui.midi_learn_active=1;eq_click(465,236,SDL_BUTTON_LEFT);
    assert(!audio.sister.master_eq.morph_running);ui.midi_learn_active=0;
    eq_click(465,236,SDL_BUTTON_LEFT);
    assert(midi_apply_target(device,&audio,&ui,&instrument,&eq_panel,NULL,NULL,"main.eq.band.2.1",.7f,44100,2));
    assert(!audio.sister.master_eq.morph_running);
    eq_click(45,236,SDL_BUTTON_RIGHT);
    assert(ui.eq_morph_selected==1 && ts_ui_eq_capture_visual(&ui,0)==TS_EQ_CAPTURE_EDITING);
    /* Reset edits only the curve. Clear is explicit and independent for each end. */
    pair=audio.sister.master_eq.morph;
    eq_click(500,55,SDL_BUTTON_LEFT);eq_click(500,55,SDL_BUTTON_LEFT);
    assert(!memcmp(&pair,&audio.sister.master_eq.morph,sizeof(pair)));
    assert(ts_ui_eq_capture_visual(&ui,0)==TS_EQ_CAPTURE_CHANGED);
    ts_ui_eq_morph_help(&ui,500,236,help,sizeof(help));assert(strstr(help,"PLAY"));
    ui.canvas_eq_open=1;ts_ui_eq_morph_help(&ui,45,236,help,sizeof(help));assert(!help[0]);ui.canvas_eq_open=0;
    /* Two-times scaling reaches the same compact controls. */
    SDL_SetWindowSize(window,1280,800);
    eq_click(196,472,SDL_BUTTON_LEFT);assert(ui.config.master_eq.band[0].frequency==200);
    SDL_SetWindowSize(window,640,400);
    const char *shot=getenv("TS_TEST_EQ_MORPH_PPM");
    if(shot) {
        audio.sister.master_eq.morph.seconds=240;
        eq_click(465,236,SDL_BUTTON_LEFT);
        /* Render the actual native UI from a live midpoint snapshot. */
        audio.sister.master_eq.morph_frames=(uint64_t)(audio.sister.master_eq.morph_total_frames*.4);
        audio_callback(&audio,(Uint8 *)out,sizeof(out));master_eq_snapshot(&audio,&ui);
        ui.master_eq_band=0;
        static TsFramebuffer fb;ts_ui_render(&fb,&ui,&instrument);assert(ts_ui_write_ppm(&fb,shot));
    }
    ts_master_eq_morph_set(&audio.sister.master_eq,&empty);
    ts_master_eq_default(&ui.config.master_eq);master_eq_commit(device,&audio,&ui);
}
static void test_master_eq_controller(void)
{
    ts_sister_ui_model_init(&eq_panel.model,&ui.config);
    reset_route(0);ts_sister_runtime_disable(&audio.sister);
    int lim=audio.sister.limiter.enabled;
    assert(eq_click(TS_UI_MASTER_LIMITER_X+5,10,SDL_BUTTON_LEFT));
    assert(eq_editor.visible && !ui.master_eq_open);
    assert(audio.sister.limiter.enabled==lim);
    eq_editor_hide();master_eq_open(device,&audio,&ui); /* Exercise the shared curve controls below. */
    eq_click(166,55,SDL_BUTTON_LEFT);
    assert(audio.sister.master_eq.controls.mode==TS_EQ_PROGRAM);
    char program_target[TS_MIDI_TARGET_ID_MAX];
    assert(ts_ui_master_eq_midi_target(&ui,95,261,program_target,sizeof(program_target)));
    assert(!strcmp(program_target,"main.eq.program.0") && ts_midi_target_is_continuous(program_target));
    assert(master_eq_midi_program(program_target)==TS_PROGRAM_LOW_BOOST);
    eq_click(100,305,SDL_BUTTON_LEFT);
    assert(audio.sister.master_eq.controls.program[TS_PROGRAM_LOW_FREQ]==1);
    ui.config.master_eq.enabled=0;
    ui.config.master_eq.program[TS_PROGRAM_LOW_BOOST]=4;
    ui.config.master_eq.program[TS_PROGRAM_BANDWIDTH]=7;
    master_eq_commit(device,&audio,&ui);
    eq_click(253,55,SDL_BUTTON_LEFT); /* ZERO GAINS auditions the insertion curve. */
    const TsMasterEqControls *zero=&audio.sister.master_eq.live;
    assert(zero->enabled && zero->program[TS_PROGRAM_LOW_BOOST]==0);
    assert(zero->program[TS_PROGRAM_LOW_FREQ]==1 && zero->program[TS_PROGRAM_BANDWIDTH]==7);
    assert(ts_master_eq_response_db(zero,48000,5)<-4 && ts_master_eq_response_db(zero,48000,20000)>.2);
    eq_click(412,55,SDL_BUTTON_LEFT);
    assert(ts_master_eq_response_db(&audio.sister.master_eq.live,48000,5)==0);
    eq_program_display(&ui);
    eq_click(166,55,SDL_BUTTON_LEFT);
    assert(audio.sister.master_eq.controls.mode==TS_EQ_FIVE_BAND);
    eq_preset_controls();
    eq_morph_controller();
    eq_click(412,55,SDL_BUTTON_LEFT);assert(audio.sister.master_eq.controls.enabled);
    uint64_t hash=paged_project_state_hash(NULL,&instrument,NULL,&audio.sister,&audio.keyboard_sequence);
    eq_click(330,311,SDL_BUTTON_LEFT);
    assert(audio.sister.master_eq.controls.band[0].gain_db>0);
    assert(paged_project_state_hash(NULL,&instrument,NULL,&audio.sister,&audio.keyboard_sequence)!=hash);
    /* The row changes audible state; graph selection remains independent. */
    TsMasterEqControls saved=ui.config.master_eq;
    eq_click(160,260,SDL_BUTTON_LEFT);
    assert(!audio.sister.master_eq.controls.band[1].enabled && ui.master_eq_band==0);
    for(int i=0;i<5;++i) {
        TsEqBand expected=saved.band[i];if(i==1)expected.enabled=0;
        assert(!memcmp(&expected,&ui.config.master_eq.band[i],sizeof(expected)));
    }
    saved=ui.config.master_eq;
    eq_click(100,260,SDL_BUTTON_LEFT); /* Gap between buttons is inert. */
    assert(!memcmp(&saved,&ui.config.master_eq,sizeof(saved)));
    SDL_SetModState(KMOD_CTRL);eq_click(160,260,SDL_BUTTON_LEFT);
    assert(audio.sister.master_eq.controls.solo_band==2 && ui.master_eq_band==0);
    assert(!ui.config.master_eq.band[1].enabled && ts_master_eq_band_active(&ui.config.master_eq,1));
    eq_click(160,260,SDL_BUTTON_LEFT);
    assert(!memcmp(&saved,&ui.config.master_eq,sizeof(saved)));
    eq_click(222,260,SDL_BUTTON_LEFT);eq_click(310,260,SDL_BUTTON_LEFT);
    assert(audio.sister.master_eq.controls.solo_band==4);
    SDL_SetModState(KMOD_NONE);eq_click(310,260,SDL_BUTTON_LEFT);
    assert(!ui.config.master_eq.solo_band && !ui.config.master_eq.band[3].enabled);
    /* Learn selection never changes the sound. */
    saved=ui.config.master_eq;ui.midi_learn_active=1;
    eq_click(222,260,SDL_BUTTON_LEFT);
    assert(ui.master_eq_band==2 && !memcmp(&saved,&ui.config.master_eq,sizeof(saved)));
    ui.midi_learn_active=0;ui.master_eq_band=0;
    /* Reset clears solo along with the bands. */
    SDL_SetModState(KMOD_CTRL);eq_click(160,260,SDL_BUTTON_LEFT);SDL_SetModState(KMOD_NONE);
    eq_click(500,55,SDL_BUTTON_LEFT);assert(ui.master_eq_reset_pending);
    assert(audio.sister.master_eq.controls.band[0].gain_db>0);
    eq_click(500,55,SDL_BUTTON_LEFT);assert(!audio.sister.master_eq.controls.enabled);
    assert(!audio.sister.master_eq.controls.solo_band);
    for(int i=0;i<5;++i)assert(audio.sister.master_eq.controls.band[i].gain_db==0);
    /* Modal dialogs own their mouse/key input; no edits pass through. */
    ui.project_overwrite_confirm_open=1;
    assert(!eq_click(412,55,SDL_BUTTON_LEFT));assert(!audio.sister.master_eq.controls.enabled);
    ui.project_overwrite_confirm_open=0;
    assert(!ui.master_eq_open);master_eq_open(device,&audio,&ui);
    /* Drag a node while scaled 2x; the absolute musical pitch is irrelevant. */
    int nx=44+(int)lrintf(551*log(ui.config.master_eq.band[0].frequency/TS_EQ_GRAPH_MIN_HZ)/log(22050/TS_EQ_GRAPH_MIN_HZ));
    SDL_SetWindowSize(window,1280,800);
    SDL_Event e;SDL_zero(e);e.type=SDL_MOUSEBUTTONDOWN;e.button.windowID=SDL_GetWindowID(window);
    e.button.button=SDL_BUTTON_LEFT;e.button.x=nx*2;e.button.y=280;
    assert(master_eq_event(&e,window,device,&audio,&ui,&eq_panel));assert(ui.master_eq_drag==4);
    float old_hz=ui.config.master_eq.band[0].frequency;
    e.type=SDL_MOUSEMOTION;e.motion.windowID=SDL_GetWindowID(window);e.motion.state=SDL_BUTTON_LMASK;
    e.motion.x=nx*2+100;e.motion.y=252;e.motion.xrel=100;e.motion.yrel=-28;
    assert(master_eq_event(&e,window,device,&audio,&ui,&eq_panel));
    assert(ui.config.master_eq.band[0].frequency>old_hz && fabs(ui.config.master_eq.band[0].gain_db-4)<.01);
    e.type=SDL_MOUSEBUTTONUP;e.button.windowID=SDL_GetWindowID(window);e.button.button=SDL_BUTTON_LEFT;
    master_eq_event(&e,window,device,&audio,&ui,&eq_panel);assert(!ui.master_eq_drag);
    SDL_SetWindowSize(window,640,400);
    /* Existing MIDI target selection, pickup, and dispatch are reused. */
    char target[TS_MIDI_TARGET_ID_MAX];
    assert(ts_ui_midi_target_from_point(&ui,240,312,target,sizeof(target)) && !strcmp(target,"main.eq.band.1.1"));
    assert(ts_midi_target_is_continuous(target));
    TsMidiSource cc={TS_MIDI_SOURCE_CC,0,21};assert(ts_midi_map_assign(&ui.config.midi_map,target,cc));
    TsMidiEvent midi;assert(ts_midi_decode_short_message(0xb0,21,0,&midi));
    assert(handle_midi_mapping(device,&audio,&ui,&instrument,&eq_panel,NULL,NULL,&midi,44100,2));
    assert(fabs(ui.config.master_eq.band[0].gain_db-4)<.01); /* Pickup waits. */
    assert(ts_midi_decode_short_message(0xb0,21,127,&midi));
    assert(handle_midi_mapping(device,&audio,&ui,&instrument,&eq_panel,NULL,NULL,&midi,44100,2));
    assert(ui.config.master_eq.band[0].gain_db==12);
    assert(midi_apply_target(device,&audio,&ui,&instrument,&eq_panel,NULL,NULL,"main.eq.band.2.0",.5f,44100,2));
    assert(midi_apply_target(device,&audio,&ui,&instrument,&eq_panel,NULL,NULL,"main.eq.band.2.2",1,44100,2));
    assert(audio.sister.master_eq.controls.band[1].q==8);
    int enabled=ui.config.master_eq.enabled;
    assert(midi_apply_target(device,&audio,&ui,&instrument,&eq_panel,NULL,NULL,"main.eq.bypass",1,44100,2));
    assert(ui.config.master_eq.enabled!=enabled);
    ts_midi_map_init(&ui.config.midi_map);
    /* EQ is live above all source routes and does not release notes or ARP. */
    for(int route=0;route<4;++route) {
        reset_route(route);
        if(route==3)assert(ts_sister_runtime_enable(&audio.sister,44100,2,2,1,NULL,0));
        else ts_sister_runtime_disable(&audio.sister);
        toggle_fm_hold(device,&audio,&ui,&instrument);click_note(0,0);
        TsKeyboardSequenceSettings seq=audio.keyboard_sequence.settings;
        seq.count=2;seq.notes[0]=60;seq.notes[1]=67;seq.seconds=.04;
        ts_keyboard_sequence_set(&audio.keyboard_sequence,&seq);
        assert(keyboard_sequence_prepare(device,&audio,&ui,&instrument,&fm,44100,1));
        assert(ts_keyboard_sequence_play(&audio.keyboard_sequence));
        ui.config.master_eq.band[0]=(TsEqBand){1,TS_EQ_BELL,300,-3,1};
        ui.config.master_eq.enabled=1;master_eq_commit(device,&audio,&ui);
        assert(voices()==1 && audio.keyboard_sequence.running);
        assert(power_audio_energy()>.01);
        eq_click(250,55,SDL_BUTTON_LEFT);eq_click(260,102+TS_EQ_PRESET_WARM*20,SDL_BUTTON_LEFT);
        assert(ts_master_eq_preset_match(&audio.sister.master_eq.controls)==TS_EQ_PRESET_WARM);
        assert(voices()==1 && audio.keyboard_sequence.running && power_audio_energy()>.01);
        SDL_zero(e);e.type=SDL_KEYUP;e.key.windowID=SDL_GetWindowID(window);e.key.keysym.sym=SDLK_z;
        assert(!master_eq_event(&e,window,device,&audio,&ui,&eq_panel));
        e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_SPACE;
        assert(master_eq_event(&e,window,device,&audio,&ui,&eq_panel));
        assert(!audio.keyboard_sequence.running && !voices());
    }
    /* FILE OUT sees exactly the post-EQ/limiter/fader hardware frames. */
    reset_route(0);ts_sister_runtime_disable(&audio.sister);
    toggle_fm_hold(device,&audio,&ui,&instrument);click_note(0,0);assert(power_audio_energy()>.01);
    ui.master_eq_open=1;
    master_eq_spectrum_tick(&audio,&ui,1,1000);
    assert(atomic_load(&audio.sister.eq_spectrum.request)&1u);
    float spectrum_out[512];
    for(int block=0;block<16;++block)audio_callback(&audio,(Uint8 *)spectrum_out,sizeof(spectrum_out));
    master_eq_spectrum_tick(&audio,&ui,1,1100);
    assert(ui.master_eq_spectrum.valid);
    float peak=-96;for(int i=0;i<TS_EQ_SPECTRUM_POINTS;++i)peak=fmaxf(peak,ui.master_eq_spectrum.db[i]);
    assert(peak>-60);
    master_eq_spectrum_tick(&audio,&ui,0,1200); /* Minimized/hidden. */
    assert(!(atomic_load(&audio.sister.eq_spectrum.request)&1u) && !ui.master_eq_spectrum.valid);
    unsigned fill=audio.sister.eq_spectrum.fill;
    audio_callback(&audio,(Uint8 *)spectrum_out,sizeof(spectrum_out));assert(audio.sister.eq_spectrum.fill==fill);
    master_eq_spectrum_tick(&audio,&ui,1,1300);
    eq_click(335,55,SDL_BUTTON_LEFT);assert(ui.master_eq_spectrum_off);
    master_eq_spectrum_tick(&audio,&ui,1,1400);assert(!(atomic_load(&audio.sister.eq_spectrum.request)&1u));
    eq_click(335,55,SDL_BUTTON_LEFT);master_eq_spectrum_tick(&audio,&ui,1,1500);
    ui.router_open=1;master_eq_spectrum_tick(&audio,&ui,1,1600);
    assert(!(atomic_load(&audio.sister.eq_spectrum.request)&1u));ui.router_open=0;
    ui.master_eq_open=0;master_eq_spectrum_tick(&audio,&ui,1,1700);
    assert(!(atomic_load(&audio.sister.eq_spectrum.request)&1u));ui.master_eq_open=1;
    TsPerformanceRecorder recorder;ts_performance_recorder_init(&recorder);char error[160];
    assert(ts_performance_recorder_start(&recorder,"test-master-eq-output.wav",44100,2,1024,error,sizeof(error)));
    audio.sister_file_recorder=&recorder;atomic_store(&audio.sister_file_tap,TS_SISTER_TAP_MIX);
    float out[512];audio_callback(&audio,(Uint8 *)out,sizeof(out));
    assert(atomic_load(&recorder.write_cursor)==256);
    for(int i=0;i<256;++i)assert(recorder.ring[i].l==out[i*2] && recorder.ring[i].r==out[i*2+1]);
    audio.sister_file_recorder=NULL;ts_performance_recorder_request_stop(&recorder);
    while(ts_performance_recorder_pump(&recorder,1024)){}
    ts_performance_recorder_free(&recorder);remove("test-master-eq-output.wav");
    stop_all_force(device,&audio,&ui);
    /* Native screenshot: modest correction, all six filter choices are available. */
    ui.fm_open=0;ui.master_eq_open=1;ui.master_eq_band=2;ui.master_eq_rate=44100;
    ts_master_eq_default(&ui.config.master_eq);ui.config.master_eq.enabled=1;
    ui.config.master_eq.band[0]=(TsEqBand){1,TS_EQ_HIGH_PASS,40,0,.70710678f};
    ui.config.master_eq.band[1]=(TsEqBand){1,TS_EQ_LOW_SHELF,150,-2.5f,.70710678f};
    ui.config.master_eq.band[2]=(TsEqBand){1,TS_EQ_BELL,850,-4,1.4f};
    ui.config.master_eq.band[3]=(TsEqBand){1,TS_EQ_BELL,3400,-2,2};
    ui.config.master_eq.band[4]=(TsEqBand){1,TS_EQ_HIGH_SHELF,10000,1.5f,.70710678f};
    master_eq_commit(device,&audio,&ui);ui.master_output.limiter_enabled=1;
    ui.master_output.limiter_ceiling_db=-1;ui.master_output.limiter_gain_reduction_db=0;ui.master_output.gain=1;
    /* Screenshot spectrum comes from the actual output EQ, not a drawn fixture. */
    master_eq_spectrum_tick(&audio,&ui,1,2000);
    uint32_t noise=12345;
    for(int i=0;i<TS_EQ_SPECTRUM_FRAMES;++i) {
        noise=noise*1664525u+1013904223u;
        float t=i/44100.f;
        float x=.22f*sinf(6.2831853f*97*t)+.13f*sinf(6.2831853f*225*t)+
            .075f*sinf(6.2831853f*880*t)+.045f*sinf(6.2831853f*3400*t)+
            .025f*((noise>>8)/8388608.f-1);
        ts_sister_runtime_process_output(&audio.sister,(TsStereoFrame){x,-x});
    }
    master_eq_spectrum_tick(&audio,&ui,1,2100);assert(ui.master_eq_spectrum.valid);
    const char *shot=getenv("TS_TEST_MASTER_EQ_PPM");
    if(shot){static TsFramebuffer fb;ts_ui_render(&fb,&ui,&instrument);assert(ts_ui_write_ppm(&fb,shot));}
    const char *preset_shot=getenv("TS_TEST_MASTER_EQ_PRESETS_PPM");
    if(preset_shot) {
        ui.master_eq_presets_open=1;
        static TsFramebuffer fb;ts_ui_render(&fb,&ui,&instrument);assert(ts_ui_write_ppm(&fb,preset_shot));
        ui.master_eq_presets_open=0;
    }
    const char *record_shot=getenv("TS_TEST_EQ_RECORDING_PPM");
    if(record_shot) {
        ui.file_record_state=TS_PERFORMANCE_FILE_RECORDING;ui.file_record_rate=44100;
        ui.file_record_frames=44100u*147u;ui.sister_capture_active=1;ui.text_cursor_visible=1;
        static TsFramebuffer fb;ts_ui_render(&fb,&ui,&instrument);ts_ui_render_file_recording(&fb,&ui);
        assert(ts_ui_write_ppm(&fb,record_shot));
        ui.file_record_state=TS_PERFORMANCE_FILE_IDLE;ui.sister_capture_active=0;
    }
    const char *solo_shot=getenv("TS_TEST_MASTER_EQ_SOLO_PPM");
    if(solo_shot) {
        ui.config.master_eq.band[1].enabled=0;ui.config.master_eq.solo_band=3;
        master_eq_commit(device,&audio,&ui);
        static TsFramebuffer fb;ts_ui_render(&fb,&ui,&instrument);assert(ts_ui_write_ppm(&fb,solo_shot));
    }
    ui.master_eq_open=0;ts_master_eq_default(&ui.config.master_eq);master_eq_commit(device,&audio,&ui);
    ts_keyboard_sequence_source_free(ts_keyboard_sequence_source(&audio.keyboard_sequence,NULL));
}
