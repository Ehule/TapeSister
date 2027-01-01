#ifdef NDEBUG
#undef NDEBUG
#endif
#define SDL_MAIN_HANDLED
#define TS_SESTRA_TEST 1
static int test_with_content;
#include "../src/low_market.c"
#include "../src/market_mosaic.h"
#include <assert.h>
static void press(SDL_Scancode code)
{
    SDL_Event e;SDL_zero(e);
    e.type=SDL_KEYDOWN;e.key.windowID=city->id;e.key.keysym.scancode=code;
    assert(market_event(&e));
}
static void sound_test(void)
{
    MarketAudio mix[4]={0};
    double power[3]={0};
    for(int i=0;i<4;i++){
        city->muted=i==3?0:7^(1<<i);
        publish_pose(city);
        assert(market_audio_begin(&mix[i],48000,0));
    }
    for(int t=0;t<48000;t++){
        float l=0,r=0;
        for(int i=0;i<3;i++){
            MarketFrame f=market_audio_frame(&mix[i]);
            l+=f.left;r+=f.right;
            power[i]+=f.left*f.left+f.right*f.right;
        }
        MarketFrame all=market_audio_frame(&mix[3]);
        assert(fabsf(l-all.left)<1e-6f && fabsf(r-all.right)<1e-6f);
        assert(fabsf(l)<1 && fabsf(r)<1);
    }
    for(int i=0;i<3;i++)assert(power[i]>.001);
    MarketAudio *s=&mix[0];
    float distant=s->target[0][0];
    city->player.z=8;city->muted=6;
    for(int turn=0;turn<2;turn++){
        city->player.angle=turn*3.14159265f;publish_pose(city);
        double phase=s->phase[0],l=0,r=0;
        assert(market_audio_begin(s,44100,1));
        assert(s->phase[0]==phase && s->target[0][0]>distant);
        for(int t=0;t<12000;t++){
            MarketFrame f=market_audio_frame(s);
            if(t>6000){l+=f.left*f.left;r+=f.right*f.right;}
        }
        assert(turn?l>r*4:r>l*4);
    }
    city->array=1;publish_pose(city);
    assert(market_audio_begin(s,44100,1));
    double energy=0;
    for(int t=0;t<12000;t++){
        MarketFrame f=market_audio_frame(s);
        if(t>10000){
            assert(f.left==0 && f.right==0);
            energy+=fabsf(f.field[2]);
        }
    }
    assert(energy>1);
    assert(market_audio_begin(s,44100,0) && !s->target[0][0]);
    market_close();
    assert(market_audio_begin(s,44100,1));
    for(int t=0;t<12000;t++){
        MarketFrame f=market_audio_frame(s);
        assert(!f.left && !f.right);
    }
    assert(!market_audio_begin(s,44100,1) && !s->live);
}
/* Feed the room an impulse independently of the synth. Check the return in
   all three FOA components and require the diffuse tail to decay. */
