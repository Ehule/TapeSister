#include "tapesister/master_eq.h"
#include <math.h>
#include <string.h>

static double clamp(double x,double lo,double hi,double fallback)
{ return !isfinite(x)?fallback:fmax(lo,fmin(hi,x)); }
float ts_master_eq_max_hz(unsigned rate)
{ return rate ? fmaxf(20,fminf(20000,.45f*rate)) : 20000; }
const char *ts_master_eq_type_name(int type)
{
    static const char *names[]={"BELL","LOW SHELF","HIGH SHELF","HIGH PASS","LOW PASS","NOTCH"};
    return names[type>=0 && type<TS_EQ_TYPE_COUNT?type:0];
}
int ts_master_eq_has_gain(int type) { return type<=TS_EQ_HIGH_SHELF; }
void ts_master_eq_default(TsMasterEqControls *c)
{
    static const float hz[]={80,300,1000,4000,12000};
    memset(c,0,sizeof(*c));
    for(int i=0;i<TS_MASTER_EQ_BANDS;++i)c->band[i]=(TsEqBand){1,TS_EQ_BELL,hz[i],0,.70710678f};
}
/* Frequency switch positions printed on the LiNTEC hardware faceplate. */
static const int program_low_hz[] = {20,30,60,100,150};
static const int program_high_hz[] = {1000,1500,2000,3000,4000,5000,8000,10000,12000,14000,16000};
static const int program_atten_hz[] = {4000,8000,12000,16000,20000};

int ts_program_eq_detents(int control)
{
    switch(control) {
    case TS_PROGRAM_LOW_FREQ: return sizeof(program_low_hz)/sizeof(*program_low_hz);
    case TS_PROGRAM_HIGH_FREQ: return sizeof(program_high_hz)/sizeof(*program_high_hz);
    case TS_PROGRAM_ATTEN_FREQ: return sizeof(program_atten_hz)/sizeof(*program_atten_hz);
    default: return 0;
    }
}
float ts_program_eq_max(int control)
{
    int count=ts_program_eq_detents(control);
    return count ? count-1 : 10;
}
static float program_value(int control, float value)
{
    int count=ts_program_eq_detents(control);
    return count ? (float)round(clamp(value,0,count-1,0)) : (float)clamp(value,0,10,0);
}
void ts_program_eq_set(TsMasterEqControls *c,int control,float value)
{
    if(control>=0 && control<TS_PROGRAM_COUNT)c->program[control]=program_value(control,value);
}
static int program_frequency(int control,float value)
{
    int i=(int)program_value(control,value);
    if(control==TS_PROGRAM_LOW_FREQ)return program_low_hz[i];
    if(control==TS_PROGRAM_HIGH_FREQ)return program_high_hz[i];
    return program_atten_hz[i];
}
void ts_program_eq_label(char *label,size_t size,int control,float value)
{
    static const char *const names[]={"LF BOOST","LF ATTEN","HF BOOST","HF ATTEN",
        "LOW FREQ","HF WIDTH","BOOST FREQ","ATTEN FREQ"};
    if(control<0 || control>=TS_PROGRAM_COUNT){snprintf(label,size,"?");return;}
    if(ts_program_eq_detents(control)) {
        int hz=program_frequency(control,value);
        if(hz>=1000)snprintf(label,size,"%s %g KHZ",names[control],hz/1000.0);
        else snprintf(label,size,"%s %d HZ",names[control],hz);
    } else snprintf(label,size,"%s %.1f",names[control],value);
}
void ts_master_eq_sanitize(TsMasterEqControls *c)
{
    c->enabled=c->enabled!=0;
    c->mode=c->mode==TS_EQ_PROGRAM ? TS_EQ_PROGRAM : TS_EQ_FIVE_BAND;
    for(int i=0;i<TS_PROGRAM_COUNT;++i)ts_program_eq_set(c,i,c->program[i]);
    if(c->solo_band<0 || c->solo_band>TS_MASTER_EQ_BANDS)c->solo_band=0;
    for(int i=0;i<TS_MASTER_EQ_BANDS;++i) {
        TsEqBand *b=&c->band[i]; b->enabled=b->enabled!=0;
        if(b->type<0 || b->type>=TS_EQ_TYPE_COUNT)b->type=TS_EQ_BELL;
        b->frequency=(float)clamp(b->frequency,20,20000,1000);
        b->gain_db=(float)clamp(b->gain_db,-12,12,0);
        b->q=(float)clamp(b->q,.3,8,.70710678);
    }
}
const char *ts_master_eq_preset_name(int p)
{
    static const char *names[]={"FLAT","RUMBLE CUT","LESS BOOM","WARM",
                               "PRESENCE","AIR","SOFTEN HIGHS","TELEPHONE"};
    return p>=0 && p<TS_EQ_PRESET_COUNT?names[p]:"CUSTOM";
}
int ts_master_eq_preset(TsMasterEqControls *c,int p)
{
    if(!c || p<0 || p>=TS_EQ_PRESET_COUNT)return 0;
    ts_master_eq_default(c);c->enabled=1;
    switch(p) {
    case TS_EQ_PRESET_RUMBLE_CUT:
        c->band[0]=(TsEqBand){1,TS_EQ_HIGH_PASS,30,0,.70710678f};break;
    case TS_EQ_PRESET_LESS_BOOM:
        c->band[0]=(TsEqBand){1,TS_EQ_HIGH_PASS,30,0,.70710678f};
        c->band[1]=(TsEqBand){1,TS_EQ_LOW_SHELF,150,-3,.70710678f};
        c->band[2]=(TsEqBand){1,TS_EQ_BELL,250,-2,.8f};break;
    case TS_EQ_PRESET_WARM:
        c->band[0]=(TsEqBand){1,TS_EQ_LOW_SHELF,180,2,.70710678f};
        c->band[4]=(TsEqBand){1,TS_EQ_HIGH_SHELF,5500,-2,.70710678f};break;
    case TS_EQ_PRESET_PRESENCE:
        c->band[0]=(TsEqBand){1,TS_EQ_HIGH_PASS,35,0,.70710678f};
        c->band[1]=(TsEqBand){1,TS_EQ_LOW_SHELF,180,-1.5f,.70710678f};
        c->band[3]=(TsEqBand){1,TS_EQ_BELL,2500,2,.7f};break;
    case TS_EQ_PRESET_AIR:
        c->band[4]=(TsEqBand){1,TS_EQ_HIGH_SHELF,9000,2,.70710678f};break;
    case TS_EQ_PRESET_SOFTEN_HIGHS:
        c->band[3]=(TsEqBand){1,TS_EQ_BELL,6500,-1.5f,.7f};
        c->band[4]=(TsEqBand){1,TS_EQ_HIGH_SHELF,3500,-3,.70710678f};break;
    case TS_EQ_PRESET_TELEPHONE:
        c->band[0]=(TsEqBand){1,TS_EQ_HIGH_PASS,350,0,.70710678f};
        c->band[2]=(TsEqBand){1,TS_EQ_BELL,1400,2,.9f};
        c->band[4]=(TsEqBand){1,TS_EQ_LOW_PASS,3500,0,.70710678f};break;
    default:break;
    }
    return 1;
}
int ts_master_eq_preset_match(const TsMasterEqControls *c)
{
    if(c->mode==TS_EQ_PROGRAM)return -1;
    for(int p=0;p<TS_EQ_PRESET_COUNT;++p) {
        TsMasterEqControls preset;ts_master_eq_preset(&preset,p);
        if(!memcmp(c->band,preset.band,sizeof(c->band)))return p;
    }
    return -1;
}
int ts_master_eq_band_active(const TsMasterEqControls *c,int band)
{
    if(band<0 || band>=TS_MASTER_EQ_BANDS)return 0;
    return c->solo_band?c->solo_band==band+1:c->band[band].enabled;
}
void ts_master_eq_toggle_band(TsMasterEqControls *c,int band)
{
    if(band<0 || band>=TS_MASTER_EQ_BANDS)return;
    /* A plain click on the soloed band bypasses it. Other clicks toggle the
       remembered state. Both leave solo without disturbing the other bands. */
    c->band[band].enabled=c->solo_band==band+1?0:!c->band[band].enabled;
    c->solo_band=0;
}
static TsEqBand active_band(const TsMasterEqControls *c,int band)
{
    TsEqBand b=c->band[band];b.enabled=ts_master_eq_band_active(c,band);return b;
}
/* RBJ biquads, normalized a0; formula reference: https://www.w3.org/TR/audio-eq-cookbook/
   Manual edits run on the control thread; morphs update at 100 Hz on audio.
   Each fading filter has fixed stable poles; rapid targets coalesce. */
