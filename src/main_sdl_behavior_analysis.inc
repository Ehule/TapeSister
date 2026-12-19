/* Controller-only analysis. No PCM references survive the selection read.
   Preserve the timeline even when every window is silent. */
enum { BEHAVIOR_BINS=6000, BEHAVIOR_COUNT=3 };
typedef struct {
    int bins;
    double seconds;
    float value[BEHAVIOR_COUNT][BEHAVIOR_BINS+1];
} BehaviorPassage;

static int behavior_read(BehaviorPassage *p,const TsSample *s,size_t first,size_t last)
{
    if(!s || !s->data || !s->sample_rate || !ts_sample_valid_channels(s->channels) ||
       first>=last || last>s->frames)return 0;
    double seconds=(double)(last-first)/s->sample_rate;
    if(seconds<.05 || seconds>60 || last-first<5)return 0;
    p->seconds=seconds;
    p->bins=(int)ceil(seconds*100);
    if((size_t)p->bins>last-first)p->bins=(int)(last-first);
    double previous=0,peak=0,rise=0;
    for(int i=0;i<p->bins;i++){
        size_t a=first+(uint64_t)i*(last-first)/p->bins;
        size_t b=first+(uint64_t)(i+1)*(last-first)/p->bins;
        double l=0,r=0;
        for(size_t j=a;j<b;j++){
            TsStereoFrame v=ts_stereo_frame_sanitize_inline(ts_sample_read_frame(s,j));
            l+=(double)v.l*v.l;
            r+=(double)v.r*v.r;
        }
        double rms=sqrt((l+r)/((b-a)*2.0));
        double attack=fmax(0,rms-previous);
        previous=rms;
        peak=fmax(peak,rms);
        rise=fmax(rise,attack);
        p->value[0][i]=(float)attack;
        p->value[1][i]=(float)rms;
        p->value[2][i]=l+r>1e-16?(float)(r/(l+r)):.5f;
    }
    float tail=0;
    for(int i=0;i<p->bins;i++){
        /* Ignore weak cycle ripple. Give each onset a short audible decay. */
        float hit=rise>1e-8 && p->value[0][i]>.08*peak?(float)(p->value[0][i]/rise):0;
        tail=fmaxf(hit,tail*.72f);
        p->value[0][i]=tail<.01f?0:tail;
        p->value[1][i]=peak>1e-8?(float)(p->value[1][i]/peak):0;
    }
    for(int k=0;k<BEHAVIOR_COUNT;k++)p->value[k][p->bins]=p->value[k][p->bins-1];
    return 1;
}

/* Spend the existing 64 points at the largest interpolation errors. A
   regularly spaced resample would erase brief attacks and shorten rests. */
static void behavior_curve(TsModLane *l,const BehaviorPassage *p,int kind,
                           int first,int last,int reverse,int invert)
{
    static const char *names[]={"ACCENTS","LEVEL","BALANCE"};
    ts_mod_lane_default(l,kind);
    snprintf(l->name,sizeof l->name,"%s",names[kind]);
    l->mode=TS_MOD_ONESHOT;
    l->seconds=(float)(p->seconds*(last-first)/p->bins);
    l->frequency=1/l->seconds;
    l->smooth=0;
    int index[TS_MOD_POINTS]={first,last};
    const float *v=p->value[kind];
    l->count=2;
    while(l->count<TS_MOD_POINTS){
        float error=.002f;
        unsigned insert=0;
        int at=0;
        for(unsigned j=1;j<l->count;j++){
            int a=index[j-1],b=index[j];
            float slope=(v[b==last?last-1:b]-v[a])/(b-a);
            for(int i=a+1;i<b;i++){
                float e=fabsf(v[i]-(v[a]+(i-a)*slope));
                if(e>error){error=e;insert=j;at=i;}
            }
        }
        if(!insert)break;
        memmove(index+insert+1,index+insert,(l->count-insert)*sizeof(int));
        index[insert]=at;
        ++l->count;
    }
    memset(l->point,0,sizeof l->point);
    for(unsigned j=0;j<l->count;j++){
        int i=index[reverse?l->count-1-j:j];
        float x=(float)(reverse?last-i:i-first)/(last-first);
        float y=v[i==last?last-1:i];
        l->point[j]=(TsModPoint){x,invert?1-y:y};
    }
}