static double impulse(float x,float z,int dry,unsigned rate)
{
    MarketAudio s={0};
    city->player.x=x;city->player.z=z;city->dry=dry;
    publish_pose(city);
    assert(market_audio_begin(&s,rate,1));
    for(unsigned i=0;i<rate/2;i++){
        float field[3]={0};
        room_process(&s.room,field);
    }
    double energy=0,late=0,side=0;
    for(unsigned i=0;i<rate*2;i++){
        float field[3]={i?0.f:.70710678f,0,0};
        room_process(&s.room,field);
        if(!i)field[0]-=.70710678f;
        for(int k=0;k<3;k++){
            assert(isfinite(field[k]) && fabsf(field[k])<1);
            double q=field[k]*field[k];
            if(i<rate/1000)assert(!q);
            if(i>=rate*3/2)late+=q;
            if(k==2)side+=q;
            energy+=q;
        }
    }
    assert(late<.00001);
    if(!dry)assert(side>1e-8);
    return energy;
}
static void acoustics_test(void)
{
    Walker *p=&city->player;reset_market(p);
    assert(impulse(0,14,1,48000)==0);
    unsigned rates[]={8000,44100,48000,96000,192000,384000};
    for(unsigned i=0;i<SDL_arraysize(rates);i++){
        double bridge=impulse(0,14,0,rates[i]);
        double square=impulse(0,23,0,rates[i]);
        assert(bridge>square*3 && bridge>.00001);
    }
    MarketAudio s={0};
    p->x=0;p->z=14;publish_pose(city);
    assert(city->space.bridge==1 && !city->space.market);
    p->z=7;publish_pose(city);
    assert(city->space.market==1 && !city->space.bridge);
    p->x=22;publish_pose(city);
    assert(city->space.lane==1 && !city->space.market);
    p->z=14;publish_pose(city);
    assert(city->space.bridge==1);
    /* Moving north of the rail pier restores the direct path. */
    p->x=0;p->z=14;p->rig[2]=(Van){6,14,0,0};
    assert(obstruction(p,2)>.3f);
    p->z=20;p->rig[2]=(Van){6,20,0,0};
    assert(obstruction(p,2)==0);
    reset_market(p);
    p->rig[2]=(Van){22,22,0,0};
    publish_pose(city);
    assert(city->space.shadow[2]>.98f && city->space.shadow[0]<.01f);
    assert(market_audio_begin(&s,48000,1));
    float blocked=s.target[2][0],cutoff=s.target[2][3],direct=s.target[0][0];
    for(int i=0;i<17000;i++)market_audio_frame(&s);
    double phase=s.phase[0];
    press(SDL_SCANCODE_V);publish_pose(city);
    assert(city->dry && market_audio_begin(&s,48000,1));
    assert(s.phase[0]==phase && s.target[0][0]==direct);
    assert(s.target[2][0]>4*blocked && s.target[2][3]>2*cutoff);
    for(int i=0;i<12000;i++)market_audio_frame(&s);
    assert(s.room.now.wet==0);
    press(SDL_SCANCODE_V);publish_pose(city);
    assert(!city->dry && market_audio_begin(&s,48000,1));
    assert(s.target[2][0]==blocked);
    /* Changing the device rate invalidates old delay times, not the clock. */
    phase=s.phase[0];assert(market_audio_begin(&s,96000,1));
    assert(s.room.rate==96000 && !s.room.write && s.phase[0]==phase);
    reset_market(p);
    for(int i=0;i<VANS;i++)p->rig[i]=(Van){(i-1)*2.52f,14,0,0};
    follow_van(p,1);publish_pose(city);
    assert(market_audio_begin(&s,48000,1));
    for(int i=0;i<48000*6;i++){
        MarketFrame f=market_audio_frame(&s);
        assert(fabsf(f.left)<.98f && fabsf(f.right)<.98f);
    }
    reset_market(p);publish_pose(city);
}
static void vehicle_test(void)
{
    Walker *p=&city->player;
    reset_market(p);
    press(SDL_SCANCODE_E);assert(!p->driver);
    for(int i=0;i<VANS;i++){
        reset_market(p);
        assert(fits(p,i,p->rig[i]));
        Van start=p->rig[i];
        p->x=start.x-1.8f*cosf(start.yaw);
        p->z=start.z+1.8f*sinf(start.yaw);
        assert(clear_at(p,p->x,p->z,.32f) && nearby(p)==i);
        press(SDL_SCANCODE_E);assert(p->driver==i+1);
        for(int j=0;j<50;j++)walk(p,.01f,1,0,0,0);
        assert(p->speed>1);
        press(SDL_SCANCODE_E);assert(p->driver==i+1);
        for(int j=0;j<30;j++)walk(p,.01f,0,0,0,1);
        assert(!p->speed);
        press(SDL_SCANCODE_E);assert(!p->driver && nearby(p)==i);
        assert(clear_at(p,p->x,p->z,.32f));
        assert(hypotf(p->rig[i].x-start.x,p->rig[i].z-start.z)>.5f);
        press(SDL_SCANCODE_E);press(SDL_SCANCODE_P);
        for(int t=0;t<4800 && p->auto_walk;t++){
            walk(p,.005f+.003f*i,0,0,0,0);
            assert(fits(p,i,p->rig[i]));
        }
        assert(p->tiles==63);
        assert(!p->auto_walk && p->found==7 && p->speed==0 && p->next==5);
        assert(hypotf(p->x,p->z-1)<1.2f);
        press(SDL_SCANCODE_P);walk(p,.012f,-1,1,0,0);
        assert(!p->auto_walk && p->speed<0 && p->angle<0);
        for(int n=0;n<230;n++)walk(p,.012f,-1,0,0,0);
        assert(p->speed==0 && p->z> -2.8f && fits(p,i,p->rig[i]));
    }
    reset_market(p);
    /* Move one emitter across a stationary listener without changing its clock. */
    MarketAudio audio={0};
    publish_pose(city);assert(market_audio_begin(&audio,48000,1));
    assert(audio.target[0][2]<0);
    market_audio_frame(&audio);
    double phase=audio.phase[0];
    p->rig[0]=(Van){-2,0,0,0};
    publish_pose(city);assert(market_audio_begin(&audio,48000,1));
    assert(audio.target[0][2]>0 && audio.phase[0]==phase);
    follow_van(p,0);publish_pose(city);assert(market_audio_begin(&audio,48000,1));
    assert(fabsf(audio.target[0][2])<.001f && audio.target[0][0]>.2f);
    assert(!fits(p,0,p->rig[1]));
    assert(!fits(p,0,(Van){3.38f,11.39f,.68f,0}));
    press(SDL_SCANCODE_R);
    assert(!p->driver && !p->found && p->rig[0].x==parking[0].x);
}
static void discovery_test(void)
{
    Walker *p=&city->player;
    MarketAudio audio={0};
    reset_market(p);
    assert(bank && bank->count==MARKET_TILES);
    for(int i=0;i<MARKET_TILES;i++)assert(clear_at(p,objects[i].x,objects[i].z,.32f));
    city->muted=7;
    publish_pose(city);
    assert(market_audio_begin(&audio,48000,1));
    for(int i=0;i<2048;i++){
        MarketFrame f=market_audio_frame(&audio);
        assert(f.left==0 && f.right==0);
    }
    /* Walk to the same landmark at the new pace. */
    for(int i=0;i<240;i++)walk(p,.012f,1,0,0,0);
    assert(p->tiles==1);
    publish_pose(city);
    assert(market_audio_begin(&audio,48000,1) && audio.tiles[0].target[2]>0);
    for(int k=1;k<MARKET_TILES;k++)assert(!audio.tiles[k].target[0]);
    double energy=0;
    for(int i=0;i<24000;i++){
        MarketFrame f=market_audio_frame(&audio);
        energy+=f.left*f.left+f.right*f.right;
    }
    assert(energy>1);
    unsigned version=bank->version;
    press(SDL_SCANCODE_N);assert(bank->version!=version && p->tiles==1);
    press(SDL_SCANCODE_P);assert(p->tiles==1);
    press(SDL_SCANCODE_O);publish_pose(city);
    assert(market_audio_begin(&audio,48000,1) && !audio.tiles[0].target[0]);
    press(SDL_SCANCODE_M);assert(!city->quiet_tiles && !city->muted);
    press(SDL_SCANCODE_M);assert(city->quiet_tiles && city->muted==7);
    press(SDL_SCANCODE_M);press(SDL_SCANCODE_R);
    assert(!p->tiles);
}
static void write_tone(const char *path)
{
    SDL_RWops *f=SDL_RWFromFile(path,"wb");
    assert(f);
    SDL_RWwrite(f,"RIFF",4,1);SDL_WriteLE32(f,48036);
    SDL_RWwrite(f,"WAVEfmt ",8,1);SDL_WriteLE32(f,16);
    SDL_WriteLE16(f,1);SDL_WriteLE16(f,2);SDL_WriteLE32(f,48000);
    SDL_WriteLE32(f,192000);SDL_WriteLE16(f,4);SDL_WriteLE16(f,16);
    SDL_RWwrite(f,"data",4,1);SDL_WriteLE32(f,48000);
    for(int i=0;i<12000;i++){
        SDL_WriteLE16(f,(Uint16)(Sint16)(16000*sinf(.047f*i)));
        SDL_WriteLE16(f,0);
    }
    assert(!SDL_RWclose(f));
}
static void wait_read(Materials *a)
{
    Uint32 start=SDL_GetTicks();
    while(a->worker){
        finish_read(a,0);
        assert(SDL_GetTicks()-start<10000);SDL_Delay(1);
    }
}
static void source_test(void)
{
    Materials *a=&city->materials;
    TsMosaic *page=calloc(1,sizeof *page);
    TsMosaicSource *source=calloc(1,sizeof *source);
    assert(page && source);
    float tone[9000];
    for(int i=0;i<9000;i++)tone[i]=.17f*sinf(.078f*i);
    source->sample=(TsSample){.channels=1,.data=tone,.sample_rate=24000,.frames=9000};
    page->events[4]=(TsMosaicEvent){.id=88,.muted=1,.source=source,.first=100,.last=8100};
    page->events[8]=page->events[4];page->events[8].id=89;
    TsMosaic *active=page;
    assert(market_open_with_materials(market_clips_from_mosaic,&active));
    city->player.tiles=9;
    press(SDL_SCANCODE_T);
    assert(!strcmp(a->origin,"MOSAIC") && bank->count==1 && bank->length[0]==8000);
    assert(city->player.tiles==9 && page->events[4].muted && page->events[4].first==100);
    unsigned before=bank->version;
    active=NULL;free(page);free(source);
    press(SDL_SCANCODE_T);assert(before==bank->version);
    a->provider=NULL;a->owner=NULL;
    char temp[64];
    snprintf(temp,sizeof temp,"LowMarketTests-%u",(unsigned)SDL_GetPerformanceCounter());
    char *dir=SDL_GetPrefPath("TapeSister",temp);
    assert(dir && list_entries(&a->folders,dir,1));
    char *bad=child_path(dir,"a.wav"),*good=child_path(dir,"b.WAV");
    SDL_RWops *f=SDL_RWFromFile(bad,"wb");
    assert(f);SDL_RWwrite(f,"bad",3,1);SDL_RWclose(f);
    press(SDL_SCANCODE_F);assert(a->picking);paint(city);
    press(SDL_SCANCODE_ESCAPE);assert(!a->picking && bank->version==before);
    press(SDL_SCANCODE_F);press(SDL_SCANCODE_L);
    assert(a->worker && !a->picking);wait_read(a);
    assert(bank->version==before);
    write_tone(good);
    SDL_Event e={0};e.type=SDL_DROPFILE;e.drop.windowID=city->id+1;e.drop.file=SDL_strdup(dir);
    assert(!market_event(&e));e.drop.windowID=city->id;
    assert(market_event(&e) && a->worker);wait_read(a);
    assert(!strcmp(a->origin,"FOLDER") && bank->count==1 && bank->version!=before);
    assert(bank->length[0]>=5900 && bank->length[0]<=6100);
    assert(city->player.tiles==9);
    float peak=0;
    for(unsigned i=0;i<bank->length[0];i++)peak=fmaxf(peak,fabsf(bank->pcm[0][i]));
    assert(peak>.1f && peak<.22f);
    press(SDL_SCANCODE_N);assert(!strcmp(a->origin,"GENERATED"));
    start_read(a,dir);finish_read(a,1);
    assert(!a->worker && !strcmp(a->origin,"GENERATED"));
    remove(bad);remove(good);
#ifdef _WIN32
    RemoveDirectoryA(dir);
#else
    remove(dir);
#endif
    SDL_free(dir);SDL_free(bad);SDL_free(good);
    press(SDL_SCANCODE_R);
}
static void exchange_test(void)
{
    Walker *p=&city->player;
    reset_market(p);
    press(SDL_SCANCODE_E);assert(p->talk);paint(city);
    press(SDL_SCANCODE_ESCAPE);assert(!p->talk && !p->tiles);
    press(SDL_SCANCODE_E);press(SDL_SCANCODE_E);
    assert(p->tiles==1 && p->held==1 && !p->talk);
    press(SDL_SCANCODE_P);
    for(int i=0;i<495;i++)walk(p,.01f,0,0,0,0);
    assert(p->auto_walk && p->held==1 && fabsf(p->z-14)<1);
    assert(p->spot[0].z==p->z);
    press(SDL_SCANCODE_P);press(SDL_SCANCODE_Q);
    assert(!p->held && p->placed==1);
    float z=p->spot[0].z;
    for(int i=0;i<17;i++)walk(p,.01f,0,1,0,0);
    assert(p->spot[0].z==z && p->x>p->spot[0].x);
    publish_pose(city);
    MarketAudio audio={0};
    assert(market_audio_begin(&audio,48000,1) && audio.tiles[0].target[2]>0);
    press(SDL_SCANCODE_Q);
    assert(p->held==1 && !p->placed);
    p->x=4.55f;p->z=11;p->angle=1.57f;
    press(SDL_SCANCODE_Q);assert(p->held==1);
    press(SDL_SCANCODE_R);
    assert(!p->placed && !p->held && !p->tiles && p->spot[0].x==objects[0].x);
}
static void take_test(void)
{
    MarketAudio audio={0};
    float block[1024];
    char path[sizeof take.path];
    reset_market(&city->player);
    city->muted=0;city->quiet_tiles=0;
    publish_pose(city);
    assert(market_audio_begin(&audio,48000,0));
    press(SDL_SCANCODE_F2);assert(take_writer && atomic_load(&taking));
    SDL_strlcpy(path,take.path,sizeof path);
    market_audio_callback(&audio,(Uint8 *)block,sizeof block);
    paint(city);
    press(SDL_SCANCODE_F2);assert(!take_writer && !atomic_load(&taking));
    SDL_AudioSpec spec;
    Uint8 *buf=NULL;
    Uint32 len=0;
    assert(SDL_LoadWAV(path,&spec,&buf,&len));
    assert(spec.freq==48000 && spec.channels==2 && spec.format==AUDIO_F32SYS);
    assert(len==sizeof block && memcmp(buf,block,len)==0);
    SDL_FreeWAV(buf);remove(path);
    /* The optional direct field still records a non-silent stereo monitor.
       Stop on a device rate transition before any mismatched frame. */
    city->array=1;publish_pose(city);
    memset(&audio,0,sizeof audio);
    assert(market_audio_begin(&audio,44100,1));
    press(SDL_SCANCODE_F2);assert(take_writer);
    SDL_strlcpy(path,take.path,sizeof path);
    for(int i=0;i<8192;i++){
        MarketFrame f=market_audio_frame(&audio);
        assert(f.left==0 && f.right==0);
    }
    assert(market_audio_begin(&audio,48000,1));market_audio_frame(&audio);
    market_service(10);assert(!take_writer);
    assert(SDL_LoadWAV(path,&spec,&buf,&len));
    assert(spec.freq==44100 && len==8192*2*sizeof(float));
    float peak=0;
    for(unsigned i=0;i<len/sizeof(float);i++)peak=fmaxf(peak,fabsf(((float *)buf)[i]));
    assert(peak>.01f);
    SDL_FreeWAV(buf);remove(path);
    city->array=0;publish_pose(city);
    press(SDL_SCANCODE_F2);assert(take_writer);
    SDL_strlcpy(path,take.path,sizeof path);
    market_audio_callback(&audio,(Uint8 *)block,sizeof block);
    market_close();assert(!take_writer && !market_active());
    assert(SDL_LoadWAV(path,&spec,&buf,&len) && len==sizeof block);
    SDL_FreeWAV(buf);remove(path);
    assert(market_open());
}
static void display_test(void)
{
    for(int i=0;i<ART_COUNT;i++)assert(city->art[i].bytes);
    for(int i=0;i<3;i++){
        press(SDL_SCANCODE_C);
        assert(city->avatar==(i+1)%3);
        paint(city);
    }
    /* A chase camera can cross a facade's near plane in either direction. */
    Walker saved=city->player;
    follow_van(&city->player,1);
    for(int i=0;i<8;i++){
        city->player.angle=i*.79f;city->radius=0;paint(city);
    }
    city->player=saved;city->radius=city->lift=0;
    int original=city->quality;
    Walker p=city->player;
    for(int i=0;i<PRESETS;i++){
        press(SDL_SCANCODE_G);
        assert(city->quality==(original+i+1)%PRESETS);
        paint(city);
        assert(city->w==widths[city->quality] && city->h==city->w*9/16);
        assert(city->inv[city->h/2][city->w/2]>0);
        assert(!memcmp(&p,&city->player,sizeof p));
    }

}
static void stride_test(void)
{
    Walker p;
    for(int run=0;run<=1;run++){
        reset_market(&p);
        int last=0,steps=0;
        for(int i=0;i<200;i++){
            walk(&p,.01f,1,0,0,run);
            int pose=gait_pose(&p);
            if(pose && pose!=last){
                assert(pose==(steps%2?2:run?3:1));
                steps++;
            }
            last=pose;
        }
        assert(steps==(run?7:5));
        assert(fabsf(p.z-(run?12.f:5.6f))<.001f);
    }
    reset_market(&p);
    for(int i=0;i<200;i++)walk(&p,.005f,1,1,0,0);
    assert(fabsf(hypotf(p.x,p.z)-2.8f)<.001f);
    assert(fabsf(p.step-fmodf(2.8f*6.28318531f/2.22f,6.28318531f))<.001f);
    float phase=p.step;
    p.x=0;p.z=-4.679f;
    for(int i=0;i<100;i++)walk(&p,.01f,-1,0,0,0);
    assert(p.step==phase && !p.coast && !gait_pose(&p));
    walk(&p,.01f,0,0,1,0);
    assert(p.step==phase);
}
static void mouse_button(Uint32 type,Uint8 button)
{
    SDL_Event e={0};
    e.type=type;e.button.windowID=city->id;e.button.button=button;
    assert(market_event(&e));
}
static void orbit_test(void)
{
    Market *m=city;
    Walker *p=&m->player;
    MarketAudio a={0};
    press(SDL_SCANCODE_R);
    p->tiles=1;
    Walker original=*p;
    paint(m);publish_pose(m);
    assert(market_audio_begin(&a,48000,0));
    float level=a.target[0][0],left=a.tiles[0].target[2];
    assert(a.target[0][2]<0 && left>0);
    market_audio_frame(&a);
    double clock=a.elapsed;
    SDL_Event e={0};
    e.type=SDL_MOUSEMOTION;e.motion.windowID=m->id;e.motion.xrel=571;
    e.motion.state=SDL_BUTTON_RMASK;
    assert(market_event(&e) && !m->orbit.yaw);
    mouse_button(SDL_MOUSEBUTTONDOWN,SDL_BUTTON_RIGHT);
    e.motion.windowID++;
    assert(!market_event(&e) && !m->orbit.yaw);
    e.motion.windowID=m->id;
    assert(market_event(&e));
    mouse_button(SDL_MOUSEBUTTONUP,SDL_BUTTON_RIGHT);
    assert(!m->orbit.dragging && !m->orbit.relative);
    paint(m);publish_pose(m);
    assert(m->c<-.99f && !memcmp(p,&original,sizeof original));
    for(int i=0;i<3;i++){
        m->avatar=i;
        paint(m);
    }
    m->avatar=0;
    assert(market_audio_begin(&a,48000,0) && a.elapsed==clock);
    assert(a.target[0][0]==level && a.target[0][2]>0 && a.tiles[0].target[2]<0);
    assert(a.room.target.cos_yaw<-.99f);
    SDL_Event wheel={0};
    wheel.type=SDL_MOUSEWHEEL;wheel.wheel.windowID=m->id;wheel.wheel.y=1000;
    float radius=m->radius;
    assert(market_event(&wheel));paint(m);
    assert(m->radius<radius && m->radius>3);
    mouse_button(SDL_MOUSEBUTTONDOWN,SDL_BUTTON_RIGHT);
    e.motion.xrel=0;e.motion.yrel=10000;
    assert(market_event(&e));paint(m);
    assert(m->tilt>.5f && m->cy>0 && isfinite(m->cx));
    publish_pose(m);assert(market_audio_begin(&a,48000,0));
    assert(a.target[0][0]==level && a.elapsed==clock);
    mouse_button(SDL_MOUSEBUTTONUP,SDL_BUTTON_RIGHT);
    press(SDL_SCANCODE_W);
    assert(!m->orbit.yaw && cosf(p->angle)<-.99f);
    memset(m->keys,0,sizeof m->keys);
    mouse_button(SDL_MOUSEBUTTONDOWN,SDL_BUTTON_MIDDLE);
    assert(!m->orbit.pitch && !m->orbit.zoom);
    mouse_button(SDL_MOUSEBUTTONDOWN,SDL_BUTTON_RIGHT);
    e.motion.state=0;
    assert(market_event(&e) && !m->orbit.dragging && !m->orbit.pitch);
    e.motion.state=SDL_BUTTON_RMASK;
    press(SDL_SCANCODE_R);press(SDL_SCANCODE_P);
    mouse_button(SDL_MOUSEBUTTONDOWN,SDL_BUTTON_RIGHT);
    e.motion.xrel=-288;e.motion.yrel=-10000;
    assert(market_event(&e));paint(m);
    assert(p->auto_walk && !p->angle && m->s<-.99f && m->cy>0);
    press(SDL_SCANCODE_H);
    assert(!m->orbit.dragging);
    mouse_button(SDL_MOUSEBUTTONDOWN,SDL_BUTTON_RIGHT);
    assert(!m->orbit.dragging);
    press(SDL_SCANCODE_H);press(SDL_SCANCODE_R);press(SDL_SCANCODE_E);
    assert(p->talk);
    mouse_button(SDL_MOUSEBUTTONDOWN,SDL_BUTTON_RIGHT);
    assert(!m->orbit.dragging);
    press(SDL_SCANCODE_E);follow_van(p,0);
    float yaw=p->angle;
    mouse_button(SDL_MOUSEBUTTONDOWN,SDL_BUTTON_RIGHT);
    assert(market_event(&e));paint(m);publish_pose(m);
    assert(p->angle==yaw && p->rig[0].yaw==yaw && !p->speed);
    assert(market_audio_begin(&a,48000,0));
    assert(fabsf(a.target[0][2])<.001f && fabsf(a.tiles[0].target[2])<.001f);
    e.type=SDL_WINDOWEVENT;e.window.windowID=m->id;e.window.event=SDL_WINDOWEVENT_FOCUS_LOST;
    assert(market_event(&e) && !m->orbit.dragging && !m->orbit.relative);
    mouse_button(SDL_MOUSEBUTTONDOWN,SDL_BUTTON_RIGHT);
    press(SDL_SCANCODE_ESCAPE);assert(market_active() && !m->orbit.dragging);
    press(SDL_SCANCODE_R);
    assert(!m->orbit.yaw && !m->orbit.pitch && !m->orbit.zoom);
    /* A backwards orbit while walking must not reverse the travel,
       move the carried tile independently, or advance the clock. */
    hold_tile(p,0);
    press(SDL_SCANCODE_W);
    mouse_button(SDL_MOUSEBUTTONDOWN,SDL_BUTTON_RIGHT);
    e.type=SDL_MOUSEMOTION;e.motion.windowID=m->id;e.motion.state=SDL_BUTTON_RMASK;
    e.motion.xrel=571;e.motion.yrel=0;
    assert(market_event(&e));
    m->last=SDL_GetTicks()-40;
    market_service(100);
    assert(!p->angle && p->z>0 && p->spot[0].z==p->z && m->c<-.99f);
    assert(market_audio_begin(&a,48000,0) && a.elapsed==clock);
    assert(fabsf(a.tiles[0].target[2])<.001f);
    press(SDL_SCANCODE_F);assert(!m->orbit.dragging && m->materials.picking);
    mouse_button(SDL_MOUSEBUTTONDOWN,SDL_BUTTON_RIGHT);
    assert(!m->orbit.dragging);
    press(SDL_SCANCODE_ESCAPE);press(SDL_SCANCODE_R);
}
static void district_collision_test(void)
{
    Walker p;
    reset_market(&p);
    for(unsigned i=0;i<SDL_arraysize(furniture);i++){
        Block b=furniture[i];
        assert(!clear_at(&p,b.x,b.z,.32f));
        assert(!fits(&p,0,(Van){b.x,b.z,.31f,0}));
    }
    /* The first crate now stops a sprint before the orange van. */
    p.x=3.6f;
    for(int j=0;j<200;j++)walk(&p,.012f,1,0,0,1);
    assert(p.z>2.8f && p.z<2.93f && clear_at(&p,p.x,p.z,.32f));
    assert(clear_above(&p,3.84f,3.7f,.15f,1.65f));
    /* Old north and east edges are real crossroads, new ends are solid. */
    assert(clear_at(&p,0,28,.32f) && clear_at(&p,26.5f,1,.32f));
    assert(!clear_at(&p,0,71.7f,.32f) && clear_at(&p,70.7f,1,.32f) && !clear_at(&p,EAST_EDGE-.3f,1,.32f));
    assert(!fits(&p,0,(Van){66,70,0,0}));
    assert(fits(&p,0,(Van){69,45,1.57f,0}));
    assert(!fits(&p,0,(Van){EAST_EDGE-2,45,1.57f,0}));
    for(int i=0;i<RELAYS;i++){
        Block b=blocks[FIRST_RELAY+i],r=blocks[FIRST_SPEAKER+i];
        assert(!clear_at(&p,b.x,b.z,.32f) && !clear_at(&p,r.x,r.z,.32f));
        assert(!fits(&p,0,(Van){b.x,b.z,.58f,0}) && !fits(&p,0,(Van){r.x,r.z,.58f,0}));
    }
    /* Drive between the warehouses. Stop against the new perimeter,
       reverse out and leave the van on a clear side. */
    p.rig[0]=(Van){44,34.5f,1.5707963f,0};follow_van(&p,0);
    for(int i=0;i<500;i++){
        walk(&p,.012f,1,0,0,0);
        assert(fits(&p,0,p.rig[0]));
    }
    assert(p.x>68 && !p.speed);
    for(int i=0;i<90;i++)walk(&p,.012f,-1,0,0,0);
    for(int i=0;i<40;i++)walk(&p,.012f,0,0,0,1);
    assert(p.x<66);
    interact(&p);assert(!p.driver && clear_at(&p,p.x,p.z,.32f));
}
static void district_test(void)
{
    Market *m=city;
    Walker *p=&m->player;
    press(SDL_SCANCODE_R);
    mouse_button(SDL_MOUSEBUTTONDOWN,SDL_BUTTON_RIGHT);
    press(SDL_SCANCODE_TAB);assert(m->map && !m->orbit.dragging);
    Walker saved=*p;
    press(SDL_SCANCODE_W);press(SDL_SCANCODE_E);
    m->last=SDL_GetTicks()-66;market_service(100);
    assert(!memcmp(p,&saved,sizeof saved) && !m->keys[SDL_SCANCODE_W]);
    press(SDL_SCANCODE_ESCAPE);assert(!m->map && market_active());
    p->x=66;p->z=12;
    press(SDL_SCANCODE_X);assert(!linked(p));
    p->tiles=1<<3;p->speed=2;
    press(SDL_SCANCODE_X);assert(!linked(p));
    p->speed=0;
    press(SDL_SCANCODE_X);assert(p->patch[FOUNDRY]==4);
    p->tiles|=1<<5;
    press(SDL_SCANCODE_X);assert(p->patch[FOUNDRY]==6);
    press(SDL_SCANCODE_4);assert(p->patch[FOUNDRY]==6);
    p->x=33;p->z=34;
    press(SDL_SCANCODE_X);press(SDL_SCANCODE_4);
    assert(!p->solo && p->patch[FOUNDRY]==6);
    for(int v=0;v<=VANS;v++){
        press(SDL_SCANCODE_R);
        if(v)follow_van(p,v-1);
        press(SDL_SCANCODE_TAB);press(SDL_SCANCODE_J);
        assert(p->auto_walk==CITY_TOUR && !m->map && !linked(p));
        int visits=0;
        for(int n=0;n<43000 && p->auto_walk;n++){
            float dt=.006f+.002f*v;
            walk(p,dt,0,0,0,0);
            assert(v?fits(p,v-1,p->rig[v-1]):clear_at(p,p->x,p->z,.32f));
            int id=near_station(p);
            if(id<0 || p->patch[id] || p->speed || p->coast)continue;
            float x=p->x,z=p->z;
            for(int j=0;j<60;j++)walk(p,dt,0,0,0,0);
            assert(p->auto_walk==CITY_TOUR && p->x==x && p->z==z);
            assert(next_patch(p,id));
            press(SDL_SCANCODE_X);assert(p->patch[id]);
            if(v==1){publish_pose(m);paint(m);}
            visits++;
        }
        assert(!p->auto_walk && !p->speed && in_court(p) && linked(p)==3 && visits==3);
    }
    press(SDL_SCANCODE_TAB);paint(m);press(SDL_SCANCODE_TAB);
    p->tiles=63;
    int before[RELAYS];memcpy(before,p->patch,sizeof before);
    for(int i=0;i<RELAYS;i++){
        press((SDL_Scancode)(SDL_SCANCODE_4+i));
        assert(p->patch[i]!=before[i] && p->patch[i]==stations[i].pair[1]+1);
        press(SDL_SCANCODE_X);assert(p->solo==i+1);
    }
    press(SDL_SCANCODE_X);assert(!p->solo);
    press(SDL_SCANCODE_P);assert(linked(p)==3 && p->auto_walk==MARKET_TOUR);
    press(SDL_SCANCODE_J);assert(p->auto_walk==CITY_TOUR);
    walk(p,.012f,0,1,0,0);assert(!p->auto_walk);
    press(SDL_SCANCODE_R);assert(!linked(p) && !p->tiles);
    m->materials.notice[0]=0;
    memset(m->keys,0,sizeof m->keys);
}
static void relay_audio_test(void)
{
    Market *m=city;
    Walker *p=&m->player;
    MarketAudio audio={0};
    reset_market(p);
    p->x=136;p->z=71;p->tiles=63;
    m->muted=m->array=m->quiet_tiles=0;
    publish_pose(m);
    assert(market_audio_begin(&audio,48000,1));
    for(int i=0;i<VANS;i++){
        assert(audio.target[i][0]>0 && audio.target[i][0]<.025f);
        unsigned pose=(unsigned)SDL_AtomicGet(&source_pose[i]);
        assert(!(pose>>30));
        assert(fabsf(((pose>>16)&16383u)/(float)VAN_UNITS-hypotf(p->x-p->rig[i].x,p->z-p->rig[i].z))<.0053f);
    }
    for(int i=0;i<MARKET_TILES;i++){
        unsigned word=(unsigned)SDL_AtomicGet(&tile_pose[i]);
        assert(fabsf(((word>>14)&4095u)/(float)TILE_UNITS-hypotf(p->x-p->spot[i].x,p->z-p->spot[i].z))<.021f);
    }
    p->x=44;p->z=14;assert(!measure_space(p).bridge);
    p->x=66;p->z=12;assert(measure_space(p).bridge>.7f);
    p->x=0;p->z=56;assert(measure_space(p).market>.9f);
    p->x=55;p->z=34;assert(measure_space(p).lane>.9f);
    p->x=33;p->z=34;
    m->muted=7;
    publish_pose(m);assert(market_audio_begin(&audio,48000,1));
    float street=audio.tiles[3].target[0];
    for(int i=0;i<RELAYS;i++)p->patch[i]=next_patch(p,i);
    publish_pose(m);assert(market_audio_begin(&audio,48000,1));
    for(int i=0;i<RELAYS;i++)assert(audio.tiles[p->patch[i]-1].target[0]>.35f);
    assert(audio.tiles[3].target[2]<-.3f && audio.tiles[0].target[2]>.3f);
    double energy=0;
    for(int i=0;i<12000;i++){
        MarketFrame f=market_audio_frame(&audio);
        energy+=f.left*f.left+f.right*f.right;
    }
    assert(energy>.1);
    double time=audio.elapsed;
    press(SDL_SCANCODE_X);publish_pose(m);assert(market_audio_begin(&audio,48000,1));
    assert(audio.tiles[3].target[0]>.35f && audio.tiles[0].target[0]<.1f);
    press(SDL_SCANCODE_4);publish_pose(m);assert(market_audio_begin(&audio,48000,1));
    assert(audio.elapsed==time && audio.tiles[5].target[0]>.35f && audio.tiles[3].target[0]==street);
    m->orbit.yaw=3.141593f;publish_pose(m);assert(market_audio_begin(&audio,48000,1));
    assert(audio.tiles[5].target[2]>.3f);
    m->array=1;publish_pose(m);assert(market_audio_begin(&audio,48000,0));
    assert(!audio.tiles[5].target[0]);
    assert(market_audio_begin(&audio,48000,1) && audio.tiles[5].target[0]>.35f);
    press(SDL_SCANCODE_O);publish_pose(m);assert(market_audio_begin(&audio,48000,1));
    for(int i=0;i<MARKET_TILES;i++)assert(!audio.tiles[i].target[0]);
    m->muted=m->array=m->quiet_tiles=0;
    press(SDL_SCANCODE_R);memset(m->keys,0,sizeof m->keys);publish_pose(m);
}
static void visits_test(void)
{
    Market *m=city;
    Walker *p=&m->player;
    int quality=m->quality;
    press(SDL_SCANCODE_R);
    m->quiet_tiles=m->muted=m->array=m->dry=0;
    for(int i=0;i<VENUES;i++){
        const Venue *v=&venues[i];
        /* The door is on the actual facade and approachable from the road. */
        p->x=v->x;p->z=i==WINTER_GARDEN?45:1;p->angle=0;
        for(int j=0;j<350;j++)walk(p,.01f,1,0,0,0);
        assert(near_door(p)==i && p->z<v->z-.31f);
        float x=p->x,z=p->z;
        press(SDL_SCANCODE_E);
        assert(p->room==i+1 && near_exit(p) && clear_at(p,p->x,p->z,.32f));
        assert(nearby(p)<0 && near_station(p)<0 && near_door(p)<0);
        for(int k=0;k<ROOM_ITEMS;k++){
            Block b=furnishing(i,k);
            assert(!clear_at(p,b.x,b.z,.32f));
        }
        assert(!clear_at(p,0,-.1f,.32f) && !clear_at(p,v->half,4,.32f));
        press(SDL_SCANCODE_E);assert(!p->room && p->x==x && p->z==z);
        press(SDL_SCANCODE_TAB);press((SDL_Scancode)(SDL_SCANCODE_7+i));
        assert(!m->map && near_door(p)==i && !memcmp(p->rig,parking,sizeof parking));
        press(SDL_SCANCODE_E);
        m->quality=i;
        paint(m);
        press(SDL_SCANCODE_TAB);paint(m);press(SDL_SCANCODE_ESCAPE);
        assert(p->room && !m->map);
        for(int j=0;j<81;j++)walk(p,.01f,1,-.49f,0,0);
        assert(near_person(p)==0);
        int initial=p->tiles;
        press(SDL_SCANCODE_E);press(SDL_SCANCODE_RIGHT);
        assert(p->talk==2 && deck_source(p)==1+v->input[1] && p->tiles==initial);
        publish_pose(m);paint(m);
        assert(SDL_AtomicGet(&deck_pose) && !SDL_AtomicGet(&patch_pose));
        float x0=p->x;
        walk(p,.1f,0,1,0,0);assert(p->x==x0);
        press(SDL_SCANCODE_ESCAPE);assert(p->room && !p->talk && !p->visit[i].met && !deck_source(p));
        press(SDL_SCANCODE_E);press(SDL_SCANCODE_RETURN);
        assert(p->visit[i].met==1 && p->visit[i].deck==1 && (p->tiles&(1<<v->input[0])));
        press(SDL_SCANCODE_E);press(SDL_SCANCODE_RIGHT);
        assert(!deck_source(p));press(SDL_SCANCODE_ESCAPE);
        assert(deck_source(p)==1+v->input[0]);
        for(int j=0;j<97;j++)walk(p,.01f,.225f,1,0,0);
        assert(near_person(p)==1);
        press(SDL_SCANCODE_E);assert(p->talk==3 && treatment(p));
        press(SDL_SCANCODE_LEFT);assert(!treatment(p));
        press(SDL_SCANCODE_V);assert(m->dry);press(SDL_SCANCODE_V);
        paint(m);press(SDL_SCANCODE_RIGHT);press(SDL_SCANCODE_E);
        assert(treatment(p) && p->visit[i].met==3 && !p->talk);
        press(SDL_SCANCODE_E);assert(!treatment(p));press(SDL_SCANCODE_ESCAPE);
        assert(treatment(p) && !p->talk);
        m->orbit.yaw=3.12f;paint(m);press(SDL_SCANCODE_ESCAPE);
        assert(!p->room && !m->orbit.yaw && near_door(p)==i);
        press(SDL_SCANCODE_E);assert(treatment(p) && p->visit[i].deck==1);
        press(SDL_SCANCODE_J);assert(!p->room && p->auto_walk==CITY_TOUR);
        press(SDL_SCANCODE_J);assert(p->visit[i].met==3);
    }
    /* The same local position in two rooms represents different places. */
    press(SDL_SCANCODE_R);
    for(int i=0;i<VENUES;i++)assert(!p->visit[i].deck && !p->visit[i].met && !p->visit[i].treated);
    press(SDL_SCANCODE_E);press(SDL_SCANCODE_E);assert(p->held==1);
    press(SDL_SCANCODE_TAB);press(SDL_SCANCODE_9);press(SDL_SCANCODE_E);
    p->visit[2].deck=1;
    assert(p->held==1 && p->spot[0].room==3);
    press(SDL_SCANCODE_Q);publish_pose(m);
    assert(!p->held && pickup(p)==0 && SDL_AtomicGet(&tile_pose[0]) && !SDL_AtomicGet(&deck_pose));
    press(SDL_SCANCODE_TAB);press(SDL_SCANCODE_7);press(SDL_SCANCODE_E);
    publish_pose(m);assert(pickup(p)<0 && !SDL_AtomicGet(&tile_pose[0]));
    press(SDL_SCANCODE_P);press(SDL_SCANCODE_P);assert(p->spot[0].room==3);
    press(SDL_SCANCODE_TAB);press(SDL_SCANCODE_9);press(SDL_SCANCODE_E);
    press(SDL_SCANCODE_Q);press(SDL_SCANCODE_ESCAPE);assert(p->held==1 && !p->spot[0].room);
    follow_van(p,0);
    press(SDL_SCANCODE_TAB);press(SDL_SCANCODE_7);
    assert(!p->room && p->driver==1 && p->x==parking[0].x);
    press(SDL_SCANCODE_R);m->quality=quality;m->materials.notice[0]=0;
    p->rig[0]=(Van){8,2.72f,0,0};
    assert(!go_to_door(p,0) && p->x==0 && p->z==0);
    press(SDL_SCANCODE_R);memset(m->keys,0,sizeof m->keys);
}
static double knock_tail(int id,int soft,int dry,unsigned rate)
{
    Walker *p=&city->player;
    MarketAudio a={0};
    reset_market(p);
    assert(go_to_door(p,id));visit_door(p,id);
    p->visit[id].treated=soft;city->dry=dry;city->knocks=0;
    publish_pose(city);assert(market_audio_begin(&a,rate,0));
    for(unsigned t=0;t<rate/3;t++)market_audio_frame(&a);
    assert(a.room.target.inside && !a.knock_left);
    press(SDL_SCANCODE_K);publish_pose(city);assert(market_audio_begin(&a,rate,0));
    assert(a.knock_left==rate/24);
    double energy=0,tail=0;
    for(unsigned t=0;t<rate;t++){
        MarketFrame f=market_audio_frame(&a);
        assert(isfinite(f.left) && isfinite(f.right) && fabsf(f.left)<1 && fabsf(f.right)<1);
        double e=f.left*f.left+f.right*f.right;
        if(t>=rate/8)tail+=e;
        energy+=e;
    }
    assert(energy>.01);
    assert(market_audio_begin(&a,rate,0) && !a.knock_left);
    return tail;
}
static void room_audio_test(void)
{
    city->muted=7;city->quiet_tiles=city->array=0;
    unsigned rates[]={8000,44100,48000,96000,192000,384000};
    for(unsigned j=0;j<SDL_arraysize(rates);j++){
        unsigned rate=rates[j];
        double bare[VENUES];
        for(int i=0;i<VENUES;i++){
            bare[i]=knock_tail(i,0,0,rate);
            double treated=knock_tail(i,1,0,rate);
            assert(treated>0 && bare[i]>treated*2);
        }
        assert(bare[CASTING_HALL]>bare[WINTER_GARDEN]*2 && bare[WINTER_GARDEN]>bare[TAPE_SHOP]*2);
        assert(knock_tail(CASTING_HALL,0,1,rate)==0);
    }
    MarketAudio a={0};
    press(SDL_SCANCODE_M);press(SDL_SCANCODE_K);publish_pose(city);
    assert(market_audio_begin(&a,48000,0) && !a.knock_left);
    press(SDL_SCANCODE_M);city->dry=0;city->knocks=0;
    press(SDL_SCANCODE_R);memset(city->keys,0,sizeof city->keys);publish_pose(city);
}
/* No album audio, save files or network access in these tests. */
static void chapter_test(void)
{
    press(SDL_SCANCODE_R);
    city->muted=city->quiet_tiles=city->array=0;
    Score *q=&city->score;
    Album *a=calloc(1,sizeof *a);assert(a);
    const char bad[]="SESTRA13SHORT";
    a->file=SDL_RWFromConstMem(bad,sizeof bad);
    assert(a->file && !read_score(a));SDL_RWclose(a->file);
    memset(a,0,sizeof *a);
    for(int i=0;i<CARDS;i++){
        Fragment *c=&a->cards[i];
        c->length=12000;c->samples=calloc(c->length,sizeof *c->samples);
        assert(c->samples);
        for(int j=0;j<c->length;j++)c->samples[j]=(Sint16)(10000*sinf(.031f*j));
        c->level=.0001f;c->lane=CARDS-1-i;c->needed=5;
        SDL_strlcpy(c->name,"TEST",sizeof c->name);a->order[c->lane]=i;
        a->events[i]=(ScoreEvent){i,c->lane,0,240,0,0,5,.14f,0,1};
    }
    *q=(Score){.album=a,.page=SLEEVE,.selected=-1};
    Walker *p=&city->player;
    paint(city);press(SDL_SCANCODE_RETURN);
    /* At midnight, reach all twelve cards via the doors and the six
       unattended counters even with the night crew on Tape Row. */
    set_clock(city,1440);
    assert(q->page==STREET && !export_chapter(q));
    for(int h=0;h<VENUES;h++){
        press(SDL_SCANCODE_TAB);paint(city);press((SDL_Scancode)(SDL_SCANCODE_7+h));
        press(SDL_SCANCODE_E);assert(!p->room && !missing(q,h,0));
        press(SDL_SCANCODE_E);assert(p->room==h+1);
        for(int j=0;j<2;j++){
            assert(!on_duty(p->clock,h,j));
            p->x=j?.78f:-.78f;p->z=neighbours[j].z;
            assert(clear_at(p,p->x,p->z,.32f) && near_person(p)==j);
            press(SDL_SCANCODE_E);press(SDL_SCANCODE_ESCAPE);assert(missing(q,h,j+1));
            press(SDL_SCANCODE_E);press(SDL_SCANCODE_E);assert(!missing(q,h,j+1));
        }
        p->x=0;p->z=venues[h].depth-2.4f;
        assert(at_reel(p) && clear_at(p,p->x,p->z,.32f));
        press(SDL_SCANCODE_E);assert(!missing(q,h,3));
        press(SDL_SCANCODE_ESCAPE);
    }
    set_clock(city,990);
    assert(q->progress.found==ALL_CARDS && !q->progress.placed);
    press(SDL_SCANCODE_I);assert(q->page==LOOM);
    assert(q->selected==-1 && q->column==INVENTORY && q->row==trail[2][3]);
    press(SDL_SCANCODE_H);assert(q->hint);
    select_card(q,0);
    assert(q->column==SOCKETS && !q->row);
    press(SDL_SCANCODE_K);assert(q->solo==a->order[0]+1 && q->selected==0);
    press(SDL_SCANCODE_J);assert(q->solo==1 && q->selected==0);
    press(SDL_SCANCODE_RETURN);assert(!q->progress.placed);
    press(SDL_SCANCODE_UP);press(SDL_SCANCODE_RETURN);assert(q->progress.placed==1);
    press(SDL_SCANCODE_DOWN);press(SDL_SCANCODE_RETURN);assert(!cable_count(&q->progress));
    press(SDL_SCANCODE_UP);press(SDL_SCANCODE_RETURN);assert(cable_count(&q->progress)==1);
    /* A wired and hinted jack, an unconnected hint and a blank jack
       each need an unmistakable frame at every quality setting. */
    for(int i=0;i<PRESETS;i++){
        city->quality=i;
        for(int hint=0;hint<2;hint++){
            for(int port=0;port<JACKS;port++){
                assert(q->column==PORTS && q->row==port && q->selected==0);
                paint(city);
                int y=FX_Y+FX_H*port;
                assert(city->rgb[px(city,y-2)][px(city,JACK_X+20)]==FOCUS_INK);
                assert(city->rgb[px(city,y+17)][px(city,JACK_X-19)]==FOCUS_INK);
                assert(city->rgb[px(city,45)][px(city,500)]==FOCUS_INK);
                press(SDL_SCANCODE_DOWN);
            }
            press(SDL_SCANCODE_H);
        }
        press(SDL_SCANCODE_LEFT);paint(city);
        assert(q->row==a->cards[0].lane && q->column==SOCKETS);
        assert(city->rgb[px(city,FIRST_ROW+q->row*ROW_H-1)][px(city,218)]==FOCUS_INK);
        press(SDL_SCANCODE_LEFT);paint(city);
        assert(q->row==0 && q->column==INVENTORY);
        assert(city->rgb[px(city,FIRST_ROW-1)][px(city,33)]==FOCUS_INK);
        press(SDL_SCANCODE_E);
    }
    assert(q->selected==0 && q->column==PORTS && q->hint);
    /* Selecting an occupied lane by mistake must not replace the card. */
    select_card(q,1);
    int placed_y=FIRST_ROW+ROW_H*a->cards[0].lane+6;
    score_click(city,174,placed_y,0);score_click(city,174,placed_y,1);
    assert(q->selected==1 && q->column==SOCKETS && q->row==a->cards[0].lane);
    assert(q->progress.placed==1 && cable_count(&q->progress)==1);
    press(SDL_SCANCODE_DOWN);assert(!q->until && q->selected==1);
    select_card(q,0);
    MarketAudio audio={0};
    publish_pose(city);assert(market_audio_begin(&audio,48000,0));
    double level=0;
    for(int i=0;i<4800;i++){
        MarketFrame f=market_audio_frame(&audio);level+=fabsf(f.left);
    }
    assert(level>10 && q->playing && SDL_AtomicGet(&score_head)>0);
    Wiring bad_patch=q->progress;bad_patch.leads[0]|=2;
    assert(!valid_patch(a,&bad_patch));bad_patch=q->progress;bad_patch.found=0;
    assert(!valid_patch(a,&bad_patch));
    for(int i=0;i<CARDS;i++){
        score_click(city,45,FIRST_ROW+ROW_H*i+8,0);
        score_click(city,174,FIRST_ROW+ROW_H*a->cards[i].lane+8,1);
        assert(q->progress.placed&(1u<<i));
        score_click(city,530,FX_Y+10,0);score_click(city,530,FX_Y+10,0);
        assert(cable_count(&q->progress)==2*i+1);
        score_click(city,530,FX_Y+2*FX_H+8,0);
        if(i<CARDS-1)assert(q->selected==-1 && q->column==INVENTORY && q->row==i+1);
    }
    assert(complete(q) && valid_patch(a,&q->progress) && q->page==LISTEN);
    press(SDL_SCANCODE_T);press(SDL_SCANCODE_J);
    assert(q->tour && q->seek==293 && q->playing);
    press(SDL_SCANCODE_I);assert(q->page==STREET && q->playing);
    press(SDL_SCANCODE_I);assert(q->page==LISTEN);
    press(SDL_SCANCODE_R);press(SDL_SCANCODE_ESCAPE);assert(complete(q));
    press(SDL_SCANCODE_R);press(SDL_SCANCODE_RETURN);
    assert(q->page==STREET && !q->progress.found && !cable_count(&q->progress));
    memset(city->keys,0,sizeof city->keys);
}
static void release(SDL_Scancode code)
{
    SDL_Event e={0};
    e.type=SDL_KEYUP;e.key.windowID=city->id;e.key.keysym.scancode=code;
    assert(market_event(&e));
}
static void creamery_test(void)
{
    Market *m=city;
    Creamery *c=&m->creamery;
    Walker *p=&m->player;
    /* This suite ships without the private reel or album. The building,
       street controls, safety of the threshold and balcony still work. */
    assert(!c->reel && !creamery_audio_ready());
    int avatar=m->avatar;
    press(SDL_SCANCODE_C);release(SDL_SCANCODE_C);
    assert(m->avatar==(avatar+1)%3);
    press(SDL_SCANCODE_L);assert(m->east.page==EAST_GUIDE);
    press(SDL_SCANCODE_C);release(SDL_SCANCODE_C);
    assert(!m->east.page && !p->room && !c->inside && clear_at(p,p->x,p->z,.32f));
    for(int i=0;i<600 && !c->inside;i++){
        walk(p,.01f,1,0,0,0);
        creamery_approach(m,.01f,1);
    }
    assert(c->inside && !c->upper && !c->show && fabsf(p->x-95)<1.13f);
    float x=p->x,z=p->z;
    paint(m);assert(!c->pixels && m->inv[m->h/2][m->w/2]>0);
    press(SDL_SCANCODE_RETURN);assert(!c->show);
    for(unsigned i=0;i<SDL_arraysize(creamery_plinths);i++){
        Block b=creamery_plinths[i];assert(!creamery_clear(b.x,b.z));
    }
    assert(!creamery_clear(3.5f,4) && !creamery_clear(0,11.97f));
    press(SDL_SCANCODE_W);
    for(int i=0;i<300;i++)creamery_walk(m,.01f);
    release(SDL_SCANCODE_W);
    float down=c->z;assert(down>5 && p->x==x && p->z==z);
    press(SDL_SCANCODE_U);assert(c->upper);
    press(SDL_SCANCODE_W);press(SDL_SCANCODE_A);
    for(int i=0;i<450;i++)creamery_walk(m,.01f);
    assert(c->z<=5.7f && c->x>=-3.25f && c->pitch>0);
    paint(m);assert(m->cy>7.36f);
    press(SDL_SCANCODE_P);assert(fabsf(c->x+.45f)<.001f && !c->washer);
    for(int i=1;i<=4;i++){press(SDL_SCANCODE_I);assert(c->mirror==i%4);paint(m);}
    press(SDL_SCANCODE_J);assert(c->washer==1);
    press(SDL_SCANCODE_J);assert(c->washer==2);
    press(SDL_SCANCODE_J);assert(c->washer==1);
    press(SDL_SCANCODE_K);assert(!c->washer);
    press(SDL_SCANCODE_H);assert(c->guide);
    press(SDL_SCANCODE_ESCAPE);assert(c->inside && !c->guide);
    press(SDL_SCANCODE_U);assert(!c->upper && c->z==down);
    press(SDL_SCANCODE_R);assert(c->inside && p->x==x && p->z==z);
    press(SDL_SCANCODE_M);assert(m->muted==7 && m->quiet_tiles);
    press(SDL_SCANCODE_M);assert(!m->muted && !m->quiet_tiles);
    press(SDL_SCANCODE_ESCAPE);assert(!c->inside && p->x==x && p->z==z);
    press(SDL_SCANCODE_E);assert(c->door && !c->inside);
    press(SDL_SCANCODE_E);assert(c->inside);
    press(SDL_SCANCODE_S);
    for(int i=0;i<80 && c->inside;i++)creamery_walk(m,.01f);
    assert(!c->inside && p->x==x && p->z==z);
    /* No drift across a wrap at standard, resampled or high device rates. */
    const unsigned rates[]={44100,48000,96000};
    for(unsigned j=0;j<SDL_arraysize(rates);j++){
        unsigned frame=MARCH_FRAMES-MARCH_RATE,fraction=0;
        for(unsigned t=0;t<rates[j];t++)creamery_step(&frame,&fraction,rates[j]);
        assert(!frame && !fraction);
    }
    Uint8 bad[32]="SESTRAM1";
    SDL_RWops *file=SDL_RWFromConstMem(bad,sizeof bad);
    assert(file && !creamery_index(c,file));SDL_RWclose(file);
    m->avatar=avatar;reset_market(p);threshold(m);c->open=c->prompt=0;
    publish_pose(m);
}
static void quay_test(void)
{
    Market *m=city;Walker *p=&m->player;Quay *q=&m->quay;
    assert(!q->inside && q->notch==2 && q->drone==1 && !q->edition && !q->tea);
    press(SDL_SCANCODE_L);press(SDL_SCANCODE_Q);release(SDL_SCANCODE_Q);
    assert(!m->east.page && !p->room && clear_at(p,p->x,p->z,.38f));
    for(int i=0;i<600 && !q->inside;i++){
        walk(p,.01f,1,0,0,0);quay_approach(m,.01f,1);
    }
    assert(q->inside && !m->creamery.inside);
    float x=p->x,z=p->z;
    assert(!quay_clear(-6,11) && !quay_clear(-3.5f,12) && !quay_clear(0,24));
    assert(!quay_clear(11,7) && !quay_clear(-11,7) && !quay_clear(11,39));
    for(int i=0;i<=360;i++)assert(quay_clear(15.9f,6+i*.1f));
    for(int i=1;i<=9;i++){
        press(SDL_SCANCODE_1+i-1);release(SDL_SCANCODE_1+i-1);
        assert(quay_place(q)==i && quay_clear(q->x,q->z));
        m->view.first=1;
        paint(m);assert(m->cx==q->x && m->cz==q->z && !m->mirror);
        m->view.first=0;m->view.reach=-1;paint(m);
        assert(hypotf(m->cx-q->x,m->cz-q->z)>1 && !m->mirror);
    }
    int ink=q->ink;
    press(SDL_SCANCODE_1);press(SDL_SCANCODE_E);assert(q->ink==(ink^(1<<quay_stripe())));
    press(SDL_SCANCODE_4);publish_pose(m);
    for(int i=0;i<QUAY_SOURCES;i++)assert(!quay_bus.l[i] && !quay_bus.r[i]);
    press(SDL_SCANCODE_E);publish_pose(m);
    assert(quay_bus.press==1 && quay_bus.ink==(unsigned)q->ink && quay_bus.l[3]>0);
    press(SDL_SCANCODE_E);assert(q->edition==2);
    int home=q->ink;
    press(SDL_SCANCODE_Z);assert(quay_ink(q)==Q_SEAT && q->ink==home);
    press(SDL_SCANCODE_X);assert(quay_ink(q)==Q_FOLD && q->ink==home);
    press(SDL_SCANCODE_1);press(SDL_SCANCODE_E);
    assert(quay_ink(q)!=Q_FOLD && q->ink==home);
    press(SDL_SCANCODE_Y);assert(!q->loan && quay_ink(q)==home);
    press(SDL_SCANCODE_6);publish_pose(m);assert(!quay_bus.l[2]);
    press(SDL_SCANCODE_E);publish_pose(m);assert(quay_bus.r[2]>0);
    press(SDL_SCANCODE_8);press(SDL_SCANCODE_E);assert(q->notch==3);
    int strikes[]={16,14,10,4,0};
    for(int j=0;j<5;j++){
        int count=0;
        for(unsigned k=0;k<QUAY_N;k+=QUAY_WAVE)count+=quay_crest(k,j)==0;
        assert(count==strikes[j]);
    }
    for(int j=0;j<2;j++){
        press(j?SDL_SCANCODE_9:SDL_SCANCODE_3);press(SDL_SCANCODE_E);assert(q->ride);
        for(int i=0;i<1001;i++)quay_walk(m,.01f);
        assert(!q->ride && (j?q->z<14:q->z>32) && quay_clear(q->x,q->z));
    }
    press(SDL_SCANCODE_7);publish_pose(m);
    MarketAudio a={0};double power=0;
    assert(market_audio_begin(&a,48000,0));
    for(int i=0;i<48000;i++){
        MarketFrame f=market_audio_frame(&a);
        assert(isfinite(f.left) && isfinite(f.right));power+=f.left*f.left+f.right*f.right;
    }
    assert(power>1 && a.quay.frame==QUAY_RATE);
    press(SDL_SCANCODE_M);publish_pose(m);assert(market_audio_begin(&a,48000,0));
    for(int i=0;i<1000;i++){
        MarketFrame f=market_audio_frame(&a);assert(!f.left && !f.right);
    }
    press(SDL_SCANCODE_M);press(SDL_SCANCODE_E);assert(q->drone==2);
    press(SDL_SCANCODE_E);assert(!q->drone);
    press(SDL_SCANCODE_T);assert(q->sky==1);
    press(SDL_SCANCODE_H);assert(q->help);
    press(SDL_SCANCODE_ESCAPE);assert(!q->help && q->inside);
    press(SDL_SCANCODE_ESCAPE);assert(!q->inside && p->x==x && p->z==z);
    press(SDL_SCANCODE_E);assert(q->inside);
    press(SDL_SCANCODE_S);for(int i=0;i<55 && q->inside;i++)quay_walk(m,.01f);
    assert(!q->inside);
    for(unsigned rate=8000;rate<=384000;rate*=2){
        unsigned f=QUAY_N-QUAY_RATE,u=0;
        for(unsigned k=0;k<rate;k++)quay_advance(&f,&u,rate);
        assert(!f && !u);
    }
    reset_market(p);threshold(m);publish_pose(m);
}
static void weather_test(void)
{
    Market *m=city;
    Walker *p=&m->player;
    Weather *w=&m->weather;
    EastSave east=m->east.save;
    Wiring original=m->score.progress;
    assert(p->pace==PACE_WALK && p->clock==990);
    for(int pace=0;pace<PACES;pace++){
        SDL_Scancode shift=pace%2?SDL_SCANCODE_LSHIFT:SDL_SCANCODE_RSHIFT;
        press(shift);assert(movement_modifier(m)==1);
        press((SDL_Scancode)(SDL_SCANCODE_1+pace));
        assert(!movement_modifier(m) && !m->muted && p->pace==pace);
        release(shift);assert(!movement_modifier(m));
        for(int dir=1;dir<=3;dir++){
            p->x=40;p->z=23;
            for(int i=0;i<25;i++)walk(p,.01f,dir&1,(dir>>1)&1,0,0);
            assert(fabsf(hypotf(p->x-40,p->z-23)-speeds[pace]*.25f)<.00016f);
        }
    }
    press(SDL_SCANCODE_RCTRL);assert(movement_modifier(m)==-1);
    release(SDL_SCANCODE_RCTRL);press(SDL_SCANCODE_2);assert(m->muted==2);press(SDL_SCANCODE_2);
    press(SDL_SCANCODE_P);assert(p->auto_walk && p->pace==PACE_RUN);
    press(SDL_SCANCODE_R);assert(p->pace==PACE_RUN && !p->auto_walk);
    follow_van(p,0);press(SDL_SCANCODE_LCTRL);assert(!movement_modifier(m));
    press(SDL_SCANCODE_LSHIFT);assert(movement_modifier(m)==1);
    release(SDL_SCANCODE_LSHIFT);release(SDL_SCANCODE_LCTRL);press(SDL_SCANCODE_R);

    /* Front changes, shift changes and night exceptions. Every advertised
       stop needs an unobstructed spawn with the correct interaction. */
    assert(on_duty(990,0,0) && !on_duty(0,0,0) && on_duty(1545,2,0));
    assert(appointment(360,0).x!=appointment(990,0).x);
    assert(appointment(1080,0).x!=appointment(2520,0).x);
    for(int t=0;t<FORECAST;t+=15){
        p->clock=t;
        assert(next_front(t,1)!=t && sky_at(next_front(t,1))==SKY_STORM);
        for(int h=0;h<VENUES;h++){
            assert(go_to_door(p,h) && near_door(p)==h && east_near(p)<0);
            press(SDL_SCANCODE_E);assert(p->room==h+1);
            press(SDL_SCANCODE_ESCAPE);assert(!p->room);
        }
        for(int id=0;id<EAST_STOPS;id++){
            float x,z;east_stop(p,id,&x,&z);
            if(id<6)assert(clear_at(p,x,z,.32f));
            if(!east_travel(m,id)){
                fprintf(stderr,"Blocked tram stop %d at minute %d\n",id,t);
                assert(0);
            }
            assert(east_near(p)==id && clear_at(p,p->x,p->z,.36f));
        }
    }
    p->clock=FORECAST-1;w->fraction=.99f;w->grace=0;
    weather_tick(m,.02f);assert(p->clock==0);
    press(SDL_SCANCODE_Y);assert(w->page);
    press(SDL_SCANCODE_LSHIFT);press(SDL_SCANCODE_1);release(SDL_SCANCODE_LSHIFT);
    assert(w->page && p->pace==PACE_RECORD && !m->muted);
    press(SDL_SCANCODE_RSHIFT);press(SDL_SCANCODE_4);release(SDL_SCANCODE_RSHIFT);
    assert(w->page && p->pace==PACE_RUN);
    press(SDL_SCANCODE_D);assert(p->clock==360);
    press(SDL_SCANCODE_F);assert(p->clock==720);
    press(SDL_SCANCODE_2);assert(!w->page && east_near(p)==0);
    MarketAudio rain={0};
    publish_pose(m);assert(market_audio_begin(&rain,48000,0));
    assert(rain.sky.rain_target>0 && rain.sky.target[0][0]>0);
    m->score.page=LOOM;publish_pose(m);assert(market_audio_begin(&rain,48000,0));
    assert(!rain.sky.active);m->score.page=STREET;
    press(SDL_SCANCODE_Y);
    press(SDL_SCANCODE_T);assert(sky_at(p->clock)==SKY_STORM);
    press(SDL_SCANCODE_P);assert(w->hold);paint(m);
    visit_door(p,WINTER_GARDEN);
    assert(p->room==WINTER_GARDEN+1);publish_pose(m);
    assert(market_audio_begin(&rain,48000,0) && rain.sky.rain_target<.06f && rain.sky.target[0][0]>0);
    visit_door(p,-1);
    int hour=p->clock;
    for(int i=0;i<3;i++){
        int id=circuit_voice[i].person;
        press(SDL_SCANCODE_RETURN);assert(!w->page && east_near(p)==id);
        for(int j=0;j<90;j++)weather_tick(m,.1f);
        assert(hour==p->clock && w->strike>0);
        press(SDL_SCANCODE_K);assert(w->heard==(2<<i)-1 && w->lead==i);
        press(SDL_SCANCODE_Y);
        if(!i){
            press(SDL_SCANCODE_F);press(SDL_SCANCODE_Y);press(SDL_SCANCODE_K);
            assert(!w->playing && w->heard==1);
            press(SDL_SCANCODE_Y);press(SDL_SCANCODE_RETURN);hour=p->clock;
        }
    }
    press(SDL_SCANCODE_RETURN);assert(east_near(p)==EAST_COURT);
    press(SDL_SCANCODE_K);assert(w->playing);paint(m);
    press(SDL_SCANCODE_Y);press(SDL_SCANCODE_RIGHT);assert(w->lead==0);
    press(SDL_SCANCODE_ESCAPE);assert(w->playing);
    MarketAudio audio={0};
    publish_pose(m);assert(market_audio_begin(&audio,48000,0));
    assert(audio.sky.active && audio.sky.target[0][0]>audio.sky.target[2][0]);
    assert(audio.sky.target[0][2]*audio.sky.target[2][2]<0 && audio.target[0][0]==0);
    float bearing=audio.sky.target[0][2];
    p->angle=3.14159265f;publish_pose(m);assert(market_audio_begin(&audio,48000,0));
    assert(bearing*audio.sky.target[0][2]<0);
    double power=0;
    for(int t=0;t<48000;t++){
        MarketFrame f=market_audio_frame(&audio);
        assert(fabsf(f.left)<.99f && fabsf(f.right)<.99f);
        power+=f.left*f.left+f.right*f.right;
    }
    assert(power>1 && audio.sky.tail>0);
    press(SDL_SCANCODE_M);publish_pose(m);assert(market_audio_begin(&audio,48000,0));
    for(int t=0;t<24000;t++)market_audio_frame(&audio);
    assert(market_audio_begin(&audio,48000,0) && !audio.sky.active);
    press(SDL_SCANCODE_M);press(SDL_SCANCODE_Y);press(SDL_SCANCODE_A);
    publish_pose(m);assert(market_audio_begin(&audio,48000,0) && !audio.sky.active);
    press(SDL_SCANCODE_A);press(SDL_SCANCODE_Y);
    m->array=1;publish_pose(m);
    assert(market_audio_begin(&audio,48000,0) && !audio.sky.active);
    assert(market_audio_begin(&audio,48000,1) && audio.sky.active);
    m->array=0;
    unsigned rates[]={8000,44100,96000,384000};
    for(unsigned i=0;i<SDL_arraysize(rates);i++){
        publish_pose(m);assert(market_audio_begin(&audio,rates[i],0));
        for(int t=0;t<8000;t++){
            MarketFrame f=market_audio_frame(&audio);
            assert(isfinite(f.left) && isfinite(f.right) && fabsf(f.left)<1 && fabsf(f.right)<1);
        }
    }
    assert(!memcmp(&east,&m->east.save,sizeof east) && !memcmp(&original,&m->score.progress,sizeof original));
    Uint8 saved[11];
    SDL_RWops *io=SDL_RWFromMem(saved,sizeof saved);
    assert(write_weather(io,w,p));SDL_RWclose(io);
    Weather restored={0};
    Walker other={0};
    io=SDL_RWFromConstMem(saved,sizeof saved);assert(read_weather(io,&restored,&other));SDL_RWclose(io);
    assert(other.pace==PACE_RUN && other.clock==p->clock && restored.hold && restored.heard==7 && !restored.playing);
    io=SDL_RWFromConstMem(saved,sizeof saved-1);assert(!read_weather(io,&restored,&other));SDL_RWclose(io);
    saved[6]=8;
    io=SDL_RWFromConstMem(saved,sizeof saved);assert(!read_weather(io,&restored,&other));SDL_RWclose(io);
    press(SDL_SCANCODE_K);assert(!w->playing);press(SDL_SCANCODE_K);assert(w->playing);
    set_clock(m,990);assert(!w->playing && w->heard==STORM_FULL);
    w->hold=0;w->grace=0;
    p->talk=1;w->fraction=.99f;weather_tick(m,.02f);assert(p->clock==990);p->talk=0;
    weather_tick(m,.02f);assert(p->clock==991);
    memset(m->keys,0,sizeof m->keys);*w=(Weather){0};reset_market(p);center_view(m);publish_pose(m);
}
static void east_test(void)
{
    Market *m=city;
    East *e=&m->east;
    Walker *p=&m->player;
    Wiring before=m->score.progress;
    MarketAudio a={0};
    m->muted=m->quiet_tiles=m->array=m->dry=0;
    reset_market(p);
    assert(!e->page && !e->save.loaded);
    /* From the old city, cross every tram line by van and on foot. */
    for(int z=1;z<=67;z+=22)for(int x=66;x<=132;x++){
        assert(clear_at(p,(float)x,(float)z,.32f));
        assert(fits(p,0,(Van){x,z,1.57079633f,0}));
    }
    follow_van(p,0);press(SDL_SCANCODE_L);press(SDL_SCANCODE_RETURN);
    assert(e->page==EAST_GUIDE && p->driver);
    press(SDL_SCANCODE_ESCAPE);press(SDL_SCANCODE_R);
    press(SDL_SCANCODE_TAB);press(SDL_SCANCODE_L);
    assert(!m->map && e->page==EAST_GUIDE);
    paint(m);
    for(int i=0;i<EAST_STOPS;i++){
        if(!e->page)press(SDL_SCANCODE_L);
        press(i?SDL_SCANCODE_1+i-1:SDL_SCANCODE_0);
        assert(!e->page && east_number(east_near(p))==i && clear_at(p,p->x,p->z,.32f));
    }
    /* A loose street cube works even before meeting a keeper. */
    press(SDL_SCANCODE_R);p->x=objects[0].x;p->z=objects[0].z;
    walk(p,.01f,0,0,0,0);press(SDL_SCANCODE_Q);assert(p->held==1);
    press(SDL_SCANCODE_L);press(SDL_SCANCODE_6);press(SDL_SCANCODE_E);
    assert(!e->save.loaded && p->held==1 && e->flash>0);
    press(SDL_SCANCODE_L);press(SDL_SCANCODE_RETURN);press(SDL_SCANCODE_Q);
    assert(e->save.loaded==1 && !p->held && p->placed==1);
    press(SDL_SCANCODE_R);assert(e->save.loaded==1 && p->spot[0].x>71);
    press(SDL_SCANCODE_L);press(SDL_SCANCODE_R);press(SDL_SCANCODE_ESCAPE);
    assert(e->page==EAST_GUIDE && e->save.loaded==1);
    press(SDL_SCANCODE_R);press(SDL_SCANCODE_RETURN);
    assert(!e->save.loaded && p->spot[0].x==objects[0].x);
    const char *paths[]={"uuuddruu","luuudrrlddrruuu","luulurluurrdddldrdrruuurul"};
    float decay[EAST_LINES];
    for(int h=0;h<EAST_LINES;h++){
        if(!e->page)press(SDL_SCANCODE_L);
        press(SDL_SCANCODE_RETURN);assert(east_near(p)==halls[h].guide);
        press(SDL_SCANCODE_E);assert(e->page==EAST_VISITOR);paint(m);
        press(SDL_SCANCODE_E);assert(e->page==EAST_GUIDE);
        for(int k=0;k<2;k++){
            int i=halls[h].pair[k];
            press(SDL_SCANCODE_RETURN);assert(east_near(p)==halls[h].keeper);
            press(SDL_SCANCODE_E);assert(e->page==EAST_VISITOR && e->choice==k);
            publish_pose(m);assert(market_audio_begin(&a,48000,1));
            for(int j=0;j<6;j++)assert((a.tiles[j].target[0]>.1f)==(i==j));
            press(SDL_SCANCODE_RIGHT);assert(e->choice!=k);
            press(SDL_SCANCODE_LEFT);press(SDL_SCANCODE_E);assert(p->held==1+i);
            press(SDL_SCANCODE_L);press(SDL_SCANCODE_RETURN);assert(east_near(p)==6+h);
            assert(p->spot[i].x==p->x && p->spot[i].z==p->z);
            press(SDL_SCANCODE_E);assert(!p->held && (e->save.loaded&(1<<i)));
            press(SDL_SCANCODE_Q);assert(!p->held);
            if(!k)press(SDL_SCANCODE_L);
        }
        press(SDL_SCANCODE_E);assert(e->page==EAST_FLOOR);
        EastDeck *d=&e->deck[h];
        EastMove start=d->pos;
        press(SDL_SCANCODE_DOWN);assert(!d->steps);
        press(SDL_SCANCODE_H);assert(d->hint>=0);paint(m);
        press(SDL_SCANCODE_UP);assert(d->steps==1);
        press(SDL_SCANCODE_U);assert(!memcmp(&start,&d->pos,sizeof start));
        press(SDL_SCANCODE_UP);press(SDL_SCANCODE_R);assert(!d->steps && d->hint==-1);
        publish_pose(m);assert(market_audio_begin(&a,48000,1));
        assert(a.room.target.inside>0);
        decay[h]=a.room.target.decay;
        for(int j=0;j<6;j++)assert((a.tiles[j].target[0]>0)==!!(hall_mask(h)&(1<<j)));
        for(const char *s=paths[h];*s;s++){
            int step=d->steps;
            press(*s=='l'?SDL_SCANCODE_LEFT:*s=='r'?SDL_SCANCODE_RIGHT:
                  *s=='u'?SDL_SCANCODE_UP:SDL_SCANCODE_DOWN);
            assert(d->steps==step+1);
        }
        assert(d->complete && (e->save.live&(1<<h)) && east_valid(e->save));
        paint(m);press(SDL_SCANCODE_RETURN);assert(e->page==EAST_GUIDE);
    }
    assert(decay[0]!=decay[1] && decay[1]!=decay[2] && decay[0]!=decay[2]);
    press(SDL_SCANCODE_RETURN);assert(in_court(p));press(SDL_SCANCODE_E);
    assert(e->show && e->save.played && e->save.loaded==63 && e->save.met==63);
    publish_pose(m);assert(market_audio_begin(&a,48000,1));
    for(int j=0;j<6;j++)assert(a.tiles[j].target[0]>.3f);
    for(int j=0;j<3;j++)assert(a.target[j][0]==0);
    int old=SDL_AtomicGet(&tile_pose[0]);m->time+=2;publish_pose(m);
    assert(old!=SDL_AtomicGet(&tile_pose[0]));
    press(SDL_SCANCODE_M);publish_pose(m);
    for(int j=0;j<6;j++)assert(!SDL_AtomicGet(&tile_pose[j]));
    press(SDL_SCANCODE_M);press(SDL_SCANCODE_E);assert(!e->show);
    unsigned char bytes[32]={0};
    SDL_RWops *io=SDL_RWFromMem(bytes,sizeof bytes);
    assert(east_write(io,e->save) && !SDL_RWseek(io,0,RW_SEEK_SET));
    EastSave restored={0};
    assert(east_read(io,&restored) && !memcmp(&restored,&e->save,sizeof restored));
    SDL_RWclose(io);
    io=SDL_RWFromMem(bytes,6);assert(!east_read(io,&restored));SDL_RWclose(io);
    assert(!east_valid((EastSave){.live=1}) && !east_valid((EastSave){.played=1}) &&
           !east_valid((EastSave){.reverse=2}) && !east_valid((EastSave){.loaded=64}));
    assert(!memcmp(&before,&m->score.progress,sizeof before));
    press(SDL_SCANCODE_L);press(SDL_SCANCODE_R);press(SDL_SCANCODE_RETURN);
    assert(!memcmp(&before,&m->score.progress,sizeof before));
    memset(e,0,sizeof *e);memset(m->keys,0,sizeof m->keys);reset_market(p);center_view(m);
}
/* The renderer must be inaudible, including during a crossing. Compare
   the whole next audio block to a clone with no camera command. */
