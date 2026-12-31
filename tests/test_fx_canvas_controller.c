#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#ifdef NDEBUG
#undef NDEBUG
#endif
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <assert.h>
/* Record native notifications without opening an interactive Windows dialog
   on the headless regression runner. The production call is unchanged. */
static int notice_count;
static char notice_text[256];
static int test_fx_notice(Uint32 flags,const char *title,const char *message,SDL_Window *window)
{
    (void)flags;(void)title;(void)window;++notice_count;
    SDL_strlcpy(notice_text,message,sizeof(notice_text));return 0;
}
#define SDL_ShowSimpleMessageBox test_fx_notice
static int consolidate_choice,consolidate_dialogs,consolidate_dialog_result;
static SDL_Window *consolidate_parent;
static int test_fx_choice(const SDL_MessageBoxData *dialog,int *choice)
{
    assert(!strcmp(dialog->title,"Consolidate effects") && dialog->numbuttons==3);
    int cancel=0,board=0,meta=0;
    for(int i=0;i<dialog->numbuttons;++i) {
        const SDL_MessageBoxButtonData *button=&dialog->buttons[i];
        if(button->buttonid==0)cancel=!strcmp(button->text,"Cancel") && (button->flags&SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT);
        if(button->buttonid==1)board=!strcmp(button->text,"Pedalboard") && (button->flags&SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT);
        if(button->buttonid==2)meta=!strcmp(button->text,"Meta FX");
    }
    assert(cancel && board && meta);++consolidate_dialogs;consolidate_parent=dialog->window;
    *choice=consolidate_choice;return consolidate_dialog_result;
}
#define SDL_ShowMessageBox test_fx_choice
#define main tapesister_application_main
#define TS_TEST_ROUTING_GRID
#include "../src/main_sdl.c"
#undef main
#undef SDL_ShowSimpleMessageBox
#undef SDL_ShowMessageBox
#include <assert.h>
static AudioState audio;
static TsUiState ui;
static TsInstrument bank;
static TsSamplePages pages;
static SDL_Window *main_window;
#include "test_matrix_snapshot.inc"
static int event(SDL_Event *e)
{return matrix_event(e,main_window,0,&audio,&ui,&pages,&bank);}
static void pointer(Uint32 type,int x,int y,int button,int clicks)
{
    int width,height;SDL_GetWindowSize(matrix_window.window,&width,&height);
    SDL_Event e;SDL_zero(e);e.type=type;
    if(type==SDL_MOUSEMOTION){e.motion.windowID=matrix_window.id;e.motion.x=x*width/MATRIX_W;e.motion.y=y*height/MATRIX_H;e.motion.state=SDL_BUTTON_LMASK;}
    else {e.button.windowID=matrix_window.id;e.button.x=x*width/MATRIX_W;e.button.y=y*height/MATRIX_H;e.button.button=button;e.button.clicks=clicks;}
    assert(event(&e));
}
static void click(int x,int y,int count)
{pointer(SDL_MOUSEBUTTONDOWN,x,y,SDL_BUTTON_LEFT,count);pointer(SDL_MOUSEBUTTONUP,x,y,SDL_BUTTON_LEFT,count);}
static void edit_wheel(int x,int y,int delta,int mods);
static void toolbar_click(int tool)
{TsUiRect r=fx_toolbar_rect(tool);click(r.x+r.w/2,r.y+r.h/2,1);}
static void key(SDL_Keycode sym,int mod)
{SDL_Event e;SDL_zero(e);e.type=SDL_KEYDOWN;e.key.windowID=fx_canvas.properties?fx_properties_window.id:matrix_window.visible?matrix_window.id:SDL_GetWindowID(main_window);e.key.keysym.sym=sym;e.key.keysym.mod=mod;assert(event(&e));}
static void context_action(int action)
{
    assert(fx_canvas.popup==FX_CONTEXT_MENU);FxContextItem items[FX_CONTEXT_CAPACITY];int count=fx_context_items(items),at=-1;
    for(int i=0;i<count;++i)if(items[i].action==action){assert(items[i].enabled);at=i;break;}
    assert(at>=0);click(fx_canvas.popup_x+40,fx_canvas.popup_y+32+at*FX_CONTEXT_ROW+14,1);
}
static FxCanvasNode *node(int row)
{for(int i=0;i<fx_canvas.count;++i)if(fx_canvas.node[i].row.kind==2 && fx_canvas.node[i].row.index==row)return &fx_canvas.node[i];return NULL;}
static FxCanvasNode *instance(uint32_t id)
{for(int i=0;i<fx_canvas.count;++i)if(fx_canvas.node[i].row.kind==4 && fx_canvas.node[i].row.tile==id)return &fx_canvas.node[i];return NULL;}
static SDL_Surface *rendered_frame(void)
{
    MatrixWindow *w=&matrix_window;w->palette=ui.palette;
    mx_draw_frame(&audio,&pages,&bank,&ui);
    int width,height;assert(SDL_GetRendererOutputSize(w->renderer,&width,&height)==0);
    SDL_Surface *surface=SDL_CreateRGBSurfaceWithFormat(0,width,height,32,SDL_PIXELFORMAT_ARGB8888);
    assert(surface && SDL_RenderReadPixels(w->renderer,NULL,surface->format->format,surface->pixels,surface->pitch)==0);
    return surface;
}
static void screenshot(const char *path)
{
    SDL_Surface *frame=rendered_frame();
    assert(!SDL_SaveBMP(frame,path));SDL_FreeSurface(frame);
}
/* Check the 5 x 7 letter from pixels actually presented by SDL, including
   the compact canvas title and the inspector's larger section heading. */
