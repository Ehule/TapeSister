/* Draw into a private draft. Only Apply reaches the audio callback and the
   complete stroke history becomes one undo step. */
static void mosaic_route_draw(TsUiState *ui,int x,int y,int start)
{
    TsMosaicRouting *r=&ui->mosaic_route_draft;
    const int last=TS_MOSAIC_DRAW_POINTS-1;
    if(r->curve!=TS_FADE_DRAW){
        for(int i=0;i<=last;++i){
            float in,out;ts_mosaic_fade_pair(r,(float)i/last,&in,&out);
            r->draw[i]=(uint8_t)(in*255+.5f);
        }
        r->curve=TS_FADE_DRAW;
    }
    x=SDL_clamp(x-TS_ROUTE_DRAW_X,0,TS_ROUTE_DRAW_W);
    y=SDL_clamp(y-TS_ROUTE_DRAW_Y,0,TS_ROUTE_DRAW_H);
    int at=(x*last+TS_ROUTE_DRAW_W/2)/TS_ROUTE_DRAW_W;
    int value=255-(y*255+TS_ROUTE_DRAW_H/2)/TS_ROUTE_DRAW_H;
    int from=start?at:ui->mosaic_route_point;
    int step=at>from?1:-1;
    /* Fill skipped columns in either direction, even on slow displays. */
    if(from!=at)for(int i=from+step;i!=at;i+=step)
        r->draw[i]=(uint8_t)(r->draw[from]+(value-r->draw[from])*(i-from)/(at-from));
    r->draw[at]=(uint8_t)value;r->draw[0]=0;r->draw[last]=255;
    ui->mosaic_route_point=at;ui->mosaic_route_drag=1;
}

static int mosaic_routing_event(const SDL_Event *event,SDL_AudioDeviceID device,TsUiState *ui,int x,int y)
{
    TsMosaic *m=ui->mosaic;
    TsMosaicEvent *e=ts_mosaic_find(m,ui->mosaic_route_id);
    if(!e || !e->source->input_first || m->epoch!=ui->mosaic_route_epoch){
        ui->mosaic_route_id=0;return 0;
    }
    if(event->type==SDL_WINDOWEVENT){ui->mosaic_route_drag=0;return 0;}
    TsMosaicRouting *r=&ui->mosaic_route_draft;
    /* An edit in the other window takes precedence over this shortcut. */
    int can_patch=ui->config.matrix.enabled && !ts_mosaic_input_patched(e);
    if(!can_patch)ui->mosaic_route_dry=0;
    int down=event->type==SDL_MOUSEBUTTONDOWN && event->button.button==SDL_BUTTON_LEFT;
    int key=event->type==SDL_KEYDOWN?event->key.keysym.sym:0;
    if(key==SDLK_ESCAPE || (down && y>=333 && y<357 && x>=349 && x<439)){
        ui->mosaic_route_id=0;ui->mosaic_route_drag=0;
        snprintf(ui->status,sizeof(ui->status),"CROSSFADE UNCHANGED");return 1;
    }
    if(key==SDLK_RETURN || key==SDLK_KP_ENTER || (down && y>=333 && y<357 && x>=447 && x<541)){
        int dry=ui->mosaic_route_dry;
        if(dry || memcmp(r,&e->routing,sizeof(*r))){
            if(device)SDL_LockAudioDevice(device);
            ts_mosaic_checkpoint(m);
            if(e->routing.donor!=r->donor && !strncmp(e->name,"CARD ",5))e->name[0]=0;
            e->routing=*r;
            if(dry){
                e->output_route.matrix_gain[TS_MATRIX_MAIN]=1000;
                e->routing.post=0;
            }
            if(!e->name[0])ts_mosaic_input_label(m,e);
            ++m->revision;
            if(device)SDL_UnlockAudioDevice(device);
            ui->project_modified=1;
        }
        ui->mosaic_route_id=0;ui->mosaic_route_drag=0;
        snprintf(ui->status,sizeof(ui->status),"%s",dry?"DRY TO MAIN / TIMED BY THIS CARD / CTRL+Z TO UNDO":
            r->post && !ts_mosaic_input_dry(e) && !ts_mosaic_post_target(m,e,NULL)?
            "USING PRE / PATCH ONE DEDICATED NUMBERED EFFECT IN F9 FOR POST":"CROSSFADE APPLIED / CTRL+Z TO UNDO");
        return 1;
    }
    if(down && can_patch && y>=333 && y<357 && x>=100 && x<224)
        ui->mosaic_route_dry=!ui->mosaic_route_dry;
    if(down && y>=42 && y<62 && x>=469 && x<541 && r->donor){
        TsMosaicEvent *feed=ts_mosaic_find(m,r->donor);
        int dir=x<505?-1:1,i=feed?(int)(feed-m->events):(dir<0?0:-1);
        for(int j=0;j<TS_MOSAIC_EVENTS;++j){
            i=(i+dir+TS_MOSAIC_EVENTS)%TS_MOSAIC_EVENTS;
            if(ts_mosaic_can_feed(&m->events[i])){r->donor=m->events[i].id;break;}
        }
    }
    if(down && y>=70 && y<94){
        if(x>=149 && x<179)r->group=(r->group+TS_MOSAIC_GROUPS)%(TS_MOSAIC_GROUPS+1);
        if(x>=240 && x<270)r->group=(r->group+1)%(TS_MOSAIC_GROUPS+1);
        if(!ui->mosaic_route_dry && !ts_mosaic_input_dry(e)){
            if(x>=329 && x<430)r->post=0;
            if(x>=437 && x<541)r->post=1;
        }
    }
    if(down && y>=TS_ROUTE_CURVE_Y && y<TS_ROUTE_CURVE_Y+22 && x>=TS_ROUTE_CURVE_X){
        int at=(x-TS_ROUTE_CURVE_X)/TS_ROUTE_CURVE_STEP;
        if(at<=TS_FADE_DRAW && (x-TS_ROUTE_CURVE_X)%TS_ROUTE_CURVE_STEP<85){
            if(at==TS_FADE_DRAW && !r->draw[TS_MOSAIC_DRAW_POINTS-1])
                for(int j=0;j<TS_MOSAIC_DRAW_POINTS;++j)r->draw[j]=(uint8_t)(255*j/(TS_MOSAIC_DRAW_POINTS-1));
            r->curve=at;
        }
    }
    if(down && x>=TS_ROUTE_DRAW_X && x<=TS_ROUTE_DRAW_X+TS_ROUTE_DRAW_W &&
       y>=TS_ROUTE_DRAW_Y && y<=TS_ROUTE_DRAW_Y+TS_ROUTE_DRAW_H)mosaic_route_draw(ui,x,y,1);
    if(ui->mosaic_route_drag && (event->type==SDL_MOUSEMOTION || event->type==SDL_MOUSEBUTTONUP)){
        mosaic_route_draw(ui,x,y,0);
        if(event->type==SDL_MOUSEBUTTONUP)ui->mosaic_route_drag=0;
    }
    return event->type==SDL_MOUSEBUTTONDOWN || event->type==SDL_MOUSEBUTTONUP ||
        event->type==SDL_MOUSEWHEEL || event->type==SDL_MOUSEMOTION || event->type==SDL_KEYDOWN || event->type==SDL_TEXTINPUT;
}