TsEqCoefficients ts_master_eq_coefficients(TsEqBand b,unsigned rate)
{
    TsEqCoefficients c={1,0,0,0,0};
    if(!rate || !b.enabled || (ts_master_eq_has_gain(b.type) && b.gain_db==0))return c;
    double w=6.283185307179586*clamp(b.frequency,20,ts_master_eq_max_hz(rate),1000)/rate;
    double cs=cos(w),sn=sin(w),a=sn/(2*clamp(b.q,.3,8,.70710678));
    double A=pow(10,clamp(b.gain_db,-12,12,0)/40),v=2*sqrt(A)*a;
    double a0=1+a,a1=-2*cs,a2=1-a,b0=1,b1=-2*cs,b2=1;
    switch(b.type) {
    case TS_EQ_BELL: b0=1+a*A;b2=1-a*A;a0=1+a/A;a2=1-a/A;break;
    case TS_EQ_LOW_SHELF:
        b0=A*((A+1)-(A-1)*cs+v);b1=2*A*((A-1)-(A+1)*cs);b2=A*((A+1)-(A-1)*cs-v);
        a0=(A+1)+(A-1)*cs+v;a1=-2*((A-1)+(A+1)*cs);a2=(A+1)+(A-1)*cs-v;break;
    case TS_EQ_HIGH_SHELF:
        b0=A*((A+1)+(A-1)*cs+v);b1=-2*A*((A-1)+(A+1)*cs);b2=A*((A+1)+(A-1)*cs-v);
        a0=(A+1)-(A-1)*cs+v;a1=2*((A-1)-(A+1)*cs);a2=(A+1)-(A-1)*cs-v;break;
    case TS_EQ_HIGH_PASS: b0=b2=(1+cs)/2;b1=-(1+cs);break;
    case TS_EQ_LOW_PASS: b0=b2=(1-cs)/2;b1=1-cs;break;
    default: break; /* Notch numerator already set. */
    }
    return (TsEqCoefficients){b0/a0,b1/a0,b2/a0,a1/a0,a2/a0};
}
/* LiNTEC all-zero sweep. A two-pole high-pass fits the curved sub-bass knee. */
static TsEqCoefficients program_subsonic(unsigned rate)
{
    double k=tan(3.141592653589793*fmin(5.4,.45*rate)/rate), k2=k*k;
    double damping=k/.647, norm=1/(1+damping+k2);
    return (TsEqCoefficients){norm,-2*norm,norm,2*(k2-1)*norm,(1-damping+k2)*norm};
}

