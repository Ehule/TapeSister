/* Three Minutes in March. The controller owns one immutable, optional
   master. The callback keeps only a short, private copy between reads. */
enum { MARCH_RATE=48000, MARCH_FRAMES=180*MARCH_RATE };
static Sint16 *march_pcm;
static SDL_SpinLock march_lock;
static SDL_atomic_t march_door,march_mix;
static _Atomic unsigned march_request;
static _Atomic uint64_t march_head;
static _Atomic unsigned march_motion;

/* A one-way display meter. The painter never reads the callback's state. */
static inline float creamery_washer_motion(void)
{
    return atomic_load_explicit(&march_motion,memory_order_relaxed)*(1.f/65535);
}

static void creamery_restart(void)
{
    /* The controller alone issues seeks. Zero means the city closed,
       even to a callback still rendering its final block. */
    static unsigned serial;
    if(!++serial)serial++;
    atomic_store(&march_request,serial);
}
static double creamery_seconds(void)
{
    /* A concurrent publication from before a seek cannot undo the seek. */
    uint64_t head=atomic_load(&march_head);
    return (unsigned)(head>>32)==atomic_load(&march_request)?
        (double)(uint32_t)head/MARCH_RATE:0.;
}
static int creamery_audio_ready(void)
{
    /* Called from the controller only. */
    return march_pcm!=NULL;
}
static Sint16 *creamery_read(void)
{
    SDL_RWops *file=sestra_media("creamery.pcm");
    if(!file)return NULL;
    Sint16 *pcm=NULL;
    if(SDL_RWsize(file)==(Sint64)MARCH_FRAMES*4 &&
       !read_pcm(file,&pcm,2*MARCH_FRAMES)){
        free(pcm);pcm=NULL;
    }
    SDL_RWclose(file);
    return pcm;
}
static void creamery_swap(Sint16 *next,int running)
{
    atomic_store_explicit(&march_motion,0,memory_order_relaxed);
    SDL_AtomicLock(&march_lock);
    Sint16 *old=march_pcm;
    march_pcm=next;
    if(running)creamery_restart();
    else atomic_store(&march_request,0);
    SDL_AtomicUnlock(&march_lock);
    free(old);
}
static void creamery_audio_load(void)
{
    Sint16 *pcm=creamery_read();
    creamery_swap(pcm,pcm!=NULL);
}
static void creamery_audio_free(void)
{
    creamery_swap(NULL,0);
}

/* Publish alongside the existing listener pose. Only the outside path
   collapses the stereo image to a point at the street door. */
