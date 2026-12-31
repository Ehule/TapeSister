static TsMosaicSourceKey mosaic_source_key(const TsUiState *ui,int n)
{
    return (TsMosaicSourceKey){ui->mosaic_sources[n].bank_page,
        ui->mosaic_sources[n].bank_slot,ui->mosaic_sources[n].event};
}
static int mosaic_source_key_equal(TsMosaicSourceKey a,TsMosaicSourceKey b)
{return a.event==b.event && a.page==b.page && a.slot==b.slot;}
static void mosaic_source_audition(SDL_AudioDeviceID device,TsUiState *ui,
    const TsInstrument *instrument,MosaicController *c)
{
    int n=ui->mosaic_source_selected;
    if(n<0 || n>=ui->mosaic_source_count || !ui->mosaic_sources[n].sample)return;
    TsMosaicSourceKey key=mosaic_source_key(ui,n);
    if(c->audition_epoch==ui->mosaic->epoch && ui->mosaic->audition_id &&
       ui->mosaic->audition_source.source && mosaic_source_key_equal(key,c->audition_key)) {
        if(device)SDL_LockAudioDevice(device);ts_mosaic_audition(ui->mosaic,0);if(device)SDL_UnlockAudioDevice(device);
        return;
    }
    mosaic_source_drag(ui,instrument,c,n);
    if(c->source_drag.source) {
        if(device)SDL_LockAudioDevice(device);ts_mosaic_audition_source(ui->mosaic,&c->source_drag);if(device)SDL_UnlockAudioDevice(device);
        c->audition_key=key;c->audition_epoch=ui->mosaic->epoch;
    }
    mosaic_drag_end(ui,c);
    ts_mosaic_collect(ui->mosaic);
}
static int mosaic_source_open(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,
    TsInstrument *instrument,MosaicController *c,TransformController *transform,int n)
{
    if(transform->worker) {snprintf(ui->status,sizeof(ui->status),"WAIT FOR THE CURRENT EDIT TO FINISH");return 0;}
    if(ui->mosaic_sources[n].event)return mosaic_enter(device,audio,ui,instrument,c,ui->mosaic_sources[n].event);
    if(ui->mosaic_sources[n].source && ui->mosaic_sources[n].source->pattern){
        mosaic_pattern_editor(device,ui,c,ui->mosaic_sources[n].source->pattern);
        return 1;
    }
    int page=ui->mosaic_sources[n].bank_page,slot=ui->mosaic_sources[n].bank_slot;
    if(audio->capture.state!=TS_CAPTURE_IDLE || ui->input_meter_active ||
       (c->pages && (!c->pages->active_live || c->pages->mosaic_bank))) {
        snprintf(ui->status,sizeof(ui->status),"FINISH CAPTURE AND RETURN TO SAMPLE PAGES TO EDIT THIS SOURCE");return 0;
    }
    if(!runtime_note_preserve_workspace(device,audio,ui))return 0;
    lock_edit(device,audio);
    int ok=(!c->pages || ts_sample_pages_switch(c->pages,instrument,(size_t)page,ui->status,sizeof(ui->status))) &&
        ts_instrument_select_bank(instrument,slot,ui->status,sizeof(ui->status));
    if(ok) {
        ts_mosaic_audition(ui->mosaic,0);
        ts_sister_runtime_set_page(&audio->sister,(size_t)page,instrument);
        ui->sample_page=page;ui->sample_page_count=c->pages?(int)c->pages->page_count:1;
        ui->mosaic_open=ui->tracker_open=0;ui->bank_view_slot=-1;ui->audition_source=TS_AUDITION_CURRENT;
        ui->show_keyboard=ui->show_recipes=ui->show_ingredients=0;
        ts_ui_reset_parent_view(ui,instrument->parent.frames);
    }
    unlock_edit(device,audio,ui,instrument);
    if(ok)snprintf(ui->status,sizeof(ui->status),"SOURCE SOUND %02d / PAGE %02d - CANVAS / CTRL+M RETURNS TO MOSAIC",page*TS_BANK_SLOT_COUNT+slot+1,page+1);
    return ok;
}
static void mosaic_picks_sync(TsUiState *ui,const MosaicController *c)
{
    ui->mosaic_source_pick_count=c->picked_count;
    memcpy(ui->mosaic_source_picks,c->picked_keys,c->picked_count*sizeof(c->picked_keys[0]));
}
static void mosaic_picks_clear(TsUiState *ui,MosaicController *c)
{
    if(c->picked_epoch==ui->mosaic->epoch)for(int i=0;i<c->picked_count;++i)
        if(c->picked_sources[i].source->pins)--c->picked_sources[i].source->pins;
    c->picked_count=ui->mosaic_source_pick_count=0;
}
static void mosaic_pick_remove(TsUiState *ui,MosaicController *c,int at)
{
    --c->picked_sources[at].source->pins;--c->picked_count;
    memmove(c->picked_sources+at,c->picked_sources+at+1,(c->picked_count-at)*sizeof(c->picked_sources[0]));
    memmove(c->picked_keys+at,c->picked_keys+at+1,(c->picked_count-at)*sizeof(c->picked_keys[0]));
    mosaic_picks_sync(ui,c);
}
static void mosaic_pick_add(TsUiState *ui,MosaicController *c)
{
    if(c->picked_count==TS_MOSAIC_EVENTS)return;
    c->picked_sources[c->picked_count]=c->source_drag;
    c->picked_keys[c->picked_count++]=c->source_key;++c->source_drag.source->pins;
    c->picked_epoch=ui->mosaic->epoch;mosaic_picks_sync(ui,c);
}
static int mosaic_space_source_row(TsMosaic *m,TsMosaicEvent *row,int count)
{
    /* Space the row as one rigid group; selection order and common start stay fixed. */
    for(int pass=0;m->auto_space && pass<TS_MOSAIC_EVENTS;++pass) {
        double shift=0;
        for(int i=0;i<count;++i)for(int j=0;j<TS_MOSAIC_EVENTS;++j) {
            const TsMosaicEvent *a=&row[i],*b=&m->events[j];
            if(!b->id || a->start>=b->start+b->duration || b->start>=a->start+a->duration)continue;
            if(a->x<b->x+b->width+TS_MOSAIC_GUTTER && b->x<a->x+a->width+TS_MOSAIC_GUTTER)
                shift=fmax(shift,b->x+b->width+TS_MOSAIC_GUTTER-a->x);
        }
        if(shift<=0)break;
        for(int i=0;i<count;++i)row[i].x+=shift;
    }
    return row[count-1].x<=TS_MOSAIC_LAYOUT_LIMIT;
}
static int mosaic_source_preview(TsUiState *ui,MosaicController *c,int x,int y)
{
    ui->mosaic_ghost_count=0;
    if(x<151 || x>=ts_ui_mosaic_canvas_right(ui) || y<66 || y>=TS_MOSAIC_CANVAS_BOTTOM)return 0;
    double start=ui->mosaic_scroll+(y-66)/ui->mosaic_scale;
    if(ui->mosaic->grid.enabled && (SDL_GetModState()&KMOD_ALT))start=ts_mosaic_grid_snap(ui->mosaic->grid,ui->mosaic_grid_quarter,start);
    double left=ui->mosaic_xscroll+(x-151)/(ui->mosaic_hscale>0?ui->mosaic_hscale:1);
    int count=c->source_group?c->picked_count:1;
    if(!count || start>86400)return 0;
    for(int i=0;i<count;++i) {
        TsMosaicEvent *e=&ui->mosaic_ghosts[i];*e=c->source_group?c->picked_sources[i]:c->source_drag;
        if(!e->source || e->duration<=0 || e->duration>86400)return 0;
        e->start=start;e->x=left;left+=e->width+TS_MOSAIC_GUTTER;
    }
    if(!mosaic_space_source_row(ui->mosaic,ui->mosaic_ghosts,count))return 0;
    ui->mosaic_ghost_count=count;return 1;
}
/* Prepare whole sets on the UI thread; notes retain their old generations
   after a source is deselected, edited, or removed from the browser. */
