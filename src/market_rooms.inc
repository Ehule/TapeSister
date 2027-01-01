/* Exterior signage sits flush with the south face of each existing block.
   The interior uses the same depth buffer, mesh and sprite projection. */
static void entrance(Market *m,int id,int inside)
{
    const Venue *v=&venues[id];
    Color c=v->light;
    if(!inside && (m->cz>=v->z || hypotf(m->cx-v->x,m->cz-v->z)>38))return;
    if(inside)model(m,0,.014f,3.14159265f);
    else model(m,v->x,v->z-.091f,0);
    box(m,0,.01f,0,2.67f,3.32f,.14f,INK);
    box(m,0,.04f,-.09f,2.34f,2.46f,.1f,v->trim);
    for(int k=-1;k<=1;k+=2){
        box(m,1.21f*k,0,-.147f,.083f,2.61f,.11f,c);
        box(m,.55f*k,.81f,-.183f,.91f,1.53f,.07f,INK);
        if(inside)mural(m,.55f*k-.41f,-.226f,.82f,0,.87f,1.39f,FACADE_GLASS,0);
        else mural(m,.55f*k-.41f,-.226f,.82f,0,.87f,1.39f,REELS+id,0);
        box(m,.105f*k,.81f,-.279f,.052f,.497f,.087f,GOLD);
        for(int j=0;j<4;j++)box(m,k*.56f,.2f+.109f*j,-.177f,.8f,.04f,.053f,INK);
    }
    box(m,0,.023f,-.316f,2.53f,.036f,.168f,c);
    box(m,0,2.55f,-.17f,2.53f,.055f,.29f,c);
    marquee(m,0,2.65f,-.164f,id==CASTING_HALL?.048f:.062f,inside?"EXIT":v->name,c);
    if(!inside)for(int i=0;i<3;i++){
        float z=-.84f-i*.38f;
        for(int k=-1;k<=1;k+=2)
            face(m,(Vec){0,.016f,z},(Vec){.42f*k,.016f,z-.19f},
                 (Vec){.42f*k,.016f,z-.25f},(Vec){0,.016f,z-.061f},c);
    }
    world(m);
}
static void room_camera(Market *m)
{
    Walker *p=&m->player;
    const Venue *v=&venues[p->room-1];
    float tilt=.245f+.72f*m->orbit.pitch;
    m->heading=listener_yaw(m);
    m->radius=3.94f*(1+m->orbit.zoom);
    m->s=sinf(m->heading);m->c=cosf(m->heading);
    m->cy=fminf(v->height-.23f,1.47f+m->radius*sinf(tilt));
    m->tilt=(m->cy-1.47f)/m->radius;
    m->level=sqrtf(1-m->tilt*m->tilt);
    m->cx=p->x-m->radius*m->s*m->level+.42f*m->c;
    m->cz=p->z-m->radius*m->c*m->level-.42f*m->s;
    world(m);
}
/* Cut away only the walls between the camera and the player. Furnishings
   in the near foreground also fade from view when looking back at a wall. */
