#ifndef TAPESISTER_SOURCE_ROUTE_TYPES_H
#define TAPESISTER_SOURCE_ROUTE_TYPES_H

#include <stdint.h>
#include "tapesister/audio_channels.h"
typedef struct {uint64_t tile;float source,send;} TsRouteActivity;

enum { TS_SOURCE_MAIN, TS_SOURCE_PAIR, TS_SOURCE_SPEAKER, TS_SOURCE_INHERIT };
enum { TS_SOURCE_SPEAKERS = 16 };
/* matrix_enabled is serialized. BUS_AND_SENDS keeps the normal dry source
   bus and adds explicit destinations to the same voice. */
enum { TS_ROUTE_DEFAULT, TS_ROUTE_MATRIX, TS_ROUTE_BUS_AND_SENDS };
enum { TS_SEND_PRISM, TS_SEND_PEDALBOARD, TS_SEND_FALLOUT, TS_SOURCE_SENDS };
enum { TS_MATRIX_LEGACY_DESTINATIONS = 15, TS_MATRIX_SHARED_DESTINATIONS = 17,
       TS_MATRIX_EFFECT_CAPACITY = 16, TS_MATRIX_INSTANCE_DESTINATIONS = 49,
       TS_MATRIX_AMBISONICS = 49, TS_MATRIX_SPEAKER_BASE = 50,
       TS_MATRIX_PRE_IO_DESTINATIONS = 66,
       TS_MATRIX_EXTRA_OUTPUT_BASE = 66,
       TS_MATRIX_DESTINATIONS = TS_MATRIX_EXTRA_OUTPUT_BASE+TS_AUDIO_PAIR_CAPACITY-8, TS_SOURCE_GRAPH_OFFSET=24,
       TS_SOURCE_COEFFICIENTS = TS_SOURCE_GRAPH_OFFSET + TS_MATRIX_DESTINATIONS*2 };
static inline int ts_source_route_extended(const int32_t *g)
{for(int d=TS_MATRIX_PRE_IO_DESTINATIONS;d<TS_MATRIX_DESTINATIONS;++d)if(g[d])return 1;return 0;}

/* A shared, immutable set of sends. A source contributes one stereo
   frame regardless of the number of destinations in its set. */
typedef struct {uint32_t id;int gain,key;} TsSourceFxSend;
typedef struct TsSourceFxSends {
    struct TsSourceFxSends *next;
    unsigned count;
    TsSourceFxSend send[];
} TsSourceFxSends;

/* Zero is the legacy Main route. Width is an offset from the original 100%.
   Speaker numbers are logical array positions, never hardware channel IDs. */
typedef struct {
    int32_t mode, speaker, second, pan, width;
    /* Opt-in parallel mix. A zero-initialized/legacy route remains unchanged.
       Sends tap the source before clean level, pan and width. */
    int32_t mix_enabled, clean_level, send_level[TS_SOURCE_SENDS];
    /* Explicit matrix route; zero keeps the historical route. Gain in 0.1%,
       0 = disconnected, 1000 = unity, 2000 = +6 dB. Pan/width apply to the row. */
    int32_t matrix_enabled, matrix_gain[TS_MATRIX_DESTINATIONS];
    const TsSourceFxSends *fx;
} TsSourceRoute;
int ts_source_fx_set(TsSourceRoute *,uint32_t,int,int);
int ts_source_fx_gain(const TsSourceRoute *,uint32_t,int);
int ts_source_fx_load(TsSourceRoute *,const TsSourceFxSend *,unsigned);


/* Audio-owned state. Coefficients are prepared only on an actual edit and
   interpolated for 5 ms. Main's settled path is an identity operation. */
typedef struct {
    TsSourceRoute route;
    float main, target_main;
    float main_matrix[4], target_main_matrix[4];
    float matrix[TS_SOURCE_COEFFICIENTS][2], target[TS_SOURCE_COEFFICIENTS][2];
    unsigned remaining, rate;
    unsigned mask; /* Physical speaker outputs only. */
    uint64_t graph_mask, graph_mask_high, graph_mask_top;
    unsigned send_mask; /* Compiled destinations, also valid for silent input. */
    unsigned active_count;
    uint16_t active[TS_SOURCE_COEFFICIENTS]; /* Compiled sparse coefficient indices. */
    int ready;
    /* Audio accumulates signal peaks; the matrix UI consumes under exclusion. */
    float activity_source, activity_send;
} TsSourceRouteVoice;

#endif
