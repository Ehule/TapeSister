static void tower(Market *m,Block a,int id)
{
    Color col=((Color[]){0x543859,0x422d4f,0x68445a,0x654264})[id%4];
    float dx=a.x-m->cx,dz=a.z-m->cz,depth=dx*m->s+dz*m->c;
    if(depth< -(a.w+a.d)*.6f || fabsf(dx*m->c-dz*m->s)>depth+a.w+a.d+9)return;
    box(m,a.x,0,a.z,a.w,a.h,a.d,col);
    if(id<FIRST_LANDMARK)box(m,a.x,a.h,a.z,a.w*.65f,id==5?.3f:3,a.d*.7f,0x473250);
    if(dx*dx+dz*dz>42*42)return;
    for(float y=3.1f;y<a.h;y+=7.6f)
        box(m,a.x,y,a.z,a.w+.31f,.14f,a.d+.31f,0x302039);
    for(int axis=0;axis<2;axis++){
        float delta=axis?m->cx-a.x:m->cz-a.z;
        float edge=(axis?a.w:a.d)*.5f;
        if(fabsf(delta)<edge)continue;
        float span=axis?a.d:a.w,front=copysignf(edge+.04f,delta);
        if(m->art[FACADES].bytes){
            int count=(int)ceilf(span/5.5f);
            float wide=span/count;
            for(int i=0;i<count;i++){
                float u=i*wide-span*.5f;
                float x=a.x+(axis?front:u),z=a.z+(axis?u:front);
                int base=(i+id*2)%3==1?SHOP:SHUTTER;
                mural(m,x,z,axis?0:wide,axis?wide:0,0,3.18f,base,0);
                box(m,x,0,z,.127f,a.h,.129f,0x331f37);
                for(float y=3.18f;y<a.h;y+=7.6f){
                    mural(m,x,z,axis?0:wide,axis?wide:0,y,fminf(a.h-y,7.6f),(id+i)%2,0);
                }
            }
            continue;
        }
        for(float u=1;u<span;u+=1.65f){
            float x=a.x+(axis?front:u-span*.5f),z=a.z+(axis?u-span*.5f:front);
            Vec v=eye(m,(Vec){x,0,z});
            if(v.z<-.8f || fabsf(v.x)>v.z+1.6f)continue;
            for(float h=.56f;h<a.h-1;h+=2.32f){
                unsigned n=pattern((int)(u*19+h*11+id*7));
                Color pane=n%6<2?0xffaf74:n%13==0?MINT:0x2a1e39;
                float wide=axis?.135f:1.23f,deep=axis?1.23f:.135f;
                box(m,x,h,z,wide,h<2?2:1.42f,deep,pane);
                if(m->quality!=LITE && (!m->mirror || h<3)){
                    box(m,x,h,z,axis?.16f:.076f,1.57f,axis?.076f:.16f,0x34223d);
                    box(m,x,h+.99f,z,wide+.061f,.066f,deep+.061f,0x493049);
                    if(h<2){
                        box(m,x,h+2,z,wide+.312f,.34f,deep+.312f,0x2c1d3b);
                        box(m,x,h+2.07f,z,wide+.355f,.055f,deep+.355f,n%3?0xfc7d87:GOLD);
                    }
                }
            }
            if((int)u%4==1)box(m,x,0,z,.247f,a.h,.247f,0x2d2039);
        }
    }
}
static void lantern(Market *m,float x,float y,float z,float size)
{
    box(m,x,y+size,z,.028f,size,.034f,INK);
    section(m,x,y-size,z,.68f*size,size,.6f*size,1,0xf26a38);
    section(m,x,y-.4f*size,z,size,size,.96f*size,1,0xffd077);
    section(m,x,y+.56f*size,z,size,.69f*size,.49f*size,1,0xff9843);
    for(int i=-1;i<=1;i+=2)box(m,x,y+i*.93f*size,z,1.6f*size,.05f,1.6f*size,INK);
}
static void stall(Market *m,float z)
{
    model(m,-3.8f,z,0);
    box(m,0,0,0,2.29f,.93f,4,0x723745);
    for(int j=0;j<7;j++){
        box(m,1.152f,.154f,-1.74f+j*.58f,.037f,.624f,.52f,j%2?0xa35049:0x874451);
        box(m,-.895f+j*.30f,.154f,-2.035f,.261f,.644f,.06f,j%2?0xb66343:0x82404a);
    }
    mural(m,-1.15f,-2.082f,2.3f,0,0,.88f,CONCRETE,0);
    box(m,0,.84f,0,2.5f,.104f,4.09f,0x442032);
    for(int j=0;j<8;j++){
        float f=-2.12f+j*.53f,b=f+.535f,t=2.66f-.06f*(j%3);
        Color c=j%2?0xba384f:0xf46d53;
        face(m,(Vec){-1.26f,3.35f,f},(Vec){1.44f,t,f},(Vec){1.44f,t,b},(Vec){-1.26f,3.35f,b},c);
        face(m,(Vec){1.44f,t,f},(Vec){1.44f,t-.26f,f},(Vec){1.44f,t-.19f,b},(Vec){1.44f,t,b},mix(c,INK,75));
        box(m,.761f,.95f,f+.272f,.588f,.236f+.085f*(j%3),.465f,0x573341);
        box(m,.775f,1.187f+.085f*(j%3),f+.268f,.43f,.132f,.41f,j%3?GOLD:MINT);
        if(j%3==0)lantern(m,1.147f,1.956f,f+.24f,.222f);
    }
    for(int k=-1;k<=1;k+=2){
        box(m,1.067f,.94f,k*1.98f,.094f,1.768f,.091f,INK);
        box(m,.1f,2.6f,k*1.99f,2.5f,.098f,.098f,INK);
    }
    face(m,(Vec){-1.25f,3.35f,-2.12f},(Vec){1.44f,2.66f,-2.12f},
        (Vec){1.44f,2.4f,-2.12f},(Vec){-1.25f,3.086f,-2.12f},0xd65062);
    world(m);
}
static void wire(Market *m,float z,float y,float sag,int bulbs)
{
    for(int j=0;j<26;j++){
        float u=j*.4f-5.2f,v=u+.4f;
        float a=y+u*u*sag,b=y+v*v*sag;
        face(m,(Vec){u,a,z},(Vec){u,a+.026f,z},(Vec){v,b+.026f,z},(Vec){v,b,z},INK);
        if(bulbs && j%4==0)box(m,u,a-.131f,z,.135f,.15f,.131f,0xffca74);
    }
}
static void railway(Market *m)
{
    for(int i=11;i<15;i++){
        Block b=blocks[i];
        box(m,b.x,0,b.z,1,5,2,0x594057);
        for(int k=-1;k<=1;k+=2){
            mural(m,b.x-.5f,b.z+k*1.008f,1,0,.01f,4.1f,CONCRETE,0);
            mural(m,b.x+k*.509f,b.z-1,0,2,.01f,4.18f,CONCRETE,0);
        }
        box(m,b.x,.04f,b.z,1.15f,.54f,2.12f,0x3a2946);
        box(m,b.x,1,b.z,1.1f,.117f,2.12f,MINT);
        box(m,b.x,4,b.z,2.3f,1,2.7f,0x473446);
        for(int j=0;j<4;j++)box(m,b.x,3.46f+j*.131f,b.z,1+j*.313f,.144f,2.314f,0x523e51);
    }
    if(m->cy>4.4f && (fabsf(m->cz-14)<3.7f ||
        (m->cz-14)*(m->player.z-14)<0))return;
    box(m,11,5,14,36,1.1f,3.5f,0x36243e);
    for(int k=-1;k<=1;k+=2)for(int i=0;i<12;i++)
        mural(m,-7+i*3,14+k*1.759f,3,0,5,1.09f,CONCRETE,0);
    box(m,11,5.26f,14,36,.054f,3.56f,0xe7966b);
    for(int k=-1;k<=1;k+=2){
        float z=14+k*1.722f;
        box(m,11,6.87f,z,36,.103f,.12f,INK);
        box(m,11,6.43f,z,36,.077f,.097f,INK);
        for(int i=-5;i<29;i++){
            box(m,i,5.86f,z,.091f,1.03f,.111f,INK);
            box(m,i,5.12f,z,.115f,.735f,.156f,0x54405a);
            if(i%5==0)box(m,i,4.91f,z-.12f*k,.617f,.08f,.159f,0xffb276);
            if(m->quality!=LITE && i%4==0)for(int j=0;j<8;j++){
                float length=.31f+.107f*(pattern(13*i+j)%9);
                box(m,i+j*.129f,6.18f-length,z+.113f*k,.097f,length,.132f,j%3?0x685253:0xa77c56);
            }
        }
    }
    /* Vines hanging from the broken edge of the deck. */
    for(int j=0;j<13;j++){
        float x=-4.53f+j*2.46f;
        for(int k=0;k<4;k++){
            int length=3+pattern(j*23+k)%9;
            for(int n=0;n<length;n++){
                float u=x+k*.123f+.066f*sinf((float)n+k);
                float y=6.17f-.137f*n;
                Color leaf=(n+j+k)%3==0?0xc6a338:0x887434;
                box(m,u,y,12.09f,.118f,.184f,.108f,leaf);
            }
        }
    }
    float train=fmodf(m->time*4,63)-23;
    for(int k=0;k<4;k++){
        float x=train+k*4.62f;
        if(x< -8 || x>32)continue;
        box(m,x,6.175f,14,4.46f,1.68f,2.22f,0x753850);
        box(m,x,7.86f,14,4.32f,.16f,2.11f,0x41283d);
        for(int j=-1;j<=1;j++)box(m,x+j*1.36f,6.95f,14,1.12f,.72f,2.24f,0xffb572);
    }
}
/* Distinct landmarks along the return leg. The service doors sit flush
   against the blocks so they leave the drivable streets clear. */
