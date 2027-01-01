/* A single preference for the street, the three shops and both installations.
   Kept out of the art, player progress and sound state. */
static void perspective_io(Market *m,int save)
{
#ifdef TS_SESTRA_TEST
    (void)m;(void)save;
#else
    char *dir=SDL_GetPrefPath("TapeSister","LowMarket"),*path=NULL;
    if(!dir)return;
    if(SDL_asprintf(&path,"%sview-v1.txt",dir)>0){
        FILE *f=fopen(path,save?"w":"r");
        if(f){
            if(save)fprintf(f,"%d\n",m->view.first);
            else m->view.first=fgetc(f)=='1';
            fclose(f);
        }
        SDL_free(path);
    }
    SDL_free(dir);
#endif
}
static int quay_clear(float x,float z);
static int boom_clear(const Market *m,float x,float z)
{
    if(m->creamery.inside)
        return fabsf(x)<3.36f && z>.21f && z<(m->creamery.upper?5.77f:11.77f);
    /* Stay on this side of the walls and clerk's booth. The camera
       can hang out over the river and follow the ferry across it. */
    if(z<.38f)return fabsf(x)<1.31f;
    if(z>13.72f && z<32.28f)return z>=14.18f || x<=-4.93f || x>=-2.02f;
    return quay_clear(x,z);
}
static float shoulder(float d)
{
    /* In the entry to the tower, look just over the far shoulder. */
    return .335f*d+.47f*soft_edge(d/.84f)*soft_edge((3.72f-d)/2.88f);
}
static float inside_camera(Market *m,float x,float floor,float z,float yaw,float pitch,float zoom)
{
    Perspective *v=&m->view;
    m->heading=yaw;m->s=sinf(yaw);m->c=cosf(yaw);
    m->cx=x;m->cz=z;m->cy=floor+1.55f;
    if(!v->first && !v->seat){
        float limit=3.72f;
        for(int i=1;i<=62;i++){
            float d=i*.06f;
            float side=shoulder(d);
            float dx=side*m->c-d*m->s,dz=-side*m->s-d*m->c;
            if(!boom_clear(m,x+dx,z+dz)){limit=d-.06f;break;}
        }
        /* Contract immediately so the lens can never cross masonry.
           Ease back out when we have cleared the jamb. */
        if(v->reach<0 || limit<v->reach)v->reach=limit;
        else v->reach+=.19f*(limit-v->reach);
        float u=v->reach/3.72f;
        float side=shoulder(v->reach);
        m->cx+=side*m->c-v->reach*m->s;m->cz-=side*m->s+v->reach*m->c;
        m->cy+=u*(.76f+1.23f*sinf(pitch));
        pitch=pitch*(1-.19f*u)+.176f*u;
        zoom=SDL_clamp(zoom,.4f,.83f);
    }
    m->tilt=sinf(pitch);m->level=cosf(pitch);
    world(m);
    return zoom;
}
static void inside_stride(Market *m,float dx,float dz,float dt)
{
    Perspective *v=&m->view;
    float d=hypotf(dx,dz);
    if(d>0)v->seat=0;
    v->step=fmodf(v->step+4.3f*d,6.28318531f);
    v->walking=approach(v->walking,d>0?1:0,dt*8);
}
static void inside_avatar(Market *m,float x,float floor,float z)
{
    Perspective *v=&m->view;
    if(v->first || v->seat || v->reach<.61f)return;
    float swing=v->walking*sinf(v->step);
    int frame=fabsf(swing)<.39f?0:swing<0?2:1;
    int cat=m->avatar==2;
    world(m);
    if(!m->mirror && floor==0 && v->reach>2.6f)shadow(m,x,z,cat?.45f:.68f);
    /* Fade the figure out of the projection when backing into a corner. */
    v->alpha=SDL_clamp((int)(256*soft_edge((v->reach-.61f)/.28f)),1,256);
    sprite(m,WALK,frame,m->avatar,x,floor+(cat?-.13f:-.05f)+.034f*swing*swing,z,cat?1.03f:2.11f,0);
    v->alpha=0;
}
