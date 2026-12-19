/* The view follows the card's permanent ID. The audio thread owns all of the
   pitch history used for sound. These display samples are expendable. */
enum { AT_TRACE=321, AT_DRAG=171 };
static struct {
    TsAttractionMeter meter;
    struct { Uint32 at; float hz[2]; } trace[AT_TRACE];
    int cursor;
} at_view;
static void fx_attraction_open(uint32_t id)
{
    fx_cancel_gesture();fx_canvas.attraction=id;matrix_window.dirty=1;
    memset(&at_view,0,sizeof(at_view));
}
static const TsMatrixEffectControls *fx_attraction_card(void)
{
    TsMatrixControls *matrix=&matrix_window.controls;
    int slot=ts_fx_find(matrix,fx_canvas.attraction);
    const TsMatrixEffectControls *c=slot<0?NULL:ts_matrix_effect_at(matrix,slot);
    if(c && c->type==TS_MATRIX_FX_ATTRACTION)return c;
    fx_attraction_open(0);return NULL;
}
static void fx_attraction_poll(SDL_AudioDeviceID device,AudioState *audio)
{
    int slot=ts_fx_find(&matrix_window.controls,fx_canvas.attraction);
    TsAttractionMeter m={0};
    if(device)SDL_LockAudioDevice(device);
    ts_matrix_attraction_meter(&audio->sister.matrix_effects,slot,fx_canvas.attraction,&m);
    if(device)SDL_UnlockAudioDevice(device);
    at_view.meter=m;
    int i=at_view.cursor;
    at_view.trace[i].at=matrix_window.polled;
    memcpy(at_view.trace[i].hz,m.output,sizeof m.output);
    at_view.cursor=(i+1)%AT_TRACE;matrix_window.dirty=1;
}
static void fx_attraction_graph(void)
{
    float lo=1e6f,hi=0;
    for(int i=0;i<AT_TRACE;i++)if(matrix_window.polled-at_view.trace[i].at<=16000)
        for(int k=0;k<2;k++){
            float v=at_view.trace[i].hz[k];
            if(v>0){lo=fminf(v,lo);hi=fmaxf(v,hi);}
        }
    for(int i=0;i<=8;i++)mx_rect(126+i*86,218,1,164,FX_EDGE);
    for(int i=0;i<=4;i++)mx_rect(126,218+41*i,688,1,FX_EDGE);
    for(int i=0;i<=4;i++){
        char label[20];snprintf(label,sizeof label,"-%d S",16-4*i);
        mx_text(113+i*172,396,i==4?"NOW":label,FX_DIM,1);
    }
    if(!hi || !fx_stroke.coverage)return;
    float mid=(hi+lo)*.5f,span=fmaxf(1,(hi-lo)*1.25f);
    for(int i=0;i<3;i++){
        char label[20];snprintf(label,sizeof label,"%.2f",mid+(1-i)*span*.5f);
        mx_text(50,214+i*82,label,FX_DIM,1);
    }
    for(int k=0;k<2;k++){
        int connected=0;FxPoint last={0};uint32_t ink=k?FX_FOCUS:FX_CABLE;
        fx_stroke_begin();
        for(int j=0;j<AT_TRACE;j++){
            int i=(at_view.cursor+j)%AT_TRACE;
            Uint32 age=matrix_window.polled-at_view.trace[i].at;
            float hz=at_view.trace[i].hz[k];
            if(age>16000 || !(hz>0)){connected=0;continue;}
            FxPoint p=fx_device_point((FxPoint){814-age*(688.f/16000),300-(hz-mid)*164/span});
            if(connected)fx_stroke_segment(last,p);
            connected=1;last=p;
        }
        fx_stroke_end(ink);
        float v=at_view.meter.output[k];
        if(v>0)mx_rect(810,296-(int)lrintf((v-mid)*164/span),8,8,ink);
    }
}
/* Ranges use the same units as the labels. Fine wheel steps are independent
   of screen resolution, including one hundredth Hz for the beat. */
