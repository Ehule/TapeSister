/* Two native surfaces cover every visible event, the ruler and source palette.
   Controls stay on the logical framebuffer. Complete event cards move together;
   the shared compositor restores later playhead, box-selection and dialog ink. */
static void mosaic_detail_span(TsUiWaveformDetail *d,int y,double first,double last,uint32_t color)
{
    int a=(int)floor(first),b=(int)ceil(last);
    if(a<0)a=0;
    if(b>=d->width)b=d->width-1;
    for(int x=a;x<=b;++x) {
        double coverage=fmin(x+1.0,last)-fmax((double)x,first);
        if(coverage>=1)d->pixels[(size_t)y*d->width+x]=color;
        else detail_plot(d,x,y,color,coverage);
    }
}
static void mosaic_detail_envelope(const TsMosaicSource *s,size_t first,size_t last,float *peak,float *rms)
{
    if(first>=s->sample.frames)first=s->sample.frames-1;
    if(last<=first)last=first+1;
    if(last>s->sample.frames)last=s->sample.frames;
    /* At close zoom, query the actual frames rather than enlarging cached
       envelope bins. At overview zoom the immutable peak/RMS cache bounds work. */
    if(last-first<=2*(s->sample.frames/TS_MOSAIC_PEAKS+1)) {
        double energy=0;*peak=0;
        for(size_t i=first;i<last;++i) {
            TsStereoFrame v=ts_sample_read_frame(&s->sample,i);
            *peak=fmaxf(*peak,fmaxf(fabsf(v.l),fabsf(v.r)));
            energy+=((double)v.l*v.l+(double)v.r*v.r)*.5;
        }
        *rms=(float)sqrt(energy/(last-first));
    } else mosaic_envelope(s,first,last,peak,rms);
}
/* Sample intervals belong to the event, not the moving viewport. Draw the same
   rows at whole native-pixel offsets: interpolating their widths makes narrow
   peaks grow and shrink during scrolling. Only visible rows are queried. */
static void mosaic_detail_event_row(const TsMosaicEvent *e,int64_t row,double rate,float *peak,float *rms)
{
    double duration=e->source->input_first?e->duration:e->source->pattern?e->source->pattern->duration:(double)(e->last-e->first)/e->source->sample.sample_rate;
    double elapsed=fmax(0,(double)row/rate),span=1/rate;
    *peak=*rms=0;
    if(!e->looping && !e->live && elapsed>=duration)return;
    double phase=fmod(elapsed,duration);
    size_t first=e->first+(size_t)(phase*e->source->sample.sample_rate);
    size_t last=e->first+(size_t)(fmin(duration,phase+span)*e->source->sample.sample_rate);
    mosaic_detail_envelope(e->source,first,last,peak,rms);
    if((e->looping || e->live) && phase+span>=duration) {
        float p,r;mosaic_detail_envelope(e->source,e->first,span>=duration?e->last:
            e->first+(size_t)((phase+span-duration)*e->source->sample.sample_rate),&p,&r);
        *peak=fmaxf(*peak,p);*rms=fmaxf(*rms,r);
    }
}
/* Round world positions once, then subtract the shared viewport offset.
   Separately rounding top/bottom after scrolling changes a card's height; mixing
   coarse labels with native waveforms makes its contents move out of step. */