static void compare_perspective(Market *m)
{
    MarketAudio control={0},switched;
    int first=m->view.first || m->view.seat;
    unsigned place=location_id(m),request=atomic_load(&march_request);
    float yaw=listener_yaw(m);
    int dry=m->dry;
    publish_pose(m);assert(market_audio_begin(&control,48000,0));
    for(int i=0;i<4096;i++)market_audio_frame(&control);
    switched=control;
    publish_pose(m);assert(market_audio_begin(&control,48000,0));
    press(SDL_SCANCODE_F5);release(SDL_SCANCODE_F5);
    paint(m);publish_pose(m);
    assert(first!=(m->view.first || m->view.seat));
    assert(location_id(m)==place && yaw==listener_yaw(m) && dry==m->dry);
    assert(atomic_load(&march_request)==request);
    assert(market_audio_begin(&switched,48000,0));
    for(int i=0;i<8192;i++){
        MarketFrame a=market_audio_frame(&control),b=market_audio_frame(&switched);
        assert(a.left==b.left && a.right==b.right);
        for(int j=0;j<3;j++)assert(a.field[j]==b.field[j]);
    }
}
static void perspective_test(void)
{
    Market *m=city;Walker *p=&m->player;Quay *q=&m->quay;
    assert(!m->standalone && !m->view.first);
    SDL_Event key={0};key.type=SDL_KEYDOWN;key.key.windowID=m->id;
    key.key.keysym.scancode=SDL_SCANCODE_F5;
    assert(!market_event(&key) && !m->view.first);
    key.key.keysym.scancode=SDL_SCANCODE_V;key.key.keysym.mod=KMOD_SHIFT;
    assert(market_event(&key) && m->view.first && !m->dry);
    assert(market_event(&key) && !m->view.first && !m->dry);
    m->standalone=1;
    m->orbit.yaw=.314f;
    press(SDL_SCANCODE_W);
    compare_perspective(m);assert(m->keys[SDL_SCANCODE_W] && m->view.first);
    release(SDL_SCANCODE_W);
    assert(m->cx==p->x && m->cz==p->z);
    compare_perspective(m);
    MarketAudio sound={0};assert(market_audio_begin(&sound,48000,0));
    quay_enter(m);publish_pose(m);assert(market_audio_begin(&sound,48000,0));
    assert(sound.settling && sound.crossing<sound.filter);
    market_audio_frame(&sound);assert(sound.motion==sound.crossing);
    /* Door gains are continuous on both sides of the collision line. */
    quay_jump(m,Q_PRESS);
    q->x=-5.3999f;quay_publish(m);QuayMix left=quay_bus;
    q->x=-5.4001f;quay_publish(m);
    for(int i=0;i<QUAY_SOURCES;i++){
        assert(fabsf(left.l[i]-quay_bus.l[i])<.001f);
        assert(fabsf(left.r[i]-quay_bus.r[i])<.001f);
        assert(fabsf(left.cut[i]-quay_bus.cut[i])<3);
    }
    quay_jump(m,Q_DOCK);quay_act(m);assert(q->ride);
    quay_walk(m,2);float z=q->z;
    compare_perspective(m);
    assert(q->ride && q->z==z && m->view.first);
    int ink=q->ink,avatar=m->avatar,tiles=p->tiles;
    press(SDL_SCANCODE_H);press(SDL_SCANCODE_C);release(SDL_SCANCODE_C);
    assert(!q->inside && !q->help && !q->ride && m->creamery.prompt>0);
    assert(q->ink==ink && p->tiles==tiles && m->avatar==avatar && m->view.first);
    press(SDL_SCANCODE_W);
    for(int i=0;i<600 && !m->creamery.inside;i++){
        walk(p,.01f,1,0,0,0);creamery_approach(m,.01f,1);
    }
    assert(m->creamery.inside && m->view.first && m->keys[SDL_SCANCODE_W]);
    release(SDL_SCANCODE_W);compare_perspective(m);
    press(SDL_SCANCODE_U);press(SDL_SCANCODE_P);assert(m->view.seat);
    compare_perspective(m);assert(!m->view.seat && !m->view.first);
    creamery_leave(m);
    reset_market(p);threshold(m);
    key.key.keysym.scancode=SDL_SCANCODE_C;
    assert(market_event(&key) && m->avatar==avatar && m->creamery.prompt>0);
    press(SDL_SCANCODE_TAB);press(SDL_SCANCODE_C);assert(!m->map && m->creamery.prompt>0);
    SDL_Event click={0};click.type=SDL_MOUSEBUTTONDOWN;
    click.button.windowID=m->id;click.button.button=SDL_BUTTON_LEFT;
    press(SDL_SCANCODE_TAB);click.button.x=264;click.button.y=205;
    assert(market_event(&click) && m->quay.street>0 && !m->map);
    press(SDL_SCANCODE_TAB);click.button.x=216;click.button.y=128;
    assert(market_event(&click) && m->creamery.prompt>0 && !m->map);
    m->standalone=0;m->creamery.prompt=0;q->boat=16;
    reset_market(p);threshold(m);publish_pose(m);
}
/* Opt-in check for the artist's local pack. The normal regression run
   always exercises the public, no-media build even on a studio machine. */
