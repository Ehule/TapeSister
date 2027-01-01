/* Sestra's sister building. The upper west wall is set back 1.83 m from
   the inside face of the lower one. The landing and its metal rail occupy
   the step. The street entrance and the projection are additions here. */
static const Block creamery_plinths[]={
    {-1.40f,6.55f,.45f,3.1f,.23f},{1.40f,6.55f,.45f,3.1f,.23f},
    {-3.085f,6.55f,1.05f,3.1f,.44f},{-3.225f,10.32f,.76f,1.6f,1.16f},
    {-2.14f,3.79f,1.24f,.59f,.52f},{2.26f,3.35f,1.26f,.72f,.47f}
};

/* Each bit is a clear pane, read from the top left. Keep the missing
   panes different in the two industrial sashes. */
static Color creamery_pane(int which,int i,int j,int inside)
{
    static const unsigned mask[2][4]={{15,21,6,31},{3,7,7,12}};
    unsigned n=pattern(which*59+i*17+j*71);
    int lit=mask[which][j]>>i&1;
    if(inside)return lit?mix(0x2799fa,0x8ceeff,(int)(j*35+n%49)):
                         mix(0x0d1320,0x314660,n%122);
    return mix(0x161b31,lit?0x6784a0:0x30405a,47+n%111);
}
static void creamery_sash(Market *m,float x,float y,float z,float w,float h,
                          int which,int inside)
{
    float dx=(w-.08f)/5,dy=(h-.08f)/4;
    box(m,x,y,z,w,h,.058f,0x191924);
    for(int j=0;j<4;j++)for(int i=0;i<5;i++){
        Color c=creamery_pane(which,i,j,inside);
        float a=x+(i-2.5f)*dx,b=y+.04f+(3-j)*dy;
        face(m,(Vec){a,b,z-.032f},(Vec){a+dx-.028f,b,z-.032f},
             (Vec){a+dx-.028f,b+dy-.028f,z-.032f},(Vec){a,b+dy-.028f,z-.032f},c);
    }
    box(m,x,y-.078f,z-.058f,w+.16f,.078f,.16f,inside?0x444e61:0x767584);
    box(m,x,y+h,z-.042f,w+.13f,.048f,.13f,inside?0x475978:0x878699);
}

static void creamery_ivy(Market *m,float edge,int side)
{
    /* Unequal lengths leave the chalk white return wall visible below. */
    for(int i=0;i<16;i++){
        unsigned n=pattern(431*i+side*67);
        float x=edge+(side?1:-1)*(.07f+i*.142f);
        float end=fmaxf(.08f,.19f*i-.09f*(n%10));
        float top=4.39f-.048f*((n>>6)%5);
        box(m,x,end,-.095f,.19f,top-end,.16f,mix(0x132334,0x21604b,n%97));
        if(m->mirror)continue;
        for(int k=0;k<10;k++){
            unsigned leaf=pattern(n+k);
            float u=x+.013f*((int)(leaf%19)-9),v=top-(top-end)*k*.106f;
            float r=.052f+.009f*(leaf%10),d=-.19f-.001f*(leaf%47);
            face(m,(Vec){u-r,v,d},(Vec){u,v+r*.74f,d},(Vec){u+r,v+.041f,d},
                 (Vec){u+.022f,v-r*1.4f,d},mix(0x10182c,0x568061,leaf%165));
        }
    }
}

/* A pair of sliding leaves keeps the street and the aisle free. The
   lamp behind the door is visible through the wired glass and the gap. */
static void creamery_door(Market *m,int outside)
{
    float open=m->creamery.open;
    Color light=outside?0xffe8ab:0x86b7d5;
    box(m,0,0,-.026f,2.35f,2.94f,.05f,0x242233);
    box(m,0,.012f,-.059f,2.08f,2.79f,.015f,light);
    for(int side=-1;side<=1;side+=2){
        float x=side*(.544f+.97f*open);
        box(m,x,.027f,-.103f,1.045f,2.79f,.064f,0x24242f);
        box(m,x,.135f,-.142f,.871f,1.18f,.022f,0x343548);
        for(int j=0;j<3;j++)for(int i=-1;i<=1;i++)
            box(m,x+i*.30f,1.405f+j*.434f,-.141f,.268f,.396f,.018f,
                mix(light,0x38253a,(int)(pattern(i+5*j+11*side+14)%68)+(!outside)*94));
        box(m,x-side*.424f,.84f,-.187f,.041f,.51f,.058f,0xe6b674);
    }
    box(m,0,.006f,-.16f,2.31f,.026f,.28f,light);
    box(m,0,2.825f,-.129f,3.93f,.095f,.174f,0x393043);
    if(outside)marquee(m,0,2.94f,-.14f,.049f,"CREAMERY",0xffdf97);
}

/* A second coat of chalk over the street atlas. Recover the visible face
   from the depth buffer before adding the windows, iron and greenery. */
