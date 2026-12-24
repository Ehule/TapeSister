/* Stage 02. One producer and one consumer per ring. The callback only sees
 * samples, counters and bounded voice commands. Pairing, analysis, sockets
 * and recording are owned by the worker. Stage 09 dry audio is opt-in. */
#ifdef _WIN32
#include <ws2tcpip.h>
#include <bcrypt.h>
typedef SOCKET DuSocket;
#define DU_INVALID INVALID_SOCKET
#define du_close closesocket
#else
#include <sys/socket.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <fcntl.h>
typedef int DuSocket;
#define DU_INVALID (-1)
#define du_close close
#endif
#include <stdatomic.h>
#include <stdint.h>
#include <string.h>

enum {DU_RING=131072, DU_Q=128, DU_VOICES=12, DU_MAX_HOP=1920};
typedef struct {
    float left,right,tessa,mixl,mixr,part[4];
    uint32_t frame,rate,generation,record,played,played_at;
} DuSample;
typedef struct {
    uint32_t generation,id,role,shape,start,expire,duration,hz,peak,ratio,depth,rise;
} DuNote;
typedef struct {
    DuNote note;
    uint32_t age,noise,release;
    double phase;
    float lp,hp;
    double mod_phase,frequency,amount,index,ratio,air;
} DuVoice;
typedef struct {
    _Atomic unsigned enabled,online,armed,muted,monitor,pair,cap,record,generation;
    _Atomic unsigned produced,consumed,queued,read,overruns,missed,io_error,shutdown;
    _Atomic unsigned rate,has_input,internal,recorded,mutemask,hearing,audio_error;
    DuSample samples[DU_RING];
    DuNote notes[DU_Q];
    /* audio thread */
    unsigned tick,epoch,played,played_at,holdoff,level_frames,input_rate;
    double level;
    float dry,limit;
    DuVoice voice[DU_VOICES];
    /* main/worker only, immutable while running */
    char host[32],dir[1024];
    unsigned port;
    unsigned char key[32],audio_key[32];
    _Atomic unsigned supports_audio,linked,local_ip,network_error;
    int automatic;
    SDL_Thread *worker;
} Duet;
static Duet duet;

static void du_disarm(void) {
    atomic_store(&duet.hearing,0);
    atomic_store(&duet.armed,0);
    atomic_fetch_add(&duet.generation,1);
}
static void du_release(DuVoice *v,unsigned rate) {
    if(v->note.id && !v->release)v->release=rate*18/1000;
}
/* Stage 10: two renewable voices in the Reply stem. Even shapes are FM,
 * odd shapes air. Updates slew towards targets without retriggering attack,
 * resetting oscillator phase or allocating extra voices. */
