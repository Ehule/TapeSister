/* View navigation never changes card placement or the playback clock. A middle
   press is held until release so grabbing the canvas cannot accidentally seek. */
/* Shared by Fit All and the initial view of a staged REAPER canvas. Both
   use the actual logical viewport (including the optional volume lane). */
static void mosaic_fit_view(const TsMosaic *m,int canvas_right,
    double *scale,double *hscale,double *xscroll)
{
    double left=TS_MOSAIC_LAYOUT_LIMIT,right=0;int count=0;
    for(int i=0;i<TS_MOSAIC_EVENTS;++i)if(m->events[i].id) {
        const TsMosaicEvent *e=&m->events[i];
        left=fmin(left,e->x);right=fmax(right,e->x+e->width);++count;
    }
    double width=canvas_right-151;
    *scale=fmin(1200,(TS_MOSAIC_CANVAS_HEIGHT-10)/fmax(.001,ts_mosaic_end(m)));
    *hscale=count?fmin(1,(width-24)/fmax(1,right-left)):1;
    /* Fit the occupied span, not the empty distance from the origin. Keep
       the normal left boundary when centering would show negative layout. */
    *xscroll=count?fmax(0,(left+right-width/(*hscale))*.5):0;
}
static void mosaic_fit_all(TsUiState *ui,MosaicController *c)
{
    mosaic_fit_view(ui->mosaic,ts_ui_mosaic_canvas_right(ui),
        &ui->mosaic_scale,&ui->mosaic_hscale,&ui->mosaic_xscroll);
    ui->mosaic_scroll=0;ui->mosaic_follow=0;c->zoom_saved=0;
}
static int mosaic_navigation_event(const SDL_Event *event,SDL_AudioDeviceID device,
    TsUiState *ui,MosaicController *c,int x,int y,SDL_Keymod mod)
{
    int key=event->type==SDL_KEYDOWN,down=event->type==SDL_MOUSEBUTTONDOWN;
    int motion=event->type==SDL_MOUSEMOTION,up=event->type==SDL_MOUSEBUTTONUP;
    if(c->pan_active) {
        if(key || (down && event->button.button!=SDL_BUTTON_MIDDLE)) {
            c->pan_active=c->pan_moved=0;
            if(key && event->key.keysym.sym==SDLK_ESCAPE)return 1;
        } else if(motion || (up && event->button.button==SDL_BUTTON_MIDDLE)) {
            if(motion && !(event->motion.state&SDL_BUTTON_MMASK)) {
                c->pan_active=c->pan_moved=0;return 1;
            }
            int dx=x-c->pan_x,dy=y-c->pan_y;
            if(abs(dx)>=4 || abs(dy)>=4)c->pan_moved=1;
            if(c->pan_moved) {
                ui->mosaic_scroll=fmax(0,fmin(1000000,c->pan_scroll-dy/c->pan_scale));
                ui->mosaic_xscroll=fmax(0,fmin(TS_MOSAIC_LAYOUT_LIMIT,c->pan_xscroll-dx/c->pan_hscale));
                ui->mosaic_follow=0;c->zoom_saved=0;
            }
            if(up) {
                if(!c->pan_moved) {
                    mosaic_grid_seek(device,ui,c->pan_scroll+(c->pan_y-66)/c->pan_scale);
                }
                c->pan_active=c->pan_moved=0;
            }
            return 1;
        } else if(event->type==SDL_MOUSEWHEEL)return 1;
    }
    if(down && event->button.button==SDL_BUTTON_MIDDLE && x>=113 && x<631 && y>=66 && y<TS_MOSAIC_CANVAS_BOTTOM) {
        if(c->drag || c->mix_drag || c->volume_drag)return 1;
        c->pan_active=1;c->pan_moved=0;c->pan_x=x;c->pan_y=y;
        c->pan_scroll=ui->mosaic_scroll;c->pan_xscroll=ui->mosaic_xscroll;
        c->pan_scale=ui->mosaic_scale>0?ui->mosaic_scale:24;
        c->pan_hscale=ui->mosaic_hscale>0?ui->mosaic_hscale:1;
        return 1;
    }
    if(key && !(mod&(KMOD_CTRL|KMOD_ALT|KMOD_GUI))) {
        SDL_Keycode k=event->key.keysym.sym;
        int page=k==SDLK_PAGEUP || k==SDLK_PAGEDOWN;
        if(k!=SDLK_f && k!=SDLK_h && !page && !(k==SDLK_z && (mod&KMOD_SHIFT)))return 0;
        if(event->key.repeat && !page)return 1;
        if(c->drag || c->mix_drag || c->volume_drag)return 1;
        if(k==SDLK_f) {
            ui->mosaic_follow=!ui->mosaic_follow;
            snprintf(ui->status,sizeof(ui->status),"FOLLOW %s / H SHOW PLAYHEAD",ui->mosaic_follow?"ON":"OFF");
        } else if(k==SDLK_z) {
            mosaic_fit_all(ui,c);snprintf(ui->status,sizeof(ui->status),"WHOLE ARRANGEMENT / Z FIT SELECTION / F FOLLOW");
        } else {
            if(k==SDLK_h) {
                if(device)SDL_LockAudioDevice(device);
                double time=ui->mosaic->time;
                if(device)SDL_UnlockAudioDevice(device);
                ui->mosaic_scroll=fmax(0,time-(TS_MOSAIC_CANVAS_HEIGHT*.5)/ui->mosaic_scale);
            } else ui->mosaic_scroll=fmax(0,fmin(1000000,ui->mosaic_scroll+(k==SDLK_PAGEUP?-1:1)*(TS_MOSAIC_CANVAS_HEIGHT-30)/ui->mosaic_scale));
            ui->mosaic_follow=0;c->zoom_saved=0;
            snprintf(ui->status,sizeof(ui->status),"%s / F RESUME FOLLOW",k==SDLK_h?"PLAYHEAD IN VIEW":"VIEW MOVED");
        }
        return 1;
    }
    return 0;
}