/* Small residual tilt from the same trace. Fit a first-order treble shelf at
   two in-band frequencies so warping near Nyquist doesn't move the lift down
   into the mids at 44.1/48 kHz. The steep measurement-band edge is excluded. */
static TsEqCoefficients program_tilt(unsigned rate)
{
    const double pi=3.141592653589793;
    double f2=fmin(20000,.45*rate), f1=.5*f2;
    double u1=tan(pi*f1/rate), u2=tan(pi*f2/rate);
    /* Analog shelf's excess power gain over unity at each anchor. */
    const double rise=pow(10.0,1.69/10.0)-1, corner2=37000.0*37000.0;
    double g1=rise*f1*f1/(corner2+f1*f1), g2=rise*f2*f2/(corner2+f2*f2);
    /* Solve |H|^2 = (1 + z^2 u^2)/(1 + p^2 u^2), where u=tan(pi*f/rate). */
    double pole2=(g1/(u1*u1)-g2/(u2*u2))/(g2-g1);
    double pole=sqrt(pole2), zero=sqrt(g1/(u1*u1)+(1+g1)*pole2);
    double hb0=(1+zero)/(1+pole), hb1=(1-zero)/(1+pole), ha1=(1-pole)/(1+pole);

    /* A shallow LF shoulder and the measured midband insertion level. */
    double k=tan(pi*fmin(44.4,.45*rate)/rate), low=pow(10.0,-.174/20), gain=pow(10.0,-.16/20);
    double lb0=gain*(1+k*low)/(1+k), lb1=gain*(k*low-1)/(1+k), la1=(k-1)/(k+1);
    return (TsEqCoefficients){lb0*hb0,lb0*hb1+lb1*hb0,lb1*hb1,la1+ha1,la1*ha1};
}
/* Reduced passive bass network. Model the boost and cut pots as two arms
   of the same divider. Their joint RC terms move the dip as either pot moves.
   Effective resistances, tapers and time constants are fitted to the EQP-1A
   Audio Precision plots (see MASTER_EQ.md), relative to a unit shunt and
   a 10-unit series resistance. The 150 Hz position extends the 100 Hz fit. */
static TsEqCoefficients program_bass(const float *p,unsigned rate)
{
    static const double time_scale[] = {4.1, 2.0, 1.0, .58, .58*100/150};
    int position=(int)program_value(TS_PROGRAM_LOW_FREQ,p[TS_PROGRAM_LOW_FREQ]);
    double boost=p[TS_PROGRAM_LOW_BOOST]*.1, cut=p[TS_PROGRAM_LOW_ATTEN]*.1;
    double rb=14.3*boost*boost, rc=99.1*cut*cut*sqrt(cut);
    if(rb+rc<1e-12)return (TsEqCoefficients){1,0,0,0,0};

    /* Substitute s = 2 Fs (1-z^-1)/(1+z^-1) in the analog transfer.
       Constant, linear and quadratic terms are named by polynomial degree. */
    double scale=2.0*rate*time_scale[position];
    double tb=rb*.000448*scale, tc=rc*.0000196*scale;
    double n0=11*(1+rb), d0=11+rb+rc;
    double n1=11*(tb+(1+rb)*tc), d1=(11+rb)*tc+(11+1.5*rc)*tb;
    double joint=22*tb*tc;
    if(joint < 1e-12*(d0+d1)) {
        /* With either pot off the network has one pole. Avoid adding a
           cancelling pole at Nyquist when one resistance approaches zero. */
        double norm=1/(d0+d1);
        return (TsEqCoefficients){(n0+n1)*norm,(n0-n1)*norm,0,(d0-d1)*norm,0};
    }
    double norm=1/(d0+d1+joint);
    return (TsEqCoefficients){(n0+n1+joint)*norm,2*(n0-joint)*norm,
        (n0-n1+joint)*norm,2*(d0-joint)*norm,(d0-d1+joint)*norm};
}

