/* Each permitted cut represents an interval of wall durations. Two linked
   markers fix the duration. An unbound side can absorb the time left over.
   Work entirely on the control thread, retaining slot IDs even when markers
   are stored out of chronological order. */
enum { GALLERY_CUTS=(TS_MOSAIC_MARKERS+1)*(TS_MOSAIC_MARKERS+1) };
typedef struct {
    int in,out,anchor_in,anchor_out;
    double a,b,low,high,cost;
} GalleryCut;
typedef struct {
    GalleryCut cut[GALLERY_CUTS];
    int count,canvas;
    double low,high,speed;
} GalleryCuts;
typedef struct {
    const TsGalleryShuffle *q;
    const GalleryCuts *row[TS_GALLERY_SEQUENCE_STEPS],*best_row[TS_GALLERY_SEQUENCE_STEPS];
    const GalleryCut *path[TS_GALLERY_SEQUENCE_STEPS],*best[TS_GALLERY_SEQUENCE_STEPS];
    double upper[TS_GALLERY_SEQUENCE_STEPS+1],lower[TS_GALLERY_SEQUENCE_STEPS+1];
    double miss,seconds;
    int budget;
} GallerySearch;

static int gallery_cut_compare(const void *a,const void *b)
{
    const GalleryCut *x=a,*y=b;
    return (x->cost>y->cost)-(x->cost<y->cost);
}
static int gallery_marker_allowed(int mode,int pinned,int slot,int extreme,double t,double edge)
{
    if(slot<0)return mode!=TS_GALLERY_MARKERS_ONLY;
    if(mode==TS_GALLERY_FREE)return 0;
    if(!pinned)return 1;
    return mode==TS_GALLERY_MARKERS_ONLY?slot==extreme:t==edge;
}
static void gallery_make_cuts(GalleryCuts *r,const TsMosaicGallery *g,int canvas,
    const TsGalleryShuffle *q,int first,int last,uint32_t *seed)
{
    const TsMosaic *m=g->canvas[canvas].scene;
    double end=ts_mosaic_end(m),speed=m->speed;
    r->canvas=canvas;r->speed=speed;
    if(!isfinite(end) || end<.001 || !isfinite(speed) || speed<.5 || speed>2)return;
    end=fmin(86400,end);
    int earliest=-1,latest=-1;
    unsigned valid=0;
    for(int i=0;i<TS_MOSAIC_MARKERS;++i) {
        double t=m->markers[i].time;
        if(!m->markers[i].stored || !isfinite(t) || t<0 || t>end)continue;
        valid|=1u<<i;
        if(earliest<0 || t<m->markers[earliest].time)earliest=i;
        if(latest<0 || t>m->markers[latest].time)latest=i;
    }
    double floor_length=q->movements>1?2*q->min_fade:0;
    double ideal=(q->seconds+(q->movements-1)*.5*(q->min_fade+q->max_fade))/q->movements;
    double aim=ideal*(.8+.4*gallery_uniform(seed));
    for(int i=-1;i<TS_MOSAIC_MARKERS;++i) {
        if(i>=0 && !(valid&(1u<<i)))continue;
        double a=i<0?0:m->markers[i].time;
        if(!gallery_marker_allowed(q->in_mode,first,i,earliest,a,0))continue;
        for(int j=-1;j<TS_MOSAIC_MARKERS;++j) {
            if(j>=0 && !(valid&(1u<<j)))continue;
            double b=j<0?end:m->markers[j].time;
            if(!gallery_marker_allowed(q->out_mode,last,j,latest,b,end))continue;
            double high=(b-a)/speed;
            if(b<a+.001 || high<floor_length)continue;
            int anchor_in=i>=0 || first,anchor_out=j>=0 || last;
            double low=anchor_in && anchor_out?high:fmin(high,fmax(.001001/speed,floor_length));
            /* Prefer actual references, then varied cuts near the requested
               average. Timed alternatives stay available to hit the clock. */
            int timed=(i<0 && q->in_mode==TS_GALLERY_MARKER_AWARE)+
                      (j<0 && q->out_mode==TS_GALLERY_MARKER_AWARE);
            double gap=fmax(0,fmax(low-aim,aim-high));
            double cost=timed*2+gap/(aim+gap)+.12*gallery_uniform(seed);
            if(!r->count || low<r->low)r->low=low;
            if(high>r->high)r->high=high;
            r->cut[r->count++]=(GalleryCut){i,j,anchor_in,anchor_out,a,b,low,high,cost};
        }
    }
    qsort(r->cut,(size_t)r->count,sizeof(*r->cut),gallery_cut_compare);
}

static double gallery_overlap_cap(const TsGalleryShuffle *q,double left,double right)
{return fmin(q->max_fade,.5*fmin(left,right));}

/* Shortening a section by one second can remove at most half a second
   of overlap on each side. Thus the minimum net duration occurs at all
   lower endpoints, with the longest legal fades. The maximum uses the
   upper endpoints and minimum fades. All intermediate times are reachable
   for the same choices, including mixed marker/time endpoints. */
