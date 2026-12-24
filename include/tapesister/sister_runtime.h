#ifndef TAPESISTER_SISTER_RUNTIME_H
#define TAPESISTER_SISTER_RUNTIME_H

#include "tapesister/compressor.h"
#include "tapesister/capture.h"
#include "tapesister/mandala.h"
#include "tapesister/performance.h"
#include "tapesister/sister_machine.h"
#include "tapesister/sister_limiter.h"
#include "tapesister/master_eq.h"
#include "tapesister/eq_spectrum.h"
#include "tapesister/router.h"
#include "tapesister/routing_matrix.h"
#include "tapesister/matrix_effects.h"
#include "tapesister/matrix_layout.h"
#include "tapesister/spatial.h"
#include "tapesister/insert.h"
#include "tapesister/sister_wave_snapshot.h"

#include <stdatomic.h>
#include <stddef.h>
#include "tapesister/performance_transport.h"
#include "tapesister/master_clock.h"
#include <stdint.h>

enum {
    TS_SISTER_RUNTIME_PAGE_LIMIT = TS_MATRIX_LAYOUT_PAGES,
    TS_SISTER_SOURCE_TILES = 1u << 0,
    TS_SISTER_SOURCE_FM = 1u << 1,
    TS_SISTER_SOURCE_EXT = 1u << 2,
    TS_SISTER_SOURCE_PREVIEW = 1u << 3,
    TS_SISTER_SOURCE_TAPEHEAD = 1u << 4,
    TS_SISTER_SOURCE_TRACK = 1u << 5,
    TS_SISTER_SOURCE_COUNT = 6,
    TS_SISTER_SOURCE_ALL = TS_SISTER_SOURCE_TILES | TS_SISTER_SOURCE_FM |
                           TS_SISTER_SOURCE_EXT | TS_SISTER_SOURCE_PREVIEW |
                           TS_SISTER_SOURCE_TAPEHEAD | TS_SISTER_SOURCE_TRACK
};

typedef enum {
    TS_SISTER_TAP_MIX = 0,
    TS_SISTER_TAP_H1,
    TS_SISTER_TAP_H2,
    TS_SISTER_TAP_H3,
    TS_SISTER_TAP_TAPEHEAD,
    TS_SISTER_TAP_COUNT
} TsSisterTap;

typedef enum {
    TS_SISTER_DESTINATION_NONE = 0,
    TS_SISTER_DESTINATION_READY,
    TS_SISTER_DESTINATION_OCCUPIED,
    TS_SISTER_DESTINATION_LOCKED,
    TS_SISTER_DESTINATION_SOURCE_CONFLICT,
    TS_SISTER_DESTINATION_NO_EMPTY,
    TS_SISTER_DESTINATION_STALE
} TsSisterDestinationStatus;

typedef enum {
    TS_SISTER_WARNING_NONE = 0,
    TS_SISTER_WARNING_INPUT_UNAVAILABLE = 1u << 0,
    TS_SISTER_WARNING_DEVICE_CONTRACT = 1u << 1,
    TS_SISTER_WARNING_CALLBACK = 1u << 2,
    TS_SISTER_WARNING_ALLOCATION = 1u << 3
} TsSisterWarning;

typedef enum {
    TS_SISTER_TILE_SHIFT_FAILED = 0,
    TS_SISTER_TILE_SHIFT_COPIED,
    TS_SISTER_TILE_SHIFT_SOURCE_ADDED,
    TS_SISTER_TILE_SHIFT_SOURCE_REMOVED
} TsSisterTileShiftResult;

typedef struct {
    TsStereoFrame tiles;
    TsStereoFrame fm;
    TsStereoFrame external;
    TsStereoFrame preview;
    TsStereoFrame tapehead;
    TsStereoFrame mosaic;
    TsStereoFrame live_tiles; /* Manual tile bus, independent of backing players. */
    TsStereoFrame tracker;
    /* Tracker lanes outside the serial chain: record onto tape without an
       additional dry monitor. Their clean audio/sends keep their own routes. */
    TsStereoFrame tracker_tape;
    TsStereoFrame matrix_graph[TS_MATRIX_DESTINATIONS], matrix_input[TS_MATRIX_INPUTS];
    TsStereoFrame tessa[TS_TESSA_OUTPUTS]; /* Percussion, Bass, Melodic */
    float matrix_program_gain; /* Gain for runtime-owned tile voices; host sums are already trimmed. */
    TsStereoFrame send[TS_SOURCE_SENDS];
    /* Optional borrowed graph with explicit destination ownership. If NULL,
       matrix_graph remains the dense compatibility input. Never retained. */
    const TsSourceRouteMix *matrix_routes;
} TsSisterSourceFrames;

