/* One foreground editor can visit many immutable Mosaic song documents.
   Imported banks belong to this edit session. Project banks at the end of
   the view are borrowed so a blank card can play the normal Sample pages. */
typedef struct {
    TsSamplePages pages;
    size_t owned;
    uint64_t epoch,event,opened_hash;
    int loaded;
} TrackerCardEditor;
static TrackerCardEditor *card_editor;

static void tracker_editor_free(TrackerCardEditor *d)
{
    if(!d)return;
    d->pages.page_count=d->owned;
    ts_sample_pages_free(&d->pages);free(d);
}

static int tracker_editor_share_pages(TrackerCardEditor *d,const TsSamplePages *host,const TsInstrument *bank)
{
    d->owned=d->pages.page_count;
    size_t count=d->owned+host->page_count;
    TsInstrument **list=realloc(d->pages.pages,count*sizeof(*list));
    if(!list)return 0;
    d->pages.pages=list;
    for(size_t i=0;i<host->page_count;++i)
        list[d->owned+i]=(TsInstrument *)ts_sample_pages_page(host,bank,i);
    d->pages.page_count=d->pages.page_capacity=count;d->pages.active_live=0;
    return 1;
}

static int tracker_editor_tile(TsInstrument *bank,int slot,const TsPatternAsset *a,char *error,size_t size)
{
    bank->selected_slot=slot;
    if(!ts_instrument_import_sample(bank,&a->audio->sample,a->looping,a->first,a->last,a->mode,error,size))return 0;
    TsBankSlot *tile=&bank->bank[slot];tile->tile_id=a->tile;
    bank->tuning=bank->audible_tuning=tile->tuning=tile->audible_tuning=a->tuning;
    bank->loop_crossfade_ms=tile->loop_crossfade_ms=1000.0*a->crossfade/a->audio->sample.sample_rate;
    return 1;
}

/* Promote the selected multisample instrument into project Sample pages.
   Stage the new bank and kept mapping before publishing either. */
static int tracker_card_keep(SDL_AudioDeviceID device,TsUiState *ui,TsSamplePages *host,const TsInstrument *active)
{
    TsSamplePages *view=&card_editor->pages;
    const TsTrackerInstrument *v=&view->tracker.instruments[ts_tapehead_selected_instrument()];
    TsInstrument *extra=calloc(1,sizeof(*extra));
    if(!extra)return 0;
    ts_instrument_init(extra);
    int count=0;
    for(unsigned k=0;k<v->sample_count;++k){
        TsTileId tile=v->tiles[k];TsTileLocation loc;
        if(!tile || ts_sample_pages_find_tile(host,active,tile,NULL))continue;
        int duplicate=0;
        for(unsigned j=0;j<k;++j)if(v->tiles[j]==tile)duplicate=1;
        if(duplicate)continue;
        if(!ts_sample_pages_find_tile(view,view->pages[view->active_page],tile,&loc) || loc.page>=card_editor->owned ||
           !ts_instrument_copy_bank_slot_from(extra,count,view->pages[loc.page],loc.slot,ui->status,sizeof(ui->status)))goto fail;
        extra->bank[count++].tile_id=tile;
    }
    TsInstrument **list=NULL;
    if(count){
        if(host->page_count>=TS_MATRIX_LAYOUT_PAGES){snprintf(ui->status,sizeof(ui->status),"SAMPLE PAGE LIMIT REACHED");goto fail;}
        list=malloc((host->page_count+1)*sizeof(*list));
        if(!list)goto fail;
        memcpy(list,host->pages,host->page_count*sizeof(*list));list[host->page_count]=extra;
    }
    if(!ts_tracker_keep_instrument(&host->tracker,v)){free(list);goto fail;}
    if(list){
        TsInstrument **old=host->pages;
        if(device)SDL_LockAudioDevice(device);
        host->pages=list;host->page_capacity=++host->page_count;ui->sample_page_count=host->page_count;
        if(device)SDL_UnlockAudioDevice(device);
        free(old);extra=NULL;
    }
    /* Also reflect the Keep button state when this document is reopened. */
    ts_tracker_keep_instrument(&view->tracker,v);
    ui->project_modified=1;
    snprintf(ui->status,sizeof(ui->status),"KEPT %.22s / %d SAMPLE(S) ADDED TO PROJECT",v->name,count);
    if(extra){ts_instrument_free(extra);free(extra);}return 1;
fail:
    ts_instrument_free(extra);free(extra);return 0;
}

