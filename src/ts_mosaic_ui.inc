#include "tapesister/fx_rack.h"
/* Mosaic uses the native pixel renderer and the same master strip. Geometry
   is time in seconds vertically; horizontal space carries no audio meaning. */
static void mosaic_filter_button(TsFramebuffer *fb,int x,int y,int width,const char *label,int selected,int placed)
{
    uint32_t ink=ts_theme_color(active_palette(),TS_THEME_MOSAIC,placed?TS_COLOR_DATA1:TS_COLOR_DATA2,placed?RGB(245,184,91):RGB(129,206,200));
    rect(fb,x,y,width,14,selected?ink:ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_EDGE,RGB(74,70,82)));
    rect(fb,x+1,y+1,width-2,12,ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_PANEL,RGB(31,28,38)));
    text(fb,x+(width-(int)strlen(label)*6)/2,y+3,label,ink,1);
}
static uint32_t mosaic_color(uint64_t id)
{
    static const int roles[]={TS_COLOR_DATA2,TS_COLOR_DATA1,TS_COLOR_DATA5,TS_COLOR_DATA4,TS_COLOR_DATA3};
    return ts_theme_legacy(active_palette(),TS_THEME_MOSAIC,roles[id%5],TS_PALETTE_MOSAIC_TILE_1+id%5);
}
static uint64_t mosaic_source_color(const TsMosaicSource *s)
{return s->pattern?(s->pattern->lineage*131+s->pattern->id):s->hash;}
uint32_t ts_ui_mosaic_card_color(const TsPalette *palette,const TsMosaicEvent *e)
{
    if(e->color)return e->color;
    if(e->live)return RGB(245,184,91);
    uint64_t id=e->source?mosaic_source_color(e->source):0;
    static const int roles[]={TS_COLOR_DATA2,TS_COLOR_DATA1,TS_COLOR_DATA5,TS_COLOR_DATA4,TS_COLOR_DATA3};
    return ts_theme_legacy(palette,TS_THEME_MOSAIC,roles[id%5],TS_PALETTE_MOSAIC_TILE_1+id%5);
}
static const char *mosaic_live_state_name(const TsUiState *,const TsMosaicEvent *);
static void mosaic_live_length_label(const TsMosaicEvent *e,char *label,size_t size)
{snprintf(label,size,"X%.3G %s",e->duration/fmax(.000001,ts_mosaic_live_cycle(e)),e->live_finite?"END":"INF");}
/* Show the actual destination on a live card so the player can check
   upcoming changes without opening a second window. */
static const char *mosaic_input_destination(const TsUiState *ui,const TsMosaicEvent *e,char *label,size_t size)
{
    const TsSourceRoute *r=&e->output_route;
    const TsMatrixControls *matrix=&ui->config.matrix;
    int bus=r->matrix_enabled!=TS_ROUTE_MATRIX;
    int count=bus+(r->fx?(int)r->fx->count:0),port=-1;
    for(int d=0;d<TS_MATRIX_DESTINATIONS;++d)if(r->matrix_gain[d]){port=d;++count;}
    if(!count)return "PATCH F9";
    if(count>1){snprintf(label,size,"%d ROUTES",count);return label;}
    if(bus)return "MOSAIC BUS";
    if(port==TS_MATRIX_MAIN)return "DRY TO MAIN";
    int slot=port<0?ts_fx_find(matrix,r->fx->send[0].id):ts_matrix_effect_index(port);
    const TsMatrixEffectControls *fx=ts_matrix_effect_at(matrix,slot);
    if(fx && fx->id){
        snprintf(label,size,"%.12s #%u",ts_matrix_effect_short_name(fx->type),(unsigned)fx->id);
        return label;
    }
    if(port<0 || slot>=0)return "CHECK F9";
    int pair=ts_matrix_output_pair(port);
    if(pair>=0){snprintf(label,size,"OUT %d/%d",2*pair+1,2*pair+2);return label;}
    if(port>=TS_MATRIX_EFFECT_SC_BASE)return "SIDECHAIN";
    return ts_matrix_node_name(port);
}
static void mosaic_pattern_label(const TsUiState *ui,const TsMosaicEvent *e,char *label,size_t size)
{
    if(e->source->input_first){
        const char *base=e->source->sample.name;
        if(!strncmp(e->name,base,strlen(base)))snprintf(label,size,"%s %.2fS",e->source->input_channels==1?"MONO":"STEREO",e->duration);
        else snprintf(label,size,"%s / %.24s",e->source->input_channels==1?"MONO":"ST",base);
        return;
    }
    if(e->live){snprintf(label,size,"%s",mosaic_live_state_name(ui,e));return;}
    if(e->source->video_path[0]){snprintf(label,size,"VISUAL %s",e->video_random_start?"RANDOM START":"FROM START");return;}
    if(!e->source->pattern)return;
    const TsPatternCard *p=e->source->pattern;int pending=0;
    const TsMosaicEvent *live=ts_mosaic_find(ui->mosaic,e->id);
    if(live)pending=ui->mosaic_pattern_pending[live-ui->mosaic->events];
    if(p->mode==TS_CARD_SONG){snprintf(label,size,"TS SONG");return;}
    if(p->mode==TS_CARD_PATTERN){snprintf(label,size,"TS PTN %02X",ts_tracker_card_number(p,p->id));return;}
    if(pending)snprintf(label,size,"PENDING");
    else if(p->older)snprintf(label,size,"OLD V%u",p->version);
    else snprintf(label,size,"V%u %+dST",p->version,e->notes[0]-60);
}
static int mosaic_pattern_changed(const TsUiState *ui,const TsPatternCard *p)
{
    for(int i=0;i<TS_MOSAIC_EVENTS;++i){const TsMosaicEvent *e=&ui->mosaic->events[i];
        const TsPatternCard *old=e->id?e->source->pattern:NULL;
        if(old && old->older && old->lineage==p->lineage && old->id==p->id)return 1;
    }
    return 0;
}
static void mosaic_button_height(TsFramebuffer *fb,int x,int y,int w,int h,const char *label,int active)
{
    int inset=h<12?1:2;
    rect(fb,x,y,w,h,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_EDGE, RGB(64,54,70)));rect(fb,x+inset,y+inset,w-2*inset,h-2*inset,active?ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_EDGE, RGB(45,65,66)):ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_EDGE, RGB(46,39,51)));
    text(fb,x+(w-(int)strlen(label)*6)/2,y+(h-7)/2,label,active?ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DATA2, RGB(134,214,205)):ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_TEXT, RGB(210,199,217)),1);
}

static void mosaic_button(TsFramebuffer *fb,int x,int y,int w,const char *label,int active,int small)
{mosaic_button_height(fb,x,y,w,small?16:24,label,active);}

#include "ts_mosaic_live_ui.inc"