static int in_front(Market *m,Block b)
{
    Vec pt=eye(m,(Vec){b.x,1,b.z});
    return pt.z<m->radius-.54f && fabsf(pt.x)<.56f+fmaxf(b.w,b.d)*.56f;
}
static void house_floor(Market *m,const Venue *v,int id)
{
    int w=m->w,h=m->h;
    for(int j=0;j<h;j++){
        float a=(j-h*.5f)/m->focal,q=(m->tilt+a*m->level)/m->cy;
        if(q<=.01f)continue;
        float d=(m->level-a*m->tilt)/q,u=1/(q*m->focal);
        float x=m->cx+d*m->s-w*.5f*u*m->c,z=m->cz+d*m->c+w*.5f*u*m->s;
        for(int i=0;i<w;i++,x+=u*m->c,z-=u*m->s){
            if(fabsf(x)>v->half+.04f || z<-.04f || z>v->depth+.04f)continue;
            unsigned l=(unsigned)((x+12)*100),r=(unsigned)((z+3)*100);
            int grain=pattern((l/3)*273u+(r/3)*101u)%12;
            Color c;
            if(id==TAPE_SHOP){
                c=mix(0x45202a,0xbd7544,44+pattern((r/28)*91u+(l+r/28*37)/161)%70);
                if(r%28<2 || (l+r/28*37)%161<2)c=0x301825;
                float border=fminf(2.93f-fabsf(x),3.03f-fabsf(z-4.08f));
                if(border>0){
                    unsigned ornament=(l+r)%33;
                    c=border<.12f || (border>.19f && border<.23f)?0xd48254:
                        (ornament<4 || (l-r)%33<5)?0x9b4947:0x713040;
                }
            }else{
                c=id==CASTING_HALL?0x392c43:0x25424b;
                c=mix(c,INK,pattern(l/83*71+r/83)%46);
                if(r%83<2 || l%83<2)c=0x161324;
                if(id==CASTING_HALL && fabsf(fabsf(x)-2.81f)<.127f)
                    c=(l+r)%52>25?0xffb13e:INK;
                if(id==WINTER_GARDEN && (l+r*2)%213<22)c=mix(c,0x88efd6,58);
            }
            float glow=fmaxf(0,1-.018f*x*x-.029f*(z-4)*(z-4));
            c=mix(c,v->light,(int)(glow*32));
            m->rgb[j][i]=add_light(c,grain,grain/2,grain);
            m->inv[j][i]=q;
        }
    }
}
static void room_wall(Market *m,float x,float z,float angle,float length,int id)
{
    const Venue *v=&venues[id];
    model(m,x,z,angle);
    if(m->bz>=0){world(m);return;}
    int pieces=id==CASTING_HALL?3:2;
    float span=length/pieces,h=v->height;
    int soft=treatment(&m->player);
    box(m,0,-.1f,.127f,length+.15f,h+.22f,.25f,v->trim);
    for(int i=0;i<pieces;i++){
        float u=i*span-length*.5f;
        float top=id==CASTING_HALL?4.72f:h;
        int material=REELS+id;
        if(soft && x!=0){
            if(id==TAPE_SHOP)material=VELVET;
            if(id==CASTING_HALL)material=FACADE_GLASS;
        }
        mural(m,u,-.016f,span,0,.08f,top-.08f,material,0);
        if(id==CASTING_HALL)mural(m,u,-.019f,span,0,top,h-top,FACTORY,0);
        if(soft && id==WINTER_GARDEN && x!=0)
            for(int k=0;k<16;k++)box(m,u+.5f*span,1.7f+.226f*k,-.08f,span,.166f,.107f,0x46655a);
        box(m,u,0,-.066f,.133f,h,.16f,INK);
        box(m,u,.27f,-.151f,.055f,top-.6f,.031f,v->light);
    }
    box(m,0,.006f,-.096f,length,.157f,.17f,0x261c30);
    box(m,0,h-.29f,-.146f,length,.2f,.24f,INK);
    box(m,0,h-.32f,-.184f,length,.041f,.264f,v->light);
    world(m);
}
static void overhead(Market *m,const Venue *v,int id)
{
    float y=v->height;
    box(m,0,y,v->depth*.5f,v->half*2,.079f,v->depth,0x362236);
    for(int i=0;i<5;i++){
        float z=(i+.52f)*v->depth/5;
        box(m,0,y-.18f,z,v->half*2,.17f,.16f,INK);
        if(id==TAPE_SHOP){
            if(i%2)continue;
            for(int k=-1;k<=1;k+=2){
                Vec pos=eye(m,(Vec){k*2.71f,y-.6f,z});
                if(pos.z<m->radius*.7f)continue;
                box(m,k*2.71f,y-.56f,z,.029f,.48f,.029f,INK);
                section(m,k*2.71f,y-.72f,z,.34f,.102f,.26f,1,0xab5432);
                section(m,k*2.71f,y-.79f,z,.25f,.32f,.07f,1,0xffd46c);
            }
        }else if(id==CASTING_HALL){
            box(m,0,5.52f,z,v->half*2,.48f,.266f,0x944439);
            box(m,0,5.45f,z,2,.088f,.33f,0xffc98a);
        }else{
            box(m,0,y-.2f,z,v->half*2,.033f,.182f,v->light);
            for(int j=-4;j<=4;j++){
                float len=.17f+.09f*(pattern(i*27+j)%8);
                box(m,j,y-len,z,.045f,len,.043f,0x398263);
                for(int k=0;k<3;k++)box(m,j+(k%2?.1f:-.1f),y-len+.116f*k,z,.232f,.128f,.213f,k?0x709b52:0xe19279);
            }
        }
    }
}
static void deck_model(Market *m,Block b,int id)
{
    const Venue *v=&venues[id];
    int source=deck_source(&m->player);
    model(m,b.x,b.z,0);
    box(m,0,0,0,b.w,.94f,b.d,v->trim);
    box(m,0,.9f,0,b.w+.12f,.1f,b.d+.11f,INK);
    box(m,0,1,.08f,1.4f,.91f,.63f,0x25182b);
    for(int k=-1;k<=1;k+=2){
        box(m,1.12f*k,1,0,.66f,.81f,.67f,INK);
        mural(m,1.12f*k-.293f,-.34f,.59f,0,1.04f,.73f,SPEAKERS,0);
        disc(m,k*.337f,1.55f,-.262f,.296f,source?v->light:0xc58973);
        for(int i=0;i<5;i++){
            float a=i*1.256637f+(source?m->time*1.86f:0);
            disc(m,k*.337f+.182f*cosf(a),1.55f+.182f*sinf(a),-.284f,.067f,INK);
        }
    }
    for(int j=0;j<22;j++){
        float h=source?.055f+.115f*(1+sinf(j*.83f+m->time*9.63f)):.035f;
        box(m,-1.29f+j*.122f,.42f,-.47f,.057f,h,.041f,v->light);
    }
    world(m);
}
static void room_prop(Market *m,Block b,int id)
{
    model(m,b.x,b.z,0);
    float y=b.h,d=b.d,w=b.w;
    if(id==TAPE_SHOP){
        box(m,0,0,0,w,y,d,0x462132);
        for(int i=0;i<3;i++){
            box(m,0,i*y/3,0,w+.039f,.092f,d+.029f,0x9c5740);
            for(int k=-5;k<=5;k++){
                Color c=((Color[]){0xce6267,0x8bd8bc,0xf0b262,0x523549})[pattern(i*47+k)%4];
                box(m,k*w/12,i*y/3+.087f,-d*.48f,.081f,y/3-.14f,.099f,c);
            }
        }
    }else if(id==CASTING_HALL){
        section(m,0,0,0,w*.48f,w*.48f,y,1,0x7e3d44);
        for(int i=0;i<4;i++)section(m,0,i*y*.29f,0,w*.5f,w*.5f,.103f,1,i==3?0xff8d48:INK);
        for(int k=-1;k<=1;k+=2)section(m,.23f*k,y,0,.11f,.112f,.48f,1,0xb06a49);
    }else{
        section(m,0,0,0,.45f,.59f,y*.41f,1,0xb55943);
        section(m,0,y*.395f,0,.63f,.63f,.104f,1,0xeca86c);
        for(int i=0;i<9;i++){
            float a=2.39f*i,x=.58f*sinf(a),z=.58f*cosf(a),h=y*(.85f+.086f*(i%4));
            Vec leaf={x,h,z};
            taper(m,(Vec){0,y*.39f,0},leaf,.081f,.16f,1,i%2?0x329376:0x9ab64e);
            if(!(i%3))section(m,x,h,z,.108f,.044f,.148f,1,0xff8e78);
        }
    }
    world(m);
}
static void interior(Market *m)
{
    Walker *p=&m->player;
    int id=p->room-1;
    const Venue *v=&venues[id];
    float w=v->half,z=v->depth;
    fill(m,0,0,m->w,m->h,0x1e1327);
    house_floor(m,v,id);
    room_wall(m,0,z,0,w*2,id);
    room_wall(m,-w,z*.5f,-1.5707963f,z,id);
    room_wall(m,w,z*.5f,1.5707963f,z,id);
    room_wall(m,0,0,3.14159265f,w*2,id);
    if(m->cz>.3f)entrance(m,id,1);
    overhead(m,v,id);
    for(int i=2;i<ROOM_ITEMS;i++){
        Block b=furnishing(id,i);
        if(in_front(m,b))continue;
        if(i==2)deck_model(m,b,id);
        else room_prop(m,b,id);
    }
    for(int i=0;i<2;i++){
        Block b=neighbours[i];
        if(in_front(m,b) && !p->talk)continue;
        if(!on_duty(p->clock,id,i)){
            box(m,b.x,0,b.z,.9f,1.12f,.69f,0x35253e);
            box(m,b.x,1.12f,b.z,.94f,.06f,.72f,v->light);
            box(m,b.x,1.18f,b.z,.85f,.65f,.35f,INK);
            for(int k=-1;k<=1;k+=2){
                disc(m,b.x+k*.2f,1.53f,b.z-.18f,.17f,GOLD);
                disc(m,b.x+k*.2f,1.53f,b.z-.19f,.08f,INK);
            }
            marquee(m,b.x,1.99f,b.z,.041f,"TAPE",v->light);continue;
        }
        shadow(m,b.x,b.z,.73f);
        if(m->art[RESIDENTS].bytes)sprite(m,RESIDENTS,id,i,b.x,-.036f,b.z,2.14f,i);
        else sprite(m,CROWD,0,1,b.x,0,b.z,2.14f,i);
        /* Movement I shows a waveform over residents with a card. */
        if(m->score.album)continue;
        Color c=(p->visit[id].met&(1<<i))?MINT:GOLD;
        float y=2.32f+.053f*sinf(m->time*3+i);
        box(m,b.x,y,b.z,.1f,.093f,.1f,c);
        box(m,b.x,y+.15f,b.z,.082f,.191f,.082f,c);
    }
    sound_objects(m);
    if(m->avatar!=2 && clear_room(p,p->x+1.15f,p->z+.57f,.29f,0))
        walker_art(m,2,p->x+1.15f,p->z+.57f,1);
    if(!m->view.first){
        if(m->art[WALK].bytes)walker_art(m,m->avatar,p->x,p->z,0);
        else actor(m);
    }
}
