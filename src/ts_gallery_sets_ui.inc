#include "ts_gallery_form_ui.inc"
#include "ts_collect_ui.inc"
static void gallery_sets_overlay(TsFramebuffer *fb,const TsUiState *ui,
    uint32_t panel,uint32_t ink,uint32_t dim,uint32_t teal,uint32_t plum,uint32_t gold)
{
    const TsGallerySetsUi *s=&ui->gallery_sets;
    if(s->open==3){collect_panel_draw(fb,ui,panel,ink,dim,teal,plum,gold);return;}
    if(s->open==2){gallery_form_overlay(fb,ui,panel,ink,dim,teal,plum,gold);return;}
    const TsGalleryShuffle *q=&s->shuffle;
    const TsGallerySequencePlayer *p=&ui->gallery_player;
    char label[120],time[32];
    gallery_full_button(fb,ui,16,16,82,"< STEPS",0);
    text(fb,114,21,"SETS + SHUFFLE",ink,2);
    gallery_full_button(fb,ui,316,16,128,"FORM",ui->gallery_sequence.form.mode!=0);
    text(fb,462,25,p->running?(p->paused?"PAUSED":"PLAYING"):s->preview?"UNSAVED PREVIEW":"STOPPED",s->preview?gold:teal,1);
    rect(fb,316,48,1,168,dim);
    snprintf(label,sizeof(label),"SAVED SETS   %d / %d",s->page+1,(s->count+TS_SET_ROWS-1)/TS_SET_ROWS);
    text(fb,16,52,label,plum,1);
    gallery_full_button(fb,ui,228,44,36,"<",0);
    gallery_full_button(fb,ui,270,44,36,">",0);
    for(int row=0;row<TS_SET_ROWS;++row) {
        int index=s->page*TS_SET_ROWS+row;
        if(index>=s->count){rect(fb,16,74+28*row,290,24,panel);continue;}
        snprintf(label,sizeof(label),"%02d  %.40s",index+1,s->names[row]);
        gallery_full_button(fb,ui,16,74+28*row,290,label,index==s->index);
    }
    if(!s->preview) {
        gallery_full_button(fb,ui,16,192,88,"COPY",s->edit==TS_SET_COPY);
        gallery_full_button(fb,ui,110,192,92,"RENAME",s->edit==TS_SET_RENAME);
        gallery_full_button(fb,ui,208,192,98,s->confirm?"CONFIRM":"DELETE",s->confirm);
    } else text(fb,18,200,"KEEP OR DISCARD TO SWITCH SETS",gold,1);
    text(fb,328,52,"SHOW LENGTH",teal,1);text(fb,476,52,"MOVEMENTS",teal,1);
    snprintf(label,sizeof(label),"%02d:%05.2f",(int)(q->seconds/60),fmod(q->seconds,60));
    gallery_full_button(fb,ui,328,74,142,label,s->edit==TS_SET_LENGTH);
    snprintf(label,sizeof(label),"%d",q->movements);
    gallery_full_button(fb,ui,476,74,142,label,s->edit==TS_SET_COUNT);
    gallery_full_button(fb,ui,328,102,142,"FIXED FADE",!s->variable);
    gallery_full_button(fb,ui,476,102,142,"VARIABLE FADE",s->variable);
    snprintf(label,sizeof(label),"%s %.2f S",s->variable?"MIN":"FADE",q->min_fade);
    gallery_full_button(fb,ui,328,130,142,label,s->edit==TS_SET_MIN);
    if(s->variable) {
        snprintf(label,sizeof(label),"MAX %.2f S",q->max_fade);
        gallery_full_button(fb,ui,476,130,142,label,s->edit==TS_SET_MAX);
    } else text(fb,490,138,"EACH TRANSITION",dim,1);
    gallery_full_button(fb,ui,328,158,142,"PIN OPENER",q->pin_first);
    gallery_full_button(fb,ui,476,158,142,"PIN CLOSER",q->pin_last);
    gallery_full_button(fb,ui,328,192,142,q->allow_repeats?"REPEATS ON":"NO REPEATS",q->allow_repeats);
    gallery_full_button(fb,ui,476,192,142,s->preview?"SHUFFLE AGAIN":"SHUFFLE",1);
    const char *modes[]={"FREE","MARKER AWARE","MARKERS ONLY"};
    snprintf(label,sizeof(label),"IN   /   %s",modes[q->in_mode]);
    gallery_full_button(fb,ui,16,222,290,label,q->in_mode!=TS_GALLERY_FREE);
    snprintf(label,sizeof(label),"OUT   /   %s",modes[q->out_mode]);
    gallery_full_button(fb,ui,328,222,290,label,q->out_mode!=TS_GALLERY_FREE);
    rect(fb,16,251,602,39,panel);
    if(s->duration<0)snprintf(time,sizeof(time),"%s",ui->gallery_sequence.loop?"LOOP":"CHECK STEPS");
    else {
        double rounded=floor(s->duration*100+.5)/100;
        snprintf(time,sizeof(time),"%02d:%05.2f",(int)(rounded/60),fmod(rounded,60));
    }
    snprintf(label,sizeof(label),"%s%.34s  /  %d STEPS  /  %s",s->preview?"PREVIEW FROM  ":"",s->active,ui->gallery_sequence.length,time);
    text(fb,24,254,label,s->preview?gold:ink,1);
    if(s->preview && s->duration>=0 && s->preview_target>0 && fabs(s->duration-s->preview_target)>1e-6) {
        double delta=s->duration-s->preview_target;
        snprintf(label,sizeof(label),"%s %.3f S",delta>0?"OVER":"UNDER",fabs(delta));
        text(fb,608-6*(int)strlen(label),254,label,gold,1);
    }
    int first=p->running && p->step>=0?(p->step/12)*12:0;
    text(fb,24,266,"CANVAS",dim,1);text(fb,24,279,"FADE S",dim,1);
    for(int i=first;i<first+12 && i<ui->gallery_sequence.length;++i) {
        int x=76+(i-first)*43;
        snprintf(label,sizeof(label),"%02d",ui->gallery_step_canvas[i]+1);
        text(fb,x,266,label,!ui->gallery_step_valid[i]?gold:p->running && p->step==i?plum:teal,1);
        if(i+1<ui->gallery_sequence.length)snprintf(label,sizeof(label),"%.1f",ui->gallery_sequence.step[i].fade_seconds);
        else strcpy(label,"-");
        text(fb,x,279,label,ink,1);
    }
    if(first+12<ui->gallery_sequence.length)text(fb,595,266,"...",dim,1);
    gallery_full_button(fb,ui,16,294,132,p->running?"STOP":"AUDITION",p->running);
    if(s->preview) {
        gallery_full_button(fb,ui,154,294,142,"KEEP AS...",s->edit==TS_SET_KEEP);
        gallery_full_button(fb,ui,302,294,142,"DISCARD",0);
    } else gallery_full_button(fb,ui,154,294,290,"COLLECT PERFORMANCE",0);
    gallery_full_button(fb,ui,450,294,168,"VIEW / EDIT STEPS",0);
    if(s->edit) {
        snprintf(label,sizeof(label),"%s  >  %.47s_",s->edit>=TS_SET_COPY?"SET NAME":s->edit==TS_SET_LENGTH?"M:SS OR SECONDS":s->edit==TS_SET_COUNT?"MOVEMENTS":"FADE SECONDS",s->input);
        text(fb,18,330,label,teal,1);
    } else if(p->running) {
        snprintf(label,sizeof(label),"STEP %02d / %s / %.2f S",p->step+1,ui->mosaic_gallery_fading?"CROSSFADING":"NEXT FADE",ui->mosaic_gallery_fading?ui->mosaic_gallery_fade:p->next_fade);
        text(fb,18,330,label,teal,1);
    } else if(s->preview) {
        int ins=0,outs=0;
        for(int i=0;i<ui->gallery_sequence.length;++i) {
            ins+=ui->gallery_sequence.step[i].in_marker>=0;
            outs+=ui->gallery_sequence.step[i].out_marker>=0;
        }
        snprintf(label,sizeof(label),"LINKED MARKERS   IN %d/%d   OUT %d/%d   /   VIEW STEPS FOR SLOTS",
            ins,ui->gallery_sequence.length,outs,ui->gallery_sequence.length);
        text(fb,18,330,label,teal,1);
    } else text(fb,18,330,"CLICK IN OR OUT TO CYCLE / FREE, MARKER AWARE, MARKERS ONLY",dim,1);
    snprintf(label,sizeof(label),"%.98s",ui->mosaic_gallery_status[0]?ui->mosaic_gallery_status:p->error);
    text(fb,18,348,label,gold,1);
    text(fb,18,370,s->edit?"ENTER APPLY / CTRL+A CLEAR / ESC CANCEL":
        "CLICK TO TYPE / WHEEL ADJUSTS / SHIFT FINE / ESC BACK TO STEPS",dim,1);
}
