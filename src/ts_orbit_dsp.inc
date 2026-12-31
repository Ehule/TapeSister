/* The wet processor has two preallocated engines. Switching a program resets
   only cursors and filter histories. No delay buffers are cleared in render. */
enum { LINES=8, DIFF=6, RINGS=LINES+DIFF+4 };
typedef struct {float *data;unsigned size,pos,used;} Ring;
typedef struct {float low,high;} Split;
typedef struct {
    float k[12],time[8],feedback[8][3],depth,speed,diffuse,tone[3],hf;
    float pre[2],drive,trim,attack,release,threshold,shift[2],echo_filter;
} Coeff;
typedef struct {
    Ring ring[RINGS];
    Coeff target,now;
    Split split[8],eq[2];
    float spring[8][10],phase,motion,pitch[2],random,previous;
    float env,level,echo[2],return_signal[2],reverse,rate,lf,hf,slew;
    unsigned seed,alg,hold,stereo,capture,capturing,ramp;
} Engine;
struct TsOrbit {
    Engine e[2];
    TsOrbitControls controls;
    unsigned current,fade,length;
    double quarter;
    size_t bytes;
    float samples[];
};
static unsigned capacity(int j,unsigned rate)
{
    /* Tank lines, input diffusers, long stereo taps, pitch/modulation taps. */
    float seconds=j<LINES?.245f:j<LINES+DIFF?.018f:j<16?2.12f:.12f;
    return (unsigned)(rate*seconds)+8;
}
TsOrbit *ts_orbit_new(unsigned rate)
{
    if(rate<1000 || rate>768000)return NULL;
    size_t bytes=sizeof(TsOrbit);
    for(int j=0;j<RINGS;j++)bytes+=2*capacity(j,rate)*sizeof(float);
    TsOrbit *o=calloc(1,bytes);
    if(o){
        o->bytes=bytes;
        o->length=rate/16;
        float *p=o->samples;
        for(int i=0;i<2;i++){
            for(int j=0;j<RINGS;j++){
                unsigned length=capacity(j,rate);
                o->e[i].ring[j]=(Ring){p,length,0,0};p+=length;
            }
            o->e[i].rate=(float)rate;
        }
    }
    return o;
}
size_t ts_orbit_bytes(const TsOrbit *o){return o?o->bytes:0;}
void ts_orbit_free(TsOrbit *o){free(o);}

static inline float clean(float x)
{return fabsf(x)>1e-20f?clamp(x,-8,8):0;}
static inline float limit(float x)
{
    float a=fabsf(x);
    return a<=1?x:copysignf(2-1/a,x);
}
static inline void put(Ring *r,float x)
{
    r->data[r->pos]=clean(x);
    if(++r->pos==r->size)r->pos=0;
    if(r->used<r->size)r->used++;
}
static inline float tap(const Ring *r,float delay)
{
    delay=clamp(delay,1,(float)(r->size-1));
    unsigned n=(unsigned)delay;
    if(n>r->used)return 0;
    unsigned i=(r->pos>=n?r->pos:r->pos+r->size)-n;
    float a=r->data[i],b=n==r->used?0:r->data[i?i-1:r->size-1];
    return a+(b-a)*(delay-n);
}
static inline float wrap(float x){return x>=1?x-1:x<0?x+1:x;}
static inline float tri(float x){return 1-4*fabsf(x-.5f);}
static inline float pole(float hz,float rate){return 1-expf(-6.2831853f*hz/rate);}
static inline float gain60(float seconds,float t60)
{return expf(-6.90775528f*seconds/fmaxf(.012f,t60));}
static float gain_eq(float v){return v<0?1+v*.01f:exp2f(v*.012f);}
static int held(const Engine *e,int index)
{return e->hold && (e->hold!=TS_ORB_FREEZE_A || index<4);}