static void gallery_search_cuts(GallerySearch *s,int i,double low,double high,double previous)
{
    const TsGalleryShuffle *q=s->q;
    const GalleryCuts *r=s->row[i];
    for(int j=0;j<r->count && s->budget>0 && s->miss>1e-8;++j) {
        --s->budget;
        const GalleryCut *cut=&r->cut[j];
        double a=low+cut->low-(i?gallery_overlap_cap(q,previous,cut->low):0);
        double b=high+cut->high-(i?q->min_fade:0);
        s->path[i]=cut;
        if(i+1<q->movements) {
            double shortest=a+s->lower[i+1]-gallery_overlap_cap(q,cut->low,s->row[i+1]->low);
            double longest=b+s->upper[i+1]-q->min_fade;
            if(shortest>q->seconds+s->miss || longest<q->seconds-s->miss)continue;
            gallery_search_cuts(s,i+1,a,b,cut->low);
        } else {
            double seconds=fmax(a,fmin(b,q->seconds)),miss=fabs(seconds-q->seconds);
            if(miss<s->miss || (miss==s->miss && seconds<s->seconds)) {
                s->miss=miss;s->seconds=seconds;
                memcpy(s->best,s->path,sizeof(s->best));
                memcpy(s->best_row,s->row,sizeof(s->best_row));
            }
        }
    }
}
/* Allocate overlap before free section lengths. When the shortest cuts
   already exceed the requested time, use the fade range to remove the
   excess. Otherwise grow overlaps only while both neighbors can fit. */
static int gallery_fit_cuts(const TsMosaicGallery *g,const GallerySearch *s,
                            uint32_t *seed,TsGallerySequence *plan)
{
    const TsGalleryShuffle *q=s->q;
    const int count=q->movements;
    double floor[TS_GALLERY_SEQUENCE_STEPS],fade[TS_GALLERY_SEQUENCE_STEPS];
    int edge[TS_GALLERY_SEQUENCE_STEPS];
    double lower=0,upper=0,room=0;
    double needed=s->seconds+(count-1)*q->min_fade;
    for(int i=0;i<count;++i) {
        floor[i]=s->best[i]->low;
        lower+=floor[i];upper+=s->best[i]->high;
        edge[i]=i;fade[i]=i+1<count?q->min_fade:0;
        if(i)room+=gallery_overlap_cap(q,floor[i-1],floor[i])-q->min_fade;
    }
    int shorten=needed<lower;
    for(int left=count-1;left>0;--left) {
        int j=(int)(gallery_roll(seed)%(unsigned)left),i=edge[j];
        edge[j]=edge[left-1];
        double extra;
        if(shorten) {
            double cap=gallery_overlap_cap(q,floor[i],floor[i+1])-q->min_fade;
            room-=cap;
            double required=fmax(0,lower-needed);
            double least=fmax(0,required-fmax(0,room)),most=fmin(cap,required);
            extra=fmin(cap,least+gallery_uniform(seed)*fmax(0,most-least));
        } else {
            double cap=gallery_overlap_cap(q,s->best[i]->high,s->best[i+1]->high)-q->min_fade;
            extra=gallery_uniform(seed)*fmax(0,fmin(cap,fmin(upper-needed,(needed-lower)/3)));
        }
        fade[i]+=extra;needed+=extra;
        for(int k=i;k<=i+1;++k) {
            double next=fmax(floor[k],2*fade[i]);
            lower+=next-floor[k];floor[k]=next;
        }
    }
    TsGallerySequence result={.length=count,.last=count-1};
    for(int i=0;i<count;++i) {
        const GalleryCuts *row=s->best_row[i];
        const GalleryCut *cut=s->best[i];
        lower-=floor[i];upper-=cut->high;
        double least=fmax(floor[i],needed-upper),most=fmin(cut->high,needed-lower);
        double aim=needed/(count-i)*(.8+.4*gallery_uniform(seed));
        double length=fmax(floor[i],fmin(cut->high,fmax(least,fmin(most,aim))));
        needed-=length;
        double span=length*row->speed;
        double start=cut->anchor_in?cut->a:cut->anchor_out?cut->b-span:
            cut->a+gallery_uniform(seed)*fmax(0,cut->b-cut->a-span);
        result.step[i]=(TsGalleryStep){.canvas_id=g->canvas[row->canvas].id,
            .in_marker=cut->in,.out_marker=cut->out,.in_seconds=fmax(0,start),
            .out_seconds=cut->anchor_out?cut->b:fmin(cut->b,start+span),
            .fade_seconds=fade[i],.repeats=1,.curve=TS_GALLERY_FADE_SMOOTH};
    }
    if(fabs(ts_gallery_duration(g,&result)-s->seconds)>1e-6)return 0;
    *plan=result;
    return 1;
}

