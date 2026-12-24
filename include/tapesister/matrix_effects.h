#ifndef TAPESISTER_MATRIX_EFFECTS_H
#define TAPESISTER_MATRIX_EFFECTS_H
#include "tapesister/routing_matrix.h"
#include <stdatomic.h>

typedef struct TsMatrixEffectNode TsMatrixEffectNode;
typedef struct TsMatrixEffects {
    struct TsRackProgram *rack,*retired;
    TsMatrixEffectNode *current[TS_MATRIX_EFFECT_CAPACITY],*previous[TS_MATRIX_EFFECT_CAPACITY];
    atomic_uint remaining[TS_MATRIX_EFFECT_CAPACITY];
    unsigned total[TS_MATRIX_EFFECT_CAPACITY],fading,rate;
    unsigned suspended, rendered;
    uint64_t buffer_epoch;
    float activity[TS_MATRIX_EFFECT_CAPACITY];
    /* At most current + retiring engine per slot. No callback allocation. */
    struct {TsMatrixEffectNode *node;int slot,transitioning;} jobs[2*TS_MATRIX_EFFECT_CAPACITY];
    unsigned jobs_count;
    int batching;
    TsSunVoxBatch *worker;
    /* Publish the unmasked strip under device exclusion. Zero mask = no photo. */
    unsigned photo_mask;
    float photo_row[48];
    int photo_valid;
    unsigned recall_mask,tessa_mask;
    TsStereoFrame tessa_send; /* accumulated by terminal cards for one chronological frame */
    unsigned mod_mask,mod_remaining,mod_targets;
    unsigned char mod_order[TS_MATRIX_EFFECT_CAPACITY];unsigned mod_count;
    double mod_quarter;uint32_t transport_serial,hit_serial,cue_serial;
    TsEqSpectrum *eq_spectrum;
    uint32_t eq_spectrum_node,eq_spectrum_child;
} TsMatrixEffects;
/* Audio thread records events in connected sends. The controller takes the
   accumulated peak and count under the normal audio-device exclusion. */
typedef struct { uint32_t id,hits; float level;uint64_t generation; } TsRecallReading;
float ts_matrix_tessa_track_gain(const TsMatrixEffects *,const TsSourceRoute *);
void ts_matrix_recall_note(TsMatrixEffects *,const TsSourceRoute *);
void ts_matrix_recall_tracker_level(TsMatrixEffects *,const TsSourceRoute *,float);
TsRecallReading ts_matrix_recall_take(TsMatrixEffects *,int slot);
/* Publish under audio exclusion. Child zero observes a standalone EQ card. */
void ts_matrix_effects_observe_eq(TsMatrixEffects *,uint32_t,uint32_t,TsEqSpectrum *);
typedef struct {struct TsRackProgram *rack; TsMatrixEffectNode *node[TS_MATRIX_EFFECT_CAPACITY];struct TsMatrixModulation *modulation[TS_MATRIX_EFFECT_CAPACITY];unsigned changed;TsSunVoxBatch *worker;TsPedalboardPlan board[TS_MATRIX_EFFECT_CAPACITY],retired_children;} TsMatrixEffectPlan;
/* A live board lends its render function only for the current device block.
   Inactive and offline cards are transparent and do not own a synth. */
typedef struct {
    void *context;
    TsStereoFrame (*process)(void *,TsStereoFrame);
} TsCwRender;
int ts_matrix_counterweight_bind(TsMatrixEffects *,int slot,uint32_t id,TsCwRender);
typedef struct {
    float input[2],output[2],progress,phase,strength,seconds,gap;
    int in_range;
} TsAttractionMeter;
/* Read a single selected card under device exclusion. */
int ts_matrix_negative_meter(const TsMatrixEffects *,int slot,uint32_t id,TsNegativeMeter *);
int ts_matrix_attraction_meter(const TsMatrixEffects *,int slot,uint32_t id,TsAttractionMeter *);
/* Control-thread sample preparation, then exchange ownership under device exclusion. */
typedef struct TsVoiceBank TsVoiceBank;
TsVoiceBank *ts_voice_bank_new(const TsSample *const *samples,unsigned count);
TsVoiceBank *ts_flop_bank_new(const TsSample *sample);
int ts_matrix_voice_swap(TsMatrixEffects *fx,int slot,uint32_t id,TsVoiceBank **bank);
enum { TS_VOICE_STATUS, TS_VOICE_HOLD_A, TS_VOICE_HOLD_B, TS_VOICE_STRIKE,
       TS_VOICE_CLEAR, TS_VOICE_COPY_TABLE, TS_VOICE_TABLE_SIZE=4096 };
