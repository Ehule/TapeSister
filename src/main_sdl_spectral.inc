/* The pad recipes, photographs, network and textures belong to the UI.
   The audio thread only sees prepared strips and running oscillators. */
enum { SP_W=1232, SP_H=680, SP_ALL=(1<<TS_SP_PADS)-1, SP_X=784 };
typedef struct {
    TsSpectralRecipe p;
    int locked;
    TsSpectralPhoto frozen;
} SpPad;
typedef struct {
    SpPad pad[TS_SP_PADS];
    int selected, length, overlay;
    uint32_t random;
} SpBank;
static TsSpectralMixer sp_mixer;
static struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture;
    TsRecallSocket *socket;
    SpBank bank;
    TsSpectralPhoto live,view;
    TsRecallPreview preview;
    TsSpectralField field[TS_SP_PADS];
    uint8_t gray[TS_SP_N];
    Uint32 id,session,sent,ack,last_rx,last_color,last_tx,last_draw,retry,last_step;
    unsigned run,port,previous_cycle,cycles;
    int initialized,filter,monitor,layer,drag,error,leader,dirty;
    float scan;
    char host[16],notice[96];
} sp;
static const char sp_keys[]="QWERASDFZXCV";
static const char *const sp_note[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
static const char *const sp_scale[]={"MINOR PENT","MINOR","MAJOR","DORIAN","PHRYGIAN","ROOT + 5","OCTAVES","CUSTOM"};
static const char *const sp_mode[]={"NORMAL","SCREEN","MULTIPLY","OVERLAY","DARKEN","LIGHTEN","DIFFERENCE"};
static const char *const sp_fm[]={"HARMONIC","FREE","OFF"};
static SpPad *sp_current(void){return &sp.bank.pad[sp.bank.selected];}
static TsSpectralRecipe sp_tuning_recipe(void)
{return sp.initialized?sp_current()->p:ts_spectral_default();}
static unsigned sp_bit(void){return 1u<<sp.bank.selected;}
static const TsSpectralPhoto *sp_input(const SpPad *pad)
{return pad->frozen.width?&pad->frozen:sp.live.width?&sp.live:NULL;}

static uint32_t sp_next(SpBank *b)
{
    b->random=b->random*1664525u+1013904223u;
    return b->random;
}
static void sp_prepare(unsigned bits)
{
    for(int i=0;i<TS_SP_PADS;i++)if(bits&(1u<<i)){
        const SpPad *pad=&sp.bank.pad[i];
        ts_spectral_prepare(&sp.field[i],&pad->p,sp_input(pad),i==sp.bank.selected?&sp.view:NULL);
    }
    if(bits&sp_bit())sp.dirty=1;
    sp.last_draw=0;
}
static void sp_init(void)
{
    if(sp.initialized)return;
    sp.bank.overlay=38;sp.bank.length=8;sp.leader=-1;
    sp.bank.random=ts_spectral_default().seed;
    for(int i=0;i<TS_SP_PADS;i++){
        sp.bank.pad[i].p=ts_spectral_default();
        if(i)sp.bank.pad[i].p.seed=sp_next(&sp.bank);
    }
    sp.initialized=1;sp_prepare(SP_ALL);
}
static void spectral_close(void)
{
    if(sp.texture)SDL_DestroyTexture(sp.texture);
    if(sp.renderer)SDL_DestroyRenderer(sp.renderer);
    if(sp.window)SDL_DestroyWindow(sp.window);
    sp.texture=NULL;sp.renderer=NULL;sp.window=NULL;sp.id=0;sp.drag=0;
    sp.monitor=0;
}
static void spectral_disconnect(void)
{
    ts_recall_close(sp.socket);sp.socket=NULL;
    sp.sent=sp.ack=sp.retry=sp.last_rx=sp.last_color=0;
    sp.preview.sequence=sp.preview.count=0;
    memset(sp.preview.seen,0,sizeof sp.preview.seen);
    sp.error=0;sp.live.width=sp.live.height=0;sp.leader=-1;
}
static void spectral_show(SDL_Window *parent)
{
    sp_init();
    if(sp.window){SDL_RaiseWindow(sp.window);return;}
    int d=parent?SDL_GetWindowDisplayIndex(parent):0;
    if(d<0)d=0;
    SDL_Rect area;float scale=1;
    if(!SDL_GetDisplayUsableBounds(d,&area))
        scale=SDL_clamp(fminf((area.w-20.f)/SP_W,(area.h-48.f)/SP_H),.5f,1.f);
    sp.window=SDL_CreateWindow("TapeSister - Spectral Return",SDL_WINDOWPOS_CENTERED_DISPLAY(d),
        SDL_WINDOWPOS_CENTERED_DISPLAY(d),(int)(SP_W*scale),(int)(SP_H*scale),SDL_WINDOW_ALWAYS_ON_TOP);
    if(sp.window)sp.renderer=SDL_CreateRenderer(sp.window,-1,SDL_RENDERER_SOFTWARE);
    if(!sp.renderer){spectral_close();return;}
    SDL_RenderSetLogicalSize(sp.renderer,SP_W,SP_H);
    sp.texture=SDL_CreateTexture(sp.renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,384,216);
    if(!sp.texture){spectral_close();return;}
    sp.id=SDL_GetWindowID(sp.window);sp.last_draw=0;sp.dirty=1;
    SDL_RaiseWindow(sp.window);
}
static void sp_publish(SDL_AudioDeviceID device,AudioState *audio,unsigned changed)
{
    if(device)SDL_LockAudioDevice(device);
    audio->spectral=&sp_mixer;
    for(int i=0;i<TS_SP_PADS;i++)if((changed&sp.run)&(1u<<i))
        ts_spectral_attach(&sp_mixer.pad[i],&sp.bank.pad[i].p,&sp.field[i]);
    if(sp.run!=sp_mixer.playing)ts_spectral_play(&sp_mixer,sp.run);
    if(device)SDL_UnlockAudioDevice(device);
    sp.last_draw=0;
}
static void sp_create(SDL_AudioDeviceID device,AudioState *audio)
{
    unsigned replace=0;int made=0;
    for(int i=0;i<TS_SP_PADS;i++)if(!sp.bank.pad[i].locked){
        sp.bank.pad[i].p.seed=sp_next(&sp.bank);
        replace|=1u<<i;made++;
    }
    sp_prepare(replace);
    sp_publish(device,audio,replace);
    snprintf(sp.notice,sizeof sp.notice,"CREATED %d / KEPT %d LOCKED",made,TS_SP_PADS-made);
}
static int sp_toggle(SDL_AudioDeviceID device,AudioState *audio,int i,int layer)
{
    unsigned bit=1u<<i;
    if(!(sp.run&bit) && (!device || !ts_audio_output_is_available() || audio->engine_stopped)){
        snprintf(sp.notice,sizeof sp.notice,"ENABLE AUDIO / RESUME DSP BEFORE PLAY");
        return 0;
    }
    if(sp.run&bit)sp.run&=~bit;
    else sp.run=layer?sp.run|bit:bit;
    sp.leader=-1;
    sp_prepare(bit);sp_publish(device,audio,bit);
    return 1;
}

#include "main_sdl_spectral_store.inc"
#include "main_sdl_spectral_draw.inc"

static void sp_update_live(SDL_AudioDeviceID device,AudioState *a)
{
    unsigned changed=0;
    for(int i=0;i<TS_SP_PADS;i++)if(!sp.bank.pad[i].frozen.width)changed|=1u<<i;
    sp_prepare(changed);sp_publish(device,a,changed);
}
static void sp_link(SDL_AudioDeviceID device,AudioState *a,RecallSender *peer,Uint32 now,
                    int lead,float level,float brightness)
{
    if(!sp.socket && (!sp.retry || now-sp.retry>=1000)){
        sp.retry=now;sp.socket=ts_recall_open(peer->host,peer->port);
        sp.error=!sp.socket;
        snprintf(sp.host,sizeof sp.host,"%s",peer->host);sp.port=peer->port;
        sp.session=(uint32_t)SDL_GetPerformanceCounter()|1u;sp.last_tx=now-100;
    }
    if(!sp.socket)return;
    if(now-sp.last_tx>=83){
        sp.last_tx=now;
        const TsSpectralRecipe *p=&sp.bank.pad[lead].p;
        sp.error=!ts_recall_project(sp.socket,sp.session,++sp.sent,sp.cycles,sp.field[lead].grid,
            (uint8_t)fminf(255,level*1900),(uint8_t)(brightness*255),
            sp.run?(uint8_t)(p->projector*255/100):0,sp.run && p->automatic);
        if(!sp.error)ts_recall_request_preview(sp.socket,sp.session,sp.sent);
    }
    int changed=ts_recall_receive(sp.socket,sp.session,sp.sent,&sp.ack,sp.gray,&sp.preview,&sp.live);
    if(changed){sp.last_rx=now;sp.error=0;}
    if(changed&2){sp.last_color=now;sp_update_live(device,a);}
    else if((changed&1) && (sp.live.width!=384 || now-sp.last_color>1100)){
        sp.live.width=48;sp.live.height=24;
        for(int i=0;i<TS_SP_N;i++)sp.live.rgb[i]=0xff000000u+sp.gray[i]*0x10101u;
        sp_update_live(device,a);
    }
    if(sp.live.width && now-sp.last_rx>1200){
        sp.live.width=sp.live.height=0;sp_update_live(device,a);
    }
}
/* The selected pad drives the filter. Its raw, unmasked row is independent
   of the generated tile, its mix amount, and whether any synth is running. */
static void sp_feed_filter(SDL_AudioDeviceID device,AudioState *a,float row)
{
    const TsSpectralField *f=&sp.field[sp.bank.selected];
    float light[48]={0};
    if(f->photo_rows){
        float pos=SDL_clamp(row,0,1)*(f->photo_rows-1);
        int y=(int)pos,y2=SDL_min(y+1,f->photo_rows-1);
        for(int x=0;x<48;x++){
            float v=f->photo[y*48+x];
            light[x]=(v+(pos-y)*(f->photo[y2*48+x]-v))/255.f;
        }
    }
    if(device)SDL_LockAudioDevice(device);
    TsMatrixEffects *fx=&a->sister.matrix_effects;
    fx->photo_valid=sp.filter && f->photo_rows;
    fx->photo_mask=sp.filter && f->photo_rows?sp_current()->p.mask:0;
    memcpy(fx->photo_row,light,sizeof light);
    if(device)SDL_UnlockAudioDevice(device);
}
static void spectral_poll(SDL_AudioDeviceID device,AudioState *a,RecallSender *peer)
{
    int filter=0;
    const TsMatrixControls *c=&a->sister.matrix.controls;
    if(c->enabled)for(int i=0;i<ts_fx_limit(c) && !filter;i++){
        const TsMatrixEffectControls *v=ts_matrix_effect_at(c,i);
        if(!v || !v->enabled)continue;
        if(v->type==TS_MATRIX_FX_SPECTRAL)filter=1;
        if(v->type==TS_MATRIX_FX_MODULATOR)for(unsigned j=0;j<v->modulation.count;j++)
            if(v->modulation.lane[j].enabled && v->modulation.lane[j].driver>=TS_DRIVER_LIGHT)filter=1;
    }
    if(!filter && c->enabled)filter=ts_rack_has(c,TS_MATRIX_FX_SPECTRAL);
    if(!filter && !sp.filter && !sp.run && !sp.window && !sp.socket)return;
    sp_init();
    Uint32 now=SDL_GetTicks();
    int selected=sp.bank.selected,lead=selected;
    unsigned notes=0;
    float row=0,level=0,brightness=0;
    if(device)SDL_LockAudioDevice(device);
    int paused=a->engine_stopped;
    sp.run=sp_mixer.playing;
    if(sp.run){
        if(!(sp.run&sp_bit()))for(int i=0;i<TS_SP_PADS;i++)if(sp.run&(1u<<i)){lead=i;break;}
        TsSpectral *s=&sp_mixer.pad[lead];
        if(sp.leader==lead && s->cycles!=sp.previous_cycle)sp.cycles++;
        sp.previous_cycle=s->cycles;sp.leader=lead;
        level=s->rms;brightness=s->brightness;
        if(lead==selected){
            row=s->row;
            for(int i=0;i<TS_SP_VOICES;i++)if(s->voice[i].held)notes|=1u<<(s->voice[i].note%12);
        }
    }else sp.leader=-1;
    if(device)SDL_UnlockAudioDevice(device);
    int was_filter=sp.filter;
    sp.filter=filter && !paused;
    int connect=!paused && peer->configured && (sp.run || sp.filter || sp.monitor);
    if(sp.socket && (!connect || strcmp(peer->host,sp.host) || sp.port!=peer->port)){
        spectral_disconnect();sp_update_live(device,a);
    }
    if(connect)sp_link(device,a,peer,now,lead,level,brightness);
    if(!(sp.run&sp_bit()) && (sp.filter || sp.monitor)){
        if(sp.last_step)sp.scan=fmodf(sp.scan+SDL_min(now-sp.last_step,250u)*.001f/sp_current()->p.seconds,2);
        row=1-fabsf(sp.scan-1);
    }
    sp.last_step=now;
    if(sp.filter || was_filter)sp_feed_filter(device,a,row);
    if(sp.window)sp_draw(notes,row,now);
}

static void sp_slider(int x)
{
    int k=sp.drag-1,max=k==2?65:100;
    TsSpectralRecipe *p=&sp_current()->p;
    int *fields[]={&p->mix,&sp.bank.overlay,&p->projector,&p->volume};
    int value=SDL_clamp(x-16-192*k,0,176);
    *fields[k]=(value*max+88)/176;
}
static void sp_copy_mask(SDL_AudioDeviceID device,AudioState *a)
{
    TsSpectralRecipe from=sp_current()->p;
    unsigned bits=0;
    for(int i=0;i<TS_SP_PADS;i++)if(!sp.bank.pad[i].locked){
        TsSpectralRecipe *p=&sp.bank.pad[i].p;
        p->root=from.root;p->scale=from.scale;p->mask=from.mask;
        bits|=1u<<i;
    }
    sp_prepare(bits);sp_publish(device,a,bits);
    snprintf(sp.notice,sizeof sp.notice,"MASK COPIED TO UNLOCKED PADS");
}
static void sp_pad_action(SDL_AudioDeviceID device,AudioState *a,int i,int lock,int mod)
{
    sp.bank.selected=i;
    sp_prepare(sp_bit());
    if(lock)sp_current()->locked^=1;
    else if(!(mod&KMOD_CTRL))sp_toggle(device,a,i,sp.layer || (mod&KMOD_SHIFT));
}
static int spectral_event(const SDL_Event *e,SDL_Window *main,SDL_AudioDeviceID device,AudioState *a,
                          TsUiState *ui,TsInstrument *bank,TsSamplePages *pages)
{
    if(e->type==SDL_KEYDOWN && e->key.keysym.sym==SDLK_k &&
       (e->key.keysym.mod&KMOD_CTRL) && (e->key.keysym.mod&KMOD_ALT)){
        if(!e->key.repeat)spectral_show(main);
        return 1;
    }
    if(!sp.window || event_window_id(e)!=sp.id)return 0;
    sp.last_draw=0;
    SpPad *pad=sp_current();TsSpectralRecipe *p=&pad->p;
    if(e->type==SDL_WINDOWEVENT && e->window.event==SDL_WINDOWEVENT_CLOSE){spectral_close();return 1;}
    if(e->type==SDL_MOUSEBUTTONUP)sp.drag=0;
    if(e->type==SDL_KEYDOWN && !e->key.repeat){
        int mod=e->key.keysym.mod;SDL_Keycode key=e->key.keysym.sym;
        sp.notice[0]=0;
        if(key==SDLK_ESCAPE){spectral_close();return 1;}
        if(key==SDLK_BACKSPACE){
            sp.run=0;sp_publish(device,a,0);
            if(mod&KMOD_SHIFT)suspend_dsp_engine(device,a,ui);
            return 1;
        }
        if(key==SDLK_SPACE){sp_toggle(device,a,sp.bank.selected,1);return 1;}
        if(key==SDLK_RETURN){sp_create(device,a);return 1;}
        if(key==SDLK_l){pad->locked^=1;return 1;}
        if((mod&KMOD_CTRL) && key==SDLK_c){
            char hex[9];snprintf(hex,sizeof hex,"%08X",p->seed);
            snprintf(sp.notice,sizeof sp.notice,"%s",SDL_SetClipboardText(hex)?"COPY FAILED":"SEED COPIED");
            return 1;
        }
        if((mod&KMOD_CTRL) && key==SDLK_v){
            char *hex=SDL_GetClipboardText();
            if(hex && strlen(hex)==8 && strspn(hex,"0123456789ABCDEFabcdef")==8){
                p->seed=(uint32_t)strtoul(hex,NULL,16);
                snprintf(sp.notice,sizeof sp.notice,"SEED SET / STOP AND RUN TO RESTART");
            }else snprintf(sp.notice,sizeof sp.notice,"PASTE EIGHT HEX DIGITS");
            SDL_free(hex);
        }else{
            if(key>=SDLK_a && key<=SDLK_z){
                const char *k=strchr(sp_keys,'A'+key-SDLK_a);
                if(k)sp_pad_action(device,a,(int)(k-sp_keys),0,mod);
            }
            return 1;
        }
    }else if(e->type==SDL_MOUSEMOTION && sp.drag && (e->motion.state&SDL_BUTTON_LMASK))sp_slider(e->motion.x);
    else if(e->type==SDL_MOUSEBUTTONDOWN){
        int x=e->button.x,y=e->button.y,dir=e->button.button==SDL_BUTTON_RIGHT?-1:1;
        sp.notice[0]=0;
        for(int i=0;i<TS_SP_PADS;i++){
            SDL_Rect q=sp_rect(i);
            if(recall_net_hit(x,y,q.x,q.y,q.w,q.h)){
                sp_pad_action(device,a,i,dir<0 || (x>=q.x+62 && y<q.y+29),SDL_GetModState());
                return 1;
            }
        }
#define SP_HIT(l,t,w) recall_net_hit(x,y,l,t,w,33)
        if(SP_HIT(400,10,98)){sp_toggle(device,a,sp.bank.selected,1);return 1;}
        if(SP_HIT(506,10,126)){sp.run=0;sp_publish(device,a,0);return 1;}
        if(SP_HIT(640,10,130)){recall_network_show(main);return 1;}
        if(SP_HIT(SP_X,10,136)){sp_create(device,a);return 1;}
        if(SP_HIT(929,10,132)){sp_preset(1,device,a);return 1;}
        if(SP_HIT(1070,10,146)){sp_preset(0,device,a);return 1;}
        if(SP_HIT(SP_X,393,210)){sp.layer^=1;return 1;}
        if(SP_HIT(1002,393,214)){pad->locked^=1;return 1;}
        if(SP_HIT(SP_X,438,164)){sp.bank.length=SDL_clamp(sp.bank.length+dir,1,32);return 1;}
        if(SP_HIT(956,438,260)){sp_to_sample(device,ui,bank,pages);return 1;}
        if(SP_HIT(556,56,214))p->drone^=1;
        else if(SP_HIT(556,94,214))p->seed=dir>0?p->seed*1664525u+1013904223u:(p->seed-1013904223u)*4276115653u;
        else if(SP_HIT(556,132,214))p->blend=(p->blend+dir+TS_SP_BLENDS)%TS_SP_BLENDS;
        else if(SP_HIT(556,170,214))p->fm=(p->fm+dir+3)%3;
        else if(SP_HIT(556,208,214))p->detail=(p->detail+dir+TS_SP_DETAIL)%TS_SP_DETAIL;
        else if(SP_HIT(556,246,214))p->seconds=SDL_clamp(p->seconds+dir,3,90);
        else if(SP_HIT(556,284,103)){
            if(pad->frozen.width)pad->frozen.width=pad->frozen.height=0;
            else if(sp.live.width)pad->frozen=sp.live;
            else snprintf(sp.notice,sizeof sp.notice,"MONITOR A LIVE PHOTO BEFORE FREEZING");
        }else if(SP_HIT(667,284,103))p->automatic^=1;
        else if(SP_HIT(556,322,214)){
            if(!sp.filter)sp.monitor^=1;
            else snprintf(sp.notice,sizeof sp.notice,"BYPASS THE SPECTRAL RETURN CARD TO END FX INPUT");
        }else if(SP_HIT(16,393,124)){
            p->root=(p->root+dir+12)%12;
            unsigned m=p->mask;
            p->mask=dir>0?((m<<1)|(m>>11))&4095u:(m>>1)|((m&1u)<<11);
        }else if(SP_HIT(148,393,234)){
            p->scale=p->scale==TS_SP_CUSTOM?(dir>0?0:TS_SP_SCALES-1):(p->scale+dir+TS_SP_SCALES)%TS_SP_SCALES;
            p->mask=ts_spectral_mask(p->root,p->scale);
        }else if(SP_HIT(390,393,240)){sp_copy_mask(device,a);return 1;}
        else if(SP_HIT(638,393,132)){
            *p=ts_spectral_default();pad->frozen.width=pad->frozen.height=0;
        }else if(y>=438 && y<512){
            SDL_Point pt={x,y};int hit=-1;
            for(int k=0;k<12;k++){SDL_Rect q=sp_key(k);if(SDL_PointInRect(&pt,&q)){hit=k;if(sp_keyx[k]&1)break;}}
            if(hit>=0){
                unsigned mask=p->mask^(1u<<hit);
                if(mask){p->mask=mask;p->scale=TS_SP_CUSTOM;}
                else snprintf(sp.notice,sizeof sp.notice,"KEEP AT LEAST ONE KEY");
            }
        }else if(x>=16 && x<768 && y>=524 && y<588){sp.drag=1+(x-16)/192;sp_slider(x);}
        else return 1;
#undef SP_HIT
    }else return 1;
    sp_prepare(sp_bit());sp_publish(device,a,sp_bit());
    return 1;
}
