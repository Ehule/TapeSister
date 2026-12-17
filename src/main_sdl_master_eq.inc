/* Caller holds the device lock. Live curves are audio-owned during a sweep. */
static void master_eq_snapshot(AudioState *audio,TsUiState *ui)
{
    const TsMasterEq *eq=&audio->sister.master_eq;
    ui->config.master_eq=eq->live;ui->config.eq_morph=eq->morph;
    ui->eq_morph_running=eq->morph_running;ui->eq_morph_reverse=eq->morph_reverse;
    ui->eq_morph_position=eq->morph_position;
    ui->eq_morph_selected=eq->morph_selected;ui->eq_morph_editing=eq->morph_editing;
}
static void master_eq_commit(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui)
{
    ts_master_eq_sanitize(&ui->config.master_eq);
    if(effect_eq_handling)return; /* The owning insert publishes after the event. */
    if(device)SDL_LockAudioDevice(device);
    ts_master_eq_set(canvas_eq_handling?&audio->canvas_eq:&audio->sister.master_eq,&ui->config.master_eq);
    if(!canvas_eq_handling && !effect_eq_handling) {
        master_eq_snapshot(audio,ui);
        ts_ui_eq_morph_status(ui,ui->status,sizeof(ui->status));
    }
    if(device)SDL_UnlockAudioDevice(device);
}
static int master_eq_midi_band(const char *target,int *band,int *control)
{
    char trailing;
    return sscanf(target,"main.eq.band.%d.%d%c",band,control,&trailing)==2 &&
        *band>=1 && *band<=TS_MASTER_EQ_BANDS && *control>=0 && *control<=2;
}
static int master_eq_midi_program(const char *target)
{
    int dial;char extra;
    if(sscanf(target,"main.eq.program.%d%c",&dial,&extra)==1 && dial>=0 && dial<TS_PROGRAM_COUNT)return dial;
    return -1;
}
static void master_eq_open(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui)
{
    if(device)SDL_LockAudioDevice(device);
    master_eq_snapshot(audio,ui);
    if(device)SDL_UnlockAudioDevice(device);
    ui->master_eq_rate=audio->output_rate>0?(unsigned)audio->output_rate:48000;
    ui->master_eq_open=1;ui->master_eq_probe_x=0;ui->master_eq_drag=0;ui->master_eq_reset_pending=0;
    ui->master_eq_presets_open=0;
    snprintf(ui->status,sizeof(ui->status),"MASTER EQ: ROOM / SYSTEM CORRECTION - LIMITER FOLLOWS EQ");
}
static void master_eq_spectrum_tick(AudioState *audio,TsUiState *ui,int visible,Uint32 now)
{
    TsEqSpectrum *s=&audio->sister.eq_spectrum;
    int enabled=!ui->canvas_eq_open && visible && ts_ui_master_eq_visible(ui) && !ui->master_eq_spectrum_off;
    unsigned was_enabled=atomic_load_explicit(&s->request,memory_order_relaxed)&1u;
    unsigned rate=audio->output_rate>0?(unsigned)audio->output_rate:48000;
    if(!ui->canvas_eq_open)ui->master_eq_rate=rate;
    ts_eq_spectrum_enable(s,enabled);
    if(!enabled && !was_enabled && !ui->master_eq_spectrum.valid)return;
    Uint32 elapsed=now-ui->master_eq_spectrum_tick;
    if(!enabled || !was_enabled || ui->master_eq_spectrum.rate!=rate || elapsed>=100) {
        if(!was_enabled)ts_eq_spectrum_clear(&ui->master_eq_spectrum,rate);
        ts_eq_spectrum_poll(s,&ui->master_eq_spectrum,rate,elapsed/1000.f);
        ui->master_eq_spectrum_tick=now;
    }
}
enum { PROGRAM_EQ_DRAG_FIRST=7 };
static void program_eq_edit(TsUiState *ui,int control,int x,int button,double wheel,int down)
{
    TsMasterEqControls *c=&ui->config.master_eq;
    int count=ts_program_eq_detents(control);
    float value=c->program[control];
    if(wheel) {
        float step=count?1.0f:(SDL_GetModState()&KMOD_SHIFT)?.1f:.5f;
        value+=step*(float)(count?(wheel>0?1:-1):wheel);
    } else if(count) {
        if(down && (button==SDL_BUTTON_LEFT || button==SDL_BUTTON_RIGHT))
            value=(int)(value+count+(button==SDL_BUTTON_LEFT?1:-1))%count;
    } else if(down && button==SDL_BUTTON_RIGHT)value=0;
    else if((down && button==SDL_BUTTON_LEFT) || ui->master_eq_drag==PROGRAM_EQ_DRAG_FIRST+control) {
        TsUiRect r=ts_ui_program_eq_rect(control);
        ui->master_eq_drag=PROGRAM_EQ_DRAG_FIRST+control;
        value=10.f*(x-r.x)/(r.w-1);
    }
    ts_program_eq_set(c,control,value);
}
static int master_eq_event(const SDL_Event *event,SDL_Window *window,
    SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,SisterWindow *sister)
{
    Uint32 id=event->type==SDL_KEYDOWN || event->type==SDL_KEYUP?event->key.windowID:
        event->type==SDL_MOUSEWHEEL?event->wheel.windowID:
        event->type==SDL_MOUSEMOTION?event->motion.windowID:
        event->type==SDL_WINDOWEVENT?event->window.windowID:event->button.windowID;
    if(event->type==SDL_WINDOWEVENT && id==SDL_GetWindowID(window) && event->window.event==SDL_WINDOWEVENT_LEAVE)ui->master_eq_probe_x=0;
    if(event->type==SDL_WINDOWEVENT && event->window.event==SDL_WINDOWEVENT_FOCUS_LOST) {
        ui->master_eq_drag=0;return 0;
    }
    int x=-1,y=-1,button=0;
    double wheel=0;
    if(event->type==SDL_MOUSEBUTTONDOWN || event->type==SDL_MOUSEBUTTONUP) {
        if(id==SDL_GetWindowID(window))logical_mouse(window,event->button.x,event->button.y,&x,&y);
        else if(sister->window && id==sister->window_id && event->type==SDL_MOUSEBUTTONDOWN &&
                event->button.button==SDL_BUTTON_LEFT && !ui->midi_learn_active &&
                !ui_blocking_dialog_open_except_fm(ui) && !ui->fm_bank_choice_open &&
                !ui->fm_full_choice_open && sister_event_mouse(sister->window,event->button.x,event->button.y,&x,&y)) {
            TsSisterUiHit hit=ts_sister_ui_hit_test_model(&sister->model,x,y);
            if(hit.action==TS_SISTER_UI_ACTION_LIMITER_TOGGLE) {
                eq_editor_open(device,audio,ui,-1,0,0,id);return 1;
            }
        }
        button=event->button.button;
    }
    if(id!=SDL_GetWindowID(window))return 0;
    if(!ui->master_eq_open) {
        if(ui->tracker_open && ui->tracker_expanded)return 0;
        if(event->type==SDL_MOUSEBUTTONDOWN && button==SDL_BUTTON_LEFT &&
           ts_ui_master_limiter_contains(x,y) && !ui->midi_learn_active &&
           !ui_blocking_dialog_open_except_fm(ui) && !ui->fm_bank_choice_open && !ui->fm_full_choice_open) {
            eq_editor_open(device,audio,ui,-1,0,0,id);return 1;
        }
        return 0;
    }
    /* Real confirmations/browsers keep ownership, including keyboard entry. */
    if(ui_blocking_dialog_open_except_workspaces(ui) || ui->portal.open ||
       ui->fm_bank_choice_open || ui->fm_full_choice_open) {
        ui->master_eq_open=0;ui->master_eq_drag=0;return 0;
    }
    if(event->type==SDL_KEYUP)return 0; /* Never swallow release of a manual note. */
    if(event->type==SDL_KEYDOWN) {
        SDL_Keycode key=event->key.keysym.sym;
        if(ui->midi_learn_active)return 0;
        if(key==SDLK_ESCAPE) {
            if(ui->master_eq_presets_open)ui->master_eq_presets_open=0;
            else ui->master_eq_open=0;
            ui->master_eq_drag=0;return 1;
        }
        if(key==SDLK_TAB || key==SDLK_BACKQUOTE){ui->master_eq_open=0;return 0;}
        if(key==SDLK_SPACE){if(!event->key.repeat)stop_all(device,audio,ui);return 1;}
        if(event->key.keysym.mod&(KMOD_CTRL|KMOD_ALT|KMOD_GUI))return 0;
        if(note_for_key(key)>=0 || (key>=SDLK_F1 && key<=SDLK_F8))return 0;
        return 1;
    }
    if(event->type==SDL_MOUSEBUTTONUP) {
        ui->master_eq_drag=0;
        /* Deliver any note release that began before this panel opened. */
        if(ui->mouse_note>=0)return 0;
        return 1;
    }
    if(event->type==SDL_MOUSEMOTION) {
        if(!(event->motion.state&SDL_BUTTON_LMASK))ui->master_eq_drag=0;
        logical_mouse(window,event->motion.x,event->motion.y,&x,&y);
        ui->master_eq_probe_x=x>=44 && x<596 && y>=79 && y<=(ui->canvas_eq_open?233:201)?x:0;
    } else if(event->type==SDL_MOUSEWHEEL) {
        int rx,ry;wheel_event_mouse(event,&rx,&ry);logical_mouse(window,rx,ry,&x,&y);
        wheel=wheel_event_delta(event,0);
    } else if(event->type!=SDL_MOUSEBUTTONDOWN)return 0;
    if(!canvas_eq_handling && !effect_eq_handling) {
        if(device)SDL_LockAudioDevice(device);
        master_eq_snapshot(audio,ui);
        if(device)SDL_UnlockAudioDevice(device);
    }
    if(ui->midi_learn_active)ui->master_eq_presets_open=0;
    if(ui->master_eq_presets_open) {
        if(event->type==SDL_MOUSEBUTTONDOWN) {
            int preset=ts_ui_master_eq_preset_at(x,y);
            if(button==SDL_BUTTON_LEFT && preset>=0) {
                TsMasterEqControls shape;
                ts_master_eq_preset(&shape,preset);
                memcpy(ui->config.master_eq.band,shape.band,sizeof(shape.band));
                ui->config.master_eq.enabled=1;
                ui->config.master_eq.solo_band=0;
                master_eq_commit(device,audio,ui);
                snprintf(ui->status,sizeof(ui->status),"EQ PRESET: %s - ADJUST BANDS TO TASTE",ts_master_eq_preset_name(preset));
            }
            ui->master_eq_presets_open=0;ui->master_eq_drag=0;ui->master_eq_reset_pending=0;
        }
        return 1;
    }
    if(event->type==SDL_MOUSEBUTTONDOWN && y<32) {
        if(ts_ui_master_limiter_contains(x,y)){ui->master_eq_open=0;return 1;}
        ui->master_eq_open=0;return 0;
    }
    if(y>=382 && !ui->master_eq_drag)return 0; /* Global file recorder remains visible. */
    int node=ts_ui_master_eq_node(ui,x,y),control=ts_ui_master_eq_control(x,y);
    TsMasterEqControls *curve=&ui->config.master_eq;
    int program=curve->mode==TS_EQ_PROGRAM;
    int selected=-1;
    if(!program && event->type==SDL_MOUSEBUTTONDOWN && y>=252 && y<276 && x>=20 && x<448 &&
       (x-20)%88<76)selected=(x-20)/88;
    if(selected>=0 && selected<TS_MASTER_EQ_BANDS) {
        ui->master_eq_reset_pending=0;
        if(ui->midi_learn_active)ui->master_eq_band=selected;
        else if(button==SDL_BUTTON_LEFT) {
            TsMasterEqControls *eq=&ui->config.master_eq;
            if(SDL_GetModState()&KMOD_CTRL)eq->solo_band=eq->solo_band==selected+1?0:selected+1;
            else ts_master_eq_toggle_band(eq,selected);
            master_eq_commit(device,audio,ui);
        }
        return 1;
    }
    if(ui->midi_learn_active) {
        if(event->type==SDL_MOUSEBUTTONDOWN) {
            if(node>=0){ui->master_eq_band=node;return 1;}
            char target[TS_MIDI_TARGET_ID_MAX]={0};
            ts_ui_master_eq_midi_target(ui,x,y,target,sizeof(target));midi_learn_click(ui,sister,target);
        }
        return 1;
    }
    if(!canvas_eq_handling && event->type==SDL_MOUSEBUTTONDOWN && button==SDL_BUTTON_LEFT &&
       x>=128 && x<216 && y>=44 && y<68) {
        curve->mode=program?TS_EQ_FIVE_BAND:TS_EQ_PROGRAM;
        ui->master_eq_drag=ui->master_eq_reset_pending=0;
        master_eq_commit(device,audio,ui);
        return 1;
    }
    if(program) {
        int dragging=ui->master_eq_drag>=PROGRAM_EQ_DRAG_FIRST;
        int id=dragging?ui->master_eq_drag-PROGRAM_EQ_DRAG_FIRST:ts_ui_program_eq_control(x,y);
        if((dragging || (ui->master_eq_drag==0 && y>=250 && y<331))) {
            if(id>=0 && id<TS_PROGRAM_COUNT && (dragging || wheel || event->type==SDL_MOUSEBUTTONDOWN)) {
                float previous=curve->program[id];
                program_eq_edit(ui,id,x,button,wheel,event->type==SDL_MOUSEBUTTONDOWN);
                if(previous!=curve->program[id])master_eq_commit(device,audio,ui);
            }
            ui->master_eq_reset_pending=0;
            return 1;
        }
    }
    if(!canvas_eq_handling && !effect_eq_handling && (ui->master_eq_drag==6 || (y>=220 && y<250))) {
        if(device)SDL_LockAudioDevice(device);
        TsMasterEq *eq=&audio->sister.master_eq;
        int left=event->type==SDL_MOUSEBUTTONDOWN && button==SDL_BUTTON_LEFT;
        int down=event->type==SDL_MOUSEBUTTONDOWN;
        int state=x>=20 && x<82?0:x>=116 && x<178?1:-1;
        char message[160]="";
        if(down && state>=0) {
            ui->master_eq_reset_pending=0;
            if(button==SDL_BUTTON_MIDDLE) {
                ts_master_eq_morph_clear(eq,state);
                snprintf(message,sizeof(message),"%c CLEARED / EMPTY / LIVE CURVE AND OTHER CAPTURE KEPT",'A'+state);
            } else if(button==SDL_BUTTON_RIGHT)ts_master_eq_morph_recall(eq,state);
            else if(left) {
                if(eq->morph_running)snprintf(message,sizeof(message),"RUNNING / RIGHT-CLICK CAP TO EDIT / STOP BEFORE SAVING");
                else {
                    ts_master_eq_morph_capture(eq,state);
                    snprintf(message,sizeof(message),"CAPTURED %c / EQ SETTINGS SAVED",'A'+state);
                }
            }
        } else if(left) {
            ui->master_eq_reset_pending=0;
            if(x>=88 && x<110)ts_master_eq_morph_recall(eq,0);
            else if(x>=184 && x<206)ts_master_eq_morph_recall(eq,1);
            else if(x>=220 && x<362) {
                ui->master_eq_drag=6;
                ui->eq_morph_drag_max=fmax(eq->morph.seconds,ui->config.eq_morph_max_seconds);
            }
            else if(x>=370 && x<438)eq->morph.loop=!eq->morph.loop;
            else if(x>=444 && x<514) {
                if(!ts_master_eq_morph_start(eq))snprintf(message,sizeof(message),"%s",
                    eq->morph.captured!=3?"WAIT / CAPTURE A AND B BEFORE PLAY":"WAIT / AUDIO DEVICE NOT READY");
            }
            else if(x>=520 && x<568)ts_master_eq_morph_stop(eq);
        }
        /* The INI limit expands the control. A longer recalled project remains
           editable without silently shortening its saved transition. */
        double maximum=ui->master_eq_drag==6?ui->eq_morph_drag_max:fmax(eq->morph.seconds,ui->config.eq_morph_max_seconds);
        maximum=fmax(1,fmin(TS_EQ_MORPH_MAX_SECONDS,maximum));
        if(ui->master_eq_drag==6 && (left || event->type==SDL_MOUSEMOTION)) {
            double n=fmax(0,fmin(1,(x-220)/142.0));
            eq->morph.seconds=TS_EQ_MORPH_MIN_SECONDS*pow(maximum/TS_EQ_MORPH_MIN_SECONDS,n);
        } else if(wheel && x>=220 && x<362) {
            eq->morph.seconds=fmax(TS_EQ_MORPH_MIN_SECONDS,fmin(maximum,
                eq->morph.seconds+wheel*((SDL_GetModState()&KMOD_SHIFT)?.1:1)));
        } else if(event->type==SDL_MOUSEBUTTONDOWN && button==SDL_BUTTON_RIGHT && x>=220 && x<362)
            eq->morph.seconds=fmin(maximum,TS_EQ_MORPH_DEFAULT_MAX_SECONDS);
        master_eq_snapshot(audio,ui);
        if(device)SDL_UnlockAudioDevice(device);
        if(down || wheel) {
            if(message[0])snprintf(ui->status,sizeof(ui->status),"%s",message);
            else if(ui->eq_morph_running)snprintf(ui->status,sizeof(ui->status),"EQ TIMER RUNNING / STOP HOLDS CURVE");
            else ts_ui_eq_morph_status(ui,ui->status,sizeof(ui->status));
            ui->performance_tooltip[0]=0;
        }
        return 1;
    }
    TsEqBand *b=&ui->config.master_eq.band[ui->master_eq_band];
    unsigned rate=ui->master_eq_rate;int changed=0;
    int fine=(SDL_GetModState()&KMOD_SHIFT)!=0;
    if(event->type==SDL_MOUSEBUTTONDOWN) {
        if(y>=44 && y<68) {
            if(x>=224 && x<302 && button==SDL_BUTTON_LEFT) {
                if(program) {
                    for(int i=TS_PROGRAM_LOW_BOOST;i<=TS_PROGRAM_HIGH_ATTEN;++i)curve->program[i]=0;
                    curve->enabled=1;
                    ui->master_eq_reset_pending=0;
                    master_eq_commit(device,audio,ui);
                    return 1;
                }
                ui->master_eq_presets_open=1;ui->master_eq_drag=0;ui->master_eq_reset_pending=0;return 1;
            }
            if(x>=312 && x<388 && button==SDL_BUTTON_LEFT) {
                ui->master_eq_spectrum_off=!ui->master_eq_spectrum_off;
                ui->master_eq_reset_pending=0;return 1;
            }
            if(x>=596){ui->master_eq_open=0;ui->master_eq_drag=0;return 1;}
            if(x>=484 && x<580) {
                if(ui->master_eq_reset_pending) {
                    TsMasterEqControls flat;
                    ts_master_eq_default(&flat);
                    if(program)memcpy(curve->program,flat.program,sizeof(curve->program));
                    else {memcpy(curve->band,flat.band,sizeof(curve->band));curve->solo_band=0;}
                    curve->enabled=0;
                    changed=1;ui->master_eq_reset_pending=0;
                }
                else ui->master_eq_reset_pending=1;
                if(changed)master_eq_commit(device,audio,ui);
                return 1;
            }
            if(x>=396 && x<474){ui->config.master_eq.enabled=!ui->config.master_eq.enabled;changed=1;}
        }
        ui->master_eq_reset_pending=0;
        if(node>=0) {
            ui->master_eq_band=node;b=&ui->config.master_eq.band[node];
            if(button==SDL_BUTTON_RIGHT){b->gain_db=0;changed=1;}
            else if(button==SDL_BUTTON_MIDDLE){ts_master_eq_toggle_band(&ui->config.master_eq,node);changed=1;}
            else if(button==SDL_BUTTON_LEFT)ui->master_eq_drag=4;
        } else if(y>=278 && y<299) {
            if(x>=90 && x<202){b->type=(b->type+(button==SDL_BUTTON_RIGHT?TS_EQ_TYPE_COUNT-1:1))%TS_EQ_TYPE_COUNT;changed=1;}
        } else if(control>=0) {
            if(control!=1 || ts_master_eq_has_gain(b->type)) {
                if(button==SDL_BUTTON_RIGHT) {
                    TsMasterEqControls flat;ts_master_eq_default(&flat);
                    float n=ts_master_eq_normalized(&flat.band[ui->master_eq_band],control,rate);
                    ts_master_eq_set_normalized(b,control,n,rate);changed=1;
                } else if(button==SDL_BUTTON_LEFT)ui->master_eq_drag=control+1;
            }
        } else if(!effect_eq_handling && y>=337 && y<367) {
            if(x>=20 && x<124)set_output_limiter_enabled(device,audio,ui,sister,!audio->sister.limiter.enabled);
            else if(x>=328 && x<510)ui->master_eq_drag=5;
        }
    }
    if(wheel) {
        ui->master_eq_reset_pending=0;
        if(node>=0){ui->master_eq_band=node;b=&ui->config.master_eq.band[node];control=2;}
        if(control>=0 && (control!=1 || ts_master_eq_has_gain(b->type))) {
            if(control==0)b->frequency*=powf(2,wheel*(fine?.01f:.05f));
            else if(control==1)b->gain_db+=wheel*(fine?.1f:.5f);
            else b->q*=powf(2,wheel*(fine?.02f:.1f));
            b->frequency=fminf(b->frequency,ts_master_eq_max_hz(rate));changed=1;
        }
    }
    if(ui->master_eq_drag && (event->type==SDL_MOUSEMOTION || event->type==SDL_MOUSEBUTTONDOWN)) {
        int d=ui->master_eq_drag;
        if(d==4) {
            if(event->type==SDL_MOUSEMOTION) {
                /* Convert relative motion to logical pixels for high-DPI windows. */
                int ww,wh;SDL_GetWindowSize(window,&ww,&wh);
                double dx=event->motion.xrel*TS_UI_WIDTH/fmax(1,ww)/551*(fine?.15:1);
                double frequency=b->frequency*pow(.5*rate/TS_EQ_GRAPH_MIN_HZ,dx);
                b->frequency=(float)fmax(20,fmin(ts_master_eq_max_hz(rate),frequency));
                if(ts_master_eq_has_gain(b->type))b->gain_db-=event->motion.yrel*TS_UI_HEIGHT/fmaxf(1,wh)/(canvas_eq_handling?4.5f:3.5f)*(fine?.15f:1);
                changed=1;
            }
        } else if(d==5)set_master_output_gain(device,audio,ui,sister,(x-328)/182.f);
        else {ts_master_eq_set_normalized(b,d-1,(x-(20+(d-1)*204))/188.f,rate);changed=1;}
    }
    if(changed)master_eq_commit(device,audio,ui);
    return 1;
}
