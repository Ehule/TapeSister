#include "tapesister/counterweight.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Choose partials from pitch classes rather than rounding the instantaneous
   waveform. Noise attacks and contact texture are deliberately unpitched. */
static int locked(int scale,int note)
{
    static const unsigned mask[]={0x081,0x001,0x5ad,0x5ab,0x6ad,0xab5};
    for(int i=0;i<=6;i++){
        if(mask[scale]&(1u<<((note+i)%12)))return note+i;
        if(mask[scale]&(1u<<((note+12-i)%12)))return note-i;
    }
    return note;
}

/* Turn the stereo image with the plate, leaving pitch and puzzles in deck
   coordinates. Preserve the existing mix exactly at the home angle. */
typedef struct {float c,s;} CwPan;
static CwPan cw_pan_axes(const TsCwBoard *b)
{
    float a=b->yaw*.01745329252f;
    return (CwPan){cosf(a),sinf(a)};
}
static float cw_side(CwPan axis,float x,float z)
{
    return axis.c*x-axis.s*z;
}

/* One damped resonator bank per metal. Box count sets attacks in a bar,
   position sets pan. None of this coefficient work runs on the device. */
static void prepare_metals(const TsCwBoard *b,TsCwProgram *p,CwPan axis)
{
    static const struct {
        int material,offset,step;
        float gain,decay,ratio[CW_PARTIALS];
    } spec[]={
        {CW_COPPER,12,0,.060f,.26f,{1,1.502f,2.004f,3.077f,7.19f}},
        {CW_ARGENT,31,2,.033f,.65f,{1,1.006f,2.01f,2.71f,4.04f}},
        {CW_GOLD,0,7,.055f,1.28f,{1,1.004f,2,3.01f,5.98f}},
        {CW_BRASS,19,5,.039f,.62f,{1,2.01f,2.98f,4.07f,6.03f}},
        {CW_STEEL,7,11,.044f,.17f,{1,1.45f,2.75f,4.13f,8.35f}}
    };
    p->bpm=b->bpm;
    const TsCwLayout *a=&b->board;
    float balance[CW_MATERIALS]={0};
    int hot=0;
    for(int j=1;j<a->count;j++)if(!(a->cleared&(1u<<j))){
        TsCwPiece obj=a->piece[j];
        unsigned present=0;
        for(int k=0;k<=a->extra[j];k++){
            int m=ts_cw_layer(a,j,k);
            p->units[m]++;
            balance[m]+=cw_side(axis,obj.x-obj.y,obj.x+obj.y-7)*.09f;
            present|=1u<<m;
        }
        if((present&(1u<<CW_COPPER)) && (present&(1u<<CW_FIRE)))hot++;
        if((present&(1u<<CW_SPACE)) && ts_cw_mixed(a,j))p->space+=.44f;
    }
    p->wind=fminf(1.f,p->units[CW_WIND]*.41f);
    for(int m=0;m<CW_METALS;m++){
        TsCwMetal *v=p->rhythm+m;
        int mat=spec[m].material,n=p->units[mat];
        if(mat==CW_COPPER && hot){
            v->heat=fminf(1,.65f*hot);
            n+=3*hot; /* a four-stroke roll per heated load */
        }
        if(n>16)n=16;
        for(int k=0;k<n;k++){
            /* Reserve one step per hit, then spend the spare steps early
               in a heated bar. One Copper + Fire has gaps of 6,5,3,2.
               Even at high counts every requested hit has its own bit. */
            int step=v->heat?k+((16-n)*k*(2*n-k)+n*n/2)/(n*n):(16*k+n/2)/n;
            v->steps|=1u<<((spec[m].step+step)%16);
        }
        v->pan=n?balance[mat]/p->units[mat]:0;
        v->level=spec[m].gain/sqrtf(1+.24f*n);
        double hz=32.7031956626*exp2((b->root+locked(b->scale,spec[m].offset)+12*b->octave)/12.);
        for(int k=0;k<CW_PARTIALS;k++){
            double w=hz*spec[m].ratio[k];
            while(w>.42*p->rate)w*=.5;
            double phase=6.28318530718*w/p->rate;
            double loss=exp(-(1+.45*k)/(spec[m].decay*(.4+1.15*b->resonance)*p->rate));
            v->poles[k].a=(float)(loss*cos(phase));
            v->poles[k].b=(float)(loss*sin(phase));
        }
    }
}

/* Floor height selects a scale tone, horizontal position places it
   in stereo. The reply drops in register and resolves on home. */
