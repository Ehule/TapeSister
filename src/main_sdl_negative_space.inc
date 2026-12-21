/* One set of coordinates for drawing and editing, in FX Canvas units. */
enum { NS_LIVE_BUTTON,NS_STORM_BUTTON,NS_OPEN_BUTTON,NS_HOLD_BUTTON,NS_INVERT_BUTTON,
       NS_FIRST_COLOR,NS_EXTERNAL_BUTTON=NS_FIRST_COLOR+TS_NS_EXTERNAL,
       NS_RESET_BUTTON,NS_BYPASS_BUTTON,NS_BACK_BUTTON,NS_LINK_BUTTON,NS_DRAG=191,NS_DRAW=201 };
static const TsUiRect ns_buttons[]={
    {224,82,142,28},{374,82,142,28},{524,82,142,28},{768,82,188,28},{964,82,150,28},
    {224,125,142,28},{374,125,142,28},{524,125,142,28},{674,125,142,28},
    {824,125,142,28},{974,125,274,28},
    {1106,191,120,28},{888,24,156,28},{1056,24,192,28},{656,24,220,28}
};
static const TsUiRect ns_curve={810,248,416,156};
static int fx_negative_inside(TsUiRect r,int x,int y);
#include "main_sdl_tessa_panel.inc"
static TsNegativeMeter ns_meter;
static int ns_last_point;
static void fx_negative_open(uint32_t id)
{
    ns_close();fx_cancel_gesture();fx_canvas.negative=id;matrix_window.dirty=1;
    memset(&ns_meter,0,sizeof ns_meter);
}
static const TsMatrixEffectControls *fx_negative_card(void)
{
    TsMatrixControls *m=&matrix_window.controls;
    int slot=ts_fx_find(m,fx_canvas.negative);
    const TsMatrixEffectControls *c=slot<0?NULL:ts_matrix_effect_at(m,slot);
    if(c && c->type==TS_MATRIX_FX_NEGATIVE_SPACE)return c;
    fx_negative_open(0);return NULL;
}
static void fx_negative_poll(SDL_AudioDeviceID device,AudioState *audio)
{
    int slot=ts_fx_find(&matrix_window.controls,fx_canvas.negative);
    if(device)SDL_LockAudioDevice(device);
    if(!ts_matrix_negative_meter(&audio->sister.matrix_effects,slot,fx_canvas.negative,&ns_meter))
        memset(&ns_meter,0,sizeof ns_meter);
    if(device)SDL_UnlockAudioDevice(device);
    matrix_window.dirty=1;
}
static TsUiRect fx_negative_bar(int i)
{
    if(i==9)return (TsUiRect){48,755,362,58};
    return (TsUiRect){48+410*(i%3),512+74*(i/3),362,58};
}
static float fx_negative_value(const TsMatrixEffectControls *c,int i)
{
    const TsNegativeControls *p=&c->negative;
    switch(i){
    case 0:return c->a;case 1:return c->b;case 2:return c->c;
    case 3:return p->exposure*.01f;case 4:return p->contrast*.01f;
    case 5:return sqrtf((p->cycle_ds-5)/1195.f);
    case 6:return (p->root_hz-40)/400.f;case 7:return c->mix;
    case 9:return .01f*p->influence;default:return (c->gain_db+12)/24;
    }
}
static void fx_negative_set(TsMatrixEffectControls *c,int i,float x)
{
    TsNegativeControls *p=&c->negative;float v=SDL_clamp(x,0,1);
    switch(i){
    case 0:c->a=v;break;case 1:c->b=v;break;case 2:c->c=v;break;
    case 3:p->exposure=(uint8_t)lrintf(100*v);break;
    case 4:p->contrast=(uint8_t)lrintf(100*v);break;
    case 5:p->cycle_ds=(uint16_t)lrintf(5+1195*v*v);break;
    case 6:p->root_hz=(uint16_t)lrintf(40+400*v);break;
    case 7:c->mix=v;break;case 8:c->gain_db=v*24-12;break;
    case 9:p->influence=(uint16_t)lrintf(100*v);break;
    }
}
static void fx_negative_graph(const TsMatrixEffectControls *c)
{
    const TsNegativeMeter *m=&ns_meter;char label[100];
    mx_rect(32,174,732,300,FX_PANEL);mx_rect(788,174,460,300,FX_PANEL);
    mx_text(56,198,"SPECTRAL OVERLAP",FX_TEXT,2);
    mx_text(368,201,"SHAPE",FX_FOCUS,1);mx_text(469,201,"MEDIUM",FX_DIM,1);mx_text(592,201,"OUTPUT",FX_CABLE,1);
    for(int j=0;j<=4;j++)mx_rect(56,248+39*j,672,1,FX_EDGE);
    for(int i=0;i<TS_NS_BANDS;i++){
        int x=56+7*i;
        int medium=(int)(154*fminf(1,log1pf(500*m->material[i])/5.5f));
        int result=(int)(154*fminf(1,log1pf(500*m->result[i])/5.5f));
        if(medium)mx_rect(x,404-medium,5,medium,fx_tint(FX_DIM,FX_PANEL));
        if(result)mx_rect(x,404-result,5,result,FX_CABLE);
        if(m->mask[i]>.001f)mx_rect(x,402-(int)(154*sqrtf(m->mask[i])),5,2,FX_FOCUS);
    }
    mx_text(56,416,"LOW",FX_DIM,1);mx_text(693,416,"HIGH",FX_DIM,1);
    snprintf(label,sizeof label,"RESOLUTION  %.0f%%     /     %.0f HZ",100*m->resolution,m->band_hz);
    mx_text(236,416,label,FX_TEXT,1);
    const char *status=!c->enabled?"BYPASSED":m->held?"SHAPE HELD":c->negative.freeze?"FREEZE ARMED":
        c->negative.medium==TS_NS_EXTERNAL && !m->medium_present?"WAITING FOR MEDIUM ON THE LOWER SOCKET":
        !c->negative.influence?"MEDIUM OPEN   /   RAISE INFLUENCE TO CARVE":
        c->negative.shape==TS_NS_TESSA?"TESSA   /   SAVED MOVING SHAPE":
        !m->shape_present && !c->negative.invert && c->negative.influence==100?"WAITING FOR SHAPE ON THE UPPER SOCKET":
        c->negative.shape==TS_NS_STORM?"STORM   /   MOVING RESONANCES":
        c->negative.shape==TS_NS_OPEN?"OPEN   /   AUDITION MEDIUM":"FOLLOWING INPUT";
    mx_text(56,446,status,FX_CABLE,1);
    mx_text(810,198,"EROSION CURVE",FX_TEXT,2);
    TsUiRect r=ns_curve;int step=r.w/TS_NS_POINTS;
    for(int j=0;j<=4;j++)mx_rect(r.x,r.y+39*j,r.w,1,FX_EDGE);
    for(int i=0;i<TS_NS_POINTS;i++){
        int h=(int)lrintf(c->negative.erosion[i]*r.h*.01f),x=r.x+i*step;
        if(h)mx_rect(x,r.y+r.h-h,step-2,h,fx_tint(FX_CABLE,FX_PANEL));
        mx_rect(x,r.y+r.h-h-1,step-2,3,FX_CABLE);
    }
    mx_rect(r.x+(int)(m->phase*(r.w-2)),r.y-4,2,r.h+8,FX_FOCUS);
    mx_text(810,416,"0 S",FX_DIM,1);
    snprintf(label,sizeof label,"%.1f S",c->negative.cycle_ds*.1f);mx_text(1158,416,label,FX_DIM,1);
    mx_text(810,446,c->c>0?"DRAW HIGHER TO ERODE MORE":"DRAW HERE OR RAISE EROSION TO START",FX_CABLE,1);
}
static int fx_negative_paint(void)
{
    const TsMatrixEffectControls *c=fx_negative_card();if(!c)return 0;
    const TsNegativeControls *p=&c->negative;char label[120];
    snprintf(label,sizeof label,"NEGATIVE SPACE  #%u",(unsigned)c->id);
    mx_text(32,27,label,FX_CABLE,2);mx_rect(32,65,1216,1,FX_EDGE);
    mx_text(32,89,"A   SHAPE",FX_FOCUS,2);mx_text(32,132,"B   MEDIUM",FX_CABLE,2);
    const char *names[]={"INPUT","STORM","OPEN",p->freeze?"RELEASE":"FREEZE","INVERT","WHITE",
        "PINK","BROWN","BLUE","VIOLET","EXTERNAL  /  B","RESET",c->enabled?"BYPASS":"BYPASSED","BACK TO FX",ns_link.panel?"SHOW GRAPH":ns_link.job?"TESSA BUSY":ns_link.ready && ns_link.ready!=p->tessa?"TESSA READY":"TESSA LINK"};
    for(int i=0;i<(int)SDL_arraysize(ns_buttons);i++){
        TsUiRect r=ns_buttons[i];
        int active=(i<=NS_OPEN_BUTTON && i==p->shape) || (i==NS_LINK_BUTTON && (ns_link.panel || p->shape==TS_NS_TESSA)) || i==NS_FIRST_COLOR+p->medium || (i==NS_HOLD_BUTTON && p->freeze) ||
            (i==NS_INVERT_BUTTON && p->invert) || (i==NS_BYPASS_BUTTON && !c->enabled);
        fx_button(r.x,r.y,r.w,names[i],active);
    }
    if(ns_link.panel)ns_panel_paint(p);else fx_negative_graph(c);
    const char *fields[]={"RESOLUTION","DECAY","EROSION","EXPOSURE","CONTRAST","CYCLE","STORM ROOT","MIX","OUTPUT","INFLUENCE"};
    for(int i=0;i<10;i++){
        TsUiRect r=fx_negative_bar(i);float v=fx_negative_value(c,i);
        uint32_t ink=i==6 && p->shape!=TS_NS_STORM?FX_DIM:i%3==2 || i==9?FX_FOCUS:FX_CABLE;
        switch(i){
        case 1:snprintf(label,sizeof label,"%.3f S",ts_negative_decay(c->b));break;
        case 3:snprintf(label,sizeof label,"%.0f MS",1000*ts_negative_attack(p->exposure));break;
        case 5:snprintf(label,sizeof label,"%.1f S",p->cycle_ds*.1f);break;
        case 6:snprintf(label,sizeof label,"%u HZ",p->root_hz);break;
        case 8:snprintf(label,sizeof label,"%+.1f DB",c->gain_db);break;
        default:snprintf(label,sizeof label,"%.0f%%",v*100);break;
        }
        mx_text(r.x,r.y,fields[i],FX_TEXT,2);mx_text(r.x+230,r.y,label,ink,2);
        int w=(int)lrintf((r.w-4)*v);
        mx_rect(r.x,r.y+35,r.w,4,FX_EDGE);if(w)mx_rect(r.x,r.y+35,w,4,fx_tint(ink,FX_PANEL));
        mx_rect(r.x+w,r.y+30,4,14,ink);
    }
    mx_rect(32,741,1216,1,FX_EDGE);
    mx_text(458,752,"0%   OPEN MEDIUM       /       100%   FULL SHAPE",FX_FOCUS,1);
    mx_text(458,777,c->mix<1?"MIX BELOW 100% ADDS THE DRY UPPER INPUT.":p->medium==TS_NS_EXTERNAL?
        "EXTERNAL USES ONLY THE LOWER INPUT. MISSING BANDS STAY EMPTY.":
        "LOWERING INFLUENCE CAN REVEAL NOISE EVEN WITH A SILENT INPUT.",FX_CABLE,1);
    mx_text(458,802,"A UPPER   /   B LOWER   /   DRAG OR WHEEL   /   SHIFT FINE   /   RIGHT CLICK RESET",FX_DIM,1);
    return 1;
}
static int fx_negative_inside(TsUiRect r,int x,int y)
{return x>=r.x && x<r.x+r.w && y>=r.y && y<r.y+r.h;}
static int fx_negative_event(SDL_Event *e,int x,int y,int wheel,SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui)
{
    MatrixWindow *w=&matrix_window;
    const TsMatrixEffectControls *c=fx_negative_card();if(!c)return 1;
    if(e->type==SDL_KEYDOWN || e->type==SDL_KEYUP){
        if(e->key.keysym.sym==SDLK_ESCAPE){if(e->type==SDL_KEYDOWN){if(ns_link.panel)ns_close();else fx_negative_open(0);}return 1;}
        return !(mosaic_transport_shortcut(e) || e->key.keysym.sym==SDLK_F10 ||
                 (e->key.keysym.sym==SDLK_s && (e->key.keysym.mod&KMOD_CTRL)));
    }
    if(e->type==SDL_MOUSEBUTTONUP){w->drag=0;SDL_CaptureMouse(SDL_FALSE);return 1;}
    int down=e->type==SDL_MOUSEBUTTONDOWN,left=down && e->button.button==SDL_BUTTON_LEFT;
    int right=down && e->button.button==SDL_BUTTON_RIGHT;
    int drag=e->type==SDL_MOUSEMOTION && w->drag>=NS_DRAG && w->drag<=NS_DRAW;
    if(!wheel && !down && !drag)return 1;
    TsMatrixEffectControls next=*c;TsNegativeControls *p=&next.negative;
    if(down && ns_link.panel)ns_focus(0);
    if(ns_link.panel && y>=174 && y<474 && !drag){
        if(left)ns_panel_click(x,y,&next);
        w->dirty=1;
        goto commit;
    }
    if(left)for(int i=0;i<(int)SDL_arraysize(ns_buttons);i++){
        if(!fx_negative_inside(ns_buttons[i],x,y))continue;
        if(i==NS_LINK_BUTTON){
            if(ns_link.panel)ns_close();
            else{
                ns_link.panel=1;
                if(!ns_link.job)ns_peer_load(&ns_link.peer,NULL);
                if(!ns_link.prompt[0] && !ns_link.ready){
                    const TsTessaShape *saved=ts_tessa_get(p->tessa);
                    if(saved){strcpy(ns_link.prompt,saved->prompt);ns_link.seed=saved->seed;}
                }
            }
            w->dirty=1;return 1;
        }
        if(i==NS_BACK_BUTTON){fx_negative_open(0);return 1;}
        if(i<=NS_OPEN_BUTTON){if(p->shape!=i)p->freeze=0;p->shape=(uint8_t)i;}
        else if(i==NS_HOLD_BUTTON)p->freeze=!p->freeze;
        else if(i==NS_INVERT_BUTTON)p->invert=!p->invert;
        else if(i==NS_BYPASS_BUTTON)next.enabled=!next.enabled;
        else if(i==NS_RESET_BUTTON){TsNegativeControls d=ts_negative_default();memcpy(p->erosion,d.erosion,sizeof p->erosion);}
        else p->medium=(uint8_t)(i-NS_FIRST_COLOR);
        break;
    }
    TsUiRect r=ns_curve;
    if((left && fx_negative_inside(r,x,y)) || (drag && w->drag==NS_DRAW)){
        int j=SDL_clamp((x-r.x)*TS_NS_POINTS/r.w,0,TS_NS_POINTS-1);
        int v=SDL_clamp((r.y+r.h-y)*100/r.h,0,100);
        if(left){
            w->drag=NS_DRAW;SDL_CaptureMouse(SDL_TRUE);ns_last_point=j;
            if(!next.c)next.c=1;
        }
        int from=ns_last_point,start=p->erosion[from],step=j>from?1:-1;
        for(int k=from;k!=j;k+=step)p->erosion[k]=(uint8_t)(start+(v-start)*(k-from)/(j-from));
        p->erosion[j]=(uint8_t)v;ns_last_point=j;
    }
    for(int i=0;i<10;i++){
        TsUiRect bar=fx_negative_bar(i);
        if(drag?w->drag!=NS_DRAG+i:!fx_negative_inside(bar,x,y))continue;
        if(wheel){
            int fine=(SDL_GetModState()&KMOD_SHIFT)!=0;
            if(i==5)p->cycle_ds=(uint16_t)SDL_clamp((int)p->cycle_ds+wheel*(fine?1:10),5,1200);
            else if(i==6)p->root_hz=(uint16_t)SDL_clamp((int)p->root_hz+wheel*(fine?1:5),40,440);
            else fx_negative_set(&next,i,fx_negative_value(c,i)+wheel*(fine?.01f:.05f));
        }else if(right){
            TsMatrixEffectControls reset;ts_matrix_effect_default(&reset,c->type,c->id);
            fx_negative_set(&next,i,fx_negative_value(&reset,i));
        }else if(left || drag){
            if(left){w->drag=NS_DRAG+i;SDL_CaptureMouse(SDL_TRUE);}
            fx_negative_set(&next,i,(x-bar.x)/(float)(bar.w-4));
        }
        break;
    }
commit:
    if(memcmp(&next,c,sizeof next) && mx_editable()){
        int slot=ts_fx_find(&w->controls,fx_canvas.negative);
        if(ts_fx_set(&w->controls,slot,&next)){mx_commit_controls(device,audio,ui);ui->project_modified=1;}
    }
    return 1;
}
