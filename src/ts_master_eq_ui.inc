TsEqCaptureVisual ts_ui_eq_capture_visual(const TsUiState *ui,int state)
{
    if(state<0 || state>1 || !(ui->config.eq_morph.captured&(1u<<state)))return TS_EQ_CAPTURE_EMPTY;
    if(!ui->eq_morph_running && ui->eq_morph_selected==state+1) {
        if(!ts_master_eq_matches(&ui->config.master_eq,&ui->config.eq_morph.state[state]))return TS_EQ_CAPTURE_CHANGED;
        if(ui->eq_morph_editing)return TS_EQ_CAPTURE_EDITING;
    }
    return TS_EQ_CAPTURE_READY;
}
void ts_ui_eq_morph_status(const TsUiState *ui,char *out,size_t size)
{
    const TsEqMorph *m=&ui->config.eq_morph;
    if(ui->eq_morph_running) {
        snprintf(out,size,"RUNNING %s / %.1F%% B / %s / %s",ui->eq_morph_reverse?"B > A":"A > B",
            100*ui->eq_morph_position,m->loop?"LOOP":"ONCE",
            !ui->config.master_eq.enabled?"EQ BYPASSED":ts_master_eq_matches(&m->state[0],&m->state[1])?"A = B: SAME CURVE":"STOP HOLDS CURVE");return;
    }
    int state=ui->eq_morph_selected-1;
    if(state>=0 && state<2) {
        TsEqCaptureVisual visual=ts_ui_eq_capture_visual(ui,state);
        if(visual==TS_EQ_CAPTURE_EMPTY)snprintf(out,size,"EDIT %c / EMPTY / LIVE CURVE KEPT / CLICK CAP %c TO SAVE",'A'+state,'A'+state);
        else if(visual==TS_EQ_CAPTURE_CHANGED)snprintf(out,size,"EDIT %c / CHANGED - NOT CAPTURED / CLICK CAP %c TO SAVE",'A'+state,'A'+state);
        else snprintf(out,size,"%s %c / %s",visual==TS_EQ_CAPTURE_EDITING?"EDIT":"AT",'A'+state,
            m->captured!=3?"CAPTURE OTHER END TO PLAY":ts_master_eq_matches(&m->state[0],&m->state[1])?
            "A = B: SAME CURVE / EDIT THEN CAPTURE":"A+B READY / PLAY STARTS A > B");
    } else if(m->captured!=3)snprintf(out,size,"A %s / B %s / CAPTURE BOTH TO PLAY",m->captured&1?"READY":"EMPTY",m->captured&2?"READY":"EMPTY");
    else snprintf(out,size,"%s / A+B READY / PLAY STARTS A > B",ui->eq_morph_editing?"LIVE EDIT - NOT CAPTURED":"STOPPED / CURVE HELD");
}
void ts_ui_eq_morph_help(const TsUiState *ui,int x,int y,char *out,size_t size)
{
    if(!size)return;
    out[0]=0;
    if(ui->canvas_eq_open || y<220 || y>=250)return;
    int state=x>=20 && x<82?0:x>=116 && x<178?1:-1;
    if(state>=0) {
        static const char *const states[]={"EMPTY","CAPTURED","EDITING","CHANGED - NOT CAPTURED"};
        snprintf(out,size,"CAP %c: %s. %s",'A'+state,states[ts_ui_eq_capture_visual(ui,state)],
            ui->eq_morph_running?"Running: right-click recalls for editing; middle clears. Stop before saving.":
            "Left saves the current EQ; right recalls to edit (even empty); middle clears this capture.");
    } else if((x>=88 && x<110) || (x>=184 && x<206)) {
        state=x>=184;
        snprintf(out,size,"%c: recall for editing and stop the timer. Highlight marks the selected state. Empty keeps the live curve; CAP %c saves it.",'A'+state,'A'+state);
    } else if(x>=220 && x<362)snprintf(out,size,"TIME per leg. Drag/wheel; Shift-wheel: 0.1s; right: 4 minutes. Changes apply next leg. INI eq_morph_max_seconds extends range.");
    else if(x>=370 && x<438)snprintf(out,size,"LOOP: A > B > A continuously; Time applies to each leg. Off finishes the current leg and holds its destination.");
    else if(x>=444 && x<514)snprintf(out,size,"%s",ui->eq_morph_running?
        "RUNNING: follows the audio clock, even with this view closed. Clicking again keeps moving. STOP holds; then PLAY restarts at A.":
        ui->config.eq_morph.captured==3?"PLAY: recalls saved A, then moves to saved B over Time. Unsaved changes are not captured. Loop repeats both directions.":
        "WAIT: capture A and B first. Set the first curve, CAP A; set the second curve, CAP B; then PLAY.");
    else if(x>=520 && x<568)snprintf(out,size,"STOP: freeze the current curve for editing. Captures stay saved. PLAY starts again at A. Right-click a CAP recalls its saved curve.");
    else if(x>=580 && x<620)snprintf(out,size,"Progress is the amount of B in the blend. A/B marks the selected state when stopped; LIVE is a held blend. Amber means unsaved edits.");
}
static uint32_t eq_capture_ink(TsEqCaptureVisual state)
{
    static const TsThemeRole roles[]={TS_COLOR_DIM,TS_COLOR_DATA4,TS_COLOR_DATA3,TS_COLOR_DATA1};
    static const uint32_t defaults[]={RGB(142,151,163),RGB(105,229,153),RGB(119,190,255),RGB(255,193,92)};
    return ts_theme_color(active_palette(),TS_THEME_EQ,roles[state],defaults[state]);
}
static void eq_capture_button(TsFramebuffer *fb,const TsUiState *ui,int state)
{
    static const char *const names[]={"EMPTY","READY","EDIT","CHANGED"};
    TsEqCaptureVisual visual=ts_ui_eq_capture_visual(ui,state);
    uint32_t ink=eq_capture_ink(visual),bg=ts_theme_color(active_palette(),TS_THEME_EQ,TS_COLOR_PANEL,RGB(27,31,37));
    int x=20+state*96;char label[8];
    frame(fb,x,225,62,22,palette_blend(bg,ink,18),ink);
    snprintf(label,sizeof(label),"CAP %c",'A'+state);text(fb,x+16,228,label,ink,1);
    text(fb,x+(62-(int)strlen(names[visual])*6)/2,238,names[visual],ink,1);
    int selected=!ui->eq_morph_running && ui->eq_morph_selected==state+1;
    int target=ui->eq_morph_running && state==(ui->eq_morph_reverse?0:1);
    uint32_t highlight=eq_capture_ink(selected && visual==TS_EQ_CAPTURE_CHANGED?TS_EQ_CAPTURE_CHANGED:TS_EQ_CAPTURE_EDITING);
    frame(fb,x+68,225,22,22,selected?highlight:target?palette_blend(bg,highlight,35):bg,
        selected || target?highlight:ink);
    snprintf(label,sizeof(label),"%c",'A'+state);text(fb,x+76,233,label,selected?bg:target?highlight:ink,1);
}
static const TsMasterEqControls *eq_controls(const TsUiState *ui)
{return ui->canvas_eq_open?&ui->canvas_eq:&ui->config.master_eq;}
/* Native fixed-pixel master page: same primitives and palette as the instrument. */
enum { EQ_GRAPH_X=44, EQ_GRAPH_Y=79, EQ_GRAPH_COLUMNS=552 };
typedef struct {
    float response[EQ_GRAPH_COLUMNS];
    float zero, pixels_per_db;
    double spectrum_start;
    const TsEqSpectrumView *spectrum;
    uint32_t background, fill, spectrum_ink, response_ink;
} EqPlot;