typedef struct {
    TsStereoFrame input;
    TsStereoFrame duck_sidechain;
    TsStereoFrame tap[TS_SISTER_TAP_COUNT];
    /* Complete Sister output: monitored dry input plus processed head MIX. */
    TsStereoFrame monitor_return;
    TsStereoFrame keyboard_dry; /* Played sample voices before Prism/tape/FX. */
    /* Published for UI/backward compatibility; direct source buses are muted. */
    float dry_monitor_gain;
} TsSisterRuntimeFrame;

typedef struct {
    int enabled;
    int rolling;
    int held;
    int monitor_enabled;
    int live_link_available;
    uint8_t source_switches;
    uint16_t source_mask;
    size_t active_page;
    int active_source_voices;
    TsSisterTap selected_tap;
    TsCaptureState capture_state;
    int capture_destination;
    uint64_t capture_recorded_frames;
    uint64_t capture_capacity_frames;
    TsSisterDestinationStatus destination_status;
    float source_input_peak;
    float tap_peak[TS_SISTER_TAP_COUNT];
    float output_level[2];
    float output_peak_hold[2];
    int output_clip[2];
    int limiter_enabled;
    float limiter_ceiling_db;
    float limiter_gain_reduction_db;
    float limiter_input_peak;
    float master_output_gain;
    uint64_t overload_count;
    uint32_t warnings;
    int source_target_conflict;
    uint64_t processed_frames;
    float fallout_lfo_phase;
    float fallout_rise_phase;
    int fallout_rise_complete;
    float fx_transition_progress;
    int fx_transition_active;
    TsSisterFxTransitionSource fx_transition_source;
    int fx_transition_target_enabled;
    int fx_transition_topology;
    float fx_master_transition_progress;
    int fx_master_transition_active;
    int fx_master_transition_target_enabled;
    float fallout_component_transition_progress;
    int fallout_component_transition_active;
    TsSisterFalloutTransitionSource fallout_component_transition_source;
    int fallout_component_transition_target_enabled;
    float fallout_master_transition_progress;
    int fallout_master_transition_active;
    int fallout_master_transition_target_enabled;
    float fallout_preset_transition_progress;
    int fallout_preset_transition_active;
    uint64_t revision;
    TsPrismView prism;
    TsSisterFxView visual_fx;
    float visual_fx_peak, visual_prism_peak;
    TsRouterControls router, router_saved;
    TsRouterView router_view;
    TsInsertControls insert;
    float insert_send_peak, insert_return_peak;
    unsigned insert_inputs, insert_outputs;
    float router_peaks[TS_ROUTER_COUNT*2+2];
    unsigned router_enabled;
    int router_transition;
} TsSisterRoutingSnapshot;

