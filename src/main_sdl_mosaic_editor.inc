/* The main window is a view of one event document. Park the sample bank while
   editing; callback voices always read Mosaic's immutable sources. */
struct MosaicController {
    TsSamplePages *pages;
    TsInstrument *bank;
    TsInstrument *documents[TS_MOSAIC_EVENTS];
    uint64_t document_ids[TS_MOSAIC_EVENTS], document_epochs[TS_MOSAIC_EVENTS];
    uint64_t ui_epoch, drag_epoch;
    const float *bank_data[TS_BANK_SLOT_COUNT];
    uint32_t bank_revision[TS_BANK_SLOT_COUNT], bank_rate[TS_BANK_SLOT_COUNT];
    uint8_t bank_channels[TS_BANK_SLOT_COUNT];
    int bank_page, main_bank, browser_initialized;
    size_t bank_frames[TS_BANK_SLOT_COUNT];
    uint64_t bank_hash[TS_BANK_SLOT_COUNT];
    int pattern_ready,was_tracker;
    TsMosaicSource *pattern_sources[256];
    TsPatternId pattern_ids[256];
    int pattern_count, pattern_scan;
    uint64_t pattern_notice[256], pattern_owner, pattern_epoch;
    int pattern_prompt;
    TsMosaicEvent source_drag;
    TsMosaicSourceKey source_key, picked_keys[TS_MOSAIC_EVENTS];
    TsMosaicSourceKey audition_key;
    uint64_t audition_epoch;
    int source_group, source_toggle;
    uint64_t shift_toggle, box_primary;
    uint64_t box_selection[TS_MOSAIC_EVENTS], box_order[TS_MOSAIC_EVENTS];
    uint64_t active, pending_id, pending_revision, pending_epoch;
    const float *seen_data;
    uint32_t seen_revision;
    size_t seen_frames;
    int audio_dirty, resume_exit;
    TsMosaicEvent picked_sources[TS_MOSAIC_EVENTS], scatter_pool[TS_MOSAIC_EVENTS];
    int picked_count, scatter_pool_count, scatter_from_sources;
    uint64_t picked_epoch, scatter_epoch;
    uint32_t scatter_seed, scatter_note_seed, scatter_mix_seed[3];
    int scatter_layout_touched;
    int zoom_saved;
    double zoom_scroll, zoom_xscroll, zoom_scale, zoom_hscale;
    double loop_anchor, loop_pointer;
    uint64_t loop_epoch;
    int pan_active, pan_moved, pan_x, pan_y;
    int hover_valid, hover_x, hover_y;
    int marker_y, marker_moved;
    double marker_time, marker_scale;
    uint64_t marker_epoch;
    double pan_scroll, pan_xscroll, pan_scale, pan_hscale;
    int mix_drag, mix_changed;
    int volume_drag;
    double volume_position, volume_end;
    float volume_value;
    uint64_t volume_epoch;
    uint64_t mix_epoch;
    SDL_Event exit_event;
    int drag, drag_slot, drag_x, drag_y, drag_moved, drag_copy;
    uint64_t drag_event; /* Grabbed card; independent of the selection primary. */
    double drag_start, drag_duration, drag_left, drag_width, drag_xscroll;
    int drag_pointer_x, drag_pointer_y;
    Uint32 drag_scroll_ms;
    uint64_t card_mix_event;
    double fade_in,fade_out,card_pan,card_pan_span; /* Opening values of direct card mix drags. */
    TsMosaic *clipboard; /* Owns copied sources across Gallery scene lifetimes. */
    int fm_parked, fm_edit_exit, portal_return_fm;
    uint64_t fm_owner, fm_epoch;
};

