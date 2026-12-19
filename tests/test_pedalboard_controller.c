#ifdef NDEBUG
#undef NDEBUG
#endif
#define SDL_MAIN_HANDLED
#define main tapesister_application_main
#include "../src/main_sdl.c"
#undef main
#include <assert.h>
static AudioState audio;
static TsUiState ui;
static TsSamplePages pages;
static TsInstrument bank;
static SisterWindow sister;
static void settle(void)
{
    for(int i=0;i<700;++i)ts_matrix_effects_tick(&audio.sister.matrix_effects);
    mx_collect_effects(0,&audio);sister_board_sync(&audio,&ui,&sister);
}
static void click(int x,int y)
{
    int w,h;SDL_GetWindowSize(sister.window,&w,&h);
    SDL_Event e={0};e.type=SDL_MOUSEBUTTONDOWN;e.button.windowID=sister.window_id;
    e.button.button=SDL_BUTTON_LEFT;e.button.x=x*w/640;e.button.y=y*h/400;
    int handled=sister_board_event(&e,0,&audio,&ui,&sister,&pages,&bank);
    if(!handled)fprintf(stderr,"unhandled click %d,%d: window %d,%d page %d preset %d board %u scroll %d\n",x,y,w,h,sister.model.fx_page,sister.model.preset_manage_open,sister.board_id,sister.model.fx_scroll);
    assert(handled);
    e.type=SDL_MOUSEBUTTONUP;sister_board_event(&e,0,&audio,&ui,&sister,&pages,&bank);settle();
}
static void live_insertion_mix(void)
{
    for(int type=TS_SISTER_FX_REVERB;type<TS_SISTER_FX_TYPE_COUNT;++type) {
        TsSisterFxSlotControls slot=ts_sister_fx_empty_slot();
        slot.mix=1; /* Existing projects may have empty rows at full mix. */
        sister_fx_slot_select_type(&slot,(TsSisterFxType)type);assert(slot.mix==0);
        slot.mix=.37f;
        for(int next=TS_SISTER_FX_REVERB;next<TS_SISTER_FX_TYPE_COUNT;++next) {
            sister_fx_slot_select_type(&slot,(TsSisterFxType)next);assert(slot.mix==.37f);
        }
        sister_fx_slot_select_type(&slot,TS_SISTER_FX_EMPTY);
        for(int next=TS_SISTER_FX_REVERB;next<TS_SISTER_FX_TYPE_COUNT;++next) {
            sister_fx_slot_select_type(&slot,(TsSisterFxType)next);assert(slot.mix==0);
        }
    }
}
static void pedalboard_input_pulse(void)
{
    TsRoutingMatrix *matrix=&audio.sister.matrix;
    assert(sister.model.board_selected==1);
    matrix->input_peak[TS_MATRIX_BOARD]=.1f;
    matrix->input_peak[TS_MATRIX_EFFECT_BASE+1]=.2f;
    matrix->output_peak[TS_MATRIX_EFFECT_BASE]=.5f; /* A selected board can have a tail and no input. */
    const int p1=7*TS_SISTER_UI_WIDTH+60,p2=7*TS_SISTER_UI_WIDTH+105,p3=7*TS_SISTER_UI_WIDTH+150;
    ts_sister_ui_render(&sister.framebuffer,sister_board_view(&sister),&ui.palette);
    uint32_t quiet=sister.framebuffer.pixels[p2];
    sister_board_activity(&sister,&audio,0,1);
    assert(sister.model.board_receiving==5u);
    ts_sister_ui_render(&sister.framebuffer,sister_board_view(&sister),&ui.palette);
    uint32_t low=sister.framebuffer.pixels[p1];
    assert(low!=quiet && sister.framebuffer.pixels[p2]==quiet && sister.framebuffer.pixels[p3]==low);
    sister_board_activity(&sister,&audio,480,1);
    ts_sister_ui_render(&sister.framebuffer,sister_board_view(&sister),&ui.palette);
    assert(sister.framebuffer.pixels[p1]!=low && sister.framebuffer.pixels[p2]==quiet);
    matrix->input_peak[TS_MATRIX_EFFECT_BASE+8]=.1f;
    sister.model.board_tab_first=8;
    sister_board_activity(&sister,&audio,480,1);
    assert(sister.model.board_receiving==(1u<<9));
    sister.model.board_tab_first=0;
    audio.engine_stopped=1;
    sister_board_activity(&sister,&audio,480,1);
    assert(!sister.model.board_receiving && !sister.model.board_pulse);
    audio.engine_stopped=0;
    matrix->controls.enabled=0;
    audio.sister.router.input_peak[TS_ROUTER_PEDALBOARD]=.1f;
    sister_board_activity(&sister,&audio,480,1);
    assert(sister.model.board_receiving==1u);
    sister_board_activity(&sister,&audio,480,0);
    assert(!sister.model.board_receiving && !sister.model.board_pulse);
    matrix->controls.enabled=1;
    matrix->input_peak[TS_MATRIX_BOARD]=0;
    matrix->input_peak[TS_MATRIX_EFFECT_BASE+1]=matrix->input_peak[TS_MATRIX_EFFECT_BASE+8]=0;
    matrix->output_peak[TS_MATRIX_EFFECT_BASE]=audio.sister.router.input_peak[TS_ROUTER_PEDALBOARD]=0;
}
int main(int argc,char **argv)
{
    SDL_SetMainReady();SDL_setenv("SDL_VIDEODRIVER","dummy",1);assert(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER));
    live_insertion_mix();
    ts_ui_init(&ui);ts_instrument_init(&bank);char error[256];assert(ts_sample_pages_init(&pages,error,sizeof(error)));
    ts_sister_runtime_init(&audio.sister);audio.output_rate=48000;audio.output_device_channels=2;
    ts_sister_ui_model_init(&sister.model,&ui.config);sister.model.parameters=audio.sister.parameters;
    static TsMatrixControls c;c=audio.sister.matrix.controls;c.enabled=1;
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i){assert(ts_matrix_effect_add(&c,TS_MATRIX_FX_PEDALBOARD)==i);c.effect[i].board.slot[0].type=TS_SISTER_FX_TRANSIENT;}
    assert(ts_matrix_effects_restore(&audio.sister.matrix_effects,&c,48000));assert(ts_matrix_set(&audio.sister.matrix,&c,48000));
    matrix_window.controls=ui.config.matrix=c;matrix_window.layout=&audio.sister.matrix_layout;mx_bind_mosaic(&ui,&pages);
    TsSisterFxControls shared=audio.sister.parameters.fx;
    sister_board_open(c.effect[0].id);sister_board_sync(&audio,&ui,&sister);
    assert(sister.board_id==c.effect[0].id && sister.model.board_selected==1 && sister.model.board_count==17);
    pedalboard_input_pulse();
    click(190,55);
    float edited=audio.sister.matrix.controls.effect[0].board.slot[0].gain_db;
    assert(edited!=0 && audio.sister.matrix.controls.effect[1].board.slot[0].gain_db==0);
    assert(!memcmp(&shared,&audio.sister.parameters.fx,sizeof(shared)));
    assert(!memcmp(&shared,&sister.model.parameters.fx,sizeof(shared)));
    int cursor=matrix_window.history_cursor;assert(cursor>0);
    click(145,18);assert(sister.board_id==c.effect[1].id && matrix_window.history_cursor==cursor);
    click(100,18);assert(sister.board_id==c.effect[0].id);
    assert(sister_board_view(&sister)->parameters.fx.slot[0].gain_db==edited);
    SDL_Event key={0};key.type=SDL_KEYDOWN;key.key.windowID=sister.window_id;key.key.keysym.sym=SDLK_z;key.key.keysym.mod=KMOD_CTRL;
    assert(sister_board_event(&key,0,&audio,&ui,&sister,&pages,&bank));settle();
    assert(audio.sister.matrix.controls.effect[0].board.slot[0].gain_db==0);
    key.key.keysym.mod=KMOD_CTRL|KMOD_SHIFT;assert(sister_board_event(&key,0,&audio,&ui,&sister,&pages,&bank));settle();
    assert(audio.sister.matrix.controls.effect[0].board.slot[0].gain_db==edited);
    for(int i=10;i<20;++i)click(85,342);
    assert(audio.sister.matrix.controls.effect[0].board.count==20);
    assert(sister_board_view(&sister)->parameters.fx.slot_count==20 && sister.model.fx_scroll==15);
    /* Populate the last slot, require confirmation, then cancel it. */
    click(100,244);assert(audio.sister.matrix.controls.effect[0].board.slot[19].type==TS_SISTER_FX_REVERB);
    assert(audio.sister.matrix.controls.effect[0].board.slot[19].mix==0);
    click(22,342);assert(sister.model.fx_remove_confirmation);
    click(370,219);assert(!sister.model.fx_remove_confirmation && audio.sister.matrix.controls.effect[0].board.count==20);
    /* Keyboard scrolling uses this board's 20 rows, not P1's ten. Enter must
       confirm removal here without reaching the original-board handler. */
    key.key.keysym.mod=0;key.key.keysym.sym=SDLK_UP;
    assert(sister_board_event(&key,0,&audio,&ui,&sister,&pages,&bank));assert(sister.model.fx_scroll==14);
    key.key.keysym.sym=SDLK_DOWN;
    assert(sister_board_event(&key,0,&audio,&ui,&sister,&pages,&bank));assert(sister.model.fx_scroll==15);
    click(22,342);assert(sister.model.fx_remove_confirmation);
    key.key.keysym.sym=SDLK_RETURN;
    assert(sister_board_event(&key,0,&audio,&ui,&sister,&pages,&bank));settle();
    assert(!sister.model.fx_remove_confirmation && audio.sister.matrix.controls.effect[0].board.count==19);
    assert(!memcmp(&shared,&audio.sister.parameters.fx,sizeof(shared)));
    click(85,342);assert(audio.sister.matrix.controls.effect[0].board.count==20);
    click(420,18);assert(sister.model.board_tab_first==8);
    click(100,18);assert(sister.board_id==c.effect[8].id && sister.model.board_selected==9);
    sister_board_open(c.effect[0].id);sister_board_sync(&audio,&ui,&sister);
    const int sizes[][2]={{640,400},{960,600},{1280,800},{1366,768}};
    for(int i=0;i<4;++i){SDL_SetWindowSize(sister.window,sizes[i][0],sizes[i][1]);click(145,18);assert(sister.board_id==c.effect[1].id);click(100,18);assert(sister.board_id==c.effect[0].id);}
    if(argc>1) {
        sister.model.fx_scroll=0;
        ts_sister_ui_render(&sister.framebuffer,sister_board_view(&sister),&ui.palette);
        SDL_Surface *surface=SDL_CreateRGBSurfaceFrom(sister.framebuffer.pixels,640,400,32,2560,0xff0000,0xff00,0xff,0);
        assert(surface && !SDL_SaveBMP(surface,argv[1]));SDL_FreeSurface(surface);
    }
    /* MIDI uses a saved child ID and continues to address that processor
       after reordering, tab changes, and project-owned board edits. */
    sister.model.fx_scroll=0;
    uint32_t child=audio.sister.matrix.controls.effect[0].board.slot[0].id;
    char target[80];snprintf(target,sizeof(target),"board.param.%u.%u.0",sister.board_id,child);
    assert(ts_midi_target_is_continuous(target));
    midi_learn_set_active(&ui,&sister,1);
    /* At 1366x768, logical y=52 rounds to 51 on the window-to-canvas
       round trip, just above the gain control's hit region. Use an
       interior point so this exercises the actual control, not its edge. */
    const int learn_x=180,learn_y=TS_SISTER_UI_FX_TOP+10;
    char visible_target[TS_MIDI_TARGET_ID_MAX];
    const TsSisterUiModel *learn_view=sister_board_view(&sister);
    assert(ts_sister_ui_midi_target_model(learn_view,ts_sister_ui_hit_test_model(learn_view,learn_x,learn_y),visible_target,sizeof(visible_target)));
    assert(!strcmp(visible_target,target));
    click(learn_x,learn_y);
    if(strcmp(ui.midi_learn_pending,target))
        fprintf(stderr,"P2 learn: expected %s, received %s (%s)\n",target,ui.midi_learn_pending,ui.status);
    assert(!strcmp(ui.midi_learn_pending,target));
    click(145,18);
    char neighbor_target[TS_MIDI_TARGET_ID_MAX];
    snprintf(neighbor_target,sizeof(neighbor_target),"board.param.%u.%u.0",sister.board_id,
             audio.sister.matrix.controls.effect[1].board.slot[0].id);
    assert(sister.board_id==c.effect[1].id);
    click(learn_x,learn_y);
    assert(!strcmp(ui.midi_learn_pending,neighbor_target) && strcmp(neighbor_target,target));
    click(100,18);
    char board_toggle[TS_MIDI_TARGET_ID_MAX],board_transition[TS_MIDI_TARGET_ID_MAX];
    snprintf(board_toggle,sizeof(board_toggle),"board.toggle.%u.0.0",sister.board_id);
    snprintf(board_transition,sizeof(board_transition),"board.param.%u.0.0",sister.board_id);
    click(40,300);assert(!strcmp(ui.midi_learn_pending,board_toggle));
    click(TS_SISTER_UI_FX_EFFECT_X+5,300);assert(!strcmp(ui.midi_learn_pending,board_transition));
    midi_learn_set_active(&ui,&sister,0);
    int old_enabled=audio.sister.matrix.controls.effect[0].enabled;
    int neighbor_enabled=audio.sister.matrix.controls.effect[1].enabled;
    assert(sister_board_midi(0,&audio,&ui,&sister,board_toggle,1));settle();
    assert(audio.sister.matrix.controls.effect[0].enabled!=old_enabled);
    assert(audio.sister.matrix.controls.effect[1].enabled==neighbor_enabled);
    assert(sister_board_midi(0,&audio,&ui,&sister,board_toggle,1));settle();
    float old_transition=audio.sister.matrix.controls.effect[0].board.transition;
    float neighbor_transition=audio.sister.matrix.controls.effect[1].board.transition;
    assert(sister_board_midi(0,&audio,&ui,&sister,board_transition,.37f));settle();
    assert(fabsf(audio.sister.matrix.controls.effect[0].board.transition-.37f)<1e-5f);
    assert(audio.sister.matrix.controls.effect[1].board.transition==neighbor_transition);
    assert(sister_board_midi(0,&audio,&ui,&sister,board_transition,old_transition));settle();
    matrix_window.controls=audio.sister.matrix.controls;
    TsSisterFxSlotControls tmp=matrix_window.controls.effect[0].board.slot[0];
    matrix_window.controls.effect[0].board.slot[0]=matrix_window.controls.effect[0].board.slot[3];matrix_window.controls.effect[0].board.slot[3]=tmp;
    mx_commit_controls(0,&audio,&ui);settle();click(145,18);
    assert(sister_board_midi(0,&audio,&ui,&sister,target,.9f));settle();
    assert(fabsf(audio.sister.matrix.controls.effect[0].board.slot[3].gain_db-9.6f)<1e-5f);
    assert(audio.sister.matrix.controls.effect[1].board.slot[3].gain_db==0);
    float pickup;assert(sister_board_midi_value(target,&ui,&sister,&pickup) && fabsf(pickup-.9f)<1e-5f);
    sister_board_open(c.effect[0].id);sister_board_sync(&audio,&ui,&sister);
    /* The native picker cycle reaches SunVox without opening the shared editor, and
       edits only this child. P1 and neighboring boards retain their controls. */
    matrix_window.controls=audio.sister.matrix.controls;
    matrix_window.controls.effect[0].board.slot[0].type=TS_SISTER_FX_RESONATOR;
    mx_commit_controls(0,&audio,&ui);settle();click(100,52);
    assert(!sunvox_editor.node && !sunvox_editor.child);click(360,77);
    assert(sunvox_editor.child==audio.sister.matrix.controls.effect[0].board.slot[0].id && sunvox_editor.node==c.effect[0].id);
    assert(svfx_controls() && audio.sister.matrix.controls.effect[0].board.slot[0].type==TS_SISTER_FX_SUNVOX);
    svfx_controls()->value[0]=12000;svfx_commit(0,&audio,&ui);settle();
    assert(audio.sister.matrix.controls.effect[0].board.slot[0].sunvox.value[0]==12000);
    snprintf(target,sizeof(target),"board.param.%u.%u.100",sunvox_editor.node,sunvox_editor.child);
    assert(sister_board_midi(0,&audio,&ui,&sister,target,.25f));
    assert(audio.sister.matrix.controls.effect[0].board.slot[0].sunvox.value[0]==8192);
    assert(!memcmp(&shared,&audio.sister.parameters.fx,sizeof(shared)));svfx_back();sister_board_sync(&audio,&ui,&sister);
    /* Added-board nested editors must never fall through to Master EQ or
       another SunVox control (128 pre-existing field IDs). */
    TsUiState *eq_learn=calloc(1,sizeof(*eq_learn));assert(eq_learn);
    eq_learn->master_eq_open=eq_learn->effect_eq_open=1;
    eq_learn->effect_eq_midi_board=sister.board_id;eq_learn->effect_eq_midi_child=child;
    ts_master_eq_default(&eq_learn->config.master_eq);
    assert(ts_ui_master_eq_midi_target(eq_learn,20,300,target,sizeof(target)));
    uint32_t parsed_board,parsed_child;int parsed_field,parsed_toggle;
    assert(sister_board_target(target,&parsed_board,&parsed_child,&parsed_field,&parsed_toggle));
    assert(parsed_board==sister.board_id && parsed_child==child && parsed_field==400 && !parsed_toggle);
    assert(!ts_ui_master_eq_midi_target(eq_learn,328,340,target,sizeof(target)));
    free(eq_learn);
    snprintf(target,sizeof(target),"board.param.%u.%u.203",sister.board_id,child);
    assert(sister_board_target(target,&parsed_board,&parsed_child,&parsed_field,&parsed_toggle) && parsed_field==203);
    autopan_window.source=2;autopan_window.node=sister.board_id;autopan_window.child=child;
    assert(autopan_midi_target(TS_AP_WAVE,target,sizeof(target)));
    assert(sister_board_target(target,&parsed_board,&parsed_child,&parsed_field,&parsed_toggle) && parsed_field==603);
    autopan_window.source=0;autopan_window.node=autopan_window.child=0;
    /* Board preset recall carries nested assets without changing P1, matrix
       routes, or an adjacent board. Existing row identities remain local. */
    TsSisterParameters stored=sister_board_view(&sister)->parameters;
    size_t preset=pedalboard_presets.count;
    assert(ts_sister_preset_save_new(&pedalboard_presets,"Nested board",&stored,48000,error,sizeof(error)));
    assert(ts_sister_preset_save(&pedalboard_presets,"board-controller-presets.ini",error,sizeof(error)));
    assert(ts_sister_preset_load(&pedalboard_presets,"board-controller-presets.ini",48000,error,sizeof(error)));remove("board-controller-presets.ini");
    matrix_window.controls=audio.sister.matrix.controls;matrix_window.controls.effect[0].board.slot[0].sunvox.value[0]=22000;mx_commit_controls(0,&audio,&ui);settle();
    assert(sister_board_preset_recall(0,&audio,&ui,&sister,preset));settle();
    assert(audio.sister.matrix.controls.effect[0].board.slot[0].sunvox.value[0]==8192);
    assert(!memcmp(&shared,&audio.sister.parameters.fx,sizeof(shared)));
    /* P1 uses the same child picker, including its stable MIDI target. */
    sister_board_open(0);sister_board_sync(&audio,&ui,&sister);
    sister.model.fx_scroll=5;click(100,244);
    assert(audio.sister.parameters.fx.slot[9].type==TS_SISTER_FX_REVERB && audio.sister.parameters.fx.slot[9].mix==0);
    /* Refreshing shared P1 must retain scrolling and its removal dialog. */
    sister.model.fx_scroll=3;sister.model.fx_remove_confirmation=1;
    sister_board_sync(&audio,&ui,&sister);
    assert(sister.model.fx_scroll==3 && sister.model.fx_remove_confirmation);
    sister.model.fx_scroll=0;sister.model.fx_remove_confirmation=0;
    sister.model.parameters.fx.slot[0].type=TS_SISTER_FX_RESONATOR;
    assert(sister_board_publish(0,&audio,&ui,&sister));click(100,52);
    assert(!sunvox_editor.node && !sunvox_editor.child);click(360,77);
    assert(!sunvox_editor.node && sunvox_editor.child && svfx_controls());
    svfx_controls()->value[0]=10000;svfx_commit(0,&audio,&ui);assert(audio.sister.parameters.fx.slot[0].sunvox.value[0]==10000);
    svfx_back();sister_board_sync(&audio,&ui,&sister);
    sister.model.parameters.fx=shared;assert(sister_board_publish(0,&audio,&ui,&sister));
    sister_board_open(c.effect[0].id);sister_board_sync(&audio,&ui,&sister);
    if(argc>1) {
        sister.model.fx_scroll=0;ts_sister_ui_render(&sister.framebuffer,sister_board_view(&sister),&ui.palette);
        SDL_Surface *surface=SDL_CreateRGBSurfaceFrom(sister.framebuffer.pixels,640,400,32,2560,0xff0000,0xff00,0xff,0);
        assert(surface && !SDL_SaveBMP(surface,argv[1]));SDL_FreeSurface(surface);
    }
    /* Stale tabs never attach to a replacement occupying the old port. */
    uint32_t old=sister.board_id;matrix_window.controls=audio.sister.matrix.controls;
    ts_matrix_effect_remove(&matrix_window.controls,0);
    assert(ts_matrix_effect_add(&matrix_window.controls,TS_MATRIX_FX_PEDALBOARD)==0);
    assert(matrix_window.controls.effect[0].id!=old);mx_commit_controls(0,&audio,&ui);settle();
    assert(sister.board_id==0 && sister.model.board_selected==0);
    assert(!memcmp(&shared,&audio.sister.parameters.fx,sizeof(shared)));
    /* Exercise the actual click handler on P1 and every independent P tab. */
    for(int board=0;board<=TS_MATRIX_EFFECT_CAPACITY;++board) {
        uint32_t id=board?audio.sister.matrix.controls.effect[board-1].id:0;
        sister_board_open(id);sister_board_sync(&audio,&ui,&sister);sister.model.fx_scroll=0;
        for(int step=0;step<TS_SISTER_FX_TYPE_COUNT;++step) {
            int previous=sister_board_view(&sister)->parameters.fx.slot[0].type;
            click(100,52);
            const TsSisterFxSlotControls *slot=&sister_board_view(&sister)->parameters.fx.slot[0];
            assert(slot->type==(previous+1)%TS_SISTER_FX_TYPE_COUNT);
            if(!previous)assert(slot->mix==0);
            assert(!sunvox_editor.node && !sunvox_editor.child);
        }
    }
    /* The first board beyond the numbered ports must use exactly this
       editor, keep the shared board untouched and support normal tab edits. */
    matrix_window.controls=audio.sister.matrix.controls;
    shared=audio.sister.parameters.fx; /* P1 was also edited by the type cycle above. */
    int extra=ts_matrix_effect_add(&matrix_window.controls,TS_MATRIX_FX_PEDALBOARD);
    assert(extra==16);
    uint32_t board=ts_matrix_effect_at(&matrix_window.controls,extra)->id;
    mx_commit_controls(0,&audio,&ui);sister_board_open(board);settle();
    assert(sister.model.board_count==18 && sister.model.board_selected==17 && sister.board_id==board);
    int type=sister_board_view(&sister)->parameters.fx.slot[0].type;
    click(100,52);
    assert(ts_matrix_effect_at(&audio.sister.matrix.controls,extra)->board.slot[0].type==(type+1)%TS_SISTER_FX_TYPE_COUNT);
    assert(!memcmp(&shared,&audio.sister.parameters.fx,sizeof(shared)));
    mx_undo(0,&audio,&ui,&pages,&bank,0);settle();
    assert(ts_matrix_effect_at(&audio.sister.matrix.controls,extra)->board.slot[0].type==type);
    free(sister.board_ids);sister.board_ids=NULL;
    sister_window_hide(&sister);matrix_history_clear();ts_sister_runtime_disable(&audio.sister);
    ts_sample_pages_free(&pages);ts_instrument_free(&bank);SDL_Quit();
    puts("pedalboard tabs: isolation, undo/redo, 20 slots, confirmation, paging, scaling and stale IDs passed");return 0;
}
