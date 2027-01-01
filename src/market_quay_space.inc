/* Bell Quay. World units are metres, the dock deck is zero, the river
   42 cm below. The reflection is a second view of the models, including
   the ferry in transit. Perspective and occlusion use the city's buffers. */
static int quay_stripe(void)
{
    return (atomic_load(&quay_head)/(QUAY_RATE/2))%12;
}
static int quay_place(const Quay *q)
{
    if(q->ride)return 0;
    int room=quay_room(q->x,q->z);
    if(room)return room;
    if(q->z>=13.8f && q->z<=32.2f)return Q_SPAN;
    if(q->x< -2.08f && q->x> -5.2f && q->z>8.4f && q->z<11.6f)return Q_CLERK;
    if(fabsf(q->x)<2.52f && q->z>10 && q->z<14)return Q_DOCK;
    if(fabsf(q->x)<2.52f && q->z>32 && q->z<35.24f && cosf(q->yaw)<.1f)return Q_RETURN;
    if(q->z>=32.26f && fabsf(q->x)<5.3f)return Q_SQUARE;
    return 0;
}
static void quay_gate(Market *m)
{
    if(hypotf(m->cx-121,m->cz-6)>35 || m->cz>6)return;
    model(m,121,6,0);
    box(m,0,0,-.054f,7.56f,5.34f,.10f,0x233048);
    box(m,0,.03f,-.13f,3.87f,3.94f,.06f,0x171427);
    box(m,0,.1f,-.18f,3.34f,3.47f,.036f,0x407082);
    for(int j=0;j<3;j++)for(int i=0;i<10;i++){
        float y=.13f+j*1.14f;
        box(m,-1.49f+.33f*i,y,-.214f,.30f,1.08f,.035f,
            mix(j==2?0x643960:0x19172f,j==2?0xff9a74:0x6abee1,pattern(i+j*97)%145));
    }
    for(int k=-1;k<=1;k+=2){
        box(m,k*2.56f,0,-.18f,.18f,5.28f,.22f,0xc89369);
        for(int j=0;j<10;j++)box(m,k*3.27f,.3f+j*.46f,-.114f,.73f,.036f,.05f,0x69768e);
        for(int j=0;j<3;j++)box(m,k*(2.02f+.12f*j),.36f,-.238f,.062f,3.0f,.075f,j?0x73d5c9:0xffc074);
    }
    marquee(m,0,4.0f,-.26f,.081f,"NIGHT FERRY",0xffd886);
    box(m,0,3.85f,-.61f,5.3f,.12f,1.2f,0x282438);
    for(int i=0;i<3;i++)box(m,0,3.78f,-.36f-.33f*i,4.25f,.06f,.041f,0xfeb558);
    for(int j=0;j<4;j++)box(m,0,.013f,-.31f-.33f*j,3.41f,.01f,.068f,0xf3c689);
    world(m);
}
static Color quay_horizon(const Atlas *a,int x,float t)
{
    t=SDL_clamp(t,0.f,.999f);
    if(!a->bytes)return mix(0x101532,0xce6d79,(int)(t*235));
    const Uint8 *p=a->bytes+3*((int)(t*a->h)*a->w+x);
    return (p[0]<<16)|(p[1]<<8)|p[2];
}
static void quay_sky(Market *m)
{
    const Atlas *a=&m->quay.horizon;
    int w=m->w,h=m->h;
    float inv[MAX_W],az[MAX_W];
    for(int i=0;i<w;i++){
        az[i]=(i-w*.5f)/m->focal;
        inv[i]=1/sqrtf(1+az[i]*az[i]);
    }
    int sky=quay_weather(&m->quay,m->player.clock);
    int haze=sky==SKY_FOG?125:sky==SKY_STORM?96:sky==SKY_RAIN?60:0;
    Color tint=sky==SKY_FOG?0x887e99:0x151933;
    for(int j=0;j<h;j++){
        float v=(h*.5f-j)/m->focal;
        float y=v*m->level-m->tilt,forward=m->level+v*m->tilt;
        float rise=(m->mirror?-y:y);
        float u=.5f+m->quay.yaw*.318309886f;
        for(int i=0;i<w;i++){
            /* Fold the view at two distant headlands. */
            float a0=fabsf(az[i]),b0=fabsf(forward);
            float r=a0<b0?a0/fmaxf(.00001f,b0):b0/fmaxf(.00001f,a0);
            float phi=r*(.78539816f+.273f*(1-r));
            if(a0>b0)phi=1.57079633f-phi;
            if(forward<0)phi=3.14159265f-phi;
            float k=u+(az[i]<0?-phi:phi)*.318309886f;
            k=fabsf(k-2*floorf(.5f*k)-1);
            float row=rise*inv[i];
            float t=.874f-row*(.998f-.13f*row);
            Color c=quay_horizon(a,SDL_min(a->w-1,(int)(a->w*k)),t);
            if(t<.12f)c=mix(c,0x0c1132,SDL_clamp((int)((.12f-t)*960),0,256));
            if(t<.55f && pattern((unsigned)(k*2984)*911+(unsigned)((t+3)*1350))%7907==0)c=0xffdfbd;
            if(haze)c=mix(c,tint,haze);
            m->rgb[j][i]=c;
        }
    }
}
static void quay_ground(Market *m)
{
    const float f=m->focal;
    int w=m->w,h=m->h;
    float time=m->time;
    float flicker[512];
    for(int i=0;i<512;i++)flicker[i]=sinf(i*.012271846f);
    for(int row=0;row<h;row++){
        float v=(row-h*.5f)/f;
        float down=m->tilt+v*m->level,fw=m->level-v*m->tilt;
        if(down<.019f)continue;
        float q=down/m->cy,dist=1/q,u=dist/f;
        float x=m->cx+fw*dist*m->s-w*.5f*u*m->c,z=m->cz+fw*dist*m->c+w*.5f*u*m->s;
        float s=(m->cy+.42f)/m->cy;
        for(int col=0;col<w;col++,x+=u*m->c,z-=u*m->s){
            int dock=fabsf(x)<=18 && ((z>=0 && z<=14) || (z>=32 && z<=46));
            int span=x>14.35f && x<17.55f && z>=14 && z<=32;
            Color color;
            if(!dock && !span){
                float a=(x-m->cx)*s+m->cx,b=(z-m->cz)*s+m->cz;
                unsigned i=(unsigned)((a+160)*7),j=(unsigned)((b+160)*43);
                unsigned n=pattern(i*53+j*13);
                float ripple=flicker[((int)(a*21+b*73+time*66))&511]+
                     .8f*flicker[((int)(a*46-b*177+time*81))&511]+(int)(n%15)*.085f;
                int rx=SDL_clamp(col/2+(int)(1.7f*ripple),0,w/2-1);
                int ry=SDL_clamp(row/2+(int)((1.8f+down*5)*ripple),0,h/2-1);
                color=mix(0x061b34,m->reflection[ry][rx],SDL_clamp(160+(int)(ripple*18),48,225));
                if(n%73<2 && ripple>1.48f)color=add_light(color,37,41,50);
                m->inv[row][col]=q/s;
            }else{
                unsigned i=(unsigned)((x+21)*87),j=(unsigned)((z+1)*87);
                unsigned n=pattern(i*781+j*127);
                float dz=fminf(fabsf(z-7),fabsf(z-39));
                int inner=quay_room(x,z);
                int join=(j%24<1 || (i+pattern(j/24)%93)%279<1);
                Color base=span?0x35415a:inner==Q_GALLERY?0x545366:
                    inner==Q_HEARTH?0x211521:inner?0x53313b:0x393344;
                int plank=(int)(pattern(j/24+13*i/421)%29)+(int)(n%11);
                color=join?0x171827:add_light(base,plank,plank*3/4,plank*2/3);
                if((j%24==4 || j%24==20) && i%115==4)color=0xab906e;
                float dx=fabsf(x)-5.3f;
                float light=1/(1+.41f*(dx*dx+dz*dz));
                float iron=hypotf(x-10.7f,z-7);
                if(iron<4.1f)light+=.65f*m->quay.aperture/(1+.47f*iron*iron);
                if(inner){
                    float pane=fabsf(fmodf(fabsf(x)-5.4f,.515f)-.2575f);
                    if(pane>.021f && dz>.64f && dz<3.31f && fmodf(dz,.68f)>.05f)
                        color=mix(color,inner==Q_GALLERY?0xbeb0d4:0xff8751,inner==Q_HEARTH?14:38);
                    float a=(fabsf(x)-10.7f);
                    float shadow=(inner==Q_PRESS?.49f*a*a+.24f*dz*dz:.33f*(a*a+dz*dz));
                    if(inner!=Q_GALLERY && shadow<1.31f)
                        color=mix(color,0x090c1b,SDL_clamp((int)((1.31f-shadow)*227),0,188));
                }
                if(span)light=.06f;
                color=add_light(color,(int)(99*light),(int)(45*light),(int)(9*light));
                if(!inner && (fabsf(z-13.6f)<.042f || fabsf(z-32.4f)<.042f) &&
                   fabsf(x)>1.4f && x<14.35f)color=0xe99955;
                if(span && (fabsf(x-14.66f)<.045f || fabsf(x-17.25f)<.045f))color=0x94d2c9;
                if(!inner){
                    int wet=quay_weather(&m->quay,m->player.clock);
                    int yy=SDL_clamp(row/2+(int)(n%3),0,h/2-1);
                    color=mix(color,m->reflection[yy][col/2],(wet==SKY_STORM || wet==SKY_RAIN?97:36)+n%16);
                }
                m->inv[row][col]=q;
            }
            m->rgb[row][col]=color;
        }
    }
}
/* Small points are depth tested individually, so the architecture can
   disappear gradually as one walks inside the scan. */
