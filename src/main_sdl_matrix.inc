/* FX Canvas window and shared routing transactions. */
#include "tapesister/matrix_modulation.h"
enum { MATRIX_BASE_W=1280,MATRIX_BASE_H=840,MATRIX_X=264,MATRIX_Y=176,
       MATRIX_CW=98,MATRIX_RH=28,MATRIX_VISIBLE=17,MATRIX_COLS=10,
       MATRIX_CAPACITY=TS_TRACKER_LANES+TS_SISTER_RUNTIME_PAGE_LIMIT*TS_BANK_SLOT_COUNT+TS_MATRIX_ROWS+TS_GALLERY_LIMIT*TS_MOSAIC_EVENTS };
typedef struct {int kind,index,order;TsTileId tile;char name[48];uint64_t canvas;} MatrixRow;
typedef struct MatrixSnapshot MatrixSnapshot;
typedef struct {
    SDL_Window *window;SDL_Renderer *renderer;SDL_Texture *texture;uint32_t *pixels;
    int pixel_w,pixel_h;
    Uint32 id,presented,polled;int visible,dirty,scroll,column,filter,selected,destination,drag,canvas;
    const TsMatrixEffects *meters;
    MatrixRow rows[MATRIX_CAPACITY],selection[MATRIX_CAPACITY+TS_MATRIX_DESTINATIONS];int count,selection_count,anchor;
    int routing_panel,show_sources;
    TsMatrixLayout *layout,full_layout;int columns[TS_MATRIX_DESTINATIONS],column_count;unsigned char assigned[TS_MATRIX_DESTINATIONS];int layout_focus; /* 1=row label, 2=column header. */
    TsMosaic *mosaic;uint64_t epoch;TsMosaicGallery *gallery;uint64_t root_epoch;
    MatrixSnapshot *history[32],*pending,*original,*edited;int history_count,history_cursor,original_active,history_skip;
    TsPalette palette;
    TsMatrixControls controls;TsSourceRoute route;FxProcessorState fixed;unsigned sample_rate;
    TsMasterEqControls live_eq;int eq_morph_owned;
    uint32_t effect_open;int effect_menu;float effect_gr,effect_progress;
    TsCompressorControls compressor;int compressor_open;float compressor_gr,compressor_key;
    TsRouterControls legacy;TsSpatialControls array;TsSpeakerSetup speakers;
    int rename;Uint32 rename_blink_started;char name[TS_MATRIX_NAME],status[150];
    float peaks[TS_MATRIX_ROWS];unsigned inputs,outputs,input_ports,io_generation;const TsConfig *io_config;
    TsAudioChannelRange input_range,output_range;
    float sends[TS_MATRIX_ROWS],receiving[TS_MATRIX_DESTINATIONS];
    float card_source[TS_MOSAIC_EVENTS],card_send[TS_MOSAIC_EVENTS];
    MatrixPlayingCards playing[2];
    float row_source[MATRIX_VISIBLE],row_send[MATRIX_VISIBLE];
    MatrixRow activity_rows[MATRIX_VISIBLE];
    TsRouteActivity activity[MATRIX_ACTIVITY_VOICES],tracks[TS_TRACKER_LANES],tiles[TS_TAPEHEAD_ROUTE_ACTIVITY_COUNT];
    int activity_count,activity_ready;unsigned processors;
    uint64_t activity_frame;
    float activity_program,activity_tracker_gain;
} MatrixWindow;
static MatrixWindow matrix_window={.selected=-1,.rename=-1};
/* Keep the familiar window-scaled interface. Compact chrome saves graph space
   without imposing a fixed physical size on text and mouse targets. */
#define MATRIX_W MATRIX_BASE_W
#define MATRIX_H MATRIX_BASE_H
#include "main_sdl_fx_processors.inc"
static int mx_destination_available(int d);
static void matrix_history_clear(void);
static void fx_context_reset(void);
static void mosaic_select_only(TsUiState *,uint64_t);
static void mosaic_select_add(TsUiState *,uint64_t);
static void fx_properties_close(void);
static void fx_properties_destroy(void);
static void fx_label_cancel(void);
static void fx_popup_open(int x,int y);
static void fx_delete_request(int slot);
static void fx_replace_request(uint32_t id);
static void fx_stroke_free(void);
static void fx_cables_free(void);
static void fx_cancel_gesture(void);
static struct { uint32_t node,child; SisterWindow *sister; int scroll,category,page,focus; char filter[96],path[1024],status[192]; } sunvox_editor;
static TsBrowser sunvox_files;
static void svfx_open(uint32_t id);
static void svfx_close(void);
static TsFxCanvasPosition *fx_position(MatrixRow row,int create);
static int mx_same(MatrixRow a,MatrixRow b)
{return a.kind==b.kind && (a.kind!=3 || a.canvas==b.canvas) && (a.kind==1 || a.kind==3 || a.kind==4?a.tile==b.tile:a.index==b.index);}
static int mx_chosen(int at)
{
    MatrixWindow *w=&matrix_window;
    for(int i=0;i<w->selection_count;++i)if(mx_same(w->rows[at],w->selection[i]))return 1;
    return !w->selection_count && at==w->selected;
}
static void mx_select(int at,int modifiers)
{
    MatrixWindow *w=&matrix_window;if(at<0 || at>=w->count)return;
    if(modifiers&KMOD_SHIFT) {
        if(!(modifiers&KMOD_CTRL))w->selection_count=0;
        int start=SDL_clamp(w->anchor,0,w->count-1);
        for(int i=SDL_min(start,at);i<=SDL_max(start,at);++i) {
            int found=0;for(int j=0;j<w->selection_count;++j)found|=mx_same(w->rows[i],w->selection[j]);
            if(!found)w->selection[w->selection_count++]=w->rows[i];
        }
    } else if(modifiers&KMOD_CTRL) {
        int i=0;for(;i<w->selection_count && !mx_same(w->rows[at],w->selection[i]);++i);
        if(i<w->selection_count)w->selection[i]=w->selection[--w->selection_count];
        else w->selection[w->selection_count++]=w->rows[at];
        w->anchor=at;
    } else {w->selection[0]=w->rows[at];w->selection_count=1;w->anchor=at;}
    w->selected=at;
}
#define MX_BG (ts_theme_color(&matrix_window.palette, matrix_window.canvas?TS_THEME_MOSAIC:TS_THEME_ROUTER, TS_COLOR_BACKGROUND, 0xff151c20u))
#define MX_PANEL (ts_theme_color(&matrix_window.palette, matrix_window.canvas?TS_THEME_MOSAIC:TS_THEME_ROUTER, TS_COLOR_PANEL, 0xff202b30u))
#define MX_TEXT (ts_theme_color(&matrix_window.palette, matrix_window.canvas?TS_THEME_MOSAIC:TS_THEME_ROUTER, TS_COLOR_TEXT, 0xffdbe8e3u))
#define MX_DIM (ts_theme_color(&matrix_window.palette, matrix_window.canvas?TS_THEME_MOSAIC:TS_THEME_ROUTER, TS_COLOR_DIM, 0xff94aaa7u))
#define MX_AMBER (ts_theme_color(&matrix_window.palette, matrix_window.canvas?TS_THEME_MOSAIC:TS_THEME_ROUTER, TS_COLOR_ACTIVITY, 0xffffb43bu))
#define MX_GREEN (ts_theme_color(&matrix_window.palette, matrix_window.canvas?TS_THEME_MOSAIC:TS_THEME_ROUTER, TS_COLOR_DATA2, 0xff8addb4u))
#define MX_YELLOW (ts_theme_color(&matrix_window.palette, matrix_window.canvas?TS_THEME_MOSAIC:TS_THEME_ROUTER, TS_COLOR_FOCUS, 0xffffce69u))
#define MX_FEEDBACK (ts_theme_color(&matrix_window.palette, matrix_window.canvas?TS_THEME_MOSAIC:TS_THEME_ROUTER, TS_COLOR_WARNING, 0xffffce69u))
/* The matrix uses its original logical surface. FX uses a drawable-sized
   surface while retaining the same logical controls and mouse coordinates. */
static int mx_pixel_w(void){return matrix_window.pixel_w?matrix_window.pixel_w:MATRIX_W;}
static int mx_pixel_h(void){return matrix_window.pixel_h?matrix_window.pixel_h:MATRIX_H;}
static int mx_px(int x){int width=mx_pixel_w();return width==MATRIX_W?x:(int)((int64_t)x*width/MATRIX_W);}
static int mx_py(int y){int height=mx_pixel_h();return height==MATRIX_H?y:(int)((int64_t)y*height/MATRIX_H);}
static void mx_fill_pixels(int left,int top,int right,int bottom,uint32_t color)
{
    int stride=mx_pixel_w();
    left=SDL_max(0,left);right=SDL_min(stride,right);
    top=SDL_max(0,top);bottom=SDL_min(mx_pixel_h(),bottom);
    if(right<=left)return;
    for(int y=top;y<bottom;++y) {
        uint32_t *line=matrix_window.pixels+(size_t)y*stride;
        for(int x=left;x<right;++x)line[x]=color;
    }
}
static void mx_rect(int x,int y,int width,int height,uint32_t color)
{
    mx_fill_pixels(mx_px(x),mx_py(y),mx_px(x+width),mx_py(y+height),color);
}
typedef struct {int columns[6],rows[8],advance;} FxFontMetrics;
static FxFontMetrics fx_font_scaled(int scale,float factor)
{
    double fit=fmin(mx_pixel_w()/(double)MATRIX_W,1.25*mx_pixel_h()/MATRIX_H);
    double unit=fmax(1.0,fit*(scale==1?1.5:scale)*factor);
    FxFontMetrics f;
    for(int i=0;i<=5;++i)f.columns[i]=(int)lround(i*unit);
    for(int i=0;i<=7;++i)f.rows[i]=(int)lround(i*unit);
    f.advance=(int)lround(6*unit);
    return f;
}
static FxFontMetrics fx_font(int scale){return fx_font_scaled(scale,1);}
static void fx_text_clipped(int x,int y,const char *text,uint32_t color,FxFontMetrics f,SDL_Rect clip)
{
    int left=mx_px(clip.x),right=mx_px(clip.x+clip.w);
    int top=mx_py(clip.y),bottom=mx_py(clip.y+clip.h);
    int px=mx_px(x),py=mx_py(y);
    if(py>=bottom || py+f.rows[7]<=top)return;
    for(;*text && px<right;++text,px+=f.advance) {
        if(px+f.columns[5]<=left)continue;
        const char *glyph=ts_ui_glyph(*text);
        for(int row=0;row<7;++row)for(int col=0;col<5;++col)if(glyph[row*5+col]=='1') {
            mx_fill_pixels(SDL_max(left,px+f.columns[col]),SDL_max(top,py+f.rows[row]),
                SDL_min(right,px+f.columns[col+1]),SDL_min(bottom,py+f.rows[row+1]),color);
        }
    }
}
static void mx_text(int x,int y,const char *text,uint32_t color,int scale)
{
    if(matrix_window.canvas) {
        fx_text_clipped(x,y,text,color,fx_font(scale),(SDL_Rect){0,0,MATRIX_W,MATRIX_H});
        return;
    }
    for(;*text;++text,x+=6*scale) {
        const char *glyph=ts_ui_glyph(*text);
        for(int r=0;r<7;++r)for(int c=0;c<5;++c)if(glyph[r*5+c]=='1')mx_rect(x+c*scale,y+r*scale,scale,scale,color);
    }
}
static void mx_button(int x,int y,int width,const char *label,int selected)
{
    mx_rect(x,y,width,28,selected?ts_theme_color(&matrix_window.palette,matrix_window.canvas?TS_THEME_MOSAIC:TS_THEME_ROUTER,TS_COLOR_SELECTION,0xff365746u):MX_PANEL);
    mx_text(x+10,y+7,label,selected?MX_GREEN:MX_TEXT,2);
}
/* Small, quiet meters: rapid attack with a 150 ms release. No timed blinking. */
static void mx_signal(int x,int y,int width,int height,float peak,uint32_t color)
{
    if(!isfinite(peak) || peak<=.0001f)return;
    float light=SDL_min(1.f,(20*log10f(peak)+80)/80);
    uint32_t ink=0xff000000u;
    for(int shift=0;shift<=16;shift+=8) {
        int from=(MX_PANEL>>shift)&255,to=(color>>shift)&255;
        ink|=(uint32_t)(from+(to-from)*light*.85f)<<shift;
    }
    mx_rect(x,y,width,height,ink);
}
static TsBankSlot *mx_tile(TsSamplePages *pages,TsInstrument *bank,TsTileId id)
{ return (TsBankSlot *)ts_sample_pages_find_tile(pages,bank,id,NULL); }
/* Card identities are local to a canvas; never resolve a parked card through
   the currently playing page. The canvas pointer is not a persisted identity. */
