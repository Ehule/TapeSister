/* Routing is a page of the existing canvas inspector. Selection stays live. */
enum { FX_ROUTE_Y=184,FX_ROUTE_STEP=35 };
static int fx_routing_row(MatrixRow *row)
{
    MatrixWindow *w=&matrix_window;
    if(!w->selection_count)return 0;
    *row=w->selection[w->selection_count-1];
    for(int i=0;i<w->count;++i)if(mx_same(w->rows[i],*row)){*row=w->rows[i];return 1;}
    return row->kind==5;
}
static void fx_routing_paint(TsSamplePages *pages,TsInstrument *bank)
{
    MatrixWindow *w=&matrix_window;int x=fx_inspector_x(),width=fx_inspector_width();
    MatrixRow row={0};int selected=fx_routing_row(&row),output=selected && row.kind==5;
    TsSourceRoute r=selected && !output?mx_route(row,pages,bank):(TsSourceRoute){0};
    char pan[32],action[40]="SELECT A SOURCE";
    snprintf(pan,sizeof(pan),"PAN  %+.3d",r.pan);
    if(selected) {
        if(output || (row.kind==2 && ts_matrix_input_pair(row.index)>=0))strcpy(action,"RENAME I/O");
        else if(row.kind==2 && row.index==TS_MATRIX_MAIN)strcpy(action,ts_matrix_main_clip(&w->controls)?"MAIN CLIP":"MAIN FLOAT");
        else if(row.kind==2 && row.index==TS_MATRIX_BOARD)strcpy(action,w->controls.board_insert || (w->controls.serial_mask&(1u<<TS_MATRIX_BOARD))?"BOARD INSERT":"BOARD SEND");
        else if(row.kind==0)strcpy(action,r.mode==TS_SOURCE_INHERIT || mx_legacy_direct(r)?"USE TRACK":"INHERIT TILE");
        else if(row.kind==1 || row.kind==3)strcpy(action,"USE BUS");
        else if(row.kind==4 && row.index>=TS_FX_FIRST_PORT &&
            w->controls.rack->card[ts_fx_slot(row.index)-TS_MATRIX_EFFECT_CAPACITY].insert>=0)strcpy(action,"UNLINK INSERT");
        else strcpy(action,"CARD CONTROLS");
    }
    mx_text(x,115,"ROUTING",FX_FOCUS,2);
    fx_panel_text(x,144,width,32,selected?row.name:"Select a source or hardware port.",FX_TEXT,1,2);
    const char *labels[]={pan,r.width==-100?"MONO":"STEREO",action,
        w->controls.enabled?"ROUTING ON":"USE CANVAS",w->controls.feedback?"FEEDBACK ON":"FEEDBACK OFF",
        "CUT FEEDBACK",w->original_active?"HEAR EDITED":"HEAR ORIGINAL","RESTORE","RESET ROUTES","CLEAR CABLES","SPATIAL","SPEAKERS","INSPECTOR"};
    for(int i=0;i<13;++i)fx_button(x,FX_ROUTE_Y+FX_ROUTE_STEP*i,width,labels[i],
        (i==1 && r.width==-100) || (i==3 && w->controls.enabled) || (i==4 && w->controls.feedback) || (i==6 && w->original_active));
    if(w->rename>=0) {
        mx_text(x,654,"PORT NAME",FX_FOCUS,2);
        fx_panel_text(x,688,width,48,w->name,FX_TEXT,2,2);
        mx_text(x,748,"ENTER SAVE / ESC CANCEL",FX_DIM,1);
    } else fx_panel_text(x,650,width,112,
        "Click pan or use the wheel. Right-click centers it. Hold Shift and scroll over a selected cable to set its level. Ctrl+Z undoes edits.",FX_DIM,1,7);
}
static int fx_routing_event(SDL_Event *e,SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,
    TsSamplePages *pages,TsInstrument *bank,int x,int y,int wheel)
{
    MatrixWindow *w=&matrix_window;
    int left=fx_inspector_x(),width=fx_inspector_width(),i=(y-FX_ROUTE_Y)/FX_ROUTE_STEP;
    if(x<left || x>=left+width || y<FX_ROUTE_Y || (y-FX_ROUTE_Y)%FX_ROUTE_STEP>=TS_UI_TOOLBAR_HEIGHT)return 1;
    if(e->type!=SDL_MOUSEBUTTONDOWN && !(wheel && !i))return 1;
    if(!wheel && e->button.button!=SDL_BUTTON_LEFT && (i || e->button.button!=SDL_BUTTON_RIGHT))return 1;
    if(i==10){spatial_show(device,audio,ui);return 1;}
    if(i==11){speakers_show(audio,ui);return 1;}
    if(i==12){w->routing_panel=0;return 1;}
    if(i==6){mx_ab(device,audio,ui,pages,bank);return 1;}
    if(i==7){mx_restore(device,audio,ui,pages,bank);return 1;}
    if(!mx_editable())return 1;
    if(i==3){mx_activate(device,audio,ui,pages,bank);return 1;}
    if(i==4 || i==5){
        if(i==5 || w->controls.feedback)ts_matrix_cut_feedback(&w->controls);else w->controls.feedback=1;
        mx_commit_controls(device,audio,ui);return 1;
    }
    if(i==8){mx_reset_routes(device,audio,ui,pages,bank,1);return 1;}
    if(i==9){fx_canvas.confirm_clear=1;return 1;}
    MatrixRow row;if(i>2 || !fx_routing_row(&row))return 1;
    if(row.kind==5) {
        if(i==2 && ts_matrix_is_output(row.index))mx_name(TS_MATRIX_INPUTS+ts_matrix_output_pair(row.index));
        return 1;
    }
    for(int j=0;j<w->count;++j)if(mx_same(row,w->rows[j]))w->selected=j;
    TsSourceRoute r=mx_route(row,pages,bank);
    if(i==0) {
        int pan=wheel?r.pan+wheel*((SDL_GetModState()&KMOD_SHIFT)?1:5):
            e->button.button==SDL_BUTTON_RIGHT?0:200*(x-left)/SDL_max(1,width-1)-100;
        mx_bulk(device,audio,ui,pages,bank,pan,1);return 1;
    }
    if(i==1) {
        if(!w->controls.enabled || r.mode==TS_SOURCE_INHERIT || mx_legacy_direct(r))return 1;
        if(!mx_uses_bus(row,r))r=mx_display_route(r);
        r.width=r.width==-100?0:-100;
        mx_commit_route(device,audio,ui,pages,bank,r);return 1;
    }
    if(row.kind==2 && ts_matrix_input_pair(row.index)>=0){mx_name(ts_matrix_input_pair(row.index));return 1;}
    if(row.kind==2 && row.index==TS_MATRIX_MAIN && w->controls.enabled){
        w->controls.main_headroom=ts_matrix_main_clip(&w->controls)?TS_MATRIX_HEADROOM_FLOAT:TS_MATRIX_HEADROOM_CLIP;
    } else if(row.kind==2 && row.index==TS_MATRIX_BOARD && w->controls.enabled) {
        int serial=w->controls.serial_mask&(1u<<TS_MATRIX_BOARD);
        w->controls.board_insert=!(w->controls.board_insert || serial);w->controls.serial_mask&=~(1u<<TS_MATRIX_BOARD);
        if(serial){if(device)SDL_LockAudioDevice(device);audio->sister.matrix.board_insert_current=1;if(device)SDL_UnlockAudioDevice(device);}
    } else if(row.kind==0) {
        if(r.mode==TS_SOURCE_INHERIT || mx_legacy_direct(r))r=(TsSourceRoute){0};
        else r.mode=TS_SOURCE_INHERIT;
        mx_commit_route(device,audio,ui,pages,bank,r);return 1;
    } else if(row.kind==1 || row.kind==3){mx_return_bus(device,audio,ui,pages,bank,row.kind);return 1;}
    else if(row.kind!=4 || row.index<TS_FX_FIRST_PORT ||
        w->controls.rack->card[ts_fx_slot(row.index)-TS_MATRIX_EFFECT_CAPACITY].insert<0 ||
        !ts_rack_insert(&w->controls,(uint32_t)row.tile,-1)){w->routing_panel=0;return 1;}
    mx_commit_controls(device,audio,ui);return 1;
}