static int du_held(DuNote n){return !n.role && n.shape>=6 && n.shape<=9;}
static void du_play(Duet *d,DuNote e) {
    if(du_held(e)){
        for(unsigned i=0;i<DU_VOICES;i++){
            DuVoice *v=&d->voice[i];
            if(v->note.id && !v->release && du_held(v->note) && v->note.shape/2==e.shape/2){
                v->note=e;v->age=0;
                d->played=e.id;d->played_at=d->tick;return;
            }
        }
    }
    for(unsigned i=0;i<DU_VOICES;i++)if(!d->voice[i].note.id){
        d->voice[i]=(DuVoice){.note=e,.noise=e.id*2654435761u};
        d->played=e.id;d->played_at=d->tick;return;
    }
    atomic_fetch_add(&d->missed,1);
}
static float du_voice(DuVoice *v,unsigned rate){
    DuNote *n=&v->note;
    if(!n->id)return 0;
    if(du_held(*n)){
        const double tau=6.283185307179586;
        const double slew=1./(.065*rate);
        if(!v->frequency){
            v->frequency=.01*n->hz;v->ratio=.01*n->ratio;
            v->air=n->shape&1;v->index=.01*n->depth;
        }
        v->frequency+=(.01*n->hz-v->frequency)*slew;
        v->ratio+=(.01*n->ratio-v->ratio)*slew;
        v->index+=(.01*n->depth-v->index)*slew;
        v->air+=((n->shape&1)-v->air)*slew;
        /* If renewals stop, decay to zero even when the link is still up. */
        double tail=(n->duration-v->age)/(.30*rate);
        double target=.0001*n->peak*(tail<1?tail:1);
        double rise=n->rise>30?n->rise:30;
        v->amount+=(target-v->amount)*(target>v->amount?2000./(rate*rise):slew);
        v->phase+=tau*v->frequency/rate;
        v->mod_phase+=tau*fmin(.44*rate,v->frequency*v->ratio)/rate;
        if(v->phase>=tau)v->phase-=tau;
        if(v->mod_phase>=tau)v->mod_phase-=tau;
        uint32_t r=v->noise;r^=r<<13;r^=r>>17;r^=r<<5;v->noise=r;
        v->lp+=((float)(r/2147483648.-1.)-v->lp)*.24f;
        v->hp+=(v->lp-v->hp)*.048f;
        double tone=.84*sin(v->phase+v->index*sin(v->mod_phase))+.16*sin(2*v->phase);
        double noise=2.1*(v->lp-v->hp);
        double level=v->amount*(tail<.1?10*tail:1);
        if(v->release){level*=(double)v->release/(rate*18/1000);if(!--v->release)n->id=0;}
        if(++v->age>=n->duration)n->id=0;
        return (float)(level*(tone+(noise-tone)*v->air));
    }
    double t=(double)v->age/rate,a=t*1000/n->rise;
    double env=(a<1?a:1)*(1-(double)v->age/n->duration);
    double hz=.01*n->hz, ph=v->phase,x=0;
    if(n->shape==1||n->shape==3||n->shape==4){
        uint32_t r=v->noise;r^=r<<13;r^=r>>17;r^=r<<5;v->noise=r;
        float z=(float)(r/2147483648.0-1);
        v->lp+=(z-v->lp)*.24f;v->hp+=(v->lp-v->hp)*.048f;
        x=n->shape==1?(v->lp-v->hp)*1.8:n->shape==3?.72*z+.28*sin(ph):.65*(z-v->lp);
    }else if(n->shape==2) {
        hz+=115*exp(-43*t);x=sin(ph);
    }else{
        double fm=.01*n->depth*exp(-4*t)*sin(ph*.01*n->ratio);
        x=.77*sin(ph+fm)+.17*sin(2.007*ph)+.06*sin(3*ph);
    }
    if(n->shape>=2)env*=exp(-(n->shape==2?14:n->shape==5?5:24)*t);
    else env*=exp(-1.8*t);
    v->phase+=6.283185307179586*hz/rate;
    if(v->release){env*=(double)v->release/(rate*18/1000);if(!--v->release)n->id=0;}
    if(++v->age>=n->duration)n->id=0;
    return (float)(x*env*n->peak*.0001);
}
static float du_bound(float x){return !isfinite(x)?0:x<-.99f?-.99f:x>.99f?.99f:x;}
/* In Canvas mode render exactly once, before the master. Defer publication
 * to the network/recording worker until the real final mix is available.
 * Only the ASIO callback touches this preallocated block. */
typedef struct { unsigned count,internal,direct_return,feedback; DuSample frame[DU_RING]; } DuReturn;
static DuReturn du_return;
static float du_return_sample(const DuSample *x,int role){
    return role==0?x->part[1]:role==1?x->part[2]:x->part[0]+x->part[3];
}
static void du_lead(Duet *d,float l,float r,unsigned rate){
    d->level+=.5*(l*l+r*r);
    if(++d->level_frames>=rate/250){
        if(d->level>d->level_frames*0.00000631){
            d->holdoff=rate/16;
            for(unsigned j=0;j<DU_VOICES;j++)if(!d->voice[j].note.role && !du_held(d->voice[j].note))
                du_release(d->voice+j,rate);
        }
        d->level=0;d->level_frames=0;
    }
    if(d->holdoff)d->holdoff--;
}
/* Capture only the terminal bus. Return synthesis was already staged, so
   the earliest response is a later callback, never a recursive render. */