static void mosaic_canvas_rect(TsFramebuffer *fb,const TsUiState *ui,int x,int y,int w,int h,uint32_t color)
{
    int right=x+w,bottom=y+h;
    if(x<151)x=151;
    if(y<66)y=66;
    if(right>ts_ui_mosaic_canvas_right(ui))right=ts_ui_mosaic_canvas_right(ui);
    if(bottom>TS_MOSAIC_CANVAS_BOTTOM)bottom=TS_MOSAIC_CANVAS_BOTTOM;
    if(right>x && bottom>y)rect(fb,x,y,right-x,bottom-y,color);
}
static void mosaic_time_label(char *label,size_t size,double time,int seconds_only)
{
    if(seconds_only)snprintf(label,size,time<1000?"%04.1f":"%.0f",time);
    else if(time<60)snprintf(label,size,"%04.1f",time);
    else snprintf(label,size,"%02u:%02u",(unsigned)(time/60),(unsigned)time%60);
}
static int mosaic_ruler_label_visible(const TsUiState *ui,double time)
{
    double y=66+(time-ui->mosaic_scroll)*(ui->mosaic_scale>0?ui->mosaic_scale:24)+2;
    for(int i=0;i<TS_MOSAIC_MARKERS;++i) {
        int flag=ts_ui_mosaic_marker_y(ui,i);
        if(flag>=0 && y<flag+10 && y+7>flag)return 0;
    }
    return 1;
}
static void mosaic_ruler_label(TsFramebuffer *fb,int y,const char *label)
{
    /* Fit long seconds/minutes values within the existing ruler gutter. */
    double sx=fmin(1.0,36.0/fmax(1,strlen(label)*6));
    /* The logical fallback must also clip glyphs at the canvas edges. */
    for(int n=0;label[n];++n) {
        char c=label[n];if(c>='a' && c<='z')c=(char)(c-'a'+'A');
        const char *bits=glyph(c);
        for(int gy=0;gy<7;++gy)if(y+gy>=66 && y+gy<TS_MOSAIC_CANVAS_BOTTOM)
            for(int gx=0;gx<5;++gx)if(bits[gy*5+gx]=='1' && 115+(int)((n*6+gx)*sx)<151)
                rect(fb,115+(int)((n*6+gx)*sx),y+gy,1,1,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DIM, RGB(133,127,141)));
    }
}
static uint32_t mosaic_mix_color(uint32_t a,uint32_t b,float t)
{
    unsigned r=(unsigned)(((a>>16)&255)*(1-t)+((b>>16)&255)*t);
    unsigned g=(unsigned)(((a>>8)&255)*(1-t)+((b>>8)&255)*t);
    unsigned v=(unsigned)((a&255)*(1-t)+(b&255)*t);
    return 0xff000000u|(r<<16)|(g<<8)|v;
}
static uint32_t mosaic_selection_color(const TsUiState *ui,int primary)
{
    uint32_t focus=ts_theme_legacy(&ui->palette,TS_THEME_MOSAIC,TS_COLOR_FOCUS,TS_PALETTE_MOSAIC_HIGHLIGHT);
    return primary?focus:mosaic_mix_color(focus,ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_TEXT,RGB(224,214,233)),.55f);
}
static int mosaic_source_selection(const TsUiState *ui,int n)
{
    for(int i=0;i<ui->mosaic_source_pick_count;++i) {
        const TsMosaicSourceKey *key=&ui->mosaic_source_picks[i];
        if(key->event==ui->mosaic_sources[n].event && key->page==ui->mosaic_sources[n].bank_page && key->slot==ui->mosaic_sources[n].bank_slot)
            return i==0?2:1;
    }
    return !ui->mosaic_source_pick_count && n==ui->mosaic_source_selected?2:0;
}
static void mosaic_envelope(const TsMosaicSource *s,size_t first,size_t last,float *peak,float *rms)
{
    if(last<=first)last=first+1;
    if(last>s->sample.frames)last=s->sample.frames;
    size_t a=first*TS_MOSAIC_PEAKS/s->sample.frames,b=(last*TS_MOSAIC_PEAKS+s->sample.frames-1)/s->sample.frames;
    if(a>=TS_MOSAIC_PEAKS)a=TS_MOSAIC_PEAKS-1;
    if(b>TS_MOSAIC_PEAKS)b=TS_MOSAIC_PEAKS;if(b<=a)b=a+1;
    double energy=0;*peak=0;
    for(size_t i=a;i<b;++i){*peak=fmaxf(*peak,s->peaks[i]);energy+=(double)s->rms[i]*s->rms[i];}
    *rms=(float)sqrt(energy/(b-a));
}
#include "ts_mosaic_card_style.inc"
#include "ts_mosaic_fade_ui.inc"
#include "ts_mosaic_arrange_ui.inc"
#include "ts_mosaic_grid_ui.inc"
#include "ts_mosaic_array_ui.inc"
#include "ts_canvas_tiny_text.inc"

/* UI scratch in logical rows. Draw the automatic handoff as a tapered
   band, leaving the independent, editable IN/OUT handles on top. */
static uint8_t mosaic_input_plot[TS_MOSAIC_EVENTS*TS_MOSAIC_CANVAS_HEIGHT];
static void mosaic_input_band(const MosaicFadeSurface *s,int slot,int64_t x,int64_t w,
    int top,int bottom,uint32_t color,uint32_t fill)
{
    int64_t pad=(int64_t)ceil(6*s->sx),thickness=(int64_t)ceil(s->sx);
    if(w<=2*pad || slot<0)return;
    uint32_t tint=mosaic_mix_color(color,fill,.72f);
    for(int y=top;y<bottom;++y){
        int row=(int)((y-s->top)/s->sy);
        if(row<0 || row>=TS_MOSAIC_CANVAS_HEIGHT)continue;
        int64_t edge=x+pad+(w-2*pad)*mosaic_input_plot[slot*TS_MOSAIC_CANVAS_HEIGHT+row]/255;
        mosaic_fade_rect(s,x+pad,y,edge,y+1,tint);
        mosaic_fade_rect(s,edge-thickness,y,edge,y+1,color);
    }
}

static void mosaic_card_edges(const MosaicFadeSurface *s,int64_t x,int64_t y,int64_t right,int64_t bottom,
    uint32_t accent,uint32_t edge,int selected)
{
    int64_t width=(int64_t)fmax(1,round(s->sx*(selected?1.25:.55)));
    int64_t height=(int64_t)fmax(1,round(s->sy*(selected?1.25:.55)));
    mosaic_fade_rect(s,x,y,right,y+height,accent);
    mosaic_fade_rect(s,x,y+height,x+width,bottom-height,accent);
    mosaic_fade_rect(s,right-width,y+height,right,bottom-height,edge);
    mosaic_fade_rect(s,x,bottom-height,right,bottom,edge);
}

