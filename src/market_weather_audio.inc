/* Each front gets its own noise stream, independent of the score, cars
   and tile randomizer. The DSP reads only a copy of the listener pose. */
static int weather_prepare(MarketAudio *s,const unsigned *pose,int monitor,int acoustics)
{
    WeatherAudio *a=&s->sky;
    int sky=pose[0]&3,inside=pose[0]&4,show=pose[0]&8,lead=pose[0]>>4;
    a->to_flute=sky==SKY_FOG?1:0;
    a->to_brass=sky==SKY_CLEAR?1:0;
    a->to_furnace=sky==SKY_RAIN?1:0;
    float level=sky==SKY_STORM?.165f:sky==SKY_RAIN?.095f:0;
    a->rain_target=monitor?level*(inside?.29f:show?.54f:1):0;
    if(a->strike!=pose[1] && sky==SKY_STORM && monitor)a->delay=.37f+.12f*(pose[1]%5);
    a->strike=pose[1];
    if(!a->rain_target)a->delay=0;
    int active=a->rain_target>0 || a->rain>.00001f;
    if(!a->rain_target && a->rain<=.00001f)a->rain=a->tail=a->crack=0;
    for(int i=0;i<3;i++){
        float *t=a->target[i];
        t[0]=t[1]=t[2]=0;
        if(monitor && pose[2+i]){
            float d=((pose[2+i]>>14)&4095u)/(float)TILE_UNITS;
            float gain=show?(i==lead?1.31f:.56f):sky==SKY_STORM?1.06f:.60f;
            gain*=fminf(1,(26-d)/12);
            add_tile_point(t,pose[2+i],acoustics,gain,s->rate);
            active=1;
        }
        if(a->current[i][0]>.00001f)active=1;
    }
    if(active && !a->active){
        a->random=0x321bc8afu;a->step=32;
        a->crack=a->tail=a->roll=0;
    }
    a->active=active;
    return active;
}
static float sky_wave(WeatherAudio *a,int i,float hz,float dt,float mod)
{
    double p=a->phase[i]+hz*6.283185307179586*dt;
    a->phase[i]=p>=6.283185307179586?p-6.283185307179586:p;
    return sinf((float)p+mod);
}
static void weather_mix(MarketAudio *s,float *field)
{
    WeatherAudio *a=&s->sky;
    float dt=1.f/s->rate;
    a->rain+=s->motion*(a->rain_target-a->rain);
    if(a->rain>.000001f){
        float rain[2];
        for(int i=0;i<2;i++){
            float n=(float)roll(&a->random)*(2.f/16777216.f)-1;
            a->drip[i]+=fminf(.94f,14300*dt)*(n-a->drip[i]);
            rain[i]=a->drip[i];
        }
        /* Sheet rain around the listener. A distant, delayed first crack
           excites two successive low passes and a slower rolling tail. */
        if(a->delay>0 && (a->delay-=dt)<=0){a->crack=1;a->tail=1;}
        float noise=rain[0]+rain[1];
        a->air+=fminf(1,3280*dt)*(noise-a->air);
        a->bass+=477*dt*(a->air-a->bass);
        a->roll+=604*dt*(a->bass-a->roll);
        a->wind+=3*dt*(a->roll-a->wind);
        float gust=.85f+.14f*sinf((float)fmod(s->elapsed,630.)*2.27391468f);
        float thunder=2.1f*a->crack*a->air+a->tail*(a->roll-a->wind)*(13+5.f*gust);
        field[0]+=a->rain*(noise*.35f*gust+thunder);
        field[2]+=a->rain*((rain[0]-rain[1])*.53f+.33f*thunder);
        a->crack*=1-15*dt;a->tail*=1-.79f*dt;
    }
    /* The grid shares the street's 92 BPM transport. The envelopes
       soften the attacks so a change of lead never resets an oscillator. */
    a->flute+=s->motion*(a->to_flute-a->flute);
    a->brass+=s->motion*(a->to_brass-a->brass);
    a->furnace+=s->motion*(a->to_furnace-a->furnace);
    if(a->step!=s->step){
        unsigned n=s->step;
        if(a->step==32 || n%8==1 || n==14 || n==23)a->ring[0]=1;
        if(a->step==32 || n%5==0 || n==27)a->ring[1]=1;
        if(a->step==32 || n%16==0)a->ring[2]=1;
        a->step=n;
    }
    const float decay[3]={2.6f,6.3f,.84f},attack[3]={166,230,13};
    for(int i=0;i<3;i++){
        a->body[i]+=attack[i]*dt*(a->ring[i]-a->body[i]);
        a->ring[i]*=1-decay[i]*dt;
        float *c=a->current[i];
        if(a->target[i][0]==0 && c[0]<.000001f)continue;
        for(int j=0;j<4;j++)c[j]+=s->motion*(a->target[i][j]-c[j]);
        float raw,env=a->body[i];
        if(!i){
            /* D on the roof glass, Lark's whistling pipe in the mist,
               or Jun's morning call through a saturated brass bell. */
            float drop=sky_wave(a,0,587.33f,dt,0);
            float pane=sky_wave(a,1,880.81f,dt,.69f*env*drop);
            float d=sky_wave(a,2,293.665f-73.42f*a->brass+146.33f*a->flute,dt,
                             (1-a->brass-a->flute)*1.63f*env*pane);
            raw=env*(.24f*d+.082f*drop+.079f*pane);
            raw+=a->flute*((.075f+.18f*env)*d-raw);
            if(a->brass>.0001f)raw+=a->brass*(.27f*env*tanhf(2.7f*d+.32f*env)-raw);
        }else if(i==1){
            float arc=sky_wave(a,3,330.56f,dt,.39f*sky_wave(a,4,4.61f,dt,0));
            raw=(.04f+.30f*env)*sky_wave(a,5,110.12f,dt,(.64f+3.15f*env)*arc);
            /* Bram's bellows breathe through the rain instead of buzzing. */
            raw+=a->furnace*(env*(.65f*a->air+.115f*arc)-raw);
        }else{
            float wind=sky_wave(a,6,.245f,dt,0);
            float bow=sky_wave(a,7,146.57f,dt,wind);
            raw=(.155f+.131f*env)*sky_wave(a,8,73.416f,dt,(.44f+.31f*wind)*bow)+.08f*bow;
        }
        a->low[i]+=c[3]*(raw-a->low[i]);
        for(int j=0;j<3;j++)field[j]+=c[j]*a->low[i];
    }
}
