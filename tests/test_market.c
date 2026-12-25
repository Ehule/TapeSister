#ifdef NDEBUG
#undef NDEBUG
#endif
#define SDL_MAIN_HANDLED
#include "../src/low_market.c"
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
int main(int argc,char **argv)
{
    (void)argc;(void)argv;
    SDL_SetMainReady();
    SDL_setenv("SDL_VIDEODRIVER","dummy",1);SDL_setenv("SDL_RENDER_DRIVER","software",1);
    assert(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER)==0);
    assert(!market_active() && market_service(250)==250);
    assert(market_open());
    Market *first=city;
    assert(market_open() && city==first);
    market_service(100);
    assert(city->rgb[16][15]==MINT && city->inv[200][320]>0);
    press(SDL_SCANCODE_W);
    city->last=SDL_GetTicks()-50;
    assert(market_service(100)<=33 && city->player.z>0);
    SDL_Event lost;SDL_zero(lost);lost.type=SDL_WINDOWEVENT;
    lost.window.windowID=city->id;lost.window.event=SDL_WINDOWEVENT_FOCUS_LOST;
    assert(market_event(&lost) && !city->keys[SDL_SCANCODE_W]);
    press(SDL_SCANCODE_P);
    for(int i=0;i<4500 && city->player.auto_walk;i++){
        walk(&city->player,.01f,0,0,0,0);
        assert(clear_at(city->player.x,city->player.z,.32f));
        if(i%60==0)paint(city);
    }
    assert(city->player.found==7 && !city->player.auto_walk);
    press(SDL_SCANCODE_P);walk(&city->player,.01f,1,0,0,0);
    assert(!city->player.auto_walk);
    city->player=(Walker){.x=3.6f};
    for(int i=0;i<300;i++)walk(&city->player,.012f,1,0,0,1);
    assert(city->player.z>5 && city->player.z<5.6f);
    for(int i=0;i<50;i++){city->player.angle=.13f*i;paint(city);}
    press(SDL_SCANCODE_R);assert(!city->player.found && city->player.z==0);
    press(SDL_SCANCODE_H);assert(city->help);paint(city);
    press(SDL_SCANCODE_ESCAPE);assert(!city->help);
    press(SDL_SCANCODE_ESCAPE);assert(!market_active());
    assert(market_open());sound_test();market_close();
    SDL_Quit();puts("Low Market OK");return 0;
}