static void configure(TsOrbit *o,int reset)
{
    Engine *e=&o->e[o->current];
    const TsOrbitControls *p=&o->controls;
    const TsOrbitPreset *program=ts_orbit_preset(p->preset);
    unsigned a=program->algorithm;
    if(reset){
        Ring rings[RINGS];memcpy(rings,e->ring,sizeof rings);
        float rate=e->rate;
        *e=(Engine){.rate=rate,.alg=a,.seed=317,.level=1,.lf=pole(a==TS_ORB_HALL?300:350,rate),
                    .hf=pole(a==TS_ORB_HALL?1500:2000,rate),.slew=pole(28,rate)};
        memcpy(e->ring,rings,sizeof rings);
        for(int j=0;j<RINGS;j++)e->ring[j].pos=e->ring[j].used=0;
        /* A program which opens frozen needs its first sound to capture. */
        if(p->hold>=TS_ORB_FREEZE)e->capture=(unsigned)(.5f*rate);
    }else if(p->hold!=e->hold)e->capture=0;
    e->hold=p->hold;e->stereo=p->stereo;
    Coeff *t=&e->target;
    float *k=t->k,sr=e->rate;
    for(unsigned j=1;j<ts_orbit_count(a);j++){
        float x=p->a[j-1];
        k[j]=ts_orbit_units(a,j,x+p->morph*(p->b[j]-x));
        if(p->sync && o->quarter>0 && (program->clock_mask&(1u<<j)))
            k[j]=fminf(knobs[a][j].hi,k[j]*(float)(o->quarter*program->bpm/60.));
    }
    float size=k[2]*.01f,t60=k[1],low=1,high=.68f,depth=k[8]*.01f,speed=.29f;
    t->hf=(a==TS_ORB_ROOM || a==TS_ORB_TREMOLO)?pole(k[9],sr):e->hf;
    t->tone[0]=gain_eq(k[4]);t->tone[1]=1;t->tone[2]=gain_eq(k[5]);
    t->diffuse=.56f;
    t->pre[0]=t->pre[1]=k[3]*.001f*sr;
    switch(a){
    case TS_ORB_HALL:
        low=k[6];high=k[7];t->tone[1]=gain_eq(k[9]);break;
    case TS_ORB_ROOM:
        size*=.52f;t->diffuse=.74f*k[7]*.01f;
        low=1+.007f*fminf(0,k[4]);high=1+.007f*fminf(0,k[5]);break;
    case TS_ORB_PLATE:
        low=.05f+fmaxf(0,k[4])*.01f;high=.05f+fmaxf(0,k[5])*.01f;
        t->tone[0]=gain_eq(fmaxf(-100,-.5f*k[9]+fminf(0,k[4])));
        t->tone[2]=gain_eq(fmaxf(-100,k[9]+fminf(0,k[5])));
        t->diffuse=.25f+.005f*k[7];t->pre[0]+=k[6]*.00032f*sr;speed=.43f;break;
    case TS_ORB_SPRING:
        t->pre[0]=0;size=.12f+.0045f*k[2];speed=1.02f;
        low=.12f+.009f*k[4];high=.08f+.0092f*k[5];
        t->tone[0]=t->tone[2]=1;t->diffuse=.17f;break;
    case TS_ORB_DUAL:
        t->pre[1]=k[7]*.001f*sr;t->tone[0]=t->tone[2]=1;depth=.05f;break;
    case TS_ORB_REVERSE:
        t->pre[0]=0;size=.44f;t60=.12f+8*size*k[2]*.01f;
        t->diffuse=.74f*k[6]*.01f;
        t->hf=pole(1100+52*k[9],sr);break;
    case TS_ORB_ECHO:
        t->pre[0]=0;depth=0;speed=.05f+4*k[6]*k[6]*.0001f;
        t->echo_filter=pole(250*exp2f((k[9]+100)*.03f),sr);break;
    case TS_ORB_BLACK:
        size*=1.65f;t60=.24f+.003f*k[1]*k[1]+.002f*k[8]*k[8];
        depth=k[6]*.01f;speed=.035f+.013f*k[7];t->diffuse=.74f;break;
    case TS_ORB_MANGLED:
        t60=.075f+.0016f*k[1]*k[1];speed=.07f+.036f*k[8];
        t->tone[1]=gain_eq(k[9]);t->drive=exp2f(.065f*k[6]);
        t->trim=powf(10,.05f*k[7]);break;
    case TS_ORB_TREMOLO:depth=.07f;break;
    case TS_ORB_DYNA:
        depth=.12f;t->pre[0]=0;
        t->attack=1-expf(-1/(sr*k[3]));t->release=1-expf(-1/(sr*k[7]));
        t->threshold=powf(10,.05f*k[8]);break;
    case TS_ORB_SHIMMER:
        t->pre[0]=0;depth=.11f;t60=.16f+.0022f*k[1]*k[1];
        for(int c=0;c<2;c++)t->shift[c]=(1-exp2f(k[6+c]/1200))/(.064f*sr);
        t->tone[0]=k[4]*.01f;t->tone[1]=k[9]*.01f;t->tone[2]=k[5]*.01f;break;
    }
    t->depth=depth*sr*(a==TS_ORB_MANGLED?.004f:.0016f);
    t->speed=speed/sr;
    static const float spacing[]={.0297f,.0371f,.0411f,.0437f,.0533f,.0599f,.0677f,.0739f};
    for(int j=0;j<8;j++){
        float factor=.23f+size*1.48f,decay=t60,bass=low,treble=high;
        if(a==TS_ORB_DUAL){
            factor=.26f+.145f*k[j<4?2:10];
            decay=k[j<4?1:6];float tilt=k[j<4?4:5]*.007f;
            bass=1-tilt;treble=1+tilt;
            if(j%4==1)decay*=1+.16f*k[j<4?9:11];
        }
        if(a==TS_ORB_BLACK && j%3==0)decay*=1+.026f*k[9];
        if(a==TS_ORB_SPRING && !(j&1))decay*=1+.018f*k[9];
        t->time[j]=roundf(spacing[j]*factor*sr);
        float seconds=t->time[j]/sr;
        t->feedback[j][0]=gain60(seconds,decay*bass);
        t->feedback[j][1]=gain60(seconds,decay);
        t->feedback[j][2]=gain60(seconds,decay*treble);
    }
    if(reset)e->now=*t;
    else e->ramp=(unsigned)(sr*.02f)+1;
}
void ts_orbit_set(TsOrbit *o,const TsOrbitControls *p)
{
    if(!o || !p || !ts_orbit_valid(p) || !memcmp(p,&o->controls,sizeof *p))return;
    int reset=o->controls.preset!=p->preset;
    if(reset && o->controls.preset){
        o->current^=1;o->fade=o->length;
    }
    o->controls=*p;
    configure(o,reset);
}
void ts_orbit_clock(TsOrbit *o,double quarter)
{
    if(!o || o->quarter==quarter || !(quarter>=.03 && quarter<=10))return;
    o->quarter=quarter;
    if(o->controls.sync)configure(o,0);
}
static void ramp(Engine *e)
{
    Coeff *n=&e->now,*t=&e->target;
    float f=1.f/e->ramp;
#define GLIDE(x) n->x+=(t->x-n->x)*f
    for(int j=0;j<12;j++)GLIDE(k[j]);
    for(int j=0;j<8;j++){
        GLIDE(time[j]);
        for(int b=0;b<3;b++)GLIDE(feedback[j][b]);
    }
    for(int j=0;j<3;j++)GLIDE(tone[j]);
    for(int j=0;j<2;j++){GLIDE(pre[j]);GLIDE(shift[j]);}
    GLIDE(speed);GLIDE(depth);GLIDE(diffuse);GLIDE(hf);GLIDE(drive);
    GLIDE(trim);GLIDE(attack);GLIDE(release);GLIDE(threshold);GLIDE(echo_filter);
#undef GLIDE
    if(!--e->ramp)*n=*t;
}

