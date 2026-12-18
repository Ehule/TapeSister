#ifdef NDEBUG
#undef NDEBUG
#endif
#define SDL_MAIN_HANDLED
#define main tapesister_application_main
#include "../src/main_sdl.c"
#undef main
#include <assert.h>

static AudioState sound;
static TsUiState view;
static TsInstrument bank;
static SDL_Window *host;
static SDL_AudioDeviceID device;

static void mechanics(void)
{
    TsCwBoard b;TsCwAction act;ts_cw_init(&b);
    float before[2],after[2];
    ts_cw_balance(&b.board,before);
    assert(ts_cw_move(&b,1,0,CW_PRESS,&act) && act.rub>0 && !act.dx);
    assert(ts_cw_move(&b,1,0,CW_STEP,&act) && b.board.piece[0].x==5 && act.hit>0);
    assert(ts_cw_move(&b,1,0,CW_PUSH,&act) && b.board.piece[1].x==7);
    assert(ts_cw_move(&b,-1,0,CW_PULL,&act) && b.board.piece[1].x==6);
    assert(ts_cw_undo(&b) && ts_cw_undo(&b) && !ts_cw_undo(&b));
    assert(ts_cw_move(&b,-1,0,CW_STEP,&act));
    ts_cw_balance(&b.board,after);
    assert(before[0]!=after[0] && before[1]!=after[1]); /* Robot alone. */
    for(int k=0;k<250;k++)ts_cw_tick(&b,.033f);
    assert(fabsf(b.tilt[0]-after[0])<.001f);
    assert(ts_cw_drop(&b,&act) && !ts_cw_drop(&b,&act));
    assert(ts_cw_undo(&b) && b.board.count==6);
    for(int seed=0;seed<40;seed++){
        ts_cw_init(&b);b.seed=seed;
        for(int k=0;k<2400;k++){
            assert(ts_cw_pilot(&b,&act));
            assert(b.board.count<=CW_PIECES && b.steps>=0 && b.steps<=64);
            assert(b.walking<80);
            for(int j=0;j<b.board.count;j++){
                TsCwPiece p=b.board.piece[j];assert(ts_cw_at(&b.board,p.x,p.y)==j);
            }
        }
        assert(b.board.count==CW_PIECES);
    }
    TsCwSynth s={0};ts_cw_start(&s);
    for(int k=0;k<60;k++){
        b.floor=k%5;b.root=k%12;b.scale=k%CW_SCALES;
        unsigned rate=k%3==0?44100:k%3==1?48000:96000;
        ts_cw_prepare(&b,rate,&s.program);
        double root=atan2(s.program.tone[CW_PLATE].sine[0],s.program.tone[CW_PLATE].cosine[0])*rate/(2*M_PI);
        assert(fabs(root-32.7031956626*exp2(b.root/12.))<.0001);
        for(int j=0;j<CW_PIECES;j++)ts_cw_strike(&s,(TsCwAction){j,0,0,1,1});
        double sum=0;
        for(int i=0;i<4096;i++){
            TsStereoFrame f=ts_cw_mix(&s);sum+=fabs(f.l)+fabs(f.r);
            assert(fabsf(f.l)<.7f && fabsf(f.r)<.7f);
        }
        assert(sum>1);
    }
    s.playing=0;
    for(int i=0;i<2000;i++)ts_cw_mix(&s);
    assert(!s.gain && !ts_cw_mix(&s).l);
}

static void press(int k,int mod)
{
    SDL_Event e;SDL_zero(e);
    e.type=SDL_KEYDOWN;e.key.windowID=cw.id;e.key.keysym.sym=k;e.key.keysym.mod=mod;
    assert(cw_event(&e,host,device,&sound,&view,&bank));
    e.type=SDL_KEYUP;
    if(cw.window)assert(cw_event(&e,host,device,&sound,&view,&bank));
}
static double render(int blocks)
{
    float buf[512];double energy=0;
    for(int i=0;i<blocks;i++){
        audio_callback(&sound,(Uint8 *)buf,sizeof buf);
        for(int n=0;n<512;n++){assert(isfinite(buf[n]));energy+=fabs(buf[n]);}
    }
    return energy;
}
static void launch(void)
{
    /* Clear the entire event union, including modifier and repeat fields. */
    SDL_Event e;SDL_zero(e);
    e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_F11;e.key.windowID=SDL_GetWindowID(host);
    if(!performance_transport.visible)
        assert(workspace_function_key_event(&e,host,device,&sound,&view,NULL,&bank,NULL,48000));
    assert(performance_transport.visible && performance_transport.id);
    SDL_zero(e);e.type=SDL_MOUSEBUTTONDOWN;e.button.windowID=performance_transport.id;
    e.button.x=610;e.button.y=26;e.button.button=SDL_BUTTON_LEFT;
    assert(performance_event(&e,host,device,&sound,&view,NULL,&bank,NULL,48000));
    assert(cw.window && cw.atlas && cw.stage && !sound.counterweight);
    assert(!cw_event(&e,host,device,&sound,&view,&bank));
}

