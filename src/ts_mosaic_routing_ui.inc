static void mosaic_routing_render(TsFramebuffer *fb,const TsUiState *ui)
{
    if(!ui->mosaic_route_id || ui->mosaic_route_epoch!=ui->mosaic->epoch)return;
    const TsMosaicEvent *e=ts_mosaic_find(ui->mosaic,ui->mosaic_route_id);if(!e)return;
    const TsMosaicRouting *r=&ui->mosaic_route_draft;
    const uint32_t bg=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_PANEL,RGB(31,28,38));
    const uint32_t edge=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_EDGE,RGB(74,70,82));
    const uint32_t ink=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_TEXT,RGB(224,214,233));
    const uint32_t in=mosaic_color(0),out=mosaic_color(1);
    char label[96],destination[40];
    int blank=!ts_mosaic_input_patched(e);
    int dry=blank?(ui->config.matrix.enabled && ui->mosaic_route_dry):ts_mosaic_input_dry(e);
    rect(fb,84,29,478,347,RGB(8,8,12));rect(fb,80,25,478,347,edge);rect(fb,82,27,474,343,bg);
    text(fb,100,36,"TIMELINE ROUTING",in,1);
    snprintf(label,sizeof(label),"%.24s  /  %.23s",e->name,dry?"DRY TO MAIN":mosaic_input_destination(ui,e,destination,sizeof(destination)));
    text(fb,239,36,label,ink,1);
    const TsMosaicEvent *feed=ts_mosaic_find(ui->mosaic,r->donor);
    if(r->donor){
        if(ts_mosaic_can_feed(feed))snprintf(label,sizeof(label),"SOURCE  /  #%llu  %.28s",(unsigned long long)feed->id,feed->name);
        else snprintf(label,sizeof(label),"MISSING SOURCE  /  CHOOSE AN AUDIO CARD");
        text(fb,100,51,label,out,1);
        mosaic_button_height(fb,469,42,34,20,"<",0);mosaic_button_height(fb,507,42,34,20,">",0);
    }else text(fb,100,51,r->group?"MATCH GROUP NUMBERS TO FADE BETWEEN DIFFERENT SOURCES":
        "AUTO GROUP  /  CROSSFADE COPIES OF THE SAME SOURCE",ink,1);
    text(fb,100,78,"GROUP",ink,1);mosaic_button(fb,149,70,30,"-",0,0);
    if(r->group)snprintf(label,sizeof(label),"G%02u",r->group);else snprintf(label,sizeof(label),"AUTO");
    text(fb,198,78,label,in,1);mosaic_button(fb,240,70,30,"+",0,0);
    if(dry)text(fb,354,78,"DIRECT / NO EFFECT RETURN",in,1);
    else{
        mosaic_button(fb,329,70,101,"PRE FX",!r->post,0);
        mosaic_button(fb,437,70,104,"POST FX",r->post,0);
    }
    static const char *names[]={"LINEAR","EQUAL POWER","EXPONENTIAL","S CURVE","DRAW"};
    for(int i=0;i<=TS_FADE_DRAW;++i)
        mosaic_button_height(fb,TS_ROUTE_CURVE_X+i*TS_ROUTE_CURVE_STEP,TS_ROUTE_CURVE_Y,85,22,names[i],i==r->curve);
    text(fb,112,134,"OUTGOING",out,1);text(fb,274,134,"OVERLAP TIME",ink,1);text(fb,479,134,"INCOMING",in,1);
    int x=TS_ROUTE_DRAW_X,y=TS_ROUTE_DRAW_Y,w=TS_ROUTE_DRAW_W,h=TS_ROUTE_DRAW_H;
    rect(fb,x,y,w+1,h+1,mosaic_mix_color(bg,RGB(0,0,0),.38f));
    for(int i=0;i<=8;++i)rect(fb,x+i*w/8,y,1,h+1,edge);
    for(int i=0;i<=4;++i)rect(fb,x,y+i*h/4,w+1,1,edge);
    int last[2]={0,h};
    for(int j=0;j<=w;++j){
        float a,b;ts_mosaic_fade_pair(r,(float)j/w,&a,&b);
        int row[2]={(int)((1-b)*h+.5f),(int)((1-a)*h+.5f)};
        for(int k=0;k<2;++k){
            int top=row[k]<last[k]?row[k]:last[k];
            rect(fb,x+j,y+top,1,2+abs(row[k]-last[k]),k?in:out);last[k]=row[k];
        }
    }
    text(fb,100,288,"DRAG TO DRAW THE INCOMING GAIN  /  THE OTHER SIDE FOLLOWS",in,1);
    int fallback=!dry && r->post && !ts_mosaic_post_target(ui->mosaic,e,NULL);
    text(fb,100,305,dry?"DRY / FADE THE DIRECT SIGNAL TO MAIN DURING THIS CARD ONLY":
        !r->post?"PRE  /  FADE THE SEND AND LET EFFECT TAILS RING":
        fallback?"USING PRE  /  PATCH ONE DEDICATED NUMBERED EFFECT IN F9 FOR POST":
        "POST  /  FADE THE WHOLE RETURN. KEEP THIS EFFECT DEDICATED.",fallback?out:ink,1);
    unsigned first=e->source->input_first;
    if(ui->config.matrix.enabled && first && first<=TS_AUDIO_CHANNEL_CAPACITY &&
       ui->config.matrix.row[ts_matrix_input_row((first-1)/2)].matrix_gain[TS_MATRIX_MAIN]){
        unsigned left=(first-1)/2*2+1;
        snprintf(label,sizeof(label),"IN %u/%u ALSO FEEDS MAIN / REMOVE THAT CABLE IN F9 FOR FULL WET",left,left+1);
        text(fb,100,318,label,out,1);
    }
    if(blank && ui->config.matrix.enabled)
        mosaic_button(fb,100,333,124,"DRY TO MAIN",dry,0);
    else text(fb,100,341,blank?"ENABLE ROUTING IN F9 FIRST":"ESC CANCEL  /  ENTER APPLY",ink,1);
    mosaic_button(fb,349,333,90,"CANCEL",0,0);mosaic_button(fb,447,333,94,"APPLY",1,0);
}