static void du_send_frame(DuReturn *bus,unsigned at,float l,float r){
    if(!bus->internal || at>=bus->count)return;
    DuSample *x=&bus->frame[at];
    if(!isfinite(l))l=0;
    if(!isfinite(r))r=0;
    x->left=bus->feedback?.25f*tanhf(l):du_bound(l);
    x->right=bus->feedback?.25f*tanhf(r):du_bound(r);
    du_lead(&duet,x->left,x->right,x->rate);
}
static void du_render(const float *in,unsigned channels,float *out,unsigned outputs,
                     unsigned frames,unsigned rate,int stopped,DuReturn *bus) {
    if(bus)bus->count=0;
    Duet *d=&duet;
    if(!atomic_load(&d->enabled))return;
    unsigned pair=atomic_load(&d->pair)*2;
    unsigned internal=bus && bus->internal;
    if(atomic_exchange(&d->internal,internal)!=internal){
        du_disarm();atomic_store(&d->record,0);atomic_store(&d->monitor,0);
        d->dry=0;d->level=0;d->level_frames=d->holdoff=0;
    }
    int valid=(!bus || frames<=DU_RING)&&(internal || (in&&channels>=pair+2))&&outputs>=2&&rate>=16000&&rate<=96000&&rate%50==0&&!stopped;
    atomic_store(&d->has_input,valid);
    if(!valid||d->input_rate!=rate){
        if(d->input_rate){du_disarm();atomic_store(&d->record,0);}
        d->input_rate=valid?rate:0;
        memset(d->voice,0,sizeof d->voice);
        d->level=0;d->level_frames=d->holdoff=0;
        if(!valid)return;
    }
    atomic_store(&d->rate,rate);
    unsigned epoch=atomic_load(&d->generation);
    int armed=atomic_load(&d->armed)&&atomic_load(&d->online)&&!atomic_load(&d->muted);
    if(epoch!=d->epoch||!armed){
        for(unsigned j=0;j<DU_VOICES;j++)du_release(d->voice+j,rate);
        if(epoch!=d->epoch){d->played=d->played_at=d->holdoff=0;d->epoch=epoch;}
    }
    unsigned put=atomic_load(&d->produced),get=atomic_load(&d->consumed);
    unsigned pos=atomic_load(&d->read),end=atomic_load(&d->queued);
    unsigned silent=atomic_load(&d->mutemask);
    for(unsigned j=0;j<DU_VOICES;j++)if(silent&(1u<<d->voice[j].note.role))
        du_release(d->voice+j,rate);
    unsigned record=atomic_load(&d->record);
    float direct=!internal && atomic_load(&d->monitor)?.65f:0.f;
    float cap=.001f*atomic_load(&d->cap);
    for(unsigned i=0;i<frames;i++){
        float l=internal?0:in[i*channels+pair],r=internal?0:in[i*channels+pair+1];
        if(!isfinite(l))l=0;
        if(!isfinite(r))r=0;
        if(!internal)du_lead(d,l,r,rate);
        while(pos!=end){
            DuNote note=d->notes[pos%DU_Q];
            if(armed&&note.generation==epoch&&!(silent&(1u<<note.role))){
                if((int32_t)(note.start-d->tick)>0)break;
                if((int32_t)(d->tick-note.expire)<=0 && (note.role||du_held(note)||!d->holdoff))
                    du_play(d,note);
                else atomic_fetch_add(&d->missed,1);
            }
            pos++;
        }
        float parts[4]={0};
        for(unsigned j=0;j<DU_VOICES;j++){
            DuVoice *voice=d->voice+j;
            unsigned role=voice->note.role;
            if(voice->note.id)parts[role]+=du_voice(voice,rate);
        }
        float v=parts[0]+parts[1]+parts[2]+parts[3];
        if(fabsf(v)>cap){
            float gain=cap/fabsf(v);
            for(int k=0;k<4;k++)parts[k]*=gain;
            v=copysignf(cap,v);
        }
        d->dry+=.002f*(direct-d->dry);
        if(bus){
            ++d->tick;
            bus->frame[i]=(DuSample){l,r,v,d->dry*l,d->dry*r,
                {parts[0],parts[1],parts[2],parts[3]},d->tick,rate,epoch,record,d->played,d->played_at};
            continue;
        }
        float *o=out+i*outputs;
        if(v||d->dry>1e-6f){
            o[0]=du_bound(o[0]+d->dry*l+v);o[1]=du_bound(o[1]+d->dry*r+v);
        }
        d->tick++;
        if(put-get<DU_RING){
            d->samples[put%DU_RING]=(DuSample){l,r,v,o[0],o[1],{parts[0],parts[1],parts[2],parts[3]},d->tick,rate,epoch,record,d->played,d->played_at};
            put++;
        }else{
            atomic_fetch_add(&d->overruns,1);
            if(record){atomic_store(&d->record,0);record=0;atomic_store(&d->io_error,1);}
        }
    }
    atomic_store(&d->read,pos);
    if(bus)bus->count=frames;else atomic_store(&d->produced,put);
}
static void du_audio(const float *in,unsigned channels,float *out,unsigned outputs,
                     unsigned frames,unsigned rate,int stopped){
    du_render(in,channels,out,outputs,frames,rate,stopped,NULL);
}
static void du_return_finish(DuReturn *bus,float *out,unsigned outputs){
    unsigned put=atomic_load(&duet.produced),get=atomic_load(&duet.consumed);
    for(unsigned i=0;i<bus->count;++i){
        DuSample x=bus->frame[i];
        float *o=out+i*outputs;
        /* Direct monitors only the dry instrument. The Canvas owns all three
         * Tessa outputs. Its sends must never be added to 1/2 a second time. */
        if(bus->internal && bus->direct_return)x.mixl=x.mixr=x.tessa;
        if(x.mixl || x.mixr){o[0]=du_bound(o[0]+x.mixl);o[1]=du_bound(o[1]+x.mixr);}
        x.mixl=o[0];x.mixr=o[1];
        if(put-get<DU_RING){duet.samples[put%DU_RING]=x;++put;}
        else{
            atomic_fetch_add(&duet.overruns,1);
            if(x.record){atomic_store(&duet.record,0);atomic_store(&duet.io_error,1);}
        }
    }
    bus->count=bus->internal=bus->direct_return=bus->feedback=0;
    atomic_store(&duet.produced,put);
}

