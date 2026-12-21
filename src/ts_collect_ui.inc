/* The picker holds just one page of display strings. No disk I/O on paint. */
static void collect_panel_draw(TsFramebuffer *fb,const TsUiState *ui,
    uint32_t panel,uint32_t ink,uint32_t dim,uint32_t teal,uint32_t plum,uint32_t gold)
{
    const TsGallerySetsUi *s=&ui->gallery_sets;
    const TsCollectUi *p=&s->collect;
    static const char *const names[]={"KEEP ORIGINALS","SCORES","EVOLUTION","INSTRUMENTS"};
    static const char *const notes[]={
        "SELECT ORIGINAL KEEP WAVS / SAMPLE TILES ARE ALREADY IN THE PROJECT",
        "SAVED COUNTERWEIGHT MOVES / SAME-NAME WAV TRAVELS WITH THE SCORE",
        "CHOOSE A GENERATION / BOTH PARENTS AND THEIR ANCESTORS FOLLOW",
        "SAVED INSTRUMENTS ONLY / USE F11 AND SAVE NEW TO INCLUDE YOUR LATEST EDITS"};
    char label[104];
    gallery_full_button(fb,ui,16,16,82,"< SETS",0);
    text(fb,114,21,"COLLECT",ink,2);
    snprintf(label,sizeof label,"%.47s",s->active);text(fb,225,24,label,teal,1);
    for(int i=0;i<4;i++)gallery_full_button(fb,ui,16+i*152,52,146,names[i],p->tab==i);
    text(fb,18,85,notes[p->tab],dim,1);
    for(int i=0;i<TS_COLLECT_ROWS;i++){
        int y=102+27*i;
        if(!p->row[i][0]){rect(fb,16,y,602,24,panel);continue;}
        snprintf(label,sizeof label,"%s   %.87s",p->selected[i]?"[X]":"[ ]",p->row[i]);
        gallery_full_button(fb,ui,16,y,602,label,p->selected[i]);
    }
    if(!p->count)text(fb,34,158,"NO SAVED ITEMS HERE / THIS CATEGORY IS OPTIONAL",dim,1);
    gallery_full_button(fb,ui,16,296,36,"<",0);
    gallery_full_button(fb,ui,58,296,36,">",0);
    snprintf(label,sizeof label,"%d / %d   %d SELECTED",p->page+1,
             ((p->count?p->count:1)-1)/TS_COLLECT_ROWS+1,p->chosen);
    text(fb,104,304,label,plum,1);
    gallery_full_button(fb,ui,260,296,122,"CLEAR TAB",0);
    gallery_full_button(fb,ui,388,296,230,"CHOOSE FOLDER...",1);
    text(fb,18,333,"INCLUDES THIS SET, ITS CANVASES, VISUAL MEDIA, ALL SAMPLE BANKS AND ROUTING",teal,1);
    snprintf(label,sizeof label,"%.98s",ui->mosaic_gallery_status);
    text(fb,18,351,label,gold,1);
    text(fb,18,370,p->local?"BROWSING SET LIBRARIES / WHEEL FOR MORE / ESC BACK":
         "CLICK ITEMS TO INCLUDE / WHEEL FOR MORE / ESC BACK",dim,1);
}