static int mx_scene_count(void){return matrix_window.gallery?matrix_window.gallery->count:1;}
static TsMosaic *mx_scene_at(int c){return matrix_window.gallery?matrix_window.gallery->canvas[c].scene:matrix_window.mosaic;}
static uint64_t mx_scene_id(int c){return matrix_window.gallery?matrix_window.gallery->canvas[c].id:0;}
static TsMosaic *mx_card_scene(MatrixRow row)
{
    if(row.canvas) {
        TsMosaicGallery *g=matrix_window.gallery;
        if(g)for(int c=0;c<g->count;++c)if(g->canvas[c].id==row.canvas)return g->canvas[c].scene;
        return NULL;
    }
    return matrix_window.mosaic;
}
static TsMosaicEvent *mx_card(MatrixRow row)
{
    TsMosaic *m=mx_card_scene(row);if(!m)return NULL;
    if(row.index>=0 && row.index<TS_MOSAIC_EVENTS && m->events[row.index].id==row.tile)return &m->events[row.index];
    return ts_mosaic_find(m,row.tile);
}
static void mx_bind_mosaic(TsUiState *ui,TsSamplePages *pages)
{
    MatrixWindow *w=&matrix_window;TsMosaicGallery *g=pages->gallery;
    uint64_t epoch=g && g->root?g->root->epoch:ui->mosaic?ui->mosaic->epoch:0;
    if(w->gallery!=g || w->root_epoch!=epoch || (!g && w->mosaic!=ui->mosaic))matrix_history_clear();
    w->gallery=g;w->root_epoch=epoch;w->mosaic=ui->mosaic;w->epoch=ui->mosaic?ui->mosaic->epoch:0;
}
static void mx_rows(TsSamplePages *pages,TsInstrument *bank);
static int mx_editable(void);
#include "main_sdl_matrix_layout.inc"
static void mx_rows(TsSamplePages *pages,TsInstrument *bank)
{
    MatrixWindow *w=&matrix_window;MatrixRow old={.kind=-1},anchor={.kind=-1};
    if(w->selected>=0 && w->selected<w->count)old=w->rows[w->selected];
    if(w->anchor>=0 && w->anchor<w->count)anchor=w->rows[w->anchor];
    w->count=0;int f=0; /* Build a complete order before applying the view filter. */
    if(!f || f==1)for(int i=0;i<pages->tracker.channel_count;++i) {
        MatrixRow *r=&w->rows[w->count++];*r=(MatrixRow){.kind=0,.index=i};
        snprintf(r->name,sizeof(r->name),"TRK %02d %.12s",i+1,pages->tracker.lanes[i].name);
    }
    if(!f || f==1) {
        MatrixRow *r=&w->rows[w->count++];*r=(MatrixRow){.kind=2,.index=TS_MATRIX_TRACKER};
        snprintf(r->name,sizeof(r->name),"TRACKSISTER BUS");
    }
    if(!f || f==2)for(size_t page=0;page<ts_sample_pages_count(pages) && page<TS_SISTER_RUNTIME_PAGE_LIMIT;++page) {
        const TsInstrument *source=ts_sample_pages_page(pages,bank,page);if(!source)continue;
        for(int i=0;i<TS_BANK_SLOT_COUNT;++i)if(source->bank[i].occupied) {
            MatrixRow *r=&w->rows[w->count++];*r=(MatrixRow){.kind=1,.index=(int)page*TS_BANK_SLOT_COUNT+i,.tile=source->bank[i].tile_id};
            snprintf(r->name,sizeof(r->name),"P%02zu:%02d %.12s",page+1,i+1,source->bank[i].sample.name);
        }
    }
    for(int i=TS_MATRIX_NODES;i<TS_MATRIX_COMPRESSOR;++i) {
        if(f && !(f==3 && i<TS_MATRIX_MOSAIC) && !(f==5 && i==TS_MATRIX_MOSAIC) && !(f==2 && i==TS_MATRIX_TILES))continue;
        if(i<TS_MATRIX_FM && (unsigned)(i-TS_MATRIX_NODES)*2>=w->input_ports) {
            int used=w->controls.input_name[i-TS_MATRIX_NODES][0]!=0 || ts_rack_uses(&w->controls,i);
            for(int d=0;d<TS_MATRIX_DESTINATIONS && !used;++d)used=w->controls.row[i].matrix_gain[d]!=0;
            if(!used && !(w->canvas && w->layout && fx_position((MatrixRow){.kind=2,.index=i},0)))continue;
        }
        MatrixRow *r=&w->rows[w->count++];*r=(MatrixRow){.kind=2,.index=i};
        if(i<TS_MATRIX_FM)snprintf(r->name,sizeof(r->name),"IN %d/%d %.12s",(i-TS_MATRIX_NODES)*2+1,(i-TS_MATRIX_NODES)*2+2,w->controls.input_name[i-TS_MATRIX_NODES]);
        else snprintf(r->name,sizeof(r->name),"%s",i==TS_MATRIX_FM?"FM SYNTH":i==TS_MATRIX_MOSAIC?"MOSAIC BUS":i==TS_MATRIX_TILES?"LIVE TILE BUS":"TAPEHEAD LIVE LINK");
    }
    for(int p=4;p<TS_MATRIX_INPUTS;++p) {
        int index=ts_matrix_input_row(p),used=w->controls.input_name[p][0]!=0 || ts_rack_uses(&w->controls,index);
        for(int d=0;d<TS_MATRIX_DESTINATIONS && !used;++d)used=w->controls.row[index].matrix_gain[d]!=0;
        if((unsigned)p*2>=w->input_ports && !used && !(w->canvas && w->layout && fx_position((MatrixRow){.kind=2,.index=index},0)))continue;
        MatrixRow *r=&w->rows[w->count++];*r=(MatrixRow){.kind=2,.index=index};
        snprintf(r->name,sizeof(r->name),"IN %d/%d %.23s",p*2+1,p*2+2,w->controls.input_name[p]);
    }
    if(w->canvas)for(int j=0;j<TS_TESSA_OUTPUTS && w->count<MATRIX_CAPACITY;++j){
        static const char *names[]={"PERCUSSION","BASS","MELODIC"};
        MatrixRow *r=&w->rows[w->count++];
        *r=(MatrixRow){.kind=2,.index=TS_MATRIX_TESSA+j};
        snprintf(r->name,sizeof r->name,"TESSA / %s",names[j]);
    }
    int extra=w->canvas?ts_rack_count(&w->controls):0;
    if(!f || f==4)for(int k=0;k<TS_MATRIX_PROCESSORS+extra;++k) {
        int i=k<TS_MATRIX_PROCESSORS?ts_matrix_processor(k):ts_fx_port(k-8),slot=ts_fx_slot(i);
        if(w->count>=MATRIX_CAPACITY)break;
        if(slot>=0) {
            const TsMatrixEffectControls *e=ts_matrix_effect_at(&w->controls,slot);if(!e || !e->id)continue;
            MatrixRow *r=&w->rows[w->count++];*r=(MatrixRow){.kind=4,.index=i,.tile=e->id};
            snprintf(r->name,sizeof(r->name),"%s #%u",e->type==TS_MATRIX_FX_SUNVOX?ts_sunvox_name(&e->sunvox):ts_matrix_effect_title(e),(unsigned)e->id);continue;
        }
        MatrixRow *r=&w->rows[w->count++];*r=(MatrixRow){.kind=2,.index=i};
        snprintf(r->name,sizeof(r->name),"%s%s",ts_matrix_node_name(i),i==TS_MATRIX_BOARD?((w->controls.serial_mask&(1u<<i)) || w->controls.board_insert?" INSERT":" SEND"):i>=1 && i<=4?(w->controls.serial_mask&(1u<<i)?" MIX":" WET"):"");
    }
    for(int c=0;c<mx_scene_count();++c) {
        TsMosaic *m=mx_scene_at(c);if(!m || (!w->canvas && m!=w->mosaic))continue;
        for(int i=0;i<TS_MOSAIC_EVENTS && w->count<MATRIX_CAPACITY;++i)if(m->events[i].id) {
            MatrixRow *r=&w->rows[w->count++];*r=(MatrixRow){.kind=3,.index=i,.tile=m->events[i].id,.canvas=mx_scene_id(c)};
            if(w->gallery)snprintf(r->name,sizeof(r->name),"C%02d %.40s",c+1,m->events[i].name);
            else snprintf(r->name,sizeof(r->name),"CARD %03d %.12s",i+1,m->events[i].name);
        }
    }
    memset(w->assigned,0,sizeof(w->assigned));
    for(int s=0;s<w->count;++s) {
        MatrixRow row=w->rows[s];const TsSourceRoute *route=NULL;
        if(row.kind==0)route=&pages->tracker.lanes[row.index].output_route;
        else if(row.kind==1){TsBankSlot *slot=mx_tile(pages,bank,row.tile);if(slot)route=&slot->output_route;}
        else if(row.kind==3){TsMosaicEvent *e=mx_card(row);if(e)route=&e->output_route;}
        if(route)for(int d=0;d<TS_MATRIX_DESTINATIONS;++d)w->assigned[d]|=route->matrix_gain[d]!=0;
    }
    mx_columns();mx_layout_rows();
    w->selected=-1;w->anchor=0;
    for(int i=0;i<w->count;++i) {
        if(mx_same(w->rows[i],old))w->selected=i;
        if(mx_same(w->rows[i],anchor))w->anchor=i;
    }
    if(w->selected<0 && w->count)w->selected=0;
    w->scroll=SDL_max(0,SDL_min(w->scroll,w->count-MATRIX_VISIBLE));
}
static TsSourceRoute mx_route(MatrixRow row,TsSamplePages *pages,TsInstrument *bank)
{
    if(row.kind==4 && row.index>=TS_FX_FIRST_PORT) {
        const TsMatrixControls *c=&matrix_window.controls;
        TsSourceRoute r={.matrix_enabled=TS_ROUTE_MATRIX};
        int slot=ts_fx_find(c,(uint32_t)row.tile);
        if(slot<TS_MATRIX_EFFECT_CAPACITY)return r;
        const TsRackCard *card=&c->rack->card[slot-TS_MATRIX_EFFECT_CAPACITY];
        r.pan=card->pan;r.width=card->width;
        int source=TS_MATRIX_ROWS+slot-TS_MATRIX_EFFECT_CAPACITY;
        for(int l=c->rack->heads[source];l;l=c->rack->next[l-1]) {
            TsRackCable e=c->rack->cable[l-1];
            if(e.to<TS_MATRIX_DESTINATIONS)r.matrix_gain[e.to]=e.gain;
        }
        return r;
    }
    if((row.kind==2 || row.kind==4))return matrix_window.controls.row[row.index];
    if(row.kind==3){TsMosaicEvent *e=mx_card(row);return e?e->output_route:(TsSourceRoute){0};}
    TsBankSlot *slot=row.kind==1?mx_tile(pages,bank,row.tile):NULL;
    return row.kind==0?pages->tracker.lanes[row.index].output_route:slot?slot->output_route:(TsSourceRoute){0};
}
static int mx_uses_bus(MatrixRow row,TsSourceRoute r)
{return !r.matrix_enabled && (row.kind==3 || ((row.kind==0 || row.kind==1) && r.mode==TS_SOURCE_MAIN && !r.mix_enabled));}
/* Legacy clean routes use speaker-array indices, and Master Mix may collect
   their clean branch. Show that actual destination until the row is edited. */
static int mx_legacy_direct(TsSourceRoute r)
{
    if(r.matrix_enabled || r.mode==TS_SOURCE_MAIN || r.mode==TS_SOURCE_INHERIT ||
       (r.mix_enabled && matrix_window.legacy.master_mix))return 0;
    int left=matrix_window.array.output[r.speaker],right=matrix_window.array.output[r.second];
    return left<0 || left>=TS_MATRIX_OUTPUTS*2 ||
        (r.mode==TS_SOURCE_PAIR && ((left&1) || right!=left+1));
}
static int mx_recall_destination(int destination)
{
    int slot=ts_fx_slot(destination);
    const TsMatrixEffectControls *v=ts_matrix_effect_at(&matrix_window.controls,slot);
    return v && ts_matrix_terminal(v->type);
}
static TsSourceRoute mx_audio_display_route(TsSourceRoute raw)
{
    if(raw.matrix_enabled || raw.mode==TS_SOURCE_MAIN || raw.mode==TS_SOURCE_INHERIT)return ts_matrix_source_route(raw);
    if(raw.mix_enabled && matrix_window.legacy.master_mix) {
        TsSourceRoute r=ts_matrix_source_route(raw);
        for(int d=TS_MATRIX_NODES;d<TS_MATRIX_DESTINATIONS;++d)r.matrix_gain[d]=0;
        r.matrix_gain[TS_MATRIX_MAIN]=raw.clean_level*10;return r;
    }
    if(!mx_legacy_direct(raw)) {
        raw.speaker=matrix_window.array.output[raw.speaker];
        raw.second=matrix_window.array.output[raw.second];
    }
    return ts_matrix_source_route(raw);
}
/* A tracker send can coexist with inherited tile or bus audio. Its gain is
   stored in the existing serialized destination entry, even in that mode. */
