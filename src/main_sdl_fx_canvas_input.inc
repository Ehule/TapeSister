static int fx_source_toggle(SDL_AudioDeviceID device,TsUiState *ui,int solo,int related)
{
    MatrixWindow *w=&matrix_window;int count=0,all=1;
    if(device)SDL_LockAudioDevice(device);
    for(int pass=0;pass<2;++pass)for(int c=0;c<mx_scene_count();++c) {
        TsMosaic *m=mx_scene_at(c);if(!m)continue;int checkpoint=0;
        for(int i=0;i<TS_MOSAIC_EVENTS;++i){TsMosaicEvent *e=&m->events[i];if(!e->id || (solo && e->source->video_path[0]))continue;
            int chosen=0;for(int j=0;j<w->selection_count;++j){MatrixRow r=w->selection[j];
                TsMosaicEvent *selected=r.kind==3?mx_card(r):NULL;
                if(selected && mx_card_scene(r)==m && (selected==e || (related && selected->source==e->source)))chosen=1;}
            if(!chosen)continue;
            if(!pass){++count;all&=solo?e->solo:e->muted;}
            else {if(!checkpoint++){ts_mosaic_checkpoint(m);}if(solo)e->solo=!all;else e->muted=!all;++m->revision;}
        }
    }
    if(device)SDL_UnlockAudioDevice(device);
    if(count){ui->project_modified=1;w->dirty=1;snprintf(w->status,sizeof(w->status),"%d SOURCE CARDS: %s %s",count,solo?"SOLO":"MUTE",all?"OFF":"ON");}
    return count;
}
/* Canvas gestures use their own drag range; parameter editors already use 10..40. */
static int fx_canvas_key(SDL_Keycode key)
{return key==SDLK_t || key==SDLK_F2 || key==SDLK_ESCAPE || key==SDLK_BACKQUOTE || key==SDLK_DELETE || key==SDLK_BACKSPACE || key==SDLK_HOME || key==SDLK_z || key==SDLK_m || key==SDLK_g || key==SDLK_s || key==SDLK_x;}
static int fx_arrange_or_consolidate_key(SDL_Keycode key,int mod)
{return (mod&KMOD_CTRL) && !(mod&KMOD_GUI) && (((key==SDLK_r || key==SDLK_i) && !(mod&KMOD_ALT)) ||
    (key==SDLK_p && (mod&KMOD_SHIFT) && !(mod&KMOD_ALT)));}