static int mosaic_same_audio(const TsSample *a,const TsSample *b)
{
    return a->data && b->data && a->frames==b->frames && a->sample_rate==b->sample_rate && a->channels==b->channels &&
        !memcmp(a->data,b->data,a->frames*a->channels*sizeof(float));
}
static int mosaic_chosen(const TsUiState *ui,int i)
{
    uint64_t id=ui->mosaic->events[i].id;
    return id && (id==ui->mosaic_selected || id==ui->mosaic_selection[i]);
}
static void mosaic_selection_repair(TsUiState *ui)
{
    uint64_t first=0,order=UINT64_MAX;
    for(int i=0;i<TS_MOSAIC_EVENTS;++i) {
        uint64_t id=ui->mosaic->events[i].id;
        if(id && (ui->mosaic_selection[i]==id || ui->mosaic_selected==id)) {
            ui->mosaic_selection[i]=id;
            if(!ui->mosaic_selection_order[i])ui->mosaic_selection_order[i]=++ui->mosaic_selection_serial;
            if(ui->mosaic_selection_order[i]<order){first=id;order=ui->mosaic_selection_order[i];}
        } else ui->mosaic_selection[i]=ui->mosaic_selection_order[i]=0;
    }
    if(!ts_mosaic_find(ui->mosaic,ui->mosaic_selected))ui->mosaic_selected=first;
}
static void mosaic_select_add(TsUiState *ui,uint64_t id)
{
    ui->mosaic_marker_range_pending=0;
    TsMosaicEvent *e=ts_mosaic_find(ui->mosaic,id);if(!e)return;
    int i=(int)(e-ui->mosaic->events);
    if(ui->mosaic_selection[i]!=id || !ui->mosaic_selection_order[i]) {
        ui->mosaic_selection[i]=id;ui->mosaic_selection_order[i]=++ui->mosaic_selection_serial;
    }
    if(!ts_mosaic_find(ui->mosaic,ui->mosaic_selected))ui->mosaic_selected=id;
}
static void mosaic_select_only(TsUiState *ui,uint64_t id)
{
    ui->mosaic_marker_range_pending=0;
    memset(ui->mosaic_selection,0,sizeof(ui->mosaic_selection));
    memset(ui->mosaic_selection_order,0,sizeof(ui->mosaic_selection_order));
    ui->mosaic_selection_serial=ui->mosaic_selected=0;mosaic_select_add(ui,id);
}
static void mosaic_select_remove(TsUiState *ui,uint64_t id)
{
    ui->mosaic_marker_range_pending=0;
    TsMosaicEvent *e=ts_mosaic_find(ui->mosaic,id);if(!e)return;
    int i=(int)(e-ui->mosaic->events);ui->mosaic_selection[i]=ui->mosaic_selection_order[i]=0;
    if(ui->mosaic_selected==id)ui->mosaic_selected=0;
    mosaic_selection_repair(ui);
}
static int mosaic_selected_events(const TsUiState *ui,TsMosaicEvent *events)
{
    int count=0,order[TS_MOSAIC_EVENTS],others=0;
    const TsMosaicEvent *primary=ts_mosaic_find(ui->mosaic,ui->mosaic_selected);
    if(primary)events[count++]=*primary;
    for(int i=0;i<TS_MOSAIC_EVENTS;++i)if(mosaic_chosen(ui,i) && &ui->mosaic->events[i]!=primary) {
        int at=others++;
        while(at>0 && ui->mosaic_selection_order[order[at-1]]>ui->mosaic_selection_order[i]) {
            order[at]=order[at-1];--at;
        }
        order[at]=i;
    }
    for(int i=0;i<others;++i)events[count++]=ui->mosaic->events[order[i]];
    return count;
}
static void mosaic_drag_end(TsUiState *ui,MosaicController *c)
{
    if(c->drag_epoch==ui->mosaic->epoch && c->source_drag.source && c->source_drag.source->pins)
        --c->source_drag.source->pins;
    c->source_group=c->source_toggle=0;c->shift_toggle=0;
    c->source_drag=(TsMosaicEvent){0};c->drag=0;c->drag_moved=0;c->drag_copy=0;c->drag_scroll_ms=0;c->drag_event=0;
    ui->mosaic_grab=0;ui->mosaic_grab_x=ui->mosaic_grab_time=0;
    ui->mosaic_scale_anchor=0;ui->mosaic_scale_delta=0;
    ui->mosaic_resize_event=0;ui->mosaic_resize_part=0;
    ui->mosaic_ghost_count=ui->mosaic_box=0;c->volume_drag=0;
    c->card_mix_event=ui->mosaic_card_mix_event=0;ui->mosaic_card_mix_part=ui->mosaic_card_mix_group=0;
    ui->mosaic_source_hover[0]=0;
    ui->mosaic_hover_event=0;c->hover_valid=0;
    c->pan_active=c->pan_moved=ui->mosaic_loop_drag=ui->mosaic_marker_drag=0;
}
/* Library pages and placed-card pages have independent counts and positions.
   Browsing never swaps the live bank or creates a sample/document. */
#include "main_sdl_mosaic_pattern_update.inc"

static TsMosaicSource *tracker_card_blank(TsMosaic *scene,char *error,size_t size)
{
    TsSamplePages pages={0};
    ts_sister_tracker_init(&pages.tracker);
    TsPatternId id;
    TsMosaicSource *s=NULL;
    if(ts_sister_tracker_add_pattern(&pages.tracker,64,&id,error,size) &&
       ts_sister_tracker_insert_order(&pages.tracker,0,id,error,size))
        s=ts_tracker_card_source(scene,&pages,NULL,TS_CARD_SONG,id,error,size);
    ts_sister_tracker_free(&pages.tracker);
    return s;
}

