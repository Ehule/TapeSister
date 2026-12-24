/* Nonmodal Duet editor, using the same bitmap font and keys as HR Network. */
static struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    Uint32 id,last;
    char host[16],notice[72];
    int replace;
} du_net;
static SDL_RWops *du_pref(const char *mode){
    char path[1200],*dir=SDL_GetPrefPath("TapeSister","Duets");
    if(!dir)return NULL;
    int n=snprintf(path,sizeof path,"%sTessa-IP.txt",dir);
    SDL_free(dir);
    return n>0 && n<(int)sizeof path?SDL_RWFromFile(path,mode):NULL;
}
static void du_restore(void){
    SDL_RWops *f=du_pref("rb");
    if(!f)return;
    char ip[17]={0};
    size_t n=SDL_RWread(f,ip,1,16);
    SDL_RWclose(f);
    if(n && n<16 && strlen(ip)==n && du_private_ip(ip))du_connect_ip(ip,48722);
}
static void du_apply(int enable){
    if(atomic_load(&duet.record)){strcpy(du_net.notice,"STOP RECORDING BEFORE CHANGING THE LINK");return;}
    if(enable){
        if(!du_private_ip(du_net.host)){strcpy(du_net.notice,"ENTER TESSA'S PRIVATE IPV4 ADDRESS");return;}
        if(!du_connect_ip(du_net.host,48722)){strcpy(du_net.notice,"COULD NOT START NETWORK OR CRYPTO SERVICE");return;}
    }else du_shutdown();
    SDL_RWops *f=du_pref("wb");
    size_t n=enable?strlen(du_net.host):0;
    int ok=f && (!n || SDL_RWwrite(f,du_net.host,1,n)==n);
    if(f && SDL_RWclose(f))ok=0;
    strcpy(du_net.notice,!ok?"SESSION ONLY - COULD NOT SAVE":enable?"SAVED - WILL RECONNECT IN LISTEN ONLY":"DISCONNECTED - AUTO CONNECT OFF");
    du_net.replace=1;
}
static void du_net_close(void){
    if(du_net.renderer)SDL_DestroyRenderer(du_net.renderer);
    if(du_net.window)SDL_DestroyWindow(du_net.window);
    memset(&du_net,0,sizeof du_net);
}
static void du_net_show(SDL_Window *parent){
    if(du_net.window){SDL_RaiseWindow(du_net.window);return;}
    int display=SDL_GetWindowDisplayIndex(parent);
    if(display<0)display=0;
    du_net.window=SDL_CreateWindow("TapeSister - Tessa Duet",SDL_WINDOWPOS_CENTERED_DISPLAY(display),
        SDL_WINDOWPOS_CENTERED_DISPLAY(display),768,432,SDL_WINDOW_ALWAYS_ON_TOP);
    if(du_net.window)du_net.renderer=SDL_CreateRenderer(du_net.window,-1,SDL_RENDERER_SOFTWARE);
    if(!du_net.renderer){du_net_close();return;}
    du_net.id=SDL_GetWindowID(du_net.window);
    if(duet.worker)SDL_strlcpy(du_net.host,duet.host,sizeof du_net.host);
    du_net.replace=1;
    SDL_RaiseWindow(du_net.window);
}
static void du_text(int x,int y,const char *value,int bright){
    credits_text(du_net.renderer,x,y,value,bright?231:159,bright?215:145,bright?234:177,2);
}
static const SDL_Rect du_buttons[]={{20,78,296,36},{328,78,126,36},{466,78,158,36},{636,78,110,36},
    {20,314,156,36},{188,314,126,36},{326,314,124,36},{462,314,100,36},{574,314,174,36}};