static void check_letter(SDL_Surface *frame,int x,int y,char letter,int scale,uint32_t ink)
{
    FxFontMetrics f=fx_font(scale);
    const char *bits=ts_ui_glyph(letter);
    for(int r=0;r<7;++r)for(int c=0;c<5;++c) {
        assert(f.rows[r+1]>f.rows[r] && f.columns[c+1]>f.columns[c]);
        int px=mx_px(x)+(f.columns[c]+f.columns[c+1]-1)/2;
        int py=mx_py(y)+(f.rows[r]+f.rows[r+1]-1)/2;
        assert(px>=0 && px<frame->w && py>=0 && py<frame->h);
        const uint32_t *row=(const uint32_t *)((const char *)frame->pixels+py*frame->pitch);
        assert(((row[px]&0xffffff)==(ink&0xffffff))==(bits[r*5+c]=='1'));
    }
}
static void laptop_legibility(const char *dir,uint32_t effect_id)
{
    MatrixWindow *w=&matrix_window;
    static TsMatrixLayout saved;saved=*w->layout;
    int oldw,oldh;SDL_GetWindowSize(w->window,&oldw,&oldh);
    uint32_t old_effect=w->effect_open;
    const int sizes[][2]={{1366,699},{960,630},{1920,1080}};
    for(size_t i=0;i<sizeof(sizes)/sizeof(*sizes);++i) {
        SDL_SetWindowSize(w->window,sizes[i][0],sizes[i][1]);
        w->layout->canvas_zoom=.70f;w->layout->canvas_x=40;w->layout->canvas_y=40;
        w->effect_open=0;fx_clear_selection();
        SDL_Surface *frame=rendered_frame();
        assert(frame->w==w->pixel_w && frame->h==w->pixel_h);
        FxCanvasNode *bus=node(TS_MATRIX_TRACKER);assert(bus);
        check_letter(frame,fx_x(bus->x)+7,fx_y(bus->y)+7,'T',1,FX_TEXT);
        char path[1024];
        if(dir && !i){snprintf(path,sizeof(path),"%s/idle.bmp",dir);assert(!SDL_SaveBMP(frame,path));}
        SDL_FreeSurface(frame);
        w->effect_open=effect_id;fx_select(instance(effect_id),0);
        frame=rendered_frame();
        check_letter(frame,fx_inspector_x(),FX_TOP+9,'E',2,FX_FOCUS);
        if(dir && !i){snprintf(path,sizeof(path),"%s/effect.bmp",dir);assert(!SDL_SaveBMP(frame,path));}
        SDL_FreeSurface(frame);
        int slot=mx_effect_slot();assert(slot>=0);
        float before=w->controls.effect[slot].meta.macro[3];
        click(fx_inspector_x()+fx_inspector_width()-20,FX_INSPECT_FIRST+3*TS_UI_PARAMETER_WRAPPED_HEIGHT+20,1);assert(!w->drag && w->controls.effect[slot].meta.macro[3]>before);
        key(SDLK_z,KMOD_CTRL);assert(w->controls.effect[slot].meta.macro[3]==before);
        fx_view(0,&pages,&bank);frame=rendered_frame();
        assert(w->pixel_w==MATRIX_W && w->pixel_h==MATRIX_H);
        SDL_FreeSurface(frame);fx_view(1,&pages,&bank);
    }
    w->effect_open=old_effect;*w->layout=saved;SDL_SetWindowSize(w->window,oldw,oldh);
    fx_build(&pages,&bank);
    if(instance(old_effect))fx_select(instance(old_effect),0);
}
static void view_codec(void)
{
    static TsMatrixLayout read;
    TsMatrixLayout *l=matrix_window.layout;FILE *f=tmpfile();assert(f && ts_matrix_layout_write(f,l));rewind(f);ts_matrix_layout_default(&read);
    char line[4096];while(fgets(line,sizeof(line),f)){line[strcspn(line,"\r\n")]=0;char *eq=strchr(line,'=');assert(eq);*eq++=0;assert(ts_matrix_layout_read(&read,line,eq)==1);}fclose(f);
    assert(ts_matrix_layout_valid(&read) && !memcmp(l,&read,sizeof(read)));
    assert(ts_matrix_layout_read(&read,"FxCanvas.View","nan,0,1")==-1);
    assert(ts_matrix_layout_read(&read,"FxCanvas.View","0,0,0")==-1);
    assert(ts_matrix_layout_read(&read,"FxCanvas.Node9999","4,1,0,0")==-1);
}
static void orbit_controller(void)
{
    MatrixWindow *w=&matrix_window;
    const char *dir=getenv("TS_FX_PREVIEW");char path[1024];
    toolbar_click(FX_TOOL_ADD);assert(fx_canvas.popup==1);
    if(dir){snprintf(path,sizeof path,"%s/orbit-add.bmp",dir);screenshot(path);}
    click(fx_canvas.popup_x+165,fx_canvas.popup_y+44,1);
    int slot=mx_effect_slot();assert(slot>=0);
    const TsMatrixEffectControls *c=ts_matrix_effect_at(&w->controls,slot);
    assert(c->type==TS_MATRIX_FX_ORBIT && c->orbit.preset==71);
    fx_build(&pages,&bank);FxCanvasNode *n=instance(c->id);assert(n);fx_ensure_visible(n);
    click(fx_x(n->x+fx_node_w(n)*.5f),fx_y(n->y+fx_node_h(n)*.5f),2);
    assert(fx_canvas.orbit==c->id && orb_ui.page==7);
    if(dir){snprintf(path,sizeof path,"%s/orbit.bmp",dir);screenshot(path);}
    key(SDLK_8,0);key(SDLK_5,0);key(SDLK_RETURN,0);
    assert(fx_orbit_card()->orbit.preset==85 && fx_orbit_card()->mix==0);
    click(1180,654,1);assert(fx_orbit_card()->orbit.morph==1);
    click(602,244,1);assert(fabsf(fx_orbit_card()->orbit.b[0]-.5f)<.02f && fx_orbit_card()->mix==0);
    click(815,654,1);assert(fabsf(fx_orbit_card()->orbit.morph-.5f)<.02f);
    click(434,131,1);assert(fx_orbit_card()->orbit.preset==5);
    click(1090,714,1);click(855,714,1);
    assert(fx_orbit_card()->orbit.sync && fx_orbit_card()->orbit.hold==TS_ORB_FREEZE_A);
    if(dir){snprintf(path,sizeof path,"%s/orbit-dual.bmp",dir);screenshot(path);}
    click(331,751,1);click(140,487,1);assert(fx_orbit_card()->orbit.preset==97);
    key(SDLK_ESCAPE,0);assert(!fx_canvas.orbit);
    assert(fx_inspector_build() && fx_inspector.count>=13);
    key(SDLK_z,KMOD_CTRL);assert(ts_matrix_effect_at(&w->controls,slot)->orbit.preset==5);
    key(SDLK_y,KMOD_CTRL);assert(ts_matrix_effect_at(&w->controls,slot)->orbit.preset==97);
}
static void new_effect_placement(void)
{
    MatrixWindow *w=&matrix_window;fx_canvas.movement=0;fx_canvas.active_view=0;fx_canvas.meta=0;
    fx_build(&pages,&bank);static TsMatrixLayout saved;saved=*w->layout;
    FxCanvasNode *main=node(TS_MATRIX_MAIN),*eq=node(TS_MATRIX_EQ),*limiter=node(TS_MATRIX_LIMITER);assert(main && eq && limiter);
    TsFxCanvasPosition *p=fx_position(main->row,1);p->x=500;p->y=400;
    p=fx_position(eq->row,1);p->x=760;p->y=400;
    p=fx_position(limiter->row,1);p->x=1020;p->y=400;
    FxCanvasNode *obstacle=node(TS_MATRIX_TRACKER);assert(obstacle);
    p=fx_position(obstacle->row,1);p->x=500;p->y=272;p->scale=3;
    w->layout->canvas_snap=1;fx_build(&pages,&bank);
    for(int pass=0;pass<3;++pass) {
        toolbar_click(FX_TOOL_ADD);assert(fx_canvas.place_x==500 && fx_canvas.place_y==272);
        if(pass==1){fx_popup_open(fx_x(510),fx_y(300));} /* Explicit occupied point. */
        click(fx_canvas.popup_x+40,fx_canvas.popup_y+32+(TS_MATRIX_FX_AUTOPAN-1)*30+10,1);
        uint32_t id=w->effect_open;FxCanvasNode *added=instance(id);assert(added);
        for(int i=0;i<fx_canvas.count;++i) {
            const FxCanvasNode *other=&fx_canvas.node[i];if(other==added)continue;
            assert(added->x+fx_node_w(added)+12<=other->x || other->x+fx_node_w(other)+12<=added->x ||
                   added->y+fx_node_h(added)+12<=other->y || other->y+fx_node_h(other)+12<=added->y);
        }
        assert(fmodf(added->x,FX_GRID)==0 && fmodf(added->y,FX_GRID)==0);
        float x=added->x,y=added->y;MatrixRow row=added->row;
        key(SDLK_z,KMOD_CTRL);fx_build(&pages,&bank);assert(!instance(id));
        key(SDLK_y,KMOD_CTRL);fx_build(&pages,&bank);added=instance(id);
        assert(added && fx_position(row,0)->x==x && fx_position(row,0)->y==y);
        key(SDLK_z,KMOD_CTRL);fx_build(&pages,&bank);
    }
    *w->layout=saved;matrix_history_clear();fx_build(&pages,&bank);
}
static void grouped_text_selection(void)
{
    TsMatrixLayout *l=matrix_window.layout;static TsMatrixLayout saved;saved=*l;matrix_history_clear();
    fx_build(&pages,&bank);FxCanvasNode *n=node(TS_MATRIX_TRACKER);assert(n);MatrixRow row=n->row;
    for(int i=0;i<fx_canvas.count;++i){TsFxCanvasPosition *away=fx_position(fx_canvas.node[i].row,1);assert(away);away->x=-10000;away->y=-10000;}
    TsFxCanvasPosition *position=fx_position(row,1);assert(position);position->x=100;position->y=100;
    l->canvas_zoom=1;l->canvas_x=l->canvas_y=0;l->canvas_snap=0;l->label_count=2;
    l->labels[0]=(TsFxCanvasLabel){.x=100,.y=210,.scale=1,.text="GROUP ONE"};
    l->labels[1]=(TsFxCanvasLabel){.x=100,.y=270,.scale=1,.text="GROUP TWO"};
    fx_build(&pages,&bank);fx_clear_selection();fx_clear_wires();
    for(int i=0;i<l->heading_count;++i)l->headings[i].label.text[0]=0;
    /* Start on empty canvas and include both text boxes and the tracker bus. */
    pointer(SDL_MOUSEBUTTONDOWN,fx_x(80),fx_y(90),SDL_BUTTON_LEFT,1);
    pointer(SDL_MOUSEMOTION,fx_x(430),fx_y(320),0,0);pointer(SDL_MOUSEBUTTONUP,fx_x(430),fx_y(320),SDL_BUTTON_LEFT,1);
    assert(fx_label_chosen(0) && fx_label_chosen(1) && fx_chosen(row));
    int mx=fx_canvas.mouse_x,my=fx_canvas.mouse_y;key(SDLK_g,0);pointer(SDL_MOUSEMOTION,mx+40,my+20,0,0);key(SDLK_RETURN,0);
    assert(l->labels[0].x>130 && l->labels[1].x==l->labels[0].x && fx_position(row,0)->x==l->labels[0].x);
    key(SDLK_z,KMOD_CTRL);assert(l->labels[0].x==100 && l->labels[1].x==100 && fx_position(row,0)->x==100);
    fx_clear_selection();fx_canvas.labels[0]=fx_canvas.labels[1]=1;
    key(SDLK_s,0);pointer(SDL_MOUSEMOTION,fx_canvas.mouse_x+80,fx_canvas.mouse_y,0,0);key(SDLK_ESCAPE,0);
    assert(l->labels[0].scale==1 && l->labels[1].scale==1);
    key(SDLK_DELETE,0);assert(l->label_count==0);key(SDLK_z,KMOD_CTRL);assert(l->label_count==2);
    fx_clear_selection();fx_canvas.labels[0]=1;
    SDL_SetModState(KMOD_CTRL);pointer(SDL_MOUSEBUTTONDOWN,fx_x(80),fx_y(90),SDL_BUTTON_LEFT,1);SDL_SetModState(KMOD_NONE);
    pointer(SDL_MOUSEMOTION,fx_x(430),fx_y(320),0,0);assert(!fx_label_chosen(0) && !fx_label_chosen(1));
    key(SDLK_ESCAPE,0);assert(fx_label_chosen(0) && !fx_label_chosen(1));
    fx_clear_selection();pointer(SDL_MOUSEBUTTONDOWN,fx_x(90),fx_y(200),SDL_BUTTON_LEFT,1);
    pointer(SDL_MOUSEMOTION,fx_x(430),fx_y(250),0,0);assert(fx_label_chosen(0) && !fx_label_chosen(1));
    key(SDLK_ESCAPE,0);assert(matrix_window.visible && !fx_label_chosen(0) && !matrix_window.drag);
    *l=saved;fx_clear_selection();fx_build(&pages,&bank);matrix_history_clear();
    /* Adding a Modulator keeps focus on its card; a deliberate double-click opens it. */
    fx_popup_open(400,250);fx_popup_add(TS_MATRIX_FX_MODULATOR,-1,0,&audio,&ui,&pages,&bank);
    assert(!modulation_window.visible && !matrix_window.effect_open && matrix_window.selection_count==1);
    uint32_t id=(uint32_t)matrix_window.selection[0].tile;FxCanvasNode *added=instance(id);assert(added);
    click(fx_x(added->x)+30,fx_y(added->y)+30,1);assert(!modulation_window.visible);
    click(fx_x(added->x)+30,fx_y(added->y)+30,2);assert(modulation_window.visible && modulation_window.node==id);
    modulation_close();mx_effect_remove(0,&audio,&ui,&pages,&bank,ts_matrix_effect_index(added->row.index));
    *l=saved;fx_clear_selection();fx_build(&pages,&bank);matrix_history_clear();
}
static void text_labels(void)
{
    MatrixWindow *w=&matrix_window;TsMatrixLayout *l=w->layout;
    w->effect_open=w->compressor_open=0;fx_canvas.meta=0;fx_clear_selection();fx_clear_wires();
    l->canvas_zoom=1;l->canvas_x=l->canvas_y=0;l->canvas_snap=0;
    pointer(SDL_MOUSEMOTION,350,300,0,0);int count=l->label_count;
    key(SDLK_t,0);assert(fx_canvas.label_editing && l->label_count==count);
    SDL_Event text;SDL_zero(text);text.type=SDL_TEXTINPUT;text.text.windowID=w->id;
    snprintf(text.text.text,sizeof(text.text.text),"Binah = spring");assert(event(&text));
    key(SDLK_RETURN,KMOD_SHIFT);snprintf(text.text.text,sizeof(text.text.text),"Shared return");assert(event(&text));
    key(SDLK_RETURN,0);assert(!fx_canvas.label_editing && l->label_count==count+1);
    assert(!strcmp(l->labels[count].text,"Binah = spring\nShared return"));view_codec();
    TsFxCanvasLabel before=l->labels[count];
    key(SDLK_z,KMOD_CTRL);assert(l->label_count==count);key(SDLK_y,KMOD_CTRL);assert(l->label_count==count+1);
    fx_canvas.label_selected=count;key(SDLK_F2,0);assert(fx_canvas.label_editing);
    snprintf(text.text.text,sizeof(text.text.text),"Cancelled label");assert(event(&text));key(SDLK_ESCAPE,0);
    assert(!memcmp(&before,&l->labels[count],sizeof(before)));
    fx_canvas.label_selected=count;key(SDLK_F2,0);key(SDLK_a,KMOD_CTRL);
    snprintf(text.text.text,sizeof(text.text.text),"KETER TAIL");assert(event(&text));key(SDLK_RETURN,0);
    assert(!strcmp(l->labels[count].text,"KETER TAIL"));key(SDLK_z,KMOD_CTRL);assert(!memcmp(&before,&l->labels[count],sizeof(before)));
    fx_canvas.label_selected=count;key(SDLK_g,0);pointer(SDL_MOUSEMOTION,390,330,0,0);key(SDLK_RETURN,0);
    assert(l->labels[count].x!=before.x);key(SDLK_z,KMOD_CTRL);assert(l->labels[count].x==before.x);
    fx_canvas.label_selected=count;key(SDLK_s,0);pointer(SDL_MOUSEMOTION,430,330,0,0);key(SDLK_ESCAPE,0);assert(l->labels[count].scale==1);
    fx_canvas.label_selected=count;key(SDLK_DELETE,0);assert(l->label_count==count);key(SDLK_z,KMOD_CTRL);assert(l->label_count==count+1);
    SDL_Surface *frame=rendered_frame();assert(frame);const char *dir=getenv("TS_FX_PREVIEW");
    if(dir){char path[1024];snprintf(path,sizeof(path),"%s/text-labels.bmp",dir);assert(!SDL_SaveBMP(frame,path));}SDL_FreeSurface(frame);
    view_codec();
    fx_canvas.label_selected=count;key(SDLK_a,KMOD_CTRL);assert(fx_canvas.label_selected<0);
    fx_clear_selection();
    for(int i=0;i<fx_canvas.count;++i)if(fx_canvas.node[i].row.kind==4) {
        fx_canvas.label_selected=count;fx_select(&fx_canvas.node[i],0);assert(fx_canvas.label_selected<0);
        key(SDLK_DELETE,0);key(SDLK_n,0);assert(l->label_count==count+1);key(SDLK_z,KMOD_CTRL);break;
    }
    static TsMatrixLayout invalid;ts_matrix_layout_default(&invalid);
    assert(ts_matrix_layout_read(&invalid,"FxCanvas.Label0","nan,0,1,4142")==-1);
    assert(ts_matrix_layout_read(&invalid,"FxCanvas.Label0","0,0,1,00")==-1);
    assert(ts_matrix_layout_read(&invalid,"FxCanvas.Label0","0,0,1,414")==-1);
    assert(ts_matrix_layout_read(&invalid,"FxCanvas.Label1","0,0,1,4142")==-1);
    fx_canvas.label_selected=count;key(SDLK_DELETE,0);assert(l->label_count==count);
}
#include "test_fx_canvas_cache.inc"
#include "test_fx_canvas_headings.inc"
#include "test_fx_canvas_divider.inc"
#include "test_fx_canvas_edit_controls.inc"
#include "test_fx_canvas_drawing.inc"
#include "test_fx_canvas_inspector.inc"
#include "test_fx_canvas_gallery.inc"
static void extended_canvas_controls(void)
{
    MatrixWindow *w=&matrix_window;
    assert(ts_matrix_effect_count(&w->controls)==16);
    uint32_t id=w->controls.next_effect_id;
    toolbar_click(FX_TOOL_ADD);assert(fx_canvas.popup==1);
    click(fx_canvas.popup_x+75,fx_canvas.popup_y+44+30*(TS_MATRIX_FX_SPECTRAL-1),1);
    assert(!fx_canvas.popup && w->canvas && w->effect_open==id);
    fx_build(&pages,&bank);FxCanvasNode *extra=instance(id);
    assert(extra && extra->destination==ts_fx_port(16) && fx_canvas.dest[extra->destination]>=0);
    assert(ts_matrix_effect_at(&w->controls,16)->type==TS_MATRIX_FX_SPECTRAL);
    assert(ts_matrix_effect_count(&audio.sister.matrix.controls)==17);
    mx_draw_frame(&audio,&pages,&bank,&ui);
    assert(fx_inspector_build() && fx_inspector.slot==16);
    float old=mx_effect_value(ts_matrix_effect_at(&w->controls,16),0);
    fx_inspector_set(&fx_inspector.control[0],old>.5f?.1f:.9f,0,0,0,&audio,&ui);
    assert(mx_effect_value(ts_matrix_effect_at(&w->controls,16),0)!=old);
    fx_select(extra,0);key(SDLK_m,0);assert(!ts_matrix_effect_at(&w->controls,16)->enabled);
    key(SDLK_z,KMOD_CTRL);assert(ts_matrix_effect_at(&w->controls,16)->enabled);
    fx_build(&pages,&bank);fx_select(node(TS_MATRIX_MOSAIC),0);
    fx_add_sends(ts_fx_port(16),0,&audio,&ui,&pages,&bank);
    assert(ts_fx_gain(&w->controls,TS_MATRIX_MOSAIC,ts_fx_port(16))==1000);
    fx_build(&pages,&bank);fx_select(instance(id),0);
    fx_add_sends(TS_MATRIX_MAIN,0,&audio,&ui,&pages,&bank);
    assert(ts_fx_gain(&w->controls,ts_fx_port(16),TS_MATRIX_MAIN)==1000);
    toolbar_click(FX_TOOL_ROUTING);assert(w->routing_panel && w->canvas);
    click(fx_inspector_x()+30,FX_ROUTE_Y+FX_ROUTE_STEP+10,1);
    assert(w->controls.rack->card[0].width==-100);
    toolbar_click(FX_TOOL_ROUTING);assert(!w->routing_panel && w->canvas);
    fx_build(&pages,&bank);fx_select(instance(id),0);key(SDLK_DELETE,0);key(SDLK_n,0);
    assert(!w->controls.rack && w->canvas);
    key(SDLK_z,KMOD_CTRL);assert(ts_matrix_effect_count(&w->controls)==17);
    key(SDLK_y,KMOD_CTRL);assert(!w->controls.rack);
    /* Double-click must take the same path as a board created before 17. */
    uint32_t board=w->controls.next_effect_id;
    toolbar_click(FX_TOOL_ADD);assert(fx_canvas.popup==1);
    click(fx_canvas.popup_x+75,fx_canvas.popup_y+44+30*(TS_MATRIX_FX_PEDALBOARD-1),1);
    fx_build(&pages,&bank);
    extra=instance(board);assert(extra);fx_ensure_visible(extra);
    board_request_pending=0;
    click(fx_x(extra->x+fx_node_w(extra)*.5f),fx_y(extra->y+fx_node_h(extra)*.5f),2);
    assert(board_request_pending && board_requested==board && w->canvas);
    board_request_pending=0;
    key(SDLK_z,KMOD_CTRL);assert(!w->controls.rack);
    fx_view(1,&pages,&bank);
}
static void canvas_gestures(uint32_t id)
{
    MatrixWindow *w=&matrix_window;TsMatrixLayout *l=w->layout;l->canvas_snap=0;
    fx_build(&pages,&bank);FxCanvasNode *n=instance(id);assert(n);MatrixRow row=n->row;
    /* Slider release must work even outside its control or graph. */
    fx_select(n,0);w->effect_open=id;int slot=mx_effect_slot();assert(slot>=0);
    click(fx_inspector_x()+60,FX_INSPECT_FIRST+20,1);assert(w->drag==0);float value=w->controls.effect[slot].a;
    pointer(SDL_MOUSEMOTION,1200,500,0,0);assert(w->controls.effect[slot].a==value);
    pointer(SDL_MOUSEBUTTONDOWN,fx_inspector_x()+100,FX_INSPECT_FIRST+20,SDL_BUTTON_LEFT,1);assert(w->drag==FX_DRAG_CONTROL);
    pointer(SDL_MOUSEBUTTONUP,10,10,SDL_BUTTON_LEFT,1);assert(!w->drag);
    value=w->controls.effect[slot].a;pointer(SDL_MOUSEMOTION,1050,500,0,0);assert(w->controls.effect[slot].a==value);
    key(SDLK_m,0);assert(!w->controls.effect[slot].enabled && !audio.sister.matrix.controls.effect[slot].enabled);
    key(SDLK_z,KMOD_CTRL);assert(w->controls.effect[slot].enabled);
    key(SDLK_m,0);key(SDLK_m,0);assert(w->controls.effect[slot].enabled);
    key(SDLK_z,0);assert(l->canvas_zoom>1);key(SDLK_z,KMOD_SHIFT);assert(l->canvas_zoom<=1);
    /* Modal creation is a single undoable placement at the captured world point. */
    int count=0;for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)count+=w->controls.effect[i].id!=0;
    click(45,650,2);assert(fx_canvas.popup);key(SDLK_ESCAPE,0);assert(!fx_canvas.popup && w->visible);
    for(int i=0,used=0;i<TS_MATRIX_EFFECT_CAPACITY;++i){used+=w->controls.effect[i].id!=0;if(i==TS_MATRIX_EFFECT_CAPACITY-1)assert(used==count);}
    click(45,650,2);float px=fx_canvas.place_x,py=fx_canvas.place_y;
    click(fx_canvas.popup_x+55,fx_canvas.popup_y+40,1);assert(!fx_canvas.popup && w->effect_open);
    uint32_t added=w->effect_open;assert(added!=id);fx_build(&pages,&bank);n=instance(added);assert(n);
    TsFxCanvasPosition *pos=fx_position(n->row,0);assert(pos && pos->x==px && pos->y==py);
    key(SDLK_DELETE,0);key(SDLK_n,0);fx_build(&pages,&bank);assert(!instance(added));
    key(SDLK_z,KMOD_CTRL);fx_build(&pages,&bank);assert(instance(added));
    key(SDLK_z,KMOD_CTRL);fx_build(&pages,&bank);assert(!instance(added));
    /* Real marquee gesture, additive Ctrl selection, group drag and cancellation. */
    fx_build(&pages,&bank);n=instance(id);assert(n);pos=fx_position(row,1);assert(pos);pos->x=0;pos->y=0;
    l->canvas_zoom=1;l->canvas_x=50;l->canvas_y=60;fx_build(&pages,&bank);
    click(30,650,1);assert(!w->selection_count);
    pointer(SDL_MOUSEBUTTONDOWN,55,160,SDL_BUTTON_LEFT,1);assert(w->drag==FX_DRAG_BOX);
    pointer(SDL_MOUSEMOTION,300,275,0,0);pointer(SDL_MOUSEBUTTONUP,300,275,SDL_BUTTON_LEFT,1);
    assert(fx_chosen(row));
    n=instance(id);assert(n);float ox=pos->x,oy=pos->y;
    pointer(SDL_MOUSEBUTTONDOWN,fx_x(n->x)+20,fx_y(n->y)+20,SDL_BUTTON_LEFT,1);
    pointer(SDL_MOUSEMOTION,fx_x(n->x)+55,fx_y(n->y)+40,0,0);assert(pos->x!=ox);
    key(SDLK_ESCAPE,0);assert(!w->drag);pos=fx_position(row,0);assert(pos->x==ox && pos->y==oy);
    fx_build(&pages,&bank);n=instance(id);fx_select(n,0);
    FxCanvasNode *other=NULL;for(int i=0;i<fx_canvas.count;++i)if(fx_canvas.node[i].row.kind==4 && fx_canvas.node[i].row.tile!=id){other=&fx_canvas.node[i];break;}
    assert(other);MatrixRow other_row=other->row;TsFxCanvasPosition *op=fx_position(other_row,1);assert(op);op->x=300;op->y=0;
    fx_build(&pages,&bank);other=instance((uint32_t)other_row.tile);SDL_SetModState(KMOD_CTRL);
    click(fx_x(other->x)+20,fx_y(other->y)+20,1);SDL_SetModState(KMOD_NONE);assert(fx_chosen(row) && fx_chosen(other_row));
    fx_build(&pages,&bank);n=instance(id);int nx=fx_x(n->x)+20,ny=fx_y(n->y)+20;
    pointer(SDL_MOUSEBUTTONDOWN,nx,ny,SDL_BUTTON_LEFT,1);pointer(SDL_MOUSEMOTION,nx+35,ny+25,0,0);pointer(SDL_MOUSEBUTTONUP,nx+35,ny+25,SDL_BUTTON_LEFT,1);
    pos=fx_position(row,0);op=fx_position(other_row,0);assert(pos->x==ox+35 && pos->y==oy+25 && op->x==335 && op->y==25);
    key(SDLK_z,KMOD_CTRL);pos=fx_position(row,0);op=fx_position(other_row,0);assert(pos->x==ox && op->x==300);
    /* All four macros are reachable directly from the outer inspector. */
    int meta=-1;for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)if(w->controls.effect[i].type==TS_MATRIX_FX_META && w->controls.effect[i].id){meta=i;break;}
    assert(meta>=0);w->effect_open=w->controls.effect[meta].id;float fourth=w->controls.effect[meta].meta.macro[3];
    click(1200,410,1);assert(w->controls.effect[meta].meta.macro[3]>fourth && !w->drag);
    /* Both visual cable paths share exactly the same hit-test geometry. */
    l->canvas_straight=1;assert(fx_cable(100,200,400,400,0,0,250,300)<.01f);
    assert(fx_cable(100,200,400,400,0,0,250,150)>100);
    toolbar_click(FX_TOOL_CURVES);assert(!l->canvas_straight);
    assert(fx_cable(100,200,400,400,0,0,250,300)<1);
    /* Every available endpoint plus successive additions must fit below 20%. */
    w->input_ports=64;mx_rows(&pages,&bank);fx_build(&pages,&bank);
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)if(!w->controls.effect[i].id)mx_effect_add(0,&audio,&ui,&pages,&bank,TS_SISTER_FX_DELAY);
    extended_canvas_controls();
    w->filter=0;mx_rows(&pages,&bank);fx_build(&pages,&bank);
    key(SDLK_a,KMOD_CTRL);assert(w->selection_count==fx_canvas.count);key(SDLK_z,KMOD_SHIFT);
    assert(l->canvas_zoom<.2f);
    for(int i=0;i<fx_canvas.count;++i){n=&fx_canvas.node[i];assert(fx_x(n->x)>=20 && fx_x(n->x+FX_NODE_W)<=FX_RIGHT);assert(fx_y(n->y)>=FX_TOP && fx_y(n->y+FX_NODE_H)<=FX_BOTTOM);}
    l->canvas_straight=1;view_codec();
    /* Mixed multi-selection removes effects, preserves fixed endpoints, undo restores. */
    key(SDLK_DELETE,0);key(SDLK_n,0);for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)assert(!w->controls.effect[i].id);
    assert(node(TS_MATRIX_MOSAIC));key(SDLK_z,KMOD_CTRL);assert(w->controls.effect[slot].id==id);
    /* Matrix has an independent entry into this same canvas. */
    fx_view(0,&pages,&bank);click(100,65,1);assert(w->canvas);
    assert(TS_MOSAIC_FX_X+TS_MOSAIC_FX_W<=530);
}
static TsStereoFrame through(void *context,int node,TsStereoFrame input)
{
    (void)context;(void)node;
    return input;
}