static TsSourceRoute mx_display_route(TsSourceRoute raw)
{
    if(raw.matrix_enabled)return raw;
    TsSourceRoute display=mx_audio_display_route(raw);display.fx=raw.fx;
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i) {
        int d=TS_MATRIX_EFFECT_BASE+i;
        if(raw.matrix_gain[d] && mx_recall_destination(d))display.matrix_gain[d]=raw.matrix_gain[d];
    }
    return display;
}
static void eco_browser_dispose(void);
static void matrix_hide(void)
{
    ts_session_log_text("matrix_window","close");
    fx_cancel_gesture();fx_label_cancel();fx_properties_close();
    matrix_window.routing_panel=0;
    svfx_close();matrix_window.visible=0;matrix_window.drag=0;matrix_window.rename=-1;
    SDL_StopTextInput();if(matrix_window.window)SDL_HideWindow(matrix_window.window);
}
static void matrix_close(void)
{
    eco_browser_dispose();
    fx_properties_destroy();
    MatrixWindow *w=&matrix_window;
    if(w->texture)SDL_DestroyTexture(w->texture);
    if(w->renderer)SDL_DestroyRenderer(w->renderer);
    if(w->window)SDL_DestroyWindow(w->window);
    matrix_history_clear();fx_stroke_free();fx_cables_free();free(w->pixels);memset(w,0,sizeof(*w));w->selected=w->rename=-1;
}
static int mx_open_window(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,
    TsSamplePages *pages,TsInstrument *bank,int track,int slot)
{
    ts_session_log_text("matrix_window","open request");
    MatrixWindow *w=&matrix_window;
    if(!w->window) {
        w->window=SDL_CreateWindow("TapeSister - FX Canvas (F9)",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
            MATRIX_W,MATRIX_H,TS_WORKSPACE_WINDOW_FLAGS);
        if(w->window) {
            SDL_SetWindowMinimumSize(w->window,960,630);
            /* Keep native-pixel drawing, but let the GPU present its texture.
               This auxiliary window must not add a second VSync wait. */
            w->renderer=SDL_CreateRenderer(w->window,-1,SDL_RENDERER_ACCELERATED);
            if(!w->renderer)w->renderer=SDL_CreateRenderer(w->window,-1,SDL_RENDERER_SOFTWARE);
        }
        w->pixel_w=MATRIX_W;w->pixel_h=MATRIX_H;
        if(w->renderer)w->texture=SDL_CreateTexture(w->renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,MATRIX_W,MATRIX_H);
        w->pixels=calloc(MATRIX_W*MATRIX_H,sizeof(uint32_t));
        if(!w->window || !w->renderer || !w->texture || !w->pixels){matrix_close();snprintf(ui->status,sizeof(ui->status),"FX CANVAS WINDOW FAILED: %.110s",SDL_GetError());return 0;}
    w->id=SDL_GetWindowID(w->window);
    }
    mx_bind_mosaic(ui,pages);
    if(device)SDL_LockAudioDevice(device);
    mx_processor_read(audio,&w->fixed);
    w->controls=audio->sister.matrix.controls;w->legacy=audio->sister.router.controls;w->array=audio->sister.spatial.controls;w->speakers=audio->speakers;
    w->output_range=audio->output_range;w->input_range=audio->input_range;w->outputs=audio->output_device_channels;
    w->inputs=atomic_load(&audio->sister.insert.matrix_channels);
    w->compressor=audio->sister.compressor.controls;
    w->activity_ready=0;w->activity_frame=audio->sister.processed_frames;
    memset(w->row_source,0,sizeof(w->row_source));memset(w->row_send,0,sizeof(w->row_send));
    memset(w->receiving,0,sizeof(w->receiving));
    if(device)SDL_UnlockAudioDevice(device);
    w->meters=&audio->sister.matrix_effects;w->io_config=&ui->config;w->io_generation=audio->audio_health_generation;
    w->input_ports=ts_audio_range_offered(&ui->config,1);
    w->input_ports=SDL_max(w->input_ports,w->inputs);
    w->layout=&audio->sister.matrix_layout;w->layout_focus=0;
    w->selection_count=0;w->filter=track>=0?1:slot>=0?2:0;w->scroll=0;mx_rows(pages,bank);
    for(int i=0;i<w->count;++i)if((track>=0 && w->rows[i].kind==0 && w->rows[i].index==track) ||
        (slot>=0 && w->rows[i].kind==1 && w->rows[i].tile==bank->bank[slot].tile_id)){w->selected=i;w->scroll=SDL_max(0,i-MATRIX_VISIBLE+1);}
    mx_select(w->selected,0);w->visible=w->dirty=1;w->rename=-1;w->status[0]=0;ui->router_open=0;
    source_route_hide();SDL_ShowWindow(w->window);SDL_RaiseWindow(w->window);return 1;
}
static void mx_collect_effects(SDL_AudioDeviceID device,AudioState *audio)
{
    /* Pointers are control-thread-owned; the callback only advances atomic
       countdowns. Do not exclude playback at UI refresh rate when nothing is
       ready to retire, including while the Matrix window is closed. */
    int offline=!device || !ts_audio_output_is_available(),ready=offline;
    ready|=ts_matrix_effects_collect_ready(&audio->sister.matrix_effects);
    if(!ready)return;
    TsMatrixEffectPlan garbage;
    if(device)SDL_LockAudioDevice(device);
    if(offline) {
        /* Offline editing has no callback to finish a lifecycle fade. */
        ts_matrix_effects_finish_edits(&audio->sister.matrix_effects);
    }
    ts_matrix_effects_collect(&audio->sister.matrix_effects,&garbage);
    if(device)SDL_UnlockAudioDevice(device);
    ts_matrix_effects_discard(&garbage);
}
static int mx_stage_effects(SDL_AudioDeviceID device,AudioState *audio,const TsMatrixControls *c,TsMatrixEffectPlan *p)
{
    mx_collect_effects(device,audio);
    if(ts_matrix_effects_stage(&audio->sister.matrix_effects,c,(unsigned)audio->output_rate,p))return 1;
    snprintf(matrix_window.status,sizeof(matrix_window.status),"UNCHANGED: EFFECT STORAGE UNAVAILABLE OR PREVIOUS EDIT STILL FADING. PLEASE RETRY.");return 0;
}
#include "main_sdl_matrix_history.inc"
static void mx_destination(char *name,size_t size,int d,int full)
{
    const char *shorts[]={"MAIN","SISTER","PRISM","PEDALS","FALLOUT","EQ","LIMITER"};
    if(d==TS_MATRIX_DESTINATIONS){snprintf(name,size,"MOSAIC BUS");return;}
    if(d>=TS_FX_FIRST_PORT){
        const TsMatrixEffectControls *e=ts_matrix_effect_at(&matrix_window.controls,ts_fx_slot(d));
        snprintf(name,size,"%s %u%s",e?ts_matrix_effect_title(e):"FX",e?e->id:0,ts_fx_is_key(d)?" SC":"");
    }
    else if(d==TS_MATRIX_AMBISONICS)snprintf(name,size,"%s",full?"AMBISONICS BUS":"AMBISONIC");
    else if(d>=TS_MATRIX_SPEAKER_BASE && d<TS_MATRIX_EXTRA_OUTPUT_BASE) {
        int sp=d-TS_MATRIX_SPEAKER_BASE;
        if(full)snprintf(name,size,"SPK %d %s / OUT %d",sp+1,matrix_window.speakers.name[sp],matrix_window.speakers.output[sp]+1);
        else snprintf(name,size,"SPK %d",sp+1);
    }
    else if(d>=TS_MATRIX_EFFECT_BASE && d<TS_MATRIX_INSTANCE_DESTINATIONS) {
        int sc=d>=TS_MATRIX_EFFECT_SC_BASE,i=sc?d-TS_MATRIX_EFFECT_SC_BASE:d-TS_MATRIX_EFFECT_BASE;
        const TsMatrixEffectControls *e=&matrix_window.controls.effect[i];
        snprintf(name,size,"%s %u%s",(full || e->act)?ts_matrix_effect_title(e):ts_matrix_effect_short_name(e->type),(unsigned)e->id,sc?" SC":"");
    }
    else if(d==TS_MATRIX_COMPRESSOR || d==TS_MATRIX_SIDECHAIN)snprintf(name,size,"%s",full?ts_matrix_node_name(d):d==TS_MATRIX_COMPRESSOR?"COMP IN":"COMP SC");
    else if(d<TS_MATRIX_NODES)snprintf(name,size,"%s",full?ts_matrix_node_name(d):shorts[d]);
    else {
        int p=ts_matrix_output_pair(d);MatrixWindow *w=&matrix_window;
        int left=ts_audio_range_contains(w->output_range,p*2,w->outputs),right=ts_audio_range_contains(w->output_range,p*2+1,w->outputs);
        if(left!=right)snprintf(name,size,full?"OUT %d %s":"OUT%d",p*2+(left?1:2),w->controls.output_name[p]);
        else snprintf(name,size,full?"OUT %d/%d %s":"OUT%d/%d",p*2+1,p*2+2,w->controls.output_name[p]);
    }
}
#include "main_sdl_compressor.inc"
static void mod_watch_edit(const TsMatrixControls *previous);
static void mx_commit_controls(SDL_AudioDeviceID,AudioState *,TsUiState *);
/* Each dedicated editor gets its own mutable working copy. The project,
   history, and running engine only see an edit after successful validation. */
