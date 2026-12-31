#ifndef TAPESISTER_ORBIT_H
#define TAPESISTER_ORBIT_H
#include "tapesister/sample.h"
#include <stdio.h>

enum { TS_ORB_HALL, TS_ORB_ROOM, TS_ORB_PLATE, TS_ORB_SPRING, TS_ORB_DUAL,
       TS_ORB_REVERSE, TS_ORB_ECHO, TS_ORB_BLACK, TS_ORB_MANGLED,
       TS_ORB_TREMOLO, TS_ORB_DYNA, TS_ORB_SHIMMER, TS_ORB_COUNT };
enum { TS_ORB_NORMAL, TS_ORB_INFINITE, TS_ORB_FREEZE, TS_ORB_FREEZE_A };
enum { TS_ORBIT_PRESETS=100, TS_ORBIT_KNOBS=12 };
typedef struct {
    const char *name;
    unsigned algorithm, bpm, clock_mask, hold;
    float value[TS_ORBIT_KNOBS];
} TsOrbitPreset;

/* Knob zero uses the ordinary Matrix mix. DualVerb has two extra controls. */
typedef struct {
    float a[TS_ORBIT_KNOBS-1], b[TS_ORBIT_KNOBS], morph;
    uint8_t preset, hold, sync, stereo;
} TsOrbitControls;
typedef struct TsOrbit TsOrbit;
const TsOrbitPreset *ts_orbit_preset(unsigned number);
const char *ts_orbit_name(unsigned algorithm);
unsigned ts_orbit_count(unsigned algorithm);
const char *ts_orbit_label(unsigned algorithm,unsigned knob);
void ts_orbit_format(char *out,size_t len,unsigned algorithm,unsigned knob,float v);
float ts_orbit_units(unsigned algorithm,unsigned knob,float v);
int ts_orbit_load(TsOrbitControls *p,float *mix,unsigned number);
int ts_orbit_valid(const TsOrbitControls *p);
int ts_orbit_write(FILE *file,const char *key,const TsOrbitControls *p);
int ts_orbit_read(TsOrbitControls *p,const char *text);
TsOrbit *ts_orbit_new(unsigned rate);
size_t ts_orbit_bytes(const TsOrbit *o);
void ts_orbit_free(TsOrbit *o);
void ts_orbit_set(TsOrbit *o,const TsOrbitControls *p);
void ts_orbit_clock(TsOrbit *o,double quarter);
TsStereoFrame ts_orbit_process(TsOrbit *o,TsStereoFrame input);
#endif
