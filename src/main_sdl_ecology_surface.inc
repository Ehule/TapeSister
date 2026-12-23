/* A surface belongs to one group. Its saved bindings use stable instance
   IDs and SunVox patch IDs. A replaced or missing member stays inert. */
enum { FX_ECO_SURFACE=7, ECO_DRAG=166, PANEL_X=(MATRIX_W-1024)/2, PANEL_Y=(MATRIX_H-614)/2 };
static const char *const eco_widgets[]={"EMPTY","KNOB","XY PAD","SWITCH","METER","WAVE"};
static struct {
    uint32_t group,serial[TS_PANEL_SLOTS];
    int edit,at,start_y;
    float start_value;
    TsStereoFrame samples[TS_PANEL_SLOTS][TS_PANEL_TRACE];
} eco_surface;

static const TsMatrixEffectControls *eco_member(uint32_t id)
{
    MatrixWindow *w=&matrix_window;
    if(!id || !w->layout)return NULL;
    for(int i=0;i<w->layout->canvas_count;i++){
        const TsFxCanvasPosition *p=w->layout->canvas+i;
        if(p->kind==4 && p->id==id && p->group==eco_surface.group){
            int slot=ts_fx_find(&w->controls,id);
            return slot<0?NULL:ts_matrix_effect_at(&w->controls,slot);
        }
    }
    return NULL;
}
static const TsMatrixEffectControls *eco_next_member(uint32_t id,int dir)
{
    TsMatrixLayout *l=matrix_window.layout;
    int pos=dir>0?-1:l->canvas_count;
    for(int i=0;i<l->canvas_count;i++)if(l->canvas[i].kind==4 && l->canvas[i].id==id){pos=i;break;}
    for(int i=0;i<l->canvas_count;i++){
        pos=(pos+dir+l->canvas_count)%l->canvas_count;
        TsFxCanvasPosition *p=l->canvas+pos;
        if(p->kind==4 && p->group==eco_surface.group && p->id<=UINT32_MAX){
            const TsMatrixEffectControls *v=eco_member((uint32_t)p->id);
            if(v)return v;
        }
    }
    return NULL;
}
static const TsMatrixEffectControls *eco_bound(const TsPanelControl *a)
{
    const TsMatrixEffectControls *v=eco_member(a->target);
    if(!v || v->type!=a->type || (v->type==TS_MATRIX_FX_SUNVOX && v->sunvox.patch!=a->patch))return NULL;
    return v;
}
static int eco_field(const TsMatrixEffectControls *v,int from,int dir,int avoid)
{
    /* Lane-rate modulation is a relative multiplier, not an absolute value. */
    for(int j=0;j<TS_MOD_FIELDS;j++){
        from=(from+dir+TS_MOD_FIELDS)%TS_MOD_FIELDS;
        if(from!=avoid && !(from>=TS_MOD_RATE && from<TS_MOD_MACRO) &&
           ts_mod_field_available(v,0,from))return from;
    }
    return -1;
}
static void eco_bind(TsPanelControl *a,const TsMatrixEffectControls *v,int kind)
{
    *a=(TsPanelControl){0};if(!kind || !v)return;
    int x=eco_field(v,v->type==TS_MATRIX_FX_SUNVOX?TS_MOD_SUNVOX-1:-1,1,-1);
    int y=eco_field(v,x,1,x);
    if(kind==TS_PANEL_XY && y<0)kind=TS_PANEL_KNOB;
    a->target=v->id;a->type=v->type;a->kind=kind;
    a->x=x<0?0:x;a->y=y<0?0:y;
    a->patch=v->type==TS_MATRIX_FX_SUNVOX?v->sunvox.patch:0;
}
static int eco_axis(const TsMatrixEffectControls *v,unsigned field,TsModMap *m)
{
    *m=(TsModMap){.target=v->id,.type=v->type,.enabled=1,.field=field,.high=1};
    return ts_mod_bind(v,m);
}
static void eco_surface_open(uint32_t group)
{
    TsFxCanvasGroup *g=fx_group(group);if(!g)return;
    memset(&eco_surface,0,sizeof eco_surface);eco_surface.group=group;
    if(!eco_next_member(0,1)){strcpy(matrix_window.status,"GROUP SOME EFFECT CARDS FIRST");return;}
    eco_surface.edit=1;
    for(int i=0;i<TS_PANEL_SLOTS;i++)if(g->panel[i].kind)eco_surface.edit=0;
    fx_canvas.popup=FX_ECO_SURFACE;matrix_window.dirty=1;
}
static void eco_surface_capture(SDL_AudioDeviceID device,AudioState *audio)
{
    if(fx_canvas.popup!=FX_ECO_SURFACE)return;
    TsFxCanvasGroup *g=fx_group(eco_surface.group);if(!g)return;
    for(int i=0;i<TS_PANEL_SLOTS;i++){
        const TsPanelControl *a=g->panel+i;
        if(a->kind!=TS_PANEL_WAVE && a->kind!=TS_PANEL_METER)continue;
        int slot=ts_fx_find(&matrix_window.controls,a->target);uint32_t serial=0;
        int ok=0;TsStereoFrame *spare=NULL;
        for(int attempt=0;attempt<2;attempt++){
            if(attempt && !(spare=malloc(sizeof eco_surface.samples[i])))break;
            if(device)SDL_LockAudioDevice(device);
            ok=ts_matrix_trace(&audio->sister.matrix_effects,slot,a->target,eco_surface.samples[i],&serial,&spare);
            if(device)SDL_UnlockAudioDevice(device);
            if(ok>=0)break;
        }
        free(spare);
        if(ok!=1 || serial==eco_surface.serial[i])memset(eco_surface.samples[i],0,sizeof eco_surface.samples[i]);
        eco_surface.serial[i]=serial;
    }
    matrix_window.dirty=1;
}
static SDL_Rect eco_cell(int i)
{return (SDL_Rect){PANEL_X+20+248*(i%4),PANEL_Y+65+196*(i/4),240,188};}
static void eco_arc(int x,int y,float value,uint32_t ink)
{
    for(int i=0;i<=64;i++){
        double a=2.35619449+4.71238898*i/64.;
        float c=(float)cos(a),s=(float)sin(a);
        fx_line(x+35*c,y+35*s,x+40*c,y+40*s,i<=value*64?ink:FX_EDGE);
    }
    double a=2.35619449+4.71238898*value;
    fx_line(x,y,x+31*cos(a),y+31*sin(a),FX_TEXT);
    mx_rect(x-2,y-2,5,5,ink);
}
static void eco_trace_draw(int i,int kind,int x,int y,uint32_t ink)
{
    for(int ch=0;ch<2;ch++){
        int mid=y+74+ch*44;float peak=0,last=0;
        mx_rect(x+20,mid,200,1,FX_EDGE);
        for(int k=0;k<TS_PANEL_TRACE;k++){
            TsStereoFrame s=eco_surface.samples[i][k];
            float v=ch?s.r:s.l;peak=fmaxf(peak,fabsf(v));
            float d=SDL_clamp(v*36,-20.f,20.f);
            if(kind==TS_PANEL_WAVE && k)fx_line(x+20+(k-1)*200.f/(TS_PANEL_TRACE-1),mid-last,
                                                x+20+k*200.f/(TS_PANEL_TRACE-1),mid-d,ch?FX_FOCUS:ink);
            last=d;
        }
        if(kind==TS_PANEL_METER){
            float db=20*log10f(fmaxf(1e-5f,peak));int n=SDL_clamp((int)((db+60)*.5f),0,30);
            for(int k=0;k<30;k++)mx_rect(x+16+k*7,mid-12,5,18,k>=n?FX_EDGE:k>=27?FX_FOCUS:ink);
            char text[36];snprintf(text,sizeof text,"%c    %+.1f dBFS",ch?'R':'L',db);
            fx_panel_text(x+17,mid+9,210,16,text,FX_DIM,1,1);
        }
    }
}
static void eco_cell_draw(const TsPanelControl *a,int i)
{
    SDL_Rect b=eco_cell(i);int x=b.x,y=b.y,active=i==eco_surface.at;
    char s[96],name[70],yn[70];
    const TsMatrixEffectControls *v=eco_bound(a);
    uint32_t ink=fx_color(1+i);
    mx_rect(x,y,b.w,b.h,active?FX_FOCUS:FX_EDGE);mx_rect(x+2,y+2,b.w-4,b.h-4,FX_BG);
    snprintf(s,sizeof s,"%02d    %s",i+1,eco_widgets[a->kind]);
    fx_panel_text(x+15,y+9,208,19,s,ink,1,1);
    if(!a->kind || !v){
        fx_panel_text(x+36,y+84,180,28,a->kind?"UNLINKED":eco_surface.edit?"+ SELECT":"-",FX_DIM,2,1);return;
    }
    snprintf(s,sizeof s,"%s  #%u",ts_matrix_effect_name(v->type),v->id);
    fx_panel_text(x+15,y+28,212,22,s,FX_TEXT,1,1);
    if(a->kind==TS_PANEL_SWITCH){
        mx_rect(x+60,y+73,120,48,v->enabled?ink:FX_EDGE);
        mx_rect(x+(v->enabled?134:66),y+79,40,36,FX_BG);
        fx_panel_text(x+82,y+148,125,25,v->enabled?"ON":"BYPASS",FX_TEXT,2,1);
    }else if(a->kind==TS_PANEL_WAVE || a->kind==TS_PANEL_METER){
        eco_trace_draw(i,a->kind,x,y,ink);
        fx_panel_text(x+16,y+161,207,17,a->kind==TS_PANEL_WAVE?"L + R   /   OUTPUT":"PEAK   /   OUTPUT",FX_DIM,1,1);
    }else{
        TsModMap m;if(!eco_axis(v,a->x,&m))return;
        float a1=SDL_clamp(ts_mod_parameter_normalized(v,&m),0.f,1.f);
        ts_mod_parameter_name(v,0,a->x,name,sizeof name);
        if(a->kind==TS_PANEL_XY){
            if(!eco_axis(v,a->y,&m))return;
            float a2=SDL_clamp(ts_mod_parameter_normalized(v,&m),0.f,1.f);
            ts_mod_parameter_name(v,0,a->y,yn,sizeof yn);
            for(int k=0;k<=4;k++){
                mx_rect(x+20+50*k,y+54,1,89,FX_EDGE);mx_rect(x+20,y+54+22*k,201,1,FX_EDGE);
            }
            int px=x+20+(int)(a1*200),py=y+142-(int)(a2*88);
            mx_rect(px,y+54,1,89,ink);mx_rect(x+20,py,201,1,ink);mx_rect(px-4,py-4,9,9,FX_FOCUS);
            snprintf(s,sizeof s,"X  %.50s",name);fx_panel_text(x+15,y+150,208,17,s,FX_TEXT,1,1);
            snprintf(s,sizeof s,"Y  %.50s",yn);fx_panel_text(x+15,y+166,208,17,s,FX_TEXT,1,1);
        }else{
            eco_arc(x+120,y+96,a1,ink);
            ts_mod_parameter_value(v,0,a->x,a1,s,sizeof s);
            fx_panel_text(x+81,y+125,137,20,s,FX_FOCUS,1,1);
            fx_panel_text(x+15,y+155,212,22,name,FX_TEXT,1,1);
        }
    }
}
static void eco_surface_paint(void)
{
    TsFxCanvasGroup *g=fx_group(eco_surface.group);
    if(!g){fx_canvas.popup=0;return;}
    int x=PANEL_X,y=PANEL_Y;char label[108];
    mx_rect(x,y,1024,614,FX_CABLE);mx_rect(x+2,y+2,1020,610,FX_PANEL);
    snprintf(label,sizeof label,"ECOLOGY    /    %s",g->name);
    fx_panel_text(x+21,y+21,638,25,label,FX_FOCUS,2,1);
    fx_button(x+690,y+15,105,"PLAY",!eco_surface.edit);fx_button(x+801,y+15,105,"DESIGN",eco_surface.edit);
    fx_button(x+924,y+15,80,"ESC",0);
    for(int i=0;i<TS_PANEL_SLOTS;i++)eco_cell_draw(g->panel+i,i);
    const TsPanelControl *a=g->panel+eco_surface.at;
    if(eco_surface.edit){
        for(int i=0;i<TS_PANEL_KINDS;i++)fx_button(x+20+i*132,y+467,126,eco_widgets[i],a->kind==i);
        fx_button(x+834,y+467,170,"QUICK SET",0);
        const TsMatrixEffectControls *v=eco_bound(a);
        const char *labels[]={"CARD","X","Y"};
        for(int i=0;i<3;i++){
            if(!a->kind || (i && a->kind!=TS_PANEL_XY && (i>1 || a->kind!=TS_PANEL_KNOB)))break;
            int px=x+20+330*i;
            char name[80]="RELINK";
            if(v && !i)snprintf(name,sizeof name,"%s #%u",ts_matrix_effect_name(v->type),v->id);
            else if(v)ts_mod_parameter_name(v,0,i==1?a->x:a->y,name,sizeof name);
            snprintf(label,sizeof label,"%s   %s",labels[i],name);
            fx_button(px,y+516,38,"<",0);fx_panel_text(px+47,y+522,228,22,label,FX_TEXT,1,1);
            fx_button(px+282,y+516,38,">",0);
        }
        fx_panel_text(x+24,y+569,975,28,"SELECT A SLOT AND A CONTROL. USE THE ARROWS TO ASSIGN IT. QUICK SET FILLS EMPTY SLOTS.",FX_DIM,1,1);
    }else{
        fx_panel_text(x+25,y+486,960,25,"DRAG KNOBS UP OR DOWN     /     WHEEL FOR SMALL CHANGES     /     CLICK A SWITCH TO BYPASS",FX_TEXT,1,1);
        fx_panel_text(x+25,y+533,960,27,"TAB    DESIGN OR PLAY             ESC    BACK TO CANVAS",FX_DIM,1,1);
    }
}

