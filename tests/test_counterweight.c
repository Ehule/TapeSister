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
    assert(ts_cw_move(&b,1,0,CW_STEP,&act) && b.board.piece[0].x==3 && act.hit>0);
    assert(ts_cw_move(&b,1,0,CW_PUSH,&act) && b.board.piece[1].x==5);
    assert(ts_cw_move(&b,-1,0,CW_PULL,&act) && b.board.piece[1].x==4);
    assert(ts_cw_undo(&b) && ts_cw_undo(&b) && !ts_cw_undo(&b));
    assert(ts_cw_move(&b,-1,0,CW_STEP,&act));
    ts_cw_balance(&b.board,after);
    assert(before[0]!=after[0] && before[1]!=after[1]); /* Robot alone. */
    for(int k=0;k<250;k++)ts_cw_tick(&b,.033f);
    assert(fabsf(b.tilt[0]-after[0])<.001f);
    assert(ts_cw_drop(&b,&act) && !ts_cw_drop(&b,&act));
    assert(ts_cw_undo(&b) && b.board.count==7);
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
        b.floor=k%CW_ROBOT;b.root=k%12;b.scale=k%CW_SCALES;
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

static void match_test(void)
{
    TsCwBoard b;TsCwAction act;ts_cw_init(&b);
    assert(!b.match && ts_cw_goal(&b)==2);
    unsigned wait=b.clock_ms;
    assert(!ts_cw_clock(&b,90000,&act) && b.clock_ms==wait);
    ts_cw_match(&b);
    assert(ts_cw_drop(&b,&act) && ts_cw_undo(&b));
    assert(ts_cw_move(&b,1,0,CW_PUSH,&act) && act.cleared==6);
    assert(b.board.points==200 && b.board.groups==1 && b.board.selected==3);
    assert(ts_cw_at(&b.board,5,5)==-1 && ts_cw_at(&b.board,6,5)==-1);
    float t[2],u[2];ts_cw_balance(&b.board,t);
    b.board.piece[1].kg=200;ts_cw_balance(&b.board,u);
    assert(t[0]==u[0] && t[1]==u[1]);
    assert(ts_cw_undo(&b) && !b.board.cleared && !b.board.points && !b.board.groups);
    b.board.piece[2].y=4; /* Only diagonal contact after this push. */
    assert(ts_cw_move(&b,1,0,CW_PUSH,&act) && !act.cleared);
    b.push_only=1;
    for(int stage=1;stage<=120;stage++){
        ts_cw_stage(&b,stage,500);
        int size=stage<5?stage+1:6;
        unsigned sets=ts_cw_sets(&b);
        int gate=b.board.gate,fuse=b.board.fuse;
        if(stage==2 || stage==4)assert(gate);
        if(stage==3 || stage==4)assert(fuse);
        assert(ts_cw_goal(&b)==size && !b.history && b.board.remaining>0);
        int done=0,opened=0,broken=0;
        for(int n=0;n<300 && !done;n++){
            if(stage%2)ts_cw_clock(&b,8000,&act);
            assert(ts_cw_pilot(&b,&act));
            assert(!act.over && !(b.board.cleared&(1u<<b.board.selected)));
            if(act.unlocked){assert(act.unlocked==gate && !b.board.gate);opened++;}
            if(act.blast){assert(act.blast==fuse && !b.board.fuse);broken++;}
            done=act.escape;
            for(int i=0;i<b.board.count;i++){
                TsCwPiece p=b.board.piece[i];
                if(!(b.board.cleared&(1u<<i)))assert(ts_cw_at(&b.board,p.x,p.y)==i);
            }
        }
        assert(done && ts_cw_open(&b) && opened==!!gate && broken==!!fuse);
        assert(b.board.groups==sets && b.board.points==500u+50u*sets*(sets+1)*size+150u*opened+250u*broken);
        assert(!ts_cw_clock(&b,60000,&act));
    }
}

