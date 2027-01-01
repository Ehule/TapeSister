enum { QUAY_TRACKS=5, QUAY_FOUR=7, QUAY_SOURCES=8, QUAY_RATE=24000, QUAY_N=48*QUAY_RATE };
typedef struct {
    float l[QUAY_SOURCES],r[QUAY_SOURCES],cut[QUAY_SOURCES],width[QUAY_TRACKS];
    unsigned ink;
    int active,ring,press,notch,storm;
    float wet,delay[2];
} QuayMix;
typedef struct {
    QuayMix now,to;
    unsigned frame,frac,rate,serial;
    int pos,enable;
    unsigned wave;
    float strike;
    double phase[2];
    unsigned cursor;
    float reflections[8192];
    float duck,gate,lp[QUAY_SOURCES],buf[QUAY_TRACKS][MARKET_CHUNK][2];
} QuayAudio;
