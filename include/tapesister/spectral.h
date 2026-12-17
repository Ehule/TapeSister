#ifndef TS_SPECTRAL_H
#define TS_SPECTRAL_H
#include <stdint.h>

enum { TS_SP_W=48, TS_SP_H=24, TS_SP_N=TS_SP_W*TS_SP_H, TS_SP_VOICES=12,
       TS_SP_PADS=12, TS_SP_DETAIL=6, TS_SP_PHOTO_W=384, TS_SP_PHOTO_H=216,
       TS_SP_PIXELS=TS_SP_PHOTO_W*TS_SP_PHOTO_H };
enum { TS_SP_NORMAL, TS_SP_SCREEN, TS_SP_MULTIPLY, TS_SP_OVERLAY,
       TS_SP_DARKEN, TS_SP_LIGHTEN, TS_SP_DIFFERENCE, TS_SP_BLENDS };
enum { TS_SP_HARMONIC, TS_SP_FREE, TS_SP_OFF };
enum { TS_SP_SCALES=7, TS_SP_CUSTOM=7 };
typedef struct {
    uint32_t seed;
    unsigned mask; /* Absolute pitch classes: bit zero is C. */
    int root, scale, blend, fm, mix, projector, volume, seconds, automatic;
    int drone, detail;
} TsSpectralRecipe;

/* UI-owned RGB pixels. Only the prepared spectrum crosses the audio lock. */
typedef struct {
    int width,height;
    uint32_t rgb[TS_SP_PIXELS];
} TsSpectralPhoto;
typedef struct {
    int rows,photo_rows;
    uint8_t photo[TS_SP_W*TS_SP_PHOTO_H];
    uint8_t grid[TS_SP_N], base[TS_SP_W], fine[TS_SP_W*TS_SP_PHOTO_H];
} TsSpectralField;

typedef struct {
    float phase, mod, ratio, hz, gain, target, depth, index, color, target_color;
    int note, held;
} TsSpectralVoice;

typedef struct {
    TsSpectralRecipe recipe;
    TsSpectralField field;
    int running, release, reverse, frames_left, alt[2];
    uint32_t random, cycles;
    float row, rms, brightness, wait[2], dc[2], previous;
    float power, difference;
    int samples;
    TsSpectralVoice voice[TS_SP_VOICES];
} TsSpectral;

typedef struct {
    TsSpectral pad[TS_SP_PADS];
    unsigned playing, sounding;
    float gain, target;
} TsSpectralMixer;
void ts_spectral_mix(TsSpectralMixer *m,int rate,float *l,float *r);
void ts_spectral_play(TsSpectralMixer *m,unsigned playing);
void ts_spectral_dimensions(int detail,int *width,int *height);
void ts_spectral_prepare(TsSpectralField *f,const TsSpectralRecipe *p,
                         const TsSpectralPhoto *input,TsSpectralPhoto *view);
void ts_spectral_attach(TsSpectral *s,const TsSpectralRecipe *p,const TsSpectralField *f);
TsSpectralRecipe ts_spectral_default(void);
int ts_spectral_valid(const TsSpectralRecipe *p);
unsigned ts_spectral_mask(int root,int scale);
int ts_spectral_anchor(const TsSpectralRecipe *p);
uint8_t ts_spectral_blend(int mode,uint8_t base,uint8_t image,int amount);
void ts_spectral_configure(TsSpectral *s,const TsSpectralRecipe *p,const uint8_t *frame);
void ts_spectral_run(TsSpectral *s,int on);
void ts_spectral_sample(TsSpectral *s,int rate,float *l,float *r);
#endif