static void prepare_echo(const TsCwBoard *b,TsCwProgram *p,CwPan axis)
{
    const TsCwEcho *e=&b->board.echo;
    if(!e->mode || e->count>CW_ECHO_BEATS)return;
    p->echo_count=e->count;
    double loss=exp(-1./((.16+.43*b->resonance)*p->rate));
    for(unsigned i=0;i<p->echo_count;i++){
        int cell=ts_cw_echo_cell(e,i);
        int offset=i==7?12:locked(b->scale,12+2*(7-cell/8)+(i<4?7:0));
        double hz=32.7031956626*exp2((b->root+offset+12*b->octave)/12.);
        while(hz>.4*p->rate)hz*=.5;
        double phase=6.28318530718*hz/p->rate;
        p->echo[i].a=(float)(loss*cos(phase));
        p->echo[i].b=(float)(loss*sin(phase));
        p->echo[i].pan=i==7?0.f:cw_side(axis,cell%8-3.5f,cell/8-3.5f)*.17f;
    }
}

static int cw_rhythm_tick(TsCwSynth *s)
{
    const TsCwProgram *p=&s->program;
    if(!p->bpm)return 0;
    s->phase+=4*p->bpm;
    if(s->phase>=60*p->rate){
        s->phase-=60*p->rate;s->step=(s->step+1)&15;return 1;
    }
    return !s->frames;
}

static unsigned echo_attack(TsCwSynth *s,int tick)
{
    const TsCwProgram *p=&s->program;
    /* Touch responds immediately, including with the rhythm clock off.
       Subsequent repetitions share the metal clock, with rests for gaps. */
    unsigned beat=CW_ECHO_BEATS;
    if(p->quiet_robot!=CW_ALL_HITS_OFF){
        if(p->echo_count>s->echo_seen)beat=p->echo_count-1;
        else if(tick && !(s->step&1) && s->step/2<p->echo_count)beat=s->step/2;
    }
    s->echo_seen=p->echo_count;
    if(beat<CW_ECHO_BEATS){
        s->echo_pulse=1;
        s->echo_pan=p->echo[beat].pan;
    }else if(s->echo_pulse>0){
        s->echo_pulse-=s->program.slew*.14f;
        if(s->echo_pulse<0)s->echo_pulse=0;
    }
    return beat;
}

static void play_echo(TsCwSynth *s,TsStereoFrame *out,int tick)
{
    const TsCwProgram *p=&s->program;
    unsigned beat=echo_attack(s,tick);
    if(beat<CW_ECHO_BEATS){
        s->echo[beat].a=p->echo[beat].a;s->echo[beat].b=p->echo[beat].b;
        s->echo[beat].pan=p->echo[beat].pan;
        s->echo[beat].x=beat<4?.069f:.055f;
        s->echo_active|=1u<<beat;
    }
    for(unsigned i=0;i<CW_ECHO_BEATS;i++)if(s->echo_active&(1u<<i)){
        float x=s->echo[i].x,y=s->echo[i].y,a=s->echo[i].a,b=s->echo[i].b;
        s->echo[i].x=x*a-y*b;
        float sample=s->echo[i].y=x*b+y*a,pan=s->echo[i].pan;
        out->l+=sample*(1-pan);out->r+=sample*(1+pan);
        if(x*x+y*y<1e-12f)s->echo_active&=~(1u<<i);
    }
}

static void metals(TsCwSynth *s,TsStereoFrame *out)
{
    const TsCwProgram *p=&s->program;
    int hit=cw_rhythm_tick(s);
    if(p->echo_count || s->echo_seen || s->echo_active || s->echo_pulse)play_echo(s,out,hit);
    for(int m=0;m<CW_METALS;m++){
        const TsCwMetal *v=p->rhythm+m;
        float *x=s->metal[m].x,*y=s->metal[m].y;
        if(hit && (v->steps&(1u<<s->step))){
            static const float strength[CW_PARTIALS]={.97f,.65f,.52f,.39f,.22f};
            for(int k=0;k<CW_PARTIALS;k++)x[k]+=strength[k]*v->level;
            s->metal[m].peak=1;
        }
        if(!s->metal[m].peak)continue;
        float sum=0,power=0;
        for(int k=0;k<CW_PARTIALS;k++){
            float u=x[k],w=y[k];
            x[k]=u*v->poles[k].a-w*v->poles[k].b;
            y[k]=u*v->poles[k].b+w*v->poles[k].a;
            sum+=y[k];power+=u*u+w*w;
        }
        if(v->heat)sum+=v->heat*(3*sum/(1+9*fabsf(sum))-sum);
        if(power<1.e-12f)s->metal[m].peak=0;
        out->l+=sum*(1-v->pan);out->r+=sum*(1+v->pan);
    }
    /* Triangle sweep over a bar. More Wind lowers the bottom of the sweep. */
    s->wind+=p->slew*.12f*(p->wind-s->wind);
    if(s->wind>.0001f){
        float t=(s->step+s->phase/(60.f*p->rate))*.125f-1;
        float depth=s->wind*(1-t*t);
        float bright=1.f-depth;
        float k=fminf(1,(640.f+54000.f*bright*bright*bright*bright)/p->rate);
        s->air_lp[0]+=k*(out->l-s->air_lp[0]);s->air_lp[1]+=k*(out->r-s->air_lp[1]);
        out->l=s->air_lp[0];out->r=s->air_lp[1];
    }else{s->air_lp[0]=out->l;s->air_lp[1]=out->r;}
}

