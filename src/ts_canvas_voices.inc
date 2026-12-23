/* Native live sound readers. The DSP owns its memory. Optional tile banks
   are immutable, prepared off the audio thread and swapped as one pointer. */
enum { VOICE_TILES=24, VOICE_PARTS=8, VOICE_GRAINS=12, VOICE_CUTS=256 };
struct TsVoiceBank {
    unsigned count,start[VOICE_TILES],size[VOICE_TILES],rate[VOICE_TILES];
    size_t bytes;
    TsStereoFrame frames[];
};
static TsVoiceBank *voice_bank(const TsSample *const *samples,unsigned count,int whole)
{
    if(!samples || !count || count>VOICE_TILES)return NULL;
    unsigned total=0,length[VOICE_TILES];
    for(unsigned j=0;j<count;j++){
        const TsSample *s=samples[j];
        if(!s || !s->data || !s->frames || s->sample_rate<1000 || s->sample_rate>384000 ||
           !ts_sample_valid_channels(s->channels))return NULL;
        if(whole && s->frames>600u*s->sample_rate)return NULL;
        length[j]=!whole && s->frames>2*s->sample_rate?2*s->sample_rate:(unsigned)s->frames;
        total+=length[j];
    }
    size_t bytes=sizeof(TsVoiceBank)+total*sizeof(TsStereoFrame);
    TsVoiceBank *b=calloc(1,bytes);
    if(!b)return NULL;
    b->count=count;b->bytes=bytes;
    unsigned pos=0;
    for(unsigned j=0;j<count;j++){
        b->start[j]=pos;b->size[j]=length[j];b->rate[j]=samples[j]->sample_rate;
        for(unsigned k=0;k<length[j];k++)
            b->frames[pos++]=ts_stereo_frame_sanitize_inline(ts_sample_read_frame(samples[j],k));
    }
    return b;
}
TsVoiceBank *ts_voice_bank_new(const TsSample *const *samples,unsigned count)
{return voice_bank(samples,count,0);}
TsVoiceBank *ts_flop_bank_new(const TsSample *sample)
{return voice_bank(&sample,1,1);}
#include "ts_ppooll_fft.inc"
typedef struct {double read,step;unsigned left,size;float pan;} VoiceGrain;
typedef struct {
    unsigned rate,size,head,age,seed,until,cut[VOICE_CUTS],crossings;
    double pos,writer,reader,phase[VOICE_PARTS];
    TsVoiceTuning tuning;
    unsigned weight_sum;
    float pan[8],pan_target[8],decay[8];
    float ratio[8],level[8],pitch_target[8],level_target[8];
    float a,b,c,target[3],smooth,prev,filter[4],energy[VOICE_PARTS];
    float d1[VOICE_PARTS][2],d2[VOICE_PARTS][2],bp[VOICE_PARTS],p1[VOICE_PARTS],p2[VOICE_PARTS];
    float sine[2049];
    unsigned hold,valid,hit,initialized,excite,burst,cooldown,shuttle_flip;
    float time[4],time_target[4],dc[2],string_tail[2];
    double shuttle[2];
    float spectrum[2][8],state1[2][8][2],state2[2][8][2];
    unsigned start,length,repeat;
    VoiceGrain grain[VOICE_GRAINS];
    PpSpectrum *spectral;
    TsVoiceBank *tiles;
    TsSisterMachine *kafka;
    uint8_t knob[K_COUNT],act,fire;
    float aux[3],aux_target[3];
    /* A short scope tap is local to the card. Only read it under device exclusion. */
    float trace[TS_ACT_PIXELS];
    unsigned trace_cursor;
    float ramp[3];
    /* Only a writer owns long storage. Read heads carry a slot and identity,
       never a borrowed pointer into a previous program. */
    uint64_t written,epoch,prior_write,window_start;
    unsigned offset,window_frames;
    int buffer_slot;
    uint32_t buffer_id;
    float send_gain;
    double cursor;
    TsStereoFrame ring[];
} CanvasVoice;
const char *ts_matrix_voice_label(int type,unsigned field)
{
    if(type==TS_MATRIX_FX_UTILITY){
        static const char *const label[]={"BALANCE","WIDTH","LEVEL"};
        return field<3?label[field]:"";
    }
    if(ts_act_program(type))return field<3?ts_act(ts_act_default_id(type))->control[field]:"";
    static const char *const name[][3]={
        {"ROOT","RELEASE","SPREAD"},{"POSITION","DENSITY","CHORD"},
        {"HISTORY","WAVES","REPEATS"},{"TILE","SPEED","WINDOW"},
        {"READ HZ","WRITE RATIO","REWRITE"},{"TIME","RETURN","DAMPING"},
        {"CARRIER","EXTERNAL","TRIM"},{"PITCH","SUSTAIN","DAMPING"},
        {"SPEED A","SPEED B","EXCHANGE"},{"MORPH","RELEASE","ROOT"},
        {"INPUT","RETURN","PERIOD"},{"BACK","SPEED","WINDOW"},
        {"TIME 1","SCRUB 2","SPAN 3"},{"START","LENGTH","PITCH"},
        {"RATE","DEPTH","FEEDBACK"},{"DRIVE","ASYMMETRY","TONE"},{"HARMONIC","DRIVE","AMOUNT"},
        {"DURATION","OFFSET","VCA"},{"CLOCK","STEP","DC BLOCK"},{"CLOCK","CUTOFF","RESONANCE"},
        {"DENSITY","INTENSITY","COLOR"},{"BITS","INTERVAL","CLIP"},{"LEFT","RIGHT","FEEDBACK"},
        {"CUTOFF","RESONANCE","MODE"},{"THRESHOLD","RELEASE","OUTPUT"}
    };
    return ts_matrix_voice(type) && field<3?name[type-TS_MATRIX_FX_PARTIALS][field]:"";
}
/* Snap the authored table once, without making a project depend on a photo
   or a running Spectral window. Grain assumes the tile plays the scale root. */