static TsMatrixEffectControls *mx_editor_read(uint32_t id,TsMatrixEffectControls *copy)
{
    int slot=ts_fx_find(&matrix_window.controls,id);
    const TsMatrixEffectControls *fx=ts_matrix_effect_at(&matrix_window.controls,slot);
    if(!fx)return NULL;
    if(slot<TS_MATRIX_EFFECT_CAPACITY)return &matrix_window.controls.effect[slot];
    *copy=*fx;return copy;
}
static void mx_editor_commit(uint32_t id,const TsMatrixEffectControls *copy,SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui)
{
    int slot=ts_fx_find(&matrix_window.controls,id);
    if(slot<0 || (slot>=TS_MATRIX_EFFECT_CAPACITY && !ts_fx_set(&matrix_window.controls,slot,copy)))return;
    mx_commit_controls(device,audio,ui);
}
#include "main_sdl_matrix_effects.inc"
static int mx_destination_available(int d)
{
    MatrixWindow *w=&matrix_window;
    if(d>=TS_MATRIX_SPEAKER_BASE && d<TS_MATRIX_EXTRA_OUTPUT_BASE)return ts_speakers_enabled_channel(&w->speakers,d-TS_MATRIX_SPEAKER_BASE,w->outputs,w->output_range)>=0;
    if(!ts_matrix_is_output(d))return 1;
    unsigned ch=(unsigned)ts_matrix_output_pair(d)*2;
    return ts_audio_range_contains(w->output_range,ch,w->outputs) || ts_audio_range_contains(w->output_range,ch+1,w->outputs);
}
#ifdef TS_TEST_ROUTING_GRID
/* Keep the historic grid gesture fixtures out of shipped builds. */
static int mx_open_grid_fixture(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,
    TsSamplePages *pages,TsInstrument *bank,int track,int slot)
{
    matrix_window.canvas=0;
    return mx_open_window(device,audio,ui,pages,bank,track,slot);
}
static void mx_paint(AudioState *audio,TsSamplePages *pages,TsInstrument *bank)
{
    (void)audio;
    MatrixWindow *w=&matrix_window;char label[160];mx_rect(0,0,MATRIX_W,MATRIX_H,MX_BG);
    mx_text(22,22,"ROUTING MATRIX",MX_GREEN,3);
    mx_button(300,20,90,"UNDO",w->history_cursor>0);mx_button(396,20,90,"REDO",w->history_cursor<w->history_count);
    mx_button(492,20,108,w->original_active?"EDITED":"ORIGINAL",w->original_active);mx_button(606,20,132,"RESTORE",0);
    mx_button(750,20,152,"CLEAR ALL",0);
    mx_button(914,20,240,"RESET TO DEFAULT",0);mx_button(1166,20,88,"COMP",w->compressor_open);
    mx_button(22,53,204,"FX CANVAS",0);
    mx_text(240,63,"SHIFT+ARROWS: MOVE LABEL",MX_DIM,1);

    mx_button(626,53,204,"AMBISONICS",w->array.enabled);mx_button(838,53,204,"SPEAKERS",0);
    mx_button(1050,53,204,"ADD EFFECT +",w->effect_menu);
    const char *filters[]={"ALL","TRACKS","TILES","INPUTS","RETURNS","MOSAIC"};
    for(int i=0;i<6;++i)mx_button(22+i*110,88,104,filters[i],w->filter==i);
    if(w->original_active || w->controls.enabled)
        mx_text(700,95,w->original_active?"HEARING ORIGINAL":"MATRIX LIVE",MX_GREEN,w->original_active?1:2);
    else mx_button(690,88,174,"USE MATRIX",0);
    mx_button(876,88,174,"CUT FEEDBACK",0);mx_button(1062,88,192,w->controls.feedback?"FEEDBACK ON":"FEEDBACK OFF",w->controls.feedback);
    mx_button(22,128,228,"RESET LAYOUT",0);
    mx_text(32,160,"ROWS / DESTINATIONS",MX_DIM,1);
    for(int col=0;col<MATRIX_COLS && col+w->column<w->column_count;++col) {
        int d=mx_column(col+w->column),x=MATRIX_X+col*MATRIX_CW;
        mx_rect(x,128,MATRIX_CW-2,44,d==w->destination?ts_theme_color(&matrix_window.palette,TS_THEME_ROUTER,TS_COLOR_SELECTION,0xff4a4532u):MX_PANEL);
        mx_destination(label,sizeof(label),d,0);
        mx_text(x+5,133,label,d==w->destination?MX_YELLOW:MX_TEXT,strlen(label)>7?1:2);
        const char *detail=ts_matrix_is_output(d)?w->controls.output_name[ts_matrix_output_pair(d)]:d==TS_MATRIX_AMBISONICS?"SPATIAL BUS":d>=TS_MATRIX_SPEAKER_BASE?"MONO SPEAKER":d>=TS_MATRIX_EFFECT_SC_BASE?"DETECTOR ONLY":d>=TS_MATRIX_EFFECT_BASE?"INSTANCE IN":d==TS_MATRIX_COMPRESSOR?"AUDIO IN":d==TS_MATRIX_SIDECHAIN?"DETECTOR ONLY":d<TS_MATRIX_NODES?(d==0?"SUM":d==1?"TAPE IN":d<=4?"FX IN":"IN"):"";
        if(d>=TS_MATRIX_SPEAKER_BASE && d<TS_MATRIX_EXTRA_OUTPUT_BASE) {
            int sp=d-TS_MATRIX_SPEAKER_BASE;
            snprintf(label,sizeof(label),"%.10s%s",w->speakers.name[sp],ts_speakers_enabled_channel(&w->speakers,sp,w->outputs,w->output_range)<0?" N/A":"");detail=label;
        }
        else snprintf(label,sizeof(label),"%.14s",detail);
        mx_text(x+5,151,label,MX_DIM,1);
        if(ts_matrix_is_output(d) && !mx_destination_available(d))mx_text(x+68,153,"N/A",MX_YELLOW,1);
        mx_signal(x+5,165,MATRIX_CW-12,3,w->receiving[d],MX_AMBER);
        if(w->layout_focus==2 && d==w->destination)mx_focus_rect(x,128,MATRIX_CW-2,44);
    }
    for(int line=0;line<MATRIX_VISIBLE && line+w->scroll<w->count;++line) {
        int at=line+w->scroll,y=MATRIX_Y+line*MATRIX_RH;MatrixRow row=w->rows[at];
        TsSourceRoute raw=mx_route(row,pages,bank),r=mx_display_route(raw);int inherit=raw.mode==TS_SOURCE_INHERIT || mx_legacy_direct(raw) || mx_uses_bus(row,raw);
        mx_rect(20,y,1234,MATRIX_RH-2,mx_chosen(at)?ts_theme_color(&matrix_window.palette,TS_THEME_ROUTER,TS_COLOR_SELECTION,0xff2a393bu):line&1?ts_theme_color(&matrix_window.palette,TS_THEME_ROUTER,TS_COLOR_PANEL,0xff1c262bu):ts_theme_color(&matrix_window.palette,TS_THEME_ROUTER,TS_COLOR_PANEL,0xff192227u));
        snprintf(label,sizeof(label),"%.19s",row.name);mx_text(28,y+6,label,mx_chosen(at)?ts_theme_color(&w->palette,TS_THEME_ROUTER,TS_COLOR_SELECTEDTEXT,MX_YELLOW):(row.kind==2 || row.kind==4)?MX_GREEN:MX_TEXT,2);
        if(inherit)mx_text(225,y+19,mx_legacy_direct(raw)?"OLD":mx_uses_bus(row,raw)?"BUS":"TILE",MX_YELLOW,1);
        mx_signal(21,y+5,4,17,w->row_source[line],MX_AMBER);
        if(w->layout_focus==1 && at==w->selected)mx_focus_rect(20,y,MATRIX_X-22,MATRIX_RH-2);
        if((row.kind==2 || row.kind==4)) {
            int off=row.index>=TS_MATRIX_SISTER && row.index<=TS_MATRIX_FALLOUT && !(w->processors&(1u<<row.index));
            if(off)mx_text(225,y+19,"OFF",ts_theme_color(&w->palette,TS_THEME_ROUTER,TS_COLOR_MUTED,MX_YELLOW),1);
            if(ts_matrix_input_pair(row.index)>=0) {
                unsigned ch=(unsigned)ts_matrix_input_pair(row.index)*2;
                if(!ts_audio_range_contains(w->input_range,ch,w->inputs) && !ts_audio_range_contains(w->input_range,ch+1,w->inputs))
                    mx_text(225,y+19,"N/A",MX_YELLOW,1);
            }
        }
        for(int col=0;col<MATRIX_COLS && col+w->column<w->column_count;++col) {
            int d=mx_column(col+w->column),x=MATRIX_X+col*MATRIX_CW,g=r.matrix_gain[d];
            int selected=mx_chosen(at)&&d==w->destination;
            int delayed=(row.kind==2 || row.kind==4)&&ts_matrix_is_processor(row.index)&&(w->controls.delayed[row.index]&ts_matrix_feedback_bit(d));
            mx_rect(x,y,MATRIX_CW-2,MATRIX_RH-2,selected?ts_theme_color(&matrix_window.palette,matrix_window.canvas?TS_THEME_MOSAIC:TS_THEME_ROUTER,TS_COLOR_SELECTION,0xff4a4532u):d==w->destination?ts_theme_color(&matrix_window.palette,TS_THEME_ROUTER,TS_COLOR_SELECTION,0xff303733u):MX_PANEL);
            mx_rect(x+7,y+6,14,14,inherit?MX_DIM:g?(delayed?MX_FEEDBACK:MX_GREEN):ts_theme_color(&matrix_window.palette,TS_THEME_ROUTER,TS_COLOR_GRID,0xff47605du));
            mx_rect(x+9,y+8,10,10,g&&!inherit?(delayed?MX_FEEDBACK:MX_GREEN):MX_BG);
            if(g&&!inherit){mx_text(x+12,y+9,"X",MX_BG,1);snprintf(label,sizeof(label),"%+.1f",20*log10f(g*.001f));}
            else snprintf(label,sizeof(label),"%s",inherit?(mx_legacy_direct(raw)?"OLD":mx_uses_bus(row,raw)?"BUS":"TILE"):"--");
            mx_text(x+28,y+6,label,g?MX_TEXT:MX_DIM,2);if(delayed)mx_text(x+79,y+9,"F",MX_FEEDBACK,1);
            if(g && !inherit && w->controls.enabled &&
               mx_destination_available(d)) {
                int maximum=1;for(int dest=0;dest<TS_MATRIX_DESTINATIONS;++dest)maximum=SDL_max(maximum,r.matrix_gain[dest]);
                mx_signal(x+28,y+22,60,2,w->row_send[line]*g/maximum,delayed?MX_FEEDBACK:MX_AMBER);
            }
        }
    }
    int bottom=MATRIX_Y+MATRIX_VISIBLE*MATRIX_RH;
    snprintf(label,sizeof(label),"ROWS %d-%d / %d   CTRL/SHIFT+CLICK: SELECT ROWS | CTRL+CLICK HEADER: ROUTE SELECTION",w->count?w->scroll+1:0,SDL_min(w->count,w->scroll+MATRIX_VISIBLE),w->count);
    mx_text(24,bottom+6,label,MX_DIM,1);mx_button(1062,bottom+1,90,"< OUT",0);mx_button(1162,bottom+1,90,"OUT >",0);
    mx_rect(20,692,1234,98,MX_PANEL);
    if(w->effect_menu || w->effect_open)mx_effect_paint();
    else if(w->compressor_open)mx_compressor_paint();
    else if(w->selected>=0 && w->selected<w->count) {
        MatrixRow row=w->rows[w->selected];TsSourceRoute raw=mx_route(row,pages,bank),r=mx_display_route(raw);
        char dest[60];mx_destination(dest,sizeof(dest),w->destination,1);
        if(row.kind==3 && !raw.matrix_enabled)snprintf(dest,sizeof(dest),"MOSAIC BUS");
        if(row.kind==0 && mx_uses_bus(row,raw))snprintf(dest,sizeof(dest),"TRACKSISTER BUS / F11 LEVEL");
        if(row.kind==1 && !raw.matrix_enabled && raw.mode==TS_SOURCE_MAIN && !raw.mix_enabled)snprintf(dest,sizeof(dest),"LIVE TILE BUS / F11 LEVEL");
        snprintf(label,sizeof(label),mx_legacy_direct(raw)?"%.24s / LEGACY DIRECT - CONVERT ROW TO EDIT":"%.24s > %.38s",row.name,dest);mx_text(32,702,label,MX_YELLOW,2);
        int selected_count=0,mixed=0,g=r.matrix_gain[w->destination];
        for(int i=0;i<w->count;++i)if(mx_chosen(i)) {
            ++selected_count;TsSourceRoute other=mx_display_route(mx_route(w->rows[i],pages,bank));
            mixed|=other.matrix_gain[w->destination]!=g || other.pan!=r.pan;
        }
        if(selected_count>1){snprintf(label,sizeof(label),"%d SELECTED%s",selected_count,mixed?" / MIXED":"");mx_text(700,703,label,MX_GREEN,1);}
        snprintf(label,sizeof(label),"LEVEL %s",g?"":"OFF");
        if(g)snprintf(label,sizeof(label),"LEVEL %+.1f dB",20*log10f(g*.001f));mx_text(32,735,label,MX_TEXT,2);
        mx_rect(252,743,300,3,MX_DIM);int lx=252+(int)(g/2000.f*300);mx_rect(lx-3,735,6,19,MX_GREEN);
        snprintf(label,sizeof(label),"ROW PAN %s%d",r.pan<0?"L":r.pan>0?"R":"",abs(r.pan));mx_text(588,735,label,MX_TEXT,2);
        mx_rect(784,743,260,3,MX_DIM);mx_rect(913,734,2,20,MX_DIM);mx_rect(914,743,r.pan>0?r.pan*130/100:0,3,MX_YELLOW);
        if(r.pan<0)mx_rect(914+r.pan*130/100,743,-r.pan*130/100,3,MX_YELLOW);
        mx_rect(914+r.pan*130/100-3,735,6,19,MX_YELLOW);
        if(row.kind==2 && row.index==TS_MATRIX_MAIN) {
            int clip=!w->controls.enabled || ts_matrix_main_clip(&w->controls);
            mx_text(1070,706,"EARLY CLIP",MX_YELLOW,2);
            mx_button(1070,731,80,"ON",clip);mx_button(1156,731,84,"OFF",!clip);
        } else {
            const char *mode=(row.kind==2 || row.kind==4) && row.index==TS_MATRIX_BOARD?((w->controls.serial_mask&(1u<<TS_MATRIX_BOARD)) || w->controls.board_insert?"MODE: INSERT":"MODE: SEND"):
                mx_legacy_direct(raw)?"USE MATRIX":row.kind==0?(raw.mode==TS_SOURCE_INHERIT?"USE TRACK":"USE TILE"):row.kind==3?"TO MOSAIC BUS":row.kind==1?"TO TILE BUS":"NAME I/O";
            mx_button(1070,731,170,mode,(row.kind==3 || row.kind==1) && !raw.matrix_enabled && raw.mode==TS_SOURCE_MAIN);
        }
        if(row.kind==0) {
            mx_button(32,762,170,"TO TRACK BUS",mx_uses_bus(row,raw));
            mx_text(214,769,"LEVEL/PAN: DRAG/WHEEL | SHIFT: FINE | RIGHT-CLICK: RESET | CELL RIGHT-CLICK: SELECT",MX_DIM,1);
        } else if(row.kind==2 && row.index==TS_MATRIX_MAIN)
            mx_text(32,769,"EARLY CLIP IS BEFORE EFFECTS. OFF PRESERVES FLOAT HEADROOM. FINAL OUTPUT SAFETY STAYS ACTIVE.",MX_DIM,1);
        else mx_text(32,769,"LEVEL/PAN: DRAG OR WHEEL | SHIFT: FINE | RIGHT-CLICK: 0 dB / CENTER | CELL RIGHT-CLICK: SELECT",MX_DIM,1);
        mx_button(1070,762,170,r.width==-100?"MONO":"STEREO",r.width==-100);
    }
    if(w->selected>=0 && w->selected<w->count && !w->effect_open && !w->compressor_open) {
        MatrixRow row=w->rows[w->selected];int capture=(row.kind==2 && ts_matrix_input_pair(row.index)>=0);
        int pair=capture?ts_matrix_input_pair(row.index):ts_matrix_output_pair(w->destination);
        if(pair>=0) {
            const char *a=ts_native_channel_name(capture,pair*2),*b=ts_native_channel_name(capture,pair*2+1);
            snprintf(label,sizeof(label),"%s %s %d: %.32s / %d: %.32s | %.23s%s",
                ts_native_is_jack()?"JACK APP":capture?"DRIVER":"SOFTWARE",capture?"IN":"OUT",pair*2+1,a&&*a?a:"NUMBERED CHANNEL",pair*2+2,b&&*b?b:"NUMBERED CHANNEL",
                capture?w->controls.input_name[pair]:w->controls.output_name[pair],ts_native_is_jack()?" | PATCHBAY REQUIRED":"");
            mx_text(24,789,label,MX_DIM,1);
        }
    }
    if(w->rename>=0) {
        mx_rect(252,730,792,51,ts_theme_color(&matrix_window.palette,TS_THEME_ROUTER,TS_COLOR_CONTROL,0xff33443du));snprintf(label,sizeof(label),"NAME: %.23s",w->name);mx_text(266,738,label,MX_YELLOW,2);
        if ((Uint32)(SDL_GetTicks()-w->rename_blink_started)%1000u < 500u)
            mx_rect(266+(6+(int)strlen(w->name))*12,736,2,18,MX_YELLOW);
        mx_text(266,763,"ENTER: SAVE / ESC: CANCEL - CHANNEL NUMBERS STAY VISIBLE",MX_TEXT,1);
    }
    if(w->status[0])mx_text(24,804,w->status,MX_YELLOW,1);
    else if(!w->controls.enabled)mx_text(24,804,"SAVED ROUTING: USE MATRIX IMPORTS THE EXISTING EFFECT CHAIN. ORIGINAL/EDITED COMPARES; RESTORE REPLACES YOUR EDITS.",MX_YELLOW,1);
    else mx_text(24,804,"SIGNAL: ROW = SOURCE / COLUMN = RECEIVING / CELL = SENDING. N/A = PORT NOT OPEN. F9 / ESC CLOSE.",MX_DIM,1);
}
#endif
static int mx_editable(void)
{
    if(!matrix_window.original_active)return 1;
    snprintf(matrix_window.status,sizeof(matrix_window.status),"AUDITIONING ORIGINAL. SELECT EDITED BEFORE MAKING CHANGES.");return 0;
}
static void mx_commit_controls(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui)
{
    if(!mx_editable()){matrix_window.controls=audio->sister.matrix.controls;return;}
    ++mx_activity_epoch; /* Discard activity snapshots captured before this edit. */
    ts_session_log_text("matrix_edit","commit controls request");
    TsMatrixEffectPlan plan;
    if(!mx_stage_effects(device,audio,&matrix_window.controls,&plan)){matrix_window.controls=audio->sister.matrix.controls;return;}
    mod_watch_edit(&ui->config.matrix);
    if(device)SDL_LockAudioDevice(device);
    ts_matrix_effects_commit(&audio->sister.matrix_effects,&matrix_window.controls,(unsigned)audio->output_rate,&plan);
    ts_matrix_set_live(&audio->sister.matrix,&matrix_window.controls,(unsigned)audio->output_rate);
    ui->config.matrix=audio->sister.matrix.controls;
    if(device)SDL_UnlockAudioDevice(device);
    matrix_window.dirty=1;
}
static int mx_importable_source(TsSourceRoute r)
{return !r.matrix_enabled && !r.mix_enabled && (r.mode==TS_SOURCE_MAIN || r.mode==TS_SOURCE_INHERIT);}
static void mx_activate(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    MatrixWindow *w=&matrix_window;
    if(w->controls.enabled || w->original_active)return;
    /* Do not claim a lossless conversion for source paths the importer does
       not represent yet. Validate the complete project, not just its filter. */
    int supported=audio->mixer.master_gain==1 && !audio->tune_reference_target && !audio->tune_reference_level &&
        !(audio->mixer.monitor_enabled && audio->external_monitor_enabled && atomic_load(audio->external_monitor_enabled));
    for(int i=0;i<TS_TRACKER_LANES;++i)supported&=mx_importable_source(pages->tracker.lanes[i].output_route);
    for(size_t p=0;p<ts_sample_pages_count(pages);++p) {
        const TsInstrument *page=ts_sample_pages_page(pages,bank,p);if(!page)continue;
        for(int i=0;i<TS_BANK_SLOT_COUNT;++i)if(page->bank[i].occupied)supported&=mx_importable_source(page->bank[i].output_route);
    }
    for(int c=0;c<mx_scene_count();++c){
        TsMosaic *m=mx_scene_at(c);if(!m)continue;
        for(int i=0;i<TS_MOSAIC_EVENTS;++i){
            const TsMosaicEvent *e=&m->events[i];
            if(!e->id || (e->source && e->source->input_first && !ts_mosaic_input_patched(e)))continue;
            supported&=!e->output_route.matrix_enabled;
        }
    }
    if(!supported){snprintf(w->status,sizeof(w->status),"UNCHANGED: CUSTOM SOURCE / MONITOR ROUTING CANNOT YET BE IMPORTED WITHOUT CHANGING THE SOUND.");return;}
    TsMatrixControls next;
    if(device)SDL_LockAudioDevice(device);
    int ok=ts_sister_runtime_matrix_import(&audio->sister,&next,w->status,sizeof(w->status));
    if(ok) {
        ok=ts_matrix_set(&audio->sister.matrix,&next,(unsigned)audio->output_rate);
        if(ok)w->controls=ui->config.matrix=next;
    }
    if(device)SDL_UnlockAudioDevice(device);
    if(ok)snprintf(w->status,sizeof(w->status),"SAVED CHAIN IMPORTED: MIX ROWS KEEP THEIR DRY/WET SETTINGS. ORIGINAL/EDITED COMPARES; RESTORE REPLACES EDITS.");
    w->dirty=1;
}
static void mx_commit_route(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank,TsSourceRoute route)
{
    MatrixWindow *w=&matrix_window;if(w->selected<0 || w->selected>=w->count || !mx_editable())return;
    MatrixRow row=w->rows[w->selected];
    ts_session_log_event("matrix_route","row_kind=%d index=%d tile_id=%llu",row.kind,row.index,(unsigned long long)row.tile);
    if(row.kind==4 && row.index>=TS_FX_FIRST_PORT){if(ts_fx_pan(&w->controls,row.index,route.pan,route.width))mx_commit_controls(device,audio,ui);return;}
    if((row.kind==2 || row.kind==4)) {w->controls.row[row.index]=route;mx_commit_controls(device,audio,ui);return;}
    if(!ts_source_route_valid(&route,row.kind==0))return;
    if(row.kind==3) {
        if(device)SDL_LockAudioDevice(device);
        TsMosaicEvent *e=mx_card(row);if(e){e->output_route=route;++mx_card_scene(row)->revision;}
        if(device)SDL_UnlockAudioDevice(device);w->dirty=1;return;
    }
    if(device)SDL_LockAudioDevice(device);
    if(row.kind==0)pages->tracker.lanes[row.index].output_route=route;
    else {TsBankSlot *slot=mx_tile(pages,bank,row.tile);if(slot){slot->output_route=route;source_route_update_voices(audio,row.tile,route);}}
    audio->gallery_external_roots=ts_sample_pages_external_effect_roots(pages,bank);
    if(device)SDL_UnlockAudioDevice(device);
    ts_tapehead_routes_changed(row.kind==1?row.tile:0,route);w->dirty=1;
}
/* Return the entire compatible selection to its default bus. */
static void mx_return_bus(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank,int kind)
{
    MatrixWindow *w=&matrix_window;if(!mx_editable())return;
    for(int i=0;i<w->count;++i)if(mx_chosen(i) && w->rows[i].kind!=kind) {
        snprintf(w->status,sizeof(w->status),"SELECT ONLY %s TO RETURN TO THEIR BUS.",kind==3?"MOSAIC CARDS":kind==0?"TRACKS":"TILES");return;
    }
    int count=0;TsSourceRoute route={0};(void)ui;
    if(device)SDL_LockAudioDevice(device);
    for(int i=0;i<w->count;++i)if(mx_chosen(i)) {
        MatrixRow row=w->rows[i];
        if(kind==0)pages->tracker.lanes[row.index].output_route=route;
        else if(kind==3) {TsMosaicEvent *e=mx_card(row);if(e){e->output_route=route;++mx_card_scene(row)->revision;}}
        else {TsBankSlot *slot=mx_tile(pages,bank,row.tile);if(slot){slot->output_route=route;source_route_update_voices(audio,row.tile,route);}}
        ++count;
    }
    audio->gallery_external_roots=ts_sample_pages_external_effect_roots(pages,bank);
    if(device)SDL_UnlockAudioDevice(device);
    if(kind==0 || kind==1)mx_refresh_tracker(pages,bank);
    w->dirty=1;
    snprintf(w->status,sizeof(w->status),"%d %s RETURNED TO %s - CTRL+Z TO UNDO.",count,kind==3?"CARDS":kind==0?"TRACKS":"TILES",kind==3?"MOSAIC BUS":kind==0?"TRACKSISTER BUS":"LIVE TILE BUS");
}
/* Validate every selected row against a staged graph before touching live state. */
static TsSourceRoute *fx_saved_route(MatrixSnapshot *s,MatrixRow row)
{
    if(row.kind==4 && row.index>=TS_FX_FIRST_PORT){
        int slot=ts_fx_find(&s->controls,(uint32_t)row.tile);
        if(slot<TS_MATRIX_EFFECT_CAPACITY)return NULL;
        const TsRackCard *v=&s->controls.rack->card[slot-TS_MATRIX_EFFECT_CAPACITY];
        s->virtual_output=(TsSourceRoute){.matrix_enabled=1,.pan=v->pan,.width=v->width};
        return &s->virtual_output;
    }
    if(row.kind==2 || row.kind==4)return &s->controls.row[row.index];
    for(int i=0;i<s->count;++i)if(mx_same(s->routes[i].row,row))return &s->routes[i].route;
    return NULL;
}
static int fx_source_gain(const TsMatrixControls *c,const TsSourceRoute *r,int d)
{
    if(!r || d<0)return 0;
    if(d<TS_MATRIX_DESTINATIONS)return r->matrix_gain[d];
    const TsMatrixEffectControls *v=ts_matrix_effect_at(c,ts_fx_slot(d));
    return v?ts_source_fx_gain(r,v->id,ts_fx_is_key(d)):0;
}
static int fx_source_patch(const TsMatrixControls *c,TsSourceRoute *r,int d,int gain)
{
    if(!r || d<0)return 0;
    if(d<TS_MATRIX_DESTINATIONS){r->matrix_gain[d]=gain;return 1;}
    const TsMatrixEffectControls *v=ts_matrix_effect_at(c,ts_fx_slot(d));
    return v && (!gain || ts_fx_active(c,d)) && ts_source_fx_set(r,v->id,ts_fx_is_key(d),gain);
}
static int fx_clear_source(MatrixSnapshot *s,int slot)
{
    for(int i=0;i<s->count;++i){
        TsSourceRoute *r=&s->routes[i].route;
        if(!fx_source_patch(&s->controls,r,ts_fx_port(slot),0) ||
           !fx_source_patch(&s->controls,r,ts_fx_key(ts_fx_port(slot)),0))return 0;
    }
    return 1;
}
static int fx_saved_gain(MatrixSnapshot *s,MatrixRow row,TsSourceRoute *r,int d)
{
    if(row.kind==2 || row.kind==4)return ts_fx_gain(&s->controls,row.index,d);
    return fx_source_gain(&s->controls,r,d);
}
static int fx_saved_connect(MatrixSnapshot *s,MatrixRow row,TsSourceRoute *r,int d,int gain)
{
    if(row.kind==2 || row.kind==4)return ts_fx_connect(&s->controls,row.index,d,gain)==1;
    return fx_source_patch(&s->controls,r,d,gain);
}
static void mx_bulk(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank,int value,int pan)
{
    MatrixWindow *w=&matrix_window;
    if(!mx_editable())return;
    if(!w->controls.enabled){snprintf(w->status,sizeof(w->status),"ENABLE CANVAS ROUTING FIRST.");return;}
    MatrixSnapshot *s=mx_snapshot(device,audio,pages,bank);if(!s)return;
    int count=0,ok=1;
    for(int i=0;i<w->count && ok;++i)if(mx_chosen(i)) {
        MatrixRow row=w->rows[i];TsSourceRoute *route=fx_saved_route(s,row);
        if(!route){ok=0;break;}
        TsSourceRoute raw=*route,r=mx_display_route(raw);++count;
        int visual=!pan && row.kind==0 && mx_recall_destination(w->destination);
        if(!visual && (raw.mode==TS_SOURCE_INHERIT || mx_legacy_direct(raw))) {
            free(s);snprintf(w->status,sizeof(w->status),"CONVERT INHERITED OR LEGACY SOURCES IN ROUTING FIRST.");return;
        }
        if(mx_uses_bus(row,raw))r=pan?raw:(TsSourceRoute){.matrix_enabled=1,.pan=raw.pan,.width=raw.width,.fx=raw.fx};
        if(row.kind==0 && !raw.matrix_enabled) {
            if(visual)r=raw;
            else for(int slot=0;slot<TS_MATRIX_EFFECT_CAPACITY;++slot) {
                int d=TS_MATRIX_EFFECT_BASE+slot;
                if(mx_recall_destination(d))r.matrix_gain[d]=raw.matrix_gain[d];
            }
        }
        if(row.kind!=2 && row.kind!=4)*route=r;
        if(!pan)ok=fx_saved_connect(s,row,route,w->destination,SDL_clamp(value,0,2000));
        else if(row.kind==2 || row.kind==4)ok=ts_fx_pan(&s->controls,row.index,SDL_clamp(value,-100,100),r.width);
        else route->pan=SDL_clamp(value,-100,100);
    }
    if(!ok)snprintf(w->status,sizeof(w->status),"CONNECTION BLOCKED / CHECK INPUTS OR ROUTING > FEEDBACK. TESSA LOOPS REQUIRE FEEDBACK ON.");
    else if(count && mx_apply(s,device,audio,ui,pages,bank))
        snprintf(w->status,sizeof(w->status),"%d SOURCE%s UPDATED / CTRL+Z TO UNDO",count,count==1?"":"S");
    free(s);
}
static void mx_gain(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank,int gain)
{mx_bulk(device,audio,ui,pages,bank,gain,0);}
static void mx_toggle(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    MatrixWindow *w=&matrix_window;int all=1;
    for(int i=0;i<w->count;++i)if(mx_chosen(i)) {
        TsSourceRoute raw=mx_route(w->rows[i],pages,bank);
        if(w->rows[i].kind==4 || w->rows[i].kind==2)
            all&=ts_fx_gain(&w->controls,w->rows[i].index,w->destination)!=0;
        else if(w->destination>=TS_MATRIX_DESTINATIONS)all&=fx_source_gain(&w->controls,&raw,w->destination)!=0;
        else if(w->rows[i].kind==0 && mx_recall_destination(w->destination))
            all&=raw.matrix_gain[w->destination]!=0;
        else all&=!mx_uses_bus(w->rows[i],raw) && mx_display_route(raw).matrix_gain[w->destination]!=0;
    }
    mx_gain(device,audio,ui,pages,bank,all?0:1000);
}
/* These are project-wide actions, independent of the current row filter.
   Explicit source routes also replace inherited and legacy direct outputs. */