static void creamery_limewash(Market *m)
{
    float du=1/m->focal;
    for(int row=0;row<m->h;row++){
        float v=(m->h*.5f-row)*du,w=m->level+v*m->tilt;
        float vx=w*m->s-m->w*.5f*du*m->c,vz=w*m->c+m->w*.5f*du*m->s;
        float vy=v*m->level-m->tilt;
        for(int col=0;col<m->w;col++,vx+=du*m->c,vz-=du*m->s){
            float q=m->inv[row][col];
            if(q<.027f)continue;
            float d=1/q,x=m->cx+vx*d,z=m->cz+vz*d,y=m->cy+vy*d;
            if(fabsf(y)<.004f && z>44 && z<48 && x>92 && x<98){
                /* Leave the road grain and wet reflections visible in the
                   wedge of lamplight as the two leaves slide apart. */
                float reach=48-z,offset=fabsf(x-95+.26f*reach);
                float width=.038f+.97f*m->creamery.open+.026f*reach;
                float falloff=fmaxf(0,1-offset/(1.22f+.27f*reach));
                float seam=SDL_clamp(.5f+(width-offset)/(.067f+.13f*reach),0.f,1.f);
                float fade=1-.25f*reach;
                int light=(int)(fade*fade*(162*seam+49*falloff));
                m->rgb[row][col]=add_light(m->rgb[row][col],light,light*4/5,light/2);
                continue;
            }
            if(x<92.98f || x>105.02f || z<47.98f || z>62.02f || y<.005f || y>15.84f)continue;
            int side=fabsf(x-93)<.008f || fabsf(x-(y<4.22f?105:y<7.67f?103:102.4f))<.008f;
            if(!side && fabsf(z-62)>.008f && fabsf(z-(y<7.67f?48:49))>.008f)continue;
            float u=side?z-47.92f:x-92.89f;
            unsigned i=(unsigned)(u*78),j=(unsigned)(y*78);
            unsigned grit=pattern(i*73+j*139),pock=pattern(i/5*97+j/4*113);
            Color c=m->rgb[row][col];
            if(m->art[SURFACE].bytes){
                float a=u*.141f,b=y*.143f;
                Color gritwall=sample_wall(m,CONCRETE,a-floorf(a),1-(b-floorf(b)));
                int shade=(gritwall>>8)&255;
                int weather=SDL_clamp(47+(115-shade)/2+(int)(pock%12),28,135);
                c=mix(c,gritwall,weather);
            }
            if(j%19==0)c=mix(c,0x493e4e,31+grit%39);
            if(j%19==1)c=mix(c,0xfef5db,17+grit%27);
            if(i%146<3 && j%95<3)c=mix(c,0x453744,149);
            if(y<.89f)c=mix(c,0x3e3946,(int)((.89f-y)*(88+grit%59+pock%64)));
            if(z<48.02f){
                float dx=fabsf(x-95),dy=y-1.42f;
                float g=1/(1+1.8f*dx*dx+1.3f*dy*dy);
                if(dx<1.29f && y<3.02f)c=mix(c,0x231d32,132);
                if(y<3.59f && dx<1.73f)c=mix(c,0xffbe68,(int)(g*(92+142*m->creamery.open)));
                if(x>102.62f && y>2.14f)c=mix(c,0x28333c,(int)((x-102.62f)*49));
            }
            int grain=grit%13;
            m->rgb[row][col]=add_light(c,grain,grain,grain);
        }
    }
}