static void mosaic_card(TsFramebuffer *fb,const TsUiState *ui,const TsMosaicEvent *e,int selected,int dim,int ghost)
{
    if(!e->source)return;
    int input_slot=e->source->input_first && !ghost && !dim?(int)(e-ui->mosaic->events):-1;
    TsMosaicEvent preview;
    if(ui->mosaic_grab && selected && !ghost){ts_ui_mosaic_transform_event(ui,e,&preview);e=&preview;}
    double horizontal=ui->mosaic_hscale>0?ui->mosaic_hscale:1,scale=ui->mosaic_scale;
    double left=151+(e->x-ui->mosaic_xscroll)*horizontal,width=fmax(TS_MOSAIC_CARD_MIN_PIXELS,e->width*horizontal);
    double top=66+(e->start-ui->mosaic_scroll)*scale,bottom=top+fmax(TS_MOSAIC_CARD_MIN_PIXELS,e->duration*scale);
    if(left+width<=151 || left>=ts_ui_mosaic_canvas_right(ui) || bottom<=66 || top>=TS_MOSAIC_CANVAS_BOTTOM)return;
    int x=(int)left,w=(int)width,y=(int)fmax(66,top),end=(int)fmin(TS_MOSAIC_CANVAS_BOTTOM,bottom),h=end-y;
    if(h<1)h=1;
    uint32_t color=ts_ui_mosaic_card_color(&ui->palette,e),fill=selected?ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_SELECTION, RGB(50,46,59)):ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_PANEL, RGB(32,31,39));
    if(dim){color=mosaic_mix_color(color,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_PANEL, RGB(19,20,26)),.70f);fill=ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_PANEL, RGB(23,24,30));}
    if(dim)color=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_MUTED,color);
    if(e->solo)color=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_SOLO,color);
    if(ghost)color=mosaic_mix_color(color,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_PANEL, RGB(16,18,24)),.55f);
    MosaicCardStyle style=mosaic_card_style(ui,e,width,bottom-top,selected);
    int hovered=e->id==ui->mosaic_hover_event;
    int tiny=!ghost && !style.chars && width>=12 && bottom-top>=7;
    if(style.compact)fill=mosaic_mix_color(fill,color,dim?.10f:selected?.32f:.24f);
    MosaicFadeSurface fades={fb->pixels,TS_UI_WIDTH,151,66,ts_ui_mosaic_canvas_right(ui),TS_MOSAIC_CANVAS_BOTTOM,1,1,scale};
    if(!ghost)mosaic_canvas_rect(fb,ui,x,y,w,h,fill);
    if((width<8 || bottom-top<8) && !tiny) {
        mosaic_canvas_rect(fb,ui,x,y,w,h,selected?mosaic_selection_color(ui,e->id==ui->mosaic_selected):hovered?mosaic_hover_color(color):color);return;
    }
    if(e->source->video_path[0]) {
        color=selected?mosaic_selection_color(ui,e->id==ui->mosaic_selected):hovered?mosaic_hover_color(RGB(133,190,239)):RGB(133,190,239);
        if(ghost)color=mosaic_mix_color(color,RGB(16,18,24),.55f);
        mosaic_card_edges(&fades,x,(int64_t)top,x+w,(int64_t)bottom,color,mosaic_mix_color(color,fill,.4f),selected);
        if(tiny) {
            CanvasTextSurface surface={fb->pixels,TS_UI_WIDTH,151,66,ts_ui_mosaic_canvas_right(ui),TS_MOSAIC_CANVAS_BOTTOM};
            canvas_tiny_text(&surface,x+2,(int64_t)top+1,1,(w-4)/4,mosaic_layer_name(ui,e),color);
        } else if(x>=151 && top>=66 && style.chars>0){char label[64];int chars=style.chars;
            snprintf(label,sizeof(label),"%.*s",chars,style.compact?"VISUAL":ts_mosaic_video_overridden(ui->mosaic,e)?"VISUAL / OVERRIDDEN":e->source->video_pool?"VISUAL / RANDOM POOL":"VISUAL / FILE");
            text(fb,x+(int)style.margin,y+(style.compact?2:5),label,color,1);
            if(!style.compact && h>23){snprintf(label,sizeof(label),"%.*s",chars,e->video_random_start?"RANDOM POSITION":"FROM BEGINNING");text(fb,x+5,y+15,label,color,1);}}
        if(!ghost && style.focused)mosaic_resize_handles(&fades,ui,e,x,(int64_t)top,x+w,(int64_t)bottom,selected);
        return;
    }
    double duration=e->source->input_first?e->duration:e->source->pattern?e->source->pattern->duration:(double)(e->last-e->first)/e->source->sample.sample_rate;
    int first_row=(int)fmax(66,top+(tiny?7:style.header)),last_row=(int)fmin(TS_MOSAIC_CANVAS_BOTTOM,bottom-style.footer);
    if(e->source->input_first)mosaic_input_band(&fades,input_slot,x,w,first_row,last_row,color,fill);
    else for(int yy=first_row;yy<last_row;++yy) {
        if(ghost && (yy&1))continue;
        double elapsed=fmax(0,ui->mosaic_scroll+(yy-66)/scale-e->start);
        if(!e->looping && !e->live && elapsed>=duration)continue;
        double phase=fmod(elapsed,duration),span=1/scale;
        if(e->source->pattern){
            const TsPatternCard *p=e->source->pattern;int row=(int)(phase*p->score.bpm/(2.5*p->score.ticks_per_line));
            const TsCardRow *step=p->mode?&p->sequence[ts_tracker_card_row_at(p,phase)]:NULL;
            if(step)row=step->row;
            if(step || row<p->score.patterns[0]->rows)for(int l=0;l<p->score.channel_count;++l){int note=step?p->patterns[step->pattern][row][l][0]:p->cells[row][l][0];if(note>0 && note<=96)mosaic_canvas_rect(fb,ui,x+5+(note-1)*(w-14)/96,yy,4,1,color);}
            if((e->looping || e->live) && span<duration && yy>first_row && phase<span)mosaic_canvas_rect(fb,ui,x+4,yy,w-8,1,mosaic_mix_color(color,fill,.75f));
            continue;
        }
        size_t first=e->first+(size_t)(phase*e->source->sample.sample_rate);
        size_t last=e->first+(size_t)(fmin(duration,phase+span)*e->source->sample.sample_rate);
        float peak,rms;mosaic_envelope(e->source,first,last,&peak,&rms);
        if((e->looping || e->live) && phase+span>=duration) {
            float p,r;mosaic_envelope(e->source,e->first,span>=duration?e->last:
                e->first+(size_t)((phase+span-duration)*e->source->sample.sample_rate),&p,&r);
            peak=fmaxf(peak,p);rms=fmaxf(rms,r);
        }
        float half=fmaxf(0,(w-14)*.43f);
        int amplitude=(int)(fminf(1,peak)*half),body=(int)(fminf(1,rms)*half);
        mosaic_canvas_rect(fb,ui,x+w/2-amplitude,yy,1+amplitude*2,1,mosaic_mix_color(color,fill,.50f));
        mosaic_canvas_rect(fb,ui,x+w/2-body,yy,1+body*2,1,color);
        if((e->looping || e->live) && span<duration && yy>first_row && phase<span)
            mosaic_canvas_rect(fb,ui,x+4,yy,w-8,1,dim?ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_PANEL, RGB(35,34,41)):ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_EDGE, RGB(72,65,77)));
    }
    if(ghost) {
        for(int xx=x;xx<x+w;xx+=6){mosaic_canvas_rect(fb,ui,xx,y,3,1,color);mosaic_canvas_rect(fb,ui,xx,end-1,3,1,color);}
        for(int yy=y;yy<end;yy+=6){mosaic_canvas_rect(fb,ui,x,yy,1,3,color);mosaic_canvas_rect(fb,ui,x+w-1,yy,1,3,color);}
        return;
    }
    uint32_t border=selected?mosaic_selection_color(ui,e->id==ui->mosaic_selected):hovered?mosaic_hover_color(color):color;
    mosaic_fade_shape(&fades,e,x,(int64_t)top,x+w,(int64_t)bottom,style.focused?border:mosaic_mix_color(color,fill,.30f));
    mosaic_card_edges(&fades,x,(int64_t)top,x+w,(int64_t)bottom,border,style.focused?border:mosaic_mix_color(border,fill,.4f),selected);
    /* Playback stripe is independent of the selection outline and the
       card's saved color. The normal card border still means selection. */
    if(e->live && !dim && w>=10 && h>=7) {
        uint32_t running=mosaic_live_state_color(ui,e);
        if(running)mosaic_canvas_rect(fb,ui,x+2,y+2,3,h-4,running);
    }
    char label[100];
    if(tiny) {
        CanvasTextSurface surface={fb->pixels,TS_UI_WIDTH,151,66,ts_ui_mosaic_canvas_right(ui),TS_MOSAIC_CANVAS_BOTTOM};
        canvas_tiny_text(&surface,x+2,(int64_t)top+1,1,(w-4)/4,mosaic_layer_name(ui,e),
            dim?color:ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_TEXT,RGB(224,214,233)));
    } else if(top>=66 && style.chars>0 && x>=151) {
        int chars=(int)fmin(style.chars,(ts_ui_mosaic_canvas_right(ui)-x-style.margin)/6);
        mosaic_card_name(label,sizeof(label),mosaic_layer_name(ui,e),chars);
        text(fb,x+(int)style.margin,y+(style.compact?2:4),label,
            dim?color:ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_TEXT,RGB(224,214,233)),1);
    }
    if(!style.compact && top>=66 && h>=25 && x>=151 && w>=24) {
        char notes[40]="",note[8];
        for(int n=0;n<e->note_count;++n) {
            size_t used=strlen(notes);
            if(e->source->pattern)snprintf(notes+used,sizeof(notes)-used,"%s%+dST",n?" ":"",e->notes[n]-60);
            else snprintf(notes+used,sizeof(notes)-used,"%s%s",n?" ":"",ts_midi_note_name(e->notes[n],note,sizeof(note)));
        }
        int chars=(int)fmax(0,((x+w>ts_ui_mosaic_canvas_right(ui)?ts_ui_mosaic_canvas_right(ui)-x:w)-30)/6);mosaic_pattern_label(ui,e,notes,sizeof(notes));snprintf(label,sizeof(label),"%.*s",chars,notes);
        text(fb,x+6,y+14,label,dim?ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_EDGE, RGB(66,64,75)):ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DIM, RGB(156,147,165)),1);
    }
    if(!style.compact && h>38 && bottom<TS_MOSAIC_CANVAS_BOTTOM && x>=151 && x+36<ts_ui_mosaic_canvas_right(ui) && w>=36) {
        int chars=(int)fmax(0,((x+w>ts_ui_mosaic_canvas_right(ui)?ts_ui_mosaic_canvas_right(ui)-x:w)-30)/6);
        char repetitions[32];if(e->live)mosaic_live_length_label(e,repetitions,sizeof(repetitions));
        const char *state=e->muted?"MUTE":e->solo?"SOLO":dim?(chars>=8?"SOLO OUT":"EXCL"):e->source->input_first?mosaic_input_destination(ui,e,repetitions,sizeof(repetitions)):e->live?repetitions:e->looping?"LOOP":"ONCE";
        snprintf(label,sizeof(label),"%.*s",chars,state);text(fb,x+6,end-11,label,color,1);
    }
    if(!style.compact && e->live && top>=66 && bottom-top>=28 && w>=24) {
        const TsMosaicLive *l=mosaic_live_snapshot(ui,e);
        /* A source phase strip is separate from the timeline waveform: finite
           cards can show several cycles, and INF height is only a footprint. */
        mosaic_canvas_rect(fb,ui,x+3,(int)top+24,w-6,1,mosaic_mix_color(color,fill,.6f));
        if(l && l->id==e->id && l->state==TS_MOSAIC_LIVE_PLAYING)
            mosaic_canvas_rect(fb,ui,x+3+(int)(fmax(0,fmin(1,l->phase))*(w-8)),(int)top+22,2,5,RGB(255,224,150));
    }
    if(style.focused) {
        mosaic_card_pan(&fades,ui,e,x,(int64_t)top,x+w,(int64_t)bottom,color,selected);
        mosaic_fade_handles(&fades,ui,e,x,(int64_t)top,x+w,(int64_t)bottom,
            selected?mosaic_selection_color(ui,e->id==ui->mosaic_selected):color,selected);
        mosaic_resize_handles(&fades,ui,e,x,(int64_t)top,x+w,(int64_t)bottom,selected);
    }
}

