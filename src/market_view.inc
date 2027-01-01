static int clear_shoulder(const Market *m,float aim,float offset)
{
    const Walker *p=&m->player;
    float dx=m->cx+offset*m->c-p->x,dz=m->cz-offset*m->s-p->z;
    int steps=1+(int)(hypotf(dx,dz)/.09f);
    for(int i=1;i<=steps;i++){
        float f=(float)i/steps;
        if(!clear_above(p,p->x+dx*f,p->z+dz*f,.15f,aim+(m->cy-aim)*f))return 0;
    }
    return 1;
}
/* Smooth yaw only on the chase rig. Pitch up over walls instead of snapping
   through the driver's seat when there is no space for a horizontal boom. */
static void camera(Market *m)
{
    Walker *p=&m->player;
    if(m->view.first && !p->talk){
        m->heading=listener_yaw(m);
        m->s=sinf(m->heading);m->c=cosf(m->heading);
        m->cx=p->x;m->cz=p->z;m->cy=m->avatar==2?.78f:1.55f;
        if(p->driver){
            m->cx+=1.1f*sinf(p->angle);m->cz+=1.1f*cosf(p->angle);
            m->cy=1.83f;
        }
        float a=.035f+m->orbit.pitch;
        m->tilt=sinf(a);m->level=cosf(a);
        world(m);return;
    }
    if(p->room){room_camera(m);return;}
    if(p->talk){
        m->heading=-.386f;m->cx=-1.95f;m->cy=1.42f;m->cz=.31f;
        m->s=sinf(m->heading);m->c=cosf(m->heading);
        m->tilt=sinf(.07f);m->level=cosf(.07f);
        world(m);return;
    }
    int driving=p->driver!=0;
    float desire=(driving?7.6f+.1f*fabsf(p->speed):3.85f)*(1+m->orbit.zoom);
    float rate=m->radius==0?1:.22f;
    float delta=remainderf(listener_yaw(m)-m->heading,6.28318531f);
    m->heading=remainderf(m->heading+delta*(driving && !m->orbit.dragging?rate:1),6.28318531f);
    m->s=sinf(m->heading);m->c=cosf(m->heading);
    m->radius+=rate*(desire-m->radius);
    float pitch=(driving?.263f:.058f)+m->orbit.pitch;
    float reach=m->radius*cosf(pitch),dist=0;
    float aim=driving?2.11f:fminf(1.65f,.43f*m->radius);
    float slope=tanf(pitch);
    while(dist+.08f<=reach && clear_above(p,p->x-(dist+.08f)*m->s,p->z-(dist+.08f)*m->c,
                                         .15f,aim+(dist+.08f)*slope))
        dist+=.08f;
    float extra=dist+.08f>=reach?0:acosf(SDL_clamp(dist/m->radius,0.f,1.f))-pitch;
    m->lift=fmaxf(extra,m->lift-.065f);
    float angle=fminf(1.5707963f,pitch+m->lift);
    m->tilt=sinf(angle);m->level=cosf(angle);
    m->cx=p->x-m->radius*m->level*m->s;m->cz=p->z-m->radius*m->level*m->c;
    /* Lower the aim point at the closest zoom to keep both boots in shot. */
    m->cy=aim+m->radius*m->tilt;
    if(!driving){
        float offset=.68f*m->level;
        while(offset>.025f && !clear_shoulder(m,aim,offset))offset*=.56f;
        if(offset<=.025f)offset=0;
        m->cx+=offset*m->c;m->cz-=offset*m->s;
    }
    world(m);
}
static void viewport(Market *m,int w,int mirror)
{
    m->w=w;m->h=w*9/16;m->mirror=mirror;
    m->focal=w*(m->player.driver?.52f:.55f);
    if(m->view.first && !m->player.talk)m->focal=w*.55f/(1+m->orbit.zoom);
    if(!m->creamery.inside && !m->player.room && !m->player.driver && !m->player.talk)
        m->focal-=w*.171f*m->creamery.reveal;
    for(int y=0;y<m->h;y++)memset(m->inv[y],0,w*sizeof(float));
}
static void skyline(Market *m)
{
    int w=m->w,h=m->h;
    const Atlas *sky=&m->art[HORIZON];
    if(sky->bytes && !m->mirror){
        int column[MAX_W];
        for(int x=0;x<w;x++){
            float a=m->heading+atanf((x-w*.5f)/m->focal);
            float u=fabsf(remainderf(a/3.14159265f+.26f,2));
            column[x]=SDL_min(sky->w-1,(int)(u*sky->w));
        }
        int horizon=h/2-(int)(m->focal*m->tilt/fmaxf(.22f,m->level));
        for(int y=0;y<h;y++){
            int row=SDL_clamp((int)((.89f+(y-horizon)/(w*.423f))*sky->h),0,sky->h-1);
            const Uint8 *p=sky->bytes+row*sky->w*4;
            for(int x=0;x<w;x++){
                const Uint8 *b=p+4*column[x];
                m->rgb[y][x]=(b[0]<<16)|(b[1]<<8)|b[2];
            }
        }
        return;
    }
    for(int y=0;y<h;y++){
        int q=SDL_min(256,y*510/h);
        fill(m,0,y,w,1,mix(0x87569e,0xf3b0bf,q));
    }
    if(m->mirror || m->level<.72f)return;
    int horizon=h/2-(int)(m->focal*m->tilt/m->level);
    for(int layer=0;layer<2;layer++)for(int i=0;i<188;i++){
        unsigned n=pattern(201*layer+i);
        float angle=remainderf(i*(6.28318531f/188)-m->heading,6.28318531f);
        if(fabsf(angle)>1)continue;
        int x=w/2+(int)(tanf(angle)*m->focal);
        int span=w*(9+(int)(n%25))/640;
        int top=horizon-(int)((36+(n>>8)%96)*w/(layer?910:650));
        Color col=mix(layer?0x745381:0x996da2,0xf2bfde,(n>>16)%60);
        fill(m,x,top,span,horizon-top+1,col);
        fill(m,x+span/3,top-7,span/2,9,col);
        fill(m,x+span/3,top-17,1,20,col);
        fill(m,x+span/3,top-17,2,2,0xff769e);
        for(int j=top+4;j<horizon;j+=5)
            if(pattern((unsigned)j+n)%4==0)fill(m,x+2,j,span/3,2,0xffbf99);
    }
}
static void pavement(Market *m)
{
    int sky=sky_at(m->player.clock);
    int stride=m->quality==HIGH?2:3;
    int rw=m->w/stride,rh=rw*9/16;
    for(int y=0;y<m->h;y++){
        float a=(y-m->h*.5f)/m->focal;
        float q=(m->tilt+a*m->level)/m->cy;
        if(q<.007f)continue;
        float z=1/q,d=z*(m->level-a*m->tilt),u=z/m->focal;
        float wx=m->cx+d*m->s-u*m->c*m->w*.5f,wz=m->cz+d*m->c+u*m->s*m->w*.5f;
        float dx=u*m->c,dz=-u*m->s;
        int fog=SDL_clamp((int)(z*5.8f)-25,0,240);
        for(int x=0;x<m->w;x++,wx+=dx,wz+=dz){
            float nx=fminf(fabsf(wx),fabsf(wx-22)),nz=fminf(fabsf(wz-23),fabsf(wz-1));
            if(wx>33)nx=fabsf(wx-22*floorf((wx+11)/22));
            if(wz>34)nz=fminf(fabsf(wz-45),fabsf(wz-67));
            float edge=fminf(nx,nz);
            unsigned i=(unsigned)((wx+256)*36),j=(unsigned)((wz+256)*36);
            unsigned n=pattern(i*193+j*311);
            unsigned patch=pattern((i/18)*19+(j/10)*277);
            Color c=edge<3?0x32263f:0x55445f;
            if(m->art[SURFACE].bytes){
                Color aggregate=sample_wall(m,edge<3?ASPHALT:CONCRETE,
                    ((i*7u)%1024u)/1024.f,((j*7u)%1024u)/1024.f);
                c=mix(c,aggregate,edge<3?177:119);
            }
            if(edge>3 && (i%54<2 || j%54<2))c=0x221d31;
            if(edge<3 && (i%153<1 || j%158<1))c=0x1e152d;
            if(edge<.065f && (nx<nz?j:i)%119u<57 && fmaxf(nx,nz)>2.8f)c=0xbf8978;
            if(fabsf(edge-2.74f)<.055f)c=0xbb8f9e;
            if(nx<2.2f && nz>3 && nz<5.9f && j%21<10)c=0xa392ac;
            if(wx>24 && wx<42 && wz>25 && wz<43){
                float u=wx-33,v=wz-34,r=u*u+v*v;
                if(r<53)c=mix(c,0x231932,129);
                if(fabsf(r-51)<1.5f || fabsf(r-13)<.7f || fabsf(r-2.2f)<.21f)
                    c=linked(&m->player)==RELAYS?0x86ffe7:0xe0a578;
                for(int k=0;k<RELAYS;k++){
                    Block b=blocks[FIRST_SPEAKER+k];
                    float a=b.x-33,h=b.z-34;
                    if(r>2.2f && r<51 && u*a+v*h>0 && fabsf(u*h-v*a)<.57f)
                        c=m->player.patch[k]?accents[k]:0x85617b;
                }
            }
            int noise=(n&7)+(patch&3);
            c=add_light(c,noise,noise,noise);
            if(m->quality!=LITE){
                int ripple=(int)((n>>8)&15)-7;
                int row=SDL_clamp((y+ripple+(int)(patch%13)-6)/stride,0,rh-1);
                int col=SDL_clamp((x+(int)((n>>16)%5)-2)/stride,0,rw-1);
                Color reflected=m->reflection[row][col];
                int wet=(edge<3?76:32)+(int)(patch%55)+(int)((n>>12)&31);
                if((reflected>>16)>220)wet+=39;
                if(sky==SKY_CLEAR)wet=wet*2/3;
                if(sky==SKY_STORM)wet+=17;
                c=mix(c,reflected,wet);
            }else if(edge>1.6f && edge<2.9f)c=mix(c,wx<0?GOLD:0xbd76a0,(int)(n%80));
            /* Local spill under the paper lanterns, anchored to the stalls. */
            if(wx<.6f && wx> -5 && wz>1 && wz<14){
                float lx=wx+2.57f,lz=fminf(fabsf(wz-5),fabsf(wz-10));
                float spill=fmaxf(0,1-.097f*lx*lx-.065f*lz*lz);
                int level=(int)(spill*spill*(61+(patch&31)));
                c=add_light(c,level,level/2,level/7);
            }
            m->rgb[y][x]=mix(c,0xc29dca,fog);
            m->inv[y][x]=q;
        }
    }
}
/* Bounded, separable glow on a coarse light grid. */
typedef struct { int r,g,b; } Light;
static Light average(Light a,Light b,Light c)
{
    return (Light){(a.r+b.r*2+c.r)/4,(a.g+b.g*2+c.g)/4,(a.b+b.b*2+c.b)/4};
}
/* The bolt is drawn on the sky before the city, so roofs occlude it. */
static void sky_bolt(Market *m)
{
    if(m->weather.bolt<=0)return;
    unsigned seed=pattern(m->weather.strike*1327u);
    int start=m->w/2+(int)(seed%(m->w/4))-m->w/8;
    int h=m->h*9/20;
    for(int branch=0;branch<3;branch++){
        int x=start,step=m->h/24;
        for(int y=0;y<h;y+=step){
            int split=branch && y>=branch*step*3;
            int bend=(int)(pattern(seed+y+(split?branch:0))%35)-17;
            int next=x+bend+(split?(branch==1?-12:14):0);
            if(!branch || split)for(int k=0;k<step;k++){
                int u=x+(next-x)*k/step;
                for(int i=-7;i<=7;i++){
                    if(u+i<0 || u+i>=m->w)continue;
                    int amp=(int)((abs(i)<(branch?1:2)?255:64-8*abs(i))*m->weather.bolt);
                    Color *c=&m->rgb[y+k][u+i];
                    *c=mix(*c,0xe2fdff,amp);
                }
            }
            x=next;
        }
    }
}
static void finish(Market *m)
{
    int w=m->w,h=m->h;
    int sky=sky_at(m->player.clock),hour=m->player.clock/60%24;
    int dark=night_at(m->player.clock),dawn=hour>=6 && hour<9;
    Color tint=sky==SKY_STORM?0x081a38:dark?0x120c33:sky==SKY_RAIN?0x27304c:0xffc078;
    int wet=sky==SKY_RAIN || sky==SKY_STORM;
    int shade=(dark?92:dawn && !wet?29:0)+(sky==SKY_STORM?82:wet?44:0);
    int flash=(int)(m->weather.bolt*m->weather.bolt*49);
    if(!m->player.room && !m->creamery.inside && !m->quay.inside && (shade || sky==SKY_FOG || flash)){
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            Color c=m->rgb[y][x];
            int bright=(c>>16)>223 || ((c>>8)&255)>209;
            c=mix(c,tint,bright?shade/4:shade);
            if(sky==SKY_FOG){
                int haze=(int)fmaxf(0,174-m->inv[y][x]*1080);
                c=mix(c,dark?0x6b6488:0xcbb8c7,haze);
            }
            if(flash)c=add_light(c,flash/2,flash*3/4,flash);
            m->rgb[y][x]=c;
        }
    }
    if(m->quality!=LITE){
        Light light[MAX_H/8+3][MAX_W/8+3]={0};
        for(int y=0;y<h;y+=2)for(int x=0;x<w;x+=2){
            Color c=m->rgb[y][x];
            int r=c>>16,g=(c>>8)&255,b=c&255;
            if(r<229 && g<216)continue;
            /* Preserve detail in the projected highlights while letting
               the candles bloom. The film already casts light on the room. */
            if(m->creamery.inside && (b>140 || r<g))continue;
            Light *l=&light[1+y/8][1+x/8];
            l->r+=r;l->g+=g;l->b+=b;
        }
        for(int k=0;k<3;k++){
            for(int j=1;j<=h/8+1;j++){
                Light last={0};
                for(int i=1;i<=w/8;i++){
                    Light t=light[j][i];
                    light[j][i]=average(last,t,light[j][i+1]);last=t;
                }
            }
            for(int i=1;i<=w/8;i++){
                Light last={0};
                for(int j=1;j<=h/8+1;j++){
                    Light t=light[j][i];
                    light[j][i]=average(last,t,light[j+1][i]);last=t;
                }
            }
        }
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            int i=(x+4)/8,j=(y+4)/8,u=(x+4)%8,v=(y+4)%8;
            Light a=light[j][i],b=light[j][i+1],c=light[j+1][i],d=light[j+1][i+1];
            if(!(a.r|b.r|c.r|d.r))continue;
#define GLOW(k) ((((8-u)*a.k+u*b.k)*(8-v)+((8-u)*c.k+u*d.k)*v)>>11)
            m->rgb[y][x]=add_light(m->rgb[y][x],GLOW(r),GLOW(g),GLOW(b));
#undef GLOW
        }
    }
    if(m->player.room || m->creamery.inside || m->quay.inside || !wet)return;
    int drops=m->quality==LITE?45:m->quality==STANDARD?128:335;
    if(sky==SKY_STORM)drops*=3;
    for(int i=0;i<drops;i++){
        unsigned n=pattern(i*73);
        int t=(int)(m->time*(float)(210+n%280));
        int y=(int)((n+(unsigned)t)%h),x=(int)(((n>>8)-(unsigned)(t/5))%w);
        int length=(2+i%4)*(m->quality==HIGH?2:1)+(sky==SKY_STORM?5:0);
        for(int k=0;k<length && y+k<h && x>=k/4;k++){
            Color *c=&m->rgb[y+k][x-k/4];
            *c=mix(*c,0xffe2fd,20+(n>>16)%36);
        }
    }
}