typedef struct {
    atomic_int prism_valid, prism_seq_lens;
    atomic_uint visual_enabled, visual_fx[TS_SISTER_FX_SNAPSHOT_VALUES];
    atomic_int insert_ports[4];
    atomic_uint_least32_t insert_values[4];
    atomic_int router_state[TS_ROUTER_COUNT+6+TS_SOURCE_SENDS*6];
    atomic_int router_perf_int[8+TS_ROUTER_COUNT*2];
    atomic_uint_least32_t router_perf_float[1+TS_ROUTER_COUNT];
    atomic_uint_least32_t router_peaks[TS_ROUTER_COUNT*2+2];
    atomic_int prism_matrix_int[10];
    atomic_uint_least32_t prism_matrix_float[4];
    atomic_uint_least32_t prism_wet, prism_dry, prism_morph, prism_group_octave;
    atomic_uint_least32_t prism_lens[TS_PRISM_LENSES][6];
    atomic_uint_least64_t revision;
    atomic_int enabled;
    atomic_int rolling;
    atomic_int held;
    atomic_int monitor_enabled;
    atomic_int live_link_available;
    atomic_uint_least32_t source_switches;
    atomic_uint_least32_t source_mask;
    atomic_uint_least64_t active_page;
    atomic_int active_source_voices;
    atomic_int selected_tap;
    atomic_int capture_state;
    atomic_int capture_destination;
    atomic_uint_least64_t capture_recorded_frames;
    atomic_uint_least64_t capture_capacity_frames;
    atomic_int destination_status;
    atomic_uint_least32_t source_input_peak_bits;
    atomic_uint_least32_t tap_peak_bits[TS_SISTER_TAP_COUNT];
    atomic_uint_least32_t output_level_bits[2];
    atomic_uint_least32_t output_peak_hold_bits[2];
    atomic_int output_clip[2];
    atomic_int limiter_enabled;
    atomic_uint_least32_t limiter_ceiling_db_bits;
    atomic_uint_least32_t limiter_gain_reduction_db_bits;
    atomic_uint_least32_t limiter_input_peak_bits;
    atomic_uint_least32_t master_output_gain_bits;
    atomic_uint_least64_t overload_count;
    atomic_uint_least32_t warnings;
    atomic_int source_target_conflict;
    atomic_uint_least64_t processed_frames;
    atomic_uint_least32_t fallout_lfo_phase_bits;
    atomic_uint_least32_t fallout_rise_phase_bits;
    atomic_int fallout_rise_complete;
    atomic_uint_least32_t fx_transition_progress_bits;
    atomic_int fx_transition_active;
    atomic_int fx_transition_source;
    atomic_int fx_transition_target_enabled;
    atomic_int fx_transition_topology;
    atomic_uint_least32_t fx_master_transition_progress_bits;
    atomic_int fx_master_transition_active;
    atomic_int fx_master_transition_target_enabled;
    atomic_uint_least32_t fallout_component_transition_progress_bits;
    atomic_int fallout_component_transition_active;
    atomic_int fallout_component_transition_source;
    atomic_int fallout_component_transition_target_enabled;
    atomic_uint_least32_t fallout_master_transition_progress_bits;
    atomic_int fallout_master_transition_active;
    atomic_int fallout_master_transition_target_enabled;
    atomic_uint_least32_t fallout_preset_transition_progress_bits;
    atomic_int fallout_preset_transition_active;
} TsSisterRoutingSnapshotAtomic;

