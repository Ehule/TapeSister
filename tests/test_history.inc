/* Time the real stereo callback outside the device thread. Replay the same
   Mosaic interval in both orders to reduce warm-up bias. No speed threshold
   on shared runners. The enabled pass must publish the entire interval. */
static void history_callback_load(OutHistory *ring)
{
    AudioState *a=routing_audio(0);
    char error[160];
    a->output_rate=ring->rate;
    assert(ts_sister_runtime_reconfigure(&a->sister,ring->rate,2,error,sizeof error));
    enum { frames=256, blocks=96 };
    float block[frames*2];
    double seconds[2]={0};
    for(int trial=0;trial<4;trial++){
        int enabled=trial==1 || trial==2;
        a->history=enabled?ring:NULL;
        ts_mosaic_seek(a->mosaic,0);
        audio_callback(a,(Uint8*)block,sizeof block);
        uint64_t before=history_end(ring);
        Uint64 start=SDL_GetPerformanceCounter();
        for(int i=0;i<blocks;i++)audio_callback(a,(Uint8*)block,sizeof block);
        seconds[enabled]+=(double)(SDL_GetPerformanceCounter()-start)/SDL_GetPerformanceFrequency();
        assert(history_end(ring)-before==(uint64_t)enabled*blocks*frames);
    }
    double budget=2.0*frames*blocks/ring->rate;
    printf("KEEP %d Hz / 256 frames: callback wall time off %.3f%% on %.3f%% of buffer duration\n",
           ring->rate,100*seconds[0]/budget,100*seconds[1]/budget);
    a->history=NULL;
    routing_free(a);
}

static void history_wrap_test(int rate)
{
    OutHistory *ring=history_create(rate);
    assert(ring);
    size_t total=ring->capacity+37;
    Uint64 start=SDL_GetPerformanceCounter();
    for(size_t i=0;i<total;i++){
        float value=(float)(i%8192)/8192;
        history_push(ring,rate,(TsStereoFrame){value,-value});
    }
    double elapsed=(double)(SDL_GetPerformanceCounter()-start)/SDL_GetPerformanceFrequency();
    printf("KEEP %d Hz: %zu bytes, %.2f ns/push (%.4f%% one core)\n",
        rate,sizeof(*ring)+ring->capacity*8,elapsed*1e9/total,elapsed*rate*100/total);
    assert(history_end(ring)==total);
    float *data=malloc(8u*300u*rate);assert(data);
    for(int k=0;k<3;k++){
        size_t n=history_count(ring,total,keep_lengths[k]);
        assert(n==(size_t)rate*keep_lengths[k] && history_copy(ring,total,n,data));
        for(size_t i=0;i<n;i++){
            float value=(float)((total-n+i)%8192)/8192;
            assert(data[2*i]==value && data[2*i+1]==-value);
        }
    }
    assert(!history_copy(ring,1,1,data));
    free(data);
    history_callback_load(ring);
    free(ring);
}

