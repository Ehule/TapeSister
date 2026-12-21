static void negative_button(int i)
{
    TsUiRect r=ns_buttons[i];
    SDL_Event e;SDL_zero(e);e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;
    assert(fx_negative_event(&e,r.x+8,r.y+8,0,0,&audio,&ui));
    e.type=SDL_MOUSEBUTTONUP;assert(fx_negative_event(&e,r.x+8,r.y+8,0,0,&audio,&ui));
}
static void negative_editor(const char *image)
{
    MatrixWindow *w=&matrix_window;w->canvas=1;
    int slot=ts_matrix_effect_add(&w->controls,TS_MATRIX_FX_NEGATIVE_SPACE);
    assert(slot>=0 && slot<TS_MATRIX_EFFECT_CAPACITY);
    TsMatrixEffectControls *c=&w->controls.effect[slot];
    mx_commit_controls(0,&audio,&ui);
    fx_negative_open(c->id);assert(fx_negative_card()==c);
    for(int i=0;i<mx_effect_controls(c);i++){
        char label[80]={0};mx_effect_label(label,sizeof label,c,i);assert(*label);
    }
    negative_button(NS_STORM_BUTTON);assert(c->negative.shape==TS_NS_STORM);
    negative_button(NS_EXTERNAL_BUTTON);assert(c->negative.medium==TS_NS_EXTERNAL);
    negative_button(NS_FIRST_COLOR+TS_NS_PINK);assert(c->negative.medium==TS_NS_PINK);
    SDL_Event e;SDL_zero(e);e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;
    assert(fx_negative_event(&e,ns_curve.x,ns_curve.y,0,0,&audio,&ui));
    e.type=SDL_MOUSEMOTION;
    assert(fx_negative_event(&e,ns_curve.x+ns_curve.w,ns_curve.y+ns_curve.h,0,0,&audio,&ui));
    e.type=SDL_MOUSEBUTTONUP;assert(fx_negative_event(&e,0,0,0,0,&audio,&ui));
    assert(c->c==1 && c->negative.erosion[0]==100 && c->negative.erosion[31]==0);
    for(int i=1;i<32;i++)assert(c->negative.erosion[i]<c->negative.erosion[i-1]);
    negative_button(NS_RESET_BUTTON);assert(c->negative.erosion[16]==100 && !c->negative.erosion[0]);
    e.type=SDL_MOUSEWHEEL;
    for(int i=0;i<10;i++){
        TsUiRect r=fx_negative_bar(i);float v=fx_negative_value(c,i);
        assert(fx_negative_event(&e,r.x+4,r.y+4,v>=1?-1:1,0,&audio,&ui));
        assert(fx_negative_value(c,i)!=v && ts_matrix_effect_valid(c));
    }
    TsUiRect bar=fx_negative_bar(9);
    assert(c->negative.influence==95);
    e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_RIGHT;
    assert(fx_negative_event(&e,bar.x+4,bar.y+4,0,0,&audio,&ui));
    assert(c->negative.influence==100);
    e.button.button=SDL_BUTTON_LEFT;
    assert(fx_negative_event(&e,bar.x+(bar.w-4)/2,bar.y+30,0,0,&audio,&ui));
    assert(c->negative.influence==50 && w->drag==NS_DRAG+9);
    e.type=SDL_MOUSEMOTION;
    assert(fx_negative_event(&e,bar.x+260,bar.y,0,0,&audio,&ui));
    assert(c->negative.influence==73);
    e.type=SDL_MOUSEBUTTONUP;assert(fx_negative_event(&e,0,0,0,0,&audio,&ui));
    assert(!w->drag && !c->negative.freeze);
    TsStereoFrame zero={0};
    for(int i=0;i<152000;i++)ts_matrix_effects_process(&audio.sister.matrix_effects,slot,zero,zero,1);
    fx_negative_poll(0,&audio);
    assert(ns_meter.shape_present && ns_meter.medium_present);
    w->pixels=calloc(MATRIX_W*MATRIX_H,sizeof(*w->pixels));assert(w->pixels);
    mx_rect(0,0,MATRIX_W,MATRIX_H,FX_BG);
    assert(fx_negative_paint());
    if(image){
        SDL_Surface *s=SDL_CreateRGBSurfaceWithFormatFrom(w->pixels,MATRIX_W,MATRIX_H,32,MATRIX_W*4,SDL_PIXELFORMAT_ARGB8888);
        assert(s && !SDL_SaveBMP(s,image));SDL_FreeSurface(s);
    }
    negative_button(NS_LINK_BUTTON);assert(ns_link.panel);
    ns_panel_click(80,255,c);assert(ns_link.typing);
    ns_insert("Wind through a loosened wire. A choir appears, then disappears.");
    assert(strlen(ns_link.prompt)>20);
    ns_focus(0);
    /* Optional end-to-end test with the local fixture server only. */
    const char *live=getenv("TS_TESSA_LOOPBACK");
    if(live && !strcmp(live,"fixture")){
        ns_link.local=1;
        for(int test=1;test>=0;test--){
            ns_start(test);
            for(int tick=0;tick<500 && ns_link.job;tick++){SDL_Delay(25);ns_finish(0);}
            fprintf(stderr,"Tessa fixture %d - %s\n",test,ns_link.status);
            assert(!ns_link.job && ns_link.ready && !c->negative.tessa);
            assert(ts_tessa_get(ns_link.ready)->seed==(test?0:2718));
        }
    }else{
        static TsTessaShape mask={.seed=1,.prompt="test",.levels={0,255}};
        ns_link.ready=ts_tessa_intern(&mask);
    }
    const char *shot=getenv("TS_TESSA_SHOT");
    if(shot){
        assert(fx_negative_paint());
        SDL_Surface *s=SDL_CreateRGBSurfaceWithFormatFrom(w->pixels,MATRIX_W,MATRIX_H,32,MATRIX_W*4,SDL_PIXELFORMAT_ARGB8888);
        assert(s && !SDL_SaveBMP(s,shot));SDL_FreeSurface(s);
    }
    e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;
    assert(fx_negative_event(&e,644,360,0,0,&audio,&ui));
    assert(c->negative.tessa && c->negative.shape==TS_NS_TESSA && !ns_link.panel);
    assert(c->negative.medium==TS_NS_PINK && c->negative.influence==73 && c->mix==1);
    free(w->pixels);w->pixels=NULL;
    negative_button(NS_HOLD_BUTTON);assert(c->negative.freeze);
    negative_button(NS_INVERT_BUTTON);assert(c->negative.invert);
    negative_button(NS_LIVE_BUTTON);assert(!c->negative.freeze && !c->negative.shape);
    negative_button(NS_BYPASS_BUTTON);assert(!c->enabled);
    negative_button(NS_BACK_BUTTON);assert(!fx_canvas.negative);
    fx_negative_open(c->id);ts_matrix_effect_remove(&w->controls,slot);
    assert(!fx_negative_card() && !fx_canvas.negative);w->canvas=0;
}