void ts_cw_prepare(const TsCwBoard *b,unsigned rate,TsCwProgram *p)
{
    static const struct { int base,a,b;float tail,bright,grain; } mat[]={
        {12,19,36,1.13f,.60f,.26f},{36,12,27,1.5f,.86f,.48f},
        {19,12,22,.30f,.27f,.13f},{0,12,19,.42f,.18f,.09f},
        {12,7,17,.78f,.45f,.07f},  /* water */
        {19,12,31,1.95f,.82f,.31f}, /* brass */
        {12,7,24,1.41f,.51f,.19f},  /* copper */
        {24,19,31,.24f,.63f,.81f},  /* fire */
        {12,12,19,1.52f,.29f,.06f}, /* wind */
        {0,19,36,2.25f,.41f,.12f},  /* space */
        {0,19,36,2.54f,.64f,.19f},  /* gold */
        {36,12,31,1.25f,.99f,.41f}, /* silver */
        {7,12,31,.17f,.24f,.32f}, /* player */
        {24,7,24,1.2f,.74f,.42f} /* sphere */
    };
    if(rate<8000 || rate>384000)rate=48000;
    *p=(TsCwProgram){.count=b->board.count,.rate=rate,.level=b->level,
        .cleared=b->board.cleared,.quiet_robot=b->quiet_robot,
        .strain=b->clean?0:ts_cw_strain(b),.follow_fm=b->tone==CW_AUTO_TONE,
        /* FM Logic previews at C4. Keep this register independent of the plate. */
        .fm_step=(float)exp2((b->root+12*b->fm_octave-48)/12.),.fm_blend=b->fm_blend,
        .slew=1.f/(.025f*rate),.fade=1.f/(.012f*rate),
        .impact_decay=expf(-1.f/(.014f*rate)),.rub_decay=expf(-1.f/(.11f*rate))};
    /* Keep all four taps distinct, even above 96 kHz. */
    CwPan axis=cw_pan_axes(b);
    prepare_metals(b,p,axis);
    prepare_echo(b,p,axis);
    if((b->board.advanced || ts_cw_gravity_active(b)) && !b->clean)
        p->creak=p->strain*(1.f+.75f*b->slip_ms/CW_SLIP_MS);
    unsigned room=rate>80000?80000:rate;
    const unsigned lengths[]={291,337,411,503};
    for(int i=0;i<4;i++)p->delay[i]=(room*lengths[i]/10000)|1u;
    for(int i=0;i<=b->board.count;i++){
        int floor=i==b->board.count;
        TsCwPiece obj=floor?(TsCwPiece){0,0,b->floor,150}:b->board.piece[i];
        int m=obj.material;
        TsCwTone *t=&p->tone[floor?CW_PLATE:i];
        if(!floor && i && m<CW_PLAYER){
            t->layers=ts_cw_units(&b->board,i);
            for(int k=0;k<t->layers;k++)t->material[k]=ts_cw_layer(&b->board,i,k);
        }
        float pan=floor?cw_side(axis,b->tilt[0],b->tilt[1])*.034f:
            cw_side(axis,obj.x-obj.y-b->board.center_x+b->board.center_y,
                    obj.x+obj.y-7-b->board.center_x-b->board.center_y)*.105f;
        float distance=floor?0:(fabsf(obj.x-3.5f-b->board.center_x)+fabsf(obj.y-3.5f-b->board.center_y))/7;
        float force=(fabsf(b->tilt[0])+fabsf(b->tilt[1]))*.06f;
        float amp=(floor?1.f:.57f+.002f*obj.kg+.06f*b->board.extra[i])*(1-.42f*distance);
        t->left=amp*(1-(pan>0?pan:0));t->right=amp*(1+(pan<0?pan:0));
        t->drive=floor?.064f+.016f*force:(i?.018f:.009f);
        t->brightness=mat[m].bright*(.40f+.65f*b->resonance+force*.5f);
        t->friction=.55f*mat[m].grain+.45f*mat[b->floor].grain;
        if(m==CW_WIND || m==CW_FIRE)t->air=1-expf(-(m==CW_FIRE?16000.f:1700.f)/rate);
        if(floor){
            static const float spectrum[]={.89f,1.5f,.32f,.23f,.74f,1.28f,.59f,.72f,.36f,1.16f,.64f,1.75f};
            t->brightness*=spectrum[m];
        }
        if(m==CW_SPACE && !(p->cleared&(1u<<i))){
            if(floor)p->space+=.20f;
            else for(int j=1;j<b->board.count;j++){
                TsCwPiece other=b->board.piece[j];
                if(!(p->cleared&(1u<<j)) && abs(obj.x-other.x)+abs(obj.y-other.y)==1)
                    p->space+=.17f;
            }
        }
        float sustain=1;
        if(!floor && b->board.advanced && !ts_cw_mixed(&b->board,i))
            sustain+=.55f*b->board.extra[i];
        t->decay=expf(-1.f/(rate*mat[m].tail*sustain*(.18f+1.85f*b->resonance)));
        int base=floor?0:mat[m].base+(i && m!=CW_STONE?(7-obj.y):0);
        if(b->tone==CW_SUB_TONE){
            if(base>=12)base-=12;
            t->brightness*=.34f;t->drive*=1.2f;
        }else if(b->tone==CW_BELL_TONE){
            if(!floor)base+=12;
            t->brightness*=1.65f;t->decay=sqrtf(t->decay);
        }
        /* Leave pan intact for the last chord. Time to -60 dB is separate
           from the movement slew, impact resonance and next-deck fade. */
        if(!floor && (p->cleared&(1u<<i)) && ts_cw_open(b)){
            float seconds=2.f+1.6f*b->resonance+.64f*mat[m].tail;
            t->release_decay=expf(-6.907755f/(rate*seconds));
        }
        int interval[]={base,base+mat[m].a,base+mat[m].b};
        /* Keep the fundamental. Revoice the two existing upper modes in
           layer order. All note choices still pass through locked(). */
        if(!floor && ts_cw_mixed(&b->board,i)){
            unsigned present=1u<<m;
            float tail=mat[m].tail;
            for(int k=1;k<=b->board.extra[i];k++){
                int cap=ts_cw_layer(&b->board,i,k);
                present|=1u<<cap;
                interval[k]=base+mat[cap].base+mat[cap].a;
                if(k==1)interval[2]=base+mat[cap].base+mat[cap].b;
                t->brightness=.45f*t->brightness+mat[cap].bright*(.65f+.61f*b->resonance);
                t->friction=.5f*(t->friction+mat[cap].grain);
                tail=.45f*tail+.55f*mat[cap].tail;
            }
            if((present&(1u<<CW_GLASS)) && (present&(1u<<CW_STONE)))t->brightness*=1.44f;
            if(present&(1u<<CW_WATER))t->flutter=present&(1u<<CW_STEEL)?.92f:.45f;
            if(present&(1u<<CW_WIND))t->sweep=present&(1u<<CW_GLASS)?1.f:.66f;
            if(present&(1u<<CW_FIRE)){t->air=1-expf(-16000.f/rate);t->grain=.48f;}
            else if(present&(1u<<CW_WIND))t->air=1-expf(-1700.f/rate);
            if(ts_cw_jammed(&b->board,i)){t->flutter=1.25f;t->grain=.85f;}
            t->decay=expf(-1.f/(rate*tail*(.18f+1.85f*b->resonance)*(b->tone==CW_BELL_TONE?2:1)));
        }
        /* On a completed silhouette the four existing voices play one
           voicing in reading order. Keep their phase, pan and material.
           The scale lock below also applies to every chord partial. */
        if(!floor && i && b->board.form>0 && b->board.form<CW_FORMS &&
           b->board.count==5 && b->board.groups && t->release_decay){
            static const int chord[CW_FORMS][4]={
                {0},{0,12,24,36},{0,7,12,19},{0,7,12,31},
                {0,12,19,24},{0,19,24,31}
            };
            int rank=0;
            for(int j=1;j<b->board.count;j++){
                TsCwPiece other=b->board.piece[j];
                rank+=8*other.y+other.x<8*obj.y+obj.x;
            }
            int note=chord[b->board.form][rank]+(b->tone==CW_BELL_TONE?24:12);
            if(b->tone==CW_SUB_TONE)note-=12;
            interval[0]=note;interval[1]=note+12;interval[2]=note+19;
            t->bloom=.040f+.016f*b->resonance;
        }
        for(int k=0;k<3;k++){
            int note=locked(b->scale,interval[k]);
            double hz=32.7031956626*exp2((b->root+note+12*(b->octave-1))/12.);
            while(hz>.44*rate)hz*=.5;
            if(!k)t->sample_step=(float)(hz/261.6255653);
            double phase=6.283185307179586*hz/rate;
            t->cosine[k]=cos(phase);t->sine[k]=sin(phase);
        }
    }
    p->space=fminf(.68f,p->space);
}

