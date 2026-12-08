#ifndef TAPESISTER_SISTER_POST_FX_H
#define TAPESISTER_SISTER_POST_FX_H

#include "tapesister/sample.h"
#include "tapesister/transient.h"
#include "tapesister/autopan.h"
#include "tapesister/master_eq.h"
#include "tapesister/ferrite.h"
#include "tapesister/eq_spectrum.h"
#include "tapesister/texture_fx.h"
#include "tapesister/character_filter.h"
#include "tapesister/sister_effects.h"
#include "tapesister/sister_fallout.h"
#include "tapesister/sunvox_fx.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef enum {
    TS_SISTER_REVERB_HALL = 0,
    TS_SISTER_REVERB_PLATE,
    TS_SISTER_REVERB_SPRING,
    TS_SISTER_REVERB_CATHEDRAL,
    TS_SISTER_REVERB_TYPE_COUNT
} TsSisterReverbType;

typedef enum {
    TS_SISTER_FX_EMPTY = 0,
    TS_SISTER_FX_REVERB,
    TS_SISTER_FX_DELAY,
    TS_SISTER_FX_DISTORTION,
    TS_SISTER_FX_GRAIN,
    TS_SISTER_FX_TRANSIENT,
    TS_SISTER_FX_FILTER,
    TS_SISTER_FX_DISPERSION,
    TS_SISTER_FX_RESONATOR,
    TS_SISTER_FX_SUNVOX,
    TS_SISTER_FX_AUTOPAN,
    TS_SISTER_FX_EQ,
    TS_SISTER_FX_FERRITE,
    TS_SISTER_FX_TYPE_COUNT
} TsSisterFxType;

enum {
    TS_SISTER_FX_SLOT_MIN = 1,
    TS_SISTER_FX_SLOT_DEFAULT = 10,
    TS_SISTER_FX_SLOT_COUNT = 20, /* Storage bound; slot_count is project-owned. */
    TS_SISTER_FX_PLACE_PRE = 1u << 0,
    TS_SISTER_FX_PLACE_H1 = 1u << 1,
    TS_SISTER_FX_PLACE_H2 = 1u << 2,
    TS_SISTER_FX_PLACE_H3 = 1u << 3,
    TS_SISTER_FX_PLACE_POST = 1u << 4,
    TS_SISTER_FX_PLACE_HEADS = TS_SISTER_FX_PLACE_H1 |
                               TS_SISTER_FX_PLACE_H2 |
                               TS_SISTER_FX_PLACE_H3,
    TS_SISTER_FX_PLACE_ALL = TS_SISTER_FX_PLACE_PRE |
                             TS_SISTER_FX_PLACE_HEADS |
                             TS_SISTER_FX_PLACE_POST,
    TS_SISTER_FX_LOCATION_COUNT = 5,
    TS_SISTER_FX_VIEW_VALUES = (TS_SISTER_FX_TYPE_COUNT-1)*3,
    TS_SISTER_FX_SNAPSHOT_VALUES = TS_SISTER_FX_VIEW_VALUES+2
};

enum { TS_GRAIN_STATES = 5 };
typedef struct {
    float value[TS_GRAIN_STATES][3];
    float seconds; /* 0..600, independent of effect/master bypass ramps. */
    uint8_t captured, selected, editing;
    uint8_t power[TS_GRAIN_STATES]; /* Transient only: 0..3 means 1x..4x. */
    uint32_t recall_serial; /* Runtime command; never serialized. */
} TsGrainStates;

/* A slot owns an independent processor instance. The generic A/B/C controls
   map to the visible controls for the selected type: Reverb SIZE/DECAY,
   Delay TIME/FEEDBACK, Distortion DRIVE/TONE, Grain SIZE/DENSITY/PITCH, and Transient ATTACK/SUSTAIN/RESPONSE. */
typedef struct {
    TsSisterFxType type;
    int enabled;
    uint8_t placement;
    float gain_db;
    float parameter_a;
    float parameter_b;
    float parameter_c;
    float mix;
    uint8_t parameter_locks; /* Additional slots; first five retain historic IDs. */
    TsGrainStates grain_states;
    uint8_t transient_power; /* Zero preserves the original ATK/SUS ranges. */
    TsGrainStates transient_states;
    TsCharacterFilterControls filter;
    uint32_t id; /* Saved identity; follows the processor when slots reorder. */
    TsSunVoxControls sunvox;
    TsAutoPanSettings autopan;
    TsMasterEqControls eq;
    TsFerriteControls ferrite;
} TsSisterFxSlotControls;

