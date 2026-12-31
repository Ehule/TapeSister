static void tower(Market *m,Block a,int id);
static void lantern(Market *m,float x,float y,float z,float size);
/* Shared lettering for street signs and the map. */
static const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-/:._?";
static const unsigned char glyph[][5]={
    {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
    {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
    {0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
    {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
    {62,65,81,33,94},{127,9,25,41,70},{38,73,73,73,50},{1,1,127,1,1},
    {63,64,64,64,63},{31,32,64,32,31},{127,32,24,32,127},{99,20,8,20,99},
    {3,4,120,4,3},{97,81,73,69,67},{62,81,73,69,62},{0,66,127,64,0},
    {98,81,73,73,70},{34,65,73,73,54},{24,20,18,127,16},{39,69,69,69,57},
    {62,73,73,73,50},{1,113,9,5,3},{54,73,73,73,54},{38,73,73,73,62},
    {8,8,8,8,8},{32,16,8,4,2},{0,0,36,0,0},{0,64,64,0,0},
    {64,64,64,64,64},{2,1,81,9,6}};
static void marquee(Market *m,float x,float y,float z,float size,const char *s,Color light)
{
    float span=(6*strlen(s)+1)*size;
    box(m,x,y,z,span+size,9*size,.14f,INK);
    if(m->bz>=z || m->mirror || m->bz<z-24)return;
    float start=x-span*.5f+size;
    for(;*s;s++,start+=6*size){
        const char *g=strchr(alphabet,*s);
        if(!g)continue;
        for(int k=0;k<5;k++)for(int j=0;j<7;j++)if(glyph[g-alphabet][k]&(1<<j)){
            float u=start+k*size,v=y+(7-j)*size;
            face(m,(Vec){u,v,z-.08f},(Vec){u+size,v,z-.08f},
                 (Vec){u+size,v+size,z-.08f},(Vec){u,v+size,z-.08f},light);
        }
    }
}
static void cabinet(Market *m,int id,int monitor)
{
    Walker *p=&m->player;
    int active=p->patch[id] && (!monitor || !p->solo || p->solo==id+1);
    Color strip=active?accents[id]:0x936078;
    Color bulb=active?0xfff4cb:GOLD;
    float d=monitor?.9f:.7f;
    box(m,0,0,0,monitor?1.8f:2.6f,.31f,2*d,0x39243d);
    box(m,0,.3f,0,1.8f,2.4f,2*d,0x24152c);
    for(int k=-1;k<=1;k+=2){
        box(m,k*.85f,.29f,-d,.089f,2.52f,.14f,strip);
        box(m,k*.842f,2.71f,0,.112f,.07f,2*d,strip);
        box(m,0,1.54f,d*k,1.67f,.065f,.168f,strip);
        if(!monitor){
            box(m,k*1.09f,.192f,0,.34f,2.59f,1.21f,0x55324b);
            box(m,k*1.09f,.44f,-.636f,.12f,1.98f,.06f,accents[id]);
        }
    }
    mural(m,-.76f,-d-.019f,1.52f,0,.35f,1.16f,SPEAKERS,0);
    disc(m,0,2.11f,-d-.018f,.538f,strip);
    disc(m,0,2.11f,-d-.026f,.438f,INK);
    float phase=active?m->time*2.40855f:0;
    for(int j=0;j<5;j++){
        float a=phase+j*1.256637f;
        disc(m,.301f*cosf(a),2.11f+.301f*sinf(a),-d-.038f,.094f,bulb);
    }
    disc(m,0,2.11f,-d-.05f,.13f,strip);
    for(int j=-6;j<=6;j++){
        float h=active?.15f+.28f*(1+sinf(phase*4+j*.79f)):.066f;
        box(m,j*.116f,2.81f,0,.074f,h,.084f,bulb);
    }
    if(!monitor)marquee(m,0,3.67f,-.79f,.077f,stations[id].name,accents[id]);
    else{
        box(m,0,.48f,.906f,1.54f,2,.07f,0x442e44);
        for(int j=0;j<11;j++)box(m,0,.63f+.16f*j,.955f,1.27f,.067f,.073f,j==8?strip:INK);
    }
}
static void furnace(Market *m,Color ember)
{
    for(int k=-1;k<=1;k++){
        float x=3.92f*k,h=k?7:10;
        section(m,x,4.45f,6,1.92f,1.6f,h,1.44f,0xa5504c);
        section(m,x,4.45f+h,6,1.6f,.86f,1.36f,1.44f,0x502d42);
        section(m,x,5.8f+h,6,.87f,.69f,3.82f,1,0x68384e);
        for(int j=0;j<4;j++)
            section(m,x,6.14f+h+j,6,.93f,.928f,.23f,1,j==3?ember:0xe08664);
        for(int j=0;j<3;j++){
            float r=1.98f-j*.086f;
            section(m,x,4.92f+j*2.55f,6,r,r,.21f,1.44f,j?ember:INK);
        }
        for(int j=-1;j<=1;j++)
            box(m,x+j*.41f,6.02f,3.34f,.174f,3.13f,.154f,ember);
    }
    for(int j=-1;j<=1;j+=2){
        box(m,j*4.97f,4.3f,.16f,.61f,1.53f,17.73f,0x543040);
        box(m,j*4.97f,4.29f,.16f,.64f,.132f,17.77f,ember);
        for(int i=0;i<8;i++)box(m,j*4.97f,4.12f,3.4f-1.55f*i,.71f,.18f,.48f,INK);
    }
    for(int j=-3;j<=3;j++)box(m,0,5.32f,-4+j,10.4f,.39f,.152f,0x9c5146);
}
static void plant_house(Market *m,Color leaf)
{
    /* Vaulted glass ribs and the hanging garden over the west tram stop. */
    for(int i=-3;i<3;i++){
        float x=i*2.f,y=10.61f-.108f*x*x,t=10.61f-.108f*(x+2)*(x+2);
        face(m,(Vec){x,y,.7f},(Vec){x+2,t,.7f},(Vec){x+2,t,13.3f},(Vec){x,y,13.3f},
             i%2?0x59a29b:0x437183);
        box(m,x,y,.65f,.16f,.15f,25,leaf);
        face(m,(Vec){x,5.95f,.7f},(Vec){x+2,5.95f,.7f},(Vec){x+2,t,.7f},(Vec){x,y,.7f},0x386b69);
        box(m,x,5.8f,.64f,.146f,y-5.8f,.17f,0x2b3445);
    }
    for(int j=-5;j<=5;j++){
        float x=j*1.12f;
        box(m,x,4.4f,-3.97f,.175f,.23f,9.45f,0x283d42);
        for(int i=0;i<6;i++){
            unsigned n=pattern((unsigned)((j+5)*191+i));
            float z=-.62f-i*1.47f,len=.32f+(n%10)*.082f;
            if(abs(j)<3 && i<4)continue;
            if((n&7)==0){lantern(m,x,3.97f,z,.218f);continue;}
            box(m,x,4.42f-len,z,.052f,len,.053f,0x38534b);
            for(int k=0;k<4;k++)
                box(m,x+(k%2?.112f:-.112f),4.38f-len+k*.152f,z,.236f,.144f,.19f,
                    k==0 && n%3==0?leaf:(n+k)%3==0?0x839552:0x3f805c);
        }
    }
    for(int i=0;i<4;i++)box(m,0,4.56f,-.6f-2.46f*i,12.44f,.162f,.155f,leaf);
}
static void transmitter(Market *m,Color signal)
{
    box(m,0,4,7,6.75f,1.75f,6.75f,0x492b52);
    for(int i=0;i<6;i++){
        float y=5.75f+3*i,r=2.83f-.39f*i,t=r-.39f;
        for(int k=-1;k<=1;k+=2){
            for(int j=-1;j<=1;j+=2){
                Vec start={k*r,y,7+j*r},end={k*t,y+3,7+j*t};
                taper(m,start,end,.142f,.129f,1,0x32243e);
                taper(m,start,(Vec){-end.x,end.y,end.z},.074f,.074f,1,0xbe6698);
            }
            box(m,0,y,7+k*r,r*2,.19f,.15f,signal);
            box(m,k*r,y,7,.16f,.17f,r*2,0x774061);
        }
    }
    section(m,0,23.7f,7,.2f,.087f,4,1,0x321d35);
    section(m,0,27.7f,7,.37f,.37f,.44f,1,signal);
    for(int i=-1;i<=1;i+=2){
        disc(m,3*i,7.74f,3.11f,2.14f,0x281831);
        disc(m,3*i,7.74f,3.07f,1.94f,signal);
        disc(m,3*i,7.74f,3.04f,1.84f,0x4f3154);
        disc(m,3*i,7.74f,3,1.25f,0x261733);
        disc(m,3*i,7.74f,2.95f,.48f,signal);
    }
    for(int j=0;j<4;j++){
        float z=-1.9f*j;
        for(int i=-6;i<6;i++){
            float y=4.26f+.024f*i*i,t=4.26f+.024f*(i+1)*(i+1);
            face(m,(Vec){i,y,z},(Vec){i+1,t,z},(Vec){i+1,t+.053f,z},(Vec){i,y+.053f,z},INK);
            if(!(i%2))box(m,i,y-.19f,z,.115f,.21f,.112f,signal);
        }
    }
}
static void districts(Market *m)
{
    for(int i=FIRST_OUTER;i<FIRST_LANDMARK;i++)tower(m,blocks[i],i);
    for(int i=0;i<RELAYS;i++){
        Block b=blocks[FIRST_RELAY+i];
        Block a=blocks[FIRST_LANDMARK+i];
        tower(m,a,FIRST_LANDMARK+i);
        if(hypotf(b.x-m->cx,b.z-m->cz)>50)continue;
        model(m,b.x,b.z,stations[i].yaw);
        Color light=m->player.patch[i]?0xffedaa:accents[i];
        /* Cut away the canopy if the boom has swung up through it. */
        if(m->mirror || m->cy<4 || m->bz>1 || m->bz< -13 || fabsf(m->bx)>10){
            if(i==FOUNDRY)furnace(m,light);
            if(i==GLASSHOUSE)plant_house(m,light);
            if(i==HIGH_WIRE)transmitter(m,light);
        }
        cabinet(m,i,0);
        world(m);
    }
    if(hypotf(m->cx-33,m->cz-34)>42)return;
    const int full=linked(&m->player)==RELAYS;
    for(int i=0;i<RELAYS;i++){
        Block b=blocks[FIRST_SPEAKER+i];
        model(m,b.x,b.z,atan2f(b.x-33,b.z-34));
        cabinet(m,i,1);
        world(m);
        Color c=m->player.patch[i]?accents[i]:0x59405b;
        for(int k=0;k<18;k++){
            float a=(i*18+k)*.11635528f,t=a+.105f;
            float x=33+6*cosf(a),z=34+6*sinf(a),u=33+6*cosf(t),v=34+6*sinf(t);
            if(!m->mirror && eye(m,(Vec){x,5,z}).z<m->radius*.79f)continue;
            float h=.19f+(full?.9f:.23f)*(.5f+.5f*sinf(m->time*9.6342f+a*7));
            face(m,(Vec){x,5,z},(Vec){u,5,v},(Vec){u,5+h,v},(Vec){x,5+h,z},c);
        }
        box(m,b.x,3.39f,b.z,.081f,1.65f,.081f,c);
    }
}