/* HMAC-SHA256 with platform libraries. */
static int du_mac(const void *src,size_t n,unsigned char out[32]){
#ifdef _WIN32
    BCRYPT_ALG_HANDLE a=NULL;BCRYPT_HASH_HANDLE h=NULL;
    int ok=BCryptOpenAlgorithmProvider(&a,BCRYPT_SHA256_ALGORITHM,NULL,BCRYPT_ALG_HANDLE_HMAC_FLAG)==0 &&
       BCryptCreateHash(a,&h,NULL,0,duet.key,32,0)==0 &&
       BCryptHashData(h,(PUCHAR)src,(ULONG)n,0)==0 && BCryptFinishHash(h,out,32,0)==0;
    if(h)BCryptDestroyHash(h);
    if(a)BCryptCloseAlgorithmProvider(a,0);
    return ok;
#else
    typedef unsigned char *(*Mac)(void *,const char *,const char *,const char *,const void *,const void *,size_t,const unsigned char *,size_t,unsigned char *,size_t,size_t *);
    static Mac fn;static void *crypto;
    if(!crypto){crypto=SDL_LoadObject("libcrypto.so.3");if(crypto)fn=(Mac)SDL_LoadFunction(crypto,"EVP_Q_mac");}
    size_t written=0;
    return fn && fn(NULL,"HMAC",NULL,"SHA256",NULL,duet.key,32,src,n,out,32,&written) && written==32;
#endif
}
static int du_valid(char *s,int len){
    unsigned char expected[32];unsigned bad=0;
    if(len<=32||len>=1400||!du_mac(s,(size_t)(len-32),expected))return 0;
    for(int j=0;j<32;j++)bad|=expected[j]^(unsigned char)s[len-32+j];
    s[len-32]=0;return !bad;
}
enum { DU_FILES=7 };
typedef struct {SDL_RWops *f[DU_FILES];unsigned id,frames,rate,n;float data[DU_FILES][1024];} DuFiles;
static int du_header(SDL_RWops *f,unsigned rate,unsigned frames){
    uint32_t header[]={0x46464952,36+8*frames,0x45564157,0x20746d66,16,0x20003,rate,rate*8,0x200008,0x61746164,8*frames};
    return SDL_RWseek(f,0,RW_SEEK_SET)==0&&SDL_RWwrite(f,header,1,44)==44;
}
static int du_flush(DuFiles *w){
    unsigned n=w->n;w->n=0;
    if(!n)return 1;
    for(int i=0;i<DU_FILES;i++)if(SDL_RWwrite(w->f[i],w->data[i],8,n)!=n)return 0;
    w->frames+=n;
    atomic_store(&duet.recorded,w->frames);
    return 1;
}
static void du_finish(DuFiles *w){
    if(!du_flush(w))atomic_store(&duet.io_error,1);
    for(int i=0;i<DU_FILES;i++)if(w->f[i]){
        int ok=du_header(w->f[i],w->rate,w->frames);
        if(SDL_RWclose(w->f[i])||!ok)atomic_store(&duet.io_error,1);
        w->f[i]=NULL;
    }
    w->frames=w->id=0;
}
static void du_write(DuFiles *w,DuSample x){
    if(w->id!=x.record)du_finish(w);
    if(!x.record||atomic_load(&duet.io_error))return;
    if(!w->id){
        const char *names[]={"Terra","Tessa","Mix","Reply","Percussion","Bass","Melodic"};
        w->id=x.record;w->rate=x.rate;
        for(int i=0;i<DU_FILES;i++){
            char path[1280];
            snprintf(path,sizeof path,"%sDuet-%u-%u-%s.wav",duet.dir,x.record,x.frame,names[i]);
            SDL_RWops *check=SDL_RWFromFile(path,"rb");
            if(check){SDL_RWclose(check);goto error;}
            w->f[i]=SDL_RWFromFile(path,"wb");
            if(!w->f[i]||!du_header(w->f[i],x.rate,0))goto error;
        }
    }
    if(x.rate!=w->rate||w->frames>=536860000)goto error;
    float a[]={x.left,x.right,x.tessa,x.tessa,x.mixl,x.mixr,
               x.part[0],x.part[0],x.part[1],x.part[1],x.part[2],x.part[2],x.part[3],x.part[3]};
    for(int i=0;i<DU_FILES;i++)memcpy(w->data[i]+2*w->n,a+2*i,8);
    if(++w->n==512&&!du_flush(w))goto error;
    return;
error:
    atomic_store(&duet.io_error,1);atomic_store(&duet.record,0);du_finish(w);
}

