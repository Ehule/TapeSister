/* A plan describes the original set. A take is a normal, independently
   playable sequence with resolved canvas identities, not a random process
   in the renderer. The original stays in the set list during preview. */
void ts_gallery_form_default(TsGalleryForm *f)
{
    *f=(TsGalleryForm){.mode=TS_FORM_PLAN,.seed=1,.min_cards=1,.max_cards=4,
        .min_chance=0,.max_chance=100,.density={0,20,40,55,75,100,10,35,60},
        .recurrence={0,0,10,20,35,25,40,80,100}};
}
static int gallery_form_valid(const TsGalleryForm *f)
{
    if(!f->mode)return 1;
    if((f->mode!=TS_FORM_PLAN && f->mode!=TS_FORM_TAKE) || !f->seed ||
       f->min_cards<1 || f->min_cards>f->max_cards || f->max_cards>TS_MOSAIC_EVENTS ||
       f->min_chance<0 || f->min_chance>f->max_chance || f->max_chance>100)return 0;
    for(int i=0;i<TS_FORM_POINTS;i++)
        if(f->density[i]<0 || f->density[i]>100 || f->recurrence[i]<0 || f->recurrence[i]>100)return 0;
    return 1;
}
/* Normalize by elapsed music, accounting for repeats, tape speeds and
   overlap at both kinds of boundary. Only called by the control thread. */
static int gallery_form_clock(const TsMosaicGallery *g,const TsGallerySequence *s,
    TsGalleryTiming *t,char *e,size_t n)
{
    /* An already resolved take may loop in the step editor. Repeat the
       same part of its curve on each lap. Plans require a finite timeline. */
    TsGallerySequence linear;
    if(s->loop && s->form.mode==TS_FORM_TAKE){
        linear=*s;linear.loop=0;s=&linear;
    }
    double total=ts_gallery_duration(g,s),elapsed=0,previous=0;
    if(!(total>0) || !isfinite(total))return gallery_error(e,n,"TURN LOOP OFF AND CHECK STEP RANGES");
    for(int i=0;i<s->length;i++){
        int c;double a,b;
        const TsGalleryStep *p=s->step+i;
        if(!ts_gallery_step_bounds(g,p,&c,&a,&b,e,n))return 0;
        double length=(b-a)/fmax(.5,g->canvas[c].scene->speed);
        if(i)elapsed-=fmin(s->step[i-1].fade_seconds,.5*fmin(length,previous));
        double stride=length-fmin(p->fade_seconds,.5*length);
        t[i]=(TsGalleryTiming){elapsed/total,length/total,stride/total};
        elapsed+=length+stride*(p->repeats-1);
        previous=length;
    }
    return 1;
}
int ts_gallery_form_plan(const TsMosaicGallery *g,const TsGallerySequence *source,
    TsGallerySequence *out,char *e,size_t n)
{
    if(!g || !out || !ts_gallery_sequence_valid(source) || source->form.mode!=TS_FORM_PLAN)
        return gallery_error(e,n,"CHOOSE A FORM PLAN FIRST");
    TsGalleryTiming t[TS_GALLERY_SEQUENCE_STEPS];
    if(!gallery_form_clock(g,source,t,e,n))return 0;
    TsGallerySequence take=*source;
    const TsGalleryForm *f=&source->form;
    uint32_t rng=f->seed;
    for(int i=0;i<source->length;i++){
        TsGalleryStep *p=take.step+i;
        if(!(p->role&TS_FORM_RETURN))continue;
        double x=fmax(0,fmin(1,t[i].at))*(TS_FORM_POINTS-1);
        int j=(int)x;if(j==TS_FORM_POINTS-1)--j;
        double amount=f->recurrence[j]+(x-j)*(f->recurrence[j+1]-f->recurrence[j]);
        double chance=f->min_chance+.01*amount*(f->max_chance-f->min_chance);
        int pool[TS_GALLERY_SEQUENCE_STEPS],count=0;
        for(int k=0;k<i;k++)
            if((source->step[k].role&TS_FORM_MEMORY) && t[k].span+1e-14>=t[i].span)pool[count++]=k;
        if(!count && chance>0){
            if(e && n)snprintf(e,n,"CUE %02d NEEDS AN EARLIER MEMORY LONG ENOUGH TO FILL IT",i+1);
            return 0;
        }
        /* Consume the same two rolls per return, even at zero probability. */
        double roll=gallery_uniform(&rng),choice=gallery_uniform(&rng);
        if(roll*100>=chance || !count)continue;
        int k=pool[(int)(choice*count)];
        const TsGalleryStep *donor=source->step+k;
        double a,b;
        if(!ts_gallery_step_bounds(g,donor,NULL,&a,&b,e,n))return 0;
        p->canvas_id=donor->canvas_id;
        p->in_marker=p->out_marker=TS_GALLERY_POINT_TIME;
        p->in_seconds=a;p->out_seconds=a+(b-a)*fmin(1,t[i].span/t[k].span);
        p->returned=k+1;
    }
    take.form.mode=TS_FORM_TAKE;
    if(!ts_gallery_sequence_valid(&take) || ts_gallery_duration(g,&take)<0 ||
       fabs(ts_gallery_duration(g,&take)-ts_gallery_duration(g,source))>1e-6)
        return gallery_error(e,n,"RETURN WOULD SHIFT THE SET / CHECK SOURCE SPEED AND LENGTH");
    *out=take;return 1;
}