static float settled_output(void)
{
    TsStereoFrame live[TS_MATRIX_ROWS-TS_MATRIX_NODES]={0};
    live[TS_MATRIX_MOSAIC-TS_MATRIX_NODES]=(TsStereoFrame){.25f,.25f};
    for(int i=0;i<4096;++i) {
        TsSourceRouteMix mix={0};
        ts_matrix_process(&audio.sister.matrix,&mix,live,through,NULL);
    }
    return audio.sister.matrix.output[0].l;
}

static void disconnect_main_prism(void)
{
    MatrixWindow *w=&matrix_window;
    static TsMatrixControls patch,just_one_cable,expected;
    patch=w->controls;
    for(int i=0;i<TS_MATRIX_ROWS;++i) {
        memset(patch.row[i].matrix_gain,0,sizeof(patch.row[i].matrix_gain));
        patch.delayed[i]=0;
    }
    int fx_from=TS_MATRIX_EFFECT_BASE,fx_to=TS_MATRIX_EFFECT_BASE+1;
    assert(patch.effect[0].id && patch.effect[1].id);
    patch.row[fx_from].matrix_gain[fx_to]=730;
    patch.serial_mask=(1u<<TS_MATRIX_MAIN)|(1u<<TS_MATRIX_PRISM);
    patch.main_headroom=TS_MATRIX_HEADROOM_FLOAT;patch.board_insert=1;
    patch.row[TS_MATRIX_PRISM].pan=-20;
    patch.row[TS_MATRIX_MOSAIC].matrix_gain[TS_MATRIX_MAIN]=1000;
    patch.row[TS_MATRIX_MAIN].matrix_gain[TS_MATRIX_PRISM]=1000;
    patch.row[TS_MATRIX_PRISM].matrix_gain[TS_MATRIX_BOARD]=750;
    patch.row[TS_MATRIX_BOARD].matrix_gain[TS_MATRIX_EQ]=900;
    patch.row[TS_MATRIX_EQ].matrix_gain[TS_MATRIX_LIMITER]=1000;
    patch.row[TS_MATRIX_LIMITER].matrix_gain[TS_MATRIX_NODES]=1000;
    assert(ts_matrix_set(&audio.sister.matrix,&patch,48000));
    w->controls=ui.config.matrix=patch;
    assert(settled_output()>.1f);
    w->input_ports=2;mx_rows(&pages,&bank);
    ts_matrix_layout_default(w->layout);
    /* Leave downstream processors in their automatic positions. */
    TsFxCanvasPosition *main_pos=fx_position((MatrixRow){.kind=2,.index=TS_MATRIX_MAIN},1);
    TsFxCanvasPosition *prism_pos=fx_position((MatrixRow){.kind=2,.index=TS_MATRIX_PRISM},1);
    main_pos->x=0;main_pos->y=0;prism_pos->x=400;prism_pos->y=0;
    /* The alternative route must end at a visible port, not behind the inspector. */
    TsFxCanvasPosition *eq_pos=fx_position((MatrixRow){.kind=2,.index=TS_MATRIX_EQ},1);
    eq_pos->x=700;eq_pos->y=120;
    TsFxCanvasPosition *fx_source_pos=fx_position((MatrixRow){.kind=4,.tile=patch.effect[0].id},1);
    TsFxCanvasPosition *fx_target_pos=fx_position((MatrixRow){.kind=4,.tile=patch.effect[1].id},1);
    fx_source_pos->x=0;fx_source_pos->y=240;fx_target_pos->x=400;fx_target_pos->y=240;
    w->layout->canvas_view=1;w->layout->canvas_x=30;w->layout->canvas_y=80;w->layout->canvas_zoom=1;
    fx_build(&pages,&bank);
    int count=fx_canvas.count;
    FxCanvasNode *before=malloc(count*sizeof(*before));assert(before);
    memcpy(before,fx_canvas.node,count*sizeof(*before));
    /* Select modules first, then click their cable and hit Delete twice. */
    key(SDLK_a,KMOD_CTRL);
    click(fx_x(305),fx_y(240+FX_NODE_H*.5f),1);
    assert(fx_canvas.wire>=0 && fx_canvas.source.index==fx_from && fx_canvas.destination==fx_to);
    key(SDLK_DELETE,0);key(SDLK_DELETE,0);
    just_one_cable=patch;just_one_cable.row[fx_from].matrix_gain[fx_to]=0;
    assert(!memcmp(&just_one_cable,&audio.sister.matrix.controls,sizeof(patch)));
    key(SDLK_z,KMOD_CTRL);
    assert(!memcmp(&patch,&audio.sister.matrix.controls,sizeof(patch)));
    for(int alternate=0;alternate<=1;++alternate) {
        if(alternate) {
            /* Patch Main directly to EQ while Main -> Prism still exists. */
            FxCanvasNode *eq=node(TS_MATRIX_EQ);assert(eq);
            pointer(SDL_MOUSEBUTTONDOWN,fx_x(FX_NODE_W),fx_y(FX_NODE_H*.5f),SDL_BUTTON_LEFT,1);
            pointer(SDL_MOUSEBUTTONUP,fx_x(eq->x),fx_y(eq->y+FX_NODE_H*.5f),SDL_BUTTON_LEFT,1);
            patch.row[TS_MATRIX_MAIN].matrix_gain[TS_MATRIX_EQ]=1000;
            assert(!memcmp(&patch,&audio.sister.matrix.controls,sizeof(patch)));
        }
        click(fx_x(305),fx_y(FX_NODE_H*.5f),1);
        assert(fx_canvas.wire>=0 && fx_canvas.source.index==TS_MATRIX_MAIN && fx_canvas.destination==TS_MATRIX_PRISM);
        key(SDLK_DELETE,0);
        expected=patch;
        expected.row[TS_MATRIX_MAIN].matrix_gain[TS_MATRIX_PRISM]=0;
        assert(!memcmp(&expected,&audio.sister.matrix.controls,sizeof(expected)));
        fx_build(&pages,&bank);
        assert(fx_canvas.count==count);
        for(int i=0;i<count;++i) {
            assert(mx_same(before[i].row,fx_canvas.node[i].row));
            assert(before[i].x==fx_canvas.node[i].x && before[i].y==fx_canvas.node[i].y);
        }
        assert(alternate?settled_output()>.1f:settled_output()==0);
        key(SDLK_DELETE,0); /* A second Delete after a disconnect has no module target. */
        assert(!memcmp(&expected,&audio.sister.matrix.controls,sizeof(expected)));
        key(SDLK_z,KMOD_CTRL);
        assert(!memcmp(&patch,&audio.sister.matrix.controls,sizeof(patch)));
    }
    toolbar_click(FX_TOOL_CLEAR);assert(fx_canvas.confirm_clear);
    click(800,458,1);assert(!fx_canvas.confirm_clear);
    for(int i=0;i<TS_MATRIX_ROWS;++i)for(int d=0;d<TS_MATRIX_DESTINATIONS;++d)
        assert(!w->controls.row[i].matrix_gain[d]);
    assert(settled_output()==0);
    assert(w->controls.serial_mask==patch.serial_mask && w->controls.board_insert==patch.board_insert);
    assert(w->controls.main_headroom==patch.main_headroom && w->controls.row[TS_MATRIX_PRISM].pan==-20);
    fx_build(&pages,&bank);
    /* Clearing also exposes explicit, empty track rows. Every old node still exists. */
    for(int i=0;i<count;++i) {
        int j=0;while(j<fx_canvas.count && !mx_same(before[i].row,fx_canvas.node[j].row))++j;
        assert(j<fx_canvas.count && before[i].x==fx_canvas.node[j].x && before[i].y==fx_canvas.node[j].y);
    }
    assert(!memcmp(patch.effect,w->controls.effect,sizeof(patch.effect)));
    view_codec();
    static TsSisterProjectState saved,loaded;
    const char *file="fx-disconnected-project-test.ini";
    char error[256];int present=0;
    ts_sister_project_state_capture(&saved,&audio.sister,1,"unpatched");
    assert(ts_sister_project_state_save_file(&saved,file,error,sizeof(error)));
    assert(ts_sister_project_state_load_file(&loaded,file,48000,&present,error,sizeof(error)) && present);
    assert(!memcmp(loaded.matrix.row,w->controls.row,sizeof(loaded.matrix.row)));
    assert(!memcmp(loaded.matrix.effect,w->controls.effect,sizeof(loaded.matrix.effect)));
    assert(!memcmp(&loaded.matrix_layout,w->layout,sizeof(loaded.matrix_layout)));
    TsSisterRuntime *reopened=malloc(sizeof(*reopened));assert(reopened);
    ts_sister_runtime_init(reopened);
    assert(ts_sister_project_state_apply(&loaded,reopened,NULL));
    assert(!memcmp(reopened->matrix.controls.row,w->controls.row,sizeof(w->controls.row)));
    assert(!memcmp(reopened->matrix.controls.effect,w->controls.effect,sizeof(w->controls.effect)));
    ts_sister_runtime_free(reopened);free(reopened);remove(file);
    key(SDLK_z,KMOD_CTRL);
    assert(!memcmp(&patch,&audio.sister.matrix.controls,sizeof(patch)));
    free(before);
}
static void routing_preferences(void)
{
    static TsConfig loaded;char error[256];const char *path="test-fx-session-preferences.ini";
    snprintf(ui.config.matrix.input_name[0],TS_MATRIX_NAME,"REVERB RETURN");
    snprintf(ui.config.matrix.output_name[0],TS_MATRIX_NAME,"MAIN OUTPUT");
    assert(ts_audio_main_config_write(&ui.config,path,error,sizeof(error)));
    assert(ts_audio_config_load(&loaded,path,error,sizeof(error)));
    assert(loaded.matrix.enabled && !loaded.matrix.effect[0].id);
    assert(!strcmp(loaded.matrix.input_name[0],"REVERB RETURN"));
    /* Also ignore a pre-fix INI containing a live graph on startup. */
    assert(ts_audio_config_save(&ui.config,path,error,sizeof(error)));
    assert(ts_audio_main_config_load(&loaded,path,error,sizeof(error)));
    assert(loaded.matrix.enabled && !loaded.matrix.effect[0].id);
    assert(!strcmp(loaded.matrix.output_name[0],"MAIN OUTPUT"));
    assert(ui.config.matrix.enabled && ui.config.matrix.effect[0].id);
    ts_live_config=&ui.config;remove(path);
}
static void sunvox_browser(const char *dir)
{
    MatrixWindow *w=&matrix_window;w->original_active=0;
    for(int f=0;f<1024;++f) {
        ts_matrix_effects_tick(&audio.sister.matrix_effects);
        for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)ts_matrix_effects_process(&audio.sister.matrix_effects,i,(TsStereoFrame){0},(TsStereoFrame){0},0);
    }
    mx_collect_effects(0,&audio);
    mx_effect_remove(0,&audio,&ui,&pages,&bank,TS_MATRIX_EFFECT_CAPACITY-1);
    mx_effect_add(0,&audio,&ui,&pages,&bank,TS_MATRIX_FX_SUNVOX);
    int slot=svfx_slot();assert(slot>=0 && sunvox_editor.node);
    uint32_t id=w->controls.effect[slot].id;uint64_t original=w->controls.effect[slot].sunvox.patch;
    assert(ts_matrix_connect(&w->controls,TS_MATRIX_MOSAIC,TS_MATRIX_EFFECT_BASE+slot,1000)==1);
    mx_commit_controls(0,&audio,&ui);
    SDL_SetWindowSize(w->window,1366,699);
    SDL_Surface *frame=rendered_frame();SDL_FreeSurface(frame);
    if(dir){char path[1024];snprintf(path,sizeof(path),"%s/sunvox-browser.bmp",dir);screenshot(path);}
    click(60,110,1);assert(sunvox_editor.focus==1);
    SDL_Event text;SDL_zero(text);text.type=SDL_TEXTINPUT;text.text.windowID=w->id;
    snprintf(text.text.text,sizeof(text.text.text),"NR Stereo Swap");assert(event(&text));
    int list[512],nc;const char *categories[32];assert(svfx_catalog(list,categories,&nc)==1);
    click(100,192,1);assert(w->controls.effect[slot].sunvox.patch!=original);
    assert(w->controls.effect[slot].id==id && audio.sister.matrix.controls.row[TS_MATRIX_MOSAIC].matrix_gain[TS_MATRIX_EFFECT_BASE+slot]==1000);
    for(int f=0;f<1024;++f){ts_matrix_effects_tick(&audio.sister.matrix_effects);ts_matrix_effects_process(&audio.sister.matrix_effects,slot,(TsStereoFrame){0},(TsStereoFrame){0},0);}
    mx_collect_effects(0,&audio);
    click(790,210,1);int changed=w->controls.effect[slot].sunvox.value[0];assert(changed>=0);
    key(SDLK_z,KMOD_CTRL);assert(w->controls.effect[slot].sunvox.value[0]==-1);
    key(SDLK_y,KMOD_CTRL);assert(w->controls.effect[slot].sunvox.value[0]==changed);
    pointer(SDL_MOUSEBUTTONDOWN,790,210,SDL_BUTTON_RIGHT,1);pointer(SDL_MOUSEBUTTONUP,790,210,SDL_BUTTON_RIGHT,1);
    assert(w->controls.effect[slot].sunvox.value[0]==-1);
    assert(ts_sunvox_quantum(&w->controls.effect[slot].sunvox)==256);
    click(1110,150,1);assert(ts_sunvox_quantum(&w->controls.effect[slot].sunvox)==1024);
    key(SDLK_z,KMOD_CTRL);assert(ts_sunvox_quantum(&w->controls.effect[slot].sunvox)==256);
    key(SDLK_y,KMOD_CTRL);assert(ts_sunvox_quantum(&w->controls.effect[slot].sunvox)==1024);
    click(1110,150,1);assert(ts_sunvox_quantum(&w->controls.effect[slot].sunvox)==64);
    click(1110,150,1);assert(ts_sunvox_quantum(&w->controls.effect[slot].sunvox)==256);
    click(80,800,1);assert(w->controls.effect[slot].sunvox.held);
    uint64_t previous=w->controls.effect[slot].sunvox.patch;
    int history=w->history_count;
    sunvox_editor.path[0]=0;click(1100,760,1);
    assert(sunvox_files.mode==TS_BROWSER_LOAD_SUNSYNTH);
    assert(w->history_count==history && !strstr(sunvox_editor.status,"cache"));
    key(SDLK_ESCAPE,0);assert(!sunvox_files.mode && sunvox_editor.node==id);
    /* The custom chooser lists modules and folders, not songs or unrelated files. */
    FILE *patch=fopen("browser patch.sunsynth","wb");assert(patch);
    const char bytes[]="SSYN\0\0\0\0STYP\x0a\0\0\0Amplifier\0SNAM\x0f\0\0\0Browser import\0SEND\0\0\0\0";
    assert(fwrite(bytes,1,sizeof(bytes)-1,patch)==sizeof(bytes)-1);fclose(patch);
    patch=fopen("browser-song.sunvox","wb");assert(patch);fclose(patch);
    click(900,760,1);assert(sunvox_files.mode==TS_BROWSER_LOAD_SUNSYNTH);
    int found=-1;
    for(int i=0;i<sunvox_files.entry_count;++i) {
        assert(strcmp(sunvox_files.entries[i].name,"browser-song.sunvox"));
        if(!strcmp(sunvox_files.entries[i].name,"browser patch.sunsynth"))found=i;
    }
    assert(found>=0);ts_browser_select(&sunvox_files,found);
    frame=rendered_frame();SDL_FreeSurface(frame);
    if(dir){char path[1024];snprintf(path,sizeof(path),"%s/sunvox-file-picker.bmp",dir);screenshot(path);}
    key(SDLK_RETURN,0);assert(!sunvox_files.mode);
    assert(!strcmp(ts_sunvox_name(&w->controls.effect[slot].sunvox),"Browser import"));
    assert(w->controls.effect[slot].id==id && w->controls.row[TS_MATRIX_MOSAIC].matrix_gain[TS_MATRIX_EFFECT_BASE+slot]==1000);
    uint64_t imported=w->controls.effect[slot].sunvox.patch;
    for(int f=0;f<1024;++f){ts_matrix_effects_tick(&audio.sister.matrix_effects);ts_matrix_effects_process(&audio.sister.matrix_effects,slot,(TsStereoFrame){0},(TsStereoFrame){0},0);}
    mx_collect_effects(0,&audio);
    key(SDLK_z,KMOD_CTRL);assert(w->controls.effect[slot].sunvox.patch==previous);
    for(int f=0;f<1024;++f){ts_matrix_effects_tick(&audio.sister.matrix_effects);ts_matrix_effects_process(&audio.sister.matrix_effects,slot,(TsStereoFrame){0},(TsStereoFrame){0},0);}
    mx_collect_effects(0,&audio);
    click(60,760,1);assert(sunvox_editor.focus==2);
    assert(!SDL_SetClipboardText("\"browser patch.sunsynth\""));key(SDLK_v,KMOD_CTRL);key(SDLK_RETURN,0);
    assert(w->controls.effect[slot].sunvox.patch==imported);
    snprintf(sunvox_editor.path,sizeof(sunvox_editor.path),"missing-browser-patch.sunsynth");
    click(1100,760,1);assert(strstr(sunvox_editor.status,"not found"));
    assert(w->controls.effect[slot].sunvox.patch==imported && w->controls.effect[slot].id==id);
    remove("browser patch.sunsynth");remove("browser-song.sunvox");
    click(1100,30,1);assert(!sunvox_editor.node && w->canvas);
    fx_build(&pages,&bank);assert(instance(id));
    key(SDLK_F9,0);assert(!w->visible);key(SDLK_F9,0);assert(w->canvas && w->visible);
    w->effect_open=id;fx_select(instance(id),0);click(fx_inspector_x()+36,FX_INSPECT_ACTION+10,1);assert(sunvox_editor.node==id);
    key(SDLK_ESCAPE,0);assert(!sunvox_editor.node && w->visible);
    puts("SunVox factory/file browsers, quoted-path import, failure retention, controls and undo/redo passed.");
}

 #include "test_fx_canvas_patch.inc"
