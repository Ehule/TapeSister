#include "tapesister/reaper_preview_mosaic.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const char *leaf(const char *p)
{
    const char *b=p;
    for(;*p;++p)if(*p=='/' || *p=='\\')b=p+1;
    return b;
}

TsMosaic *ts_rpp_preview_scene(const TsRppPreview *p,int partial,char *error,size_t size)
{
    if(!p || !p->card_count || p->card_count>TS_MOSAIC_EVENTS || p->asset_count>TS_MOSAIC_EVENTS ||
        p->ready+p->unavailable!=p->card_count || (!partial && p->unavailable)) {
        if(error && size)snprintf(error,size,"Preview incomplete; confirm unavailable cards first");
        return NULL;
    }
    TsMosaic *m=ts_mosaic_create();
    if(!m){if(error && size)snprintf(error,size,"Not enough memory for Mosaic");return NULL;}
    m->auto_space=0;
    TsMosaicSource *sources[TS_MOSAIC_EVENTS]={0},*silent=NULL;
    unsigned tracks[TS_MOSAIC_EVENTS]={0},lane[TS_MOSAIC_EVENTS]={0};
    double ends[TS_MOSAIC_EVENTS]={0},left[TS_MOSAIC_EVENTS]={0};
    size_t lanes=0;
    /* The parser emits tracks in order. Allocate extra columns only when
       items overlap on a track; the track colour is identical in each. */
    for(size_t j=0;j<p->card_count;++j) {
        const TsRppPreviewCard *c=&p->cards[j];const TsRppItem *i=&c->item;
        if(!isfinite(i->position) || i->position<0 || i->position>86400 ||
           !isfinite(i->length) || i->length<=0 || i->length>86400)goto failed;
        size_t k=0;
        while(k<lanes && (tracks[k]!=i->track || ends[k]>i->position))++k;
        if(k==lanes){tracks[k]=i->track;++lanes;}
        /* Parser order within a track need not be chronological. Using the
           maximum occupied end may create extra columns, never hide a card. */
        ends[k]=i->position+i->length;lane[j]=(unsigned)k;
    }
    for(size_t k=0;k<lanes;++k)left[k]=94.0*k;
    for(size_t j=0;j<p->card_count;++j) {
        const TsRppPreviewCard *c=&p->cards[j];const TsRppItem *i=&c->item;
        TsMosaicSource *source=NULL;
        const char *name=i->name[0]?i->name:leaf(i->path);
        if(c->status==TS_RPP_READY) {
            if(c->asset>=p->asset_count)goto failed;
            const TsRppPreviewAsset *a=&p->assets[c->asset];
            if(!a->audio.data || a->audio.channels<1 || a->audio.channels>2 ||
                c->first>=c->last || c->last>a->audio.frames)goto failed;
            if(!sources[c->asset]) {
                TsSample sample={0};
                sample.data=a->audio.data;sample.frames=a->audio.frames;
                sample.channels=(uint8_t)a->audio.channels;sample.sample_rate=a->audio.rate;
                snprintf(sample.name,sizeof(sample.name),"%.127s",leaf(a->ref.original));
                sources[c->asset]=a->foa.data?ts_mosaic_source_foa(m,&sample,&a->foa,error,size):ts_mosaic_source(m,&sample,error,size);
            }
            source=sources[c->asset];
        } else {
            if(!partial)goto failed;
            if(!silent) {
                float zero[2]={0};TsSample sample={0};sample.data=zero;
                sample.frames=2;sample.channels=1;sample.sample_rate=48000;
                snprintf(sample.name,sizeof(sample.name),"Unavailable preview audio");
                silent=ts_mosaic_source(m,&sample,error,size);
            }
            source=silent;
        }
        if(!source)goto failed;
        TsMosaicEvent *event=ts_mosaic_add(m,source,i->position,left[lane[j]]);
        if(!event)goto failed;
        event->duration=i->length;event->color=c->color;
        event->fade_in=isfinite(c->fade_in)?fmax(0,fmin(86400,c->fade_in)):0;
        event->fade_out=isfinite(c->fade_out)?fmax(0,fmin(86400,c->fade_out)):0;
        if(c->status==TS_RPP_READY) {
            event->first=c->first;event->last=c->last;event->looping=c->looping;
            event->gain=(float)c->gain;event->pan=(float)i->pan;event->muted=!!i->mute;
            snprintf(event->name,sizeof(event->name),source->foa.data?"[FOA] %.57s":"%.63s",name);
        } else {
            event->looping=0;event->muted=1;event->gain=0;
            const char *reason=ts_rpp_preview_status(c->status);
            if(c->asset<p->asset_count && p->assets[c->asset].status==c->status &&
               p->assets[c->asset].detail)reason=p->assets[c->asset].detail;
            snprintf(event->name,sizeof(event->name),"[%.30s] %.29s",reason,name);
        }
    }
    return m;
failed:
    if(error && size)snprintf(error,size,"Could not stage a valid Mosaic preview");
    ts_mosaic_free(m);return NULL;
}