static int64_t mosaic_detail_pixel(double value)
{
    return (int64_t)floor(value+.5);
}
static void mosaic_detail_rect(TsUiWaveformDetail *d,int64_t left,int64_t top,
                               int64_t right,int64_t bottom,uint32_t color)
{
    int a=(int)fmax(0,fmin(d->width,(double)left)),b=(int)fmax(0,fmin(d->width,(double)right));
    int first=(int)fmax(0,fmin(d->height,(double)top)),last=(int)fmax(0,fmin(d->height,(double)bottom));
    for(int y=first;y<last;++y)for(int x=a;x<b;++x)d->pixels[(size_t)y*d->width+x]=color;
}
static void mosaic_detail_text(TsUiWaveformDetail *d,int64_t x,int64_t y,
                               const char *value,uint32_t color,double sx,double sy)
{
    /* Keep the familiar pixel font, but rasterize in the card's local space.
       Clipping happens after translation, including partially visible labels. */
    for(int n=0;value[n];++n) {
        char c=value[n];if(c>='a' && c<='z')c=(char)(c-'a'+'A');
        const char *bits=glyph(c);
        for(int gy=0;gy<7;++gy)for(int gx=0;gx<5;++gx)if(bits[gy*5+gx]=='1')
            mosaic_detail_rect(d,x+mosaic_detail_pixel((n*6+gx)*sx),y+mosaic_detail_pixel(gy*sy),
                x+mosaic_detail_pixel((n*6+gx+1)*sx),y+mosaic_detail_pixel((gy+1)*sy),color);
    }
}
static void mosaic_detail_card(TsUiWaveformDetail *d,const TsUiState *ui,
                                const TsMosaicEvent *e,int selected,int dim,int ghost)
{
    if(!e->source)return;
    int input_slot=e->source->input_first && !ghost && !dim?(int)(e-ui->mosaic->events):-1;
    TsMosaicEvent preview;
    if(ui->mosaic_grab && selected && !ghost){ts_ui_mosaic_transform_event(ui,e,&preview);e=&preview;}
    double sx=(double)d->width/(ts_ui_mosaic_canvas_right(ui)-151),sy=(double)d->height/TS_MOSAIC_CANVAS_HEIGHT;
    double horizontal=ui->mosaic_hscale>0?ui->mosaic_hscale:1;
    double scale=ui->mosaic_scale>0?ui->mosaic_scale:24,rate=scale*sy;
    int64_t pan_x=mosaic_detail_pixel(ui->mosaic_xscroll*horizontal*sx),pan_y=mosaic_detail_pixel(ui->mosaic_scroll*rate);
    int64_t x=mosaic_detail_pixel(e->x*horizontal*sx)-pan_x,y=mosaic_detail_pixel(e->start*rate)-pan_y;
    int64_t right=mosaic_detail_pixel((e->x+e->width)*horizontal*sx)-pan_x;
    int64_t bottom=mosaic_detail_pixel((e->start+e->duration)*rate)-pan_y;
    right=(int64_t)fmax(right,x+ceil(TS_MOSAIC_CARD_MIN_PIXELS*sx));
    bottom=(int64_t)fmax(bottom,y+ceil(TS_MOSAIC_CARD_MIN_PIXELS*sy));
    if(right<=0 || x>=d->width || bottom<=0 || y>=d->height || right<=x || bottom<=y)return;
    int64_t w=right-x,h=bottom-y,bx=mosaic_detail_pixel(sx),by=mosaic_detail_pixel(sy);
    if(bx<1)bx=1;
    if(by<1)by=1;
    uint32_t color=ts_ui_mosaic_card_color(&ui->palette,e),fill=selected?ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_EDGE, RGB(50,46,59)):ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_PANEL, RGB(32,31,39));
    if(dim){color=mosaic_mix_color(color,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_PANEL, RGB(19,20,26)),.70f);fill=ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_PANEL, RGB(23,24,30));}
    MosaicCardStyle style=mosaic_card_style(ui,e,w/sx,h/sy,selected);
    int hovered=e->id==ui->mosaic_hover_event;
    int pixel=(int)fmax(1,fmin(round(fmin(sx,sy)*.85),fmin(w/12,h/7)));
    int tiny=!ghost && style.compact && w>=12*pixel && h>=7*pixel;
    CanvasTextSurface surface={d->pixels,d->width,0,0,d->width,d->height};
    if(style.compact)fill=mosaic_mix_color(fill,color,dim?.10f:selected?.32f:.24f);
    MosaicFadeSurface fades={d->pixels,d->width,0,0,d->width,d->height,sx,sy,rate};
    if(ghost)color=mosaic_mix_color(color,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_PANEL, RGB(16,18,24)),.55f);
    else mosaic_detail_rect(d,x,y,right,bottom,fill);
    if((w<8*sx || h<8*sy) && !tiny) {
        mosaic_detail_rect(d,x,y,right,bottom,selected?mosaic_selection_color(ui,e->id==ui->mosaic_selected):hovered?mosaic_hover_color(color):color);return;
    }
    if(e->source->video_path[0]) {
        color=selected?mosaic_selection_color(ui,e->id==ui->mosaic_selected):hovered?mosaic_hover_color(RGB(133,190,239)):RGB(133,190,239);
        if(ghost)color=mosaic_mix_color(color,RGB(16,18,24),.55f);
        mosaic_card_edges(&fades,x,y,right,bottom,color,mosaic_mix_color(color,fill,.4f),selected);
        const char *label=style.compact?"VISUAL":ts_mosaic_video_overridden(ui->mosaic,e)?"VISUAL / OVERRIDDEN":e->source->video_pool?"VISUAL / RANDOM POOL":"VISUAL / FILE";
        int chars=style.chars;char line[64];snprintf(line,sizeof(line),"%.*s",chars,label);
        if(tiny)canvas_tiny_text(&surface,x+2*pixel,y+pixel,pixel,(int)fmin(63,(w-4*pixel)/(4*pixel)),mosaic_layer_name(ui,e),color);
        else if(chars>0)mosaic_detail_text(d,x+mosaic_detail_pixel(style.margin*sx),y+mosaic_detail_pixel((style.compact?2:5)*sy),line,color,sx,sy);
        if(!style.compact && h>24*sy){snprintf(line,sizeof(line),"%.*s",chars,e->video_random_start?"RANDOM POSITION":"FROM BEGINNING");mosaic_detail_text(d,x+5*bx,y+15*by,line,color,sx,sy);}
        if(!ghost && style.focused)mosaic_resize_handles(&fades,ui,e,x,y,right,bottom,selected);
        return;
    }
    uint32_t outer=mosaic_mix_color(color,fill,.50f);
    int first=(int)fmax(0,fmin(d->height,(double)y+(tiny?7*pixel:mosaic_detail_pixel(style.header*sy))));
    int last=(int)fmax(0,fmin(d->height,(double)bottom-mosaic_detail_pixel(style.footer*sy)));
    double a=fmax(0,(double)x+2*bx),b=fmin(d->width,(double)right-2*bx);
    double center=x+w*.5,half=fmax(0,(w-14*sx)*.43);
    double duration=e->source->input_first?e->duration:e->source->pattern?e->source->pattern->duration:(double)(e->last-e->first)/e->source->sample.sample_rate;
    if(e->source->input_first)mosaic_input_band(&fades,input_slot,x,w,first,last,color,fill);
    else if(duration>0 && b>a)for(int py=first;py<last;++py) {
        int64_t row=py-y;
        if(ghost && ((int64_t)(row/sy)&1))continue;
        double elapsed=(double)row/rate;
        if(!e->looping && elapsed>=duration)continue;
        if(e->source->pattern){
            const TsPatternCard *p=e->source->pattern;int source_row=(int)(fmod(elapsed,duration)*p->score.bpm/(2.5*p->score.ticks_per_line));
            const TsCardRow *step=p->mode?&p->sequence[ts_tracker_card_row_at(p,fmod(elapsed,duration))]:NULL;
            if(step)source_row=step->row;
            if(step || source_row<p->score.patterns[0]->rows)for(int l=0;l<p->score.channel_count;++l){int note=step?p->patterns[step->pattern][source_row][l][0]:p->cells[source_row][l][0];if(note>0 && note<=96){int64_t nx=x+mosaic_detail_pixel((5+(note-1)*(e->width-14)/96)*sx*horizontal);mosaic_detail_rect(d,nx,py,nx+4*bx,py+1,color);}}
            if((e->looping || e->live) && 1/scale<duration && fmod(elapsed,duration)<1/scale)mosaic_detail_span(d,py,fmax(a,x+4*sx),fmin(b,right-4*sx),mosaic_mix_color(color,fill,.75f));
            continue;
        }
        float peak,rms;mosaic_detail_event_row(e,row,rate,&peak,&rms);
        double amplitude=fminf(1,peak)*half,body=fminf(1,rms)*half;
        mosaic_detail_span(d,py,fmax(a,center-amplitude-.5),fmin(b,center+amplitude+.5),outer);
        mosaic_detail_span(d,py,fmax(a,center-body-.5),fmin(b,center+body+.5),color);
        if((e->looping || e->live) && 1/scale<duration && fmod(elapsed,duration)<1/scale)
            mosaic_detail_span(d,py,fmax(a,x+4*sx),fmin(b,right-4*sx),dim?ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_PANEL, RGB(35,34,41)):ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_EDGE, RGB(72,65,77)));
    }
    if(ghost) {
        /* Bound dash work to the viewport even for day-long, highly zoomed tiles. */
        int64_t dx=mosaic_detail_pixel(6*sx),dy=mosaic_detail_pixel(6*sy);
        if(dx<1)dx=1;
        if(dy<1)dy=1;
        for(int64_t xx=x+(x<0?(-x/dx)*dx:0);xx<right && xx<d->width;xx+=dx) {
            mosaic_detail_rect(d,xx,y,(int64_t)fmin(right,xx+3*bx),(int64_t)fmin(bottom,y+by),color);
            mosaic_detail_rect(d,xx,(int64_t)fmax(y,bottom-by),(int64_t)fmin(right,xx+3*bx),bottom,color);
        }
        for(int64_t yy=y+(y<0?(-y/dy)*dy:0);yy<bottom && yy<d->height;yy+=dy) {
            mosaic_detail_rect(d,x,yy,(int64_t)fmin(right,x+bx),(int64_t)fmin(bottom,yy+3*by),color);
            mosaic_detail_rect(d,(int64_t)fmax(x,right-bx),yy,right,(int64_t)fmin(bottom,yy+3*by),color);
        }
        return;
    }
    uint32_t border=selected?mosaic_selection_color(ui,e->id==ui->mosaic_selected):hovered?mosaic_hover_color(color):color;
    mosaic_fade_shape(&fades,e,x,y,right,bottom,style.focused?border:mosaic_mix_color(color,fill,.30f));
    mosaic_card_edges(&fades,x,y,right,bottom,border,style.focused?border:mosaic_mix_color(border,fill,.4f),selected);
    int chars=style.chars;
    char label[100];int64_t tx=x+mosaic_detail_pixel(style.margin*sx);
    if(tiny) {
        canvas_tiny_text(&surface,x+2*pixel,y+pixel,pixel,(int)fmin(63,(w-4*pixel)/(4*pixel)),mosaic_layer_name(ui,e),
            dim?color:ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_TEXT,RGB(224,214,233)));
    } else if(chars>0) {
        mosaic_card_name(label,sizeof(label),mosaic_layer_name(ui,e),chars);
        mosaic_detail_text(d,tx,y+mosaic_detail_pixel((style.compact?2:4)*sy),label,
            dim?color:ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_TEXT,RGB(224,214,233)),sx,sy);
    }
    if(!style.compact && chars>0 && h>=mosaic_detail_pixel(25*sy)) {
        char notes[40]="",note[8];
        for(int n=0;n<e->note_count;++n) {
            size_t used=strlen(notes);
            if(e->source->pattern)snprintf(notes+used,sizeof(notes)-used,"%s%+dST",n?" ":"",e->notes[n]-60);
            else snprintf(notes+used,sizeof(notes)-used,"%s%s",n?" ":"",ts_midi_note_name(e->notes[n],note,sizeof(note)));
        }
        mosaic_pattern_label(ui,e,notes,sizeof(notes));
        snprintf(label,sizeof(label),"%.*s",chars,notes);
        mosaic_detail_text(d,tx,y+mosaic_detail_pixel(14*sy),label,dim?ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_EDGE, RGB(66,64,75)):ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DIM, RGB(156,147,165)),sx,sy);
    }
    if(!style.compact && chars>=4 && h>mosaic_detail_pixel(38*sy)) {
        char repetitions[32];if(e->live)mosaic_live_length_label(e,repetitions,sizeof(repetitions));
        const char *state=e->muted?"MUTE":e->solo?"SOLO":dim?(chars>=8?"SOLO OUT":"EXCL"):e->source->input_first?mosaic_input_destination(ui,e,repetitions,sizeof(repetitions)):e->live?repetitions:e->looping?"LOOP":"ONCE";
        snprintf(label,sizeof(label),"%.*s",chars,state);
        mosaic_detail_text(d,tx,bottom-mosaic_detail_pixel(11*sy),label,color,sx,sy);
    }
    if(!style.compact && e->live && h>=mosaic_detail_pixel(28*sy) && w>=mosaic_detail_pixel(24*sx)) {
        const TsMosaicLive *l=mosaic_live_snapshot(ui,e);
        int64_t row=y+mosaic_detail_pixel(24*sy);
        mosaic_detail_rect(d,x+3*bx,row,right-3*bx,row+by,mosaic_mix_color(color,fill,.6f));
        if(l && l->id==e->id && l->state==TS_MOSAIC_LIVE_PLAYING) {
            int64_t play=x+3*bx+(int64_t)(fmax(0,fmin(1,l->phase))*(w-8*bx));
            mosaic_detail_rect(d,play,y+mosaic_detail_pixel(22*sy),play+2*bx,y+mosaic_detail_pixel(27*sy),RGB(255,224,150));
        }
    }
    if(style.focused) {
        mosaic_card_pan(&fades,ui,e,x,y,right,bottom,border,selected);
        mosaic_fade_handles(&fades,ui,e,x,y,right,bottom,border,selected);
        mosaic_resize_handles(&fades,ui,e,x,y,right,bottom,selected);
    }
}
static void mosaic_detail_markers(TsUiWaveformDetail *d,const TsUiState *ui,int ruler)
{
    if(!ui->mosaic)return;
    double sy=(double)d->height/TS_MOSAIC_CANVAS_HEIGHT;
    double sx=(double)d->width/d->logical_width,rate=(ui->mosaic_scale>0?ui->mosaic_scale:24)*sy;
    int64_t pan=mosaic_detail_pixel(ui->mosaic_scroll*rate);
    uint32_t ink=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_DATA2,RGB(129,206,200));
    uint32_t bg=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_BACKGROUND,RGB(11,13,16));
    uint32_t panel=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_PANEL,RGB(26,24,31));
    uint32_t quiet=mosaic_mix_color(ink,bg,.75f),focus=mosaic_mix_color(ink,bg,.48f);
    uint32_t label_ink=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_TEXT,RGB(224,214,233));
    uint32_t selected_panel=mosaic_mix_color(ink,panel,.80f);
    for(int i=0;i<TS_MOSAIC_MARKERS;++i)if(ui->mosaic->markers[i].stored) {
        double time=ui->mosaic_marker_drag==i+1?ui->mosaic_marker_preview:ui->mosaic->markers[i].time;
        int64_t y=mosaic_detail_pixel(time*rate)-pan;
        int active=ui->mosaic_marker_selected==i+1;
        if(!ruler) {
            if(y<0 || y>=d->height)continue;
            for(int x=0;x<d->logical_width;x+=7)
                mosaic_detail_rect(d,mosaic_detail_pixel(x*sx),y,mosaic_detail_pixel((x+3)*sx),y+1,active?focus:quiet);
        } else {
            int64_t top=y-mosaic_detail_pixel(4*sy),bottom=top+mosaic_detail_pixel(10*sy);
            if(bottom<=0 || top>=d->height)continue;
            mosaic_detail_rect(d,mosaic_detail_pixel((113-d->x)*sx),top,d->width,bottom,panel);
            mosaic_detail_rect(d,mosaic_detail_pixel((128-d->x)*sx),top,d->width,bottom,active?selected_panel:panel);
            mosaic_detail_rect(d,d->width-1,top,d->width,bottom,active?ink:focus);
            char label[4];snprintf(label,sizeof(label),"%02d",i+1);
            mosaic_detail_text(d,mosaic_detail_pixel((134-d->x)*sx),top+mosaic_detail_pixel(2*sy),label,active?label_ink:ink,sx,sy);
        }
    }
}
/* Compare drawing inputs, not transport time. Event sources are immutable;
   the mutable tracker-version/pending flags are included explicitly. Storage
   belongs to the native surface, so resize/window close release the cache. */