typedef struct {
    TsPrism prism;
    TsSisterMachine machine;
    TsSisterFalloutEngine fallout;
    TsSisterPostFxEngine post_fx;
    TsSisterLimiter limiter;
    TsMasterEq master_eq;
    TsCompressor compressor;
    TsEqSpectrum eq_spectrum;
    TsEqSpectrum effect_eq_spectrum[TS_SISTER_FX_LOCATION_COUNT];
    TsRouter router;
    TsRoutingMatrix matrix;
    TsMatrixEffects matrix_effects;
    TsMatrixLayout matrix_layout; /* Control-thread project metadata; never read by DSP. */
    TsInsert insert;
    TsSpatial spatial;
    TsSisterParameters parameters;
    TsPerformanceBank performance;
    TsSourceRouteMix clean_output;
    TsSourceRouteMix manual_routes, matrix_sums; /* Audio-owned reusable scratch. */
    TsStereoFrame matrix_live[TS_MATRIX_ROWS-TS_MATRIX_NODES];
    /* Current sample's aux inputs and independently placed wet-only returns.
       Source sums are prepared by the host, never by running another rack. */
    TsStereoFrame send_input[TS_SOURCE_SENDS];
    TsSourceRouteMix effect_returns;
    TsSourceRouteVoice return_voice[TS_SOURCE_SENDS];
    TsCaptureRecorder capture;
    TsSisterRuntimeFrame last_frame;
    uint16_t page_source_masks[TS_SISTER_RUNTIME_PAGE_LIMIT];
    size_t active_page;
    uint64_t processed_frames;
    uint32_t warnings;
    uint8_t source_switches;
    TsPerformanceMixer performance_mixer;
    TsMasterClockControls clock_controls;
    TsMasterClock master_clock; /* Audio-owned cursor; group writes use existing exclusion. */
    float performance_gain_current[4]; /* Audio-owned five-ms fader slew. */
    TsMandalaConfig mandala; /* UI-owned project state; never used by audio DSP. */
    unsigned performance_transport; /* ARP=1, SisterTracker=2, Mosaic=4; project setting. */
    uint8_t output_channels;
    TsSisterTap selected_tap;
    TsSisterDestinationStatus destination_status;
    uint16_t capture_transient_source_mask;
    int enabled;
    int rolling;
    int held;
    int monitor_enabled;
    int input_available;
    int live_link_available;
    int source_target_conflict;
    int callback_failed;
    int parameters_published;
    float monitor_dry_current;
    float monitor_wet_current;
    TsSisterRamp source_gain[TS_SISTER_SOURCE_COUNT];
    TsSisterRamp source_route[TS_SISTER_SOURCE_COUNT];
    TsSisterRamp monitor_route;
    TsSisterRamp direct_tile_route;
    TsSisterRamp ordinary_fx_return_gain;
    TsSisterRamp master_output_gain;
    float master_feedback_current;
    TsStereoFrame master_feedback_previous;
    float fallout_feedback_current;
    TsStereoFrame fallout_feedback_previous;
    float output_level[2];
    float output_peak_hold[2];
    uint32_t output_peak_hold_frames[2];
    uint32_t output_clip_hold_frames[2];
    float limiter_gain_reduction_db;
    float limiter_input_peak;
    /* UI/controller performance-safety state; never read by the callback. */
    uint64_t parameter_locks;
    uint64_t parameter_locks_high;
    char selected_preset[48];
    int selected_preset_modified;
    TsSisterRoutingSnapshotAtomic snapshot;
    TsSisterWavePublisher waveform;
    size_t waveform_capacity_frames;
    uint32_t snapshot_batch_depth;
    int snapshot_pending;
} TsSisterRuntime;

void ts_sister_runtime_init(TsSisterRuntime *runtime);
/* Stage a lossless ordinary serial-chain import without changing live DSP.
   Unsupported topologies return 0 and leave controls untouched. */
int ts_sister_runtime_matrix_import(const TsSisterRuntime *runtime,
    TsMatrixControls *controls, char *error, size_t error_size);
void ts_sister_runtime_free(TsSisterRuntime *runtime);
int ts_sister_runtime_enable(TsSisterRuntime *runtime, uint32_t sample_rate,
                             uint8_t output_channels,
                             uint8_t buffer_channels,
                             double duration_seconds,
                             char *error, size_t error_size);
void ts_sister_runtime_disable(TsSisterRuntime *runtime);
/* Live power handoff: prepare tape storage away from the audio lock. Engines
   must already be configured for the same output rate. Activate exchanges
   the prepared machine for the old one; deactivate returns the old machine.
   Exclude the callback during either handoff, then free the returned storage
   after unlocking. Neither operation resets the independent keyboard voices. */
int ts_sister_runtime_activate(TsSisterRuntime *runtime,
                               TsSisterMachine *prepared, uint8_t output_channels,
                               char *error, size_t error_size);
void ts_sister_runtime_deactivate(TsSisterRuntime *runtime,
                                  TsSisterMachine *retired);
int ts_sister_runtime_reconfigure(TsSisterRuntime *runtime,
                                  uint32_t sample_rate,
                                  uint8_t output_channels,
                                  char *error, size_t error_size);
TsStereoFrame ts_sister_runtime_process_ordinary_post_fx(
    TsSisterRuntime *runtime, TsStereoFrame input);
TsStereoFrame ts_sister_runtime_process_output(TsSisterRuntime *runtime,
                                               TsStereoFrame input);
void ts_sister_runtime_configure_limiter(TsSisterRuntime *runtime,
                                         int enabled, float ceiling_db,
                                         float lookahead_ms,
                                         float release_ms);
