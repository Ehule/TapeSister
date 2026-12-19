/* UI-owned bounded history. Stable IDs keep deleted/reordered cards and tiles
   from redirecting old edits onto unrelated objects. No DSP histories are copied. */
typedef struct { MatrixRow row;TsSourceRoute route;char name[64];uint32_t color;int muted,solo; } MatrixSavedRoute;
struct MatrixSnapshot {
    TsMatrixControls controls;TsRouterControls router;TsSpatialControls spatial;
    TsCompressorControls compressor;FxProcessorState fixed;
    TsInsertControls insert;uint16_t sources;int count;
    int movement_count;
    uint64_t movement_ids[TS_GALLERY_LIMIT];
    char movement_names[TS_GALLERY_LIMIT][TS_GALLERY_NAME];
    TsMatrixLayout layout;
    TsSourceRoute virtual_output;
    MatrixSavedRoute routes[];
};
static void mx_refresh_tracker(TsSamplePages *pages,TsInstrument *bank)
{ts_tapehead_refresh_routes(pages,bank);}
static MatrixSnapshot *mx_snapshot(SDL_AudioDeviceID device,AudioState *audio,TsSamplePages *pages,TsInstrument *bank)
{
    ++mx_activity_epoch;
    size_t count=TS_TRACKER_LANES;
    for(int c=0;c<mx_scene_count();++c) {
        TsMosaic *m=mx_scene_at(c);if(m)for(int i=0;i<TS_MOSAIC_EVENTS;++i)count+=m->events[i].id!=0;
    }
    for(size_t p=0;p<ts_sample_pages_count(pages);++p) {
        const TsInstrument *page=ts_sample_pages_page(pages,bank,p);if(!page)continue;
        for(int i=0;i<TS_BANK_SLOT_COUNT;++i)count+=page->bank[i].occupied!=0;
    }
    MatrixSnapshot *s=calloc(1,sizeof(*s)+count*sizeof(s->routes[0]));if(!s)return NULL;
    if(pages->gallery) {
        s->movement_count=pages->gallery->count;
        for(int i=0;i<s->movement_count;++i) {
            s->movement_ids[i]=pages->gallery->canvas[i].id;
            memcpy(s->movement_names[i],pages->gallery->canvas[i].name,TS_GALLERY_NAME);
        }
    }
    s->layout=audio->sister.matrix_layout; /* Presentation metadata is UI-owned. */
    if(device)SDL_LockAudioDevice(device);
    s->controls=audio->sister.matrix.controls;s->router=audio->sister.router.controls;s->spatial=audio->sister.spatial.controls;
    s->compressor=audio->sister.compressor.controls;
    /* Capture committed state without replacing a pending UI edit. */
    mx_processor_read(audio,&s->fixed);matrix_window.fixed=s->fixed;
    s->insert=audio->sister.insert.controls;s->sources=audio->sister.source_switches;
    if(device)SDL_UnlockAudioDevice(device);
    for(int i=0;i<TS_TRACKER_LANES;++i)s->routes[s->count++]=(MatrixSavedRoute){.row={.kind=0,.index=i},.route=pages->tracker.lanes[i].output_route};
    for(size_t p=0;p<ts_sample_pages_count(pages);++p) {
        const TsInstrument *page=ts_sample_pages_page(pages,bank,p);if(!page)continue;
        for(int i=0;i<TS_BANK_SLOT_COUNT;++i)if(page->bank[i].occupied)
            s->routes[s->count++]=(MatrixSavedRoute){.row={.kind=1,.tile=page->bank[i].tile_id},.route=page->bank[i].output_route};
    }
    for(int c=0;c<mx_scene_count();++c) {
        TsMosaic *m=mx_scene_at(c);if(!m)continue;
        for(int i=0;i<TS_MOSAIC_EVENTS;++i)if(m->events[i].id) {
            const TsMosaicEvent *e=&m->events[i];MatrixSavedRoute *r=&s->routes[s->count++];
            *r=(MatrixSavedRoute){.row={.kind=3,.index=i,.tile=e->id,.canvas=mx_scene_id(c)},.route=e->output_route,.color=e->color,.muted=e->muted,.solo=e->solo};
            memcpy(r->name,e->name,sizeof(r->name));
        }
    }
    return s;
}
static int mx_equal(const MatrixSnapshot *a,const MatrixSnapshot *b)
{
    /* Navigation is saved with the project, but must not fill edit history or
       discard redo. Card positions, sizes, colors and groups remain undoable. */
    return a && b && a->count==b->count &&
        !memcmp(a,b,offsetof(MatrixSnapshot,layout)) &&
        !memcmp(&a->layout,&b->layout,offsetof(TsMatrixLayout,canvas_view)) &&
        a->layout.canvas_straight==b->layout.canvas_straight &&
        a->layout.canvas_snap==b->layout.canvas_snap && a->layout.canvas_snap_ports==b->layout.canvas_snap_ports &&
        !memcmp(a->layout.canvas,b->layout.canvas,sizeof(TsMatrixLayout)-offsetof(TsMatrixLayout,canvas)) &&
        !memcmp(a->routes,b->routes,(size_t)a->count*sizeof(a->routes[0]));
}
static void mx_keep_canvas_view(TsMatrixLayout *layout,const TsMatrixLayout *view)
{
    layout->canvas_view=view->canvas_view;layout->canvas_split=view->canvas_split;
    layout->canvas_x=view->canvas_x;layout->canvas_y=view->canvas_y;layout->canvas_zoom=view->canvas_zoom;
}
static void mx_restore_names(const MatrixSnapshot *s,TsUiState *ui,TsSamplePages *pages)
{
    TsMosaicGallery *g=pages->gallery;
    if(g)for(int c=0;c<g->count;++c)for(int i=0;i<s->movement_count;++i)
        if(g->canvas[c].id==s->movement_ids[i]) {
            memcpy(g->canvas[c].name,s->movement_names[i],TS_GALLERY_NAME);
            memcpy(ui->mosaic_gallery_names[c],s->movement_names[i],TS_GALLERY_NAME);
        }
    for(int i=0;i<s->count;++i) {
        const MatrixSavedRoute *r=&s->routes[i];if(r->row.kind!=3)continue;
        TsMosaicEvent *e=mx_card(r->row);if(!e)continue;
        if(strcmp(e->name,r->name) || e->color!=r->color) {
            memcpy(e->name,r->name,sizeof(e->name));e->color=r->color;
            ++e->revision;++mx_card_scene(r->row)->revision;
        }
    }
}
static int mx_audio_equal(const MatrixSnapshot *a,const MatrixSnapshot *b)
{
    if(a->count!=b->count || memcmp(a,b,offsetof(MatrixSnapshot,movement_count)))return 0;
    for(int i=0;i<a->count;++i) {
        const MatrixSavedRoute *x=&a->routes[i],*y=&b->routes[i];
        if(!mx_same(x->row,y->row) || memcmp(&x->route,&y->route,sizeof(x->route)) ||
           x->muted!=y->muted || x->solo!=y->solo)return 0;
    }
    return 1;
}
static int mx_apply(const MatrixSnapshot *s,SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    if(!s)return 0;MatrixWindow *w=&matrix_window;
    TsMatrixControls controls=s->controls;
    if(controls.next_effect_id<audio->sister.matrix.controls.next_effect_id)controls.next_effect_id=audio->sister.matrix.controls.next_effect_id;
    for(int i=0;i<ts_fx_limit(&controls);++i){
        const TsMatrixEffectControls *v=ts_matrix_effect_at(&controls,i);
        if(v->type!=TS_MATRIX_FX_PEDALBOARD)continue;
        const TsMatrixControls *live=&audio->sister.matrix.controls;
        const TsMatrixEffectControls *old=ts_matrix_effect_at(live,ts_fx_find(live,v->id));
        if(old && old->type==v->type && v->board.next_id<old->board.next_id){
            TsMatrixEffectControls copy=*v;copy.board.next_id=old->board.next_id;
            if(!ts_fx_set(&controls,i,&copy))return 0;
        }
    }
    TsMatrixEffectPlan plan;if(!mx_stage_effects(device,audio,&controls,&plan))return 0;
    TsSisterFxControls fixed_fx=s->fixed.parameters.fx;
    if(fixed_fx.next_slot_id<audio->sister.parameters.fx.next_slot_id)fixed_fx.next_slot_id=audio->sister.parameters.fx.next_slot_id;
    TsSisterSunVoxPlan fixed_plan;
    if(!sister_stage_fx(device,audio,&fixed_fx,&fixed_plan)){ts_matrix_effects_discard(&plan);return 0;}
    int split=audio->sister.matrix_layout.canvas_split;
    audio->sister.matrix_layout=s->layout;audio->sister.matrix_layout.canvas_split=split;
    if(device)SDL_LockAudioDevice(device);
    for(int i=0;i<s->count;++i) {
        MatrixSavedRoute v=s->routes[i];
        if(v.row.kind==0)pages->tracker.lanes[v.row.index].output_route=v.route;
        else if(v.row.kind==1) {
            TsBankSlot *tile=mx_tile(pages,bank,v.row.tile);
            if(tile){tile->output_route=v.route;source_route_update_voices(audio,v.row.tile,v.route);}
        } else {TsMosaicEvent *e=mx_card(v.row);if(e){e->output_route=v.route;memcpy(e->name,v.name,sizeof(e->name));e->color=v.color;e->muted=v.muted;e->solo=v.solo;++e->revision;++mx_card_scene(v.row)->revision;}}
    }
    ts_matrix_effects_commit(&audio->sister.matrix_effects,&controls,(unsigned)audio->output_rate,&plan);
    ts_matrix_set_live(&audio->sister.matrix,&controls,(unsigned)audio->output_rate);
    ts_compressor_set(&audio->sister.compressor,&s->compressor);
    ts_sister_sunvox_commit(&audio->sister.post_fx,&fixed_plan);
    FxProcessorState fixed=s->fixed;fixed.parameters.fx=fixed_fx;mx_processor_apply(audio,ui,&fixed);
    w->compressor=ui->config.compressor=s->compressor;
    ts_sister_runtime_set_router(&audio->sister,&s->router);
    ts_spatial_recall(&audio->sister.spatial,&s->spatial);
    ts_sister_runtime_set_insert(&audio->sister,&s->insert);
    ts_sister_runtime_set_sources(&audio->sister,s->sources);
    w->controls=ui->config.matrix=controls;w->legacy=ui->config.router=s->router;
    w->array=ui->config.spatial=s->spatial;ui->config.insert=s->insert;
    audio->gallery_external_roots=ts_sample_pages_external_effect_roots(pages,bank);
    if(device)SDL_UnlockAudioDevice(device);
    mx_restore_names(s,ui,pages);
    mx_refresh_tracker(pages,bank);mx_rows(pages,bank);mx_reveal_column(w->destination);w->dirty=1;return 1;
}
static void matrix_history_clear(void)
{
    modulation_hide();
    svfx_close();
    ++mx_activity_epoch;
    fx_context_reset();
    MatrixWindow *w=&matrix_window;
    for(int i=0;i<w->history_count;++i)free(w->history[i]);
    free(w->pending);free(w->original);free(w->edited);
    w->pending=w->original=w->edited=NULL;w->history_count=w->history_cursor=0;
    w->routing_panel=w->show_sources=0;
    w->original_active=w->selection_count=w->drag=w->layout_focus=0;w->effect_open=0;w->effect_menu=0;
}
static void mx_push(MatrixSnapshot *s)
{
    MatrixWindow *w=&matrix_window;
    for(int i=w->history_cursor;i<w->history_count;++i)free(w->history[i]);
    w->history_count=w->history_cursor;
    if(w->history_count==32){free(w->history[0]);memmove(w->history,w->history+1,31*sizeof(*w->history));--w->history_count;}
    w->history[w->history_count++]=s;w->history_cursor=w->history_count;
}
static void mx_original(SDL_AudioDeviceID device,AudioState *audio,TsSamplePages *pages,TsInstrument *bank)
{
    if(!matrix_window.original)matrix_window.original=mx_snapshot(device,audio,pages,bank);
}
static void mx_undo(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank,int redo)
{
    MatrixWindow *w=&matrix_window;w->history_skip=1;w->drag=0;
    if(w->original_active){snprintf(w->status,sizeof(w->status),"SELECT EDITED TO USE UNDO/REDO.");return;}
    int at=redo?w->history_cursor:w->history_cursor-1;if(at<0 || at>=w->history_count)return;
    MatrixSnapshot *now=mx_snapshot(device,audio,pages,bank);if(!now)return;
    MatrixSnapshot *saved=w->history[at];
    if(mx_audio_equal(saved,now)) {
        mx_restore_names(saved,ui,pages);
        /* Undoing a view edit must not reapply controls or touch DSP history. */
        int split=audio->sister.matrix_layout.canvas_split;
        audio->sister.matrix_layout=saved->layout;audio->sister.matrix_layout.canvas_split=split;mx_rows(pages,bank);mx_reveal_column(w->destination);
        if(w->layout_focus==1 && w->selected>=0)w->scroll=SDL_clamp(w->selected-MATRIX_VISIBLE+1,0,SDL_max(0,w->count-MATRIX_VISIBLE));
        w->dirty=1;
    } else if(!mx_apply(saved,device,audio,ui,pages,bank)){free(now);return;}
    mx_keep_canvas_view(&audio->sister.matrix_layout,&now->layout);
    free(saved);w->history[at]=now;
    w->history_cursor+=redo?1:-1;snprintf(w->status,sizeof(w->status),"%s MATRIX EDIT (%d / %d)",redo?"REDID":"UNDID",w->history_cursor,w->history_count);
}
static void mx_ab(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    MatrixWindow *w=&matrix_window;w->history_skip=1;w->drag=0;
    if(!w->original){snprintf(w->status,sizeof(w->status),"ORIGINAL IS CAPTURED WHEN YOU FIRST EDIT ROUTING IN THIS PROJECT.");return;}
    if(w->original_active) {if(!mx_apply(w->edited,device,audio,ui,pages,bank))return;w->original_active=0;}
    else {free(w->edited);w->edited=mx_snapshot(device,audio,pages,bank);if(!w->edited)return;if(!mx_apply(w->original,device,audio,ui,pages,bank))return;w->original_active=1;}
    snprintf(w->status,sizeof(w->status),"AUDITIONING %s - A/B PRESERVES THE EDITED ROUTING AND UNDO HISTORY.",w->original_active?"ORIGINAL":"EDITED");
}
static void mx_restore(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    MatrixWindow *w=&matrix_window;w->history_skip=1;
    if(!w->original)return;
    const SDL_MessageBoxButtonData buttons[]={{SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT,0,"Cancel"},{SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT,1,"Restore original"}};
    SDL_MessageBoxData dialog={SDL_MESSAGEBOX_WARNING,w->window,"Restore original routing?",
        "Replace edited routing with the original? You can undo this restore. Audio and arrangement edits are kept.",2,buttons,NULL};
    int choice=0;if(SDL_ShowMessageBox(&dialog,&choice)<0 || choice!=1)return;
    if(w->original_active){if(!mx_apply(w->edited,device,audio,ui,pages,bank))return;w->original_active=0;}
    MatrixSnapshot *now=mx_snapshot(device,audio,pages,bank);if(!now)return;
    if(!mx_apply(w->original,device,audio,ui,pages,bank)){free(now);return;}mx_push(now);
    free(w->edited);w->edited=NULL;snprintf(w->status,sizeof(w->status),"ORIGINAL ROUTING RESTORED - CTRL+Z TO UNDO.");
}
