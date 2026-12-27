/* The city runs at one game minute per real second. Holding the hour
   freezes shifts and the forecast, never the rain, voices or recorder. */
static void set_clock(Market *m,int clock)
{
    Weather *s=&m->weather;
    int before=sky_at(m->player.clock),now=sky_at(clock);
    m->player.clock=clock;
    if(before!=now){
        s->bolt=0;s->thunder=now==SKY_STORM?1.45f:0;
        if(now==SKY_STORM)weather_note(s,"THE GRID IS SINGING   /   Y  FIND THE THREE VOICES");
        else if(before==SKY_STORM)weather_note(s,"THE STORM PASSED   /   YOUR TAPES ARE SAFE");
    }
    if(now!=SKY_STORM)s->playing=0;
}
static void weather_tick(Market *m,float dt)
{
    Weather *s=&m->weather;
    Walker *p=&m->player;
    s->flash=fmaxf(0,s->flash-dt);
    s->grace=fmaxf(0,s->grace-dt);
    if(!s->hold && !s->page && !p->talk && !m->east.page && !m->score.page &&
       !m->help && !m->map && !m->materials.picking && !s->grace){
        s->fraction+=dt;
        if(s->fraction>=1){
            s->fraction-=1;
            set_clock(m,(p->clock+1)%FORECAST);
        }
    }
    if(sky_at(p->clock)==SKY_STORM && !m->score.page && !m->east.page && !s->page){
        s->thunder-=dt;
        if(s->thunder<=0){
            s->bolt=1;
            s->strike++;
            s->thunder=7.f+(float)(pattern(s->strike)%73)*.1f;
        }
    }
    s->bolt=fmaxf(0,s->bolt-dt*1.8f);
    if(p->room || !in_court(p) || p->driver || m->east.show)s->playing=0;
}
static void weather_page(Market *m,int open)
{
    Weather *s=&m->weather;
    release_orbit(m);memset(m->keys,0,sizeof m->keys);
    s->page=open;s->flash=0;m->map=0;
}
static void weather_wait(Market *m,int clock)
{
    Weather *s=&m->weather;
    s->fraction=0;s->grace=6;set_clock(m,clock);
    s->flash=0;
    weather_io(s,&m->player,1);
}
static void weather_menu_key(Market *m,int k)
{
    Weather *s=&m->weather;
    Walker *p=&m->player;
    int h=p->clock/60%24;
    if(k==SDL_SCANCODE_ESCAPE || k==SDL_SCANCODE_Y){weather_page(m,0);return;}
    if(k==SDL_SCANCODE_T){weather_wait(m,next_front(p->clock,1));return;}
    if(k==SDL_SCANCODE_F){weather_wait(m,next_front(p->clock,0));return;}
    if(k==SDL_SCANCODE_D){
        int target=h<6?6:h<12?12:h<18?18:h<22?22:30;
        weather_wait(m,((p->clock/60-h+target)*60)%FORECAST);return;
    }
    if(k==SDL_SCANCODE_P || k==SDL_SCANCODE_A){
        if(k==SDL_SCANCODE_P)s->hold^=1;
        else s->quiet^=1;
        weather_io(s,p,1);return;
    }
    if(k==SDL_SCANCODE_LEFT || k==SDL_SCANCODE_RIGHT){
        for(int i=0;i<STORM_PARTS && s->heard;i++){
            s->lead=(s->lead+(k==SDL_SCANCODE_LEFT?2:1))%STORM_PARTS;
            if(s->heard&(1<<s->lead))break;
        }
        weather_io(s,p,1);return;
    }
    if(k==SDL_SCANCODE_RETURN && s->playing){weather_page(m,0);return;}
    int id=east_shortcut(k);
    if(k==SDL_SCANCODE_RETURN){
        if(sky_at(p->clock)!=SKY_STORM){weather_wait(m,next_front(p->clock,1));return;}
        id=storm_next(s);
    }
    if(id>=0){
        if(!east_travel(m,id))weather_note(s,p->driver?"STEP OUT OF THE VAN FIRST":"MOVE THE PARKED VAN FIRST");
        else{
            weather_page(m,0);
            if(sky_at(p->clock)==SKY_STORM && (voice_of(id)>=0 || (id==9 && s->heard==STORM_FULL)))
                weather_note(s,id==9?"K  PLAY THE STORM   /   F2  RECORD":"K  CATCH A SIGNAL   /   E  TALK");
        }
    }
}
static void catch_storm(Market *m)
{
    Walker *p=&m->player;
    Weather *s=&m->weather;
    if(sky_at(p->clock)!=SKY_STORM){weather_note(s,"Y THEN T   /   WAIT FOR THUNDER");return;}
    int who=east_near(p),part=voice_of(who);
    if(s->playing){
        s->playing=0;weather_note(s,"STORM MIX STOPPED   /   K  REPLAY AT THE RING");return;
    }
    if(part>=0){
        s->heard|=1<<part;s->lead=part;
        char line[72];
        snprintf(line,sizeof line,"%s   /   %d OF 3   /   Y  NEXT STOP",circuit_voice[part].name,bit_count(s->heard));
        weather_note(s,line);weather_io(s,p,1);
    }else if(who==EAST_COURT && s->heard==STORM_FULL){
        s->playing=1;m->east.show=0;
        weather_note(s,s->quiet?"Y THEN A   /   TURN ON THE STORM MIX":"THE LEAKING SKY   /   Y  CHANGE LEAD   F2  RECORD");
    }else if(s->heard==STORM_FULL)weather_note(s,"Y THEN 0   /   PLAY AT ECHO COURT");
    else{
        char text[64];int i=storm_next(s);
        snprintf(text,sizeof text,"FIND %s AT %s   /   Y  TRAM",east_name(i),appointment(p->clock,i).place);
        weather_note(s,text);
    }
}
static int weather_event(Market *m,const SDL_Event *ev)
{
    Weather *s=&m->weather;
    Walker *p=&m->player;
    if(s->page){
        if(ev->type==SDL_MOUSEMOTION)return ev->motion.windowID==m->id;
        if(ev->type==SDL_MOUSEBUTTONDOWN || ev->type==SDL_MOUSEBUTTONUP)return ev->button.windowID==m->id;
        if(ev->type==SDL_MOUSEWHEEL)return ev->wheel.windowID==m->id;
    }
    if((ev->type!=SDL_KEYDOWN && ev->type!=SDL_KEYUP) || ev->key.windowID!=m->id)return 0;
    int k=ev->key.keysym.scancode,down=ev->type==SDL_KEYDOWN;
    if(k==SDL_SCANCODE_LSHIFT || k==SDL_SCANCODE_RSHIFT){
        if(!down)s->changed=0;
    }
    if(!down && (k==SDL_SCANCODE_LCTRL || k==SDL_SCANCODE_RCTRL))m->keys[k]=0;
    if(!s->page && (m->score.page || p->talk || m->east.page || m->help || m->materials.picking))return 0;
    if(!m->map && k>=SDL_SCANCODE_1 && k<=SDL_SCANCODE_4 && ((ev->key.keysym.mod&KMOD_SHIFT) ||
       m->keys[SDL_SCANCODE_LSHIFT] || m->keys[SDL_SCANCODE_RSHIFT])){
        if(down && !ev->key.repeat){
            p->pace=k-SDL_SCANCODE_1;s->changed=1;
            weather_io(s,p,1);
            char line[64];snprintf(line,sizeof line,"PACE %d   /   %s   /   %.2F M/S",p->pace+1,
                pace_names[p->pace],speeds[p->pace]);weather_note(s,line);
        }
        return 1;
    }
    if(s->page){
        if(k==SDL_SCANCODE_LSHIFT || k==SDL_SCANCODE_RSHIFT){m->keys[k]=(Uint8)down;return 1;}
        if(k==SDL_SCANCODE_SPACE || k==SDL_SCANCODE_BACKSPACE ||
           (k>=SDL_SCANCODE_F1 && k<=SDL_SCANCODE_F12) || k==SDL_SCANCODE_M)return 0;
        if(down && !ev->key.repeat)weather_menu_key(m,k);
        return 1;
    }
    if(k==SDL_SCANCODE_Y){
        if(down && !ev->key.repeat)weather_page(m,1);
        return 1;
    }
    if(m->map)return 0;
    if(!p->room && !p->driver && k==SDL_SCANCODE_K){
        if(down && !ev->key.repeat)catch_storm(m);
        return 1;
    }
    if(k==SDL_SCANCODE_LCTRL || k==SDL_SCANCODE_RCTRL){
        m->keys[k]=(Uint8)down;return 1;
    }
    return 0;
}
static int movement_modifier(const Market *m)
{
    const Uint8 *k=m->keys;
    int shift=k[SDL_SCANCODE_LSHIFT] || k[SDL_SCANCODE_RSHIFT];
    if(m->player.driver)return shift;
    if(k[SDL_SCANCODE_LCTRL] || k[SDL_SCANCODE_RCTRL])return -1;
    return shift && !m->weather.changed;
}