static void quay_point(Market *m,Vec p,Color color,float size)
{
    Vec v=eye(m,p);
    if(v.z<.22f)return;
    float scale=m->focal/v.z;
    int x=(int)(m->w*.5f+v.x*scale),y=(int)(m->h*.5f-v.y*scale);
    int r=SDL_clamp((int)(size*scale),0,3);
    if(x<r || y<r || x+r>=m->w || y+r>=m->h)return;
    for(int j=y-r;j<=y+r;j++)for(int i=x-r;i<=x+r;i++){
        if(m->inv[j][i]*v.z>1)continue;
        m->rgb[j][i]=color;m->inv[j][i]=1/v.z;
    }
}
static void quay_lamp(Market *m,float x,float y,float z,float r,Color c)
{
    section(m,x,y-r,z,r*.9f,r*.9f,r*2,1,c);
    section(m,x,y+r,z,r*1.45f,r*.58f,.073f,1,0x201825);
    section(m,x,y-r-.052f,z,r*.75f,r*1.22f,.052f,1,0x2c2837);
}
static void quay_chain(Market *m,Vec a,Vec b,float dip,int count,int bulbs)
{
    Vec last=a;
    for(int k=1;k<=count;k++){
        float v=(float)k/count;
        Vec c={a.x+(b.x-a.x)*v,a.y+(b.y-a.y)*v-4*dip*v*(1-v),a.z+(b.z-a.z)*v};
        face(m,last,c,(Vec){c.x,c.y+.023f,c.z},(Vec){last.x,last.y+.023f,last.z},0x15172c);
        if(bulbs && k%2 && !m->mirror){
            box(m,c.x,c.y-.14f,c.z,.026f,.15f,.026f,0x211a28);
            quay_lamp(m,c.x,c.y-.203f,c.z,.068f,k%6==1?0x8be0d5:0xffd282);
        }
        last=c;
    }
}