typedef struct {
    int enabled;
    int reverb_enabled;
    int delay_enabled;
    int distortion_enabled;
    int grain_enabled;
    /* Logarithmic 10 ms..60 min individual-effect switch ramp. */
    float transition;
    /* Independent logarithmic 10 ms..60 min Master FX gate ramp. */
    float master_transition;
    TsSisterReverbType reverb_type;
    /* Continuous room scale. reverb_type remains only for loading older
       presets and projects; the live instrument is one wide-range space. */
    float reverb_size;
    float reverb_mix;
    float reverb_decay;
    /* Post-mix makeup gain in decibels (-12..+12). */
    float reverb_gain_db;
    uint8_t reverb_targets;
    float delay_time;
    float delay_feedback;
    float delay_mix;
    float delay_gain_db;
    uint8_t delay_targets;
    float distortion_drive;
    float distortion_tone;
    float distortion_mix;
    float distortion_gain_db;
    uint8_t distortion_targets;
    float grain_size;
    float grain_density;
    float grain_pitch;
    float grain_mix;
    float grain_gain_db;
    uint8_t grain_targets;
    float master_feedback;
    int slot_count;
    TsSisterFxSlotControls slot[TS_SISTER_FX_SLOT_COUNT];
    TsSisterFalloutControls fallout;
    uint32_t next_slot_id;
} TsSisterFxControls;

enum {
    TS_SISTER_REVERB_LINES = 8,
    TS_SISTER_DELAY_TAPS = 4,
    TS_SISTER_GRAIN_VOICES = 24
};

typedef struct {
    TsStereoFrame previous;
    TsStereoFrame from;
    uint32_t remaining;
    uint32_t total;
    int initialized;
} TsSisterFxReadHandoff;

typedef struct {
    float *data;
    size_t capacity_frames;
    size_t write_index;
    float old_delay_frames;
    float new_delay_frames;
    uint32_t transition_remaining;
    uint32_t transition_total;
    float damping[2];
} TsSisterReverbLine;

/* Equal-power coefficients depend only on the smoothed wet amount. */
typedef struct {
    float amount, dry_gain, wet_gain;
    int valid;
} TsSisterFxMixCache;

typedef struct {
    TsSisterReverbLine line[TS_SISTER_REVERB_LINES];
    uint32_t sample_rate;
    float size_current;
    float size_target;
    float mix_current;
    float decay_current;
    float gain_current;
    float gain_target;
    float gain_db_cached;
    float route_current;
    float modulation_sin[TS_SISTER_REVERB_LINES];
    float modulation_cos[TS_SISTER_REVERB_LINES];
    float modulation_step_sin[TS_SISTER_REVERB_LINES];
    float modulation_step_cos[TS_SISTER_REVERB_LINES];
    uint32_t modulation_renormalize;
    int has_history;
    size_t nonzero_samples; /* Exact ring occupancy, for silent work elision. */
    TsSisterFxReadHandoff read_handoff;
    float feedback_gain[TS_SISTER_REVERB_LINES];
    float feedback_decay_cached, feedback_size_cached;
    int feedback_valid;
    TsSisterFxMixCache mix_cache;
} TsSisterReverbState;

typedef struct {
    float *data;
    size_t capacity_frames;
    size_t write_index;
    float delay_current;
    float delay_target;
    float tap_tone[TS_SISTER_DELAY_TAPS][2];
    float feedback_tone[2];
    float wow_sin;
    float wow_cos;
    float wow_step_sin;
    float wow_step_cos;
    float flutter_sin;
    float flutter_cos;
    float flutter_step_sin;
    float flutter_step_cos;
    uint32_t modulation_renormalize;
    float follow_coefficient;
    float tap_alpha[TS_SISTER_DELAY_TAPS];
    float feedback_alpha_bright;
    float feedback_alpha_dark;
    float feedback_current;
    float mix_current;
    float gain_current;
    float gain_target;
    float gain_db_cached;
    float route_current;
    int has_history;
    size_t nonzero_samples; /* Exact ring occupancy, for silent work elision. */
    TsSisterFxMixCache mix_cache;
} TsSisterDelayState;

typedef struct {
    float previous_input[2];
    float tone_state[2];
    float dc_x1[2];
    float dc_y1[2];
    float drive_current;
    float tone_current;
    float mix_current;
    float gain_current;
    float gain_target;
    float gain_db_cached;
    float route_current;
    float drive_cached, tone_cached, drive_gain, tone_coefficient;
    int coefficients_valid;
    TsSisterFxMixCache mix_cache;
} TsSisterDistortionState;

