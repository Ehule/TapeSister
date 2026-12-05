static int gallery_pressed(const TsUiState *ui,TsUiRect r)
{
    return ui->gallery_press_view==ts_ui_gallery_view(ui) &&
        ts_ui_rect_contains(r,ui->gallery_press_x,ui->gallery_press_y);
}
static uint32_t gallery_press_color(void)
{return ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_DATA2,RGB(129,206,200));}
static void gallery_press_button(TsFramebuffer *fb,const TsUiState *ui,int x,int y,int w,int h,const char *label,int active)
{
    if(!gallery_pressed(ui,(TsUiRect){x,y,w,h})){
        mosaic_button_height(fb,x,y,w,h,label,active);return;
    }
    uint32_t fill=gallery_press_color();
    uint32_t ink=(((fill>>16)&255)*299+((fill>>8)&255)*587+(fill&255)*114)>140000?RGB(18,15,23):RGB(255,255,255);
    rect(fb,x,y,w,h,fill);
    text(fb,x+(w-(int)strlen(label)*6)/2,y+(h-7)/2,label,ink,1);
}
static void gallery_full_button(TsFramebuffer *fb,const TsUiState *ui,int x,int y,int w,const char *label,int active)
{gallery_press_button(fb,ui,x,y,w,24,label,active);}
#include "ts_gallery_sequence_ui.inc"
static void mosaic_gallery_button(TsFramebuffer *fb,const TsUiState *ui,int action,const char *label,int active)
{
    TsUiRect r=ts_ui_gallery_action(action);
    gallery_press_button(fb,ui,r.x,r.y,r.w,r.h,label,active);
}
static void mosaic_gallery_overlay(TsFramebuffer *fb,const TsUiState *ui)
{
    if(!ui->mosaic_gallery_open)return;
    if(ui->gallery_sequence_open){gallery_sequence_overlay(fb,ui);return;}
    uint32_t panel=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_PANEL,RGB(31,28,38));
    uint32_t edge=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_EDGE,RGB(64,54,70));
    uint32_t ink=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_TEXT,RGB(224,214,233));
    uint32_t accent=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_DATA2,RGB(129,206,200));
    uint32_t dim=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_DIM,RGB(160,149,172));
    for(int i=0;i<TS_UI_WIDTH*TS_UI_HEIGHT;++i)fb->pixels[i]=mosaic_mix_color(fb->pixels[i],panel,.7f);
    rect(fb,114,72,512,322,edge);rect(fb,116,74,508,318,panel);
    char line[128];
    if(ui->mosaic_canvas_import_count)snprintf(line,sizeof(line),"IMPORT CANVAS / %02d FOUND",ui->mosaic_canvas_import_count);
    else if(ui->mosaic_gallery_fading)snprintf(line,sizeof(line),"GALLERY / %02d / FADE %.0f%%",ui->mosaic_gallery_count,ui->mosaic_gallery_progress*100);
    else snprintf(line,sizeof(line),"GALLERY / %02d CANVASES",ui->mosaic_gallery_count);
    text(fb,128,85,line,ink,1);
    if(!ui->mosaic_canvas_import_count){mosaic_gallery_button(fb,ui,TS_GALLERY_IMPORT,"IMPORT",0);mosaic_gallery_button(fb,ui,TS_GALLERY_EXPORT,"EXPORT",0);}
    else text(fb,482,85,"CHOOSE ONE",accent,1);
    int count=ui->mosaic_canvas_import_count?ui->mosaic_canvas_import_count:ui->mosaic_gallery_count;
    for(int i=0;i<count;++i) {
        int x=126+(i/8)*244,y=105+(i%8)*20;
        int selected=i==(ui->mosaic_canvas_import_count?ui->mosaic_canvas_import_selected:ui->mosaic_gallery_selected),active=!ui->mosaic_canvas_import_count && i==ui->mosaic_gallery_active;
        rect(fb,x,y,236,18,gallery_pressed(ui,(TsUiRect){x,y,ui->mosaic_canvas_import_count?236:212,18})?mosaic_mix_color(panel,accent,.45f):selected?edge:panel);
        snprintf(line,sizeof(line),"%02d %.28s%s",i+1,ui->mosaic_canvas_import_count?ui->mosaic_canvas_import_names[i]:ui->mosaic_gallery_names[i],active?" *":"");
        text(fb,x+4,y+5,line,active?accent:ink,1);
        if(!ui->mosaic_canvas_import_count)gallery_press_button(fb,ui,x+212,y+1,24,16,"FX",0);
    }
    if(ui->mosaic_canvas_import_count) {
        gallery_full_button(fb,ui,128,273,147,"ADD TO END",!ui->mosaic_canvas_import_replace);
        int target=ui->mosaic_gallery_selected;
        snprintf(line,sizeof(line),"REPLACE %02d: %.32s",target+1,target>=0 && target<ui->mosaic_gallery_count?ui->mosaic_gallery_names[target]:"UNAVAILABLE");
        gallery_full_button(fb,ui,282,273,316,line,ui->mosaic_canvas_import_replace);
        text(fb,128,304,"AUDIO + PATTERNS + LINKED FX / KEEPS DESTINATION MASTER",dim,1);
        mosaic_gallery_button(fb,ui,TS_GALLERY_ENTER,ui->file_busy?"WAIT":ui->mosaic_canvas_import_confirm?"CONFIRM":"IMPORT",ui->mosaic_canvas_import_confirm);mosaic_gallery_button(fb,ui,TS_GALLERY_CLOSE,"CANCEL",0);
        snprintf(line,sizeof(line),"%.78s",ui->mosaic_gallery_status);text(fb,128,380,line,dim,1);return;
    }
    int selected=ui->mosaic_gallery_selected;
    if(selected<0 || selected>=ui->mosaic_gallery_count)selected=0;
    const char *modes[]={"START","RESUME","AT MARKER"};
    int entry=ui->mosaic_gallery_entry[selected];if(entry<0 || entry>2)entry=0;
    snprintf(line,sizeof(line),"ENTRY: %s",modes[entry]);gallery_full_button(fb,ui,128,273,147,line,entry!=0);
    snprintf(line,sizeof(line),"MARKER %02d %s",ui->mosaic_gallery_marker[selected]+1,ui->mosaic_gallery_marker_valid[selected]?"SET":"EMPTY");
    gallery_full_button(fb,ui,282,273,143,line,entry==2);
    snprintf(line,sizeof(line),"-  FADE %.2fS  +",ui->mosaic_gallery_fade);gallery_full_button(fb,ui,438,273,160,line,ui->mosaic_gallery_fading);
    if(ui->mosaic_gallery_rename) {
        rect(fb,128,300,470,16,edge);snprintf(line,sizeof(line),"NAME: %.47s%s",ui->mosaic_gallery_name,ui->text_cursor_visible?"_":"");text(fb,132,304,line,accent,1);
    } else text(fb,128,304,"UP/DOWN SELECT / ENTER SWITCH / WHEEL MARKER OR FADE",dim,1);
    mosaic_gallery_button(fb,ui,TS_GALLERY_NEW,"NEW",0);mosaic_gallery_button(fb,ui,TS_GALLERY_RENAME,"RENAME",ui->mosaic_gallery_rename);
    mosaic_gallery_button(fb,ui,TS_GALLERY_DELETE,ui->mosaic_gallery_delete?"CONFIRM":"DELETE",ui->mosaic_gallery_delete);
    mosaic_gallery_button(fb,ui,TS_GALLERY_ENTER,selected==ui->mosaic_gallery_active?"ACTIVE":"ENTER",selected==ui->mosaic_gallery_active);
    mosaic_gallery_button(fb,ui,TS_GALLERY_CLOSE,"CLOSE",0);
    if(!ui->mosaic_gallery_rename) {
        gallery_press_button(fb,ui,312,319,66,16,"PIN LIST",ui->mosaic_gallery_pinned);
        gallery_press_button(fb,ui,388,319,84,16,"FOCUS FX",0);
    }
    if(!ui->mosaic_gallery_rename) {
        mosaic_gallery_button(fb,ui,TS_GALLERY_EARLIER,"MOVE EARLIER",0);mosaic_gallery_button(fb,ui,TS_GALLERY_LATER,"MOVE LATER",0);
        gallery_full_button(fb,ui,438,349,160,"SEQUENCER",ui->gallery_player.running);
    }
    snprintf(line,sizeof(line),"%.78s",ui->mosaic_gallery_rename?"CTRL+A REPLACE / ENTER APPLY / ESC CANCEL":ui->mosaic_gallery_status);
    text(fb,128,380,line,dim,1);
}

void ts_ui_render_gallery(TsFramebuffer *fb,const TsUiState *ui)
{
    const TsPalette *previous=render_palette;render_palette=&ui->palette;
    memset(fb->pixels,0,sizeof(fb->pixels));mosaic_gallery_overlay(fb,ui);render_palette=previous;
}