static void eco_quick_set(TsFxCanvasGroup *g)
{
    static const int kinds[]={TS_PANEL_XY,TS_PANEL_KNOB,TS_PANEL_KNOB,TS_PANEL_SWITCH,
        TS_PANEL_KNOB,TS_PANEL_XY,TS_PANEL_METER,TS_PANEL_WAVE};
    const TsMatrixEffectControls *v=eco_next_member(0,1);
    for(int i=0;v && i<TS_PANEL_SLOTS;i++){
        if(v->type==TS_MATRIX_FX_MODULATOR)v=eco_next_member(v->id,1);
        if(!g->panel[i].kind){
            eco_bind(g->panel+i,v,kinds[i]);
            if(i==4)g->panel[i].x=TS_MOD_MIX;
        }
        if(i!=6)v=eco_next_member(v->id,1);
    }
}
static void eco_surface_set(const TsPanelControl *a,float x,float y,SDL_AudioDeviceID device,
                            AudioState *audio,TsUiState *ui)
{
    MatrixWindow *w=&matrix_window;
    const TsMatrixEffectControls *src=eco_bound(a);
    if(!src || !mx_editable() || !w->pending)return;
    TsMatrixEffectControls v=*src;TsModMap m;
    if(a->kind==TS_PANEL_SWITCH)v.enabled=!v.enabled;
    else if(a->kind==TS_PANEL_XY || a->kind==TS_PANEL_KNOB){
        if(!eco_axis(&v,a->x,&m) || !ts_mod_apply(&v,&m,x))return;
        if(a->kind==TS_PANEL_XY && (!eco_axis(&v,a->y,&m) || !ts_mod_apply(&v,&m,y)))return;
    }else return;
    if(!ts_matrix_effect_valid(&v) || !ts_fx_set(&w->controls,ts_fx_find(&w->controls,a->target),&v))return;
    mx_commit_controls(device,audio,ui);
}
static int eco_surface_event(SDL_Event *e,int x,int y,int wheel,SDL_AudioDeviceID device,
                             AudioState *audio,TsUiState *ui)
{
    MatrixWindow *w=&matrix_window;
    TsFxCanvasGroup *g=fx_group(eco_surface.group);
    int left=e->type==SDL_MOUSEBUTTONDOWN && e->button.button==SDL_BUTTON_LEFT;
    int key=e->type==SDL_KEYDOWN?e->key.keysym.sym:0;
    int dx=x-PANEL_X,dy=y-PANEL_Y;
    w->dirty=1;
    if(!g || key==SDLK_ESCAPE || (left && dx>=924 && dx<1004 && dy>=15 && dy<43)){
        w->drag=0;SDL_CaptureMouse(SDL_FALSE);fx_canvas.popup=0;return 1;
    }
    if(e->type==SDL_MOUSEBUTTONUP && w->drag==ECO_DRAG){
        w->drag=0;SDL_CaptureMouse(SDL_FALSE);return 1;
    }
    if(w->drag!=ECO_DRAG){
        if(key==SDLK_TAB){eco_surface.edit^=1;return 1;}
        if(left && dy>=15 && dy<43 && dx>=690 && dx<906){eco_surface.edit=dx>=801;return 1;}
        if(!left && !wheel)return 1;
    }
    if(!mx_editable() || !w->pending)return 1;
    int at=-1;
    for(int i=0;i<TS_PANEL_SLOTS;i++){
        SDL_Rect b=eco_cell(i);
        if(x>=b.x && x<b.x+b.w && y>=b.y && y<b.y+b.h)at=i;
    }
    if(eco_surface.edit){
        if(!left)return 1;
        if(at>=0){eco_surface.at=at;return 1;}
        TsPanelControl *a=g->panel+eco_surface.at;
        const TsMatrixEffectControls *v=eco_bound(a);
        if(dy>=467 && dy<495 && dx>=20 && dx<812){
            int kind=(dx-20)/132;
            if(v && a->kind==kind)return 1;
            if(!v)v=eco_next_member(0,1);
            eco_bind(a,v,kind);
        }else if(dy>=467 && dy<495 && dx>=834 && dx<1004)eco_quick_set(g);
        else if(a->kind && dy>=516 && dy<544 && dx>=20 && dx<1010){
            int which=(dx-20)/330,part=(dx-20)%330;
            int dir=part<38?-1:part>=282 && part<320?1:0;
            if(!dir)return 1;
            if(!which)eco_bind(a,eco_next_member(a->target,dir),a->kind);
            else if(v && (a->kind==TS_PANEL_XY || (which==1 && a->kind==TS_PANEL_KNOB))){
                int axis=which==1?a->x:a->y;
                int f=eco_field(v,axis,dir,a->kind==TS_PANEL_XY?(which==1?a->y:a->x):-1);
                if(f>=0){if(which==1)a->x=f;else a->y=f;}
            }
        }
        return 1;
    }
    if(w->drag==ECO_DRAG){
        if(e->type!=SDL_MOUSEMOTION)return 1;
        at=eco_surface.at;
    }
    if(at<0)return 1;
    eco_surface.at=at;
    const TsPanelControl *a=g->panel+at;
    const TsMatrixEffectControls *v=eco_bound(a);if(!v)return 1;
    TsModMap m;
    if(a->kind==TS_PANEL_SWITCH && left)eco_surface_set(a,0,0,device,audio,ui);
    if((a->kind==TS_PANEL_KNOB || a->kind==TS_PANEL_XY) && eco_axis(v,a->x,&m)){
        float value=ts_mod_parameter_normalized(v,&m);
        if(wheel){
            if(a->kind==TS_PANEL_KNOB)eco_surface_set(a,value+wheel*.01f,0,device,audio,ui);
            return 1;
        }
        if(left){
            eco_surface.start_y=y;eco_surface.start_value=value;w->drag=ECO_DRAG;SDL_CaptureMouse(SDL_TRUE);
        }
        SDL_Rect b=eco_cell(at);
        if(a->kind==TS_PANEL_XY)eco_surface_set(a,(x-b.x-20)/200.f,(b.y+142-y)/88.f,device,audio,ui);
        else if(!left)eco_surface_set(a,eco_surface.start_value+(eco_surface.start_y-y)/160.f,0,device,audio,ui);
    }
    return 1;
}
