#ifndef TS_MARKET_AUDIO_H
#define TS_MARKET_AUDIO_H
#include <SDL2/SDL.h>
/* Each delay fits 85 ms at the maximum internal room rate of 24 kHz. */
enum { MARKET_LINE=2048, MARKET_TILES=6, MARKET_CHUNK=128 };
typedef struct {
    float roof,lane,market,wet,sin_yaw,cos_yaw,bounce[4];
    float inside,decay,damping,send,early;
} MarketResponse;
typedef struct {
    MarketResponse now,target;
    unsigned rate,stride,phase,write,ceiling,slap;
    unsigned tap[5],last[5],next[5],cursor[4],length[4];
    float hz,sum,attack,release,rolloff,bass,blend,tone[4],output[3],delta[3];
    float history[MARKET_LINE],line[4][MARKET_LINE];
} MarketRoom;
typedef struct {
    double position,age;
    unsigned index,cue,audition;
    int master,monitor,playing,mute,tour,solo;
    float left,right,old[2];
    unsigned change;
    float blend,duck,warm[2],high[2],chunk[MARKET_CHUNK][2];
} ScorePlayer;
typedef struct {
    unsigned random,strike,step;
    int active;
    double phase[9];
    float target[3][4],current[3][4],low[3],ring[3],body[3];
    float flute,brass,furnace,to_flute,to_brass,to_furnace;
    float rain,rain_target,drip[2],tail,delay,air,bass,roll,crack,wind;
} WeatherAudio;
/* One state per output callback. No references into the SDL window. */
typedef struct {
    float target[3][4], current[3][4], low[3];
    float filter, route, to_array, kick, snare, hat, bell[3], noise_low;
    double beat, phase[14];
    unsigned rate, step, random, live;
    unsigned knock_id,knock_left,knock_random;
    float knock_level,knock_low;
    MarketRoom room;
    ScorePlayer score;
    WeatherAudio sky;
    /* The audio thread only owns its local chunk, never a bank pointer. */
    struct {
        float target[4],current[4],low,pcm[MARKET_CHUNK];
    } tiles[MARKET_TILES];
    unsigned cursor,playing,version;
    double elapsed;
} MarketAudio;
typedef struct { float left,right,field[3]; } MarketFrame;
int market_audio_begin(MarketAudio *s,unsigned rate,int canvas);
MarketFrame market_audio_frame(MarketAudio *s);
void market_audio_callback(void *state,Uint8 *out,int bytes);
#endif