static double eq_graph_position(unsigned rate,double hz)
{
    return log(hz/TS_EQ_GRAPH_MIN_HZ)/log(.5*rate/TS_EQ_GRAPH_MIN_HZ);
}

/* A one-pixel stroke. At a column center, composite the coverage from the
   nearest of its two adjoining segments once. A horizontal line on an
   integer row stays solid and the neighbors stay untouched. */
static float eq_segment_distance_squared(float dy,float slope)
{
    float t=fmaxf(0,fminf(1,dy*slope/(1+slope*slope)));
    float gap=dy-t*slope;
    return t*t+gap*gap;
}
static void eq_trace_column(uint32_t *column,int stride,int height,float before,
                            float y,float after,uint32_t ink)
{
    int first=(int)fmaxf(0,floorf(fminf(y,fminf(before,after))));
    int last=(int)fminf(height-1,ceilf(fmaxf(y,fmaxf(before,after))));
    for(int row=first;row<=last;++row) {
        float delta=row-y;
        float distance=fminf(eq_segment_distance_squared(delta,before-y),
                             eq_segment_distance_squared(delta,after-y));
        if(distance>=1)continue;
        uint32_t *pixel=column+row*stride;
        *pixel=blend_color(*pixel,ink,(unsigned)lrintf(100*(1-sqrtf(distance))));
    }
}