static void content_test(void)
{
    Market *m=city;
    assert(!m->standalone && m->score.album && m->score.page==SLEEVE);
    assert(m->quay.horizon.bytes && quay_pcm && m->creamery.reel && creamery_audio_ready());
    paint(m);
    press(SDL_SCANCODE_Q);
    assert(!m->score.page && m->quay.street>0);
    for(int i=0;i<600 && !m->quay.inside;i++){
        walk(&m->player,.01f,1,0,0,0);quay_approach(m,.01f,1);
    }
    assert(m->quay.inside);
    press(SDL_SCANCODE_3);press(SDL_SCANCODE_E);
    assert(m->quay.ride);
    MarketAudio sound={0};
    for(int stage=0;stage<2;stage++){
        publish_pose(m);
        double energy=0;
        for(int block=0;block<375;block++){
            assert(market_audio_begin(&sound,48000,0));
            for(int i=0;i<MARKET_CHUNK;i++){
                MarketFrame f=market_audio_frame(&sound);
                assert(fabsf(f.left)<1 && fabsf(f.right)<1);
                if(block>200)energy+=f.left*f.left+f.right*f.right;
            }
        }
        assert(energy>.001);
        if(!stage){
            assert(sound.quay.frame==QUAY_RATE);
            press(SDL_SCANCODE_C);
            for(int i=0;i<600 && !m->creamery.inside;i++){
                walk(&m->player,.01f,1,0,0,0);creamery_approach(m,.01f,1);
            }
            assert(!m->quay.inside && m->creamery.inside);
            press(SDL_SCANCODE_R);paint(m);
            assert(m->creamery.pixels && m->creamery.frame==0);
            press(SDL_SCANCODE_RETURN);assert(m->creamery.show);
        }
    }
    paint(m);
    assert(m->creamery.pixels && m->creamery.frame==MARCH_FPS);
    market_close();
    assert(!city && !quay_pcm && !creamery_audio_ready());
    assert(market_open() && city->score.page==SLEEVE);
    press(SDL_SCANCODE_C);
    assert(!city->score.page && city->creamery.prompt>0);
    market_close();
    puts("Movement I, Night Ferry and Creamery playback passed.");
}
int main(int argc,char **argv)
{
    test_with_content=argc==2 && !strcmp(argv[1],"--check-content");
    SDL_SetMainReady();
    SDL_setenv("SDL_VIDEODRIVER","dummy",1);SDL_setenv("SDL_RENDER_DRIVER","software",1);
    assert(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER)==0);
    assert(!market_active() && market_service(250)==250);
    assert(market_open());
    if(test_with_content){content_test();SDL_Quit();return 0;}
    assert(!city->score.album && !city->quay.horizon.bytes && !quay_pcm);
    Market *first=city;
    assert(market_open() && city==first);
    creamery_test();quay_test();perspective_test();weather_test();east_test();stride_test();orbit_test();district_collision_test();district_test();relay_audio_test();
    visits_test();room_audio_test();
    acoustics_test();vehicle_test();discovery_test();source_test();exchange_test();take_test();display_test();market_service(100);
    assert(city->rgb[px(city,16)][px(city,15)]==MINT && city->inv[200][320]>0);
    press(SDL_SCANCODE_W);
    city->last=SDL_GetTicks()-50;
    assert(market_service(100)<=33 && city->player.z>0);
    SDL_Event lost;SDL_zero(lost);lost.type=SDL_WINDOWEVENT;
    lost.window.windowID=city->id;lost.window.event=SDL_WINDOWEVENT_FOCUS_LOST;
    assert(market_event(&lost) && !city->keys[SDL_SCANCODE_W]);
    press(SDL_SCANCODE_P);
    for(int i=0;i<7500 && city->player.auto_walk;i++){
        walk(&city->player,.01f,0,0,0,0);
        assert(clear_at(&city->player,city->player.x,city->player.z,.32f));
        if(i%60==0)paint(city);
    }
    assert(city->player.found==7 && city->player.tiles==63 && !city->player.auto_walk);
    press(SDL_SCANCODE_P);walk(&city->player,.01f,1,0,0,0);
    assert(!city->player.auto_walk);
    reset_market(&city->player);city->player.x=3.6f;city->player.z=4.6f;
    for(int i=0;i<300;i++)walk(&city->player,.012f,1,0,0,1);
    assert(city->player.z>5 && city->player.z<5.8f);
    for(int i=0;i<50;i++){city->player.angle=.13f*i;paint(city);}
    press(SDL_SCANCODE_R);assert(!city->player.found && city->player.z==0);
    press(SDL_SCANCODE_H);assert(city->help);paint(city);
    press(SDL_SCANCODE_ESCAPE);assert(!city->help);
    press(SDL_SCANCODE_ESCAPE);assert(!market_active());
    assert(market_open());sound_test();assert(market_open());chapter_test();market_close();
    SDL_Quit();puts("Sestra / Low Market OK");return 0;
}
