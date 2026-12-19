static void attraction_press(int button)
{
    TsUiRect b=at_buttons[button];SDL_Event e;SDL_zero(e);
    e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;
    assert(fx_attraction_event(&e,b.x+8,b.y+10,0,0,&audio,&ui));
    e.type=SDL_MOUSEBUTTONUP;assert(fx_attraction_event(&e,b.x+8,b.y+10,0,0,&audio,&ui));
}
static void attraction_editor(void)
{
    MatrixWindow *w=&matrix_window;w->canvas=1;
    int slot=ts_matrix_effect_add(&w->controls,TS_MATRIX_FX_ATTRACTION);
    assert(slot>=0 && slot<TS_MATRIX_EFFECT_CAPACITY);
    TsMatrixEffectControls *c=&w->controls.effect[slot];
    mx_commit_controls(0,&audio,&ui);
    fx_attraction_open(c->id);assert(fx_attraction_card()==c);
    assert(mx_effect_controls(c)==6);
    for(int i=0;i<6;i++){char label[80]={0};mx_effect_label(label,sizeof label,c,i);assert(*label);}
    attraction_press(AT_STUDY);assert(c->attraction.pair && !c->attraction.pull);
    attraction_press(AT_MOVE_A);assert(c->attraction.move==TS_ATTRACT_A);
    attraction_press(AT_MOVE_BOTH);assert(c->attraction.move==TS_ATTRACT_BOTH);
    attraction_press(AT_PULL);assert(c->attraction.pull);
    SDL_Event e;SDL_zero(e);e.type=SDL_MOUSEWHEEL;
    for(int i=0;i<9;i++){
        TsUiRect b=fx_attraction_bar(i);float old=fx_attraction_value(c,i);
        assert(fx_attraction_event(&e,b.x+4,b.y+4,old==at_fields[i].max?-1:1,0,&audio,&ui));
        assert(old!=fx_attraction_value(c,i) && ts_matrix_effect_valid(c));
    }
    attraction_press(AT_RESET);assert(!c->attraction.pull && c->attraction.pair);
    assert(c->attraction.base10==1100 && c->attraction.spread100==150 && c->b==.2f);
    attraction_press(AT_PULL);
    TsStereoFrame zero={0};
    for(int i=0;i<2400;i++)ts_matrix_effects_process(&audio.sister.matrix_effects,slot,zero,zero,1);
    fx_attraction_poll(0,&audio);
    assert(at_view.meter.progress>0 && at_view.meter.input[1]==111.5f);
    attraction_press(AT_PULL);assert(!c->attraction.pull);
    attraction_press(AT_BYPASS);assert(!c->enabled);
    attraction_press(AT_LIVE);assert(!c->attraction.pair);
    SDL_zero(e);e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_ESCAPE;
    assert(fx_attraction_event(&e,0,0,0,0,&audio,&ui) && !fx_canvas.attraction);
    fx_attraction_open(c->id);ts_matrix_effect_remove(&w->controls,slot);
    assert(!fx_attraction_card() && !fx_canvas.attraction);
    w->canvas=0;
}
