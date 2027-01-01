/* Interior doors are real openings in one coordinate system. The gangway
   and the iron footbridge are two ways of crossing the same river. */
static int quay_clear(float x,float z)
{
    if(z<.38f || z>45.64f || fabsf(x)>17.72f)return 0;
    if(z>13.72f && z<32.28f && (x<14.65f || x>17.22f))return 0;
    if(z>11.32f && z<14.18f && x>-4.93f && x< -2.02f)return 0;
    float a=fabsf(x);
    float d=fminf(fabsf(z-7),fabsf(z-39));
    if(d<4.50f && a>5.08f && a<13.81f){
        if(d>3.88f || a>13.16f)return 0;
        if(a<5.74f && d>1.52f)return 0;
        if(z<14 && x<0 && a>9.55f && a<12.06f && d<2.11f)return 0;
        if(z<14 && x>0 && hypotf(x-10.7f,d)<1.98f)return 0;
        if(z>32 && x>0 && ((a>9.33f && a<12.30f && d<2.65f) || a>12.44f))return 0;
        if(z>32 && x<0 && a>12.41f)return 0;
    }
    return 1;
}
static void quay_note(Quay *q,const char *s)
{
    SDL_strlcpy(q->note,s,sizeof q->note);q->notice=3;
}
#include "market_quay_print.inc"
static void quay_pose(Quay *q,float x,float z,float yaw,float pitch)
{
    q->x=x;q->z=z;q->yaw=yaw;q->pitch=pitch;q->zoom=.57f;
}
static void quay_jump(Market *m,int place)
{
    Quay *q=&m->quay;
    threshold(m);
    if(q->ride)q->boat=q->z>=23?30:16;
    q->help=q->ride=q->notice=0;q->prompt=5;
    m->journey++;
    switch(place){
    case Q_PRESS:quay_pose(q,-6.25f,7,-1.5707963f,-.06f);break;
    case Q_HEARTH:quay_pose(q,6.01f,7,1.5707963f,-.10f);break;
    case Q_GALLERY:quay_pose(q,-6.10f,39,-1.5707963f,-.11f);break;
    case Q_KITCHEN:quay_pose(q,6.31f,39,1.5707963f,-.04f);break;
    case Q_DOCK:quay_pose(q,0,11.5f,0,.04f);break;
    case Q_SPAN:quay_pose(q,15.9f,22.95f,-1.5707963f,.031f);break;
    case Q_CLERK:quay_pose(q,-3.48f,9.63f,0,.038f);q->zoom=.39f;break;
    case Q_SQUARE:quay_pose(q,0,32.74f,0,-.36f);q->zoom=.48f;break;
    case Q_RETURN:quay_pose(q,0,34.5f,3.14159265f,.04f);break;
    default:quay_pose(q,0,1.1f,0,-.05f);break;
    }
}
static void quay_enter(Market *m)
{
    m->quay.place=0;m->quay.inside=1;m->quay.street=0;m->quay.hidden=0;
    m->player.auto_walk=0;m->player.coast=0;
    m->score.playing=m->score.solo=m->east.show=m->weather.playing=0;
    m->creamery.prompt=m->creamery.open=m->creamery.door=0;
    quay_jump(m,0);
}
static void quay_exit(Market *m)
{
    if(m->quay.ride)m->quay.boat=m->quay.z>=23?30:16;
    m->quay.inside=m->quay.ride=m->quay.help=m->quay.quiet=0;
    m->quay.sky=0;
    m->player.angle=3.14159265f;threshold(m);quay_memory(m,1);
}
static int quay_entrance(const Market *m)
{
    return creamery_on_foot(m) && fabsf(m->player.x-121)<1.84f &&
           m->player.z>3.2f && m->player.z<6;
}
static void quay_approach(Market *m,float dt,int f)
{
    m->quay.street=fmaxf(0,m->quay.street-dt);
    if(f>0 && quay_entrance(m) && cosf(m->player.angle)>.22f &&
       fabsf(m->player.x-121)<1.35f && m->player.z>5.31f){
        Uint8 held=m->keys[SDL_SCANCODE_W];
        quay_enter(m);
        m->keys[SDL_SCANCODE_W]=held;
    }
}
static int quay_street_event(Market *m,const SDL_Event *e)
{
    int mouse=e->type==SDL_MOUSEBUTTONDOWN && e->button.windowID==m->id &&
        e->button.button==SDL_BUTTON_LEFT && m->score.page==SLEEVE &&
        e->button.x>=335 && e->button.x<584 && e->button.y>=198 && e->button.y<262;
    if(!mouse && (e->type!=SDL_KEYDOWN || e->key.windowID!=m->id))return 0;
    if(!mouse && e->key.keysym.scancode==SDL_SCANCODE_E && quay_entrance(m)){
        if(!e->key.repeat)quay_enter(m);
        return 1;
    }
    if(!mouse && (e->key.keysym.scancode!=SDL_SCANCODE_Q ||
            !(m->score.page==SLEEVE || m->east.page==EAST_GUIDE || m->map)))return 0;
    if(!mouse && e->key.repeat)return 1;
    Walker trip=m->player;
    if(trip.driver){east_note(&m->east,"PARK AND STEP OUT FIRST");return 1;}
    trip.room=trip.auto_walk=trip.running=0;trip.step=trip.coast=0;
    for(int i=0;i<6;i++){
        trip.x=121+(i<2?3.8f:i<4?-3.8f:0);
        trip.z=(i&1)?2.65f:-.35f;
        int ok=1;
        for(int j=0;j<=22;j++){
            float t=j/22.f;
            if(!clear_at(&trip,trip.x+(121-trip.x)*t,trip.z+(5.44f-trip.z)*t,.38f))ok=0;
        }
        if(!ok)continue;
        trip.angle=atan2f(121-trip.x,6-trip.z);
        m->map=m->help=0;m->player=trip;carry_along(&m->player);score_page(m,STREET);
        m->weather.playing=m->east.show=0;m->weather.flash=0;m->weather.grace=5;
        m->creamery.prompt=m->creamery.open=m->creamery.door=0;
        east_page(m,EAST_OUTSIDE);m->journey++;threshold(m);m->quay.street=12;return 1;
    }
    east_note(&m->east,"CLEAR THE FERRY GATE");return 1;
}
static void quay_cross(Quay *q,int from)
{
    q->ride=1;q->side=from;q->travel=0;q->notice=0;
    q->boat=from?30:16;
    quay_pose(q,0,q->boat,from?3.14159265f:0,.056f);
    q->prompt=3;
}
static void quay_act(Market *m)
{
    Quay *q=&m->quay;
    int place=quay_place(q);
    if(q->ride)return;
    if(place==Q_DOCK || place==Q_RETURN){
        threshold(m);quay_cross(q,place==Q_RETURN);return;
    }
    int pick=quay_stripe();
    switch(place){
    case Q_PRESS:
        if(q->loan)q->plate^=1<<pick;else q->ink^=1<<pick;
        quay_note(q,quay_bit(q,pick)?"A NEW CUT   /   SEE THE NORTH GALLERY":"ONE CUT CLOSED   /   THE GALLERY CHANGES");break;
    case Q_HEARTH:q->aperture=(q->aperture+1)%4;
        quay_note(q,q->aperture?"THE KILN OPENS A LITTLE WIDER":"BANKED COALS");break;
    case Q_CLERK:q->notch=(q->notch+1)%5;quay_note(q,"MOVE SIDEWAYS    /    FIND ONE WARM STAR");break;
    case Q_GALLERY:q->edition=(q->edition+1)%3;
        quay_note(q,q->edition==0?"THE PRINT IN SILENCE":q->edition==1?"LISTEN TO THE CUTS":"LISTEN TO THE UNTOUCHED PAPER");break;
    case Q_SQUARE:q->scan=(q->scan+1)%3;
        quay_note(q,q->scan==0?"THE SQUARE   /   BOTH VIEWS":q->scan==1?"WHAT THE RIVER SAW":"WHAT THE STREET SAW");break;
    case Q_KITCHEN:q->tea=!q->tea;quay_note(q,q->tea?"A CUP LEFT WARM   /   OLGA":"THE KITCHEN GOES QUIET");break;
    case Q_SPAN:q->drone=(q->drone+1)%3;quay_note(q,q->drone==0?"BOTH ENDS REST":q->drone==1?"ONE SWELL IN FOUR SECONDS":"ONE SWELL IN TWO SECONDS");break;
    default:q->help=1;threshold(m);return;
    }
    q->action=1;q->changed=1;quay_memory(m,1);
}
static void quay_walk(Market *m,float dt)
{
    Quay *q=&m->quay;
    if(q->help)return;
    q->action=fmaxf(0,q->action-dt*.66f);
    q->notice=fmaxf(0,q->notice-dt);
    q->prompt=fmaxf(0,q->prompt-dt);
    Uint8 *k=m->keys;
    q->yaw=remainderf(q->yaw+(k[SDL_SCANCODE_RIGHT]-k[SDL_SCANCODE_LEFT])*dt*1.68f,6.28318531f);
    q->pitch=SDL_clamp(q->pitch+(k[SDL_SCANCODE_DOWN]-k[SDL_SCANCODE_UP])*dt*1.12f,-1.28f,1.17f);
    if(q->ride){
        q->travel+=dt;
        float u=SDL_clamp(q->travel/10,0.f,1.f);
        u=u*u*(3-2*u);
        q->boat=q->side?30-14*u:16+14*u;q->z=q->boat;
        if(q->travel>=10){
            q->ride=0;q->z=q->side?12.31f:33.69f;
            q->prompt=4;threshold(m);
        }
        return;
    }
    int f=k[SDL_SCANCODE_W]-k[SDL_SCANCODE_S],r=k[SDL_SCANCODE_D]-k[SDL_SCANCODE_A];
    float d=dt*(k[SDL_SCANCODE_LSHIFT]||k[SDL_SCANCODE_RSHIFT]?5.25f:2.55f)/fmaxf(1,hypotf(f,r));
    float x=q->x+d*(sinf(q->yaw)*f+cosf(q->yaw)*r);
    float z=q->z+d*(cosf(q->yaw)*f-sinf(q->yaw)*r);
    float ax=q->x,az=q->z;
    if(quay_clear(x,q->z))q->x=x;
    if(quay_clear(q->x,z))q->z=z;
    inside_stride(m,q->x-ax,q->z-az,dt);
    if(z<.42f && fabsf(q->x)<1.37f){quay_exit(m);return;}
    int here=quay_place(q);
    if(q->place!=here){
        q->prompt=4;q->place=here;q->notice=0;
    }
}
static int quay_event(Market *m,const SDL_Event *e)
{
    Quay *q=&m->quay;
    int place=quay_place(q);
    int prints=place==Q_PRESS || place==Q_GALLERY;
    if(e->type==SDL_DROPFILE && e->drop.windowID==m->id){
        int ink=prints?quay_read_print(e->drop.file):-1;
        SDL_free(e->drop.file);
        if(ink>=0){q->loan=1;q->plate=ink;quay_note(q,"PRINT ON LOAN    /    Y  BACK TO MINE");}
        else quay_note(q,prints?"USE AN ORIGINAL BELL QUAY BMP":"BRING THE PRINT TO THE PRESS OR GALLERY");
        return 1;
    }
    if(e->type==SDL_MOUSEMOTION && e->motion.windowID==m->id){
        if(!(e->motion.state&SDL_BUTTON_RMASK))release_orbit(m);
        if(m->orbit.dragging && !q->help){
            q->yaw=remainderf(q->yaw+e->motion.xrel*.0042f,6.28318531f);
            q->pitch=SDL_clamp(q->pitch+e->motion.yrel*.0035f,-1.28f,1.17f);
        }
        return 1;
    }
    if(e->type==SDL_MOUSEWHEEL && e->wheel.windowID==m->id){
        q->zoom=SDL_clamp(q->zoom+e->wheel.y*(e->wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-.065f:.065f),.38f,1.20f);return 1;
    }
    if(e->type==SDL_MOUSEBUTTONDOWN && e->button.windowID==m->id &&
       e->button.button==SDL_BUTTON_MIDDLE){q->pitch=0;q->zoom=.57f;return 1;}
    if(e->type!=SDL_KEYDOWN && e->type!=SDL_KEYUP)return orbit_event(m,e);
    if(e->key.windowID!=m->id)return 0;
    int k=e->key.keysym.scancode;
    if(k<0 || k>=SDL_NUM_SCANCODES || k==SDL_SCANCODE_SPACE || k==SDL_SCANCODE_BACKSPACE ||
       k==SDL_SCANCODE_F1 || (k>=SDL_SCANCODE_F4 && k<=SDL_SCANCODE_F12))return 0;
    if(e->type==SDL_KEYUP){m->keys[k]=0;return 1;}
    if(e->key.repeat)return 1;
    if(k==SDL_SCANCODE_H || k==SDL_SCANCODE_TAB || (k==SDL_SCANCODE_ESCAPE && q->help)){
        q->help=!q->help;threshold(m);
    }else if(k==SDL_SCANCODE_ESCAPE)quay_exit(m);
    else if(k>=SDL_SCANCODE_1 && k<=SDL_SCANCODE_0)
        quay_jump(m,(k-SDL_SCANCODE_1+1)%10);
    else if(prints && (k==SDL_SCANCODE_Z || k==SDL_SCANCODE_X || k==SDL_SCANCODE_Y)){
        q->help=0;q->loan=k!=SDL_SCANCODE_Y;
        q->plate=k==SDL_SCANCODE_Z?Q_SEAT:Q_FOLD;
        quay_note(q,q->loan?"VISITING PRINT    /    Y  BACK TO MINE    P  PRINT A COPY":"YOUR OWN PRESS    /    P  PRINT A COPY");
    }else if(prints && k==SDL_SCANCODE_P){
        q->help=0;quay_save_print(q);
    }else if(k==SDL_SCANCODE_E || k==SDL_SCANCODE_RETURN){q->help=0;quay_act(m);}
    else if(k==SDL_SCANCODE_T){
        q->sky=(q->sky+1)%5;
        quay_note(q,q->sky?sky_names[q->sky-1]:"CITY WEATHER");
    }else if(k==SDL_SCANCODE_V){m->dry^=1;quay_note(q,m->dry?"OPEN FREQUENCIES":"WALLS AND WEATHER");}
    else if(k==SDL_SCANCODE_F){q->hidden=!q->hidden;q->prompt=4;}
    else if(k==SDL_SCANCODE_M){
        m->quiet_tiles=!(m->muted==7 && m->quiet_tiles);m->muted=m->quiet_tiles?7:0;
    }else if(k==SDL_SCANCODE_G)m->quality=(m->quality+1)%PRESETS;
    else if(k==SDL_SCANCODE_B && !m->standalone)m->array^=1;
    else if(k==SDL_SCANCODE_F3)open_takes(m);
    else if(k==SDL_SCANCODE_F2){if(take_writer)stop_take(m);else start_take(m);}
    else if(!q->help)m->keys[k]=1;
    return 1;
}
