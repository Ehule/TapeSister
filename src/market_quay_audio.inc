/* The press, kiln, kitchen, gallery and ferry listen to different portions
   of three private recordings. The bridge is the two-tone experiment in the
   residency score. No decoding, allocation, file I/O or waiting on audio. */
static SDL_SpinLock quay_lock;
static Sint16 *quay_pcm;
static QuayMix quay_bus;
static _Atomic unsigned quay_version,quay_head;

/* The missing 4 hangs under the sill. Two turns of the wash fit one
   48-second crossing. The painter can read the very same waterline. */
enum { QUAY_WAVE=3*QUAY_RATE };
static const int quay_height[8]={2,1,3,2,0,3,1,2};
static float quay_crest(unsigned frame,int notch)
{
    return notch<=quay_height[(frame/QUAY_WAVE)%8]?
        (frame%QUAY_WAVE)/(float)QUAY_RATE:3.f;
}

/* Sample the cord at the crest. A change between waves cannot strike
   the timber retrospectively or cut a ringing number short. */
static float quay_four(QuayAudio *a)
{
    unsigned wave=a->frame/QUAY_WAVE;
    if(a->wave!=wave+1){
        a->wave=wave+1;
        a->strike=quay_crest(a->frame,a->to.notch)<3.f?
            .55f+.15f*(quay_height[wave%8]-a->to.notch):0;
    }
    if(!a->strike || a->frame%QUAY_WAVE>=QUAY_RATE/4)return 0;
    float t=(a->frame%QUAY_WAVE+a->frac/(float)a->rate)/QUAY_RATE;
    float phase=6.28318531f*t;
    /* Wet timber under the boards and a brief, brighter return from
       the brass. The second contact gets closer on a stronger wave. */
    float wood=expf(-39*t)*(.64f*sinf(183*phase)+.26f*sinf(347*phase));
    float brass=.31f*expf(-28*t)*sinf(1283*phase)+.2f*expf(-49*t)*sinf(2414*phase);
    float bounce=t-(.047f-.024f*a->strike);
    if(bounce>0)brass+=.18f*expf(-52*bounce)*sinf(6.28318531f*1283*bounce);
    return a->strike*(wood+brass)*(1-expf(-1650*t))*fminf(1,100*(.25f-t));
}