static void mx_reset_routes(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,
    TsSamplePages *pages,TsInstrument *bank,int defaults)
{
    MatrixWindow *w=&matrix_window;TsMatrixControls controls;
    if(!mx_editable())return;
    TsSourceRoute route={.matrix_enabled=1};
    if(defaults)route.matrix_gain[TS_MATRIX_MAIN]=1000;
    ts_matrix_default(&controls);controls.enabled=1;
    controls.next_effect_id=w->controls.next_effect_id;
    memcpy(controls.effect,w->controls.effect,sizeof(controls.effect));
    controls.rack=w->controls.rack;
    TsMatrixEffectPlan rack_plan;
    if(controls.rack && (!ts_rack_clear(&controls) ||
       !mx_stage_effects(device,audio,&controls,&rack_plan)))return;
    if(!defaults) {
        controls.serial_mask=w->controls.serial_mask;
        controls.main_headroom=w->controls.main_headroom;
        controls.board_insert=w->controls.board_insert;
        for(int i=0;i<TS_MATRIX_ROWS;++i) {
            controls.row[i]=route;
            controls.row[i].pan=w->controls.row[i].pan;
            controls.row[i].width=w->controls.row[i].width;
        }
    }
    if(device)SDL_LockAudioDevice(device);
    memcpy(controls.input_name,audio->sister.matrix.controls.input_name,sizeof(controls.input_name));
    memcpy(controls.output_name,audio->sister.matrix.controls.output_name,sizeof(controls.output_name));
    for(int lane=0;lane<TS_TRACKER_LANES;++lane)pages->tracker.lanes[lane].output_route=defaults?(TsSourceRoute){0}:route;
    for(size_t p=0;p<ts_sample_pages_count(pages);++p) {
        TsInstrument *page=ts_sample_pages_page_mut(pages,bank,p);if(!page)continue;
        for(int slot=0;slot<TS_BANK_SLOT_COUNT;++slot)if(page->bank[slot].occupied)
            page->bank[slot].output_route=route;
    }
    for(int c=0;c<mx_scene_count();++c) {
        TsMosaic *m=mx_scene_at(c);if(!m)continue;
        for(int i=0;i<TS_MOSAIC_EVENTS;++i)if(m->events[i].id)m->events[i].output_route=defaults?(TsSourceRoute){0}:route;
        ++m->revision;
    }
    source_route_update_voices(audio,0,route);
    if(controls.rack)ts_matrix_effects_commit(&audio->sister.matrix_effects,&controls,(unsigned)audio->output_rate,&rack_plan);
    ts_matrix_set(&audio->sister.matrix,&controls,(unsigned)audio->output_rate);
    ui->config.matrix=w->controls=audio->sister.matrix.controls;
    audio->gallery_external_roots=ts_sample_pages_external_effect_roots(pages,bank);
    if(device)SDL_UnlockAudioDevice(device);
    /* One cache refresh, not a score hash and host lock for every tile. */
    ts_tapehead_all_routes_changed(route);
    w->drag=0;w->dirty=1;
    snprintf(w->status,sizeof(w->status),defaults?
        "DEFAULT: TRACKS > TRACKSISTER BUS > MAIN. TILES + FM/LINK > MAIN > EQ > LIMITER > OUT 1/2. I/O NAMES KEPT.":
        "ALL CONNECTIONS CLEARED, INCLUDING HIDDEN TRACKS/TILES AND FEEDBACK. I/O NAMES KEPT. PATCH A NEW PATH TO HEAR AUDIO.");
}
static void mx_snapshot_voice(MatrixActivitySnapshot *w,TsSourceRouteVoice *voice,TsTileId tile,float gain)
{
    if(tile && voice->activity_source>0 && w->activity_count<MATRIX_ACTIVITY_VOICES)
        w->activity[w->activity_count++]=(TsRouteActivity){tile,voice->activity_source*gain,voice->activity_send*gain};
    voice->activity_source=voice->activity_send=0;
}
static void matrix_audio_publish(AudioState *audio)
{
    MatrixActivityMailbox *box=&audio->matrix_activity;
    if(atomic_load_explicit(&box->state,memory_order_acquire)!=1)return;
    int expected=1;
    if(!atomic_compare_exchange_strong_explicit(&box->state,&expected,2,memory_order_acquire,memory_order_relaxed))return;
    MatrixActivitySnapshot *w=&box->value;
    mx_processor_snapshot(audio,&w->fixed,&w->live_eq,&w->eq_morph_owned,&w->sample_rate);
    w->controls=audio->sister.matrix.controls;w->legacy=audio->sister.router.controls;w->array=audio->sister.spatial.controls;w->speakers=audio->speakers;
    w->output_range=audio->output_range;w->input_range=audio->input_range;w->outputs=audio->output_device_channels;memcpy(w->peaks,audio->sister.matrix.output_peak,sizeof(w->peaks));
    w->frame=audio->sister.processed_frames;w->epoch=audio->matrix_activity.requested_epoch;
    memcpy(w->destinations,audio->sister.matrix.input_peak,sizeof(w->destinations));
    w->inputs=atomic_load(&audio->sister.insert.matrix_channels);
    w->compressor=audio->sister.compressor.controls;w->compressor_gr=audio->sister.compressor.reduction_db;
    w->compressor_key=audio->sister.compressor.key_peak;
    for(int effect=0;effect<TS_MATRIX_EFFECT_CAPACITY;++effect) {
        w->effect_gr[effect]=ts_matrix_effects_reduction(&audio->sister.matrix_effects,effect);
        w->effect_progress[effect]=ts_matrix_effects_progress(&audio->sister.matrix_effects,effect);
    }
    for(int p=0;p<TS_MATRIX_OUTPUTS;++p)w->destinations[ts_matrix_output_destination(p)]=audio->sister.matrix.hardware_peak[p];
    memset(audio->sister.matrix.hardware_peak,0,sizeof(audio->sister.matrix.hardware_peak));
    for(int sp=0;sp<16;++sp)w->destinations[TS_MATRIX_SPEAKER_BASE+sp]=audio->speaker_peak[sp];
    for(int i=0;i<TS_MATRIX_ROWS;++i) {
        TsSourceRouteVoice *v=&audio->sister.matrix.voice[i];w->sends[i]=v->activity_send;
        v->activity_source=v->activity_send=0;
    }
    w->processors=(audio->sister.enabled?1u<<TS_MATRIX_SISTER:0)|
        (audio->sister.parameters.prism.enabled?1u<<TS_MATRIX_PRISM:0)|
        (audio->sister.parameters.fx.enabled?1u<<TS_MATRIX_BOARD:0)|
        (audio->sister.parameters.fx.enabled && audio->sister.parameters.fx.fallout.enabled?1u<<TS_MATRIX_FALLOUT:0);
    w->activity_count=0;
    float program=w->program=audio->mixer.program_gain;
    w->tracker_gain=audio->sister.performance_gain_current[1];
    for(int i=0;i<TS_NOTE_BANK_VOICE_CAPACITY;++i)
        mx_snapshot_voice(w,&audio->notes.voices[i].output_route,audio->notes.voices[i].route_tile,program*audio->sister.performance_gain_current[3]*audio->notes.normalization_gain);
    TsPerformanceBank *voices[]={&audio->performance,&audio->tile_launchers,&audio->sister.performance};
    for(int b=0;b<3;++b) {
        for(int i=0;i<TS_PERFORMANCE_VOICE_LIMIT;++i) {
            TsRouteActivity value=voices[b]->activity[i];
            if(value.tile && value.source>0 && w->activity_count<MATRIX_ACTIVITY_VOICES) {
                value.source*=program*audio->sister.performance_gain_current[3];value.send*=program*audio->sister.performance_gain_current[3];w->activity[w->activity_count++]=value;
            }
        }
        memset(voices[b]->activity,0,sizeof(voices[b]->activity));
    }
    for(int i=0;i<TS_BANK_SLOT_COUNT;++i)
        mx_snapshot_voice(w,&audio->keyboard_sequence.voices[i].output_route,audio->keyboard_sequence.voices[i].route_tile,program*audio->sister.performance_gain_current[0]);
    mx_snapshot_voice(w,&audio->audition_route,audio->audition_route_tile,program);
    ts_tapehead_take_route_activity(w->tracks,w->tiles);
    w->mosaic=audio->mosaic;
    memset(w->card_id,0,sizeof(w->card_id));
    memset(w->card_source,0,sizeof(w->card_source));memset(w->card_send,0,sizeof(w->card_send));
    if(w->mosaic)for(int i=0;i<TS_MOSAIC_EVENTS;++i) {
        w->card_id[i]=w->mosaic->events[i].id;
        TsSourceRouteVoice *v=&w->mosaic->voices[i].output_route;
        w->card_source[i]=v->activity_source*program*audio->sister.performance_gain_current[2];w->card_send[i]=v->activity_send*program*audio->sister.performance_gain_current[2];
        v->activity_source=v->activity_send=0;
    }
    memset(w->playing,0,sizeof(w->playing));
    if(!audio->engine_stopped)for(int c=0;c<2;++c) {
        TsMosaic *m=c?ts_gallery_outgoing(audio->gallery):audio->mosaic;if(!m)continue;
        MatrixPlayingCards *v=&w->playing[c];v->epoch=m->epoch;
        if(audio->gallery)for(int j=0;j<audio->gallery->count;++j)
            if(audio->gallery->canvas[j].scene==m)v->canvas=audio->gallery->canvas[j].id;
        float gain=program*audio->sister.performance_gain_current[2];
        float audition=m->audition_voice.output_route.activity_source*gain;
        m->audition_voice.output_route.activity_source=m->audition_voice.output_route.activity_send=0;
        for(int i=0;i<TS_MOSAIC_EVENTS;++i) {
            const TsMosaicEvent *card=&m->events[i];const TsMosaicVoice *voice=&m->voices[i];
            TsSourceRouteVoice *route=&m->voices[i].output_route;
            float peak=c?route->activity_source*gain:w->card_source[i];
            if(c)route->activity_source=route->activity_send=0;
            if(!(card->live?!m->live_paused:m->playing))peak=0;
            if(card->id==m->audition_voice.id)peak=fmaxf(peak,audition);
            if(card->id && peak>.0001f) {
                v->signal_card[i]=card->id;v->peak[i]=peak;
            }
            if(card->id && voice->id==card->id && voice->active && voice->audible_gain>0 &&
               (card->live?!m->live_paused:m->playing))v->card[i]=card->id;
            if(card->id && m->audition_id==card->id && m->audition_voice.active)v->card[i]=card->id;
        }
    }
    w->inputs=audio->sister.insert.duplex?atomic_load(&audio->sister.insert.input_channels):atomic_load(&audio->sister.insert.matrix_channels);
    w->outputs=audio->output_device_channels;
    atomic_store_explicit(&box->state,3,memory_order_release);
}
/* Passive refresh owns no output lock. Only the stopped/offline fallback uses
   exclusion, since there is then no callback to fulfill the request. */
