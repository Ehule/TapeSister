/* Handle both views above the individual rooms' bindings. No threshold,
   transport, focus, key or listener reset on a perspective change. */
static int view_event(Market *m,const SDL_Event *e)
{
    if(e->type==SDL_MOUSEBUTTONDOWN && e->button.windowID==m->id &&
       e->button.button==SDL_BUTTON_LEFT){
        int x=e->button.x,y=e->button.y;
        if((m->map && ((x>=148 && x<245 && y>=316 && y<343) ||
                       (abs(x-264)<=10 && abs(y-205)<=10))) ||
           (m->east.page==EAST_GUIDE && abs(x-278)<=9 && abs(y-221)<=9)){
            SDL_Event route={0};
            route.type=SDL_KEYDOWN;route.key.windowID=m->id;
            route.key.keysym.scancode=SDL_SCANCODE_Q;
            return quay_street_event(m,&route);
        }
        if((m->east.page==EAST_GUIDE && ((x>=238 && x<=316 && y>=57 && y<=81) ||
                                       (abs(x-226)<=9 && abs(y-137)<=9))) ||
           (m->map && abs(x-216)<=10 && abs(y-128)<=10) ||
           (m->quay.inside && m->quay.help && x>=233 && x<375 && y>=44 && y<73) ||
           (m->map && x>=30 && x<140 && y>=316 && y<343) ||
           (!m->creamery.inside && !m->quay.inside && creamery_on_foot(m) &&
            !m->player.auto_walk && near_station(&m->player)<0 && !in_court(&m->player) &&
            !creamery_near(m) && !m->creamery.prompt && !quay_entrance(m) && !m->quay.street &&
            m->score.album && x>=468 && x<=615 && y>=311 && y<330)){
            creamery_arrive(m);return 1;
        }
    }
    if((e->type!=SDL_KEYDOWN && e->type!=SDL_KEYUP) || e->key.windowID!=m->id)return 0;
    SDL_Scancode k=e->key.keysym.scancode;
    int shift=(e->key.keysym.mod&KMOD_SHIFT) || m->keys[SDL_SCANCODE_LSHIFT] || m->keys[SDL_SCANCODE_RSHIFT];
    if((m->standalone && k==SDL_SCANCODE_F5) || (shift && k==SDL_SCANCODE_V)){
        if(e->type==SDL_KEYDOWN && !e->key.repeat && !m->creamery.show){
            Perspective *v=&m->view;
            v->first=!(v->first || v->seat);v->seat=0;v->reach=-1;
            m->radius=m->lift=0;
            if(!v->first)m->orbit.pitch=SDL_clamp(m->orbit.pitch,-.15f,.60f);
            perspective_io(m,1);
        }
        return 1;
    }
    if(k==SDL_SCANCODE_C && e->type==SDL_KEYDOWN && !m->creamery.inside &&
       (m->quay.inside || (m->help && !m->player.driver) || (shift && creamery_on_foot(m)))){
        if(!e->key.repeat){
            creamery_arrive(m);
            if(m->quay.inside)quay_note(&m->quay,"MOVE THE VAN AWAY FROM THE CREAMERY DOOR");
        }
        return 1;
    }
    return 0;
}
static void view_paint(Market *m,Uint32 ms)
{
    Perspective *v=&m->view;
    unsigned place=location_id(m);
    unsigned which=1+(v->first || v->seat);
    int w=m->w,h=m->h;
    if(v->shown && (v->place!=place || v->shown!=which)){
        v->length=v->left=v->place!=place?360:180;
        for(int j=0;j<h;j++)memcpy(v->previous[j],m->rgb[j],w*sizeof(Color));
    }
    v->shown=which;v->place=place;
    paint(m);
    if(m->creamery.show || m->w!=w || m->h!=h || m->map || m->help || m->score.page ||
       m->creamery.guide || m->quay.help || m->east.page || m->weather.page)v->left=0;
    if(!v->left)return;
    v->left-=SDL_min(ms,v->left);
    float u=v->left/(float)v->length;
    int a=(int)(256*u*u*(3-2*u));
    for(int j=0;j<h;j++)for(int i=0;i<w;i++)
        m->rgb[j][i]=mix(m->rgb[j][i],v->previous[j][i],a);
}