#include "ts_duet_listener.inc"
#include "ts_duet_hearing.inc"
static int du_response(char *buf,unsigned session,unsigned epoch,unsigned sent,unsigned *last,
                       unsigned frame,unsigned rate,unsigned *last_note){
    unsigned peer,seq,ref;int off=0;
    if(sscanf(buf,"S2 %u %u %u%n",&peer,&seq,&ref,&off)!=3||peer!=session||
       seq<=*last||seq>sent||sent-seq>10||frame-ref>rate/4||epoch!=atomic_load(&duet.generation))return 0;
    *last=seq;
    char *p=buf+off;
    while(*p==' '){
        DuNote e={.generation=epoch};off=0;
        if(sscanf(p," %u %u %u %u %u %u %u %u %u %u %u%n",
            &e.id,&e.role,&e.shape,&e.start,&e.expire,&e.duration,&e.hz,&e.peak,
            &e.ratio,&e.depth,&e.rise,&off)!=11||off<=0)break;
        p+=off;
        if(e.id<=*last_note || e.role>3 || (e.shape>5 && (!du_held(e) || e.duration>rate*3/4 || e.duration<rate/3)) || e.start-ref>rate/2 ||
           e.expire-e.start>rate/6 || !e.duration || e.duration>rate*5 ||
           e.hz<2500 || e.hz>200000 || e.peak>1300 || !e.rise || e.rise>500 ||
           e.ratio<20 || e.ratio>800 || e.depth>600)continue;
        *last_note=e.id;
        if(!atomic_load(&duet.armed)||atomic_load(&duet.muted))continue;
        unsigned q=atomic_load(&duet.queued);
        if(q-atomic_load(&duet.read)>=DU_Q){atomic_fetch_add(&duet.missed,1);continue;}
        duet.notes[q%DU_Q]=e;atomic_store(&duet.queued,q+1);
    }
    return 1;
}
#include "ts_duet_pair.inc"
static int du_worker(void *unused){
    (void)unused;
#ifdef _WIN32
    WSADATA ws;
    if(WSAStartup(MAKEWORD(2,2),&ws)){atomic_store(&duet.network_error,1);return -1;}
#endif
    DuSocket sock=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    struct sockaddr_in addr={0};
    addr.sin_family=AF_INET;addr.sin_port=htons((uint16_t)duet.port);addr.sin_addr.s_addr=inet_addr(duet.host);
    if(sock==DU_INVALID||connect(sock,(struct sockaddr *)&addr,sizeof addr)!=0)goto broken;
#ifdef _WIN32
    u_long nb=1;if(ioctlsocket(sock,FIONBIO,&nb))goto broken;
#else
    if(fcntl(sock,F_SETFL,O_NONBLOCK)<0)goto broken;
#endif
    struct sockaddr_in local={0};
#ifdef _WIN32
    int size=sizeof local;
#else
    socklen_t size=sizeof local;
#endif
    if(!getsockname(sock,(struct sockaddr *)&local,&size))
        atomic_store(&duet.local_ip,ntohl(local.sin_addr.s_addr));
#if defined(_WIN32) || defined(DU_OPENSSL)
    DuPair pair={0};
    if(duet.automatic && !du_pair_init(&pair)){du_pair_free(&pair);goto broken;}
#else
    if(duet.automatic)goto broken;
#endif
    float input[DU_MAX_HOP*2];
    unsigned n=0,session=(unsigned)SDL_GetPerformanceCounter(),epoch=0,seq=0,last=0,
        last_note=0,rate=0,last_ack=0,frame=0;
    DuFiles files={0};
    DuConverter *converter=calloc(1,sizeof *converter);
    DuListener *listener=NULL;
    for(;;){
        unsigned head=atomic_load(&duet.produced),tail=atomic_load(&duet.consumed);
        int done=atomic_load(&duet.shutdown);
        if(head==tail&&done)break;
#if defined(_WIN32) || defined(DU_OPENSSL)
        if(duet.automatic && !done)du_pair_tick(&pair,sock,SDL_GetTicks());
#endif
        if(head-tail>4096)head=tail+4096;
        unsigned backlog=atomic_load(&duet.produced)-tail;
        while(tail!=head){
            DuSample x=duet.samples[tail++%DU_RING];
            if(x.record||files.id)du_write(&files,x);
#if defined(_WIN32) || defined(DU_OPENSSL)
            if(duet.automatic && !pair.ready)continue;
#endif
            if(x.generation!=atomic_load(&duet.generation) || backlog-- > x.rate/8)continue;
            if(rate!=x.rate||epoch!=x.generation||frame+1!=x.frame){
                rate=x.rate;epoch=x.generation;n=0;session++;seq=last=last_note=0;
                if(converter)converter->rate=0;
                du_free(listener);listener=du_new((int)rate,2);
            }
            frame=x.frame;
            if(!listener)continue;
            input[n*2]=x.left;input[n*2+1]=x.right;
            if(++n<rate/50)continue;
            double m[8];
            du_observe(listener,input,(int)n,m);n=0;
            char b[384];
            unsigned mode=atomic_load(&duet.muted)?2:atomic_load(&duet.armed);
            int len=snprintf(b,sizeof b,"C2 %u %u %u %u %u %d %d %d %d %d %d %u %u %u %u %u",
                session,++seq,rate,frame,mode,(int)lround(m[0]*100),(int)lround(m[1]*100),
                (int)lround(m[3]*100),(int)lround(m[4]*1000),(int)m[6],(int)lround(m[2]*1000),
                x.played,x.played_at,atomic_load(&duet.overruns),atomic_load(&duet.missed),x.record);
            if(len>0 && len<340 && du_mac(b,(size_t)len,(unsigned char *)b+len))
                (void)send(sock,b,len+32,0);
            if(mode==1&&duet.supports_audio&&atomic_load(&duet.hearing)&&
               atomic_load(&duet.online)&&SDL_GetTicks()-last_ack<500){
                unsigned char packet[DU_WIRE];
                if(!converter||!du_audio_packet(packet,converter,input,rate,session,seq,frame)){
                    atomic_store(&duet.audio_error,1);
                    atomic_store(&duet.hearing,0);
                }else if(atomic_load(&duet.hearing)&&atomic_load(&duet.generation)==epoch)
                    (void)send(sock,(const char *)packet,DU_WIRE,0);
            }else if(converter)converter->rate=0;
        }
        atomic_store(&duet.consumed,tail);
        for(int k=0;k<32;k++){
            char b[1400];int len=(int)recv(sock,b,sizeof b,0);
            if(len<=0)break;
#if defined(_WIN32) || defined(DU_OPENSSL)
            if(duet.automatic && (!pair.ready || (len>=2 && !memcmp(b,"D4",2)))){
                du_pair_recv(&pair,sock,b,len);continue;
            }
#endif
            if(du_valid(b,len)&&du_response(b,session,epoch,seq,&last,frame,rate,&last_note)){
                last_ack=SDL_GetTicks();atomic_store(&duet.online,1);
                atomic_store(&duet.linked,1);
#if defined(_WIN32) || defined(DU_OPENSSL)
                pair.alive=last_ack;
#endif
            }
        }
        if(files.id && !atomic_load(&duet.record) && atomic_load(&duet.produced)==head)du_finish(&files);
        if(atomic_load(&duet.online)&&SDL_GetTicks()-last_ack>=500){
            atomic_store(&duet.online,0);du_disarm();
            if(!duet.automatic)atomic_store(&duet.linked,0);
        }
        if(head==atomic_load(&duet.produced))SDL_Delay(2);
    }
#if defined(_WIN32) || defined(DU_OPENSSL)
    du_pair_free(&pair);
#endif
    free(converter);du_finish(&files);du_free(listener);du_close(sock);
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
broken:
    if(sock!=DU_INVALID)du_close(sock);
#ifdef _WIN32
    WSACleanup();
#endif
    atomic_store(&duet.online,0);atomic_store(&duet.network_error,1);return -1;
}
static void du_shutdown(void){
    if(!duet.worker)return;
    atomic_store(&duet.enabled,0);du_disarm();
    atomic_store(&duet.shutdown,1);
    SDL_WaitThread(duet.worker,NULL);duet.worker=NULL;
    atomic_store(&duet.online,0);atomic_store(&duet.linked,0);
    atomic_store(&duet.local_ip,0);atomic_store(&duet.supports_audio,0);
    atomic_store(&duet.has_input,0);atomic_store(&duet.monitor,0);
    memset(duet.key,0,32);memset(duet.audio_key,0,32);
}
static int du_start(void){
    unsigned char check[32];
    if(!du_mac("duet",4,check))return 0;
    char *dir=SDL_GetPrefPath("TapeSister","Duets");
    if(!dir)return 0;
    int ok=SDL_strlcpy(duet.dir,dir,sizeof duet.dir)<sizeof duet.dir;SDL_free(dir);
    if(!ok)return 0;
    atomic_store(&duet.cap,85);atomic_fetch_add(&duet.generation,1);
    atomic_store(&duet.network_error,0);atomic_store(&duet.shutdown,0);
    atomic_store(&duet.muted,0);atomic_store(&duet.io_error,0);
    duet.worker=SDL_CreateThread(du_worker,"TessaDuet",NULL);
    if(!duet.worker)return 0;
    atomic_store(&duet.enabled,1);return 1;
}

