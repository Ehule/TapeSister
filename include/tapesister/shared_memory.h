#ifndef TAPESISTER_SHARED_MEMORY_H
#define TAPESISTER_SHARED_MEMORY_H
#include <stdint.h>

/* Two sides of the same overlap, one on each placement. key identifies
   the decoded waveform independently of its instrument and sample tuning. */
typedef struct {
    uint64_t peer,key;
    uint32_t drums,bass,loop_ms;
} TsMemorySide;

typedef struct {
    TsMemorySide side;
    double progress,loop_start;
    int incoming;
} TsMemoryMix;

static inline float ts_memory_ramp(double x,double begin,double end)
{
    if(x<=begin)return 0;
    if(x>=end)return 1;
    float t=(float)((x-begin)/(end-begin));
    return t*t*(3-2*t);
}

/* Six equal phrases. Remove other sounds, expose the outgoing sample,
   layer percussion and pitched lanes, then pass the shared voice to B. */
static inline float ts_memory_gain(const TsMemoryMix *mix,uint64_t voice,int channel)
{
    if(!mix->side.key)return 1;
    double x=mix->progress;
    if(voice==mix->side.key){
        float pass=ts_memory_ramp(x,5./6.,1);
        return mix->incoming?pass:1-pass;
    }
    uint32_t bit=UINT32_C(1)<<channel;
    int drum=!!(mix->side.drums&bit),bass=!!(mix->side.bass&bit);
    double delay=.006*(channel%8);
    if(mix->incoming){
        double at=drum?.5:bass?.64:.73;
        return ts_memory_ramp(x,at+delay,at+delay+.14);
    }
    double at=drum?.14:bass?.07:0;
    /* Keep a quiet bed right up to the attack, including in songs
       with no active percussion or bass at this point. */
    return (1-.65f*ts_memory_ramp(x,at+delay,at+delay+.146))*
        (1-ts_memory_ramp(x,.305,1./3.));
}
#endif
