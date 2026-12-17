/* A replacement owns only the tiles created by the outgoing import.
   Prepare edited page copies and the incoming score before publishing either. */
enum { MODULE_CANCEL, MODULE_KEEP_ALL, MODULE_KEEP_SELECTED, MODULE_KEEP_NONE, MODULE_AUDITION };

static int module_keep_choice(SDL_Window *window,const TsSisterTracker *old)
{
    if(!old->module_name[0] || ts_tapehead_module_audition())return MODULE_KEEP_NONE;
    const SDL_MessageBoxButtonData buttons[]={
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT,MODULE_CANCEL,"Cancel"},
        {0,MODULE_AUDITION,"Start Audition Mode"},
        {0,MODULE_KEEP_NONE,"Keep None"},
        {0,MODULE_KEEP_SELECTED,"Keep Selected"},
        {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT,MODULE_KEEP_ALL,"Keep All"}
    };
    char message[420];
    snprintf(message,sizeof(message),"Keep instruments from %s?\n\n"
        "Previously kept instruments, edited tiles and sounds in use stay in the project.\n"
        "Keep Selected also keeps instrument %02X. Audition mode skips this question for the session.",
        old->module_name,ts_tapehead_selected_instrument());
    SDL_MessageBoxData box={SDL_MESSAGEBOX_INFORMATION,window,"Replace TrackSister module",
                            message,SDL_arraysize(buttons),buttons,NULL};
    int choice=MODULE_CANCEL;
    return SDL_ShowMessageBox(&box,&choice)==0 && choice>0?choice:MODULE_CANCEL;
}

/* Compare audible and editable tile state irrespective of which slot is live.
   Store identity separately so moving/replacing a tile always protects it. */
static uint64_t module_tile_stamp(const TsInstrument *bank,int index,uint64_t *pcm)
{
    const TsBankSlot *slot=&bank->bank[index];
    int live=bank->selected_slot==index;
    const TsSample *sample=live?&bank->current:&slot->sample;
    *pcm=ts_sample_hash(sample);
    uint64_t hash=*pcm;
    state_hash_bytes(&hash,sample->name,strlen(sample->name));
#define MODULE_FIELD(field) state_hash_bytes(&hash,&slot->field,sizeof(slot->field))
#define MODULE_LIVE(field) state_hash_bytes(&hash,live?&bank->field:&slot->field,sizeof(slot->field))
    MODULE_FIELD(output_route);MODULE_FIELD(locked);MODULE_FIELD(parent_slot);
    MODULE_FIELD(generator);MODULE_FIELD(lineage_locks);MODULE_FIELD(patch_count);
    MODULE_LIVE(has_loop);MODULE_LIVE(loop_first);MODULE_LIVE(loop_last);MODULE_LIVE(loop_mode);
    MODULE_LIVE(loop_crossfade_ms);MODULE_LIVE(tuning);MODULE_LIVE(audible_tuning);
    MODULE_LIVE(undo_count);MODULE_LIVE(redo_count);MODULE_LIVE(process);
#undef MODULE_FIELD
#undef MODULE_LIVE
    const TsMasterEqControls *eq=live?&bank->tile_eq:&slot->edit.tile_eq;
    state_hash_bytes(&hash,eq,sizeof(*eq));
    return hash;
}

/* Ordinary Mosaic cards own a PCM snapshot. Include the presence of a
   matching card in the import stamp: an existing kick in an arrangement
   must not make every subsequent import of that same kick permanent. */
static int module_mosaic_uses(const TsSamplePages *pages,TsTileId tile,uint64_t pcm)
{
    int scenes=pages->gallery?pages->gallery->count:1;
    for(int i=0;i<scenes;++i) {
        const TsMosaic *scene=pages->gallery?pages->gallery->canvas[i].scene:pages->mosaic;
        if(!scene || !scene->sources)continue;
        for(int e=0;e<TS_MOSAIC_EVENTS;++e) {
            const TsMosaicEvent *event=&scene->events[e];
            if(!event->id)continue;
            const TsMosaicSource *s=event->source;
            if(!s->pattern && !s->video_path[0] && s->hash==pcm)return 1;
            if(s->pattern)for(int a=0;a<s->pattern->asset_count;++a)
                if(s->pattern->assets[a].tile==tile)return 1;
        }
    }
    return 0;
}