static int tracker_card_open(SDL_AudioDeviceID,AudioState *,TsUiState *,TsInstrument *,MosaicController *,TsMosaicEvent *);
static void mosaic_pattern_sources(TsUiState *ui,const TsInstrument *instrument,MosaicController *c)
{
    if(!c->pages)return;
    int pages=(c->pattern_count+16)/16;if(pages<1)pages=1;
    if(ui->mosaic_source_page>=pages)ui->mosaic_source_page=pages-1;
    memset(ui->mosaic_sources,0,sizeof(ui->mosaic_sources));ui->mosaic_source_count=16;ui->mosaic_source_offset=0;ui->mosaic_source_pages=pages;
    for(int slot=0;slot<16;++slot){int i=ui->mosaic_source_page*16+slot;if(i==c->pattern_count){
            ui->mosaic_sources[slot].bank_page=-3;
            ui->mosaic_sources[slot].name="New TrackSister";break;
        }
        if(!c->pattern_sources[i]){c->pattern_sources[i]=ts_pattern_source(ui->mosaic,c->pages,instrument,c->pattern_ids[i],ui->status,sizeof(ui->status));if(c->pattern_sources[i])++c->pattern_sources[i]->pins;}
        TsMosaicSource *source=c->pattern_sources[i];if(!source)continue;
        ui->mosaic_sources[slot].name=source->sample.name;
        ui->mosaic_sources[slot].sample=&source->sample;ui->mosaic_sources[slot].source=source;ui->mosaic_sources[slot].hash=source->hash;
        ui->mosaic_sources[slot].bank_page=-2;ui->mosaic_sources[slot].bank_slot=i;
    }
}
static void mosaic_sources_refresh(TsUiState *ui,const TsInstrument *instrument,MosaicController *c)
{
    if(c->ui_epoch!=ui->mosaic->epoch) {
        ui->mosaic_source_keys=ui->mosaic_source_key_count=0;
        int restored=ui->mosaic_loaded_view_epoch==ui->mosaic->epoch;
        mosaic_drag_end(ui,c);if(!restored)mosaic_select_only(ui,0);
        c->pattern_ready=c->pattern_count=0;memset(c->pattern_notice,0,sizeof(c->pattern_notice));c->pattern_owner=0;ui->mosaic_pattern_choice=0;memset(c->pattern_sources,0,sizeof(c->pattern_sources));
        c->picked_count=c->scatter_pool_count=c->zoom_saved=0;
        ui->mosaic_source_pick_count=ui->mosaic_scatter_open=ui->mosaic_spacing_confirm=ui->mosaic_align_open=0;
        if(ui->mosaic_loop_open || ui->mosaic_marker_open || ui->mosaic_array_open)SDL_StopTextInput();
        ui->mosaic_marker_open=ui->mosaic_marker_selected=ui->mosaic_views_open=ui->mosaic_marker_range_pending=0;
        ui->mosaic_loop_open=ui->mosaic_array_open=0;
        ui->mosaic_source_selected=-1;
        if(!restored) {
            /* A fresh controller may already have an explicit initial filter.
               Changing scenes resets an existing controller to original Audio. */
            if(c->ui_epoch)ui->mosaic_source_filter=TS_MOSAIC_BROWSER_AUDIO;
            ui->mosaic_source_page=0;
            memset(ui->mosaic_source_filter_pages,0,sizeof(ui->mosaic_source_filter_pages));
        }
        memset(c->bank_data,0,sizeof(c->bank_data));c->ui_epoch=ui->mosaic->epoch;
        c->browser_initialized=restored;c->main_bank=c->pages?(int)ts_sample_pages_active(c->pages):0;
        ui->mosaic_loaded_view_epoch=0;ui->mosaic_grid_open=0;
    }
    int banks=c->pages?(int)ts_sample_pages_count(c->pages):1;if(banks<1)banks=1;
    int active=c->pages?(int)ts_sample_pages_active(c->pages):0;
    if(!c->browser_initialized || c->main_bank!=active) {
        ui->mosaic_source_filter_pages[TS_MOSAIC_BROWSER_AUDIO]=active;
        if(ui->mosaic_source_filter==TS_MOSAIC_BROWSER_AUDIO)ui->mosaic_source_page=active;
        c->main_bank=active;c->browser_initialized=1;
    }
    ui->mosaic_bank_count=banks;mosaic_selection_repair(ui);
    mosaic_pattern_cache(ui,instrument,c);
    if(ui->mosaic_source_filter==TS_MOSAIC_BROWSER_INPUTS){
        /* Keep physical addresses stable even when authoring without the
           stage interface. Allocate a source only when dragging a card. */
        int selected=ui->mosaic_source_selected;
        int key=selected>=0 && selected<ui->mosaic_source_count?ui->mosaic_sources[selected].bank_slot:-1;
        memset(ui->mosaic_sources,0,sizeof(ui->mosaic_sources));
        ui->mosaic_source_selected=-1;ui->mosaic_source_offset=0;
        ui->mosaic_source_pages=(TS_AUDIO_CHANNEL_CAPACITY+7)/8;
        ui->mosaic_source_page=SDL_clamp(ui->mosaic_source_page,0,ui->mosaic_source_pages-1);
        unsigned base=8*(unsigned)ui->mosaic_source_page;
        ui->mosaic_source_count=14;
        for(int n=0;n<14;++n){
            unsigned first=base+1+(n<4?2*n:n-4),channels=n<4?2:1;
            if(n>=12){first=n==12?TS_MOSAIC_TILES:TS_MOSAIC_CARD;channels=2;}
            else if(first+channels-1>TS_AUDIO_CHANNEL_CAPACITY)continue;
            ui->mosaic_sources[n].input_first=first;
            ui->mosaic_sources[n].input_channels=channels;
            ui->mosaic_sources[n].bank_page=-4;
            ui->mosaic_sources[n].bank_slot=n<12?(int)(first+256*(channels-1)):512+n;
            if(ui->mosaic_sources[n].bank_slot==key)ui->mosaic_source_selected=n;
        }
        return;
    }
    if(ui->mosaic_source_filter==TS_MOSAIC_BROWSER_PATTERNS) {
        mosaic_pattern_sources(ui,instrument,c);return;
    }
    const TsSample *selected=ui->mosaic_source_selected>=0 && ui->mosaic_source_selected<ui->mosaic_source_count?
        ui->mosaic_sources[ui->mosaic_source_selected].sample:NULL;
    uint64_t selected_event=ui->mosaic_source_selected>=0 && ui->mosaic_source_selected<ui->mosaic_source_count?
        ui->mosaic_sources[ui->mosaic_source_selected].event:0;
    memset(ui->mosaic_sources,0,sizeof(ui->mosaic_sources));
    ui->mosaic_source_count=TS_BANK_SLOT_COUNT;int selection=-1;
    if(ui->mosaic_source_filter==TS_MOSAIC_BROWSER_AUDIO) {
        ui->mosaic_source_pages=banks;
        if(ui->mosaic_source_page>=banks)ui->mosaic_source_page=banks-1;
        if(ui->mosaic_source_page<0)ui->mosaic_source_page=0;
        int page=ui->mosaic_source_page;
        const TsInstrument *bank=c->pages?ts_sample_pages_page(c->pages,instrument,(size_t)page):instrument;
        if(c->bank_page!=page){memset(c->bank_data,0,sizeof(c->bank_data));c->bank_page=page;}
        if(bank)for(int i=0;i<TS_BANK_SLOT_COUNT;++i) {
            const TsSample *sample=i==bank->selected_slot?&bank->current:&bank->bank[i].sample;
            ui->mosaic_sources[i].bank_slot=i;ui->mosaic_sources[i].bank_page=page;
            if(!sample->data || sample->frames<2){c->bank_data[i]=NULL;continue;}
            if(c->bank_data[i]!=sample->data || c->bank_revision[i]!=sample->visual_revision || c->bank_frames[i]!=sample->frames || c->bank_rate[i]!=sample->sample_rate || c->bank_channels[i]!=sample->channels) {
                c->bank_data[i]=sample->data;c->bank_revision[i]=sample->visual_revision;c->bank_frames[i]=sample->frames;
                c->bank_rate[i]=sample->sample_rate;c->bank_channels[i]=sample->channels;
                c->bank_hash[i]=ts_sample_hash(sample);
            }
            ui->mosaic_sources[i].sample=sample;ui->mosaic_sources[i].name=sample->name;
            ui->mosaic_sources[i].hash=c->bank_hash[i];
            /* Match only existing placed sources. Hashes are cached; no PCM
               cloning or version creation occurs during browsing. */
            for(int j=0;j<TS_MOSAIC_EVENTS;++j) {
                const TsMosaicEvent *e=&ui->mosaic->events[j];
                if(e->id && !e->source->pattern && !e->source->video_path[0] && e->source->hash==c->bank_hash[i]) {
                    ui->mosaic_sources[i].source=e->source;break;
                }
            }
            if(sample==selected && !selected_event)selection=i;
        }
        ui->mosaic_source_offset=0;
    } else {
        int loops=ui->mosaic_source_filter==TS_MOSAIC_BROWSER_LOOPS;
        /* One entry per card, even when many cards share an immutable source.
           A regular card's repeat setting does not make it a live Loop. */
        for(int i=0;i<TS_MOSAIC_EVENTS;++i) {
            TsMosaicEvent *e=&ui->mosaic->events[i];if(!e->id || !!e->live!=loops)continue;
            int n=ui->mosaic_source_count++;
            ui->mosaic_sources[n].sample=&e->source->sample;ui->mosaic_sources[n].source=e->source;
            ui->mosaic_sources[n].name=e->name;ui->mosaic_sources[n].hash=e->source->hash;
            ui->mosaic_sources[n].event=e->id;ui->mosaic_sources[n].bank_slot=ui->mosaic_sources[n].bank_page=-1;
            if(e->id==selected_event)selection=n;
        }
        int pages=(ui->mosaic_source_count-TS_BANK_SLOT_COUNT+15)/16;
        ui->mosaic_source_pages=pages>0?pages:1;
        if(ui->mosaic_source_page>=ui->mosaic_source_pages)ui->mosaic_source_page=ui->mosaic_source_pages-1;
        if(ui->mosaic_source_page<0)ui->mosaic_source_page=0;
        ui->mosaic_source_offset=TS_BANK_SLOT_COUNT+ui->mosaic_source_page*16;
    }
    ui->mosaic_source_selected=selection;
}
static void mosaic_source_select_event(TsUiState *ui,const TsMosaicEvent *e)
{
    ui->mosaic_source_selected=-1;
    if(ui->mosaic_source_filter==TS_MOSAIC_BROWSER_INPUTS){
        if(e->source->input_first)for(int n=0;n<ui->mosaic_source_count;++n)
            if(ui->mosaic_sources[n].input_first==e->source->input_first &&
               ui->mosaic_sources[n].input_channels==e->source->input_channels)ui->mosaic_source_selected=n;
        return;
    }
    /* Selecting a timeline card never changes the chosen library/filter. */
    for(int n=0;n<ui->mosaic_source_count;++n) {
        int match=ui->mosaic_source_filter>=TS_MOSAIC_BROWSER_LOOPS?
            ui->mosaic_sources[n].event==e->id:ui->mosaic_sources[n].source==e->source;
        if(!match)continue;
        ui->mosaic_source_selected=n;
        if(ui->mosaic_source_filter>=TS_MOSAIC_BROWSER_LOOPS) {
            ui->mosaic_source_page=(n-TS_BANK_SLOT_COUNT)/16;
            ui->mosaic_source_offset=TS_BANK_SLOT_COUNT+ui->mosaic_source_page*16;
        }
        return;
    }
}
static void mosaic_picks_clear(TsUiState *,MosaicController *);
static void mosaic_source_filter_set(TsUiState *ui,const TsInstrument *instrument,MosaicController *c,int filter)
{
    if((unsigned)filter>=TS_MOSAIC_BROWSER_COUNT)return;
    ui->mosaic_source_filter_pages[ui->mosaic_source_filter]=ui->mosaic_source_page;
    mosaic_drag_end(ui,c);mosaic_picks_clear(ui,c);
    ui->mosaic_source_filter=filter;ui->mosaic_source_page=ui->mosaic_source_filter_pages[filter];
    ui->mosaic_source_selected=-1;c->pattern_ready=0;
    mosaic_sources_refresh(ui,instrument,c);
}

