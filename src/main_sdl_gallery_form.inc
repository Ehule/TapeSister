/* Edit the plan on the UI thread. Audition always uses the regular sequencer. */
static int gallery_form_event(const SDL_Event *event,SDL_AudioDeviceID device,AudioState *a,
    TsUiState *ui,TsInstrument *bank,MosaicController *c,int x,int y,SDL_Keymod mod)
{
    TsMosaicGallery *g=c->pages->gallery;
    TsGallerySetsUi *sets=&ui->gallery_sets;
    char *status=ui->mosaic_gallery_status;
    size_t n=sizeof(ui->mosaic_gallery_status);
    int click=event->type==SDL_MOUSEBUTTONDOWN;
    int left=click && event->button.button==SDL_BUTTON_LEFT;
    int wheel=event->type==SDL_MOUSEWHEEL;
    int drag=event->type==SDL_MOUSEMOTION && (event->motion.state&SDL_BUTTON_LMASK);
    SDL_Keycode key=event->type==SDL_KEYDOWN && !event->key.repeat?event->key.keysym.sym:0;
    int delta=wheel?(event->wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-event->wheel.y:event->wheel.y):left?1:-1;
    delta=SDL_clamp(delta,-100,100);
    if(!click && !wheel && !key && !drag)return 1;
    if(click && !left && event->button.button!=SDL_BUTTON_RIGHT)return 1;
#define FORM_HIT(X,Y,W) ts_ui_rect_contains((TsUiRect){X,Y,W,24},x,y)
    if(key==SDLK_ESCAPE || (left && FORM_HIT(16,16,82))){sets->open=1;status[0]=0;return 1;}
    if(left && FORM_HIT(462,302,156)){sets->open=0;return 1;}
    int i=SDL_clamp(ui->gallery_sequence_selected,0,g->sequence.length-1);
    if(key==SDLK_LEFT || key==SDLK_RIGHT || (wheel && y>=238 && y<262) ||
       (left && (FORM_HIT(16,238,34) || FORM_HIT(200,238,34)))){
        int by=wheel?-delta:key==SDLK_LEFT || (left && x<50)?-1:1;
        ui->gallery_sequence_selected=SDL_clamp(i+by,0,g->sequence.length-1);
        ui->gallery_sequence_page=ui->gallery_sequence_selected/16;
        return 1;
    }
    int play=key==SDLK_SPACE || (left && FORM_HIT(16,302,134));
    if(play && !ui->gallery_player.running){
        gallery_sequence_start(device,a,ui,bank,c,0);return 1;
    }
    int preview=left && FORM_HIT(158,302,144);
    int keep=left && FORM_HIT(310,302,144) && g->preview;
    int lane=y>=154 && y<216?1:y>=66 && y<128?0:-1;
    int graph=lane>=0 && x>=16 && x<420 && (left || drag);
    if(drag && !graph)return 1;
    if(!play && !preview && !keep && !graph && !click && !wheel)return 1;
    if(device)SDL_LockAudioDevice(device);
    TsGallerySequence *s=&g->sequence;
    TsGalleryForm f=s->form;
    if(!f.mode)ts_gallery_form_default(&f);
    status[0]=0;
    if(play)ts_gallery_sequence_stop(g);
    else if(g->player.running || g->outgoing>=0 || ui->file_busy)
        snprintf(status,n,"STOP THE SEQUENCE AND FINISH THE CURRENT OPERATION FIRST");
    else if(keep){
        sets->open=1;sets->edit=TS_SET_KEEP;sets->input[0]=0;
    }else if(preview && g->preview){
        if(ts_gallery_set_select(g,g->set_index,status,n))
            snprintf(status,n,"ORIGINAL PLAN / NO FORM PROCESSING");
    }else if(g->preview || f.mode==TS_FORM_TAKE){
        snprintf(status,n,"SELECT THE ORIGINAL PLAN IN SETS TO CHANGE THE FORM");
    }else if(preview){
        TsGallerySequence source=*s,take;
        source.form=f;
        if(device)SDL_UnlockAudioDevice(device);
        int ok=ts_gallery_form_plan(g,&source,&take,status,n);
        if(device)SDL_LockAudioDevice(device);
        if(ok && ts_gallery_shuffle_preview(g,&take,status,n)){
            if(!g->sets[g->set_index].plan.form.mode){
                g->sets[g->set_index].plan.form=f;ui->project_modified=1;
            }
            sets->preview_target=0;
            int returns=0;
            for(int j=0;j<take.length;j++)if(take.step[j].returned)++returns;
            snprintf(status,n,"PREVIEW / %d RETURNS / AUDITION THEN KEEP AS A NEW SET",returns);
        }
    }else{
        int role=s->step[i].role,changed=1;
        if(graph){
            int node=SDL_clamp((x-26+24)/48,0,TS_FORM_POINTS-1);
            int v=SDL_clamp((122+lane*88-y)*2,0,100);
            if(lane)f.recurrence[node]=v;else f.density[node]=v;
        }else if(FORM_HIT(432,66,186))f.min_cards=SDL_clamp(f.min_cards+delta,1,f.max_cards);
        else if(FORM_HIT(432,98,186))f.max_cards=SDL_clamp(f.max_cards+delta,f.min_cards,TS_MOSAIC_EVENTS);
        else if(FORM_HIT(432,154,186))f.min_chance=SDL_clamp(f.min_chance+delta*((mod&KMOD_SHIFT)?1:5),0,f.max_chance);
        else if(FORM_HIT(432,186,186))f.max_chance=SDL_clamp(f.max_chance+delta*((mod&KMOD_SHIFT)?1:5),f.min_chance,100);
        else if(FORM_HIT(16,270,218)){
            f.seed+=(uint32_t)delta;
            if(!f.seed)f.seed=delta>0?1:UINT32_MAX;
        }else if(left && FORM_HIT(242,238,116))role=(role^TS_FORM_MEMORY)&~TS_FORM_RETURN;
        else if(left && FORM_HIT(366,238,128) && !(role&TS_FORM_PIN))role=(role^TS_FORM_RETURN)&~TS_FORM_MEMORY;
        else if(left && FORM_HIT(502,238,116))role=(role^TS_FORM_PIN)&~TS_FORM_RETURN;
        else changed=0;
        if(changed){
            s->form=f;s->step[i].role=role;ui->project_modified=1;
            snprintf(status,n,"PLAN EDITED / PREVIEW FORM TO HEAR IT / SAVE PROJECT TO KEEP THE PLAN");
        }
    }
    mosaic_gallery_snapshot(ui,g);
    if(device)SDL_UnlockAudioDevice(device);
    if(sets->edit==TS_SET_KEEP)SDL_StartTextInput();
#undef FORM_HIT
    return 1;
}