void ts_sister_runtime_set_limiter_enabled(TsSisterRuntime *runtime,
                                           int enabled);
void ts_sister_runtime_set_master_output_gain(TsSisterRuntime *runtime,
                                              float gain);
void ts_sister_runtime_set_parameters(TsSisterRuntime *runtime,
                                      const TsSisterParameters *parameters);
/* Recall tape controls without touching Pedalboard, Fallout, Prism or FX MIX.
   Caller excludes the callback, as for the full parameter setter. */
void ts_sister_runtime_recall_machine_preset(
    TsSisterRuntime *runtime, const TsSisterParameters *parameters);
/* Exclude the callback while editing, as for parameters. Publishes UI state
   immediately even when the output device is stopped or unavailable. */
void ts_sister_runtime_set_insert(TsSisterRuntime *runtime,const TsInsertControls *controls);
void ts_sister_runtime_publish_router(TsSisterRuntime *runtime);
void ts_sister_runtime_set_router(TsSisterRuntime *runtime,const TsRouterControls *controls);
void ts_sister_runtime_recall_fallout_preset(
    TsSisterRuntime *runtime, const TsSisterFalloutControls *controls);
void ts_sister_runtime_set_selected_preset(TsSisterRuntime *runtime,
                                           const char *name);
void ts_sister_runtime_mark_selected_preset_modified(TsSisterRuntime *runtime);
void ts_sister_runtime_set_rolling(TsSisterRuntime *runtime, int rolling);
void ts_sister_runtime_set_hold(TsSisterRuntime *runtime, int held);
void ts_sister_runtime_set_monitor(TsSisterRuntime *runtime, int enabled);
int ts_sister_runtime_request_clear(TsSisterRuntime *runtime);
int ts_sister_runtime_can_clear(const TsSisterRuntime *runtime);
int ts_sister_runtime_perform_clear(TsSisterRuntime *runtime);
void ts_sister_runtime_set_sources(TsSisterRuntime *runtime,
                                   uint8_t source_switches);
uint8_t ts_sister_runtime_sources(const TsSisterRuntime *runtime);
float ts_sister_runtime_source_route(const TsSisterRuntime *runtime,
                                     int source_index);
float ts_sister_runtime_direct_tile_route(const TsSisterRuntime *runtime);
int ts_sister_runtime_owns_direct_tile_bus(const TsSisterRuntime *runtime);

int ts_sister_runtime_set_page(TsSisterRuntime *runtime, size_t page,
                               const TsInstrument *instrument);
uint16_t ts_sister_runtime_source_mask(const TsSisterRuntime *runtime);
TsSisterTileShiftResult ts_sister_runtime_shift_sample_tile(
    TsSisterRuntime *runtime, TsInstrument *instrument, int slot,
    char *status, size_t status_size);
int ts_sister_runtime_tiles_insert_active(const TsSisterRuntime *runtime);
int ts_sister_runtime_set_source_slot(TsSisterRuntime *runtime,
                                      const TsInstrument *instrument,
                                      int slot, int selected);
int ts_sister_runtime_toggle_source_slot(TsSisterRuntime *runtime,
                                         const TsInstrument *instrument,
                                         int slot);
int ts_sister_runtime_replace_source_slot(TsSisterRuntime *runtime,
                                          const TsInstrument *instrument,
                                          int slot);
void ts_sister_runtime_clear_source_mask(TsSisterRuntime *runtime);
uint16_t ts_sister_runtime_validate_source_mask(
    TsSisterRuntime *runtime, const TsInstrument *instrument);
void ts_sister_runtime_prepare_slot_replacement(TsSisterRuntime *runtime,
                                                int slot);
void ts_sister_runtime_sync_sources(TsSisterRuntime *runtime,
                                    const TsInstrument *instrument,
                                    int output_rate);

int ts_sister_runtime_note_on(TsSisterRuntime *runtime,
                              const TsInstrument *instrument,
                              const TsNoteEvent *event, int latched,
                              int output_rate);
int ts_sister_runtime_release_latched_note(TsSisterRuntime *runtime,
                                           const TsNoteEvent *event);
void ts_sister_runtime_note_off(TsSisterRuntime *runtime,
                                const TsNoteEvent *event);
