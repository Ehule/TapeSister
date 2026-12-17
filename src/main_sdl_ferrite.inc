/* Stable identities and project epoch prevent stale editor writes after undo,
   replacement, gallery changes or reordering. Audio history is never UI-owned. */
static struct {
    SDL_Window *window;SDL_Renderer *renderer;SDL_Texture *texture;TsFramebuffer fb;
    Uint32 id,origin,painted;int visible,source,side,drag,dirty,x0;
    uint32_t node,child;TsMosaic *context;uint64_t epoch;float v0;
    MatrixSnapshot *before;TsFerriteControls shown;unsigned shown_rate;int shown_side;
} ferrite_editor={.drag=-1};
static const TsFerriteControls *ferrite_resolve(AudioState *a,TsUiState *ui)
{
    TsMosaic *context=ui->mosaic_gallery?ui->mosaic_gallery->root:ui->mosaic;
    if(context!=ferrite_editor.context || (context && context->epoch!=ferrite_editor.epoch))return NULL;
    if(!ferrite_editor.source){
        TsSisterFxControls *fx=&a->sister.parameters.fx;
        for(int i=0;i<fx->slot_count;++i)if(fx->slot[i].id==ferrite_editor.child && fx->slot[i].type==TS_SISTER_FX_FERRITE)return &fx->slot[i].ferrite;
    }else for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY+ts_rack_count(&a->sister.matrix.controls);++i){
        const TsMatrixEffectControls *c=ts_matrix_effect_at(&a->sister.matrix.controls,i);if(c->id!=ferrite_editor.node)continue;
        if(ferrite_editor.source==1 && c->type==TS_MATRIX_FX_FERRITE)return &c->ferrite;
        if(ferrite_editor.source==2 && c->type==TS_MATRIX_FX_PEDALBOARD)
            for(int j=0;j<c->board.count;++j)if(c->board.slot[j].id==ferrite_editor.child && c->board.slot[j].type==TS_SISTER_FX_FERRITE)return &c->board.slot[j].ferrite;
    }
    return NULL;
}
static void ferrite_editor_hide(void)
{
    ferrite_editor.visible=0;ferrite_editor.drag=-1;free(ferrite_editor.before);ferrite_editor.before=NULL;
    if(ferrite_editor.window)SDL_HideWindow(ferrite_editor.window);
}
static void ferrite_editor_destroy(void)
{
    ferrite_editor_hide();
    if(ferrite_editor.texture)SDL_DestroyTexture(ferrite_editor.texture);
    if(ferrite_editor.renderer)SDL_DestroyRenderer(ferrite_editor.renderer);
    if(ferrite_editor.window)SDL_DestroyWindow(ferrite_editor.window);
    memset(&ferrite_editor,0,sizeof(ferrite_editor));ferrite_editor.drag=-1;
}
static void ferrite_editor_open(AudioState *a,TsUiState *ui,int source,uint32_t node,uint32_t child,Uint32 origin)
{
    if(!ferrite_editor.window){
        ferrite_editor.window=SDL_CreateWindow("TapeSister / Ferrite",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,960,600,TS_WORKSPACE_WINDOW_FLAGS);
        if(!ferrite_editor.window)return;
        ferrite_editor.renderer=SDL_CreateRenderer(ferrite_editor.window,-1,SDL_RENDERER_SOFTWARE);
        if(ferrite_editor.renderer)ferrite_editor.texture=SDL_CreateTexture(ferrite_editor.renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,640,400);
        if(!ferrite_editor.texture){ferrite_editor_destroy();return;}
        ferrite_editor.id=SDL_GetWindowID(ferrite_editor.window);
    }
    ferrite_editor_hide();ferrite_editor.source=source;ferrite_editor.node=node;ferrite_editor.child=child;ferrite_editor.origin=origin;
    ferrite_editor.context=ui->mosaic_gallery?ui->mosaic_gallery->root:ui->mosaic;
    ferrite_editor.epoch=ferrite_editor.context?ferrite_editor.context->epoch:0;
    if(!ferrite_resolve(a,ui))return;
    ferrite_editor.visible=1;ferrite_editor.dirty=1;ferrite_editor.side=0;SDL_ShowWindow(ferrite_editor.window);SDL_RaiseWindow(ferrite_editor.window);
}
static void ferrite_editor_history(SDL_AudioDeviceID device,AudioState *a,TsSamplePages *pages,TsInstrument *bank)
{
    if(!ferrite_editor.before)return;
    MatrixSnapshot *after=mx_snapshot(device,a,pages,bank);
    if(after && !mx_equal(ferrite_editor.before,after))mx_push(ferrite_editor.before);else free(ferrite_editor.before);
    free(after);ferrite_editor.before=NULL;
}
static void ferrite_editor_publish(SDL_AudioDeviceID device,AudioState *a,TsUiState *ui,SisterWindow *s,const TsFerriteControls *v)
{
    if(!ferrite_resolve(a,ui) || !ts_ferrite_valid(v))return;
    if(!ferrite_editor.source){
        TsSisterParameters next=a->sister.parameters;
        for(int i=0;i<next.fx.slot_count;++i)if(next.fx.slot[i].id==ferrite_editor.child && next.fx.slot[i].type==TS_SISTER_FX_FERRITE)next.fx.slot[i].ferrite=*v;
        if(device)SDL_LockAudioDevice(device);
        ts_sister_runtime_set_parameters(&a->sister,&next);ts_sister_runtime_mark_selected_preset_modified(&a->sister);
        if(device)SDL_UnlockAudioDevice(device);
    }else{
        matrix_window.controls=a->sister.matrix.controls;
        int index=ts_rack_find(matrix_window.controls.rack,ts_rack_port(ferrite_editor.node));
        if(index>=0 && ferrite_editor.source==1) {
            TsMatrixEffectControls copy=*matrix_window.controls.rack->card[index].fx;
            copy.ferrite=*v;if(!ts_rack_edit(&matrix_window.controls,&copy))return;
        }
        for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i){
            TsMatrixEffectControls *c=&matrix_window.controls.effect[i];if(c->id!=ferrite_editor.node)continue;
            if(ferrite_editor.source==1 && c->type==TS_MATRIX_FX_FERRITE)c->ferrite=*v;
            else if(ferrite_editor.source==2 && c->type==TS_MATRIX_FX_PEDALBOARD)
                for(int j=0;j<c->board.count;++j)if(c->board.slot[j].id==ferrite_editor.child && c->board.slot[j].type==TS_SISTER_FX_FERRITE)c->board.slot[j].ferrite=*v;
        }
        mx_commit_controls(device,a,ui);
    }
    sister_board_sync(a,ui,s);s->rendered_model_valid=0;ui->project_modified=1;matrix_window.dirty=1;ferrite_editor.dirty=1;
}
static void ferrite_editor_paint(AudioState *a,TsUiState *ui)
{
    if(!ferrite_editor.visible || !window_drawable(ferrite_editor.window))return;
    const TsFerriteControls *v=ferrite_resolve(a,ui);
    if(!v){ferrite_editor_hide();return;}
    unsigned rate=a->output_rate>0?(unsigned)a->output_rate:48000;
    if(!ferrite_editor.dirty && rate==ferrite_editor.shown_rate && ferrite_editor.shown_side==ferrite_editor.side && !memcmp(v,&ferrite_editor.shown,sizeof(*v)))return;
    if(SDL_GetTicks()-ferrite_editor.painted<33)return;
    ts_ui_ferrite_render(&ferrite_editor.fb,v,ferrite_editor.side,rate);
    SDL_UpdateTexture(ferrite_editor.texture,NULL,ferrite_editor.fb.pixels,640*sizeof(uint32_t));
    SDL_RenderClear(ferrite_editor.renderer);SDL_RenderCopy(ferrite_editor.renderer,ferrite_editor.texture,NULL,NULL);SDL_RenderPresent(ferrite_editor.renderer);
    ferrite_editor.shown=*v;ferrite_editor.shown_side=ferrite_editor.side;ferrite_editor.shown_rate=rate;ferrite_editor.dirty=0;ferrite_editor.painted=SDL_GetTicks();
}
static int ferrite_editor_event(const SDL_Event *e,SDL_AudioDeviceID device,AudioState *a,TsUiState *ui,SisterWindow *s,TsSamplePages *pages,TsInstrument *bank)
{
    if(!ferrite_editor.visible || event_window_id(e)!=ferrite_editor.id)return 0;
    const TsFerriteControls *v=ferrite_resolve(a,ui);if(!v){ferrite_editor_hide();return 1;}
    if(ts_window_fullscreen_shortcut(e))return 1;
    if(e->type==SDL_WINDOWEVENT){
        ferrite_editor.dirty=1;
        if(e->window.event==SDL_WINDOWEVENT_CLOSE || e->window.event==SDL_WINDOWEVENT_FOCUS_LOST){
            ferrite_editor_history(device,a,pages,bank);ferrite_editor.drag=-1;
            if(e->window.event==SDL_WINDOWEVENT_CLOSE){ferrite_editor_hide();editor_return_window(ferrite_editor.origin);}
        }return 1;
    }
    if(e->type==SDL_KEYDOWN && e->key.keysym.sym==SDLK_ESCAPE && !ui->midi_learn_active){
        ferrite_editor_history(device,a,pages,bank);ferrite_editor_hide();editor_return_window(ferrite_editor.origin);return 1;}
    if(e->type==SDL_MOUSEBUTTONUP){ferrite_editor_history(device,a,pages,bank);ferrite_editor.drag=-1;return 1;}
    int down=e->type==SDL_MOUSEBUTTONDOWN,wheel=e->type==SDL_MOUSEWHEEL,motion=e->type==SDL_MOUSEMOTION;
    if(!down && !wheel && !motion)return 0;
    if(ui->midi_learn_active)return 1;
    if(ferrite_editor.source && !mx_editable())return 1;
    if(motion && (ferrite_editor.drag<0 || !(e->motion.state&SDL_BUTTON_LMASK)))return 1;
    int rawx,rawy,x,y;
    if(down){rawx=e->button.x;rawy=e->button.y;}else if(motion){rawx=e->motion.x;rawy=e->motion.y;}else wheel_event_mouse(e,&rawx,&rawy);
    if(!sister_event_mouse(ferrite_editor.window,rawx,rawy,&x,&y))return 1;
    int left=down && e->button.button==SDL_BUTTON_LEFT,right=down && e->button.button==SDL_BUTTON_RIGHT;
    if(down && !left && !right)return 1;
    TsFerriteControls next=*v,defaults;ts_ferrite_default(&defaults);
    int side=v->dual?ferrite_editor.side:0,field=-1,changed=0;
    if(left && y>=4 && y<27){
        if(x>=119 && x<186){next.mode=0;changed=1;}
        else if(x>=190 && x<302){next.mode=1;changed=1;}
        else if(x>=306 && x<378){next.dual=0;ferrite_editor.side=0;changed=1;}
        else if(x>=382 && x<454){next.dual=1;changed=1;}
        else if(x>=458 && x<497){ferrite_editor.side=0;ferrite_editor.dirty=1;return 1;}
        else if(x>=501 && x<540){if(v->dual)ferrite_editor.side=1;ferrite_editor.dirty=1;return 1;}
        else if(x>=544 && x<631){for(int b=0;b<8;++b){
            if(v->mode){next.value[side][b][TS_FE_BOOST_GAIN]=0;next.value[side][b][TS_FE_CUT_GAIN]=0;}
            else next.value[side][b][TS_FE_OG_GAIN]=.5f;
        }changed=1;}
    }else if(left && x>=498 && x<631 && y>=29 && y<46){
        next.bypass=!next.bypass;changed=1;
    }else if(left && x>=10 && x<46 && y>=140 && y<356 && (y-140)%27<23){
        int band=(y-140)/27;next.bypass_bands[v->mode][side]^=1u<<band;changed=1;
    }else if(left && v->dual && x>=12 && x<133 && y>=365 && y<388){
        memcpy(next.value[1],next.value[0],sizeof(next.value[1]));next.drive[1]=next.drive[0];
        for(int m=0;m<2;++m)next.bypass_bands[m][1]=next.bypass_bands[m][0];changed=1;
    }else{
        if(motion)field=ferrite_editor.drag;
        else if(x>=362 && x<630 && y>=365 && y<388)field=64;
        else if(x>=52 && x<622 && y>=140 && y<356){
            int b=(y-140)/27,w=v->mode?95:285,j=(x-52)/w;
            if(b<8 && (y-140)%27<23 && (x-52)%w<w-5 && j<(v->mode?6:2))field=b*8+j+(v->mode?2:0);
        }
        if(field>=0 && field<=64){
            float *value=field==64?&next.drive[side]:&next.value[side][field/8][field%8];
            float reset=field==64?0:defaults.value[side][field/8][field%8];
            if(right)*value=reset;
            else if(wheel)*value=SDL_clamp(*value+wheel_event_delta(e,0)*((SDL_GetModState()&KMOD_SHIFT)?.002f:.02f),0,1);
            else if(motion)*value=SDL_clamp(ferrite_editor.v0+(x-ferrite_editor.x0)/((SDL_GetModState()&KMOD_SHIFT)?1800.f:180.f),0,1);
            else if(left){ferrite_editor.drag=field;ferrite_editor.x0=x;ferrite_editor.v0=*value;return 1;}
            changed=1;
        }
    }
    if(changed && memcmp(v,&next,sizeof(next))){
        if(!ferrite_editor.before){mx_bind_mosaic(ui,pages);mx_original(device,a,pages,bank);ferrite_editor.before=mx_snapshot(device,a,pages,bank);if(!ferrite_editor.before)return 1;}
        ferrite_editor_publish(device,a,ui,s,&next);
    }
    if(ferrite_editor.drag<0)ferrite_editor_history(device,a,pages,bank);
    return 1;
}