static void fx_bypass_selection(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui)
{
    MatrixWindow *w=&matrix_window;int any=0,count=0;
    for(int i=0;i<ts_fx_limit(&w->controls);++i) {
        const TsMatrixEffectControls *c=ts_matrix_effect_at(&w->controls,i);MatrixRow row={.kind=4,.tile=c->id};
        if(c->id && fx_chosen(row)){any|=c->enabled;++count;}
    }
    if(!count){snprintf(w->status,sizeof(w->status),"SELECT AN ADDED EFFECT TO BYPASS. FIXED PROCESSORS USE THEIR OWN POWER CONTROLS.");return;}
    for(int i=0;i<ts_fx_limit(&w->controls);++i){const TsMatrixEffectControls *c=ts_matrix_effect_at(&w->controls,i);
        MatrixRow row={.kind=4,.tile=c->id};if(c->id && fx_chosen(row)){TsMatrixEffectControls v=*c;v.enabled=!any;if(!ts_fx_set(&w->controls,i,&v)){w->controls=audio->sister.matrix.controls;return;}}}
    mx_commit_controls(device,audio,ui);
    snprintf(w->status,sizeof(w->status),"%d EFFECT%s %s / M: TOGGLE / CTRL+Z: UNDO",count,count==1?"":"S",any?"BYPASSED":"ACTIVE");
}
static int fx_flow_key(SDL_Keysym key)
{
    return !fx_canvas.meta && (key.sym==SDLK_f || key.scancode==SDL_SCANCODE_F) &&
        !(key.mod&(KMOD_CTRL|KMOD_SHIFT|KMOD_ALT|KMOD_GUI));
}
static void fx_toggle_flow(MatrixWindow *w)
{
    w->layout->canvas_flow=!w->layout->canvas_flow;w->dirty=1;
}
static int fx_event(SDL_Event *e,SDL_Window *main,SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank,int x,int y,int wheel)
{
    MatrixWindow *w=&matrix_window;TsMatrixLayout *l=w->layout;
    if(fx_canvas.orbit && fx_orbit_event(e,x,y,wheel,device,audio,ui))return 1;
    if(fx_canvas.negative && fx_negative_event(e,x,y,wheel,device,audio,ui))return 1;
    if(fx_canvas.attraction && fx_attraction_event(e,x,y,wheel,device,audio,ui))return 1;
    if(fx_act_visible())return fx_act_event(e,x,y,wheel,device,audio,ui,pages,bank);
    if(fx_canvas.popup==FX_ECO_SURFACE)return eco_surface_event(e,x,y,wheel,device,audio,ui);
    if(fx_canvas.popup==FX_INSTRUMENT_MENU)return fx_library_event(e,x,y,wheel,device,audio,ui,pages,bank);
    if(fx_canvas.popup==FX_ARRANGE_MENU){fx_arrange_event(e,x,y,wheel,pages,bank);return 1;}
    if(fx_group_drag(e,x,y))return 1;
    if(fx_canvas.label_editing)return fx_label_edit_event(e);
    if(fx_canvas.properties)return 1;
    if(fx_canvas.confirm_delete) {
        int choice=-1;
        if(e->type==SDL_KEYDOWN) {
            if(e->key.keysym.sym==SDLK_ESCAPE)choice=2;
            else if(e->key.keysym.sym==SDLK_y)choice=1;
            else if(e->key.keysym.sym==SDLK_n)choice=0;
        }
        if(e->type==SDL_MOUSEBUTTONDOWN && e->button.button==SDL_BUTTON_LEFT && y>=448 && y<476) {
            if(x>=324 && x<514)choice=1;else if(x>=532 && x<722)choice=0;else if(x>=740 && x<930)choice=2;
        }
        if(choice==2 || (choice>=0 && fx_delete_effects(choice,device,audio,ui,pages,bank)))fx_canvas.confirm_delete=0;
        return 1;
    }
    if(fx_label_drag_event(e,x,y))return 1;
    if(!fx_label_visible(fx_canvas.label_selected))fx_canvas.label_selected=-1;
    if(e->type==SDL_KEYUP){if(mosaic_transport_shortcut(e) || fx_flow_key(e->key.keysym) || fx_canvas_key(e->key.keysym.sym) || fx_arrange_or_consolidate_key(e->key.keysym.sym,e->key.keysym.mod) || ((e->key.keysym.mod&KMOD_CTRL) && (e->key.keysym.sym==SDLK_a || e->key.keysym.sym==SDLK_n || e->key.keysym.sym==SDLK_c || e->key.keysym.sym==SDLK_v)))return 1;
        e->key.windowID=SDL_GetWindowID(main);return 0;}
    if(fx_canvas.movement_popup) {
        if(e->type==SDL_KEYDOWN && e->key.keysym.sym==SDLK_ESCAPE)fx_canvas.movement_popup=0;
        if(e->type==SDL_MOUSEBUTTONDOWN) {
            if(e->button.button==SDL_BUTTON_LEFT && x>=20 && x<520 && y>=90) {
                int row=(y-90)/32;
                if(row<(w->gallery?w->gallery->count:0)+2) {
                    fx_focus_movement(row>=2?w->gallery->canvas[row-2].id:0,row==1,pages,bank);
                }
            }
            fx_canvas.movement_popup=0;
        }
        return 1;
    }
    if(fx_canvas.confirm_clear) {
        if(e->type==SDL_KEYDOWN && (e->key.keysym.sym==SDLK_ESCAPE || e->key.keysym.sym==SDLK_RETURN))fx_canvas.confirm_clear=0;
        if(e->type==SDL_MOUSEBUTTONDOWN && e->button.button==SDL_BUTTON_LEFT) {
            if(y>=445 && y<473 && x>=710 && x<918) {
                mx_reset_routes(device,audio,ui,pages,bank,0);fx_clear_selection();fx_clear_wires();fx_canvas.confirm_clear=0;
            } else if(y>=445 && y<473 && x>=362 && x<542)fx_canvas.confirm_clear=0;
        }
        return 1;
    }
    if(!fx_canvas.meta && !fx_canvas.popup && !w->drag && e->type==SDL_MOUSEBUTTONDOWN &&
       e->button.button==SDL_BUTTON_RIGHT && fx_toolbar_hit(FX_TOOL_SNAP,x,y)) {
        l->canvas_snap_ports=!l->canvas_snap_ports;l->canvas_snap=1;
        snprintf(w->status,sizeof(w->status),"SNAP %s / RIGHT-CLICK SNAP TO SWITCH ALIGNMENT",l->canvas_snap_ports?"AUDIO PORT MIDLINE":"TOP EDGE");return 1;
    }
    if(e->type==SDL_MOUSEBUTTONDOWN && e->button.button==SDL_BUTTON_LEFT && !fx_modal()) {
        if(fx_toolbar_hit(FX_TOOL_NAVIGATOR,x,y)){movement_navigator_open(ui,pages);return 1;}
        if(fx_toolbar_hit(FX_TOOL_PROJECT,x,y)) {
            begin_project_menu(ui);
            if(ui->project_overwrite_confirm_open || ui->browser.mode!=TS_BROWSER_CLOSED)ui->project_save_window_id=w->id;
            return 1;
        }
        if(fx_toolbar_hit(FX_TOOL_LAYOUT,x,y)){begin_mosaic_layout(ui);return 1;}
        if(!fx_canvas.meta && fx_toolbar_hit(FX_TOOL_FLOW,x,y)) {
            fx_toggle_flow(w);return 1;
        }
    }
    if(fx_canvas.popup)return fx_popup_event(e,x,y,wheel,device,audio,ui,pages,bank);
    if(fx_modal()) {
        if(e->type==SDL_KEYDOWN && e->key.keysym.sym==SDLK_ESCAPE){fx_cancel_gesture();snprintf(w->status,sizeof(w->status),"CANVAS EDIT CANCELLED.");}
        else if((e->type==SDL_KEYDOWN && (e->key.keysym.sym==SDLK_RETURN || e->key.keysym.sym==SDLK_KP_ENTER)) ||
                (e->type==SDL_MOUSEBUTTONDOWN && e->button.button==SDL_BUTTON_LEFT)) {
            if(e->type==SDL_MOUSEBUTTONDOWN)fx_transform_motion(x,y);
            else if(w->drag==FX_DRAG_GRAB)fx_transform_motion(fx_canvas.mouse_x,fx_canvas.mouse_y);
            w->drag=0;SDL_CaptureMouse(SDL_FALSE);snprintf(w->status,sizeof(w->status),"CANVAS EDIT PLACED / CTRL+Z: UNDO.");
        } else if(e->type==SDL_MOUSEBUTTONDOWN && e->button.button==SDL_BUTTON_RIGHT)fx_cancel_gesture();
        else if(e->type==SDL_MOUSEMOTION){fx_transform_motion(x,y);fx_canvas.mouse_x=x;fx_canvas.mouse_y=y;}
        return 1;
    }
    if(e->type==SDL_KEYDOWN) {
        SDL_Keycode key=e->key.keysym.sym;int mod=e->key.keysym.mod;
        if(mosaic_transport_shortcut(e)) {
            if(!w->drag && !fx_canvas.inspector_drag)mosaic_transport_key(e,device,audio,ui);
            return 1;
        }
        if(fx_flow_key(e->key.keysym)){if(!e->key.repeat)fx_toggle_flow(w);return 1;}
        if(e->key.repeat && (fx_canvas_key(key) || (mod&KMOD_CTRL)))return 1;
        if(key==SDLK_s && (mod&KMOD_CTRL) && !(mod&KMOD_GUI)) {
            if(!ui_blocking_dialog_open_except_workspaces(ui)) {
                if(mod&KMOD_ALT)begin_project_menu(ui);
                else if(mod&KMOD_SHIFT)browser_open(ui,TS_BROWSER_SAVE_RECIPE);
                else begin_active_project_save(ui);
                if(ui->project_overwrite_confirm_open || ui->browser.mode==TS_BROWSER_SAVE_RECIPE || ui->browser.mode==TS_BROWSER_EXPORT_PROJECT_ZIP)ui->project_save_window_id=w->id;
            }
            return 1;
        }
        if(key==SDLK_g && (mod&KMOD_CTRL) && (mod&KMOD_SHIFT) && !(mod&(KMOD_ALT|KMOD_GUI))) {
            movement_navigator_open(ui,pages);return 1;
        }
        if(key==SDLK_F10)return 0; /* Keep the real origin for TrackSister's return path. */
        if(key==SDLK_r && (mod&KMOD_CTRL) && !(mod&(KMOD_ALT|KMOD_GUI))) {
            if(!fx_canvas.meta)fx_arrange((mod&KMOD_SHIFT)!=0,pages,bank);
            else snprintf(w->status,sizeof(w->status),"RETURN TO THE OUTER FX CANVAS TO ARRANGE CARDS.");
            return 1;
        }
        if(key==SDLK_p && (mod&KMOD_CTRL) && (mod&KMOD_SHIFT) && !(mod&(KMOD_ALT|KMOD_GUI))) {
            if(!fx_canvas.meta)fx_consolidate_choose(device,audio,ui,pages,bank);
            else fx_consolidate_notice("Return to the outer FX Canvas and select a serial chain to consolidate.");
            return 1;
        }
        if(key==SDLK_BACKQUOTE && !(mod&(KMOD_CTRL|KMOD_SHIFT|KMOD_ALT|KMOD_GUI))) {
            fx_return_mosaic(main,ui);return 1;
        }
        if(key==SDLK_i && fx_arrange_or_consolidate_key(key,mod) && !fx_canvas.meta){
            if(!e->key.repeat)fx_instrument_fold(fx_canvas.group_selected);
            return 1;
        }
        if(key==SDLK_g && (mod&(KMOD_CTRL|KMOD_ALT))){
            /* Own the chord even when grouping is unavailable. Forwarding it
               to Mosaic would turn Ctrl+G into its Gallery shortcut. */
            if(fx_canvas.meta)snprintf(w->status,sizeof(w->status),"RETURN TO FX CANVAS TO GROUP OBJECTS.");
            else if(mx_editable()){
                if(mod&KMOD_CTRL)fx_group_create();else fx_group_ungroup();}
            return 1;
        }
        if(key==SDLK_F2 && fx_canvas.group_selected){fx_properties_begin_group(fx_canvas.group_selected);return 1;}
        if(key==SDLK_F2 && fx_canvas.wires.count){fx_properties_begin_cables();return 1;}
        if(key==SDLK_t && !(mod&(KMOD_CTRL|KMOD_ALT|KMOD_GUI)) && !fx_canvas.meta) {
            fx_canvas.place_x=(SDL_clamp(fx_canvas.mouse_x,20,fx_right())-20)/l->canvas_zoom-l->canvas_x;
            fx_canvas.place_y=(SDL_clamp(fx_canvas.mouse_y,FX_TOP,FX_BOTTOM)-FX_TOP)/l->canvas_zoom-l->canvas_y;
            fx_label_begin(-1);return 1;
        }
        if(fx_canvas.label_selected>=0 && !fx_canvas.meta) {
            int i=fx_canvas.label_selected;
            if(key==SDLK_F2){fx_label_begin(i);return 1;}
        }
        if(key==SDLK_F2 && w->selection_count){fx_properties_begin(w->selection[0]);return 1;}
        if(key==SDLK_ESCAPE) {
            if(fx_canvas.popup){fx_canvas.popup=0;return 1;}
            if(w->drag){fx_cancel_gesture();return 1;}
            if(fx_canvas.meta){fx_canvas.meta=0;w->effect_open=0;}else fx_return_mosaic(main,ui);return 1;
        }
        if(fx_canvas.popup)return 1;
        if((key==SDLK_HOME || key==SDLK_z) && !(mod&(KMOD_CTRL|KMOD_ALT|KMOD_GUI))){if(!fx_canvas.meta){fx_build(pages,bank);fx_fit_selection(key==SDLK_z && !(mod&KMOD_SHIFT));}return 1;}
        if((key==SDLK_m && !(mod&(KMOD_CTRL|KMOD_ALT|KMOD_GUI))) || (key==SDLK_s && (mod&KMOD_ALT) && !(mod&(KMOD_CTRL|KMOD_GUI)))) {
            if(mx_editable() && !fx_source_toggle(device,ui,key==SDLK_s,(mod&KMOD_SHIFT)!=0) && key==SDLK_m)fx_bypass_selection(device,audio,ui);return 1;
        }
        if(!fx_canvas.meta && !(mod&(KMOD_CTRL|KMOD_ALT|KMOD_GUI)) && (key==SDLK_g || key==SDLK_s)) {
            fx_build(pages,bank);fx_begin_transform(key==SDLK_g?FX_DRAG_GRAB:FX_DRAG_SCALE);return 1;
        }
        if((mod&KMOD_CTRL) && (key==SDLK_c || key==SDLK_v)) {
            if(!fx_canvas.meta){fx_build(pages,bank);if(key==SDLK_c)fx_copy();else fx_paste(device,audio,ui,pages,bank);}return 1;
        }
        if(key==SDLK_DELETE || key==SDLK_BACKSPACE || key==SDLK_x) {
            if(!fx_canvas.meta){if(fx_selected_effects())fx_delete_request(-1);else fx_edit_selection(1,0,device,audio,ui,pages,bank);}return 1;
        }
        if((mod&KMOD_CTRL) && key==SDLK_a){if(!fx_canvas.meta){fx_clear_wires();fx_clear_selection();fx_build(pages,bank);
            for(int i=0;i<fx_canvas.count;++i)w->selection[w->selection_count++]=fx_canvas.node[i].row;
            for(int i=0;i<fx_label_limit();++i)if(fx_label_visible(i))fx_canvas.labels[i]=1;}return 1;}
        if((mod&KMOD_CTRL) && key==SDLK_k){if(!fx_canvas.meta){fx_popup_open_default();eco_browser_open();}return 1;}
        if((mod&KMOD_CTRL) && key==SDLK_n){if(!fx_canvas.meta)fx_popup_open_default();return 1;}
        e->key.windowID=SDL_GetWindowID(main);return 0;
    }
    int click=e->type==SDL_MOUSEBUTTONDOWN,left=click && e->button.button==SDL_BUTTON_LEFT;
    if(left && !fx_canvas.meta && !fx_canvas.popup && x>=MATRIX_W-572 && x<MATRIX_W-414 &&
       y>=MATRIX_H-36 && y<MATRIX_H-36+TS_UI_TOOLBAR_HEIGHT) {
        spectral_show(w->window);return 1;
    }
    if(left && !fx_canvas.meta && !fx_canvas.popup && x>=MATRIX_W-404 && x<MATRIX_W-212 &&
       y>=MATRIX_H-36 && y<MATRIX_H-36+TS_UI_TOOLBAR_HEIGHT) {
        recall_network_show(w->window);return 1;
    }
    if(left && !fx_canvas.popup && fx_toolbar_hit(FX_TOOL_CPU,x,y)) {
        ts_audio_health_show_modules(ui);return 1;
    }
    if(e->type==SDL_MOUSEMOTION){fx_canvas.mouse_x=x;fx_canvas.mouse_y=y;}
    if(e->type==SDL_MOUSEBUTTONUP) {
        if(w->drag==FX_DRAG_SHIFT_NODE && !fx_canvas.shift_moved) {
            for(int i=0;i<fx_canvas.count;++i)if(mx_same(fx_canvas.node[i].row,fx_canvas.source)) {
                FxCanvasNode *n=&fx_canvas.node[i];fx_select(n,1);
                w->effect_open=fx_chosen(n->row) && n->row.kind==4?(uint32_t)n->row.tile:0;w->compressor_open=0;break;
            }
        } else if((w->drag==FX_DRAG_WIRE || w->drag==FX_DRAG_SHIFT_NODE) && fx_canvas.wire>=0) {
            int at=fx_source_at(fx_canvas.source);MatrixRow source=fx_canvas.source;
            int body_drag=w->drag==FX_DRAG_SHIFT_NODE;fx_build(pages,bank);int connected=-1;
            for(int i=0;x>=20 && x<fx_right() && y>=FX_TOP && y<FX_BOTTOM && i<fx_canvas.count;++i) {
                FxCanvasNode *n=&fx_canvas.node[i];int xx=fx_x(n->x),yy=fx_y(n->y+fx_node_h(n)*.5f),dest=n->destination;
                int sc=dest>=0?ts_fx_key(dest):-1;
                if(sc>=0 && ts_fx_active(&w->controls,sc) && abs(y-fx_y(fx_port_y(n,1)))<13 && abs(y-fx_y(fx_port_y(n,1)))<abs(y-yy)){yy=fx_y(fx_port_y(n,1));dest=sc;}
                int body=body_drag && x>=xx && x<=fx_x(n->x+fx_node_w(n)) && y>=fx_y(n->y) && y<=fx_y(n->y+fx_node_h(n));
                if(at>=0 && dest>=0 && (body || (abs(x-xx)<18 && abs(y-yy)<18))) {
                    if(source.kind==4 && modulation_connect((uint32_t)source.tile,dest,device,audio,ui,pages,bank))break;
                    mx_select(at,0);w->destination=dest;
                    if(body)mx_toggle(device,audio,ui,pages,bank);else mx_gain(device,audio,ui,pages,bank,1000);
                    if(fx_visible_gain(source,dest,pages,bank))connected=dest;
                    break;
                }
            }
            fx_clear_selection();fx_clear_wires();w->effect_open=w->compressor_open=0;
            if(connected>=0)fx_select_wire(source,connected,0);
            if(connected>=0 && audio->sister.matrix.tessa_feedback)
                snprintf(w->status,sizeof w->status,"TESSA FEEDBACK ACTIVE / LISTENING BUS LIMITED TO 25%% / ROUTING > CUT FEEDBACK TO BREAK LOOP");
            else if(connected>=0 && fx_tessa(source))snprintf(w->status,sizeof w->status,
                "TESSA RETURN / ONLY PATCHED OUTPUTS PLAY / REMOVE ALL CABLES TO RESTORE DIRECT MIX");
        }
        if(w->drag==FX_DRAG_BOX || w->drag==FX_DRAG_WIRE_BOX)fx_box_update(x,y,pages,bank);
        if(w->drag==FX_DRAG_WIRE_BOX)fx_wire_selection_status();
        w->drag=0;fx_primary_wire();SDL_CaptureMouse(SDL_FALSE);return 1;
    }
    if(e->type==SDL_MOUSEMOTION && (w->drag==FX_DRAG_NODE || w->drag==FX_DRAG_PAN || w->drag==FX_DRAG_BOX || w->drag==FX_DRAG_WIRE_BOX || w->drag==FX_DRAG_WIRE || w->drag==FX_DRAG_SHIFT_NODE)) {
        if(w->drag==FX_DRAG_NODE)fx_transform_motion(x,y);
        else if(w->drag==FX_DRAG_PAN){l->canvas_x=SDL_clamp(fx_canvas.origin_x+(x-fx_canvas.pointer_x)/l->canvas_zoom,-100000.f,100000.f);l->canvas_y=SDL_clamp(fx_canvas.origin_y+(y-fx_canvas.pointer_y)/l->canvas_zoom,-100000.f,100000.f);}
        else if(w->drag==FX_DRAG_BOX || w->drag==FX_DRAG_WIRE_BOX)fx_box_update(x,y,pages,bank);
        else if(w->drag==FX_DRAG_SHIFT_NODE && abs(x-(int)fx_canvas.pointer_x)+abs(y-(int)fx_canvas.pointer_y)>5)fx_canvas.shift_moved=1;
        return 1;
    }
    if(!fx_canvas.meta && !fx_canvas.popup && x>=20 && x<fx_right() && y>=FX_TOP && y<FX_BOTTOM && wheel && !(SDL_GetModState()&KMOD_SHIFT)) {
        float old=l->canvas_zoom,next=SDL_clamp(old*powf(1.12f,wheel),.001f,2.f);
        x=SDL_clamp(x,20,fx_right());y=SDL_clamp(y,FX_TOP,FX_BOTTOM);
        l->canvas_x+=(x-20)*(1/next-1/old);l->canvas_y+=(y-FX_TOP)*(1/next-1/old);l->canvas_zoom=next;l->canvas_view=1;return 1;
    }
    if(!fx_canvas.meta && !fx_canvas.popup && x>=20 && x<fx_right() && y>=FX_TOP && y<FX_BOTTOM && wheel && (SDL_GetModState()&KMOD_SHIFT) && fx_canvas.wires.count) {
        fx_edit_selection(0,wheel,device,audio,ui,pages,bank);return 1;
    }
    if(left)for(int tool=0;tool<FX_TOOL_CPU;++tool)if(fx_toolbar_hit(tool,x,y)) {
        switch(tool) {
        case FX_TOOL_ROUTING:
            if(fx_canvas.meta)fx_canvas.meta=0;
            else {w->routing_panel=!w->routing_panel;if(w->routing_panel && w->io_config)ui->config.fx_inspector_hidden=0;}
            break;
        case FX_TOOL_UNDO:case FX_TOOL_REDO:mx_undo(device,audio,ui,pages,bank,tool==FX_TOOL_REDO);break;
        case FX_TOOL_ADD:fx_canvas.meta=0;w->effect_open=0;fx_popup_open_default();break;
        case FX_TOOL_FIT:fx_build(pages,bank);fx_fit();break;
        case FX_TOOL_CLOSE:fx_return_mosaic(main,ui);break;
        case FX_TOOL_HELP:fx_canvas.help=!fx_canvas.help;break;
        case FX_TOOL_SOURCES:w->show_sources=!w->show_sources;fx_graph_cache.valid=0;fx_build(pages,bank);fx_fit();break;
        case FX_TOOL_MOVEMENT:
            if(w->controls.enabled)fx_canvas.movement_popup=1;
            else if(!w->controls.enabled)mx_activate(device,audio,ui,pages,bank);break;
        case FX_TOOL_CURVES:l->canvas_straight=!l->canvas_straight;break;
        case FX_TOOL_SNAP:l->canvas_snap=!l->canvas_snap;break;
        case FX_TOOL_CLEAR:if(mx_editable())fx_canvas.confirm_clear=1;break;
        }
        return 1;
    }
    TsMatrixEffectControls *meta=fx_meta();
    if(meta) {
        if(left && y>=784 && y<812 && x<236){meta_fx_open(meta->id);return 1;}
        if(left && e->button.clicks>=2)for(int i=0;i<meta->meta.count;++i) {
            int nx=146+(i<4?i:7-i)*270,ny=i<4?174:418;
            if(x>=nx && x<nx+FX_NODE_W && y>=ny && y<ny+FX_NODE_H){meta_fx_stage_open(meta->id,i);return 1;}}
        if((left || wheel) && y>=700 && y<770 && mx_editable()) {
            int i=(x-24)/310;if(x>=24 && i>=0 && i<4) {
                float v=meta->meta.scene_mode && meta->meta.captured==3?meta->meta.scene[0][i]+(meta->meta.scene[1][i]-meta->meta.scene[0][i])*meta->meta.morph:meta->meta.macro[i];
                ts_meta_macro_set(&meta->meta,i,wheel?v+wheel*((SDL_GetModState()&KMOD_SHIFT)?.002f:.02f):(x-24-i*310)/286.f);
                mx_editor_commit(meta->id,meta,device,audio,ui);if(left)w->drag=FX_DRAG_MACRO+i;}return 1;}
        if(e->type==SDL_MOUSEMOTION && w->drag>=FX_DRAG_MACRO && w->drag<FX_DRAG_MACRO+4 && mx_editable()) {
            int i=w->drag-FX_DRAG_MACRO;ts_meta_macro_set(&meta->meta,i,(x-24-i*310)/286.f);mx_editor_commit(meta->id,meta,device,audio,ui);}return 1;
    }
    if(w->routing_panel && !fx_inspector_hidden() && x>=fx_split() && y>=FX_TOP && y<FX_BOTTOM)
        return fx_routing_event(e,device,audio,ui,pages,bank,x,y,wheel);
    if(!fx_inspector_hidden() && left && w->selection_count && fx_canvas.wire<0 && x>=fx_inspector_x() && x<fx_inspector_x()+fx_inspector_width() && y>=345 && y<373){
        int kind=w->selection[0].kind,sources=kind==0 || kind==1 || kind==3;for(int i=1;i<w->selection_count;++i)sources&=w->selection[i].kind==kind;
        if(sources){mx_return_bus(device,audio,ui,pages,bank,kind);return 1;}}
    if(!w->routing_panel && !fx_inspector_hidden() && fx_inspector_event(e,x,y,wheel,device,audio,ui,pages,bank))return 1;
    if(!click)return 1; /* Passive motion needs no graph rebuild or hit test. */
    fx_build(pages,bank);
    if(y<FX_TOP || y>=FX_BOTTOM || x<20 || x>=fx_right())return 1;
    if(click && e->button.button==SDL_BUTTON_MIDDLE){w->drag=FX_DRAG_PAN;fx_canvas.origin_x=l->canvas_x;fx_canvas.origin_y=l->canvas_y;fx_canvas.pointer_x=x;fx_canvas.pointer_y=y;return 1;}
    if(wheel)return 1;
    if(!click)return 1;
    uint32_t rug=fx_group_hit(x,y,1);
    if(rug && !(SDL_GetModState()&(KMOD_CTRL|KMOD_SHIFT))){
        if(e->button.button==SDL_BUTTON_RIGHT){fx_clear_selection();fx_clear_wires();fx_canvas.group_selected=rug;fx_context_open(x,y,NULL);return 1;}
        if(left && e->button.clicks>=2){fx_instrument_fold(rug);return 1;}
        if(left){fx_group_begin(rug,x,y);return 1;}}
    for(int i=fx_label_limit()-1;i>=0;--i) {
        if(!fx_label_visible(i))continue;
        SDL_Rect r=fx_text_object_rect(i);
        if((left || e->button.button==SDL_BUTTON_RIGHT) && x>=r.x && x<r.x+r.w && y>=r.y && y<r.y+r.h) {
            if(!left){if(!fx_label_chosen(i)){fx_clear_selection();fx_clear_wires();fx_canvas.labels[i]=1;fx_canvas.label_selected=i;}fx_context_open(x,y,NULL);return 1;}
            int add=SDL_GetModState()&KMOD_SHIFT,chosen=fx_label_chosen(i);
            if(!add && !chosen){fx_clear_selection();fx_clear_wires();}
            fx_canvas.labels[i]=add?!chosen:1;fx_canvas.label_selected=fx_canvas.labels[i]?i:-1;w->effect_open=w->compressor_open=0;
            if(e->button.clicks>=2)fx_label_begin(i);
            else if(!add){fx_canvas.mouse_x=x;fx_canvas.mouse_y=y;fx_begin_transform(FX_DRAG_NODE);}
            snprintf(w->status,sizeof(w->status),"TEXT LABEL / DOUBLE-CLICK OR F2: EDIT / G: MOVE / S: SIZE / DELETE: REMOVE");return 1;
        }
    }
    for(int i=fx_canvas.count-1;i>=0;--i) {
        FxCanvasNode *n=&fx_canvas.node[i];int xx=fx_x(n->x),yy=fx_y(n->y),ww=(int)(fx_node_w(n)*l->canvas_zoom),hh=(int)(fx_node_h(n)*l->canvas_zoom);
        /* Choose the nearest jack even when zoom makes the hit areas overlap. */
        if(fx_tessa(n->row)){
            int lane=SDL_clamp((int)floorf(4.f*(y-yy)/SDL_max(1,hh))-1,0,2);
            if(n->row.index!=TS_MATRIX_TESSA+lane)continue;
        }
        int mod=SDL_GetModState();
        int add_send=(mod&KMOD_ALT) && !(mod&(KMOD_CTRL|KMOD_GUI));
        if(left && ((mod&KMOD_CTRL) || add_send) && (mod&KMOD_SHIFT) && x>=xx-12 && x<=xx+ww+12 && y>=yy && y<=yy+hh) {
            int destination=n->destination,sc=ts_fx_key(destination);
            int side_y=fx_y(fx_port_y(n,1)),main_y=fx_y(n->y+fx_node_h(n)*.5f);
            if(abs(x-xx)<18 && abs(y-side_y)<13 && abs(y-side_y)<abs(y-main_y) &&
               ts_fx_active(&w->controls,sc))destination=sc;
            if(add_send)fx_add_sends(destination,device,audio,ui,pages,bank);
            else if(fx_canvas.wires.count)fx_reroute_wires(destination,device,audio,ui,pages,bank);
            else fx_connect_selected(destination,device,audio,ui,pages,bank);
            return 1;
        }
        if(left && n->at>=0 && !(n->row.kind==4 && ts_matrix_terminal(ts_matrix_effect_at(&w->controls,ts_fx_slot(n->row.index))->type)) && abs(x-(xx+ww))<12 && abs(y-fx_y(fx_output_y(n)))<12){fx_canvas.source=n->row;fx_canvas.wire=i;fx_canvas.destination=-1;w->drag=FX_DRAG_WIRE;fx_canvas.move_count=0;fx_canvas.mouse_x=x;fx_canvas.mouse_y=y;return 1;}
        if(x<xx || x>xx+ww || y<yy || y>yy+hh)continue;
        if(e->button.button==SDL_BUTTON_RIGHT){if(!fx_object_selected(n))fx_select(n,0);fx_clear_wires();fx_context_open(x,y,&n->row);return 1;}
        if(!left)return 1;
        if(mod&KMOD_SHIFT){fx_canvas.source=n->row;fx_canvas.wire=i;fx_canvas.destination=-1;w->drag=FX_DRAG_SHIFT_NODE;fx_canvas.shift_moved=0;
            fx_canvas.pointer_x=fx_canvas.mouse_x=x;fx_canvas.pointer_y=fx_canvas.mouse_y=y;SDL_CaptureMouse(SDL_TRUE);return 1;}
        if(!(mod&KMOD_CTRL))fx_clear_wires();
        if(mod&KMOD_CTRL)fx_select(n,1);else if(!fx_chosen(n->row))fx_select(n,0);
        w->effect_open=n->row.kind==4?(uint32_t)n->row.tile:0;w->effect_menu=0;
        w->compressor_open=n->row.kind==2 && n->row.index==TS_MATRIX_COMPRESSOR;
        if(e->button.clicks>=2 && n->row.kind==2 && n->row.index==TS_MATRIX_EQ){eq_editor_open(device,audio,ui,-1,0,0,e->button.windowID);return 1;}
        if(e->button.clicks>=2 && n->row.kind==2 && n->row.index==TS_MATRIX_BOARD){sister_board_open_from(0,e->button.windowID);return 1;}
        if(e->button.clicks>=2 && n->row.kind==4) {
            const TsMatrixEffectControls *c=ts_matrix_effect_at(&w->controls,ts_fx_slot(n->row.index));
            if(c->type==TS_MATRIX_FX_UTILITY){fx_utility_open(c);return 1;}
            if(ts_act_fields(c->type)){fx_act_open(c->id);return 1;}
            if(c->type==TS_MATRIX_FX_PEDALBOARD){sister_board_open_from(c->id,e->button.windowID);return 1;}
            if(c->type==TS_MATRIX_FX_MODULATOR){modulation_open(c->id);return 1;}
            if(c->type==TS_MATRIX_FX_SUNVOX){svfx_open(c->id);return 1;}
            if(c->type==TS_MATRIX_FX_META){fx_canvas.meta=c->id;w->effect_open=0;return 1;}
            if(c->type==TS_MATRIX_FX_COUNTERWEIGHT){cw_open_card(w->window,device,audio,ui,c->id);return 1;}
            if(c->type==TS_MATRIX_FX_ORBIT){fx_orbit_open(c->id);return 1;}
            if(c->type==TS_MATRIX_FX_NEGATIVE_SPACE){fx_negative_open(c->id);return 1;}
            if(c->type==TS_MATRIX_FX_ATTRACTION){fx_attraction_open(c->id);return 1;}
            if(c->type==TS_MATRIX_FX_SPECTRAL){spectral_show(w->window);return 1;}
            if(c->type==TS_MATRIX_FX_FERRITE){ferrite_editor_open(audio,ui,1,c->id,0,e->button.windowID);return 1;}
            if(c->type==TS_MATRIX_FX_EQ){eq_editor_open(device,audio,ui,1,c->id,0,e->button.windowID);return 1;}
            if(c->type==TS_MATRIX_FX_AUTOPAN){autopan_open(audio,1,c->id,0,0);return 1;}
            if(c->type==TS_MATRIX_FX_FILTER){character_filter_matrix_open(c->id);return 1;}}
        if(!n->folded && fx_chosen(n->row)) {fx_canvas.mouse_x=x;fx_canvas.mouse_y=y;fx_begin_transform(FX_DRAG_NODE);}
        return 1;
    }
    int right=e->button.button==SDL_BUTTON_RIGHT;
    if(!left && !right)return 1;
    int modifiers=SDL_GetModState();
    if(left && (modifiers&KMOD_CTRL)){fx_begin_box(x,y,1,(modifiers&KMOD_SHIFT)!=0);return 1;}
    fx_navigation_prepare(pages,bank);
    float nearest=64;int found=-1,destination=-1;
    for(int i=0;i<fx_canvas.count;++i) {
        FxCanvasNode *n=&fx_canvas.node[i];if(n->at<0)continue;
        for(int d=0;d<fx_canvas.ports;++d)if(fx_canvas.dest[d]>=0 && !fx_internal_port(n,d) && fx_visible_gain(n->row,d,pages,bank)) {
            float ax,ay,bx,by;fx_navigation_endpoints(n,d,&ax,&ay,&bx,&by);
            float distance=fx_cable(ax,ay,bx,by,0,0,x,y);
            if(distance<nearest){nearest=distance;found=i;destination=d;}}}
    rug=fx_group_hit(x,y,0);
    if(found<0 && rug && !(modifiers&(KMOD_CTRL|KMOD_SHIFT))){
        if(right){fx_clear_selection();fx_clear_wires();fx_canvas.group_selected=rug;fx_context_open(x,y,NULL);return 1;}
        if(left){fx_group_begin(rug,x,y);return 1;}}
    if(right) {
        if(found>=0) {
            if(fx_wire_selected(fx_canvas.node[found].row,destination)<0){fx_clear_wires();fx_navigation_select_bundle(&fx_canvas.node[found],destination,0);}
            fx_clear_selection();
        }
        fx_context_open(x,y,NULL);
        return 1;
    }
    if(left && e->button.clicks>=2 && found<0){fx_canvas.wire=-1;fx_popup_open(x,y);return 1;}
    if(found>=0) {
        if(!(modifiers&KMOD_SHIFT)){fx_clear_selection();fx_clear_wires();}
        fx_navigation_select_bundle(&fx_canvas.node[found],destination,(modifiers&KMOD_SHIFT)!=0);
        w->effect_open=w->compressor_open=0;
        fx_wire_selection_status();
    } else fx_begin_box(x,y,0,(modifiers&KMOD_SHIFT)!=0);
    return 1;
}