static void creamery_outside(Market *m)
{
    world(m);
    if((99-m->cx)*m->s+(55-m->cz)*m->c < -11)return;
    float range=hypotf(m->cx-99,m->cz-55);
    int blue=night_at(m->player.clock) || sky_at(m->player.clock)==SKY_STORM;
    Color chalk=blue?0x7487ad:0xd3cfcc,edge=blue?0x505c7a:0x9393a0;
    /* Three rooflines and the flue fit the collision block (93..105,
       48..62). Even in the reflection pass the skyline steps down. */
    box(m,99,0,55,12,4.22f,14,chalk);
    box(m,98,4.22f,55,10,3.45f,14,chalk);
    box(m,97.7f,7.67f,55.5f,9.4f,8.16f,13,chalk);
    if(!m->mirror && range<34)creamery_limewash(m);
    box(m,97.7f,15.83f,55.5f,9.48f,.14f,13.08f,edge);
    box(m,98,7.58f,55,10.13f,.15f,14.1f,edge);
    box(m,99,4.15f,55,12.12f,.12f,14.11f,edge);
    section(m,94.1f,15.96f,60.6f,.36f,.34f,.92f,1,edge);
    section(m,94.1f,16.77f,60.6f,.39f,.39f,.22f,1,0x394355);
    if(range>58)return;
    for(int side=0;side<4;side++){
        const float ox[]={93,102.4f,102.4f,93},oz[]={49,49,62,62};
        model(m,ox[side],oz[side],-side*1.57079633f);
        if(m->bz>=0)continue;
        float span=side%2?13:9.4f;
        for(int i=0;i<3;i++)
            box(m,.112f+i*(span-.224f)*.5f,7.73f,-.035f,.168f,8.1f,.14f,edge);
        box(m,span*.5f,14.78f,-.021f,span,.11f,.115f,edge);
        for(int i=0;i<2;i++)
            creamery_sash(m,span*(.24f+.52f*i),10.48f,-.056f,1.83f,2.07f,i,0);
    }
    if(m->cx>105 || m->cx<93){
        int east=m->cx>105;
        model(m,east?105:93,east?48:62,east?-1.57079633f:1.57079633f);
        for(int i=0;i<3;i++)creamery_sash(m,3.44f+4*i,1.09f,-.065f,2.04f,1.91f,i&1,0);
        if(east)creamery_ivy(m,0,1);
        model(m,east?103:93,east?48:62,east?-1.57079633f:1.57079633f);
        for(int i=0;i<3;i++)creamery_sash(m,2.19f+4*i,4.85f,-.061f,1.86f,1.93f,i&1,0);
    }
    if(m->cz>62){
        model(m,105,62,3.14159265f);
        for(int i=0;i<3;i++)creamery_sash(m,2.6f+3.04f*i,1.1f,-.056f,1.79f,1.91f,i&1,0);
    }
    if(m->cz<48){
        model(m,93,48,0);
        for(int i=0;i<4;i++)
            box(m,.114f+i*3.26f,0,-.025f,.158f,7.65f,.118f,edge);
        box(m,6,0,-.029f,12,.31f,.116f,edge);
        box(m,6,3.62f,-.044f,12,.056f,.107f,edge);
        for(int i=0;i<3;i++)
            creamery_sash(m,i?1.77f+3.26f*i:1.99f,4.76f,-.067f,1.61f,1.97f,i&1,0);
        creamery_sash(m,5.08f,.92f,-.067f,1.79f,2,1,0);
        /* A folded rain leader and its run across the limewash. */
        box(m,7.39f,0,-.09f,.096f,3.3f,.091f,0x555064);
        box(m,8.62f,3.24f,-.091f,2.55f,.086f,.085f,0x555064);
        box(m,9.89f,3.24f,-.089f,.093f,4.34f,.095f,0x555064);
        for(int j=0;j<3;j++)box(m,7.39f,.31f+1.32f*j,-.101f,.195f,.083f,.113f,0x423a48);
        box(m,6.82f,1.51f,-.134f,.47f,.66f,.228f,0x64545a);
        box(m,6.82f,1.55f,-.251f,.406f,.572f,.035f,0x837574);
        for(int j=0;j<4;j++)box(m,6.82f,1.62f+j*.061f,-.277f,.303f,.026f,.038f,0x342937);
        box(m,6.82f,2.164f,-.103f,.053f,.774f,.075f,0x483945);
        box(m,7.11f,2.903f,-.104f,.581f,.044f,.073f,0x483945);
        for(int i=0;i<8;i++){
            float x=6.59f+i*.38f;
            float y=3.265f+.009f*(i-3)*(i-3);
            box(m,x,y,-.131f,.39f,.032f,.057f,0x281c30);
        }
        if(range<32 && !m->mirror)for(int i=0;i<90;i++){
            unsigned n=pattern(i*71);
            box(m,.12f+.01f*(n%1169),.019f*((n>>10)%37),-.094f,
                .021f+.01f*(n%14),.047f,.012f,mix(edge,0x373140,n%127));
        }
        creamery_ivy(m,12,0);
        model(m,95,48,0);
        creamery_door(m,1);
    }
    world(m);
}

/* Board-formed concrete. Sample the grain in metres so that repairs, tie
   holes and the line of flaking grey paint stay put when the head turns.
   The west plinth casts a small pool of amber on the wall behind it. */
static Color creamery_concrete(float u,float y,float z,float x,int side)
{
    unsigned i=(unsigned)((u+8)*64),j=(unsigned)((y+1)*64);
    unsigned n=pattern(i*131+j*887),course=pattern(j/13*457+i/236);
    unsigned chip=pattern(i/6*83+j/4*323);
    float lower=fmaxf(0,1-y*.147f);
    int band=(int)(lower*149)+(int)(course%13);
    Color c=mix(0x242537,0x694941,band);
    float dy=y-10.96f,dx=fabsf(x+.95f)-2.22f,dz=12.14f-z;
    float sky=1/(1+.16f*dy*dy+.24f*dx*dx+.29f*dz*dz);
    c=mix(c,0x7398bd,(int)(163*sky));
    if(y<1.42f && (chip%113+(n%32)>35))c=mix(c,0x1e2130,100+chip%64);
    if(y>2){
        unsigned stain=pattern((i/11)*311),streak=pattern((i/3)*631);
        if(stain%6==0 && y>5.6f+.042f*(streak%137))
            c=mix(c,0x36252f,9+stain%22+streak%18);
    }
    if(j%13==0)c=mix(c,0x221a25,32+course%39);
    if(i%84<3 && j%63<3)c=mix(c,0x171220,148);
    if(i%236==0)c=mix(c,0x332730,51);
    if(side && x<0 && y<7.112f && z>6.04f && z<7.12f){
        unsigned streak=pattern(i*237);
        if(z<6.19f || y>7.112f-.069f*(streak%113))c=mix(c,0x100e18,147+streak%104);
    }
    if(!side && z>12 && y>5 && x>-.74f && x<-.15f){
        unsigned run=pattern(i*277);
        if(y>5.5f+.028f*(run%135))c=mix(c,0x211824,38+run%54);
    }
    float spill=0;
    if(y<5){
        float v=z-10.33f,h=y-1.36f,d=x+3.22f;
        spill=1/(1+1.65f*d*d+.74f*v*v+1.16f*h*h);
        float b=fmaxf(0,fabsf(z-6.55f)-1.48f),a=fabsf(x)-1.4f;
        spill+=.69f/(1+.65f*a*a+1.3f*b*b+.76f*y*y);
        if(!side && z>12)spill+=.29f/(1+.3f*x*x+.71f*y*y);
    }
    if(y<5.613f && z<6.35f)c=mix(c,0x150e1d,(int)(34*fminf(4,6.35f-z)));
    int r=(int)(n%11+chip%6);
    return add_light(c,r+(int)(170*spill),r+(int)(102*spill),r+(int)(31*spill));
}

