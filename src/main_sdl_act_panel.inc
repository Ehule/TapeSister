/* The large editors use the inspector's controls, defaults and edit path.
   Only transport commands and prepared audio are performance state. */
enum { ACT_X=(MATRIX_W-880)/2, ACT_Y=(MATRIX_H-598)/2 };
static int act_drag_x,act_drag_w,act_drag_at;
static float act_region_anchor;
static const TsMatrixEffectControls *fx_act_card(void)
{
    int slot=mx_effect_slot();
    const TsMatrixEffectControls *c=slot<0?NULL:ts_matrix_effect_at(&matrix_window.controls,slot);
    if(c && c->act==83)return c;
    return c && ts_act_fields(c->type) && fx_inspector_build()>=6+ts_act_fields(c->type)?c:NULL;
}
static int fx_act_cell(int kafka,int j,SDL_Rect *r)
{
    static const int heads[3][4]={
        {0,6+K_VOL1,6+K_FB1,3},
        {1,6+K_VOL2,6+K_FB2,6+K_RATE2},
        {2,6+K_VOL3,6+K_RATE3,4}
    };
    static const int shared[]={6+K_WOW,6+K_DROP,6+K_STEREO,6+K_DUCK,6+K_SENS,
                                6+K_FILTER,6+K_CUTOFF,6+K_Q,6+K_GAIN};
    static const int loop[]={0,1,2,6+F_START_RAMP,6+F_LENGTH_RAMP,6+F_PITCH_RAMP,
                             6+F_ONCE,6+F_REVERSE,6+F_LOOKUP,6+F_FADE,3,4,6+F_MODE,6+F_END,6+F_KEEP};
    *r=(SDL_Rect){ACT_X+24+(j%3)*282,ACT_Y+197+44*(j/3),268,39};
    if(!kafka){r->y=ACT_Y+242+60*(j/3);r->h=49;return loop[j];}
    if(j<12)return heads[j%3][j/3];
    j-=12;r->y=ACT_Y+398+49*(j/3);r->h=42;
    return shared[j];
}
#include "main_sdl_program_panel.inc"
static char fx_note_draft[sizeof(((TsMatrixEffectControls *)0)->note)];
static void fx_note_append(const char *s)
{
    size_t n=strlen(fx_note_draft);
    for(;s && *s && n+1<sizeof fx_note_draft;s++)
        if((*s>=32 && *s<=126) || *s=='\n')fx_note_draft[n++]=*s;
    fx_note_draft[n]=0;
}
static void fx_note_paint(void)
{
    int x=ACT_X,y=ACT_Y;
    mx_rect(x,y,880,598,FX_CABLE);mx_rect(x+2,y+2,876,594,FX_PANEL);
    fx_panel_text(x+24,y+18,480,28,"ppooll  /  notepad@",FX_FOCUS,2,1);
    fx_button(x+636,y+13,106,"SAVE",1);fx_button(x+752,y+13,104,"CANCEL",0);
    mx_rect(x+24,y+70,832,428,FX_BG);
    char row[67];int line=0,col=0;
    for(size_t i=0;;i++){
        char ch=fx_note_draft[i];
        if(!ch || ch=='\n' || col==65){
            row[col]=0;line++;col=0;if(!ch)break;
        }
        if(ch!='\n')row[col++]=ch;
    }
    int skip=SDL_max(0,line-14);col=line=0;
    for(size_t i=0;;i++){
        char ch=fx_note_draft[i];
        if(!ch || ch=='\n' || col==65){
            if(!ch)row[col++]='_';
            row[col]=0;
            if(line>=skip)fx_panel_text(x+45,y+88+28*(line-skip),800,26,row,FX_TEXT,2,1);
            line++;col=0;if(!ch)break;
        }
        if(ch!='\n')row[col++]=ch;
    }
    char hint[112];
    snprintf(hint,sizeof hint,"%u / 256   ASCII      CTRL+V   Paste      CTRL+ENTER   Save      ESC   Cancel",
             (unsigned)strlen(fx_note_draft));
    fx_panel_text(x+24,y+532,832,30,hint,FX_CABLE,1,1);
}
static void fx_act_paint(void)
{
    const TsMatrixEffectControls *c=fx_act_card();if(!c)return;
    if(c->act==83){fx_note_paint();return;}
    if(ts_act_program(c->type)){fx_program_paint(c);return;}
    int kafka=c->type==TS_MATRIX_FX_KAFKA,x=ACT_X,y=ACT_Y;
    const TsActView *view=&mx_act_view;
    int flags=c->id==mx_voice_id?mx_voice_flags:0;
    uint32_t ink[]={FX_FOCUS,FX_CABLE,fx_color(6)};
    char s[132];
    mx_rect(x,y,880,598,FX_CABLE);mx_rect(x+2,y+2,876,594,FX_PANEL);
    snprintf(s,sizeof s,"ppooll   /   %s  #%u",ts_matrix_effect_title(c),c->id);
    fx_panel_text(x+24,y+20,342,30,s,FX_TEXT,2,1);
    fx_button(x+662,y+13,116,c->enabled?"ACTIVE":"BYPASS",c->enabled);
    fx_button(x+786,y+13,70,"ESC",0);
    if(kafka){
        fx_button(x+364,y+13,160,(flags&1)?"HELD":"CAPTURE",!(flags&1));
        fx_button(x+532,y+13,122,"CLEAR",0);
    }else{
        fx_button(x+364,y+13,112,"LOAD TILE",flags&2);
        fx_button(x+484,y+13,76,"LIVE",!(flags&2));
        fx_button(x+568,y+13,86,"TRIG",0);
    }
    const char *src=kafka?"40 S TAPE":flags&2?"TILE IN MEMORY":flags&4?"LIVING BUFFER":"LIVE INPUT";
    if(kafka)snprintf(s,sizeof s,"%s    /    %s",src,flags&1?"WRITING PAUSED":"WRITING");
    else snprintf(s,sizeof s,"%s    /    %.2f S    /    %s",src,view->id==c->id?view->seconds:0,
                  flags&1?"FINISHED":c->knob[F_ONCE]?"ONE SHOT":"LOOP");
    fx_panel_text(x+24,y+56,510,20,s,FX_CABLE,1,1);
    fx_panel_text(x+552,y+56,304,20,kafka?"OLDEST                    NOW":"DRAG ACROSS AUDIO TO SET REGION",FX_DIM,1,1);
    int h=kafka?78:146,top=y+79,mid=top+h/2;
    mx_rect(x+24,top,832,h,FX_BG);
    int lo=(int)(c->a*831),hi=(int)(831*(c->knob[F_END]?fmaxf(c->a,c->b):fminf(1,c->a+c->b)));
    if(!kafka)mx_rect(x+24+lo,top,hi-lo+1,h,FX_EDGE);
    mx_rect(x+24,mid,832,1,FX_MUTED);
    for(int tick=1;tick<16;tick++)mx_rect(x+24+52*tick,top,1,tick%4?5:11,FX_DIM);
    if(view->id==c->id){
        for(int i=0;i<TS_ACT_PIXELS;i++){
            int a=(int)(fminf(1,sqrtf(view->peak[i]))*(h/2-3));
            if(a)mx_rect(x+24+4*i,mid-a,3,2*a,(!kafka && (4*i<lo || 4*i>hi))?FX_MUTED:FX_CABLE);
        }
        for(int i=kafka?2:0;i>=0;i--){
            int at=x+24+(int)(SDL_clamp(view->position[i],0,1)*829);
            mx_rect(at,top,2,h,ink[i]);mx_rect(at-2,top,6,5,ink[i]);
        }
    }
    if(kafka){
        for(int j=0;j<3;j++){
            fx_panel_text(x+24+282*j,y+168,266,23,((const char*[]){"01  DELAY","02  SCRUB","03  SPAN"})[j],ink[j],2,1);
        }
        fx_panel_text(x+24,y+378,808,18,"TAPE CHARACTER   /   STEREO   /   DUCK   /   FILTER",FX_DIM,1,1);
    }else{
        mx_rect(x+24+lo,top,2,h,FX_FOCUS);mx_rect(x+24+hi,top,2,h,FX_FOCUS);
    }
    for(int j=0;j<(kafka?21:15);j++){
        SDL_Rect r;const FxInspectorControl *v=fx_inspector.control+fx_act_cell(kafka,j,&r);
        if(v->steps==1){fx_button(r.x,r.y+4,r.w,v->label,v->value>.5f);continue;}
        uint32_t color=kafka && j<12?ink[j%3]:FX_CABLE;
        fx_panel_text(r.x+1,r.y+2,r.w-2,22,v->label,FX_TEXT,2,1);
        int py=r.y+r.h-12;
        mx_rect(r.x,py,r.w,6,FX_BG);mx_rect(r.x,py,(int)(v->value*r.w),6,color);
        mx_rect(r.x+(int)((r.w-3)*v->value),py-3,3,12,FX_TEXT);
    }
    fx_panel_text(x+24,y+554,832,30,kafka?"CAPTURE TOGGLES HOLD    /    WHEEL TO ADJUST    /    RIGHT CLICK TO RESET":
                  "LIVE USES A LIVING BUFFER OR LOCAL AUDIO    /    RELOAD TILES ON PROJECT OPEN",FX_DIM,1,2);
}
static int fx_act_event(SDL_Event *e,int x,int y,int wheel,SDL_AudioDeviceID device,AudioState *audio,
                        TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    MatrixWindow *w=&matrix_window;
    const TsMatrixEffectControls *c=fx_act_card();
    int click=e->type==SDL_MOUSEBUTTONDOWN,left=click && e->button.button==SDL_BUTTON_LEFT;
    int dx=x-ACT_X,dy=y-ACT_Y;
    w->dirty=1;
    if(c && c->act==83){
        int key=e->type==SDL_KEYDOWN?e->key.keysym.sym:0;
        int ctrl=key && (e->key.keysym.mod&KMOD_CTRL);
        int bar=left && dy>=13 && dy<41;
        int save=(bar && dx>=636 && dx<742) || (ctrl && key==SDLK_RETURN);
        if(save && mx_editable()){
            TsMatrixEffectControls next=*c;
            snprintf(next.note,sizeof next.note,"%s",fx_note_draft);
            if(!ts_fx_set(&w->controls,mx_effect_slot(),&next))return 1;
            mx_commit_controls(device,audio,ui);
        }
        if(save || key==SDLK_ESCAPE || (bar && dx>=752 && dx<856)){
            SDL_StopTextInput();fx_canvas.popup=0;
        }else if(e->type==SDL_TEXTINPUT)fx_note_append(e->text.text);
        else if(key==SDLK_RETURN)fx_note_append("\n");
        else if(key==SDLK_BACKSPACE && *fx_note_draft)fx_note_draft[strlen(fx_note_draft)-1]=0;
        else if(ctrl && key==SDLK_v){char *t=SDL_GetClipboardText();fx_note_append(t);SDL_free(t);}
        return 1;
    }
    if(!c || (e->type==SDL_KEYDOWN && e->key.keysym.sym==SDLK_ESCAPE) ||
       (left && (dx<0 || dy<0 || dx>=880 || dy>=598 || (dy>=13 && dy<41 && dx>=786)))){
        w->drag=0;SDL_CaptureMouse(SDL_FALSE);fx_canvas.popup=0;return 1;
    }
    if(e->type==SDL_MOUSEBUTTONUP && w->drag==FX_ACT_DRAG){
        w->drag=0;SDL_CaptureMouse(SDL_FALSE);return 1;
    }
    if(!mx_editable())return 1;
    int program=ts_act_program(c->type),kafka=c->type==TS_MATRIX_FX_KAFKA;
    if(left && dy>=13 && dy<41){
        if(dx>=662 && dx<778)fx_inspector_toggle(device,audio,ui);
        else if(program)fx_program_action(c,dx,device,audio,ui,pages,bank);
        else if(kafka && dx>=364 && dx<654)
            fx_perform_voice(c,dx<532?TS_VOICE_HOLD_A:TS_VOICE_CLEAR,device,audio,ui,pages,bank);
        else if(!kafka && dx>=364 && dx<560)fx_load_tiles(c,dx>=484,device,audio,pages,bank);
        else if(!kafka && dx>=568 && dx<654)fx_perform_voice(c,TS_VOICE_STRIKE,device,audio,ui,pages,bank);
        return 1;
    }
    if(!w->pending)return 1;
    if(c->act==130 && left && dx>=28 && dx<853 && dy>=86 && dy<216){
        fx_inspector_set(fx_inspector.control+1,((dx-28)/33)/24.f,0,0,device,audio,ui);
        fx_perform_voice(c,TS_VOICE_STRIKE,device,audio,ui,pages,bank);
        return 1;
    }
    if(!program && !kafka && left && dx>=24 && dx<856 && dy>=79 && dy<225){
        act_region_anchor=(dx-24)/831.f;
        act_drag_at=-1;w->drag=FX_ACT_DRAG;SDL_CaptureMouse(SDL_TRUE);return 1;
    }
    if(w->drag==FX_ACT_DRAG && e->type==SDL_MOUSEMOTION){
        if(act_drag_at<0 && !kafka){
            float at=SDL_clamp((dx-24)/831.f,0,1);
            TsMatrixEffectControls v=*c;
            v.a=fminf(act_region_anchor,at);v.b=v.knob[F_END]?fmaxf(at,act_region_anchor):fabsf(at-act_region_anchor);
            if(ts_fx_set(&w->controls,fx_inspector.slot,&v))mx_commit_controls(device,audio,ui);
        }else if(act_drag_at>=0 && act_drag_at<fx_inspector.count)
            fx_inspector_set(fx_inspector.control+act_drag_at,(x-act_drag_x)/(float)act_drag_w,0,0,device,audio,ui);
        return 1;
    }
    if(!click && !wheel)return 1;
    for(int j=0;j<(program?9:kafka?21:15);j++){
        SDL_Rect r;int at=program?fx_program_cell(j,&r):fx_act_cell(kafka,j,&r);
        if(x<r.x || x>=r.x+r.w || y<r.y || y>=r.y+r.h)continue;
        const FxInspectorControl *v=fx_inspector.control+at;
        float value=(x-r.x)/(float)(r.w-1);
        int reset=click && e->button.button==SDL_BUTTON_RIGHT;
        if(wheel){
            float step=v->steps?1.f/v->steps:(SDL_GetModState()&KMOD_SHIFT)?.001f:.01f;
            if(!program && !kafka && at==2 && !(SDL_GetModState()&KMOD_SHIFT))step=1.f/48;
            value=v->value+wheel*step;
        }else if(left && v->steps==1)value=1-v->value;
        else if(left){
            act_drag_at=at;act_drag_x=r.x;act_drag_w=r.w-1;
            w->drag=FX_ACT_DRAG;SDL_CaptureMouse(SDL_TRUE);
        }else if(!reset)return 1;
        fx_inspector_set(v,value,reset,wheel,device,audio,ui);break;
    }
    return 1;
}
