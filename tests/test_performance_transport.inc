#include "test_performance_inputs.inc"
#include "test_cockpit.inc"
#include "test_f11_looper.inc"
#include "test_f11_reset.inc"
static void test_performance_transport(const char *directory)
{
    TsMosaic *saved=a.mosaic,*m=ts_mosaic_create();assert(m);a.mosaic=m;
    TsMosaicSource *source=ts_mosaic_source(m,&bank.current,error,sizeof(error));assert(source);
    TsMosaicEvent *card=ts_mosaic_add(m,source,0,0);assert(card);card->duration=20;
    TsPerformanceMixer controls=a.sister.performance_mixer;
    unsigned mask=a.sister.performance_transport;a.sister.performance_transport=PERF_TRACKER|PERF_MOSAIC;
    ts_tapehead_stop();m->playing=0;m->time=2;
    assert(performance_command(1,window,0,&a,&u,&pages,&bank,NULL,48000));assert(ts_tapehead_running() && m->playing && m->time==2);
    assert(performance_command(-1,window,0,&a,&u,&pages,&bank,NULL,48000));assert(!ts_tapehead_running() && !m->playing && m->time==2);
    m->playing=1;assert(performance_command(-1,window,0,&a,&u,&pages,&bank,NULL,48000));assert(!m->playing && !ts_tapehead_running());
    assert(performance_command(2,window,0,&a,&u,&pages,&bank,NULL,48000));assert(m->time==0);
    a.sister.performance_transport=PERF_MOSAIC;startPlaying(PLAYMODE_SONG,0);
    assert(performance_command(0,window,0,&a,&u,&pages,&bank,NULL,48000));assert(ts_tapehead_running());
    a.sister.performance_transport=7;assert(!performance_command(1,window,0,&a,&u,&pages,&bank,NULL,48000));assert(!m->playing);
    a.sister.performance_transport=6;
    a.sister.performance_mixer.restart=1;m->time=3;
    assert(performance_command(1,window,0,&a,&u,&pages,&bank,NULL,48000));assert(m->playing && m->time==3 && ts_tapehead_running());
    assert(performance_command_for(PERF_MOSAIC,0,window,0,&a,&u,&pages,&bank,NULL,48000));assert(!m->playing && ts_tapehead_running());
    TsMosaic *ui_scene=u.mosaic;u.mosaic=m;
    m->time=3;m->playing=1;
    mosaic_transport(0,&a,&u,2);
    assert(!m->playing && m->time==3 && !a.engine_stopped && ts_tapehead_running());
    double live_energy[4];render(live_energy);assert(ts_tapehead_running() && !a.engine_was_stopped);
    uint32_t serial=a.sister.master_clock.reset_serial;
    mosaic_transport(0,&a,&u,1);
    assert(m->time==0 && !a.engine_stopped && ts_tapehead_running() && a.sister.master_clock.reset_serial==serial);
    u.mosaic=ui_scene;
    performance_show(&u,&a);
    SDL_Event e;SDL_zero(e);e.type=SDL_KEYDOWN;e.key.windowID=SDL_GetWindowID(window);e.key.keysym.sym=SDLK_F11;
    int tracker_open=u.tracker_open;u.tracker_open=0;
    matrix_hide(); /* This fixture also runs after the Matrix controller tests. */
    assert(!application_fullscreen_event(&e,window,NULL,&u));
    assert(performance_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));assert(!performance_transport.visible);
    assert(performance_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));assert(performance_transport.visible);
    e.key.windowID=performance_transport.id;
    assert(workspace_function_key_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));assert(!performance_transport.visible);
    SDL_Window *aux=SDL_CreateWindow("Shortcut fixture",0,0,320,200,SDL_WINDOW_HIDDEN);assert(aux);
    e.key.windowID=SDL_GetWindowID(aux);
    assert(workspace_function_key_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));assert(performance_transport.visible);
    e.key.repeat=1;assert(workspace_function_key_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));assert(performance_transport.visible);
    e.key.repeat=0;e.key.keysym.sym=SDLK_F12;
    assert(workspace_function_key_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));assert(ts_health.visible);
    assert(workspace_function_key_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));assert(!ts_health.visible);
    e.key.keysym.sym=SDLK_F10;
    assert(workspace_function_key_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));assert(u.tracker_open);
    assert(workspace_function_key_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));assert(!u.tracker_open);
    e.key.keysym.sym=SDLK_F9;
    assert(workspace_function_key_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));assert(matrix_window.visible && !matrix_window.canvas);
    assert(workspace_function_key_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));assert(!matrix_window.visible);
    SDL_DestroyWindow(aux);e.key.windowID=SDL_GetWindowID(window);e.key.keysym.sym=SDLK_F11;
    e.key.keysym.mod=KMOD_ALT;
    assert(!performance_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));
    int fullscreen=(SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN)!=0;
    u.tracker_open=1;assert(application_fullscreen_event(&e,window,NULL,&u));
    assert(((SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN)!=0)!=fullscreen);
    e.key.repeat=1;assert(application_fullscreen_event(&e,window,NULL,&u));
    assert(((SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN)!=0)!=fullscreen);
    e.key.repeat=0;e.key.windowID=performance_transport.id;assert(application_fullscreen_event(&e,window,NULL,&u));
    assert(((SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN)!=0)!=fullscreen);
    assert(SDL_GetWindowFlags(performance_transport.window)&SDL_WINDOW_FULLSCREEN);
    e.key.keysym.sym=SDLK_RETURN;assert(application_fullscreen_event(&e,window,NULL,&u));
    assert(!(SDL_GetWindowFlags(performance_transport.window)&SDL_WINDOW_FULLSCREEN));
    SDL_RestoreWindow(performance_transport.window);
    SDL_SetWindowSize(performance_transport.window,PERF_W,PERF_H);
    SDL_RenderSetLogicalSize(performance_transport.renderer,PERF_W,PERF_H);
    e.key.windowID=SDL_GetWindowID(window);e.key.keysym.sym=SDLK_KP_ENTER;
    assert(application_fullscreen_event(&e,window,NULL,&u));
    assert(((SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN)!=0)==fullscreen);u.tracker_open=0;
    e.key.keysym.sym=SDLK_F11;
    e.key.windowID=SDL_GetWindowID(window);e.key.keysym.mod=KMOD_CTRL;
    assert(!application_fullscreen_event(&e,window,NULL,&u));
    assert(!performance_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));
    e.key.keysym.sym=SDLK_SPACE;e.key.keysym.mod=KMOD_CTRL|KMOD_SHIFT;
    assert(performance_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));
    e.type=SDL_MOUSEBUTTONDOWN;e.button.windowID=performance_transport.id;e.button.button=SDL_BUTTON_LEFT;e.button.clicks=1;
    /* Real F11 buttons and Shift+Space preserve progressed playback, including
       old projects saved with Restart Together and a detached editor cursor. */
    int saved_length=song.songLength,saved_order=song.orders[1];
    song.songLength=2;song.orders[1]=song.orders[0];
    double transport_energy[4];
    for(int legacy_restart=0;legacy_restart<2;++legacy_restart) {
        a.sister.performance_mixer.restart=legacy_restart;
        a.sister.performance_transport=PERF_TRACKER|PERF_MOSAIC;
        setSongPos(1,8,RESET_SONG_TICK);m->time=3;m->playing=1;
        for(int block=0;block<4;++block)render(transport_energy);
        int position=song.songPos,row=song.row;double time=m->time;
        assert(position==1 && row>=8 && time>3);
        editor.songPos=editor.row=0; /* Follow-off edit cursor must not win. */
        PerformanceStatus cockpit=performance_status(0,&a);
        assert(cockpit.tracker.playing && cockpit.tracker.order==position && cockpit.tracker.row==row);
        e.button.x=230;e.button.y=64;
        assert(performance_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));
        assert(performance_transport.flash==PERF_BUTTON_STOP);
        assert(!ts_tapehead_running() && !m->playing);
        for(int block=0;block<4;++block)render(transport_energy);
        ts_tapehead_tick();
        assert(song.songPos==position && song.row==row && m->time==time);
        assert(editor.songPos==position && editor.row==row);
        assert(performance_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000)); /* pause twice */
        e.button.x=30;assert(performance_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));
        assert(ts_tapehead_running() && m->playing);
        assert(song.songPos==position && song.row==row && m->time==time);
        for(int block=0;block<4;++block)render(transport_energy);
        assert(song.row>row && m->time>time);
        row=song.row;time=m->time;
        /* Each row pauses/resumes independently. */
        e.button.x=640;e.button.y=252;
        assert(performance_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));
        assert(!ts_tapehead_running() && m->playing && song.row==row);
        e.button.y=192;assert(performance_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));
        assert(!m->playing && m->time==time);
        assert(performance_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));
        e.button.y=252;assert(performance_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));
        assert(ts_tapehead_running() && m->playing && song.row==row && m->time==time);
        SDL_Event shortcut;SDL_zero(shortcut);shortcut.type=SDL_KEYDOWN;
        shortcut.key.windowID=performance_transport.id;shortcut.key.keysym.sym=SDLK_SPACE;
        shortcut.key.keysym.mod=KMOD_SHIFT;
        for(int toggle=0;toggle<2;++toggle) {
            assert(performance_event(&shortcut,window,0,&a,&u,&pages,&bank,NULL,48000));
            assert(ts_tapehead_running()==toggle && m->playing==toggle);
            assert(song.songPos==position && song.row==row && m->time==time);
        }
        e.button.x=480;e.button.y=64;
        assert(performance_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));
        assert(performance_transport.flash==PERF_BUTTON_HOME);
        assert(!ts_tapehead_running() && !m->playing && !song.songPos && !song.row && !m->time);
        e.button.x=30;assert(performance_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));
        assert(ts_tapehead_running() && m->playing && !song.songPos && !song.row && !m->time);
    }
    ts_tapehead_stop();song.songLength=saved_length;song.orders[1]=saved_order;
    /* End-of-arrangement Play also waits for an explicit rewind. */
    m->playing=0;m->time=ts_mosaic_end(m);int repeat=m->repeat;m->repeat=0;
    assert(performance_command_for(PERF_MOSAIC,1,window,0,&a,&u,&pages,&bank,NULL,48000));
    render(transport_energy);assert(!m->playing && m->time==ts_mosaic_end(m));
    assert(performance_command_for(PERF_MOSAIC,2,window,0,&a,&u,&pages,&bank,NULL,48000));
    assert(!m->time);m->repeat=repeat;
    e.button.x=800;e.button.y=24;assert(performance_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));assert(a.sister.performance_mixer.always_on_top);
    /* SDL dummy has no window manager; persistence is checked independently. */
    if(strcmp(SDL_GetCurrentVideoDriver(),"dummy"))assert(SDL_GetWindowFlags(performance_transport.window)&SDL_WINDOW_ALWAYS_ON_TOP);
    e.button.x=780;e.button.y=PERF_ROWS_Y+2*PERF_ROW_STEP+14;assert(performance_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));assert(a.sister.performance_mixer.gain[0]==0);
    e.type=SDL_MOUSEMOTION;e.motion.windowID=performance_transport.id;e.motion.x=892;
    assert(performance_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));assert(a.sister.performance_mixer.gain[0]==2);
    e.type=SDL_MOUSEBUTTONUP;e.button.windowID=performance_transport.id;performance_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000);assert(!performance_transport.drag);
    e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_RIGHT;e.button.x=830;e.button.y=PERF_ROWS_Y+2*PERF_ROW_STEP+14;
    performance_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000);assert(a.sister.performance_mixer.gain[0]==1);
    e.button.button=SDL_BUTTON_LEFT;e.button.x=100;e.button.y=PERF_ROWS_Y+2*PERF_ROW_STEP+14;
    assert(performance_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000));
    e.button.y=462;
    for(int i=1;i<=4;++i) {performance_event(&e,window,0,&a,&u,&pages,&bank,NULL,48000);assert(a.sister.performance_mixer.arp_sync==(unsigned)i%4);}
    /* Fader edits affect saved-state dirty detection. */
    uint64_t h=paged_project_state_hash(&pages,&bank,NULL,&a.sister,&a.keyboard_sequence);
    performance_gain(0,&a,1,.5f);assert(h!=paged_project_state_hash(&pages,&bank,NULL,&a.sister,&a.keyboard_sequence));
    performance_gain(0,&a,1,1);u.tracker_open=tracker_open;
    if(directory) {
        performance_show(&u,&a);performance_transport.painted=SDL_GetTicks()-100;performance_update(0,&a);
        char path[1024];snprintf(path,sizeof(path),"%s/performance-transport.bmp",directory);
        SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,PERF_W,PERF_H,32,SDL_PIXELFORMAT_ARGB8888);assert(s);
        assert(!SDL_RenderReadPixels(performance_transport.renderer,NULL,SDL_PIXELFORMAT_ARGB8888,s->pixels,s->pitch));assert(!SDL_SaveBMP(s,path));SDL_FreeSurface(s);
    }
    ts_tapehead_stop();ts_note_bank_clear(&a.notes);
    TsMatrixControls matrix=a.sister.matrix.controls;TsMatrixControls direct;
    ts_matrix_default(&direct);direct.enabled=1;assert(ts_matrix_set(&a.sister.matrix,&direct,48000));
    card->output_route.matrix_enabled=1;card->output_route.matrix_gain[TS_MATRIX_NODES]=1000;
    ts_mosaic_seek(m,0);m->playing=1;
    double energy[4];render(energy);assert(fabsf(a.clean.graph[TS_MATRIX_NODES].l)>0);
    double before=m->time;performance_gain(0,&a,2,0);render(energy);
    assert(a.sister.performance_gain_current[2]==0 && a.clean.graph[TS_MATRIX_NODES].l==0 && a.clean.graph[TS_MATRIX_NODES].r==0);
    assert(m->playing && m->time>before);
    performance_gain(0,&a,2,1);render(energy);assert(fabsf(a.clean.graph[TS_MATRIX_NODES].l)>0);
    assert(ts_matrix_set(&a.sister.matrix,&matrix,48000));
    test_cockpit(directory);
    test_f11_looper(directory);
    test_f11_reset(directory);
    test_performance_inputs(directory);
    performance_close();ts_tapehead_stop();a.sister.performance_transport=mask;a.sister.performance_mixer=controls;a.mosaic=saved;ts_mosaic_free(m);
}