enum { FX_ACT_PANEL=8, FX_ACT_DRAG=167 };
static TsActView mx_act_view;
static int fx_act_visible(void);
static int mx_voice_flags;
static uint32_t mx_voice_id;
static void eco_surface_capture(SDL_AudioDeviceID,AudioState *);
static void mx_capture_activity(SDL_AudioDeviceID device,AudioState *audio,TsSamplePages *pages,TsInstrument *bank,Uint32 elapsed)
{
    eco_surface_capture(device,audio);
    unsigned previous_inputs=matrix_window.inputs;
    MatrixWindow *w=&matrix_window;float destinations[TS_MATRIX_DESTINATIONS]={0};
    MatrixRow old_rows[MATRIX_VISIBLE];float old_source[MATRIX_VISIBLE],old_send[MATRIX_VISIBLE];
    memcpy(old_rows,w->activity_rows,sizeof(old_rows));memcpy(old_source,w->row_source,sizeof(old_source));memcpy(old_send,w->row_send,sizeof(old_send));
    MatrixActivityMailbox *box=&audio->matrix_activity;
    mx_voice_flags=0;mx_voice_id=w->effect_open;
    int voice_slot=mx_effect_slot();
    if(voice_slot>=0){
        int type=ts_matrix_effect_at(&w->controls,voice_slot)->type;
        if(type==TS_MATRIX_FX_MORPH || type==TS_MATRIX_FX_BEAST || type==TS_MATRIX_FX_BUFFER || type==TS_MATRIX_FX_HEAD || ts_act_fields(type)){
            if(device)SDL_LockAudioDevice(device);
            int mask=ts_matrix_voice_command(&audio->sister.matrix_effects,voice_slot,mx_voice_id,TS_VOICE_STATUS,NULL);
            if(mask>0)mx_voice_flags=mask;
            if(ts_act_fields(type) && fx_act_visible())
                ts_matrix_act_view(&audio->sister.matrix_effects,voice_slot,mx_voice_id,&mx_act_view);
            if(device)SDL_UnlockAudioDevice(device);
        }
    }
    int offline=!device || !ts_audio_output_is_running();
    if(offline) {
        if(device)SDL_LockAudioDevice(device);
        box->requested_epoch=mx_activity_epoch;
        atomic_store_explicit(&box->state,1,memory_order_release);
        matrix_audio_publish(audio);
        if(device)SDL_UnlockAudioDevice(device);
    }
    int fresh=0;
    if(atomic_load_explicit(&box->state,memory_order_acquire)==3) {
        const MatrixActivitySnapshot *v=&box->value;
        fresh=w->activity_ready && v->frame!=w->activity_frame;
        w->activity_frame=v->frame;w->activity_ready=1;
        if(v->epoch==mx_activity_epoch && !w->drag && !modulation_editing()) {
            w->fixed=v->fixed;w->controls=v->controls;w->legacy=v->legacy;w->array=v->array;
            w->speakers=v->speakers;w->compressor=v->compressor;
        }
        w->live_eq=v->live_eq;w->eq_morph_owned=v->eq_morph_owned;w->sample_rate=v->sample_rate;
        w->inputs=v->inputs;w->outputs=v->outputs;w->input_range=v->input_range;w->output_range=v->output_range;
        w->compressor_gr=v->compressor_gr;w->compressor_key=v->compressor_key;
        int effect=mx_effect_slot();w->effect_gr=effect>=0 && effect<TS_MATRIX_EFFECT_CAPACITY?v->effect_gr[effect]:0;
        if(effect>=TS_MATRIX_EFFECT_CAPACITY){
            w->effect_gr=ts_matrix_effects_reduction(&audio->sister.matrix_effects,effect);
            w->effect_progress=ts_matrix_effects_progress(&audio->sister.matrix_effects,effect);
        }else w->effect_progress=effect>=0?v->effect_progress[effect]:0;
        w->processors=v->processors;w->activity_count=v->activity_count;
        w->activity_program=v->program;w->activity_tracker_gain=v->tracker_gain;
#define MX_COPY(field) memcpy(w->field,v->field,sizeof(w->field))
        MX_COPY(peaks);MX_COPY(sends);MX_COPY(activity);MX_COPY(tracks);MX_COPY(tiles);MX_COPY(playing);
#undef MX_COPY
        memcpy(destinations,v->destinations,sizeof(destinations));
        for(int i=0;i<TS_MOSAIC_EVENTS;++i) {
            int same=w->mosaic && w->mosaic==v->mosaic && w->mosaic->events[i].id==v->card_id[i];
            w->card_source[i]=same?v->card_source[i]:0;w->card_send[i]=same?v->card_send[i]:0;
        }
        atomic_store_explicit(&box->state,0,memory_order_release);
    }
    if(!offline && atomic_load_explicit(&box->state,memory_order_acquire)==0) {
        box->requested_epoch=mx_activity_epoch;
        atomic_store_explicit(&box->state,1,memory_order_release);
    }
    float program=w->activity_program;
    if(w->io_config && (w->io_generation!=audio->audio_health_generation || previous_inputs!=w->inputs)) {
        unsigned offered=ts_audio_range_offered(w->io_config,1);
        w->input_ports=offered?offered:w->inputs;w->io_generation=audio->audio_health_generation;
    }
    mx_rows(pages,bank);
    float release=expf(-(float)SDL_min(elapsed,1000u)/150.f);
    for(int d=0;d<TS_MATRIX_DESTINATIONS;++d) {
        float value=fresh && w->controls.enabled?destinations[d]:0;
        w->receiving[d]=w->controls.enabled?fmaxf(value,w->receiving[d]*release):0;
        if(!mx_destination_available(d) || w->receiving[d]<=.0001f)w->receiving[d]=0;

    }
    for(int line=0;line<MATRIX_VISIBLE;++line) {
        int at=w->scroll+line;float source=0,send=0;MatrixRow row={.kind=-1};
        if(at<w->count) {
            row=w->rows[at];
            if(fresh && w->controls.enabled) {
                if((row.kind==2 || row.kind==4)){if(row.index<TS_MATRIX_ROWS){source=w->peaks[row.index];send=w->sends[row.index];}}
                else if(row.kind==3) {
                    if(mx_card_scene(row)==w->mosaic){source=w->card_source[row.index];send=w->card_send[row.index];}
                }
                else if(row.kind==0){source=w->tracks[row.index].source*program*w->activity_tracker_gain;send=w->tracks[row.index].send*program*w->activity_tracker_gain;}
                else {
                    for(int i=0;i<w->activity_count;++i)if(w->activity[i].tile==row.tile) {
                        source=fmaxf(source,w->activity[i].source);send=fmaxf(send,w->activity[i].send);
                    }
                    for(int i=0;i<TS_TAPEHEAD_ROUTE_ACTIVITY_COUNT;++i)if(w->tiles[i].tile==row.tile) {
                        source=fmaxf(source,w->tiles[i].source*program);send=fmaxf(send,w->tiles[i].send*program);
                    }
                }
            }
            if(w->controls.enabled)for(int i=0;i<MATRIX_VISIBLE;++i)
                if(row.kind==old_rows[i].kind && row.index==old_rows[i].index && row.tile==old_rows[i].tile) {
                    source=fmaxf(source,old_source[i]*release);send=fmaxf(send,old_send[i]*release);break;
                }
        }
        w->activity_rows[line]=row;w->row_source[line]=source>.0001f?source:0;w->row_send[line]=send>.0001f?send:0;
    }
}
static void mx_name(int port);
#include "main_sdl_fx_canvas.inc"
static int matrix_show(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank,int track,int slot)
{
    MatrixWindow *w=&matrix_window;
    w->canvas=1;w->show_sources=track>=0 || slot>=0;w->routing_panel=w->show_sources;
    if(!mx_open_window(device,audio,ui,pages,bank,track,slot))return 0;
    fx_graph_cache.valid=0;fx_view(1,pages,bank);
    if(w->show_sources){ui->config.fx_inspector_hidden=0;fx_fit_selection(1);}
    return 1;
}
#include "main_sdl_sunvox.inc"
static void mx_prepare_surface(MatrixWindow *w)
{
    int width=MATRIX_BASE_W,height=MATRIX_BASE_H;
    if(w->canvas && SDL_GetRendererOutputSize(w->renderer,&width,&height)<0)return;
    if(width==w->pixel_w && height==w->pixel_h)return;
    if(width<1 || height<1 || width>INT_MAX/4 || (size_t)width>SIZE_MAX/sizeof(uint32_t)/(size_t)height)return;
    SDL_Texture *texture=SDL_CreateTexture(w->renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,width,height);
    if(!texture)return;
    uint32_t *pixels=malloc((size_t)width*height*sizeof(*pixels));
    if(!pixels){SDL_DestroyTexture(texture);return;}
    SDL_DestroyTexture(w->texture);free(w->pixels);
    w->texture=texture;w->pixels=pixels;w->pixel_w=width;w->pixel_h=height;w->dirty=1;
}
static void mx_draw_frame(AudioState *audio,TsSamplePages *pages,TsInstrument *bank,const TsUiState *ui)
{
    MatrixWindow *w=&matrix_window;
    mx_prepare_surface(w);
    if(sunvox_editor.node || sunvox_editor.child)svfx_paint(ui);
#ifdef TS_TEST_ROUTING_GRID
    else if(!w->canvas)mx_paint(audio,pages,bank);
#endif
    else fx_paint(audio,pages,bank);
    if(ui->project_save_window_id==w->id) {
        static TsFramebuffer overlay;ts_ui_render_project_save_overlay(&overlay,ui);
        for(int y=0;y<w->pixel_h;++y)for(int x=0;x<w->pixel_w;++x) {
            uint32_t color=overlay.pixels[(size_t)(y*TS_UI_HEIGHT/w->pixel_h)*TS_UI_WIDTH+x*TS_UI_WIDTH/w->pixel_w];
            if(color>>24)w->pixels[(size_t)y*w->pixel_w+x]=color;
        }
    }
    SDL_UpdateTexture(w->texture,NULL,w->pixels,w->pixel_w*4);
    SDL_RenderClear(w->renderer);
    SDL_RenderCopy(w->renderer,w->texture,NULL,NULL);
}
/* Paint only when the captured view changes. Keep polling meters at 20 Hz,
   even after a long idle, so their release uses the poll interval. */
