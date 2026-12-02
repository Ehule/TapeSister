/* Browser audition has its own immutable buffer and voice. It never changes
   the current tile or the retained import-preview document. Decode stays off
   the UI/audio threads; cancellation cannot publish an obsolete selection. */
typedef struct {
    ImportController loader;
    TsKeyboardMask held;
    int play_on_load;
} BrowserAudition;

static void browser_audition_stop(SDL_AudioDeviceID device,AudioState *audio,
                                  TsUiState *ui,BrowserAudition *c,int discard)
{
    if(device)SDL_LockAudioDevice(device);
    memset(&audio->browser_voice,0,sizeof(audio->browser_voice));
    for(int i=0;i<TS_NOTE_VOICE_LIMIT;++i) {
        TsNoteVoice *voice=&audio->notes.voices[i];
        if(voice->sample==&c->loader.decoded.sample)memset(voice,0,sizeof(*voice));
    }
    if(device)SDL_UnlockAudioDevice(device);
    c->held=0;
    c->play_on_load=0;
    discard_import_worker(&c->loader);
    ui->browser.preview_loading=ui->browser.preview_playing=0;
    if(discard) {
        ts_audio_import_free(&c->loader.decoded);
        c->loader.path[0]=0;
    }
}

static void browser_audition_play(SDL_AudioDeviceID device,AudioState *audio,
                                  TsUiState *ui,BrowserAudition *c,int rate)
{
    const TsSample *sample=&c->loader.decoded.sample;
    if(!device || !ts_audio_output_is_available() || rate<=0 || !sample->data || !sample->frames) {
        snprintf(ui->browser.message,sizeof(ui->browser.message),"NO AUDIO OUTPUT");return;
    }
    TsNoteVoice v={0};v.sample=sample;v.range_last=sample->frames;
    v.step=(double)sample->sample_rate/rate;v.pitch=1;v.gain=1;v.direction=1;
    v.attack_frames=ts_audition_attack_frames(rate,ui->config.voice_attack_ms);v.active=1;
    SDL_LockAudioDevice(device);audio->browser_voice=v;SDL_UnlockAudioDevice(device);
    ui->browser.preview_playing=1;
    snprintf(ui->browser.message,sizeof(ui->browser.message),"PLAYING - SPACE STOPS");
}

static void browser_audition_note(SDL_AudioDeviceID device,AudioState *audio,
    TsUiState *ui,BrowserAudition *c,int key,int rate)
{
    const TsSample *sample=&c->loader.decoded.sample;
    TsNoteEvent event;
    if(!device || !ts_audio_output_is_available() || !sample->data ||
       !ts_note_event_qwerty(&event,key,ts_ui_keyboard_base_note(ui)))return;
    TsTuning unity={TS_KEYBOARD_BASE_NOTE,0};
    SDL_LockAudioDevice(device);
    memset(&audio->browser_voice,0,sizeof(audio->browser_voice));
    ts_note_bank_set_attack_ms(&audio->notes,ui->config.voice_attack_ms);
    TsNoteStartResult result=ts_note_bank_start_preview_event(&audio->notes,sample,&unity,
        &event,0,sample->frames,0,rate);
    SDL_UnlockAudioDevice(device);
    ui->browser.preview_playing=0;
    if(result==TS_NOTE_STARTED)
        snprintf(ui->browser.message,sizeof(ui->browser.message),"QWERTY PREVIEW / C4 IS ORIGINAL PITCH");
}

static void browser_audition_release(SDL_AudioDeviceID device,AudioState *audio,
    BrowserAudition *c,int note)
{
    if(device)SDL_LockAudioDevice(device);
    for(int i=0;i<TS_NOTE_VOICE_LIMIT;++i) {
        TsNoteVoice *voice=&audio->notes.voices[i];
        if(voice->preview && voice->sample==&c->loader.decoded.sample &&
           voice->origin==TS_NOTE_ORIGIN_QWERTY && voice->note==note)
            voice->key_down=voice->active=0;
    }
    if(device)SDL_UnlockAudioDevice(device);
}

