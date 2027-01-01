/* The east approaches stay driveable. All working surfaces are on the
   facades, above the road, or painted on the ground. */
static void quay_gate(Market *m);
static void creamery_outside(Market *m);
static void east_street(Market *m)
{
    const East *e=&m->east;
    for(unsigned i=FIRST_EAST;i<SDL_arraysize(blocks);i++){
        if(i==FIRST_EAST+3)creamery_outside(m);
        else tower(m,blocks[i],(int)i);
    }
    quay_gate(m);
    for(int h=0;h<EAST_LINES;h++){
        Block b=blocks[FIRST_EAST+h];
        float front=b.z-b.d*.5f;
        if(hypotf(b.x-m->cx,front-m->cz)>47)continue;
        Color c=halls[h].color;
        int live=(e->save.live>>h)&1;
        model(m,b.x,front,0);
        box(m,0,0,-.08f,6,3.35f,.15f,0x352338);
        box(m,0,0,-.17f,3,2.83f,.06f,INK);
        for(int k=0;k<14;k++){
            float y=.12f+k*.19f;
            box(m,0,y,-.216f,2.91f,.16f,.05f,live?0x23343a:0x523853);
            if(k%3==0)box(m,0,y,-.25f,live?2.8f:.24f,.043f,.02f,live?c:GOLD);
        }
        for(int j=-1;j<=1;j+=2){
            box(m,j*2.79f,0,-.17f,.14f,3.3f,.13f,c);
            box(m,j*1.52f,0,-.194f,.1f,2.86f,.15f,c);
            disc(m,j*2.18f,2.02f,-.199f,.44f,INK);
            int i=halls[h].pair[j>0];
            disc(m,j*2.18f,2.02f,-.22f,.32f,e->save.loaded&(1<<i)?c:0x674963);
            disc(m,j*2.18f,2.02f,-.24f,.16f,INK);
            box(m,j*1.61f,.015f,-.97f,.89f,.05f,.89f,c);
            box(m,j*1.61f,.065f,-.97f,.77f,.02f,.77f,INK);
            if(h==0)for(int k=0;k<4;k++){
                float x=j*(3.12f+.57f*k);
                box(m,x,0,-.14f,.36f,6.7f-k,.28f,0x583a45);
                for(int r=0;r<6-k;r++)
                    box(m,x,.6f+r,-.169f,.42f,.095f,.33f,r==3?c:0xd69976);
            }
            if(h==1)for(int k=0;k<7;k++){
                float x=j*(3.2f+.48f*k),len=1.2f+.7f*(1+cosf(k+m->time*1.6f));
                box(m,x,5-len,-.3f,.085f,len,.07f,GOLD);
                disc(m,x,5-len,-.37f,.14f,c);
            }
            if(h==2)for(int k=0;k<3;k++){
                float x=j*(3.7f+k*.94f);
                section(m,x,7,1,.61f,.33f,4+k,1,0x5c3741);
                section(m,x,11+k,1,.41f,.42f,.42f,1,c);
                for(int r=0;r<4;r++)box(m,x,1.6f+.24f*r,-.16f,.76f,.16f,.16f,r%2?GOLD:c);
            }
        }
        box(m,0,2.93f,-.33f,6.1f,.086f,.67f,c);
        marquee(m,0,3.09f,-.32f,.077f,halls[h].name,live?0xffedbe:c);
        for(int i=-7;i<=7;i++){
            float len=.14f+(live?.86f:.31f)*(.5f+.5f*sinf(i*1.31f+4.81f*m->time));
            box(m,i*.261f,4.26f,-.17f,.154f,len,.16f,c);
        }
        world(m);
    }
    /* Lit tram cables hang over the east-west thoroughfares. */
    if(m->cx>32)for(int h=0;h<EAST_LINES;h++){
        float z=24+22*(h==1)-22*(h==2);
        Color c=halls[h].color;
        for(int k=0;k<12;k++){
            float x=68+k*5.5f;
            if(hypotf(m->cx-x,m->cz-z)>39)continue;
            box(m,x,5.58f,z,5.52f,.073f,.066f,INK);
            box(m,x,5.23f,z,.066f,.41f,.061f,INK);
            box(m,x,4.98f,z,.53f,.27f,.26f,c);
            if(e->save.live&(1<<h))box(m,x+2.61f,5.58f,z,4.85f,.08f,.11f,c);
        }
    }
    for(int i=0;i<6;i++){
        const EastFace *f=&east_faces[i];
        Address a=appointment(m->player.clock,i);
        float x=a.x,z=a.z;
        if(hypotf(m->cx-x,m->cz-z)>34)continue;
        int keeper=i==halls[f->line].keeper;
        Color c=keeper?halls[f->line].color:GOLD;
        int part=voice_of(i);
        if(part>=0 && sky_at(m->player.clock)==SKY_STORM){
            c=circuit_voice[part].color;
            Vec prev={x,3.22f,z};
            for(int j=1;j<=13;j++){
                unsigned n=pattern(137u*j+part+(int)(m->time*5));
                Vec v={x+((int)(n%17)-8)*.037f,3.22f+j*.34f,z};
                taper(m,prev,v,.017f,.024f,1,c);prev=v;
            }
            for(int j=-5;j<=5;j++)
                box(m,x+.14f*j,.034f,z+.31f,.12f,.024f,.78f,c);
        }
        shadow(m,x,z,.69f);
        sprite(m,m->art[EAST_FOLK].bytes?EAST_FOLK:RESIDENTS,i%3,i/3,x,-.037f,z,2.15f,0);
        float y=2.27f+.076f*sinf(m->time*2+i);
        if(keeper){
            for(int k=-2;k<=2;k++)
                box(m,x+k*.105f,y,z,.07f,.15f+.09f*cosf(k+m->time*6),.065f,c);
        }else{
            box(m,x,y,z,.102f,.1f,.103f,c);box(m,x,y+.16f,z,.102f,.21f,.103f,c);
        }
        if(hypotf(m->player.x-x,m->player.z-z)<12 && !m->mirror){
            model(m,x,z,m->heading);
            marquee(m,0,2.67f,0,.046f,f->name,c);
            world(m);
        }
    }
    if(hypotf(33-m->cx,34-m->cz)>42)return;
    if(m->weather.playing){
        /* The columns and the audio returns occupy the same triangle. */
        for(int i=0;i<STORM_PARTS;i++){
            float x=sky_return[i][0],z=sky_return[i][1];
            int lead=m->weather.lead==i;
            Color c=circuit_voice[i].color;
            model(m,x,z,m->heading);
            for(int k=-5;k<=5;k++){
                float t=.5f+.5f*sinf(m->time*(3.1f+i)+k*.76f);
                float h=(lead?2.85f:1.39f)*(.18f+.82f*t)*(1-.088f*abs(k));
                box(m,k*.15f,.04f,0,.105f,h,.13f,mix(c,INK,43));
                box(m,k*.15f,.08f+h,0,.116f,.065f,.14f,0xffefd4);
            }
            marquee(m,0,3.47f,0,.039f,circuit_voice[i].name,c);
            world(m);
        }
        return;
    }
    for(int h=0;h<EAST_LINES;h++)if(e->save.live&(1<<h))for(int k=0;k<2;k++){
        int n=2*h+k,i=halls[h].pair[k^((e->save.reverse>>h)&1)];
        float x,z;east_speaker(e,n,m->time,&x,&z);
        float y=e->show?1.26f+.38f*sinf(m->time*2.41f+n):.53f;
        Color c=halls[h].color;
        box(m,x,0,z,.58f,.072f,.58f,c);
        box(m,x,.07f,z,.049f,y,.049f,c);
        sprite(m,ELEMENTS,i%3,1+i/3,x,y,z,.91f,0);
        for(int j=-2;j<=2;j++)
            box(m,x+j*.14f,y+.97f,z,.08f,.26f+.214f*sinf(9.63f*m->time+n+j),.095f,c);
    }
}
