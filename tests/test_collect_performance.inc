/* Exercise the Gallery and browser controllers, the actual background worker
   and the normal project opener. Move the result and remove all input files. */
static char collect_test_root[1024],collect_test_source[1024];
static void collect_test_path(char *out,const char *root,const char *rel)
{assert(project_archive_join(out,1024,root,rel));}

static void collect_test_click(int x,int y)
{
    SDL_Event e={.type=SDL_MOUSEBUTTONDOWN};e.button.button=SDL_BUTTON_LEFT;
    assert(gallery_sets_event(&e,0,&audio,&ui,&bank,&mosaic,x,y,KMOD_NONE));
}
static void collect_test_file(const char *folder,const char *name,const char *text)
{
    char path[1024];collect_test_path(path,folder,name);
    FILE *f=fopen(path,"wbx");assert(f);assert(fputs(text,f)>=0 && !fclose(f));
}
static void collect_test_submit(const char *folder,int cancel)
{
    assert(ui.browser.mode==TS_BROWSER_COLLECT_SET);
    strcpy(ui.browser.directory,collect_test_root);strcpy(ui.browser.filename,folder);
    ui.browser.filename_focus=1;
    browser_action(0,&audio,&ui,&bank,&selection,&pages,&record,0,&file,0);
    assert(file.active && file.mode==TS_BROWSER_COLLECT_SET);
    file.presented=1;
    if(cancel)SDL_AtomicSet(&save_test_gate,1);
    worker_poll(0);
    if(!project_save_worker)fprintf(stderr,"Collect failed to start %s\n",ui.status);
    assert(project_save_worker);
    if(cancel){project_save_cancel(0);SDL_AtomicSet(&save_test_gate,0);}
    ui_sync_dialog_workspaces(&ui);assert(ui.mosaic_open);
    worker_finish(0);
    fprintf(stderr,"Collect result %s\n",ui.status);
}
static void collect_test_audio(void)
{
    TsMosaicGallery *g=pages.gallery;
    assert(g && g->count==3 && g->set_count==1 && g->set_index==0 && !g->preview);
    assert(!strcmp(g->sets[0].name,"Night 32") && g->sequence.form.mode==TS_FORM_TAKE);
    assert(g->sequence.step[2].returned==2 && g->sequence.step[3].role==TS_FORM_PIN);
    assert(ts_gallery_sequence_prepare(g,error,sizeof error));
    assert(ts_gallery_sequence_play(g,0,error,sizeof error));
    audio.mosaic=ts_gallery_active(g);audio.engine_stopped=0;
    int pinned=0;double energy=0;
    for(int i=0;i<1100 && g->player.running;i++){
        float block[512]={0};audio_callback(&audio,(Uint8 *)block,sizeof block);
        if(g->player.step==3 && g->active==2){
            pinned=1;
            for(int j=0;j<512;j++)energy+=block[j]*block[j];
        }
    }
    assert(pinned && !g->player.running && g->active==2 && energy>1);
    ui.mosaic=pages.mosaic=audio.mosaic=ts_gallery_active(g);
}
static void test_collect_performance(void)
{
    char cwd[1024],tmp[1024],path[1024],other[1024],folder[1024],tsr[1024];
    assert(getcwd(cwd,sizeof cwd));
    snprintf(tmp,sizeof tmp,"stage-test-%llu",(unsigned long long)SDL_GetPerformanceCounter());
    collect_test_path(collect_test_root,cwd,tmp);assert(!archive_mkdir(collect_test_root));
    collect_test_path(collect_test_source,collect_test_root,"Originals");assert(!archive_mkdir(collect_test_source));
    SDL_setenv("TAPESISTER_CAPTURES",collect_test_source,1);
    assert(project_archive_join(personal.root,sizeof personal.root,collect_test_source,""));
    strcpy(evo.root,personal.root);
    static TsInstrument tile;
    float tone[8000];for(int i=0;i<8000;i++)tone[i]=.18f*sinf(.14f*i);
    tile.current=(TsSample){.data=tone,.frames=8000,.channels=1,.sample_rate=8000};
    assert(personal_capture(0,&audio,&tile));
    strcpy(personal.patch.name,"LEFT HOME");assert(personal_save());
    strcpy(personal.patch.name,"TOUR VOICE");assert(personal_save());
    uint64_t voice=personal_signature(&personal.source);
    for(int i=1;i<=4;i++){
        EvoRecipe r={.seed=130+i,.distance=50};
        if(i==4){r.a=12;r.b=26;}
        assert(evo_render(evo.root,&r,&tile.current,&tile.current,i==4?&tile.current:NULL));
        assert(r.id==i);
    }
    collect_test_file(collect_test_source,"G00004/votes.txt","1 3\n");
    const char *waves[]={"KEEP_01.wav","KEEP_02.wav","Run.wav"};
    for(int i=0;i<3;i++){
        collect_test_path(path,collect_test_source,waves[i]);
        assert(ts_sample_save_wav32f(&tile.current,path,error,sizeof error));
    }
    ts_cw_init(&cw.game);assert(ts_cw_echo_start(&cw.game,CW_ECHO_MEMORY));
    TsCwAction act;
    while(ts_cw_pilot(&cw.game,&act)){}
    TsCwPatch initial;ts_cw_patch_default(&initial);cw.score.bank=initial.bank;
    cw.score.count=1;cw.score.duration=3000;
    cw.score.cue=calloc(1,sizeof *cw.score.cue);assert(cw.score.cue);
    cw_pack(cw.score.cue,0,&cw.game,cw.game.board.cleared,NULL);
    strcpy(cw.score.wav,path);assert(cw_score_save());
    free(cw.score.cue);cw.score=(CwScore){0};
    collect_test_file(collect_test_source,"Other.cwscore","not a score");
    collect_test_file(collect_test_source,"private.txt","stay here");
    collect_test_path(path,collect_test_source,"Pool");assert(!archive_mkdir(path));
    collect_test_path(tmp,path,"Frame.bmp");
    SDL_Surface *image=SDL_CreateRGBSurfaceWithFormat(0,16,16,32,SDL_PIXELFORMAT_RGBA32);
    assert(image && !SDL_SaveBMP(image,tmp));SDL_FreeSurface(image);
    collect_test_file(path,"notes.txt","do not copy");
    strcpy(audio.sister.mandala.video_path,path);
    ui.mosaic->playing=0;ts_mosaic_delete(ui.mosaic,ui.mosaic->events[0].id);
    assert(ts_sample_pages_enable_gallery(&pages,error,sizeof error));
    TsMosaicGallery *g=pages.gallery;audio.gallery=ui.mosaic_gallery=g;
    assert(gallery_form_audit(g,32));
    assert(ts_gallery_set_rename(g,"Night 32",error,sizeof error));
    assert(ts_gallery_add(g,error,sizeof error));
    TsMosaicSource *v=ts_mosaic_video_source(ui.mosaic,path,1);assert(v);
    TsMosaicEvent *visual=ts_mosaic_add(ui.mosaic,v,0,300);assert(visual);visual->duration=.5;
    /* An unrelated canvas and its missing file must not block the named set. */
    TsMosaic *unused=g->canvas[3].scene;
    assert(ts_mosaic_add(unused,ts_mosaic_video_source(unused,"not-on-disk.png",0),0,1));
    uint64_t before=ts_gallery_hash(g),saved=ui.saved_state_hash;
    ui.project_modified=ui.mosaic_open=ui.mosaic_gallery_open=ui.gallery_sequence_open=1;
    ui.mosaic_gallery_detached=1;ui.gallery_sets.open=1;mosaic_gallery_snapshot(&ui,g);
    collect_test_click(222,304);assert(ui.gallery_sets.open==3);
    TsCollectUi *p=&ui.gallery_sets.collect;assert(p->count==2);
    collect_test_click(28,110);assert(p->chosen==1);
    collect_test_click(194,60);assert(p->count==2);
    collect_test_click(28,137);assert(strstr(p->row[1],"Other.cwscore"));
    collect_test_click(475,305);assert(!strcmp(ui.browser.filename,"Night 32 - Stage"));
    collect_test_submit("Bad score",0);
    assert(strstr(ui.status,"Invalid score"));
    collect_test_path(tmp,collect_test_root,"Bad score");assert(!ts_browser_path_exists(tmp));
    browser_cancel(&ui);
    collect_test_click(300,306);collect_test_click(28,110);
    collect_test_click(365,60);assert(p->count==4);collect_test_click(28,110);
    collect_test_click(520,60);assert(p->count==2);collect_test_click(28,110);
    assert(p->chosen==4 && strstr(p->row[0],"TOUR VOICE"));
    static TsFramebuffer frame;ts_ui_render_gallery(&frame,&ui);
    collect_test_click(475,305);collect_test_submit("Cancelled",1);
    collect_test_path(tmp,collect_test_root,"Cancelled");assert(!ts_browser_path_exists(tmp));
    assert(strstr(ui.status,"cancelled"));
    strcpy(ui.browser.directory,collect_test_root);strcpy(ui.browser.filename,"Originals");
    ui.browser.filename_focus=1;
    browser_action(0,&audio,&ui,&bank,&selection,&pages,&record,0,&file,0);
    assert(!file.active && strstr(ui.browser.message,"FOLDER EXISTS"));
    collect_test_submit("Night 32",0);
    assert(strstr(ui.status,"COLLECTED") && ui.browser.mode==TS_BROWSER_CLOSED);
    assert(ui.project_modified && ui.saved_state_hash==saved && !strcmp(ui.project_path,"old-project.tsr"));
    assert(g->count==4 && g->set_count==2 && ts_gallery_hash(g)==before);
    assert(!strcmp(v->video_path,path) && !strcmp(audio.sister.mandala.video_path,path));
    collect_test_path(tmp,collect_test_root,"Night 32");
    collect_test_path(folder,collect_test_root,"Other computer");
    assert(!archive_mkdir(folder));
    collect_test_path(other,folder,"Night 32");
    assert(!rename(tmp,other));
    strcpy(folder,other);collect_test_path(tsr,folder,"Night 32.tsr");
    const char *files[]={"performance.tsc","Performance/START HERE.txt","Performance/Captures/KEEP_02.wav",
        "Performance/Captures/Run.cwscore","Performance/Captures/Run.wav","Performance/Evolution/G00004/State.wav",
        "Performance/Evolution/G00004/votes.txt","Performance/Evolution/G00001/8.wav","Performance/Evolution/G00002/Reference.wav",
        "Performance/Instruments/I00002/patch.txt","Performance/Media/V00001/Frame.bmp"};
    for(unsigned i=0;i<sizeof files/sizeof *files;i++){
        collect_test_path(tmp,folder,files[i]);assert(collect_kind(tmp)==COLLECT_FILE);
    }
    const char *omit[]={"Performance/Captures/KEEP_01.wav","Performance/Instruments/I00001",
        "Performance/Captures/Other.cwscore","Performance/Captures/private.txt",
        "Performance/Evolution/G00003","Performance/Media/V00001/notes.txt"};
    for(unsigned i=0;i<sizeof omit/sizeof *omit;i++){
        collect_test_path(tmp,folder,omit[i]);assert(collect_kind(tmp)==COLLECT_MISSING);
    }
    assert(project_archive_walk(collect_test_source,"",NULL,1));
    /* No fallback to the source profile. Keep the open document on failure. */
    collect_test_path(tmp,folder,files[8]);collect_test_path(other,folder,"hidden.wav");
    assert(!rename(tmp,other));
    assert(!load_instrument(0,&audio,&ui,&bank,&pages,&record,0,tsr));
    assert(strstr(ui.status,"Reference.wav") && pages.gallery==g && !collect_library[0]);
    assert(!rename(other,tmp));
    /* A same-size damaged score is caught before changing the live session. */
    collect_test_path(tmp,folder,files[3]);
    FILE *score=fopen(tmp,"r+b");assert(score && fgetc(score)=='C');
    rewind(score);assert(fputc('X',score)=='X' && !fclose(score));
    assert(!load_instrument(0,&audio,&ui,&bank,&pages,&record,0,tsr));
    assert(strstr(ui.status,"Run.cwscore") && pages.gallery==g && !collect_library[0]);
    score=fopen(tmp,"r+b");assert(score && fputc('C',score)=='C' && !fclose(score));
    if(!load_instrument(0,&audio,&ui,&bank,&pages,&record,0,tsr)){
        fprintf(stderr,"Stage reopen failed %s\n",ui.status);assert(0);
    }
    assert(strstr(collect_library,"Other computer") && *collect_library);
    assert(!personal.source.data && evo.current.id==4 && evo.vote[1]==3);
    assert(personal_load(0,&audio,2) && personal_signature(&personal.source)==voice);
    personal_gate(0,&audio,1);float peak=0;
    for(int i=0;i<8192;i++){TsStereoFrame out=personal_frame(&audio.personal,48000);peak=fmaxf(peak,fabsf(out.l));}
    assert(peak>0);personal_gate(0,&audio,0);
    assert(evo_load(&evo.preview,26));ts_sample_free(&evo.preview);
    collect_test_path(tmp,folder,files[3]);assert(cw_score_load(tmp));
    SDL_setenv("SDL_AUDIODRIVER","dummy",1);assert(!SDL_InitSubSystem(SDL_INIT_AUDIO));
    SDL_AudioSpec want={.freq=48000,.channels=2,.samples=512,.format=AUDIO_F32SYS,
        .callback=save_test_callback,.userdata=&audio},got={0};
    SDL_AudioDeviceID device=ts_audio_open_device(NULL,0,&want,&got,0);assert(device && ts_real_output);
    audio.output_rate=got.freq;audio.output_device_channels=got.channels;audio.engine_stopped=0;
    ts_cw_init(&cw.game);cw_score_action(CW_SCORE_REPLAY,device,&audio);
    assert(cw.score.home && cw.sound.playing && cw.sound.program.echo_count==8);
    double energy=0;
    for(int i=0;i<48000;i++){TsStereoFrame out=ts_cw_mix(&cw.sound);energy+=out.l*out.l+out.r*out.r;}
    assert(energy>0);
    cw_stop(device,&audio);cw_release(device,&audio);
    assert(!cw.score.home && !cw.game.board.echo.count && !audio.counterweight);
    ts_audio_close_device(device);
    free(cw.score.cue);cw.score=(CwScore){0};
    assert(strstr(audio.sister.mandala.video_path,"V00001"));
    assert(path_is_directory(audio.sister.mandala.video_path));
    assert(path_is_directory(pages.gallery->canvas[0].scene->events[3].source->video_path));
    collect_test_audio();
    /* Ordinary Save must keep the extras and preserve relative media. */
    assert(ts_tapehead_sync(&pages,&bank,48000,error,sizeof error));
    run_save(tsr);assert(strstr(ui.status,"SAVED"));
    collect_test_path(tmp,folder,files[3]);assert(collect_kind(tmp)==COLLECT_FILE);
    assert(!ui.project_modified);
    collect_test_path(tmp,folder,"performance.tsc");
    collect_test_path(other,folder,"index-away");
    assert(!rename(tmp,other));
    assert(!load_instrument(0,&audio,&ui,&bank,&pages,&record,0,tsr));
    assert(strstr(ui.status,"performance.tsc") && *collect_library);
    assert(!rename(other,tmp));
    collect_test_path(tmp,collect_test_root,"Night 32");assert(!rename(folder,tmp));
    collect_test_path(tsr,tmp,"Night 32.tsr");
    assert(load_instrument(0,&audio,&ui,&bank,&pages,&record,0,tsr));
    assert(path_is_directory(audio.sister.mandala.video_path));
    assert(path_is_directory(pages.gallery->canvas[0].scene->events[3].source->video_path));
    assert(project_new(NULL,0,0,&session));
    assert(!*collect_library && !strcmp(personal.patch.name,"TOUR VOICE"));
    assert(audio.personal.source==&personal.source && personal_signature(&personal.source)==voice);
    ts_sample_free(&personal.source);collect_release_libraries();
    assert(project_archive_walk(collect_test_root,"",NULL,1));
    puts("Portable performance opened offline with its pinned ending, local libraries and Echo Trail score.");
}