typedef struct {const char *name,*format;float min,max,step,fine,reset;} AtField;
static const AtField at_fields[]={
    {"STRENGTH","%.0f%%",0,100,5,1,100},{"GLIDE","%.2f S",.1f,60,1,.1f,12},
    {"MIN GAP","%.2f HZ",0,5,.1f,.01f,0},{"INTERVAL","%+.0f ST",-12,12,1,1,0},
    {"RANGE","%.0f HZ",0,4,1,1,3},{"CARVE","%.0f%%",0,100,5,1,0},
    {"PAIR A","%.1f HZ",40,880,1,.1f,110},{"PAIR GAP","%.2f HZ",0,20,.1f,.01f,1.5f},
    {"MIX","%.0f%%",0,100,5,1,100}
};
static float fx_attraction_value(const TsMatrixEffectControls *c,int i)
{
    const TsAttractionControls *a=&c->attraction;
    switch(i){
    case 0:return c->a*100;case 1:return fmaxf(.1f,c->b*60);case 2:return c->c*5;
    case 3:return a->interval;case 4:return a->range;case 5:return a->carve;
    case 6:return a->base10*.1f;case 7:return a->spread100*.01f;default:return c->mix*100;
    }
}
static void fx_attraction_set(TsMatrixEffectControls *c,int i,float value)
{
    const AtField *f=&at_fields[i];TsAttractionControls *a=&c->attraction;
    float v=SDL_clamp(roundf(value/f->fine)*f->fine,f->min,f->max);
    switch(i){
    case 0:c->a=v/100;break;case 1:c->b=v/60;break;case 2:c->c=v/5;break;
    case 3:a->interval=(int8_t)lrintf(v);break;case 4:a->range=(uint8_t)lrintf(v);break;
    case 5:a->carve=(uint8_t)lrintf(v);break;case 6:a->base10=(uint16_t)lrintf(v*10);break;
    case 7:a->spread100=(uint16_t)lrintf(v*100);break;default:c->mix=v/100;break;
    }
}
static TsUiRect fx_attraction_bar(int i)
{return (TsUiRect){48+410*(i%3),522+75*(i/3),362,60};}
enum { AT_LIVE,AT_STUDY,AT_RESET,AT_MOVE_A,AT_MOVE_B,AT_MOVE_BOTH,AT_PULL,AT_BYPASS,AT_BACK };
static const TsUiRect at_buttons[]={
    {32,85,160,28},{200,85,160,28},{368,85,148,28},
    {622,85,64,28},{694,85,64,28},{766,85,90,28},
    {875,85,373,28},{889,24,155,28},{1056,24,192,28}
};
static int fx_attraction_paint(void)
{
    const TsMatrixEffectControls *c=fx_attraction_card();if(!c)return 0;
    const TsAttractionControls *a=&c->attraction;TsAttractionMeter *m=&at_view.meter;
    char label[144];
    snprintf(label,sizeof label,"ATTRACTION #%u",(unsigned)c->id);
    mx_text(32,27,label,FX_CABLE,2);mx_text(345,27,"WHERE THEY MEET",FX_TEXT,2);
    mx_rect(32,66,1216,1,FX_EDGE);mx_text(552,93,"MOVE",FX_DIM,2);
    const char *names[]={"LIVE INPUTS","STUDY PAIR","90 BPM","A","B","BOTH",
        a->pull?"RELEASE":"ATTRACT",c->enabled?"BYPASS":"BYPASSED","BACK TO FX"};
    int on[]={!a->pair,a->pair,0,a->move==TS_ATTRACT_A,a->move==TS_ATTRACT_B,
              a->move==TS_ATTRACT_BOTH,a->pull,!c->enabled,0};
    for(int i=0;i<(int)SDL_arraysize(at_buttons);i++){
        TsUiRect b=at_buttons[i];fx_button(b.x,b.y,b.w,names[i],on[i]);
    }
    mx_rect(32,136,818,286,FX_PANEL);mx_rect(866,136,382,286,FX_PANEL);
    for(int k=0;k<2;k++){
        uint32_t ink=k?FX_FOCUS:FX_CABLE;int x=54+k*405;
        if(m->input[k]>0)snprintf(label,sizeof label,"%c   %.2f HZ",'A'+k,m->output[k]);
        else snprintf(label,sizeof label,"%c   --- HZ",'A'+k);
        mx_text(x,157,label,ink,2);
        if(m->input[k]>0)snprintf(label,sizeof label,"INPUT %.2f HZ     MOVE %+.2f HZ",m->input[k],m->output[k]-m->input[k]);
        else snprintf(label,sizeof label,"WAITING FOR %c",'A'+k);
        mx_text(x,185,label,FX_DIM,1);
    }
    fx_attraction_graph();
    int ready=m->input[0]>0 && m->input[1]>0;
    float beat=fabsf(m->output[1]-m->output[0]);
    mx_text(891,157,"BEAT",FX_DIM,2);
    if(ready)snprintf(label,sizeof label,"%.2f HZ",beat);else strcpy(label,"--- HZ");
    mx_text(1010,157,label,FX_TEXT,2);
    if(ready && beat<20)snprintf(label,sizeof label,"%.1f BPM",beat*60);
    else strcpy(label,ready?"ABOVE PULSE RANGE":"--- BPM");
    mx_text(891,195,label,FX_FOCUS,2);
    for(int j=0;j<3;j++){
        int n=j?j+2:1,y=239+35*j;
        mx_text(891,y,j==0?"1X  LOW":j==1?"3X  MID":"4X  HIGH",FX_DIM,1);
        float p=.5f+.5f*cosf(6.283185307f*n*m->phase);
        mx_rect(980,y,240,9,FX_EDGE);if(ready && beat<20)mx_rect(980,y,(int)(240*p*p*p*p),9,j?FX_CABLE:FX_FOCUS);
    }
    const char *state=!c->enabled?"BYPASSED":!ready?"WAITING FOR TONES":!a->pull?"FREE":
        !m->in_range?"OUT OF RANGE":!m->strength?"ZERO STRENGTH":m->progress>=1?"HOLDING":"APPROACHING";
    mx_text(891,351,state,FX_TEXT,2);
    mx_rect(891,388,330,6,FX_EDGE);mx_rect(891,388,(int)(330*m->progress),6,FX_CABLE);
    mx_text(32,448,a->pair?"STUDY PAIR  /  90 BPM RECALLS 110 + 111.50 HZ AND A 12 S GLIDE":
        "LIVE INPUTS  /  A UPPER  +  B LOWER  /  ONE STABLE NOTE PER INPUT",FX_TEXT,2);
    if(!ready)strcpy(label,"PATCH THE OUTPUT OF THIS CARD TO OUT AND START AUDIO.");
    else snprintf(label,sizeof label,"LIVE PULL   %.0f%% STRENGTH    %.2f S GLIDE    %.2f HZ MIN GAP    /    INTERVAL IS B RELATIVE TO A",m->strength*100,m->seconds,m->gap);
    mx_text(32,479,label,FX_DIM,1);
    for(int i=0;i<(int)SDL_arraysize(at_fields);i++){
        TsUiRect r=fx_attraction_bar(i);const AtField *f=&at_fields[i];
        float v=fx_attraction_value(c,i);int available=a->pair || (i!=6 && i!=7);
        uint32_t ink=available?(i<3?FX_CABLE:FX_FOCUS):FX_DIM;
        mx_rect(r.x-16,r.y-8,r.w+32,66,FX_PANEL);
        mx_text(r.x,r.y+6,f->name,available?FX_TEXT:FX_DIM,2);
        snprintf(label,sizeof label,f->format,i==4?ts_attraction_range((int)v):v);
        mx_text(r.x+209,r.y+6,label,ink,2);
        int w=(int)lrintf((r.w-4)*(v-f->min)/(f->max-f->min));
        mx_rect(r.x,r.y+37,r.w,4,FX_EDGE);mx_rect(r.x,r.y+37,w,4,fx_tint(ink,FX_PANEL));
        mx_rect(r.x+w,r.y+32,4,14,ink);
    }
    mx_text(32,761,"DRAG OR WHEEL    /    SHIFT + WHEEL FOR FINE TUNING    /    RIGHT CLICK TO RESET    /    ESC TO RETURN",FX_DIM,1);
    mx_text(32,793,"CARVE OPENS LOW, MID AND HIGH BANDS AT 1X, 3X AND 4X THE BEAT.",FX_CABLE,1);
    return 1;
}
static int fx_attraction_inside(TsUiRect b,int x,int y)
{return x>=b.x && y>=b.y && x<b.x+b.w && y<b.y+b.h;}
static int fx_attraction_event(SDL_Event *e,int x,int y,int wheel,SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui)
{
    MatrixWindow *w=&matrix_window;
    const TsMatrixEffectControls *c=fx_attraction_card();if(!c)return 1;
    if(e->type==SDL_KEYDOWN || e->type==SDL_KEYUP){
        if(e->key.keysym.sym==SDLK_ESCAPE){if(e->type==SDL_KEYDOWN)fx_attraction_open(0);return 1;}
        /* Keep transport and project shortcuts, suppress hidden canvas edits. */
        return !(mosaic_transport_shortcut(e) || e->key.keysym.sym==SDLK_F10 ||
                 (e->key.keysym.sym==SDLK_s && (e->key.keysym.mod&KMOD_CTRL)));
    }
    if(e->type==SDL_MOUSEBUTTONUP){w->drag=0;SDL_CaptureMouse(SDL_FALSE);return 1;}
    int down=e->type==SDL_MOUSEBUTTONDOWN,left=down && e->button.button==SDL_BUTTON_LEFT;
    int drag=e->type==SDL_MOUSEMOTION && w->drag>=AT_DRAG && w->drag<AT_DRAG+9;
    if(!wheel && !down && !drag)return 1;
    TsMatrixEffectControls next=*c;TsAttractionControls *a=&next.attraction;
    if(left)for(int i=0;i<(int)SDL_arraysize(at_buttons);i++){
        if(!fx_attraction_inside(at_buttons[i],x,y))continue;
        switch(i){
        case AT_BACK:fx_attraction_open(0);return 1;
        case AT_RESET:*a=ts_attraction_default();a->pair=1;next.a=1;next.b=.2f;next.c=0;break;
        case AT_LIVE:case AT_STUDY:if(a->pair!=(i==AT_STUDY)){a->pair=i==AT_STUDY;a->pull=0;}break;
        case AT_MOVE_A:a->move=TS_ATTRACT_A;break;
        case AT_MOVE_B:a->move=TS_ATTRACT_B;break;
        case AT_MOVE_BOTH:a->move=TS_ATTRACT_BOTH;break;
        case AT_PULL:a->pull=!a->pull;break;
        case AT_BYPASS:next.enabled=!next.enabled;break;
        }
    }
    for(int i=0;i<(int)SDL_arraysize(at_fields);i++){
        TsUiRect r=fx_attraction_bar(i);const AtField *f=&at_fields[i];
        if(!a->pair && (i==6 || i==7))continue;
        if(drag?w->drag!=AT_DRAG+i:!fx_attraction_inside(r,x,y))continue;
        if(wheel)fx_attraction_set(&next,i,fx_attraction_value(c,i)+wheel*((SDL_GetModState()&KMOD_SHIFT)?f->fine:f->step));
        else if(down && e->button.button==SDL_BUTTON_RIGHT)fx_attraction_set(&next,i,f->reset);
        else if(left || drag){
            if(left){w->drag=AT_DRAG+i;SDL_CaptureMouse(SDL_TRUE);}
            fx_attraction_set(&next,i,f->min+(f->max-f->min)*SDL_clamp((x-r.x)/(float)(r.w-4),0,1));
        }
        break;
    }
    if(memcmp(&next,c,sizeof next) && mx_editable()){
        int slot=ts_fx_find(&w->controls,fx_canvas.attraction);
        int changed_pair=next.attraction.pair!=c->attraction.pair;
        if(ts_fx_set(&w->controls,slot,&next)){
            if(changed_pair)memset(&at_view,0,sizeof at_view);
            mx_commit_controls(device,audio,ui);ui->project_modified=1;
        }
    }
    return 1;
}