static TsEqCoefficients program_high_boost(const float *p,unsigned rate)
{
    double amount=.1*p[TS_PROGRAM_HIGH_BOOST], width=.1*p[TS_PROGRAM_BANDWIDTH];
    if(amount==0)return (TsEqCoefficients){1,0,0,0,0};
    double hz=program_frequency(TS_PROGRAM_HIGH_FREQ,p[TS_PROGRAM_HIGH_FREQ]);
    double w=6.283185307179586*fmin(hz,.45*rate)/rate;
    /* The measured sharp setting peaks about 9 dB above the broad setting. */
    double gain=pow(10,(20-9*width)*amount/40);
    double q=2.6*pow(.17,width), alpha=sin(w)/(2*q);
    double norm=1/(1+alpha/gain), a1=-2*cos(w)*norm;
    return (TsEqCoefficients){(1+alpha*gain)*norm,a1,(1-alpha*gain)*norm,
        a1,(1-alpha/gain)*norm};
}

static TsEqCoefficients program_high_atten(const float *p,unsigned rate)
{
    double amount=.1*p[TS_PROGRAM_HIGH_ATTEN];
    if(amount==0)return (TsEqCoefficients){1,0,0,0,0};
    double selector=program_frequency(TS_PROGRAM_ATTEN_FREQ,p[TS_PROGRAM_ATTEN_FREQ]);
    double gain=pow(10,-21*amount/20), mid=.43*selector;
    double corner=mid*sqrt(gain), nyquist=.5*rate;
    /* Match the analog shelf at DC, an in-band frequency, and Nyquist. */
    double anchor=fmin(mid,.5*nyquist);
    double low=anchor*anchor/(corner*corner+anchor*anchor);
    double high=nyquist*nyquist/(corner*corner+nyquist*nyquist);
    double pole=sqrt(low/(high-low))/tan(3.141592653589793*anchor/rate);
    double zero=pole*sqrt(1+(gain*gain-1)*high);
    double norm=1/(1+pole);
    return (TsEqCoefficients){(1+zero)*norm,(1-zero)*norm,0,(1-pole)*norm,0};
}