static void challenge_test(void)
{
    TsCwBoard b;TsCwAction act;ts_cw_init(&b);ts_cw_match(&b);
    TsCwPiece incoming;
    assert(ts_cw_incoming(&b,&incoming));
    assert(!ts_cw_clock(&b,b.clock_ms-1,&act) && b.clock_ms==1);
    assert(ts_cw_clock(&b,1,&act) && act.hit==1 && b.board.count==8);
    assert(ts_cw_at(&b.board,incoming.x,incoming.y)==act.body);
    b.clock_mode=CW_UNTIMED;
    assert(!ts_cw_clock(&b,90000,&act));
    b.board.posts=UINT64_C(1)<<(5*8+5);
    assert(ts_cw_move(&b,1,0,CW_PUSH,&act) && !act.dx && !act.over);
    b.board.posts=UINT64_C(1)<<(5*8+2);
    assert(!ts_cw_move(&b,-1,0,CW_STEP,&act));
    b.board.posts=0;b.push_only=1;
    assert(!ts_cw_move(&b,-1,0,CW_PULL,&act));
    b.push_only=0;
    assert(ts_cw_move(&b,-1,0,CW_PULL,&act) && ts_cw_undo(&b));
    b.board.piece[0].x=6;b.board.piece[1].x=7;b.board.piece[2].x=2;
    b.board.points=300;b.board.combo=2;
    assert(ts_cw_move(&b,1,0,CW_PUSH,&act) && act.over);
    assert(b.board.points==200 && !b.board.combo && (b.board.cleared&2));
    TsCwSynth s={0};ts_cw_start(&s);ts_cw_prepare(&b,48000,&s.program);
    ts_cw_strike(&s,act);assert(s.sweep==1);
    for(int i=0;i<49000;i++)assert(isfinite(ts_cw_mix(&s).l));
    assert(s.sweep<=0 && ts_cw_undo(&b) && b.board.combo==2 && b.board.points==300);
    for(int stage=2;stage<=3;stage++){
        ts_cw_stage(&b,stage,0);
        int gate=b.board.gate,fuse=b.board.fuse;
        assert(ts_cw_pilot(&b,&act) && (act.unlocked || act.blast));
        assert(ts_cw_undo(&b) && b.board.gate==gate && b.board.fuse==fuse && !b.board.points);
    }
    ts_cw_stage(&b,1,0);b.board.piece[1].material=CW_SPACE;
    assert(ts_cw_move(&b,1,0,CW_PRESS,&act) && act.space);
    ts_cw_prepare(&b,48000,&s.program);ts_cw_strike(&s,act);
    assert(s.burst==1);
    for(int i=0;i<4800;i++)assert(fabsf(ts_cw_mix(&s).r)<.7f);
    assert(s.space>.3f && s.tail && fabsf(s.damped[0])>0);
    assert(ts_cw_move(&b,1,0,CW_PUSH,&act));ts_cw_prepare(&b,48000,&s.program);
    assert(s.program.space>0);
}

static void timbre_test(void)
{
    TsCwBoard b;ts_cw_init(&b);
    TsCwSynth driven={0},dry={0};ts_cw_start(&driven);
    b.tilt[0]=6.5f;assert(ts_cw_strain(&b)==0);
    b.tilt[0]=9;assert(ts_cw_strain(&b)==.5f);
    b.tilt[0]=12;b.quiet_robot=1;
    ts_cw_prepare(&b,48000,&driven.program);
    ts_cw_strike(&driven,(TsCwAction){0,1,0,0,.14f,0});
    ts_cw_strike(&driven,(TsCwAction){1,0,0,.29f,0,0});
    assert(!driven.voice[0].rub && !driven.voice[1].hit && !driven.voice[CW_PLATE].ring);
    ts_cw_strike(&driven,(TsCwAction){1,1,0,.78f,.71f,0});
    assert(!driven.voice[1].hit && driven.voice[1].rub>0);
    ts_cw_strike(&driven,(TsCwAction){2,0,0,1,0,0});
    assert(driven.voice[2].hit==1 && driven.voice[CW_PLATE].hit>0);
    dry=driven;b.clean=1;ts_cw_prepare(&b,48000,&dry.program);
    double diff=0;
    for(int i=0;i<4096;i++){
        TsStereoFrame a=ts_cw_mix(&driven),d=ts_cw_mix(&dry);
        assert(fabsf(a.l)<.7f && fabsf(a.r)<.7f);
        diff+=fabs(a.l-d.l);
    }
    assert(diff>1 && driven.strain==1 && !dry.strain);
    b.tone=CW_SUB_TONE;ts_cw_prepare(&b,48000,&dry.program);
    b.tone=CW_BELL_TONE;ts_cw_prepare(&b,48000,&driven.program);
    assert(dry.program.tone[1].sine[0]<driven.program.tone[1].sine[0]);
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
    assert(cw.window && cw.atlas && cw.stage && cw.shaft && cw.elements && cw.gates && !sound.counterweight);
    assert(!cw_event(&e,host,device,&sound,&view,&bank));
}