static int mosaic_keyboard_group_select(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,
    const TsInstrument *instrument,MosaicController *c,int seed_selected)
{
    int count=c->picked_count;
    if(!count && seed_selected && ui->mosaic_source_selected>=0) {
        mosaic_source_drag(ui,instrument,c,ui->mosaic_source_selected);
        c->source_key=mosaic_source_key(ui,ui->mosaic_source_selected);
        if(c->source_drag.source)mosaic_pick_add(ui,c);
        mosaic_drag_end(ui,c);count=c->picked_count;
    }
    if(count>TS_PERFORMANCE_VOICE_LIMIT) {
        snprintf(ui->status,sizeof(ui->status),"SOURCE SET KEPT / AT MOST %d AUDIO LAYERS",TS_PERFORMANCE_VOICE_LIMIT);return 0;
    }
    size_t bytes=(size_t)count*(sizeof(TsPerformancePreparedSource)+sizeof(TsMosaicSourceKey)+sizeof(uint64_t));
    TsPerformancePreparedSource *next=count?calloc(1,bytes):NULL;
    if(count && !next){snprintf(ui->status,sizeof(ui->status),"SOURCE SET KEPT / NOT ENOUGH MEMORY");return 0;}
    TsMosaicSourceKey *keys=count?(TsMosaicSourceKey *)(next+count):NULL;
    uint64_t *hashes=count?(uint64_t *)(keys+count):NULL;
    int made=0,patterns=0;
    for(int i=0;i<count;++i) {
        const TsMosaicEvent *e=&c->picked_sources[i];TsMosaicSourceKey key=c->picked_keys[i];
        if(e->source->input_first || e->source->pattern || e->source->video_path[0]){++patterns;continue;}
        TsPerformancePreparedSource *to=&next[made];uint64_t hash=e->source->hash;
        if(audio->mosaic_source_epoch==ui->mosaic->epoch)for(int n=0;n<audio->mosaic_source_count;++n)
            if(mosaic_source_key_equal(key,audio->mosaic_source_keys[n]) && hash==audio->mosaic_source_hashes[n]) {
                to->generation=audio->mosaic_source_set[n].generation;ts_performance_sample_retain(to->generation);break;
            }
        if(!to->generation)to->generation=ts_performance_prepare_sample(&audio->mosaic_source_performance,&e->source->sample);
        if(!to->generation)goto failed;
        to->tuning=e->tuning;to->first=e->first;to->last=e->last;to->crossfade=e->crossfade;to->mode=e->mode;
        to->looping=e->looping;to->route=e->output_route;
        if(key.page>=0 && key.slot>=0) {
            const TsInstrument *bank=c->pages?ts_sample_pages_page(c->pages,instrument,(size_t)key.page):instrument;
            if(!bank)goto failed;
            const TsBankSlot *b=&bank->bank[key.slot];to->tile=b->tile_id;to->route=b->output_route;
            to->looping=key.slot==bank->selected_slot?bank->has_loop:b->has_loop;
        }
        keys[made]=key;hashes[made]=hash;++made;
    }
    /* UI-only descriptor ownership; callback voices only read retained samples. */
    if(device)SDL_LockAudioDevice(device);
    runtime_mosaic_sources_clear_selection(audio);
    audio->mosaic_source_set=next;audio->mosaic_source_keys=keys;audio->mosaic_source_hashes=hashes;
    audio->mosaic_source_count=made;audio->mosaic_source_epoch=ui->mosaic->epoch;
    if(device)SDL_UnlockAudioDevice(device);
    ui->mosaic_source_key_count=made;
    snprintf(ui->status,sizeof(ui->status),patterns?"SOURCE KEYS: %d AUDIO LAYERS / PATTERNS REMAIN ARRANGEMENT SOURCES":
        "SOURCE KEYS: %d AUDIO LAYERS / SHIFT-CLICK ADD / CTRL-CLICK TOGGLE",made);
    return 1;
failed:
    for(int n=0;n<=made && n<count;++n)ts_performance_sample_release(next[n].generation);
    free(next);ts_performance_collect_retired(&audio->mosaic_source_performance);
    snprintf(ui->status,sizeof(ui->status),"SOURCE SET KEPT / COULD NOT PREPARE ALL SELECTED SOUNDS");return 0;
}
static int mosaic_sources_event(const SDL_Event *event,SDL_AudioDeviceID device,
    AudioState *audio,TsUiState *ui,TsInstrument *instrument,MosaicController *c,
    TransformController *transform,int x,int y,SDL_Keymod mod)
{
    int down=event->type==SDL_MOUSEBUTTONDOWN,up=event->type==SDL_MOUSEBUTTONUP;
    int motion=event->type==SDL_MOUSEMOTION;
    if(down && event->button.button==SDL_BUTTON_LEFT && x>=TS_MOSAIC_SOURCE_KEYS_X && x<108 &&
       y>=TS_MOSAIC_SOURCE_KEYS_Y && y<TS_MOSAIC_SOURCE_KEYS_Y+11) {
        if(!ui->mosaic_source_keys && !mosaic_keyboard_group_select(device,audio,ui,instrument,c,1))return 1;
        ui->mosaic_source_keys^=1;
        snprintf(ui->status,sizeof(ui->status),ui->mosaic_source_keys?
            "SOURCE KEYS ON / SELECTED AUDIO SOURCES FOLLOW QWERTY AND MIDI":"SOURCE KEYS OFF / MOSAIC EDIT SHORTCUTS RESTORED");return 1;
    }
    int sidebar=x>=10 && x<108 && y>=74 && y<TS_MOSAIC_SOURCE_PAGE_Y;
    if(motion && sidebar && !c->drag && !c->mix_drag && !c->volume_drag && !c->pan_active) {
        int local=((y-74)/34)*2+(x-10)/49,n=ui->mosaic_source_offset+local;
        if(local<16 && (x-10)%49<44 && (y-74)%34<28 && n<ui->mosaic_source_count) {
            if(ui->mosaic_sources[n].input_first){
                unsigned first=ui->mosaic_sources[n].input_first,channels=ui->mosaic_sources[n].input_channels;
                if(first>TS_AUDIO_CHANNEL_CAPACITY)snprintf(ui->mosaic_source_hover,sizeof(ui->mosaic_source_hover),"%s",
                    first==TS_MOSAIC_CARD?"SELECT AN AUDIO CARD OR LIVE LOOP THEN DRAG CARD / F9 TO PATCH":
                    "LIVE TILES / PLAY THE SAMPLE BANK OR LAUNCH LOOPS / F9 TO PATCH");
                else if(channels==2)snprintf(ui->mosaic_source_hover,sizeof(ui->mosaic_source_hover),
                    "STEREO IN %u/%u / DRAG TO TIMELINE / F9 TO PATCH",first,first+1);
                else snprintf(ui->mosaic_source_hover,sizeof(ui->mosaic_source_hover),
                    "MONO IN %u / DRAG TO TIMELINE / F9 TO PATCH",first);
                return 1;
            }
            const TsSample *sample=ui->mosaic_sources[n].sample;
            if(sample) {
                const char *name=ui->mosaic_sources[n].name;
                if(ui->mosaic_sources[n].event)snprintf(ui->mosaic_source_hover,sizeof(ui->mosaic_source_hover),
                    "%s %llu / %.63s / SOURCE: %.35s",ui->mosaic_source_filter==TS_MOSAIC_BROWSER_LOOPS?"LOOP":"CARD",
                    (unsigned long long)ui->mosaic_sources[n].event,name?name:sample->name,sample->name);
                else snprintf(ui->mosaic_source_hover,sizeof(ui->mosaic_source_hover),"%s",sample->name);
                return 1;
            }
        }
    }
    if(down && sidebar && (event->button.button==SDL_BUTTON_RIGHT ||
       (event->button.button==SDL_BUTTON_LEFT && event->button.clicks>=2 && !(mod&(KMOD_CTRL|KMOD_SHIFT|KMOD_ALT|KMOD_GUI))))) {
        int n=ui->mosaic_source_offset+((y-74)/34)*2+(x-10)/49;
        if(n>=ui->mosaic_source_count || !ui->mosaic_sources[n].sample)return 1;
        mosaic_drag_end(ui,c);mosaic_picks_clear(ui,c);ui->mosaic_source_selected=n;
        if(event->button.button==SDL_BUTTON_RIGHT && !ui->mosaic_sources[n].event && ui->mosaic_sources[n].source && ui->mosaic_sources[n].source->pattern && (y-74)%34>=16){
            mosaic_pattern_notices(ui,instrument,c,2);return 1;
        }
        if(ui->mosaic_source_keys)mosaic_keyboard_group_select(device,audio,ui,instrument,c,1);
        if(event->button.button==SDL_BUTTON_LEFT)mosaic_source_open(device,audio,ui,instrument,c,transform,n);
        else {
            if(ui->mosaic_sources[n].event) {
                mosaic_select_only(ui,ui->mosaic_sources[n].event);
                snprintf(ui->status,sizeof(ui->status),"PLACED CARD %llu SELECTED / DOUBLE CLICK TO EDIT ITS COPY",(unsigned long long)ui->mosaic_sources[n].event);
                return 1;
            }
            uint64_t primary=ui->mosaic_selected;TsMosaicSource *source=ui->mosaic_sources[n].source;
            mosaic_select_only(ui,0);int count=0;
            for(int i=0;i<TS_MOSAIC_EVENTS;++i)if(ui->mosaic->events[i].id && ui->mosaic->events[i].source==source) {
                mosaic_select_add(ui,ui->mosaic->events[i].id);++count;
                if(ui->mosaic->events[i].id==primary)ui->mosaic_selected=primary;
            }
            snprintf(ui->status,sizeof(ui->status),"%d SOURCE INSTANCE%s SELECTED",count,count==1?"":"S");
        }
        return 1;
    }
    if(down && event->button.button==SDL_BUTTON_LEFT && sidebar) {
        int n=ui->mosaic_source_offset+((y-74)/34)*2+(x-10)/49;
        if(ui->mosaic_source_filter==TS_MOSAIC_BROWSER_INPUTS && y>=311 && y<327){
            const TsMosaicEvent *input=ts_mosaic_find(ui->mosaic,ui->mosaic_selected);
            if(input && input->source->input_first)return mosaic_enter(device,audio,ui,instrument,c,input->id);
            snprintf(ui->status,sizeof(ui->status),"SELECT A ROUTING CARD FIRST / DOUBLE CLICK IT TO EDIT");return 1;
        }
        if(ui->mosaic_source_filter==TS_MOSAIC_BROWSER_INPUTS &&
           (n>=ui->mosaic_source_count || !ui->mosaic_sources[n].input_first || (x-10)%49>=44 || (y-74)%34>=28))return 1;
        mosaic_drag_end(ui,c);mosaic_source_drag(ui,instrument,c,n);
        if(!c->source_drag.source)return 1;
        if(!ui->mosaic_source_keys && !(mod&(KMOD_CTRL|KMOD_SHIFT|KMOD_ALT|KMOD_GUI)))mosaic_keyboard_select(device,audio,ui,instrument,c,n);
        mosaic_select_only(ui,0);
        c->source_key=mosaic_source_key(ui,n);c->drag_x=x;c->drag_y=y;
        int at=0;for(;at<c->picked_count;++at)if(mosaic_source_key_equal(c->source_key,c->picked_keys[at]))break;
        if(ui->mosaic_source_keys && !(mod&(KMOD_CTRL|KMOD_SHIFT|KMOD_ALT|KMOD_GUI)) && at<c->picked_count) {
            --c->picked_sources[at].source->pins;c->picked_sources[at]=c->source_drag;++c->source_drag.source->pins;
        }
        if(mod&KMOD_CTRL) {
            if(at<c->picked_count)mosaic_pick_remove(ui,c,at);else mosaic_pick_add(ui,c);
            mosaic_drag_end(ui,c);
            if(ui->mosaic_source_keys)mosaic_keyboard_group_select(device,audio,ui,instrument,c,0);
        } else {
            if(mod&KMOD_SHIFT) {
                if(at<c->picked_count)c->source_toggle=at+1;else mosaic_pick_add(ui,c);
            } else if(at==c->picked_count)mosaic_picks_clear(ui,c);
            c->source_group=c->picked_count>0;
        }
        if(ui->mosaic_source_filter==TS_MOSAIC_BROWSER_INPUTS)
            snprintf(ui->status,sizeof(ui->status),"DROP ON TIMELINE / OVERLAP TO FADE / DOUBLE CLICK TO EDIT");
        else if(!ui->mosaic_source_keys)snprintf(ui->status,sizeof(ui->status),"SOURCES: SHIFT CLICK ADD / DRAG ROW / CTRL+R SCATTER");
        return 1;
    }
    if(c->drag!=3)return 0;
    if(motion) {
        if(abs(x-c->drag_x)>=3 || abs(y-c->drag_y)>=3)c->drag_moved=1;
        mosaic_source_preview(ui,c,x,y);return 1;
    }
    if(up && event->button.button==SDL_BUTTON_LEFT) {
        if(mosaic_source_preview(ui,c,x,y)) {
            int free_slots=0,count=ui->mosaic_ghost_count;
            for(int i=0;i<TS_MOSAIC_EVENTS;++i)free_slots+=!ui->mosaic->events[i].id;
            if(count>free_slots)snprintf(ui->status,sizeof(ui->status),"NOT ENOUGH ROOM FOR ALL %d SOURCES / %d FREE",count,free_slots);
            else {
                if(device)SDL_LockAudioDevice(device);
                ts_mosaic_checkpoint(ui->mosaic);mosaic_select_only(ui,0);
                for(int i=0;i<count;++i) {
                    TsMosaicEvent *preview=&ui->mosaic_ghosts[i];
                    TsMosaicEvent *e=ts_mosaic_add(ui->mosaic,preview->source,preview->start,preview->x);
                    uint64_t id=e->id;*e=*preview;e->id=id;e->revision=1;
                    ts_mosaic_input_label(ui->mosaic,e);mosaic_select_add(ui,id);
                }
                if(device)SDL_UnlockAudioDevice(device);
                if(!ui->mosaic_source_keys)mosaic_picks_clear(ui,c);
                if(c->source_drag.source->input_first){
                    ui->project_modified=1;
                    snprintf(ui->status,sizeof(ui->status),"F9 / PATCH EACH INPUT CARD TO ITS OWN EFFECT");
                } else snprintf(ui->status,sizeof(ui->status),"%d CARDS ADDED / FIRST IS PRIMARY / CTRL+R SCATTER",count);
            }
        } else if(!c->drag_moved && sidebar &&
            ui->mosaic_source_offset+((y-74)/34)*2+(x-10)/49==c->drag_slot) {
            if(c->source_toggle)mosaic_pick_remove(ui,c,c->source_toggle-1);
            else if(!c->source_group)mosaic_pick_add(ui,c);
        }
        mosaic_drag_end(ui,c);ts_mosaic_collect(ui->mosaic);mosaic_sources_refresh(ui,instrument,c);
        if(ui->mosaic_source_keys)mosaic_keyboard_group_select(device,audio,ui,instrument,c,0);return 1;
    }
    return 0;
}
