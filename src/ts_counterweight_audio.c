#include "tapesister/counterweight.h"
#include <math.h>
#include <stdlib.h>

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

void ts_cw_prepare(const TsCwBoard *b,unsigned rate,TsCwProgram *p)
{
    static const struct { int base,a,b;float tail,bright,grain; } mat[]={
        {12,19,36,1.13f,.60f,.26f},{36,12,27,1.5f,.86f,.48f},
        {19,12,22,.30f,.27f,.13f},{0,12,19,.42f,.18f,.09f},
        {12,7,17,.78f,.45f,.07f},{7,12,31,.17f,.24f,.32f}
    };
    if(rate<8000 || rate>384000)rate=48000;
    *p=(TsCwProgram){.count=b->board.count,.rate=rate,.level=b->level,
        .cleared=b->board.cleared,.bank=ts_cw_slot(b,0),.quiet_robot=b->quiet_robot,
        .strain=b->clean?0:ts_cw_strain(b),.follow_fm=b->tone==CW_AUTO_TONE,
        /* FM Logic renders at C4. Play its preview at the root in octave 2. */
        .fm_step=(float)exp2((b->root-24)/12.),
        .slew=1.f/(.025f*rate),.fade=1.f/(.012f*rate),
        .impact_decay=expf(-1.f/(.014f*rate)),.rub_decay=expf(-1.f/(.11f*rate))};
    for(int i=0;i<=b->board.count;i++){
        int floor=i==b->board.count;
        TsCwPiece obj=floor?(TsCwPiece){0,0,b->floor,150}:b->board.piece[i];
        int m=obj.material;
        TsCwTone *t=&p->tone[floor?CW_PLATE:i];
        float pan=floor?b->tilt[0]*.034f:(obj.x-obj.y)*.105f;
        float distance=floor?0:(fabsf(obj.x-3.5f)+fabsf(obj.y-3.5f))/7;
        float force=(fabsf(b->tilt[0])+fabsf(b->tilt[1]))*.06f;
        float amp=(floor?1.f:.57f+.002f*obj.kg)*(1-.42f*distance);
        t->left=amp*(1-(pan>0?pan:0));t->right=amp*(1+(pan<0?pan:0));
        t->drive=floor?.064f+.016f*force:(i?.018f:.009f);
        t->brightness=mat[m].bright*(.40f+.65f*b->resonance+force*.5f);
        t->friction=.55f*mat[m].grain+.45f*mat[b->floor].grain;
        t->decay=expf(-1.f/(rate*mat[m].tail*(.18f+1.85f*b->resonance)));
        int base=floor?0:mat[m].base+(i && m!=CW_STONE?(7-obj.y):0);
        if(b->tone==CW_SUB_TONE){
            if(base>=12)base-=12;
            t->brightness*=.34f;t->drive*=1.2f;
        }else if(b->tone==CW_BELL_TONE){
            if(!floor)base+=12;
            t->brightness*=1.65f;t->decay=sqrtf(t->decay);
        }
        if(!floor && (p->cleared&(1u<<i)))t->left=t->right=0;
        int interval[]={base,base+mat[m].a,base+mat[m].b};
        for(int k=0;k<3;k++){
            int note=locked(b->scale,interval[k]);
            double hz=32.7031956626*exp2((b->root+note)/12.);
            while(hz>.44*rate)hz*=.5;
            double phase=6.283185307179586*hz/rate;
            t->cosine[k]=cos(phase);t->sine[k]=sin(phase);
        }
    }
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
    /* A full-strength drop belongs to the falling load. Turning off the
       robot's motor and knock leaves that impact and deliberate scrapes. */
    if(s->program.quiet_robot && a.hit<1){
        if(!a.body)return;
        a.hit=0;
    }
    TsCwVoice *v=&s->voice[a.body],*floor=&s->voice[CW_PLATE];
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
    for(unsigned i=0;i<s->program.count;i++){
        unsigned slot=s->program.bank+i;
        if((s->program.cleared&(1u<<i)) || s->link[slot].id!=id || s->link[slot].epoch!=epoch)continue;
        const TsCwTone *t=&s->program.tone[i];
        s->card_seen|=1u<<i;
        *left*=.18f+.82f*t->left;*right*=.18f+.82f*t->right;
        return;
    }
}

static float limit(float v)
{
    /* Bounded even if several long, coherent decays coincide. */
    return v/(1.f+fabsf(v)*1.45f);
}