static void callback_test(void)
{
    launch();assert(render(5)==0);
    cw_pose_update();
    SDL_Point center=cw_site(3.5f,3.5f),left=cw_site(0,7),right=cw_site(7,0);
    cw.game.tilt[0]=10;cw_pose_update();
    assert(cw_site(3.5f,3.5f).x==center.x && cw_site(3.5f,3.5f).y==center.y);
    assert(cw_site(0,7).y<left.y-40 && cw_site(7,0).y>right.y+40);
    SDL_Point body=cw_site(6,5);cw_pick(body.x,body.y-30);assert(cw.game.board.selected==2);
    cw.game.board.selected=1;cw.game.tilt[0]=0;cw.dirty=1;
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
    press(SDLK_d,KMOD_SHIFT);assert(!cw.pilot && cw.game.board.piece[1].x==5);
    press(SDLK_z,0);assert(cw.game.board.piece[1].x==4);
    press(SDLK_q,0);assert(cw.game.floor==CW_GLASS && cw.game.drop==CW_WOOD);
    press(SDLK_f,0);assert(cw.game.floor==CW_WOOD);
    press(SDLK_e,0);assert(cw.game.drop==CW_STONE && cw.game.floor==CW_WOOD);
    press(SDLK_b,0);assert(view.config.counterweight_quiet_robot && cw.sound.program.quiet_robot);
    press(SDLK_x,0);assert(cw.game.clean);
    TsSample preview={0};
    ts_fm_patch_basic(&view.fm_patch,TS_FM_WAVE_SINE);
    assert(render_fm_workspace(device,&sound,&view,&bank,&preview));
    assert(cw.sound.fm.frames>4096 && cw.sound.fm.frames<=4*48000 && cw.sound.fm.data!=preview.data);
    assert(render(8)>0 && cw.sound.fm_level==1 && cw.sound.fm_position>0);
    float slice[1024];memcpy(slice,cw.sound.fm.data+1024,sizeof slice);
    ts_fm_patch_basic(&view.fm_patch,TS_FM_WAVE_SQUARE);
    assert(render_fm_workspace(device,&sound,&view,&bank,&preview));
    assert(memcmp(slice,cw.sound.fm.data+1024,sizeof slice)!=0);
    ts_sample_free(&preview);view.fm_preview_sample=NULL;
    assert(render(8)>0 && cw.sound.fm_level==1);
    press(SDLK_v,0);assert(view.config.counterweight_tone==CW_PLATE_TONE);
    assert(render(8)>0 && !cw.sound.fm_level);
    press(SDLK_RETURN,0);assert(cw.fall && cw.game.board.count==8);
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
    assert(render(3)>0 && v->target_left<base && (cw.sound.card_seen&2));
    int selected=cw.game.board.selected;
    TsCwLayout layout;
    memcpy(&layout,&cw.game.board,sizeof layout);
    TsCwSynth reference=cw.sound;
    press(SDLK_c,0);assert(cw.robot);press(SDLK_c,0);
    press(SDLK_k,0);assert(cw.game.push_only);press(SDLK_k,0);
    press(SDLK_t,0);assert(cw.game.clock_mode==CW_SLOW && cw.game.clock_ms==45000);
    press(SDLK_g,0);assert(cw.grid);
    cw_pick(CW_GX+CW_CELL*3+6,CW_GY+CW_CELL*5+6);assert(cw.game.board.selected==0);
    cw_pick(CW_GX+CW_CELL*4+6,CW_GY+CW_CELL*5+6);assert(cw.game.board.selected==1);
    cw_draw(SDL_GetTicks());press(SDLK_g,0);assert(!cw.grid);
    press(SDLK_m,0);assert(cw.game.match && cw.game.stage==1);
    assert(cw.game.floor==CW_WOOD && cw.game.quiet_robot && cw.sound.card_seen);
    assert(!memcmp(&layout,&cw.game.board,sizeof layout));
    for(int j=0;j<4096;j++){
        TsStereoFrame x=ts_cw_mix(&reference),y=ts_cw_mix(&cw.sound);
        assert(x.l==y.l && x.r==y.r);
    }
    assert(render(2)>0 && v->target_left<base);
    press(SDLK_d,KMOD_SHIFT);assert(cw.clearing==6 && cw.sound.program.cleared==6);
    press(SDLK_z,0);assert(!cw.clearing && !cw.sound.program.cleared);
    press(SDLK_m,0);assert(!cw.game.match && cw.game.board.selected==selected);
    assert(render(2)>0 && v->target_left<base && cw.sound.texture[7].data);
    cw_link(device,&view);
    assert(render(3)>0 && v->target_left==base && m->time>time && m->revision==revision);
    press(SDLK_p,0);press(SDLK_BACKSPACE,KMOD_SHIFT);
    assert(sound.engine_stopped && !cw.pilot && !cw.sound.playing);
    render(4);assert(render(2)==0);sound.engine_stopped=0;
    press(SDLK_ESCAPE,0);cw_update(device,&sound,SDL_GetTicks()+300);
    assert(!cw.window && !sound.counterweight && !sound.cw_recorder);
    launch();assert(cw.game.quiet_robot && cw.game.tone==CW_PLATE_TONE);
    press(SDLK_SPACE,0);assert(render(10)>0);
    cw_record(device,&sound);assert(cw.writer);
    press(SDLK_m,0);press(SDLK_p,0);cw.pace=0;
    Uint32 now=SDL_GetTicks();
    for(int k=0;k<100 && cw.game.stage==1;k++){cw_update(device,&sound,now+=600);assert(render(1)>0);}
    assert(cw.game.stage==2 && cw.game.board.points==1200 && cw.pilot);
    assert(cw.writer && sound.cw_recorder);
    cw_finish_recording(device,&sound);assert(!remove(cw.capture.path));
    cw_close(device,&sound,1);assert(!sound.counterweight);
}

int main(void)
{
    mechanics();
    match_test();challenge_test();timbre_test();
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
