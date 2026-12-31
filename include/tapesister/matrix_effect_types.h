#ifndef TAPESISTER_MATRIX_EFFECT_TYPES_H
#define TAPESISTER_MATRIX_EFFECT_TYPES_H
#include "tapesister/sister_post_fx.h"
#include "tapesister/compressor.h"
#include "tapesister/meta_fx.h"
#include "tapesister/sunvox_fx.h"
#include "tapesister/pedalboard.h"
#include "tapesister/modulation.h"
#include "tapesister/counterweight_patch.h"
#include "tapesister/negative_space.h"
#include "tapesister/orbit.h"

enum { TS_MATRIX_FX_COMPRESSOR=6, TS_MATRIX_FX_FILTER=7, TS_MATRIX_FX_DISPERSION=8, TS_MATRIX_FX_RESONATOR=9, TS_MATRIX_FX_META=10, TS_MATRIX_FX_SUNVOX=11, TS_MATRIX_FX_PEDALBOARD=12, TS_MATRIX_FX_MODULATOR=13, TS_MATRIX_FX_AUTOPAN=14, TS_MATRIX_FX_EQ=15, TS_MATRIX_FX_RECALL=16, TS_MATRIX_FX_FERRITE=17, TS_MATRIX_FX_SPECTRAL=18, TS_MATRIX_FX_COUNTERWEIGHT=19, TS_MATRIX_FX_ATTRACTION=20, TS_MATRIX_FX_NEGATIVE_SPACE=21, TS_MATRIX_FX_PARTIALS=22,
       TS_MATRIX_FX_CHORD_GRAIN, TS_MATRIX_FX_WAVESET, TS_MATRIX_FX_TILE_SCAN,
       TS_MATRIX_FX_BEAST, TS_MATRIX_FX_BEAUTY,
       TS_MATRIX_FX_RING, TS_MATRIX_FX_STRING, TS_MATRIX_FX_SHUTTLE, TS_MATRIX_FX_MORPH, TS_MATRIX_FX_BUFFER, TS_MATRIX_FX_HEAD,
       TS_MATRIX_FX_KAFKA, TS_MATRIX_FX_FLOP, TS_MATRIX_FX_CHORUS, TS_MATRIX_FX_DRIVE,
       TS_MATRIX_FX_CHEBY, TS_MATRIX_FX_LPG, TS_MATRIX_FX_BROWN, TS_MATRIX_FX_NOIZE,
       TS_MATRIX_FX_CRACKLE, TS_MATRIX_FX_DEGRADE, TS_MATRIX_FX_PRDELAY,
       TS_MATRIX_FX_SVF, TS_MATRIX_FX_LIMI,
       TS_MATRIX_FX_SOURCE, TS_MATRIX_FX_SCULPT, TS_MATRIX_FX_ROOM, TS_MATRIX_FX_READER, TS_MATRIX_FX_PAIRED, TS_MATRIX_FX_SPECTRA, TS_MATRIX_FX_FIELD, TS_MATRIX_FX_UTILITY, TS_MATRIX_FX_TESSA_SEND, TS_MATRIX_FX_ORBIT, TS_MATRIX_FX_TYPES };
static inline int ts_matrix_voice(int type)
{return type>=TS_MATRIX_FX_PARTIALS && type<TS_MATRIX_FX_TESSA_SEND;}
static inline int ts_matrix_terminal(int type)
{return type==TS_MATRIX_FX_RECALL || type==TS_MATRIX_FX_TESSA_SEND;}
const char *ts_matrix_voice_label(int type,unsigned field);
static inline int ts_matrix_has_key(int type)
{return type==TS_MATRIX_FX_FIELD || type==TS_MATRIX_FX_PAIRED || type==TS_MATRIX_FX_RING || type==TS_MATRIX_FX_MORPH || type==TS_MATRIX_FX_COMPRESSOR || type==TS_MATRIX_FX_MODULATOR || type==TS_MATRIX_FX_ATTRACTION || type==TS_MATRIX_FX_NEGATIVE_SPACE;}