typedef struct {
    double read_position;
    double read_step;
    uint32_t age;
    uint32_t total;
    float pan_l;
    float pan_r;
    int active;
} TsSisterGrainVoice;

typedef struct {
    float *data;
    size_t capacity_frames;
    size_t write_index;
    size_t history_frames;
    size_t nonzero_samples; /* Exact occupancy; silent grains still advance. */
    TsSisterGrainVoice voice[TS_SISTER_GRAIN_VOICES];
    uint32_t sample_rate;
    uint32_t random_state;
    double spawn_phase;
    double spawn_threshold;
    float size_current;
    float density_current;
    float density_hz_current;
    float density_hz_target;
    float density_cached;
    float pitch_current;
    float state_from[3], state_to[3], state_density_from, state_density_to;
    uint32_t state_serial, state_remaining, state_total;
    float mix_current;
    float gain_current;
    float gain_target;
    float gain_db_cached;
    float route_current;
    TsSisterFxMixCache mix_cache;
} TsSisterGrainState;

typedef struct {
    TsTransient dsp;
    float mix_current, gain_current, gain_target, gain_db_cached;
    float response_cached;
    float state_from[3], state_to[3]; /* Effective attack/sustain dB, response. */
    uint32_t state_serial, state_remaining, state_total;
    unsigned response_countdown;
} TsSisterTransientState;

typedef struct {
    uint8_t active_mask;
    uint8_t pending_mask;
    uint32_t handoff_remaining;
} TsSisterFxTargetState;

typedef struct {
    float current;
    float target;
    float step;
    uint32_t remaining;
    uint32_t total;
} TsSisterFxRamp;

typedef enum {
    TS_SISTER_FX_TRANSITION_NONE = 0,
    TS_SISTER_FX_TRANSITION_MASTER,
    TS_SISTER_FX_TRANSITION_REVERB,
    TS_SISTER_FX_TRANSITION_DELAY,
    TS_SISTER_FX_TRANSITION_DISTORTION,
    TS_SISTER_FX_TRANSITION_GRAIN,
    TS_SISTER_FX_TRANSITION_SLOT_1,
    TS_SISTER_FX_TRANSITION_SLOT_2,
    TS_SISTER_FX_TRANSITION_SLOT_3,
    TS_SISTER_FX_TRANSITION_SLOT_4,
    TS_SISTER_FX_TRANSITION_SLOT_5
} TsSisterFxTransitionSource;

typedef struct {
    float progress;
    TsSisterFxTransitionSource source;
    int target_enabled;
    int topology;
    int active;
} TsSisterFxTransitionStatus;

typedef struct {
    TsSisterFxSlotControls active;
    TsSisterFxSlotControls pending;
    TsSisterFxSlotControls queued;
    TsSisterFxRamp morph;
    uint32_t warmup;
    TsSisterFxRamp engage;
    TsSisterFxRamp removal;
    int retiring;
    int has_pending;
    int has_queued;
} TsSisterFxSlotState;

typedef struct {
    float smooth_12ms, smooth_18ms, smooth_20ms, smooth_24ms;
    float smooth_30ms, smooth_35ms, smooth_55ms;
    uint32_t sample_rate;
    double quarter;uint32_t transport_serial;
} TsSisterFxTiming;

/* One chosen processor, one location: no unused delay/reverb/grain buffers. */
typedef struct TsSisterSingleFx TsSisterSingleFx;
typedef struct TsSisterSunVoxBank TsSisterSunVoxBank;
typedef struct TsPedalboardSlot TsPedalboardSlot;
typedef struct {
    TsSisterSunVoxBank *created;
    TsPedalboardSlot *fresh[TS_SISTER_FX_SLOT_COUNT*TS_SISTER_FX_LOCATION_COUNT];
    uint32_t id[TS_SISTER_FX_SLOT_COUNT*TS_SISTER_FX_LOCATION_COUNT];
    unsigned location[TS_SISTER_FX_SLOT_COUNT*TS_SISTER_FX_LOCATION_COUNT], count;
    TsPedalboardSlot *garbage[2*TS_SISTER_FX_SLOT_COUNT*TS_SISTER_FX_LOCATION_COUNT];
} TsSisterSunVoxPlan;
TsSisterSingleFx *ts_sister_single_fx_new(TsSisterFxType type,unsigned rate,uint32_t seed);
void ts_sister_single_fx_transport(TsSisterSingleFx *,double,uint32_t);
void ts_sister_single_fx_free(TsSisterSingleFx *fx);
void ts_sister_single_fx_set(TsSisterSingleFx *fx,const TsSisterFxSlotControls *controls);
TsStereoFrame ts_sister_single_fx_process(TsSisterSingleFx *fx,TsStereoFrame input,float gate);
void ts_sister_single_fx_process_span(TsSisterSingleFx *fx,const TsStereoFrame *input,
    const float *gate,TsStereoFrame *output,unsigned frames);