static void mosaic_recording_card(TsFramebuffer *,TsUiWaveformDetail *,const TsUiState *);
#include "ts_mosaic_waveform_detail.inc"
#include "ts_mosaic_record_preview.inc"

static void mosaic_slider(TsFramebuffer *fb,int x,int y,int width,double amount,int center,int enabled)
{
    uint32_t ink=enabled?ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DATA2, RGB(129,206,200)):ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_EDGE, RGB(65,62,73));
    rect(fb,x,y+2,width,2,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_EDGE, RGB(66,60,77)));
    if(center)rect(fb,x+width/2,y,1,6,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DIM, RGB(185,171,154)));
    int at=(int)llround(fmax(0,fmin(1,amount))*(width-1));
    if(enabled)rect(fb,x+at-1,y,3,6,ink);
}
static void mosaic_mix_controls(TsFramebuffer *fb,const TsUiState *ui,int any_solo)
{
    TsMosaicEvent *e=ts_mosaic_find(ui->mosaic,ui->mosaic_selected);
    if(e && e->source->video_path[0]) {
        char label[100];snprintf(label,sizeof(label),"VISUAL / %s / %s",e->source->video_pool?"RANDOM POOL":"FILE",e->video_random_start?"RANDOM POSITION":"BEGINNING");
        text(fb,104,384,label,RGB(133,190,239),1);text(fb,400,384,"RIGHT-CLICK TO EDIT",RGB(133,190,239),1);return;
    }
    const char *names[]={"LEVEL","PAN","IN","OUT"};
    for(int i=0;i<4;++i) {
        int x=TS_MOSAIC_MIX_X+i*TS_MOSAIC_MIX_STEP;char label[32];double value=0;
        if(!e)snprintf(label,sizeof(label),"%s --",names[i]);
        else if(i==0) {
            value=e->gain/2;
            if(e->gain<=0)snprintf(label,sizeof(label),"LEVEL -INF");
            else snprintf(label,sizeof(label),"LEVEL %+.1fDB",20*log10(e->gain));
        } else if(i==1) {
            value=(e->pan+1)*.5;
            if(fabsf(e->pan)<.005f)snprintf(label,sizeof(label),"PAN CENTER");
            else snprintf(label,sizeof(label),"PAN %s %.0f%%",e->pan<0?"L":"R",100*fabsf(e->pan));
        } else {
            double seconds=i==2?e->fade_in:e->fade_out;
            value=sqrt(fmin(1,seconds/e->duration));
            snprintf(label,sizeof(label),"%s %.2fS",names[i],seconds);
        }
        int enabled=e && !(i==3 && e->live && !e->live_finite);
        if(e && !enabled)snprintf(label,sizeof(label),"OUT: LIVE");
        text(fb,x,382,label,enabled?ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DIM, RGB(182,174,190)):ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_GRID, RGB(97,92,105)),1);
        mosaic_slider(fb,x+2,392,TS_MOSAIC_MIX_W-4,value,i<2,enabled);
    }
    if(any_solo)mosaic_button(fb,444,381,94,"CLEAR SOLO",1,1);
    else {
        int count=0;for(int i=0;i<TS_MOSAIC_EVENTS;++i) {
            uint64_t id=ui->mosaic->events[i].id;
            count+=id && (id==ui->mosaic_selected || id==ui->mosaic_selection[i]);
        }
        char label[20];snprintf(label,sizeof(label),"%d SELECTED",count);text(fb,444,386,label,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DIM, RGB(133,127,141)),1);
    }
}

/* The same visible time range fits inside the bordered editor, clear of tools. */
double ts_ui_mosaic_volume_y(const TsUiState *ui,double time)
{
    double scale=ui->mosaic_scale>0?ui->mosaic_scale:24;
    return TS_MOSAIC_ENV_TOP+TS_MOSAIC_ENV_PAD+(time-ui->mosaic_scroll)*scale*
        (TS_MOSAIC_ENV_BOTTOM-TS_MOSAIC_ENV_TOP-2*TS_MOSAIC_ENV_PAD)/TS_MOSAIC_CANVAS_HEIGHT;
}
double ts_ui_mosaic_volume_time(const TsUiState *ui,double y)
{
    double scale=ui->mosaic_scale>0?ui->mosaic_scale:24;
    return ui->mosaic_scroll+(y-TS_MOSAIC_ENV_TOP-TS_MOSAIC_ENV_PAD)*TS_MOSAIC_CANVAS_HEIGHT/
        ((TS_MOSAIC_ENV_BOTTOM-TS_MOSAIC_ENV_TOP-2*TS_MOSAIC_ENV_PAD)*scale);
}
static void mosaic_volume_lane(TsFramebuffer *fb,const TsUiState *ui,double interval)
{
    const TsMosaic *m=ui->mosaic;
    int left=TS_MOSAIC_ENV_X,right=TS_MOSAIC_ENV_RIGHT;
    int top=TS_MOSAIC_ENV_TOP,bottom=TS_MOSAIC_ENV_BOTTOM,pad=TS_MOSAIC_ENV_PAD;
    rect(fb,left,top,right-left+1,bottom-top+1,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_GRID, RGB(83,68,95)));
    rect(fb,left+1,top+1,right-left-1,bottom-top-1,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_BACKGROUND, RGB(11,13,16)));
    double end=ts_mosaic_end(m),scale=ui->mosaic_scale>0?ui->mosaic_scale:24;
    for(double t=ceil(ui->mosaic_scroll/interval)*interval;t<ui->mosaic_scroll+TS_MOSAIC_CANVAS_HEIGHT/scale;t+=interval) {
        int y=(int)lrint(ts_ui_mosaic_volume_y(ui,t));
        if(y>top && y<bottom)rect(fb,left+1,y,right-left-1,1,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_PANEL, RGB(28,30,35)));
    }
    int previous=-1;
    for(int y=top+pad;y<=bottom-pad;++y) {
        double t=ts_ui_mosaic_volume_time(ui,y);
        if(end<=0 || t<0 || t>end){previous=-1;continue;}
        int x=left+pad+(int)lrintf(ts_mosaic_volume_at(m,t/end)*(right-left-2*pad));
        int a=previous<0?x:previous;
        rect(fb,a<x?a:x,y,abs(x-a)+1,1,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DATA2, RGB(91,206,211)));previous=x;
    }
    double play_y=ts_ui_mosaic_volume_y(ui,ui->mosaic_time);
    if(play_y>=top+pad && play_y<=bottom-pad)
        rect(fb,left+1,(int)lrint(play_y),right-left-1,1,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DATA2, RGB(129,206,200)));
    if(end>0)for(int i=0;i<2;++i) {
        double y=ts_ui_mosaic_volume_y(ui,i?end:0);
        if(y<top+pad || y>bottom-pad)continue;
        int x=left+pad+(int)lrintf(ts_mosaic_volume_at(m,i)*(right-left-2*pad));
        rect(fb,x-2,(int)lrint(y)-2,5,5,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DATA2, RGB(91,206,211)));
        rect(fb,x-1,(int)lrint(y)-1,3,3,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_BACKGROUND, RGB(11,13,16)));
    }
    mosaic_button(fb,left,68,15,"R",0,1);
    mosaic_button(fb,left+23,68,15,"",0,1);
    for(int i=0;i<4;++i){rect(fb,left+30-i,73+i,1,1,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_TEXT, RGB(210,199,217)));rect(fb,left+30+i,73+i,1,1,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_TEXT, RGB(210,199,217)));}
    mosaic_button(fb,right-15,68,15,"S",0,1);
    mosaic_button(fb,left,339,15,"/",0,1);
    mosaic_button(fb,right-15,339,15,"V",0,1);
}

