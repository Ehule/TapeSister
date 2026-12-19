#ifdef NDEBUG
#undef NDEBUG
#endif
#define SDL_MAIN_HANDLED
#define main tapesister_application_main
#define TS_TEST_ROUTING_GRID
#include "../src/main_sdl.c"
#undef main
#include <assert.h>
static TsUiState u;
static TsInstrument bank;
static SisterWindow sister;
static TsFramebuffer fb;
static SDL_Window *host;
static void click(int x,int y)
{
    SDL_Event e;SDL_zero(e);e.type=SDL_MOUSEBUTTONDOWN;e.button.windowID=palette_window.id;e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y;
    assert(palette_window_event(&e,host,&u,&sister));e.type=SDL_MOUSEBUTTONUP;assert(palette_window_event(&e,host,&u,&sister));
}
static void key(SDL_Keycode sym,Uint16 mod)
{
    SDL_Event e;SDL_zero(e);e.type=SDL_KEYDOWN;e.key.windowID=palette_window.id;e.key.keysym.sym=sym;e.key.keysym.mod=mod;
    assert(palette_window_event(&e,host,&u,&sister));
}
static void hex(const char *value)
{
    click(355,410);key(SDLK_a,KMOD_CTRL);SDL_Event e;SDL_zero(e);e.type=SDL_TEXTINPUT;e.text.windowID=palette_window.id;
    snprintf(e.text.text,sizeof(e.text.text),"%s",value);assert(palette_window_event(&e,host,&u,&sister));key(SDLK_RETURN,0);
}
static void snapshot(const char *path,const uint32_t *pixels,int width,int height)
{
    SDL_Surface *s=SDL_CreateRGBSurfaceFrom((void*)pixels,width,height,32,width*4,0xff0000,0xff00,0xff,0);
    assert(s&&!SDL_SaveBMP(s,path));SDL_FreeSurface(s);
}
static AudioState navigation_audio;
static TsSamplePages navigation_pages;
static MosaicController navigation_mosaic;
static PortalController navigation_portal;
static TransformController navigation_transform;
static void slider_tracks(void)
{
    /* Zero/center values leave most of the trough unfilled. It must still be
       visible on both sides of the handle, independently of the grid setting. */
    static const int sides[]={11,80,89,158,167,236,252,328};
    for(int preset=0;preset<TS_THEME_PRESET_COUNT;++preset) {
        ts_palette_preset(&u.palette,preset);u.palette.theme.grid_visibility=0;
        ts_ui_render(&fb,&u,&bank);
        for(size_t i=0;i<sizeof(sides)/sizeof(*sides);++i) {
            int x=sides[i];
            assert(fb.pixels[248*640+x]!=fb.pixels[244*640+x]);
            if(!preset)assert(fb.pixels[248*640+x]==0xff0c0c0c);
        }
    }
    /* The existing Control fill setting adjusts troughs; it does not change
       the canvas background or require another exposed palette control. */
    ts_theme_override(&u.palette,TS_THEME_CANVAS,TS_COLOR_CONTROL,0xff123456);
    ts_ui_render(&fb,&u,&bank);
    assert(fb.pixels[248*640+11]==0xff123456);
    assert(fb.pixels[244*640+11]!=0xff123456);
    ts_palette_default(&u.palette);
}
static void component(int group)
{
    click(495,123);
    click(40,164+(group-1)*21);assert(palette_window.requested_group==group);
    palette_window_navigate(host,0,&navigation_audio,&u,&sister,&navigation_pages,&bank,
        &navigation_mosaic,&navigation_portal,&navigation_transform);
    assert(palette_window.visible && !palette_window.requested_group && !palette_window.follow);
}
static void navigation(void)
{
    char error[160];ts_ui_init(&u);ts_palette_preset(&u.palette,7);
    ts_sister_runtime_init(&navigation_audio.sister);ts_note_bank_init(&navigation_audio.notes);
    ts_performance_init(&navigation_audio.performance);ts_performance_init(&navigation_audio.tile_launchers);
    navigation_audio.output_rate=48000;
    assert(ts_sample_pages_init(&navigation_pages,error,sizeof(error)));
    assert(ts_instrument_generate(&bank,TS_GENERATOR_METALLIC,777,error,sizeof(error)));
    u.mosaic=navigation_audio.mosaic=navigation_pages.mosaic=ts_mosaic_create();assert(u.mosaic);
    navigation_mosaic.pages=&navigation_pages;navigation_portal.mosaic=&navigation_mosaic;
    portal_init(&navigation_portal,&u.portal);
    u.mosaic->playing=1;u.mosaic->time=12.25;
    navigation_audio.playing=1;navigation_audio.sample=&bank.current;
    uint64_t hash=ts_sample_hash(&bank.current);
    TsMasterEqControls eq=navigation_audio.sister.master_eq.controls;
    component(TS_THEME_MOSAIC);assert(u.mosaic_open);
    component(TS_THEME_MOSAIC);assert(u.mosaic_open); /* Repeated selection never toggles off. */
    component(TS_THEME_CANVAS);assert(!u.mosaic_open && !u.tracker_open);
    for(int g=TS_THEME_SISTER;g<=TS_THEME_PRISM;++g) {
        component(g);assert(sister.model.visible && sister.model.fx_page==g-TS_THEME_SISTER);
    }
    component(TS_THEME_TRACKER);assert(u.tracker_open && u.tracker_embedded_frame && !sister.model.visible);
    component(TS_THEME_EQ);assert(eq_editor.visible && !u.master_eq_open && ts_ui_master_eq_visible(eq_editor.model));eq_editor_hide();
    component(TS_THEME_ARP);assert(u.keyboard_sequence_open && ts_ui_keyboard_sequence_visible(&u));
    component(TS_THEME_CANVAS);assert(!u.keyboard_sequence_open);
    component(TS_THEME_ROUTER);assert(matrix_window.visible && !matrix_window.compressor_open);
    component(TS_THEME_SPATIAL);assert(spatial_window.visible);
    component(TS_THEME_HEALTH);assert(ts_health.visible);
    component(TS_THEME_TRANSPORT);assert(performance_transport.visible);
    component(TS_THEME_BROWSER);assert(u.config_open);
    component(TS_THEME_PORTAL);assert(u.portal.open && !u.config_open && u.portal.source);
    component(TS_THEME_MIDI);assert(u.midi_learn_active && !u.portal.open);
    component(TS_THEME_CANVAS);assert(!u.midi_learn_active);
    /* Pending configuration or EQ edits cannot be silently discarded. */
    begin_config(&u);++u.config.voice_attack_ms;
    component(TS_THEME_MOSAIC);assert(u.config_open && !u.mosaic_open);
    cancel_config(&u);u.canvas_eq_open=u.master_eq_open=1;
    component(TS_THEME_MOSAIC);assert(u.canvas_eq_open && !u.mosaic_open);
    u.canvas_eq_open=u.master_eq_open=0;
    u.fm_open=1;component(TS_THEME_MOSAIC);assert(u.mosaic_open && !u.fm_open && navigation_mosaic.fm_parked);
    assert(u.mosaic->playing && u.mosaic->time==12.25 && navigation_audio.playing);
    assert(ts_sample_hash(&bank.current)==hash && !memcmp(&eq,&navigation_audio.sister.master_eq.controls,sizeof(eq)));
    component(TS_THEME_CANVAS);
    /* An event edit must expose its existing choice dialog when leaving Portal. */
    navigation_audio.playing=0;navigation_audio.sample=NULL;
    TsMosaicSource *source=ts_mosaic_source(u.mosaic,&bank.current,error,sizeof(error));assert(source);
    TsMosaicEvent *event=ts_mosaic_add(u.mosaic,source,0,0);assert(event);
    assert(mosaic_enter(0,&navigation_audio,&u,&bank,&navigation_mosaic,event->id));
    assert(ts_instrument_apply_smear(&bank,.4f,error,sizeof(error)));
    u.portal.open=1;
    component(TS_THEME_MOSAIC);assert(u.mosaic_edit_choice && !u.portal.open && navigation_mosaic.active==event->id);
    u.mosaic_edit_choice=0;assert(ts_instrument_undo(&bank,error,sizeof(error)));
    assert(mosaic_leave(0,&navigation_audio,&u,&bank,&navigation_mosaic));
    ts_tapehead_close();if(embedded_host.texture)SDL_DestroyTexture(embedded_host.texture);memset(&embedded_host,0,sizeof(embedded_host));
    matrix_close();spatial_window_close();ts_audio_health_close();performance_close();
    SDL_DestroyTexture(sister.texture);SDL_DestroyRenderer(sister.renderer);SDL_DestroyWindow(sister.window);memset(&sister,0,sizeof(sister));
    portal_free(&navigation_portal);mosaic_controller_free(&navigation_mosaic);ts_mosaic_free(u.mosaic);u.mosaic=NULL;
    ts_sample_pages_free(&navigation_pages);ts_sister_runtime_free(&navigation_audio.sister);
    ts_performance_free(&navigation_audio.performance);ts_performance_free(&navigation_audio.tile_launchers);
}
static SDL_Event scaled_pointer(SDL_Renderer *renderer,Uint32 id,Uint32 type,int x,int y)
{
    SDL_Event e;SDL_zero(e);e.type=type;int px,py;SDL_RenderLogicalToWindow(renderer,(float)x,(float)y,&px,&py);
    if(type==SDL_MOUSEMOTION){e.motion.windowID=id;e.motion.x=px;e.motion.y=py;}
    else if(type==SDL_MOUSEWHEEL){e.wheel.windowID=id;e.wheel.y=1;
#if SDL_VERSION_ATLEAST(2,26,0)
        e.wheel.mouseX=px;e.wheel.mouseY=py;
#endif
    } else {e.button.windowID=id;e.button.x=px;e.button.y=py;e.button.button=SDL_BUTTON_LEFT;}
    SDL_FlushEvent(type);assert(SDL_PushEvent(&e)==1);
    assert(SDL_PeepEvents(&e,1,SDL_GETEVENT,type,type)==1);return e;
}
static void scaled_windows(void)
{
    static AudioState idle;idle.output_rate=48000;
    palette_window_show(&u);offline_show(&u,&idle);
    const int sizes[][2]={{1280,720},{1920,1080},{1366,768}};
    for(unsigned i=0;i<sizeof(sizes)/sizeof(*sizes);++i) {
        SDL_RestoreWindow(palette_window.window);SDL_SetWindowSize(palette_window.window,sizes[i][0],sizes[i][1]);
        SDL_RenderSetLogicalSize(palette_window.renderer,PALETTE_W,PALETTE_H);
        SDL_Event e=scaled_pointer(palette_window.renderer,palette_window.id,SDL_MOUSEBUTTONDOWN,355,410);
        assert(palette_window_event(&e,host,&u,&sister) && palette_window.hex_focus);
        for(int kind=0;kind<3;++kind) {
            e=scaled_pointer(palette_window.renderer,palette_window.id,
                kind==0?SDL_MOUSEBUTTONDOWN:kind==1?SDL_MOUSEMOTION:SDL_MOUSEWHEEL,200,300);
            int x,y;ts_window_logical_pointer(palette_window.renderer,&e,&x,&y);
#if SDL_VERSION_ATLEAST(2,26,0)
            assert(abs(x-200)<=1 && abs(y-300)<=1);
#else
            if(kind!=2)assert(abs(x-200)<=1 && abs(y-300)<=1);
#endif
        }
        SDL_RestoreWindow(offline_ui.window);SDL_SetWindowSize(offline_ui.window,sizes[i][0],sizes[i][1]);
        SDL_RenderSetLogicalSize(offline_ui.renderer,OFFLINE_W,OFFLINE_H);
        e=scaled_pointer(offline_ui.renderer,offline_ui.id,SDL_MOUSEBUTTONDOWN,400,150);
        assert(offline_event(&e,host,&u) && offline_ui.field==2);
        e=scaled_pointer(offline_ui.renderer,offline_ui.id,SDL_MOUSEBUTTONDOWN,150,150);
        assert(offline_event(&e,host,&u) && offline_ui.field==1);
    }
    assert(ts_audio_health_show(&u));
    Uint32 flags=SDL_GetWindowFlags(ts_health.window);
    assert((flags&SDL_WINDOW_ALWAYS_ON_TOP) && !(flags&(SDL_WINDOW_MAXIMIZED|SDL_WINDOW_FULLSCREEN|SDL_WINDOW_BORDERLESS)));
    ts_audio_health_close();offline_close();palette_window_hide(&u,0);
}
static void screenshots(void)
{
    char path[100],error[160];assert(ts_instrument_generate(&bank,TS_GENERATOR_METALLIC,777,error,sizeof(error)));
    for(int i=0;i<8;++i){ts_palette_preset(&u.palette,i);ts_ui_render(&fb,&u,&bank);snprintf(path,sizeof(path),"palette-canvas-%d.bmp",i);snapshot(path,fb.pixels,640,400);
        sister.model.fx_page=1;ts_sister_ui_render(&fb,&sister.model,&u.palette);snprintf(path,sizeof(path),"palette-pedals-%d.bmp",i);snapshot(path,fb.pixels,640,400);
        matrix_window.palette=u.palette;matrix_window.pixels=calloc(MATRIX_W*MATRIX_H,4);assert(matrix_window.pixels);
        static AudioState a;static TsSamplePages pages;ts_matrix_default(&matrix_window.controls);matrix_window.controls.enabled=1;matrix_window.outputs=4;matrix_window.inputs=2;matrix_window.processors=0xffffffff;
        assert(ts_sample_pages_init(&pages,error,sizeof(error)));mx_rows(&pages,&bank);matrix_window.selected=0;
        mx_paint(&a,&pages,&bank);snprintf(path,sizeof(path),"palette-router-%d.bmp",i);snapshot(path,matrix_window.pixels,MATRIX_W,MATRIX_H);free(matrix_window.pixels);matrix_window.pixels=NULL;ts_sample_pages_free(&pages);
    }
    ts_palette_preset(&u.palette,1);palette_window.page=2;palette_window.group=TS_THEME_PEDALBOARD;palette_window.role=TS_COLOR_DATA6;
    pw_hex(&u.palette);pw_paint(&u);snapshot("palette-editor.bmp",palette_window.pixels,PALETTE_W,PALETTE_H);
    palette_window.page=1;pw_paint(&u);snapshot("palette-readability.bmp",palette_window.pixels,PALETTE_W,PALETTE_H);
}
int main(int argc,char **argv)
{
    SDL_SetMainReady();SDL_setenv("SDL_VIDEODRIVER","dummy",1);assert(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER));
    host=SDL_CreateWindow("Palette fixture",0,0,640,400,0);assert(host);
    ts_ui_init(&u);ts_instrument_init(&bank);ts_sister_ui_model_init(&sister.model,&u.config);
    slider_tracks();
    TsPalette original=u.palette;u.config_open=1;begin_palette(&u);
    assert(palette_window.visible&&!u.palette_open&&!u.config_open&&!ui_dialog_open(&u));
    click(205,58);assert(u.palette.theme.preset==1); /* Soft */
    click(30,566);assert(!memcmp(&u.palette,&original,sizeof(original))); /* Undo */
    click(110,566);assert(u.palette.theme.preset==1); /* Redo */
    click(210,566);assert(!memcmp(&u.palette,&original,sizeof(original))); /* Before */
    click(210,566);assert(u.palette.theme.preset==1);
    click(495,123);click(40,202);assert(palette_window.group==TS_THEME_PEDALBOARD&&!palette_window.follow);
    hex("102030");assert(u.palette.theme.overrides[TS_THEME_PEDALBOARD][TS_COLOR_DATA1]==0xff102030);
    click(80,123);hex("abcdef");assert(u.palette.theme.overrides[0][TS_COLOR_BACKGROUND]==0xffabcdef);
    click(333,440);assert(u.palette.theme.overrides[0][TS_COLOR_BACKGROUND]!=0xffabcdef);
    key(SDLK_z,KMOD_CTRL);assert(u.palette.theme.overrides[0][TS_COLOR_BACKGROUND]==0xffabcdef); /* whole drag is one history step */
    click(590,566);assert(palette_window.page==3);hex("aabbcc");assert(u.palette.colors[TS_PALETTE_PATTERN_TEXT]==0xffaabbcc);
    click(400,18);assert(palette_window.follow);u.tracker_open=1;pw_follow(host,&u,&sister,SDL_GetWindowID(host));assert(palette_window.group==TS_THEME_TRACKER);
    SDL_Event outside;SDL_zero(outside);outside.type=SDL_MOUSEBUTTONDOWN;outside.button.windowID=SDL_GetWindowID(host);
    assert(!palette_window_event(&outside,host,&u,&sister)); /* modeless event ownership */
    TsPalette edited=u.palette;click(210,566);palette_window_hide(&u,0);assert(!memcmp(&u.palette,&edited,sizeof(edited))); /* close Before keeps edited */
    palette_window_show(&u);click(360,566);assert(!memcmp(&u.palette,&edited,sizeof(edited)));
    char err[160],saved_path[TS_BROWSER_PATH_MAX];TsPalette loaded;
    click(220,599);assert(palette_window.browser.mode==TS_BROWSER_TRACKER_PALETTE_EXPORT);
    key(SDLK_a,KMOD_CTRL);SDL_Event name;SDL_zero(name);name.type=SDL_TEXTINPUT;name.text.windowID=palette_window.id;
    strcpy(name.text.text,"Palette Window Fixture.pal");assert(palette_window_event(&name,host,&u,&sister));
    assert(ts_browser_destination_path(&palette_window.browser,saved_path,sizeof(saved_path)));remove(saved_path);
    click(40,590);if(palette_window.browser.mode!=TS_BROWSER_CLOSED)fprintf(stderr,"Palette file action: %s\n",palette_window.browser.message);assert(palette_window.browser.mode==TS_BROWSER_CLOSED);
    assert(ts_palette_load(&loaded,saved_path,err,sizeof(err)));assert(!memcmp(&loaded,&edited,sizeof(loaded)));
    click(220,599);snprintf(palette_window.browser.filename,sizeof(palette_window.browser.filename),"Palette Window Fixture.pal");
    click(40,590);assert(palette_window.browser.overwrite_armed);click(40,590);if(palette_window.browser.mode!=TS_BROWSER_CLOSED)fprintf(stderr,"Palette file action: %s\n",palette_window.browser.message);assert(palette_window.browser.mode==TS_BROWSER_CLOSED);
    click(205,58);assert(u.palette.theme.preset==1);
    click(40,599);TsBrowser *browser=&palette_window.browser;int file=-1;
    for(int i=0;i<browser->entry_count;++i)if(!strcmp(browser->entries[i].name,"Palette Window Fixture.pal"))file=i;
    assert(file>=0);ts_browser_select(browser,file);click(40,590);assert(!memcmp(&u.palette,&edited,sizeof(edited)));remove(saved_path);
    SDL_setenv("TAPESISTER_PALETTE","palette-shared-fixture.pal",1);remove("palette-shared-fixture.pal");
    assert(shared_palette_path(&u,saved_path,sizeof(saved_path))&&!strcmp(saved_path,"palette-shared-fixture.pal"));
    click(360,599);assert(ts_palette_load(&loaded,"palette-shared-fixture.pal",err,sizeof(err)));assert(!memcmp(&loaded,&edited,sizeof(loaded)));
    click(360,599);assert(palette_window.overwrite_shared);click(360,599);assert(!palette_window.overwrite_shared);remove("palette-shared-fixture.pal");
    palette_window_hide(&u,0);SDL_Event shortcut;SDL_zero(shortcut);shortcut.type=SDL_KEYDOWN;shortcut.key.windowID=SDL_GetWindowID(host);shortcut.key.keysym.sym=SDLK_p;
    shortcut.key.keysym.mod=KMOD_LCTRL|KMOD_LSHIFT;assert(!palette_window_event(&shortcut,host,&u,&sister)); /* CDP shortcut stays available */
    shortcut.key.keysym.mod=KMOD_LCTRL|KMOD_LALT;assert(palette_window_event(&shortcut,host,&u,&sister));assert(palette_window.visible);
    /* Native application hook changes pixels, not saved tracker preferences. */
    TsTapeHeadHost native={.window=host};assert(ts_tapehead_init(&native,48000,err,sizeof(err)));
    static TsSamplePages native_pages;assert(ts_sample_pages_init(&native_pages,err,sizeof(err)));
    assert(ts_tapehead_sync(&native_pages,&bank,48000,err,sizeof(err)));
    extern void tapeheadEmbeddedPaletteCurrent(uint8_t*);uint8_t native_before[62],native_after[62];
    tapeheadEmbeddedPaletteCurrent(native_before);ts_palette_preset(&u.palette,7);ts_tapehead_theme_apply(&u.palette);
    tapeheadEmbeddedPaletteCurrent(native_after);assert(!memcmp(native_before,native_after,62));
    ts_tapehead_service(1);const uint32_t *pixels=ts_tapehead_frame();assert(pixels);
    size_t background=0;for(int i=290*632;i<632*400;++i)if((pixels[i]&0xffffff)==0x100b19)++background;assert(background>30000);
    if(argc>1){snapshot("palette-tracker-sister.bmp",pixels,632,400);u.tracker_open=0;screenshots();}
    ts_tapehead_theme_apply(&original);tapeheadEmbeddedPaletteCurrent(native_after);assert(!memcmp(native_before,native_after,62));
    ts_tapehead_close();ts_sample_pages_free(&native_pages);navigation();scaled_windows();palette_window_close();SDL_DestroyWindow(host);ts_instrument_free(&bank);SDL_Quit();
    puts("Floating palette event ownership, editing, history and native tracker passed");return 0;
}