size_t ts_sister_single_fx_memory(const TsSisterSingleFx *fx);

typedef struct {
    TsSisterReverbState
        reverb[TS_SISTER_FX_SLOT_COUNT][TS_SISTER_FX_LOCATION_COUNT];
    TsSisterDelayState
        delay[TS_SISTER_FX_SLOT_COUNT][TS_SISTER_FX_LOCATION_COUNT];
    TsSisterDistortionState
        distortion[TS_SISTER_FX_SLOT_COUNT][TS_SISTER_FX_LOCATION_COUNT];
    TsSisterGrainState
        grain[TS_SISTER_FX_SLOT_COUNT][TS_SISTER_FX_LOCATION_COUNT];
    TsSisterTransientState
        transient[TS_SISTER_FX_SLOT_COUNT][TS_SISTER_FX_LOCATION_COUNT];
    TsCharacterFilter filter[TS_SISTER_FX_SLOT_COUNT][TS_SISTER_FX_LOCATION_COUNT];
    TsEffectEq eq[TS_SISTER_FX_SLOT_COUNT][TS_SISTER_FX_LOCATION_COUNT];
    TsFerrite ferrite[TS_SISTER_FX_SLOT_COUNT][TS_SISTER_FX_LOCATION_COUNT];
    TsAutoPan autopan[TS_SISTER_FX_SLOT_COUNT][TS_SISTER_FX_LOCATION_COUNT];
    TsDispersion dispersion[TS_SISTER_FX_SLOT_COUNT][TS_SISTER_FX_LOCATION_COUNT];
    TsResonator resonator[TS_SISTER_FX_SLOT_COUNT][TS_SISTER_FX_LOCATION_COUNT];
    /* Prepared on init/reconfigure, never recomputed per audio sample. */
    TsSisterFxTiming timing;
    uint32_t transition_frames;
    TsSisterFxControls controls;
    TsSisterFxSlotState slot[TS_SISTER_FX_SLOT_COUNT];
    int processing_slots; /* Includes a briefly retiring last slot. */
    TsSisterFxRamp master_engage;
    uint32_t sample_rate;
    int ready;
    TsSisterSunVoxBank *sunvox;
    uint32_t processor_id[TS_SISTER_FX_SLOT_COUNT];
    uint64_t profile_generation;
    /* UI-selected observer; publish under audio exclusion. Five separate
       captures preserve sample order when one slot occupies several paths. */
    TsEqSpectrum *eq_spectrum;
    uint32_t eq_spectrum_id;
} TsSisterPostFxEngine;
void ts_sister_post_fx_observe_eq(TsSisterPostFxEngine *,uint32_t,TsEqSpectrum *);

/* Audio-owner readout of the existing processor state, not new DSP analysis.
   Per type (REVERB..TRANSIENT): wet contribution, wet-weighted A, wet-weighted B.
   Delay A is seconds; all other controls retain their normalized units.
   Transient contribution is weighted by its actual signed shaping amount. */
typedef struct { float value[TS_SISTER_FX_TYPE_COUNT-1][3]; } TsSisterFxView;
TsSisterFxView ts_sister_post_fx_view(const TsSisterPostFxEngine *engine);