static unsigned creamery_positions(const Market *m,float yaw,int isolate,unsigned *door)
{
    *door=0;
    if(!m || !creamery_audio_ready() || isolate || m->player.room ||
       m->score.page || m->score.playing)return 0;
    if(m->creamery.inside){
        /* In film view, send the uncoloured master at its original width.
           On foot the picture spans the end wall. Project its centre onto
           the listener's right and forward axes, including the upper walk. */
        if(m->creamery.show)return 0xffffff00u;
        /* A street point always has bit 0 set. The indoor rail can use
           the same pose slot with bit 0 clear and the state in bits 26+.
           It shares the pose epoch without touching any film mix byte. */
        if(m->creamery.upper && m->creamery.washer){
            Walker listener={.room=1,.x=m->creamery.x,.z=m->creamery.z};
            unsigned rail=point_word(&listener,m->creamery.yaw,-.895f,6.011f,0);
            *door=(rail&~1u)|((unsigned)m->creamery.washer<<26);
        }
        float dx=-m->creamery.x,dz=12.04f-m->creamery.z;
        float dy=3.30f-(m->creamery.upper?7.363f:1.55f);
        float range=sqrtf(dx*dx+dy*dy+dz*dz);
        float s=sinf(m->creamery.yaw),c=cosf(m->creamery.yaw);
        float balance=.42f*(dx*c-dz*s)/range;
        float behind=fmaxf(0,-(dx*s+dz*c)/range);
        float level=(1-.022f*range)*(1-.08f*behind);
        float shade=.37f*behind+(m->creamery.upper?.16f+.14f*fabsf(dy)/range:0);
        float mix[4]={shade,level*(1-fmaxf(0,balance)),level*(1+fminf(0,balance)),.96f};
        return pack_bytes(mix,4,255);
    }
    if(hypotf(95-m->player.x,48-m->player.z)>=24)return 0;
    *door=point_word(&m->player,yaw,95,48,0);
    return pack_bytes(&m->creamery.open,1,255);
}
static void creamery_prepare(CreameryPlayer *p,unsigned rate,unsigned door,
                             unsigned mix,int monitor,int acoustics)
{
    if(!rate){
        if(p->rate){
            atomic_store_explicit(&march_motion,0,memory_order_relaxed);
            memset(p,0,sizeof *p);
        }
        return;
    }
    /* First pole pair listens to the rail. The other three only ring
       when the loose washer actually strikes one end of its travel. */
    unsigned rail=(door&1u)?0:door;
    if(rail)door=0;
    if(rail && monitor){
        if(!p->washer.state || p->rate!=rate){
            const float hz[4]={110,1536,2599,3698};
            const float loss[4]={38,321,173,395};
            memset(&p->washer,0,sizeof p->washer);
            for(int i=0;i<4;i++){
                float a=6.28318531f*hz[i]/rate,r=expf(-loss[i]/rate);
                p->washer.c[i]=r*cosf(a);p->washer.s[i]=r*sinf(a);
            }
            p->washer.step=6.28318531f*hz[0]/rate;
            p->washer.drive=2*(1-expf(-loss[0]/rate));
            p->washer.fall=expf(-12.f/rate);
        }
        float d=((rail>>14)&4095u)/(float)TILE_UNITS;
        float a=((rail>>1)&8191u)/1024.f-3.14159265f;
        TsFoaEncoder e={0};
        ts_foa_encoder_prepare(&e,TS_RPP_ENCODER_POINT,1,a,0,0);
        for(int i=0;i<3;i++)p->washer.target[i]=(float)e.matrix[i][0]/(1+.49f*d*d);
        p->washer.state=(int)(rail>>26);
    }else if(p->washer.state){
        memset(&p->washer,0,sizeof p->washer);
        atomic_store_explicit(&march_motion,0,memory_order_relaxed);
    }
    if(p->rate!=rate){
        if(p->rate)p->fraction=(unsigned)((uint64_t)p->fraction*rate/p->rate);
        p->rate=rate;p->index=0;
        p->shelf=1-expf(-6.28318531f*3100/rate);
    }
    /* The low byte is door opening outside, upper-band shade inside. */
    p->to_shade=door?0:unpack(mix,0);
    p->to_left=unpack(mix,1);p->to_right=unpack(mix,2);
    p->to_duck=unpack(mix,3);
    p->to_cutoff=0;
    for(int i=0;i<3;i++)p->to_door[i]=0;
    if(door){
        float open=unpack(mix,0);
        float d=((door>>14)&4095u)/(float)TILE_UNITS;
        float angle=((door>>1)&8191u)/1024.f-3.14159265f;
        float shade=acoustics?(door>>26)/63.f:0;
        float gain=(.19f+.56f*open)*wall_gain(shade)*soft_edge((24-d)/9)/(1+.038f*d*d);
        float hz=390+open*9300*(1-shade)/(1+.06f*d);
        p->to_cutoff=1-expf(-6.28318531f*hz/rate);
        TsFoaEncoder e={0};
        ts_foa_encoder_prepare(&e,TS_RPP_ENCODER_POINT,1,angle,0,0);
        for(int i=0;i<3;i++)p->to_door[i]=(float)e.matrix[i][0]*gain;
    }
    /* M and an unavailable array silence this path without stopping time. */
    if(!monitor){
        p->left=p->right=p->low=p->cutoff=0;
        for(int i=0;i<3;i++)p->door[i]=0;
    }
    p->audible=monitor && (door || mix || p->left || p->right || p->door[0]);
    if(!p->audible){
        p->index=p->change=0;
        p->low=p->cutoff=0;
        p->tone[0]=p->tone[1]=p->shade=0;
    }
}
/* Integer phase keeps the loop exactly 180 device seconds at every rate.
   Use the same stepping for the silent transport and the audible copy. */
static void creamery_step(unsigned *frame,unsigned *fraction,unsigned rate)
{
    unsigned n=*fraction+MARCH_RATE;
    *frame+=n/rate;
    *fraction=n%rate;
    if(*frame>=MARCH_FRAMES)*frame-=MARCH_FRAMES;
}
static void creamery_chunk(CreameryPlayer *p)
{
    int acquired=SDL_AtomicTryLock(&march_lock);
    const Sint16 *pcm=acquired?march_pcm:NULL;
    if(pcm && p->request==atomic_load(&march_request)){
        unsigned frame=p->frame,fraction=p->fraction;
        for(int i=0;i<MARKET_CHUNK;i++){
            unsigned next=frame+1==MARCH_FRAMES?0:frame+1;
            float t=(float)fraction/p->rate;
            for(int k=0;k<2;k++){
                float a=pcm[2*frame+k],b=pcm[2*next+k];
                p->chunk[i][k]=(a+t*(b-a))*(1.f/32768);
            }
            creamery_step(&frame,&fraction,p->rate);
        }
    }else memset(p->chunk,0,sizeof p->chunk);
    if(acquired)SDL_AtomicUnlock(&march_lock);
}
static float creamery_slew(float x,float target,float f)
{
    float next=x+f*(target-x);
    return next==x || fabsf(target-x)<.00001f?target:next;
}
/* One bounded mechanical step per output sample. Measure time in radians
   of the driving mode. Gravity seats the washer on the lower stop. The
   other stop is the head of the bolt. No timer or release sound. */