#include "ts_mosaic_marker_ui.inc"

#include "ts_mosaic_gallery_ui.inc"
#include "ts_mosaic_video_ui.inc"
static void mosaic_context_render(TsFramebuffer *fb,const TsUiState *ui)
{
    if(!ui->mosaic_context_open)return;
    int x=ui->mosaic_context_x,y=ui->mosaic_context_y;
    static const char *items[]={"NAME / COLOR    F2","MUTE            M","SOLO        ALT+S","DELETE","COPY CARDS  CTRL+C","PASTE CARDS CTRL+V","ADD VIDEO","ARRAY SOURCES...","CLOSE MENU"};
    frame(fb,x,y,180,220,PAL_DESKTOP,PAL_MOUSE);
    if(ui->mosaic_context_open==2){
        const TsMosaicEvent *e=ts_mosaic_find(ui->mosaic,ui->tracker_card_target);
        if(!e || !e->source->pattern)return;
        const TsPatternCard *p=e->source->pattern;
        text(fb,x+8,y+8,"SONG / PLAY ORDER LIST",p->mode==TS_CARD_SONG?PAL_MOUSE:PAL_TEXT,1);
        for(int j=0;j<8;++j){
            int i=ui->tracker_card_page*8+j;
            if(i>=p->score.pattern_count)break;
            TsPatternId id=p->score.patterns[i]->id;char line[30];
            snprintf(line,sizeof(line),"PATTERN %02X  %.14s",ts_tracker_card_number(p,id),p->score.patterns[i]->name);
            text(fb,x+8,y+30+j*20,line,p->mode==TS_CARD_PATTERN && id==p->id?PAL_MOUSE:PAL_TEXT,1);
        }
        char page[32];snprintf(page,sizeof(page),"< PREV    %d/%d    NEXT >",ui->tracker_card_page+1,(p->score.pattern_count+7)/8);
        text(fb,x+8,y+194,page,PAL_TEXT,1);return;
    }
    const TsMosaicEvent *e=ts_mosaic_find(ui->mosaic,ui->mosaic_selected);
    const char *last=ui->tracker_card_target?"SONG / PATTERN...":e && e->source->input_first?"EDIT CROSSFADE...":items[8];
    for(int i=0;i<9;++i)text(fb,x+10,y+9+i*24,i==8?last:items[i],PAL_TEXT,1);
}
#include "ts_mosaic_routing_ui.inc"
#include "ts_dj_ui.inc"
static void mosaic_render(TsFramebuffer *fb,const TsUiState *ui,const TsInstrument *instrument)
{
    const TsMosaic *m=ui->mosaic;
    clear(fb,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_BACKGROUND, RGB(15,16,19)));
    rect(fb,0,0,640,32,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_BACKGROUND, RGB(12,12,12)));sister_portal_render(fb,ui);
    mosaic_button(fb,164,4,46,"GALLERY",ui->mosaic_gallery_open,1);
    mosaic_button(fb,214,4,46,"CFG",0,1);mosaic_button(fb,264,4,32,"FT2",0,1);
    mosaic_button(fb,300,4,56,"CANVAS",0,1);mosaic_button(fb,360,4,38,"SAVE",0,1);
    mosaic_button(fb,TS_UI_EXPORT_X,4,TS_UI_EXPORT_W,"EXPORT",0,1);
    mosaic_button(fb,TS_UI_EXIT_X,4,TS_UI_EXIT_W,"EXIT",0,1);
    mosaic_button(fb,TS_UI_CDP_X,4,TS_UI_CDP_W,"CDP",0,1);
    mosaic_button_height(fb,TS_UI_MASTER_LIMITER_X,TS_UI_MASTER_LIMITER_Y,TS_UI_MASTER_LIMITER_W,22,"EQ",ui->master_eq_open);
    master_output_fader(fb,ui->master_output.gain,TS_UI_MASTER_OUTPUT_X,TS_UI_MASTER_OUTPUT_Y);
    master_output_meter(fb,&ui->master_output,TS_UI_MASTER_METER_X,TS_UI_MASTER_METER_Y);
    mosaic_filter_button(fb,10,33,44,"AUDIO",ui->mosaic_source_filter==TS_MOSAIC_BROWSER_AUDIO,0);
    mosaic_filter_button(fb,56,33,54,"PATTERNS",ui->mosaic_source_filter==TS_MOSAIC_BROWSER_PATTERNS,0);
    mosaic_filter_button(fb,10,48,44,"LOOPS",ui->mosaic_source_filter==TS_MOSAIC_BROWSER_LOOPS,1);
    mosaic_filter_button(fb,56,48,54,"EVENTS",ui->mosaic_source_filter==TS_MOSAIC_BROWSER_EVENTS,1);
    char label[100];
    int inputs=ui->mosaic_source_filter==TS_MOSAIC_BROWSER_INPUTS;
    uint32_t input_ink=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_DATA2,RGB(129,206,200));
    uint32_t input_dim=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_DIM,RGB(166,155,178));
    rect(fb,10,62,49,11,inputs?input_ink:ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_EDGE,RGB(74,70,82)));
    rect(fb,11,63,47,9,ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_PANEL,RGB(31,28,38)));
    text(fb,17,64,"INPUTS",input_ink,1);
    uint32_t live_ink=ui->mosaic_live_open || ui->mosaic_live_loops || ui->mosaic_live_recording?RGB(245,184,91):
        ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_DIM,RGB(178,163,189));
    rect(fb,TS_MOSAIC_LIVE_BUTTON_X,TS_MOSAIC_LIVE_BUTTON_Y,TS_MOSAIC_LIVE_BUTTON_W,TS_MOSAIC_LIVE_BUTTON_H,live_ink);
    rect(fb,TS_MOSAIC_LIVE_BUTTON_X+1,TS_MOSAIC_LIVE_BUTTON_Y+1,TS_MOSAIC_LIVE_BUTTON_W-2,TS_MOSAIC_LIVE_BUTTON_H-2,
        ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_BACKGROUND,RGB(12,12,12)));
    text(fb,TS_MOSAIC_LIVE_BUTTON_X+6,TS_MOSAIC_LIVE_BUTTON_Y+3,"LOOPER",live_ink,1);
    mosaic_button(fb,118,39,42,ui->mosaic_playing?"PAUSE":"PLAY",ui->mosaic_playing,1);
    mosaic_button(fb,164,39,38,"STOP",ui->mosaic_engine_stopped,1);
    int rec=ui->file_record_state==TS_PERFORMANCE_FILE_RECORDING;
    mosaic_button(fb,206,39,64,rec?"STOP REC":"REC FILE",rec,1);
    mosaic_button(fb,274,39,44,"REPEAT",m && (m->repeat || m->marker_loop),1);
    const char *tile_label=ui->mosaic_recording ?
        (ui->capture_state==TS_CAPTURE_RECORDING ? "STOP TILE" :
         ui->capture_state==TS_CAPTURE_ARMED_WAITING_FOR_TRIGGER ? "CANCEL" : "TILE WAIT") :
         ui->mosaic_record_source==TS_RECORD_SOURCE_SOURCES ? "REC SRC" :
         ui->mosaic_record_source==TS_RECORD_SOURCE_OUTPUT ? "REC OUT" :
         ui->mosaic_record_source==TS_RECORD_SOURCE_EXT ? "REC EXT" : "REC DRY";
    mosaic_button(fb,TS_MOSAIC_REC_TILE_X,TS_MOSAIC_REC_TILE_Y,TS_MOSAIC_REC_TILE_W,tile_label,ui->mosaic_recording,1);
    if(ui->mosaic_recording && ui->capture_state==TS_CAPTURE_RECORDING) {
        int x=TS_MOSAIC_REC_TILE_X,y=TS_MOSAIC_REC_TILE_Y,w=TS_MOSAIC_REC_TILE_W;
        rect(fb,x,y,w,16,ui->text_cursor_visible?ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DATA5, RGB(244,112,117)):ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DATA5, RGB(161,67,78)));
        rect(fb,x+2,y+2,w-4,12,ui->text_cursor_visible?ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DATA5, RGB(112,35,48)):ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_GRID, RGB(59,28,37)));
        text(fb,x+(w-54)/2,y+4,"STOP TILE",ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_TEXT, RGB(255,229,225)),1);
    }
    if(ui->mosaic_seconds_only) {
        if(ui->mosaic_time<1000)snprintf(label,sizeof(label),"%06.2fs",ui->mosaic_time);
        else if(ui->mosaic_time<100000)snprintf(label,sizeof(label),"%6.1fs",ui->mosaic_time);
        else snprintf(label,sizeof(label),"%.0fs",ui->mosaic_time);
    } else {
        /* Round before splitting so minute boundaries never read 00:60.00. */
        unsigned ticks=(unsigned)llround(fmax(0,ui->mosaic_time)*100);
        if(ticks<600000)snprintf(label,sizeof(label),"%02u:%02u.%02u",ticks/6000,(ticks/100)%60,ticks%100);
        else {ticks=(ticks+50)/100;snprintf(label,sizeof(label),"%u:%02u",ticks/60,ticks%60);}
    }
    text(fb,392,44,label,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DATA2, RGB(129,206,200)),1);
    rect(fb,TS_MOSAIC_FOLLOW_X,42,10,10,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DIM, RGB(112,105,122)));rect(fb,TS_MOSAIC_FOLLOW_X+1,43,8,8,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_PANEL, RGB(26,26,33)));
    if(ui->mosaic_follow){rect(fb,TS_MOSAIC_FOLLOW_X+3,45,4,4,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DATA2, RGB(129,206,200)));}
    text(fb,TS_MOSAIC_FOLLOW_X+16,44,"FOLLOW",ui->mosaic_follow?ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DATA2, RGB(129,206,200)):ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DIM, RGB(166,155,178)),1);
    mosaic_button(fb,TS_MOSAIC_FIT_X,39,TS_MOSAIC_FIT_W,"FIT ALL",0,1);
    mosaic_button(fb,TS_MOSAIC_ZOOM_OUT_X,39,TS_MOSAIC_ZOOM_W,"-",0,1);
    mosaic_button(fb,TS_MOSAIC_ZOOM_IN_X,39,TS_MOSAIC_ZOOM_W,"+",0,1);
    rect(fb,118,57,8,8,RGB(112,105,122));rect(fb,119,58,6,6,RGB(26,26,33));
    if(m && m->auto_space)rect(fb,120,59,4,4,RGB(129,206,200));
    text(fb,130,58,"SPACE",RGB(166,155,178),1);
    mosaic_button_height(fb,TS_MOSAIC_GRID_X,TS_MOSAIC_GRID_Y,TS_MOSAIC_GRID_W,TS_MOSAIC_GRID_H,
        "GRID",m && m->grid.enabled);
    static TsWaveformCache source_cache[16];
    (void)instrument;
    for(int i=0;i<16;++i) {
        int x=10+(i%2)*49,y=74+(i/2)*34,n=ui->mosaic_source_offset+i;
        if(inputs){
            if(i>=14)break;
            unsigned ch=ui->mosaic_sources[n].input_first,count=ui->mosaic_sources[n].input_channels;
            if(!ch)continue;
            int selected=mosaic_source_selection(ui,n);
            int internal=ch>TS_AUDIO_CHANNEL_CAPACITY;
            int open=internal || (ch+count-1<=ui->mosaic_input_channels &&
                ts_audio_range_contains(ui->config.audio_input_range,ch-1,ui->mosaic_input_channels) &&
                ts_audio_range_contains(ui->config.audio_input_range,ch+count-2,ui->mosaic_input_channels));
            uint32_t ink=open?input_ink:input_dim;
            uint32_t bg=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_PANEL,RGB(40,36,44));
            rect(fb,x,y,44,28,selected?mosaic_selection_color(ui,selected==2):bg);
            if(selected)rect(fb,x+2,y+2,40,24,bg);
            text(fb,x+4,y+4,internal?(ch==TS_MOSAIC_TILES?" LIVE":" FROM"):count==2?"STEREO":"MONO",internal?mosaic_color(1):ink,1);
            if(internal)snprintf(label,sizeof(label),"%s",ch==TS_MOSAIC_TILES?"TILES":"CARD");
            else if(count==2)snprintf(label,sizeof(label),"%u/%u",ch,ch+1);
            else snprintf(label,sizeof(label),"IN %u",ch);
            text(fb,x+(44-(int)strlen(label)*6)/2,y+16,label,ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_TEXT,RGB(224,214,233)),1);
            if(open)rect(fb,x+2,y+26,40,1,input_ink);
            continue;
        }
        const TsSample *sample=n<ui->mosaic_source_count?ui->mosaic_sources[n].sample:NULL;
        int selected=sample?mosaic_source_selection(ui,n):0;
        uint32_t color=sample?mosaic_color(ui->mosaic_sources[n].source?mosaic_source_color(ui->mosaic_sources[n].source):ui->mosaic_sources[n].hash):ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DATA2, RGB(135,171,174));
        rect(fb,x,y,44,28,selected?mosaic_selection_color(ui,selected==2):sample?ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_PANEL, RGB(40,36,44)):ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_PANEL, RGB(23,23,28)));
        if(selected)rect(fb,x+2,y+2,40,24,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_EDGE, RGB(51,47,59)));
        if(n<ui->mosaic_source_count && ui->mosaic_sources[n].bank_page>=0 && ui->mosaic_sources[n].bank_slot>=0)
            snprintf(label,sizeof(label),"%02d",ui->mosaic_sources[n].bank_page*TS_BANK_SLOT_COUNT+ui->mosaic_sources[n].bank_slot+1);
        else if(n<ui->mosaic_source_count)snprintf(label,sizeof(label),"%c%llu",ui->mosaic_source_filter==TS_MOSAIC_BROWSER_LOOPS?'L':'E',(unsigned long long)ui->mosaic_sources[n].event);
        else snprintf(label,sizeof(label),"--");
        if(ui->mosaic_source_filter!=TS_MOSAIC_BROWSER_PATTERNS)text(fb,x+4,y+4,label,sample?color:ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_EDGE, RGB(74,70,82)),1);
        if(sample && ui->mosaic_live_open && ui->mosaic_live_keys && ui->mosaic_live_key_valid &&
           ui->mosaic_live_key.page==ui->mosaic_sources[n].bank_page &&
           ui->mosaic_live_key.slot==ui->mosaic_sources[n].bank_slot &&
           ui->mosaic_live_key.event==ui->mosaic_sources[n].event)
            text(fb,x+34,y+4,"K",RGB(245,184,91),1);
        if(ui->mosaic_sources[n].bank_page==-3){
            text(fb,x+3,y+4,"NEW",PAL_MOUSE,1);text(fb,x+3,y+15,"TRACKER",PAL_TEXT,1);
        }
        if(sample) {
            const char *name=ui->mosaic_sources[n].name;
            char prefix[7];snprintf(prefix,sizeof(prefix),"%.6s",name?name:sample->name);
            text(fb,x+4,y+12,prefix,color,1);
        }
        if(sample && ui->mosaic_sources[n].source && ui->mosaic_sources[n].source->pattern){
            const TsPatternCard *p=ui->mosaic_sources[n].source->pattern;
            if(!ui->mosaic_sources[n].event){snprintf(label,sizeof(label),"P%03u",p->id);text(fb,x+3,y+4,label,color,1);}
            if(mosaic_pattern_changed(ui,p))text(fb,x+1,y+20,"CHANGED",color,1);
            else for(int row=0;row<p->score.patterns[0]->rows;++row)for(int l=0;l<p->score.channel_count;++l){int note=p->cells[row][l][0];if(note>0 && note<=96)rect(fb,x+3+(note-1)*36/96,y+21+row*5/p->score.patterns[0]->rows,3,1,color);}
        } else if(sample && sample->data) {
            TsWaveformRequest request={.sample=sample,.first=0,.last=sample->frames,.width=35,.revision=(m?m->epoch:0)^ui->mosaic_sources[n].hash};
            ts_waveform_cache_prepare(&source_cache[i],&request);
            for(int px=0;px<35;++px) {
                const TsWaveformColumn *column=&source_cache[i].columns[px];
                int a=(int)(fminf(1,fabsf(column->minimum))*3),b=(int)(fminf(1,fabsf(column->maximum))*3);
                rect(fb,x+4+px,y+23-b,1,1+a+b,color);
            }
        }
    }
    if(inputs){
        mosaic_button(fb,10,311,93,"EDIT XFADE",1,1);
        text(fb,11,331,"F9 TO PATCH",input_ink,1);
    }
    int pages=ui->mosaic_source_pages;if(pages<1)pages=1;
    mosaic_button(fb,10,TS_MOSAIC_SOURCE_PAGE_Y,22,"<",0,1);mosaic_button(fb,86,TS_MOSAIC_SOURCE_PAGE_Y,22,">",0,1);
    snprintf(label,sizeof(label),"%02d/%02d",ui->mosaic_source_page+1,pages);text(fb,40,TS_MOSAIC_SOURCE_PAGE_Y+5,label,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DIM, RGB(150,142,160)),1);
    uint32_t keys_ink=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_DATA2,RGB(129,206,200));
    rect(fb,TS_MOSAIC_SOURCE_KEYS_X,TS_MOSAIC_SOURCE_KEYS_Y+2,8,8,keys_ink);
    rect(fb,TS_MOSAIC_SOURCE_KEYS_X+1,TS_MOSAIC_SOURCE_KEYS_Y+3,6,6,ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_PANEL,RGB(31,28,38)));
    if(ui->mosaic_source_keys)rect(fb,TS_MOSAIC_SOURCE_KEYS_X+2,TS_MOSAIC_SOURCE_KEYS_Y+4,4,4,keys_ink);
    text(fb,TS_MOSAIC_SOURCE_KEYS_X+14,TS_MOSAIC_SOURCE_KEYS_Y+4,"KEYS",keys_ink,1);
    rect(fb,113,66,518,TS_MOSAIC_CANVAS_HEIGHT,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_BACKGROUND, RGB(11,13,16)));
    char length[24];
    if(ui->config.mosaic_record_seconds)snprintf(length,sizeof(length),"%02d:%02d",ui->config.mosaic_record_seconds/60,ui->config.mosaic_record_seconds%60);
    else snprintf(length,sizeof(length),"INF");
    if(ui->mosaic_recording) {
        size_t seconds=ui->input_sample_rate?ui->capture_recorded_frames/ui->input_sample_rate:0;
        snprintf(label,sizeof(label),"%02zu:%02zu / %s",seconds/60,seconds%60,length);
    } else snprintf(label,sizeof(label),"LENGTH %s",length);
    text(fb,TS_MOSAIC_LENGTH_LABEL_X,58,label,ui->mosaic_recording?ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_RECORD, RGB(230,138,100)):ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DIM, RGB(167,154,179)),1);
    mosaic_slider(fb,TS_MOSAIC_LENGTH_X,58,TS_MOSAIC_LENGTH_W,
        ts_mosaic_record_length_normalized(ui->config.mosaic_record_seconds),0,!ui->mosaic_recording);
    snprintf(label,sizeof(label),"%.54s",(ui->mosaic_grab || ui->mosaic_resize_event)?ui->status:
        ui->mosaic_live_open && ui->mosaic_live_status[0]?ui->mosaic_live_status:
        ui->status[0]?ui->status:"LENGTH: 10S-60MIN / INF; WHEEL: 10S; SHIFT: 1S");
    if(ui->mosaic_gallery_count>0 && !ui->mosaic_grab && !ui->mosaic_resize_event) {
        char status[100];snprintf(status,sizeof(status),"%s",label);
        if(ui->mosaic_gallery_fading)snprintf(label,sizeof(label),"C%02d/%02d %.18s / CROSSFADE %.0f%%",ui->mosaic_gallery_active+1,ui->mosaic_gallery_count,ui->mosaic_gallery_names[ui->mosaic_gallery_active],ui->mosaic_gallery_progress*100);
        else snprintf(label,sizeof(label),"C%02d/%02d %.18s / %.25s",ui->mosaic_gallery_active+1,ui->mosaic_gallery_count,ui->mosaic_gallery_names[ui->mosaic_gallery_active],status);
    }
    if(ui->mosaic_source_hover[0]) {
        snprintf(label,sizeof(label),"%.45s",ui->mosaic_source_hover);
        text(fb,164,24,label,ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_TEXT,RGB(224,214,233)),1);
        if(strlen(ui->mosaic_source_hover)>45) {
            snprintf(label,sizeof(label),"%.45s",ui->mosaic_source_hover+45);
            text(fb,164,32,label,ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_TEXT,RGB(224,214,233)),1);
        }
    } else {
    label[45]=0;
    text(fb,164,24,label,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DIM, RGB(160,149,172)),1);
    }
    mosaic_card_info(fb,ui);
    mosaic_button_height(fb,TS_MOSAIC_FX_X,TS_MOSAIC_FX_Y,TS_MOSAIC_FX_W,TS_MOSAIC_FX_H,"FX CANVAS",0);
    mosaic_button_height(fb,TS_MOSAIC_TIME_X,TS_MOSAIC_TIME_Y,TS_MOSAIC_TIME_W,TS_MOSAIC_TIME_H,ui->mosaic_seconds_only?"TIME SEC":"TIME M:SS",0);
    snprintf(label,sizeof(label),"SPEED %.2fX",m?m->speed:1);text(fb,416,58,label,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DATA2, RGB(129,206,200)),1);
    mosaic_slider(fb,TS_MOSAIC_SPEED_X,58,TS_MOSAIC_SPEED_W,(log2(m?m->speed:1)+1)*.5,1,1);
    double scale=ui->mosaic_scale>0?ui->mosaic_scale:24;
    TsMosaicRange range=ui->mosaic_loop_drag?ui->mosaic_loop_preview:m?(m->marker_loop?ts_mosaic_marker_range(m,m->marker_active-1):m->loop_range):(TsMosaicRange){0,0};
    double range_a=66+(range.start-ui->mosaic_scroll)*scale,range_b=66+(range.end-ui->mosaic_scroll)*scale;
    uint32_t range_ink=ts_theme_color(active_palette(),TS_THEME_MOSAIC,m && (m->repeat || m->marker_loop)?TS_COLOR_DATA2:TS_COLOR_DIM,RGB(129,206,200));
    if(range.end>range.start) {
        int a=(int)fmax(66,fmin(TS_MOSAIC_CANVAS_BOTTOM,range_a)),b=(int)fmax(66,fmin(TS_MOSAIC_CANVAS_BOTTOM,range_b));
        rect(fb,113,a,38,b-a,ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_EDGE,RGB(45,65,66)));
    }
    double decade=pow(10,floor(log10(40/scale))),step=40/scale/decade;
    double interval=(step<=1?1:step<=2?2:step<=5?5:10)*decade;
    for(double t=ceil(ui->mosaic_scroll/interval)*interval;t<ui->mosaic_scroll+TS_MOSAIC_CANVAS_HEIGHT/scale;t+=interval) {
        int y=66+(int)((t-ui->mosaic_scroll)*scale);
        mosaic_time_label(label,sizeof(label),t,ui->mosaic_seconds_only);
        if(mosaic_ruler_label_visible(ui,t))mosaic_ruler_label(fb,y+2,label);
        rect(fb,151,y,480,1,ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_PANEL,RGB(28,30,35)));
        rect(fb,145,y,6,1,ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_EDGE,RGB(72,65,77)));
    }
    mosaic_grid_lines(fb,ui,scale);
    if(range.end>range.start)for(int edge=0;edge<2;++edge) {
        double y=edge?range_b:range_a;
        if(y>=66 && y<TS_MOSAIC_CANVAS_BOTTOM) {
            int top=(int)fmax(66,y-1),bottom=(int)fmin(TS_MOSAIC_CANVAS_BOTTOM,y+2);
            rect(fb,113,top,38,bottom-top,range_ink);
        }
    }
    int any_solo=0;
    if(m)for(int i=0;i<TS_MOSAIC_EVENTS;++i)if(m->events[i].id && !m->events[i].source->video_path[0])any_solo|=m->events[i].solo;
    if(!mosaic_detail_cards(fb,ui,any_solo,interval)) {
        /* Keep the logical renderer for disabled/unavailable native surfaces. */
        if(m)ts_mosaic_input_plot(m,any_solo,ui->mosaic_scroll,1/scale,TS_MOSAIC_CANVAS_HEIGHT,mosaic_input_plot);
        for(int i=0;i<ui->mosaic_ghost_count;++i)mosaic_card(fb,ui,&ui->mosaic_ghosts[i],0,0,1);
        if(m)for(int i=0;i<TS_MOSAIC_EVENTS;++i) {
            const TsMosaicEvent *e=&m->events[i];if(!e->id || e->id==ui->mosaic_selected)continue;
            mosaic_card(fb,ui,e,e->id==ui->mosaic_selected || e->id==ui->mosaic_selection[i],e->muted || (any_solo && !e->solo),0);
        }
        const TsMosaicEvent *primary=m?ts_mosaic_find(ui->mosaic,ui->mosaic_selected):NULL;
        if(primary)mosaic_card(fb,ui,primary,1,primary->muted || (any_solo && !primary->solo),0);
        mosaic_recording_card(fb,NULL,ui);
    }
    mosaic_detail_sources(fb,ui,interval);
    if(ui->mosaic_box) {
        int x=ui->mosaic_box_x<ui->mosaic_box_end_x?ui->mosaic_box_x:ui->mosaic_box_end_x;
        int y=ui->mosaic_box_y<ui->mosaic_box_end_y?ui->mosaic_box_y:ui->mosaic_box_end_y;
        int w=abs(ui->mosaic_box_x-ui->mosaic_box_end_x),h=abs(ui->mosaic_box_y-ui->mosaic_box_end_y);
        mosaic_canvas_rect(fb,ui,x,y,w,1,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DATA2, RGB(129,206,200)));mosaic_canvas_rect(fb,ui,x,y+h,w,1,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DATA2, RGB(129,206,200)));
        mosaic_canvas_rect(fb,ui,x,y,1,h,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DATA2, RGB(129,206,200)));mosaic_canvas_rect(fb,ui,x+w,y,1,h,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DATA2, RGB(129,206,200)));
    }
    if(!ui->config.mosaic_volume_hidden)mosaic_volume_lane(fb,ui,interval);
    mosaic_button(fb,TS_MOSAIC_ENV_TOGGLE_X,TS_MOSAIC_ENV_TOGGLE_Y,TS_MOSAIC_ENV_TOGGLE_W,
        ui->config.mosaic_volume_hidden?"+":"-",!ui->config.mosaic_volume_hidden,1);
    mosaic_markers_render(fb,ui);
    int py=66+(int)((ui->mosaic_time-ui->mosaic_scroll)*scale);
    if(py>=66 && py<TS_MOSAIC_CANVAS_BOTTOM){rect(fb,147,py,ts_ui_mosaic_canvas_right(ui)-147,1,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_PLAYHEAD, RGB(129,206,200)));rect(fb,143,py-2,4,5,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_PLAYHEAD, RGB(129,206,200)));}
    rect(fb,0,380,640,20,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_PANEL, RGB(20,19,25)));
    mosaic_mix_controls(fb,ui,any_solo);
    if(rec) {
        double seconds=ui->file_record_rate?(double)ui->file_record_frames/ui->file_record_rate:0;
        snprintf(label,sizeof(label),"REC %05.1fs",seconds);text(fb,552,386,label,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_RECORD, RGB(231,122,130)),1);
    }
    cpu_readout_render(fb,ui,386);
    mosaic_arrange_overlay(fb,ui);
    mosaic_marker_overlay(fb,ui);
    mosaic_live_overlay(fb,ui,instrument);
    if(!ui->mosaic_gallery_detached)mosaic_gallery_overlay(fb,ui);
    mosaic_video_overlay(fb,ui);
    if(ui->dj_open && !ui->mosaic_live_open && (!ui->mosaic_gallery_open || ui->mosaic_gallery_detached))dj_render(fb,ui);
    mosaic_grid_overlay(fb,ui);
    mosaic_array_overlay(fb,ui);
}

