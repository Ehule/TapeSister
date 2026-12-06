/* Shared native editor artwork; pointer hit regions match its 640x400 layout. */
static void ferrite_button(TsFramebuffer *fb,int x,int w,const char *s,int active)
{
    rect(fb,x,4,w,23,active?RGB(137,109,60):RGB(47,53,49));
    text(fb,x+5,12,s,active?RGB(255,240,204):RGB(205,213,205),1);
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
    text(fb,11,33,c->mode?"INDEPENDENT BOOST / CUT  |  EXTENDED RANGE":"K4-6 INSPIRED  |  EIGHT SWEEPABLE BANDS  |  FIXED Q",ink,1);
    rect(fb,498,29,133,17,c->bypass?RGB(91,65,46):RGB(137,109,60));
    text(fb,505,34,c->bypass?"BYPASSED":"ACTIVE / BYPASS",RGB(255,240,204),1);
    rect(fb,10,48,620,61,panel);rect(fb,10,78,620,1,RGB(102,109,100));
    float top=fminf(20000,rate*.45f);int prev=78;
    for(int i=0;i<154;++i){
        float hz=20*powf(top/20,i/153.f),db=ts_ferrite_response_db(c,side,rate,hz);
        int y=78-(int)lrintf(fmaxf(-24,fminf(24,db))*1.12f),x=12+4*i;
        rect(fb,x,prev<y?prev:y,4,1+abs(prev-y),amber);prev=y;
    }
    text(fb,13,112,"20 HZ",ink,1);text(fb,236,112,c->bypass?"BYPASS / DRY":"LINEAR RESPONSE +/-24 DB",ink,1);text(fb,578,112,"HF",ink,1);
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