static int tracker_card_open(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,
    TsInstrument *bank,MosaicController *c,TsMosaicEvent *e)
{
    if(!c->pages || card_editor)return 0;
    if(!embedded_open(embedded_host.window,device,audio,ui,c->pages,bank,audio->output_rate>0?audio->output_rate:48000))return 0;
    const TsPatternCard *p=e->source->pattern;
    TrackerCardEditor *d=calloc(1,sizeof(*d));if(!d)return 0;
    if(!ts_sample_pages_init(&d->pages,ui->status,sizeof(ui->status)))goto fail;
    d->owned=1;
    if(!ts_sister_tracker_clone(&d->pages.tracker,&p->score,ui->status,sizeof(ui->status)))goto fail;
    for(int i=0;i<p->asset_count;++i){
        if(i && i%TS_BANK_SLOT_COUNT==0){
            if(!ts_sample_pages_append(&d->pages,ui->status,sizeof(ui->status)))goto fail;
            ++d->owned;
        }
        if(!tracker_editor_tile(d->pages.pages[i/TS_BANK_SLOT_COUNT],i%TS_BANK_SLOT_COUNT,&p->assets[i],ui->status,sizeof(ui->status)))goto fail;
    }
    if(!tracker_editor_share_pages(d,c->pages,bank))goto fail;
    if(!p->asset_count && c->pages->page_count)d->pages.active_page=d->owned+c->pages->active_page;
    d->event=e->id;d->epoch=ui->mosaic->epoch;
    ts_tapehead_project_replaced();
    if(!ts_tapehead_sync(&d->pages,d->pages.pages[d->pages.active_page],audio->output_rate,ui->status,sizeof(ui->status)) ||
       !ts_tapehead_export(&d->pages.tracker,ui->status,sizeof(ui->status))){
        ts_tapehead_project_replaced();ts_tapehead_sync(c->pages,bank,audio->output_rate,NULL,0);goto fail;
    }
    if(p->mode==TS_CARD_PATTERN)ts_tapehead_select_pattern(p->id);
    d->opened_hash=ts_sister_tracker_hash(&d->pages.tracker);
    card_editor=d;ui->tracker_card_editing=1;
    mosaic_drag_end(ui,c);
    tracker_workspace_enter(ui,embedded_host.window,SDL_GetWindowID(embedded_host.window));
    snprintf(ui->status,sizeof(ui->status),"TRACKSISTER CARD / LOAD MODULE OR EDIT NOTES / ESC RETURNS TO MOSAIC");
    return 1;
fail:
    tracker_editor_free(d);return 0;
}

static int tracker_card_finish(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,
    TsSamplePages *host,const TsInstrument *bank)
{
    TrackerCardEditor *d=card_editor;
    if(!d)return 1;
    TsMosaicEvent *e=ui->mosaic && ui->mosaic->epoch==d->epoch?ts_mosaic_find(ui->mosaic,d->event):NULL;
    if(e){
        if(!ts_tapehead_export(&d->pages.tracker,ui->status,sizeof(ui->status)))return 0;
        const TsPatternCard *old=e->source->pattern;
        if(d->loaded || ts_sister_tracker_hash(&d->pages.tracker)!=d->opened_hash){
            int mode=d->loaded?TS_CARD_SONG:old->mode;
            TsPatternId id=mode==TS_CARD_SONG?d->pages.tracker.orders[0]:old->id;
            if(!ts_sister_tracker_pattern_const(&d->pages.tracker,id))id=d->pages.tracker.editor_pattern;
            TsMosaicSource *s=ts_tracker_card_source(ui->mosaic,&d->pages,d->pages.pages[d->pages.active_page],mode,id,ui->status,sizeof(ui->status));
            if(!s)return 0;
            tracker_card_replace(device,ui,e,s);
        }
    }
    ts_tapehead_focus_lost();ts_tapehead_project_replaced();
    /* Rebind the foreground song before releasing any private sample pages. */
    if(!ts_tapehead_sync(host,bank,audio->output_rate,ui->status,sizeof(ui->status)))return 0;
    card_editor=NULL;ui->tracker_card_editing=ui->tracker_card_loading=0;
    tracker_editor_free(d);tracker_workspace_leave(ui);
    return 1;
}

static int tracker_card_load(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,
    TsSamplePages *host,TsInstrument *bank,const char *path)
{
    if(!card_editor)return 0;
    TrackerCardEditor *d=calloc(1,sizeof(*d));if(!d)return 0;
    if(!ts_tapehead_module_prepare(path,&d->pages,ui->status,sizeof(ui->status))){tracker_editor_free(d);return 0;}
    d->owned=d->pages.page_count;
    snprintf(d->pages.tracker.module_name,sizeof(d->pages.tracker.module_name),"%s",path_basename(path));
    TrackerCardEditor *old=card_editor;
    if(!tracker_editor_share_pages(d,host,bank)){tracker_editor_free(d);return 0;}
    if(!ts_tapehead_export(&old->pages.tracker,ui->status,sizeof(ui->status))){tracker_editor_free(d);return 0;}
    ts_tapehead_project_replaced();
    if(!ts_tapehead_sync(&d->pages,d->pages.pages[0],audio->output_rate,ui->status,sizeof(ui->status))){
        ts_tapehead_project_replaced();ts_tapehead_sync(&old->pages,old->pages.pages[old->pages.active_page],audio->output_rate,NULL,0);
        tracker_editor_free(d);return 0;
    }
    d->epoch=old->epoch;d->event=old->event;d->loaded=1;card_editor=d;
    tracker_editor_free(old);ui->tracker_card_loading=0;ui->tracker_open=1;return 1;
}