#include "test_fx_canvas_groups.inc"
#include "test_fx_canvas_consolidate.inc"
#include "test_fx_canvas_context.inc"
#include "test_autopan_controller.inc"
#include "test_fx_canvas_history.inc"
#include "test_fx_navigation.inc"

int main(int argc,char **argv)
{
    SDL_SetMainReady();SDL_setenv("SDL_VIDEODRIVER","dummy",1);SDL_setenv("SDL_AUDIODRIVER","dummy",1);
    assert(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER));
    /* Never write the user's real favorites from a controller test. */
    fx_shelf_start("");
    main_window=SDL_CreateWindow("Mosaic",0,0,1280,800,0);assert(main_window);
    ts_ui_init(&ui);ts_instrument_init(&bank);char error[256];assert(ts_sample_pages_init(&pages,error,sizeof(error)));
    TsMosaic *root=ts_mosaic_create();assert(root);
    audio.mosaic=ui.mosaic=pages.mosaic=root;
    ui.mosaic_open=1;ts_sister_runtime_init(&audio.sister);audio.output_rate=48000;audio.output_device_channels=2;
    navigation_keys();
    TsMatrixControls c=audio.sister.matrix.controls;c.enabled=1;
    int rev=ts_matrix_effect_add(&c,TS_SISTER_FX_REVERB),trans=ts_matrix_effect_add(&c,TS_SISTER_FX_TRANSIENT),
        grain=ts_matrix_effect_add(&c,TS_SISTER_FX_GRAIN),dist=ts_matrix_effect_add(&c,TS_SISTER_FX_DISTORTION),
        meta=ts_matrix_effect_add(&c,TS_MATRIX_FX_META),comp=ts_matrix_effect_add(&c,TS_MATRIX_FX_COMPRESSOR);
    assert(comp>=0);snprintf(c.effect[meta].meta.name,32,"ELECTRICAL MASS");
    memset(c.row[TS_MATRIX_MOSAIC].matrix_gain,0,sizeof(c.row[0].matrix_gain));
    c.row[TS_MATRIX_MOSAIC].matrix_gain[TS_MATRIX_EFFECT_BASE+rev]=710;
    c.row[TS_MATRIX_MOSAIC].matrix_gain[TS_MATRIX_EFFECT_BASE+grain]=710;
    c.row[TS_MATRIX_EFFECT_BASE+rev].matrix_gain[TS_MATRIX_EFFECT_BASE+trans]=1000;
    c.row[TS_MATRIX_EFFECT_BASE+trans].matrix_gain[TS_MATRIX_EFFECT_BASE+meta]=1000;
    c.row[TS_MATRIX_EFFECT_BASE+grain].matrix_gain[TS_MATRIX_EFFECT_BASE+dist]=1000;
    c.row[TS_MATRIX_EFFECT_BASE+dist].matrix_gain[TS_MATRIX_EFFECT_BASE+meta]=1000;
    c.row[TS_MATRIX_EFFECT_BASE+meta].matrix_gain[TS_MATRIX_MAIN]=1000;
    assert(ts_matrix_effects_restore(&audio.sister.matrix_effects,&c,48000));assert(ts_matrix_set(&audio.sister.matrix,&c,48000));ui.config.matrix=c;
    TsMatrixEffectNode *history=audio.sister.matrix_effects.current[rev];
    key(SDLK_F9,KMOD_SHIFT);assert(matrix_window.visible && matrix_window.canvas);assert(audio.sister.matrix_effects.current[rev]==history);
    if(argc>1 && !strcmp(argv[1],"--orbit")){orbit_controller();goto finish;}
    /* One persistent frame, three source identities and three cable origins. */
    {
        static TsMatrixLayout old_layout;old_layout=*matrix_window.layout;
        atomic_store(&duet.enabled,1);
        mx_rows(&pages,&bank);fx_build(&pages,&bank);
        FxCanvasNode *a=node(TS_MATRIX_TESSA),*b=node(TS_MATRIX_TESSA+1),*d=node(TS_MATRIX_TESSA+2);
        assert(a && b && d && a->at!=b->at && b->at!=d->at);
        assert(fx_position(a->row,0)==fx_position(d->row,0));
        assert(a->x==b->x && a->y==d->y && fx_output_y(a)<fx_output_y(b) && fx_output_y(b)<fx_output_y(d));
        atomic_store(&duet.enabled,0);*matrix_window.layout=old_layout;
        mx_rows(&pages,&bank);fx_build(&pages,&bank);
    }
    /* Focused routing views own transport, but text fields retain Backspace. */
    ui.mosaic->playing=1;ui.mosaic->time=2.5;audio.tracker.running=1;
    key(SDLK_SPACE,0);assert(!ui.mosaic->playing && ui.mosaic->time==2.5 && audio.tracker.running);
    fx_label_begin(-1);assert(fx_canvas.label_editing);
    snprintf(fx_canvas.label_text,sizeof(fx_canvas.label_text),"abcd");
    fx_canvas.label_all=0;fx_canvas.label_cursor=4;
    key(SDLK_BACKSPACE,0);key(SDLK_BACKSPACE,0);key(SDLK_BACKSPACE,KMOD_SHIFT);
    assert(!strcmp(fx_canvas.label_text,"a") && !audio.engine_stopped && audio.tracker.running);
    key(SDLK_ESCAPE,0);assert(!fx_canvas.label_editing && !audio.engine_stopped);
    key(SDLK_BACKSPACE,KMOD_SHIFT);assert(audio.engine_stopped && ui.mosaic->time==0 && audio.tracker.running);
    key(SDLK_SPACE,0);assert(!audio.engine_stopped);
    key(SDLK_F9,0);assert(!matrix_window.visible);key(SDLK_F9,0);assert(matrix_window.visible && matrix_window.canvas);
    matrix_window.rename=0;snprintf(matrix_window.name,sizeof(matrix_window.name),"abc");
    key(SDLK_BACKSPACE,0);key(SDLK_BACKSPACE,KMOD_SHIFT);
    assert(!strcmp(matrix_window.name,"a") && !audio.engine_stopped);
    key(SDLK_ESCAPE,0);assert(matrix_window.rename<0);
    ui.mosaic->time=2.5;ui.mosaic->playing=1;key(SDLK_BACKSPACE,KMOD_SHIFT);
    assert(audio.engine_stopped && ui.mosaic->time==0 && audio.tracker.running);
    key(SDLK_SPACE,0);assert(!audio.engine_stopped);
    ui.mosaic->playing=0;audio.tracker.running=0;
    key(SDLK_F9,0);assert(!matrix_window.visible);
    key(SDLK_F9,KMOD_SHIFT);assert(matrix_window.visible && matrix_window.canvas);
    fx_build(&pages,&bank);fx_fit();assert(node(TS_MATRIX_MOSAIC) && instance(c.effect[meta].id));
    assert(fx_canvas.dest[TS_MATRIX_EFFECT_SC_BASE+rev]==-1);
    assert(fx_canvas.dest[TS_MATRIX_EFFECT_SC_BASE+comp]>=0);
    canvas_cache();
    snapshot_delivery();
    matrix_window.effect_open=c.effect[meta].id;
    for(int i=0;i<fx_canvas.count;++i)if(fx_canvas.node[i].row.kind==4 && fx_canvas.node[i].row.tile==c.effect[meta].id)fx_select(&fx_canvas.node[i],0);
    if(argc==2 && !strcmp(argv[1],"--recall")) {
        click(MATRIX_W-490,MATRIX_H-25,1);
        assert(sp.window && sp.renderer && !sp.run);
        SDL_Event note={0};note.type=SDL_MOUSEBUTTONDOWN;note.button.windowID=sp.id;
        note.button.button=SDL_BUTTON_LEFT;
        unsigned original=sp_current()->p.mask;
        for(int k=0;k<12;k++){
            SDL_Rect q=sp_key(k);
            note.button.x=q.x+q.w/2;note.button.y=q.y+q.h-12;
            assert(spectral_event(&note,main_window,0,&audio,&ui,&bank,&pages));
            assert(sp_current()->p.mask==(original^(1u<<k)) && sp_current()->p.scale==TS_SP_CUSTOM);
            assert(spectral_event(&note,main_window,0,&audio,&ui,&bank,&pages) && sp_current()->p.mask==original);
        }
        sp_current()->p.scale=TS_SP_CUSTOM;sp_current()->p.mask=1;
        note.button.x=60;note.button.y=498;
        assert(spectral_event(&note,main_window,0,&audio,&ui,&bank,&pages) && sp_current()->p.mask==1);
        note.button.x=681;note.button.y=402;
        assert(spectral_event(&note,main_window,0,&audio,&ui,&bank,&pages) && sp_current()->p.mask==original);
        sp_draw(0,0,1);
        const char *preview=getenv("TS_SPECTRAL_PREVIEW");
        if(preview){
            SDL_Surface *view=SDL_CreateRGBSurfaceWithFormat(0,SP_W,SP_H,32,SDL_PIXELFORMAT_ARGB8888);
            assert(view && !SDL_RenderReadPixels(sp.renderer,NULL,view->format->format,view->pixels,view->pitch));
            assert(!SDL_SaveBMP(view,preview));SDL_FreeSurface(view);
        }
        /* Lock the first pad, regenerate the rest, and snapshot a photograph. */
        uint32_t seeds[TS_SP_PADS];
        for(int i=0;i<TS_SP_PADS;i++)seeds[i]=sp.bank.pad[i].p.seed;
        note.button.button=SDL_BUTTON_RIGHT;note.button.x=802;note.button.y=92;
        assert(spectral_event(&note,main_window,0,&audio,&ui,&bank,&pages) && sp_current()->locked);
        note.button.button=SDL_BUTTON_LEFT;note.button.x=850;note.button.y=20;
        assert(spectral_event(&note,main_window,0,&audio,&ui,&bank,&pages));
        for(int i=0;i<TS_SP_PADS;i++)assert((seeds[i]==sp.bank.pad[i].p.seed)==(i==0));
        sp.live.width=48;sp.live.height=24;sp.live.rgb[6]=0xff818181u;
        note.button.x=602;note.button.y=294;
        assert(spectral_event(&note,main_window,0,&audio,&ui,&bank,&pages));
        sp.live.rgb[6]=0;
        assert(sp_input(sp_current())->rgb[6]==0xff818181u);
        SpBank *copy=calloc(1,sizeof *copy);
        FILE *file=tmpfile();assert(file && copy && sp_save_bank(file));rewind(file);
        assert(sp_load_bank(file,copy) && copy->pad[0].locked && copy->pad[0].frozen.rgb[6]==0xff818181u);
        assert(copy->pad[11].p.seed==sp.bank.pad[11].p.seed && !copy->pad[11].frozen.width);
        fclose(file);free(copy);
        int current=bank.selected_slot;sp.bank.length=1;
        assert(sp_to_sample(0,&ui,&bank,&pages));
        TsInstrument *page=ts_sample_pages_page_mut(&pages,&bank,ui.captured_tile_page);
        assert(page && current==bank.selected_slot);
        TsBankSlot *captured=&page->bank[ui.captured_tile_slot];
        assert(captured->occupied && captured->has_loop && captured->sample.frames==48000);
        spectral_close();
        MatrixWindow *w=&matrix_window;
        toolbar_click(FX_TOOL_ADD);
        click(fx_canvas.popup_x+40,fx_canvas.popup_y+32+(TS_MATRIX_FX_RECALL-1)*30+10,1);
        int slot=mx_effect_slot(),destination=TS_MATRIX_EFFECT_BASE+slot;
        assert(slot>=0 && w->controls.effect[slot].type==TS_MATRIX_FX_RECALL);
        mx_effect_paint();
        SDL_Event press={0};press.type=SDL_MOUSEBUTTONDOWN;press.button.button=SDL_BUTTON_LEFT;
        mx_effect_event(&press,0,&audio,&ui,&pages,&bank,290,708,0);
        assert(!w->controls.effect[slot].enabled);
        mx_effect_event(&press,0,&audio,&ui,&pages,&bank,290,708,0);
        assert(w->controls.effect[slot].enabled);
        TsSourceRoute *route=&pages.tracker.lanes[0].output_route;
        *route=(TsSourceRoute){.mode=TS_SOURCE_INHERIT};
        MatrixRow lane={.kind=0,.index=0};
        int index=fx_source_at(lane);assert(index>=0);
        mx_select(index,0);
        fx_connect_selected(destination,0,&audio,&ui,&pages,&bank);
        assert(!route->matrix_enabled && route->mode==TS_SOURCE_INHERIT && route->matrix_gain[destination]==1000);
        assert(fx_visible_gain(lane,destination,&pages,&bank)==1000);
        mx_toggle(0,&audio,&ui,&pages,&bank);
        assert(!route->matrix_enabled && route->mode==TS_SOURCE_INHERIT && !route->matrix_gain[destination]);
        mx_effect_add(0,&audio,&ui,&pages,&bank,TS_MATRIX_FX_SPECTRAL);
        int fxslot=mx_effect_slot();assert(fxslot>=0);
        TsMatrixEffectControls *filter=&w->controls.effect[fxslot];
        assert(filter->type==TS_MATRIX_FX_SPECTRAL && filter->enabled && filter->c==0);
        char label[64];mx_effect_label(label,sizeof label,filter,2);assert(!strcmp(label,"KEY MASK OFF"));
        mx_effect_value_set(filter,2,1);mx_effect_label(label,sizeof label,filter,2);
        assert(!strcmp(label,"KEY MASK ON"));
        sp.filter=1;sp_feed_filter(0,&audio,0);
        assert(audio.sister.matrix_effects.photo_mask==original && audio.sister.matrix_effects.photo_row[6]>.49f);
        toolbar_click(FX_TOOL_ADD);
        click(fx_canvas.popup_x+FX_POPUP_W+40,fx_canvas.popup_y+643,1);
        int listen=mx_effect_slot();assert(listen>=0 && w->controls.effect[listen].type==TS_MATRIX_FX_TESSA_SEND);
        assert(audio.sister.matrix.tessa_send);
        index=fx_source_at(lane);assert(index>=0);mx_select(index,0);
        mx_gain(0,&audio,&ui,&pages,&bank,1000);
        assert(route->mode==TS_SOURCE_INHERIT && !route->matrix_enabled);
        assert(route->matrix_gain[TS_MATRIX_EFFECT_BASE+listen]==1000);
        goto finish;
    }
    if(argc>1)screenshot(argv[1]);
    laptop_legibility(getenv("TS_FX_PREVIEW"),c.effect[meta].id);
    cable_drawing(getenv("TS_FX_PREVIEW"));
    divider_controls(getenv("TS_FX_PREVIEW"),c.effect[meta].id);
    responsive_workspace();
    if(argc>3) {
        static TsFramebuffer fb;ts_ui_render(&fb,&ui,&bank);
        SDL_Surface *s=SDL_CreateRGBSurfaceFrom(fb.pixels,640,400,32,640*4,0xff0000,0xff00,0xff,0);assert(s && !SDL_SaveBMP(s,argv[3]));SDL_FreeSurface(s);
    }
    /* A spatial drag is saved/undoable without replacing a live processor. */
    FxCanvasNode *n=instance(c.effect[meta].id);int x=fx_x(n->x)+20,y=fx_y(n->y)+20;
    int placed=matrix_window.layout->canvas_count;float original_x=n->x;
    pointer(SDL_MOUSEBUTTONDOWN,x,y,SDL_BUTTON_LEFT,1);pointer(SDL_MOUSEMOTION,x+30,y+20,0,0);pointer(SDL_MOUSEBUTTONUP,x+30,y+20,SDL_BUTTON_LEFT,1);
    assert(fx_position(n->row,0)->x!=original_x && audio.sister.matrix_effects.current[rev]==history);
    view_codec();key(SDLK_z,KMOD_CTRL);assert(matrix_window.layout->canvas_count==placed && fx_position(n->row,0)->x==original_x && audio.sister.matrix_effects.current[rev]==history);
    key(SDLK_y,KMOD_CTRL);assert(fx_position(n->row,0)->x!=original_x);fx_build(&pages,&bank);
    n=instance(c.effect[meta].id);click(fx_x(n->x)+20,fx_y(n->y)+20,2);assert(fx_canvas.meta==c.effect[meta].id);
    float before=matrix_window.controls.effect[meta].meta.macro[0];click(230,744,1);
    assert(matrix_window.controls.effect[meta].meta.macro[0]>before && audio.sister.matrix_effects.current[rev]==history);
    if(argc>2)screenshot(argv[2]);key(SDLK_ESCAPE,0);assert(!fx_canvas.meta && matrix_window.visible);
    /* A cable gesture changes the SAME graph viewed by F9. */
    fx_build(&pages,&bank);FxCanvasNode *source=node(TS_MATRIX_MOSAIC),*target=instance(c.effect[comp].id);assert(source && target);
    int sx=fx_x(source->x+FX_NODE_W),sy=fx_y(source->y+FX_NODE_H*.5f),tx=fx_x(target->x),ty=fx_y(target->y+FX_NODE_H*.5f);
    pointer(SDL_MOUSEBUTTONDOWN,sx,sy,SDL_BUTTON_LEFT,1);assert(matrix_window.drag==FX_DRAG_WIRE);
    pointer(SDL_MOUSEBUTTONUP,tx,ty,SDL_BUTTON_LEFT,1);
    assert(audio.sister.matrix.controls.row[TS_MATRIX_MOSAIC].matrix_gain[TS_MATRIX_EFFECT_BASE+comp]==1000);
    key(SDLK_z,KMOD_CTRL);
    SDL_Surface *undone=rendered_frame();
    assert(fx_canvas.wire<0 && !audio.sister.matrix.controls.row[TS_MATRIX_MOSAIC].matrix_gain[TS_MATRIX_EFFECT_BASE+comp]);
    SDL_FreeSurface(undone);key(SDLK_y,KMOD_CTRL);
    fx_clear_wires();fx_select_wire(source->row,TS_MATRIX_EFFECT_BASE+comp,0);
    key(SDLK_DELETE,0);assert(!audio.sister.matrix.controls.row[TS_MATRIX_MOSAIC].matrix_gain[TS_MATRIX_EFFECT_BASE+comp]);
    key(SDLK_z,KMOD_CTRL);assert(audio.sister.matrix.controls.row[TS_MATRIX_MOSAIC].matrix_gain[TS_MATRIX_EFFECT_BASE+comp]==1000);
    /* A self-loop is rejected by the shared validator, not silently delayed. */
    fx_build(&pages,&bank);FxCanvasNode *rn=instance(c.effect[rev].id);assert(rn);
    pointer(SDL_MOUSEBUTTONDOWN,fx_x(rn->x+FX_NODE_W),fx_y(rn->y+FX_NODE_H*.5f),SDL_BUTTON_LEFT,1);
    pointer(SDL_MOUSEBUTTONUP,fx_x(rn->x),fx_y(rn->y+FX_NODE_H*.5f),SDL_BUTTON_LEFT,1);
    assert(!audio.sister.matrix.controls.row[TS_MATRIX_EFFECT_BASE+rev].matrix_gain[TS_MATRIX_EFFECT_BASE+rev]);
    key(SDLK_F9,0);assert(!matrix_window.visible);
    assert(matrix_window.controls.row[TS_MATRIX_MOSAIC].matrix_gain[TS_MATRIX_EFFECT_BASE+comp]==1000);
    key(SDLK_F9,KMOD_SHIFT);assert(matrix_window.canvas && audio.sister.matrix_effects.current[rev]==history);
    fx_canvas.wire=-1;float zoom=matrix_window.layout->canvas_zoom;
    SDL_Event wheel;SDL_zero(wheel);wheel.type=SDL_MOUSEWHEEL;wheel.wheel.windowID=matrix_window.id;wheel.wheel.y=1;