/* Instance and new-card edits publish a reusable bank snapshot.
   Stage all allocations first. Never select/overwrite a live bank slot. */
static TsInstrument *mosaic_stage_bank_tile(const TsInstrument *doc,char *error,size_t size)
{
    TsInstrument *staged=malloc(sizeof(*staged));if(!staged)return NULL;
    ts_instrument_init(staged);
    TsSample dry={0};TsMasterEqControls flat;ts_master_eq_default(&flat);
    int ok=ts_instrument_render_tile_eq(&dry,doc,&flat,error,size) &&
        ts_instrument_import_sample(staged,&dry,doc->has_loop,doc->loop_first,doc->loop_last,doc->loop_mode,error,size) &&
        ts_instrument_set_tile_eq(staged,&doc->tile_eq,error,size);ts_sample_free(&dry);
    if(!ok) {
        ts_instrument_free(staged);free(staged);return NULL;
    }
    staged->tuning=staged->audible_tuning=doc->tuning;staged->loop_crossfade_ms=doc->loop_crossfade_ms;
    TsBankSlot *slot=&staged->bank[staged->selected_slot];
    slot->tuning=slot->audible_tuning=doc->tuning;slot->loop_crossfade_ms=doc->loop_crossfade_ms;
    slot->edit.tuning=slot->edit.audible_tuning=doc->tuning;slot->edit.loop_crossfade_ms=doc->loop_crossfade_ms;
    return staged;
}
static TsBankSlot *mosaic_bank_destination(TsSamplePages *pages,TsInstrument *bank,int *page,int *slot,int *fresh_bank,char *error,size_t size)
{
    *fresh_bank=0;
    int banks=pages?(int)ts_sample_pages_count(pages):1;
    for(int p=0;p<banks;++p) {
        TsInstrument *b=pages?ts_sample_pages_page_mut(pages,bank,(size_t)p):bank;
        if(!b)continue;
        for(int n=0;n<TS_BANK_SLOT_COUNT;++n)if(n!=b->selected_slot && !b->bank[n].occupied && !b->bank[n].locked) {
            *page=p;*slot=n;return &b->bank[n];
        }
    }
    if(pages && ts_sample_pages_append(pages,error,size)) {
        *fresh_bank=1;*page=banks;*slot=0;return &pages->pages[banks]->bank[0];
    }
    snprintf(error,size,"No free Sample tile; make room before keeping this sound");return NULL;
}
static void mosaic_reveal_event(TsUiState *ui,const TsMosaicEvent *e)
{
    double h=ui->mosaic_hscale>0?ui->mosaic_hscale:1,scale=ui->mosaic_scale>0?ui->mosaic_scale:24;
    double width=(ts_ui_mosaic_canvas_right(ui)-151)/h,height=TS_MOSAIC_CANVAS_HEIGHT/scale;
    if(e->x<ui->mosaic_xscroll || e->x+e->width>ui->mosaic_xscroll+width)
        ui->mosaic_xscroll=fmax(0,e->x-fmax(8/h,(width-e->width)*.5));
    if(e->start<ui->mosaic_scroll || e->start>=ui->mosaic_scroll+height)
        ui->mosaic_scroll=fmax(0,e->start-20/scale);
}

