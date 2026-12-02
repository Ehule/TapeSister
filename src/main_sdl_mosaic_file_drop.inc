typedef struct {
    char *path; /* SDL owns the allocation until the drop handler claims it. */
    TsMosaicSource *source;
    TsTuning tuning;
    size_t first, last;
    TsLoopMode mode;
    int loop;
} MosaicDropFile;

typedef struct {
    SDL_Thread *thread;
    SDL_atomic_t done, cancel;
    uint64_t epoch;
    double start, x;
    int count, overflow, ready;
    MosaicDropFile files[TS_MOSAIC_EVENTS];
} MosaicDropBatch;

typedef struct {
    MosaicDropBatch *collecting, *decoding;
    int discard_files;
} MosaicFileDrop;

static void mosaic_drop_free(MosaicDropBatch *batch)
{
    if(!batch)return;
    if(batch->thread) {
        SDL_AtomicSet(&batch->cancel,1);
        SDL_WaitThread(batch->thread,NULL);
    }
    for(int i=0;i<batch->count;++i) {
        SDL_free(batch->files[i].path);
        ts_mosaic_source_free(batch->files[i].source);
    }
    free(batch);
}

static int mosaic_drop_cancelled(void *userdata)
{
    MosaicDropBatch *batch=userdata;
    return SDL_AtomicGet(&batch->cancel);
}

static int mosaic_drop_decode(void *userdata)
{
    MosaicDropBatch *batch=userdata;
    for(int i=0;i<batch->count && !mosaic_drop_cancelled(batch);++i) {
        MosaicDropFile *file=&batch->files[i];
        TsAudioImport audio;
        char error[160];
        ts_audio_import_init(&audio);
        if(runtime_regular_file(file->path) &&
           ts_audio_import_decode_cancelable(&audio,file->path,mosaic_drop_cancelled,batch,error,sizeof(error)) &&
           !mosaic_drop_cancelled(batch) && audio.sample.sample_rate &&
           (double)audio.sample.frames/audio.sample.sample_rate<=86400) {
            file->source=ts_mosaic_source_prepare(&audio.sample);
            if(file->source) {
                file->tuning=audio.tuning;
                file->loop=audio.has_loop;
                file->mode=audio.loop_mode;
                file->first=audio.has_loop?audio.loop_first:0;
                file->last=audio.has_loop?audio.loop_last:file->source->sample.frames;
                ++batch->ready;
            }
        }
        ts_audio_import_free(&audio);
    }
    SDL_AtomicSet(&batch->done,1);
    return 0;
}

static int mosaic_drop_workspace(const TsUiState *ui,const MosaicController *c)
{
    return ui->mosaic_open && ui->mosaic && !c->active && !ui->file_busy &&
           !ui->midi_learn_active && !ts_ui_foreground_panel_open(ui);
}

static int mosaic_drop_position(SDL_Window *window,const TsUiState *ui,int snap,
                                double *start,double *left)
{
    *start=ui->mosaic_time;
    *left=ui->mosaic_xscroll;
    const char *driver=SDL_GetCurrentVideoDriver();
    /* SDL2's Wayland drop carries the file and window, but no pointer location. */
    if(!driver || strcmp(driver,"wayland")) {
        int raw_x,raw_y,x,y;
        if(driver && (!strcmp(driver,"windows") || !strcmp(driver,"x11"))) {
            int window_x,window_y;
            SDL_GetGlobalMouseState(&raw_x,&raw_y);
            SDL_GetWindowPosition(window,&window_x,&window_y);
            raw_x-=window_x;
            raw_y-=window_y;
        } else SDL_GetMouseState(&raw_x,&raw_y);
        logical_mouse(window,raw_x,raw_y,&x,&y);
        if(x<151 || x>=ts_ui_mosaic_canvas_right(ui) || y<66 || y>=TS_MOSAIC_CANVAS_BOTTOM)return 0;
        *start=ui->mosaic_scroll+(y-66)/ui->mosaic_scale;
        *left+=(x-151)/(ui->mosaic_hscale>0?ui->mosaic_hscale:1);
    }
    if(snap && ui->mosaic->grid.enabled)
        *start=ts_mosaic_grid_snap(ui->mosaic->grid,ui->mosaic_grid_quarter,*start);
    return isfinite(*start) && *start>=0 && *start<=86400 &&
           isfinite(*left) && *left>=0 && *left<=TS_MOSAIC_LAYOUT_LIMIT;
}