static int browser_audition_decode(void *userdata)
{
    ImportWorker *worker=userdata;
    worker->ok=ts_audio_import_decode_cancelable(&worker->decoded,worker->path,
        import_cancel_check,worker,worker->error,sizeof(worker->error));
    SDL_AtomicSet(&worker->done,1);
    return 0;
}

static void browser_audition_poll(SDL_AudioDeviceID device,AudioState *audio,
                                  TsUiState *ui,BrowserAudition *c,int rate)
{
    if(!c->loader.path[0])return;
    char selected[TS_BROWSER_PATH_MAX];
    if(ui->browser.mode!=TS_BROWSER_LOAD_WAV || ui->file_busy || ui->browser.import_as_raw ||
       ui->browser.creating_directory || ui->browser.filename_focus ||
       !ts_browser_selected_path(&ui->browser,selected,sizeof(selected)) ||
       strcmp(selected,c->loader.path)) {
        browser_audition_stop(device,audio,ui,c,1);return;
    }
    ImportWorker *w=c->loader.worker;
    if(w && SDL_AtomicGet(&w->done)) {
        SDL_WaitThread(w->thread,NULL);c->loader.worker=NULL;ui->browser.preview_loading=0;
        if(w->ok) {
            c->loader.decoded=w->decoded;ts_audio_import_init(&w->decoded);
            if(c->play_on_load)browser_audition_play(device,audio,ui,c,rate);
            else {
                snprintf(ui->browser.message,sizeof(ui->browser.message),"QWERTY PLAYS PITCHES / SPACE PLAYS FILE");
                for(int key=0;key<TS_KEYBOARD_NOTE_COUNT;++key)
                    if(c->held&(UINT64_C(1)<<key))browser_audition_note(device,audio,ui,c,key,rate);
            }
        } else {
            snprintf(ui->browser.message,sizeof(ui->browser.message),"PREVIEW FAILED: %.130s",
                     w->error[0]?w->error:"USE IMPORT PREVIEW FOR RAW DATA");
            c->loader.path[0]=0;
        }
        c->play_on_load=0;
        ts_audio_import_free(&w->decoded);free(w);
    }
    if(ui->browser.preview_playing) {
        if(device)SDL_LockAudioDevice(device);
        int playing=audio->browser_voice.active;
        if(device)SDL_UnlockAudioDevice(device);
        if(!playing) {
            ui->browser.preview_playing=0;
            snprintf(ui->browser.message,sizeof(ui->browser.message),"FINISHED - SPACE REPLAYS");
        }
    }
}