static void test_history(SDL_Window *window,SDL_AudioDeviceID device)
{
    history_wrap_test(44100);history_wrap_test(48000);history_wrap_test(96000);
    AudioState *a=routing_audio(0);
    TsSamplePages *pages=malloc(sizeof *pages);char error[160];
    assert(pages && ts_sample_pages_init(pages,error,sizeof error));
    int selected=instrument.selected_slot;
    uint64_t original=ts_sample_hash(&instrument.current);
    char directory[100];
    snprintf(directory,sizeof directory,"history-%u",SDL_GetTicks());
    assert(!SDL_setenv("TAPESISTER_CAPTURES",directory,1));
    SDL_Event key={0};key.type=SDL_KEYDOWN;key.key.keysym.mod=KMOD_CTRL|KMOD_SHIFT;
    key.key.keysym.sym=SDLK_h;
    assert(keep_shortcut(&key,device,a,&ui) && a->history);
    key.key.keysym.sym=SDLK_k;
    assert(keep_shortcut(&key,device,a,&ui) && !keep_out.thread);
    TsPerformanceRecorder file;
    ts_performance_recorder_init(&file);
    assert(ts_performance_recorder_start(&file,"history-rec.wav",48000,2,131072,error,sizeof error));
    a->sister_file_recorder=&file;atomic_store(&a->sister_file_tap,TS_SISTER_TAP_MIX);
    ts_mosaic_seek(a->mosaic,0);
    float block[512];
    for(int i=0;i<375;i++)audio_callback(a,(Uint8*)block,sizeof block);
    assert(keep_shortcut(&key,device,a,&ui) && keep_out.thread);
    assert(keep_out.job.end==96000);
    SDL_Thread *writer=keep_out.thread;
    assert(keep_shortcut(&key,device,a,&ui) && keep_out.thread==writer);
    double at=a->mosaic->time;
    for(int i=0;i<8;i++)audio_callback(a,(Uint8*)block,sizeof block);
    assert(a->mosaic->playing && a->mosaic->time>at && history_end(a->history)==98048);
    keep_finish(device,&ui,pages,&instrument);
    assert(strstr(ui.status,"KEPT AVAILABLE"));
    ts_performance_recorder_request_stop(&file);
    while(ts_performance_recorder_pump(&file,8192)){}
    TsSample simultaneous={0},saved={0};
    assert(ts_performance_recorder_load(&file,&simultaneous,error,sizeof error));
    assert(simultaneous.frames==98048 && !ts_performance_recorder_dropped(&file));
    char path[1200];strcpy(path,keep_out.job.path);
    assert(!strncmp(path,directory,strlen(directory)));
    assert(ts_sample_load_wav(&saved,path,error,sizeof error));
    assert(saved.frames==96000 && saved.sample_rate==48000 && saved.channels==2);
    assert(!memcmp(saved.data,simultaneous.data,saved.frames*8));
    float peak=0;
    for(size_t i=0;i<saved.frames*2;i++)peak=fmaxf(peak,fabsf(saved.data[i]));
    assert(peak>0);
    printf("KEEP simultaneous REC FILE: %zu matching frames, peak %.5f\n",saved.frames,peak);
    assert(selected==instrument.selected_slot && ts_sample_hash(&instrument.current)==original);
    int slot=ui.captured_tile_slot;
    assert(slot!=selected && slot>=0);
    TsSample *take=&instrument.bank[slot].sample;
    assert(take->frames==saved.frames && !memcmp(take->data,saved.data,saved.frames*8));
    ui.mosaic=a->mosaic;ui.mosaic_source_count=1;
    ui.mosaic_sources[0].sample=take;ui.mosaic_sources[0].bank_slot=slot;
    MosaicController *c=calloc(1,sizeof *c);assert(c);c->pages=pages;
    mosaic_source_drag(&ui,&instrument,c,0);
    assert(c->source_drag.source && c->source_drag.last==saved.frames);
    TsMosaicEvent *card=ts_mosaic_add(a->mosaic,c->source_drag.source,10,0);
    assert(card && card->looping);
    c->active=card->id;ui.mosaic_open=ui.show_keyboard=1;
    SDL_Event click={0};click.type=SDL_MOUSEBUTTONDOWN;click.button.button=SDL_BUTTON_LEFT;
    click.button.windowID=SDL_GetWindowID(window);click.button.x=560;click.button.y=320;
    assert(mosaic_event(&click,window,device,a,&ui,&instrument,c,&portal,&sister,&transform,48000));
    assert(!card->looping && card->duration==2);
    mosaic_drag_end(&ui,c);free(c);ui.mosaic=NULL;ui.mosaic_open=0;
    take->data[0]=.9375f;
    assert(ts_sample_load_wav(&saved,path,error,sizeof error));
    assert(!memcmp(saved.data,simultaneous.data,saved.frames*8));
    a->sister_file_recorder=NULL;ts_performance_recorder_free(&file);
    ts_sample_free(&simultaneous);
    /* A concurrent CAP reservation wins. The second original survives. */
    ui.quick_capture_active=1;
    keep_action(2,device,a,&ui);assert(keep_out.thread);
    keep_finish(device,&ui,pages,&instrument);
    assert(strstr(keep_out.result,"WAV ONLY") && strstr(keep_out.result,keep_out.job.path));
    assert(strcmp(path,keep_out.job.path));
    assert(ts_sample_load_wav(&saved,keep_out.job.path,error,sizeof error) && saved.frames==98048);
    assert(!remove(keep_out.job.path));ui.quick_capture_active=0;
    assert(!SDL_setenv("TAPESISTER_CAPTURES","history-rec.wav",1));
    keep_action(2,device,a,&ui);keep_finish(device,&ui,pages,&instrument);
    assert(strstr(ui.status,"KEEP FAILED") && !keep_out.job.path[0]);
    assert(!remove("history-rec.wav"));
    assert(!SDL_setenv("TAPESISTER_CAPTURES",directory,1));
    a->output_rate=44100;
    keep_poll(device,a,&ui,pages,&instrument,0);assert(!a->history && !keep_out.live);
    keep_action(0,device,a,&ui);assert(a->history && !history_end(a->history));
    history_push(a->history,44100,(TsStereoFrame){0,0});
    keep_action(2,device,a,&ui);assert(keep_out.thread);
    a->history=NULL; /* Project replacement during save. */
    keep_poll(device,a,&ui,pages,&instrument,0);
    if(keep_out.thread)keep_finish(device,&ui,pages,&instrument);
    assert(!keep_out.live && strstr(ui.status,"WAV ONLY"));
    FILE *one=fopen(keep_out.job.path,"rb");assert(one);
    float pair[2];assert(!fseek(one,44,SEEK_SET) && fread(pair,4,2,one)==2);
    assert(!pair[0] && !pair[1] && fgetc(one)==EOF);
    fclose(one);assert(!remove(keep_out.job.path));
    ts_sample_free(&saved);
    if(!SDL_getenv("TS_KEEP_TEST_TAKE"))assert(!remove(path));
    else printf("KEEP fixture %s\n",path);
    keep_shutdown(a,&ui);
    ts_sample_pages_free(pages);free(pages);routing_free(a);
}