static uint64_t mx_present_count;
static int mx_paint_changed(TsSamplePages *pages,TsInstrument *bank)
{
    static MatrixWindow previous,current;
    static TsSourceRoute routes[MATRIX_CAPACITY];
    MatrixWindow *w=&matrix_window;
    memcpy(&current,w,sizeof(current));
    current.presented=current.polled=0;current.dirty=0;
    current.activity_frame=0;current.activity_ready=0;
    int changed=memcmp(&previous,&current,sizeof(current))!=0;
    memcpy(&previous,&current,sizeof(previous));
    /* Matrix cells can change outside this window without changing its rows. */
    if(!w->canvas)for(int i=0;i<w->count;++i) {
        TsSourceRoute route=mx_route(w->rows[i],pages,bank);
        changed|=memcmp(&routes[i],&route,sizeof(route))!=0;routes[i]=route;
    }
    if(w->canvas && fx_canvas.label_editing) {
        int phase=(SDL_GetTicks()-fx_canvas.text_blink)/500%2;
        changed|=phase!=fx_canvas.text_phase;fx_canvas.text_phase=phase;
    }
    /* Only visible cables carrying sound request animation frames between
       snapshot changes. The usual 20 Hz window poll bounds presentation. */
    if(w->canvas && fx_act_visible())changed=1;
    if(w->canvas && !fx_canvas.meta && w->layout->canvas_flow && fx_flow_visible)changed=1;
    return changed || w->dirty || w->rename>=0;
}
static void matrix_update(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    mx_collect_effects(device,audio);
    fx_properties_paint();
    if(memcmp(&matrix_window.palette,&ui->palette,sizeof(ui->palette))) {matrix_window.palette=ui->palette;matrix_window.dirty=1;}
    MatrixWindow *w=&matrix_window;(void)ui;Uint32 elapsed=SDL_GetTicks()-w->polled;
    if(!w->visible || !window_drawable(w->window) || elapsed<50)return;
    mx_bind_mosaic(ui,pages);
    if(w->canvas)w->filter=0;
    mx_capture_activity(device,audio,pages,bank,elapsed);w->polled=SDL_GetTicks();
    if(w->canvas && fx_canvas.attraction)fx_attraction_poll(device,audio);
    if(w->canvas && fx_canvas.negative)fx_negative_poll(device,audio);
    if(w->canvas)fx_build(pages,bank);
    mx_prepare_surface(w);
    /* Learn changes live outside the Matrix snapshot. Repaint the visible
       SunVox learn overlay at the existing 20 Hz poll rate, including exit. */
    static int previous_sunvox_learn;
    int sunvox_learn=sunvox_editor.child && ui->midi_learn_active;
    if(sunvox_learn || sunvox_learn!=previous_sunvox_learn)w->dirty=1;
    previous_sunvox_learn=sunvox_learn;
    if(!mx_paint_changed(pages,bank) && ui->project_save_window_id!=w->id)return;
    mx_draw_frame(audio,pages,bank,ui);
    SDL_RenderPresent(w->renderer);++mx_present_count;w->presented=SDL_GetTicks();w->dirty=0;
}
static void mx_name(int port)
{
    MatrixWindow *w=&matrix_window;w->rename=port;w->rename_blink_started=SDL_GetTicks();
    snprintf(w->name,sizeof(w->name),"%s",port<TS_MATRIX_INPUTS?w->controls.input_name[port]:w->controls.output_name[port-TS_MATRIX_INPUTS]);
    SDL_StartTextInput();w->dirty=1;
}
static int matrix_event_inner(SDL_Event *e,SDL_Window *main,SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    MatrixWindow *w=&matrix_window;int own=w->window&&event_window_id(e)==w->id;
    if(e->type==SDL_KEYDOWN && e->key.keysym.sym==SDLK_F9 && !(e->key.keysym.mod&(KMOD_CTRL|KMOD_ALT|KMOD_GUI))) {
        if(!e->key.repeat){int canvas=1;
            if(w->visible && w->canvas==canvas){if(canvas)fx_return_mosaic(main,ui);else matrix_hide();}
            else if(w->visible || matrix_show(device,audio,ui,pages,bank,-1,-1)) {
                fx_view(canvas,pages,bank);
                if(canvas && event_window_id(e)==SDL_GetWindowID(main) && ui->mosaic_open)fx_selection_from_mosaic(ui,pages,bank);
            }}
        return 1;
    }
    if(!own && ui->mosaic_open && !ts_ui_foreground_panel_open(ui) && event_window_id(e)==SDL_GetWindowID(main) &&
       e->type==SDL_MOUSEBUTTONDOWN && e->button.button==SDL_BUTTON_LEFT) {
        int x,y;logical_mouse(main,e->button.x,e->button.y,&x,&y);
        if(x>=TS_MOSAIC_FX_X && x<TS_MOSAIC_FX_X+TS_MOSAIC_FX_W && y>=TS_MOSAIC_FX_Y && y<TS_MOSAIC_FX_Y+TS_MOSAIC_FX_H) {
            if(matrix_show(device,audio,ui,pages,bank,-1,-1)){fx_view(1,pages,bank);fx_selection_from_mosaic(ui,pages,bank);}return 1;
        }
    }
    if(!own && ui->master_eq_open && event_window_id(e)==SDL_GetWindowID(main) &&
       e->type==SDL_MOUSEBUTTONDOWN && e->button.button==SDL_BUTTON_LEFT) {
        int x,y;logical_mouse(main,e->button.x,e->button.y,&x,&y);
        if(x>=528 && x<616 && y>=340 && y<365) {
            ui->master_eq_open=0;matrix_show(device,audio,ui,pages,bank,-1,-1);return 1;
        }
    }
    if(!own)return 0;
    if(e->type==SDL_WINDOWEVENT) {
        if(e->window.event==SDL_WINDOWEVENT_CLOSE){if(w->canvas)fx_return_mosaic(main,ui);else matrix_hide();}
        if(e->window.event==SDL_WINDOWEVENT_FOCUS_LOST)fx_cancel_gesture();
        w->dirty=1;return 1;
    }
    if(!w->visible)return 1;
    if(w->canvas && fx_canvas.label_editing)return fx_label_edit_event(e);
    if(w->canvas && fx_canvas.properties)return 1;
    if(sunvox_editor.node || sunvox_editor.child)return svfx_event(e,device,audio,ui,pages,bank);
    if(w->canvas && fx_act_visible() && e->type==SDL_TEXTINPUT)return fx_event(e,main,device,audio,ui,pages,bank,0,0,0);
    if(w->canvas && (fx_modal() || fx_canvas.confirm_clear || fx_canvas.confirm_delete || fx_canvas.popup) && (e->type==SDL_KEYDOWN || e->type==SDL_KEYUP))return fx_event(e,main,device,audio,ui,pages,bank,0,0,0);
    if(w->rename>=0) {
        if(e->type==SDL_TEXTINPUT || (e->type==SDL_KEYDOWN && e->key.keysym.sym==SDLK_BACKSPACE))
            w->rename_blink_started=SDL_GetTicks();
        if(e->type==SDL_TEXTINPUT)for(const char *s=e->text.text;*s;++s) {
            size_t n=strlen(w->name);if(n+1<TS_MATRIX_NAME && *s>=32 && *s<=126 && *s!='='){w->name[n]=*s;w->name[n+1]=0;}
        }
        if(e->type==SDL_KEYDOWN) {
            if(e->key.keysym.sym==SDLK_BACKSPACE){size_t n=strlen(w->name);if(n)w->name[n-1]=0;}
            if(e->key.keysym.sym==SDLK_RETURN) {
                snprintf(w->rename<TS_MATRIX_INPUTS?w->controls.input_name[w->rename]:w->controls.output_name[w->rename-TS_MATRIX_INPUTS],TS_MATRIX_NAME,"%s",w->name);
                mx_commit_controls(device,audio,ui);w->rename=-1;SDL_StopTextInput();
            } else if(e->key.keysym.sym==SDLK_ESCAPE){w->rename=-1;SDL_StopTextInput();}
        }
        w->dirty=1;return 1;
    }
    if(e->type==SDL_KEYDOWN && (e->key.keysym.mod&KMOD_CTRL) && (e->key.keysym.sym==SDLK_z || e->key.keysym.sym==SDLK_y)) {
        if(!e->key.repeat)mx_undo(device,audio,ui,pages,bank,e->key.keysym.sym==SDLK_y || (e->key.keysym.mod&KMOD_SHIFT));return 1;
    }
    if(!w->canvas && mx_layout_key(e)) {
        if(e->type==SDL_KEYDOWN && !w->drag)mx_layout_move(e->key.keysym.sym,pages,bank);
        return 1;
    }
    if(w->canvas && (e->type==SDL_KEYDOWN || e->type==SDL_KEYUP))return fx_event(e,main,device,audio,ui,pages,bank,0,0,0);
    if(mosaic_transport_shortcut(e)) {
        if(!w->drag && !w->effect_menu && !w->effect_open && !w->compressor_open)
            mosaic_transport_key(e,device,audio,ui);
        return 1;
    }
    if((e->type==SDL_KEYDOWN || e->type==SDL_KEYUP) && e->key.keysym.sym==SDLK_BACKSPACE)return 1;
    if(e->type==SDL_KEYDOWN && e->key.keysym.sym==SDLK_ESCAPE){
        if(w->effect_menu || w->effect_open){w->effect_menu=0;w->effect_open=0;w->drag=0;w->dirty=1;}else matrix_hide();return 1;
    }
    if(e->type==SDL_KEYDOWN || e->type==SDL_KEYUP){if(e->key.keysym.sym!=SDLK_F10)e->key.windowID=SDL_GetWindowID(main);return 0;}
    int x,y,rx,ry,ww,hh;SDL_GetWindowSize(w->window,&ww,&hh);
    if(e->type==SDL_MOUSEBUTTONDOWN || e->type==SDL_MOUSEBUTTONUP){rx=e->button.x;ry=e->button.y;}
    else if(e->type==SDL_MOUSEMOTION){rx=e->motion.x;ry=e->motion.y;}
    else if(e->type==SDL_MOUSEWHEEL)wheel_event_mouse(e,&rx,&ry);else return 1;
    x=rx*MATRIX_W/SDL_max(1,ww);y=ry*MATRIX_H/SDL_max(1,hh);if(e->type!=SDL_MOUSEMOTION || w->drag)w->dirty=1;
    int wheel=e->type==SDL_MOUSEWHEEL?wheel_event_detents(e,0):0;
#ifndef TS_TEST_ROUTING_GRID
    return fx_event(e,main,device,audio,ui,pages,bank,x,y,wheel);
#else
    if(w->canvas)return fx_event(e,main,device,audio,ui,pages,bank,x,y,wheel);
    int fine=(SDL_GetModState()&KMOD_SHIFT)!=0;
    if(e->type==SDL_MOUSEBUTTONUP){w->drag=0;return 1;}
    int click=e->type==SDL_MOUSEBUTTONDOWN,left=click&&e->button.button==SDL_BUTTON_LEFT,middle=click&&e->button.button==SDL_BUTTON_MIDDLE;
    if(click)w->layout_focus=0;
    if(left && y>=53 && y<81 && x>=22 && x<226){fx_view(1,pages,bank);return 1;}
    if(left && y>=53 && y<81 && x>=626 && x<830){spatial_show(device,audio,ui);return 1;}
    if(left && y>=53 && y<81 && x>=838 && x<1042){speakers_show(audio,ui);return 1;}
    if(left && y>=53 && y<81 && x>=1050 && x<1254){w->effect_menu=!w->effect_menu;w->effect_open=0;w->compressor_open=0;w->drag=0;return 1;}
    if((w->effect_menu || w->effect_open) && (y>=692 || w->drag>=20)) {
        mx_effect_event(e,device,audio,ui,pages,bank,x,y,wheel);return 1;
    }
    if(left && x>=22 && x<250 && y>=128 && y<156) {
        if(mx_editable()){int split=w->layout->canvas_split;ts_matrix_layout_default(w->layout);w->layout->canvas_split=split;w->column=0;w->scroll=0;mx_rows(pages,bank);
            snprintf(w->status,sizeof(w->status),"DEFAULT LAYOUT RESTORED. ROUTING UNCHANGED. CTRL+Z TO UNDO.");}
        return 1;
    }
    if(left && y>=20 && y<48) {
        if(x>=300 && x<486){mx_undo(device,audio,ui,pages,bank,x>=396);return 1;}
        if(x>=492 && x<600){mx_ab(device,audio,ui,pages,bank);return 1;}
        if(x>=606 && x<738){mx_restore(device,audio,ui,pages,bank);return 1;}
        if(x>=750 && x<902){mx_reset_routes(device,audio,ui,pages,bank,0);return 1;}
        if(x>=1166 && x<1254){w->compressor_open=!w->compressor_open;w->effect_open=0;w->effect_menu=0;w->drag=0;if(w->compressor_open)mx_reveal_column(TS_MATRIX_SIDECHAIN);return 1;}
        if(x>=914 && x<1154){mx_reset_routes(device,audio,ui,pages,bank,1);return 1;}
    }
    if(left && y>=88 && y<116) {
        int f=x>=22 && x<682?(x-22)/110:-1;
        if(f>=0){w->selection_count=0;w->filter=f;w->scroll=0;mx_rows(pages,bank);return 1;}
        if(x>=690 && x<864) {
            mx_activate(device,audio,ui,pages,bank);return 1;
        }
        if(x>=876 && x<1050){ts_matrix_cut_feedback(&w->controls);mx_commit_controls(device,audio,ui);return 1;}
        if(x>=1062){if(w->controls.feedback)ts_matrix_cut_feedback(&w->controls);else w->controls.feedback=1;mx_commit_controls(device,audio,ui);return 1;}
    }
    if(click && y>=128 && y<MATRIX_Y && x>=MATRIX_X && x<MATRIX_X+MATRIX_COLS*MATRIX_CW) {
        int d=mx_column((x-MATRIX_X)/MATRIX_CW+w->column);
        if(d>=0){w->layout_focus=2;w->destination=d;w->status[0]=0;if(left && (SDL_GetModState()&KMOD_CTRL) && w->selection_count>1)mx_toggle(device,audio,ui,pages,bank);if(middle && ts_matrix_is_output(d))mx_name(TS_MATRIX_INPUTS+ts_matrix_output_pair(d));}return 1;
    }
    int at=(y-MATRIX_Y)/MATRIX_RH+w->scroll;
    if(y>=MATRIX_Y && y<MATRIX_Y+MATRIX_RH*MATRIX_VISIBLE && x>=20 && x<MATRIX_X+MATRIX_COLS*MATRIX_CW) {
        if(e->type==SDL_MOUSEWHEEL) {
            if((SDL_GetModState()&KMOD_CTRL) && x>=MATRIX_X && at<w->count) {
                if(!mx_chosen(at))mx_select(at,0);w->selected=at;w->destination=mx_column((x-MATRIX_X)/MATRIX_CW+w->column);
                if(w->destination<0)return 1;
                TsSourceRoute r=mx_display_route(mx_route(w->rows[at],pages,bank));int g=r.matrix_gain[w->destination];
                if(g && wheel)mx_gain(device,audio,ui,pages,bank,(int)lrintf(fminf(2000.f,g*powf(10,wheel*(fine?.005f:.05f)))));
            } else w->scroll=SDL_max(0,SDL_min(w->count-MATRIX_VISIBLE,w->scroll-wheel*3));return 1;
        }
        if(click && at<w->count) {
            if(x<MATRIX_X)mx_select(at,SDL_GetModState());else if(!mx_chosen(at))mx_select(at,0);
            w->selected=at;w->status[0]=0;MatrixRow row=w->rows[at];
            if(x<MATRIX_X) {w->layout_focus=1;
                if(left){w->effect_menu=0;w->effect_open=row.kind==4?(uint32_t)row.tile:0;if(row.kind==4)w->compressor_open=0;}
                if(left && (row.kind==2 || row.kind==4) && row.index==TS_MATRIX_COMPRESSOR){w->compressor_open=1;mx_reveal_column(TS_MATRIX_SIDECHAIN);}if(middle && (row.kind==2 || row.kind==4) && ts_matrix_input_pair(row.index)>=0)mx_name(ts_matrix_input_pair(row.index));}
            else {int d=mx_column((x-MATRIX_X)/MATRIX_CW+w->column);if(d>=0){w->destination=d;TsSourceRoute r=mx_display_route(mx_route(row,pages,bank));if(left)mx_toggle(device,audio,ui,pages,bank);}}
        }return 1;
    }
    if(left && y>=653 && y<683 && x>=1062){w->column=SDL_max(0,SDL_min(w->column_count-MATRIX_COLS,w->column+(x<1152?-1:1)));return 1;}
    if(w->compressor_open && (y>=692 || w->drag>=10)) {
        mx_compressor_event(e,device,audio,ui,x,y,wheel);return 1;
    }
    if(w->selected<0 || w->selected>=w->count)return 1;
    MatrixRow row=w->rows[w->selected];TsSourceRoute raw=mx_route(row,pages,bank),r=mx_display_route(raw);
    if(left && row.kind==0 && x>=32 && x<202 && y>=762 && y<790) {
        mx_return_bus(device,audio,ui,pages,bank,0);return 1;
    }
    if(left && x>=1070 && y>=731 && y<759) {
        if(row.kind==2 && row.index==TS_MATRIX_MAIN) {
            if(!mx_editable())return 1;
            if(!w->controls.enabled){snprintf(w->status,sizeof(w->status),"USE MATRIX FIRST. SAVED LEGACY ROUTING KEEPS ITS PROGRAM CLAMP.");return 1;}
            if(x>=1150 && x<1156)return 1;
            int headroom=x<1150?TS_MATRIX_HEADROOM_CLIP:TS_MATRIX_HEADROOM_FLOAT;
            if(ts_matrix_main_clip(&w->controls)==(headroom==TS_MATRIX_HEADROOM_CLIP))return 1;
            w->controls.main_headroom=headroom;
            mx_commit_controls(device,audio,ui);
            if(w->controls.main_headroom!=headroom)return 1;
            snprintf(w->status,sizeof(w->status),ts_matrix_main_clip(&w->controls)?
                "MAIN MIX EARLY CLIP: ON (LEGACY SOUND). CTRL+Z TO UNDO.":
                "MAIN MIX EARLY CLIP: OFF (FLOAT HEADROOM). FINAL OUTPUT SAFETY REMAINS. CTRL+Z TO UNDO.");
            return 1;
        }
        if((row.kind==2 || row.kind==4) && row.index==TS_MATRIX_BOARD) {
            if(!mx_editable() || !w->controls.enabled)return 1;
            int was_insert=w->controls.board_insert || (w->controls.serial_mask&(1u<<TS_MATRIX_BOARD));
            w->controls.serial_mask&=~(1u<<TS_MATRIX_BOARD);
            w->controls.board_insert=!was_insert;
            /* An imported full-signal board begins its mode fade at full. */
            if(was_insert && (audio->sister.matrix.controls.serial_mask&(1u<<TS_MATRIX_BOARD))) {
                if(device)SDL_LockAudioDevice(device);
                audio->sister.matrix.board_insert_current=1;
                if(device)SDL_UnlockAudioDevice(device);
            }
            mx_commit_controls(device,audio,ui);mx_rows(pages,bank);
            snprintf(w->status,sizeof(w->status),w->controls.board_insert?
                "PEDALBOARD INSERT: FULL SIGNAL. FOR TRANSIENT CUTS, ROUTE THE SOURCE THROUGH PEDALS WITHOUT A PARALLEL DRY ROUTE.":
                "PEDALBOARD SEND: WET RETURN. THE SOURCE'S DIRECT ROUTE SUPPLIES THE DRY SIGNAL.");
            return 1;
        }
        if(row.kind==3 || row.kind==1)mx_return_bus(device,audio,ui,pages,bank,row.kind);
        else if(mx_legacy_direct(raw)){mx_commit_route(device,audio,ui,pages,bank,(TsSourceRoute){0});return 1;}
        else if(row.kind==0) {if(raw.mode==TS_SOURCE_INHERIT)raw=(TsSourceRoute){0};else raw.mode=TS_SOURCE_INHERIT;mx_commit_route(device,audio,ui,pages,bank,raw);}
        else if((row.kind==2 || row.kind==4) && ts_matrix_input_pair(row.index)>=0)mx_name(ts_matrix_input_pair(row.index));
        else if(ts_matrix_is_output(w->destination))mx_name(TS_MATRIX_INPUTS+ts_matrix_output_pair(w->destination));
        else snprintf(w->status,sizeof(w->status),"SELECT AN INPUT ROW OR OUTPUT COLUMN TO NAME ITS HARDWARE.");return 1;
    }
    if(left && x>=1070 && y>=762 && y<790 && raw.mode!=TS_SOURCE_INHERIT && !mx_legacy_direct(raw) && w->controls.enabled) {
        if(mx_uses_bus(row,raw))r=raw;
        r.width=r.width==-100?0:-100;mx_commit_route(device,audio,ui,pages,bank,r);return 1;
    }
    if(y>=730 && y<760) {
        int level=x>=32 && x<=552,pan=x>=588 && x<=1044;
        if(e->type==SDL_MOUSEWHEEL && (level || pan)) {
            if(wheel && level) {
                int g=r.matrix_gain[w->destination];
                if(g || wheel>0)mx_gain(device,audio,ui,pages,bank,g?
                    (int)lrintf(fminf(2000.f,g*powf(10,wheel*(fine?.005f:.05f)))):1000);
            } else if(wheel && raw.mode!=TS_SOURCE_INHERIT && !mx_legacy_direct(raw) && w->controls.enabled) {
                mx_bulk(device,audio,ui,pages,bank,SDL_clamp(r.pan+wheel*(fine?1:5),-100,100),1);
            }
            return 1;
        }
        if(click && e->button.button==SDL_BUTTON_RIGHT && (level || pan)) {
            w->drag=0;
            if(level)mx_gain(device,audio,ui,pages,bank,1000);
            else if(raw.mode!=TS_SOURCE_INHERIT && !mx_legacy_direct(raw) && w->controls.enabled) {
                mx_bulk(device,audio,ui,pages,bank,0,1);
            }
            return 1;
        }
        if(left && x>=252 && x<=552)w->drag=1;
        if(left && x>=784 && x<=1044)w->drag=2;
    }
    if(w->drag && (click || e->type==SDL_MOUSEMOTION)) {
        if(w->drag==1)mx_gain(device,audio,ui,pages,bank,(x-252)*2000/300);
        else if(raw.mode!=TS_SOURCE_INHERIT && !mx_legacy_direct(raw) && w->controls.enabled) {
            r.pan=SDL_max(-100,SDL_min(100,(x-914)*100/130));
            mx_bulk(device,audio,ui,pages,bank,r.pan,1);
        }
    }
    return 1;
#endif
}
#include "main_sdl_fx_canvas_divider.inc"
/* One pointer gesture is one transaction. Unchanged clicks never enter history. */
static int matrix_event(SDL_Event *e,SDL_Window *main,SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    MatrixWindow *w=&matrix_window;
    mx_bind_mosaic(ui,pages);
    w->meters=&audio->sister.matrix_effects;w->io_config=&ui->config;
    w->layout=&audio->sister.matrix_layout;
    /* A global F9 must not be swallowed by the canvas properties popup. */
    if(e->type==SDL_KEYDOWN && e->key.keysym.sym==SDLK_F9 &&
       !(e->key.keysym.mod&(KMOD_CTRL|KMOD_ALT|KMOD_GUI)))
        return matrix_event_inner(e,main,device,audio,ui,pages,bank);
    if(fx_divider_event(e,&ui->config))return 1;
    int properties=fx_properties_owns(e);
    int own=w->visible && (event_window_id(e)==w->id || properties);
    if(own && !properties && e->type!=SDL_MOUSEMOTION)w->dirty=1;
    int edit=properties?(fx_canvas.properties && fx_properties_apply_event(e)):own && ((w->canvas && fx_canvas.confirm_delete && e->type==SDL_KEYDOWN) || (w->canvas && fx_canvas.label_editing && e->type==SDL_KEYDOWN && (e->key.keysym.sym==SDLK_RETURN || e->key.keysym.sym==SDLK_KP_ENTER)) || (w->canvas && fx_canvas.popup && e->type==SDL_KEYDOWN && (e->key.keysym.sym==SDLK_RETURN || e->key.keysym.sym==SDLK_KP_ENTER)) || ((sunvox_editor.node || sunvox_editor.child) && (e->type==SDL_DROPFILE || (e->type==SDL_KEYDOWN && e->key.keysym.sym==SDLK_RETURN))) || e->type==SDL_MOUSEBUTTONDOWN || e->type==SDL_MOUSEWHEEL ||
        (w->canvas && e->type==SDL_KEYDOWN && !mosaic_transport_shortcut(e) && (fx_canvas_key(e->key.keysym.sym) || fx_arrange_or_consolidate_key(e->key.keysym.sym,e->key.keysym.mod) || ((e->key.keysym.mod&KMOD_CTRL) && e->key.keysym.sym==SDLK_v))) ||
        (w->rename>=0 && e->type==SDL_KEYDOWN && e->key.keysym.sym==SDLK_RETURN) ||
        (w->rename<0 && e->type==SDL_KEYDOWN && mx_layout_key(e)));
    if(edit || w->drag)++mx_activity_epoch;
    if(edit && !w->pending){mx_original(device,audio,pages,bank);w->pending=mx_snapshot(device,audio,pages,bank);}
    w->history_skip=0;
    if(edit && !w->pending){snprintf(w->status,sizeof(w->status),"EDIT NOT APPLIED: CANNOT ALLOCATE UNDO SNAPSHOT.");return 1;}
    int original=w->original_active;
    int object_properties=properties && edit && !fx_canvas.properties_flow_tab;
    if(object_properties){if(device)SDL_LockAudioDevice(device);
        for(int c=0;c<mx_scene_count();++c){TsMosaic *m=mx_scene_at(c);int found=0;
            for(int i=0;i<fx_canvas.properties_count;++i)found|=fx_canvas.properties_rows[i].kind==3 && mx_card_scene(fx_canvas.properties_rows[i])==m;
            if(found)ts_mosaic_checkpoint(m);}}
    int result=properties?fx_properties_event(e):matrix_event_inner(e,main,device,audio,ui,pages,bank);
    if(object_properties && device)SDL_UnlockAudioDevice(device);
    if(w->pending && (!w->drag || (e->type==SDL_MOUSEBUTTONUP && !fx_modal()))) {
        MatrixSnapshot *after=mx_snapshot(device,audio,pages,bank);
        if(!after && !w->history_skip) {
            mx_apply(w->pending,device,audio,ui,pages,bank);w->history_skip=1;
            snprintf(w->status,sizeof(w->status),"EDIT NOT APPLIED: CANNOT ALLOCATE UNDO SNAPSHOT.");
        }
        if(original && !w->history_skip && after && !mx_equal(w->pending,after)) {
            mx_apply(w->pending,device,audio,ui,pages,bank);w->history_skip=1;
            snprintf(w->status,sizeof(w->status),"AUDITIONING ORIGINAL. SELECT EDITED BEFORE MAKING CHANGES.");
        }
        if(!w->history_skip && after && !mx_equal(w->pending,after))mx_push(w->pending);
        else free(w->pending);
        free(after);w->pending=NULL;
    }
    return result;
}
#undef MX_BG
#undef MX_PANEL
#undef MX_TEXT
#undef MX_DIM
#undef MX_GREEN
#undef MX_YELLOW
