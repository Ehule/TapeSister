#ifndef TAPESISTER_FERRITE_H
#define TAPESISTER_FERRITE_H
#include <stdio.h>

enum { TS_FERRITE_BANDS=8, TS_FERRITE_FIELDS=8, TS_FERRITE_OG=0, TS_FERRITE_EXPERIMENTAL=1 };
enum { TS_FE_OG_FREQ, TS_FE_OG_GAIN, TS_FE_BOOST_FREQ, TS_FE_BOOST_GAIN, TS_FE_BOOST_Q,
       TS_FE_CUT_FREQ, TS_FE_CUT_GAIN, TS_FE_CUT_Q };
/* Value-owned, with independent mode settings and retained right bank. Linked
   stereo reads the left bank for both sides, never copies or sums audio. */
typedef struct {
    int initialized, mode, dual;
    float drive[2];
    float value[2][TS_FERRITE_BANDS][TS_FERRITE_FIELDS];
    unsigned bypass_bands[2][2]; /* [mode][side], eight bits; zero = all engaged. */
    int bypass; /* Local audition bypass, independent of host routing. */
} TsFerriteControls;
typedef struct {
    float current[5], target[5], step[5], z1,z2;
    unsigned remaining;
    int flat;
} TsFerriteSection;
typedef struct {
    TsFerriteSection filter[2][2*TS_FERRITE_BANDS];
    TsFerriteControls cached;
    unsigned rate, countdown;
    float mix,gain,gain_target,gain_db,drive[2],smooth;
    float master_wet,band_wet[2][TS_FERRITE_BANDS],bypass_step;
} TsFerrite;
void ts_ferrite_default(TsFerriteControls *c);
int ts_ferrite_valid(const TsFerriteControls *c);
int ts_ferrite_band_bypassed(const TsFerriteControls *c,int side,int band);
float ts_ferrite_value(int band,int field,float normalized);
void ts_ferrite_label(char *s,size_t size,int band,int field,float normalized);
int ts_ferrite_write(FILE *f,const char *key,const TsFerriteControls *c);
int ts_ferrite_read(TsFerriteControls *c,const char *value);
void ts_ferrite_init(TsFerrite *f,unsigned rate);
/* Process two independent samples in place. No allocation, locks or latency.
   dry is the direct-path fraction, for the Sister send subtraction. */
void ts_ferrite_process(TsFerrite *f,const TsFerriteControls *c,float *l,float *r,
                        float mix,float gain_db,float gate,float *dry);
float ts_ferrite_response_db(const TsFerriteControls *c,int side,unsigned rate,float hz);
/* Log-spaced linear response. Optional positive/negative section sums use
   the actual digital coefficients, not a curve fitted to UI controls. */
void ts_ferrite_response_plot(const TsFerriteControls *c,int side,unsigned rate,float lo,float hi,
                              float *total,float *boost,float *cut,unsigned count);
#endif
