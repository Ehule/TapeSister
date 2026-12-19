#include "tapesister/mosaic_gallery.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <errno.h>
#include <sys/stat.h>
#include <stddef.h>
#ifdef _WIN32
#include <direct.h>
#define GALLERY_MKDIR(p) _mkdir(p)
#else
#define GALLERY_MKDIR(p) mkdir(p,0775)
#endif
static int gallery_error(char *e,size_t n,const char *s)
{if(e && n)snprintf(e,n,"%s",s);return 0;}
static void gallery_spare_release(TsMosaicGallery *);
static void gallery_sequence_refresh(TsMosaicGallery *);
TsMosaicGallery *ts_gallery_create(TsMosaic *first)
{
    if(!first)return NULL;
    TsMosaicGallery *g=calloc(1,sizeof(*g));if(!g)return NULL;
    g->sets=calloc(1,sizeof(*g->sets));
    if(!g->sets){free(g);return NULL;}
    g->set_count=1;
    strcpy(g->sets[0].name,"Sequence 1");
    g->root=first;g->count=1;g->next_id=2;g->outgoing=-1;g->fade_seconds=2;
    g->canvas[0]=(TsMosaicCanvas){.scene=first,.id=1,.scale=24,.hscale=1};
    ts_gallery_sequence_default(&g->sequence,1);g->player.queued=-1;
    snprintf(g->canvas[0].name,TS_GALLERY_NAME,"Canvas 1");return g;
}
void ts_gallery_free(TsMosaicGallery *g)
{
    if(!g)return;
    gallery_spare_release(g);ts_mosaic_free(g->spare);
    for(int i=0;i<g->count;++i)if(g->canvas[i].scene!=g->root)ts_mosaic_free(g->canvas[i].scene);
    free(g->sets);free(g);
}
TsMosaic *ts_gallery_active(const TsMosaicGallery *g)
{return g && g->active>=0 && g->active<g->count?g->canvas[g->active].scene:NULL;}
TsMosaic *ts_gallery_outgoing(const TsMosaicGallery *g)
{return g && g->outgoing>=0 && g->outgoing<g->count?(g->spare_active?g->spare:g->canvas[g->outgoing].scene):NULL;}
int ts_gallery_append_prepared(TsMosaicGallery *g,TsMosaic *m,char *e,size_t n)
{
    if(!g || !m || g->count>=TS_GALLERY_LIMIT)return gallery_error(e,n,"GALLERY LIMIT: 16 CANVASES");
    if(g->outgoing>=0)return gallery_error(e,n,"WAIT FOR THE CURRENT CROSSFADE");
    if(!g->next_id || g->next_id>=UINT64_MAX-1)return gallery_error(e,n,"CANVAS IDENTITIES EXHAUSTED");
    for(int j=0;j<g->count;++j)if(g->canvas[j].scene==m)return gallery_error(e,n,"CANVAS IS ALREADY IN THIS GALLERY");
    int i=g->count++;g->canvas[i]=(TsMosaicCanvas){.scene=m,.id=g->next_id++,.scale=24,.hscale=1};
    snprintf(g->canvas[i].name,TS_GALLERY_NAME,"Canvas %llu",(unsigned long long)g->canvas[i].id);return 1;
}
int ts_gallery_add(TsMosaicGallery *g,char *e,size_t n)
{
    TsMosaic *m=ts_mosaic_create();if(!m)return gallery_error(e,n,"NOT ENOUGH MEMORY FOR ANOTHER CANVAS");
    if(ts_gallery_append_prepared(g,m,e,n))return 1;
    ts_mosaic_free(m);return 0;
}
int ts_gallery_move(TsMosaicGallery *g,int from,int to,char *e,size_t n)
{
    if(!g || from<0 || from>=g->count || to<0 || to>=g->count)
        return gallery_error(e,n,"CANVAS POSITION IS NOT AVAILABLE");
    TsMosaic *active=ts_gallery_active(g);uint64_t outgoing=g->outgoing>=0?g->canvas[g->outgoing].id:0;
    TsMosaicCanvas moved=g->canvas[from];
    if(from<to)memmove(g->canvas+from,g->canvas+from+1,(size_t)(to-from)*sizeof(moved));
    else if(from>to)memmove(g->canvas+to+1,g->canvas+to,(size_t)(from-to)*sizeof(moved));
    g->canvas[to]=moved;
    for(int i=0;i<g->count;++i){if(g->canvas[i].scene==active)g->active=i;if(g->canvas[i].id==outgoing)g->outgoing=i;}
    return 1;
}
int ts_gallery_replace_prepared(TsMosaicGallery *g,int i,TsMosaic *m,TsMosaic **retired,char *e,size_t n)
{
    if(retired)*retired=NULL;
    if(!g || !m || i<0 || i>=g->count)return gallery_error(e,n,"CANVAS IS NOT AVAILABLE");
    if(g->outgoing>=0)return gallery_error(e,n,"WAIT FOR THE CURRENT CROSSFADE");
    TsMosaic *old=g->canvas[i].scene;
    if(i==g->active && g->player.running)return gallery_error(e,n,"STOP THE SEQUENCER BEFORE REPLACING ITS ACTIVE CANVAS");
    if(i==g->active && (old->playing || old->audition_id || (ts_mosaic_live_count(old) && !old->live_paused)))
        return gallery_error(e,n,"STOP PLAYBACK, AUDITION AND LIVE LOOPS BEFORE REPLACING THE ACTIVE CANVAS");
    if(!g->next_id || g->next_id>=UINT64_MAX-1)return gallery_error(e,n,"CANVAS IDENTITIES EXHAUSTED");
    for(int j=0;j<g->count;++j)if(g->canvas[j].scene==m)return gallery_error(e,n,"CANVAS IS ALREADY IN THIS GALLERY");
    g->canvas[i]=(TsMosaicCanvas){.scene=m,.id=g->next_id++,.scale=24,.hscale=1};
    if(retired && old!=g->root)*retired=old;
    return 1;
}
int ts_gallery_detach(TsMosaicGallery *g,int i,TsMosaic **retired,char *e,size_t n)
{
    if(retired)*retired=NULL;
    if(!g || i<0 || i>=g->count || g->count<=1)return gallery_error(e,n,"KEEP AT LEAST ONE CANVAS");
    if(i==g->active || g->outgoing>=0)return gallery_error(e,n,"SWITCH AWAY / FINISH THE FADE BEFORE DELETING THIS CANVAS");
    TsMosaic *m=g->canvas[i].scene;
    memmove(g->canvas+i,g->canvas+i+1,(size_t)(g->count-i-1)*sizeof(g->canvas[0]));
    --g->count;if(g->active>i)--g->active;
    if(retired && m!=g->root)*retired=m;return 1;
}
int ts_gallery_remove(TsMosaicGallery *g,int i,char *e,size_t n)
{
    TsMosaic *m=NULL;if(!ts_gallery_detach(g,i,&m,e,n))return 0;ts_mosaic_free(m);return 1;
}
int ts_gallery_rename(TsMosaicGallery *g,int i,const char *name,char *e,size_t n)
{
    if(!g || i<0 || i>=g->count || !name || !*name || strlen(name)>=TS_GALLERY_NAME)
        return gallery_error(e,n,"NAME MUST BE 1-47 PRINTABLE CHARACTERS");
    for(const unsigned char *p=(const unsigned char *)name;*p;++p)
        if(*p<32 || *p>126)return gallery_error(e,n,"USE PRINTABLE ASCII IN CANVAS NAMES");
    snprintf(g->canvas[i].name,TS_GALLERY_NAME,"%s",name);return 1;
}
static void gallery_restart(TsMosaic *m,double position)
{
    m->playing=m->was_playing=0;
    memset(m->live,0,sizeof(m->live));memset(&m->sequence,0,sizeof(m->sequence));
    memset(m->live_reset_ids,0,sizeof(m->live_reset_ids));m->live_reset_sequence=0;
    m->live_paused=0;m->live_pause_gain=m->live_pause_base=1;
    m->live_pause_last=(TsStereoFrame){0};m->live_pause_routes_valid=0;m->live_reset_remaining=0;
    m->live_envelope_running=0;m->live_phase=0;m->live_clock_edge=0;
    ts_mosaic_audition(m,0);m->audition_id=0;m->audition_source=(TsMosaicEvent){0};
    for(int i=0;i<TS_MOSAIC_EVENTS;++i){m->voices[i].active=0;m->voices[i].attack=0;}
    m->audition_voice.active=0;
    m->last_output=m->transition_from=(TsStereoFrame){0};m->transition_remaining=0;
    memset(&m->route_handoff,0,sizeof(m->route_handoff));
    ts_mosaic_seek(m,position);m->schedule.valid=0;
}
static void gallery_diagnostic_begin(TsMosaicGallery *g,double requested)
{
    if(!g->diagnostic_enabled || g->outgoing<0 || g->fade_length<=0)return;
    g->diagnostic_active=-1;
    if(g->diagnostic_count>=TS_GALLERY_DIAGNOSTIC_TRANSITIONS){++g->diagnostic_overflow;return;}
    int i=(int)g->diagnostic_count++;g->diagnostic_active=i;
    TsMosaic *from=ts_gallery_outgoing(g),*to=ts_gallery_active(g);
    g->diagnostic[i]=(TsGalleryDiagnosticTransition){
        .serial=++g->diagnostic_serial,.from_id=g->canvas[g->outgoing].id,.to_id=g->canvas[g->active].id,
        .from=g->outgoing,.to=g->active,.requested_fade=requested,.effective_fade=g->fade_length,
        .from_start=from?from->time:0,.to_start=to?to->time:0};
}
static void gallery_park(TsMosaicGallery *g)
{
    TsMosaic *old=ts_gallery_outgoing(g);if(!old)return;
    if(g->diagnostic_enabled && g->diagnostic_active>=0 &&
       (unsigned)g->diagnostic_active<g->diagnostic_count) {
        TsGalleryDiagnosticTransition *d=&g->diagnostic[g->diagnostic_active];
        d->from_end=old->time;d->to_end=ts_gallery_active(g)->time;d->retired=1;
        d->completed=g->sequence_fade?old->time+1e-10>=g->player.fade_end:
            g->fade_position+1e-12>=g->fade_length;
        g->diagnostic_active=-1;
    }
    old->playing=0;old->live_paused=1;old->live_pause_gain=0;old->section_transport=0;
    if(!g->spare_active)g->canvas[g->outgoing].parked=1;
    gallery_spare_release(g);g->outgoing=-1;g->sequence_fade=0;
}
static int gallery_form_valid(const TsGalleryForm *);
static int gallery_form_clock(const TsMosaicGallery *,const TsGallerySequence *,TsGalleryTiming *,char *,size_t);
#include "ts_gallery_sequence.inc"
#include "ts_gallery_sets.inc"
#include "ts_gallery_form.inc"
int ts_gallery_switch(TsMosaicGallery *g,int i,char *e,size_t n)
{
    if(!g || i<0 || i>=g->count)return gallery_error(e,n,"CANVAS IS NOT AVAILABLE");
    if(g->outgoing>=0)return gallery_error(e,n,"WAIT FOR THE CURRENT CROSSFADE");
    if(i==g->active)return 1;
    if(g->player.running)return gallery_error(e,n,"STOP THE SEQUENCER BEFORE MANUAL CANVAS ENTRY");
    TsMosaicCanvas *to=&g->canvas[i],*from=&g->canvas[g->active];
    if(to->entry<TS_GALLERY_START || to->entry>TS_GALLERY_MARKER || !isfinite(g->fade_seconds) || g->fade_seconds<0 || g->fade_seconds>30)
        return gallery_error(e,n,"INVALID ENTRY OR CROSSFADE SETTING");
    double start=0;
    if(to->entry==TS_GALLERY_MARKER) {
        if(to->marker<0 || to->marker>=TS_MOSAIC_MARKERS || !to->scene->markers[to->marker].stored)
            return gallery_error(e,n,"CHOOSE A STORED MARKER ON THE DESTINATION CANVAS");
        start=to->scene->markers[to->marker].time;
    }
    int playing=from->scene->playing;
    from->paused=from->scene->live_paused;from->parked=0;
    if(to->entry!=TS_GALLERY_RESUME){gallery_restart(to->scene,start);if(to->entry==TS_GALLERY_MARKER)to->scene->marker_active=to->marker+1;}
    else if(to->parked) {
        to->scene->live_paused=to->paused;to->scene->live_pause_gain=0;
        to->scene->schedule.valid=0;
    }
    to->parked=0;to->scene->playing=playing;
    g->outgoing=g->active;g->active=i;g->fade_position=0;g->fade_length=g->fade_seconds;
    gallery_diagnostic_begin(g,g->fade_seconds);
    int audible=from->scene->playing || to->scene->playing || from->scene->audition_id ||
        (ts_mosaic_live_count(from->scene) && !from->paused) ||
        (ts_mosaic_live_count(to->scene) && !to->scene->live_paused);
    if(!g->fade_length || !audible)gallery_park(g);
    return 1;
}
void ts_gallery_begin_block(TsMosaicGallery *g,unsigned frames)
{
    if(g){g->block_frames=frames;gallery_sequence_refresh(g);}
    ts_mosaic_begin_block(ts_gallery_active(g),frames);
    ts_mosaic_begin_block(ts_gallery_outgoing(g),frames);
}
void ts_gallery_clock(TsMosaicGallery *g,int enabled,int running,double quarter,double phase)
{
    ts_mosaic_live_clock(ts_gallery_active(g),enabled,running,quarter,phase);
    ts_mosaic_live_clock(ts_gallery_outgoing(g),enabled,running,quarter,phase);
}
TsStereoFrame ts_gallery_read(TsMosaicGallery *g,int rate,TsSourceRouteMix *routes)
{
    ts_gallery_sequence_tick(g,rate);
    if(g && g->block_frames)--g->block_frames;
    TsMosaic *m=ts_gallery_active(g),*old=ts_gallery_outgoing(g);
    if(!old)return ts_mosaic_read_routed(m,rate,routes);
    if(rate<=0)return (TsStereoFrame){0};
    if(g->diagnostic_enabled && g->diagnostic_active>=0 &&
       (unsigned)g->diagnostic_active<g->diagnostic_count) {
        TsGalleryDiagnosticTransition *d=&g->diagnostic[g->diagnostic_active];
        ++d->dual_frames;
        if(m->playing && old->playing)++d->progress_frames;
    }
    /* Constant-sum fade: identical canvases retain their level. Every route,
       send and reference tap receives the same gain; only two engines render. */
    float t=(float)fmax(0,fmin(1,g->fade_position/g->fade_length));
    if(g->sequence_fade && g->player.fade_end>g->player.fade_start)
        t=(float)fmax(0,fmin(1,(old->time-g->player.fade_start)/(g->player.fade_end-g->player.fade_start)));
    float incoming=t,outgoing=1-t;
    if(g->sequence_fade && g->fade_curve==TS_GALLERY_FADE_SMOOTH){incoming=t*t*(3-2*t);outgoing=1-incoming;}
    if(g->sequence_fade && g->fade_curve==TS_GALLERY_FADE_POWER){incoming=sinf(t*1.57079632679f);outgoing=cosf(t*1.57079632679f);}
    /* Weight each completed scene mix once, after its handoff. This avoids
       two full temporary buses and two unity-gain accumulation passes per
       frame. Even the zero-gain endpoint still renders/advances both scenes. */
    TsStereoFrame x=ts_mosaic_read_routed_gain(m,rate,routes,incoming);
    TsStereoFrame y=ts_mosaic_read_routed_gain(old,rate,routes,outgoing);
    if(!g->player.running || !g->player.paused)g->fade_position+=1./rate;
    if(g->sequence_fade?old->time+1e-10>=g->player.fade_end:g->fade_position+1e-12>=g->fade_length)gallery_park(g);
    return ts_stereo_frame_sanitize((TsStereoFrame){x.l*incoming+y.l*outgoing,x.r*incoming+y.r*outgoing});
}
void ts_gallery_rebind_root(TsMosaicGallery *g,TsMosaic *root)
{
    if(!g)return;
    for(int i=0;i<g->count;++i)if(g->canvas[i].scene==g->root)g->canvas[i].scene=root;
    g->root=root;
}
static void gallery_hash_data(uint64_t *h,const void *p,size_t n)
{const unsigned char *b=p;for(size_t i=0;i<n;++i){*h^=b[i];*h*=1099511628211ull;}}
uint64_t ts_gallery_hash(const TsMosaicGallery *g)
{
    if(!g)return ts_mosaic_hash(NULL);
    uint64_t h=1469598103934665603ull;
    gallery_hash_data(&h,&g->count,sizeof(g->count));gallery_hash_data(&h,&g->active,sizeof(g->active));
    gallery_hash_data(&h,&g->next_id,sizeof(g->next_id));gallery_hash_data(&h,&g->fade_seconds,sizeof(g->fade_seconds));
    gallery_hash_data(&h,&g->set_count,sizeof(g->set_count));
    gallery_hash_data(&h,&g->set_index,sizeof(g->set_index));
    for(int k=0;k<g->set_count;++k) {
        const TsGallerySequence *plan=ts_gallery_set_plan(g,k);
        gallery_hash_data(&h,g->sets[k].name,strlen(g->sets[k].name)+1);
        if(plan->form.mode){
            const TsGalleryForm *f=&plan->form;
#define HASH_FORM(field) gallery_hash_data(&h,&f->field,sizeof(f->field))
            HASH_FORM(mode);HASH_FORM(seed);HASH_FORM(min_cards);HASH_FORM(max_cards);
            HASH_FORM(min_chance);HASH_FORM(max_chance);HASH_FORM(density);HASH_FORM(recurrence);
#undef HASH_FORM
        }
        gallery_hash_data(&h,&plan->length,sizeof(int));gallery_hash_data(&h,&plan->loop,sizeof(int));
        gallery_hash_data(&h,&plan->first,sizeof(int));gallery_hash_data(&h,&plan->last,sizeof(int));
        for(int i=0;i<plan->length && i<TS_GALLERY_SEQUENCE_STEPS;++i) {
            const TsGalleryStep *s=&plan->step[i];
#define HASH_STEP(field) gallery_hash_data(&h,&s->field,sizeof(s->field))
            HASH_STEP(canvas_id);HASH_STEP(in_marker);HASH_STEP(out_marker);HASH_STEP(in_seconds);HASH_STEP(out_seconds);
            HASH_STEP(fade_seconds);HASH_STEP(repeats);HASH_STEP(curve);
            if(plan->form.mode){HASH_STEP(role);HASH_STEP(returned);}
#undef HASH_STEP
        }
    }
    for(int i=0;i<g->count;++i) {
        const TsMosaicCanvas *c=&g->canvas[i];uint64_t scene=ts_mosaic_hash(c->scene);
        gallery_hash_data(&h,&scene,sizeof(scene));gallery_hash_data(&h,&c->id,sizeof(c->id));
        gallery_hash_data(&h,c->name,strlen(c->name)+1);gallery_hash_data(&h,&c->entry,sizeof(c->entry));
        gallery_hash_data(&h,&c->marker,sizeof(c->marker));
    }
    return h;
}
#include "ts_mosaic_gallery_storage.inc"