static uint64_t module_import_stamp(const TsSamplePages *pages,const TsInstrument *bank,int slot)
{
    uint64_t pcm;
    uint64_t stamp=module_tile_stamp(bank,slot,&pcm);
    uint8_t placed=(uint8_t)module_mosaic_uses(pages,bank->bank[slot].tile_id,pcm);
    state_hash_bytes(&stamp,&placed,sizeof(placed));
    return stamp;
}

static int module_tile_in_use(const AudioState *audio,const TsUiState *ui,size_t page,int slot,TsTileId id)
{
    if(audio->sister.page_source_masks[page]&(1u<<slot))return 1;
    if(audio->mosaic_keyboard_sample && audio->mosaic_keyboard_tile==id)return 1;
    for(int i=0;i<audio->mosaic_source_count;++i)
        if(audio->mosaic_source_set[i].tile==id)return 1;
    for(int i=0;i<ui->mosaic_source_pick_count;++i) {
        TsMosaicSourceKey key=ui->mosaic_source_picks[i];
        if(key.page==(int)page && key.slot==slot)return 1;
    }
    const TsMatrixLayout *layout=&audio->sister.matrix_layout;
    for(int i=0;i<layout->canvas_count;++i)
        if(layout->canvas[i].kind==1 && layout->canvas[i].id==id)return 1;
    return 0;
}

typedef struct {
    TsInstrument *edited[TS_MATRIX_LAYOUT_PAGES];
    uint16_t discard[TS_MATRIX_LAYOUT_PAGES];
    uint8_t remove[TS_MATRIX_LAYOUT_PAGES];
    int destination[TS_MATRIX_LAYOUT_PAGES];
    uint16_t masks[TS_MATRIX_LAYOUT_PAGES];
    TsInstrument **list;
    size_t first,total;
} ModuleReplacement;

static void module_free_page(TsInstrument *bank)
{
    if(bank){ts_instrument_free(bank);free(bank);}
}

static int module_record_import(const TsSamplePages *pages,TsSamplePages *incoming,const char *path,size_t first)
{
    TsSisterTracker *t=&incoming->tracker;
    snprintf(t->module_name,sizeof(t->module_name),"%s",path_basename(path));
    t->module_first_page=(uint16_t)first;
    size_t count=0;
    for(size_t p=0;p<incoming->page_count;++p)count+=ts_instrument_bank_count(incoming->pages[p]);
    if(!count)return 1;
    if(count>TS_MODULE_MAX_TILES || !(t->module_tiles=calloc(count,sizeof(*t->module_tiles))))return 0;
    for(size_t i=0;i<count;++i) {
        const TsInstrument *bank=incoming->pages[i/TS_BANK_SLOT_COUNT];
        int slot=i%TS_BANK_SLOT_COUNT;
        t->module_tiles[i]=(TsModuleTile){bank->bank[slot].tile_id,module_import_stamp(pages,bank,slot)};
    }
    t->module_tile_count=(uint16_t)count;
    return 1;
}

