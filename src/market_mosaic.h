#ifndef TS_MARKET_MOSAIC_H
#define TS_MARKET_MOSAIC_H
#include "low_market.h"
#include "tapesister/mosaic.h"

/* Called synchronously on the editor thread. Read the active page at the
   time of the request. Immutable sample memory is borrowed only for this
   conversion, never passed to a worker or stored in the city. */
static int market_clips_from_mosaic(void *context,MarketClip *clips,int limit)
{
    const TsMosaic *m=*(TsMosaic **)context;
    if(!m)return 0;
    int count=0;
    for(int i=0;i<TS_MOSAIC_EVENTS && count<limit;i++){
        const TsMosaicEvent *e=&m->events[i];
        if(!e->id || !e->source || e->source->pattern || e->source->video_path[0])continue;
        const TsSample *s=&e->source->sample;
        if(!s->data || s->channels<1 || s->channels>2 || e->first>=s->frames)continue;
        size_t end=e->last>e->first && e->last<s->frames?e->last:s->frames;
        const float *data=s->data+e->first*s->channels;
        int duplicate=0;
        for(int k=0;k<count;k++)
            if(clips[k].data==data && clips[k].frames==end-e->first)duplicate=1;
        if(!duplicate)clips[count++]=(MarketClip){data,end-e->first,s->channels,s->sample_rate};
    }
    return count;
}
#endif
