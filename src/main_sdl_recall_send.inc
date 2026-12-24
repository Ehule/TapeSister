#include "tapesister/recall_osc.h"

/* All network configuration, telemetry and socket operations belong to the UI
 * thread. Audio callbacks continue to collect hits/levels exactly as before. */
typedef struct {uint32_t id,session,sequence,total;uint64_t generation;} RecallBus;
typedef struct {
    TsRecallSocket *socket;
    Uint32 last_poll,retry,last_epoch,last_tx;
    uint64_t sent,failed;
    char host[16],message[128];
    unsigned port,active;
    int transport_source,transport_playing,transport_valid;
    uint32_t transport_session,transport_seq,transport_ms;
    int initialized,configured,matrix_enabled,has_sends,last_failed;
    RecallBus bus[TS_MATRIX_EFFECT_CAPACITY];
    RecallBus *extra;TsRecallReading *readings;
    int extra_count;
} RecallSender;

static RecallSender *recall_network_sender;
static int recall_ipv4_valid(const char *s)
{
    if(!s)return 0;
    unsigned octet[4]={0};
    for(unsigned i=0;i<4;++i) {
        unsigned n=0;
        if(s[0]=='0' && s[1]>='0' && s[1]<='9')return 0;
        while(*s>='0' && *s<='9') {
            if(++n>3 || (octet[i]=octet[i]*10u+(unsigned)(*s-'0'))>255)return 0;
            ++s;
        }
        if(!n)return 0;
        if(i<3){if(*s!='.')return 0;++s;}
    }
    return !*s && octet[0]>0 && octet[0]<224;
}
static int recall_port_parse(const char *s,unsigned *out)
{
    if(!s || !*s)return 0;
    unsigned n=0;
    for(;*s;++s) {
        if(*s<'0'||*s>'9')return 0;
        n=n*10u+(unsigned)(*s-'0');if(n>65535u)return 0;
    }
    if(!n)return 0;
    *out=n;return 1;
}
static int recall_network_path(char *path,size_t size)
{
    int n=snprintf(path,size,"%s.hr-network",config_file_path());
    return n>0 && (size_t)n<size;
}
static void recall_sender_disconnect(RecallSender *s)
{
    ts_recall_close(s->socket);s->socket=NULL;s->retry=0;
    memset(s->bus,0,sizeof(s->bus));s->active=0;
    free(s->extra);free(s->readings);s->extra=NULL;s->readings=NULL;s->extra_count=0;
}
static int recall_sender_configure(RecallSender *s,const char *host,const char *port)
{
    unsigned number;
    if(!recall_ipv4_valid(host)||!recall_port_parse(port,&number))return 0;
    if(s->configured && !strcmp(s->host,host) && s->port==number)return 1;
    char address[16];snprintf(address,sizeof(address),"%s",host);
    recall_sender_disconnect(s);
    snprintf(s->host,sizeof(s->host),"%s",address);s->port=number;
    s->configured=1;s->initialized=1;s->sent=s->failed=0;s->last_failed=0;
    snprintf(s->message,sizeof(s->message),"DESTINATION SET");
    return 1;
}
static void recall_sender_init(RecallSender *s)
{
    if(s->initialized)return;
    char host[16]="127.0.0.1",port[6]="9011",path[TS_RUNTIME_PATH_MAX+32];
    int bad_saved=0;
    if(recall_network_path(path,sizeof(path))) {
        FILE *file=fopen(path,"r");
        if(file) {
            char h[16],p[6],extra[12]={0};unsigned parsed;
            int fields=fscanf(file,"%15s %5s %11s",h,p,extra);
            if((fields==2 || (fields==3 && (!strcmp(extra,"gallery") || !strcmp(extra,"mosaic")))) &&
                recall_ipv4_valid(h) && recall_port_parse(p,&parsed)) {
                if(fields==3)s->transport_source=!strcmp(extra,"gallery")?1:2;
                snprintf(host,sizeof(host),"%s",h);snprintf(port,sizeof(port),"%s",p);
            } else bad_saved=1;
            fclose(file);
        }
    }
    const char *env_host=SDL_getenv("TAPESISTER_RECALL_HOST");
    const char *env_port=SDL_getenv("TAPESISTER_RECALL_PORT");
    if(!recall_sender_configure(s,env_host?env_host:host,env_port?env_port:port)) {
        s->initialized=1;s->configured=0;
        snprintf(s->host,sizeof(s->host),"%s",host);s->port=9011;
        snprintf(s->message,sizeof(s->message),"INVALID ENVIRONMENT DESTINATION - OPEN NETWORK LINK");
        s->last_failed=1;
    } else if(bad_saved && !env_host && !env_port)
        snprintf(s->message,sizeof(s->message),"INVALID SAVED DESTINATION - USING LOCAL DEFAULT");
#ifdef TS_LIVE_TEST_REVISION
    fprintf(stderr,"TapeSister Network Link v1 build=%s destination=%s:%u configured=%d\n",
        TS_LIVE_TEST_REVISION,s->host,s->port,s->configured);
#else
    fprintf(stderr,"TapeSister Network Link v1 destination=%s:%u configured=%d\n",
        s->host,s->port,s->configured);
#endif
}
static int recall_sender_save(RecallSender *s)
{
    char path[TS_RUNTIME_PATH_MAX+32],temp[TS_RUNTIME_PATH_MAX+64],error[128];
    if(!recall_network_path(path,sizeof(path)))return 0;
    int n=snprintf(temp,sizeof(temp),"%s.%lu.tmp",path,(unsigned long)SDL_GetTicks());
    if(n<0 || (size_t)n>=sizeof(temp))return 0;
    FILE *file=fopen(temp,"w");if(!file)return 0;
    int ok=fprintf(file,"%s\n%u\n%s",s->host,s->port,
        s->transport_source==1?"gallery\n":s->transport_source==2?"mosaic\n":"")>0;
    if(fclose(file))ok=0;
    if(!ok){remove(temp);return 0;}
    return finish_atomic_file(temp,path,error,sizeof(error));
}
static int recall_sender_open(RecallSender *s,Uint32 now,int force)
{
    if(!s->configured)return 0;
    if(s->socket)return 1;
    if(!force && s->retry && now-s->retry<1000)return 0;
    s->retry=now;
    s->socket=ts_recall_open(s->host,s->port);
    if(!s->socket) {
        ++s->failed;s->last_failed=1;
        snprintf(s->message,sizeof(s->message),"UDP SOCKET OPEN FAILED - RETRYING");
        return 0;
    }
    s->retry=0;
    return 1;
}
static void recall_sender_record(RecallSender *s,int success,Uint32 now,int test)
{
    if(success) {
        ++s->sent;s->last_tx=now;s->last_failed=0;
        snprintf(s->message,sizeof(s->message),"%s",test?
            "TEST DATAGRAM SENT - CHECK HR RX LED":"UDP DATAGRAMS ACCEPTED BY OS");
    } else {
        ++s->failed;s->last_failed=1;
        snprintf(s->message,sizeof(s->message),"UDP SEND FAILED - CHECK DESTINATION / ROUTE");
    }
}
static int recall_network_test(RecallSender *s)
{
    Uint32 now=SDL_GetTicks();
    if(!recall_sender_open(s,now,1))return 0;
    /* Send zero is recognized as receive activity by Hostile Recall but is
     * never assigned to a pulse, level or media cue. No transport needed. */
    int ok=ts_recall_send(s->socket,0,0,0,0,0,0);
    recall_sender_record(s,ok,now,1);return ok;
}
static int recall_network_activity(void)
{
    RecallSender *s=recall_network_sender;
    if(!s)return 0;
    if(s->last_failed)return -1;
    return s->sent && SDL_GetTicks()-s->last_tx<700u ? 1 : 0;
}

