#ifndef TS_LOW_MARKET_H
#define TS_LOW_MARKET_H
#include <SDL2/SDL.h>
int market_open(void);
void market_close(void);
int market_event(const SDL_Event *event);
unsigned market_service(unsigned interval);
int market_active(void);
#endif