static inline float filter(Split *b,float x,float low,float high,const float g[3])
{
    b->low=clean(b->low+low*(x-b->low));
    b->high=clean(b->high+high*(x-b->high));
    return g[0]*b->low+g[1]*(b->high-b->low)+g[2]*(x-b->high);
}
static inline float scatter(Ring *r,float x,float d,float g)
{
    float y=tap(r,d)-g*x;
    put(r,x+g*y);return y;
}
static inline float wave(const Engine *e,int shape,float phase)
{
    switch(shape){
    case 1:return .5f+.5f*tri(phase);
    case 2:return phase<.5f?1:0;
    case 3:{float v=.5f+.5f*tri(phase);return v*v*v*v;}
    case 4:return phase;
    case 5:return e->previous+phase*(e->random-e->previous);
    case 6:return e->random;
    default:return .5f+.5f*sinf(6.2831853f*phase);
    }
}
static void advance_lfo(Engine *e)
{
    e->motion=wrap(e->motion+e->now.speed);
    if(e->alg!=TS_ORB_SPRING && e->alg!=TS_ORB_TREMOLO)return;
    e->phase+=e->now.k[7]/e->rate;
    if(e->phase>=1){
        e->phase-=1;e->seed=e->seed*1664525u+1013904223u;
        e->previous=e->random;e->random=(float)(e->seed>>8)*(1.f/16777216);
    }
}
/* Staggered reverse heads plus an increasing sequence of diffuse reflections.
   Each head traverses its window backwards at the input sample rate. */