enum { TS_ATTRACT_B, TS_ATTRACT_A, TS_ATTRACT_BOTH };
typedef struct {
    uint16_t base10,spread100; /* Study pair in tenths of Hz and hundredths of Hz. */
    uint8_t pair,pull,move,range,carve;
    int8_t interval; /* signed semitones from A to B */
} TsAttractionControls;
static inline float ts_attraction_range(int index)
{
    static const float hz[]={2,12,50,250,2000};
    return index>=0 && index<5?hz[index]:0;
}
static inline int ts_attraction_valid(const TsAttractionControls *v)
{
    return v->base10>=400 && v->base10<=8800 && v->spread100<=2000 &&
        v->pair<=1 && v->pull<=1 && v->move<=TS_ATTRACT_BOTH && v->range<5 &&
        v->carve<=100 && v->interval>=-12 && v->interval<=12;
}
static inline TsAttractionControls ts_attraction_default(void)
{
    TsAttractionControls v={1100,150,0,0,TS_ATTRACT_B,3,0,0};
    return v;
}
typedef struct {
    uint8_t custom,weight[8];
    int8_t pitch[8],pan[8];
    uint8_t fade[8];
    float pair[4]; /* Additive excitation of the eight oscillators, in pairs. */
} TsVoiceTuning;
static inline TsVoiceTuning ts_voice_tuning_default(int type)
{
    TsVoiceTuning choir={0,{100,100,100,100,100,100,100,100},{0,7,12,15,19,24,26,31},
                         {-80,80,-80,80,-80,80,-80,80},{50,50,50,50,50,50,50,50},{0}};
    TsVoiceTuning grain={0,{50,30,20,10,0,0,0,0},{0,7,12,-12,3,10,14,19},{0},{0},{0}};
    return type==TS_MATRIX_FX_PARTIALS?choir:grain;
}
/* ABC remain the first three playable parameters. Additional controls store
   their exact discrete step, so e.g. a reverse pitch survives a round trip. */
enum { K_VOL1, K_FB1, K_VOL2, K_FB2, K_RATE2, K_VOL3, K_RATE3, K_WOW, K_DROP,
       K_STEREO, K_DUCK, K_SENS, K_FILTER, K_CUTOFF, K_Q, K_GAIN, K_COUNT };
enum { F_ONCE, F_REVERSE, F_LOOKUP, F_FADE, F_START_RAMP, F_LENGTH_RAMP, F_PITCH_RAMP,
       F_MODE, F_END, F_KEEP, F_COUNT };
enum { TS_ACT_COUNT=177, TS_ACT_CORE=140 };
typedef struct {
    const char *name,*detail;
    int type;
    const char *control[6]; /* primary axes and three auxiliary sliders */
    uint8_t initial[7]; /* six normalized percentages followed by wet mix */
} TsAct;
static inline int ts_act_program(int type)
{return type>=TS_MATRIX_FX_SOURCE && type<TS_MATRIX_FX_UTILITY;}
int ts_act_default_id(int type);
void ts_act_format(const TsAct *p,int axis,float value,char *dst,size_t capacity);
const TsAct *ts_act(int id);
int ts_act_fields(int type);
int ts_act_steps(int type,int field);
const char *ts_act_label(int type,int field);
typedef struct {
    uint32_t id; /* Never reused within the project; zero means unused port. */
    int type,enabled;
    float a,b,c,mix,gain_db,transition;
    TsCompressorControls compressor;
    uint8_t transient_power;
    TsGrainStates transient_states;
    TsCharacterFilterControls filter;
    TsMetaControls meta;
    TsSunVoxControls sunvox;
    TsPedalboardControls board;
    TsModControls modulation;
    TsAutoPanSettings autopan;
    TsMasterEqControls eq;
    TsFerriteControls ferrite;
    TsCwPatch counterweight;
    TsAttractionControls attraction;
    TsNegativeControls negative;
    TsOrbitControls orbit;
    TsVoiceTuning tuning;
    uint8_t line_time[4]; /* Beauty. 0 = factory time, otherwise percentage 50..124. */
    uint8_t hit_exciter;
    char note[257];
    uint8_t act,knob[K_COUNT]; /* Stable 1-based ppooll ID, zero for ordinary cards. */
} TsMatrixEffectControls;
int ts_act_setup(TsMatrixEffectControls *c,int id);
const char *ts_matrix_effect_title(const TsMatrixEffectControls *c);
int ts_voice_snap_scale(TsMatrixEffectControls *c,unsigned mask,int root);
void ts_matrix_effect_default(TsMatrixEffectControls *c,int type,uint32_t id);
int ts_matrix_effect_valid(const TsMatrixEffectControls *c);
const char *ts_matrix_effect_name(int type);
const char *ts_matrix_effect_short_name(int type);
#endif