static void du_net_draw(void){
    if(!du_net.window || SDL_GetTicks()-du_net.last<120)return;
    du_net.last=SDL_GetTicks();
    SDL_Renderer *r=du_net.renderer;
    SDL_SetRenderDrawColor(r,22,15,29,255);SDL_RenderClear(r);
    du_text(20,18,"TESSA DUET / NETWORK LINK",1);
    du_text(20,52,"TESSA IPV4",0);du_text(328,52,"TRUSTED LAN ONLY   /   UDP 48722",0);
    const char *labels[]={du_net.host,"CONNECT","DISCONNECT","CLOSE","LISTEN ONLY","PAIR +","ARM","MUTE","CONTROLS"};
    for(int i=0;i<9;i++){
        SDL_Rect rect=du_buttons[i];
        SDL_SetRenderDrawColor(r,i?75:44,i?48:64,i?84:69,255);SDL_RenderFillRect(r,&rect);
        du_text(rect.x+10,rect.y+11,labels[i],1);
    }
    char msg[96];
    unsigned ip=atomic_load(&duet.local_ip),pair=atomic_load(&duet.pair)*2+1;
    if(ip)snprintf(msg,sizeof msg,"THIS TAPESISTER IP    %u.%u.%u.%u",ip>>24,(ip>>16)&255,(ip>>8)&255,ip&255);
    else strcpy(msg,"CONNECT TO SEE THIS PC'S ROUTE TO TESSA");
    du_text(20,140,msg,1);
    int online=atomic_load(&duet.online),linked=atomic_load(&duet.linked);
    const char *state=!duet.worker?"OFF":atomic_load(&duet.network_error)?"NETWORK ERROR - RETRY CONNECT":
        online?"CONNECTED":linked?"LINKED - WAITING FOR INPUT":"LOOKING FOR TESSA";
    snprintf(msg,sizeof msg,"%s   %s",state,duet.worker?duet.host:"");
    credits_text(r,20,174,msg,linked?122:248,linked?221:187,linked?196:105,2);
    char source[40];
    if(atomic_load(&duet.internal))strcpy(source,"FX / TESSA SEND");
    else snprintf(source,sizeof source,"INPUT %u/%u",pair,pair+1);
    snprintf(msg,sizeof msg,"%s   %s   /   %s   /   DRY SEND %s",source,
        !duet.worker?"OFF":atomic_load(&duet.has_input)?"READY":"CHECK INPUT",
        atomic_load(&duet.muted)?"MUTED":atomic_load(&duet.armed)?"ARMED":"LISTEN ONLY",
        atomic_load(&duet.hearing)?"ON":"OFF");
    du_text(20,210,msg,1);
    du_text(20,250,"TESSA LIVE > SESSION   /   ENTER THIS PC'S IP THERE",0);
    du_text(20,278,du_net.notice,1);
    du_text(20,372,"CTRL+ALT   A ARM   L LISTEN   M MUTE   H SHARE DRY",0);
    du_text(20,400,"F9 / SOURCES / TESSA RETURN   1 PERCUSSION  2 BASS  3 MELODIC",0);
    SDL_RenderPresent(r);
}
static int du_net_event(SDL_Window *parent,const SDL_Event *ev){
    if(ev->type==SDL_KEYDOWN && ev->key.keysym.sym==SDLK_t &&
       (ev->key.keysym.mod&KMOD_CTRL) && (ev->key.keysym.mod&KMOD_ALT)){
        if(!ev->key.repeat)du_net_show(parent);
        return 1;
    }
    if(!du_net.id || event_window_id(ev)!=du_net.id)return 0;
    if(ev->type==SDL_DROPFILE || ev->type==SDL_DROPTEXT){SDL_free(ev->drop.file);return 1;}
    if(ev->type==SDL_WINDOWEVENT && ev->window.event==SDL_WINDOWEVENT_CLOSE)du_net_close();
    if(ev->type==SDL_MOUSEBUTTONDOWN && ev->button.button==SDL_BUTTON_LEFT){
        SDL_Point pt={ev->button.x,ev->button.y};
        for(int i=0;i<9;i++)if(SDL_PointInRect(&pt,&du_buttons[i])){
            if(!i)du_net.replace=1;
            else if(i<=2)du_apply(i==1);
            else if(i==3)du_net_close();
            else if(!duet.worker)strcpy(du_net.notice,"CONNECT FIRST");
            else if(i==8)du_menu(du_net.window);
            else {
                static const int ids[]={2,5,1,3};
                du_action(ids[i-4]);
                du_net.notice[0]=0;
                if(i==6 && !atomic_load(&duet.armed))strcpy(du_net.notice,"ARM NEEDS A CONNECTED PEER AND LIVE INPUT");
            }
            break;
        }
    }
    if(ev->type!=SDL_KEYDOWN)return 1;
    SDL_Keycode key=ev->key.keysym.sym;unsigned mod=ev->key.keysym.mod;
    if((mod&KMOD_CTRL && mod&KMOD_ALT) || (mod&KMOD_SHIFT && key==SDLK_BACKSPACE))return 0;
    if(key==SDLK_ESCAPE){du_net_close();return 1;}
    if(key==SDLK_RETURN || key==SDLK_KP_ENTER){if(!ev->key.repeat)du_apply(1);return 1;}
    du_net.notice[0]=0;
    if((mod&KMOD_CTRL) && key==SDLK_a){du_net.replace=1;return 1;}
    if((mod&KMOD_CTRL) && key==SDLK_v){
        char *clip=SDL_GetClipboardText();
        if(clip && du_private_ip(clip)){strcpy(du_net.host,clip);du_net.replace=0;}
        else strcpy(du_net.notice,"PASTE A PRIVATE IPV4 ADDRESS");
        SDL_free(clip);return 1;
    }
    size_t n=du_net.replace?0:strlen(du_net.host);
    if(key==SDLK_BACKSPACE || key==SDLK_DELETE){
        du_net.host[n && key==SDLK_BACKSPACE?n-1:0]=0;du_net.replace=0;return 1;
    }
    char c=0;
    if(key>=SDLK_0 && key<=SDLK_9)c=(char)key;
    if(key>=SDLK_KP_1 && key<=SDLK_KP_9)c=(char)('1'+key-SDLK_KP_1);
    if(key==SDLK_KP_0)c='0';
    if(key==SDLK_PERIOD || key==SDLK_KP_PERIOD)c='.';
    if(c && n<15){du_net.host[n]=c;du_net.host[n+1]=0;du_net.replace=0;}
    return 1;
}
