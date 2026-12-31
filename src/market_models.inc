/* Faceted tapered sections form clothes, limbs, hair and hanging lanterns.
   All geometry is in the current model's local coordinate frame. */
static const float oct[]={1,.707107f,0,-.707107f,-1,-.707107f,0,.707107f};
static void taper(Market *m,Vec a,Vec b,float r,float t,float aspect,Color col)
{
    Vec low[8],high[8];
    for(int i=0;i<8;i++){
        float x=oct[i],z=oct[(i+6)%8]*aspect;
        low[i]=(Vec){a.x+x*r,a.y,a.z+z*r};
        high[i]=(Vec){b.x+x*t,b.y,b.z+z*t};
    }
    for(int i=0;i<8;i++){
        int j=(i+1)%8;
        const int shade[]={92,116,95,65,23,0,42,90};
        Color c=i==4?mix(col,0xffac74,60):mix(col,0x140b29,shade[i]);
        face(m,low[i],low[j],high[j],high[i],c);
        if(t>0)face(m,high[i],high[j],b,b,mix(col,0xffb69b,53));
    }
}
static void section(Market *m,float x,float y,float z,float r,float top,float height,float aspect,Color col)
{
    taper(m,(Vec){x,y,z},(Vec){x,y+height,z},r,top,aspect,col);
}
static void disc(Market *m,float x,float y,float z,float r,Color color)
{
    int count=m->quality==HIGH?16:12;
    Vec prev={x+r,y,z},center={x,y,z};
    for(int i=1;i<=count;i++){
        float u=i*(6.2831853f/count);
        Vec v={x+cosf(u)*r,y+sinf(u)*r,z};
        face(m,center,prev,v,center,color);
        prev=v;
    }
}
static void actor(Market *m)
{
    Walker p=m->player;
    model(m,p.x,p.z,p.angle);
    float cycle=sinf(p.step)*p.coast,sway=cosf(p.step)*p.coast;
    float b=.045f*fabsf(cycle)+.008f*sinf(2.7f*m->time);
    if(!m->mirror)box(m,0,.005f,0,.78f,.005f,.52f,0x271a34);
    for(int k=-1;k<=1;k+=2){
        float stride=cycle*k*.34f,lift=fmaxf(0,sway*k)*.19f;
        float x=k*.143f,knee=.43f+lift*.6f;
        float z=stride*.52f+lift*.52f+.055f;
        taper(m,(Vec){x,.15f+lift,stride},(Vec){x,knee,z},.094f,.12f,1.04f,0x453552);
        taper(m,(Vec){x,knee-.04f,z},(Vec){x*.89f,.89f+b,0},.124f,.15f,1.16f,0x53405a);
        section(m,x,.026f+lift,stride+.049f,.119f,.107f,.16f,1.6f,0x2e202d);
        section(m,x,.01f+lift,stride+.05f,.126f,.122f,.055f,1.65f,0x1b1226);
        section(m,x,.16f+lift,stride,.115f,.108f,.09f,1.15f,0x774942);
        box(m,x,.06f+lift,stride-.125f,.142f,.027f,.03f,0xb47d69);
        float elbow=k*.365f,hand=k*.385f;
        taper(m,(Vec){elbow,1.034f+b,-stride*.57f},(Vec){k*.266f,1.434f+b,0},.114f,.138f,1.24f,0x4a324c);
        section(m,elbow,1.017f+b,-stride*.57f,.119f,.122f,.078f,1.17f,0x271b36);
        taper(m,(Vec){hand,.808f+b,-stride+.063f},(Vec){elbow,1.04f+b,-stride*.57f},.081f,.098f,1.1f,0xb46748);
        section(m,hand,.72f+b,-stride+.063f,.077f,.09f,.174f,1.2f,0x402439);
        section(m,hand,.87f+b,-stride+.063f,.093f,.093f,.037f,1.2f,GOLD);
    }
    section(m,0,.78f+b,0,.328f,.267f,.20f,.81f,0x3a2941);
    section(m,0,.93f+b,0,.275f,.362f,.471f,.79f,0x38263f);
    section(m,0,1.39f+b,0,.352f,.21f,.08f,.78f,0x48354f);
    box(m,0,.851f+b,-.232f,.486f,.497f,.121f,0x23162c);
    box(m,0,.9f+b,-.305f,.439f,.407f,.045f,0x513047);
    disc(m,0,1.084f+b,-.332f,.158f,INK);
    disc(m,0,1.084f+b,-.338f,.144f,0xf7ae4e);
    disc(m,0,1.084f+b,-.344f,.024f,0x572537);
    for(int k=0;k<4;k++){
        float a=k*1.5708f+.28f;
        disc(m,.082f*cosf(a),1.084f+b+.082f*sinf(a),-.346f,.038f,0x281933);
        box(m,k&1?.189f:-.189f,(k<2?.932f:1.242f)+b,-.335f,.025f,.025f,.02f,GOLD);
    }
    section(m,0,1.41f+b,0,.2f,.245f,.31f,1.03f,0x703839);
    for(int i=-3;i<=3;i++){
        float x=i*.074f,z=-.217f+.013f*i*i;
        Color col=i%2?0x874332:0x62303a;
        float drift=.023f*sway+.023f*sinf(m->time*3+i);
        Vec mid={x*1.24f-drift,1.486f+b,z-.042f};
        taper(m,mid,(Vec){x,1.701f+b,z+.028f},.088f,.064f,1.01f,col);
        taper(m,(Vec){x*1.17f+drift,1.273f+b+.026f*(i*i%5),z-.087f},mid,.014f,.087f,1.05f,col);
    }
    section(m,0,1.66f+b,0,.285f,.231f,.218f,.98f,0x35203b);
    section(m,0,1.876f+b,0,.23f,.146f,.061f,.99f,0x422b44);
    section(m,0,1.626f+b,0,.288f,.29f,.121f,1,0x23162f);
    for(int k=-1;k<=1;k+=2){
        disc(m,.108f+.034f*k,1.731f+b,-.288f,.046f,0xf13962);
        box(m,k*.264f,1.485f+b,-.067f,.111f,.169f,.158f,0x201426);
        box(m,k*.276f,1.506f+b,-.155f,.058f,.113f,.034f,0xf39250);
    }
    face(m,(Vec){.04f,1.73f+b,-.289f},(Vec){.176f,1.73f+b,-.289f},
         (Vec){.108f,1.637f+b,-.292f},(Vec){.108f,1.637f+b,-.292f},0xf13962);
    world(m);
}
static void wheel(Market *m,int side,float z,float roll)
{
    int n=m->quality==HIGH?16:12;
    float x=side*1.15f;
    for(int i=0;i<n;i++){
        float a=i*6.2831853f/n,b=(i+1)*6.2831853f/n;
        Vec u={x,.425f+cosf(a)*.422f,z+sinf(a)*.422f};
        Vec v={x,.425f+cosf(b)*.422f,z+sinf(b)*.422f};
        face(m,u,v,(Vec){x-side*.27f,v.y,v.z},(Vec){x-side*.27f,u.y,u.z},i%2?INK:0x271d2e);
        if(m->bx*side<1.09f)continue;
        Vec h={x,.425f,z};
        face(m,u,v,h,h,0x171120);
        h.x+=side*.012f;
        u=(Vec){h.x,h.y+cosf(a+roll)*.238f,z+sinf(a+roll)*.238f};
        v=(Vec){h.x,h.y+cosf(b+roll)*.238f,z+sinf(b+roll)*.238f};
        face(m,u,v,h,h,i%3?0x816277:0x3d3046);
    }
}
/* Pulse on the shared tempo. The strips are in van space, so passing
   pedestrians occlude them and the reflected copy lands on the road. */
