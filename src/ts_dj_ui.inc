#include "tapesister/dj.h"
static void dj_render(TsFramebuffer *fb,const TsUiState *ui)
{
    TsMosaic *m=ui->mosaic;
    TsDjList list;ts_dj_list(&list,m,ui->dj_index,ui->mosaic_time);
    uint32_t ink=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_TEXT,RGB(240,235,225));
    uint32_t edge=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_EDGE,RGB(79,79,90));
    uint32_t bg=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_BACKGROUND,RGB(18,19,25));
    uint32_t face=ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_PANEL,RGB(30,29,36));
    uint32_t accent[2]={ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_DATA2,RGB(129,206,200)),
        ts_theme_color(active_palette(),TS_THEME_MOSAIC,TS_COLOR_DATA1,RGB(245,184,91))};
    char label[96];
    rect(fb,32,77,576,271,edge);rect(fb,33,78,574,269,bg);
    snprintf(label,sizeof(label),"DJ   /   TRACKSISTER      %02d OF %02d",list.count?list.index+1:0,list.count);
    text(fb,49,91,label,ink,1);
    mosaic_button(fb,343,87,28,"<",0,1);mosaic_button(fb,375,87,28,">",0,1);
    mosaic_button(fb,407,87,66,"FOLLOW",ui->dj_index<0,1);
    mosaic_button(fb,531,87,63,"CLOSE",0,1);
    for(int i=0;i<2;++i){
        int x=56+i*280;
        rect(fb,x-9,113,266,143,face);rect(fb,x-9,113,266,2,accent[i]);
        if(list.index+i>=list.count){
            text(fb,x,135,i?"NO NEXT SONG":"NO SONG CARDS",accent[i],1);
            text(fb,x,157,i?"ADD A SECOND MODULE IN MOSAIC":"DROP SET.TSDJ ON AN EMPTY CANVAS",ink,1);
            continue;
        }
        const TsMosaicEvent *e=list.song[list.index+i];
        const TsPatternCard *p=e->source->pattern;
        double elapsed=ui->mosaic_time-e->start,tempo=e->dj_tempo>0?e->dj_tempo:1;
        double progress=fmin(1,fmax(0,elapsed/e->duration));
        const TsCardRow *row=p->sequence_count?&p->sequence[ts_tracker_card_row_at(p,e->dj_in+progress*e->duration*tempo)]:NULL;
        snprintf(label,sizeof(label),"%c  %.37s",'A'+i,e->name);text(fb,x,124,label,accent[i],1);
        snprintf(label,sizeof(label),"%s  %05.1f / %05.1f S",elapsed<0?"WAIT":progress>=1?"DONE":ui->mosaic_playing?"LIVE":"CUE ",
            progress*e->duration,e->duration);text(fb,x,139,label,ink,1);
        rect(fb,x,154,248,4,edge);rect(fb,x,154,(int)lround(248*progress),4,accent[i]);
        if(row && row->speed){
            snprintf(label,sizeof(label),"GRID %5.1f BPM   P%03u R%03u   %3.0f%%",
                6.0*row->bpm*tempo/row->speed,
                ts_tracker_card_number(p,p->score.patterns[row->pattern]->id),(unsigned)row->row,100*tempo);
            text(fb,x,165,label,ink,1);
        }
        text(fb,x,179,"CHANNELS   /   CLICK TO CUT OR RESTORE",accent[i],1);
        for(int n=0;n<p->score.channel_count;++n){
            int bx=x+31*(n%8),by=190+15*(n/8),muted=(e->dj_mute>>n)&1;
            rect(fb,bx,by,29,13,muted?bg:accent[i]);
            snprintf(label,sizeof(label),"%02d",n+1);
            text(fb,bx+8,by+3,label,muted?edge:bg,1);
        }
    }
    const TsMosaicEvent *a=list.count?list.song[list.index]:NULL;
    const TsMosaicEvent *b=list.index+1<list.count?list.song[list.index+1]:NULL;
    double overlap=b?fmax(0,a->start+a->duration-b->start):0;
    int manual=b && m->dj_left==a->id && m->dj_right==b->id;
    double pos=manual?m->dj_fader:overlap?fmax(0,fmin(1,(ui->mosaic_time-b->start)/overlap)):.5;
    text(fb,54,273,"A",accent[0],1);text(fb,578,273,"B",accent[1],1);
    rect(fb,116,274,408,4,edge);rect(fb,112+(int)(408*pos),267,9,18,overlap?ink:edge);
    mosaic_button(fb,54,298,71,"CUE A",0,1);mosaic_button(fb,132,298,100,"PREVIEW -5S",0,1);
    mosaic_button(fb,239,298,71,"CUE B",0,1);mosaic_button(fb,317,298,80,"AUTO",!manual,1);
    mosaic_button(fb,404,298,86,"LOOP MIX",m->repeat,1);mosaic_button(fb,497,298,89,"RELEASE",0,1);
    if(overlap>0)snprintf(label,sizeof(label),"%s   /   %.2f S OVERLAP   /   SPACE PLAY   /   CTRL+J DECKS",manual?"MANUAL":"AUTO",overlap);
    else snprintf(label,sizeof(label),"OVERLAP TWO SONGS FOR THE FADER   /   SPACE PLAY   /   CTRL+J DECKS");
    text(fb,54,327,label,ink,1);
    if(ts_memory_pair(a,b)){
        const TsPatternCard *p=a->source->pattern;
        const char *name="SAMPLE";
        for(int k=0;k<p->asset_count;++k)if(p->assets[k].waveform==a->memory_out.key){
            name=p->assets[k].audio->sample.name;break;
        }
        rect(fb,32,348,576,28,edge);rect(fb,33,348,574,27,bg);
        const char *phase=m->memory_skip==a->id?"PLAIN":m->memory_hold==a->id && ui->mosaic_time>=m->memory_begin?"HOLD":
            ui->mosaic_time<b->start?"ARMED":
            ui->mosaic_time>=a->start+a->duration?"DONE":pos<1./3?"STRIP":pos<.5?"SOLO":pos<5./6?"LAYER":"PASS";
        snprintf(label,sizeof(label),"SHARED MEMORY / %.16s / %s / %.2f S",name,phase,a->memory_out.loop_ms*.001);
        text(fb,49,358,label,accent[0],1);
        mosaic_button(fb,440,353,154,m->memory_hold?(m->memory_release?"RELEASING":"H / RELEASE"):"H / HOLD SAMPLE",m->memory_hold!=0,1);
    }
}