int ts_voice_snap_scale(TsMatrixEffectControls *c,unsigned mask,int root)
{
    if(!c || !mask || mask>4095 || root<0 || root>11 ||
       (c->type!=TS_MATRIX_FX_CHORD_GRAIN && c->type!=TS_MATRIX_FX_PARTIALS))return 0;
    if(c->type==TS_MATRIX_FX_PARTIALS){
        int nearest=33+(int)lroundf(c->a*36);
        int note=33+(root+3)%12;
        while(note+12<=69 && abs(note+12-nearest)<abs(note-nearest))note+=12;
        c->a=(note-33)/36.f;
    }else c->c=.5f;
    c->tuning.custom=1;
    for(int i=0;i<8;i++){
        int best=-24,delta=100;
        for(int n=-24;n<=36;n++)if(mask&(1u<<((n+24+root)%12))){
            int d=abs(n-c->tuning.pitch[i]);
            if(d<delta){best=n;delta=d;}
        }
        c->tuning.pitch[i]=best;
    }
    return 1;
}
static size_t voice_bytes(const CanvasVoice *v)
{return v?sizeof(*v)+v->size*sizeof(TsStereoFrame)+(v->tiles?v->tiles->bytes:0)+
        (v->spectral?sizeof(PpSpectrum):0)+
        (v->kafka?sizeof(*v->kafka)+v->kafka->buffer.storage_frames*sizeof(TsStereoFrame):0):0;}