static Color creamery_slab(float x,float z)
{
    unsigned i=(unsigned)((x+4)*78),j=(unsigned)(z*78),n=pattern(i*901+j*31);
    int grit=(int)(n%13+pattern(i/19*37+j/19*521)%5);
    float a=fabsf(x)-1.4f,b=fmaxf(0,fabsf(z-6.55f)-1.51f);
    float c=x+3.22f,d=z-10.32f;
    float light=.77f/(1+5*a*a+3*b*b)+.8f/(1+2*c*c+1.7f*d*d);
    float h=z-11.56f;
    light+=.7f/(1+3.4f*h*h+.25f*x*x);
    float tile=fabsf(z-6.55f);
    float rim=tile-.36f*floorf(tile/.36f+.5f);
    light+=.32f/(1+12*a*a+98*rim*rim+7*b*b);
    Color base=i%141==0 || j%148==0?0x100f18:0x1d1821;
    if(b<.14f && fabsf(a)<.36f)base=0x120f17;
    if(z<6.045f)base=mix(base,0x0c0819,(int)(16*(6.045f-z)));
    return add_light(base,grit+(int)(107*light),grit+(int)(59*light),grit+(int)(19*light));
}

/* One depth-writing pass for the shell. The same inverse depth used by
   polygon() lets every solid object occlude its own pool of light.
   When the ray clears the west parapet it continues into the upper bay. */
static void creamery_shell(Market *m)
{
    float left=1/(3.625f+m->cx),right=1/(3.625f-m->cx),upper=1/(5.455f+m->cx);
    float back=1/(12.14f-m->cz),front=1/m->cz,top=1/(14.71f-m->cy),floorq=1/m->cy;
    float du=1/m->focal;
    float deck=m->cy>5.813f?5.813f:5.613f;
    for(int row=0;row<m->h;row++){
        float v=(m->h*.5f-row)*du,w=m->level+v*m->tilt;
        float vy=v*m->level-m->tilt,qy=vy>0?vy*top:-vy*floorq;
        float plane=vy/(deck-m->cy);
        float vx=w*m->s-m->w*.5f*du*m->c,vz=w*m->c+m->w*.5f*du*m->s;
        for(int col=0;col<m->w;col++,vx+=du*m->c,vz-=du*m->s){
            float qx=vx>0?vx*right:-vx*left,qz=vz>0?vz*back:-vz*front;
            if(vx<0 && vy>(7.112f-m->cy)*qx)qx=-vx*upper;
            float q=qx>qz?qx:qz;
            if(qy>q)q=qy;
            float depth=1/q,x=m->cx+vx*depth,z=m->cz+vz*depth,y=m->cy+vy*depth;
            Color color;
            if(plane>q && m->cz*plane+vz<=6.045f*plane){
                /* Solid, unbroken soffit below, scuffed metal deck above.
                   It reaches both side walls along the entrance half. */
                q=plane;y=deck;x=m->cx+vx/q;z=m->cz+vz/q;
                unsigned a=(unsigned)((x+4)*93),b=(unsigned)(z*93);
                unsigned grain=pattern(43*a+83*b);
                int n=(int)(grain%11+pattern(a/8+b/7*137)%7);
                if(m->cy>deck)color=mix(0x3e3640,0x6d6367,(int)(z*19));
                else color=mix(0x1c1723,0x50404a,(int)(z*23));
                if(b%72<2 || a%133==0)color=mix(color,0x1c1623,58);
                color=add_light(color,n,n,n);
            }else if(q==qy)color=vy<0?creamery_slab(x,z):
                add_light(0x484556,(int)(z*1.89f),((int)(x*78))&7,((int)(z*78))&7);
            else color=creamery_concrete(qx>qz?z:x,y,z,x,qx>qz);
            color=creamery_wash(m,color,x,y,z);
            m->inv[row][col]=q;m->rgb[row][col]=color;
        }
    }
}

/* A small, depth-tested penumbra. A distant votive can be smaller than
   a pixel, so sample it independently of the polygon's raster coverage. */
static void creamery_glint(Market *m,Vec pos,float pulse)
{
    Vec p=eye(m,pos);
    if(p.z<.2f)return;
    float s=m->focal/p.z,r=SDL_clamp(.185f*s,3.f,36.f);
    float x=m->w*.5f+p.x*s,y=m->h*.5f-p.y*s,visible=1/(p.z-.097f);
    if(x< -r || x>m->w+r || y< -r || y>m->h+r)return;
    float scale=1/(r*r);
    for(int j=SDL_max(0,(int)(y-r));j<m->h && j<y+r;j++)
        for(int i=SDL_max(0,(int)(x-r));i<m->w && i<x+r;i++){
            float d=((i-x)*(i-x)+(j-y)*(j-y))*scale;
            if(d>=1 || m->inv[j][i]>visible)continue;
            int light=(int)(pulse*(1-d)/(1+13*d));
            m->rgb[j][i]=add_light(m->rgb[j][i],light,light*7/12,light/8);
        }
}

