#ifndef TAPESISTER_EQ_TYPES_H
#define TAPESISTER_EQ_TYPES_H
#define TS_MASTER_EQ_BANDS 5
#define TS_MASTER_EQ_MIN_HZ 20.0f
#define TS_MASTER_EQ_MAX_HZ 20000.0f
#define TS_MASTER_EQ_MIN_Q .3f
#define TS_MASTER_EQ_MAX_Q 8.0f

typedef enum { TS_EQ_BELL, TS_EQ_LOW_SHELF, TS_EQ_HIGH_SHELF,
    TS_EQ_HIGH_PASS, TS_EQ_LOW_PASS, TS_EQ_NOTCH, TS_EQ_TYPE_COUNT } TsEqType;
enum { TS_EQ_FIVE_BAND, TS_EQ_PROGRAM };
enum { TS_PROGRAM_LOW_BOOST, TS_PROGRAM_LOW_ATTEN, TS_PROGRAM_HIGH_BOOST,
    TS_PROGRAM_HIGH_ATTEN, TS_PROGRAM_LOW_FREQ, TS_PROGRAM_BANDWIDTH,
    TS_PROGRAM_HIGH_FREQ, TS_PROGRAM_ATTEN_FREQ, TS_PROGRAM_COUNT };
typedef struct { int enabled, type; float frequency, gain_db, q; } TsEqBand;
typedef struct {
    int enabled;
    TsEqBand band[TS_MASTER_EQ_BANDS];
    int solo_band; /* 0: all enabled bands; 1..5: only that band, retaining bypass states. */
    int mode;
    /* Front-panel dial positions (0..10) and zero-based frequency detents. */
    float program[TS_PROGRAM_COUNT];
} TsMasterEqControls;
#endif