static TsEqCoefficients stage_coefficients(const TsMasterEqControls *c,int stage,unsigned rate)
{
    if(!rate)return (TsEqCoefficients){1,0,0,0,0};
    if(c->mode!=TS_EQ_PROGRAM)return ts_master_eq_coefficients(active_band(c,stage),rate);
    switch(stage) {
    case 0: return program_subsonic(rate);
    case 1: return program_bass(c->program,rate);
    case 2: return program_high_boost(c->program,rate);
    case 3: return program_high_atten(c->program,rate);
    default: return program_tilt(rate);
    }
}
void ts_master_eq_init(TsMasterEq *eq)
{ memset(eq,0,sizeof(*eq));ts_master_eq_default(&eq->controls);eq->live=eq->controls;ts_eq_morph_default(&eq->morph); }
static int identity_filter(const TsEqFilter *f)
{
    return f->c.b0==1 && f->c.b1==0 && f->c.b2==0 && f->c.a1==0 && f->c.a2==0 &&
        f->z1[0]==0 && f->z1[1]==0 && f->z2[0]==0 && f->z2[1]==0;
}
void ts_master_eq_prepare(TsMasterEq *eq,unsigned rate)
{
    if(!rate || eq->sample_rate==rate)return;
    eq->sample_rate=rate;eq->fade_frames=(unsigned)fmax(1,rate*.04);
    eq->mix=eq->live.enabled;eq->morph_tick=0;
    if(eq->morph_running) {
        eq->morph_total_frames=(uint64_t)llround(rate*eq->morph_duration);
        eq->morph_frames=(uint64_t)llround((eq->morph_reverse?1-eq->morph_position:eq->morph_position)*eq->morph_total_frames);
    }
    memset(eq->stage,0,sizeof(eq->stage));eq->active_stages=0;
    for(int i=0;i<TS_MASTER_EQ_STAGES;++i) {
        eq->stage[i].current.c=eq->stage[i].pending=stage_coefficients(&eq->live,i,rate);
        if(!identity_filter(&eq->stage[i].current))eq->active_stages|=1u<<i;
    }
}
static void eq_apply(TsMasterEq *eq,const TsMasterEqControls *controls,int morph)
{
    for(int i=0;i<TS_MASTER_EQ_STAGES;++i) {
        TsEqStage *s=&eq->stage[i];
        TsEqCoefficients c=stage_coefficients(controls,i,eq->sample_rate);
        if(memcmp(&s->pending,&c,sizeof(c))) {
            /* Keep the filter warm during small continuous sweeps; resetting
               its memory at every control tick would modulate low frequencies. */
            s->warm=(!s->dirty || s->warm) && morph && eq->live.mode==controls->mode &&
                (controls->mode==TS_EQ_PROGRAM || (i<TS_MASTER_EQ_BANDS && eq->live.band[i].type==controls->band[i].type &&
                 ts_master_eq_band_active(&eq->live,i)==ts_master_eq_band_active(controls,i)));
            s->pending=c;s->dirty=1;eq->active_stages|=1u<<i;
        }
    }
    eq->live=*controls;
}
void ts_master_eq_set(TsMasterEq *eq,const TsMasterEqControls *controls)
{
    TsMasterEqControls c=*controls;ts_master_eq_sanitize(&c);
    if(!ts_master_eq_matches(&c,&eq->live))eq->morph_editing=1;
    eq->controls=c;eq->morph_running=0;eq->morph_tick=0;
    eq_apply(eq,&c,0);
}
int ts_master_eq_matches(const TsMasterEqControls *a,const TsMasterEqControls *b)
{
    if(a->enabled!=b->enabled || a->mode!=b->mode)return 0;
    if(a->mode==TS_EQ_PROGRAM)return !memcmp(a->program,b->program,sizeof(a->program));
    for(int i=0;i<TS_MASTER_EQ_BANDS;++i) {
        const TsEqBand *x=&a->band[i],*y=&b->band[i];
        if(x->enabled!=y->enabled || x->type!=y->type || x->frequency!=y->frequency ||
           x->gain_db!=y->gain_db || x->q!=y->q)return 0;
    }
    return 1;
}
void ts_eq_morph_default(TsEqMorph *m)
{
    memset(m,0,sizeof(*m));m->seconds=TS_EQ_MORPH_DEFAULT_MAX_SECONDS;
    ts_master_eq_default(&m->state[0]);ts_master_eq_default(&m->state[1]);
}
void ts_eq_morph_sanitize(TsEqMorph *m)
{
    m->captured&=3u;m->loop=m->loop!=0;
    m->seconds=clamp(m->seconds,TS_EQ_MORPH_MIN_SECONDS,TS_EQ_MORPH_MAX_SECONDS,TS_EQ_MORPH_DEFAULT_MAX_SECONDS);
    for(int i=0;i<2;++i){ts_master_eq_sanitize(&m->state[i]);m->state[i].solo_band=0;}
}
void ts_master_eq_morph_stop(TsMasterEq *eq)
{ ts_master_eq_set(eq,&eq->live); }
void ts_master_eq_morph_set(TsMasterEq *eq,const TsEqMorph *m)
{
    ts_master_eq_morph_stop(eq);eq->morph=*m;ts_eq_morph_sanitize(&eq->morph);
    eq->morph_position=0;eq->morph_reverse=0;
    eq->morph_selected=eq->morph_editing=0;
    for(int i=0;i<2;++i)if((eq->morph.captured&(1u<<i)) && ts_master_eq_matches(&eq->live,&eq->morph.state[i])) {
        eq->morph_selected=i+1;eq->morph_position=i;break;
    }
}
void ts_master_eq_morph_capture(TsMasterEq *eq,int state)
{
    if(state<0 || state>1)return;
    ts_master_eq_morph_stop(eq);eq->morph.state[state]=eq->live;
    eq->morph.state[state].solo_band=0;eq->morph.captured|=1u<<state;
    eq->morph_selected=state+1;eq->morph_editing=0;eq->morph_position=state;eq->morph_reverse=0;
}
void ts_master_eq_morph_clear(TsMasterEq *eq,int state)
{
    if(state<0 || state>1)return;
    ts_master_eq_morph_stop(eq);
    eq->morph.captured&=~(1u<<state);ts_master_eq_default(&eq->morph.state[state]);
    eq->morph_selected=state+1;eq->morph_editing=1;
}
int ts_master_eq_morph_recall(TsMasterEq *eq,int state)
{
    if(state<0 || state>1)return 0;
    ts_master_eq_morph_stop(eq);eq->morph_selected=state+1;eq->morph_editing=1;
    if(!(eq->morph.captured&(1u<<state)))return 0;
    ts_master_eq_set(eq,&eq->morph.state[state]);eq->morph_position=state;eq->morph_reverse=0;return 1;
}
int ts_master_eq_morph_start(TsMasterEq *eq)
{
    if(eq->morph.captured!=3u || !eq->sample_rate)return 0;
    if(eq->morph_running)return 1; /* Repeated clicks must not pin the clock to A. */
    ts_eq_morph_sanitize(&eq->morph);
    ts_master_eq_morph_recall(eq,0);eq->morph_duration=eq->morph.seconds;
    eq->morph_frames=0;eq->morph_total_frames=(uint64_t)llround(eq->sample_rate*eq->morph_duration);
    eq->morph_selected=eq->morph_editing=0;eq->morph_running=1;return 1;
}
static void eq_morph_tick(TsMasterEq *eq)
{
    if(!eq->morph_running)return;
    ++eq->morph_frames;
    double progress=(double)eq->morph_frames/eq->morph_total_frames;
    eq->morph_position=eq->morph_reverse?1-progress:progress;
    int end=eq->morph_frames>=eq->morph_total_frames;
    if(end)eq->morph_position=eq->morph_reverse?0:1;
    if(!eq->morph_tick || end) {
        double t=eq->morph_position;
        const TsMasterEqControls *a=&eq->morph.state[0],*b=&eq->morph.state[1];
        TsMasterEqControls c=t<.5?*a:*b;c.solo_band=0;
        if(a->mode==TS_EQ_PROGRAM && b->mode==TS_EQ_PROGRAM && t>0 && t<1) {
            for(int i=0;i<TS_PROGRAM_COUNT;++i)
                ts_program_eq_set(&c,i,(float)(a->program[i]+(b->program[i]-a->program[i])*t));
        }
        if(a->mode==TS_EQ_FIVE_BAND && b->mode==TS_EQ_FIVE_BAND && t>0 && t<1) {
            for(int i=0;i<TS_MASTER_EQ_BANDS;++i) {
                c.band[i].frequency=(float)(a->band[i].frequency*pow(b->band[i].frequency/a->band[i].frequency,t));
                c.band[i].q=(float)(a->band[i].q*pow(b->band[i].q/a->band[i].q,t));
                c.band[i].gain_db=(float)(a->band[i].gain_db+(b->band[i].gain_db-a->band[i].gain_db)*t);
            }
        }
        eq_apply(eq,&c,1);eq->morph_tick=(unsigned)fmax(1,eq->sample_rate*.01);
    }
    --eq->morph_tick;
    if(end) {
        if(eq->morph.loop) {
            eq->morph_reverse=!eq->morph_reverse;eq->morph_duration=eq->morph.seconds;
            eq->morph_frames=0;eq->morph_total_frames=(uint64_t)llround(eq->sample_rate*eq->morph_duration);
        }
        else {eq->morph_running=0;eq->morph_selected=eq->morph_reverse?1:2;eq->morph_editing=0;}
    }
}
static double filter(TsEqFilter *f,double in,int ch)
{
    double out=f->c.b0*in+f->z1[ch];
    f->z1[ch]=f->c.b1*in-f->c.a1*out+f->z2[ch];
    f->z2[ch]=f->c.b2*in-f->c.a2*out;
    if(!isfinite(out) || fabs(out)>1e12) { f->z1[ch]=f->z2[ch]=0;return 0; }
    if(fabs(f->z1[ch])<1e-30)f->z1[ch]=0;
    if(fabs(f->z2[ch])<1e-30)f->z2[ch]=0;
    return out;
}
TsStereoFrame ts_master_eq_process(TsMasterEq *eq,TsStereoFrame input)
{
    input=ts_stereo_frame_sanitize(input);
    if(!eq || !eq->sample_rate)return input;
    eq_morph_tick(eq);
    double v[2]={input.l,input.r};
    for(int i=0;i<TS_MASTER_EQ_STAGES;++i) {
        if (!(eq->active_stages & (1u<<i))) continue;
        TsEqStage *s=&eq->stage[i];
        if(!s->fade && s->dirty) {
            if(s->warm)s->next=s->current;else memset(&s->next,0,sizeof(s->next));
            s->next.c=s->pending;
            s->fade=eq->fade_frames;s->dirty=0;
        }
        double blend=s->fade?1-(double)s->fade/eq->fade_frames:0;
        blend=blend*blend*(3-2*blend); /* Smooth endpoints; no gain bump. */
        for(int ch=0;ch<2;++ch) {
            double old=filter(&s->current,v[ch],ch);
            v[ch]=s->fade?old+(filter(&s->next,v[ch],ch)-old)*blend:old;
        }
        if(s->fade && !--s->fade)s->current=s->next;
        if(!s->fade && !s->dirty && identity_filter(&s->current))eq->active_stages&=~(1u<<i);
    }
    double step=1.0/fmax(1,eq->sample_rate*.02);
    eq->mix=eq->live.enabled?fmin(1,eq->mix+step):fmax(0,eq->mix-step);
    /* Exact dry return after the ramp, with no added delay. Wet filters stay warm. */
    if(eq->mix==0)return input;
    return ts_stereo_frame_sanitize((TsStereoFrame){
        (float)(input.l+(v[0]-input.l)*eq->mix),(float)(input.r+(v[1]-input.r)*eq->mix)});
}
static double response_at(const TsEqCoefficients stages[TS_MASTER_EQ_STAGES],unsigned rate,double hz)
{
    double w=6.283185307179586*fmin(hz,.5*rate)/rate,cs=cos(w),sn=sin(w),c2=cos(2*w),s2=sin(2*w),db=0;
    for(int i=0;i<TS_MASTER_EQ_STAGES;++i) {
        TsEqCoefficients k=stages[i];
        double nr=k.b0+k.b1*cs+k.b2*c2,ni=-k.b1*sn-k.b2*s2;
        double dr=1+k.a1*cs+k.a2*c2,di=-k.a1*sn-k.a2*s2;
        db+=10*log10(fmax(1e-24,(nr*nr+ni*ni)/fmax(1e-24,dr*dr+di*di)));
    }
    return db;
}
double ts_master_eq_response_db(const TsMasterEqControls *c,unsigned rate,double hz)
{
    if(!c->enabled || !rate)return 0;
    TsEqCoefficients stages[TS_MASTER_EQ_STAGES];
    for(int i=0;i<TS_MASTER_EQ_STAGES;++i)stages[i]=stage_coefficients(c,i,rate);
    return response_at(stages,rate,hz);
}

