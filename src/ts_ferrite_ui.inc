/* Shared native editor artwork; pointer hit regions match its 640x400 layout. */
static void ferrite_button(TsFramebuffer *fb,int x,int w,const char *s,int active)
{
    rect(fb,x,4,w,23,active?RGB(137,109,60):RGB(47,53,49));
    text(fb,x+5,12,s,active?RGB(255,240,204):RGB(205,213,205),1);
}
/* Draw at native-pixel resolution, with subpixel coverage along a connected
   segment. Use the framebuffer's existing blend function, no new texture or
   GPU path. Plot is clipped to its own bounds. */
static void ferrite_plot_trace(TsFramebuffer *fb,const float *v,int count,int x0,int top,int bottom,float scale,uint32_t color,float thickness)
{
    float mid=(top+bottom)*.5f,half=(bottom-top)*.5f-1.f;
    for(int i=0;i<count;++i){
        float a=mid-half*fmaxf(-1,fminf(1,v[i]/scale));
        float before=i?mid-half*fmaxf(-1,fminf(1,v[i-1]/scale)):a;
        float after=i+1<count?mid-half*fmaxf(-1,fminf(1,v[i+1]/scale)):a;
        float l=fminf((before+a)*.5f,(after+a)*.5f)-thickness*.5f;
        float h=fmaxf((before+a)*.5f,(after+a)*.5f)+thickness*.5f;
        int first=(int)floorf(l-.5f),last=(int)ceilf(h+.5f);
        if(first<top)first=top;if(last>bottom)last=bottom;
        for(int y=first;y<=last;++y){
            float coverage=fmaxf(0,fminf(y+.5f,h)-fmaxf(y-.5f,l));
            if(coverage<=0)continue;
            uint32_t *pixel=&fb->pixels[y*TS_UI_WIDTH+x0+i];
            *pixel=blend_color(*pixel,color,(unsigned)lrintf(100*fminf(1,coverage)));
        }
    }
}
static void ferrite_plot(TsFramebuffer *fb,const TsFerriteControls *c,int side,unsigned rate,
                         uint32_t panel,uint32_t ink,uint32_t amber,uint32_t blue)
{
    enum { X=36, LAST=629, COUNT=LAST-X+1, TOP=48, BOTTOM=108 };
    float total[COUNT],boost[COUNT],cut[COUNT];
    float hi=fminf(20000,rate*.45f);if(hi<21)hi=21;
    ts_ferrite_response_plot(c,side,rate,20,hi,total,boost,cut,COUNT);
    float max_db=24;
    for(int i=0;i<COUNT;++i){
        max_db=fmaxf(max_db,fabsf(total[i]));
        if(c->mode)max_db=fmaxf(max_db,fmaxf(fabsf(boost[i]),fabsf(cut[i])));
    }
    float scale=12*ceilf(max_db/12);
    uint32_t grid=blend_color(panel,ink,13),zero=blend_color(panel,ink,40);
    rect(fb,X,TOP,COUNT,BOTTOM-TOP+1,panel);
    rect(fb,X,TOP,COUNT,1,grid);rect(fb,X,63,COUNT,1,grid);
    rect(fb,X,78,COUNT,1,zero);rect(fb,X,93,COUNT,1,grid);rect(fb,X,BOTTOM,COUNT,1,grid);
    char label[24];snprintf(label,sizeof(label),"+%.0f",scale);text(fb,9,TOP,label,ink,1);
    text(fb,24,75,"0",ink,1);snprintf(label,sizeof(label),"-%.0f",scale);text(fb,9,102,label,ink,1);
    const float ticks[]={20,50,100,200,500,1000,2000,5000,10000,20000};
    for(unsigned i=0;i<sizeof(ticks)/sizeof(*ticks);++i){
        float hz=ticks[i];if(hz>hi)continue;
        int x=X+(int)lrintf(logf(hz/20)/logf(hi/20)*(COUNT-1));
        rect(fb,x,TOP,1,BOTTOM-TOP+1,grid);
        if(hz>=1000)snprintf(label,sizeof(label),"%.0fK",hz/1000);else snprintf(label,sizeof(label),"%.0f",hz);
        int lx=x-(int)strlen(label)*3;if(lx<X)lx=X;if(lx+(int)strlen(label)*6>LAST+1)lx=LAST+1-(int)strlen(label)*6;
        text(fb,lx,112,label,ink,1);
    }
    if(c->mode && !c->bypass){
        ferrite_plot_trace(fb,boost,COUNT,X,TOP,BOTTOM,scale,blend_color(panel,amber,65),.95f);
        ferrite_plot_trace(fb,cut,COUNT,X,TOP,BOTTOM,scale,blend_color(panel,blue,75),.95f);
    }
    ferrite_plot_trace(fb,total,COUNT,X,TOP,BOTTOM,scale,c->bypass?ink:RGB(248,222,174),1.35f);
}
void ts_ui_ferrite_render(TsFramebuffer *fb,const TsFerriteControls *c,int side,unsigned rate)
{
    uint32_t bg=RGB(23,27,24),panel=RGB(36,42,37),ink=RGB(219,225,213),amber=RGB(224,177,104),blue=RGB(112,186,204);
    rect(fb,0,0,640,400,bg);text(fb,9,8,"FERRITE",amber,2);
    ferrite_button(fb,119,67,"OG",!c->mode);ferrite_button(fb,190,112,"EXPERIMENTAL",c->mode);
    ferrite_button(fb,306,72,"LINKED",!c->dual);ferrite_button(fb,382,72,"DUAL",c->dual);
    ferrite_button(fb,458,39,"L",side==0);ferrite_button(fb,501,39,"R",c->dual && side==1);
    ferrite_button(fb,544,87,"FLAT MODE",0);
    if(!c->dual)side=0;
    text(fb,11,33,c->mode?"BOOST": "K4-6 INSPIRED  |  EIGHT SWEEPABLE BANDS  |  FIXED Q",c->mode?amber:ink,1);
    if(c->mode){text(fb,51,33,"CUT",blue,1);text(fb,78,33,"SUM",RGB(248,222,174),1);text(fb,110,33,"|  LOG FREQUENCY / DB  |  EXTENDED RANGE",ink,1);}
    rect(fb,498,29,133,17,c->bypass?RGB(91,65,46):RGB(137,109,60));
    text(fb,505,34,c->bypass?"BYPASSED":"ACTIVE / BYPASS",RGB(255,240,204),1);
    ferrite_plot(fb,c,side,rate,panel,ink,amber,blue);
    const char *labels[]={"BOOST F","BOOST DB","BOOST Q","CUT F","CUT DB","CUT Q"};
    int n=c->mode?6:2,w=c->mode?95:285;
    text(fb,10,126,"BAND",ink,1);
    for(int j=0;j<n;++j)text(fb,53+j*w,126,c->mode?labels[j]:j?"BOOST / CUT":"FREQUENCY",ink,1);
    for(int b=0;b<8;++b){
        int y=140+b*27,off=ts_ferrite_band_bypassed(c,side,b);char s[40];
        rect(fb,10,y,36,23,off?RGB(47,53,49):RGB(137,109,60));
        snprintf(s,sizeof(s),"%d%s",b+1,off?" X":"");text(fb,15,y+7,s,off?RGB(159,167,157):RGB(255,240,204),1);
        uint32_t row_ink=off?RGB(151,159,150):ink;
        for(int j=0;j<n;++j){
            int field=c->mode?j+2:j,x=52+j*w;float v=c->value[side][b][field];uint32_t hue=off?RGB(87,95,85):c->mode && j>=3?blue:amber;
            rect(fb,x,y,w-5,23,panel);
            int fill=(int)((w-7)*v);rect(fb,x+1,y+19,fill,3,hue);
            if(!c->mode && j==1)rect(fb,x+(w-5)/2,y+17,1,6,ink);
            ts_ferrite_label(s,sizeof(s),b,field,v);text(fb,x+5,y+7,s,row_ink,1);
        }
    }
    rect(fb,12,365,121,23,panel);text(fb,19,373,"COPY L TO R",c->dual?ink:RGB(103,112,104),1);
    text(fb,142,370,"NUMBER: BYPASS BAND",ink,1);text(fb,142,380,"DRAG / WHEEL / RMB RESET",ink,1);
    rect(fb,362,365,268,23,panel);rect(fb,363,384,(int)(266*c->drive[side]),3,amber);
    char s[50];snprintf(s,sizeof(s),"COLOR DRIVE %.0F%%",100*c->drive[side]);text(fb,369,372,s,ink,1);
}