static int module_prepare_replacement(ModuleReplacement *plan,const TsSamplePages *pages,
    const TsInstrument *active,const AudioState *audio,const TsUiState *ui,TsSamplePages *incoming,
    int choice,const char *path,char *error,size_t n)
{
    const TsSisterTracker *old=&pages->tracker;
    TsSisterTracker *next=&incoming->tracker;
    if(old->kept_count) {
        size_t bytes=old->kept_count*sizeof(*old->kept);
        if(!(next->kept=malloc(bytes)))goto memory;
        memcpy(next->kept,old->kept,bytes);next->kept_count=old->kept_count;
    }
    /* First protect whole multisample instruments when any member is kept,
       edited, moved, routed, or serving as a Mosaic/Sister/family source. */
    for(int a=1;a<=128 && old->module_name[0];++a) {
        const TsTrackerInstrument *v=&old->instruments[a];
        int retain=choice==MODULE_KEEP_ALL || (choice==MODULE_KEEP_SELECTED && a==ts_tapehead_selected_instrument());
        int owned=0;
        for(unsigned k=0;k<v->sample_count;++k) {
            TsTileId id=v->tiles[k];
            if(!id)continue;
            unsigned i=0;
            while(i<old->module_tile_count && old->module_tiles[i].id!=id)++i;
            if(i==old->module_tile_count)continue;
            owned=1;
            size_t page=old->module_first_page+i/TS_BANK_SLOT_COUNT;
            int slot=i%TS_BANK_SLOT_COUNT;
            const TsInstrument *bank=ts_sample_pages_page(pages,active,page);
            if(!bank || bank->bank[slot].tile_id!=id){retain=1;continue;}
            if(module_import_stamp(pages,bank,slot)!=old->module_tiles[i].stamp ||
               module_tile_in_use(audio,ui,page,slot,id))retain=1;
            for(int child=0;child<TS_BANK_SLOT_COUNT;++child)
                if(bank->bank[child].occupied && bank->bank[child].parent_slot==slot)retain=1;
            plan->discard[page]|=(uint16_t)(1u<<slot);
        }
        if(owned && retain && !ts_tracker_keep_instrument(next,v))goto memory;
    }
    for(size_t p=0;p<pages->page_count;++p) {
        const TsInstrument *bank=ts_sample_pages_page(pages,active,p);
        uint16_t mask=plan->discard[p],used=0;
        for(int slot=0;slot<TS_BANK_SLOT_COUNT;++slot)if(bank->bank[slot].occupied) {
            uint16_t bit=(uint16_t)(1u<<slot);used|=bit;
            if((mask&bit) && ts_tracker_kept_for_tile(next,bank->bank[slot].tile_id))mask&=~bit;
        }
        /* Page zero is the root project document. */
        if(p && ((mask && mask==used) || (!used && !old->module_tile_count &&
           old->module_name[0] && p==old->module_first_page))) {
            plan->remove[p]=1;plan->destination[p]=-1;continue;
        }
        if(mask) {
            TsInstrument *copy=plan->edited[p]=malloc(sizeof(*copy));
            if(!copy)goto memory;
            ts_instrument_init(copy);
            if(!ts_instrument_clone(copy,bank,error,n))return 0;
            for(int slot=0;slot<TS_BANK_SLOT_COUNT;++slot)
                if((mask&(1u<<slot)) && !ts_instrument_bank_clear(copy,slot,error,n))return 0;
        }
        plan->destination[p]=(int)plan->first;
        plan->masks[plan->first++]=audio->sister.page_source_masks[p]&~mask;
    }
    plan->total=plan->first+incoming->page_count;
    if(plan->total>TS_MATRIX_LAYOUT_PAGES){snprintf(error,n,"Sample page limit reached");return 0;}
    plan->list=malloc(plan->total*sizeof(*plan->list));
    if(!plan->list || !module_record_import(pages,incoming,path,plan->first))goto memory;
    size_t dest=0;
    for(size_t p=0;p<pages->page_count;++p)if(!plan->remove[p])
        plan->list[dest++]=plan->edited[p]?plan->edited[p]:pages->pages[p];
    memcpy(plan->list+dest,incoming->pages,incoming->page_count*sizeof(*plan->list));
    return 1;
memory:
    snprintf(error,n,"Cannot allocate module replacement or kept instrument");return 0;
}

static int module_remap_page(const ModuleReplacement *plan,int page,size_t before)
{
    return page>=0 && (size_t)page<before?plan->destination[page]:page;
}

static void module_refresh_page_keys(const ModuleReplacement *plan,size_t before,
    AudioState *audio,TsUiState *ui,MosaicController *mosaic)
{
    ui->fm_source_page=module_remap_page(plan,ui->fm_source_page,before);
    if(audio->mosaic_keyboard_sample && audio->mosaic_keyboard_key.page>=0) {
        TsMosaicSourceKey *key=&audio->mosaic_keyboard_key;
        key->page=module_remap_page(plan,key->page,before);
        snprintf(audio->mosaic_keyboard_label,sizeof(audio->mosaic_keyboard_label),
                 "PAGE %02d / SOUND %02d",key->page+1,key->page*TS_BANK_SLOT_COUNT+key->slot+1);
        ui->mosaic_live_key=*key;
    }
    for(int i=0;i<audio->mosaic_source_count;++i) {
        TsMosaicSourceKey *key=&audio->mosaic_source_keys[i];
        key->page=module_remap_page(plan,key->page,before);
    }
    if(mosaic) {
        for(int i=0;i<mosaic->picked_count;++i) {
            TsMosaicSourceKey *key=&mosaic->picked_keys[i];
            key->page=module_remap_page(plan,key->page,before);
        }
        mosaic_picks_sync(ui,mosaic);
        mosaic->audition_key.page=module_remap_page(plan,mosaic->audition_key.page,before);
        mosaic->source_key.page=module_remap_page(plan,mosaic->source_key.page,before);
        mosaic->pattern_ready=0;mosaic->bank_page=-1;mosaic->browser_initialized=0;
    }
    memset(ui->mosaic_sources,0,sizeof(ui->mosaic_sources));
    ui->mosaic_source_count=0;ui->mosaic_source_selected=-1;
}
