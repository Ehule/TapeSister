/* Fast travel always leaves you in the street. Test the entire walking
   line when vans have been moved. Preserve carried sounds and progress. */
static void creamery_arrive(Market *m)
{
    Walker trip=m->player;
    if(trip.driver){east_note(&m->east,"STEP OUT OF THE VAN FIRST");return;}
    trip.room=trip.auto_walk=trip.running=0;
    trip.step=trip.coast=0;
    static const float from[][2]={{104.4f,41.4f},{98,42},{92,42},{95,43},{95,45.6f}};
    for(unsigned i=0;i<SDL_arraysize(from);i++){
        trip.x=from[i][0];trip.z=from[i][1];
        int valid=1;
        for(int n=0;n<=32;n++){
            float u=n/32.f;
            if(!clear_at(&trip,trip.x+u*(95-trip.x),trip.z+u*(47.5f-trip.z),.37f)){valid=0;break;}
        }
        if(!valid)continue;
        trip.angle=atan2f(95-trip.x,48-trip.z);
        if(m->quay.inside){
            Quay *q=&m->quay;
            if(q->ride)q->boat=q->z>=23?30:16;
            q->inside=q->help=q->ride=q->quiet=q->sky=0;
            quay_memory(m,1);
        }
        m->quay.street=m->map=m->help=0;
        m->journey++;
        m->player=trip;carry_along(&m->player);
        score_page(m,STREET);
        m->weather.playing=m->east.show=0;m->weather.flash=0;
        m->weather.grace=5;m->creamery.prompt=14;
        m->creamery.door=0;m->creamery.open=0;
        east_page(m,EAST_OUTSIDE);threshold(m);
        m->creamery.reveal=i==0?1:0;
        return;
    }
    east_note(&m->east,"MOVE THE VAN AWAY FROM THE DOOR");
}
static void creamery_center(Creamery *c)
{
    c->zoom=.61f;
    float d=hypotf(c->x,12.04f-c->z);
    c->yaw=atan2f(-c->x,12.04f-c->z);
    c->pitch=atan2f(c->upper?4.063f:-1.75f,d);
}
static void creamery_enter(Market *m)
{
    Creamery *c=&m->creamery;
    m->player.auto_walk=0;m->player.coast=0;
    m->score.playing=m->score.solo=m->east.show=m->weather.playing=0;
    c->washer=0;c->reveal=0;c->inside=1;c->guide=c->door=c->upper=c->show=0;
    c->x=0;c->z=1.1f;c->prompt=6;
    threshold(m);creamery_center(c);
}
static void creamery_leave(Market *m)
{
    Creamery *c=&m->creamery;
    c->washer=c->inside=c->door=c->show=c->guide=c->upper=0;
    c->open=1;c->prompt=0;
    m->player.angle=3.14159265f;
    threshold(m);
}
static void creamery_approach(Market *m,float dt,int forward)
{
    Creamery *c=&m->creamery;
    Walker *p=&m->player;
    int near_door=creamery_near(m);
    c->prompt=fmaxf(0,c->prompt-dt);
    if(c->reveal>0){
        float u=SDL_clamp((hypotf(p->x-95,p->z-48)-4.8f)/6.6f,0.f,1.f);
        float v=SDL_clamp((c->prompt-9)*.25f,0.f,1.f);
        u=fminf(u,v);c->reveal=fminf(c->reveal,u*u*(3-2*u));
        if(p->room || p->driver || fabsf(p->x-95)>11 || m->orbit.dragging)c->reveal=0;
    }
    if(!near_door)c->door=0;
    int walking=near_door && forward>0 && cosf(p->angle)>.2f;
    if(walking && p->z>46.12f && fabsf(p->x-95)<1.74f)c->door=1;
    c->open=approach(c->open,c->door?1:0,dt*3.7f);
    if(walking && c->door && p->z>=47.28f && fabsf(p->x-95)<1.12f){
        /* Continue through the doorway on one held W. Other shortcuts
           start at rest and never inherit a key from a menu. */
        Uint8 held=m->keys[SDL_SCANCODE_W];
        creamery_enter(m);
        m->keys[SDL_SCANCODE_W]=held;
    }
}
static int creamery_street_event(Market *m,const SDL_Event *e)
{
    if(e->type==SDL_MOUSEBUTTONDOWN && e->button.windowID==m->id &&
       m->score.page==SLEEVE && e->button.button==SDL_BUTTON_LEFT &&
       e->button.x>=335 && e->button.x<584 && e->button.y>=272 && e->button.y<335){
        creamery_arrive(m);return 1;
    }
    if(e->type!=SDL_KEYDOWN || e->key.windowID!=m->id)return 0;
    int k=e->key.keysym.scancode;
    if(k==SDL_SCANCODE_C && (m->score.page==SLEEVE || m->east.page==EAST_GUIDE || m->map)){
        if(!e->key.repeat)creamery_arrive(m);
        return 1;
    }
    if(!creamery_near(m))return 0;
    if(k==SDL_SCANCODE_E){
        if(!e->key.repeat){
            if(m->creamery.door)creamery_enter(m);
            else m->creamery.door=1;
        }
        return 1;
    }
    if(k==SDL_SCANCODE_ESCAPE && m->creamery.door){m->creamery.door=0;return 1;}
    return 0;
}
static int creamery_clear(float x,float z)
{
    if(fabsf(x)>3.3f || z<.36f || z>11.55f)return 0;
    for(unsigned i=0;i<SDL_arraysize(creamery_plinths);i++){
        Block b=creamery_plinths[i];
        if(fabsf(x-b.x)<b.w*.5f+.22f && fabsf(z-b.z)<b.d*.5f+.22f)return 0;
    }
    return 1;
}
static void creamery_walk(Market *m,float dt)
{
    Creamery *c=&m->creamery;
    c->open=approach(c->open,0,dt*.9f);
    c->prompt=fmaxf(0,c->prompt-dt);
    if(c->guide || c->show)return;
    Uint8 *k=m->keys;
    c->yaw=remainderf(c->yaw+(k[SDL_SCANCODE_RIGHT]-k[SDL_SCANCODE_LEFT])*dt*1.68f,6.28318531f);
    c->pitch=SDL_clamp(c->pitch+(k[SDL_SCANCODE_DOWN]-k[SDL_SCANCODE_UP])*dt*1.13f,-1.43f,1.34f);
    int f=k[SDL_SCANCODE_W]-k[SDL_SCANCODE_S],r=k[SDL_SCANCODE_D]-k[SDL_SCANCODE_A];
    float stride=dt*(k[SDL_SCANCODE_LSHIFT] || k[SDL_SCANCODE_RSHIFT]?3.05f:1.49f)/fmaxf(1,hypotf(f,r));
    float x=c->x+stride*(sinf(c->yaw)*f+cosf(c->yaw)*r);
    float z=c->z+stride*(cosf(c->yaw)*f-sinf(c->yaw)*r);
    float ax=c->x,az=c->z;
    if(c->upper){
        c->x=SDL_clamp(x,-3.25f,3.25f);c->z=SDL_clamp(z,.4f,5.70f);
    }else{
        if(creamery_clear(x,c->z))c->x=x;
        if(creamery_clear(c->x,z))c->z=z;
        if(z<.38f && fabsf(c->x)<.88f){creamery_leave(m);return;}
    }
    inside_stride(m,c->x-ax,c->z-az,dt);
}
static int creamery_event(Market *m,const SDL_Event *e)
{
    Creamery *c=&m->creamery;
    if(e->type==SDL_MOUSEMOTION && e->motion.windowID==m->id){
        if(!(e->motion.state&SDL_BUTTON_RMASK))release_orbit(m);
        if(m->orbit.dragging && !c->show && !c->guide){
            c->yaw=remainderf(c->yaw+e->motion.xrel*.0042f,6.28318531f);
            c->pitch=SDL_clamp(c->pitch+e->motion.yrel*.0035f,-1.43f,1.34f);
        }
        return 1;
    }
    if(e->type==SDL_MOUSEWHEEL && e->wheel.windowID==m->id){
        if(!c->show && !c->guide)c->zoom=SDL_clamp(c->zoom+e->wheel.y*
            (e->wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-.06f:.06f),.4f,1.4f);
        return 1;
    }
    if(e->type==SDL_MOUSEBUTTONDOWN && e->button.windowID==m->id){
        if(c->show || c->guide)return 1;
        if(e->button.button==SDL_BUTTON_MIDDLE)creamery_center(c);
    }
    if(e->type!=SDL_KEYDOWN && e->type!=SDL_KEYUP)return orbit_event(m,e);
    if(e->key.windowID!=m->id)return 0;
    int k=e->key.keysym.scancode;
    if(k<0 || k>=SDL_NUM_SCANCODES || k==SDL_SCANCODE_SPACE || k==SDL_SCANCODE_BACKSPACE ||
       k==SDL_SCANCODE_F1 || (k>=SDL_SCANCODE_F4 && k<=SDL_SCANCODE_F12))return 0;
    if(e->type==SDL_KEYUP){m->keys[k]=0;return 1;}
    if(e->key.repeat)return 1;
    if(k==SDL_SCANCODE_H || (k==SDL_SCANCODE_ESCAPE && c->guide)){
        c->guide=!c->guide;threshold(m);
    }else if(k==SDL_SCANCODE_ESCAPE){
        if(c->show){c->show=0;threshold(m);}
        else creamery_leave(m);
    }else if(k==SDL_SCANCODE_RETURN || k==SDL_SCANCODE_KP_ENTER){
        if(c->show || c->pixels){c->show=!c->show;c->prompt=0;c->guide=0;threshold(m);}
    }else if(k==SDL_SCANCODE_R){creamery_restart();c->prompt=0;}
    else if(c->upper && !c->show && !c->guide &&
            (k==SDL_SCANCODE_P || k==SDL_SCANCODE_I || k==SDL_SCANCODE_J || k==SDL_SCANCODE_K)){
        if(k==SDL_SCANCODE_P || k==SDL_SCANCODE_I || (k==SDL_SCANCODE_J && !c->washer)){
            c->x=-.45f;c->z=5.58f;c->yaw=-.21f;c->pitch=.61f;c->zoom=.495f;
            threshold(m);m->view.seat=1;
        }
        if(k==SDL_SCANCODE_I){
            c->mirror=(c->mirror+1)%4;
            m->quay.changed=1;quay_memory(m,1);
        }
        if(k==SDL_SCANCODE_J)c->washer=c->washer==1?2:1;
        if(k==SDL_SCANCODE_K)c->washer=0;
        c->prompt=2.7f;
    }else if(k==SDL_SCANCODE_U && !c->show && !c->guide){
        c->upper=!c->upper;
        if(c->upper){c->down_x=c->x;c->down_z=c->z;c->x=0;c->z=5.67f;}
        else{c->x=c->down_x;c->z=c->down_z;}
        c->prompt=5;threshold(m);creamery_center(c);
    }else if(k==SDL_SCANCODE_M){
        m->quiet_tiles=!(m->muted==7 && m->quiet_tiles);m->muted=m->quiet_tiles?7:0;
    }else if(k==SDL_SCANCODE_G)m->quality=(m->quality+1)%PRESETS;
    else if(k==SDL_SCANCODE_B && !m->standalone)m->array^=1;
    else if(k==SDL_SCANCODE_F3)open_takes(m);
    else if(k==SDL_SCANCODE_F2){if(take_writer)stop_take(m);else start_take(m);}
    else if(!c->show && !c->guide)m->keys[k]=1;
    return 1;
}