static void garage(Market *m,float x,float z,float angle,int id)
{
    model(m,x,z,angle);
    Color light=accents[id];
    box(m,0,.01f,0,5.14f,3.35f,.264f,0x36223b);
    box(m,0,.05f,-.16f,3.98f,2.72f,.144f,0x1e192d);
    for(int k=0;k<13;k++)
        box(m,0,.081f+k*.196f,-.239f,3.95f,.157f,.055f,k%2?0x42344e:0x503a54);
    for(int k=-1;k<=1;k+=2){
        box(m,k*2.26f,0,-.224f,.46f,3.252f,.209f,0x766476);
        box(m,k*2.26f,.53f,-.34f,.159f,1.96f,.083f,light);
        box(m,k*2.26f,0,-.33f,.47f,.48f,.247f,INK);
        box(m,k*2.26f,.3f,-.47f,.481f,.075f,.056f,GOLD);
    }
    box(m,0,2.719f,-.263f,4.2f,.12f,.7f,INK);
    box(m,0,2.695f,-.602f,3.896f,.08f,.057f,light);
    box(m,0,2.99f,-.201f,5.1f,1.67f,.304f,0x221427);
    for(int j=0;j<24;j++){
        float h=.058f+.074f*(pattern(321*j+id)%13);
        box(m,-2.237f+.19f*j,3.81f-h*.5f,-.386f,.099f,h,.075f,light);
    }
    disc(m,0,1.316f,-.28f,.777f,0x281e38);
    disc(m,0,1.316f,-.292f,.609f,light);
    for(int j=0;j<5;j++)
        disc(m,.35f*cosf(j*1.2566f),1.316f+.35f*sinf(j*1.2566f),-.306f,.138f,INK);
    if(m->quality!=LITE){
        for(int k=-1;k<=1;k+=2)for(int j=0;j<13;j++){
            float len=.096f+.045f*(pattern(j*921+id)%12);
            box(m,k*(2.45f-.084f*j),4.64f-len,-.477f,.088f,len,.05f,j%2?0x937348:0x614444);
        }
    }
    world(m);
}
/* Foot traffic stays on the shoulders of the streets. Choose the facing
   from the travel vector in the current camera, including the mirror. */
