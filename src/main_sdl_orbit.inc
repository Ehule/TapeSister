/* The browser is transient. The two knob positions and morph value belong
   to the card so duplication, project loading and undo can restore them. */
enum { ORB_MORPH=12, ORB_DRAG=230, ORB_ROWS=10 };
enum { ORB_RESET,ORB_BYPASS,ORB_BACK,ORB_PREV,ORB_NEXT,ORB_A,ORB_B,
       ORB_NORMAL,ORB_INF,ORB_FREEZE,ORB_LOCK_A,ORB_STEREO,ORB_SYNC };
static const TsUiRect orb_actions[]={
    {756,23,134,28},{902,23,136,28},{1050,23,198,28},
    {32,81,60,28},{298,81,60,28},{394,642,108,28},{1140,642,108,28},
    {394,700,104,28},{508,700,138,28},{656,700,122,28},{788,700,142,28},
    {788,700,200,28},{1012,700,236,28}
};
static struct {int page,b,jump;} orb_ui;
static const TsMatrixEffectControls *fx_orbit_card(void)
{
    TsMatrixControls *m=&matrix_window.controls;
    int slot=ts_fx_find(m,fx_canvas.orbit);
    const TsMatrixEffectControls *c=slot<0?NULL:ts_matrix_effect_at(m,slot);
    if(c && c->type==TS_MATRIX_FX_ORBIT)return c;
    fx_canvas.orbit=0;return NULL;
}
static void fx_orbit_open(uint32_t id)
{
    fx_cancel_gesture();fx_canvas.orbit=id;matrix_window.dirty=1;
    if(id){
        const TsMatrixEffectControls *c=fx_orbit_card();
        if(!c)return;
        orb_ui.page=(c->orbit.preset-1)/ORB_ROWS;
        orb_ui.b=c->orbit.morph==1;
        orb_ui.jump=0;
    }
}
static TsUiRect orb_algo(int i)
{return (TsUiRect){394+(i%4)*216,81+(i/4)*39,206,28};}
static TsUiRect orb_bar(int i)
{
    if(i==ORB_MORPH)return (TsUiRect){526,641,590,32};
    return (TsUiRect){394+(i%2)*438,216+(i/2)*68,416,54};
}
static TsUiRect orb_page(int i)
{return (TsUiRect){32+(i%5)*67,700+(i/5)*38,58,28};}
static int orb_visible(int i,const TsOrbitPreset *r)
{
    if(i==ORB_LOCK_A)return r->algorithm==TS_ORB_DUAL;
    if(i==ORB_STEREO)return r->algorithm==TS_ORB_TREMOLO;
    if(i==ORB_SYNC)return r->clock_mask!=0;
    return 1;
}
static float orb_knob(const TsMatrixEffectControls *c,int i,int b)
{return i==ORB_MORPH?c->orbit.morph:b?c->orbit.b[i]:i?c->orbit.a[i-1]:c->mix;}
static void orb_set_knob(TsMatrixEffectControls *c,int i,float v)
{
    v=SDL_clamp(v,0,1);
    if(i==ORB_MORPH){c->orbit.morph=v;if(v==0 || v==1)orb_ui.b=v==1;return;}
    if(i==6 && ts_orbit_preset(c->orbit.preset)->algorithm==TS_ORB_TREMOLO)v=roundf(v*6)/6;
    if(orb_ui.b)c->orbit.b[i]=v;
    else if(i)c->orbit.a[i-1]=v;
    else c->mix=v;
}
static int fx_orbit_paint(void)
{
    const TsMatrixEffectControls *c=fx_orbit_card();if(!c)return 0;
    const TsOrbitControls *p=&c->orbit;
    const TsOrbitPreset *r=ts_orbit_preset(p->preset);
    char s[100],tempo[32];
    TsOrbitControls base;float mix;ts_orbit_load(&base,&mix,p->preset);
    int dirty=memcmp(p,&base,sizeof base) || fabsf(c->mix-mix)>.00001f;
    mx_text(32,29,"ORBIT REVERB",FX_CABLE,2);
    snprintf(s,sizeof s,"%03u  %s%s",p->preset,r->name,dirty?"  *":"");
    fx_panel_text(394,29,354,24,s,FX_FOCUS,2,1);
    mx_rect(32,64,1216,1,FX_EDGE);mx_rect(374,79,1,724,FX_EDGE);
    if(orb_ui.jump)snprintf(s,sizeof s,"GO TO  %03d",orb_ui.jump);
    else snprintf(s,sizeof s,"BANK   %02d / 10",orb_ui.page+1);
    fx_panel_text(111,87,183,24,s,FX_TEXT,2,1);
    for(int j=0;j<ORB_ROWS;j++){
        int no=orb_ui.page*ORB_ROWS+j+1,y=126+j*55;
        const TsOrbitPreset *row=ts_orbit_preset(no);
        int on=no==p->preset;
        if(on){mx_rect(32,y,326,50,FX_PANEL);mx_rect(32,y,4,50,FX_FOCUS);}
        snprintf(s,sizeof s,"%03d",no);
        mx_text(45,y+8,s,on?FX_FOCUS:FX_DIM,2);
        fx_panel_text(101,y+8,254,24,row->name,on?FX_FOCUS:FX_TEXT,2,1);
        mx_text(101,y+33,ts_orbit_name(row->algorithm),FX_CABLE,1);
    }
    for(int i=0;i<10;i++){
        TsUiRect b=orb_page(i);
        snprintf(s,sizeof s,"%02d",i*10+1);
        fx_button(b.x,b.y,b.w,s,orb_ui.page==i);
    }
    snprintf(tempo,sizeof tempo,p->sync?"SYNC / %u BPM":"FIXED / %u BPM",r->bpm);
    const char *actions[]={"RESET",c->enabled?"BYPASS":"BYPASSED","< FX CANVAS","<",">","A","B",
        "LIVE","INFINITE","FREEZE","FREEZE A",p->stereo?"STEREO 90":"STEREO 0",tempo};
    for(int i=0;i<(int)SDL_arraysize(orb_actions);i++)if(orb_visible(i,r)){
        TsUiRect b=orb_actions[i];
        int on=(i==ORB_BYPASS && !c->enabled) || i==ORB_A+orb_ui.b || i==ORB_NORMAL+p->hold ||
               (i==ORB_STEREO && p->stereo) || (i==ORB_SYNC && p->sync);
        fx_button(b.x,b.y,b.w,actions[i],on);
    }
    for(int i=0;i<TS_ORB_COUNT;i++){
        TsUiRect b=orb_algo(i);
        fx_button(b.x,b.y,b.w,ts_orbit_name(i),r->algorithm==(unsigned)i);
    }
    for(int i=0;i<=ORB_MORPH;i++){
        if(i!=ORB_MORPH && i>=(int)ts_orbit_count(r->algorithm))continue;
        TsUiRect b=orb_bar(i);int morph=i==ORB_MORPH;
        float v=orb_knob(c,i,orb_ui.b),other=orb_knob(c,i,!orb_ui.b);
        uint32_t ink=orb_ui.b?FX_FOCUS:FX_CABLE;
        int x=b.x,y=b.y+(morph?17:38),len=b.w-5;
        if(!morph){
            snprintf(s,sizeof s,"%c  %s%s",orb_ui.b?'B':'A',ts_orbit_label(r->algorithm,i),
                     p->sync && (r->clock_mask&(1u<<i))?" *":"");
            fx_panel_text(x,b.y+4,234,24,s,FX_TEXT,2,1);
            ts_orbit_format(s,sizeof s,r->algorithm,i,v);
            fx_panel_text(x+240,b.y+4,b.w-240,24,s,ink,2,1);
        }
        mx_rect(x,y,len,4,FX_EDGE);
        mx_rect(x,y,(int)(len*v),4,fx_tint(ink,FX_PANEL));
        if(!morph)mx_rect(x+(int)(len*other),y+7,3,5,orb_ui.b?FX_CABLE:FX_FOCUS);
        mx_rect(x+(int)(len*v),y-6,5,16,ink);
    }
    snprintf(s,sizeof s,"MORPH   %.0f%%",100*p->morph);
    mx_text(764,675,s,FX_TEXT,1);
    mx_rect(394,745,854,1,FX_EDGE);
    const char *tip=p->preset==85?"DRY AT A   /   SELECT B OR RAISE MORPH TO HEAR THE TREMOLO":
        p->sync?"* TIMES FOLLOW THE MASTER CLOCK. VALUES SHOWN AT BANK TEMPO.":
        p->hold>=TS_ORB_FREEZE?"FREEZE HOLDS THE TAIL. SELECT LIVE TO LET SOUND IN AGAIN.":
        "A / B RECALLS AND EDITS A POSITION. THE SMALL MARK SHOWS THE OTHER POSITION.";
    mx_text(394,763,tip,FX_CABLE,1);
    mx_text(394,795,"DRAG OR WHEEL   /   SHIFT FOR FINE STEPS   /   RIGHT CLICK TO RESET ONE CONTROL",FX_DIM,1);
    mx_text(32,795,"NUMBER + ENTER TO RECALL",FX_DIM,1);
    return 1;
}
static int fx_orbit_event(SDL_Event *e,int x,int y,int wheel,SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui)
{
    MatrixWindow *w=&matrix_window;
    const TsMatrixEffectControls *c=fx_orbit_card();if(!c)return 1;
    if(e->type==SDL_MOUSEBUTTONUP){w->drag=0;SDL_CaptureMouse(SDL_FALSE);return 1;}
    int key=e->type==SDL_KEYDOWN,down=e->type==SDL_MOUSEBUTTONDOWN;
    int left=down && e->button.button==SDL_BUTTON_LEFT,right=down && e->button.button==SDL_BUTTON_RIGHT;
    int drag=e->type==SDL_MOUSEMOTION && w->drag>=ORB_DRAG && w->drag<=ORB_DRAG+ORB_MORPH;
    int load=0;
    if(key || e->type==SDL_KEYUP){
        SDL_Keycode k=e->key.keysym.sym;
        if(mosaic_transport_shortcut(e) || k==SDLK_F10 || (e->key.keysym.mod&KMOD_CTRL))return 0;
        if(!key)return 1;
        if(k==SDLK_ESCAPE){if(orb_ui.jump)orb_ui.jump=0;else fx_orbit_open(0);}
        else if(k>=SDLK_0 && k<=SDLK_9){
            int n=orb_ui.jump*10+(int)(k-SDLK_0);
            orb_ui.jump=n<=100?n:(int)(k-SDLK_0);
        }else if(k==SDLK_RETURN || k==SDLK_KP_ENTER)load=orb_ui.jump;
        else if(k==SDLK_UP || k==SDLK_DOWN)load=SDL_clamp(c->orbit.preset+(k==SDLK_UP?-1:1),1,100);
        else if(k==SDLK_LEFT || k==SDLK_RIGHT)orb_ui.page=SDL_clamp(orb_ui.page+(k==SDLK_LEFT?-1:1),0,9);
        w->dirty=1;if(!load)return 1;
    }
    if(!wheel && !down && !drag && !load)return 1;
    TsMatrixEffectControls next=*c;TsOrbitControls *p=&next.orbit;
    const TsOrbitPreset *r=ts_orbit_preset(p->preset);
    if(!drag && x>=32 && x<360 && y>=125 && y<676){
        if(wheel)orb_ui.page=SDL_clamp(orb_ui.page-wheel,0,9);
        if(left)load=orb_ui.page*ORB_ROWS+(y-125)/55+1;
    }
    if(left){
        orb_ui.jump=0;
        for(int i=0;i<10;i++)if(fx_negative_inside(orb_page(i),x,y))orb_ui.page=i;
        for(int i=0;i<TS_ORB_COUNT;i++)if(fx_negative_inside(orb_algo(i),x,y))load=i+1;
        for(int i=0;i<(int)SDL_arraysize(orb_actions);i++){
            if(!orb_visible(i,r) || !fx_negative_inside(orb_actions[i],x,y))continue;
            switch(i){
            case ORB_RESET:load=p->preset;break;
            case ORB_BYPASS:next.enabled=!next.enabled;break;
            case ORB_BACK:fx_orbit_open(0);return 1;
            case ORB_PREV:orb_ui.page=SDL_max(0,orb_ui.page-1);break;
            case ORB_NEXT:orb_ui.page=SDL_min(9,orb_ui.page+1);break;
            case ORB_A:case ORB_B:orb_set_knob(&next,ORB_MORPH,(float)(i-ORB_A));break;
            case ORB_STEREO:p->stereo^=1;break;
            case ORB_SYNC:p->sync^=1;break;
            default:p->hold=(uint8_t)(i-ORB_NORMAL);break;
            }
        }
    }
    for(int i=0;i<=ORB_MORPH;i++){
        if(i!=ORB_MORPH && i>=(int)ts_orbit_count(r->algorithm))continue;
        TsUiRect bar=orb_bar(i);
        if(drag?w->drag!=ORB_DRAG+i:!fx_negative_inside(bar,x,y))continue;
        if(wheel){
            float step=(SDL_GetModState()&KMOD_SHIFT)?.001f:.01f;
            if(r->algorithm==TS_ORB_TREMOLO && i==6)step=1.f/6;
            orb_set_knob(&next,i,orb_knob(c,i,orb_ui.b)+wheel*step);
        }else if(right){
            TsMatrixEffectControls base={0};ts_orbit_load(&base.orbit,&base.mix,p->preset);
            orb_set_knob(&next,i,orb_knob(&base,i,orb_ui.b));
        }else if(left || drag){
            if(left){w->drag=ORB_DRAG+i;SDL_CaptureMouse(SDL_TRUE);}
            orb_set_knob(&next,i,(x-bar.x)/(float)(bar.w-5));
        }
        break;
    }
    if(load && ts_orbit_load(p,&next.mix,(unsigned)load)){
        orb_ui.page=(load-1)/ORB_ROWS;orb_ui.b=orb_ui.jump=0;
    }
    if(memcmp(&next,c,sizeof next) && mx_editable()){
        int slot=ts_fx_find(&w->controls,fx_canvas.orbit);
        if(ts_fx_set(&w->controls,slot,&next)){mx_commit_controls(device,audio,ui);ui->project_modified=1;}
    }
    w->dirty=1;return 1;
}
