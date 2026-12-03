static void test_global_escape_stop(SDL_Window *window,SDL_AudioDeviceID device)
{
    /* The first Escape may close an auxiliary window and transfer focus. */
    char error[160];
    TsMosaicSource *source=ts_mosaic_source(ui.mosaic,&instrument.current,error,sizeof(error));
    assert(source);
    TsMosaicEvent *card=ts_mosaic_add(ui.mosaic,source,0,0);
    assert(card);card->duration=8;
    ui.mosaic_open=0;
    ui.mosaic->playing=1;
    ui.mosaic->time=2.5;
    performance_show(&ui,&audio);
    assert(performance_transport.visible);
    EngineEscape escape={0};
    SDL_Event tap;SDL_zero(tap);tap.type=SDL_KEYDOWN;
    tap.key.windowID=performance_transport.id;
    tap.key.keysym.sym=SDLK_ESCAPE;
    assert(!engine_escape_event(&escape,&tap,device,&audio,&ui));
    assert(performance_event(&tap,window,device,&audio,&ui,NULL,&instrument,NULL,48000));
    assert(!performance_transport.visible && ui.mosaic->playing && !audio.engine_stopped);

    SDL_Event focus;SDL_zero(focus);focus.type=SDL_WINDOWEVENT;
    focus.window.windowID=SDL_GetWindowID(window);
    focus.window.event=SDL_WINDOWEVENT_FOCUS_GAINED;
    assert(!engine_escape_event(&escape,&focus,device,&audio,&ui));
    tap.key.windowID=focus.window.windowID;
    tap.key.repeat=1;
    assert(!engine_escape_event(&escape,&tap,device,&audio,&ui));
    assert(!audio.engine_stopped && escape.gesture.armed);
    tap.key.repeat=0;
    assert(engine_escape_event(&escape,&tap,device,&audio,&ui));
    assert(audio.engine_stopped && ui.mosaic_engine_stopped && !ui.mosaic->playing);
    assert(ui.mosaic->time==2.5 && strstr(ui.status,"DSP ENGINE STOPPED"));

    audio.engine_last[0]=.4f;audio.engine_last[1]=.3f;
    float out[512*2];
    audio_callback(&audio,(Uint8 *)out,sizeof(out));
    assert(audio.engine_was_stopped && out[0]>.3f && out[2*240]==0 && out[1023]==0);
    assert(ui.mosaic->time==2.5);

    /* An explicit Control Center toggle wakes a stopped DSP engine even if a
       selected player or master clock still advertises a running state. */
    audio.sister.clock_controls.enabled=1;
    audio.sister.master_clock.running=1;
    audio.sister.performance_transport=0;
    assert(performance_command(-1,window,device,&audio,&ui,NULL,&instrument,NULL,48000));
    assert(!audio.engine_stopped && !ui.mosaic_engine_stopped);
    audio.sister.clock_controls.enabled=0;
    audio.sister.performance_transport=PERF_MOSAIC;
    assert(performance_command(-1,window,device,&audio,&ui,NULL,&instrument,NULL,48000));
    assert(ui.mosaic->playing && ui.mosaic->time==2.5);

    /* Separate or modified key presses pass through to normal navigation. */
    assert(!engine_escape_tap(&escape,1000,device,&audio,&ui));
    assert(!engine_escape_tap(&escape,1501,device,&audio,&ui));
    tap.key.keysym.mod=KMOD_SHIFT;
    assert(!engine_escape_event(&escape,&tap,device,&audio,&ui));
    assert(!escape.gesture.armed && !audio.engine_stopped);

    /* The same tap handler receives projector input. An incidental exit
       question closes on a double tap; a New Project confirmation remains. */
    assert(!engine_escape_tap(&escape,2000,device,&audio,&ui));
    escape.opened_exit=ui.exit_confirm_open=1;
    assert(engine_escape_tap(&escape,2500,device,&audio,&ui));
    assert(!ui.exit_confirm_open && audio.engine_stopped && ui.mosaic->time==2.5);
    assert(!engine_escape_tap(&escape,UINT32_MAX-100,device,&audio,&ui));
    escape.opened_exit=ui.exit_confirm_open=ui.exit_for_new=1;
    assert(engine_escape_tap(&escape,250,device,&audio,&ui));
    assert(ui.exit_confirm_open);
    performance_close();
}