static void quay_swap(Sint16 *next)
{
    SDL_AtomicLock(&quay_lock);
    Sint16 *old=quay_pcm;quay_pcm=next;
    quay_bus=(QuayMix){0};atomic_fetch_add(&quay_version,1);
    atomic_store(&quay_head,0);SDL_AtomicUnlock(&quay_lock);
    free(old);
}
static void quay_audio_load(void)
{
    Sint16 *pcm=NULL;
    SDL_RWops *f=sestra_media("quay.pcm");
    if(f){
        if(SDL_RWsize(f)==4*QUAY_TRACKS*QUAY_N && !read_pcm(f,&pcm,2*QUAY_TRACKS*QUAY_N)){
            free(pcm);pcm=NULL;
        }
        SDL_RWclose(f);
    }
    quay_swap(pcm);
}
static void quay_publish(const Market *m)
{
    QuayMix b={0};
    if(m && m->quay.inside){
        const Quay *q=&m->quay;
        int room=quay_room(q->x,q->z);
        /* On the open door axis start to hear the room before crossing
           its centre line. Side and rear walls remain intact. */
        float along=q->z-(q->z<23?7:39);
        float indoors=room?1.f:0.f;
        if(fabsf(along)<2.4f && fabsf(q->x)<6.01f){
            float door=soft_edge((fabsf(q->x)-4.05f)/1.96f);
            indoors+=soft_edge((2.4f-fabsf(along))/.88f)*(door-indoors);
            room=quay_room(copysignf(6.1f,q->x),q->z);
        }
        int rest=(room==Q_GALLERY && !q->edition) || (room==Q_KITCHEN && !q->tea);
        int sky=quay_weather(q,m->player.clock);
        const float x[]={-11,11,11,-11,0,15.7f,15.7f,-2.814f};
        const float z[]={7,7,39,39,q->boat,16,30,11.625f};
        const int houses[]={Q_PRESS,Q_HEARTH,Q_KITCHEN,Q_GALLERY,0,0,0,0};
        float level[]={.87f,.18f+.24f*q->aperture,q->tea?.58f:0,q->edition?.78f:0,
                       q->ride?.78f:.52f,.058f,.058f,.19f};
        b.active=1;b.ink=quay_ink(q);b.ring=q->drone;b.press=q->edition;
        b.notch=q->notch;b.storm=sky==SKY_STORM;
        /* Mirror sources for the closest pair of walls, or one pair of
           open banks. Dry listening and unplayed exhibitions stay quiet. */
        float across=indoors*along+(1-indoors)*(q->z-23);
        float span=9-4.8f*indoors;
        b.delay[0]=2*fmaxf(.55f,span+across)/343;
        b.delay[1]=2*fmaxf(.55f,span-across)/343;
        if(cosf(q->yaw)-sinf(q->yaw)<0){
            float t=b.delay[0];b.delay[0]=b.delay[1];b.delay[1]=t;
        }
        b.wet=room==Q_HEARTH?.29f:room==Q_PRESS?.18f:room==Q_GALLERY?.22f:
            room==Q_KITCHEN?.087f:q->ride?.20f:.11f;
        b.wet=indoors*(rest?0:b.wet)+(1-indoors)*(q->ride?.20f:.11f);
        if(m->dry || q->quiet)b.wet=0;
        for(int i=0;i<QUAY_SOURCES;i++){
            float dx=x[i]-q->x,dz=z[i]-q->z;
            float d=hypotf(dx,dz);
            float u=(dx*cosf(q->yaw)-dz*sinf(q->yaw))/fmaxf(1.8f,d);
            float facing=(dx*sinf(q->yaw)+dz*cosf(q->yaw))/fmaxf(1.8f,d);
            int in_room=room && houses[i]==room;
            float damp=indoors*(in_room?1:.07f)+(1-indoors)*(houses[i]?.47f:1);
            float reach=in_room?6+indoors:i==4?8:i>=5?5:6;
            float gain=level[i]*damp/(1+d*d/(reach*reach));
            if(i==QUAY_FOUR)gain*=soft_edge((12-d)/6);
            else if(i>=5 && (!q->drone || d>19))gain=0;
            if(rest)gain*=1-indoors;
            if(q->quiet)gain=0;
            float cutoff=m->dry?18000:indoors*(in_room?9600:670)+(1-indoors)*(houses[i]?1350:6900);
            if(facing<0)cutoff*=1+.55f*facing;
            if(sky==SKY_FOG || sky==SKY_STORM)cutoff*=.65f+(in_room?.35f*indoors:0);
            b.cut[i]=cutoff;
            if(i<QUAY_TRACKS)b.width[i]=in_room?.18f+.72f*indoors:i==4?.47f:.18f;
            float pan=.76f*u;
            b.l[i]=gain*sqrtf(1-pan);b.r[i]=gain*sqrtf(1+pan);
        }
    }
    SDL_AtomicLock(&quay_lock);quay_bus=b;SDL_AtomicUnlock(&quay_lock);
}
static void quay_prepare(QuayAudio *a,unsigned rate,int enabled)
{
    if(!rate){a->enable=0;a->duck=0;return;}
    if(SDL_AtomicTryLock(&quay_lock)){
        unsigned serial=atomic_load(&quay_version);
        if(serial!=a->serial){
            memset(a,0,sizeof *a);a->serial=serial;
        }
        /* Fade the whole space once. Keep the outgoing room's image
           and filter intact until the street has come back up. */
        if(quay_bus.active){
            a->to=quay_bus;
            for(int i=0;i<QUAY_SOURCES;i++)
                a->to.cut[i]=1-expf(-6.28318531f*a->to.cut[i]/rate);
        }else a->to.active=0;
        SDL_AtomicUnlock(&quay_lock);
    }
    if(a->rate!=rate){
        if(a->rate)a->frac=(unsigned)((uint64_t)a->frac*rate/a->rate);
        a->rate=rate;a->pos=0;
    }
    a->enable=enabled;
}
static void quay_advance(unsigned *f,unsigned *p,unsigned rate)
{
    *p+=QUAY_RATE;*f+=*p/rate;*p%=rate;
    if(*f>=QUAY_N)*f-=QUAY_N;
}
static void quay_chunk(QuayAudio *a)
{
    int lock=SDL_AtomicTryLock(&quay_lock);
    if(lock && quay_pcm && a->serial==atomic_load(&quay_version)){
        unsigned i=a->frame,p=a->frac;
        for(int k=0;k<MARKET_CHUNK;k++){
            int j=i+1==QUAY_N?0:(int)i+1;
            for(int t=0;t<QUAY_TRACKS;t++){
                const Sint16 *base=quay_pcm+2*t*QUAY_N;
                for(int ch=0;ch<2;ch++){
                    float s=base[2*i+ch],v=base[2*j+ch];
                    a->buf[t][k][ch]=(s+(v-s)*((float)p/a->rate))*(1.f/32768);
                }
            }
            quay_advance(&i,&p,a->rate);
        }
    }else memset(a->buf,0,sizeof a->buf);
    if(lock)SDL_AtomicUnlock(&quay_lock);
}
static void quay_output(QuayAudio *a,float *field,float slew,float gate_rate)
{
    if(!a->rate)return;
    if(a->to.active || a->duck){
        a->duck=creamery_slew(a->duck,(float)a->to.active,slew);
        if(!a->duck && !a->to.active){memset(&a->now,0,sizeof a->now);return;}
        for(int i=0;i<3;i++)field[i]*=1-a->duck;
        if(a->enable){
            if(!a->pos)quay_chunk(a);
            float l=0,r=0,time=((float)a->frame+a->frac/(float)a->rate)/QUAY_RATE;
            for(int i=0;i<QUAY_SOURCES;i++){
                float cut=a->now.cut[i]+=slew*(a->to.cut[i]-a->now.cut[i]);
                float src,side=0;
                if(i<QUAY_TRACKS){
                    float *v=a->buf[i][a->pos];
                    src=.5f*(v[0]+v[1]);
                    a->now.width[i]+=slew*(a->to.width[i]-a->now.width[i]);
                    side=.5f*(v[0]-v[1])*a->now.width[i];
                }else if(i==QUAY_FOUR){
                    src=quay_four(a);
                }else{
                    /* Both phases continue through a change in beat length. */
                    int j=i-5;
                    double rate=j?110.+(a->to.ring==2?.5:.25):110.;
                    src=sinf((float)(6.28318531*a->phase[j]));
                    a->phase[j]+=rate/a->rate;
                    if(a->phase[j]>=1)a->phase[j]-=1;
                }
                if(i==3){
                    int stripe=(int)(time*2)%12;
                    float open=(a->to.ink>>stripe)&1;
                    a->now.press=a->to.press;
                    float gate=((a->to.press==2)?1-open:open);
                    if(a->to.storm && time>=42 && a->to.ink)gate=1;
                    float *v=&a->gate;
                    *v+=gate_rate*.3f*(gate-*v);
                    src*=*v;side*=*v;
                }
                a->lp[i]+=cut*(src-a->lp[i]);
                a->now.l[i]+=slew*(a->to.l[i]-a->now.l[i]);
                a->now.r[i]+=slew*(a->to.r[i]-a->now.r[i]);
                l+=(a->lp[i]+side)*a->now.l[i];r+=(a->lp[i]-side)*a->now.r[i];
            }
            a->pos=(a->pos+1)%MARKET_CHUNK;
            float echo[2];
            for(int j=0;j<2;j++){
                float t=a->now.delay[j]+=slew*.33f*(a->to.delay[j]-a->now.delay[j]);
                float d=SDL_clamp(t*a->rate,1.f,8190.f);
                unsigned n=(a->cursor-(unsigned)d)&8191;
                float v=a->reflections[n];
                echo[j]=v+(a->reflections[(n-1)&8191]-v)*(d-(int)d);
            }
            a->now.wet=creamery_slew(a->now.wet,a->to.wet,slew);
            float wet=a->now.wet;
            a->reflections[a->cursor]=.5f*(l+r)+wet*.61f*(echo[0]+echo[1]);
            a->cursor=(a->cursor+1)&8191;
            l+=wet*echo[0];r+=wet*echo[1];
            field[0]+=(l+r)*(.5f/.94f)*a->duck;
            field[2]+=(l-r)*(.5f/.47f)*a->duck;
        }else a->pos=0;
    }else a->pos=0;
    quay_advance(&a->frame,&a->frac,a->rate);
    atomic_store_explicit(&quay_head,a->frame,memory_order_relaxed);
}