static void creamery_candle(Market *m,float x,float y,float z,float h,int index)
{
    float phase=index*1.827f,f=m->time*(4.6f+.46f*(index%5))+phase;
    float flame=.069f+.009f*sinf(f)+.007f*cosf(f*2.3f);
    float lean=.012f*sinf(f*1.8f);
    float r=h>.12f?.041f:.033f;
    if(h>.12f)section(m,x,y,z,r,r,h,1,0xeebe80);
    else box(m,x,y,z,2*r,h,2*r,0xc5884f);
    y+=h;
    for(int i=0;i<2;i++){
        float width=i?.016f:.031f,base=y+i*.006f;
        float a=x+width*m->c,b=z-width*m->s;
        float u=x-width*m->c,v=z+width*m->s;
        float dx=-m->s*i*.007f,dz=-m->c*i*.007f;
        face(m,(Vec){u+dx,base,v+dz},(Vec){a+dx,base,b+dz},
             (Vec){x+lean+dx,base+flame*(i?.83f:1.3f),z+dz},
             (Vec){u+dx,base+.024f,v+dz},i?0xffffdc:0xffac39);
    }
    creamery_glint(m,(Vec){x,y+.029f,z},144+16*sinf(f));
}

static void creamery_lights(Market *m)
{
    for(unsigned i=0;i<SDL_arraysize(creamery_plinths);i++){
        Block b=creamery_plinths[i];
        box(m,b.x,0,b.z,b.w,b.h-.042f,b.d,i<4?0x533d37:0x403740);
        box(m,b.x,b.h-.043f,b.z,b.w+.008f,.043f,b.d+.012f,i<4?0x75503a:0x544449);
        for(int k=0;k<22;k++){
            unsigned n=pattern(i*83+k*3);
            box(m,b.x+b.w*.48f-.001f*(n%24),b.h-.027f-.002f*(n%37),
                b.z+b.d*((n>>9)%97*.01f-.48f),.025f,.024f,.087f,0x63453d);
            box(m,b.x+b.w*((n>>6)%83*.01f-.415f),b.h-.028f-.002f*(n%83),
                b.z-b.d*.5f,.023f+.004f*(n%19),.015f+.003f*(n%11),.018f,
                mix(0x68483c,0x291f29,n%197));
        }
        if(i>=4)continue;
        int count=i==3?6:9;
        for(int k=0;k<count;k++){
            unsigned n=pattern(k*731+i*5);
            float x=b.x+(i==2?.395f:0)+.001f*((int)(n%75)-37);
            float z=b.z+(k-(count-1)*.5f)*(i==3?.23f:.36f);
            float h=i==3?.14f+.012f*(n%11):k==8?.159f:.042f;
            creamery_candle(m,x,b.h,z,h,11*i+k);
        }
    }
    /* Low lights stay outside the walkable strip against the far wall. */
    for(int i=-6;i<=6;i++)
        creamery_candle(m,i*.346f,.006f,11.995f,i==2||i==-5?.19f:.046f,63+i);
}

/* The missing pieces of plaster expose staggered courses of old brick. */
static void creamery_patch(Market *m,float x,float y,float z,float scale)
{
    for(int j=-2;j<=2;j++)for(int i=-1;i<=1;i++){
        if((i==-1 && j==-2)||(i==1 && j>=1))continue;
        float u=x+(i+.48f*(j&1))*.209f*scale,v=y+j*.091f*scale;
        unsigned n=pattern((i+2)*233+(j+3)*79);
        box(m,u,v,z,scale*.22f,.103f*scale,.013f,0x483537);
        box(m,u,v+.006f,z-.008f,scale*.19f,.083f*scale,.014f,
            mix(0x6c4136,0xb07957,n%144));
    }
}

/* A salvaged inspection mirror on the long bolt that also carries the
   washer. Three stops bisect the rays to the two sashes and the exposed
   brick, for an eye at the listening seat. Moving away changes the view.
   Only the north wall is silvered in this study. */