void ts_cw_start(TsCwSynth *s)
{
    if(!s->noise){
        s->noise=0x613c46bu;
        for(int i=0;i<=CW_PLATE;i++)for(int k=0;k<3;k++){
            s->voice[i].x[k]=((i+k)%3)?1:-1;
        }
    }
    s->playing=1;
}

void ts_cw_strike(TsCwSynth *s,TsCwAction a)
{
    if((unsigned)a.body>=s->program.count)return;
    /* Even with all contacts muted, the final chord needs its release.
       The clocked metal voices have their own attack path in metals(). */
    if(a.cleared && s->playing){
        for(unsigned i=1;i<s->program.count;i++)
            if((a.cleared&(1u<<i)) && s->program.tone[i].release_decay)
                s->voice[i].release=1;
    }
    if(s->program.quiet_robot==CW_ALL_HITS_OFF)return;
    TsCwVoice *floor=&s->voice[CW_PLATE];
    if(a.restored){
        /* Let the clean plate ring into the room once, without an impact. */
        if(s->playing){floor->ring=1;s->burst=1;}
        return;
    }
    if(a.slid && a.over){
        floor->hit=1;floor->rub=1;floor->ring=1;
    }
    if(a.jammed){
        s->voice[a.body].ring=1;
        s->voice[a.body].rub=.78f;
    }
    if(a.over)s->sweep=1;
    if(a.space || a.escape || a.patched)s->burst=1;
    if(a.blast){s->burst=1;s->voice[CW_PLATE].hit=.76f;s->voice[CW_PLATE].ring=1;}
    if(a.unlocked || a.delivered || a.peeled)s->burst=fmaxf(.54f,s->burst);
    /* A full-strength drop belongs to the falling load. Turning off the
       player's footsteps and knocks leaves that impact and deliberate scrapes. */
    if(s->program.quiet_robot==CW_AVATAR_OFF && a.hit<1){
        if(!a.body)return;
        a.hit=0;
    }
    TsCwVoice *v=&s->voice[a.body];
    if(a.cleared)floor->ring=fminf(1,floor->ring+.6f);
    v->hit=fmaxf(v->hit,a.hit);v->rub=fmaxf(v->rub,a.rub);
    v->ring=fminf(1,v->ring+a.hit+.24f*a.rub);
    floor->ring=fminf(1,floor->ring+.48f*a.hit+.18f*a.rub);
    floor->hit=fmaxf(floor->hit,.38f*a.hit);
    floor->rub=fmaxf(floor->rub,.27f*a.rub);
}