/* Sample the same transfer function as the single-frequency readout. The
   filter coefficients only depend on controls and rate, not on plot column. */
void ts_master_eq_response_plot(const TsMasterEqControls *c,unsigned rate,double low,double high,
                                float *db,int count)
{
    if(count<=0)return;
    if(!c->enabled || !rate){memset(db,0,(size_t)count*sizeof(*db));return;}
    TsEqCoefficients stages[TS_MASTER_EQ_STAGES];
    for(int i=0;i<TS_MASTER_EQ_STAGES;++i)stages[i]=stage_coefficients(c,i,rate);
    double step=count>1?exp(log(high/low)/(count-1)):1, hz=low;
    for(int i=0;i<count;++i,hz*=step)db[i]=(float)response_at(stages,rate,hz);
}
float ts_master_eq_normalized(const TsEqBand *b,int control,unsigned rate)
{
    if(control==0)return (float)(log(fmin(b->frequency,ts_master_eq_max_hz(rate))/20)/log(ts_master_eq_max_hz(rate)/20));
    if(control==1)return (b->gain_db+12)/24;
    return (float)(log(b->q/.3)/log(8/.3));
}
void ts_master_eq_set_normalized(TsEqBand *b,int control,float v,unsigned rate)
{
    v=(float)clamp(v,0,1,.5);
    if(control==0)b->frequency=20*powf(ts_master_eq_max_hz(rate)/20,v);
    else if(control==1)b->gain_db=24*v-12;
    else b->q=.3f*powf(8/.3f,v);
}
static int program_valid(const TsMasterEqControls *c)
{
    if(c->mode!=TS_EQ_FIVE_BAND && c->mode!=TS_EQ_PROGRAM)return 0;
    for(int i=0;i<TS_PROGRAM_COUNT;++i)
        if(c->program[i]!=program_value(i,c->program[i]))return 0;
    return 1;
}
static int has_program_settings(const TsMasterEqControls *c)
{
    if(c->mode==TS_EQ_PROGRAM)return 1;
    for(int i=0;i<TS_PROGRAM_COUNT;++i)if(c->program[i]!=0)return 1;
    return 0;
}
static int write_program(FILE *file,const char *prefix,const TsMasterEqControls *c)
{
    if(fprintf(file,"%s%d",prefix,c->mode)<0)return 0;
    for(int i=0;i<TS_PROGRAM_COUNT;++i)if(fprintf(file,",%.9g",c->program[i])<0)return 0;
    return 1;
}
static int read_program(TsMasterEqControls *c,const char *text)
{
    TsMasterEqControls next=*c;
    int used=0;
    if(sscanf(text,"%d%n",&next.mode,&used)!=1)return 0;
    text+=used;
    for(int i=0;i<TS_PROGRAM_COUNT;++i) {
        if(sscanf(text,",%f%n",&next.program[i],&used)!=1)return 0;
        text+=used;
    }
    if(*text || !program_valid(&next))return 0;
    *c=next;
    return 1;
}
int ts_master_eq_write(FILE *file,const TsMasterEqControls *controls)
{
    TsMasterEqControls c=*controls;ts_master_eq_sanitize(&c);
    if(fprintf(file,"MasterEq.Enabled=%d\nMasterEq.SoloBand=%d\n",c.enabled,c.solo_band)<0)return 0;
    for(int i=0;i<TS_MASTER_EQ_BANDS;++i) {
        TsEqBand b=c.band[i];
        if(fprintf(file,"MasterEq.Band.%d=%d,%d,%.9g,%.9g,%.9g\n",i+1,b.enabled,b.type,b.frequency,b.gain_db,b.q)<0)return 0;
    }
    return !has_program_settings(&c) ||
        (write_program(file,"MasterEq.Program=",&c) && fputc('\n',file)!=EOF);
}
int ts_master_eq_read(TsMasterEqControls *c,const char *key,const char *value)
{
    if(strncmp(key,"MasterEq.",9))return 0;
    int n=-1,end=0;char extra;
    if(!strcmp(key,"MasterEq.Enabled")) {
        if(sscanf(value,"%d %c",&n,&extra)!=1 || (n!=0 && n!=1))return -1;
        c->enabled=n;return 1;
    }
    if(!strcmp(key,"MasterEq.Program"))return read_program(c,value)?1:-1;
    if(!strcmp(key,"MasterEq.SoloBand")) {
        if(sscanf(value,"%d %c",&n,&extra)!=1 || n<0 || n>TS_MASTER_EQ_BANDS)return -1;
        c->solo_band=n;return 1;
    }
    if(sscanf(key,"MasterEq.Band.%d%c",&n,&extra)!=1 || n<1 || n>5)return -1;
    TsEqBand b;
    if(sscanf(value,"%d,%d,%f,%f,%f %n",&b.enabled,&b.type,&b.frequency,&b.gain_db,&b.q,&end)!=5 ||
       !end || value[end] || !isfinite(b.frequency) || !isfinite(b.gain_db) || !isfinite(b.q) ||
       b.type<0 || b.type>=TS_EQ_TYPE_COUNT || (b.enabled!=0 && b.enabled!=1))return -1;
    c->band[n-1]=b;ts_master_eq_sanitize(c);return 1;
}
int ts_eq_morph_write(FILE *f,const TsEqMorph *settings)
{
    TsEqMorph m=*settings;ts_eq_morph_sanitize(&m);
    if(fprintf(f,"EqMorph.Captured=%u\nEqMorph.Loop=%d\nEqMorph.Seconds=%.17g\n",m.captured,m.loop,m.seconds)<0)return 0;
    for(int s=0;s<2;++s) {
        if(has_program_settings(&m.state[s])) {
            const char *key=s ? "EqMorph.B.Program=" : "EqMorph.A.Program=";
            if(!write_program(f,key,&m.state[s]) || fputc('\n',f)==EOF)return 0;
        }
        if(fprintf(f,"EqMorph.%c.Enabled=%d\n",'A'+s,m.state[s].enabled)<0)return 0;
        for(int i=0;i<TS_MASTER_EQ_BANDS;++i) {
            TsEqBand b=m.state[s].band[i];
            if(fprintf(f,"EqMorph.%c.Band.%d=%d,%d,%.9g,%.9g,%.9g\n",'A'+s,i+1,
                b.enabled,b.type,b.frequency,b.gain_db,b.q)<0)return 0;
        }
    }
    return 1;
}
int ts_eq_morph_read(TsEqMorph *m,const char *key,const char *value)
{
    if(strncmp(key,"EqMorph.",8))return 0;
    char extra;int n;
    if(!strcmp(key,"EqMorph.Captured")) {
        if(sscanf(value,"%d %c",&n,&extra)!=1 || n<0 || n>3)return -1;
        m->captured=(unsigned)n;return 1;
    }
    if(!strcmp(key,"EqMorph.Loop")) {
        if(sscanf(value,"%d %c",&n,&extra)!=1 || n<0 || n>1)return -1;
        m->loop=n;return 1;
    }
    if(!strcmp(key,"EqMorph.Seconds")) {
        double d;
        if(sscanf(value,"%lf %c",&d,&extra)!=1 || !isfinite(d) || d<TS_EQ_MORPH_MIN_SECONDS || d>TS_EQ_MORPH_MAX_SECONDS)return -1;
        m->seconds=d;return 1;
    }
    if((key[8]=='A' || key[8]=='B') && key[9]=='.' &&
       (!strcmp(key+10,"Enabled") || !strcmp(key+10,"Program") || !strncmp(key+10,"Band.",5))) {
        char band_key[64];snprintf(band_key,sizeof(band_key),"MasterEq.%s",key+10);
        return ts_master_eq_read(&m->state[key[8]-'A'],band_key,value);
    }
    return -1;
}