static Vec rail_unit(float x,float y,float z)
{
    float s=1/sqrtf(x*x+y*y+z*z);
    return (Vec){x*s,y*s,z*s};
}
static float rail_dot(Vec a,Vec b)
{
    return a.x*b.x+a.y*b.y+a.z*b.z;
}
static Color rail_glass(const Market *m,float x,float y)
{
    if(x < (y>7.112f?-5.455f:-3.625f) || x>3.625f || y<0 || y>14.71f)return 0x2c2739;
    if(y>10.4f && y<12.608f){
        int side=x>-.915f;
        float u=x-(side?1.315f:-3.141f);
        if(fabsf(u)<.982f && (y<10.48f || y>12.55f))return 0x444e61;
        if(fabsf(u)<.915f){
            u+=.875f;
            float v=y-10.52f;
            if(u<0 || u>=1.75f || v<0 || v>=1.99f)return 0x191924;
            int i=(int)(u/.35f),j=(int)(v/.4975f);
            if(u-.35f*i>.322f || v-.4975f*j>.4695f)return 0x191924;
            return creamery_pane(side,i,3-j,1);
        }
    }
    if(y<8.67f && y>6.65f && x<-.92f){
        int second=y<7.6f;
        float scale=second?.76f:1.06f;
        float a=(x+(second?2.97f:1.46f))/scale,b=(y-(second?6.87f:8.31f))/scale;
        int j=(int)floorf(b/.091f),i=(int)roundf(a/.209f-.48f*(j&1));
        if(j>=-2 && j<=2 && i>=-1 && i<=1 && !(i==-1 && j==-2) && !(i==1 && j>=1)){
            unsigned n=pattern((i+2)*233+(j+3)*79);
            if(fabsf(a-(i+.48f*(j&1))*.209f)>.095f || b-j*.091f<.006f)return 0x493338;
            return mix(0x834e37,0xc88b62,n%144);
        }
    }
    if(fabsf(x)<3.3f && y>=1.44375f && y<5.15625f)
        return sample_wall(m,MARCH_SCREEN,.5f+x/6.6f,(5.15625f-y)/3.7125f);
    return creamery_wash(m,creamery_concrete(x,y,12.14f,x,0),x,y,12.14f);
}
static void rail_mirror(Market *m,int stop)
{
    Vec center={-.895f,7.069f,6.018f};
    Vec chair=rail_unit(-.45f-center.x,7.363f-center.y,5.58f-center.z);
    const Vec aims[]={{-3.141f,11.515f,12.058f},{1.315f,11.515f,12.058f},{-1.46f,8.37f,12.096f}};
    Vec a=aims[stop-1];
    Vec w=rail_unit(a.x-center.x,a.y-center.y,a.z-center.z);
    Vec n=rail_unit(chair.x+w.x,chair.y+w.y,chair.z+w.z);
    Vec v=rail_unit(chair.x-w.x,chair.y-w.y,chair.z-w.z);
    Vec u={v.y*n.z-v.z*n.y,v.z*n.x-v.x*n.z,v.x*n.y-v.y*n.x};
    Vec e={m->cx-center.x,m->cy-center.y,m->cz-center.z};
    float dist=rail_dot(e,n),eu=rail_dot(e,u),ev=rail_dot(e,v);
    if(fabsf(dist)<.0001f)return;
    float rx=.133f,ry=.205f;
    int l=m->w,r=0,t=m->h,b=0;
    for(int i=0;i<4;i++){
        float j=i&1?rx:-rx,k=i&2?ry:-ry;
        Vec p=eye(m,(Vec){center.x+j*u.x+k*v.x,center.y+j*u.y+k*v.y,center.z+j*u.z+k*v.z});
        float s=m->focal/fmaxf(p.z,.15f);
        int x=(int)(m->w*.5f+p.x*s),y=(int)(m->h*.5f-p.y*s);
        l=SDL_min(l,x-1);r=SDL_max(r,x+2);t=SDL_min(t,y-1);b=SDL_max(b,y+2);
    }
    for(int j=SDL_max(t,0);j<SDL_min(b,m->h);j++){
        float h=(m->h*.5f-j)/m->focal,f=m->level+h*m->tilt;
        for(int i=SDL_max(l,0);i<SDL_min(r,m->w);i++){
            float x=(i-m->w*.5f)/m->focal;
            Vec d={f*m->s+x*m->c,h*m->level-m->tilt,f*m->c-x*m->s};
            float nd=rail_dot(d,n),q=-nd/dist;
            if(q<=0 || q>1/.15f || q<m->inv[j][i])continue;
            float s=1/q;
            float p=(eu+s*rail_dot(d,u))/rx,k=(ev+s*rail_dot(d,v))/ry;
            float g=p*p+k*k;
            if(g>1)continue;
            unsigned pat=pattern((int)((p+1)*194)*127+(int)((k+1)*241));
            Color c;
            if(g>.75f){
                int lit=SDL_clamp((int)(122-86*p-67*k+pat%24),0,255);
                c=g>.955f || (g<.817f && g>.795f)?0x211725:
                    g>.9f?mix(0x46313a,0xffd091,lit):
                    g>.825f?mix(0x76402d,0xc28048,lit):mix(0x3b2934,0xffdda4,lit);
            }else if(dist<0){
                c=g<.09f?0x4a3134:mix(0x27313a,0x475159,pat%44);
            }else{
                float dz=d.z-2*n.z*nd;
                c=0x292637;
                if(dz>.001f){
                    float a1=(12.058f-m->cz-s*d.z)/dz;
                    c=rail_glass(m,m->cx+s*d.x+a1*(d.x-2*n.x*nd),
                                   m->cy+s*d.y+a1*(d.y-2*n.y*nd));
                }
                c=mix(c,0xc6e4e9,(int)(9+13*g+pat%6));
                /* Edges of the silver have gone, leaving small dark islands. */
                if(g>.64f+.002f*(pat%59))c=mix(c,0x302631,98+pat%104);
                if(fabsf(k+.51f*p+.48f)<.024f)c=mix(c,0xb8edef,27);
            }
            m->inv[j][i]=q;m->rgb[j][i]=c;
        }
    }
}
static void creamery_bracket(Market *m)
{
    float x=-.895f,y=6.77f,z=5.904f;
    box(m,x,y-.076f,5.998f,.135f,.206f,.136f,0x613a36);
    box(m,x,y-.063f,5.949f,.144f,.157f,.048f,0x354950);
    box(m,x,y+.091f,6.008f,.167f,.041f,.141f,0xb47949);
    for(int i=-1;i<=1;i+=2){
        section(m,x+.059f*i,6.902f,5.963f,.011f,.009f,.005f,1,0x593537);
        section(m,x+.059f*i,6.907f,5.963f,.007f,.006f,.003f,1,0xebcc8a);
        box(m,x+.063f*i,6.716f,5.921f,.004f,.117f,.005f,0x63837d);
    }
    if(m->creamery.mirror>=1 && m->creamery.mirror<=3){
        section(m,x,6.902f,6.018f,.032f,.015f,.112f,1,0xc48d5b);
        section(m,x,6.902f,6.018f,.047f,.041f,.012f,1,0x503033);
        section(m,x,6.914f,6.018f,.041f,.032f,.011f,1,0x977042);
        section(m,x,7.014f,6.018f,.026f,.015f,.018f,1,0x70422f);
        rail_mirror(m,m->creamery.mirror);
    }
    if(m->creamery.washer){
        float a=m->creamery.washer==1?creamery_washer_motion():0;
        float dx=.010f*a*sinf(m->time*45),dy=.005f*a*cosf(m->time*39);
        /* Machined rim, bore and a line of light along the shoulder.
           The visual wobble follows the audio meter, without synthesizing
           a second hum. The red keeper closes across the loose side. */
        float cy=y-.011f+dy;
        const float radius[]={.061f,.056f,.048f,.029f,.024f};
        for(int i=0;i<24;i++){
            float u=i*.26179939f,v=u+.26179939f;
            float l=cosf(u),h=sinf(u),r=cosf(v),k=sinf(v);
            int g=SDL_clamp((int)(107+97*h-53*l+2800*dx),0,255);
            Color ring[]={0x181b29,mix(0x513c33,0xffd88d,g),
                mix(0x945433,0xffb854,g),mix(0xf7cd77,0x362339,g)};
            for(int b=0;b<4;b++){
                float s=radius[b],e=radius[b+1];
                face(m,(Vec){x+dx+s*l,cy+s*h,z},(Vec){x+dx+s*r,cy+s*k,z},
                    (Vec){x+dx+e*r,cy+e*k,z},(Vec){x+dx+e*l,cy+e*h,z},ring[b]);
            }
        }
        if(m->creamery.washer==2){
            box(m,x+.054f,y-.023f,z-.008f,.068f,.026f,.041f,0xc24b3d);
            box(m,x+.085f,y-.031f,z-.007f,.012f,.045f,.053f,0xff986b);
        }
    }
    disc(m,x,y,z-.011f,.019f,0x211822);
    disc(m,x,y,z-.014f,.015f,0xaca094);
    box(m,x,y-.002f,z-.016f,.025f,.004f,.004f,0x2c2431);
}