void ts_ui_render_mosaic_choice(TsFramebuffer *fb,const TsUiState *ui)
{
    if(!fb || !ui || (!ui->mosaic_edit_choice && !ui->mosaic_pattern_choice))return;
    for(int i=0;i<TS_UI_WIDTH*TS_UI_HEIGHT;++i)fb->pixels[i]=mosaic_mix_color(fb->pixels[i],ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_BACKGROUND, RGB(9,10,14)),.66f);
    rect(fb,114,117,386,174,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DIM, RGB(111,95,122)));rect(fb,116,119,382,170,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_PANEL, RGB(31,28,38)));
    if(ui->mosaic_pattern_choice){
        uint32_t ink=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_TEXT,RGB(224,214,233));
        uint32_t dim=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_DIM,RGB(178,163,189));
        char label[80];snprintf(label,sizeof(label),"PATTERN %03u CHANGED / SOURCE V%u",ui->mosaic_pattern_number,ui->mosaic_pattern_version);
        text(fb,128,132,label,ink,1);
        snprintf(label,sizeof(label),"%d CARD(S) USE AN OLDER VERSION",ui->mosaic_pattern_all);text(fb,128,153,label,ink,1);
        text(fb,128,177,"KEEP CARD LENGTH, POSITION, FADES AND MIX.",dim,1);
        text(fb,128,191,"PLAYING LOOPS SWITCH AT THEIR NEXT REPEAT.",dim,1);
        text(fb,128,205,"ONE-SHOTS SWITCH ON THEIR NEXT TRIGGER.",dim,1);
        snprintf(label,sizeof(label),ui->mosaic_pattern_owner?"UPDATE THIS":"SELECTED (%d)",ui->mosaic_pattern_selected);
        mosaic_button(fb,128,232,114,label,ui->mosaic_pattern_selected>0,0);
        mosaic_button(fb,250,232,114,"UPDATE ALL",0,0);
        mosaic_button(fb,372,232,114,"KEEP EXISTING",0,0);
        text(fb,128,270,"U: THIS/SELECTED   A: ALL   ESC: KEEP",dim,1);
        return;
    }
    text(fb,128,132,"RETURN TO MOSAIC",ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_TEXT, RGB(224,214,233)),1);
    const TsMosaicEvent *owner=ts_mosaic_find(ui->mosaic,ui->mosaic_editing);int count=0;
    if(owner)for(int i=0;i<TS_MOSAIC_EVENTS;++i)count+=ui->mosaic->events[i].id && ui->mosaic->events[i].source==owner->source;
    char label[64];snprintf(label,sizeof(label),"UPDATE ALL: %d SHARED INSTANCE%s",count,count==1?"":"S");
    text(fb,128,148,label,ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DATA2, RGB(129,174,177)),1);
    text(fb,128,168,"INSTANCE: REPLACE THIS CARD; ADD A NEW SOURCE.",ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DIM, RGB(178,163,189)),1);
    text(fb,128,181,"ALL: REPLACE SHARED AUDIO AND ITS SOURCE TILE.",ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DIM, RGB(178,163,189)),1);
    text(fb,128,194,"CREATE: KEEP ORIGINAL; ADD A CARD AND SOURCE.",ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DIM, RGB(178,163,189)),1);
    mosaic_button(fb,128,220,114,"UPDATE INSTANCE",0,0);
    mosaic_button(fb,250,220,114,"UPDATE ALL",0,0);
    mosaic_button(fb,372,220,114,"CREATE TILE",1,0);
    mosaic_button(fb,154,254,144,"CANCEL EDIT",0,0);
    mosaic_button(fb,316,254,144,"KEEP EDITING",0,0);
    text(fb,154,282,"C: DISCARD RESULT   ESC: KEEP EDITING",ts_theme_color(active_palette(), TS_THEME_MOSAIC, TS_COLOR_DIM, RGB(178,163,189)),1);
}