typedef struct {
    const TsMosaic *scene;
    uint64_t epoch,selected,hover;
    double scroll,xscroll,scale,hscale,interval,grid_step;
    int any_solo,marker_selected,marker_drag;
    double marker_preview;
    TsMosaicMarker markers[TS_MOSAIC_MARKERS];
    TsPalette palette;
    TsMosaicEvent events[TS_MOSAIC_EVENTS];
    uint64_t selection[TS_MOSAIC_EVENTS];
    uint8_t pending[TS_MOSAIC_EVENTS],older[TS_MOSAIC_EVENTS];
} MosaicRasterState;
static int mosaic_raster_reuse(TsUiWaveformDetail *d,const TsUiState *ui,int any_solo,double interval)
{
    MosaicRasterState *k=d->scene_state;const TsMosaic *m=ui->mosaic;
    int dynamic=ui->mosaic_ghost_count || ui->mosaic_grab || ui->mosaic_resize_event ||
        ui->mosaic_card_mix_event || ui->mosaic_card_mix_group || ui->mosaic_recording;
    for(int i=0;m && i<TS_MOSAIC_EVENTS;++i)if(m->events[i].id && m->events[i].live)dynamic=1;
    if(dynamic || !m) {d->raster_valid=0;if(k)k->scene=NULL;return 0;}
    if(!k) {k=calloc(1,sizeof(*k));d->scene_state=k;if(!k)return 0;}
    uint8_t older[TS_MOSAIC_EVENTS]={0};
    for(int i=0;i<TS_MOSAIC_EVENTS;++i)if(m->events[i].id && m->events[i].source && m->events[i].source->pattern)
        older[i]=m->events[i].source->pattern->older!=0;
    double grid_step=mosaic_grid_display_step(ui,ui->mosaic_scale>0?ui->mosaic_scale:24);
    int match=d->raster_valid && d->raster_mode==-1 && k->scene==m && k->epoch==m->epoch &&
        k->selected==ui->mosaic_selected && k->hover==ui->mosaic_hover_event &&
        k->scroll==ui->mosaic_scroll && k->xscroll==ui->mosaic_xscroll &&
        k->scale==ui->mosaic_scale && k->hscale==ui->mosaic_hscale &&
        k->interval==interval && k->grid_step==grid_step && k->any_solo==any_solo &&
        k->marker_selected==ui->mosaic_marker_selected && k->marker_drag==ui->mosaic_marker_drag &&
        k->marker_preview==ui->mosaic_marker_preview && !memcmp(k->markers,m->markers,sizeof(k->markers)) &&
        !memcmp(&k->palette,&ui->palette,sizeof(k->palette)) &&
        !memcmp(k->selection,ui->mosaic_selection,sizeof(k->selection)) &&
        !memcmp(k->pending,ui->mosaic_pattern_pending,sizeof(k->pending)) &&
        !memcmp(k->older,older,sizeof(older)) &&
        !memcmp(k->events,m->events,sizeof(k->events));
    if(!match) {
        k->scene=m;k->epoch=m->epoch;k->selected=ui->mosaic_selected;k->hover=ui->mosaic_hover_event;
        k->scroll=ui->mosaic_scroll;k->xscroll=ui->mosaic_xscroll;
        k->scale=ui->mosaic_scale;k->hscale=ui->mosaic_hscale;k->interval=interval;k->grid_step=grid_step;k->any_solo=any_solo;
        k->marker_selected=ui->mosaic_marker_selected;k->marker_drag=ui->mosaic_marker_drag;k->marker_preview=ui->mosaic_marker_preview;
        memcpy(k->markers,m->markers,sizeof(k->markers));
        k->palette=ui->palette;memcpy(k->events,m->events,sizeof(k->events));
        memcpy(k->selection,ui->mosaic_selection,sizeof(k->selection));
        memcpy(k->pending,ui->mosaic_pattern_pending,sizeof(k->pending));memcpy(k->older,older,sizeof(older));
    }
    return match;
}
static int mosaic_detail_cards(TsFramebuffer *fb,const TsUiState *ui,int any_solo,double interval)
{
    TsUiWaveformDetail *d=detail_region(0,151,66,ts_ui_mosaic_canvas_right(ui)-151,TS_MOSAIC_CANVAS_HEIGHT);if(!d)return 0;
    int reused=mosaic_raster_reuse(d,ui,any_solo,interval);
    d->sample_raster=d->scene_raster=1;
    if(!reused) {
    /* The whole moving scene shares the native raster. Do not enlarge coarse
       card fragments underneath it; later controls/overlays use the compositor. */
    mosaic_detail_rect(d,0,0,d->width,d->height,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_BACKGROUND, RGB(11,13,16)));
    double sy=(double)d->height/TS_MOSAIC_CANVAS_HEIGHT,scale=ui->mosaic_scale>0?ui->mosaic_scale:24;
    if(ui->mosaic)ts_mosaic_input_plot(ui->mosaic,any_solo,ui->mosaic_scroll,1/scale,TS_MOSAIC_CANVAS_HEIGHT,mosaic_input_plot);
    double rate=scale*sy;int64_t pan=mosaic_detail_pixel(ui->mosaic_scroll*rate);
    uint32_t tick_ink=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_PANEL,RGB(28,30,35));
    int64_t tick=(int64_t)floor(ui->mosaic_scroll/interval);
    for(;;++tick) {
        int64_t y=mosaic_detail_pixel(tick*interval*rate)-pan;if(y>=d->height)break;
        mosaic_detail_rect(d,0,y,d->width,y+1,tick_ink);
    }
    /* Native cards replace the logical canvas, including its background.
       Paint snap lines here as well, after ruler ticks but beneath cards. */
    double grid_step=mosaic_grid_display_step(ui,scale);
    if(grid_step>0) {
        uint32_t ink=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_GRID,RGB(59,47,70));
        for(int64_t grid_tick=(int64_t)floor(ui->mosaic_scroll/grid_step);; ++grid_tick) {
            int64_t y=mosaic_detail_pixel(grid_tick*grid_step*rate)-pan;if(y>=d->height)break;
            mosaic_detail_rect(d,0,y,d->width,y+1,ink);
        }
    }
    for(int i=0;i<ui->mosaic_ghost_count;++i)mosaic_detail_card(d,ui,&ui->mosaic_ghosts[i],0,0,1);
    if(ui->mosaic)for(int i=0;i<TS_MOSAIC_EVENTS;++i) {
        const TsMosaicEvent *e=&ui->mosaic->events[i];if(!e->id || e->id==ui->mosaic_selected)continue;
        mosaic_detail_card(d,ui,e,e->id==ui->mosaic_selected || e->id==ui->mosaic_selection[i],e->muted || (any_solo && !e->solo),0);
    }
    const TsMosaicEvent *primary=ui->mosaic?ts_mosaic_find(ui->mosaic,ui->mosaic_selected):NULL;
    if(primary)mosaic_detail_card(d,ui,primary,1,primary->muted || (any_solo && !primary->solo),0);
    mosaic_recording_card(fb,d,ui);
    mosaic_detail_markers(d,ui,0);
    memcpy(d->raster,d->pixels,(size_t)d->width*d->height*sizeof(*d->raster));
    d->raster_changed=1;d->raster_valid=1;d->raster_mode=-1;++d->raster_count;
    }
    d->valid=1;detail_capture_slot(fb,0);return 1;
}
static int mosaic_detail_screen_x(const TsUiWaveformDetail *d,int x)
{
    return detail_output_width>0?x*detail_output_width/TS_UI_WIDTH-d->output_x:
        (x-d->x)*d->width/d->logical_width;
}
static int mosaic_detail_screen_y(const TsUiWaveformDetail *d,int y)
{
    return detail_output_height>0?y*detail_output_height/TS_UI_HEIGHT-d->output_y:
        (y-d->y)*d->height/d->logical_height;
}
static void mosaic_detail_ruler(TsUiWaveformDetail *d,const TsUiState *ui,double interval)
{
    int left=mosaic_detail_screen_x(d,113),label_x=mosaic_detail_screen_x(d,115),tick_x=mosaic_detail_screen_x(d,145);
    uint32_t tick_ink=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_EDGE,RGB(72,65,77));
    mosaic_detail_rect(d,left,0,d->width,d->height,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_BACKGROUND, RGB(11,13,16)));
    /* Both surfaces have exactly the same vertical bounds and pixel scale.
       Labels and tick marks use the canvas's world rounding and pan offset. */
    double sx=(double)(d->width-left)/38,sy=(double)d->height/TS_MOSAIC_CANVAS_HEIGHT;
    double rate=(ui->mosaic_scale>0?ui->mosaic_scale:24)*sy;
    int64_t pan=mosaic_detail_pixel(ui->mosaic_scroll*rate),line=mosaic_detail_pixel(sy);
    if(line<1)line=1;
    TsMosaicRange range=ui->mosaic_loop_drag?ui->mosaic_loop_preview:ui->mosaic?(ui->mosaic->marker_loop?ts_mosaic_marker_range(ui->mosaic,ui->mosaic->marker_active-1):ui->mosaic->loop_range):(TsMosaicRange){0,0};
    int64_t a=mosaic_detail_pixel(range.start*rate)-pan,b=mosaic_detail_pixel(range.end*rate)-pan;
    if(range.end>range.start)
        mosaic_detail_rect(d,left,a,d->width,b,ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_EDGE,RGB(45,65,66)));
    int64_t tick=(int64_t)floor(ui->mosaic_scroll/interval);
    for(;;++tick) {
        double time=tick*interval;int64_t y=mosaic_detail_pixel(time*rate)-pan;
        if(y>=d->height)break;
        char label[32];mosaic_time_label(label,sizeof(label),time,ui->mosaic_seconds_only);
        /* Occlusion belongs to world positions too. A marker crossing the
           viewport edge must not reveal a few pixels of the label under it. */
        int visible=1;
        int64_t label_top=y+mosaic_detail_pixel(2*sy),label_bottom=label_top+mosaic_detail_pixel(7*sy);
        for(int i=0;ui->mosaic && i<TS_MOSAIC_MARKERS;++i)if(ui->mosaic->markers[i].stored) {
            double mt=ui->mosaic_marker_drag==i+1?ui->mosaic_marker_preview:ui->mosaic->markers[i].time;
            int64_t top=mosaic_detail_pixel(mt*rate)-pan-mosaic_detail_pixel(4*sy),bottom=top+mosaic_detail_pixel(10*sy);
            if(label_top<bottom && label_bottom>top){visible=0;break;}
        }
        if(visible)
            mosaic_detail_text(d,label_x,y+mosaic_detail_pixel(2*sy),label,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DIM, RGB(133,127,141)),sx*fmin(1.0,36.0/fmax(1,strlen(label)*6)),sy);
        mosaic_detail_rect(d,tick_x,y,d->width,y+1,tick_ink);
    }
    if(range.end>range.start) {
        uint32_t ink=ts_theme_color(active_palette(),TS_THEME_MOSAIC,ui->mosaic && (ui->mosaic->repeat || ui->mosaic->marker_loop)?TS_COLOR_DATA2:TS_COLOR_DIM,RGB(129,206,200));
        if(a>=0 && a<d->height)mosaic_detail_rect(d,left,a-line,d->width,a+2*line,ink);
        if(b>=0 && b<d->height)mosaic_detail_rect(d,left,b-line,d->width,b+2*line,ink);
    }
}
static void mosaic_detail_sources(TsFramebuffer *fb,const TsUiState *ui,double interval)
{
    /* Extend the existing sidebar surface to cover the time ruler. The event
       surface and its raster dimensions stay untouched. */
    TsUiWaveformDetail *d=detail_region(1,10,66,141,TS_MOSAIC_CANVAS_HEIGHT);if(!d)return;
    static TsWaveformCache cache[16];
    detail_background(d,fb);
    int source_y=mosaic_detail_screen_y(d,74);
    double sx=(double)mosaic_detail_screen_x(d,103)/93;
    double sy=(double)(mosaic_detail_screen_y(d,340)-source_y)/266;
    for(int i=0;i<16;++i) {
        int n=ui->mosaic_source_offset+i;if(n>=ui->mosaic_source_count)break;
        const TsSample *s=ui->mosaic_sources[n].sample;if(!s || !s->data)continue;
        int x=(i%2)*49,y=(i/2)*34,selected=mosaic_source_selection(ui,n);
        uint32_t fill=selected?ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_EDGE, RGB(51,47,59)):ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_PANEL, RGB(40,36,44));
        uint32_t color=mosaic_color(ui->mosaic_sources[n].source?mosaic_source_color(ui->mosaic_sources[n].source):ui->mosaic_sources[n].hash);
        int first=(int)((x+4)*sx),last=(int)((x+39)*sx);
        int top=source_y+(int)((y+20)*sy),bottom=source_y+(int)((y+26)*sy);
        int width=last-first,bins=width<TS_WAVEFORM_CACHE_MAX_COLUMNS?width:TS_WAVEFORM_CACHE_MAX_COLUMNS;
        const TsMosaicSource *source=ui->mosaic_sources[n].source;
        if(source && source->pattern){
            if(mosaic_pattern_changed(ui,source->pattern))continue;
            mosaic_detail_rect(d,first,top,last,bottom,fill);
            const TsPatternCard *p=source->pattern;int rows=p->score.patterns[0]->rows;
            for(int row=0;row<rows;++row)for(int lane=0;lane<p->score.channel_count;++lane){
                int note=p->cells[row][lane][0];if(!note || note>96)continue;
                int nx=first+(note-1)*(last-first-4)/96,ny=top+row*(bottom-top-2)/rows;
                mosaic_detail_rect(d,nx,ny,nx+fmax(1,3*sx),ny+fmax(1,sy),color);
            }
            continue;
        }
        top=source_y+(int)((y+20)*sy);
        TsWaveformRequest request={.sample=s,.first=0,.last=s->frames,.width=bins,.revision=(ui->mosaic?ui->mosaic->epoch:0)^ui->mosaic_sources[n].hash};
        if(!ts_waveform_cache_prepare(&cache[i],&request))continue;
        for(int py=top;py<bottom;++py)for(int px=first;px<last;++px)d->pixels[(size_t)py*d->width+px]=fill;
        for(int px=first;px<last;++px) {
            const TsWaveformColumn *c=&cache[i].columns[(px-first)*bins/width];
            double lo=source_y+(y+23.5-fmaxf(-1,fminf(1,c->maximum))*3)*sy;
            double hi=source_y+(y+23.5-fmaxf(-1,fminf(1,c->minimum))*3)*sy;
            detail_line(d,px,lo,px,hi,color);
        }
    }
    mosaic_detail_ruler(d,ui,interval);
    mosaic_detail_markers(d,ui,1);
    d->valid=1;detail_capture_slot(fb,1);
}