const char *ts_sister_fx_type_name(TsSisterFxType type);
uint8_t ts_sister_fx_placement_sanitize(uint8_t placement);
void ts_sister_fx_controls_migrate_legacy(TsSisterFxControls *controls);
const char *ts_sister_reverb_type_name(TsSisterReverbType type);
float ts_sister_reverb_legacy_size(TsSisterReverbType type);
void ts_grain_state_capture(TsSisterFxSlotControls *slot,int index);
int ts_grain_state_recall(TsSisterFxSlotControls *slot,int index,int editing);
int ts_grain_state_changed(const TsSisterFxSlotControls *slot);
/* Grain and Transient share capture gestures but retain separate banks. */
int ts_transient_states_valid(uint8_t power,const TsGrainStates *bank);
int ts_transient_states_write(FILE *file,const char *key,uint8_t power,const TsGrainStates *bank);
int ts_transient_states_read(const char *text,uint8_t *power,TsGrainStates *bank);
void ts_sister_fx_controls_default(TsSisterFxControls *controls);
int ts_sister_fx_slot_count(int count);
TsSisterFxSlotControls ts_sister_fx_empty_slot(void);
void ts_sister_fx_controls_sanitize(TsSisterFxControls *controls);
void ts_sister_fx_identify(TsSisterFxControls *controls);
int ts_sister_sunvox_stage(const TsSisterPostFxEngine *,const TsSisterFxControls *,TsSisterSunVoxPlan *);
void ts_sister_sunvox_commit(TsSisterPostFxEngine *,TsSisterSunVoxPlan *);
void ts_sister_sunvox_collect(TsSisterPostFxEngine *,TsSisterSunVoxPlan *);
void ts_sister_sunvox_discard(TsSisterSunVoxPlan *);
void ts_sister_sunvox_free(TsSisterPostFxEngine *);
int ts_sister_sunvox_ready(const TsSisterPostFxEngine *,const TsSisterFxControls *);
void ts_sister_sunvox_set(TsSisterPostFxEngine *,const TsSisterFxControls *);
TsStereoFrame ts_sister_sunvox_process(TsSisterPostFxEngine *,const TsSisterFxSlotControls *,unsigned,TsStereoFrame,float,float *);
TsStereoFrame ts_sister_sunvox_dry(TsSisterPostFxEngine *,const TsSisterFxSlotControls *,unsigned,TsStereoFrame);
size_t ts_sister_sunvox_memory(const TsSisterPostFxEngine *);
float ts_sister_delay_time_ms(float normalized);
float ts_sister_reverb_size_scale(float normalized);
float ts_sister_reverb_decay_seconds(float normalized);
float ts_sister_grain_size_ms(float normalized);
float ts_sister_grain_density_hz(float normalized);
float ts_sister_grain_pitch_semitones(float normalized);
float ts_sister_fx_transition_ms(float normalized);
float ts_sister_fx_transition_normalized(float milliseconds);
/* Wet-only POST return, sharing the existing slot instances and MIX controls. */
TsStereoFrame ts_sister_post_fx_process_send(TsSisterPostFxEngine *engine,TsStereoFrame input);
/* Crossfade SEND/INSERT in one DSP pass; no duplicated state advancement. */
TsStereoFrame ts_sister_post_fx_process_matrix(TsSisterPostFxEngine *engine, TsStereoFrame input, float insert);
float ts_sister_post_fx_master_engage(const TsSisterPostFxEngine *engine);
TsSisterFxTransitionStatus ts_sister_post_fx_transition_status(
    const TsSisterPostFxEngine *engine);
TsSisterFxTransitionStatus ts_sister_post_fx_effect_transition_status(
    const TsSisterPostFxEngine *engine);
TsSisterFxTransitionStatus ts_sister_post_fx_master_transition_status(
    const TsSisterPostFxEngine *engine);
float ts_sister_post_fx_transition_progress(
    const TsSisterPostFxEngine *engine, int *active);

int ts_sister_post_fx_init(TsSisterPostFxEngine *engine,
                           uint32_t sample_rate);
void ts_sister_post_fx_free(TsSisterPostFxEngine *engine);
int ts_sister_post_fx_reconfigure(TsSisterPostFxEngine *engine,
                                  uint32_t sample_rate);
void ts_sister_post_fx_set_controls(TsSisterPostFxEngine *engine,
                                    const TsSisterFxControls *controls);
/* Applies a restored/cold-start state without manufacturing engage fades from
   the engine defaults. Live UI edits should continue to use set_controls(). */
int ts_sister_post_fx_sync_controls(TsSisterPostFxEngine *engine,
                                     const TsSisterFxControls *controls);
TsStereoFrame ts_sister_post_fx_process_pre(TsSisterPostFxEngine *engine,
                                            TsStereoFrame input,
                                            int explicit_mono);
TsStereoFrame ts_sister_post_fx_process(TsSisterPostFxEngine *engine,
                                        size_t target_index,
                                        TsStereoFrame input,
                                        int explicit_mono);
size_t ts_sister_post_fx_memory_bytes(const TsSisterPostFxEngine *engine);

#endif
