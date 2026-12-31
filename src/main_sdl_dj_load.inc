static int tracker_dj_load(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,
    TsSamplePages *pages,const TsInstrument *bank,const char *path)
{
    TsMosaic *scene=ui->mosaic;
    if(!scene || !dj_path(path))return 0;
    if(device)SDL_LockAudioDevice(device);
    int busy=scene->playing || scene->section_transport || ts_mosaic_live_count(scene)>0;
    for(int i=0;!busy && i<TS_MOSAIC_EVENTS;++i)busy=scene->events[i].id!=0;
    if(device)SDL_UnlockAudioDevice(device);
    if(busy || ui->mosaic_recording || ui->mosaic_live_recording){
        snprintf(ui->status,sizeof(ui->status),"DJ SET NEEDS AN EMPTY STOPPED MOSAIC / ADD A CANVAS IN GALLERY");
        return 0;
    }
    MosaicDropBatch *batch=calloc(1,sizeof(*batch));
    if(!batch)return 0;
    DjTrack songs[DJ_MAX_SONGS]={0};
    batch->dj=songs;batch->epoch=scene->epoch;
    int ok=0;
    size_t length=0;
    SDL_RWops *input=SDL_RWFromFile(path,"rb");
    char *data=NULL;
    if(input){
        data=SDL_malloc(16385);
        if(data)length=SDL_RWread(input,data,1,16385);
        SDL_RWclose(input);
    }
    if(!data || !length || length>16384 || memchr(data,0,length))goto invalid;
    data[length]=0;
    const char *base=path_basename(path);
    if(base<path || base-path>960)goto invalid;
    char *cursor=data;Sint64 total=0;
    int head=1,version=1;
    while(*cursor){
        char *line=cursor;
        cursor+=strcspn(cursor,"\n");
        if(*cursor)*cursor++=0;
        size_t len=strlen(line);
        if(len && line[len-1]=='\r')line[--len]=0;
        if(head){
            if(!strcmp(line,"TAPESISTER_DJ 2"))version=2;
            else if(strcmp(line,"TAPESISTER_DJ 1"))goto invalid;
            head=0;continue;
        }
        if(version==2 && !strncmp(line,"MEMORY ",7)){
            if(batch->count<2 || !dj_memory_parse(line+7,&songs[batch->count-1]))goto invalid;
            continue;
        }
        int i=batch->count;
        if(i>=DJ_MAX_SONGS)goto invalid;
        int xm=!strncmp(line,"XM ",3);
        if(!xm && strncmp(line,"MOD ",4))goto invalid;
        if(!dj_parse(line+(xm?3:4),&songs[i]))goto invalid;
        char src[1024];
        snprintf(src,sizeof(src),"%.*s%02d.%s",(int)(base-path),path,i+1,xm?"xm":"mod");
        SDL_RWops *f=SDL_RWFromFile(src,"rb");
        Sint64 size=f?SDL_RWsize(f):-1;
        if(f)SDL_RWclose(f);
        if(size<=0 || size>134217728 || (total+=size)>536870912){
            snprintf(ui->status,sizeof(ui->status),"DJ %02d MISSING OR TOO LARGE / KEEP NUMBERED SONGS NEXT TO THE SET",i+1);
            goto done;
        }
        batch->files[i].path=SDL_strdup(src);
        if(!batch->files[i].path)goto invalid;
        ++batch->count;
    }
    if(!batch->count)goto invalid;
    ok=tracker_card_drop_batch(device,audio,ui,pages,bank,batch);
    if(ok){
        ui->mosaic_open=ui->dj_open=ui->mosaic_follow=1;
        ui->dj_index=-1;ui->dj_drag=0;
        ui->mosaic_scroll=ui->mosaic_xscroll=ui->mosaic_time=0;
        ui->mosaic_scale=fmax(.01,fmin(24,250./ts_mosaic_end(scene)));
        ui->mosaic_hscale=1;
        snprintf(ui->status,sizeof(ui->status),"DJ SET / %d TRACKS / SPACE PLAY / CTRL+J DECKS / SAVE AS A NEW PROJECT",batch->count);
    }
    goto done;
invalid:
    snprintf(ui->status,sizeof(ui->status),"INVALID DJ SET AT SONG %02d / NOTHING IMPORTED",batch->count+1);
done:
    SDL_free(data);mosaic_drop_free(batch);return ok;
}
