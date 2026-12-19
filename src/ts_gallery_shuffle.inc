/* Generate on the control thread. All budgeting is in wall seconds. An
   outgoing fade is deducted once, including for a repeated canvas. */
static uint32_t gallery_roll(uint32_t *state)
{
    uint32_t x=*state;
    x^=x<<13;x^=x>>17;x^=x<<5;
    return *state=x;
}
static double gallery_uniform(uint32_t *state)
{return (double)gallery_roll(state)/4294967296.;}

static int gallery_find_source(const TsMosaicGallery *g,uint64_t id)
{
    for(int i=0;i<g->count;++i)if(g->canvas[i].id==id)return i;
    return -1;
}
/* Can the remaining slots still reach the show length? pool is longest first. */
static double gallery_capacity(const int *pool,int count,const double *available,
                               unsigned used,int repeats,int slots)
{
    double sum=0;
    for(int j=0;j<count && slots;++j) {
        int c=pool[j];
        if(used&(1u<<c))continue;
        if(repeats)return slots*available[c];
        sum+=available[c];--slots;
    }
    return slots?-1:sum;
}
#include "ts_gallery_marker_plan.inc"
int ts_gallery_shuffle_plan(const TsMosaicGallery *g,const TsGalleryShuffle *q,uint32_t seed,
                            TsGallerySequence *plan,char *e,size_t n)
{
    if(!g || !g->sets || !plan)return gallery_error(e,n,"OPEN GALLERY FIRST");
    if(!q || q->in_mode<0 || q->in_mode>=TS_GALLERY_MODES ||
       q->out_mode<0 || q->out_mode>=TS_GALLERY_MODES)
        return gallery_error(e,n,"CHECK IN AND OUT MODES");
    if(q->movements<1 || q->movements>TS_GALLERY_SEQUENCE_STEPS ||
       !isfinite(q->seconds) || q->seconds<=0 || q->seconds>86400 ||
       !isfinite(q->min_fade) || !isfinite(q->max_fade) || q->min_fade<0 ||
       q->max_fade<q->min_fade || q->max_fade>3600)
        return gallery_error(e,n,"CHECK LENGTH, MOVEMENT COUNT AND FADE RANGE");
    const int count=q->movements;
    const double minfade=count>1?q->min_fade:0;
    if(!seed)seed=0x93bc715du;
    const TsGallerySequence *source=ts_gallery_set_plan(g,g->set_index);
    if(!ts_gallery_sequence_valid(source))return gallery_error(e,n,"INVALID SOURCE SET");
    if(q->in_mode || q->out_mode)
        return gallery_marker_plan(g,source,q,seed,plan,e,n);
    double available[TS_GALLERY_LIMIT]={0},speed[TS_GALLERY_LIMIT];
    int pool[TS_GALLERY_LIMIT],size=0;
    for(int c=0;c<g->count;++c) {
        const TsMosaic *m=g->canvas[c].scene;
        double end=ts_mosaic_end(m);
        speed[c]=m->speed;
        if(!isfinite(end) || !isfinite(speed[c]) || speed[c]<.5 || speed[c]>2 || end<.001)continue;
        double length=fmin(86400,end)/speed[c];
        if(length<2*minfade)continue;
        available[c]=length;
        int j=size++;
        while(j && available[pool[j-1]]<length){pool[j]=pool[j-1];--j;}
        pool[j]=c;
    }
    if(!size || (!q->allow_repeats && count>size))
        return gallery_error(e,n,"TOO FEW LONG ENOUGH CANVASES / LOWER COUNT OR FADE, OR ALLOW REPEATS");
    int order[TS_GALLERY_SEQUENCE_STEPS];
    for(int i=0;i<count;++i)order[i]=-1;
    unsigned used=0;
    double capacity=0;
    int slots=count;
    for(int k=0;k<2;++k) {
        if(!(k?q->pin_last:q->pin_first))continue;
        int i=k?count-1:0;
        int c=gallery_find_source(g,source->step[k?source->length-1:0].canvas_id);
        if(c<0 || !available[c])return gallery_error(e,n,"PINNED MOVEMENT IS MISSING, EMPTY OR TOO SHORT");
        if(order[i]==c)continue;
        if(order[i]>=0 || (used&(1u<<c)))return gallery_error(e,n,"CONFLICTING PINS / UNPIN AN END OR CHANGE THE MOVEMENT COUNT");
        order[i]=c;
        if(!q->allow_repeats)used|=1u<<c;
        capacity+=available[c];--slots;
    }
    double needed=q->seconds+minfade*(count-1);
    if(capacity+gallery_capacity(pool,size,available,used,q->allow_repeats,slots)+1e-9<needed)
        return gallery_error(e,n,"SHOW TOO LONG / ADD MOVEMENTS, UNPIN AN END OR SHORTEN FADES");
    /* Randomly choose only among feasible completions. No retry limit or
       unlucky rejection of a valid long show. */
    for(int i=0;i<count;++i)if(order[i]<0) {
        int choices[TS_GALLERY_LIMIT],choices_count=0;
        --slots;
        for(int j=0;j<size;++j) {
            int c=pool[j];
            if(used&(1u<<c))continue;
            unsigned mask=q->allow_repeats?0:used|(1u<<c);
            double rest=gallery_capacity(pool,size,available,mask,q->allow_repeats,slots);
            if(rest>=0 && capacity+available[c]+rest+1e-9>=needed)choices[choices_count++]=c;
        }
        if(!choices_count)return gallery_error(e,n,"CANNOT FIT THESE MOVEMENTS");
        int c=choices[gallery_roll(&seed)%(unsigned)choices_count];
        order[i]=c;capacity+=available[c];
        if(!q->allow_repeats)used|=1u<<c;
    }
    double low[TS_GALLERY_SEQUENCE_STEPS],fade[TS_GALLERY_SEQUENCE_STEPS],total_low=0;
    int edges[TS_GALLERY_SEQUENCE_STEPS];
    for(int i=0;i<count;++i) {
        low[i]=fmin(available[order[i]],fmax(.001001/speed[order[i]],2*minfade));
        total_low+=low[i];fade[i]=i+1<count?minfade:0;edges[i]=i;
    }
    if(total_low>needed+1e-9)return gallery_error(e,n,"SHOW TOO SHORT FOR THIS MANY MOVEMENTS AND FADES");
    /* Increasing an overlap by d costs d of recorded material and raises
       the two minimum section lengths by at most 4d. Reserve both margins. */
    for(int left=count-1;left>0;--left) {
        int j=(int)(gallery_roll(&seed)%(unsigned)left),i=edges[j];
        edges[j]=edges[left-1];
        double room=.5*fmin(available[order[i]],available[order[i+1]])-minfade;
        room=fmin(room,fmin(capacity-needed,(needed-total_low)/3));
        double extra=gallery_uniform(&seed)*fmax(0,fmin(room,q->max_fade-minfade));
        fade[i]+=extra;needed+=extra;
        for(int k=i;k<=i+1;++k) {
            double next=fmax(low[k],2*fade[i]);
            total_low+=next-low[k];low[k]=next;
        }
    }
    TsGallerySequence candidate={.length=count,.last=count-1};
    double remaining=needed,lower=total_low,upper=capacity;
    for(int i=0;i<count;++i) {
        int c=order[i];
        lower-=low[i];upper-=available[c];
        double least=fmax(low[i],remaining-upper),most=fmin(available[c],remaining-lower);
        double ideal=remaining/(count-i);
        double duration=i==count-1?remaining:fmax(least,fmin(most,ideal*(.8+.4*gallery_uniform(&seed))));
        duration=fmax(low[i],fmin(available[c],duration));
        remaining-=duration;
        double spare=fmax(0,available[c]-duration);
        double offset=i==0 && q->pin_first?0:i==count-1 && q->pin_last?spare:gallery_uniform(&seed)*spare;
        candidate.step[i]=(TsGalleryStep){.canvas_id=g->canvas[c].id,.in_marker=TS_GALLERY_POINT_TIME,
            .out_marker=TS_GALLERY_POINT_TIME,.in_seconds=offset*speed[c],
            .out_seconds=fmin(86400,(offset+duration)*speed[c]),.fade_seconds=fade[i],
            .repeats=1,.curve=TS_GALLERY_FADE_SMOOTH};
    }
    if(fabs(ts_gallery_duration(g,&candidate)-q->seconds)>1e-6)
        return gallery_error(e,n,"CANNOT FIT THIS SHOW / CHECK SECTION LENGTHS");
    *plan=candidate;
    return 1;
}
int ts_gallery_shuffle_preview(TsMosaicGallery *g,const TsGallerySequence *plan,char *e,size_t n)
{
    if(!gallery_can_select(g,e,n))return 0;
    if(ts_gallery_duration(g,plan)<0)return gallery_error(e,n,"CHECK SECTION LENGTHS AND MARKERS");
    gallery_store_current(g);
    g->preview=1;g->sequence=*plan;
    g->player=(TsGallerySequencePlayer){.queued=-1};
    return 1;
}
int ts_gallery_shuffle(TsMosaicGallery *g,const TsGalleryShuffle *q,uint32_t seed,char *e,size_t n)
{
    TsGallerySequence plan;
    return gallery_can_select(g,e,n) && ts_gallery_shuffle_plan(g,q,seed,&plan,e,n) &&
           ts_gallery_shuffle_preview(g,&plan,e,n);
}
