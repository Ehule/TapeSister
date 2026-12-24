/* A set owns only transport instructions. Never copy canvas audio or FX.
   Bounded on untrusted input, allocated in proportion to saved sets. */
enum { GALLERY_FILE_MAX_SETS=4096 };
const TsGallerySequence *ts_gallery_set_plan(const TsMosaicGallery *g,int index)
{
    if(!g || index<0 || index>=g->set_count)return NULL;
    return index==g->set_index && !g->preview?&g->sequence:&g->sets[index].plan;
}
static int gallery_can_select(const TsMosaicGallery *g,char *e,size_t n)
{
    if(!g || !g->sets)return gallery_error(e,n,"OPEN GALLERY FIRST");
    if(g->player.running || g->outgoing>=0)
        return gallery_error(e,n,"STOP THE SEQUENCER AND FINISH THE CROSSFADE FIRST");
    return 1;
}
static void gallery_store_current(TsMosaicGallery *g)
{
    if(!g->preview)g->sets[g->set_index].plan=g->sequence;
}
static void gallery_select_stored(TsMosaicGallery *g,int index)
{
    g->set_index=index;g->preview=0;
    g->sequence=g->sets[index].plan;
    g->player=(TsGallerySequencePlayer){.queued=-1};
}
int ts_gallery_set_select(TsMosaicGallery *g,int index,char *e,size_t n)
{
    if(!gallery_can_select(g,e,n))return 0;
    if(index<0 || index>=g->set_count)return gallery_error(e,n,"SELECT A SAVED SET");
    gallery_store_current(g);
    gallery_select_stored(g,index);
    return 1;
}
static int gallery_set_name_ok(const TsMosaicGallery *g,const char *name,int ignore,char *e,size_t n)
{
    if(!name || !*name || strlen(name)>=TS_GALLERY_NAME || !name[strspn(name," ")])
        return gallery_error(e,n,"NAME MUST BE 1-47 PRINTABLE CHARACTERS");
    for(const unsigned char *p=(const unsigned char *)name;*p;++p)
        if(*p<32 || *p>126)return gallery_error(e,n,"USE PRINTABLE ASCII IN SET NAMES");
    for(int i=0;i<g->set_count;++i)if(i!=ignore && !strcmp(g->sets[i].name,name))
        return gallery_error(e,n,"CHOOSE A DIFFERENT SET NAME");
    return 1;
}
int ts_gallery_set_keep(TsMosaicGallery *g,const char *name,char *e,size_t n)
{
    if(!gallery_can_select(g,e,n) || !gallery_set_name_ok(g,name,-1,e,n))return 0;
    if(g->set_count>=GALLERY_FILE_MAX_SETS)return gallery_error(e,n,"SET LIST FULL");
    if(!ts_gallery_sequence_valid(&g->sequence))return gallery_error(e,n,"INVALID SEQUENCE");
    TsGallerySet added={.plan=g->sequence};
    strcpy(added.name,name);
    TsGallerySet *sets=realloc(g->sets,(size_t)(g->set_count+1)*sizeof(*sets));
    if(!sets)return gallery_error(e,n,"NOT ENOUGH MEMORY FOR ANOTHER SET");
    g->sets=sets;
    gallery_store_current(g);
    g->sets[g->set_count++]=added;
    gallery_select_stored(g,g->set_count-1);
    return 1;
}
int ts_gallery_set_rename(TsMosaicGallery *g,const char *name,char *e,size_t n)
{
    if(!gallery_can_select(g,e,n))return 0;
    if(g->preview)return gallery_error(e,n,"KEEP OR DISCARD THE PREVIEW FIRST");
    if(!gallery_set_name_ok(g,name,g->set_index,e,n))return 0;
    memmove(g->sets[g->set_index].name,name,strlen(name)+1);
    return 1;
}
int ts_gallery_set_delete(TsMosaicGallery *g,char *e,size_t n)
{
    if(!gallery_can_select(g,e,n))return 0;
    if(g->preview)return gallery_error(e,n,"KEEP OR DISCARD THE PREVIEW FIRST");
    if(g->set_count<=1)return gallery_error(e,n,"KEEP AT LEAST ONE SET");
    int i=g->set_index;
    --g->set_count;
    memmove(g->sets+i,g->sets+i+1,(size_t)(g->set_count-i)*sizeof(*g->sets));
    gallery_select_stored(g,i<g->set_count?i:i-1);
    return 1;
}
double ts_gallery_duration(const TsMosaicGallery *g,const TsGallerySequence *s)
{
    if(!ts_gallery_sequence_valid(s) || s->loop)return -1;
    double total=0,previous=0;
    for(int i=0;i<s->length;++i) {
        int c;double a,b;
        const TsGalleryStep *p=&s->step[i];
        if(!ts_gallery_step_bounds(g,p,&c,&a,&b,NULL,0))return -1;
        double length=(b-a)/fmax(.5,g->canvas[c].scene->speed);
        total+=length*p->repeats-fmin(p->fade_seconds,length*.5)*(p->repeats-1);
        if(i)total-=fmin(s->step[i-1].fade_seconds,.5*fmin(previous,length));
        previous=length;
    }
    return total;
}
/* Locate a visit in one pass over the plan, without advancing a second clock.
 * A queued launch and a loop both relocate to the destination's score time. */
int ts_gallery_transport(const TsMosaicGallery *g,double *position,double *duration,int *playing)
{
    if(!g || !position || !duration || !playing)return 0;
    const TsGallerySequencePlayer *p=&g->player;
    /* Publish stop even when the project is empty or still being assembled. */
    if(!p->running && !p->finished) {
        *position=*duration=0;*playing=0;return 1;
    }
    if(!ts_gallery_sequence_valid(&g->sequence))return 0;
    double total=0,previous=0,at=0;
    if(p->running && (p->step<0 || p->step>=g->sequence.length))return 0;
    for(int i=0;i<g->sequence.length;++i) {
        int c;double a,b;
        const TsGalleryStep *s=&g->sequence.step[i];
        int live=p->running && p->step==i;
        if(live){c=g->active;a=p->start;b=p->end;}
        else if(!ts_gallery_step_bounds(g,s,&c,&a,&b,NULL,0))return 0;
        const TsMosaic *m=g->canvas[c].scene;
        double speed=fmax(.5,m->speed),length=(b-a)/speed;
        if(i)total-=fmin(g->sequence.step[i-1].fade_seconds,.5*fmin(previous,length));
        double repeat=length-fmin(s->fade_seconds,.5*length);
        if(live)at=total+(p->visit-1)*repeat+fmin(length,fmax(0,(m->time-a)/speed));
        total+=length+(s->repeats-1)*repeat;
        previous=length;
    }
    *playing=p->running && !p->paused && g->canvas[g->active].scene->playing;
    *position=p->finished?total:at;
    *duration=g->sequence.loop?0:total;
    return 1;
}
#include "ts_gallery_shuffle.inc"