static void crowd(Market *m)
{
    static const struct { float x,z,dx,dz,start; } paths[]={
        {1.52f,10,0,12,.06f},{-1.89f,6.5f,0,15,.18f},{.65f,11,0,13,.82f},
        {-2.77f,19,5.83f,0,.24f},{-3.76f,22,7.75f,0,.62f},
        {5.45f,20,12.5f,0,.71f},{1,25.56f,13.21f,0,.85f},
        {24.1f,2,0,19,.19f},{20.16f,10,0,12,.74f},{18,24.75f,7.6f,0,.36f},
        {3.27f,-2.61f,9,0,.44f},{5.4f,3.66f,9.6f,0,.84f},
        {3.1f,26,0,17,.74f},{-2.98f,43,0,23,.19f},{2.19f,49,0,13,.11f},
        {9,64.1f,27,0,.63f},{25.15f,47,0,19,.27f},{28,47.9f,13,0,.53f},
        {47,64.72f,19,0,.34f},{48,69.69f,18,0,.75f},{63.33f,41,0,20,.28f},
        {47.16f,21,0,23,.32f},{45,34.1f,21,0,.75f},{50,20.1f,16,0,.92f},
        {63.84f,4,0,23,.19f},{68.5f,1,0,17,.57f},{32,3.96f,21,0,.3f},
        {40.54f,7,0,26,.58f},{26,41.47f,13,0,.09f},{22,26.06f,21,0,.28f},
        {68,21.18f,39,0,.34f},{74,47.12f,29,0,.61f},{84.8f,3,0,38,.87f},
        {90.3f,39,0,26,.32f},{107.3f,9,0,45,.18f},{91,24.8f,37,0,.82f},
        {116,43.77f,16,0,.73f},{129.4f,3,0,58,.36f},{78,64.97f,49,0,.83f},
        {84,2.8f,29,0,.55f},{106,34.2f,24,0,.78f},{110,68.9f,20,0,.65f}
    };
    if(!m->art[CROWD].bytes)return;
    for(unsigned i=0;i<SDL_arraysize(paths);i++){
        int weather=sky_at(m->player.clock);
        if((night_at(m->player.clock) && i%3==0) || (weather==SKY_STORM && i%4) ||
           (weather==SKY_RAIN && i%5==0))continue;
        float speed=1.02f+i%4*.12f+(weather==SKY_STORM?.55f:0),length=paths[i].dx+paths[i].dz;
        float cycle=fmodf(paths[i].start*2+m->time*speed/length,2);
        float dir=cycle<1?1:-1,t=cycle<1?cycle:2-cycle;
        float x=paths[i].x+paths[i].dx*t,z=paths[i].z+paths[i].dz*t;
        Vec pos=eye(m,(Vec){x,0,z});
        if(pos.z<2.5f || fabsf(pos.x)>pos.z+1 ||
           hypotf(x-m->player.x,z-m->player.z)<1.5f || !clear_at(&m->player,x,z,.28f))continue;
        float f=dir*(paths[i].dx*m->s+paths[i].dz*m->c)/length;
        int row=f>.64f?0:f<-.64f?1:2;
        int flip=dir*(paths[i].dx*m->c-paths[i].dz*m->s)<0;
        int frame=(int)(m->time*speed*5.6f+i)&3;
        if(!m->mirror && m->quality!=LITE)shadow(m,x,z,.57f);
        sprite(m,CROWD,frame,row,x,-.035f,z,1.79f+.076f*(i%3),flip);
    }
}
static void market_details(Market *m)
{
    for(int i=0;i<4;i++){
        float x=i%2?4.42f:-4.42f,z=i<2?6:22;
        if(i==3){x=26.5f;z=16;}
        Vec sign=eye(m,(Vec){x,4.82f,z});
        if(!m->mirror && sign.z<m->radius && fabsf(sign.x)<1.48f)continue;
        box(m,x,3.81f,z,.107f,2.62f,.106f,INK);
        Color glow=i%2?0xf5658d:MINT;
        box(m,x+(i%2?.49f:-.49f),5.76f,z,1.32f,.082f,.087f,INK);
        box(m,x,3.47f,z,1.13f,2.86f,.26f,INK);
        for(int j=0;j<5;j++){
            float len=.35f+(j*7%5)*.12f;
            box(m,x,3.95f+j*.42f,z,len,.17f,.32f,glow);
        }
        box(m,x,3.52f,z,1.16f,.058f,.31f,glow);
    }
    garage(m,10.2f,27.91f,0,1);
    garage(m,26.91f,9,1.5708f,2);
    garage(m,11,-4.88f,3.141593f,2);
    garage(m,17.15f,8,-1.5708f,0);
    /* Projecting reel sign above the first stall. */
    box(m,-3.643f,3.11f,3.93f,2.65f,1.081f,.231f,INK);
    for(int i=-1;i<=1;i+=2){
        box(m,-3.64f,3.62f+.465f*i,3.8f,2.59f,.037f,.024f,MINT);
        box(m,-3.64f+1.267f*i,3.62f,3.8f,.038f,.96f,.024f,MINT);
    }
    disc(m,-4.306f,3.627f,3.787f,.339f,MINT);
    for(int j=0;j<4;j++)disc(m,-4.306f+cosf(1.57f*j)*.192f,3.627f+sinf(1.57f*j)*.192f,3.77f,.079f,INK);
    for(int j=0;j<7;j++)box(m,-3.796f+.176f*j,3.34f,3.792f,.115f,.203f+.078f*((j*9)%7),.026f,MINT);
    wire(m,8.9f,4.126f,.053f,1);wire(m,9.83f,4.612f,.051f,0);
    wire(m,11.23f,4.423f,.035f,0);
    if(m->quality!=LITE){
        model(m,22,0,0);
        wire(m,8,4.251f,.041f,0);wire(m,7.62f,4.183f,.064f,1);
        world(m);
        model(m,5,22.5f,1.5708f);
        wire(m,3.49f,4.063f,.046f,1);wire(m,4.139f,4.287f,.055f,0);
        world(m);
    }
    for(int i=9;i<11;i++)stall(m,blocks[i].z);
    railway(m);
}
static void entrance(Market *m,int id,int inside);
static void scene(Market *m)
{
    for(int i=0;i<9;i++)tower(m,blocks[i],i);
    districts(m);east_street(m);
    for(int i=0;i<VENUES;i++)entrance(m,i,0);
    if(m->cx<45 && m->cz<46)market_details(m);
    for(int k=0;k<12;k++){
        float x=k%2?EAST_EDGE-.05f:-4.95f,z=5+(k/2)*12;
        box(m,x,0,z,.09f,4.5f,.09f,INK);
        box(m,x,4.45f,z,1.15f,.11f,.3f,INK);
        box(m,x,4.36f,z,1.02f,.08f,.28f,0xffcf77);
    }
    for(int i=0;i<4;i++){
        float x=i<2?(WEST_EDGE+EAST_EDGE)*.5f:(i==2?WEST_EDGE:EAST_EDGE),z=i<2?(i?SOUTH_EDGE:NORTH_EDGE):33.5f;
        box(m,x,0,z,i<2?EAST_EDGE-WEST_EDGE:.1f,1.2f,i<2?.1f:77,0x623e54);
        for(int j=0;j<(i<2?26:14);j++){
            float u=(i<2?-71.f:-38.5f)+j*5.5f,side=(i==1 || i==2)?.066f:-.066f;
            mural(m,x+(i<2?u:side),z+(i<2?side:u),i<2?5.5f:0,i<2?0:5.5f,0,1.2f,CONCRETE,0);
        }
    }
    for(int i=0;i<VANS;i++)if(!m->view.first || m->player.driver!=i+1)van(m,i);
    crowd(m);
    sound_objects(m);
    locals(m);
    if(!m->view.first && !m->player.driver && !m->mirror && !m->art[WALK].bytes)actor(m);
}
