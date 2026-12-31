#ifndef TAPESISTER_DJ_H
#define TAPESISTER_DJ_H
#define DJ_MAX_SONGS 64
#include "tapesister/mosaic.h"
#include <stdlib.h>

/* A deck is a view onto the real placement. No event pointer survives
   an input or draw call, including after Undo or a Gallery change. */
typedef struct {
    TsMosaicEvent *song[TS_MOSAIC_EVENTS];
    int count,index;
} TsDjList;

static int ts_dj_compare(const void *l,const void *r)
{
    const TsMosaicEvent *a=*(TsMosaicEvent *const*)l,*b=*(TsMosaicEvent *const*)r;
    if(a->start!=b->start)return a->start<b->start?-1:1;
    return (a->id>b->id)-(a->id<b->id);
}
static inline void ts_dj_list(TsDjList *list,TsMosaic *m,int index,double at)
{
    list->count=list->index=0;
    for(int i=0;i<TS_MOSAIC_EVENTS;++i){
        TsMosaicEvent *e=&m->events[i];
        if(e->id && e->source->pattern && e->source->pattern->mode==TS_CARD_SONG)
            list->song[list->count++]=e;
    }
    qsort(list->song,(size_t)list->count,sizeof(*list->song),ts_dj_compare);
    if(index>=0 && index<list->count)list->index=index;
    else while(list->index+1<list->count){
        TsMosaicEvent *a=list->song[list->index];
        if(at<a->start+a->duration)break;
        ++list->index;
    }
}
#endif