static void recall_send_poll(RecallSender *sender,SDL_AudioDeviceID device,AudioState *audio)
{
    recall_sender_init(sender);
    TsMatrixEffects *effects=&audio->sister.matrix_effects;
    sender->matrix_enabled=audio->sister.matrix.controls.enabled;
    sender->has_sends=effects->recall_mask!=0 || ts_rack_has(&audio->sister.matrix.controls,TS_MATRIX_FX_RECALL);
    int sends=sender->matrix_enabled && sender->has_sends;
    if(!sends && !sender->transport_source) {
        if(sender->socket)recall_sender_disconnect(sender);
        return;
    }
    Uint32 now=SDL_GetTicks();
    if(now-sender->last_poll<32)return;
    sender->last_poll=now;
    if(!recall_sender_open(sender,now,0))return;
    if(sender->transport_source) {
        double position=0,length=0;
        int playing=0,valid=0;
        if(device)SDL_LockAudioDevice(device);
        if(sender->transport_source==1)
            valid=ts_gallery_transport(audio->gallery,&position,&length,&playing);
        else if(audio->mosaic) {
            position=audio->mosaic->time;
            playing=audio->mosaic->playing!=0;
            valid=1;
        }
        if(device)SDL_UnlockAudioDevice(device);
        sender->transport_valid=valid && isfinite(position) && position>=0 && position<=86400;
        if(sender->transport_valid) {
            if(!sender->transport_session)
                sender->transport_session=(uint32_t)SDL_GetPerformanceCounter()|1u;
            sender->transport_ms=(uint32_t)llround(position*1000);
            sender->transport_playing=playing;
            uint32_t duration=length>0 && length<=86400?(uint32_t)llround(length*1000):0;
            int ok=ts_recall_transport(sender->socket,sender->transport_session,
                ++sender->transport_seq,sender->transport_source,playing,sender->transport_ms,duration);
            recall_sender_record(sender,ok,now,0);
        }
    }
    if(!sends){sender->active=0;return;}
    TsRecallReading reads[TS_MATRIX_EFFECT_CAPACITY];
    int extra=ts_rack_count(&audio->sister.matrix.controls);
    if(extra!=sender->extra_count) {
        RecallBus *bus=extra?calloc((size_t)extra,sizeof(*bus)):NULL;
        TsRecallReading *values=extra?calloc((size_t)extra,sizeof(*values)):NULL;
        if(extra && (!bus || !values)){free(bus);free(values);extra=0;}
        else {
            int keep=SDL_min(extra,sender->extra_count);
            if(keep)memcpy(bus,sender->extra,(size_t)keep*sizeof(*bus));
            free(sender->extra);free(sender->readings);
            sender->extra=bus;sender->readings=values;sender->extra_count=extra;
        }
    }
    if(device)SDL_LockAudioDevice(device);
    for(int slot=0;slot<TS_MATRIX_EFFECT_CAPACITY;++slot)reads[slot]=ts_matrix_recall_take(effects,slot);
    for(int i=0;i<extra;++i)sender->readings[i]=ts_matrix_recall_take(effects,TS_MATRIX_EFFECT_CAPACITY+i);
    if(device)SDL_UnlockAudioDevice(device);

    sender->active=0;
    int success=0,failures=0;
    for(int slot=0;slot<TS_MATRIX_EFFECT_CAPACITY+extra;++slot) {
        int i=slot-TS_MATRIX_EFFECT_CAPACITY;
        TsRecallReading r=i<0?reads[slot]:sender->readings[i];
        RecallBus *bus=i<0?&sender->bus[slot]:&sender->extra[i];
        if(!r.id){bus->id=0;continue;}
        ++sender->active;
        if(r.id!=bus->id || r.generation!=bus->generation) {
            if(!sender->last_epoch)sender->last_epoch=(uint32_t)SDL_GetPerformanceCounter();
            bus->id=r.id;
            bus->generation=r.generation;
            bus->session=++sender->last_epoch;
            bus->sequence=bus->total=0;
        }
        bus->total+=r.hits;
        int ok=ts_recall_send(sender->socket,r.id,bus->session,++bus->sequence,
                       bus->total,r.hits,r.level);
        if(ok)++success;else ++failures;
    }
    if(success){sender->sent+=(unsigned)(success-1);recall_sender_record(sender,1,now,0);}
    if(failures){sender->failed+=(unsigned)(failures-1);recall_sender_record(sender,0,now,0);}
}

#include "main_sdl_recall_network.inc"
