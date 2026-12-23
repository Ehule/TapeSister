static void edit_settle(void)
{
    for(int f=0;f<1024;++f) {
        ts_matrix_effects_tick(&audio.sister.matrix_effects);
        for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)ts_matrix_effects_process(&audio.sister.matrix_effects,i,(TsStereoFrame){0},(TsStereoFrame){0},0);
    }
    mx_collect_effects(0,&audio);
}
static void edit_wheel(int x,int y,int amount,int mod)
{
    int width,height;SDL_GetWindowSize(matrix_window.window,&width,&height);
    SDL_Event e;SDL_zero(e);e.type=SDL_MOUSEWHEEL;e.wheel.windowID=matrix_window.id;e.wheel.y=amount;
#if SDL_VERSION_ATLEAST(2,26,0)
    e.wheel.mouseX=x*width/MATRIX_W;e.wheel.mouseY=y*height/MATRIX_H;
#else
    SDL_WarpMouseInWindow(matrix_window.window,x*width/MATRIX_W,y*height/MATRIX_H);
#endif
    SDL_SetModState(mod);assert(event(&e));SDL_SetModState(KMOD_NONE);
}
static int edit_slot(uint32_t id)
{for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)if(matrix_window.controls.effect[i].id==id)return i;return -1;}
static void ecology_keep_loop(void)
{
    AudioState *a=calloc(1,sizeof *a);TsUiState *u=calloc(1,sizeof *u);
    TsSamplePages *p=calloc(1,sizeof *p);TsInstrument *b=calloc(1,sizeof *b);
    TsMatrixControls *c=calloc(1,sizeof *c);char err[180];
    assert(a && u && p && b && c);
    ts_instrument_init(b);assert(ts_sample_pages_init(p,err,sizeof err));
    a->output_rate=16000;ts_matrix_default(c);c->enabled=1;
    assert(ts_matrix_effect_add(c,TS_MATRIX_FX_BUFFER)==0);
    assert(ts_matrix_effect_add(c,TS_MATRIX_FX_HEAD)==1);
    ts_mod_parameter_value(c->effect+1,0,TS_MOD_B,.375f,err,sizeof err);
    assert(!strcmp(err,"-0.50x"));
    TsMatrixEffects *f=&a->sister.matrix_effects;
    ts_matrix_effects_init(f);assert(ts_matrix_effects_restore(f,c,16000));
    int prior=fx_inspector.slot;fx_inspector.slot=0;
    for(int i=0;i<9025;i++){
        float sample=i/18050.f;
        ts_matrix_effects_process(f,0,(TsStereoFrame){sample,-sample},(TsStereoFrame){0},1);
        ts_matrix_effects_end_frame(f);
    }
    fx_keep_buffer(c->effect,0,a,u,p,b);assert(!u->project_modified);
    assert(ts_matrix_voice_command(f,0,c->effect[0].id,TS_VOICE_HOLD_A,NULL)==1);
    fx_keep_buffer(c->effect,0,a,u,p,b);assert(u->project_modified && !u->captured_tile_page);
    const TsBankSlot *kept=b->bank+u->captured_tile_slot;
    assert(kept->occupied && kept->has_loop && kept->loop_mode==TS_LOOP_FORWARD);
    assert(!kept->loop_first && kept->loop_last==9025 && kept->sample.frames==9025);
    assert(kept->sample.channels==2 && kept->sample.sample_rate==16000);
    for(int i=0;i<9025;i++)assert(fabsf(kept->sample.data[i*2]-i/18050.f)<1e-6f &&
                                   fabsf(kept->sample.data[i*2+1]+i/18050.f)<1e-6f);
    fx_inspector.slot=prior;ts_matrix_effects_free(f);
    ts_sample_pages_free(p);ts_instrument_free(b);free(c);free(b);free(p);free(u);free(a);
}
static void edit_controls(void)
{
    ecology_keep_loop();
    MatrixWindow *w=&matrix_window;edit_settle();
    MatrixSnapshot *saved=mx_snapshot(0,&audio,&pages,&bank);assert(saved);
    MatrixSnapshot *fixture=mx_snapshot(0,&audio,&pages,&bank);assert(fixture);
    TsMatrixControls *c=&fixture->controls;ts_matrix_default(c);c->enabled=1;
    /* Keep IDs globally monotonic even while replacing this test fixture. */
    c->next_effect_id=w->controls.next_effect_id;
    for(int i=0;i<TS_MATRIX_ROWS;++i)c->row[i]=(TsSourceRoute){.matrix_enabled=1};
    int types[]={TS_SISTER_FX_REVERB,TS_SISTER_FX_TRANSIENT,TS_MATRIX_FX_COMPRESSOR,TS_MATRIX_FX_META,TS_MATRIX_FX_SUNVOX};
    uint32_t id[5];
    for(int i=0;i<5;++i){assert(ts_matrix_effect_add(c,types[i])==i);id[i]=c->effect[i].id;}
    assert(ts_matrix_connect(c,TS_MATRIX_EFFECT_BASE,TS_MATRIX_EFFECT_BASE+1,1000)==1);
    assert(ts_matrix_connect(c,TS_MATRIX_EFFECT_BASE,TS_MATRIX_EFFECT_SC_BASE+2,500)==1);
    ts_matrix_layout_default(&fixture->layout);fixture->layout.canvas_snap=0;assert(mx_apply(fixture,0,&audio,&ui,&pages,&bank));free(fixture);
    matrix_history_clear();w->layout=&audio.sister.matrix_layout;fx_view(1,&pages,&bank);fx_canvas.fit=0;
    SDL_SetWindowSize(w->window,1280,840);TsMatrixLayout *l=w->layout;l->canvas_x=l->canvas_y=0;l->canvas_zoom=1;l->canvas_view=1;
    fx_build(&pages,&bank);
    for(int i=0;i<l->canvas_count;++i)l->canvas[i].x=l->canvas[i].y=-5000;
    const float xy[5][2]={{40,50},{390,50},{390,260},{40,260},{740,450}};
    for(int i=0;i<5;++i){TsFxCanvasPosition *p=fx_position(instance(id[i])->row,0);p->x=xy[i][0];p->y=xy[i][1];}
    fx_build(&pages,&bank);edit_settle();
    void *engine=audio.sister.matrix_effects.current[0];assert(engine);
    /* Shift-click toggles modules without creating a self-route. */
    click(80,190,1);assert(fx_chosen(instance(id[0])->row));
    SDL_SetModState(KMOD_SHIFT);click(450,190,1);SDL_SetModState(KMOD_NONE);
    assert(w->selection_count==2 && fx_chosen(instance(id[1])->row));
    assert(!w->controls.row[TS_MATRIX_EFFECT_BASE+1].matrix_gain[TS_MATRIX_EFFECT_BASE+1]);
    SDL_SetModState(KMOD_SHIFT);click(450,190,1);SDL_SetModState(KMOD_NONE);assert(w->selection_count==1);
    SDL_SetModState(KMOD_SHIFT);click(450,190,1);SDL_SetModState(KMOD_NONE);
    /* Right-click preserves the group and disables only its name field. */
    snprintf(fx_position(instance(id[0])->row,0)->name,48,"First");
    snprintf(fx_position(instance(id[1])->row,0)->name,48,"Second");
    pointer(SDL_MOUSEBUTTONDOWN,80,190,SDL_BUTTON_RIGHT,1);
    context_action(FX_CONTEXT_PROPERTIES);
    assert(fx_canvas.properties && fx_canvas.properties_count==2 && w->selection_count==2);
    fx_properties_insert("Must not rename");fx_canvas.properties_color=fx_swatch(3);
    if(getenv("TS_FX_PREVIEW")) {
        char path[1024];snprintf(path,sizeof(path),"%s/group-color.bmp",getenv("TS_FX_PREVIEW"));fx_properties_paint();
        SDL_Surface *image=SDL_CreateRGBSurfaceWithFormatFrom(fx_properties_window.pixels,FX_PROPERTIES_W,FX_PROPERTIES_H,32,FX_PROPERTIES_W*4,SDL_PIXELFORMAT_ARGB8888);
        assert(image && !SDL_SaveBMP(image,path));SDL_FreeSurface(image);
    }
    key(SDLK_RETURN,0);
    assert(fx_position(instance(id[0])->row,0)->color==fx_swatch(3));
    assert(fx_position(instance(id[1])->row,0)->color==fx_swatch(3));
    assert(!strcmp(fx_position(instance(id[0])->row,0)->name,"First"));
    assert(!strcmp(fx_position(instance(id[1])->row,0)->name,"Second"));
    key(SDLK_z,KMOD_CTRL);assert(!fx_position(instance(id[0])->row,0)->color && !fx_position(instance(id[1])->row,0)->color);
    /* Cable context menus use the same undoable/persistent color metadata. */
    pointer(SDL_MOUSEBUTTONDOWN,340,189,SDL_BUTTON_RIGHT,1);
    context_action(FX_CONTEXT_PROPERTIES);
    assert(fx_canvas.properties && fx_canvas.properties_wires.count==1 && !fx_canvas.properties_count);
    fx_canvas.properties_color=fx_swatch(10);key(SDLK_RETURN,0);
    assert(fx_wire_color(instance(id[0])->row,TS_MATRIX_EFFECT_BASE+1)==fx_swatch(10));view_codec();
    key(SDLK_z,KMOD_CTRL);assert(fx_wire_color(instance(id[0])->row,TS_MATRIX_EFFECT_BASE+1)==fx_source_color(instance(id[0])->row));
    key(SDLK_y,KMOD_CTRL);assert(fx_wire_color(instance(id[0])->row,TS_MATRIX_EFFECT_BASE+1)==fx_swatch(10));
    key(SDLK_z,KMOD_CTRL);fx_clear_wires();fx_select(instance(id[0]),0);fx_select(instance(id[1]),1);
    int undo=w->history_cursor;pointer(SDL_MOUSEMOTION,450,190,0,0);key(SDLK_g,0);assert(fx_modal());
    pointer(SDL_MOUSEMOTION,510,215,0,0);pointer(SDL_MOUSEBUTTONUP,510,215,SDL_BUTTON_LEFT,1);assert(fx_modal());
    key(SDLK_RETURN,0);assert(!w->drag && w->history_cursor==undo+1);
    fx_build(&pages,&bank);assert(instance(id[0])->x==100 && instance(id[1])->x==450 && instance(id[0])->y==75);
    assert(audio.sister.matrix_effects.current[0]==engine);
    key(SDLK_z,KMOD_CTRL);fx_build(&pages,&bank);assert(instance(id[0])->x==40 && instance(id[1])->x==390);
    undo=w->history_cursor;key(SDLK_g,0);pointer(SDL_MOUSEMOTION,560,240,0,0);key(SDLK_ESCAPE,0);
    fx_build(&pages,&bank);assert(instance(id[0])->x==40 && w->history_cursor==undo);
    pointer(SDL_MOUSEMOTION,300,200,0,0);key(SDLK_g,0);click(325,225,1);
    fx_build(&pages,&bank);assert(!w->drag && instance(id[0])->x==65 && instance(id[1])->x==415);
    key(SDLK_z,KMOD_CTRL);fx_build(&pages,&bank);
    pointer(SDL_MOUSEMOTION,300,200,0,0);key(SDLK_s,0);pointer(SDL_MOUSEMOTION,400,200,0,0);key(SDLK_RETURN,0);
    fx_build(&pages,&bank);FxCanvasNode *a=instance(id[0]),*b=instance(id[1]);
    assert(fabsf(a->scale-sqrtf(2))<.0001f && a->scale==b->scale);
    assert(fabsf(a->x+fx_node_w(a)*.5f-145)<.001f && fabsf(b->x+fx_node_w(b)*.5f-495)<.001f);
    assert(fx_font_scaled(2,a->scale).rows[7]>fx_font(2).rows[7]);view_codec();
    SDL_Surface *frame=rendered_frame();SDL_FreeSurface(frame);
    const char *preview=getenv("TS_FX_PREVIEW");if(preview){char path[1024];snprintf(path,sizeof(path),"%s/edit-controls-scaled.bmp",preview);screenshot(path);}
    key(SDLK_z,KMOD_CTRL);fx_build(&pages,&bank);assert(instance(id[0])->scale==1);
    /* Escape and focus loss restore even an in-flight view edit. */
    pointer(SDL_MOUSEMOTION,300,200,0,0);key(SDLK_s,0);pointer(SDL_MOUSEMOTION,1200,-1000,0,0);key(SDLK_ESCAPE,0);
    fx_build(&pages,&bank);assert(instance(id[0])->scale==1);
    key(SDLK_g,0);pointer(SDL_MOUSEMOTION,500,400,0,0);
    SDL_Event lost;SDL_zero(lost);lost.type=SDL_WINDOWEVENT;lost.window.windowID=w->id;lost.window.event=SDL_WINDOWEVENT_FOCUS_LOST;assert(event(&lost));
    fx_build(&pages,&bank);assert(!w->drag && !w->pending && instance(id[0])->x==40);
    static TsMatrixLayout legacy;ts_matrix_layout_default(&legacy);
    assert(ts_matrix_layout_read(&legacy,"FxCanvas.Node0","4,123,4,8")==1 && legacy.canvas[0].scale==0);
    assert(ts_matrix_layout_read(&legacy,"FxCanvas.Node1","4,124,4,8,nan")==-1);
    assert(ts_matrix_layout_read(&legacy,"FxCanvas.Node1","4,124,4,8,0.1")==-1);
    /* Rectangle crosses both cables while containing neither pair of endpoints. */
    for(int straight=0;straight<2;++straight) {
        l->canvas_straight=straight;
        SDL_SetModState(KMOD_CTRL);pointer(SDL_MOUSEBUTTONDOWN,320,180,SDL_BUTTON_LEFT,1);
        pointer(SDL_MOUSEMOTION,360,470,0,0);pointer(SDL_MOUSEBUTTONUP,360,470,SDL_BUTTON_LEFT,1);SDL_SetModState(KMOD_NONE);
        assert(!w->selection_count && fx_canvas.wires.count==2);
    }
    SDL_SetModState(KMOD_SHIFT);click(340,FX_TOP+93,1);SDL_SetModState(KMOD_NONE);assert(fx_canvas.wires.count==1);
    SDL_SetModState(KMOD_SHIFT);click(340,FX_TOP+93,1);SDL_SetModState(KMOD_NONE);assert(fx_canvas.wires.count==2);
    SDL_SetModState(KMOD_SHIFT);click(80,190,1);SDL_SetModState(KMOD_NONE);assert(w->selection_count==1 && fx_canvas.wires.count==2);
    /* Cancelling a replacement marquee restores the exact mixed selection. */
    SDL_SetModState(KMOD_CTRL);pointer(SDL_MOUSEBUTTONDOWN,800,150,SDL_BUTTON_LEFT,1);pointer(SDL_MOUSEMOTION,900,200,0,0);
    key(SDLK_ESCAPE,0);SDL_SetModState(KMOD_NONE);assert(w->selection_count==1 && fx_canvas.wires.count==2);
    fx_clear_selection();w->effect_open=0;
    float zoom=l->canvas_zoom,view_x=l->canvas_x,view_y=l->canvas_y;int navigation_history=w->history_cursor;
    edit_wheel(340,210,1,0);assert(l->canvas_zoom>zoom && w->history_cursor==navigation_history);
    assert(w->controls.row[TS_MATRIX_EFFECT_BASE].matrix_gain[TS_MATRIX_EFFECT_BASE+1]==1000);
    assert(w->controls.row[TS_MATRIX_EFFECT_BASE].matrix_gain[TS_MATRIX_EFFECT_SC_BASE+2]==500);
    /* Return this fixed-coordinate fixture to its view without using Undo. */
    l->canvas_zoom=zoom;l->canvas_x=view_x;l->canvas_y=view_y;
    /* Inspector wheel edits its parameter; cable gain and canvas zoom stay put. */
    static TsMatrixEffectControls before_effect;before_effect=w->controls.effect[0];w->effect_open=id[0];
    edit_wheel(1100,265,1,0);assert(l->canvas_zoom==zoom && memcmp(&before_effect,&w->controls.effect[0],sizeof(before_effect)));
    assert(w->controls.row[TS_MATRIX_EFFECT_BASE].matrix_gain[TS_MATRIX_EFFECT_BASE+1]==1000);
    key(SDLK_z,KMOD_CTRL);w->effect_open=0;
    edit_wheel(340,210,2,KMOD_SHIFT);
    int g1=w->controls.row[TS_MATRIX_EFFECT_BASE].matrix_gain[TS_MATRIX_EFFECT_BASE+1],g2=w->controls.row[TS_MATRIX_EFFECT_BASE].matrix_gain[TS_MATRIX_EFFECT_SC_BASE+2];
    assert(g1>1000 && abs(g1-2*g2)<=1 && l->canvas_zoom==zoom && audio.sister.matrix_effects.current[0]==engine);
    edit_wheel(340,210,100,KMOD_SHIFT);
    assert(w->controls.row[TS_MATRIX_EFFECT_BASE].matrix_gain[TS_MATRIX_EFFECT_BASE+1]==2000);
    assert(abs(w->controls.row[TS_MATRIX_EFFECT_BASE].matrix_gain[TS_MATRIX_EFFECT_SC_BASE+2]-1000)<=1);
    undo=w->history_cursor;key(SDLK_x,0);
    assert(w->controls.effect[0].id==id[0] && w->controls.effect[1].id==id[1]);
    assert(!w->controls.row[TS_MATRIX_EFFECT_BASE].matrix_gain[TS_MATRIX_EFFECT_BASE+1] && !w->controls.row[TS_MATRIX_EFFECT_BASE].matrix_gain[TS_MATRIX_EFFECT_SC_BASE+2]);
    assert(w->history_cursor==undo+1);key(SDLK_x,0);assert(w->history_cursor==undo+1);key(SDLK_z,KMOD_CTRL);
    /* Resized ports and Shift-drag continue to patch the real Matrix. */
    fx_build(&pages,&bank);TsFxCanvasPosition *p=fx_position(instance(id[0])->row,0);p->scale=1.25f;fx_build(&pages,&bank);a=instance(id[0]);
    pointer(SDL_MOUSEBUTTONDOWN,fx_x(a->x+fx_node_w(a)),fx_y(a->y+fx_node_h(a)*.5f),SDL_BUTTON_LEFT,1);
    pointer(SDL_MOUSEBUTTONUP,410,445,SDL_BUTTON_LEFT,1);assert(w->controls.row[TS_MATRIX_EFFECT_BASE].matrix_gain[TS_MATRIX_EFFECT_SC_BASE+2]==1000);
    p->scale=0;fx_build(&pages,&bank);
    SDL_SetModState(KMOD_SHIFT);pointer(SDL_MOUSEBUTTONDOWN,80,190,SDL_BUTTON_LEFT,1);pointer(SDL_MOUSEMOTION,450,190,0,0);pointer(SDL_MOUSEBUTTONUP,450,190,SDL_BUTTON_LEFT,1);SDL_SetModState(KMOD_NONE);
    assert(!w->controls.row[TS_MATRIX_EFFECT_BASE].matrix_gain[TS_MATRIX_EFFECT_BASE+1]);
    /* Copy complete settings and internal normal, sidechain and delayed edges. */
    w->controls.feedback=1;
    assert(ts_matrix_connect(&w->controls,TS_MATRIX_EFFECT_BASE,TS_MATRIX_EFFECT_BASE+1,700)==1);
    assert(ts_matrix_connect(&w->controls,TS_MATRIX_EFFECT_BASE+1,TS_MATRIX_EFFECT_BASE,300)==1);
    assert(w->controls.delayed[TS_MATRIX_EFFECT_BASE+1]&ts_matrix_feedback_bit(TS_MATRIX_EFFECT_BASE));
    assert(ts_matrix_connect(&w->controls,TS_MATRIX_MAIN,TS_MATRIX_EFFECT_BASE,1000)==1);
    assert(ts_matrix_connect(&w->controls,TS_MATRIX_EFFECT_BASE+2,TS_MATRIX_NODES,1000)==1);
    mx_commit_controls(0,&audio,&ui);edit_settle();fx_build(&pages,&bank);
    fx_clear_selection();fx_clear_wires();fx_select_wire(instance(id[0])->row,TS_MATRIX_EFFECT_BASE+1,0);
    fx_select_wire(instance(id[1])->row,TS_MATRIX_EFFECT_BASE,0);edit_wheel(340,210,100,KMOD_SHIFT);
    assert(w->controls.row[TS_MATRIX_EFFECT_BASE+1].matrix_gain[TS_MATRIX_EFFECT_BASE]==500);
    assert(abs(w->controls.row[TS_MATRIX_EFFECT_BASE].matrix_gain[TS_MATRIX_EFFECT_BASE+1]-1167)<=1);
    key(SDLK_z,KMOD_CTRL);
    /* Paint while patching with an existing multi-wire selection. */
    SDL_SetModState(KMOD_SHIFT);pointer(SDL_MOUSEBUTTONDOWN,80,190,SDL_BUTTON_LEFT,1);pointer(SDL_MOUSEMOTION,340,290,0,0);
    frame=rendered_frame();SDL_FreeSurface(frame);key(SDLK_ESCAPE,0);SDL_SetModState(KMOD_NONE);
    assert(fx_canvas.wires.count==2 && !w->drag);
    /* Old sends to an unused physical slot must not feed its pasted occupant. */
    w->controls.row[TS_MATRIX_MAIN].matrix_gain[TS_MATRIX_EFFECT_BASE+5]=250;
    pages.tracker.lanes[0].output_route=(TsSourceRoute){.matrix_enabled=1};
    pages.tracker.lanes[0].output_route.matrix_gain[TS_MATRIX_EFFECT_BASE+5]=300;
    w->controls.effect[0].a=.73f;w->controls.effect[1].enabled=0;w->controls.effect[2].compressor.external=1;
    w->controls.effect[3].meta.macro[0]=.23f;w->controls.effect[4].sunvox.value[0]=1234;
    mx_commit_controls(0,&audio,&ui);edit_settle();fx_build(&pages,&bank);fx_clear_selection();fx_clear_wires();
    for(int i=0;i<5;++i)fx_select(instance(id[i]),1);
    key(SDLK_c,KMOD_CTRL);assert(fx_clipboard.count==5);
    /* Disk and clipboard must rebind the same five-card feedback network. */
    FILE *patch=tmpfile();assert(patch);
    assert(fx_instrument_write(patch,&fx_clipboard,"FEEDBACK FIVE",0));rewind(patch);
    FxClipboard *restored=calloc(1,sizeof *restored);
    assert(restored && fx_instrument_read(patch,restored));fclose(patch);
    assert(restored->count==5 && !restored->controls.row[TS_MATRIX_MAIN].matrix_gain[TS_MATRIX_EFFECT_BASE]);
    assert(!restored->controls.row[TS_MATRIX_EFFECT_BASE+2].matrix_gain[TS_MATRIX_NODES]);
    assert(restored->controls.effect[4].sunvox.value[0]==1234);
    patch=tmpfile();assert(patch);fputs("TSFX1 1 0\nTRUNCATED\nMatrix.IOVersion=1\n",patch);rewind(patch);
    assert(!fx_instrument_read(patch,restored) && !restored->count);fclose(patch);
    fx_release_clip(restored);free(restored);
    fx_context_run(FX_CONTEXT_INSTRUMENTS,0,&audio,&ui,&pages,&bank);
    assert(fx_canvas.popup==FX_INSTRUMENT_MENU && fx_library.selected==5);
    key(SDLK_f,0);key(SDLK_x,0);key(SDLK_BACKSPACE,0);assert(!strcmp(fx_library.name,"F"));
    fx_library.starters=1;
    frame=rendered_frame();SDL_FreeSurface(frame);
    if(getenv("TS_FX_PREVIEW")){
        char path[1024];snprintf(path,sizeof path,"%s/instruments.bmp",getenv("TS_FX_PREVIEW"));screenshot(path);
    }
    key(SDLK_ESCAPE,0);assert(!fx_canvas.popup && fx_clipboard.count==5);
    {
        int before=w->history_cursor,total=ts_matrix_effect_count(&w->controls);
        key(SDLK_k,KMOD_CTRL);assert(fx_canvas.popup==FX_ECO_BROWSER);
        assert(eco_browser.count>=ts_sunvox_factory_count()+TS_STARTER_COUNT+TS_MATRIX_FX_TYPES-2);
        for(const char *s="afterimage";*s;s++)key(*s,0);
        assert(eco_selected() && eco_selected()->kind==ECO_STARTER);
        key(SDLK_TAB,0);assert(audio.eco_playing && w->history_cursor==before);
        TsStereoFrame *wet=eco_tracks[audio.eco_track];
        if(getenv("TS_FX_PREVIEW")){
            char path[1024];snprintf(path,sizeof path,"%s/browser.bmp",getenv("TS_FX_PREVIEW"));screenshot(path);
        }
        key(SDLK_TAB,KMOD_SHIFT);assert(audio.eco_playing);
        TsStereoFrame *dry=eco_tracks[audio.eco_track];
        assert(wet!=dry && memcmp(wet,dry,sizeof eco_tracks[0]));
        double energy=0;
        for(int j=0;j<ECO_FRAMES;j++){
            assert(fabsf(wet[j].l)<=.221f && fabsf(wet[j].r)<=.221f);
            energy+=fabsf(eco_monitor_frame(&audio).l);
        }
        assert(energy>1);
        key(SDLK_BACKSPACE,KMOD_CTRL);assert(!audio.eco_playing);
        for(const char *s="sunvox echo";*s;s++)key(*s,0);
        assert(eco_selected() && eco_selected()->kind==ECO_STARTER); /* also matches the chain description */
        click(ECO_X+30+122*ECO_SUN,ECO_Y+120,1);
        assert(eco_selected() && eco_selected()->kind==ECO_SUN);
        key(SDLK_TAB,0);assert(audio.eco_playing);
        key(SDLK_ESCAPE,0);
        assert(!audio.eco_playing && !eco_browser.item && w->history_cursor==before &&
               ts_matrix_effect_count(&w->controls)==total);
    }
    {
        int before=w->history_cursor,total=ts_matrix_effect_count(&w->controls);
        fx_popup_open(400,250);
        click(fx_canvas.popup_x+FX_POPUP_W+65,fx_canvas.popup_y+605,1);
        assert(fx_canvas.popup==FX_ECO_BROWSER && eco_browser.kind==ECO_ACT);
        int playable=eco_browser.hits;
        if(getenv("TS_FX_PREVIEW")){
            char path[1024];snprintf(path,sizeof path,"%s/acts.bmp",getenv("TS_FX_PREVIEW"));screenshot(path);
        }
        assert(playable==eco_browser.ready && playable>=150);
        int grouped=0;
        for(int i=1;i<ECO_FAMILIES;i++){
            key(SDLK_RIGHT,0);
            assert(eco_browser.family==i && eco_browser.hits && eco_family(eco_selected()->index)==i);
            grouped+=eco_browser.hits;
            if(i==ECO_SPECTRA && getenv("TS_FX_PREVIEW")){
                char path[1024];snprintf(path,sizeof path,"%s/spectral-list.bmp",getenv("TS_FX_PREVIEW"));screenshot(path);
            }
        }
        assert(grouped==playable);
        key(SDLK_RIGHT,0);assert(!eco_browser.family && eco_browser.hits==playable);
        click(ECO_X+501,ECO_Y+24,1);assert(eco_browser.family==ECO_SOURCES);
        click(ECO_X+365,ECO_Y+24,1);assert(!eco_browser.family);
        click(ECO_X+680,ECO_Y+24,1);
        assert(eco_browser.hits==TS_ACT_COUNT);
        while(eco_browser.selected<eco_browser.hits && !eco_pending(eco_selected()))eco_browser.selected++;
        assert(eco_pending(eco_selected()));
        key(SDLK_TAB,0);key(SDLK_RETURN,0);
        assert(!audio.eco_playing && fx_canvas.popup==FX_ECO_BROWSER && w->history_cursor==before);
        click(ECO_X+590,ECO_Y+24,1);
        assert(eco_browser.hits==playable);
        int heard=0;
        for(int i=0;i<playable;i++){
            eco_browser.selected=i;
            const EcoItem *item=eco_selected();
            assert(item && item->kind==ECO_ACT && !eco_pending(item));
            if(!eco_hear(0,&audio,&bank,0)){
                fprintf(stderr,"Preview failed %s %s\n",eco_name(item),eco_browser.notice);
            }else heard++;
            eco_stop(0,&audio);
        }
        assert(heard==playable && w->history_cursor==before && ts_matrix_effect_count(&w->controls)==total);
        key(SDLK_ESCAPE,0);
        for(int n=0;n<6;n++){
            const char *name=n==5?"tsssf":n==4?"notepad":n==3?"sonogram":n==2?"fmrm":n?"flop":"kafka";
            key(SDLK_k,KMOD_CTRL);
            click(ECO_X+30+107*ECO_ACT,ECO_Y+120,1);
            for(const char *s=name;*s;s++)key(*s,0);
            TsSample prior=bank.current;int selection=bank.has_selection;
            static float input[16000];
            if(n==1){
                for(int i=0;i<16000;i++)input[i]=.35f*sinf(i*.4f)*cosf(i*.001f);
                bank.current=(TsSample){.sample_rate=8000,.data=input,.channels=1,.frames=16000};
                bank.has_selection=0;
                click(ECO_X+624,ECO_Y+396,1);assert(eco_browser.tile);
            }
            const char *want[]={"kafka2","flop","fmrm","sonogram@","notepad@","TSSSF"};
            assert(eco_browser.hits>=1 && !strcmp(eco_name(eco_selected()),want[n]));
            if(n<3)assert(eco_browser.hits==1);
            key(SDLK_TAB,0);assert(audio.eco_playing);
            if(getenv("TS_FX_PREVIEW")){
                char path[1024];snprintf(path,sizeof path,"%s/%s.bmp",getenv("TS_FX_PREVIEW"),name);screenshot(path);
            }
            key(SDLK_RETURN,0);edit_settle();
            assert(!fx_canvas.popup && !audio.eco_playing && w->history_cursor==before+1);
            const TsMatrixEffectControls *card=ts_matrix_effect_at(&w->controls,mx_effect_slot());
            assert(card && card->act && !strcmp(ts_matrix_effect_title(card),want[n]));
            fx_inspector_build();
            click(fx_inspector_x()+50,FX_INSPECT_ACTION+10,1);
            assert(fx_act_visible() && fx_act_card());
            if(n==1)assert(ts_matrix_voice_command(&audio.sister.matrix_effects,mx_effect_slot(),card->id,TS_VOICE_STATUS,NULL)==2);
            bank.current=prior;bank.has_selection=selection;
            if(getenv("TS_FX_PREVIEW")){
                int slot=mx_effect_slot();
                if(n!=1)for(unsigned i=0;i<48000;i++){
                    TsStereoFrame x=eco_tracks[audio.eco_track][i%ECO_FRAMES];
                    ts_matrix_effects_process(&audio.sister.matrix_effects,slot,x,x,1);
                }
                if(n!=4)assert(ts_matrix_act_view(&audio.sister.matrix_effects,slot,card->id,&mx_act_view));
                mx_voice_id=card->id;mx_voice_flags=n==1?2:0;
                char path[1024];snprintf(path,sizeof path,"%s/%s-panel.bmp",getenv("TS_FX_PREVIEW"),name);screenshot(path);
            }
            if(n==5){
                click(ACT_X+40,ACT_Y+120,1);
                assert(fx_act_card()->b==0);
            }else if(n==4){
                fx_note_append("Two voices on bus 3");
                click(ACT_X+655,ACT_Y+22,1);edit_settle();
                assert(!fx_act_visible());
                card=ts_matrix_effect_at(&w->controls,mx_effect_slot());
                assert(!strcmp(card->note,"Two voices on bus 3"));
                fx_utility_open(card);
            }else if(n==3){
                assert(fx_act_card()->act==113);
            }else if(n==2){
                assert(strstr(fx_inspector.control[0].label,"CARRIER"));
                click(ACT_X+540,ACT_Y+25,1);
                click(ACT_X+200,ACT_Y+362,1);
                assert(fx_act_card()->knob[0]>50);
            }else if(n){
                click(ACT_X+64,ACT_Y+380,1);
                assert(fx_act_card()->knob[F_ONCE]==1);
                click(ACT_X+607,ACT_Y+24,1);
            }else{
                click(ACT_X+460,ACT_Y+25,1);assert(mx_voice_flags==1);
                click(ACT_X+586,ACT_Y+25,1);
                click(ACT_X+64,ACT_Y+249,1);
                assert(fx_act_card()->knob[K_VOL1]<20);
            }
            key(SDLK_ESCAPE,0);assert(!fx_canvas.popup);
            while(w->history_cursor>before){int prior=w->history_cursor;key(SDLK_z,KMOD_CTRL);edit_settle();assert(w->history_cursor<prior);}
            assert(ts_matrix_effect_count(&w->controls)==total);
        }
    }
    for(int index=0;index<TS_STARTER_COUNT;index++){
        fx_library_open();fx_library.starters=1;undo=w->history_cursor;
        if(index==3){
            key(SDLK_ESCAPE,0);key(SDLK_k,KMOD_CTRL);
            for(const char *s="afterimage";*s;s++)key(*s,0);
            key(SDLK_RETURN,0);
        }else click(FX_LIBRARY_X+740,FX_LIBRARY_Y+126+index*76,1);
        assert(!fx_canvas.popup && w->selection_count==4 && w->history_cursor==undo+1);
        TsModControls *m=&w->controls.effect[8].modulation;
        assert(m->map_count==4 && ts_mod_target(&w->controls,m->map)==5);
        if(index==0){
            uint32_t prior=w->effect_open;w->effect_open=w->controls.effect[5].id;
            int n=fx_inspector_build();
            assert(n==12 && fx_inspector.control[6].kind==FX_CONTROL_TUNING);
            fx_inspector_set(fx_inspector.control+6,1,0,0,0,&audio,&ui);
            assert(fx_inspector_build()==44);
            fx_inspector_set(fx_inspector.control+7,1,0,0,0,&audio,&ui);
            TsSpectralRecipe fit=sp_tuning_recipe();
            for(int j=0;j<8;j++)assert(fit.mask&(1u<<((fit.root+24+w->controls.effect[5].tuning.pitch[j])%12)));
            fx_inspector_set(fx_inspector.control+14,.25f,0,0,0,&audio,&ui);
            assert(w->controls.effect[5].tuning.pan[0]==-50);
            fx_inspector_set(fx_inspector.control+12,0,0,0,0,&audio,&ui);
            assert(w->controls.effect[5].tuning.pitch[0]==-24);
            w->effect_open=prior;
            float data[32]={0};TsSample view;TsInstrument *cut=calloc(1,sizeof *cut);assert(cut);
            cut->current=(TsSample){.frames=16,.channels=2,.sample_rate=48000,.data=data};
            cut->has_selection=1;cut->selection_first=6;cut->selection_last=11;
            assert(fx_tile_selection(cut,&view) && view.frames==5 && view.data==data+12);
            cut->selection_last=17;assert(!fx_tile_selection(cut,&view));free(cut);
        }
        if(index==2){
            uint32_t prior=w->effect_open;w->effect_open=w->controls.effect[6].id;
            assert(fx_inspector_build()==6);
            click(fx_inspector_x()+fx_inspector_width()/2,FX_INSPECT_ACTION+10,1);
            assert(mx_voice_flags==1);
            click(fx_inspector_x()+fx_inspector_width()/2,FX_INSPECT_ACTION+10,1);
            assert(!mx_voice_flags);
            w->effect_open=w->controls.effect[7].id;
            assert(fx_inspector_build()==10);
            fx_inspector_set(fx_inspector.control+8,1,0,0,0,&audio,&ui);
            assert(w->controls.effect[7].line_time[2]==124);w->effect_open=prior;
        }
        if(index==3){
            edit_settle();fx_build(&pages,&bank);
            uint32_t first=w->controls.effect[5].id;
            float original=instance(first)->x;
            int h=w->history_cursor;
            key(SDLK_i,KMOD_CTRL);edit_settle();fx_build(&pages,&bank);
            TsFxCanvasGroup *eco=fx_group(fx_canvas.group_selected);
            assert(eco && eco->folded && w->history_cursor==h+1);
            uint32_t saved=eco->id;
            assert(instance(first)->folded==saved);
            assert(fx_internal_port(instance(first),ts_fx_port(6)));
            assert(!fx_internal_port(instance(first),TS_MATRIX_MAIN));
            assert(fx_position(instance(first)->row,0)->x==original);
            assert(ts_mod_target(&w->controls,m->map)==5);
            int panel_history=w->history_cursor;
            fx_context_run(FX_CONTEXT_SURFACE,0,&audio,&ui,&pages,&bank);
            assert(fx_canvas.popup==FX_ECO_SURFACE && eco_surface.edit);
            click(PANEL_X+900,PANEL_Y+482,1);
            assert(eco->panel[0].kind==TS_PANEL_XY && eco->panel[1].kind==TS_PANEL_KNOB);
            assert(eco->panel[6].kind==TS_PANEL_METER && eco->panel[7].kind==TS_PANEL_WAVE);
            assert(w->history_cursor==panel_history+1);
            SDL_Rect xy=eco_cell(0),knob=eco_cell(1),sw=eco_cell(3);
            click(knob.x+50,knob.y+64,1);
            unsigned old_field=eco->panel[1].x;
            click(PANEL_X+650,PANEL_Y+529,1);
            assert(eco->panel[1].x!=old_field);
            key(SDLK_TAB,0);assert(!eco_surface.edit);
            int before=w->history_cursor;
            click(xy.x+180,xy.y+122,1);
            assert(w->history_cursor==before+1);
            const TsMatrixEffectControls *bound=eco_bound(eco->panel);
            TsModMap xmap,ymap;
            assert(bound && eco_axis(bound,eco->panel[0].x,&xmap) && eco_axis(bound,eco->panel[0].y,&ymap));
            assert(fabsf(ts_mod_parameter_normalized(bound,&xmap)-.8f)<.04f);
            assert(fabsf(ts_mod_parameter_normalized(bound,&ymap)-.227f)<.04f);
            before=w->history_cursor;
            pointer(SDL_MOUSEBUTTONDOWN,knob.x+95,knob.y+100,SDL_BUTTON_LEFT,1);
            pointer(SDL_MOUSEMOTION,knob.x+95,knob.y+80,SDL_BUTTON_LEFT,1);
            pointer(SDL_MOUSEMOTION,knob.x+95,knob.y+40,SDL_BUTTON_LEFT,1);
            pointer(SDL_MOUSEBUTTONUP,knob.x+95,knob.y+40,SDL_BUTTON_LEFT,1);
            assert(!w->drag && w->history_cursor==before+1);
            int enabled=eco_bound(eco->panel+3)->enabled;
            click(sw.x+90,sw.y+82,1);assert(eco_bound(eco->panel+3)->enabled!=enabled);
            eco_surface_capture(0,&audio);
            int monitor=ts_fx_find(&w->controls,eco->panel[7].target);
            assert(monitor>=0 && monitor<TS_MATRIX_EFFECT_CAPACITY);
            for(int n=0;n<2304;n++){
                float v=.3f*sinf(.024f*n);
                ts_matrix_effects_process(&audio.sister.matrix_effects,monitor,(TsStereoFrame){v,-v},(TsStereoFrame){v,v},1);
            }
            eco_surface_capture(0,&audio);
            assert(eco_surface.serial[7]>0);
            if(getenv("TS_FX_PREVIEW")){
                char path[1024];snprintf(path,sizeof path,"%s/surface.bmp",getenv("TS_FX_PREVIEW"));screenshot(path);
                key(SDLK_TAB,0);snprintf(path,sizeof path,"%s/design.bmp",getenv("TS_FX_PREVIEW"));screenshot(path);
            }
            key(SDLK_ESCAPE,0);assert(!fx_canvas.popup);
            FILE *file=tmpfile();assert(file && ts_matrix_layout_write(file,w->layout));rewind(file);
            TsMatrixLayout *copy=calloc(1,sizeof *copy);assert(copy);ts_matrix_layout_default(copy);
            char line[4096];
            while(fgets(line,sizeof line,file)){
                char *value=strchr(line,'=');assert(value);*value++=0;value[strcspn(value,"\r\n")]=0;
                assert(ts_matrix_layout_read(copy,line,value)>=0);
            }
            fclose(file);assert(ts_matrix_layout_group(copy,saved)->folded);
            assert(!memcmp(eco->panel,ts_matrix_layout_group(copy,saved)->panel,sizeof eco->panel));
            assert(ts_matrix_layout_read(copy,"FxCanvas.Panel0.8","1,2,3,4,5,0")==-1);
            assert(ts_matrix_layout_read(copy,"FxCanvas.Panel0.0","1,2,3,4,5,0")==-1);
            assert(ts_matrix_layout_read(copy,"FxCanvas.Fold0","2")==-1);free(copy);
            fx_canvas.group_selected=saved;
            fx_context_run(FX_CONTEXT_INSTRUMENTS,0,&audio,&ui,&pages,&bank);
            FxClipboard *panel_clip=calloc(1,sizeof *panel_clip);assert(panel_clip);
            fx_collect_cards(panel_clip);assert(panel_clip->instrument.id==saved);
            file=tmpfile();assert(file && fx_instrument_write(file,panel_clip,"STAGE",0));rewind(file);
            fx_release_clip(panel_clip);assert(fx_instrument_read(file,panel_clip));fclose(file);
            assert(panel_clip->instrument.id && panel_clip->instrument.panel[0].kind==TS_PANEL_XY);
            for(int j=0;j<TS_PANEL_SLOTS;j++)assert(ts_fx_find(&panel_clip->controls,panel_clip->instrument.panel[j].target)>=0);
            fx_release_clip(panel_clip);free(panel_clip);key(SDLK_ESCAPE,0);
            while(w->history_cursor>panel_history){int old=w->history_cursor;key(SDLK_z,KMOD_CTRL);edit_settle();assert(w->history_cursor<old);}
            eco=fx_group(saved);assert(eco && !eco->panel[0].kind);
            fx_canvas.group_selected=saved;
            fx_fit_selection(1);frame=rendered_frame();SDL_FreeSurface(frame);
            if(getenv("TS_FX_PREVIEW")){
                char path[1024];snprintf(path,sizeof path,"%s/fold.bmp",getenv("TS_FX_PREVIEW"));screenshot(path);
            }
            SDL_Rect card=fx_group_rect(eco);
            click(card.x+16,card.y+12,2);edit_settle();fx_build(&pages,&bank);
            assert(!instance(first)->folded && instance(first)->x==original);
            key(SDLK_z,KMOD_CTRL);edit_settle();assert(fx_group(saved)->folded);
            key(SDLK_z,KMOD_CTRL);edit_settle();assert(!fx_group(saved));
            assert(m->surface.stored==15 && !strcmp(m->surface.title[3],"HALO"));
            for(int j=0;j<4;j++)assert(m->map[j].field==TS_MOD_PAIR+j && m->lane[j].band==j+1);
        }
        if(index==1)assert(m->map[2].patch && ts_mod_target(&w->controls,m->map+2)==7);
        assert(w->controls.row[TS_MATRIX_EFFECT_BASE+5].matrix_gain[TS_MATRIX_EFFECT_BASE+6]==1000);
        assert(!w->controls.row[TS_MATRIX_EFFECT_BASE+7].matrix_gain[TS_MATRIX_MAIN]);
        if(index==1){
            /* Use a new, private test directory. Never write to the user's library. */
            char dir[100],path[180],err[128];
            snprintf(dir,sizeof dir,"canvas-test-%llu",(unsigned long long)SDL_GetPerformanceCounter());
            assert(!archive_mkdir(dir));fx_library_open();
            snprintf(fx_library.root,sizeof fx_library.root,"%s/",dir);
            strcpy(fx_library.name,"ECHO RETURN");
            TsInstrument *source=calloc(1,sizeof *source);assert(source);
            float samples[6400]={0};samples[800]=.25f;
            source->current=(TsSample){.frames=6400,.sample_rate=16000,.channels=1,.data=samples};
            source->has_selection=1;source->selection_first=800;source->selection_last=1600;
            assert(fx_library_save(source,1));free(source);
            assert(fx_library.total==1 && fx_library.row[0].tile && fx_library.row[0].cards==4);
            assert(!strcmp(fx_library.row[0].name,"ECHO RETURN"));
            eco_index();strcpy(eco_browser.query,"saved return");eco_filter();
            assert(eco_browser.hits==1 && eco_selected()->patch.id==1);
            assert(eco_hear(0,&audio,&bank,0));eco_stop(0,&audio);
            eco_browser_dispose();fx_canvas.popup=FX_INSTRUMENT_MENU;
            snprintf(path,sizeof path,"%s/C00001/Reference.wav",dir);
            TsSample ref={0};
            assert(ts_sample_load_wav(&ref,path,err,sizeof err) && ref.frames==800 && fabs(ref.data[0]-.25)<1e-5);
            ts_sample_free(&ref);assert(!remove(path));
            if(getenv("TS_FX_PREVIEW")){
                snprintf(path,sizeof path,"%s/recall.bmp",getenv("TS_FX_PREVIEW"));screenshot(path);
            }
            edit_settle();click(FX_LIBRARY_X+650,FX_LIBRARY_Y+118,1);
            assert(!fx_canvas.popup && w->selection_count==4 && w->history_cursor==undo+2);
            m=&w->controls.effect[12].modulation;
            assert(m->map_count==4 && ts_mod_target(&w->controls,m->map+2)==11);
            assert(m->map[2].patch==w->controls.effect[11].sunvox.patch);
            edit_settle();key(SDLK_z,KMOD_CTRL);edit_settle();
            snprintf(path,sizeof path,"%s/C00001/Patch.tsfx",dir);assert(!remove(path));
            snprintf(path,sizeof path,"%s/C00001",dir);assert(!archive_rmdir(path));assert(!archive_rmdir(dir));
        }
        edit_settle();key(SDLK_z,KMOD_CTRL);edit_settle();
        assert(w->history_cursor==undo && !w->controls.effect[5].id && fx_clipboard.count==5);
    }
    undo=w->history_cursor;key(SDLK_v,KMOD_CTRL);
    uint32_t clone[5];for(int i=0;i<5;++i)clone[i]=w->controls.effect[5+i].id;
    assert(clone[0] && w->selection_count==5 && w->history_cursor==undo+1);
    assert(!pages.tracker.lanes[0].output_route.matrix_gain[TS_MATRIX_EFFECT_BASE+5]);
    for(int i=0;i<5;++i) {
        TsMatrixEffectControls check=w->controls.effect[5+i];assert(check.id!=id[i]);check.id=id[i];
        assert(!memcmp(&check,&w->controls.effect[i],sizeof(check)));
        assert(audio.sister.matrix_effects.current[i]!=audio.sister.matrix_effects.current[5+i]);
        for(int d=0;d<TS_MATRIX_DESTINATIONS;++d)if(w->controls.row[TS_MATRIX_EFFECT_BASE+5+i].matrix_gain[d])
            assert((d>=TS_MATRIX_EFFECT_BASE+5 && d<TS_MATRIX_EFFECT_BASE+10) || (d>=TS_MATRIX_EFFECT_SC_BASE+5 && d<TS_MATRIX_EFFECT_SC_BASE+10));
        assert(!w->controls.row[TS_MATRIX_MAIN].matrix_gain[TS_MATRIX_EFFECT_BASE+5+i]);
    }
    assert(audio.sister.matrix_effects.current[0]==engine);
    assert(w->controls.row[TS_MATRIX_EFFECT_BASE+5].matrix_gain[TS_MATRIX_EFFECT_BASE+6]==700);
    assert(w->controls.row[TS_MATRIX_EFFECT_BASE+5].matrix_gain[TS_MATRIX_EFFECT_SC_BASE+7]==1000);
    assert(w->controls.delayed[TS_MATRIX_EFFECT_BASE+6]&ts_matrix_feedback_bit(TS_MATRIX_EFFECT_BASE+5));
    view_codec();edit_settle();key(SDLK_z,KMOD_CTRL);assert(edit_slot(clone[0])<0);edit_settle();key(SDLK_y,KMOD_CTRL);assert(edit_slot(clone[0])>=0);edit_settle();
    /* Mixed deletion is one edit; a wire alone never implies its endpoint. */
    fx_build(&pages,&bank);fx_clear_selection();fx_select(instance(clone[0]),0);fx_clear_wires();fx_select_wire(instance(id[0])->row,TS_MATRIX_EFFECT_BASE+1,0);
    undo=w->history_cursor;key(SDLK_DELETE,0);assert(fx_canvas.confirm_delete);key(SDLK_n,0);assert(edit_slot(clone[0])<0 && edit_slot(id[0])>=0 && edit_slot(id[1])>=0);
    assert(!w->controls.row[TS_MATRIX_EFFECT_BASE].matrix_gain[TS_MATRIX_EFFECT_BASE+1] && w->history_cursor==undo+1);
    edit_settle();key(SDLK_z,KMOD_CTRL);assert(edit_slot(clone[0])>=0 && w->controls.row[TS_MATRIX_EFFECT_BASE].matrix_gain[TS_MATRIX_EFFECT_BASE+1]==700);edit_settle();
    /* A complete branch with its delayed feedback can cross the original slot boundary. */
    /* This clipboard contains delayed feedback on the packed graph. */
    while(ts_matrix_port_add(&w->controls,TS_SISTER_FX_DISTORTION)>=0){}
    mx_commit_controls(0,&audio,&ui);edit_settle();static TsMatrixControls full;full=w->controls;undo=w->history_cursor;
    key(SDLK_v,KMOD_CTRL);assert(ts_rack_count(&w->controls)==5 && w->history_cursor==undo+1);
    assert(ts_fx_gain(&w->controls,ts_fx_port(16),ts_fx_port(17))==700);
    assert(ts_fx_delayed(&w->controls,ts_fx_port(17),ts_fx_port(16)));
    assert(ts_fx_gain(&w->controls,ts_fx_port(16),ts_fx_key(ts_fx_port(18)))==1000);
    edit_settle();key(SDLK_z,KMOD_CTRL);assert(!w->controls.rack && w->history_cursor==undo);edit_settle();
    /* A replaced physical destination must not inherit an old wire selection. */
    fx_build(&pages,&bank);fx_clear_selection();fx_clear_wires();fx_select_wire(instance(id[0])->row,TS_MATRIX_EFFECT_BASE+1,0);
    ts_matrix_effect_remove(&w->controls,1);assert(ts_matrix_effect_add(&w->controls,TS_SISTER_FX_DELAY)==1);
    assert(ts_matrix_connect(&w->controls,TS_MATRIX_EFFECT_BASE,TS_MATRIX_EFFECT_BASE+1,600)==1);
    mx_commit_controls(0,&audio,&ui);mx_rows(&pages,&bank);fx_build(&pages,&bank);key(SDLK_x,0);
    assert(w->controls.row[TS_MATRIX_EFFECT_BASE].matrix_gain[TS_MATRIX_EFFECT_BASE+1]==600 && !fx_canvas.wires.count);
    edit_settle();assert(mx_apply(saved,0,&audio,&ui,&pages,&bank));free(saved);edit_settle();matrix_history_clear();
    fx_view(1,&pages,&bank);fx_canvas.fit=0;fx_build(&pages,&bank);
    puts("Seven FX editing controls passed: modal transforms, cable selection/gain, atomic branch copy/delete and recall.");
}
