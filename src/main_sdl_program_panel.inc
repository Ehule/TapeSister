/* Keep named programs on the same inspector, undo and modulation paths as
   the other voices. The inspector guarantees six primary rows first. */
static const char *fx_program_group(int type)
{
    switch(type){
    case TS_MATRIX_FX_SOURCE:return "SOURCE";
    case TS_MATRIX_FX_SCULPT:return "TONE";
    case TS_MATRIX_FX_ROOM:return "ECHO";
    case TS_MATRIX_FX_READER:return "SAMPLE";
    case TS_MATRIX_FX_PAIRED:return "INPUTS A + B";
    case TS_MATRIX_FX_SPECTRA:return "SPECTRUM";
    case TS_MATRIX_FX_FIELD:return "FIRST ORDER";
    default:return "";
    }
}
static int fx_program_cell(int j,SDL_Rect *r)
{
    *r=(SDL_Rect){ACT_X+24+282*(j%3),ACT_Y+270+79*(j/3),268,66};
    return ((const int[]){0,1,2,6,7,8,3,4,5})[j];
}
static void fx_program_paint(const TsMatrixEffectControls *c)
{
    int x=ACT_X,y=ACT_Y;
    const TsAct *p=ts_act(c->act);
    char text[144];
    mx_rect(x,y,880,598,FX_CABLE);mx_rect(x+2,y+2,876,594,FX_PANEL);
    snprintf(text,sizeof text,"ppooll  /  %s  #%u",p->name,c->id);
    fx_panel_text(x+24,y+18,363,26,text,FX_TEXT,2,1);
    if(c->type==TS_MATRIX_FX_SOURCE || c->act==162 || c->act==173)fx_button(x+510,y+13,142,"TRIGGER",0);
    if(c->act==13)fx_button(x+432,y+13,220,"OPEN SPECTRAL",0);
    if(c->type==TS_MATRIX_FX_READER){
        int tile=mx_act_view.id==c->id && mx_act_view.seconds>0;
        fx_button(x+366,y+13,124,c->act==109 || c->act==160?"LOAD BANK":"LOAD TILE",tile);
        fx_button(x+496,y+13,72,"LIVE",!tile);
        fx_button(x+574,y+13,78,"RESET",0);
    }
    fx_button(x+662,y+13,116,c->enabled?"ACTIVE":"BYPASS",c->enabled);
    fx_button(x+786,y+13,70,"ESC",0);
    snprintf(text,sizeof text,"%s   /   %s",c->act<=TS_ACT_CORE?"CORE":"COMMUNITY",fx_program_group(c->type));
    fx_panel_text(x+24,y+58,470,22,text,FX_CABLE,1,1);
    if(c->act==4 && mx_act_view.id==c->id){
        const float *m=mx_act_view.position;
        snprintf(text,sizeof text,"PEAK %.0f HZ   CENTRE %.0f HZ   FLATNESS %.0f%%",m[0],m[1],100*m[2]);
        fx_panel_text(x+390,y+58,470,22,text,FX_CABLE,1,1);
    }else fx_panel_text(x+646,y+58,213,22,c->act==130?"RATIO KEYS":c->type==TS_MATRIX_FX_SPECTRA && c->act!=105?
        "INPUT   /   SPECTRUM":"OUTPUT   /   LIVE",FX_DIM,1,1);
    mx_rect(x+24,y+82,832,139,FX_BG);
    for(int i=1;i<16;i++)mx_rect(x+24+i*52,y+82,1,139,FX_PANEL);
    mx_rect(x+24,y+151,832,1,FX_EDGE);
    if(c->act==130){
        for(int i=0;i<25;i++){
            int tx=x+28+33*i;
            int accidental=(0x54a>>(i%12))&1;
            int hot=i==(int)roundf(24*c->b);
            mx_rect(tx,y+86,31,130,hot?FX_FOCUS:accidental?FX_EDGE:FX_TEXT);
            if(accidental)mx_rect(tx+3,y+88,25,79,FX_BG);
            snprintf(text,sizeof text,"%d",i+1);
            fx_panel_text(tx+6,y+189,23,16,text,hot || !accidental?FX_BG:FX_TEXT,1,1);
        }
    }else if(c->act==118 && mx_act_view.id==c->id){
        const float *m=mx_act_view.position;
        int cx=x+440,cy=y+151;
        for(int i=0;i<96;i++){
            float angle=i*.06544985f;
            mx_rect(cx+(int)(58*cosf(angle)),cy+(int)(58*sinf(angle)),2,2,FX_DIM);
        }
        int px=cx-(int)(57*SDL_clamp(m[1],-1,1)),py=cy-(int)(57*SDL_clamp(m[0],-1,1));
        mx_rect(cx-2,cy-2,4,4,FX_TEXT);
        mx_rect(px-4,py-4,9,9,FX_CABLE);
        int height=(int)(56*SDL_clamp(m[2],-1,1));
        mx_rect(cx+108,cy-SDL_max(height,0),10,1+abs(height),FX_FOCUS);
        fx_panel_text(x+52,y+104,230,24,"FRONT   /   UP",FX_DIM,1,1);
        snprintf(text,sizeof text,"X %+.2f   Y %+.2f   Z %+.2f",m[0],m[1],m[2]);
        fx_panel_text(x+591,y+104,257,24,text,FX_TEXT,1,1);
    }else if(c->act==113 && mx_act_view.id==c->id){
        for(int i=0;i<TS_ACT_PIXELS;i++)for(int j=0;j<TS_ACT_ROWS;j++){
            unsigned t=mx_act_view.history[i][j];
            unsigned red=16+t*t/280,green=20+t*9/10,blue=29+(t<170?t:340-t);
            mx_rect(x+24+4*i,y+211-4*j,4,4,0xff000000u|(red<<16)|(green<<8)|blue);
        }
    }else if(c->type==TS_MATRIX_FX_SPECTRA && c->act!=105 && mx_act_view.id==c->id){
        for(int i=0;i<TS_ACT_PIXELS;i++){
            int level=(int)(130*SDL_clamp(mx_act_view.peak[i],0,1));
            mx_rect(x+24+i*4,y+216-level,3,1+level,i<139?FX_CABLE:FX_FOCUS);
        }
    }else if(mx_act_view.id==c->id){
        int prior=0;
        for(int i=0;i<TS_ACT_PIXELS;i++){
            int at=(int)(64*SDL_clamp(mx_act_view.peak[i],-1,1));
            mx_rect(x+24+4*i,y+150-SDL_max(prior,at),2,2+abs(prior-at),FX_CABLE);
            mx_rect(x+25+4*i,y+150-at,3,2,FX_CABLE);
            prior=at;
        }
    }
    fx_panel_text(x+24,y+231,832,30,p->detail,FX_DIM,1,2);
    for(int j=0;j<9;j++){
        SDL_Rect r;
        const FxInspectorControl *v=fx_inspector.control+fx_program_cell(j,&r);
        uint32_t color=j<3?FX_FOCUS:j<6?FX_CABLE:fx_color(6);
        fx_panel_text(r.x,r.y,r.w,38,v->label,FX_TEXT,2,2);
        int py=r.y+43;
        mx_rect(r.x,py,r.w,8,FX_BG);mx_rect(r.x,py,(int)(r.w*v->value),8,color);
        mx_rect(r.x+(int)((r.w-4)*v->value),py-4,4,16,FX_TEXT);
    }
    mx_rect(x+24,y+513,832,1,FX_EDGE);
    fx_panel_text(x+24,y+534,832,24,"WHEEL   Adjust      SHIFT   Fine      RIGHT CLICK   Reset      ESC   Close",FX_DIM,1,1);
    fx_panel_text(x+24,y+559,832,24,"Map the first six controls from a Modulator or group Surface.",FX_CABLE,1,1);
}
static void fx_program_action(const TsMatrixEffectControls *c,int dx,SDL_AudioDeviceID device,AudioState *audio,
                              TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    if(c->act==13 && dx>=432 && dx<652)spectral_show(matrix_window.window);
    if(c->type==TS_MATRIX_FX_READER && dx>=366 && dx<568)
        fx_load_tiles(c,dx>=496,device,audio,pages,bank);
    if(((c->type==TS_MATRIX_FX_SOURCE || c->act==162 || c->act==173) && dx>=510 && dx<652) ||
       (c->type==TS_MATRIX_FX_READER && dx>=574 && dx<652))
        fx_perform_voice(c,TS_VOICE_STRIKE,device,audio,ui,pages,bank);
}