#include "main_sdl_mosaic_source_update.inc"

static int mosaic_document_index(MosaicController *c,uint64_t id)
{
    for(int i=0;i<TS_MOSAIC_EVENTS;++i)if(c->document_ids[i]==id)return i;
    return -1;
}
static TsInstrument *mosaic_document(MosaicController *c,TsUiState *ui,
                                     TsInstrument *current,uint64_t id)
{
    if(!c || !ts_mosaic_find(ui->mosaic,id))return NULL;
    if(c->active==id)return current;
    int i=mosaic_document_index(c,id);return i>=0?c->documents[i]:NULL;
}
static int mosaic_publish(SDL_AudioDeviceID device,TsUiState *ui,
                            TsInstrument *doc,TsMosaicEvent *e,int refresh_audio)
{
    if(!e || !doc->current.data)return 0;
    char error[160]={0};
    TsMosaicSource *source=refresh_audio?ts_mosaic_source_document(ui->mosaic,doc,error,sizeof(error)):e->source;
    if(!source){snprintf(ui->status,sizeof(ui->status),"EVENT AUDIO NOT UPDATED: %.120s",error);return 0;}
    size_t first=doc->has_loop?doc->loop_first:doc->has_selection?doc->selection_first:0;
    size_t last=doc->has_loop?doc->loop_last:doc->has_selection?doc->selection_last:doc->current.frames;
    if(last>source->sample.frames)last=source->sample.frames;
    if(first>=last){first=0;last=source->sample.frames;}
    size_t crossfade=doc->has_loop?(size_t)llround(doc->loop_crossfade_ms*doc->current.sample_rate/1000.0):0;
    if(crossfade>(last-first)/2)crossfade=(last-first)/2;
    int changed=e->source!=source || e->first!=first || e->last!=last || e->crossfade!=crossfade ||
        strncmp(e->name,doc->current.name,63) || e->mode!=doc->loop_mode || e->tuning.root_note!=doc->tuning.root_note ||
        e->tuning.fine_tune_cents!=doc->tuning.fine_tune_cents;
    if(changed) {
        if(device)SDL_LockAudioDevice(device);
        snprintf(e->name,sizeof(e->name),"%.63s",doc->current.name);
        e->source=source;e->first=first;e->last=last;e->crossfade=crossfade;
        e->mode=doc->loop_mode;e->tuning=doc->tuning;++e->revision;++ui->mosaic->revision;
        if(device)SDL_UnlockAudioDevice(device);
        ts_mosaic_collect(ui->mosaic);
    }
    return 1;
}
static int mosaic_commit(SDL_AudioDeviceID device,TsUiState *ui,
                           TsInstrument *instrument,MosaicController *c)
{
    TsMosaicEvent *e=ts_mosaic_find(ui->mosaic,c->active);if(!e)return 1;
    if(ui->mosaic_edit_choice)return 0;
    if(ui->canvas_gesture.active || ui->amplitude_gesture.active || ui->material_macro_gesture.active ||
       ui->stretch_gesture.active || ui->warp_gesture.active || ui->smear_gesture.active || ui->tear_gesture.active)return 1;
    /* Audio identity changes only on a real edit. Selection and tuning are
       lightweight properties; don't hash a long sample every UI frame. */
    int audio_changed=c->seen_data!=instrument->current.data || c->seen_revision!=instrument->current.visual_revision ||
        c->seen_frames!=instrument->current.frames;
    if(audio_changed) {
        c->audio_dirty=!mosaic_same_audio(&instrument->current,&e->source->sample) || memcmp(&instrument->tile_eq,&e->source->eq,sizeof(instrument->tile_eq));
        c->seen_data=instrument->current.data;c->seen_revision=instrument->current.visual_revision;
        c->seen_frames=instrument->current.frames;
    }
    /* A working document may contain many edits. Keep its audio and bounds
       together until the user chooses a destination on leaving the editor. */
    if(c->audio_dirty)return 1;
    size_t first=instrument->has_loop?instrument->loop_first:instrument->has_selection?instrument->selection_first:0;
    size_t last=instrument->has_loop?instrument->loop_last:instrument->has_selection?instrument->selection_last:instrument->current.frames;
    if(audio_changed || strncmp(e->name,instrument->current.name,63) || e->first!=first || e->last!=last || e->mode!=instrument->loop_mode ||
       e->crossfade!=(instrument->has_loop?(size_t)llround(instrument->loop_crossfade_ms*instrument->current.sample_rate/1000.0):0) ||
       memcmp(&e->tuning,&instrument->tuning,sizeof(e->tuning))) {
        if(mosaic_publish(device,ui,instrument,e,audio_changed)) {
            c->seen_data=instrument->current.data;c->seen_revision=instrument->current.visual_revision;
            c->seen_frames=instrument->current.frames;
        } else return 0;
    }
    return 1;
}
static int mosaic_leave(SDL_AudioDeviceID,AudioState *,TsUiState *,TsInstrument *,MosaicController *);
/* One destination decision for the complete editing session. Existing voices
   keep reading immutable audio; Escape resumes editing without losing work. */