/* No callback references to a bank, editor or Mosaic source. Bound the source
   snapshot to four seconds, resample off-thread and window the loop edges. */
int ts_cw_texture(TsCwTexture *out,const TsSample *s,size_t first,size_t last,unsigned rate)
{
    if(!out || !s || !s->data || last>s->frames || first>=last || last-first<2 ||
       !s->sample_rate || !ts_sample_valid_channels(s->channels) || rate<8000 || rate>384000)return 0;
    unsigned n=(unsigned)fmin(4.*rate,(last-first)*(double)rate/s->sample_rate);
    if(n<2)return 0;
    float *data=malloc(n*sizeof(float));
    if(!data)return 0;
    for(unsigned i=0;i<n;i++){
        double f=i*(double)s->sample_rate/rate;
        size_t at=first+(size_t)f;
        float l=ts_sample_read_mono(s,at),r=at+1<last?ts_sample_read_mono(s,at+1):l;
        float v=l+(r-l)*(float)(f-(size_t)f);
        float fade=fminf(1.f,fminf(i,n-1-i)/(.008f*rate));
        data[i]=isfinite(v)?fmaxf(-1,fminf(1,v))*fade:0;
    }
    *out=(TsCwTexture){data,n};return 1;
}

/* Live mix only. The existing card slew interpolates the gains. Never write
   pan, gain, timing or revision into a project, including at detach. */