/* The slab suggested by the model is 238 inches deep, from 221 to
   228.871 inches above grade, lower than the separate west parapet. */
static void creamery_mezzanine(Market *m)
{
    face(m,(Vec){-3.625f,5.613f,6.045f},(Vec){3.625f,5.613f,6.045f},
         (Vec){3.625f,5.813f,6.045f},(Vec){-3.625f,5.813f,6.045f},0x756b77);
    box(m,0,5.57f,5.994f,7.224f,.074f,.14f,0x645457);
    for(int i=0;i<9;i++){
        float x=-3.577f+i*.894f;
        box(m,x,5.813f,6.011f,.043f,1.065f,.041f,0x2a2e3c);
        box(m,x,5.813f,6.011f,.093f,.071f,.087f,0x4e5058);
    }
    for(int i=1;i<=8;i++)
        box(m,0,5.813f+.128f*i,6.013f,7.19f,i==8?.046f:.021f,.044f,0x303442);
    for(int i=0;i<31;i++){
        unsigned n=pattern(113*i);
        float x=-3.38f+(n%677)*.01f,y=5.603f+.011f*((n>>10)%15);
        box(m,x,y,6.052f,.043f+.004f*(n%21),.031f,.025f,0x514044);
        if(i%6==1)box(m,x,5.617f,6.128f,.052f,.069f,.214f,0x3a2732);
    }
    if(m->cy<5.613f){
        /* Old service holes break up the dark soffit. */
        for(int i=0;i<16;i++){
            unsigned n=pattern(311*i);
            float x=-3.12f+.01f*(n%626),z=.326f+.014f*((n>>10)%378);
            float r=.047f+(n%16)*.011f;
            face(m,(Vec){x-r,5.604f,z-r},(Vec){x+r,5.604f,z-r*.7f},
                 (Vec){x+r*.69f,5.604f,z+r},(Vec){x-r,5.604f,z+r*.73f},0x25181d);
        }
        taper(m,(Vec){-3.22f,4.42f,6.57f},(Vec){-2.28f,5.61f,5.93f},.013f,.013f,1,0x806453);
    }
    /* Glazed entrance wall, seen from the opposite end of the tower. */
    model(m,0,0,3.14159265f);
    creamery_sash(m,-1.315f,10.48f,-.059f,1.83f,2.07f,0,0);
    creamery_sash(m,3.141f,10.48f,-.059f,1.83f,2.07f,1,0);
    creamery_patch(m,.77f,3.75f,-.03f,.75f);
    creamery_patch(m,-1.68f,3.37f,-.03f,.63f);
    for(int k=-1;k<=1;k+=2){
        box(m,k*2.61f,.11f,-.047f,1.01f,1.87f,.081f,0x40363d);
        for(int j=0;j<9;j++)for(int i=0;i<3;i++)
            box(m,k*2.61f+.316f*(i-1),.127f+j*.205f,-.097f,.298f,.19f,.029f,
                mix(0x251c28,0x625557,pattern(i*541+j)%83));
        box(m,k*2.35f,.46f,-.143f,2.14f,.062f,.058f,0x76605b);
    }
    world(m);
    /* Rusted channels, suspension rods and the six-sided timber repair. */
    for(int i=0;i<4;i++){
        float x=-1.15f+i*1.29f;
        box(m,x,14.264f,2.293f,.073f,.156f,3.97f,0x58342e);
        box(m,x,14.253f,2.293f,.121f,.033f,4.02f,0x894d32);
        if(i<2)box(m,x,13.28f,4.09f,.049f,1.05f,.059f,0x6e4034);
    }
    box(m,-.45f,13.61f,4.09f,2.06f,.055f,.067f,0x784331);
    for(int i=0;i<6;i++){
        float a=i*1.04719755f,b=a+1.04719755f;
        Vec p={1.51f,14.64f,2.21f};
        face(m,p,(Vec){p.x+.83f*cosf(a),p.y,p.z+.83f*sinf(a)},
             (Vec){p.x+.83f*cosf(b),p.y,p.z+.83f*sinf(b)},p,0xae6d3e);
        box(m,p.x+.68f*cosf(a),14.61f,p.z+.68f*sinf(a),.053f,.033f,.053f,0x36232c);
    }
}

