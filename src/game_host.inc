/* Include after the SDL runtime. Caller owns zeroed, long-lived storage.
   Device starts paused. No workspace, editor window or project is opened. */
static SDL_AudioDeviceID game_host_open(AudioState *audio,TsUiState *ui,TsInstrument *library)
{
    ts_ui_init(ui);
    ts_live_ui=ui;
    ts_live_config=&ui->config;
    ts_note_bank_init(&audio->notes);
    ts_performance_init(&audio->performance);
    ts_capture_init(&audio->capture);
    ts_keyboard_sequence_init(&audio->keyboard_sequence);
    ts_tracker_playback_init(&audio->tracker);
    ts_sister_runtime_init(&audio->sister);
    ts_audio_mixer_init(&audio->mixer);
    tapeLinkReaderInit(&audio->live_link);
    ts_instrument_init(library);
    audio->output_rate=48000;
    audio->output_device_channels=2;
    audio->output_range=(TsAudioChannelRange){1,0};
    audio->fm_output_gain=audio->fm_output_target=1;
    ts_speakers_default(&audio->speakers);
    char error[256]={0};
    if(!ts_sister_runtime_reconfigure(&audio->sister,48000,2,error,sizeof error)){
        SDL_SetError("%s",error);
        return 0;
    }
    ui->mosaic=audio->mosaic=ts_mosaic_create();
    if(!ui->mosaic){SDL_OutOfMemory();return 0;}
    /* Device recovery keeps the obtained-spec address after open returns. */
    static SDL_AudioSpec obtained;
    SDL_AudioSpec wanted={0};
    wanted.freq=48000;
    wanted.samples=256;
    wanted.channels=2;
    wanted.format=AUDIO_F32SYS;
    wanted.callback=audio_callback;
    wanted.userdata=audio;
    return ts_audio_open_device(NULL,0,&wanted,&obtained,0);
}

/* Detach game windows, workers and recorder taps before calling. */
static void game_host_close(SDL_AudioDeviceID device,AudioState *audio,TsInstrument *library)
{
    if(device)ts_audio_close_device(device);
    performance_close();
    ts_mosaic_free(audio->mosaic);
    project_audio_free(audio);
    ts_instrument_free(library);
    ts_live_ui=NULL;
    ts_live_config=NULL;
}
