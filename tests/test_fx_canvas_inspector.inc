static void inspector_select(int node_id)
{
    fx_build(&pages,&bank);FxCanvasNode *n=node(node_id);assert(n);
    fx_clear_wires();fx_select(n,0);matrix_window.effect_open=matrix_window.compressor_open=0;
    mx_processor_read(&audio,&matrix_window.fixed);assert(fx_inspector_build()>0);
}
static void inspector_controls(const char *directory)
{
    MatrixWindow *w=&matrix_window;MatrixSnapshot *saved=mx_snapshot(0,&audio,&pages,&bank);assert(saved);
    int ow,oh;SDL_GetWindowSize(w->window,&ow,&oh);SDL_SetWindowSize(w->window,MATRIX_BASE_W,MATRIX_BASE_H);mx_prepare_surface(w);
    /* A cancelled confirmation changes neither routing nor history. */
    int undo=w->history_cursor;static TsMatrixControls routing;routing=w->controls;
    toolbar_click(FX_TOOL_CLEAR);assert(fx_canvas.confirm_clear);assert(!memcmp(&routing,&w->controls,sizeof(routing)));
    if(directory){char path[1024];snprintf(path,sizeof(path),"%s/clear-confirmation.bmp",directory);screenshot(path);}
    key(SDLK_RETURN,0);assert(!fx_canvas.confirm_clear && w->history_cursor==undo);
    toolbar_click(FX_TOOL_CLEAR);click(400,458,1);assert(!fx_canvas.confirm_clear && w->history_cursor==undo);
    toolbar_click(FX_TOOL_CLEAR);key(SDLK_ESCAPE,0);assert(!fx_canvas.confirm_clear && w->history_cursor==undo);
    /* Inspector wheel must edit the audible EQ, without moving the view. */
    inspector_select(TS_MATRIX_EQ);float zoom=w->layout->canvas_zoom,old=audio.sister.master_eq.controls.band[0].gain_db;
    edit_wheel(1110,FX_INSPECT_FIRST+3*TS_UI_PARAMETER_WRAPPED_HEIGHT+20,1,0);
    assert(audio.sister.master_eq.controls.band[0].gain_db>old && w->layout->canvas_zoom==zoom);
    key(SDLK_z,KMOD_CTRL);assert(audio.sister.master_eq.controls.band[0].gain_db==old);
    fx_inspector_build();click(fx_inspector_x()+fx_inspector_width()-20,FX_INSPECT_PAGER+12,1);assert(fx_canvas.inspector_page==1);
    old=fx_inspector.control[FX_INSPECT_ROWS].value;edit_wheel(1110,FX_INSPECT_FIRST+20,1,0);
    fx_inspector_build();assert(fx_inspector.control[FX_INSPECT_ROWS].value!=old);key(SDLK_z,KMOD_CTRL);
    /* Display morphing EQ values without adding the audio clock to history.
       Stop adopts the audible curve before manual edits or undo. */
    TsMasterEq *eq=&audio.sister.master_eq;TsMasterEqControls eq_before=eq->controls;TsEqMorph morph_before=eq->morph;
    ts_master_eq_prepare(eq,48000);ts_master_eq_morph_capture(eq,0);
    TsMasterEqControls endpoint=eq_before;endpoint.band[0].gain_db=9;ts_master_eq_set(eq,&endpoint);ts_master_eq_morph_capture(eq,1);
    assert(ts_master_eq_morph_start(eq));
    for(int i=0;i<1024;++i)ts_master_eq_process(eq,(TsStereoFrame){.1f,.1f});
    mx_processor_read(&audio,&w->fixed);fx_canvas.inspector_page=0;fx_inspector_build();
    assert(w->eq_morph_owned && w->live_eq.band[0].gain_db!=w->fixed.eq.band[0].gain_db);
    old=eq->live.band[0].gain_db;undo=w->history_cursor;edit_wheel(1110,FX_INSPECT_FIRST+3*TS_UI_PARAMETER_WRAPPED_HEIGHT+20,1,0);
    assert(eq->morph_running && eq->live.band[0].gain_db==old && w->history_cursor==undo);
    click(1110,FX_TOP+74,1);assert(!eq->morph_running && eq->controls.band[0].gain_db==old);
    edit_wheel(1110,FX_INSPECT_FIRST+3*TS_UI_PARAMETER_WRAPPED_HEIGHT+20,1,0);assert(eq->controls.band[0].gain_db>old);
    key(SDLK_z,KMOD_CTRL);assert(eq->controls.band[0].gain_db==old);
    ts_master_eq_morph_set(eq,&morph_before);ts_master_eq_set(eq,&eq_before);matrix_history_clear();
    const int fixed[]={TS_MATRIX_MAIN,TS_MATRIX_SISTER,TS_MATRIX_PRISM,TS_MATRIX_BOARD,TS_MATRIX_FALLOUT,TS_MATRIX_LIMITER,TS_MATRIX_COMPRESSOR};
    for(size_t i=0;i<sizeof(fixed)/sizeof(*fixed);++i)inspector_select(fixed[i]);
    inspector_select(TS_MATRIX_LIMITER);
    TsSisterLimiter *limiter=&audio.sister.limiter;assert(ts_sister_limiter_reconfigure(limiter,48000));
    for(int i=0;i<1000;++i)ts_sister_limiter_process(limiter,(TsStereoFrame){.2f,-.1f},NULL,NULL);
    TsStereoFrame *storage=limiter->delay;uint64_t frames=limiter->processed_frames;old=limiter->ceiling_db;
    edit_wheel(1110,FX_INSPECT_FIRST+20,-1,0);assert(limiter->ceiling_db<old && limiter->delay==storage && limiter->processed_frames==frames);
    key(SDLK_z,KMOD_CTRL);assert(limiter->ceiling_db==old && limiter->delay==storage && limiter->processed_frames==frames);
    edit_wheel(1110,FX_INSPECT_FIRST+TS_UI_PARAMETER_WRAPPED_HEIGHT+20,1,0);assert(limiter->delay_ramp && limiter->delay==storage && limiter->processed_frames==frames);
    key(SDLK_z,KMOD_CTRL);
    /* The compact SunVox submenu navigates before committing one creation. */
    fx_popup_open(400,220);click(fx_canvas.popup_x+60,fx_canvas.popup_y+40+(TS_MATRIX_FX_SUNVOX-1)*30,1);
    assert(fx_canvas.popup==2 && !sunvox_editor.node);
    if(directory){char path[1024];snprintf(path,sizeof(path),"%s/sunvox-menu.bmp",directory);screenshot(path);}
    int list[512],nc;const char *categories[32];int count=fx_popup_catalog(list,categories,&nc);assert(count==ts_sunvox_factory_count());
    key(SDLK_d,0);key(SDLK_e,0);key(SDLK_l,0);
    int found=fx_popup_catalog(list,categories,&nc);
    assert(found>0 && found<count && !strcmp(fx_shelf.query,"del"));
    char shelf_path[128];snprintf(shelf_path,sizeof shelf_path,"test-shelf-%llu.txt",(unsigned long long)SDL_GetPerformanceCounter());
    fx_shelf_start(shelf_path);strcpy(fx_shelf.query,"del");
    assert(!strcmp(ts_act(33)->name,"flop") && !strcmp(ts_act(164)->name,"kafka2"));
    fx_shelf.act[33]=fx_shelf.act[164]=1;
    key(SDLK_TAB,0);assert(fx_shelf.pin[list[0]]);
    int pinned=list[0];assert(!fx_shelf.save_failed);
    for(int i=0;i<10;i++)fx_shelf_remember(i);
    fx_shelf_remember(7);
    FILE *shelf_file=fopen(shelf_path,"ab");assert(shelf_file);
    fputs("P broken\nR 0000000000000000\n",shelf_file);fclose(shelf_file);
    fx_shelf_start(shelf_path);assert(!remove(shelf_path));
    assert(fx_shelf.act[33] && fx_shelf.act[164]);
    assert(fx_shelf.pin[pinned] && fx_shelf.count==6 && fx_shelf.recent[0]==7 && fx_shelf.recent[1]==9);
    int menu[512];sunvox_editor.category=0;sunvox_editor.filter[0]=0;
    fx_shelf.mode=1;assert(svfx_catalog(menu,categories,&nc)==1 && menu[0]==pinned);
    fx_shelf.mode=2;assert(svfx_catalog(menu,categories,&nc)==6 && menu[0]==7);
    fx_shelf.mode=0;fx_shelf.path[0]=0;strcpy(fx_shelf.query,"del");
    key(SDLK_TAB,0);assert(!fx_shelf.pin[list[0]]);
    key(SDLK_BACKSPACE,0);key(SDLK_BACKSPACE,0);key(SDLK_BACKSPACE,0);
    assert(!fx_shelf.query[0] && fx_canvas.popup==2);
    key(SDLK_PAGEDOWN,0);assert(fx_canvas.popup_selected==FX_POPUP_ROWS);
    key(SDLK_END,0);assert(fx_canvas.popup_selected==count-1);
    key(SDLK_ESCAPE,0);assert(fx_canvas.popup==1);key(SDLK_ESCAPE,0);assert(!fx_canvas.popup);
    int factory=-1;TsSunVoxControls patch;
    for(int i=0;i<ts_sunvox_factory_count();++i) {
        assert(ts_sunvox_select(&patch,i));TsSunVoxEngine *probe=ts_sunvox_new(&patch,48000);assert(probe);ts_sunvox_free(probe);
        if(ts_sunvox_parameter_count(&patch)>FX_INSPECT_ROWS){factory=i;break;}
    }
    assert(factory>=0);fx_popup_open(400,220);fx_canvas.popup=2;fx_canvas.popup_selected=factory;
    undo=w->history_cursor;key(SDLK_RETURN,0);assert(!fx_canvas.popup && !sunvox_editor.node && w->history_cursor==undo+1);
    int slot=mx_effect_slot();assert(slot>=0 && w->controls.effect[slot].sunvox.patch==patch.patch);
    uint32_t id=w->effect_open;TsMatrixEffectNode *engine=audio.sister.matrix_effects.current[slot];assert(engine);
    assert(fx_inspector_build()==ts_sunvox_parameter_count(&patch)+3);
    zoom=w->layout->canvas_zoom;edit_wheel(1110,FX_INSPECT_FIRST+20,1,0);
    assert(w->controls.effect[slot].sunvox.value[0]>=0 && w->layout->canvas_zoom==zoom && engine==audio.sister.matrix_effects.current[slot]);
    pointer(SDL_MOUSEBUTTONDOWN,1110,FX_INSPECT_FIRST+20,SDL_BUTTON_RIGHT,1);pointer(SDL_MOUSEBUTTONUP,1110,FX_INSPECT_FIRST+20,SDL_BUTTON_RIGHT,1);
    assert(w->controls.effect[slot].sunvox.value[0]==-1);
    click(fx_inspector_x()+fx_inspector_width()-20,FX_INSPECT_PAGER+12,1);assert(fx_canvas.inspector_page==1);edit_wheel(1110,FX_INSPECT_FIRST+20,1,0);
    assert(w->controls.effect[slot].sunvox.value[FX_INSPECT_ROWS]>=0);
    if(directory){char path[1024];snprintf(path,sizeof(path),"%s/sunvox-inspector.bmp",directory);screenshot(path);}
    click(1100,FX_INSPECT_ACTION+12,1);assert(sunvox_editor.node==id);key(SDLK_ESCAPE,0);assert(!sunvox_editor.node);
    /* World grid snapping keeps group offsets, works after zoom/pan, and has
       an explicit off switch and temporary Alt bypass. */
    fx_build(&pages,&bank);FxCanvasNode *n=instance(id);assert(n);fx_select(n,0);
    TsFxCanvasPosition *pos=fx_position(n->row,0);pos->x=5;pos->y=11;
    w->layout->canvas_snap=1;w->layout->canvas_zoom=.5f;w->layout->canvas_x=17;w->layout->canvas_y=23;
    fx_build(&pages,&bank);fx_canvas.mouse_x=400;fx_canvas.mouse_y=300;
    key(SDLK_g,0);pointer(SDL_MOUSEMOTION,417,319,0,0);key(SDLK_RETURN,0);
    pos=fx_position(n->row,0);assert(pos->x==32 && pos->y==48);
    key(SDLK_z,KMOD_CTRL);pos=fx_position(n->row,0);assert(pos->x==5 && pos->y==11);
    fx_build(&pages,&bank);fx_canvas.mouse_x=400;fx_canvas.mouse_y=300;key(SDLK_g,0);
    SDL_SetModState(KMOD_ALT);pointer(SDL_MOUSEMOTION,417,319,0,0);key(SDLK_RETURN,0);SDL_SetModState(KMOD_NONE);
    pos=fx_position(n->row,0);assert(pos->x==39 && pos->y==49);
    /* Resize legacy cards of different sizes. Each uses the same world origin,
       even after a free move and at a fractional zoom with a panned view. */
    fx_build(&pages,&bank);FxCanvasNode *other=node(TS_MATRIX_EQ);assert(other);fx_select(other,1);
    TsFxCanvasPosition *second=fx_position(other->row,1);
    pos->x=-65;pos->y=9;second->x=67;second->y=17;second->scale=.5f;
    w->layout->canvas_zoom=.73f;fx_build(&pages,&bank);
    pointer(SDL_MOUSEMOTION,401,301,0,0);key(SDLK_s,0);pointer(SDL_MOUSEMOTION,501,301,0,0);key(SDLK_RETURN,0);
    assert(pos->x==-64 && pos->y==16 && second->x==64 && second->y==16);
    assert(pos->scale>1.4f && second->scale<.72f);
    fx_build(&pages,&bank);FxCanvasNode *scaled=instance(id);
    assert(pos->grid_sized && second->grid_sized && scaled->grid_sized);
    assert(fmodf(scaled->x+fx_node_w(scaled),FX_GRID)==0 && fmodf(scaled->y+fx_node_h(scaled),FX_GRID)==0);
    assert(fmodf(fx_port_y(scaled,0),FX_GRID)==0 && fmodf(fx_port_y(scaled,1),FX_GRID)==0);
    assert(fx_port_y(scaled,1)>fx_port_y(scaled,0));
    key(SDLK_g,0);pointer(SDL_MOUSEMOTION,531,331,0,0);key(SDLK_RETURN,0);
    assert(pos->x==-16 && pos->y==64 && second->x==112 && second->y==64);
    TsUiRect snap=fx_toolbar_rect(FX_TOOL_SNAP);
    pointer(SDL_MOUSEBUTTONDOWN,snap.x+12,snap.y+12,SDL_BUTTON_RIGHT,1);
    assert(w->layout->canvas_snap_ports && w->layout->canvas_snap);view_codec();
    pos->y=29-fx_card_height(pos->scale,pos->grid_sized)*.5f;second->y=34-fx_card_height(second->scale,second->grid_sized)*.5f;
    fx_build(&pages,&bank);key(SDLK_g,0);pointer(SDL_MOUSEMOTION,531,355,0,0);key(SDLK_RETURN,0);
    assert(fabsf(pos->y+fx_card_height(pos->scale,pos->grid_sized)*.5f-64)<.001f);
    assert(fabsf(second->y+fx_card_height(second->scale,second->grid_sized)*.5f-64)<.001f);
    key(SDLK_s,0);pointer(SDL_MOUSEMOTION,491,355,0,0);key(SDLK_RETURN,0);
    assert(fabsf(pos->y+fx_card_height(pos->scale,pos->grid_sized)*.5f-64)<.001f);
    assert(fabsf(second->y+fx_card_height(second->scale,second->grid_sized)*.5f-64)<.001f);
    toolbar_click(FX_TOOL_SNAP);assert(!w->layout->canvas_snap);view_codec();
    assert(mx_apply(saved,0,&audio,&ui,&pages,&bank));free(saved);matrix_history_clear();
    w->layout=&audio.sister.matrix_layout;w->mosaic=ui.mosaic;w->epoch=ui.mosaic?ui.mosaic->epoch:0;
    SDL_SetWindowSize(w->window,ow,oh);fx_build(&pages,&bank);fx_clear_selection();
}