static void creamery_gallery(Market *m)
{
    creamery_mezzanine(m);
    creamery_bracket(m);
    box(m,-4.54f,7.012f,6.07f,1.83f,.1f,12.14f,0x46414a);
    for(int k=0;k<7;k++)
        box(m,-3.601f,7.112f,.086f+1.992f*k,.062f,1.03f,.061f,0x201e2b);
    for(int j=1;j<=7;j++)
        box(m,-3.604f,7.112f+.142f*j,6.07f,.042f,j==7?.065f:.024f,12.14f,0x242333);
    for(int i=0;i<4;i++){
        float z=.39f+i*3.8f,y=i<2?5.813f:7.112f;
        section(m,-3.52f,y,z,.074f,.074f,14.71f-y,1,0x61555a);
        box(m,-3.54f,y,z,.17f,.31f,.34f,0x47404b);
    }
    for(int k=0;k<4;k++)box(m,-.915f,14.41f,.39f+k*3.8f,9.08f,.3f,.21f,0x3a3741);
    box(m,-3.497f,3.67f,6.07f,.087f,.095f,12.14f,0x867567);
    box(m,-3.443f,3.70f,6.07f,.025f,.024f,12.14f,0xb7a589);
    for(int i=0;i<7;i++)box(m,-3.551f,3.61f,.361f+1.826f*i,.226f,.208f,.091f,0x38323a);
    section(m,3.503f,0,11.83f,.078f,.078f,14.71f,1,0x241f2b);
    for(int k=0;k<6;k++)section(m,3.503f,.47f+2.48f*k,11.83f,.098f,.098f,.088f,1,0x524958);
    /* One suspended line, almost lost against the black spill. */
    float sway=.036f*sinf(m->time*.62f);
    taper(m,(Vec){-2.76f+sway,4.03f,6.49f},(Vec){-2.76f,14.5f,6.49f},
          .011f,.011f,1,0x191424);
    section(m,-2.76f+sway,3.9f,6.49f,.036f,.031f,.144f,1,0x62494a);
    model(m,-3.625f,12.14f,1.57079633f);
    creamery_patch(m,2.1f,4.84f,-.011f,.7f);
    creamery_patch(m,8.6f,1.97f,-.011f,1.14f);
    for(int i=0;i<42;i++){
        float u=3.32f+.057f*i;
        unsigned n=pattern(i*37+143);
        float height=2.26f+.31f*sinf(i*.287f)+.012f*(n%11);
        float tail=fmaxf(.05f,height-.055f*((n>>8)%63));
        face(m,(Vec){u,tail,-.017f},(Vec){u+.008f,tail,-.017f},
             (Vec){u+.068f,height,-.017f},(Vec){u,height-.078f,-.017f},0x1b1721);
    }
    model(m,-5.455f,12.14f,1.57079633f);
    creamery_sash(m,2.71f,10.48f,-.049f,1.83f,2.07f,0,1);
    creamery_sash(m,9.02f,10.48f,-.049f,1.83f,2.07f,1,1);
    model(m,3.625f,0,-1.57079633f);
    creamery_patch(m,8.52f,2.36f,-.015f,.96f);
    creamery_patch(m,5.49f,3.14f,-.015f,.68f);
    creamery_sash(m,3.12f,10.48f,-.049f,1.83f,2.07f,1,0);
    creamery_sash(m,9.43f,10.48f,-.049f,1.83f,2.07f,0,0);
    creamery_sash(m,3.12f,1.35f,-.049f,1.83f,2.07f,1,0);
    for(int k=0;k<5;k++)box(m,2.45f+k*.335f,1.38f,-.12f,.324f,k==1?1.53f:1.69f,.055f,
                             mix(0x453239,0x986f59,pattern(k*17)%109));
    box(m,3.12f,1.72f,-.162f,1.77f,.095f,.068f,0x785144);
    world(m);
    creamery_patch(m,-1.46f,8.31f,12.114f,1.06f);
    creamery_patch(m,-2.97f,6.87f,12.114f,.76f);
    creamery_sash(m,-3.141f,10.48f,12.09f,1.83f,2.07f,0,1);
    creamery_sash(m,1.315f,10.48f,12.09f,1.83f,2.07f,1,1);
}

static void creamery_inside(Market *m)
{
    world(m);
    creamery_shell(m);
    creamery_gallery(m);
    model(m,0,0,3.14159265f);
    creamery_door(m,0);
    world(m);
    box(m,0,1.386f,12.087f,6.71f,3.83f,.065f,0x15111a);
    polygon(m,(Vec){-3.3f,1.44375f,12.04f},(Vec){3.3f,1.44375f,12.04f},
            (Vec){3.3f,5.15625f,12.04f},(Vec){-3.3f,5.15625f,12.04f},
            0xffffff,MARCH_SCREEN);
    creamery_lights(m);
}