static float eq_graph_sample(const float *points,int count,double position)
{
    double x=fmax(0,fmin(1,position))*(count-1);
    int i=(int)x;
    if(i==count-1)return points[i];
    return points[i]+(float)(x-i)*(points[i+1]-points[i]);
}
typedef struct {float response,spectrum;} EqPlotRow;
static EqPlotRow eq_graph_rows(const EqPlot *plot,double position,int height,float zero,float scale)
{
    float db=eq_graph_sample(plot->response,EQ_GRAPH_COLUMNS,position);
    EqPlotRow rows={fmaxf(0,fminf(height-1,zero-db*scale)),-1};
    if(plot->spectrum && position>=plot->spectrum_start) {
        double u=(position-plot->spectrum_start)/(1-plot->spectrum_start);
        db=eq_graph_sample(plot->spectrum->db,TS_EQ_SPECTRUM_POINTS,u);
        rows.spectrum=fminf(1,fmaxf(0,db/TS_EQ_SPECTRUM_FLOOR_DB))*(height-1);
    }
    return rows;
}
static void eq_draw_traces(const EqPlot *plot,uint32_t *pixels,int width,int height,int stride,int logical_height)
{
    float ratio=(height-1)/(float)(logical_height-1);
    float zero=roundf(plot->zero*ratio),scale=plot->pixels_per_db*ratio;
    double step=1.0/(width>1?width-1:1);
    EqPlotRow current=eq_graph_rows(plot,0,height,zero,scale),previous=current;
    for(int x=0;x<width;++x) {
        EqPlotRow next=x+1<width?eq_graph_rows(plot,(x+1)*step,height,zero,scale):current;
        uint32_t *column=pixels+x;
        if(current.spectrum>=0) {
            for(int y=(int)ceilf(current.spectrum);y<height;++y) {
                uint32_t *pixel=column+y*stride;
                if(*pixel==plot->background)*pixel=plot->fill;
            }
            eq_trace_column(column,stride,height,previous.spectrum<0?current.spectrum:previous.spectrum,
                            current.spectrum,next.spectrum,plot->spectrum_ink);
        }
        eq_trace_column(column,stride,height,previous.response,current.response,next.response,plot->response_ink);
        previous=current;current=next;
    }
}
static int eq_node_x(const TsUiState *ui,int i)
{
    unsigned rate=ui->master_eq_rate?ui->master_eq_rate:48000;
    double hz=fmin(eq_controls(ui)->band[i].frequency,ts_master_eq_max_hz(rate));
    return EQ_GRAPH_X+(int)lrint((EQ_GRAPH_COLUMNS-1)*eq_graph_position(rate,hz));
}
static int eq_node_y(const TsUiState *ui,int i)
{ const TsEqBand *b=&eq_controls(ui)->band[i];return (ui->canvas_eq_open?155:140)-(int)lrintf((ts_master_eq_has_gain(b->type)?b->gain_db:0)*(ui->canvas_eq_open?4.5f:3.5f)); }
int ts_ui_master_eq_node(const TsUiState *ui,int x,int y)
{
    if(eq_controls(ui)->mode==TS_EQ_PROGRAM)return -1;
    int best=-1,distance=145;
    for(int pass=0;pass<5;++pass) {
        int i=(ui->master_eq_band+pass)%5;
        int dx=x-eq_node_x(ui,i),dy=y-eq_node_y(ui,i),d=dx*dx+dy*dy;
        if(d<distance){distance=d;best=i;}
    }
    return best;
}
TsUiRect ts_ui_program_eq_rect(int control)
{
    return (TsUiRect){20+(control%4)*152,254+(control/4)*39,140,25};
}
int ts_ui_program_eq_control(int x,int y)
{
    for(int i=0;i<TS_PROGRAM_COUNT;++i)
        if(ts_ui_rect_contains(ts_ui_program_eq_rect(i),x,y))return i;
    return -1;
}
static void program_eq_render(TsFramebuffer *fb,const TsMasterEqControls *c,uint32_t amber,uint32_t teal)
{
    char label[40];
    for(int i=0;i<TS_PROGRAM_COUNT;++i) {
        TsUiRect r=ts_ui_program_eq_rect(i);
        ts_program_eq_label(label,sizeof(label),i,c->program[i]);
        if(ts_program_eq_detents(i))button(fb,r.x,r.y,r.w,label,0);
        else slider(fb,r.x,r.y,r.w,label,c->program[i]*.1f,i==TS_PROGRAM_BANDWIDTH?teal:amber);
    }
}
int ts_ui_master_eq_control(int x,int y)
{
    if(y<300 || y>=328)return -1;
    for(int i=0;i<3;++i)if(x>=20+i*204 && x<20+i*204+188)return i;
    return -1;
}
int ts_ui_master_eq_midi_target(const TsUiState *ui,int x,int y,char *target,size_t size)
{
    if(!ui->master_eq_open)return 0;
    int program=eq_controls(ui)->mode==TS_EQ_PROGRAM;
    int dial=program?ts_ui_program_eq_control(x,y):-1;
    int c=program?-1:ts_ui_master_eq_control(x,y);
    if(ui->effect_eq_open) {
        if(!ui->effect_eq_midi_child)return 0;
        if(dial>=0)
            snprintf(target,size,"board.param.%u.%u.%d",ui->effect_eq_midi_board,ui->effect_eq_midi_child,420+dial);
        else if(c>=0 && (c!=1 || ts_master_eq_has_gain(ui->config.master_eq.band[ui->master_eq_band].type)))
            snprintf(target,size,"board.param.%u.%u.%d",ui->effect_eq_midi_board,ui->effect_eq_midi_child,400+ui->master_eq_band*3+c);
        else if(x>=396 && x<474 && y>=44 && y<68)
            snprintf(target,size,"board.toggle.%u.%u.400",ui->effect_eq_midi_board,ui->effect_eq_midi_child);
        else return 0;
        return 1;
    }
    if(dial>=0)snprintf(target,size,"main.eq.program.%d",dial);
    else if(c>=0 && (c!=1 || ts_master_eq_has_gain(ui->config.master_eq.band[ui->master_eq_band].type)))
        snprintf(target,size,"main.eq.band.%d.%d",ui->master_eq_band+1,c);
    else if(x>=396 && x<474 && y>=44 && y<68)snprintf(target,size,"main.eq.bypass");
    else if(x>=20 && x<124 && y>=340 && y<366)snprintf(target,size,"sister.limiter");
    else if(x>=328 && x<510 && y>=337 && y<366)snprintf(target,size,"main.master_output");
    else return 0;
    return 1;
}
int ts_ui_master_eq_preset_at(int x,int y)
{
    if(x<230 || x>=436 || y<94 || y>=94+20*TS_EQ_PRESET_COUNT || (y-94)%20>=TS_CANVAS_CONTROLS_H)return -1;
    return (y-94)/20;
}
int ts_ui_master_eq_visible(const TsUiState *ui)
{
    if(!ui->master_eq_open || ui->router_open || ui->mosaic_edit_choice || ui->portal.open ||
       ui->exit_confirm_open || ui->project_overwrite_confirm_open || ui->overdub_confirm_open ||
       ui->file_busy || ui->transform_open || ui->drone_open || ui->import_preview_open ||
       ui->load_selection_choice_open || ui->palette_open || ui->config_open ||
       ui->renaming_bank_slot>=0 || ui->renaming_recipe_slot>=0 || ui->export_choice_open ||
       ui->exchange_dialog!=TS_UI_EXCHANGE_NONE || ui->browser.mode!=TS_BROWSER_CLOSED ||
       ui->fm_bank_choice_open || ui->fm_full_choice_open)return 0;
    return 1;
}
static void master_eq_render_impl(TsFramebuffer *fb,const TsUiState *ui)
{
    if(!ts_ui_master_eq_visible(ui))return;
    const TsMasterEqControls *c=eq_controls(ui);
    const TsEqBand *b=&c->band[ui->master_eq_band];
    unsigned rate=ui->master_eq_rate?ui->master_eq_rate:48000;
    uint32_t amber=ts_theme_color(active_palette(), TS_THEME_EQ, TS_COLOR_DATA1, RGB(247,196,91)),muted=ts_theme_color(active_palette(), TS_THEME_EQ, TS_COLOR_DIM, RGB(123,127,133)),teal=ts_theme_color(active_palette(), TS_THEME_EQ, TS_COLOR_DATA2, RGB(107,176,182));
    char label[96];
    int bottom=ui->canvas_eq_open?233:201,mid=ui->canvas_eq_open?155:140;
    float db_scale=ui->canvas_eq_open?4.5f:3.5f;
    int height=bottom-79;
    int program=c->mode==TS_EQ_PROGRAM;
    frame(fb,10,38,620,341,ts_theme_color(active_palette(), TS_THEME_EQ, TS_COLOR_PANEL, RGB(29,27,32)),PAL_BUTTON);
    text(fb,20,48,ui->effect_eq_open?"EFFECT EQ":ui->canvas_eq_open?(ui->mosaic_editing?"MOSAIC INSTANCE EQ":"CANVAS TILE EQ"):"MASTER / ROOM EQ",amber,1);
    if(!ui->canvas_eq_open)button(fb,128,44,88,c->mode==TS_EQ_PROGRAM?"PROGRAM EQ":"FIVE BAND",c->mode==TS_EQ_PROGRAM);
    if(c->mode==TS_EQ_PROGRAM)snprintf(label,sizeof(label),"LINTEC STYLE");
    else if(c->solo_band)snprintf(label,sizeof(label),"SOLO BAND %02d",c->solo_band);
    else snprintf(label,sizeof(label),"PRESET: %s",ts_master_eq_preset_name(ts_master_eq_preset_match(c)));
    text(fb,20,62,label,c->solo_band?amber:muted,1);
    button(fb,224,44,78,c->mode==TS_EQ_PROGRAM?"ZERO GAINS":"PRESETS",ui->master_eq_presets_open);
    if(!ui->canvas_eq_open)button(fb,312,44,76,ui->master_eq_spectrum_off?"SPEC OFF":"SPEC ON",!ui->master_eq_spectrum_off);
    button(fb,396,44,78,c->enabled?"EQ ON":"EQ BYPASS",c->enabled);
    button(fb,484,44,96,ui->master_eq_reset_pending?"CONFIRM RESET":"RESET EQ",ui->master_eq_reset_pending);
    button(fb,596,44,24,"X",0);
    uint32_t background=ts_theme_color(active_palette(),TS_THEME_EQ,TS_COLOR_BACKGROUND,RGB(10,12,15));
    frame(fb,43,78,555,bottom-77,background,ts_theme_color(active_palette(),TS_THEME_EQ,TS_COLOR_EDGE,RGB(61,59,66)));
    EqPlot plot={0};
    double high=.5*rate,span=log(high/TS_EQ_GRAPH_MIN_HZ);
    ts_master_eq_response_plot(c,rate,TS_EQ_GRAPH_MIN_HZ,high,plot.response,EQ_GRAPH_COLUMNS);
    plot.background=background;plot.response_ink=amber;plot.spectrum_ink=teal;
    plot.fill=blend_color(background,teal,17);
    if(!ui->master_eq_spectrum_off && ui->master_eq_spectrum.valid && ui->master_eq_spectrum.rate==rate) {
        plot.spectrum=&ui->master_eq_spectrum;
        plot.spectrum_start=eq_graph_position(rate,ts_eq_spectrum_frequency(rate,0));
    }
    float upper=17,lower=-17;
    if(program) {
        upper=3;lower=-12;
        for(int i=0;i<EQ_GRAPH_COLUMNS;++i) {
            if(plot.response[i]>upper)upper=6*ceilf(plot.response[i]/6);
            if(plot.response[i]<lower)lower=6*floorf(plot.response[i]/6);
        }
        db_scale=height/(upper-lower);
        mid=EQ_GRAPH_Y+(int)lrintf(upper*db_scale);
    }
    plot.zero=(float)(mid-EQ_GRAPH_Y);plot.pixels_per_db=db_scale;
    uint32_t grid=ts_theme_color(active_palette(),TS_THEME_EQ,TS_COLOR_PANEL,RGB(38,37,42));
    uint32_t zero_ink=ts_theme_color(active_palette(),TS_THEME_EQ,TS_COLOR_EDGE,RGB(81,76,70));
    const int ticks[]={3,5,10,20,50,100,200,500,1000,2000,5000,10000,20000,50000,100000};
    int last_label=-100;
    for(size_t i=0;i<=sizeof(ticks)/sizeof(*ticks);++i) {
        int endpoint=i==sizeof(ticks)/sizeof(*ticks);
        double hz=endpoint?high:ticks[i];
        if(!endpoint && hz>=high)continue;
        int x=EQ_GRAPH_X+(int)lrint((EQ_GRAPH_COLUMNS-1)*eq_graph_position(rate,hz));
        rect(fb,x,EQ_GRAPH_Y,1,height+1,grid);
        if(hz>=1000)snprintf(label,sizeof(label),"%.3gK",hz/1000);
        else snprintf(label,sizeof(label),"%.0f",hz);
        int left=x-3*(int)strlen(label),right=left+6*(int)strlen(label);
        if(!endpoint && (left<=last_label+4 || right>EQ_GRAPH_X+EQ_GRAPH_COLUMNS-24))continue;
        text(fb,left,bottom+4,label,muted,1);last_label=right;
    }
    int db_step=program && upper-lower<=24?3:6;
    for(int db=(int)ceilf(lower/db_step)*db_step;db<=upper;db+=db_step) {
        int y=mid-(int)lrintf(db*db_scale);
        if(y<EQ_GRAPH_Y || y>bottom)continue;
        rect(fb,EQ_GRAPH_X,y,EQ_GRAPH_COLUMNS,1,db==0?zero_ink:grid);
        snprintf(label,sizeof(label),"%+d",db);text(fb,18,y-3,label,muted,1);
    }
    TsUiWaveformDetail *detail=eq_detail_only && !ui->master_eq_presets_open?
        detail_sized_region(0,EQ_GRAPH_X,EQ_GRAPH_Y,EQ_GRAPH_COLUMNS,height+1):NULL;
    if(detail) {
        detail_background(detail,fb);
        eq_draw_traces(&plot,detail->pixels,detail->width,detail->height,detail->width,height+1);
        detail->valid=1;
    }
    eq_draw_traces(&plot,fb->pixels+EQ_GRAPH_Y*TS_UI_WIDTH+EQ_GRAPH_X,
                   EQ_GRAPH_COLUMNS,height+1,TS_UI_WIDTH,height+1);
    if(detail)detail_capture_slot(fb,0);
    if(ui->master_eq_probe_x>=EQ_GRAPH_X && ui->master_eq_probe_x<EQ_GRAPH_X+EQ_GRAPH_COLUMNS) {
        int column=ui->master_eq_probe_x-EQ_GRAPH_X;
        double hz=TS_EQ_GRAPH_MIN_HZ*exp(span*column/(EQ_GRAPH_COLUMNS-1));
        snprintf(label,sizeof(label),"%.1f HZ  %+.2f DB",hz,plot.response[column]);
        text(fb,49,83,label,amber,1);
    } else text(fb,49,83,"EQ DB",amber,1);
    if(!ui->master_eq_spectrum_off) {
        text(fb,456,83,"POST EQ / DBFS",teal,1);
        for(int db=0;db>=-96;db-=24) {
            int y=79+(int)lrintf(-db*height/96.f);
            snprintf(label,sizeof(label),"%d",db);text(fb,602,y-3,label,teal,1);
        }
    }
    if(!ui->canvas_eq_open && !ui->effect_eq_open) {
        const TsEqMorph *m=&ui->config.eq_morph;
        eq_capture_button(fb,ui,0);eq_capture_button(fb,ui,1);
        ts_ui_eq_morph_status(ui,label,sizeof(label));
        int selected=ui->eq_morph_selected-1;
        uint32_t status_ink=ui->eq_morph_running?teal:selected>=0?eq_capture_ink(ts_ui_eq_capture_visual(ui,selected)):muted;
        text(fb,20,214,label,status_ink,1);
        double maximum=ui->master_eq_drag==6?ui->eq_morph_drag_max:fmax(m->seconds,ui->config.eq_morph_max_seconds);
        maximum=fmax(1,fmin(TS_EQ_MORPH_MAX_SECONDS,maximum));
        double seconds=fmax(TS_EQ_MORPH_MIN_SECONDS,m->seconds);
        if(seconds<60)snprintf(label,sizeof(label),"TIME %.1F S",seconds);
        else {int tenths=(int)lround(seconds*10);snprintf(label,sizeof(label),"TIME %d:%02d.%d",tenths/600,(tenths/10)%60,tenths%10);}
        slider(fb,220,222,142,label,(float)(log(seconds/TS_EQ_MORPH_MIN_SECONDS)/log(maximum/TS_EQ_MORPH_MIN_SECONDS)),teal);
        button(fb,370,225,68,"",m->loop);
        frame(fb,376,232,9,9,PAL_DESKTOP,m->loop?amber:muted);
        if(m->loop){ui_line(fb,377,235,380,239,amber);ui_line(fb,380,239,383,233,amber);}
        text(fb,391,234,"LOOP",m->loop?amber:muted,1);
        if(m->captured!=3) {
            frame(fb,444,225,70,22,PAL_DESKTOP,muted);text(fb,467,233,"WAIT",muted,1);
        } else button(fb,444,225,70,ui->eq_morph_running?(ui->eq_morph_reverse?"B > A":"A > B"):"PLAY",ui->eq_morph_running);
        button(fb,520,225,48,"STOP",0);
        if(ui->eq_morph_running)snprintf(label,sizeof(label),"%3.0F%%",100*ui->eq_morph_position);
        else if(ui->eq_morph_selected)snprintf(label,sizeof(label),"%c",'A'+ui->eq_morph_selected-1);
        else snprintf(label,sizeof(label),"LIVE");
        text(fb,580,232,label,status_ink,1);
        if(ui->eq_morph_running) {
            rect(fb,580,243,36,3,muted);rect(fb,580,243,(int)(36*ui->eq_morph_position),3,teal);
        }
    }
    if(c->mode==TS_EQ_PROGRAM)program_eq_render(fb,c,amber,teal);
    else {
        for(int pass=0;pass<5;++pass) {
            /* A moving selected node must remain visible when bands cross. */
            int i=(ui->master_eq_band+1+pass)%5;
            int x=eq_node_x(ui,i),y=eq_node_y(ui,i),selected=i==ui->master_eq_band;
            uint32_t color=!ts_master_eq_band_active(c,i)?ts_theme_color(active_palette(),TS_THEME_EQ,TS_COLOR_MUTED,muted):selected?amber:teal;
            frame(fb,x-8,y-8,17,17,selected?ts_theme_color(active_palette(), TS_THEME_EQ, TS_COLOR_SELECTION, RGB(70,57,35)):ts_theme_color(active_palette(), TS_THEME_EQ, TS_COLOR_PANEL, RGB(26,32,37)),color);
            snprintf(label,sizeof(label),"%d",i+1);text(fb,x-2,y-3,label,color,1);
            int solo=c->solo_band==i+1;
            snprintf(label,sizeof(label),"%02d %s",i+1,solo?"SOLO":
                !c->band[i].enabled?"BYPASS":c->solo_band?"SKIP":"ON");
            button(fb,20+i*88,252,76,label,ts_master_eq_band_active(c,i));
            if(solo)rect(fb,20+i*88,274,76,2,ts_theme_color(active_palette(),TS_THEME_EQ,TS_COLOR_SOLO,amber));
        }
        text(fb,476,261,"CLICK: BYPASS",muted,1);
        snprintf(label,sizeof(label),"BAND %d",ui->master_eq_band+1);text(fb,20,284,label,teal,1);
        button(fb,90,278,112,ts_master_eq_type_name(b->type),0);
        text(fb,224,286,b->type==TS_EQ_HIGH_PASS || b->type==TS_EQ_LOW_PASS?"12 DB/OCT  /  Q: RESONANCE":
             b->type==TS_EQ_NOTCH?"Q: NOTCH WIDTH / GAIN FIXED":"Q: WIDTH / WHEEL NODE TO ADJUST",muted,1);
        snprintf(label,sizeof(label),"FREQ %.1F HZ",fminf(b->frequency,ts_master_eq_max_hz(rate)));
        slider(fb,20,303,188,label,ts_master_eq_normalized(b,0,rate),teal);
        if(ts_master_eq_has_gain(b->type))snprintf(label,sizeof(label),"GAIN %+.1F DB",b->gain_db);
        else snprintf(label,sizeof(label),"GAIN --");
        slider(fb,224,303,188,label,ts_master_eq_normalized(b,1,rate),ts_master_eq_has_gain(b->type)?amber:muted);
        snprintf(label,sizeof(label),"Q %.2F",b->q);
        slider(fb,428,303,188,label,ts_master_eq_normalized(b,2,rate),teal);
    }
    rect(fb,20,331,600,1,PAL_BUTTON);
    if(ui->effect_eq_open) {
        text(fb,20,349,"LIVE EFFECT EQ / CHANGES APPLY IMMEDIATELY / ESC: CLOSE",muted,1);
    } else if(ui->canvas_eq_open) {
        button(fb,20,341,120,ui->canvas_eq_busy?"RENDERING...":"AUDITION SPACE",0);
        button(fb,392,341,102,"APPLY EQ",0);button(fb,510,341,108,"CANCEL",0);
        text(fb,20,369,"EDITABLE EQ / ORIGINAL AUDIO KEPT / APPLIED BEFORE PLAYBACK PITCH",muted,1);
    } else {
    button(fb,20,341,104,ui->master_output.limiter_enabled?"LIMITER ON":"LIMITER OFF",ui->master_output.limiter_enabled);
    snprintf(label,sizeof(label),"CEIL %+.1F  GR %.1F DB",ui->master_output.limiter_ceiling_db,ui->master_output.limiter_gain_reduction_db);
    text(fb,138,349,label,ui->master_output.limiter_gain_reduction_db>.1?amber:muted,1);
    snprintf(label,sizeof(label),"OUT %.0F%%",ui->master_output.gain*100);
    slider(fb,328,340,182,label,ui->master_output.gain,amber);
    const char *help=ui->performance_tooltip[0]?ui->performance_tooltip:
        "CAP: LEFT SAVE / RIGHT EDIT / MIDDLE CLEAR.  A/B: RECALL.  PLAY: A > B.  STOP: HOLD.";
    for(int row=0;row<2 && *help;++row) {
        size_t n=strlen(help);if(n>98){n=98;while(n && help[n]!=' ')--n;if(!n)n=98;}
        char line[100];memcpy(line,help,n);line[n]=0;text(fb,20,364+row*9,line,teal,1);
        help+=n;while(*help==' ')++help;
    }
    button(fb,528,341,88,"ROUTER F9",0);
    }
    if(ui->midi_learn_active) {
        char target[TS_MIDI_TARGET_ID_MAX];
        if(c->mode==TS_EQ_PROGRAM) {
            for(int i=0;i<TS_PROGRAM_COUNT;++i) {
                TsUiRect r=ts_ui_program_eq_rect(i);
                if(ts_ui_master_eq_midi_target(ui,r.x,r.y,target,sizeof(target)))
                    midi_learn_tint(fb,r.x,r.y,r.w,r.h,midi_learn_target_state(&ui->config.midi_map,ui->midi_learn_pending,target));
            }
        } else for(int i=0;i<3;++i) {
            if(ts_ui_master_eq_midi_target(ui,20+i*204,300,target,sizeof(target)))
                midi_learn_tint(fb,20+i*204,300,188,28,midi_learn_target_state(&ui->config.midi_map,ui->midi_learn_pending,target));
        }
        if(ts_ui_master_eq_midi_target(ui,396,44,target,sizeof(target)))
            midi_learn_tint(fb,396,44,78,24,midi_learn_target_state(&ui->config.midi_map,ui->midi_learn_pending,target));
        if(!ui->effect_eq_open) {
            midi_learn_tint(fb,20,340,104,26,midi_learn_target_state(&ui->config.midi_map,ui->midi_learn_pending,"sister.limiter"));
            midi_learn_tint(fb,328,337,182,29,midi_learn_target_state(&ui->config.midi_map,ui->midi_learn_pending,"main.master_output"));
        }
    }
    if(ui->master_eq_presets_open) {
        frame(fb,220,72,226,208,ts_theme_color(active_palette(), TS_THEME_EQ, TS_COLOR_PANEL, RGB(29,27,32)),teal);
        text(fb,230,81,"EQ PRESETS",amber,1);mini_button(fb,412,76,24,"X",0);
        int selected=ts_master_eq_preset_match(c);
        for(int p=0;p<TS_EQ_PRESET_COUNT;++p)
            mini_button(fb,230,94+p*20,206,ts_master_eq_preset_name(p),selected==p);
        text(fb,230,263,"EQ ONLY - LIMITER / OUT KEPT",muted,1);
    }
}

static void master_eq_render_themed_impl(TsFramebuffer *fb,const TsUiState *ui)
{
    if(!ui->master_eq_open) return;
    uint64_t started=ts_profile_begin(TS_PROF_EQ_UI);
    master_eq_render_impl(fb,ui);
    ts_profile_end(TS_PROF_EQ_UI,started);
}
static void master_eq_render(TsFramebuffer *fb,const TsUiState *ui)
{ TsThemeGroup old=render_group; render_group=TS_THEME_EQ; master_eq_render_themed_impl(fb,ui); render_group=old; }