static float rise(Ring *r,float length,float phase,float contour,float pre)
{
    float p=wrap(phase+.5f),w=.5f+.5f*tri(phase);
    float back=w*tap(r,pre+phase*length)+(1-w)*tap(r,pre+p*length);
    float swell=0;
    for(int i=1;i<=6;i++)swell+=(i*.045f)*tap(r,pre+length*i/6);
    return back*(1-.8f*contour)+swell*contour;
}
static void prepare(Engine *e,float in[2],float feed[4],float early[2])
{
    Coeff *n=&e->now;
    float *k=n->k;
    unsigned a=e->alg;
    float length=a==TS_ORB_REVERSE?k[1]*.001f:e->now.k[1]*-.008f;
    length=fmaxf(8,length*e->rate);
    if(a==TS_ORB_REVERSE || (a==TS_ORB_BLACK && k[1]<0))
        e->reverse=wrap(e->reverse+2/length);
    for(int c=0;c<2;c++){
        Ring *r=e->ring+14+c;
        float x=in[c];
        if(a==TS_ORB_REVERSE){
            Ring *mod=e->ring+16+c;
            put(mod,x);x=tap(mod,1+n->depth*(1+tri(wrap(e->motion+.31f*c))));
            float y=rise(r,length,e->reverse,.72f,0);
            put(r,limit(x+.86f*k[3]*.01f*y));
            early[c]=.63f*y+.006f*k[7]*tap(r,length);
            x=y;
        }else if(a==TS_ORB_BLACK && k[1]<0){
            put(r,x);x=rise(r,fminf(length,r->size-2-n->pre[0]),e->reverse,.8f,n->pre[0]);
        }else if(a!=TS_ORB_ECHO && a!=TS_ORB_SHIMMER){
            put(r,x);x=tap(r,1+n->pre[0]);
            if(a==TS_ORB_DUAL)feed[2+c]=tap(r,1+n->pre[1]);
            if(a==TS_ORB_ROOM){
                float d=(.003f+k[2]*.00011f)*e->rate;
                early[c]=.57f*tap(r,1+n->pre[0]+d*(1+.21f*c))
                         -.36f*tap(r,1+n->pre[0]+d*(1.84f-.18f*c))
                         +.41f*tap(r,1+n->pre[0]+d*(2.74f+.4f*c));
            }
        }
        if(a==TS_ORB_SHIMMER)x+=e->return_signal[c]*k[8]*.0016f;
        if(a==TS_ORB_BLACK && !e->hold)x+=e->return_signal[1-c]*k[8]*.0012f;
        if(a==TS_ORB_SPRING)x*=1-k[6]*.01f*wave(e,0,e->phase);
        if(a==TS_ORB_DUAL){
            feed[2+c]=scatter(e->ring+12+c,feed[2+c],e->rate*(.0091f+.0022f*c),.62f);
        }
        int count=a==TS_ORB_DUAL?2:3;
        for(int j=0;j<count;j++){
            static const float seconds[]={.0031f,.0043f,.0061f,.0083f,.0113f,.0137f};
            int i=j*2+c;
            x=scatter(e->ring+8+i,x,roundf(seconds[i]*e->rate),n->diffuse);
        }
        feed[c]=x;
    }
}
/* Independent, orthogonal 4- or 8-way feedback matrices. Integer taps in
   hold modes avoid the accumulating loss of interpolated delay reads. */