static int gallery_marker_plan(const TsMosaicGallery *g,const TsGallerySequence *source,
    const TsGalleryShuffle *q,uint32_t seed,TsGallerySequence *plan,char *e,size_t n)
{
    int count=q->movements;
    int first=q->pin_first?gallery_find_source(g,source->step[0].canvas_id):-1;
    int last=q->pin_last?gallery_find_source(g,source->step[source->length-1].canvas_id):-1;
    if((q->pin_first && first<0) || (q->pin_last && last<0))
        return gallery_error(e,n,"PINNED MOVEMENT IS MISSING");
    if(first>=0 && last>=0 && (count==1?first!=last:first==last && !q->allow_repeats))
        return gallery_error(e,n,"CONFLICTING PINS / UNPIN AN END OR CHANGE THE MOVEMENT COUNT");
    GalleryCuts *sets=calloc((size_t)g->count+2,sizeof(*sets));
    if(!sets)return gallery_error(e,n,"NOT ENOUGH MEMORY TO PLAN MARKER CUTS");
    GallerySearch search={.q=q,.miss=HUGE_VAL};
    int size=0,pool[TS_GALLERY_LIMIT],start=first>=0,stop=count-(last>=0);
    int strict=q->in_mode==TS_GALLERY_MARKERS_ONLY || q->out_mode==TS_GALLERY_MARKERS_ONLY;
    const char *problem=NULL;
    if(first>=0) {
        search.row[0]=sets+g->count;
        gallery_make_cuts(sets+g->count,g,first,q,1,count==1 && last>=0,&seed);
    }
    if(last>=0 && !(count==1 && first>=0)) {
        search.row[count-1]=sets+g->count+1;
        gallery_make_cuts(sets+g->count+1,g,last,q,0,1,&seed);
    }
    if((first>=0 && !search.row[0]->count) || (last>=0 && !search.row[count-1]->count))
        problem="PINNED MOVEMENT HAS NO USABLE CUT / CHECK MARKERS AND FADE";
    for(int i=0;i<g->count && start<stop;++i) {
        if(!q->allow_repeats && (i==first || i==last))continue;
        gallery_make_cuts(sets+i,g,i,q,0,0,&seed);
        if(sets[i].count)pool[size++]=i;
    }
    if(!problem && start<stop && (!size || (!q->allow_repeats && size<stop-start)))
        problem="TOO FEW USABLE CANVASES / CHECK MARKERS, COUNT AND MINIMUM FADE";
    /* Search alternate orders with a finite work budget. Include the
       longest and shortest available canvases for extreme requests. */
    int trials=24;
    if(start>=stop)trials=1;
    else if(count<=2)trials=stop-start==1?size:size*size;
    for(int attempt=0;!problem && attempt<trials && search.miss>1e-8;++attempt) {
        if(start<stop) {
            int sorted=count>2 && (attempt==1 || attempt==2);
            if(sorted) {
                for(int j=1;j<size;++j) {
                    int c=pool[j],k=j;
                    while(k && (attempt==1?sets[c].high>sets[pool[k-1]].high:sets[c].low<sets[pool[k-1]].low)) {
                        pool[k]=pool[k-1];--k;
                    }
                    pool[k]=c;
                }
            } else if(!attempt || count>2) {
                for(int j=size-1;j>0;--j) {
                    int k=(int)(gallery_roll(&seed)%(unsigned)(j+1)),c=pool[k];pool[k]=pool[j];pool[j]=c;
                }
            }
            if(count==2 && !start && stop==2 && !q->allow_repeats && attempt/size==attempt%size)continue;
            for(int i=start;i<stop;++i) {
                int k=i-start;
                if(count<=2)k=k?attempt/size:attempt%size;
                else if(q->allow_repeats)k=sorted?0:(int)(gallery_roll(&seed)%(unsigned)size);
                search.row[i]=sets+pool[k];
            }
        }
        for(int i=count-1;i>=0;--i) {
            const GalleryCuts *r=search.row[i];
            search.lower[i]=search.lower[i+1]+r->low;
            search.upper[i]=search.upper[i+1]+r->high;
            if(i+1<count) {
                search.lower[i]-=gallery_overlap_cap(q,r->low,search.row[i+1]->low);
                search.upper[i]-=q->min_fade;
            }
        }
        if(search.lower[0]>q->seconds+search.miss || search.upper[0]<q->seconds-search.miss)continue;
        /* Cover every pair for two-step shows. For longer shows keep
           trying other orders rather than spending the entire budget here. */
        search.budget=count<=2?GALLERY_CUTS*(GALLERY_CUTS+1):10000+count*GALLERY_CUTS;
        gallery_search_cuts(&search,0,0,0,0);
    }
    if(!problem && (!isfinite(search.miss) || (!strict && search.miss>1e-6)))
        problem="CANNOT FIT SHOW / CHECK LENGTH, COUNT, FADES AND PINS";
    if(!problem && !gallery_fit_cuts(g,&search,&seed,plan))
        problem="CANNOT FIT THESE MARKERS / CHECK SECTION LENGTHS";
    free(sets);
    return problem?gallery_error(e,n,problem):1;
}