static int browser_audition_event(const SDL_Event *event,SDL_Window *window,
    SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,BrowserAudition *c,int rate)
{
    if(event->type==SDL_WINDOWEVENT && event->window.windowID==SDL_GetWindowID(window) &&
       (event->window.event==SDL_WINDOWEVENT_FOCUS_LOST || event->window.event==SDL_WINDOWEVENT_CLOSE)) {
        browser_audition_stop(device,audio,ui,c,1);return 0;
    }
    if((event->type!=SDL_KEYDOWN && event->type!=SDL_KEYUP) ||
       event->key.windowID!=SDL_GetWindowID(window))return 0;
    SDL_Keycode key=event->key.keysym.sym;
    int note=note_for_key(key);
    TsKeyboardMask bit=note>=0?UINT64_C(1)<<note:0;
    if(event->type==SDL_KEYUP) {
        if(!(c->held&bit))return 0;
        c->held&=~bit;
        browser_audition_release(device,audio,c,note);
        return 1;
    }
    if(ui->browser.mode!=TS_BROWSER_LOAD_WAV || ui->browser.filename_focus ||
       ui->browser.creating_directory || ui->file_busy || ui->exit_confirm_open ||
       ui->project_overwrite_confirm_open ||
       (event->key.keysym.mod&(KMOD_CTRL|KMOD_ALT|KMOD_GUI|KMOD_SHIFT)))return 0;
    if(key==SDLK_ESCAPE && (c->loader.worker || ui->browser.preview_playing || c->held)) {
        browser_audition_stop(device,audio,ui,c,1);
        snprintf(ui->browser.message,sizeof(ui->browser.message),"STOPPED - ESC CLOSES");return 1;
    }
    /* Keep OPEN, RAW and the retained import-preview shortcut available. */
    if(key==SDLK_RETURN || key==SDLK_r || (key==SDLK_p && ui->import_preview_available))return 0;
    if(key!=SDLK_SPACE && (!bit || ui->browser.import_as_raw))return 0;
    if(event->key.repeat)return 1;
    char path[TS_BROWSER_PATH_MAX];
    if(!ts_browser_selected_path(&ui->browser,path,sizeof(path))) {
        browser_audition_stop(device,audio,ui,c,1);
        if(key!=SDLK_SPACE)return 0;
        snprintf(ui->browser.message,sizeof(ui->browser.message),"SELECT AN AUDIO FILE");return 1;
    }
    if(!ui->browser.import_as_raw && path_is_module(path)) {
        browser_audition_stop(device,audio,ui,c,1);
        snprintf(ui->browser.message,sizeof(ui->browser.message),"OPEN TO IMPORT THE SONG AND SAMPLES");return 1;
    }
    if(ui->browser.import_as_raw || ts_audio_import_detect_kind(path)==TS_AUDIO_IMPORT_UNKNOWN) {
        browser_audition_stop(device,audio,ui,c,1);
        snprintf(ui->browser.message,sizeof(ui->browser.message),"RAW: OPEN IMPORT PREVIEW");return 1;
    }
    if(!strcmp(path,c->loader.path)) {
        if(bit) {
            c->held|=bit;
            c->play_on_load=0;
            if(!c->loader.worker)browser_audition_note(device,audio,ui,c,note,rate);
        } else if(c->loader.worker || ui->browser.preview_playing || c->held) {
            browser_audition_stop(device,audio,ui,c,c->loader.worker!=NULL);
            snprintf(ui->browser.message,sizeof(ui->browser.message),"STOPPED - SPACE REPLAYS");
        } else browser_audition_play(device,audio,ui,c,rate);
        return 1;
    }
    browser_audition_stop(device,audio,ui,c,1);
    ImportWorker *w=calloc(1,sizeof(*w));
    if(!w){snprintf(ui->browser.message,sizeof(ui->browser.message),"PREVIEW: OUT OF MEMORY");return 1;}
    snprintf(w->path,sizeof(w->path),"%s",path);ts_audio_import_init(&w->decoded);
    w->thread=SDL_CreateThread(browser_audition_decode,"TapeSister Browser",w);
    if(!w->thread){free(w);snprintf(ui->browser.message,sizeof(ui->browser.message),"COULD NOT START PREVIEW DECODER");return 1;}
    c->loader.worker=w;snprintf(c->loader.path,sizeof(c->loader.path),"%s",path);
    c->held=bit;
    c->play_on_load=key==SDLK_SPACE;
    ui->browser.preview_loading=1;
    snprintf(ui->browser.message,sizeof(ui->browser.message),"LOADING - SPACE CANCELS");return 1;
}

static void browser_toggle_raw(SDL_AudioDeviceID device,AudioState *audio,
                               TsUiState *ui,BrowserAudition *c)
{
    browser_audition_stop(device,audio,ui,c,1);
    ui->browser.import_as_raw = !ui->browser.import_as_raw;
    snprintf(ui->browser.message,sizeof(ui->browser.message),"%s",
             ui->browser.import_as_raw ? "RAW IMPORT ON" : "NORMAL IMPORT");
}