/* UI only, under device exclusion. Returns the live hold mask or -1 on a
   stale target. COPY_TABLE takes TS_VOICE_TABLE_SIZE preallocated frames. */
int ts_matrix_voice_command(TsMatrixEffects *fx,int slot,uint32_t id,int action,TsStereoFrame *copy);
enum { TS_ACT_PIXELS=208, TS_ACT_ROWS=32 };
typedef struct {
    uint32_t id;
    float seconds,position[3],peak[TS_ACT_PIXELS];
    uint8_t history[TS_ACT_PIXELS][TS_ACT_ROWS];
} TsActView;
/* Bounded display sample under device exclusion. No audio pointers escape. */
int ts_matrix_act_view(TsMatrixEffects *fx,int slot,uint32_t id,TsActView *view);
enum { TS_PANEL_TRACE=128 };
/* Caller excludes the device. A first poll returns -1 to request one
   TS_PANEL_TRACE buffer prepared outside exclusion. A successful retry takes
   ownership, clears *spare and arms a short, bounded display capture. */
int ts_matrix_trace(TsMatrixEffects *,int slot,uint32_t id,TsStereoFrame trace[TS_PANEL_TRACE],
                    uint32_t *serial,TsStereoFrame **spare);
/* Held history, oldest sample first. A NULL destination queries frame count.
   Commands and bounded copies must be made under device exclusion. */
unsigned ts_matrix_buffer_copy(TsMatrixEffects *,int slot,uint32_t id,unsigned first,
                               unsigned frames,float *stereo);
void ts_matrix_effects_init(TsMatrixEffects *fx);
void ts_matrix_effects_free(TsMatrixEffects *fx);
/* Prepare on the control thread, before acquiring the device lock. The
   current pointers/identities are control-owned; audio only updates history. */
int ts_matrix_effects_stage(const TsMatrixEffects *fx,const TsMatrixControls *c,unsigned rate,TsMatrixEffectPlan *plan);
void ts_matrix_effects_discard(TsMatrixEffectPlan *plan);
/* Publish under device exclusion. Does not allocate or free. */
void ts_matrix_effects_commit(TsMatrixEffects *fx,const TsMatrixControls *c,unsigned rate,TsMatrixEffectPlan *plan);
/* Detach under exclusion, then free the returned plan after unlocking. */
void ts_matrix_effects_collect(TsMatrixEffects *fx,TsMatrixEffectPlan *garbage);
int ts_matrix_effects_collect_ready(const TsMatrixEffects *fx);
void ts_matrix_effects_finish_edits(TsMatrixEffects *fx);
/* Cold project/device setup, with audio stopped/excluded. */
int ts_matrix_effects_restore(TsMatrixEffects *fx,const TsMatrixControls *c,unsigned rate);
void ts_matrix_effects_tick(TsMatrixEffects *fx);
/* Bracket a chronological graph span. All controls publish before any audio
   processor runs, so control links cannot introduce audio graph cycles. */
void ts_matrix_modulation_begin(TsMatrixEffects *fx);
void ts_matrix_modulation_end(TsMatrixEffects *fx,unsigned frames);
int ts_matrix_band_history(const TsMatrixEffects *fx,uint32_t id,TsBandHistory *out);
double ts_matrix_modulation_phase(const TsMatrixEffects *fx,uint32_t id,unsigned lane);
/* Runtime ownership, independent of bypass/mix. Five-ms output ramps; settled
   suspended slots retain history without advancing their DSP engines. */
/* Call once at the beginning of each output block, even with no graph routes.
   Retires edits on nodes that did not render in the preceding block. */
void ts_matrix_effects_suspend(TsMatrixEffects *fx,unsigned mask);
/* Bracket one graph sample. Buffered jobs complete before the next sample;
   unbuffered processors and all feedback edges retain sample order. */
void ts_matrix_effects_begin_frame(TsMatrixEffects *fx);
void ts_matrix_effects_end_frame(TsMatrixEffects *fx);
TsStereoFrame ts_matrix_effects_process(TsMatrixEffects *fx,int slot,TsStereoFrame input,TsStereoFrame key,int connected);
unsigned ts_matrix_effects_span_limit(const TsMatrixEffects *fx,unsigned frames);
void ts_matrix_effects_process_span(TsMatrixEffects *fx,int slot,
    const TsStereoFrame *input,const TsStereoFrame *key,TsStereoFrame *output,
    unsigned frames,int connected);
float ts_matrix_fx_level(const TsMatrixEffects *,int slot,int input);
float ts_matrix_effects_reduction(const TsMatrixEffects *fx,int slot);
float ts_matrix_effects_progress(const TsMatrixEffects *fx,int slot);
size_t ts_matrix_effects_memory(const TsMatrixEffects *fx);
#endif