void ts_sister_runtime_release_midi_channel(TsSisterRuntime *runtime,
                                            int channel);
void ts_sister_runtime_panic(TsSisterRuntime *runtime);

TsSisterRuntimeFrame ts_sister_runtime_process_frame(
    TsSisterRuntime *runtime, const TsSisterSourceFrames *sources);
/* FILE's OUT selection follows the final audible program. H1/H2/H3 retain
   their isolated internal taps for powered-Sister stem recording. */
TsStereoFrame ts_sister_runtime_file_capture_frame(
    const TsSisterRuntimeFrame *frame, TsSisterTap tap,
    TsStereoFrame final_output);
void ts_sister_runtime_begin_audio_block(TsSisterRuntime *runtime);
void ts_sister_runtime_end_audio_block(TsSisterRuntime *runtime);
/* Matrix spans use caller-owned scratch. A return of one selects the frame
   renderer for coupled histories, route edits and lifecycle crossfades. */
unsigned ts_sister_runtime_matrix_span_limit(const TsSisterRuntime *runtime,unsigned frames);
void ts_sister_runtime_matrix_span(TsSisterRuntime *runtime,
    const TsSisterSourceFrames *sources,TsSisterRuntimeFrame *output,
    float *limiter_peaks,TsMatrixSpan *scratch,unsigned frames);
void ts_sister_runtime_process_block(TsSisterRuntime *runtime,
                                     const TsSisterSourceFrames *sources,
                                     TsSisterRuntimeFrame *output,
                                     size_t frames);

int ts_sister_runtime_find_destination(const TsSisterRuntime *runtime,
                                       const TsInstrument *instrument,
                                       int preferred_slot);
int ts_sister_runtime_validate_capture_target(
    TsSisterRuntime *runtime, const TsInstrument *instrument,
    int destination_slot, uint16_t transient_capture_sources, int overdub,
    char *error, size_t error_size);
int ts_sister_runtime_install_prepared_capture(
    TsSisterRuntime *runtime, const TsInstrument *instrument,
    TsCaptureRecorder *prepared, TsSisterTap tap,
    uint16_t transient_capture_sources, char *error, size_t error_size);
int ts_sister_runtime_arm_capture(TsSisterRuntime *runtime,
                                  const TsInstrument *instrument,
                                  int destination_slot,
                                  size_t capacity_frames,
                                  uint32_t sample_rate, uint8_t channels,
                                  TsSisterTap tap,
                                  uint16_t transient_capture_sources,
                                  char *error, size_t error_size);
int ts_sister_runtime_arm_overdub(TsSisterRuntime *runtime,
                                  const TsInstrument *instrument,
                                  int destination_slot,
                                  size_t capacity_frames,
                                  uint32_t sample_rate, TsSisterTap tap,
                                  uint16_t transient_capture_sources,
                                  char *error, size_t error_size);
int ts_sister_runtime_trigger_capture(TsSisterRuntime *runtime,
                                      char *error, size_t error_size);
int ts_sister_runtime_stop_capture(TsSisterRuntime *runtime,
                                   char *error, size_t error_size);
int ts_sister_runtime_cancel_capture(TsSisterRuntime *runtime);
int ts_sister_runtime_commit_capture(TsSisterRuntime *runtime,
                                     TsInstrument *instrument,
                                     int auto_resize,
                                     char *error, size_t error_size);

void ts_sister_runtime_input_available(TsSisterRuntime *runtime,
                                       int available);
void ts_sister_runtime_live_link_available(TsSisterRuntime *runtime,
                                           int available);
void ts_sister_runtime_project_close(TsSisterRuntime *runtime);
void ts_sister_runtime_fail_silent(TsSisterRuntime *runtime,
                                   uint32_t warning);
int ts_sister_runtime_get_snapshot(const TsSisterRuntime *runtime,
                                   TsSisterRoutingSnapshot *snapshot);
int ts_sister_runtime_get_wave_snapshot(const TsSisterRuntime *runtime,
                                        TsSisterWaveSnapshot *snapshot);
const char *ts_sister_tap_name(TsSisterTap tap);

#endif
