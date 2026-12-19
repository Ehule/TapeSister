/* Controller only. Persist actual audio so recalling an ancestor never
   depends on the current renderer, model weights or the working tile. */
enum { EVO_GAPS=1, EVO_IMAGE=2, EVO_MAX=99999 };
typedef struct {
    int id, a, b, locks, distance, state;
    unsigned seed;
} EvoRecipe;

static int evo_valid(const TsSample *s)
{
    return s->data && (s->channels==1 || s->channels==2) &&
        s->sample_rate>=8000 && s->sample_rate<=96000 &&
        s->frames>=s->sample_rate/20 && s->frames<=15u*s->sample_rate;
}

static double evo_rms(const TsSample *s,double *peak)
{
    double sum=0;
    *peak=0;
    for(size_t i=0;i<s->frames*s->channels;i++){
        double v=s->data[i];
        if(!isfinite(v) || fabs(v)>16)return 0;
        sum+=v*v;
        *peak=fmax(*peak,fabs(v));
    }
    return sqrt(sum/(s->frames*s->channels));
}

static int evo_read(TsSample *s,const char *path)
{
    ArchiveStat info;
    char err[160];
    if(archive_stat(path,&info) || info.st_size<44 || info.st_size>16*1024*1024)return 0;
    return ts_sample_load_wav(s,path,err,sizeof err) && evo_valid(s);
}

/* Fit to A's timeline. B and the optional external state can have different
   rates/lengths. Only the child changes. */
static TsStereoFrame evo_at(const TsSample *s,double t)
{
    double pos=t*(s->frames-1);
    size_t i=(size_t)pos;
    TsStereoFrame a=ts_sample_read_frame(s,i);
    TsStereoFrame b=ts_sample_read_frame(s,i+1<s->frames?i+1:i);
    return (TsStereoFrame){a.l+(b.l-a.l)*(pos-i),a.r+(b.r-a.r)*(pos-i)};
}

static unsigned evo_random(unsigned *value)
{
    *value=*value*1664525u+1013904223u;
    return *value>>8;
}

static int evo_child(TsSample *out,const TsSample *a,const TsSample *b,const TsSample *state,
                     const EvoRecipe *r,int slot)
{
    if(!evo_valid(a) || !evo_valid(b) || (state && !evo_valid(state)))return 0;
    float *data=malloc(2*a->frames*sizeof(float));
    if(!data)return 0;
    *out=(TsSample){.data=data,.frames=a->frames,.channels=2,.sample_rate=a->sample_rate};
    unsigned rng=r->seed+slot*2654435761u;
    double phase=evo_random(&rng)*6.28318530718/16777216.;
    double rate=.25+evo_random(&rng)*4./16777216.;
    float depth=r->distance*.01f;
    float cross=.18f+.6f*evo_random(&rng)/16777216.f;
    float drive=1+5*evo_random(&rng)/16777216.f;
    float env=0;
    for(size_t i=0;i<a->frames;i++){
        double t=(double)i/(a->frames-1);
        TsStereoFrame x=ts_sample_read_frame(a,i),y=evo_at(b,t);
        if(state){
            TsStereoFrame z=evo_at(state,t);
            y.l=.45f*y.l+.55f*z.l;
            y.r=.45f*y.r+.55f*z.r;
        }
        float wave=(float)sin(phase+6.28318530718*rate*i/a->sample_rate);
        env+=(fabsf(y.l)+fabsf(y.r)-env)*(100.f/a->sample_rate);
        float motion=1+depth*(.48f*wave+.35f*tanhf(env*4));
        float mix=depth*cross;
        for(int ch=0;ch<2;ch++){
            float dry=ch?x.r:x.l,other=ch?y.r:y.l;
            float v;
            if(r->locks&EVO_IMAGE){
                /* One scalar on both channels preserves instantaneous L:R. */
                v=dry*motion*(1+.35f*tanhf((y.l+y.r)*drive)*mix);
            }else{
                float wet=tanhf(drive*(dry*(1-cross)+other*cross));
                v=((1-depth)*dry+depth*wet)*motion*(1+(ch?1:-1)*depth*.55f*wave);
            }
            data[2*i+ch]=((r->locks&EVO_GAPS) && !x.l && !x.r)?0:v;
        }
    }
    return 1;
}

static void evo_path(char *path,const char *root,int id,int slot)
{
    const char *names[]={"Source","1","2","3","4","5","6","7","8","Reference","State","family","votes"};
    snprintf(path,1024,"%sG%05d/%s.%s",root,id,names[slot],slot<11?"wav":"txt");
}

static int evo_save(const char *root,int id,int slot,const TsSample *s)
{
    char path[1024],error[160];
    evo_path(path,root,id,slot);
    return ts_sample_save_wav32f(s,path,error,sizeof error);
}

static int evo_recipe(const char *root,int id,EvoRecipe *r)
{
    char path[1024];
    evo_path(path,root,id,11);
    FILE *f=fopen(path,"r");
    if(!f)return 0;
    EvoRecipe x={.id=id};
    int n=fscanf(f,"Evolution1 %6d %6d %1d %3d %1d %10u",&x.a,&x.b,&x.locks,&x.distance,&x.state,&x.seed);
    fclose(f);
    if(n!=6 || x.a<0 || x.b<0 || x.a>=id*10 || x.b>=id*10 || x.locks<0 || x.locks>3 ||
       x.state<0 || x.state>1 || x.distance<1 || x.distance>100)return 0;
    *r=x;
    return 1;
}

/* Two passes bound RAM independently of the number of generations.
   One common RMS target accounts for the highest crest factor in the batch. */
static int evo_render(const char *root,EvoRecipe *r,const TsSample *a,const TsSample *b,const TsSample *state)
{
    char path[1024];
    double peak,rms[8],target=.125;
    if(!evo_valid(a) || !evo_valid(b) || !evo_rms(a,&peak) || !evo_rms(b,&peak) ||
       (state && (!evo_valid(state) || !evo_rms(state,&peak))))return 0;
    for(int i=0;i<8;i++){
        TsSample child={0};
        if(!evo_child(&child,a,b,state,r,i+1))return 0;
        rms[i]=evo_rms(&child,&peak);
        ts_sample_free(&child);
        if(rms[i]<1e-8)return 0;
        target=fmin(target,.94*rms[i]/peak);
    }
    do{
        if(++r->id>EVO_MAX)return 0;
        snprintf(path,sizeof path,"%sG%05d",root,r->id);
        if(!archive_mkdir(path))break;
        if(errno!=EEXIST)return 0;
    }while(1);
    r->state=!!state;
    if(!evo_save(root,r->id,0,a) || !evo_save(root,r->id,9,b) ||
       (state && !evo_save(root,r->id,10,state)))return 0;
    for(int i=0;i<8;i++){
        TsSample child={0};
        if(!evo_child(&child,a,b,state,r,i+1))return 0;
        for(size_t j=0;j<child.frames*2;j++)child.data[j]*=target/rms[i];
        int ok=evo_save(root,r->id,i+1,&child);
        ts_sample_free(&child);
        if(!ok)return 0;
    }
    /* Commit marker last. Never browse partial batches. */
    evo_path(path,root,r->id,11);
    char tmp[1040];
    snprintf(tmp,sizeof tmp,"%s.tmp",path);
    FILE *f=fopen(tmp,"w");
    if(!f)return 0;
    int ok=fprintf(f,"Evolution1 %d %d %d %d %d %u\n",r->a,r->b,r->locks,r->distance,r->state,r->seed)>0;
    return !fclose(f) && ok && !rename(tmp,path);
}