void ts_effect_eq_init(TsEffectEq *e,unsigned rate)
{
    memset(e,0,sizeof(*e));ts_master_eq_init(&e->dsp);ts_master_eq_prepare(&e->dsp,rate);e->gain=e->target_gain=1;
}
TsStereoFrame ts_effect_eq_process(TsEffectEq *e,const TsMasterEqControls *c,TsStereoFrame in,float mix,float gain,float gate,float *direct)
{
    /* Coefficients change only on actual edits, never once per sample. */
    if(memcmp(&e->dsp.controls,c,sizeof(*c)))ts_master_eq_set(&e->dsp,c);
    float follow=1.f/(.02f*e->dsp.sample_rate);
    e->mix+=(mix-e->mix)*follow;if(gain!=e->gain_db){e->gain_db=gain;e->target_gain=powf(10,gain*.05f);}
    e->gain+=(e->target_gain-e->gain)*follow;
    TsStereoFrame wet=ts_master_eq_process(&e->dsp,in);float m=e->mix*gate;
    if(direct)*direct=1-m;
    return (TsStereoFrame){in.l*(1-m)+wet.l*m*e->gain,in.r*(1-m)+wet.r*m*e->gain};
}
int ts_eq_curve_valid(const TsMasterEqControls *c)
{
    if(!c || !program_valid(c) || (c->enabled!=0 && c->enabled!=1) || c->solo_band<0 || c->solo_band>5)return 0;
    for(int i=0;i<5;++i){const TsEqBand *b=&c->band[i];
        if((b->enabled!=0 && b->enabled!=1) || b->type<0 || b->type>=TS_EQ_TYPE_COUNT ||
           !isfinite(b->frequency) || b->frequency<20 || b->frequency>20000 ||
           !isfinite(b->gain_db) || b->gain_db<-12 || b->gain_db>12 ||
           !isfinite(b->q) || b->q<TS_MASTER_EQ_MIN_Q || b->q>TS_MASTER_EQ_MAX_Q)return 0;
    }return 1;
}
int ts_eq_curve_write(FILE *f,const char *key,const TsMasterEqControls *c)
{
    if(!ts_eq_curve_valid(c) || fprintf(f,"%s=%d,%d",key,c->enabled,c->solo_band)<0)return 0;
    for(int i=0;i<5;++i){TsEqBand b=c->band[i];if(fprintf(f,",%d,%d,%.9g,%.9g,%.9g",b.enabled,b.type,b.frequency,b.gain_db,b.q)<0)return 0;}
    return (!has_program_settings(c) || write_program(f,",P1,",c)) && fputc('\n',f)!=EOF;
}
int ts_eq_curve_read(TsMasterEqControls *c,const char *text)
{
    TsMasterEqControls next={0};int used=0;
    if(sscanf(text,"%d,%d%n",&next.enabled,&next.solo_band,&used)!=2)return 0;text+=used;
    for(int i=0;i<5;++i){TsEqBand *b=&next.band[i];used=0;
        if(sscanf(text,",%d,%d,%f,%f,%f%n",&b->enabled,&b->type,&b->frequency,&b->gain_db,&b->q,&used)!=5)return 0;text+=used;}
    if(*text && (strncmp(text,",P1,",4) || !read_program(&next,text+4)))return 0;
    if(!ts_eq_curve_valid(&next))return 0;
    *c=next;
    return 1;
}