void ts_cw_modulate(void *state,uint64_t epoch,uint64_t id,float *left,float *right)
{
    TsCwSynth *s=state;
    if(s->binding_count && s->binding_epoch==epoch){
        int lo=0,hi=s->binding_count;
        while(lo<hi){
            int mid=(lo+hi)/2;
            if(s->bindings[mid].id<id)lo=mid+1;
            else hi=mid;
        }
        if(lo<s->binding_count && s->bindings[lo].id==id){
            int m=s->bindings[lo].material;
            /* Keep a linked bed audible when its material disappears. */
            float trim=.40f+.10f*fminf(6,s->program.units[m]);
            *left*=trim;*right*=trim;
        }
    }
    for(unsigned i=0;i<s->program.count;i++){
        if((s->program.cleared&(1u<<i)) || s->link[i].id!=id || s->link[i].epoch!=epoch)continue;
        const TsCwTone *t=&s->program.tone[i];
        s->card_seen|=1u<<i;
        *left*=.18f+.82f*t->left;*right*=.18f+.82f*t->right;
        return;
    }
}

/* All four smoothed controls have bounded, finite targets. Avoid a pair
   of library calls on every sample, including on a settled board. */
static inline float cw_slew_delta(float delta,float limit)
{
    return delta>limit?limit:delta< -limit?-limit:delta;
}

/* Smoothly bring in the current FM preview. Its own waveform, envelope
   and modulation are audible. The existing tonal plate stays underneath. */
static float fm_layer(TsCwSynth *s)
{
    float target=!s->bank && s->program.follow_fm && s->fm.frames?1:0;
    s->fm_level+=cw_slew_delta(target-s->fm_level,s->program.fade);
    if(!s->fm_level)return 0;
    float sample=0;
    if(s->fm.frames){
        unsigned n=(unsigned)s->fm_position;
        unsigned next=n+1<s->fm.frames?n+1:0;
        sample=s->fm.data[n]+(s->fm.data[next]-s->fm.data[n])*(s->fm_position-n);
        s->fm_position+=s->program.fm_step;
        while(s->fm_position>=s->fm.frames)s->fm_position-=s->fm.frames;
    }
    if(s->fm_fade>0){
        sample+=s->fm_fade*(s->fm_from-sample);
        s->fm_fade-=s->program.fade;
    }
    s->fm_value=sample;
    return s->fm_level*sample*s->fm_mix*.24f;
}

static float plate_output(float x,float strain)
{
    if(strain>0)x+=strain*(10*x/(1+52*fabsf(x))-x);
    return x;
}

/* Four cross-fed taps with an orthogonal feedback matrix. Space excites the
   room while touching other blocks. Release the tail and skip it at rest. */
static void room_mix(TsCwSynth *s,TsStereoFrame *out)
{
    TsCwProgram *p=&s->program;
    if(!p->space && !s->burst && !s->tail)return;
    s->space+=.22f*p->slew*(fmaxf(p->space,s->burst)-s->space);
    if(s->burst>0)s->burst=fmaxf(0,s->burst-.018f*p->slew);
    if(p->space || s->burst || s->space>.0001f)s->tail=5*p->rate;
    else s->space=0;
    float sum=0;
    for(int k=0;k<4;k++){
        float x=s->delay[k][s->cursor[k]];
        s->damped[k]+=.44f*(x-s->damped[k]);
        sum+=s->damped[k];
    }
    for(int k=0;k<4;k++){
        float in=(k&1?out->r:out->l)*s->space*(k>=2?-.37f:.37f);
        float feedback=.84f*(.5f*sum-s->damped[k]);
        s->delay[k][s->cursor[k]]=s->tail>4096?in+feedback:0;
        if(++s->cursor[k]>=p->delay[k])s->cursor[k]=0;
    }
    out->l+=.52f*(s->damped[0]-s->damped[3]);
    out->r+=.52f*(s->damped[1]-s->damped[2]);
    if(s->tail)--s->tail;
}

/* One bounded, pitched read per audible layer. Loops are windowed by
   ts_cw_texture off the device. A bank swap can shorten a loop mid-note. */
static float bank_sample(const TsCwBank *bank,const TsCwTone *t,TsCwVoice *v,float fade)
{
    float sum=0;
    if(bank)for(unsigned k=0;k<t->layers;k++){
        unsigned m=t->material[k];
        if(m>=CW_SLOTS)continue;
        TsCwTexture clip=bank->texture[m];
        if(!clip.frames)continue;
        float at=v->position[k];
        if(at>=clip.frames)at=0;
        unsigned i=(unsigned)at,j=i+1==clip.frames?0:i+1;
        float x=clip.data[i]+(clip.data[j]-clip.data[i])*(at-i);
        sum+=x*bank->gain[m];
        at+=t->sample_step;
        v->position[k]=at>=clip.frames?at-clip.frames:at;
    }
    if(t->layers>1)sum*=t->layers==2?.70f:.56f;
    if(v->blend>0){
        sum+=v->blend*(v->from-sum);
        v->blend=fmaxf(0,v->blend-fade);
    }
    v->last_sample=sum;
    return sum;
}