/* Smoothly bring in the current FM preview. Its own waveform, envelope
   and modulation are audible. The existing tonal plate stays underneath. */
static float fm_layer(TsCwSynth *s)
{
    float target=s->program.follow_fm && s->fm.frames?1:0;
    s->fm_level+=fmaxf(-s->program.fade,fminf(s->program.fade,target-s->fm_level));
    if(!s->fm_level)return 0;
    float sample=0;
    if(s->fm.frames){
        unsigned n=(unsigned)s->fm_position;
        unsigned next=n+1<s->fm.frames?n+1:0;
        sample=s->fm.data[n]+(s->fm.data[next]-s->fm.data[n])*(s->fm_position-n);
        s->fm_position+=s->program.fm_step;
        if(s->fm_position>=s->fm.frames)s->fm_position-=s->fm.frames;
    }
    if(s->fm_fade>0){
        sample+=s->fm_fade*(s->fm_from-sample);
        s->fm_fade-=s->program.fade;
    }
    s->fm_value=sample;
    return s->fm_level*sample*.18f;
}

static float plate_output(float x,float strain)
{
    if(strain>0)x+=strain*(10*x/(1+52*fabsf(x))-x);
    return limit(x);
}

TsStereoFrame ts_cw_mix(TsCwSynth *s)
{
    TsStereoFrame out={0,0};
    TsCwProgram *p=&s->program;
    if(!s->playing && s->gain<=0)return out;
    float target=s->playing?p->level:0;
    s->gain+=fmaxf(-p->fade,fminf(p->fade,target-s->gain));
    s->strain+=fmaxf(-p->slew,fminf(p->slew,p->strain-s->strain));
    /* A rotating pair per mode avoids sin/cos in the render loop. Double
       state preserves the low fundamental over long unattended sessions. */
    for(int i=(int)p->count;i>=0;i--){
        int j=i==(int)p->count?CW_PLATE:i;
        TsCwTone *t=&p->tone[j];TsCwVoice *v=&s->voice[j];
        if((p->cleared&(1u<<j)) && v->left+v->right<.00001f)continue;
        v->left+=p->slew*(t->left-v->left);v->right+=p->slew*(t->right-v->right);
        for(int k=0;k<3;k++){
            double x=v->x[k],y=v->y[k];
            v->x[k]=x*t->cosine[k]-y*t->sine[k];
            v->y[k]=x*t->sine[k]+y*t->cosine[k];
        }
        float a=(float)v->y[0],b=(float)v->y[1],c=(float)v->y[2];
        float contact=0,drive=t->drive;
        if(v->rub>0 || v->hit>0){
            s->noise=1664525u*s->noise+1013904223u;
            float noise=(s->noise>>8)*(1.f/8388608.f)-1;
            v->filter+=t->friction*(noise-v->filter);
            contact=v->filter*(.43f*v->hit+(.18f+.10f*a)*v->rub);
            contact+=.032f*v->rub*(a*b+.6f*c);
            v->hit*=p->impact_decay;v->rub*=p->rub_decay;
            if(v->hit<1e-6f)v->hit=0;
            if(v->rub<1e-6f)v->rub=0;
        }
        if(j<CW_PIECES && s->texture[p->bank+j].frames){
            const TsCwTexture *tex=&s->texture[p->bank+j];
            float sample=tex->data[v->pos];
            if(++v->pos==tex->frames)v->pos=0;
            /* Source envelope excites tuned modes without importing its pitch. */
            v->excitation+=(fabsf(sample)-v->excitation)*p->slew*3;
            drive=.35f*drive+.17f*v->excitation;
        }
        float value=contact+(drive+.086f*v->ring)*a+
            t->brightness*(drive*.46f+.12f*v->ring)*(b+.53f*c);
        if(j==CW_PLATE)value+=fm_layer(s);
        v->ring*=t->decay;
        if(v->ring<1e-6f)v->ring=0;
        out.l+=value*v->left;out.r+=value*v->right;
    }
    out.l=plate_output(out.l*s->gain,s->strain);out.r=plate_output(out.r*s->gain,s->strain);
    if(fabsf(out.l)>s->peak[0])s->peak[0]=fabsf(out.l);
    if(fabsf(out.r)>s->peak[1])s->peak[1]=fabsf(out.r);
    ++s->frames;return out;
}
