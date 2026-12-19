static void gallery_form_overlay(TsFramebuffer *fb,const TsUiState *ui,uint32_t panel,
    uint32_t ink,uint32_t dim,uint32_t teal,uint32_t plum,uint32_t gold)
{
    const TsGallerySequence *s=&ui->gallery_sequence;
    TsGalleryForm f=s->form;
    if(!f.mode)ts_gallery_form_default(&f);
    int take=f.mode==TS_FORM_TAKE,preview=ui->gallery_sets.preview;
    int i=ui->gallery_sequence_selected;
    if(i<0 || i>=s->length)i=0;
    const TsGalleryStep *cue=s->step+i;
    char label[100];
    gallery_full_button(fb,ui,16,16,82,"< SETS",0);
    text(fb,112,21,"FORM",ink,2);
    snprintf(label,sizeof label,"%s / %.42s",preview?"PREVIEW":take?"KEPT TAKE":"PLAN",ui->gallery_sets.active);
    text(fb,180,25,label,preview?gold:teal,1);
    if(ui->gallery_player.running){
        snprintf(label,sizeof label,"%s %02d",ui->gallery_player.paused?"PAUSED":"PLAY",ui->gallery_player.step+1);
        text(fb,555,25,label,gold,1);
    }
    for(int lane=0;lane<2;lane++){
        int y=66+88*lane;
        const int *curve=lane?f.recurrence:f.density;
        uint32_t color=lane?plum:teal;
        text(fb,18,y-15,lane?"RECURRENCE   /   CHANCE AT RETURN CUES":"DENSITY   /   AUDIBLE CARDS PER CANVAS",color,1);
        rect(fb,16,y,404,62,panel);
        for(int j=0;j<TS_FORM_POINTS;j++){
            int x=26+48*j,h=y+56-(curve[j]+1)/2;
            rect(fb,x,y+4,1,54,dim);
            if(j)ui_line(fb,x-48,y+56-(curve[j-1]+1)/2,x,h,color);
            rect(fb,x-3,h-3,7,7,color);
        }
        if(take && ui->gallery_player.running && ui->gallery_sets.form_position>=0)
            rect(fb,26+(int)(384*ui->gallery_sets.form_position),y,1,62,gold);
        snprintf(label,sizeof label,"MIN  %d%s",lane?f.min_chance:f.min_cards,lane?" %":f.min_cards==1?" CARD":" CARDS");
        gallery_full_button(fb,ui,432,y,186,label,0);
        snprintf(label,sizeof label,"MAX  %d%s",lane?f.max_chance:f.max_cards,lane?" %":f.max_cards==1?" CARD":" CARDS");
        gallery_full_button(fb,ui,432,y+32,186,label,0);
    }
    text(fb,18,220,"START",dim,1);text(fb,208,220,"50%",dim,1);text(fb,394,220,"END",dim,1);
    gallery_full_button(fb,ui,16,238,34,"<",0);
    gallery_full_button(fb,ui,200,238,34,">",0);
    snprintf(label,sizeof label,"CUE %02d/%02d   CANVAS %02d",i+1,s->length,ui->gallery_step_canvas[i]+1);
    text(fb,58,246,label,ink,1);
    gallery_full_button(fb,ui,242,238,116,"REMEMBER",cue->role&TS_FORM_MEMORY);
    gallery_full_button(fb,ui,366,238,128,"ALLOW RETURN",cue->role&TS_FORM_RETURN);
    gallery_full_button(fb,ui,502,238,116,"PIN",cue->role&TS_FORM_PIN);
    snprintf(label,sizeof label,"SEED %u",(unsigned)f.seed);
    gallery_full_button(fb,ui,16,270,218,label,0);
    if(cue->returned)snprintf(label,sizeof label,"RETURNED FROM CUE %02d",cue->returned);
    else snprintf(label,sizeof label,"%.42s   /   %s",ui->gallery_step_canvas[i]>=0?
        ui->mosaic_gallery_names[ui->gallery_step_canvas[i]]:"MISSING",cue->role&TS_FORM_PIN?"PROTECTED":"ORIGINAL");
    text(fb,246,278,label,dim,1);
    gallery_full_button(fb,ui,16,302,134,ui->gallery_player.running?"STOP":"AUDITION",ui->gallery_player.running);
    if(preview){
        gallery_full_button(fb,ui,158,302,144,"BYPASS",0);
        gallery_full_button(fb,ui,310,302,144,"KEEP AS...",1);
    }else if(!take)gallery_full_button(fb,ui,158,302,144,"PREVIEW FORM",1);
    else text(fb,165,310,"FIXED TAKE / SELECT PLAN IN SETS",teal,1);
    gallery_full_button(fb,ui,462,302,156,"VIEW STEPS",0);
    text(fb,18,335,take?"SAVED CHOICES / SELECT A CUE TO INSPECT ITS SOURCE":
         "DRAG POINTS / CLICK OR WHEEL LIMITS AND SEED / RIGHT CLICK DECREASES",dim,1);
    snprintf(label,sizeof label,"%.97s",ui->mosaic_gallery_status[0]?ui->mosaic_gallery_status:ui->gallery_player.error);
    text(fb,18,351,label,gold,1);
    text(fb,18,371,preview?"STOP THEN KEEP AS A NEW SET OR BYPASS TO RETURN TO THE PLAN":
        "SPACE AUDITION / ESC SETS / PIN PRESERVES ALL CARDS AND THE ORIGINAL PASSAGE",dim,1);
}