static void voice_free(CanvasVoice *v)
{
    if(!v)return;
    if(v->kafka){ts_sister_machine_free(v->kafka);free(v->kafka);}
    free(v->spectral);free(v->tiles);free(v);
}
static CanvasVoice *voice_new(int type,unsigned rate,uint32_t id)
{
    if(rate<1000 || rate>384000)return NULL;
    unsigned size=(type==TS_MATRIX_FX_PARTIALS || type==TS_MATRIX_FX_RING || type==TS_MATRIX_FX_MORPH)?0:
                  type==TS_MATRIX_FX_BEAST?TS_VOICE_TABLE_SIZE:type==TS_MATRIX_FX_STRING?rate/20+8:
                  type==TS_MATRIX_FX_BUFFER?60*rate+TS_MATRIX_DELAY:2*rate;
    if(type>=TS_MATRIX_FX_KAFKA && type!=TS_MATRIX_FX_FLOP && type!=TS_MATRIX_FX_PRDELAY)
        size=type==TS_MATRIX_FX_CHORUS?rate/10+2:0;
    if(type==TS_MATRIX_FX_SCULPT)size=0;
    if(type==TS_MATRIX_FX_ROOM)size=3*rate+96;
    if(type==TS_MATRIX_FX_READER)size=2*rate+32;
    if(type==TS_MATRIX_FX_PAIRED)size=rate/8+16;
    if(type==TS_MATRIX_FX_SPECTRA)size=0;
    if(type==TS_MATRIX_FX_FIELD)size=128;
    CanvasVoice *v=calloc(1,sizeof(*v)+size*sizeof(TsStereoFrame));
    if(!v)return NULL;
    if(type==TS_MATRIX_FX_SPECTRA){
        v->spectral=pp_spectrum_new();
        if(!v->spectral){free(v);return NULL;}
    }
    if(type==TS_MATRIX_FX_KAFKA){
        v->kafka=calloc(1,sizeof *v->kafka);
        if(!v->kafka || !ts_kafka_init(v->kafka,rate)){free(v->kafka);free(v);return NULL;}
        ts_sister_machine_seed(v->kafka,id);
        /* A private card has no external snapshot consumer. */
        ts_sister_machine_begin_audio_block(v->kafka);
    }
    v->buffer_slot=-1;v->epoch=UINT64_MAX;
    v->shuttle[1]=.5;v->size=size;v->rate=rate;v->seed=id*2654435761u;
    v->smooth=1-expf(-1.f/(rate*.018f));
    for(int k=0;k<=2048;k++)v->sine[k]=sinf(6.28318530718f*k/2048);
    for(int j=0;j<VOICE_PARTS;j++){
        double w=6.28318530718*fmin(.43,72*pow(2.0,j*.93)/rate),k=sin(w)*.24;
        v->bp[j]=k/(1+k);v->p1[j]=-2*cos(w)/(1+k);v->p2[j]=(1-k)/(1+k);
    }
    return v;
}
static void voice_set(CanvasVoice *v,const TsMatrixEffectControls *c,int cold)
{
    v->target[0]=c->a;v->target[1]=c->b;v->target[2]=c->c;
    v->act=c->act;
    if(cold && c->act==101)v->hold=1;
    if(ts_act_program(c->type)){
        for(int i=0;i<3;i++){
            v->aux_target[i]=.01f*c->knob[i];
            if(cold)v->aux[i]=v->aux_target[i];
        }
        if(cold)v->fire=1;
    }
    if(c->type==TS_MATRIX_FX_KAFKA){
        TsSisterParameters p;
        ts_sister_parameters_kafka_start(&p,v->rate);
        const uint8_t *k=c->knob;
        p.buffer_seconds=40;
        p.head1_time_ms=c->a*4000;p.head1_level=k[K_VOL1]*.01f;p.head1_feedback=k[K_FB1]*.01f;
        p.head2_scrub=c->b;p.head2_level=k[K_VOL2]*.01f;p.head2_feedback=k[K_FB2]*.01f;
        p.head2_rate_index=k[K_RATE2];p.head3_rate_index=k[K_RATE3];
        p.head3_span=c->c;p.head3_level=k[K_VOL3]*.01f;
        p.wow=k[K_WOW]*.1f;p.drop=k[K_DROP];p.decorrelation_enabled=k[K_STEREO];
        p.duck_enabled=k[K_DUCK];p.duck_sensitivity=k[K_SENS]*.01f;
        p.filter_type=(TsSisterFilterType)k[K_FILTER];
        p.filter_cutoff_hz=20*exp2f(.1f*k[K_CUTOFF]);
        p.filter_q=.1f+.05f*k[K_Q];p.filter_gain_db=(k[K_GAIN]-50)*.4f;
        ts_sister_machine_set_parameters(v->kafka,&p);
    }
    if(c->type==TS_MATRIX_FX_FLOP){
        if(!c->knob[F_ONCE])v->hold=0;
        memcpy(v->knob,c->knob,F_COUNT);
        for(int i=0;i<3;i++){
            float seconds=c->knob[F_START_RAMP+i]*.01f;
            v->ramp[i]=1-expf(-1.f/(v->rate*(.002f+seconds*seconds*2)));
        }
    }
    if(c->type==TS_MATRIX_FX_BEAUTY)for(int j=0;j<4;j++){
        v->time_target[j]=c->line_time[j]?c->line_time[j]*.01f:1;
        if(cold)v->time[j]=v->time_target[j];
    }
    if(c->type==TS_MATRIX_FX_STRING)v->excite=c->hit_exciter;
    if(c->type==TS_MATRIX_FX_PARTIALS || c->type==TS_MATRIX_FX_CHORD_GRAIN){
        static const float ratio[]={1,1.5f,2,2.4f,3,4,4.5f,6};
        const TsVoiceTuning *t=&c->tuning;
        if(cold || memcmp(t,&v->tuning,sizeof(*t))){
            v->weight_sum=0;
            for(int i=0;i<8;i++){
                v->weight_sum+=t->weight[i];
                v->pitch_target[i]=t->custom?exp2f(t->pitch[i]/12.f):ratio[i];
                v->level_target[i]=t->custom?t->weight[i]*.01f:1;
                v->pan_target[i]=t->custom?t->pan[i]/100.f:(i%2?.8f:-.8f);
                v->decay[i]=t->custom?exp2f((50-t->fade[i])*.04f):1;
                if(cold)v->pan[i]=v->pan_target[i];
                if(cold){v->ratio[i]=v->pitch_target[i];v->level[i]=v->level_target[i];}
            }
            v->tuning=*t;
        }
    }
    if(cold){v->a=c->a;v->b=c->b;v->c=c->c;}
}
static float voice_sine(const CanvasVoice *v,double phase)
{
    double at=(phase-floor(phase))*2048;
    if(at>=2048)return 0;
    int i=(int)at;
    return v->sine[i]+(v->sine[i+1]-v->sine[i])*(at-i);
}
static TsStereoFrame voice_lerp(const TsStereoFrame *ring,unsigned size,double p)
{
    p-=size*floor(p/size);
    if(p>=size || p<0)p=0;
    unsigned i=(unsigned)p;
    TsStereoFrame a=ring[i],b=ring[i+1==size?0:i+1];
    return (TsStereoFrame){a.l+(b.l-a.l)*(p-i),a.r+(b.r-a.r)*(p-i)};
}
static TsStereoFrame voice_partials(CanvasVoice *v,TsStereoFrame x)
{
    float root=55*exp2f(v->a*3),release=1.f/(v->rate*(.02f+2*v->b*v->b));
    float attack=1.f/(.005f*v->rate);
    TsStereoFrame y={0};
    for(unsigned i=0;i<VOICE_PARTS;i++){
        float env=0;
        for(int c=0;c<2;c++){
            float t=(c?x.r:x.l)*v->bp[i],s=t+v->d1[i][c];
            v->d1[i][c]=v->d2[i][c]-v->p1[i]*s;
            v->d2[i][c]=-t-v->p2[i]*s;
            if(fabsf(v->d1[i][c])+fabsf(v->d2[i][c])<1e-20f)v->d1[i][c]=v->d2[i][c]=0;
            env+=.5f*fabsf(s);
        }
        env+=.09f*v->tuning.pair[i/2];
        v->level[i]+=v->smooth*(v->level_target[i]-v->level[i]);
        v->ratio[i]+=v->smooth*(v->pitch_target[i]-v->ratio[i]);
        v->pan[i]+=v->smooth*(v->pan_target[i]-v->pan[i]);
        v->energy[i]+=(env-v->energy[i])*(env>v->energy[i]?attack:release*v->decay[i]);
        if(v->energy[i]<1e-20f)v->energy[i]=0;
        v->phase[i]+=fminf(.45f,root*v->ratio[i]/v->rate);
        v->phase[i]-=floor(v->phase[i]);
        float t=voice_sine(v,v->phase[i])*v->energy[i]*.65f*v->level[i],pan=v->pan[i]*v->c;
        y.l+=t*(1-pan);y.r+=t*(1+pan);
    }
    return y;
}
static unsigned voice_random(CanvasVoice *v)
{v->seed=v->seed*1664525u+1013904223u;return v->seed>>8;}
static TsStereoFrame voice_grain(CanvasVoice *v)
{
    static const int intervals[][8]={{0,0,0,0,0,0,0,0},{0,0,0,7,7,12,-12,19},
        {0,0,0,3,3,7,7,12},{0,0,0,4,4,7,7,12},{0,0,2,5,7,10,12,14}};
    const TsVoiceBank *b=v->tiles;
    const TsStereoFrame *data=b?b->frames:v->ring;
    unsigned size=b?b->size[0]:v->size;
    if(!v->until){
        for(int j=0;j<VOICE_GRAINS;j++)if(!v->grain[j].left){
            VoiceGrain *g=v->grain+j;
            int pitch;
            if(v->tuning.custom){
                if(!v->weight_sum)break;
                unsigned choice=voice_random(v)%v->weight_sum,i=0;
                while(i<7 && choice>=v->tuning.weight[i])choice-=v->tuning.weight[i++];
                pitch=v->tuning.pitch[i]+(int)lroundf(24*v->c-12);
            }else pitch=intervals[(int)(v->c*4+.5f)][voice_random(v)%8];
            g->pan=voice_random(v)/16777216.f-.5f;
            g->size=g->left=v->rate*(.055f+.11f*(1-v->b));
            g->step=exp2(pitch/12.)*(b?b->rate[0]/(double)v->rate:1);
            g->read=b?v->a*(size-1):v->head-(.4+1.5*v->a)*v->rate;
            break;
        }
        v->until=(unsigned)(v->rate/(4+88*v->b*v->b));
    }
    --v->until;
    TsStereoFrame out={0};
    for(int j=0;j<VOICE_GRAINS;j++){
        VoiceGrain *g=v->grain+j;
        if(!g->left)continue;
        TsStereoFrame x=voice_lerp(data,size,g->read);
        float w=.24f*(1-voice_sine(v,.25+g->left/(double)g->size));
        out.l+=w*x.l*(1-g->pan);out.r+=w*x.r*(1+g->pan);
        g->read+=g->step;--g->left;
    }
    return out;
}
static TsStereoFrame voice_waveset(CanvasVoice *v,TsStereoFrame in)
{
    if(v->prev<=0 && in.l>0){
        v->cut[v->crossings%VOICE_CUTS]=v->age;
        v->crossings++;
    }
    v->prev=in.l;
    if(!v->length || v->pos>=v->length){
        v->pos=0;
        if(v->repeat)v->repeat--;
        else{
            unsigned waves=1+(unsigned)(v->b*15);
            unsigned back=(unsigned)(v->a*220);
            if(v->crossings<=waves+back)return in;
            unsigned end=v->cut[(v->crossings-1-back)%VOICE_CUTS];
            unsigned start=v->cut[(v->crossings-1-back-waves)%VOICE_CUTS];
            unsigned n=end-start;
            if(!n || n>v->rate/4 || v->age-start>=v->size-n){v->length=0;return in;}
            v->start=(v->head+v->size-(v->age-start))%v->size;
            v->length=n;v->repeat=(unsigned)(v->c*12);
        }
    }
    unsigned at=(unsigned)v->pos++;
    TsStereoFrame x=v->ring[(v->start+at)%v->size];
    float edge=fminf(1,fminf(at+1,v->length-at)/fminf(16,1+v->length*.1f));
    return (TsStereoFrame){x.l*edge,x.r*edge};
}
static TsStereoFrame voice_scan(CanvasVoice *v)
{
    const TsVoiceBank *b=v->tiles;
    int count=b?(int)b->count:VOICE_TILES;
    float index=v->a*(count-1);
    int first=(int)index;
    unsigned len=b?b->size[first]:v->size/VOICE_TILES;
    unsigned rate=b?b->rate[first]:v->rate;
    double speed=exp2(4*v->b-2)*rate/v->rate;
    float window=.05f+.95f*v->c;
    v->pos+=speed/fmax(1,len*window);
    v->pos-=floor(v->pos);
    TsStereoFrame out={0};
    for(int k=first;k<count && k<=first+1;k++){
        unsigned begin=b?b->start[k]:k*len,size=b?b->size[k]:len;
        TsStereoFrame z=voice_lerp((b?b->frames:v->ring)+begin,size,v->pos*size*window);
        float w=(k==first?1-(index-first):index-first)*fmin(1,100*fmin(v->pos,1-v->pos));
        out.l+=w*z.l;out.r+=w*z.r;
    }
    return out;
}
static TsStereoFrame voice_beast(CanvasVoice *v,TsStereoFrame in)
{
    double step=(28+252*v->a*v->a)/v->rate;
    v->pos+=step;v->pos-=floor(v->pos);
    TsStereoFrame out=voice_lerp(v->ring,v->size,v->pos*v->size);
    if(v->hold)return out;
    v->writer+=step*(.5+3.5*v->b+.12*tanhf(out.l));
    v->writer-=floor(v->writer);
    unsigned at=(unsigned)(v->writer*v->size);
    float osc=voice_sine(v,v->writer);
    TsStereoFrame *old=v->ring+at;
    for(int i=0;i<2;i++){
        float a=(i?in.r:in.l)+v->c*(i?out.l:out.r)*osc;
        v->filter[i]+=.22f*(a-v->filter[i]);
        float *p=i?&old->r:&old->l;
        *p=tanhf(*p*.72f+v->filter[i]);
    }
    return out;
}
static TsStereoFrame voice_beauty(CanvasVoice *v,TsStereoFrame in)
{
    static const float times[]={.053f,.089f,.127f,.193f};
    float path[4],g=.15f+.82f*v->b;
    unsigned size=v->size/4;
    for(int j=0;j<4;j++){
        TsStereoFrame *line=v->ring+j*size;
        v->time[j]+=v->smooth*(v->time_target[j]-v->time[j]);
        float t=times[j]*(.3f+1.7f*v->a)*v->rate*v->time[j];
        path[j]=v->valid<t?0:voice_lerp(line,size,v->head%size-t).l;
        v->filter[j]+=(path[j]-v->filter[j])*(.95f-.92f*v->c);
        if(fabsf(v->filter[j])<1e-20f)v->filter[j]=0;
    }
    for(int j=0;j<4;j++){
        float feedback=(v->filter[j^1]+(j<2?1:-1)*v->filter[j^2])*.70710678f;
        v->ring[j*size+v->head%size].l=tanhf(.65f*(j%2?in.r:in.l)+g*feedback);
    }
    if(v->valid<size)v->valid++;
    return (TsStereoFrame){.66f*(path[0]+path[2]),.66f*(path[1]-path[3])};
}
#include "ts_canvas_resonance.inc"
#include "ts_ppooll_voices.inc"
#include "ts_ppooll_render.inc"
static TsStereoFrame voice_frame(CanvasVoice *v,int type,TsStereoFrame x,TsStereoFrame key,unsigned hit)
{
    v->a+=v->smooth*(v->target[0]-v->a);
    v->b+=v->smooth*(v->target[1]-v->b);
    v->c+=v->smooth*(v->target[2]-v->c);
    x.l=fmaxf(-4,fminf(4,x.l));x.r=fmaxf(-4,fminf(4,x.r));
    if(type==TS_MATRIX_FX_UTILITY){
        TsStereoFrame y=pp_spread(x.l,x.r,2*v->b);
        y.l*=2*v->c*fminf(1,2-2*v->a);y.r*=2*v->c*fminf(1,2*v->a);
        return y;
    }
    if(ts_act_program(type))return program_frame(v,type,x,key,hit);
    if(type==TS_MATRIX_FX_KAFKA)return ts_sister_machine_process_frame(v->kafka,x,x).mix;
    if(type>=TS_MATRIX_FX_CHORUS)return act_frame(v,type,x);
    if(type==TS_MATRIX_FX_RING)return voice_ring(v,x,key);
    if(type==TS_MATRIX_FX_STRING)return voice_string(v,x,hit);
    if(type==TS_MATRIX_FX_MORPH)return voice_morph(v,x,key);
    if(type==TS_MATRIX_FX_SHUTTLE)return voice_shuttle(v,x);
    if(type==TS_MATRIX_FX_PARTIALS)return voice_partials(v,x);
    if(type==TS_MATRIX_FX_BEAST)return voice_beast(v,x);
    if(type==TS_MATRIX_FX_BEAUTY){
        TsStereoFrame y=voice_beauty(v,x);
        v->head=(v->head+1)%(v->size/4);
        return y;
    }
    if(type==TS_MATRIX_FX_WAVESET && v->tiles){
        const TsVoiceBank *b=v->tiles;
        x=voice_lerp(b->frames,b->size[0],v->reader);
        v->reader+=b->rate[0]/(double)v->rate;
        if(v->reader>=b->size[0])v->reader-=b->size[0]*floor(v->reader/b->size[0]);
    }
    v->ring[v->head]=x;
    TsStereoFrame y=type==TS_MATRIX_FX_CHORD_GRAIN?voice_grain(v):
                    type==TS_MATRIX_FX_WAVESET?voice_waveset(v,x):voice_scan(v);
    v->head=(v->head+1)%v->size;v->age++;
    return y;
}