static TsStereoFrame mix_deck(TsCwSynth *s)
{
    TsStereoFrame out={0,0};
    TsCwProgram *p=&s->program;
    if(!s->playing && s->gain<=0)return out;
    float target=s->playing?p->level:0;
    s->gain+=cw_slew_delta(target-s->gain,p->fade);
    s->strain+=cw_slew_delta(p->strain-s->strain,p->slew);
    s->fm_mix+=p->slew*(p->fm_blend-s->fm_mix);
    float fm=fm_layer(s);
    float native=1.f-s->fm_mix*s->fm_level;
    s->drift+=.43f/p->rate;
    if(s->drift>=1)s->drift-=1;
    float wave=1-4*fabsf(s->drift-.5f);
    float sway=wave*(1.5f-.5f*wave*wave);
    /* A rotating pair per mode avoids sin/cos in the render loop. Double
       state preserves the low fundamental over long unattended sessions. */
    for(int i=(int)p->count;i>=0;i--){
        int j=i==(int)p->count?CW_PLATE:i;
        TsCwTone *t=&p->tone[j];TsCwVoice *v=&s->voice[j];
        float left=t->left,right=t->right;
        if(p->cleared&(1u<<j)){
            if(!t->release_decay || v->release<.0001f)v->release=0;
            if(!v->release && v->left+v->right<.00001f)continue;
            left*=v->release;right*=v->release;
            v->release*=t->release_decay;
        }else v->release=0;
        v->left+=p->slew*(left-v->left);v->right+=p->slew*(right-v->right);
        for(int k=0;k<3;k++){
            double x=v->x[k],y=v->y[k];
            v->x[k]=x*t->cosine[k]-y*t->sine[k];
            v->y[k]=x*t->sine[k]+y*t->cosine[k];
        }
        float a=(float)v->y[0],b=(float)v->y[1],c=(float)v->y[2];
        /* Phase modulation of the upper modes leaves the root steady.
           Quadrature signals come from the same three oscillators. */
        if(t->flutter){
            float bend=t->flutter*sway;
            b=b*(1-.5f*bend*bend)+(float)v->x[1]*bend;
            c=c*(1-.5f*bend*bend)-(float)v->x[2]*bend;
        }
        float contact=0,drive=t->drive;
        if(j==CW_PLATE && p->creak && p->quiet_robot!=CW_ALL_HITS_OFF){
            s->creak+=(.52f+p->creak*.86f+.2f*sway)/p->rate;
            if(s->creak>=1)s->creak-=1;
            float pulse=fmaxf(0,1-7*s->creak);
            contact+=.055f*p->creak*pulse*pulse*(b+.65f*a*c);
        }
        if(v->rub>0 || v->hit>0){
            s->noise=1664525u*s->noise+1013904223u;
            float noise=(s->noise>>8)*(1.f/8388608.f)-1;
            v->filter+=t->friction*(noise-v->filter);
            contact+=v->filter*(.43f*v->hit+(.18f+.10f*a)*v->rub);
            contact+=.032f*v->rub*(a*b+.6f*c);
            v->hit*=p->impact_decay;v->rub*=p->rub_decay;
            if(v->hit<1e-6f)v->hit=0;
            if(v->rub<1e-6f)v->rub=0;
        }
        if(t->air){
            s->noise=1664525u*s->noise+1013904223u;
            float noise=(s->noise>>8)*(1.f/8388608.f)-1;
            v->air+=t->air*(noise-v->air);
            contact+=v->air*(.019f+.043f*v->ring)*(.65f+.35f*a*b);
        }
        if(j<CW_PIECES && s->texture[j].frames){
            const TsCwTexture *tex=&s->texture[j];
            float sample=tex->data[v->pos];
            if(++v->pos==tex->frames)v->pos=0;
            /* Source envelope excites tuned modes without importing its pitch. */
            v->excitation+=(fabsf(sample)-v->excitation)*p->slew*3;
            drive=.35f*drive+.17f*v->excitation;
        }
        /* Raise the continuous bed independently of strikes and FM. */
        drive*=native*3.f;
        if(t->air)contact*=.58f+.42f*native;
        float value=contact+(drive+.086f*v->ring)*a+
            t->brightness*(drive*.46f+.12f*v->ring)*(b+.53f*c);
        if(t->layers && (s->bank || v->blend>0))
            value+=bank_sample(s->bank,t,v,p->fade)*(.115f+.075f*v->ring);
        if(t->bloom && v->release)
            value+=t->bloom*fminf(1,(1-v->release)*14)*(a+.23f*b+.09f*c);
        if(t->grain)value+=t->grain*(.032f+.05f*v->ring)*b*c*sway;
        if(t->sweep){
            float open=.5f+.5f*sway;
            float coef=fminf(1,(550.f+44000.f*open*open*open)/p->rate);
            v->shade+=coef*(value-v->shade);
            value+=t->sweep*(v->shade-value);
        }else v->shade=value;
        if(j==CW_PLATE)value+=fm;
        v->ring*=t->decay;
        if(v->ring<1e-6f)v->ring=0;
        out.l+=value*v->left;out.r+=value*v->right;
    }
    metals(s,&out);
    room_mix(s,&out);
    out.l=plate_output(out.l*s->gain,s->strain);out.r=plate_output(out.r*s->gain,s->strain);
    /* One-second dip as a cube goes over the edge. Filter the game bus
       after saturation, before its existing recorder and FX Canvas route. */
    if(s->sweep>0){
        float u=1-fminf(1,fminf((1-s->sweep)*3.f,s->sweep*1.78f));
        float c=fminf(1,900.f/p->rate+u*u*u);
        s->low[0]+=c*(out.l-s->low[0]);s->low[1]+=c*(out.r-s->low[1]);
        out.l=s->low[0];out.r=s->low[1];s->sweep-=1.f/p->rate;
    }else {s->low[0]=out.l;s->low[1]=out.r;}
    ++s->frames;return out;
}

