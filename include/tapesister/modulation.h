#ifndef TAPESISTER_MODULATION_H
#define TAPESISTER_MODULATION_H
#include <stdint.h>
#include <stdio.h>

/* Value-owned controls participate in the existing project/undo snapshots.
   Four lanes are initially visible; additional lanes use the same editor. */
enum { TS_MOD_LANES=16, TS_MOD_POINTS=64, TS_MOD_MAPS=64, TS_MOD_VISIBLE=4 };
enum { TS_MOD_LOOP, TS_MOD_ONESHOT };
enum { TS_MOD_FREE, TS_MOD_TEMPO };
enum { TS_MOD_A, TS_MOD_B, TS_MOD_C, TS_MOD_MIX, TS_MOD_GAIN,
       TS_MOD_ACT=5, TS_MOD_FILTER=16, TS_MOD_RATE=48, TS_MOD_MACRO=64, TS_MOD_MORPH=68, TS_MOD_ORBIT=34, TS_MOD_ORBIT_MORPH=45, TS_MOD_COMP=80,
       TS_MOD_PAIR=96, TS_MOD_PART_LEVEL=100, TS_MOD_PART_PAN=108, TS_MOD_PART_FADE=116,
       TS_MOD_SUNVOX=128, TS_MOD_FIELDS=256 };
typedef struct { float x,y; } TsModPoint;
typedef struct {
    char name[24];
    /* A read-only control tap survives reordering. */
    uint64_t read_patch;
    uint32_t read_id,read_child;
    uint8_t read_type,read_field;
    uint16_t read_initial;
    unsigned enabled,mode,timing,count;
    uint8_t driver,first_bin,last_bin;
    float manual;
    uint8_t restart; /* A restart affects only this lane. */
    uint8_t band; /* 0 plays points, 1..4 follows the key input. */
    uint8_t response; /* Independent band envelope, otherwise use the card controls. */
    float attack,release;
    float seconds,beats,smooth;
    unsigned unlinked;float frequency,cycles; /* Authored template cycles; seconds defines the visible window. */
    uint32_t seed;
    TsModPoint point[TS_MOD_POINTS];
    unsigned detail_count;TsModPoint detail[TS_MOD_POINTS];
} TsModLane;
typedef struct {
    uint32_t target,child; /* Stable Matrix and pedal identities, never row indices. */
    unsigned type,field,lane,enabled;
    float low,high;
    uint64_t patch; /* SunVox identity. Zero for host controls. */
    float initial;  /* Normalized factory baseline, captured off the audio thread. */
} TsModMap;
/* Four named snapshots of lanes 1..4. Excluded lanes keep their drivers. */
typedef struct {
    char title[4][16];
    float corner[4][4],x,y;
    uint8_t stored,excluded;
} TsModSurface;
typedef struct {
    unsigned initialized,count,map_count;float audio_amount;
    uint32_t retrigger; /* Live command serial; deliberately not serialized. */
    TsModLane lane[TS_MOD_LANES];
    TsModMap map[TS_MOD_MAPS];
    TsModSurface surface;
    uint32_t take[TS_MOD_LANES]; /* Transient restart for just the recorded lanes. */
} TsModControls;
typedef struct { double phase[TS_MOD_LANES]; uint32_t retrigger,take[TS_MOD_LANES]; } TsModState;
enum { TS_BANDS=4, TS_BAND_HISTORY=2250 };
typedef struct {
    float data[TS_MOD_LANES][TS_BAND_HISTORY];
    unsigned valid[TS_MOD_LANES];
    unsigned cursor, count;
    float interval;
} TsBandHistory;
float ts_mod_corner(const TsModSurface *s,unsigned corner,unsigned lane);
float ts_mod_blend(const TsModSurface *s,float x,float y,unsigned lane);
int ts_mod_capture(TsModLane *lane,const float *values,unsigned count,float seconds);
int ts_mod_keep_bands(TsModControls *controls,const TsBandHistory *history);
enum { TS_DRIVER_LANE, TS_DRIVER_FADER, TS_DRIVER_LIGHT, TS_DRIVER_CONTRAST, TS_DRIVER_CHANGE, TS_DRIVER_KNOB, TS_DRIVER_HITS, TS_DRIVER_CUES };
float ts_mod_image(const TsModLane *lane,const float *row,float *previous);
enum { TS_RESTART_FREE, TS_RESTART_KEY, TS_RESTART_HIT, TS_RESTART_CUE, TS_RESTART_HOME };
enum { TS_RHYTHM_EUCLID, TS_RHYTHM_WALK, TS_RHYTHM_HOLD };
int ts_mod_attractor(TsModControls *c,unsigned first,int rossler,uint32_t seed);
int ts_mod_rhythm(TsModLane *lane,unsigned kind,unsigned steps,unsigned hits,unsigned rotation,unsigned chance);
void ts_mod_default(TsModControls *c);
void ts_mod_curve_changed(TsModLane *lane);
void ts_mod_bake(TsModLane *lane);
void ts_mod_resize(TsModLane *lane,unsigned points);
void ts_mod_lane_default(TsModLane *lane,unsigned index);
int ts_mod_valid(const TsModControls *c);
float ts_mod_value(const TsModLane *lane,double phase);
void ts_mod_advance(TsModState *s,const TsModControls *c,unsigned frames,unsigned rate,double quarter);
void ts_mod_shape(TsModLane *lane,int shape,unsigned points); /* 0 sine, 1 triangle, 2 random, 3 square */
int ts_mod_write(FILE *f,const char *prefix,const TsModControls *c);
int ts_mod_read(TsModControls *c,const char *key,const char *value);
#endif
