/* The modal editor lives in the existing Sequencer window, including its
   detached shell. It never starts playback when browsing or generating. */
static void gallery_sets_input(TsGallerySetsUi *s,int field)
{
    s->edit=field;s->input[0]=0;
    if(field==TS_SET_RENAME)snprintf(s->input,sizeof(s->input),"%s",s->active);
    SDL_StartTextInput();
}
#include "main_sdl_gallery_form.inc"
static int gallery_sets_event(const SDL_Event *event,SDL_AudioDeviceID device,AudioState *a,
    TsUiState *ui,TsInstrument *bank,MosaicController *c,int x,int y,SDL_Keymod mod)
{
    TsGallerySetsUi *s=&ui->gallery_sets;
    TsMosaicGallery *g=c->pages->gallery;
    TsGalleryShuffle *q=&s->shuffle;
    char *status=ui->mosaic_gallery_status;
    size_t n=sizeof(ui->mosaic_gallery_status);
    int key=event->type==SDL_KEYDOWN,click=event->type==SDL_MOUSEBUTTONDOWN;
    int wheel=event->type==SDL_MOUSEWHEEL;
    SDL_Keycode k=key?event->key.keysym.sym:0;
    int apply=key && (k==SDLK_RETURN || k==SDLK_KP_ENTER);
    int escape=key && k==SDLK_ESCAPE;
    int change=wheel?(event->wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-event->wheel.y:event->wheel.y):0;
    int select=-1,generate=0,remove=0,stop=0,save=0,changed=0,reset=0,ok=1;
    if(s->open==3)return collect_panel_event(event,ui,g,x,y);
    if(s->open==2)return gallery_form_event(event,device,a,ui,bank,c,x,y,mod);
    if(!s->open) {
        s->open=1;s->edit=s->confirm=0;s->page=g->set_index/TS_SET_ROWS;
        if(!q->movements) {
            double length=ts_gallery_duration(g,&g->sequence);
            *q=(TsGalleryShuffle){.seconds=length>0 && length<=86400?length:1800,
                .movements=SDL_min(g->count,g->sequence.length),.min_fade=2,.max_fade=8};
        }
        status[0]=0;
    } else if(s->edit) {
        size_t len=strlen(s->input);
        if(event->type==SDL_TEXTINPUT && !(mod&(KMOD_CTRL|KMOD_ALT|KMOD_GUI))) {
            for(const unsigned char *p=(const unsigned char *)event->text.text;*p && len+1<sizeof(s->input);++p)
                if(s->edit>=TS_SET_COPY?(*p>=32 && *p<=126):((*p>='0' && *p<='9') || *p==':' || *p=='.'))
                    s->input[len++]=(char)*p;
            s->input[len]=0;
        }
        if(key && k==SDLK_a && (mod&KMOD_CTRL))s->input[0]=0;
        if(key && k==SDLK_BACKSPACE && len)s->input[len-1]=0;
        if(escape){s->edit=0;status[0]=0;SDL_StopTextInput();return 1;}
        if(!apply)return 1;
        if(s->edit>=TS_SET_COPY)save=s->edit;
        else {
            double value;
            if(!gallery_sequence_time(s->input,&value) || (s->edit==TS_SET_LENGTH && value<=0) ||
               (s->edit==TS_SET_COUNT && (strchr(s->input,':') || value<1 || value>TS_GALLERY_SEQUENCE_STEPS || floor(value)!=value)) ||
               (s->edit>=TS_SET_MIN && value>3600)) {
                snprintf(status,n,"USE M:SS OR SECONDS / 1-64 MOVEMENTS / FADES UP TO 3600S");return 1;
            }
            if(s->edit==TS_SET_LENGTH)q->seconds=value;
            if(s->edit==TS_SET_COUNT)q->movements=(int)value;
            if(s->edit==TS_SET_MIN)q->min_fade=value;
            if(s->edit==TS_SET_MAX)q->max_fade=value;
            s->edit=0;status[0]=0;SDL_StopTextInput();return 1;
        }
    } else {
        if(key && event->key.repeat)return 1;
        if(click && event->button.button==SDL_BUTTON_LEFT && x>=316 && x<444 && y>=16 && y<40){
            if(g->preview && g->sequence.form.mode!=TS_FORM_TAKE){
                snprintf(status,n,"KEEP OR DISCARD THE SHUFFLE FIRST");return 1;
            }
            s->open=2;s->confirm=0;status[0]=0;return 1;
        }
        if((click || wheel) && y>=222 && y<246 && ((x>=16 && x<306) || (x>=328 && x<618))) {
            int *mode=x<306?&q->in_mode:&q->out_mode;
            int delta=wheel?change:event->button.button==SDL_BUTTON_LEFT?1:-1;
            *mode=(*mode+TS_GALLERY_MODES+delta%TS_GALLERY_MODES)%TS_GALLERY_MODES;
            s->confirm=0;
            snprintf(status,n,"%s",*mode==TS_GALLERY_FREE?"FREE / USE TIMED CUTS":
                *mode==TS_GALLERY_MARKER_AWARE?"MARKER AWARE / PREFER MARKERS, USE TIME WHEN NEEDED":
                "MARKERS ONLY / REQUIRE STORED MARKERS / CHECK PREVIEW LENGTH");
            return 1;
        }
        if(click && event->button.button!=SDL_BUTTON_LEFT)return 1;
#define SET_HIT(X,Y,W) ts_ui_rect_contains((TsUiRect){X,Y,W,24},x,y)
        if(escape || (click && SET_HIT(16,16,82))) {
            s->open=s->confirm=0;status[0]=0;return 1;
        }
        if(!click && !wheel && !(key && k==SDLK_SPACE))return 1;
        int confirm=s->confirm;s->confirm=0;status[0]=0;
        if(wheel) {
            if(!change)return 1;
            if(x<312)s->page=SDL_clamp(s->page-change,0,(s->count-1)/TS_SET_ROWS);
            else if(SET_HIT(328,74,142))q->seconds=fmin(86400,fmax(1,q->seconds+change*((mod&KMOD_SHIFT)?1.:60.)));
            else if(SET_HIT(476,74,142))q->movements=SDL_clamp(q->movements+change,1,TS_GALLERY_SEQUENCE_STEPS);
            else if(SET_HIT(328,130,142))q->min_fade=fmin(3600,fmax(0,q->min_fade+change*((mod&KMOD_SHIFT)?.1:1.)));
            else if(SET_HIT(476,130,142) && s->variable)q->max_fade=fmin(3600,fmax(0,q->max_fade+change*((mod&KMOD_SHIFT)?.1:1.)));
        } else if((key && k==SDLK_SPACE) || SET_HIT(16,294,132)) {
            if(!g->player.running) {
                gallery_sequence_start(device,a,ui,bank,c,0);return 1;
            }
            stop=1;
        } else if(SET_HIT(228,44,36))s->page=SDL_max(0,s->page-1);
        else if(SET_HIT(270,44,36))s->page=SDL_min((s->count-1)/TS_SET_ROWS,s->page+1);
        else if(x>=16 && x<306 && y>=74 && y<186 && (y-74)%28<24) {
            select=s->page*TS_SET_ROWS+(y-74)/28;
            if(select>=s->count)return 1;
            if(g->preview){snprintf(status,n,"KEEP OR DISCARD THE PREVIEW BEFORE SWITCHING");return 1;}
        } else if(SET_HIT(16,192,88) && !g->preview)gallery_sets_input(s,TS_SET_COPY);
        else if(SET_HIT(110,192,92) && !g->preview)gallery_sets_input(s,TS_SET_RENAME);
        else if(SET_HIT(208,192,98) && !g->preview) {
            if(!confirm){s->confirm=1;snprintf(status,n,"CLICK CONFIRM TO REMOVE THE CURRENT SET ONLY");return 1;}
            remove=1;
        } else if(SET_HIT(328,74,142))gallery_sets_input(s,TS_SET_LENGTH);
        else if(SET_HIT(476,74,142))gallery_sets_input(s,TS_SET_COUNT);
        else if(SET_HIT(328,102,142))s->variable=0;
        else if(SET_HIT(476,102,142))s->variable=1;
        else if(SET_HIT(328,130,142))gallery_sets_input(s,TS_SET_MIN);
        else if(SET_HIT(476,130,142) && s->variable)gallery_sets_input(s,TS_SET_MAX);
        else if(SET_HIT(328,158,142))q->pin_first=!q->pin_first;
        else if(SET_HIT(476,158,142))q->pin_last=!q->pin_last;
        else if(SET_HIT(328,192,142))q->allow_repeats=!q->allow_repeats;
        else if(SET_HIT(476,192,142))generate=1;
        else if(SET_HIT(154,294,290) && !g->preview)return collect_panel_open(ui,g);
        else if(SET_HIT(154,294,142) && g->preview)gallery_sets_input(s,TS_SET_KEEP);
        else if(SET_HIT(302,294,142) && g->preview)select=g->set_index;
        else if(SET_HIT(450,294,168)){s->open=0;return 1;}
        else return 1;
#undef SET_HIT
    }
    if(device)SDL_LockAudioDevice(device);
    if(stop)ts_gallery_sequence_stop(g);
    if(generate) {
        TsGalleryShuffle spec=*q;
        if(!s->variable)spec.max_fade=spec.min_fade;
        if(!s->seed)s->seed=SDL_GetTicks();
        s->seed=s->seed*1664525u+1013904223u;
        if(g->player.running || g->outgoing>=0 || ui->file_busy) {
            ok=0;snprintf(status,n,"STOP PLAYBACK AND FINISH THE CURRENT OPERATION FIRST");
        } else {
            /* Canvas edits are owned by this thread. Never hold an audio lock
               across the marker search or its scratch allocation. */
            TsGallerySequence plan;
            if(device)SDL_UnlockAudioDevice(device);
            ok=ts_gallery_shuffle_plan(g,&spec,s->seed,&plan,status,n);
            if(device)SDL_LockAudioDevice(device);
            if(ok)ok=ts_gallery_shuffle_preview(g,&plan,status,n);
        }
        if(ok) {
            reset=1;s->preview_target=spec.seconds;
            double delta=ts_gallery_duration(g,&g->sequence)-spec.seconds;
            if(fabs(delta)>1e-6)
                snprintf(status,n,"CLOSEST FOUND / %.3f S %s TARGET / CHECK BEFORE KEEPING",fabs(delta),delta>0?"OVER":"UNDER");
            else snprintf(status,n,"PREVIEW ONLY / AUDITION, SHUFFLE AGAIN OR KEEP AS A NEW SET");
        }
    } else if(select>=0) {
        changed=select!=g->set_index;
        ok=ts_gallery_set_select(g,select,status,n);
        if(ok){reset=1;snprintf(status,n,"READY / %.47s",g->sets[select].name);}
    } else if(save || remove) {
        if(remove)ok=ts_gallery_set_delete(g,status,n);
        else if(save==TS_SET_RENAME)ok=ts_gallery_set_rename(g,s->input,status,n);
        else ok=ts_gallery_set_keep(g,s->input,status,n);
        if(ok) {
            changed=1;reset=save!=TS_SET_RENAME;
            s->edit=0;
            snprintf(status,n,"%.47s / SAVE PROJECT TO WRITE CHANGES",g->sets[g->set_index].name);
        }
    }
    if(ok && changed)ui->project_modified=1;
    if(reset) {
        s->page=g->set_index/TS_SET_ROWS;
        ui->gallery_sequence_page=ui->gallery_sequence_selected=0;
    }
    mosaic_gallery_snapshot(ui,g);
    if(device)SDL_UnlockAudioDevice(device);
    if(ok && save)SDL_StopTextInput();
    return 1;
}