static void creamery_washer(CreameryPlayer *p,float *field,float input,float f)
{
    struct CreameryWasher *w=&p->washer;
    float re=w->re[0];
    w->re[0]=w->c[0]*re-w->s[0]*w->im[0]+w->drive*input;
    w->im[0]=w->s[0]*re+w->c[0]*w->im[0];
    const float travel=6.24f;
    float impact=0;
    if(w->state==1){
        /* Static friction at the seat. A wider gap lets the washer
           skip cycles and come down a little after the driving sound. */
        if(w->x>0 || w->v>0 || w->re[0]>.036f){
            w->v+=w->step*(w->re[0]-.003f-.009f*w->v);
            w->x+=w->step*w->v;
            if(w->x<0 || w->x>travel){
                w->x=w->x<0?0:travel;
                if(fabsf(w->v)>.013f){
                    impact=SDL_clamp(w->v,-.30f,.30f);
                    w->v*=-.63f;
                }else w->v=0;
            }
        }
        w->motion=fmaxf(w->x,w->motion*w->fall);
    }else w->x=w->v=w->motion=0;
    float sound=0;
    /* Two different contact surfaces excite the same metal. */
    const float seat[3]={.033f,.131f,.183f},head[3]={.113f,.033f,.073f};
    const float *gain=impact>0?head:seat;
    for(int i=1;i<4;i++){
        re=w->re[i]+impact*gain[i-1];
        w->re[i]=w->c[i]*re-w->s[i]*w->im[i];
        w->im[i]=w->s[i]*re+w->c[i]*w->im[i];
        sound+=w->im[i];
    }
    for(int i=0;i<3;i++){
        w->point[i]=creamery_slew(w->point[i],w->target[i],f);
        field[i]+=w->point[i]*sound;
    }
    if(!p->index){
        for(int i=0;i<4;i++)
            if(fabsf(w->re[i])+fabsf(w->im[i])<1e-16f)w->re[i]=w->im[i]=0;
        if(w->motion<1e-6f)w->motion=0;
        unsigned level=(unsigned)(w->motion*(65535.f/travel));
        atomic_store_explicit(&march_motion,level,memory_order_relaxed);
    }
}
/* This runs after room_process. The recording already contains its room.
   Preserve the monitor's exact L/R decoding and the F2 and array splits. */
static void creamery_output(CreameryPlayer *p,float *field,float f)
{
    if(!p->rate)return;
    unsigned request=atomic_load_explicit(&march_request,memory_order_relaxed);
    if(!request)return;
    if(p->request!=request){
        if(p->washer.state){
            memset(p->washer.re,0,sizeof p->washer.re);
            memset(p->washer.im,0,sizeof p->washer.im);
            p->washer.x=p->washer.v=p->washer.motion=0;
            atomic_store_explicit(&march_motion,0,memory_order_relaxed);
        }
        /* Ease from the last sample on a manual rewind. Never replay an
           old chunk or delay the film clock by the length of the fade. */
        if(p->left || p->right || p->door[0]){
            unsigned prior=p->index?p->index-1:MARKET_CHUNK-1;
            for(int k=0;k<2;k++)p->prior[k]=p->chunk[prior][k];
            p->change=MARKET_CHUNK;
        }
        p->request=request;p->frame=p->fraction=p->index=0;
    }
    if(p->duck || p->to_duck){
        p->duck=creamery_slew(p->duck,p->to_duck,f);
        for(int i=0;i<3;i++)field[i]*=1-p->duck;
    }
    if(p->audible){
        if(!p->index)creamery_chunk(p);
        float l=p->chunk[p->index][0],r=p->chunk[p->index][1];
        p->index=(p->index+1)%MARKET_CHUNK;
        if(p->change){
            float a=(float)p->change--/MARKET_CHUNK;
            l+=a*(p->prior[0]-l);r+=a*(p->prior[1]-r);
        }
        if(p->washer.state)creamery_washer(p,field,.5f*(l+r),f);
        p->left=creamery_slew(p->left,p->to_left,f);
        p->right=creamery_slew(p->right,p->to_right,f);
        p->cutoff=creamery_slew(p->cutoff,p->to_cutoff,f);
        if(p->cutoff)p->low+=p->cutoff*(.5f*(l+r)-p->low);
        else p->low=0;
        for(int i=0;i<3;i++){
            p->door[i]=creamery_slew(p->door[i],p->to_door[i],f);
            field[i]+=p->door[i]*p->low;
        }
        /* Slightly soften the upper band above the rail and when looking
           away. Feed a little of the far channel across on a turn. */
        p->shade=creamery_slew(p->shade,p->to_shade,f);
        p->tone[0]+=p->shelf*(l-p->tone[0]);
        p->tone[1]+=p->shelf*(r-p->tone[1]);
        l+=p->shade*(p->tone[0]-l);
        r+=p->shade*(p->tone[1]-r);
        float shift=.5f*(p->left-p->right);
        float left=l*p->left+r*fmaxf(0,shift);
        float right=r*p->right-l*fminf(0,shift);
        field[0]+=(left+right)*(.5f/.94f);
        field[2]+=(left-right)*(.5f/.47f);
    }
    creamery_step(&p->frame,&p->fraction,p->rate);
    atomic_store_explicit(&march_head,((uint64_t)p->request<<32)|p->frame,memory_order_relaxed);
}