static void callback_test(void)
{
    launch();assert(render(5)==0);
    /* Keep the whole frame intact on small displays and restore hit testing. */
    SDL_SetWindowSize(cw.window,960,540);
    assert(SDL_RenderSetLogicalSize(cw.r,CW_W,CW_H)==0);
    cw_draw(SDL_GetTicks());
    assert(!SDL_GetRenderTarget(cw.r));
    float x,y;
    SDL_RenderWindowToLogical(cw.r,420,21,&x,&y);
    assert(cw_hit((int)x,(int)y)==CW_AUTO);
    if(SDL_RenderTargetSupported(cw.r))assert(cw.frame && !cw.frame_failed);
    press(SDLK_p,0);assert(cw.pilot && sound.counterweight);
    assert(render(40)>1);
    press(SDLK_d,KMOD_SHIFT);assert(!cw.pilot && cw.game.board.piece[1].x==7);
    press(SDLK_z,0);assert(cw.game.board.piece[1].x==6);
    press(SDLK_f,0);assert(cw.game.floor==CW_GLASS);
    press(SDLK_RETURN,0);assert(cw.fall && cw.game.board.count==7);
    cw_update(device,&sound,SDL_GetTicks()+400);assert(!cw.fall);
    cw_record(device,&sound);assert(cw.writer && sound.cw_recorder);
    assert(render(30)>1);
    cw_mosaic(device,&sound,&view);
    assert(!cw.writer && !sound.cw_recorder);
    TsMosaic *m=view.mosaic;
    TsMosaicEvent *card=ts_mosaic_find(m,view.mosaic_selected);
    assert(card && !card->looping && card->source->sample.frames==30*256);
    assert(!remove(cw.capture.path));
    bank.current=card->source->sample;
    cw_tile(device,&bank);
    assert(cw.sound.texture[cw.game.board.selected].data);
    bank.current=(TsSample){0};
    cw.game.board.selected=1;
    m->playing=1;
    assert(render(3)>0);
    double time=m->time;uint64_t revision=m->revision;
    TsMosaicVoice *v=&m->voices[card-m->events];
    float base=v->target_left;
    cw_link(device,&view);
    assert(render(3)>0 && v->target_left<base);
    cw_link(device,&view);
    assert(render(3)>0 && v->target_left==base && m->time>time && m->revision==revision);
    press(SDLK_p,0);press(SDLK_BACKSPACE,KMOD_SHIFT);
    assert(sound.engine_stopped && !cw.pilot && !cw.sound.playing);
    render(4);assert(render(2)==0);sound.engine_stopped=0;
    press(SDLK_ESCAPE,0);cw_update(device,&sound,SDL_GetTicks()+300);
    assert(!cw.window && !sound.counterweight && !sound.cw_recorder);
    launch();press(SDLK_SPACE,0);assert(render(10)>0);
    cw_close(device,&sound,1);assert(!sound.counterweight);
}

int main(void)
{
    mechanics();
    SDL_SetMainReady();
    SDL_setenv("SDL_AUDIODRIVER","dummy",1);SDL_setenv("SDL_VIDEODRIVER","dummy",1);
    SDL_setenv("SDL_RENDER_DRIVER","software",1);
    SDL_setenv("TAPESISTER_CAPTURES","cw-test-takes",1);
    assert(!SDL_Init(SDL_INIT_AUDIO|SDL_INIT_VIDEO|SDL_INIT_TIMER));
    host=SDL_CreateWindow("Test",0,0,640,400,0);assert(host);
    ts_ui_init(&view);ts_live_ui=&view;ts_live_config=&view.config;
    ts_note_bank_init(&sound.notes);ts_performance_init(&sound.performance);
    ts_capture_init(&sound.capture);ts_keyboard_sequence_init(&sound.keyboard_sequence);
    ts_tracker_playback_init(&sound.tracker);ts_sister_runtime_init(&sound.sister);
    ts_audio_mixer_init(&sound.mixer);tapeLinkReaderInit(&sound.live_link);
    ts_instrument_init(&bank);sound.output_rate=48000;sound.output_device_channels=2;
    sound.output_range=(TsAudioChannelRange){1,0};sound.fm_output_gain=sound.fm_output_target=1;
    ts_speakers_default(&sound.speakers);char error[256];
    assert(ts_sister_runtime_reconfigure(&sound.sister,48000,2,error,sizeof error));
    view.mosaic=sound.mosaic=ts_mosaic_create();assert(view.mosaic);
    SDL_AudioSpec wanted={0},obtained;
    wanted.freq=48000;wanted.samples=256;wanted.channels=2;wanted.format=AUDIO_F32SYS;
    wanted.callback=audio_callback;wanted.userdata=&sound;
    device=ts_audio_open_device(NULL,0,&wanted,&obtained,0);assert(device);
    callback_test();
    ts_audio_close_device(device);performance_close();SDL_DestroyWindow(host);
    ts_mosaic_free(sound.mosaic);project_audio_free(&sound);ts_instrument_free(&bank);
    SDL_Quit();puts("Counterweight OK");return 0;
}