static int du_private_ip(const char *host){
    unsigned a,b,c,d;char extra,canonical[16];
    if(strlen(host)>15 || sscanf(host,"%3u.%3u.%3u.%3u%c",&a,&b,&c,&d,&extra)!=4 ||
       b>255||c>255||d>255||!(a==10||a==127||(a==172&&b>=16&&b<=31)||(a==192&&b==168)))return 0;
    snprintf(canonical,sizeof canonical,"%u.%u.%u.%u",a,b,c,d);
    return !strcmp(canonical,host);
}
static int du_connect_ip(const char *host,unsigned port){
    if(!du_private_ip(host)||port<1024||port>65535||atomic_load(&duet.record))return 0;
#if !defined(_WIN32) && !defined(DU_OPENSSL)
    return 0;
#endif
    du_shutdown();
    SDL_strlcpy(duet.host,host,sizeof duet.host);
    duet.port=port;duet.automatic=1;
    return du_start();
}
static int du_load(const char *file){
    if(duet.worker)return 0;
    char line[256],hex[65],audio_hex[65]={0},host[32],extra;
    SDL_RWops *f=SDL_RWFromFile(file,"rb");if(!f)return 0;
    size_t len=SDL_RWread(f,line,1,255);SDL_RWclose(f);
    line[len]=0;
    unsigned a,b,c,d,port;
    int hearing=!strncmp(line,"DUET3 ",6);
    int valid=hearing?
        sscanf(line,"DUET3 %31[0-9.] %u %64[0-9a-f] %64[0-9a-f] %c",host,&port,hex,audio_hex,&extra)==4 && strlen(audio_hex)==64:
        sscanf(line,"DUET2 %31[0-9.] %u %64[0-9a-f] %c",host,&port,hex,&extra)==3;
    if(len>=255||!valid||
       port<1024||port>65535||strlen(hex)!=64||sscanf(host,"%u.%u.%u.%u%c",&a,&b,&c,&d,&extra)!=4||
       c>255||d>255||b>255||!(a==10||(a==172&&b>=16&&b<=31)||(a==192&&b==168)||a==127))return 0;
    snprintf(duet.host,sizeof duet.host,"%u.%u.%u.%u",a,b,c,d);
    if(strcmp(host,duet.host))return 0;
    duet.port=port;
    for(int i=0;i<32;i++){
        unsigned value;if(sscanf(hex+i*2,"%2x",&value)!=1)return 0;
        duet.key[i]=(unsigned char)value;
        if(hearing){
            if(sscanf(audio_hex+i*2,"%2x",&value)!=1)return 0;
            duet.audio_key[i]=(unsigned char)value;
        }
    }
    duet.supports_audio=hearing;
    duet.automatic=0;
    return du_start();
}
static void du_action(int id){
    if(id==12&&duet.supports_audio&&atomic_load(&duet.armed)&&atomic_load(&duet.online)){
        atomic_store(&duet.audio_error,0);
        atomic_fetch_xor(&duet.hearing,1u);
    }
    if(id>=8&&id<=10){
        static const unsigned masks[]={2,4,9}; /* Melodic includes Reply and Play Together. */
        atomic_fetch_xor(&duet.mutemask,masks[id-8]);
    }
    if(id==1){du_disarm();atomic_store(&duet.muted,0);
        if(atomic_load(&duet.online)&&atomic_load(&duet.has_input))atomic_store(&duet.armed,1);}
    if(id==2){du_disarm();atomic_store(&duet.muted,0);}
    if(id==3){atomic_store(&duet.muted,1);du_disarm();}
    if(id==4&&!atomic_load(&duet.internal))atomic_store(&duet.monitor,!atomic_load(&duet.monitor));
    if(id==5&&!atomic_load(&duet.internal)&&!atomic_load(&duet.record)){du_disarm();atomic_store(&duet.pair,(atomic_load(&duet.pair)+1)%3);}
    if(id==6){unsigned c=atomic_load(&duet.cap);atomic_store(&duet.cap,c==85?130:c==130?40:85);}
    if(id==7){
        if(atomic_load(&duet.record))atomic_store(&duet.record,0);
        else if(atomic_load(&duet.has_input)&&!atomic_load(&duet.io_error)){
            static unsigned previous;
            unsigned tag=(unsigned)time(NULL);if(tag<=previous)tag=previous+1;
            previous=tag;atomic_store(&duet.recorded,0);atomic_store(&duet.record,tag);
        }
    }
}
static void du_menu(SDL_Window *win){
    if(!duet.worker)return;
    for(;;){
        unsigned p=atomic_load(&duet.pair)*2+1;
        unsigned silent=atomic_load(&duet.mutemask);
        char info[1700],source[48];
        if(atomic_load(&duet.internal))strcpy(source,"FX Canvas / Tessa Send");
        else snprintf(source,sizeof source,"ASIO %u/%u",p,p+1);
        snprintf(info,sizeof info,
          "%s     %s     %s  ·  %u Hz\nDry monitor %s     Tessa cap %u%%     %s\n"
          "Audio overruns %u     Missed %u     %s\n"
          "Ctrl+Alt+1 Percussion %s     2 Bass %s     3 Melodic %s\n"
          "Ctrl+Alt+H   Dry audio to Tessa   %s\n"
          "F9: Tessa Return. Direct and Pair + only affect physical input.\n"
          "Ctrl+Alt   A arm   L listen   M mute   R record/stop   T controls\n%s",
          !atomic_load(&duet.has_input)?"No input":atomic_load(&duet.online)?"Connected":"Waiting for Tessa",
          atomic_load(&duet.muted)?"Muted":atomic_load(&duet.armed)?"Armed":"Listen only",
          source,atomic_load(&duet.rate),atomic_load(&duet.monitor)?"ON":"OFF",atomic_load(&duet.cap)/10,
          atomic_load(&duet.record)?"RECORDING":"Recorder idle",atomic_load(&duet.overruns),
          atomic_load(&duet.missed),atomic_load(&duet.io_error)?"I/O error, restart and check folder":"",
          silent&2?"off":"on",silent&4?"off":"on",silent&9?"off":"on",
          !duet.supports_audio?"Requires Stage 09 pairing":atomic_load(&duet.audio_error)?"Send error - OFF":
          !atomic_load(&duet.armed)?"Arm first":atomic_load(&duet.hearing)?"ON (encrypted)":"OFF",duet.dir);
        SDL_MessageBoxButtonData btn[]={{0,1,"Arm"},{0,2,"Listen only"},{0,3,"Mute Tessa"},{0,4,"Direct"},
            {0,5,"Pair +"},{0,6,"Cap +"},{0,7,atomic_load(&duet.record)?"Stop rec":"Record"},
            {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT,0,"Done"}};
        SDL_MessageBoxData box={SDL_MESSAGEBOX_INFORMATION,win,"Tessa Duet",info,8,btn,NULL};
        int id=0;if(SDL_ShowMessageBox(&box,&id)!=0||id<1)break;
        du_action(id);
    }
}
static int du_event(SDL_Window *win,const SDL_Event *ev){
    if(ev->type==SDL_DROPFILE&&ev->drop.file){
        const char *ext=strrchr(ev->drop.file,'.');
        if(ext&&!SDL_strcasecmp(ext,".tessaduet")){
            if(du_load(ev->drop.file))du_menu(win);
            else SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Tessa Duet",
                "Check pairing file. To change peers, restart TapeSister.",win);
            SDL_free(ev->drop.file);return 1;
        }
    }
    if(ev->type!=SDL_KEYDOWN||ev->key.repeat)return 0;
    SDL_Keycode key=ev->key.keysym.sym;unsigned mod=ev->key.keysym.mod;
    if((mod&KMOD_SHIFT)&&key==SDLK_BACKSPACE&&duet.worker)du_action(3);
    if(!(mod&KMOD_CTRL)||!(mod&KMOD_ALT))return 0;
    if(key==SDLK_t)return 0; /* Main window opens the live IP editor. */
    if(!duet.worker)return 0;
    int id=key==SDLK_a?1:key==SDLK_l?2:key==SDLK_m?3:key==SDLK_r?7:0;
    if(key==SDLK_h&&duet.supports_audio)id=12;
    if(key>=SDLK_1&&key<=SDLK_3)id=8+(int)(key-SDLK_1);
    if(id)du_action(id);
    return id!=0;
}
