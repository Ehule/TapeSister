/* One instrument. Networking, disk and the projector preview stay on the UI
 * thread. Only copy the bounded recipe and grid across the audio lock. */
enum { SP_W=796, SP_H=610 };
static struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    TsRecallSocket *socket;
    TsSpectralRecipe p;
    uint8_t frame[TS_SP_N];
    Uint32 id,session,sent,ack,last_rx,last_tx,last_draw,retry;
    int initialized,valid,hold,run,drag,error;
    unsigned port;
    char host[16],notice[65];
} sp;
static const char *const sp_note[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
static const char *const sp_scale[]={"MINOR PENT","MINOR","MAJOR","DORIAN","PHRYGIAN","ROOT + 5","OCTAVES","CUSTOM"};
static const char *const sp_mode[]={"NORMAL","SCREEN","MULTIPLY","OVERLAY","DARKEN","LIGHTEN","DIFFERENCE"};
static const char *const sp_fm[]={"HARMONIC","FREE","OFF"};
static void spectral_close(void)
{
    if(sp.renderer)SDL_DestroyRenderer(sp.renderer);
    if(sp.window)SDL_DestroyWindow(sp.window);
    sp.renderer=NULL;sp.window=NULL;sp.id=0;sp.drag=0;
}
static void spectral_disconnect(void)
{
    ts_recall_close(sp.socket);
    sp.socket=NULL;sp.sent=sp.ack=sp.retry=sp.last_rx=0;
    sp.error=0;
    if(!sp.hold)sp.valid=0;
}
static void spectral_show(SDL_Window *parent)
{
    if(!sp.initialized){sp.p=ts_spectral_default();sp.initialized=1;}
    if(sp.window){SDL_RaiseWindow(sp.window);return;}
    int d=parent?SDL_GetWindowDisplayIndex(parent):0;
    if(d<0)d=0;
    sp.window=SDL_CreateWindow("TapeSister - Spectral Return",SDL_WINDOWPOS_CENTERED_DISPLAY(d),
        SDL_WINDOWPOS_CENTERED_DISPLAY(d),SP_W,SP_H,SDL_WINDOW_ALWAYS_ON_TOP);
    if(sp.window)sp.renderer=SDL_CreateRenderer(sp.window,-1,SDL_RENDERER_SOFTWARE);
    if(!sp.renderer){spectral_close();return;}
    sp.id=SDL_GetWindowID(sp.window);sp.last_draw=0;
    SDL_RaiseWindow(sp.window);
}
static void sp_apply(SDL_AudioDeviceID device,AudioState *a,int transport)
{
    if(device)SDL_LockAudioDevice(device);
    ts_spectral_configure(&a->spectral,&sp.p,sp.valid?sp.frame:NULL);
    if(transport)ts_spectral_run(&a->spectral,sp.run);
    if(device)SDL_UnlockAudioDevice(device);
    sp.last_draw=0;
}
static void sp_preset(int save)
{
    char path[TS_RUNTIME_PATH_MAX+40],tmp[TS_RUNTIME_PATH_MAX+60],why[128];
    int len=snprintf(path,sizeof path,"%s.spectral",config_file_path());
    if(len<=0 || (size_t)len>=sizeof path)return;
    snprintf(tmp,sizeof tmp,"%s.tmp",path);
    TsSpectralRecipe p=sp.p;
    int image=sp.valid,ok=0;
    FILE *f=fopen(save?tmp:path,save?"wb":"rb");
    if(save && f){
        ok=fprintf(f,"SP1 %u %u %d %d %d %d %d %d %d %d %d %d\n",p.seed,p.mask,p.root,p.scale,
            p.blend,p.fm,p.mix,p.projector,p.volume,p.seconds,p.automatic,image)>0;
        if(image && fwrite(sp.frame,1,TS_SP_N,f)!=TS_SP_N)ok=0;
        if(fclose(f))ok=0;
        if(ok)ok=finish_atomic_file(tmp,path,why,sizeof why);
        if(!ok)remove(tmp);
    }else if(f){
        uint8_t data[TS_SP_N];
        ok=fscanf(f,"SP1 %10u %4u %3d %3d %3d %3d %3d %3d %3d %3d %3d %3d",&p.seed,&p.mask,&p.root,
           &p.scale,&p.blend,&p.fm,&p.mix,&p.projector,&p.volume,&p.seconds,&p.automatic,&image)==12 &&
           fgetc(f)=='\n' && ts_spectral_valid(&p) && (image==0 || (image==1 && fread(data,1,TS_SP_N,f)==TS_SP_N)) && fgetc(f)==EOF;
        fclose(f);
        if(ok){
            sp.p=p;sp.valid=sp.hold=image;
            if(image)memcpy(sp.frame,data,sizeof data);
        }
    }
    snprintf(sp.notice,sizeof sp.notice,"%s",save?(ok?"SAVED RECIPE + CURRENT INPUT":"SAVE FAILED"):
        (!ok?"NO VALID SAVED RECIPE":image?"RECALLED / INPUT HELD":"RECALLED / TILE ONLY"));
}
static void sp_box(int x,int y,int w,int h,int r,int g,int b)
{
    SDL_Rect rect={x,y,w,h};
    SDL_SetRenderDrawColor(sp.renderer,(Uint8)r,(Uint8)g,(Uint8)b,255);
    SDL_RenderFillRect(sp.renderer,&rect);
}
static void sp_text(int x,int y,const char *s,int bright)
{
    credits_text(sp.renderer,x,y,s,bright?245:178,bright?212:157,bright?178:194,2);
}
static void sp_button(int x,int y,int w,const char *s,int lit)
{
    sp_box(x,y,w,33,lit?130:62,lit?60:43,lit?39:78);
    sp_text(x+9,y+10,s,1);
}
static const int sp_keyx[]={0,1,2,3,4,6,7,8,9,10,11,12};
static SDL_Rect sp_key(int k)
{
    int black=sp_keyx[k]&1;
    return (SDL_Rect){20+sp_keyx[k]*54-(black?29:0)+black*54,362,black?58:106,black?49:81};
}
static void sp_draw(const TsSpectral *s,Uint32 now)
{
    if(!window_drawable(sp.window) || (sp.last_draw && now-sp.last_draw<48))return;
    sp.last_draw=now;
    SDL_SetRenderDrawColor(sp.renderer,24,16,32,255);SDL_RenderClear(sp.renderer);
    char t[100];
    sp_text(20,17,"SPECTRAL RETURN / FM BUS",1);
    sp_text(360,17,sp.hold?"HELD":!sp.run?"READY":sp.error?"TX ERROR":sp.valid?"RX LIVE":"WAIT HR",1);
    sp_button(502,8,118,sp.run?"STOP":"RUN",sp.run);
    sp_button(628,8,148,"HR NETWORK",0);
    for(int y=0;y<TS_SP_H;y++)for(int x=0;x<TS_SP_W;x++){
        int v=s->grid[y*TS_SP_W+x];
        sp_box(20+x*10,55+y*8,10,8,12+v*240/255,6+v*v/315,14+v*v/510);
    }
    for(int k=1;k<12;k++)sp_box(20+40*k,55,1,192,33,19,29);
    if(sp.run)sp_box(20,55+(int)(190*s->row),480,2,251,225,174);
    for(int k=0;k<12;k++)sp_text(27+40*k,254,sp_note[k],(sp.p.mask>>k)&1);
    snprintf(t,sizeof t,"SEED %08X",sp.p.seed);sp_button(516,55,260,t,0);
    snprintf(t,sizeof t,"BLEND %s",sp_mode[sp.p.blend]);sp_button(516,95,260,t,0);
    snprintf(t,sizeof t,"FM %s",sp_fm[sp.p.fm]);sp_button(516,135,260,t,0);
    sp_button(516,175,124,sp.hold?"HELD":"HOLD",sp.hold);
    sp_button(650,175,126,sp.p.automatic?"AUTO ON":"AUTO OFF",sp.p.automatic);
    sp_button(516,215,124,"SAVE",0);sp_button(650,215,126,"RECALL",0);
    snprintf(t,sizeof t,"ROOT %s",sp_note[sp.p.root]);sp_button(20,285,148,t,0);
    snprintf(t,sizeof t,"SCALE %s",sp_scale[sp.p.scale]);sp_button(178,285,272,t,0);
    snprintf(t,sizeof t,"SWEEP %2d S",sp.p.seconds);sp_button(460,285,166,t,0);
    sp_button(636,285,140,"RESET",0);
    sp_text(20,334,"NOTE MASK",1);
    snprintf(t,sizeof t,"ANCHOR %s / CLICK KEYS TO INCLUDE OR EXCLUDE",sp_note[ts_spectral_anchor(&sp.p)]);
    sp_text(198,334,t,0);
    for(int black=0;black<=1;black++)for(int k=0;k<12;k++)if((sp_keyx[k]&1)==black){
        SDL_Rect q=sp_key(k);int on=!!(sp.p.mask&(1u<<k)),lit=0;
        for(int i=0;i<TS_SP_VOICES;i++)if(s->running && s->voice[i].held && s->voice[i].note%12==k)lit=1;
        int v=black?23:84;
        sp_box(q.x,q.y,q.w,q.h,on?(black?151:222):v,on?(black?74:153):v-4,on?(black?46:100):v+12);
        if(lit)sp_box(q.x+3,q.y+2,q.w-6,5,247,250,178);
        int c=on && !black?32:240;
        credits_text(sp.renderer,q.x+q.w/2-9,q.y+q.h-22,sp_note[k],c,c,c,2);
    }
    const char *title[]={"ARCHIVE MIX","PROJECT","VOLUME"};
    int value[]={sp.p.mix,sp.p.projector,sp.p.volume};
    for(int j=0;j<3;j++){
        int x=20+j*256;
        snprintf(t,sizeof t,"%s %d%%",title[j],value[j]);sp_text(x,465,t,1);
        sp_box(x,492,236,13,65,47,79);
        sp_box(x,492,236*value[j]/(j==1?65:100),13,213,123,73);
    }
    snprintf(t,sizeof t,"%s / CYCLE %u / %s:%u",sp.run?"RUNNING":"STOPPED",s->cycles,
        recall_network_sender?recall_network_sender->host:"LOCAL",recall_network_sender?recall_network_sender->port:9011);
    sp_text(20,523,t,1);
    sp_text(20,552,*sp.notice?sp.notice:"SEED REROLLS / RIGHT CLICK BACK / CTRL C OR V COPY PASTE SEED",0);
    sp_text(20,579,"ESC HIDES / SPACE RUN OR STOP / SHIFT BACKSPACE PANIC",0);
    SDL_RenderPresent(sp.renderer);
}
static void spectral_poll(SDL_AudioDeviceID device,AudioState *audio,RecallSender *peer)
{
    if(!sp.initialized || (!sp.run && !sp.window && !sp.socket))return;
    Uint32 now=SDL_GetTicks();
    TsSpectral snapshot;
    if(device)SDL_LockAudioDevice(device);
    snapshot=audio->spectral;
    int paused=audio->engine_stopped;
    if(device)SDL_UnlockAudioDevice(device);
    if(sp.run && !snapshot.running)sp.run=0;
    if(!sp.run || paused || strcmp(sp.host,peer->host) || sp.port!=peer->port){
        if(sp.socket){spectral_disconnect();sp_apply(device,audio,0);return;}
    }
    if(sp.run && !paused && peer->configured){
        if(!sp.socket && (!sp.retry || now-sp.retry>=1000)){
            sp.retry=now;sp.socket=ts_recall_open(peer->host,peer->port);
            sp.error=!sp.socket;
            snprintf(sp.host,sizeof sp.host,"%s",peer->host);sp.port=peer->port;
            sp.session=(uint32_t)SDL_GetPerformanceCounter()|1u;sp.last_tx=now-100;
        }
        if(sp.socket && now-sp.last_tx>=83){
            sp.last_tx=now;
            sp.error=!ts_recall_project(sp.socket,sp.session,++sp.sent,snapshot.cycles,snapshot.grid,
                (uint8_t)fminf(255,snapshot.rms*1900),(uint8_t)(snapshot.brightness*255),
                (uint8_t)(sp.p.projector*255/100),sp.p.automatic);
        }
        uint8_t data[TS_SP_N];
        if(sp.socket && ts_recall_ingest(sp.socket,sp.session,sp.sent,&sp.ack,data)){
            sp.last_rx=now;sp.error=0;
            if(!sp.hold){
                int changed=!sp.valid || memcmp(sp.frame,data,sizeof data);
                sp.valid=1;memcpy(sp.frame,data,sizeof data);
                if(changed && sp.p.mix)sp_apply(device,audio,0);
            }
        }
        if(sp.valid && !sp.hold && now-sp.last_rx>1200){
            sp.valid=0;sp_apply(device,audio,0);
        }
    }
    if(sp.window){
        if(!snapshot.running)ts_spectral_configure(&snapshot,&sp.p,sp.valid?sp.frame:NULL);
        sp_draw(&snapshot,now);
    }
}
static void sp_slider(int x)
{
    int k=sp.drag-1,max=k==1?65:100;
    int value=SDL_clamp(x-20-256*k,0,236);
    int *fields[]={&sp.p.mix,&sp.p.projector,&sp.p.volume};
    *fields[k]=(value*max+118)/236;
}
static int spectral_event(const SDL_Event *e,SDL_Window *main,SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui)
{
    if(e->type==SDL_KEYDOWN && e->key.keysym.sym==SDLK_k &&
        (e->key.keysym.mod&KMOD_CTRL) && (e->key.keysym.mod&KMOD_ALT)){
        if(!e->key.repeat)spectral_show(main);
        return 1;
    }
    if(!sp.window || event_window_id(e)!=sp.id)return 0;
    sp.last_draw=0;
    int transport=0;
    if(e->type==SDL_WINDOWEVENT && e->window.event==SDL_WINDOWEVENT_CLOSE){spectral_close();return 1;}
    if(e->type==SDL_MOUSEBUTTONUP)sp.drag=0;
    if(e->type==SDL_KEYDOWN && !e->key.repeat){
        if(e->key.keysym.sym==SDLK_ESCAPE){spectral_close();return 1;}
        if(e->key.keysym.sym==SDLK_BACKSPACE && (e->key.keysym.mod&KMOD_SHIFT)){
            sp.run=0;sp_apply(device,audio,1);suspend_dsp_engine(device,audio,ui);return 1;
        }
        if((e->key.keysym.mod&KMOD_CTRL) && e->key.keysym.sym==SDLK_c){
            char hex[9];snprintf(hex,sizeof hex,"%08X",sp.p.seed);
            snprintf(sp.notice,sizeof sp.notice,"%s",SDL_SetClipboardText(hex)?"COPY FAILED":"SEED COPIED");
            return 1;
        }
        if((e->key.keysym.mod&KMOD_CTRL) && e->key.keysym.sym==SDLK_v){
            char *hex=SDL_GetClipboardText();
            if(hex && strlen(hex)==8 && strspn(hex,"0123456789ABCDEFabcdef")==8){
                sp.p.seed=(uint32_t)strtoul(hex,NULL,16);
                snprintf(sp.notice,sizeof sp.notice,"SEED SET / STOP AND RUN TO RESTART");
            }else snprintf(sp.notice,sizeof sp.notice,"PASTE EIGHT HEX DIGITS");
            SDL_free(hex);
        }
        if(e->key.keysym.sym==SDLK_SPACE)transport=1;
    }else if(e->type==SDL_MOUSEMOTION && sp.drag && (e->motion.state&SDL_BUTTON_LMASK))sp_slider(e->motion.x);
    else if(e->type==SDL_MOUSEBUTTONDOWN){
        int x=e->button.x,y=e->button.y,dir=e->button.button==SDL_BUTTON_RIGHT?-1:1;
        sp.notice[0]=0;
        if(recall_net_hit(x,y,502,8,118,33))transport=1;
        else if(recall_net_hit(x,y,628,8,148,33)){recall_network_show(main);return 1;}
        else if(recall_net_hit(x,y,516,55,260,33))sp.p.seed=dir>0?sp.p.seed*1664525u+1013904223u:(sp.p.seed-1013904223u)*4276115653u;
        else if(recall_net_hit(x,y,516,95,260,33))sp.p.blend=(sp.p.blend+dir+TS_SP_BLENDS)%TS_SP_BLENDS;
        else if(recall_net_hit(x,y,516,135,260,33))sp.p.fm=(sp.p.fm+dir+3)%3;
        else if(recall_net_hit(x,y,516,175,124,33)){
            if(sp.valid)sp.hold=!sp.hold;
            else snprintf(sp.notice,sizeof sp.notice,"WAIT FOR A LIVE HOSTILE RECALL FRAME");
        }
        else if(recall_net_hit(x,y,650,175,126,33))sp.p.automatic=!sp.p.automatic;
        else if(recall_net_hit(x,y,516,215,124,33)){sp_preset(1);return 1;}
        else if(recall_net_hit(x,y,650,215,126,33))sp_preset(0);
        else if(recall_net_hit(x,y,20,285,148,33)){
            sp.p.root=(sp.p.root+dir+12)%12;
            unsigned m=sp.p.mask;
            sp.p.mask=dir>0?((m<<1)|(m>>11))&4095u:(m>>1)|((m&1u)<<11);
        }
        else if(recall_net_hit(x,y,178,285,272,33)){
            sp.p.scale=sp.p.scale==TS_SP_CUSTOM?(dir>0?0:TS_SP_SCALES-1):(sp.p.scale+dir+TS_SP_SCALES)%TS_SP_SCALES;
            sp.p.mask=ts_spectral_mask(sp.p.root,sp.p.scale);
        }
        else if(recall_net_hit(x,y,460,285,166,33))sp.p.seconds=SDL_clamp(sp.p.seconds+dir,3,90);
        else if(recall_net_hit(x,y,636,285,140,33)){sp.p=ts_spectral_default();sp.hold=0;}
        else if(y>=362 && y<443){
            SDL_Point pt={x,y};int hit=-1;
            for(int k=0;k<12;k++){SDL_Rect rect=sp_key(k);if(SDL_PointInRect(&pt,&rect)){hit=k;if(sp_keyx[k]&1)break;}}
            if(hit>=0){
                unsigned mask=sp.p.mask^(1u<<hit);
                if(mask){sp.p.mask=mask;sp.p.scale=TS_SP_CUSTOM;}
                else snprintf(sp.notice,sizeof sp.notice,"KEEP AT LEAST ONE KEY");
            }
        }
        else if(x>=20 && x<768 && y>=458 && y<516){sp.drag=1+(x-20)/256;sp_slider(x);}
    }else return 1;
    if(transport){
        if(!sp.run && (!device || !ts_audio_output_is_available() || audio->engine_stopped)){
            snprintf(sp.notice,sizeof sp.notice,"ENABLE AUDIO AND RESUME DSP BEFORE RUN");return 1;
        }
        sp.run=!sp.run;
        spectral_disconnect();
    }
    sp_apply(device,audio,transport);
    return 1;
}