static int mosaic_resolve_edit(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,
                               TsInstrument *instrument,MosaicController *c,int choice)
{
    if(choice==0 && ui->mosaic_edit_choice) {
        ui->mosaic_edit_choice=0;c->pending_id=0;
        if(c->fm_edit_exit){ui->fm_open=1;c->fm_parked=0;c->fm_edit_exit=0;}
        snprintf(ui->status,sizeof(ui->status),"KEEP EDITING - ALL CHANGES RETAINED");return 1;
    }
    TsMosaicEvent *owner=ts_mosaic_find(ui->mosaic,c->pending_id);
    if(!ui->mosaic_edit_choice || !owner || c->pending_id!=c->active ||
       c->pending_epoch!=ui->mosaic->epoch || c->pending_revision!=owner->revision) {
        snprintf(ui->status,sizeof(ui->status),"EDIT OWNER CHANGED - RESULT KEPT IN THE EDITOR");return 0;
    }
    char error[160]={0};
    if(choice==4) {
        /* Discard the pending editor result; never publish it or create a bank
           tile. Rebuild the document from the still-authoritative card. */
        TsInstrument *restored=malloc(sizeof(*restored));
        if(!restored){snprintf(ui->status,sizeof(ui->status),"EDIT RETAINED - OUT OF MEMORY");return 0;}
        ts_instrument_init(restored);
        if(!ts_mosaic_import_source(restored,owner->source,1,owner->first,owner->last,
                                        owner->mode,error,sizeof(error))) {
            ts_instrument_free(restored);free(restored);
            snprintf(ui->status,sizeof(ui->status),"EDIT RETAINED: %.140s",error);return 0;
        }
        restored->tuning=owner->tuning;
        restored->loop_crossfade_ms=(float)(1000.0*owner->crossfade/owner->source->sample.sample_rate);
        snprintf(restored->current.name,sizeof(restored->current.name),"%s",owner->name);
        if(!runtime_note_preserve_workspace(device,audio,ui)) {
            ts_instrument_free(restored);free(restored);return 0;
        }
        if(device)SDL_LockAudioDevice(device);
        TsInstrument old=*instrument;*instrument=*restored;*restored=old;
        if(device)SDL_UnlockAudioDevice(device);
        ts_instrument_free(restored);free(restored);
        c->seen_data=instrument->current.data;c->seen_revision=instrument->current.visual_revision;
        c->seen_frames=instrument->current.frames;c->audio_dirty=0;c->pending_id=0;
        c->resume_exit=c->fm_edit_exit=c->fm_parked=0;ui->mosaic_edit_choice=0;
        int result=mosaic_leave(device,audio,ui,instrument,c);
        if(result)snprintf(ui->status,sizeof(ui->status),"EDIT CANCELLED - ORIGINAL CARD KEPT; BACK IN MOSAIC");
        return result;
    }
    if(choice<1 || choice>3)return 0;
    TsMosaicSource *previous_source=owner->source;
    TsMosaicSource *source=ts_mosaic_source_document(ui->mosaic,instrument,error,sizeof(error));
    if(!source){snprintf(ui->status,sizeof(ui->status),"EVENT AUDIO NOT UPDATED: %.120s",error);return 0;}
    ++source->pins;
    TsInstrument *original_doc=NULL;int new_index=-1;
    if(choice==1) {
        int free_slot=0;for(int i=0;i<TS_MOSAIC_EVENTS;++i)free_slot+=!ui->mosaic->events[i].id;
        if(!free_slot){--source->pins;snprintf(ui->status,sizeof(ui->status),"MOSAIC IS FULL - UPDATE INSTANCE, UPDATE ALL OR KEEP EDITING");return 0;}
        for(int i=0;i<TS_MOSAIC_EVENTS;++i)
            if(c->document_epochs[i]!=ui->mosaic->epoch || !ts_mosaic_find(ui->mosaic,c->document_ids[i])){new_index=i;break;}
        original_doc=new_index>=0?malloc(sizeof(*original_doc)):NULL;
        if(!original_doc){--source->pins;snprintf(ui->status,sizeof(ui->status),"NOT ENOUGH MEMORY FOR A NEW EVENT DOCUMENT");return 0;}
        ts_instrument_init(original_doc);
        if(!ts_mosaic_import_source(original_doc,owner->source,1,owner->first,owner->last,owner->mode,error,sizeof(error))) {
            ts_instrument_free(original_doc);free(original_doc);--source->pins;
            snprintf(ui->status,sizeof(ui->status),"COULD NOT KEEP ORIGINAL EVENT: %.110s",error);return 0;
        }
        original_doc->tuning=owner->tuning;
        original_doc->loop_crossfade_ms=(float)(1000.0*owner->crossfade/owner->source->sample.sample_rate);
        snprintf(original_doc->current.name,sizeof(original_doc->current.name),"%s",owner->name);
    }
    MosaicSharedUpdate *updates=NULL;
    int bank_page=-1,bank_slot=0,fresh_bank=0;
    if(choice==3 && !mosaic_stage_shared_update(c,instrument,previous_source,&updates,&bank_page,&bank_slot,error,sizeof(error))) {
        --source->pins;snprintf(ui->status,sizeof(ui->status),"EDIT KEPT: %.140s",error);return 0;
    }
    int new_source=choice!=3 || !updates;
    TsInstrument *staged=new_source?mosaic_stage_bank_tile(instrument,error,sizeof(error)):NULL;
    TsBankSlot *destination=staged?mosaic_bank_destination(c->pages,c->bank,&bank_page,&bank_slot,&fresh_bank,error,sizeof(error)):NULL;
    if(new_source && !destination) {
        if(staged){ts_instrument_free(staged);free(staged);}
        if(original_doc){ts_instrument_free(original_doc);free(original_doc);}
        mosaic_shared_update_free(updates);
        --source->pins;snprintf(ui->status,sizeof(ui->status),"EDIT KEPT: %.140s",error[0]?error:"Not enough memory for Sample tile");return 0;
    }
    if(device)SDL_LockAudioDevice(device);ts_mosaic_checkpoint(ui->mosaic);
    TsMosaicEvent *target=choice==1?ts_mosaic_copy(ui->mosaic,owner->id,owner->start,owner->x+owner->width+TS_MOSAIC_GUTTER):owner;
    int muted=target?target->muted:0;
    if(target && choice==1)target->muted=1;
    if(device)SDL_UnlockAudioDevice(device);
    if(!target || !mosaic_publish(device,ui,instrument,target,1)) {
        if(original_doc){ts_instrument_free(original_doc);free(original_doc);}
        if(target && choice==1){if(device)SDL_LockAudioDevice(device);ts_mosaic_delete(ui->mosaic,target->id);if(device)SDL_UnlockAudioDevice(device);}
        if(staged){ts_instrument_free(staged);free(staged);}
        mosaic_shared_update_free(updates);
        --source->pins;return 0;
    }
    if(device)SDL_LockAudioDevice(device);
    target->muted=muted;
    if(choice==3)mosaic_replace_shared_events(ui->mosaic,previous_source,source,owner->id);
    mosaic_shared_update_publish(updates);
    if(staged) {
        if(fresh_bank) {
            /* This is the freshly appended, empty bank. Populate its current
               editor as well as slot 0 so its first tile is immediately usable. */
            *c->pages->pages[bank_page]=*staged;ts_instrument_init(staged);
        } else {
            *destination=staged->bank[staged->selected_slot];
            memset(&staged->bank[staged->selected_slot],0,sizeof(*destination));
        }
    }
    if(device)SDL_UnlockAudioDevice(device);
    if(staged){ts_instrument_free(staged);free(staged);}
    if(choice==1) {
        /* Keep the original ID's document for any outstanding CDP owner.
           The empty parked container follows the currently open variation. */
        int i=mosaic_document_index(c,c->active);
        if(c->documents[new_index]){ts_instrument_free(c->documents[new_index]);free(c->documents[new_index]);}
        c->documents[new_index]=c->documents[i];c->documents[i]=original_doc;
        c->document_ids[new_index]=target->id;c->document_epochs[new_index]=ui->mosaic->epoch;
        c->active=ui->mosaic_editing=target->id;mosaic_select_only(ui,target->id);
        if(c->fm_owner==owner->id && c->fm_epoch==ui->mosaic->epoch)c->fm_owner=target->id;
    }
    --source->pins;
    c->seen_data=instrument->current.data;c->seen_revision=instrument->current.visual_revision;c->seen_frames=instrument->current.frames;
    ui->mosaic_edit_choice=0;c->pending_id=0;c->audio_dirty=0;c->fm_edit_exit=0;
    int result=mosaic_leave(device,audio,ui,instrument,c);
    mosaic_shared_update_free(updates);
    if(result) {
        mosaic_drag_end(ui,c);mosaic_sources_refresh(ui,instrument,c);
        if(bank_page>=0) {
            mosaic_source_filter_set(ui,instrument,c,TS_MOSAIC_BROWSER_AUDIO);
            ui->mosaic_source_page=bank_page;mosaic_sources_refresh(ui,instrument,c);
            ui->mosaic_source_selected=bank_slot;
            if(c->pages)ui->sample_page_count=(int)ts_sample_pages_count(c->pages);
            snprintf(ui->status,sizeof(ui->status),"%s - BANK %02d TILE %02d",
                choice==1?"NEW TILE":choice==2?"INSTANCE UPDATED, NEW SOURCE":"ALL INSTANCES AND SOURCE UPDATED",bank_page+1,bank_slot+1);
        } else {
            mosaic_source_select_event(ui,target);
            snprintf(ui->status,sizeof(ui->status),"ALL INSTANCES AND SOURCE UPDATED");
        }
        mosaic_select_only(ui,target->id);mosaic_reveal_event(ui,target);
    }
    ts_mosaic_collect(ui->mosaic);return result;
}