static int mosaic_drop_start(MosaicFileDrop *drop,SDL_Window *window,
                              TsUiState *ui,const MosaicController *c)
{
    double start,x;
    if(!mosaic_drop_workspace(ui,c) ||
       !mosaic_drop_position(window,ui,(SDL_GetModState()&KMOD_ALT)!=0,&start,&x))return 0;
    if(drop->decoding) {
        snprintf(ui->status,sizeof(ui->status),"WAIT FOR THE CURRENT MOSAIC DROP TO FINISH");
        drop->discard_files=1;
        return 1;
    }
    MosaicDropBatch *batch=calloc(1,sizeof(*batch));
    if(!batch) {
        snprintf(ui->status,sizeof(ui->status),"MOSAIC DROP: OUT OF MEMORY");
        drop->discard_files=1;
        return 1;
    }
    batch->epoch=ui->mosaic->epoch;
    batch->start=start;
    batch->x=x;
    drop->collecting=batch;
    return 1;
}

static int mosaic_drop_finish(MosaicFileDrop *drop,SDL_Event *event,TsUiState *ui)
{
    MosaicDropBatch *batch=drop->collecting;
    drop->collecting=NULL;
    if(!batch)return 0;
    if(batch->count==1 && !batch->overflow) {
        MosaicDropFile *file=&batch->files[0];
        const char *path=file->path;
        /* Preserve the normal single project, module, or visual-file drop. */
        if(path_is_tsr(path) || path_is_tsp(path) || path_is_module(path) ||
           mosaic_video_path(path) || path_is_directory(path)) {
            event->type=SDL_DROPFILE;
            event->drop.file=file->path;
            file->path=NULL;
            mosaic_drop_free(batch);
            return 0;
        }
    }
    if(batch->overflow) {
        snprintf(ui->status,sizeof(ui->status),"MOSAIC DROP: TOO MANY FILES (MAX %d)",TS_MOSAIC_EVENTS);
    } else if(batch->count) {
        batch->thread=SDL_CreateThread(mosaic_drop_decode,"TapeSister Mosaic Drop",batch);
        if(batch->thread) {
            drop->decoding=batch;
            snprintf(ui->status,sizeof(ui->status),"READING %d FILES FOR MOSAIC / ESC CANCELS",batch->count);
            return 1;
        }
        snprintf(ui->status,sizeof(ui->status),"COULD NOT START MOSAIC DECODER");
    }
    mosaic_drop_free(batch);
    return 1;
}

static int mosaic_drop_event(MosaicFileDrop *drop,SDL_Event *event,SDL_Window *window,
                             TsUiState *ui,const MosaicController *c)
{
    if(event_window_id(event)!=SDL_GetWindowID(window))return 0;
    if(event->type==SDL_KEYDOWN && event->key.keysym.sym==SDLK_ESCAPE &&
       !event->key.repeat && drop->decoding && mosaic_drop_workspace(ui,c)) {
        SDL_AtomicSet(&drop->decoding->cancel,1);
        return 1;
    }
    if(event->type==SDL_DROPBEGIN) {
        mosaic_drop_free(drop->collecting);
        drop->collecting=NULL;
        drop->discard_files=0;
        return mosaic_drop_start(drop,window,ui,c);
    }
    if(event->type==SDL_DROPCOMPLETE) {
        if(drop->discard_files){drop->discard_files=0;return 1;}
        return mosaic_drop_finish(drop,event,ui);
    }
    if(event->type!=SDL_DROPFILE || !event->drop.file)return 0;
    int unframed=!drop->collecting && !drop->discard_files;
    if(unframed && !mosaic_drop_start(drop,window,ui,c))return 0;
    MosaicDropBatch *batch=drop->collecting;
    if(batch && batch->count<TS_MOSAIC_EVENTS) {
        batch->files[batch->count++].path=event->drop.file;
    } else {
        if(batch)batch->overflow=1;
        SDL_free(event->drop.file);
    }
    event->drop.file=NULL;
    if(!unframed)return 1;
    if(drop->discard_files){drop->discard_files=0;return 1;}
    return mosaic_drop_finish(drop,event,ui);
}