#if SDL_VERSION_ATLEAST(2,26,0)
    wheel.wheel.mouseX=800;wheel.wheel.mouseY=400;
#else
    SDL_WarpMouseInWindow(matrix_window.window,800,400);
#endif
    assert(event(&wheel));assert(matrix_window.layout->canvas_zoom>zoom && audio.sister.matrix_effects.current[rev]==history);
    SDL_Event note;SDL_zero(note);note.type=SDL_KEYDOWN;note.key.windowID=matrix_window.id;note.key.keysym.sym=SDLK_q;
    assert(!event(&note) && note.key.windowID==SDL_GetWindowID(main_window));
    key(SDLK_F9,KMOD_SHIFT);assert(!matrix_window.visible);
    /* Scaled Mosaic header entry; no transport/key command is synthesized. */
    SDL_Event e;SDL_zero(e);e.type=SDL_MOUSEBUTTONDOWN;e.button.windowID=SDL_GetWindowID(main_window);e.button.button=SDL_BUTTON_LEFT;
    e.button.x=(TS_MOSAIC_FX_X+10)*2;e.button.y=(TS_MOSAIC_FX_Y+5)*2;assert(event(&e));assert(matrix_window.visible && matrix_window.canvas);
    SDL_SetWindowSize(matrix_window.window,1001,701);fx_paint(&audio,&pages,&bank);
    inspector_controls(getenv("TS_FX_PREVIEW"));edit_controls();canvas_gestures(c.effect[dist].id);disconnect_main_prism();routing_preferences();sunvox_browser(getenv("TS_FX_PREVIEW"));
    gallery_view();text_labels();grouped_text_selection();patch_workflow();patch_twenty_cards();control_and_bus_wires();movement_heading_objects();rug_groups();
    consolidate_and_arrange();context_actions();arrange_large_selection();autopan_controller();edit_history_without_navigation();save_in_fx_canvas();
    new_effect_placement();orbit_controller();
    key(SDLK_BACKQUOTE,KMOD_NONE);assert(!matrix_window.visible && ui.mosaic_open && !ui.tracker_open);
finish:
    matrix_close();meta_fx_close();ts_sister_runtime_free(&audio.sister);ts_sample_pages_free(&pages);ts_mosaic_free(root);ts_instrument_free(&bank);SDL_DestroyWindow(main_window);SDL_Quit();
    puts("FX Canvas controller passed, including single-cable disconnect, alternative path, silent clear, undo and project recall.");return 0;
}