static void tank(Engine *e,const float feed[4],float wet[2])
{
    Coeff *n=&e->now;
    float *k=n->k;
    int dual=e->alg==TS_ORB_DUAL;
    float y[8],out[4]={0},sum[2]={0};
    for(int j=0;j<8;j++){
        float d=held(e,j)?roundf(n->time[j]):
            n->time[j]+n->depth*tri(wrap(e->motion+j*.117f));
        y[j]=tap(e->ring+j,d);
        sum[dual && j>=4]+=y[j];
        out[(dual && j>=4)*2+(j&1)]+=((j+2)&4?-1:1)*y[j];
    }
    for(int j=0;j<8;j++){
        int group=dual && j>=4;
        int source=dual?(j&4)+((j+1)&3):(j+3)&7;
        float v=y[source]-sum[group]*(dual?.5f:.25f);
        int lock=held(e,j);
        if(!lock){
            v=filter(&e->split[j],v,e->lf,e->hf,n->feedback[j]);
            if(e->alg==TS_ORB_SPRING){
                /* A cascade of short all-passes creates the dispersive chirp. */
                float g=.45f+.0036f*k[2]+.012f*(j%3);
                for(int s=0;s<10;s++){
                    float b=e->spring[j][s]-g*v;
                    e->spring[j][s]=clean(v+g*b);v=b;
                }
            }
        }
        float amount=lock && e->hold>=TS_ORB_FREEZE && !e->capture?0:
            e->hold==TS_ORB_INFINITE?.10f:.32f;
        if(e->alg==TS_ORB_SPRING)amount*=clamp(k[3]-(j/2)%3,0,1);
        float injection=feed[group*2+(j&1)]*amount;
        put(e->ring+j,limit(v+(j&2?-injection:injection)));
    }
    if(e->capture && (e->capturing || fabsf(feed[0])+fabsf(feed[1])>1e-7f)){
        e->capturing=1;e->capture--;
    }
    for(int c=0;c<2;c++)
        wet[c]=dual?.86f*(out[c]*fminf(1,2-k[8]*.02f)+out[c+2]*fminf(1,k[8]*.02f)):
                        .64f*out[c];
}
static float pitch(Ring *r,float x,float *phase,float speed,float rate)
{
    put(r,x);
    if(fabsf(speed)<1e-9f)return x;
    *phase=wrap(*phase+speed);
    float p=*phase,q=wrap(p+.5f),w=.5f-.5f*cosf(6.2831853f*p);
    return w*tap(r,2+.064f*rate*p)+(1-w)*tap(r,2+.064f*rate*q);
}
static float post(Engine *e,int c,float x,float early)
{
    Coeff *n=&e->now;
    float *k=n->k;
    if(e->alg==TS_ORB_ROOM)
        x=x*fminf(1,.02f*k[6])+early*fminf(1,2-.02f*k[6]);
    if(e->alg==TS_ORB_REVERSE)x=x*k[2]*.01f+early;
    x=filter(&e->eq[c],x,e->lf,n->hf,n->tone);
    Ring *r=e->ring+14+c,*aux=e->ring+16+c;
    switch(e->alg){
    case TS_ORB_MANGLED:{
        float z=x*n->drive;
        float clipped=k[6]<50?z/(1+fabsf(z)):clamp(z,-1,1);
        x=clipped*n->trim;break;
    }
    case TS_ORB_TREMOLO:{
        float p=wrap(e->phase+(e->stereo && c?.25f:0));
        x*=1-.01f*k[8]*wave(e,(int)(k[6]+.5f),p);break;
    }
    case TS_ORB_ECHO:{
        float mod=.5f+.5f*tri(wrap(e->motion+c*.29f));
        float time=k[8]<50?(.001f+.003f*mod):
                   k[8]<75?(.0003f+.002f*mod):(.012f+.004f*mod);
        float depth=k[8]<50?.012f*k[8]:k[8]<75?.025f*(k[8]-50):.025f*(k[8]-75);
        float z=tap(aux,time*e->rate);
        put(aux,x+(k[8]<50?.52f:0)*z);
        x=(1-depth)*x+depth*z;
        if(k[3]>0){
            float delayed=tap(r,k[3]*.001f*e->rate);
            e->echo[c]=clean(e->echo[c]+n->echo_filter*(delayed-e->echo[c]));
            put(r,limit(x+.0095f*k[7]*e->echo[c]));
            x=.54f*x+.65f*e->echo[c];
        }else put(r,x);
        break;
    }
    case TS_ORB_BLACK:
        e->return_signal[c]=limit(x);break;
    case TS_ORB_SHIMMER:{
        put(r,x);
        float source=tap(r,1+e->rate*.001f*k[3]);
        float shifted=pitch(aux,source,&e->pitch[c],n->shift[c],e->rate);
        e->return_signal[c]=limit(shifted);
        x=.68f*x+.67f*shifted;break;
    }
    }
    return x;
}
static void dynamics(Engine *e,const float in[2],float wet[2])
{
    Coeff *n=&e->now;
    float ratio=n->k[6],blend=n->k[9]*.01f;
    float side=(1-blend)*fmaxf(fabsf(in[0]),fabsf(in[1]))+
                   blend*e->level*fmaxf(fabsf(wet[0]),fabsf(wet[1]));
    e->env=clean(e->env+(side-e->env)*(side>e->env?n->attack:n->release));
    float over=fmaxf(.00001f,e->env/n->threshold),gain=1;
    if(ratio< -10.5f)gain=over>=1?1:0;
    else if(ratio<0 && over>1)gain=powf(over,1/fminf(-.1f,ratio)-1);
    else if(ratio>=0 && ratio<1 && over<1)gain=powf(over,1/fmaxf(.1f,ratio)-1);
    else if(ratio>=1 && over>1)gain=powf(over,1/ratio-1);
    e->level+=e->slew*(gain-e->level);
    wet[0]*=e->level;wet[1]*=e->level;
}
static TsStereoFrame render(Engine *e,TsStereoFrame input)
{
    if(e->ramp)ramp(e);
    float in[]={clean(input.l),clean(input.r)},feed[4]={0},early[2]={0},wet[2];
    advance_lfo(e);
    float drive[2]={in[0],in[1]};
    if(e->hold==TS_ORB_FREEZE && !e->capture)drive[0]=drive[1]=0;
    prepare(e,drive,feed,early);
    tank(e,feed,wet);
    if((e->alg==TS_ORB_DYNA || e->alg==TS_ORB_ECHO) && e->now.k[1]==0 && !e->hold){
        wet[0]=in[0];wet[1]=in[1];
    }
    for(int c=0;c<2;c++)wet[c]=post(e,c,wet[c],early[c]);
    if(e->alg==TS_ORB_DYNA)dynamics(e,in,wet);
    return (TsStereoFrame){limit(clean(wet[0])),limit(clean(wet[1]))};
}
TsStereoFrame ts_orbit_process(TsOrbit *o,TsStereoFrame input)
{
    if(!o || !o->controls.preset)return (TsStereoFrame){0};
    TsStereoFrame y=render(&o->e[o->current],input);
    if(o->fade){
        TsStereoFrame tail=render(&o->e[o->current^1],(TsStereoFrame){0});
        float f=(float)o->fade--/o->length;
        y.l+=(tail.l-y.l)*f;y.r+=(tail.r-y.r)*f;
    }
    return y;
}