static int mosaic_drop_place(SDL_AudioDeviceID device,TsUiState *ui,MosaicDropBatch *batch)
{
    TsMosaic *m=ui->mosaic;
    if(!batch->ready) {
        snprintf(ui->status,sizeof(ui->status),"NO AUDIO CARDS ADDED / DROP WAV, FLAC, MP3 OR OGG VORBIS");
        return 0;
    }
    int free_slots=0;
    for(int i=0;i<TS_MOSAIC_EVENTS;++i)free_slots+=!m->events[i].id;
    if(batch->ready>free_slots) {
        snprintf(ui->status,sizeof(ui->status),"NOT ENOUGH ROOM FOR ALL %d SOUNDS / %d FREE",batch->ready,free_slots);
        return 0;
    }
    double x=batch->x;
    TsMosaicEvent *row=ui->mosaic_ghosts;
    int count=0;
    for(int i=0;i<batch->count;++i) {
        MosaicDropFile *file=&batch->files[i];
        if(!file->source)continue;
        const TsSample *sample=&file->source->sample;
        TsMosaicEvent *card=&row[count++];
        *card=(TsMosaicEvent){.source=file->source,.start=batch->start,.x=x,.width=86,
            .duration=(double)sample->frames/sample->sample_rate,
            .first=file->first,.last=file->last,.tuning=file->tuning,.mode=file->mode,
            .looping=file->loop,.note_count=1,.notes={file->tuning.root_note},.gain=1};
        if(card->looping)card->crossfade=SDL_min((size_t)(sample->sample_rate*.008),(card->last-card->first)/2);
        snprintf(card->name,sizeof(card->name),"%.63s",sample->name);
        x+=card->width+TS_MOSAIC_GUTTER;
    }
    if(!mosaic_space_source_row(m,row,count)) {
        snprintf(ui->status,sizeof(ui->status),"DROP CANNOT FIT AT THIS HORIZONTAL POSITION");
        return 0;
    }
    if(device)SDL_LockAudioDevice(device);
    ts_mosaic_checkpoint(m);
    mosaic_select_only(ui,0);
    for(int i=0,j=0;i<batch->count;++i) {
        MosaicDropFile *file=&batch->files[i];
        if(!file->source)continue;
        TsMosaicEvent *placement=&row[j++];
        /* All files are immutable audio and the entire row was preflighted. */
        TsMosaicEvent *card=ts_mosaic_add(m,file->source,placement->start,placement->x);
        uint64_t id=card->id;
        *card=*placement;
        card->id=id;
        card->revision=1;
        ts_mosaic_source_attach(m,file->source);
        file->source=NULL;
        mosaic_select_add(ui,id);
    }
    if(device)SDL_UnlockAudioDevice(device);
    ui->project_modified=1;
    snprintf(ui->status,sizeof(ui->status),"%d AUDIO CARD%s ADDED / %d FILES SKIPPED",
        count,count==1?"":"S",batch->count-count);
    return 1;
}

static void mosaic_drop_poll(MosaicFileDrop *drop,SDL_AudioDeviceID device,TsUiState *ui,
                             const TsInstrument *instrument,MosaicController *c)
{
    MosaicDropBatch *batch=drop->decoding;
    if(!batch || !SDL_AtomicGet(&batch->done))return;
    int same_scene=ui->mosaic && ui->mosaic->epoch==batch->epoch;
    int cancelled=mosaic_drop_cancelled(batch);
    if(same_scene && !cancelled && ui->mosaic_open &&
       (!mosaic_drop_workspace(ui,c) || c->drag || c->mix_drag || c->pan_active ||
        c->volume_drag || ui->mosaic_grab || ui->mosaic_loop_drag || ui->mosaic_marker_drag ||
        ui->mosaic_recording || ui->mosaic_live_recording))return;
    if(cancelled || !same_scene || !ui->mosaic_open)
        snprintf(ui->status,sizeof(ui->status),"MOSAIC DROP CANCELLED / NO CARDS ADDED");
    else {
        mosaic_sources_refresh(ui,instrument,c);
        if(mosaic_drop_place(device,ui,batch)) {
            ts_mosaic_collect(ui->mosaic);
            mosaic_sources_refresh(ui,instrument,c);
        }
    }
    drop->decoding=NULL;
    mosaic_drop_free(batch);
}
