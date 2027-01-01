static void east_note(East *e,const char *s)
{
    SDL_strlcpy(e->message,s,sizeof e->message);e->flash=3.4f;
}
static void east_page(Market *m,int page)
{
    release_orbit(m);memset(m->keys,0,sizeof m->keys);
    m->east.page=page;m->east.flash=0;m->map=0;
}
static int east_travel(Market *m,int id)
{
    Walker *p=&m->player;
    if(p->driver)return 0;
    float x,z;east_stop(p,id,&x,&z);
    Walker trial=*p;trial.room=trial.auto_walk=trial.running=0;
    trial.angle=trial.step=trial.coast=0;
    /* Approach from the south and face the contact. Never place a traveller
       in a parked vehicle or inside a neighbouring interaction radius. */
    for(int j=0;j<6;j++)for(int k=0;k<9;k++){
        trial.x=x+(id<6?1.4f:id<9?-.7f:0)+(k%2?1:-1)*((k+1)/2)*.38f;
        trial.z=z-(id==EAST_COURT?1.6f:id<6?1.94f:2.92f)+j*.33f;
        if(!clear_at(&trial,trial.x,trial.z,.36f) || east_near(&trial)!=id ||
           (nearby(&trial)>=0 && !trial.held))continue;
        *p=trial;carry_along(p);
        m->east.show=0;m->weather.playing=0;m->weather.grace=5;
        east_page(m,EAST_OUTSIDE);m->journey++;threshold(m);
        return 1;
    }
    return 0;
}
static void east_use(Market *m,int id)
{
    East *e=&m->east;
    Walker *p=&m->player;
    p->auto_walk=0;
    if(id==EAST_COURT){
        if(e->save.live==EAST_ALL){
            e->show=!e->show;
            if(e->show){e->save.played=1;east_save(e);}
            east_note(e,e->show?"THE RETURN   /   SIX SOUNDS IN ORBIT":"THE COURT IS STILL   /   E  PLAY AGAIN");
        }else east_page(m,EAST_GUIDE);
    }else if(id<6){
        e->who=id;e->following=e->hall=east_faces[id].line;
        e->choice=(e->save.loaded>>halls[e->hall].pair[0])&1;
        east_page(m,EAST_VISITOR);
        if(!(e->save.met&(1<<id))){e->save.met|=1<<id;east_save(e);}
    }else{
        int h=id-6;e->following=h;
        const EastHall *hall=&halls[h];
        int i=p->held-1;
        char line[64];
        if(i>=0 && (hall_mask(h)&(1<<i)) && !(e->save.loaded&(1<<i))){
            east_dock(p,i);p->held=0;
            e->save.loaded|=1<<i;east_save(e);
            int next=hall->pair[i==hall->pair[0]];
            if(east_ready(e,h))east_note(e,"BOTH INPUTS LIVE   /   E  ENTER WAREHOUSE");
            else{
                snprintf(line,sizeof line,"%s IN   /   ASK %s FOR %s",objects[i].name,
                    east_faces[hall->keeper].name,objects[next].name);
                east_note(e,line);
            }
        }else if(east_ready(e,h)){
            e->hall=h;
            if(!e->deck[h].pos.player)east_start(&e->deck[h],h);
            east_page(m,EAST_FLOOR);
        }else{
            if(i>=0)snprintf(line,sizeof line,"TAKE %s TO %s   /   L  MAP",objects[i].name,halls[east_line(i)].name);
            else snprintf(line,sizeof line,"ASK %s FOR %s AND %s   /   L  MAP",east_faces[hall->keeper].name,
                objects[hall->pair[0]].name,objects[hall->pair[1]].name);
            east_note(e,line);
        }
    }
}
static void east_talk(Market *m,int k)
{
    East *e=&m->east;
    const EastHall *hall=&halls[e->hall];
    Walker *p=&m->player;
    int keeper=e->who==hall->keeper;
    if(keeper && (k==SDL_SCANCODE_LEFT || k==SDL_SCANCODE_RIGHT ||
                  k==SDL_SCANCODE_A || k==SDL_SCANCODE_D)){
        e->choice^=1;e->flash=0;return;
    }
    if(k!=SDL_SCANCODE_RETURN && k!=SDL_SCANCODE_E)return;
    if(!keeper){east_page(m,EAST_GUIDE);return;}
    int i=hall->pair[e->choice];
    if(e->save.loaded&(1<<i)){
        if(east_ready(e,e->hall))east_page(m,EAST_GUIDE);
        else{e->choice^=1;east_note(e,"ALREADY AT THE DOOR   /   TRY THIS INPUT");}
    }else if(p->held && p->held!=i+1)east_note(e,"HANDS FULL   /   ESC THEN Q TO SET IT DOWN");
    else{
        hold_tile(p,i);
        east_page(m,EAST_OUTSIDE);
        char msg[64];snprintf(msg,sizeof msg,"CARRYING %s   /   L THEN ENTER TO %s",objects[i].name,hall->name);
        east_note(e,msg);
    }
}
static void east_play(Market *m,int k)
{
    East *e=&m->east;
    int h=e->hall;
    EastDeck *d=&e->deck[h];
    if(k==SDL_SCANCODE_R){east_start(d,h);return;}
    if(k==SDL_SCANCODE_K){m->knocks++;return;}
    if(d->complete){
        if(k==SDL_SCANCODE_E || k==SDL_SCANCODE_RETURN)east_page(m,EAST_GUIDE);
        return;
    }
    if(k==SDL_SCANCODE_H){east_hint(d,h);return;}
    if(k==SDL_SCANCODE_U || k==SDL_SCANCODE_Z){
        if(d->count){d->pos=d->undo[--d->count];d->steps--;d->failed=0;d->hint=-1;}
        return;
    }
    int dir=k==SDL_SCANCODE_D || k==SDL_SCANCODE_RIGHT?0:
            k==SDL_SCANCODE_S || k==SDL_SCANCODE_DOWN?1:
            k==SDL_SCANCODE_A || k==SDL_SCANCODE_LEFT?2:
            k==SDL_SCANCODE_W || k==SDL_SCANCODE_UP?3:-1;
    if(dir<0)return;
    int move=east_step(d,h,dir);
    if(move==2)m->knocks++;
    if(d->complete){
        e->save.live|=1<<h;
        if(d->pos.cube[0]>d->pos.cube[1])e->save.reverse|=1<<h;
        else e->save.reverse&=~(1<<h);
        east_save(e);
    }
}
static void east_clear(Market *m)
{
    East *e=&m->east;
    Walker *p=&m->player;
    for(int i=0;i<6;i++)if(e->save.loaded&(1<<i)){
        p->spot[i].room=0;p->spot[i].x=objects[i].x;p->spot[i].z=objects[i].z;
        p->placed&=~(1<<i);
    }
    *e=(East){0};east_save(e);east_note(e,"EAST LINE RESET   /   L  START AT ECHO COURT");
}
static int east_shortcut(int k)
{
    if(k==SDL_SCANCODE_0)return EAST_COURT;
    if(k<SDL_SCANCODE_1 || k>SDL_SCANCODE_9)return -1;
    int n=k-SDL_SCANCODE_1;
    return east_id(n/3,n%3);
}
static int east_event(Market *m,const SDL_Event *ev)
{
    East *e=&m->east;
    Walker *p=&m->player;
    if(m->score.page || m->help || p->talk || m->materials.picking)return 0;
    if(e->page){
        if(ev->type==SDL_MOUSEBUTTONDOWN || ev->type==SDL_MOUSEBUTTONUP)return ev->button.windowID==m->id;
        if(ev->type==SDL_MOUSEMOTION)return ev->motion.windowID==m->id;
        if(ev->type==SDL_MOUSEWHEEL)return ev->wheel.windowID==m->id;
    }
    if((ev->type!=SDL_KEYDOWN && ev->type!=SDL_KEYUP) || ev->key.windowID!=m->id)return 0;
    int k=ev->key.keysym.scancode;
    if(k==SDL_SCANCODE_SPACE || k==SDL_SCANCODE_BACKSPACE ||
       (k>=SDL_SCANCODE_F1 && k<=SDL_SCANCODE_F12) || k==SDL_SCANCODE_M ||
       k==SDL_SCANCODE_O || k==SDL_SCANCODE_V || k==SDL_SCANCODE_G)return 0;
    if(ev->type==SDL_KEYUP){if(e->page && k>=0 && k<SDL_NUM_SCANCODES)m->keys[k]=0;return !!e->page;}
    if(ev->key.repeat)return e->page || k==SDL_SCANCODE_L;
    if(e->page==EAST_ERASE_LINE){
        if(k==SDL_SCANCODE_RETURN)east_clear(m);
        else east_page(m,EAST_GUIDE);
        return 1;
    }
    if(k==SDL_SCANCODE_L || (k==SDL_SCANCODE_ESCAPE && e->page)){
        east_page(m,k==SDL_SCANCODE_L && e->page!=EAST_GUIDE?EAST_GUIDE:EAST_OUTSIDE);return 1;
    }
    if(e->page==EAST_GUIDE){
        if(k==SDL_SCANCODE_R)east_page(m,EAST_ERASE_LINE);
        else{
            int id=k==SDL_SCANCODE_RETURN?east_next(e,p):east_shortcut(k);
            if(id>=0 && !east_travel(m,id))east_note(e,p->driver?"ESC THEN STEP OUT OF THE VAN":"MOVE THE VAN AWAY FROM THIS STOP");
        }
        return 1;
    }
    if(e->page==EAST_VISITOR){east_talk(m,k);return 1;}
    if(e->page==EAST_FLOOR){east_play(m,k);return 1;}
    if(m->map)return 0;
    if(k==SDL_SCANCODE_R || k==SDL_SCANCODE_J || k==SDL_SCANCODE_P)e->show=0;
    if(k==SDL_SCANCODE_Q && !p->driver && !p->held){
        int i=pickup(p);
        if(i>=0 && (e->save.loaded&(1<<i))){
            east_note(e,"INPUT CONNECTED   /   E  USE DOOR");return 1;
        }
    }
    if(k==SDL_SCANCODE_E || (k==SDL_SCANCODE_Q && p->held)){
        int id=east_near(p);
        if(id<0 || (k==SDL_SCANCODE_Q && (id<6 || id>=9 || east_ready(e,id-6) ||
           !(hall_mask(id-6)&(1<<(p->held-1))))))return 0;
        if(k==SDL_SCANCODE_E && nearby(p)>=0 && !p->held && !e->show)return 0;
        east_use(m,id);return 1;
    }
    return 0;
}