/* Loan the previous DSP state to a short fade. Keep no borrowed tile,
   Mosaic or preview pointers in the tail. A single live FM buffer can
   be read by both banks during a callback under the same device lock. */
void ts_cw_transition(TsCwSynth *s,TsCwSynth *previous,unsigned seconds)
{
    if(!s->playing || !s->program.rate || !seconds || !previous || previous==s){
        s->fade_left=0;s->previous=NULL;return;
    }
    *previous=*s;
    previous->previous=NULL;
    previous->fade_left=0;
    previous->bindings=NULL;previous->binding_count=0;
    for(int i=0;i<CW_PIECES;i++)if(previous->texture[i].frames){
        TsCwTone *tone=&previous->program.tone[i];
        tone->drive=.35f*tone->drive+.17f*previous->voice[i].excitation;
    }
    memset(previous->texture,0,sizeof previous->texture);
    previous->fm=(TsCwTexture){0};
    s->previous=previous;
    s->fade_left=s->fade_length=s->program.rate*(seconds>12?12:seconds);
    memset(s->metal,0,sizeof s->metal);
}

static TsStereoFrame cw_instrument(TsCwSynth *s)
{
    TsStereoFrame out;
    if(!s->playing){s->fade_left=0;s->previous=NULL;}
    if(s->fade_left && s->previous){
        TsCwSynth *old=s->previous;
        old->bank=s->bank;old->fm=s->fm;old->fm_position=s->fm_position;
        old->program.level=s->program.level;old->program.fm_step=s->program.fm_step;
        old->program.bpm=s->program.bpm;
        old->program.quiet_robot=s->program.quiet_robot;
        TsStereoFrame a=mix_deck(old);
        old->fm=(TsCwTexture){0};
        TsStereoFrame b=mix_deck(s);
        float t=1.f-s->fade_left/(float)s->fade_length;
        float k=t*t*(3-2*t);
        out.l=a.l+k*(b.l-a.l);out.r=a.r+k*(b.r-a.r);
        if(!--s->fade_left)s->previous=NULL;
    }else out=mix_deck(s);
    /* Calibrated at the instrument tap, after the two decks combine.
       Linear through ordinary play. One linked soft knee keeps the stereo
       image intact on simultaneous drops and resonant stacks. */
    float gain=2.25f;
    float l=fabsf(out.l),r=fabsf(out.r);
    float peak=(l>r?l:r)*gain;
    if(peak>.42f){
        float excess=peak-.42f;
        gain*=(.42f+.27f*excess/(.27f+excess))/peak;
    }
    out.l*=gain;out.r*=gain;
    return out;
}

/* This is the board recorder tap, before the host program trim and card FX. */
static void cw_meter_take(TsCwSynth *s,TsStereoFrame out)
{
    if(fabsf(out.l)>s->peak[0])s->peak[0]=fabsf(out.l);
    if(fabsf(out.r)>s->peak[1])s->peak[1]=fabsf(out.r);
}

TsStereoFrame ts_cw_mix(TsCwSynth *s)
{
    TsStereoFrame out=cw_instrument(s);
    cw_meter_take(s,out);
    return out;
}
#include "ts_counterweight_filter.inc"
