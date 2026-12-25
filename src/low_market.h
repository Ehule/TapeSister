#ifndef TS_LOW_MARKET_H
#define TS_LOW_MARKET_H
#include <SDL2/SDL.h>
#include "market_audio.h"
typedef struct {
    const float *data;
    size_t frames;
    unsigned channels,rate;
} MarketClip;
typedef int (*MarketProvider)(void *owner,MarketClip *clips,int limit);
int market_open_with_materials(MarketProvider provider,void *owner);
int market_open(void);
int market_open_standalone(void);
void market_close(void);
int market_event(const SDL_Event *event);
unsigned market_service(unsigned interval);
int market_active(void);
#endif
