/* Small independent Network Link editor/monitor, styled with TapeSister's
 * existing bitmap font. No modal wait, transport stop or audio reconfigure. */
enum { RECALL_NET_W=768,RECALL_NET_H=472 };
static struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    Uint32 id,last_draw;
    int field,replace,dirty;
    char host[16],port[6],notice[96];
} recall_net;

static void recall_net_rect(int x,int y,int w,int h,Uint8 r,Uint8 g,Uint8 b)
{
    SDL_Rect box={x,y,w,h};
    SDL_SetRenderDrawColor(recall_net.renderer,r,g,b,255);
    SDL_RenderFillRect(recall_net.renderer,&box);
}
static void recall_net_text(int x,int y,const char *s,int bright)
{
    credits_text(recall_net.renderer,x,y,s,bright?231:159,bright?215:145,bright?234:177,2);
}
static void recall_net_button(int x,int y,int w,const char *s)
{
    recall_net_rect(x,y,w,34,75,48,84);recall_net_text(x+12,y+10,s,1);
}
static void recall_network_close(void)
{
    if(recall_net.renderer)SDL_DestroyRenderer(recall_net.renderer);
    if(recall_net.window)SDL_DestroyWindow(recall_net.window);
    memset(&recall_net,0,sizeof(recall_net));
}
static void recall_network_show(SDL_Window *host)
{
    if(!recall_network_sender)return;
    if(recall_net.window){SDL_RaiseWindow(recall_net.window);return;}
    int display=host?SDL_GetWindowDisplayIndex(host):0;if(display<0)display=0;
    recall_net.window=SDL_CreateWindow("TapeSister - Hostile Recall Network Link",
        SDL_WINDOWPOS_CENTERED_DISPLAY(display),SDL_WINDOWPOS_CENTERED_DISPLAY(display),
        RECALL_NET_W,RECALL_NET_H,SDL_WINDOW_ALWAYS_ON_TOP);
    if(recall_net.window)recall_net.renderer=SDL_CreateRenderer(recall_net.window,-1,SDL_RENDERER_SOFTWARE);
    if(!recall_net.renderer){recall_network_close();return;}
    recall_net.id=SDL_GetWindowID(recall_net.window);
    snprintf(recall_net.host,sizeof(recall_net.host),"%s",recall_network_sender->host);
    snprintf(recall_net.port,sizeof(recall_net.port),"%u",recall_network_sender->port);
    recall_net.replace=1;recall_net.dirty=1;
    SDL_RaiseWindow(recall_net.window);
}
static void recall_network_apply(void)
{
    RecallSender *s=recall_network_sender;
    if(!recall_ipv4_valid(recall_net.host)||!recall_port_parse(recall_net.port,&(unsigned){0})) {
        snprintf(recall_net.notice,sizeof(recall_net.notice),"ENTER A VALID IPV4 AND PORT 1-65535");return;
    }
    if(!recall_sender_configure(s,recall_net.host,recall_net.port))return;
    if(recall_sender_save(s))snprintf(recall_net.notice,sizeof(recall_net.notice),"APPLIED AND SAVED");
    else snprintf(recall_net.notice,sizeof(recall_net.notice),"APPLIED FOR SESSION - COULD NOT SAVE FILE");
}
static void recall_network_draw(void)
{
    RecallSender *s=recall_network_sender;
    if(!s || !window_drawable(recall_net.window))return;
    Uint32 now=SDL_GetTicks();
    if(!recall_net.dirty && now-recall_net.last_draw<200u)return;
    recall_net.last_draw=now;recall_net.dirty=0;
    SDL_SetRenderDrawColor(recall_net.renderer,22,15,29,255);SDL_RenderClear(recall_net.renderer);
    char line[128];
    recall_net_text(20,18,"HOSTILE RECALL / NETWORK LINK",1);
    recall_net_text(20,54,"DESTINATION IPV4",0);recall_net_text(390,54,"UDP PORT",0);
    recall_net_rect(20,78,350,34,recall_net.field==0?83:48,45,70);
    recall_net_rect(390,78,150,34,recall_net.field==1?83:48,45,70);
    recall_net_text(32,88,recall_net.host,1);recall_net_text(402,88,recall_net.port,1);
    recall_net_button(20,126,126,"APPLY");
    recall_net_button(158,126,190,"SEND TEST");
    recall_net_button(360,126,140,"LOCAL");
    recall_net_button(512,126,140,"SPECTRAL");
    recall_net_button(662,126,90,"CLOSE");
    int activity=recall_network_activity();
    recall_net_rect(20,182,18,18,activity<0?225:activity?60:70,activity<0?85:activity?216:70,activity<0?83:activity?119:80);
    recall_net_text(48,183,activity<0?"TX ERROR":activity?"TX ACTIVE":"TX IDLE",1);
    snprintf(line,sizeof(line),"ACTIVE: %s:%u",s->host,s->port);recall_net_text(300,183,line,1);
    snprintf(line,sizeof(line),"SENT %llu / FAILED %llu",(unsigned long long)s->sent,(unsigned long long)s->failed);
    recall_net_text(20,212,line,1);
    snprintf(line,sizeof(line),"MATRIX %s / HR SENDS %s / STREAMS %u",s->matrix_enabled?"ON":"OFF",
        s->has_sends?"PRESENT":"NONE",s->active);recall_net_text(20,239,line,0);
    size_t used=(size_t)snprintf(line,sizeof(line),"SEND IDS:");
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY && used<45;++i)if(s->bus[i].id) {
        int n=snprintf(line+used,sizeof(line)-used," %u",(unsigned)s->bus[i].id);
        if(n>0)used+=(size_t)n;
    }
    for(int i=0;i<s->extra_count && used<45;++i)if(s->extra[i].id) {
        int n=snprintf(line+used,sizeof(line)-used," %u",(unsigned)s->extra[i].id);
        if(n>0)used+=(size_t)n;
    }
    if(used>=45 && s->active>0)snprintf(line+used,sizeof(line)-used," ...");
    recall_net_text(20,265,line,0);
    snprintf(line,sizeof(line),"%.59s",s->message);recall_net_text(20,295,line,1);
    snprintf(line,sizeof(line),"%.59s",recall_net.notice);recall_net_text(20,322,line,1);
    recall_net_button(20,358,288,s->transport_source==1?"SCORE: GALLERY":
        s->transport_source==2?"SCORE: MOSAIC":"SCORE: OFF");
    if(s->transport_source && s->transport_valid)
        snprintf(line,sizeof(line),"%s  %02u:%02u.%03u",s->transport_playing?"PLAY":"HOLD",
                 s->transport_ms/60000,s->transport_ms/1000%60,s->transport_ms%1000);
    else snprintf(line,sizeof(line),"%s",s->transport_source?"WAITING FOR TIMELINE":"NO CLOCK SENT");
    recall_net_text(326,368,line,1);
    recall_net_text(20,406,"CLICK SCORE TO CYCLE OFF / GALLERY / MOSAIC.",0);
    recall_net_text(20,433,"UDP TX IS LOCAL SUCCESS, NOT A RECEIVER ACK.",0);
    SDL_RenderPresent(recall_net.renderer);
}
static int recall_net_hit(int x,int y,int l,int t,int w,int h)
{return x>=l && x<l+w && y>=t && y<t+h;}
static void recall_net_append(const char *text)
{
    char *dst=recall_net.field?recall_net.port:recall_net.host;
    size_t cap=recall_net.field?sizeof(recall_net.port):sizeof(recall_net.host);
    size_t count=strlen(text),existing=recall_net.replace?0:strlen(dst);
    if(!count || count>=cap-existing) {
        snprintf(recall_net.notice,sizeof(recall_net.notice),"FIELD TOO LONG OR EMPTY");return;
    }
    for(size_t i=0;i<count;++i) {
        if(!(text[i]>='0' && text[i]<='9') && !(recall_net.field==0 && text[i]=='.')) {
            snprintf(recall_net.notice,sizeof(recall_net.notice),"USE DIGITS AND IPV4 DOTS ONLY");return;
        }
    }
    memcpy(dst+existing,text,count+1);recall_net.replace=0;
    recall_net.notice[0]=0;recall_net.dirty=1;
}
static int recall_network_event(const SDL_Event *event,SDL_Window *main)
{
    int own=recall_net.id && event_window_id(event)==recall_net.id;
    if(!own && event->type==SDL_KEYDOWN && event->key.keysym.sym==SDLK_n &&
        (event->key.keysym.mod&KMOD_CTRL) && (event->key.keysym.mod&KMOD_ALT) &&
        !(event->key.keysym.mod&(KMOD_SHIFT|KMOD_GUI))) {
        if(!event->key.repeat)recall_network_show(main);
        return 1;
    }
    if(!own)return 0;
    recall_net.dirty=1;
    if(event->type==SDL_WINDOWEVENT && event->window.event==SDL_WINDOWEVENT_CLOSE) {
        recall_network_close();return 1;
    }
    if(event->type==SDL_MOUSEBUTTONDOWN && event->button.button==SDL_BUTTON_LEFT) {
        int x=event->button.x,y=event->button.y;
        if(recall_net_hit(x,y,20,78,350,34)){recall_net.field=0;recall_net.replace=1;}
        else if(recall_net_hit(x,y,390,78,150,34)){recall_net.field=1;recall_net.replace=1;}
        else if(recall_net_hit(x,y,20,126,126,34))recall_network_apply();
        else if(recall_net_hit(x,y,158,126,190,34)) {
            /* Test the applied endpoint, never an unsaved draft. */
            RecallSender *s=recall_network_sender;unsigned port;
            if(!recall_port_parse(recall_net.port,&port)||port!=s->port||strcmp(recall_net.host,s->host))
                snprintf(recall_net.notice,sizeof(recall_net.notice),"APPLY THE DESTINATION BEFORE TESTING");
            else {
                int ok=recall_network_test(s);
                snprintf(recall_net.notice,sizeof(recall_net.notice),"%s",ok?"TEST SENT - WATCH HR RECEIVE LED":"TEST SEND FAILED");
            }
        }
        else if(recall_net_hit(x,y,360,126,140,34)) {
            snprintf(recall_net.host,sizeof(recall_net.host),"127.0.0.1");
            snprintf(recall_net.port,sizeof(recall_net.port),"9011");recall_network_apply();
        }
        else if(recall_net_hit(x,y,20,358,288,34)) {
            RecallSender *s=recall_network_sender;
            s->transport_source=(s->transport_source+1)%3;
            s->transport_valid=0;
            snprintf(recall_net.notice,sizeof(recall_net.notice),"%s",
                recall_sender_save(s)?"SCORE SOURCE SAVED":"SCORE CHANGED, SETTINGS SAVE FAILED");
        }
        else if(recall_net_hit(x,y,512,126,140,34))spectral_show(main);
        else if(recall_net_hit(x,y,662,126,90,34))recall_network_close();
        return 1;
    }
    if(event->type==SDL_KEYDOWN) {
        SDL_Keycode key=event->key.keysym.sym;SDL_Keymod mod=event->key.keysym.mod;
        if(key==SDLK_ESCAPE){recall_network_close();return 1;}
        if(key==SDLK_TAB){recall_net.field=!recall_net.field;recall_net.replace=1;return 1;}
        if(key==SDLK_RETURN||key==SDLK_KP_ENTER){recall_network_apply();return 1;}
        if((mod&KMOD_CTRL)&&key==SDLK_a){recall_net.replace=1;return 1;}
        if((mod&KMOD_CTRL)&&key==SDLK_v){char *clip=SDL_GetClipboardText();if(clip){recall_net.replace=1;recall_net_append(clip);SDL_free(clip);}return 1;}
        if(key==SDLK_BACKSPACE||key==SDLK_DELETE) {
            char *dst=recall_net.field?recall_net.port:recall_net.host;size_t n=strlen(dst);
            if(recall_net.replace||key==SDLK_DELETE)dst[0]=0;else if(n)dst[n-1]=0;
            recall_net.replace=0;return 1;
        }
        if(!(mod&(KMOD_CTRL|KMOD_ALT|KMOD_GUI))) {
            char digit[2]={0,0};
            if(key>=SDLK_0&&key<=SDLK_9)digit[0]=(char)key;
            else if(key>=SDLK_KP_1&&key<=SDLK_KP_9)digit[0]=(char)('1'+key-SDLK_KP_1);
            else if(key==SDLK_KP_0)digit[0]='0';
            else if(key==SDLK_PERIOD||key==SDLK_KP_PERIOD)digit[0]='.';
            if(digit[0])recall_net_append(digit);
        }
    }
    return 1;
}
