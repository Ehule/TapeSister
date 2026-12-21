#include "main_sdl_tessa_link.inc"
enum { NS_PROMPT,NS_LOCAL,NS_TEST,NS_SEED,NS_GENERATE,NS_USE,NS_RECALL,NS_CLEAR };
static const TsUiRect ns_link_controls[]={
    {54,239,1170,92},{1034,190,190,28},{54,350,152,28},{218,350,170,28},
    {400,350,204,28},{616,350,202,28},{830,350,220,28},{1062,350,162,28}
};
static struct {
    NsRequest *job;
    NsPeer peer;
    int panel,typing,local,all,cursor;
    uint32_t seed,ready;
    char prompt[TS_TESSA_PROMPT+1],status[105];
} ns_link={.seed=2718};
static void ns_status(const char *s)
{SDL_strlcpy(ns_link.status,s,sizeof ns_link.status);matrix_window.dirty=1;}
static void ns_focus(int typing)
{
    if(typing!=ns_link.typing){
        if(typing)SDL_StartTextInput();else SDL_StopTextInput();
        ns_link.typing=typing;
    }
    ns_link.all=0;ns_link.cursor=(int)strlen(ns_link.prompt);
}
static void ns_close(void){ns_focus(0);ns_link.panel=0;}
static void ns_finish(int quit)
{
    NsRequest *job=ns_link.job;
    if(!job || (!quit && !SDL_AtomicGet(&job->done)))return;
    if(quit)SDL_AtomicSet(&job->cancel,1);
    SDL_WaitThread(job->thread,NULL);
    if(SDL_AtomicGet(&job->cancel))ns_status("REQUEST CANCELLED - CURRENT FILTER UNCHANGED");
    else if(!job->result)ns_status(job->error);
    else{
        ns_link.ready=job->result;
        ns_status(job->test?"TEST SWEEP READY - USE SHAPE TO HEAR IT":"FILTER READY - USE SHAPE TO APPLY");
    }
    free(job);ns_link.job=NULL;
}
static void ns_start(int test)
{
    if(ns_link.job)return;
    if(!test && !ns_link.prompt[strspn(ns_link.prompt," ")]){
        ns_status("ENTER A PROMPT FIRST");return;
    }
    if(!ns_peer_load(&ns_link.peer,NULL)){
        ns_status("START TESSA LINK ON THE Z840 OR DROP Z840.TESSALINK HERE");return;
    }
    NsRequest *job=calloc(1,sizeof *job);
    if(!job){ns_status("OUT OF MEMORY");return;}
    job->peer=ns_link.peer;job->test=test;
    if(ns_link.local)strcpy(job->peer.address,"127.0.0.1");
    job->shape.seed=test?0:ns_link.seed;
    SDL_strlcpy(job->shape.prompt,test?"Tessa Link test sweep":ns_link.prompt,sizeof job->shape.prompt);
    job->thread=SDL_CreateThread(ns_worker,"TessaLink",job);
    if(!job->thread){free(job);ns_status("COULD NOT START WORKER");return;}
    ns_link.job=job;ns_link.ready=0;ns_status("CONTACTING STATE STUDIO");
}
static void ns_insert(const char *s)
{
    char *p=ns_link.prompt;
    if(ns_link.all){p[0]=0;ns_link.cursor=ns_link.all=0;}
    size_t len=strlen(p);
    for(;*s && len<TS_TESSA_PROMPT;s++){
        char ch=*s=='\n' || *s=='\r' || *s=='\t'?' ':*s;
        if(ch<32 || ch>126)continue;
        int i=ns_link.cursor++;
        memmove(p+i+1,p+i,len-i+1);p[i]=ch;len++;
    }
}
/* Run before performance shortcuts, only while this window has focus. */
static int ns_text_event(SDL_Event *e)
{
    MatrixWindow *w=&matrix_window;
    if(!ns_link.panel || !fx_canvas.negative || !w->visible || !w->canvas)return 0;
    if(e->type==SDL_DROPFILE && e->drop.windowID==w->id){
        if(ns_link.job)ns_status("WAIT FOR THE CURRENT REQUEST");
        else if(e->drop.file && ns_peer_load(&ns_link.peer,e->drop.file)){
            ns_link.local=0;ns_status("PAIRING SAVED - TRY TEST");
        }else ns_status("EXPECTED A Z840.TESSALINK FILE");
        SDL_free(e->drop.file);return 1;
    }
    if(!ns_link.typing)return 0;
    if(e->type==SDL_WINDOWEVENT && e->window.windowID==w->id &&
       e->window.event==SDL_WINDOWEVENT_FOCUS_LOST)ns_focus(0);
    if(e->type==SDL_TEXTINPUT && e->text.windowID==w->id){
        ns_insert(e->text.text);w->dirty=1;return 1;
    }
    if((e->type!=SDL_KEYDOWN && e->type!=SDL_KEYUP) || e->key.windowID!=w->id)return 0;
    SDL_Keycode k=e->key.keysym.sym;int ctrl=e->key.keysym.mod&KMOD_CTRL;
    if((k>=SDLK_F9 && k<=SDLK_F12) || (ctrl && k==SDLK_s))return 0;
    if(e->type==SDL_KEYUP)return 1;
    char *p=ns_link.prompt;int n=(int)strlen(p),i=ns_link.cursor;w->dirty=1;
    if(k==SDLK_ESCAPE || k==SDLK_RETURN || k==SDLK_KP_ENTER)ns_focus(0);
    else if(ctrl && k==SDLK_a)ns_link.all=1;
    else if(ctrl && k==SDLK_v){
        char *text=SDL_GetClipboardText();
        if(text && !strncmp(text,"TESSA1 ",7))ns_status("DROP THE PAIRING FILE INSTEAD");
        else if(text)ns_insert(text);
        SDL_free(text);
    }else if(k==SDLK_BACKSPACE || k==SDLK_DELETE){
        if(ns_link.all)ns_insert("");
        else if(k==SDLK_BACKSPACE && i){memmove(p+i-1,p+i,n-i+1);ns_link.cursor--;}
        else if(k==SDLK_DELETE && i<n)memmove(p+i,p+i+1,n-i);
    }else if(k==SDLK_HOME || k==SDLK_END || k==SDLK_LEFT || k==SDLK_RIGHT){
        ns_link.all=0;ns_link.cursor=k==SDLK_HOME?0:k==SDLK_END?n:SDL_clamp(i+(k==SDLK_LEFT?-1:1),0,n);
    }
    return 1;
}
static void ns_panel_paint(const TsNegativeControls *p)
{
    char text[130];NsRequest *job=ns_link.job;NsPeer *peer=&ns_link.peer;
    mx_rect(32,174,1216,300,FX_PANEL);
    int local=ns_link.local || !strcmp(peer->address,"127.0.0.1");
    if(peer->port)snprintf(text,sizeof text,"TESSA  /  %s  %s  /  SEED %u",local?"LOCAL":"LAN",local?"127.0.0.1":peer->address,ns_link.seed);
    else snprintf(text,sizeof text,"TESSA  /  DROP Z840.TESSALINK HERE TO PAIR");
    mx_text(54,197,text,FX_CABLE,2);
    TsUiRect r=ns_link_controls[0];mx_rect(r.x,r.y,r.w,r.h,ns_link.typing?FX_FOCUS:FX_EDGE);
    mx_rect(r.x+2,r.y+2,r.w-4,r.h-4,FX_PANEL);
    if(!ns_link.prompt[0] && !ns_link.typing)mx_text(70,257,"CLICK TO TYPE A PROMPT FOR STATE STUDIO",FX_DIM,2);
    int len=(int)strlen(ns_link.prompt);
    for(int i=0;i<3 && i*80<=len;i++){
        snprintf(text,sizeof text,"%.80s",ns_link.prompt+80*i);
        mx_text(70,252+25*i,text,ns_link.all?FX_FOCUS:FX_TEXT,2);
    }
    if(ns_link.typing && !ns_link.all && (SDL_GetTicks()/450)%2==0){
        int line=SDL_min(2,ns_link.cursor/80);
        int dx=(ns_link.cursor-80*line)*fx_font(2).advance*MATRIX_W/mx_pixel_w();
        mx_rect(69+dx,250+25*line,2,20,FX_FOCUS);
    }
    const char *labels[]={"",local?"USE LAN":"USE LOCAL","TEST","NEW SEED",job?"CANCEL":"GENERATE","USE SHAPE","RECALL","CLEAR"};
    for(int i=1;i<(int)SDL_arraysize(ns_link_controls);i++){
        r=ns_link_controls[i];
        fx_button(r.x,r.y,r.w,labels[i],i==NS_USE?!!ns_link.ready:i==NS_RECALL?!!p->tessa:i==NS_GENERATE && !job);
    }
    if(job)snprintf(text,sizeof text,"%s  /  %d%%",SDL_AtomicGet(&job->cancel)?"CANCELLING":job->test?"TESTING":"GENERATING",SDL_AtomicGet(&job->pct));
    else snprintf(text,sizeof text,"%.83s",*ns_link.status?ns_link.status:"12 SECONDS  /  12 STEPS  /  CURRENT SHAPE PLAYS UNTIL USE SHAPE");
    mx_text(54,402,text,FX_FOCUS,2);
    const TsTessaShape *ready=ts_tessa_get(ns_link.ready);
    if(ready)snprintf(text,sizeof text,"READY  /  SEED %u  /  %.92s",ready->seed,ready->prompt);
    else snprintf(text,sizeof text,"%d / 240     TEST USES A SWEEP WITHOUT ACE     RECALL LOADS THIS CARD'S STORED SHAPE AND PROMPT",len);
    mx_text(54,444,text,FX_DIM,1);
}
static void ns_panel_click(int x,int y,TsMatrixEffectControls *next)
{
    TsNegativeControls *p=&next->negative;
    for(int i=0;i<(int)SDL_arraysize(ns_link_controls);i++){
        if(!fx_negative_inside(ns_link_controls[i],x,y))continue;
        if(ns_link.job){
            if(i==NS_GENERATE)SDL_AtomicSet(&ns_link.job->cancel,1);
            return;
        }
        switch(i){
        case NS_PROMPT:ns_focus(1);break;
        case NS_LOCAL:ns_link.local=!ns_link.local;ns_status("");break;
        case NS_TEST:ns_start(1);break;
        case NS_SEED:ns_link.seed=(1664525u*ns_link.seed+1013904223u)&0x7fffffff;break;
        case NS_GENERATE:ns_start(0);break;
        case NS_USE:
            if(ns_link.ready){
                p->tessa=ns_link.ready;p->shape=TS_NS_TESSA;p->freeze=0;
                p->cycle_ds=120;next->mix=1;ns_close();
            }else ns_status("RUN TEST OR GENERATE FIRST");
            break;
        case NS_RECALL:{
            const TsTessaShape *s=ts_tessa_get(p->tessa);
            if(s){
                ns_link.seed=s->seed;strcpy(ns_link.prompt,s->prompt);ns_link.ready=p->tessa;
                ns_status("SAVED SHAPE READY - USE SHAPE TO REAPPLY");
            }else ns_status("NO SHAPE STORED ON THIS CARD");
            break;
        }
        case NS_CLEAR:ns_link.prompt[0]=0;ns_focus(1);break;
        }
        return;
    }
}