static void sound_waves(Market *m,Color tint)
{
    for(int sign=-1;sign<=1;sign+=2){
        for(int j=0;j<3;j++){
            float phase=fmodf(m->time*(92.f/60)+j/3.f,1);
            float r=1.12f+.78f*phase,w=.056f-.017f*phase;
            Color color=mix(tint,0xbaf8ef,(int)(phase*173));
            for(int k=0;k<8;k++){
                float a=(k-4)*.132f,b=a+.132f;
                float ax=sign*cosf(a),ay=sinf(a),bx=sign*cosf(b),by=sinf(b);
                face(m,(Vec){ax*r,1.49f+ay*r,-2.37f},(Vec){bx*r,1.49f+by*r,-2.37f},
                       (Vec){bx*(r+w),1.49f+by*(r+w),-2.37f},(Vec){ax*(r+w),1.49f+ay*(r+w),-2.37f},color);
            }
        }
    }
}
static void van(Market *m,int id)
{
    Van v=m->player.rig[id];
    if(eye(m,(Vec){v.x,1,v.z}).z< -3)return;
    model(m,v.x,v.z,v.yaw);
    int active=m->player.driver==id+1;
    Color color=((Color[]){0xd55e34,0x218b8d,0xa74276})[id];
    Color stripe=id==1?GOLD:MINT;
    int quiet=m->muted&(1<<id);
    if(!m->mirror)box(m,0,.009f,0,2.15f,.006f,4.22f,0x160f26);
    box(m,0,.18f,0,1.567f,.22f,3.83f,0x191024);
    box(m,0,.34f,0,2.08f,.25f,4.22f,0x24172e);
    box(m,0,.53f,0,2.18f,.95f,4.28f,color);
    box(m,0,1.48f,-.54f,2.14f,.83f,3.19f,color);
    box(m,0,1.07f,0,2.202f,.144f,4.28f,stripe);
    box(m,0,1.008f,0,2.21f,.029f,4.28f,stripe);
    box(m,0,2.29f,-.36f,2.08f,.091f,3.5f,mix(color,GOLD,38));
    face(m,(Vec){-1.05f,1.47f,2.13f},(Vec){1.05f,1.47f,2.13f},
         (Vec){.97f,2.32f,1.36f},(Vec){-.97f,2.32f,1.36f},0x281f3b);
    for(int k=-1;k<=1;k+=2){
        face(m,(Vec){k*1.074f,1.46f,.84f},(Vec){k*1.074f,1.46f,2.13f},
             (Vec){k*.98f,2.31f,1.36f},(Vec){k*1.074f,2.31f,.84f},0x443755);
        mural(m,k*1.115f,-2.13f,0,2.91f,.56f,1.708f,PANEL,color);
        box(m,k*1.128f,.87f,.76f,.04f,1.42f,.043f,INK);
        box(m,k*1.12f,1.29f,1,.06f,.068f,.25f,INK);
        box(m,k*1.177f,1.58f,1.86f,.218f,.28f,.156f,0x251832);
        box(m,k*1.18f,1.597f,1.775f,.166f,.193f,.017f,0x966584);
        box(m,k*1.095f,.58f,0,.035f,.069f,4.26f,0x46283e);
        for(int j=-1;j<=1;j+=2)wheel(m,k,j*1.398f,v.wheel);
        for(int j=0;j<6;j++){
            float h=.075f+.047f*((j*7+id)%5);
            box(m,k*1.128f,1.646f,-1.68f+j*.244f,.044f,h,.155f,quiet?INK:stripe);
        }
        box(m,k*.902f,2.50f,-1.931f,.107f,.091f,.119f,quiet?INK:stripe);
        box(m,k*.908f,2.38f,-.37f,.072f,.19f,3.26f,INK);
        box(m,k*.947f,.675f,-2.169f,.174f,.57f,.09f,INK);
        Color tail=active && m->player.brake?0xffde82:0xff3945;
        box(m,k*.947f,.726f,-2.23f,.132f,.34f,.049f,tail);
        box(m,k*.947f,1.096f,-2.23f,.132f,.092f,.049f,active && m->player.speed<0?0xffffea:GOLD);
        box(m,k*.77f,.879f,2.162f,.47f,.266f,.07f,0xffda8d);
        box(m,k*.77f,.924f,2.207f,.401f,.159f,.03f,0xfff1ac);
        box(m,k*.93f,2.178f,-2.158f,.145f,.082f,.08f,0xff9747);
    }
    for(int j=0;j<6;j++)box(m,0,2.385f,-1.97f+.628f*j,1.94f,.073f,.073f,INK);
    for(int j=-1;j<=1;j++){
        box(m,j*.471f,2.45f,-1,.433f,.32f,.785f,0x312239);
        box(m,j*.471f,2.684f,-1,.444f,.036f,.81f,0x816078);
    }
    for(int j=0;j<4;j++)box(m,0,.875f+j*.081f,2.174f,.948f,.054f,.078f,INK);
    box(m,0,.358f,0,2.26f,.173f,4.516f,0x291b30);
    box(m,0,.48f,0,2.26f,.048f,4.527f,0xb99790);
    box(m,0,.543f,-2.188f,.45f,.15f,.048f,GOLD);
    if(m->bz< -2.1f){
        if(!quiet && !active && m->bz> -16)sound_waves(m,stripe);
        box(m,0,2.302f,-2.165f,1.36f,.059f,.086f,active && m->player.brake?0xff6261:0x633747);
        box(m,0,.732f,-2.14f,1.67f,1.557f,.085f,0x251728);
        mural(m,-.825f,-2.192f,1.65f,0,.735f,1.55f,SPEAKERS,0);
        if(!m->art[SURFACE].bytes)for(int j=0;j<4;j++){
            float x=(j&1)?.409f:-.409f,y=(j&2)?1.887f:1.13f;
            for(int k=-1;k<=1;k+=2)box(m,x+k*.352f,y+.332f,-2.204f,.041f,.041f,.03f,GOLD);
            disc(m,x,y,-2.195f,.378f,0x875569);
            disc(m,x,y,-2.201f,.352f,0x170f23);
            disc(m,x,y,-2.209f,.306f,0x39283f);
            disc(m,x,y,-2.215f,.226f,0x2b1c32);
            disc(m,x,y,-2.22f,.118f,INK);
            disc(m,x-.036f,y+.04f,-2.226f,.055f,0x4d3546);
        }
    }
    world(m);
}
