#ifndef TS_MARKET_AUDIO_H
#define TS_MARKET_AUDIO_H
#include <SDL2/SDL.h>
/* One state per output callback. No references into the SDL window. */
typedef struct {
    float target[3][4], current[3][4], low[3];
    float filter, route, to_array, kick, snare, hat, bell[3], noise_low;
    double beat, phase[14];
    unsigned rate, step, random, live;
} MarketAudio;
typedef struct { float left,right,field[3]; } MarketFrame;
int market_audio_begin(MarketAudio *s,unsigned rate,int canvas);
MarketFrame market_audio_frame(MarketAudio *s);
void market_audio_callback(void *state,Uint8 *out,int bytes);
#endif