static int tracker_card_drop_batch(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,
    TsSamplePages *host,const TsInstrument *bank,const MosaicDropBatch *batch)
{
    TsMosaic *scene=ui->mosaic;
    if(batch->epoch!=scene->epoch || !batch->count || (batch->dj && batch->count>DJ_MAX_SONGS))return 0;
    int free_slots=0;
    for(int i=0;i<TS_MOSAIC_EVENTS;++i)free_slots+=!scene->events[i].id;
    if(batch->count>free_slots){snprintf(ui->status,sizeof(ui->status),"NOT ENOUGH ROOM FOR TRACKSISTER CARDS");return 0;}
    if(!ts_tapehead_frame() && !embedded_open(embedded_host.window,device,audio,ui,host,bank,audio->output_rate>0?audio->output_rate:48000))return 0;
    TsMosaicSource *sources[TS_MOSAIC_EVENTS];
    double start=batch->start;
    for(int i=0;i<batch->count;++i){
        TsSamplePages staged={0};
        const char *path=batch->files[i].path;
        if(!ts_tapehead_module_prepare(path,&staged,ui->status,sizeof(ui->status))){
            if(batch->dj){
                char detail[96];snprintf(detail,sizeof(detail),"%.95s",ui->status);
                snprintf(ui->status,sizeof(ui->status),"DJ SONG %02d / %s",i+1,detail);
            }
            goto fail;
        }
        snprintf(staged.tracker.module_name,sizeof(staged.tracker.module_name),"%s",batch->dj?batch->dj[i].label:path_basename(path));
        sources[i]=ts_tracker_card_source(scene,&staged,staged.pages[0],TS_CARD_SONG,
            staged.tracker.orders[0],ui->status,sizeof(ui->status));
        ts_sample_pages_free(&staged);
        if(!sources[i])goto fail;
        if(batch->dj){
            if(!dj_place(&batch->dj[i],sources[i]->pattern,i)){
                snprintf(ui->status,sizeof(ui->status),"CHECK DJ SONG %02d CUES / LENGTH / CHANNELS",i+1);
                goto fail;
            }
            if(batch->dj[i].from_inst && (!i ||
               !dj_memory_bind(&batch->dj[i],sources[i-1]->pattern,sources[i]->pattern))){
                snprintf(ui->status,sizeof(ui->status),"CHECK SHARED SAMPLE OR LOOP AT SONG %02d",i+1);
                goto fail;
            }
            continue;
        }
        if(start>86400){snprintf(ui->status,sizeof(ui->status),"PLAYLIST EXCEEDS MOSAIC TIMELINE");goto fail;}
        start+=sources[i]->pattern->duration;
    }
    if(device)SDL_LockAudioDevice(device);
    if(!scene->pattern_engine)scene->pattern_engine=ts_pattern_engine_create();
    if(!scene->pattern_engine || !ts_mosaic_reserve_patterns(scene,batch->count)){
        if(device)SDL_UnlockAudioDevice(device);
        snprintf(ui->status,sizeof(ui->status),"CANNOT ALLOCATE TRACKSISTER PLAYBACK");goto fail;
    }
    if(batch->dj)for(int i=0;i<batch->count;++i)
        ts_pattern_cue(sources[i]->pattern,batch->dj[i].in,
            audio->output_rate>0?audio->output_rate:48000,batch->dj[i].tempo);
    ts_mosaic_checkpoint(scene);mosaic_select_only(ui,0);start=batch->start;
    TsMosaicEvent *previous=NULL;
    if(batch->dj){scene->dj_left=scene->dj_right=0;ts_mosaic_seek(scene,0);}
    for(int i=0;i<batch->count;++i){
        if(batch->dj)start=batch->dj[i].start;
        TsMosaicEvent *e=ts_mosaic_add(scene,sources[i],start,batch->dj?12+205*(i%2):batch->x);
        if(batch->dj){
            dj_apply(scene,e,batch->dj,i,batch->count);
            if(previous && batch->dj[i].from.key){
                previous->memory_out=batch->dj[i].from;previous->memory_out.peer=e->id;
                e->memory_in=batch->dj[i].to;e->memory_in.peer=previous->id;
            }
            previous=e;
        }
        e->looping=0;mosaic_select_add(ui,e->id);start+=e->duration;
    }
    if(device)SDL_UnlockAudioDevice(device);
    ui->project_modified=1;
    snprintf(ui->status,sizeof(ui->status),"%d TRACKSISTER SONG CARD(S) / RIGHT CLICK FOR PATTERNS",batch->count);
    return 1;
fail:
    ts_mosaic_collect(scene);return 0;
}