static int mosaic_leave(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,
                           TsInstrument *instrument,MosaicController *c)
{
    if(!c->active)return 1;
    /* Never carry a gesture whose snapshot belongs to this event into the
       restored sample bank, including a window-close during a held drag. */
    if(ui->canvas_gesture.active)end_canvas_gesture(NULL,device,audio,ui,instrument,1);
    if(ui->amplitude_gesture.active)end_amplitude_draw(device,audio,ui,instrument,1);
    if(ui->material_macro_gesture.active)end_material_macro_gesture(device,audio,ui,instrument,1);
    if(ui->stretch_gesture.active)end_stretch_gesture(device,audio,ui,instrument,1);
    if(ui->warp_gesture.active)end_warp_gesture(device,audio,ui,instrument,1);
    if(ui->smear_gesture.active)end_smear_gesture(device,audio,ui,instrument,1);
    if(ui->tear_gesture.active)end_tear_gesture(device,audio,ui,instrument,1);
    if(!mosaic_commit(device,ui,instrument,c))return 0;
    if(c->audio_dirty) {
        TsMosaicEvent *owner=ts_mosaic_find(ui->mosaic,c->active);if(!owner)return 0;
        ui->mosaic_edit_choice=1;c->pending_id=owner->id;c->pending_revision=owner->revision;c->pending_epoch=ui->mosaic->epoch;
        snprintf(ui->status,sizeof(ui->status),"RETURN TO MOSAIC - UPDATE, CREATE TILE, OR CANCEL EDIT");return 0;
    }
    int i=mosaic_document_index(c,c->active);
    if(!runtime_note_preserve_workspace(device,audio,ui))return 0;
    if(device)SDL_LockAudioDevice(device);
    *c->documents[i]=*instrument;*instrument=*c->bank;ts_instrument_init(c->bank);
    audio->workspace_bank=NULL;
    if(c->pages)c->pages->mosaic_bank=NULL;
    c->active=ui->mosaic_editing=0;ui->mosaic_open=1;ui->bank_view_slot=-1;
    runtime_note_sync(audio,instrument,audio->output_rate);
    if(device)SDL_UnlockAudioDevice(device);
    ui->staged_notes=0;ui->audition_source=TS_AUDITION_CURRENT;return 1;
}
static int mosaic_pattern_editor(SDL_AudioDeviceID device,TsUiState *ui,MosaicController *c,const TsPatternCard *p)
{
    if(!c->pages)return 0;
    mosaic_drag_end(ui,c);
    if(device)SDL_LockAudioDevice(device);ts_mosaic_audition(ui->mosaic,0);if(device)SDL_UnlockAudioDevice(device);
    const TsSisterTracker *current=&c->pages->tracker;
    int same=p->lineage && p->lineage==current->source_id && ts_sister_tracker_pattern_const(current,p->id)!=NULL;
    if(!same || !ts_tapehead_select_pattern(p->id)){
        snprintf(ui->status,sizeof(ui->status),"ORIGINAL PATTERN IS UNAVAILABLE - SAVED SNAPSHOT STILL PLAYS");return 0;
    }
    c->pattern_owner=0;c->pattern_epoch=ui->mosaic->epoch;
    ui->tracker_open=1;ui->mosaic_open=0;ui->tracker_embedded_frame=ts_tapehead_frame();c->was_tracker=1;
    snprintf(ui->status,sizeof(ui->status),"EDITING LATEST SOURCE / RETURN TO MOSAIC TO UPDATE CARDS");return 1;
}
static int mosaic_enter(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,
                           TsInstrument *instrument,MosaicController *c,uint64_t id)
{
    TsMosaicEvent *e=ts_mosaic_find(ui->mosaic,id);if(!e)return 0;
    if(e->source->input_first){
        mosaic_source_filter_set(ui,instrument,c,TS_MOSAIC_BROWSER_INPUTS);
        if(e->source->input_first<=TS_AUDIO_CHANNEL_CAPACITY)
            ui->mosaic_source_page=(int)(e->source->input_first-1)/8;
        ui->mosaic_route_id=e->id;ui->mosaic_route_epoch=ui->mosaic->epoch;
        ui->mosaic_route_drag=ui->mosaic_route_dry=0;ui->mosaic_route_draft=e->routing;
        mosaic_sources_refresh(ui,instrument,c);mosaic_source_select_event(ui,e);
        snprintf(ui->status,sizeof(ui->status),"%.24s / TIMELINE ROUTING / ENTER APPLY / ESC CANCEL",e->source->sample.name);
        return 1;
    }
    if(e->source->video_path[0]){ui->mosaic_video_id=e->id;ui->mosaic_video_epoch=ui->mosaic->epoch;ui->mosaic_video_open=1;return 1;}
    if(e->source->pattern && e->source->pattern->mode)
        return tracker_card_open(device,audio,ui,instrument,c,e);
    if(e->source->pattern){
        mosaic_drag_end(ui,c);if(mosaic_pattern_editor(device,ui,c,e->source->pattern))c->pattern_owner=id;
        return 1;
    }
    mosaic_drag_end(ui,c);
    if(c->active && !mosaic_leave(device,audio,ui,instrument,c))return 0;
    int i=mosaic_document_index(c,id);
    if(i<0)for(i=0;i<TS_MOSAIC_EVENTS;++i)if(!ts_mosaic_find(ui->mosaic,c->document_ids[i]))break;
    if(i==TS_MOSAIC_EVENTS)return 0;
    char error[160]={0};
    if(!c->bank){c->bank=malloc(sizeof(*c->bank));if(!c->bank)return 0;ts_instrument_init(c->bank);}
    if(!c->documents[i]){c->documents[i]=malloc(sizeof(TsInstrument));if(!c->documents[i])return 0;ts_instrument_init(c->documents[i]);}
    TsInstrument *doc=c->documents[i];
    if(c->document_ids[i]!=id || c->document_epochs[i]!=ui->mosaic->epoch || !mosaic_same_audio(&doc->current,&e->source->sample) ||
       memcmp(&doc->tile_eq,&e->source->eq,sizeof(doc->tile_eq))) {
        ts_instrument_free(doc);ts_instrument_init(doc);
        if(!ts_mosaic_import_source(doc,e->source,1,e->first,e->last,e->mode,error,sizeof(error))) {
            snprintf(ui->status,sizeof(ui->status),"EVENT EDITOR: %.130s",error);return 0;
        }
    }
    snprintf(doc->current.name,sizeof(doc->current.name),"%s",e->name);
    doc->has_loop=1;doc->loop_first=e->first;doc->loop_last=e->last;
    doc->loop_mode=e->mode;doc->loop_crossfade_ms=(float)(1000.0*e->crossfade/e->source->sample.sample_rate);doc->tuning=e->tuning;
    c->document_ids[i]=id;c->document_epochs[i]=ui->mosaic->epoch;
    if(!runtime_note_preserve_workspace(device,audio,ui))return 0;
    if(device)SDL_LockAudioDevice(device);
    *c->bank=*instrument;*instrument=*doc;ts_instrument_init(doc);
    audio->workspace_bank=c->bank;
    if(c->pages)c->pages->mosaic_bank=c->bank;
    c->active=ui->mosaic_editing=id;ui->mosaic_open=0;c->audio_dirty=0;
    runtime_note_sync(audio,instrument,audio->output_rate);
    if(device)SDL_UnlockAudioDevice(device);
    c->seen_data=instrument->current.data;c->seen_revision=instrument->current.visual_revision;c->seen_frames=instrument->current.frames;
    ui->bank_view_slot=-1;ui->show_keyboard=1;ui->show_recipes=ui->show_ingredients=0;
    ui->audition_source=TS_AUDITION_CURRENT;
    snprintf(ui->status,sizeof(ui->status),"MOSAIC %s %llu COPY - BACK RETURNS TO MOSAIC / ORIGINAL AUDIO STAYS IN AUDIO",e->live?"LOOP":"CARD",(unsigned long long)id);
    return 1;
}
static void mosaic_controller_free(MosaicController *c)
{
    for(int i=0;i<TS_MOSAIC_EVENTS;++i)if(c->documents[i]){ts_instrument_free(c->documents[i]);free(c->documents[i]);}
    ts_mosaic_free(c->clipboard);
    if(c->bank){ts_instrument_free(c->bank);free(c->bank);}memset(c,0,sizeof(*c));
}

/* Scene navigation keeps the project clipboard; New/Open still frees it. */
static void mosaic_controller_change_scene(MosaicController *c)
{
    TsMosaic *clipboard=c->clipboard;
    c->clipboard=NULL;mosaic_controller_free(c);c->clipboard=clipboard;
}
