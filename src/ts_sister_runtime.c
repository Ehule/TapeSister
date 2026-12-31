#include "tapesister/profile.h"
#include "tapesister/sister_runtime.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void runtime_error(char *error, size_t error_size, const char *message)
{
    if (error != NULL && error_size > 0u)
        snprintf(error, error_size, "%s", message != NULL ? message : "");
}

static TsStereoFrame frame_add(TsStereoFrame a, TsStereoFrame b)
{
    return ts_stereo_frame_sanitize_inline(
        (TsStereoFrame){a.l + b.l, a.r + b.r});
}

static TsStereoFrame frame_scale(TsStereoFrame value, float gain)
{
    if (!isfinite(gain)) gain = 0.0f;
    return ts_stereo_frame_sanitize_inline(
        (TsStereoFrame){value.l * gain, value.r * gain});
}

static TsStereoFrame frame_effect_return(TsStereoFrame dry,
                                         TsStereoFrame processed,
                                         float gain)
{
    TsStereoFrame result = {
        dry.l + (processed.l - dry.l) * gain,
        dry.r + (processed.r - dry.r) * gain
    };
    return ts_stereo_frame_sanitize_inline(result);
}

static float frame_peak(TsStereoFrame value)
{
    float left;
    float right;
    value = ts_stereo_frame_sanitize_inline(value);
    left = fabsf(value.l);
    right = fabsf(value.r);
    return left > right ? left : right;
}

static float monitor_approach(float current, float target, uint32_t sample_rate)
{
    float coefficient;
    if (!isfinite(current)) current = target;
    if (!isfinite(target)) target = 0.0f;
    if (target < 0.0f) target = 0.0f;
    if (target > 1.0f) target = 1.0f;
    if (sample_rate == 0u) return target;
    coefficient = 1.0f - expf(-1.0f / (0.020f * (float)sample_rate));
    current += (target - current) * coefficient;
    return fabsf(target - current) < 0.000001f ? target : current;
}

static void output_meter_update(TsSisterRuntime *runtime,
                                TsStereoFrame output,
                                float pre_limiter_peak)
{
    float sample[2];
    float level_release;
    float peak_release;
    uint32_t sample_rate;
    if (runtime == NULL) return;
    sample_rate = runtime->limiter.sample_rate;
    if (sample_rate == 0u) sample_rate = runtime->machine.buffer.sample_rate;
    if (sample_rate == 0u) sample_rate = 48000u;
    sample[0] = fabsf(isfinite(output.l) ? output.l : 0.0f);
    sample[1] = fabsf(isfinite(output.r) ? output.r : 0.0f);
    level_release = 1.0f / (0.30f * (float)sample_rate);
    peak_release = 1.0f / (0.75f * (float)sample_rate);
    for (int channel = 0; channel < 2; ++channel) {
        if (sample[channel] >= runtime->output_level[channel])
            runtime->output_level[channel] = sample[channel];
        else {
            runtime->output_level[channel] -= level_release;
            if (runtime->output_level[channel] < sample[channel])
                runtime->output_level[channel] = sample[channel];
        }
        if (sample[channel] >= runtime->output_peak_hold[channel]) {
            runtime->output_peak_hold[channel] = sample[channel];
            runtime->output_peak_hold_frames[channel] =
                (uint32_t)(0.75f * (float)sample_rate);
        } else if (runtime->output_peak_hold_frames[channel] != 0u) {
            --runtime->output_peak_hold_frames[channel];
        } else {
            runtime->output_peak_hold[channel] -= peak_release;
            if (runtime->output_peak_hold[channel] <
                runtime->output_level[channel])
                runtime->output_peak_hold[channel] =
                    runtime->output_level[channel];
        }
        if (pre_limiter_peak >= 1.0f)
            runtime->output_clip_hold_frames[channel] = sample_rate * 2u;
        else if (runtime->output_clip_hold_frames[channel] != 0u)
            --runtime->output_clip_hold_frames[channel];
    }
}

static void runtime_ramp_reset(TsSisterRamp *ramp, float value)
{
    if (ramp == NULL) return;
    ramp->current = value;
    ramp->target = value;
    ramp->step = 0.0f;
    ramp->remaining = 0u;
}

static void runtime_ramp_set(TsSisterRamp *ramp, float target,
                             uint32_t sample_rate)
{
    uint32_t frames;
    if (ramp == NULL) return;
    if (!isfinite(target)) target = 0.0f;
    frames = sample_rate > 0u ? (uint32_t)ceilf(sample_rate * 0.020f) : 0u;
    if (frames != 0u && target == ramp->target) return;
    ramp->target = target;
    if (frames == 0u || fabsf(target - ramp->current) <= FLT_EPSILON) {
        runtime_ramp_reset(ramp, target);
        return;
    }
    ramp->step = (target - ramp->current) / (float)frames;
    ramp->remaining = frames;
}

static float runtime_ramp_advance(TsSisterRamp *ramp)
{
    if (ramp == NULL) return 0.0f;
    if (ramp->remaining > 0u) {
        ramp->current += ramp->step;
        --ramp->remaining;
        if (ramp->remaining == 0u) ramp->current = ramp->target;
    }
    return ramp->current;
}

static uint32_t float_bits(float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static float bits_float(uint32_t bits)
{
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static void snapshot_atomic_init(TsSisterRoutingSnapshotAtomic *snapshot)
{
    if (snapshot == NULL) return;
    atomic_init(&snapshot->visual_enabled,0);
    for(int i=0;i<TS_SISTER_FX_SNAPSHOT_VALUES;++i)atomic_init(&snapshot->visual_fx[i],0);
    for(int i=0;i<4;++i){atomic_init(&snapshot->insert_ports[i],0);atomic_init(&snapshot->insert_values[i],0);}
    for(int i=0;i<TS_ROUTER_COUNT+6+TS_SOURCE_SENDS*6;++i)atomic_init(&snapshot->router_state[i],0);
    for(int i=0;i<TS_ROUTER_COUNT*2+2;++i)atomic_init(&snapshot->router_peaks[i],float_bits(0));
    for(int i=0;i<8+TS_ROUTER_COUNT*2;++i)atomic_init(&snapshot->router_perf_int[i],0);
    for(int i=0;i<1+TS_ROUTER_COUNT;++i)atomic_init(&snapshot->router_perf_float[i],0);
    atomic_init(&snapshot->prism_valid, 0);
    atomic_init(&snapshot->prism_seq_lens, 0);
    for(int i=0;i<10;++i)atomic_init(&snapshot->prism_matrix_int[i],0);
    for(int i=0;i<4;++i)atomic_init(&snapshot->prism_matrix_float[i],float_bits(0));
    atomic_init(&snapshot->prism_morph, float_bits(0));
    atomic_init(&snapshot->prism_group_octave, float_bits(0));
    atomic_init(&snapshot->prism_wet, 0);
    atomic_init(&snapshot->prism_dry, float_bits(1));
    for (int i = 0; i < TS_PRISM_LENSES; ++i)
        for (int j = 0; j < 6; ++j) atomic_init(&snapshot->prism_lens[i][j], 0);
    atomic_init(&snapshot->revision, 0u);
    atomic_init(&snapshot->enabled, 0);
    atomic_init(&snapshot->rolling, 1);
    atomic_init(&snapshot->held, 0);
    atomic_init(&snapshot->monitor_enabled, 0);
    atomic_init(&snapshot->live_link_available, 0);
    atomic_init(&snapshot->source_switches, 0u);
    atomic_init(&snapshot->source_mask, 0u);
    atomic_init(&snapshot->active_page, 0u);
    atomic_init(&snapshot->active_source_voices, 0);
    atomic_init(&snapshot->selected_tap, TS_SISTER_TAP_MIX);
    atomic_init(&snapshot->capture_state, TS_CAPTURE_IDLE);
    atomic_init(&snapshot->capture_destination, -1);
    atomic_init(&snapshot->capture_recorded_frames, 0u);
    atomic_init(&snapshot->capture_capacity_frames, 0u);
    atomic_init(&snapshot->destination_status, TS_SISTER_DESTINATION_NONE);
    atomic_init(&snapshot->source_input_peak_bits, float_bits(0.0f));
    for (int tap = 0; tap < TS_SISTER_TAP_COUNT; ++tap)
        atomic_init(&snapshot->tap_peak_bits[tap], float_bits(0.0f));
    for (int channel = 0; channel < 2; ++channel) {
        atomic_init(&snapshot->output_level_bits[channel], float_bits(0.0f));
        atomic_init(&snapshot->output_peak_hold_bits[channel],
                    float_bits(0.0f));
        atomic_init(&snapshot->output_clip[channel], 0);
    }
    atomic_init(&snapshot->limiter_enabled,
                TS_SISTER_LIMITER_DEFAULT_ENABLED);
    atomic_init(&snapshot->limiter_ceiling_db_bits,
                float_bits(TS_SISTER_LIMITER_DEFAULT_CEILING_DB));
    atomic_init(&snapshot->limiter_gain_reduction_db_bits, float_bits(0.0f));
    atomic_init(&snapshot->limiter_input_peak_bits, float_bits(0.0f));
    atomic_init(&snapshot->master_output_gain_bits, float_bits(1.0f));
    atomic_init(&snapshot->overload_count, 0u);
    atomic_init(&snapshot->warnings, 0u);
    atomic_init(&snapshot->source_target_conflict, 0);
    atomic_init(&snapshot->processed_frames, 0u);
    atomic_init(&snapshot->fallout_lfo_phase_bits, float_bits(0.0f));
    atomic_init(&snapshot->fallout_rise_phase_bits, float_bits(0.0f));
    atomic_init(&snapshot->fallout_rise_complete, 0);
    atomic_init(&snapshot->fx_transition_progress_bits, float_bits(1.0f));
    atomic_init(&snapshot->fx_transition_active, 0);
    atomic_init(&snapshot->fx_transition_source,
                TS_SISTER_FX_TRANSITION_NONE);
    atomic_init(&snapshot->fx_transition_target_enabled, 0);
    atomic_init(&snapshot->fx_transition_topology, 0);
    atomic_init(&snapshot->fx_master_transition_progress_bits, float_bits(1.0f));
    atomic_init(&snapshot->fx_master_transition_active, 0);
    atomic_init(&snapshot->fx_master_transition_target_enabled, 0);
    atomic_init(&snapshot->fallout_component_transition_progress_bits,
                float_bits(1.0f));
    atomic_init(&snapshot->fallout_component_transition_active, 0);
    atomic_init(&snapshot->fallout_component_transition_source,
                TS_SISTER_FALLOUT_TRANSITION_NONE);
    atomic_init(&snapshot->fallout_component_transition_target_enabled, 0);
    atomic_init(&snapshot->fallout_master_transition_progress_bits,
                float_bits(1.0f));
    atomic_init(&snapshot->fallout_master_transition_active, 0);
    atomic_init(&snapshot->fallout_master_transition_target_enabled, 0);
    atomic_init(&snapshot->fallout_preset_transition_progress_bits,
                float_bits(1.0f));
    atomic_init(&snapshot->fallout_preset_transition_active, 0);
}

static void publish_snapshot_impl(TsSisterRuntime *runtime)
{
    TsSisterRoutingSnapshotAtomic *snapshot;
    uint64_t revision;
    uint16_t mask = 0u;
    TsSisterFxTransitionStatus fx_transition;
    TsSisterFxTransitionStatus fx_master_transition;
    TsSisterFalloutTransitionStatus fallout_transition;
    TsSisterFalloutTransitionStatus fallout_master_transition;
    int transition_active = 0;
    float transition_progress;
    if (runtime == NULL) return;
    snapshot = &runtime->snapshot;
    revision = atomic_load_explicit(&snapshot->revision,
                                    memory_order_relaxed);
    if ((revision & 1u) != 0u) ++revision;
    atomic_store_explicit(&snapshot->revision, revision + 1u,
                          memory_order_release);
    int insert_ports[]={runtime->insert.controls.send_pair,runtime->insert.controls.return_pair,
        (int)atomic_load_explicit(&runtime->insert.input_channels,memory_order_acquire),
        (int)(runtime->insert.separate_send ? runtime->insert.send_channels : runtime->insert.output_channels)};
    float insert_values[]={runtime->insert.controls.send_db,runtime->insert.controls.return_db,
        runtime->insert.send_peak,runtime->insert.return_peak};
    for(int i=0;i<4;++i){atomic_store_explicit(&snapshot->insert_ports[i],insert_ports[i],memory_order_relaxed);
        atomic_store_explicit(&snapshot->insert_values[i],float_bits(insert_values[i]),memory_order_relaxed);}
    unsigned router_enabled=(1u<<TS_ROUTER_INSERT)|(runtime->parameters.prism.enabled?1u<<TS_ROUTER_PRISM:0)|
        (runtime->enabled?1u<<TS_ROUTER_SISTER:0)|
        (runtime->parameters.fx.enabled && runtime->parameters.fx.fallout.enabled?1u<<TS_ROUTER_FALLOUT:0)|
        (runtime->parameters.fx.enabled?1u<<TS_ROUTER_PEDALBOARD:0);
    for(int i=0;i<TS_ROUTER_COUNT;++i) {
        atomic_store_explicit(&snapshot->router_state[i],runtime->router.controls.order[i],memory_order_relaxed);
        atomic_store_explicit(&snapshot->router_peaks[i*2],float_bits(runtime->router.input_peak[i]),memory_order_relaxed);
        atomic_store_explicit(&snapshot->router_peaks[i*2+1],float_bits(runtime->router.output_peak[i]),memory_order_relaxed);
    }
    int router_state[]={runtime->router.controls.bypass_mask,runtime->router.controls.solo,(int)router_enabled,runtime->router.handoff!=0};
    for(int i=0;i<4;++i)atomic_store_explicit(&snapshot->router_state[TS_ROUTER_COUNT+i],router_state[i],memory_order_relaxed);
    atomic_store_explicit(&snapshot->router_state[TS_ROUTER_COUNT+4],runtime->router.controls.send_mask,memory_order_relaxed);
    atomic_store_explicit(&snapshot->router_state[TS_ROUTER_COUNT+5],runtime->router.controls.master_mix,memory_order_relaxed);
    for(int bus=0;bus<TS_SOURCE_SENDS;++bus) {
        const TsSourceRoute *r=&runtime->router.controls.return_route[bus];
        int fields[]={r->mode,r->speaker,r->second,r->pan,r->width,runtime->router.controls.return_level[bus]};
        for(int j=0;j<6;++j)atomic_store_explicit(&snapshot->router_state[TS_ROUTER_COUNT+6+bus*6+j],fields[j],memory_order_relaxed);
    }
    atomic_store_explicit(&snapshot->router_peaks[TS_ROUTER_COUNT*2],float_bits(runtime->router.source_peak),memory_order_relaxed);
    atomic_store_explicit(&snapshot->router_peaks[TS_ROUTER_COUNT*2+1],float_bits(runtime->router.master_peak),memory_order_relaxed);
    TsRouterView rv=ts_router_view(&runtime->router);
    int ri[]={rv.running,rv.step,rv.state,rv.missing,rv.restore_valid,
        (int)runtime->router.transport.base.bypass_mask,runtime->router.transport.base.solo,rv.manual_override};
    for(int i=0;i<8;++i)atomic_store_explicit(&snapshot->router_perf_int[i],ri[i],memory_order_relaxed);
    atomic_store_explicit(&snapshot->router_perf_float[0],float_bits(rv.remaining),memory_order_relaxed);
    for(int i=0;i<TS_ROUTER_COUNT;++i) {
        atomic_store_explicit(&snapshot->router_perf_int[8+i*2],rv.timer_kind[i],memory_order_relaxed);
        atomic_store_explicit(&snapshot->router_perf_int[9+i*2],rv.timer_after[i],memory_order_relaxed);
        atomic_store_explicit(&snapshot->router_perf_float[1+i],float_bits(rv.timer_remaining[i]),memory_order_relaxed);
    }
    /* Existing block publication; closed/frozen visuals only cost the gate.
       All expensive interpretation remains on the UI/renderer side. */
#if ATOMIC_INT_LOCK_FREE == 2
    if(atomic_load_explicit(&snapshot->visual_enabled,memory_order_relaxed)) {
        TsSisterFxView fx=ts_sister_post_fx_view(&runtime->post_fx);
        for(int i=0;i<TS_SISTER_FX_TYPE_COUNT-1;++i)for(int j=0;j<3;++j)
            atomic_store_explicit(&snapshot->visual_fx[i*3+j],float_bits(fx.value[i][j]),memory_order_relaxed);
        float board=runtime->matrix.controls.enabled?runtime->matrix.output_peak[TS_MATRIX_BOARD]:runtime->router.output_peak[TS_ROUTER_PEDALBOARD];
        /* PRE/head slots can sound through Sister without a BOARD connection. */
        float sister=runtime->matrix.controls.enabled?runtime->matrix.output_peak[TS_MATRIX_SISTER]:runtime->router.output_peak[TS_ROUTER_SISTER];
        int local=0;
        for(int i=0;i<TS_SISTER_FX_SLOT_COUNT;++i) {
            const TsSisterFxSlotState *slot=&runtime->post_fx.slot[i];
            local|=(slot->active.placement & ~TS_SISTER_FX_PLACE_POST)!=0;
            if(slot->has_pending)local|=(slot->pending.placement & ~TS_SISTER_FX_PLACE_POST)!=0;
        }
        if(local)board=fmaxf(board,sister);
        float prism_peak=runtime->matrix.controls.enabled?runtime->matrix.output_peak[TS_MATRIX_PRISM]:runtime->router.output_peak[TS_ROUTER_PRISM];
        atomic_store_explicit(&snapshot->visual_fx[TS_SISTER_FX_VIEW_VALUES],float_bits(board),memory_order_relaxed);
        atomic_store_explicit(&snapshot->visual_fx[TS_SISTER_FX_VIEW_VALUES+1],float_bits(prism_peak),memory_order_relaxed);
    }
#endif
    TsPrismView prism = ts_prism_view(&runtime->prism);
    int matrix_int[]={prism.matrix_active,prism.matrix_running,prism.matrix_step,prism.matrix_waiting,
        prism.matrix_from,prism.matrix_to,prism.matrix_missing,
        prism.matrix_lenses,prism.matrix_input_shape,prism.matrix_output_shape};
    float matrix_float[]={prism.matrix_progress,prism.matrix_morph,prism.matrix_step_seconds,prism.matrix_morph_seconds};
    for(int i=0;i<10;++i)atomic_store_explicit(&snapshot->prism_matrix_int[i],matrix_int[i],memory_order_relaxed);
    for(int i=0;i<4;++i)atomic_store_explicit(&snapshot->prism_matrix_float[i],float_bits(matrix_float[i]),memory_order_relaxed);
    atomic_store_explicit(&snapshot->prism_seq_lens, prism.seq_lens, memory_order_relaxed);
    atomic_store_explicit(&snapshot->prism_morph, float_bits(prism.morph), memory_order_relaxed);
    atomic_store_explicit(&snapshot->prism_group_octave, float_bits(prism.group_octave), memory_order_relaxed);
    atomic_store_explicit(&snapshot->prism_valid, prism.valid, memory_order_relaxed);
    atomic_store_explicit(&snapshot->prism_wet, float_bits(prism.wet), memory_order_relaxed);
    atomic_store_explicit(&snapshot->prism_dry, float_bits(prism.dry), memory_order_relaxed);
    for (int i = 0; i < TS_PRISM_LENSES; ++i) {
        float values[6] = {prism.lens[i].cents, prism.lens[i].delay_ms,
                           prism.lens[i].pan, prism.lens[i].level,
                           prism.lens[i].refraction_cents, prism.lens[i].refraction_pan};
        for (int j = 0; j < 6; ++j)
            atomic_store_explicit(&snapshot->prism_lens[i][j], float_bits(values[j]), memory_order_relaxed);
    }
    if (runtime->active_page < TS_SISTER_RUNTIME_PAGE_LIMIT)
        mask = runtime->page_source_masks[runtime->active_page];
    atomic_store_explicit(&snapshot->enabled, runtime->enabled,
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->rolling, runtime->rolling,
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->held, runtime->held,
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->monitor_enabled,
                          runtime->monitor_enabled, memory_order_relaxed);
    atomic_store_explicit(&snapshot->live_link_available,
                          runtime->live_link_available,
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->source_switches,
                          runtime->source_switches, memory_order_relaxed);
    atomic_store_explicit(&snapshot->source_mask, mask,
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->active_page, runtime->active_page,
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->active_source_voices,
                          ts_performance_count(&runtime->performance),
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->selected_tap, runtime->selected_tap,
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->capture_state,
                          atomic_load_explicit(&runtime->capture.state,
                                               memory_order_relaxed),
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->capture_destination,
                          runtime->capture.destination_slot,
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->capture_recorded_frames,
                          runtime->capture.recorded_frames,
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->capture_capacity_frames,
                          runtime->capture.capacity_frames,
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->destination_status,
                          runtime->destination_status,
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->source_input_peak_bits,
                          float_bits(frame_peak(runtime->last_frame.input)),
                          memory_order_relaxed);
    for (int tap = 0; tap < TS_SISTER_TAP_COUNT; ++tap)
        atomic_store_explicit(&snapshot->tap_peak_bits[tap],
                              float_bits(frame_peak(runtime->last_frame.tap[tap])),
                              memory_order_relaxed);
    for (int channel = 0; channel < 2; ++channel) {
        atomic_store_explicit(&snapshot->output_level_bits[channel],
                              float_bits(runtime->output_level[channel]),
                              memory_order_relaxed);
        atomic_store_explicit(&snapshot->output_peak_hold_bits[channel],
                              float_bits(runtime->output_peak_hold[channel]),
                              memory_order_relaxed);
        atomic_store_explicit(&snapshot->output_clip[channel],
                              runtime->output_clip_hold_frames[channel] != 0u,
                              memory_order_relaxed);
    }
    atomic_store_explicit(&snapshot->limiter_enabled,
                          runtime->limiter.enabled, memory_order_relaxed);
    atomic_store_explicit(&snapshot->limiter_ceiling_db_bits,
                          float_bits(runtime->limiter.ceiling_db),
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->limiter_gain_reduction_db_bits,
                          float_bits(runtime->limiter_gain_reduction_db),
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->limiter_input_peak_bits,
                          float_bits(runtime->limiter_input_peak),
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->master_output_gain_bits,
                          float_bits(runtime->master_output_gain.target),
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->overload_count,
                          runtime->enabled ? runtime->machine.overload_count : 0u,
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->warnings, runtime->warnings,
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->source_target_conflict,
                          runtime->source_target_conflict,
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->processed_frames,
                          runtime->processed_frames, memory_order_relaxed);
    atomic_store_explicit(&snapshot->fallout_lfo_phase_bits,
                          float_bits((float)runtime->fallout.lfo_phase),
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->fallout_rise_phase_bits,
                          float_bits(runtime->fallout.rise_value),
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->fallout_rise_complete,
                          runtime->fallout.rise_one_shot_complete,
                          memory_order_relaxed);
    fx_transition =
        ts_sister_post_fx_effect_transition_status(&runtime->post_fx);
    atomic_store_explicit(&snapshot->fx_transition_progress_bits,
                          float_bits(fx_transition.progress),
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->fx_transition_active,
                          fx_transition.active,
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->fx_transition_source,
                          fx_transition.source, memory_order_relaxed);
    atomic_store_explicit(&snapshot->fx_transition_target_enabled,
                          fx_transition.target_enabled, memory_order_relaxed);
    atomic_store_explicit(&snapshot->fx_transition_topology,
                          fx_transition.topology, memory_order_relaxed);
    fx_master_transition =
        ts_sister_post_fx_master_transition_status(&runtime->post_fx);
    atomic_store_explicit(&snapshot->fx_master_transition_progress_bits,
                          float_bits(fx_master_transition.progress),
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->fx_master_transition_active,
                          fx_master_transition.active, memory_order_relaxed);
    atomic_store_explicit(&snapshot->fx_master_transition_target_enabled,
                          fx_master_transition.target_enabled,
                          memory_order_relaxed);
    fallout_transition =
        ts_sister_fallout_component_transition_status(&runtime->fallout);
    atomic_store_explicit(
        &snapshot->fallout_component_transition_progress_bits,
        float_bits(fallout_transition.progress), memory_order_relaxed);
    atomic_store_explicit(&snapshot->fallout_component_transition_active,
                          fallout_transition.active, memory_order_relaxed);
    atomic_store_explicit(&snapshot->fallout_component_transition_source,
                          fallout_transition.source, memory_order_relaxed);
    atomic_store_explicit(
        &snapshot->fallout_component_transition_target_enabled,
        fallout_transition.target_enabled, memory_order_relaxed);
    fallout_master_transition =
        ts_sister_fallout_master_transition_status(&runtime->fallout);
    atomic_store_explicit(
        &snapshot->fallout_master_transition_progress_bits,
        float_bits(fallout_master_transition.progress), memory_order_relaxed);
    atomic_store_explicit(&snapshot->fallout_master_transition_active,
                          fallout_master_transition.active,
                          memory_order_relaxed);
    atomic_store_explicit(&snapshot->fallout_master_transition_target_enabled,
                          fallout_master_transition.target_enabled,
                          memory_order_relaxed);
    transition_progress = ts_sister_fallout_preset_transition_progress(
        &runtime->fallout, &transition_active);
    atomic_store_explicit(&snapshot->fallout_preset_transition_progress_bits,
                          float_bits(transition_progress), memory_order_relaxed);
    atomic_store_explicit(&snapshot->fallout_preset_transition_active,
                          transition_active, memory_order_relaxed);
    atomic_store_explicit(&snapshot->revision, revision + 2u,
                          memory_order_release);
}

static void publish_snapshot(TsSisterRuntime *runtime)
{
    uint64_t started = ts_profile_begin(TS_PROF_SNAPSHOT);
    publish_snapshot_impl(runtime);
    ts_profile_end(TS_PROF_SNAPSHOT, started);
}

static void publish_frame_snapshot(TsSisterRuntime *runtime)
{
    if (runtime == NULL) return;
    if (runtime->snapshot_batch_depth != 0u) {
        runtime->snapshot_pending = 1;
        return;
    }
    publish_snapshot(runtime);
}

void ts_sister_runtime_begin_audio_block(TsSisterRuntime *runtime)
{
    if (runtime == NULL) return;
    if (runtime->snapshot_batch_depth != UINT32_MAX)
        ++runtime->snapshot_batch_depth;
    ts_sister_machine_begin_audio_block(&runtime->machine);
}

void ts_sister_runtime_set_insert(TsSisterRuntime *runtime,const TsInsertControls *controls)
{
    if(!runtime || !controls)return;
    ts_insert_set(&runtime->insert,controls);publish_snapshot(runtime);
}

void ts_sister_runtime_publish_router(TsSisterRuntime *runtime)
{ publish_snapshot(runtime); }

void ts_sister_runtime_set_router(TsSisterRuntime *runtime,const TsRouterControls *controls)
{
    if(!runtime || !controls)return;
    ts_router_set(&runtime->router,controls);publish_snapshot(runtime);
}

void ts_sister_runtime_end_audio_block(TsSisterRuntime *runtime)
{
    if (runtime == NULL || runtime->snapshot_batch_depth == 0u) return;
    ts_sister_machine_end_audio_block(&runtime->machine);
    --runtime->snapshot_batch_depth;
    runtime->limiter_gain_reduction_db =
        ts_sister_limiter_gain_reduction_db(&runtime->limiter);
    if (runtime->snapshot_batch_depth == 0u && runtime->snapshot_pending) {
        runtime->snapshot_pending = 0;
        publish_snapshot(runtime);
    }
}

static uint8_t source_bit(int source_index)
{
    static const uint8_t bits[TS_SISTER_SOURCE_COUNT] = {
        TS_SISTER_SOURCE_TILES, TS_SISTER_SOURCE_FM,
        TS_SISTER_SOURCE_EXT, TS_SISTER_SOURCE_PREVIEW,
        TS_SISTER_SOURCE_TAPEHEAD, TS_SISTER_SOURCE_TRACK
    };
    return source_index >= 0 && source_index < TS_SISTER_SOURCE_COUNT ?
           bits[source_index] : 0u;
}

static float source_route_target(const TsSisterRuntime *runtime,
                                 int source_index)
{
    uint8_t bit;
    if (runtime == NULL) return 0.0f;
    bit = source_bit(source_index);
    if ((runtime->source_switches & bit) == 0u) return 0.0f;
    if (bit == TS_SISTER_SOURCE_EXT && !runtime->input_available) return 0.0f;
    if (bit == TS_SISTER_SOURCE_TAPEHEAD && !runtime->live_link_available)
        return 0.0f;
    return 1.0f;
}

static TsStereoFrame selected_tap(const TsSisterRuntimeFrame *frame,
                                  TsSisterTap tap)
{
    if (frame == NULL || tap < 0 || tap >= TS_SISTER_TAP_COUNT)
        return (TsStereoFrame){0.0f, 0.0f};
    return frame->tap[tap];
}

TsStereoFrame ts_sister_runtime_file_capture_frame(
    const TsSisterRuntimeFrame *frame, TsSisterTap tap,
    TsStereoFrame final_output)
{
    if (tap <= TS_SISTER_TAP_MIX || tap >= TS_SISTER_TAP_COUNT)
        return ts_stereo_frame_sanitize_inline(final_output);
    return ts_stereo_frame_sanitize_inline(selected_tap(frame, tap));
}

static TsBankCaptureKind capture_kind_for_tap(TsSisterTap tap)
{
    if (tap == TS_SISTER_TAP_H1) return TS_BANK_CAPTURE_SISTER_H1;
    if (tap == TS_SISTER_TAP_H2) return TS_BANK_CAPTURE_SISTER_H2;
    if (tap == TS_SISTER_TAP_H3) return TS_BANK_CAPTURE_SISTER_H3;
    return TS_BANK_CAPTURE_SISTER_MIX;
}

void ts_sister_runtime_init(TsSisterRuntime *runtime)
{
    if (runtime == NULL) return;
    memset(runtime, 0, sizeof(*runtime));
    ts_sister_parameters_default(&runtime->parameters, 48000u);
    ts_prism_set_controls(&runtime->prism, &runtime->parameters.prism);
    ts_performance_init(&runtime->performance);
    ts_capture_init(&runtime->capture);
    ts_sister_limiter_init(&runtime->limiter);
    ts_master_eq_init(&runtime->master_eq);
    ts_compressor_init(&runtime->compressor);
    ts_eq_spectrum_init(&runtime->eq_spectrum);
    for(int i=0;i<TS_SISTER_FX_LOCATION_COUNT;++i)ts_eq_spectrum_init(&runtime->effect_eq_spectrum[i]);
    ts_router_init(&runtime->router);
    ts_mandala_default(&runtime->mandala);
    ts_matrix_effects_init(&runtime->matrix_effects);
    ts_matrix_init(&runtime->matrix);ts_matrix_layout_default(&runtime->matrix_layout);runtime->performance_transport=1;
    ts_performance_mixer_default(&runtime->performance_mixer);
    ts_master_clock_default(&runtime->clock_controls);
    for(int i=0;i<4;++i)runtime->performance_gain_current[i]=1;
    ts_insert_init(&runtime->insert);
    ts_spatial_init(&runtime->spatial);
    runtime->rolling = 1;
    runtime->input_available = 1;
    runtime->live_link_available = 0;
    runtime->monitor_dry_current = 1.0f;
    runtime->monitor_wet_current = 1.0f;
    runtime_ramp_reset(&runtime->source_gain[0],
                       runtime->parameters.tiles_gain);
    runtime_ramp_reset(&runtime->source_gain[1],
                       runtime->parameters.fm_gain);
    runtime_ramp_reset(&runtime->source_gain[2],
                       runtime->parameters.external_gain);
    runtime_ramp_reset(&runtime->source_gain[3],
                       runtime->parameters.preview_gain);
    runtime_ramp_reset(&runtime->source_gain[4],
                       runtime->parameters.tapehead_gain);
    runtime_ramp_reset(&runtime->source_gain[5], 1.0f);
    for (int source_index = 0; source_index < TS_SISTER_SOURCE_COUNT;
         ++source_index)
        runtime_ramp_reset(&runtime->source_route[source_index], 0.0f);
    runtime_ramp_reset(&runtime->monitor_route, 0.0f);
    runtime_ramp_reset(&runtime->direct_tile_route, 0.0f);
    runtime_ramp_reset(&runtime->ordinary_fx_return_gain,
                       runtime->parameters.fx_return_gain);
    runtime_ramp_reset(&runtime->master_output_gain, 1.0f);
    runtime->selected_tap = TS_SISTER_TAP_MIX;
    runtime->destination_status = TS_SISTER_DESTINATION_NONE;
    snapshot_atomic_init(&runtime->snapshot);
    ts_sister_wave_publisher_init(&runtime->waveform);
    publish_snapshot(runtime);
}

void ts_sister_runtime_free(TsSisterRuntime *runtime)
{
    if (runtime == NULL) return;
    ts_matrix_effects_free(&runtime->matrix_effects);
    ts_insert_free(&runtime->insert);
    ts_spatial_free(&runtime->spatial);
    ts_prism_free(&runtime->prism);
    ts_sister_machine_free(&runtime->machine);
    ts_sister_fallout_free(&runtime->fallout);
    ts_sister_post_fx_free(&runtime->post_fx);
    ts_sister_limiter_free(&runtime->limiter);
    ts_capture_free(&runtime->capture);
    memset(runtime->page_source_masks, 0,
           sizeof(runtime->page_source_masks));
    runtime->enabled = 0;
    runtime->output_channels = 0u;
    runtime->source_switches = 0u;
    runtime->monitor_enabled = 0;
    runtime->active_page = 0u;
    runtime->processed_frames = 0u;
    runtime->last_frame = (TsSisterRuntimeFrame){0};
    ts_performance_free(&runtime->performance);
    publish_snapshot(runtime);
}

int ts_sister_runtime_enable(TsSisterRuntime *runtime, uint32_t sample_rate,
                             uint8_t output_channels,
                             uint8_t buffer_channels,
                             double duration_seconds,
                             char *error, size_t error_size)
{
    TsSisterMachine machine;
    int cold_fx, cold_fallout;
    if (runtime == NULL || sample_rate == 0u || output_channels != 2u ||
        !ts_sample_valid_channels(buffer_channels) ||
        !isfinite(duration_seconds) || duration_seconds <= 0.0 ||
        duration_seconds > TS_SISTER_MAX_SECONDS) {
        if (runtime != NULL) {
            runtime->warnings |= TS_SISTER_WARNING_DEVICE_CONTRACT;
            publish_snapshot(runtime);
        }
        runtime_error(error, error_size,
                      "Sister requires a valid rate and stereo output contract");
        return 0;
    }
    if (!ts_prism_prepare(&runtime->prism, sample_rate)) {
        runtime_error(error, error_size, "Could not allocate Prism history");
        return 0;
    }
    ts_prism_set_controls(&runtime->prism, &runtime->parameters.prism);
    ts_master_eq_prepare(&runtime->master_eq, sample_rate);
    ts_compressor_prepare(&runtime->compressor,sample_rate);
    ts_router_prepare(&runtime->router, sample_rate);
    if(sample_rate && runtime->matrix_effects.rate!=sample_rate &&
       !ts_matrix_effects_restore(&runtime->matrix_effects,&runtime->matrix.controls,sample_rate)) {
        runtime_error(error,error_size,"Could not allocate Matrix effect instances");return 0;
    }
    ts_matrix_set(&runtime->matrix,&runtime->matrix.controls,sample_rate);
    ts_insert_prepare(&runtime->insert, sample_rate);
    memset(&machine, 0, sizeof(machine));
    cold_fx = !runtime->post_fx.ready || runtime->post_fx.sample_rate != sample_rate;
    cold_fallout = !runtime->fallout.ready || runtime->fallout.sample_rate != sample_rate;
    if ((!runtime->fallout.ready || runtime->fallout.sample_rate != sample_rate) &&
        !ts_sister_fallout_reconfigure(&runtime->fallout, sample_rate)) {
        runtime->warnings |= TS_SISTER_WARNING_ALLOCATION;
        publish_snapshot(runtime);
        runtime_error(error, error_size, "Could not allocate Fallout storage");
        return 0;
    }
    if ((!runtime->post_fx.ready || runtime->post_fx.sample_rate != sample_rate) &&
        !ts_sister_post_fx_reconfigure(&runtime->post_fx, sample_rate)) {
        runtime->warnings |= TS_SISTER_WARNING_ALLOCATION;
        publish_snapshot(runtime);
        runtime_error(error, error_size, "Could not allocate Sister FX storage");
        return 0;
    }
    if ((!runtime->limiter.ready ||
         runtime->limiter.sample_rate != sample_rate) &&
        !ts_sister_limiter_reconfigure(&runtime->limiter, sample_rate)) {
        runtime->warnings |= TS_SISTER_WARNING_ALLOCATION;
        publish_snapshot(runtime);
        runtime_error(error, error_size,
                      "Could not allocate output limiter lookahead");
        return 0;
    }
    if (!ts_sister_machine_init(&machine, sample_rate, buffer_channels,
                                duration_seconds)) {
        runtime->warnings |= TS_SISTER_WARNING_ALLOCATION;
        publish_snapshot(runtime);
        runtime_error(error, error_size,
                      "Could not allocate Sister rolling storage");
        return 0;
    }
    if (cold_fx && !ts_sister_post_fx_sync_controls(&runtime->post_fx, &runtime->parameters.fx)) {
        ts_sister_machine_free(&machine);runtime_error(error,error_size,"Could not prepare pedalboard effects");return 0;
    }
    if (cold_fallout) {
        ts_sister_fallout_sync_controls(&runtime->fallout,
                                        &runtime->parameters.fx.fallout);
        runtime->fallout_feedback_current = 0.0f;
        runtime->fallout_feedback_previous = (TsStereoFrame){0.0f, 0.0f};
    }
    int activated=ts_sister_runtime_activate(runtime,&machine,output_channels,error,error_size);
    ts_sister_machine_free(&machine);
    return activated;
}

int ts_sister_runtime_activate(TsSisterRuntime *runtime,
                               TsSisterMachine *prepared, uint8_t output_channels,
                               char *error, size_t error_size)
{
    uint32_t sample_rate=prepared ? prepared->buffer.sample_rate : 0;
    if (!runtime || !prepared || prepared==&runtime->machine || !prepared->buffer.data ||
        !sample_rate || output_channels!=2 || !runtime->prism.history ||
        runtime->prism.sample_rate!=sample_rate || !runtime->post_fx.ready ||
        runtime->post_fx.sample_rate!=sample_rate || !runtime->fallout.ready ||
        runtime->fallout.sample_rate!=sample_rate || !runtime->limiter.ready ||
        runtime->limiter.sample_rate!=sample_rate) {
        runtime_error(error,error_size,"Sister power requires prepared tape and matching audio engines");
        return 0;
    }
    TsSisterParameters parameters;
    parameters = runtime->parameters;
    if (!runtime->parameters_published)
        parameters.buffer_seconds = (float)((double)prepared->buffer.capacity_frames/sample_rate);
    ts_sister_machine_set_parameters(prepared, &parameters);
    prepared->fx_return_gain.current =
        runtime->ordinary_fx_return_gain.current;
    runtime_ramp_set(&prepared->fx_return_gain, parameters.fx_return_gain,
                     sample_rate);
    ts_sister_machine_set_rolling(prepared, runtime->rolling);
    ts_sister_machine_set_hold(prepared, runtime->held);
    TsSisterMachine previous=runtime->machine;
    runtime->machine = *prepared;
    *prepared=previous;
    runtime->parameters = runtime->machine.parameters;
    /* Global FX, Prism clocks, tails and keyboard generators keep running. */
    runtime->enabled = 1;
    runtime->output_channels = output_channels;
    runtime->callback_failed = 0;
    runtime->warnings &= ~(uint32_t)(TS_SISTER_WARNING_DEVICE_CONTRACT |
                                     TS_SISTER_WARNING_ALLOCATION |
                                     TS_SISTER_WARNING_CALLBACK);
    runtime->last_frame = (TsSisterRuntimeFrame){0};
    runtime->processed_frames = 0u;
    runtime->master_feedback_current = 0.0f;
    runtime->master_feedback_previous = (TsStereoFrame){0.0f, 0.0f};
    memset(runtime->output_level, 0, sizeof(runtime->output_level));
    memset(runtime->output_peak_hold, 0, sizeof(runtime->output_peak_hold));
    memset(runtime->output_peak_hold_frames, 0,
           sizeof(runtime->output_peak_hold_frames));
    memset(runtime->output_clip_hold_frames, 0,
           sizeof(runtime->output_clip_hold_frames));
    runtime->source_target_conflict = 0;
    runtime->destination_status = TS_SISTER_DESTINATION_NONE;
    for (int source_index = 0; source_index < TS_SISTER_SOURCE_COUNT;
         ++source_index)
        runtime_ramp_reset(&runtime->source_route[source_index],
                           source_route_target(runtime, source_index));
    runtime_ramp_reset(&runtime->monitor_route,
                       runtime->monitor_enabled ? 1.0f : 0.0f);
    runtime_ramp_reset(&runtime->direct_tile_route,
                       runtime->rolling ? 1.0f : 0.0f);
    ts_capture_free(&runtime->capture);
    ts_sister_wave_publisher_clear(&runtime->waveform, runtime->machine.buffer.channels);
    runtime->waveform_capacity_frames = runtime->machine.buffer.capacity_frames;
    publish_snapshot(runtime);
    runtime_error(error, error_size, "");
    return 1;
}

void ts_sister_runtime_disable(TsSisterRuntime *runtime)
{
    TsSisterMachine retired={0};
    ts_sister_runtime_deactivate(runtime,&retired);
    ts_sister_machine_free(&retired);
}

void ts_sister_runtime_deactivate(TsSisterRuntime *runtime,
                                  TsSisterMachine *retired)
{
    uint32_t sample_rate;
    if (runtime == NULL || retired == NULL || retired == &runtime->machine) return;
    sample_rate = runtime->machine.buffer.sample_rate != 0u ?
        runtime->machine.buffer.sample_rate :
        runtime->post_fx.ready ? runtime->post_fx.sample_rate : 48000u;
    if (runtime->enabled) {
        runtime->ordinary_fx_return_gain.current =
            runtime->machine.fx_return_gain.current;
        runtime_ramp_set(&runtime->ordinary_fx_return_gain,
                         runtime->parameters.fx_return_gain, sample_rate);
    }
    runtime->enabled = 0;
    runtime->last_frame = (TsSisterRuntimeFrame){0};
    ts_capture_free(&runtime->capture);
    *retired=runtime->machine;
    memset(&runtime->machine,0,sizeof(runtime->machine));
    ts_sister_wave_publisher_clear(&runtime->waveform, 2u);
    runtime->waveform_capacity_frames = 0u;
    runtime->output_channels = 0u;
    runtime->destination_status = TS_SISTER_DESTINATION_NONE;
    runtime->source_target_conflict = 0;
    runtime->master_feedback_current = 0.0f;
    runtime->master_feedback_previous = (TsStereoFrame){0.0f, 0.0f};
    memset(runtime->output_level, 0, sizeof(runtime->output_level));
    memset(runtime->output_peak_hold, 0, sizeof(runtime->output_peak_hold));
    memset(runtime->output_peak_hold_frames, 0,
           sizeof(runtime->output_peak_hold_frames));
    memset(runtime->output_clip_hold_frames, 0,
           sizeof(runtime->output_clip_hold_frames));
    publish_snapshot(runtime);
}

int ts_sister_runtime_reconfigure(TsSisterRuntime *runtime,
                                  uint32_t sample_rate,
                                  uint8_t output_channels,
                                  char *error, size_t error_size)
{
    if (runtime == NULL) {
        runtime_error(error, error_size, "Sister runtime is unavailable");
        return 0;
    }
    if (sample_rate != 0u && output_channels == 2u &&
        !ts_prism_prepare(&runtime->prism, sample_rate)) {
        runtime_error(error, error_size, "Could not allocate Prism history");
        return 0;
    }
    ts_prism_set_controls(&runtime->prism, &runtime->parameters.prism);
    ts_master_eq_prepare(&runtime->master_eq, sample_rate);
    ts_compressor_prepare(&runtime->compressor,sample_rate);
    ts_router_prepare(&runtime->router, sample_rate);
    if(sample_rate && runtime->matrix_effects.rate!=sample_rate &&
       !ts_matrix_effects_restore(&runtime->matrix_effects,&runtime->matrix.controls,sample_rate)) {
        runtime_error(error,error_size,"Could not allocate Matrix effect instances");return 0;
    }
    ts_matrix_set(&runtime->matrix,&runtime->matrix.controls,sample_rate);
    ts_insert_prepare(&runtime->insert, sample_rate);
    if (!runtime->enabled) {
        if (sample_rate == 0u || output_channels != 2u) {
            runtime->warnings |= TS_SISTER_WARNING_DEVICE_CONTRACT;
            publish_snapshot(runtime);
            runtime_error(error, error_size,
                          "Sister output device contract is unavailable");
            return 0;
        }
        if (!runtime->fallout.ready || runtime->fallout.sample_rate != sample_rate) {
            if (!ts_sister_fallout_reconfigure(&runtime->fallout, sample_rate)) {
                runtime->warnings |= TS_SISTER_WARNING_ALLOCATION;
                publish_snapshot(runtime);
                runtime_error(error, error_size,
                              "Could not allocate Fallout storage");
                return 0;
            }
            ts_sister_fallout_sync_controls(&runtime->fallout,
                                             &runtime->parameters.fx.fallout);
        }
        if (!runtime->post_fx.ready || runtime->post_fx.sample_rate != sample_rate) {
            if (!ts_sister_post_fx_reconfigure(&runtime->post_fx, sample_rate)) {
                runtime->warnings |= TS_SISTER_WARNING_ALLOCATION;
                publish_snapshot(runtime);
                runtime_error(error, error_size,
                              "Could not allocate post-effects storage");
                return 0;
            }
            if(!ts_sister_post_fx_sync_controls(&runtime->post_fx,&runtime->parameters.fx)) {
                runtime_error(error,error_size,"Could not prepare pedalboard effects");return 0;
            }
        }
        if (!runtime->limiter.ready ||
            runtime->limiter.sample_rate != sample_rate) {
            if (!ts_sister_limiter_reconfigure(&runtime->limiter,
                                                sample_rate)) {
                runtime->warnings |= TS_SISTER_WARNING_ALLOCATION;
                publish_snapshot(runtime);
                runtime_error(error, error_size,
                              "Could not allocate output limiter lookahead");
                return 0;
            }
        }
        runtime->output_channels = output_channels;
        runtime->warnings &= ~(uint32_t)TS_SISTER_WARNING_DEVICE_CONTRACT;
        publish_snapshot(runtime);
        runtime_error(error, error_size, "");
        return 1;
    }
    if (sample_rate == 0u || output_channels != 2u ||
        !ts_sister_fallout_reconfigure(&runtime->fallout, sample_rate) ||
        !ts_sister_post_fx_reconfigure(&runtime->post_fx, sample_rate) ||
        !ts_sister_limiter_reconfigure(&runtime->limiter, sample_rate) ||
        !ts_sister_machine_reconfigure(
            &runtime->machine, sample_rate, runtime->machine.buffer.channels,
            runtime->machine.parameters.buffer_seconds)) {
        runtime->warnings |= sample_rate == 0u || output_channels != 2u ?
            TS_SISTER_WARNING_DEVICE_CONTRACT : TS_SISTER_WARNING_ALLOCATION;
        ts_sister_runtime_disable(runtime);
        runtime_error(error, error_size,
                      "Sister restart failed; ordinary audio remains available");
        return 0;
    }
    runtime->output_channels = output_channels;
    runtime->parameters = runtime->machine.parameters;
    if(!ts_sister_post_fx_sync_controls(&runtime->post_fx,&runtime->parameters.fx)){runtime_error(error,error_size,"Could not prepare pedalboard effects");return 0;}
    ts_sister_fallout_sync_controls(&runtime->fallout,
                                    &runtime->parameters.fx.fallout);
    runtime->last_frame = (TsSisterRuntimeFrame){0};
    runtime->master_feedback_current = 0.0f;
    runtime->master_feedback_previous = (TsStereoFrame){0.0f, 0.0f};
    runtime->fallout_feedback_current = 0.0f;
    runtime->fallout_feedback_previous = (TsStereoFrame){0.0f, 0.0f};
    ts_capture_free(&runtime->capture);
    ts_performance_clear(&runtime->performance);
    ts_sister_wave_publisher_clear(&runtime->waveform,
                                   runtime->machine.buffer.channels);
    runtime->waveform_capacity_frames = runtime->machine.buffer.capacity_frames;
    runtime->warnings &= ~(uint32_t)(TS_SISTER_WARNING_DEVICE_CONTRACT |
                                     TS_SISTER_WARNING_ALLOCATION);
    publish_snapshot(runtime);
    runtime_error(error, error_size, "");
    return 1;
}

static void runtime_set_parameters(TsSisterRuntime *runtime,
                                    const TsSisterParameters *parameters,
                                    int include_global_effects)
{
    uint32_t sample_rate;
    if (runtime == NULL || parameters == NULL) return;
    runtime->parameters = *parameters;
    runtime->parameters_published = 1;
    ts_sister_parameters_sanitize(&runtime->parameters,
        runtime->post_fx.ready ? runtime->post_fx.sample_rate :
        runtime->enabled ? runtime->machine.buffer.sample_rate : 48000u);
    sample_rate = runtime->post_fx.ready ? runtime->post_fx.sample_rate :
                  runtime->enabled ? runtime->machine.buffer.sample_rate :
                  48000u;
    runtime_ramp_set(&runtime->source_gain[0],
                     runtime->parameters.tiles_gain, sample_rate);
    runtime_ramp_set(&runtime->source_gain[1],
                     runtime->parameters.fm_gain, sample_rate);
    runtime_ramp_set(&runtime->source_gain[2],
                     runtime->parameters.external_gain, sample_rate);
    runtime_ramp_set(&runtime->source_gain[3],
                     runtime->parameters.preview_gain, sample_rate);
    runtime_ramp_set(&runtime->source_gain[4],
                     runtime->parameters.tapehead_gain, sample_rate);
    runtime_ramp_set(&runtime->ordinary_fx_return_gain,
                     runtime->parameters.fx_return_gain, sample_rate);
    if (runtime->enabled) {
        ts_sister_machine_set_parameters(&runtime->machine, &runtime->parameters);
        runtime->parameters = runtime->machine.parameters;
    }
    if (include_global_effects) {
        ts_prism_set_controls(&runtime->prism, &runtime->parameters.prism);
        ts_sister_post_fx_set_controls(&runtime->post_fx, &runtime->parameters.fx);
        /* Publish sanitized, authoritative slot state back to the controller and
           persistence model after every edit. */
        runtime->parameters.fx = runtime->post_fx.controls;
        ts_sister_fallout_set_controls(&runtime->fallout,
                                       &runtime->parameters.fx.fallout);
    }
    publish_snapshot(runtime);
}

void ts_sister_runtime_set_parameters(TsSisterRuntime *runtime,
                                      const TsSisterParameters *parameters)
{
    runtime_set_parameters(runtime, parameters, 1);
}

void ts_sister_runtime_recall_machine_preset(
    TsSisterRuntime *runtime, const TsSisterParameters *parameters)
{
    if (runtime == NULL || parameters == NULL) return;
    TsSisterParameters next = *parameters;
    /* The file remains a full snapshot, but the machine page owns only tape
       controls. Do not even republish the independent effect engines: their
       live morphs, pending changes, histories and clocks must keep running. */
    next.fx = runtime->parameters.fx;
    next.prism = runtime->parameters.prism;
    next.fx_return_gain = runtime->parameters.fx_return_gain;
    runtime_set_parameters(runtime, &next, 0);
}

void ts_sister_runtime_recall_fallout_preset(
    TsSisterRuntime *runtime, const TsSisterFalloutControls *controls)
{
    TsSisterFalloutControls target;
    uint32_t sample_rate;
    if (runtime == NULL || controls == NULL) return;
    target = *controls;
    sample_rate = runtime->post_fx.ready ? runtime->post_fx.sample_rate :
                  runtime->enabled ? runtime->machine.buffer.sample_rate :
                  48000u;
    target.enabled = runtime->parameters.fx.fallout.enabled;
    target.rise_retrigger = runtime->parameters.fx.fallout.rise_retrigger + 1u;
    ts_sister_fallout_controls_sanitize(&target);
    runtime->parameters.fx.fallout = target;
    runtime->parameters_published = 1;
    ts_sister_parameters_sanitize(&runtime->parameters, sample_rate);
    if (runtime->enabled)
        runtime->machine.parameters.fx.fallout = runtime->parameters.fx.fallout;
    ts_sister_fallout_recall_preset(
        &runtime->fallout, &runtime->parameters.fx.fallout);
    publish_snapshot(runtime);
}

void ts_sister_runtime_set_selected_preset(TsSisterRuntime *runtime,
                                           const char *name)
{
    if (runtime == NULL) return;
    snprintf(runtime->selected_preset, sizeof(runtime->selected_preset),
             "%.47s", name != NULL ? name : "");
    runtime->selected_preset_modified = 0;
    publish_snapshot(runtime);
}

void ts_sister_runtime_mark_selected_preset_modified(TsSisterRuntime *runtime)
{
    if (runtime == NULL || runtime->selected_preset[0] == '\0') return;
    runtime->selected_preset_modified = 1;
    publish_snapshot(runtime);
}

void ts_sister_runtime_set_rolling(TsSisterRuntime *runtime, int rolling)
{
    uint32_t sample_rate;
    if (runtime == NULL) return;
    runtime->rolling = rolling != 0;
    sample_rate = runtime->enabled ? runtime->machine.buffer.sample_rate :
                  48000u;
    if (runtime->enabled)
        runtime_ramp_set(&runtime->direct_tile_route,
                         runtime->rolling ? 1.0f : 0.0f, sample_rate);
    else
        runtime_ramp_reset(&runtime->direct_tile_route, 0.0f);
    if (runtime->enabled)
        ts_sister_machine_set_rolling(&runtime->machine, runtime->rolling);
    publish_snapshot(runtime);
}

void ts_sister_runtime_set_hold(TsSisterRuntime *runtime, int held)
{
    if (runtime == NULL) return;
    runtime->held = held != 0;
    if (runtime->enabled)
        ts_sister_machine_set_hold(&runtime->machine, runtime->held);
    publish_snapshot(runtime);
}

void ts_sister_runtime_set_monitor(TsSisterRuntime *runtime, int enabled)
{
    uint32_t sample_rate;
    if (runtime == NULL) return;
    runtime->monitor_enabled = enabled != 0;
    sample_rate = runtime->enabled ? runtime->machine.buffer.sample_rate :
                  runtime->post_fx.ready ? runtime->post_fx.sample_rate :
                  48000u;
    if (runtime->enabled)
        runtime_ramp_set(&runtime->monitor_route,
                         runtime->monitor_enabled ? 1.0f : 0.0f,
                         sample_rate);
    else
        runtime_ramp_reset(&runtime->monitor_route, 0.0f);
    publish_snapshot(runtime);
}

int ts_sister_runtime_request_clear(TsSisterRuntime *runtime)
{
    int result;
    if (runtime == NULL || !runtime->enabled) return 0;
    result = ts_sister_machine_request_clear(&runtime->machine);
    publish_snapshot(runtime);
    return result;
}

int ts_sister_runtime_can_clear(const TsSisterRuntime *runtime)
{
    return runtime != NULL && runtime->enabled &&
           ts_sister_machine_can_clear(&runtime->machine);
}

int ts_sister_runtime_perform_clear(TsSisterRuntime *runtime)
{
    int result;
    if (runtime == NULL || !runtime->enabled) return 0;
    result = ts_sister_machine_perform_clear(&runtime->machine);
    if (result) {
        runtime->last_frame = (TsSisterRuntimeFrame){0};
        ts_sister_wave_publisher_clear(&runtime->waveform,
                                       runtime->machine.buffer.channels);
    }
    publish_snapshot(runtime);
    return result;
}

void ts_sister_runtime_set_sources(TsSisterRuntime *runtime,
                                   uint8_t source_switches)
{
    uint32_t sample_rate;
    if (runtime == NULL) return;
    runtime->source_switches = source_switches & TS_SISTER_SOURCE_ALL;
    sample_rate = runtime->enabled ? runtime->machine.buffer.sample_rate :
                  runtime->post_fx.ready ? runtime->post_fx.sample_rate :
                  48000u;
    for (int source_index = 0; source_index < TS_SISTER_SOURCE_COUNT;
         ++source_index) {
        float target = source_route_target(runtime, source_index);
        if (runtime->enabled)
            runtime_ramp_set(&runtime->source_route[source_index], target,
                             sample_rate);
        else
            runtime_ramp_reset(&runtime->source_route[source_index], target);
    }
    publish_snapshot(runtime);
}

uint8_t ts_sister_runtime_sources(const TsSisterRuntime *runtime)
{
    return runtime != NULL ? runtime->source_switches : 0u;
}

float ts_sister_runtime_source_route(const TsSisterRuntime *runtime,
                                     int source_index)
{
    float route;
    if (runtime == NULL || source_index < 0 ||
        source_index >= TS_SISTER_SOURCE_COUNT) return 0.0f;
    route = runtime->source_route[source_index].current;
    if (!isfinite(route) || route < 0.0f) return 0.0f;
    return route > 1.0f ? 1.0f : route;
}

float ts_sister_runtime_direct_tile_route(const TsSisterRuntime *runtime)
{
    float route;
    if (runtime == NULL || !runtime->enabled || runtime->callback_failed)
        return 0.0f;
    route = runtime->direct_tile_route.current;
    if (!isfinite(route) || route < 0.0f) return 0.0f;
    return route > 1.0f ? 1.0f : route;
}

int ts_sister_runtime_owns_direct_tile_bus(const TsSisterRuntime *runtime)
{
    return runtime != NULL && runtime->enabled && !runtime->callback_failed &&
           runtime->machine.rolling;
}

int ts_sister_runtime_set_page(TsSisterRuntime *runtime, size_t page,
                               const TsInstrument *instrument)
{
    if (runtime == NULL || page >= TS_SISTER_RUNTIME_PAGE_LIMIT) return 0;
    ts_performance_clear(&runtime->performance);
    runtime->active_page = page;
    (void)ts_sister_runtime_validate_source_mask(runtime, instrument);
    publish_snapshot(runtime);
    return 1;
}

uint16_t ts_sister_runtime_source_mask(const TsSisterRuntime *runtime)
{
    if (runtime == NULL || runtime->active_page >= TS_SISTER_RUNTIME_PAGE_LIMIT)
        return 0u;
    return runtime->page_source_masks[runtime->active_page];
}

TsSisterTileShiftResult ts_sister_runtime_shift_sample_tile(
    TsSisterRuntime *runtime, TsInstrument *instrument, int slot,
    char *status, size_t status_size)
{
    uint16_t bit;
    int was_source;
    if (runtime == NULL || instrument == NULL || slot < 0 ||
        slot >= TS_BANK_SLOT_COUNT) {
        if (status != NULL && status_size > 0u)
            snprintf(status, status_size, "Invalid Sample Bank tile");
        return TS_SISTER_TILE_SHIFT_FAILED;
    }
    if (!instrument->bank[slot].occupied) {
        if (!ts_instrument_bank_capture(instrument, slot,
                                        TS_BANK_CAPTURE_CURRENT,
                                        status, status_size))
            return TS_SISTER_TILE_SHIFT_FAILED;
        /* Copy and Capture results are deliberately ordinary tiles. */
        (void)ts_sister_runtime_set_source_slot(runtime, instrument, slot, 0);
        if (status != NULL && status_size > 0u)
            snprintf(status, status_size,
                     "TILE %02d COPIED - SHIFT-CLICK AGAIN TO ADD SOURCE",
                     slot + 1);
        return TS_SISTER_TILE_SHIFT_COPIED;
    }
    bit = (uint16_t)(1u << slot);
    was_source = (ts_sister_runtime_source_mask(runtime) & bit) != 0u;
    if (!ts_sister_runtime_toggle_source_slot(runtime, instrument, slot)) {
        if (status != NULL && status_size > 0u)
            snprintf(status, status_size, "TILE %02d SOURCE UNCHANGED", slot + 1);
        return TS_SISTER_TILE_SHIFT_FAILED;
    }
    if (status != NULL && status_size > 0u)
        snprintf(status, status_size, "TILE %02d PLAY GROUP %s",
                 slot + 1, was_source ? "REMOVED" : "ADDED");
    return was_source ? TS_SISTER_TILE_SHIFT_SOURCE_REMOVED :
                        TS_SISTER_TILE_SHIFT_SOURCE_ADDED;
}

int ts_sister_runtime_tiles_insert_active(const TsSisterRuntime *runtime)
{
    return runtime != NULL && runtime->enabled &&
           (runtime->source_switches & TS_SISTER_SOURCE_TILES) != 0u;
}

int ts_sister_runtime_set_source_slot(TsSisterRuntime *runtime,
                                      const TsInstrument *instrument,
                                      int slot, int selected)
{
    uint16_t bit;
    uint16_t *mask;
    if (runtime == NULL || instrument == NULL || slot < 0 ||
        slot >= TS_BANK_SLOT_COUNT ||
        runtime->active_page >= TS_SISTER_RUNTIME_PAGE_LIMIT)
        return 0;
    bit = (uint16_t)(1u << slot);
    mask = &runtime->page_source_masks[runtime->active_page];
    if (selected) {
        const TsBankSlot *source = &instrument->bank[slot];
        if (!source->occupied || source->sample.data == NULL ||
            source->sample.frames < 2u || source->sample.sample_rate == 0u ||
            ts_instrument_bank_is_blank_canvas(instrument, slot))
            return 0;
        *mask |= bit;
    } else {
        *mask &= (uint16_t)~bit;
        ts_performance_stop_sources(&runtime->performance, bit);
    }
    publish_snapshot(runtime);
    return 1;
}

int ts_sister_runtime_toggle_source_slot(TsSisterRuntime *runtime,
                                         const TsInstrument *instrument,
                                         int slot)
{
    uint16_t bit;
    if (runtime == NULL || slot < 0 || slot >= TS_BANK_SLOT_COUNT) return 0;
    bit = (uint16_t)(1u << slot);
    return ts_sister_runtime_set_source_slot(
        runtime, instrument, slot,
        (ts_sister_runtime_source_mask(runtime) & bit) == 0u);
}

int ts_sister_runtime_replace_source_slot(TsSisterRuntime *runtime,
                                          const TsInstrument *instrument,
                                          int slot)
{
    uint16_t previous;
    uint16_t bit;
    if (runtime == NULL || instrument == NULL ||
        slot < 0 || slot >= TS_BANK_SLOT_COUNT ||
        !instrument->bank[slot].occupied ||
        instrument->bank[slot].sample.data == NULL ||
        instrument->bank[slot].sample.frames < 2u)
        return 0;
    previous = runtime->page_source_masks[runtime->active_page];
    bit = (uint16_t)(1u << slot);
    ts_performance_stop_sources(&runtime->performance,
                                (uint16_t)(previous & ~bit));
    runtime->page_source_masks[runtime->active_page] = bit;
    publish_snapshot(runtime);
    return 1;
}

void ts_sister_runtime_clear_source_mask(TsSisterRuntime *runtime)
{
    if (runtime == NULL || runtime->active_page >= TS_SISTER_RUNTIME_PAGE_LIMIT)
        return;
    runtime->page_source_masks[runtime->active_page] = 0u;
    ts_performance_clear(&runtime->performance);
    publish_snapshot(runtime);
}

uint16_t ts_sister_runtime_validate_source_mask(
    TsSisterRuntime *runtime, const TsInstrument *instrument)
{
    uint16_t mask;
    uint16_t valid = 0u;
    if (runtime == NULL || runtime->active_page >= TS_SISTER_RUNTIME_PAGE_LIMIT)
        return 0u;
    mask = runtime->page_source_masks[runtime->active_page];
    if (instrument != NULL) {
        for (int slot = 0; slot < TS_BANK_SLOT_COUNT; ++slot) {
            const TsBankSlot *source = &instrument->bank[slot];
            uint16_t bit = (uint16_t)(1u << slot);
            if ((mask & bit) != 0u && source->occupied &&
                source->sample.data != NULL && source->sample.frames >= 2u &&
                source->sample.sample_rate != 0u &&
                !ts_instrument_bank_is_blank_canvas(instrument, slot))
                valid |= bit;
        }
    }
    runtime->page_source_masks[runtime->active_page] = valid;
    ts_performance_stop_sources(&runtime->performance,
                                (uint16_t)(mask & (uint16_t)~valid));
    return valid;
}

void ts_sister_runtime_prepare_slot_replacement(TsSisterRuntime *runtime,
                                                int slot)
{
    if (runtime == NULL || slot < 0 || slot >= TS_BANK_SLOT_COUNT) return;
    ts_performance_stop_sources(&runtime->performance,
                                (uint16_t)(1u << slot));
    publish_snapshot(runtime);
}

void ts_sister_runtime_sync_sources(TsSisterRuntime *runtime,
                                    const TsInstrument *instrument,
                                    int output_rate)
{
    if (runtime == NULL || instrument == NULL || output_rate <= 0) return;
    (void)ts_sister_runtime_validate_source_mask(runtime, instrument);
    if (ts_performance_count(&runtime->performance) > 0)
        ts_performance_sync(&runtime->performance, instrument, output_rate);
    publish_snapshot(runtime);
}

int ts_sister_runtime_note_on(TsSisterRuntime *runtime,
                              const TsInstrument *instrument,
                              const TsNoteEvent *event, int latched,
                              int output_rate)
{
    uint16_t mask;
    int started;
    if (runtime == NULL || instrument == NULL ||
        event == NULL || output_rate <= 0)
        return 0;
    mask = ts_sister_runtime_validate_source_mask(runtime, instrument);
    ts_performance_set_attack_ms(&runtime->performance,
                                 TS_AUDITION_ATTACK_MS_DEFAULT);
    started = ts_performance_trigger_group_event(
        &runtime->performance, instrument, mask, event, latched, output_rate);
    publish_snapshot(runtime);
    return started;
}

int ts_sister_runtime_release_latched_note(TsSisterRuntime *runtime,
                                           const TsNoteEvent *event)
{
    int released;
    if (runtime == NULL) return 0;
    released = ts_performance_release_latched_event(&runtime->performance, event);
    if (released > 0) publish_snapshot(runtime);
    return released;
}

void ts_sister_runtime_note_off(TsSisterRuntime *runtime,
                                const TsNoteEvent *event)
{
    if (runtime == NULL) return;
    ts_performance_release_event(&runtime->performance, event);
    publish_snapshot(runtime);
}

void ts_sister_runtime_release_midi_channel(TsSisterRuntime *runtime,
                                            int channel)
{
    if (runtime == NULL) return;
    ts_performance_release_midi_channel(&runtime->performance, channel);
    publish_snapshot(runtime);
}

void ts_sister_runtime_panic(TsSisterRuntime *runtime)
{
    if (runtime == NULL) return;
    ts_performance_clear(&runtime->performance);
    publish_snapshot(runtime);
}

/* Same bounded, causal Fallout return on either input route. */
static void runtime_fallout_feedback(TsSisterRuntime *runtime, TsStereoFrame wet)
{
    float fallout_gate = ts_sister_fallout_engage(&runtime->fallout) *
        ts_sister_post_fx_master_engage(&runtime->post_fx);
    if (fallout_gate <= 0.0f) {
        runtime->fallout_feedback_current = 0.0f;
        runtime->fallout_feedback_previous = (TsStereoFrame){0.0f, 0.0f};
    } else {
        runtime->fallout_feedback_current = monitor_approach(
            runtime->fallout_feedback_current,
            ts_sister_fallout_feedback_amount(&runtime->fallout) * 1.20f *
                fallout_gate,
            runtime->fallout.sample_rate);
        if (!runtime->parameters.fx.fallout.enabled &&
            runtime->fallout_feedback_current < 0.000001f)
            runtime->fallout_feedback_current = 0.0f;
        TsStereoFrame feedback = frame_scale(
            ts_stereo_frame_sanitize_inline(wet),
            runtime->fallout_feedback_current);
        float peak = fmaxf(fabsf(feedback.l), fabsf(feedback.r));
        if (!isfinite(peak)) feedback = (TsStereoFrame){0.0f, 0.0f};
        else if (peak > 1.5f) feedback = frame_scale(feedback, 1.5f / peak);
        feedback.l = tanhf(feedback.l);
        feedback.r = tanhf(feedback.r);
        runtime->fallout_feedback_previous =
            ts_stereo_frame_sanitize_inline(feedback);
    }
}

#include "ts_sister_router.inc"
#include "ts_sister_matrix.inc"
#include "ts_sister_matrix_span.inc"

TsSisterRuntimeFrame ts_sister_runtime_process_frame(
    TsSisterRuntime *runtime, const TsSisterSourceFrames *sources)
{
    TsSisterRuntimeFrame frame = {0};
    static const TsSisterSourceFrames silence = {0};
    if(!sources)sources=&silence;
    TsStereoFrame tile_bus;
    TsStereoFrame input = {0.0f, 0.0f};
    float source_gain[TS_SISTER_SOURCE_COUNT];
    float source_route[TS_SISTER_SOURCE_COUNT];
    float route_energy = 0.0f;
    frame.dry_monitor_gain = 1.0f;
    if (runtime == NULL) return frame;
    runtime->post_fx.timing.quarter=runtime->clock_controls.enabled && runtime->clock_controls.source==TS_CLOCK_TRACKER_SOURCE && runtime->master_clock.quarter_seconds>0?runtime->master_clock.quarter_seconds:runtime->clock_controls.bpm?60.0/runtime->clock_controls.bpm:.5;
    runtime->post_fx.timing.transport_serial=runtime->master_clock.reset_serial;
    ts_matrix_effects_tick(&runtime->matrix_effects);
    TsStereoFrame tiles = ts_stereo_frame_sanitize_inline(sources->tiles);
    TsStereoFrame fm = ts_stereo_frame_sanitize_inline(sources->fm);
    TsStereoFrame external = ts_stereo_frame_sanitize_inline(sources->external);
    TsStereoFrame preview = ts_stereo_frame_sanitize_inline(sources->preview);
    TsStereoFrame tapehead = ts_stereo_frame_sanitize_inline(sources->tapehead);
    TsStereoFrame tracker = ts_stereo_frame_sanitize_inline(sources->tracker);
    TsStereoFrame tracker_tape = ts_stereo_frame_sanitize_inline(sources->tracker_tape);
    /* This is the untrimmed, pre-Sister Live Link stream. It remains available
       as a recorder tap even when Sister processing itself is bypassed. */
    frame.tap[TS_SISTER_TAP_TAPEHEAD] = tapehead;
    ts_source_route_mix_reuse(&runtime->clean_output,&runtime->clean_output);
    ts_source_route_mix_reuse(&runtime->effect_returns,&runtime->clean_output);
    TsSourceRouteMix *manual=&runtime->manual_routes;
    const TsTimelineFrame *timeline=runtime->matrix.controls.enabled && sources->matrix_routes?
        sources->matrix_routes->timeline:NULL;
    if(timeline && timeline->manual_ready)tile_bus=timeline->manual_keys;
    else {
        ts_source_route_mix_reuse(manual,&runtime->clean_output);
        tile_bus=ts_performance_read_routed(&runtime->performance,NULL,manual);
    }
    float live_gain=runtime->performance_gain_current[3];
    tile_bus=frame_scale(tile_bus,live_gain);
    ts_source_route_add(&runtime->clean_output,manual,live_gain);
    for(int bus=0;bus<TS_SOURCE_SENDS;++bus)
        runtime->send_input[bus]=ts_stereo_frame_sanitize_inline(frame_add(sources->send[bus],runtime->clean_output.send[bus]));
    frame.keyboard_dry = tile_bus;
    tile_bus = frame_add(tile_bus, tiles);
    if(runtime->matrix.controls.enabled) {
        return runtime_matrix_frame(runtime,sources,tiles,frame);
    }
    if (!runtime->enabled || runtime->callback_failed) {
        runtime->last_frame = frame;
        publish_frame_snapshot(runtime);
        return frame;
    }
    runtime->monitor_dry_current = monitor_approach(
        runtime->monitor_dry_current, runtime->parameters.monitor_dry,
        runtime->machine.buffer.sample_rate);
    runtime->monitor_wet_current = monitor_approach(
        runtime->monitor_wet_current, runtime->parameters.monitor_wet,
        runtime->machine.buffer.sample_rate);
    frame.dry_monitor_gain = runtime->monitor_dry_current;
    for (int source_index = 0; source_index < TS_SISTER_SOURCE_COUNT;
         ++source_index) {
        source_gain[source_index] = runtime_ramp_advance(
            &runtime->source_gain[source_index]);
        source_route[source_index] = runtime_ramp_advance(
            &runtime->source_route[source_index]);
        route_energy += source_route[source_index] *
                        source_route[source_index];
    }
    input = frame_add(input, frame_scale(
        tile_bus, source_gain[0] * source_route[0]));
    input = frame_add(input, frame_scale(
        fm, source_gain[1] * source_route[1]));
    input = frame_add(input, frame_scale(
        external, source_gain[2] * source_route[2]));
    input = frame_add(input, frame_scale(
        preview, source_gain[3] * source_route[3]));
    input = frame_add(input, frame_scale(
        tapehead, source_gain[4] * source_route[4]));
    input = frame_add(input, frame_scale(
        tracker, source_gain[5] * source_route[5]));
    float normalization=route_energy>1.0f?1.0f/sqrtf(route_energy):1.0f;
    input=frame_scale(input,normalization);
    RouterFrameContext context={.runtime=runtime,.frame=&frame,
        .tape_input=frame_scale(tracker_tape,
            source_gain[5]*source_route[5]*normalization)};
    runtime_router_begin(&context);
    frame.monitor_return=ts_router_process_with_prepare(&runtime->router,input,runtime_router_stage,runtime_router_prepare_stage,&context);
    frame.monitor_return=ts_sister_machine_finish_router(&runtime->machine,frame.monitor_return);
    frame.tap[TS_SISTER_TAP_MIX]=frame.monitor_return;
    float sister_wet=runtime->router.wet[TS_ROUTER_SISTER];
    /* DRY/WET are the existing monitoring returns, not input to the next
       processor. Preserve the dry monitor outside the serial wet chain. */
    if(!context.monitor_merged)frame.monitor_return=frame_add(
        frame_scale(frame.monitor_return,1+sister_wet*(runtime->monitor_wet_current-1)),
        frame_scale(context.dry_monitor,sister_wet*runtime->router.gain));
    frame.monitor_return=frame_scale(frame.monitor_return,runtime_ramp_advance(&runtime->monitor_route));
    (void)runtime_ramp_advance(&runtime->direct_tile_route);
    runtime_router_finish(&context);
    if(atomic_load_explicit(&runtime->capture.state,memory_order_relaxed)==TS_CAPTURE_RECORDING)
        (void)ts_capture_write_frame(&runtime->capture,selected_tap(&frame,runtime->selected_tap));
    runtime->last_frame=frame;++runtime->processed_frames;
    publish_frame_snapshot(runtime);return frame;
}

TsStereoFrame ts_sister_runtime_process_ordinary_post_fx(TsSisterRuntime *runtime,TsStereoFrame input)
{
    if(!runtime || !runtime->post_fx.ready)return ts_stereo_frame_sanitize_inline(input);
    RouterFrameContext context={.runtime=runtime};runtime_router_begin(&context);
    TsStereoFrame output=ts_router_process_with_prepare(&runtime->router,input,runtime_router_stage,runtime_router_prepare_stage,&context);
    runtime_router_finish(&context);publish_frame_snapshot(runtime);return output;
}

TsStereoFrame ts_sister_runtime_process_output(TsSisterRuntime *runtime,
                                               TsStereoFrame input)
{
    TsStereoFrame output;
    float pre_peak = 0.0f;
    if (runtime == NULL) return ts_stereo_frame_sanitize_inline(input);
    if(!runtime->matrix.controls.enabled && runtime->router.master_mix) {
        float wet=runtime->router.wet[TS_ROUTER_INSERT];
        uint64_t profile_insert=ts_profile_begin(TS_PROF_INSERT);
        TsStereoFrame processed=ts_insert_process(&runtime->insert,wet>0?input:(TsStereoFrame){0,0},wet*runtime->router.gain);
        ts_profile_end(TS_PROF_INSERT,profile_insert);
        runtime->router.input_peak[TS_ROUTER_INSERT]=fmaxf(frame_peak(input),runtime->router.input_peak[TS_ROUTER_INSERT]*runtime->router.decay);
        input=frame_effect_return(input,processed,wet);
        runtime->router.output_peak[TS_ROUTER_INSERT]=fmaxf(frame_peak(input),runtime->router.output_peak[TS_ROUTER_INSERT]*runtime->router.decay);
        runtime->router.master_peak=fmaxf(frame_peak(input),runtime->router.master_peak*runtime->router.decay);
    }
    if(!runtime->matrix.controls.enabled) {
    input = ts_master_eq_process(&runtime->master_eq, input);
    ts_eq_spectrum_push(&runtime->eq_spectrum,input,runtime->master_eq.sample_rate);
    output = ts_sister_limiter_process(&runtime->limiter, input,
                                       NULL, &pre_peak);
    } else {output=input;pre_peak=runtime->limiter_input_peak;}
    /* The global OUT fader is the final audible gain stage. The VU and FILE
       OUT tap deliberately observe this post-fader signal. */
    output = frame_scale(output,
                         runtime_ramp_advance(&runtime->master_output_gain));
    if (runtime->snapshot_batch_depth == 0u)
        runtime->limiter_gain_reduction_db =
            ts_sister_limiter_gain_reduction_db(&runtime->limiter);
    runtime->limiter_input_peak = pre_peak;
    output_meter_update(runtime, output, pre_peak);
    publish_frame_snapshot(runtime);
    return output;
}

void ts_sister_runtime_configure_limiter(TsSisterRuntime *runtime,
                                         int enabled, float ceiling_db,
                                         float lookahead_ms,
                                         float release_ms)
{
    if (runtime == NULL) return;
    ts_sister_limiter_set_controls(&runtime->limiter, enabled, ceiling_db,
                                   lookahead_ms, release_ms);
    runtime->limiter_gain_reduction_db = 0.0f;
    runtime->limiter_input_peak = 0.0f;
    publish_snapshot(runtime);
}

void ts_sister_runtime_set_limiter_enabled(TsSisterRuntime *runtime,
                                           int enabled)
{
    if (runtime == NULL) return;
    ts_sister_limiter_set_enabled(&runtime->limiter, enabled);
    publish_snapshot(runtime);
}

void ts_sister_runtime_set_master_output_gain(TsSisterRuntime *runtime,
                                              float gain)
{
    uint32_t sample_rate;
    if (runtime == NULL) return;
    if (!isfinite(gain)) gain = 1.0f;
    if (gain < 0.0f) gain = 0.0f;
    if (gain > 1.0f) gain = 1.0f;
    sample_rate = runtime->limiter.sample_rate;
    if (sample_rate == 0u) sample_rate = runtime->machine.buffer.sample_rate;
    if (sample_rate == 0u && runtime->post_fx.ready)
        sample_rate = runtime->post_fx.sample_rate;
    runtime_ramp_set(&runtime->master_output_gain, gain, sample_rate);
    publish_snapshot(runtime);
}

void ts_sister_runtime_process_block(TsSisterRuntime *runtime,
                                     const TsSisterSourceFrames *sources,
                                     TsSisterRuntimeFrame *output,
                                     size_t frames)
{
    if (runtime == NULL || output == NULL) return;
    ts_sister_runtime_begin_audio_block(runtime);
    for (size_t frame = 0u; frame < frames; ++frame)
        output[frame] = ts_sister_runtime_process_frame(
            runtime, sources != NULL ? &sources[frame] : NULL);
    ts_sister_runtime_end_audio_block(runtime);
}

int ts_sister_runtime_get_wave_snapshot(const TsSisterRuntime *runtime,
                                        TsSisterWaveSnapshot *snapshot)
{
    return runtime != NULL &&
           ts_sister_wave_snapshot_get(&runtime->waveform, snapshot);
}

int ts_sister_runtime_find_destination(const TsSisterRuntime *runtime,
                                       const TsInstrument *instrument,
                                       int preferred_slot)
{
    uint16_t mask;
    if (runtime == NULL || instrument == NULL) return -1;
    mask = ts_sister_runtime_source_mask(runtime);
    if (preferred_slot >= 0 && preferred_slot < TS_BANK_SLOT_COUNT &&
        (mask & (uint16_t)(1u << preferred_slot)) == 0u &&
        !instrument->bank[preferred_slot].locked &&
        ts_instrument_bank_is_blank_canvas(instrument, preferred_slot))
        return preferred_slot;
    for (int distance = 1; distance <= TS_BANK_SLOT_COUNT; ++distance) {
        int origin = preferred_slot >= 0 && preferred_slot < TS_BANK_SLOT_COUNT ?
                     preferred_slot : -1;
        int slot = (origin + distance) % TS_BANK_SLOT_COUNT;
        if ((mask & (uint16_t)(1u << slot)) == 0u &&
            !instrument->bank[slot].locked &&
            ts_instrument_bank_is_blank_canvas(instrument, slot))
            return slot;
    }
    return -1;
}

static int validate_destination(TsSisterRuntime *runtime,
                                const TsInstrument *instrument,
                                int destination_slot,
                                uint16_t transient_capture_sources,
                                int overdub,
                                char *error, size_t error_size)
{
    uint16_t bit;
    if (runtime == NULL || instrument == NULL || destination_slot < 0 ||
        destination_slot >= TS_BANK_SLOT_COUNT) {
        runtime_error(error, error_size, "Invalid Sister destination");
        return 0;
    }
    bit = (uint16_t)(1u << destination_slot);
    runtime->source_target_conflict = 0;
    if ((ts_sister_runtime_source_mask(runtime) & bit) != 0u ||
        (transient_capture_sources & bit) != 0u) {
        runtime->destination_status = TS_SISTER_DESTINATION_SOURCE_CONFLICT;
        runtime->source_target_conflict = 1;
        publish_snapshot(runtime);
        runtime_error(error, error_size,
                      "Sister target cannot be an active source");
        return 0;
    }
    if (instrument->bank[destination_slot].locked) {
        runtime->destination_status = TS_SISTER_DESTINATION_LOCKED;
        publish_snapshot(runtime);
        runtime_error(error, error_size,
                      "Sister target is protected");
        return 0;
    }
    if (overdub) {
        if (!instrument->bank[destination_slot].occupied ||
            instrument->bank[destination_slot].sample.data == NULL) {
            runtime->destination_status = TS_SISTER_DESTINATION_STALE;
            publish_snapshot(runtime);
            runtime_error(error, error_size,
                          "Sister Overdub needs an occupied target");
            return 0;
        }
    } else if (!ts_instrument_bank_is_blank_canvas(instrument,
                                                    destination_slot)) {
        runtime->destination_status = TS_SISTER_DESTINATION_OCCUPIED;
        publish_snapshot(runtime);
        runtime_error(error, error_size,
                      "Sister Capture needs a blank silent target");
        return 0;
    }
    runtime->destination_status = TS_SISTER_DESTINATION_READY;
    publish_snapshot(runtime);
    return 1;
}

int ts_sister_runtime_validate_capture_target(
    TsSisterRuntime *runtime, const TsInstrument *instrument,
    int destination_slot, uint16_t transient_capture_sources, int overdub,
    char *error, size_t error_size)
{
    if (runtime == NULL || !runtime->enabled) {
        runtime_error(error, error_size, "Enable Sister before Capture");
        return 0;
    }
    if (atomic_load_explicit(&runtime->capture.state, memory_order_acquire) !=
        TS_CAPTURE_IDLE) {
        runtime_error(error, error_size, "Sister Capture is already active");
        return 0;
    }
    return validate_destination(runtime, instrument, destination_slot,
                                transient_capture_sources, overdub != 0,
                                error, error_size);
}

static void install_capture_recorder(TsCaptureRecorder *destination,
                                     TsCaptureRecorder *prepared)
{
    TsCaptureState state = atomic_load_explicit(&prepared->state,
                                                 memory_order_acquire);
    ts_capture_free(destination);
    destination->buffer = prepared->buffer;
    destination->overdub_base = prepared->overdub_base;
    destination->capacity_frames = prepared->capacity_frames;
    destination->recorded_frames = prepared->recorded_frames;
    destination->overdub_base_frames = prepared->overdub_base_frames;
    destination->sample_rate = prepared->sample_rate;
    destination->overdub_base_rate = prepared->overdub_base_rate;
    destination->channels = prepared->channels;
    destination->overdub_base_channels = prepared->overdub_base_channels;
    destination->staged_notes = prepared->staged_notes;
    destination->destination_slot = prepared->destination_slot;
    destination->source_slot = prepared->source_slot;
    destination->provenance_slot = prepared->provenance_slot;
    destination->stopped_early = prepared->stopped_early;
    destination->auto_resize = prepared->auto_resize;
    destination->overdub = prepared->overdub;
    atomic_store_explicit(&destination->state, state, memory_order_release);
    prepared->buffer = NULL;
    prepared->overdub_base = NULL;
    ts_capture_init(prepared);
}

int ts_sister_runtime_install_prepared_capture(
    TsSisterRuntime *runtime, const TsInstrument *instrument,
    TsCaptureRecorder *prepared, TsSisterTap tap,
    uint16_t transient_capture_sources, char *error, size_t error_size)
{
    TsCaptureState prepared_state;
    if (runtime == NULL || !runtime->enabled || prepared == NULL ||
        tap < 0 || tap >= TS_SISTER_TAP_COUNT) {
        runtime_error(error, error_size, "Enable Sister before Capture");
        return 0;
    }
    prepared_state = atomic_load_explicit(&prepared->state,
                                          memory_order_acquire);
    if (prepared_state != TS_CAPTURE_ARMED_WAITING_FOR_TRIGGER ||
        prepared->buffer == NULL ||
        prepared->source_slot != TS_CAPTURE_SOURCE_SISTER) {
        runtime_error(error, error_size,
                      "Sister Capture buffer is not prepared");
        return 0;
    }
    if (!ts_sister_runtime_validate_capture_target(
            runtime, instrument, prepared->destination_slot,
            transient_capture_sources, prepared->overdub,
            error, error_size))
        return 0;
    install_capture_recorder(&runtime->capture, prepared);
    runtime->selected_tap = tap;
    runtime->capture_transient_source_mask = transient_capture_sources;
    publish_snapshot(runtime);
    runtime_error(error, error_size, "");
    return 1;
}

int ts_sister_runtime_arm_capture(TsSisterRuntime *runtime,
                                  const TsInstrument *instrument,
                                  int destination_slot,
                                  size_t capacity_frames,
                                  uint32_t sample_rate, uint8_t channels,
                                  TsSisterTap tap,
                                  uint16_t transient_capture_sources,
                                  char *error, size_t error_size)
{
    if (runtime == NULL || !runtime->enabled || tap < 0 ||
        tap >= TS_SISTER_TAP_COUNT) {
        runtime_error(error, error_size, "Enable Sister before Capture");
        return 0;
    }
    if (!validate_destination(runtime, instrument, destination_slot,
                              transient_capture_sources, 0,
                              error, error_size)) return 0;
    if (!ts_capture_arm_channels(&runtime->capture, destination_slot,
                                 capacity_frames, sample_rate, channels,
                                 error, error_size)) return 0;
    if (!ts_capture_set_source(&runtime->capture, TS_CAPTURE_SOURCE_SISTER,
                               error, error_size)) {
        ts_capture_free(&runtime->capture);
        return 0;
    }
    runtime->selected_tap = tap;
    runtime->capture_transient_source_mask = transient_capture_sources;
    publish_snapshot(runtime);
    return 1;
}

int ts_sister_runtime_arm_overdub(TsSisterRuntime *runtime,
                                  const TsInstrument *instrument,
                                  int destination_slot,
                                  size_t capacity_frames,
                                  uint32_t sample_rate, TsSisterTap tap,
                                  uint16_t transient_capture_sources,
                                  char *error, size_t error_size)
{
    const TsSample *base;
    if (runtime == NULL || !runtime->enabled || instrument == NULL ||
        tap < 0 || tap >= TS_SISTER_TAP_COUNT) {
        runtime_error(error, error_size, "Enable Sister before Overdub");
        return 0;
    }
    if (!validate_destination(runtime, instrument, destination_slot,
                              transient_capture_sources, 1,
                              error, error_size)) return 0;
    base = &instrument->bank[destination_slot].sample;
    if (!ts_capture_arm_overdub_channels(
            &runtime->capture, destination_slot, capacity_frames, sample_rate,
            base->channels, base->data, base->frames, base->sample_rate,
            base->channels, error, error_size)) return 0;
    if (!ts_capture_set_source(&runtime->capture, TS_CAPTURE_SOURCE_SISTER,
                               error, error_size)) {
        ts_capture_free(&runtime->capture);
        return 0;
    }
    runtime->selected_tap = tap;
    runtime->capture_transient_source_mask = transient_capture_sources;
    publish_snapshot(runtime);
    return 1;
}

int ts_sister_runtime_trigger_capture(TsSisterRuntime *runtime,
                                      char *error, size_t error_size)
{
    int result = runtime != NULL && runtime->enabled ?
        ts_capture_trigger(&runtime->capture, error, error_size) : 0;
    if (!result && (runtime == NULL || !runtime->enabled))
        runtime_error(error, error_size, "Sister is disabled");
    if (runtime != NULL) publish_snapshot(runtime);
    return result;
}

int ts_sister_runtime_stop_capture(TsSisterRuntime *runtime,
                                   char *error, size_t error_size)
{
    int result = runtime != NULL ?
        ts_capture_stop(&runtime->capture, error, error_size) : 0;
    if (runtime != NULL) publish_snapshot(runtime);
    return result;
}

int ts_sister_runtime_cancel_capture(TsSisterRuntime *runtime)
{
    int result;
    if (runtime == NULL) return 0;
    result = ts_capture_cancel(&runtime->capture);
    if (result) {
        ts_capture_free(&runtime->capture);
        runtime->destination_status = TS_SISTER_DESTINATION_NONE;
        runtime->source_target_conflict = 0;
    }
    publish_snapshot(runtime);
    return result;
}

int ts_sister_runtime_commit_capture(TsSisterRuntime *runtime,
                                     TsInstrument *instrument,
                                     int auto_resize,
                                     char *error, size_t error_size)
{
    TsCaptureRecorder *capture;
    int destination;
    int ok;
    if (runtime == NULL || instrument == NULL) {
        runtime_error(error, error_size, "Sister Capture is unavailable");
        return 0;
    }
    capture = &runtime->capture;
    destination = capture->destination_slot;
    if (atomic_load_explicit(&capture->state, memory_order_acquire) !=
        TS_CAPTURE_COMPLETED ||
        !validate_destination(runtime, instrument, destination,
                              runtime->capture_transient_source_mask,
                              capture->overdub, error, error_size))
        return 0;
    if (!capture->overdub && capture->recorded_frames > 0u)
        (void)ts_performance_peak_scale_channels(
            capture->buffer, capture->recorded_frames, capture->channels, 0.98f);
    if (capture->overdub)
        ok = ts_instrument_commit_overdub_channels(
            instrument, destination, TS_CAPTURE_SOURCE_SISTER,
            capture->overdub_base, capture->overdub_base_frames,
            capture->overdub_base_rate, capture->overdub_base_channels,
            capture->buffer, capture->recorded_frames, capture->sample_rate,
            capture->channels, auto_resize, error, error_size);
    else
        ok = ts_instrument_commit_capture_channels(
            instrument, destination, TS_CAPTURE_SOURCE_SISTER,
            capture->buffer, capture->recorded_frames, capture->sample_rate,
            capture->channels, capture->stopped_early, auto_resize,
            error, error_size);
    if (!ok) {
        runtime->destination_status = TS_SISTER_DESTINATION_STALE;
        publish_snapshot(runtime);
        return 0;
    }
    instrument->bank[destination].capture_kind =
        capture_kind_for_tap(runtime->selected_tap);
    ts_capture_free(capture);
    runtime->destination_status = TS_SISTER_DESTINATION_NONE;
    runtime->source_target_conflict = 0;
    runtime->capture_transient_source_mask = 0u;
    publish_snapshot(runtime);
    runtime_error(error, error_size, "");
    return 1;
}

void ts_sister_runtime_input_available(TsSisterRuntime *runtime,
                                       int available)
{
    uint32_t sample_rate;
    if (runtime == NULL) return;
    runtime->input_available = available != 0;
    sample_rate = runtime->enabled ? runtime->machine.buffer.sample_rate :
                  runtime->post_fx.ready ? runtime->post_fx.sample_rate :
                  48000u;
    if (runtime->enabled)
        runtime_ramp_set(&runtime->source_route[2],
                         source_route_target(runtime, 2), sample_rate);
    else
        runtime_ramp_reset(&runtime->source_route[2],
                           source_route_target(runtime, 2));
    if (runtime->input_available)
        runtime->warnings &= ~(uint32_t)TS_SISTER_WARNING_INPUT_UNAVAILABLE;
    else
        runtime->warnings |= TS_SISTER_WARNING_INPUT_UNAVAILABLE;
    publish_snapshot(runtime);
}

void ts_sister_runtime_live_link_available(TsSisterRuntime *runtime,
                                           int available)
{
    uint32_t sample_rate;
    if (runtime == NULL) return;
    runtime->live_link_available = available != 0;
    sample_rate = runtime->enabled ? runtime->machine.buffer.sample_rate :
                  runtime->post_fx.ready ? runtime->post_fx.sample_rate :
                  48000u;
    if (runtime->enabled)
        runtime_ramp_set(&runtime->source_route[4],
                         source_route_target(runtime, 4), sample_rate);
    else
        runtime_ramp_reset(&runtime->source_route[4],
                           source_route_target(runtime, 4));
    publish_snapshot(runtime);
}

void ts_sister_runtime_project_close(TsSisterRuntime *runtime)
{
    if (runtime == NULL) return;
    ts_matrix_layout_default(&runtime->matrix_layout);
    memset(runtime->page_source_masks, 0,
           sizeof(runtime->page_source_masks));
    runtime->active_page = 0u;
    runtime->source_target_conflict = 0;
    runtime->destination_status = TS_SISTER_DESTINATION_NONE;
    ts_performance_clear(&runtime->performance);
    ts_capture_free(&runtime->capture);
    if (runtime->enabled)
        (void)ts_sister_machine_clear_offline(&runtime->machine);
    ts_sister_wave_publisher_clear(&runtime->waveform,
                                   runtime->enabled ?
                                   runtime->machine.buffer.channels : 2u);
    publish_snapshot(runtime);
}

void ts_sister_runtime_fail_silent(TsSisterRuntime *runtime,
                                   uint32_t warning)
{
    if (runtime == NULL) return;
    runtime->callback_failed = 1;
    runtime->warnings |= warning | TS_SISTER_WARNING_CALLBACK;
    runtime->last_frame = (TsSisterRuntimeFrame){0};
    if (runtime->capture.state == TS_CAPTURE_RECORDING)
        (void)ts_capture_cancel(&runtime->capture);
    ts_performance_clear(&runtime->performance);
    publish_snapshot(runtime);
}

int ts_sister_runtime_get_snapshot(const TsSisterRuntime *runtime,
                                   TsSisterRoutingSnapshot *snapshot)
{
    const TsSisterRoutingSnapshotAtomic *source;
    uint64_t before;
    uint64_t after;
    if (runtime == NULL || snapshot == NULL) return 0;
    source = &runtime->snapshot;
    for (int attempt = 0; attempt < 8; ++attempt) {
        before = atomic_load_explicit(&source->revision, memory_order_acquire);
        if ((before & 1u) != 0u) continue;
        for(int i=0;i<TS_SISTER_FX_TYPE_COUNT-1;++i)for(int j=0;j<3;++j)
            snapshot->visual_fx.value[i][j]=bits_float(atomic_load_explicit(&source->visual_fx[i*3+j],memory_order_relaxed));
        snapshot->visual_fx_peak=bits_float(atomic_load_explicit(&source->visual_fx[TS_SISTER_FX_VIEW_VALUES],memory_order_relaxed));
        snapshot->visual_prism_peak=bits_float(atomic_load_explicit(&source->visual_fx[TS_SISTER_FX_VIEW_VALUES+1],memory_order_relaxed));
        snapshot->prism.seq_lens = atomic_load_explicit(&source->prism_seq_lens,memory_order_relaxed);
        int *matrix_int[]={&snapshot->prism.matrix_active,&snapshot->prism.matrix_running,&snapshot->prism.matrix_step,
            &snapshot->prism.matrix_waiting,&snapshot->prism.matrix_from,&snapshot->prism.matrix_to,&snapshot->prism.matrix_missing,
            &snapshot->prism.matrix_lenses,&snapshot->prism.matrix_input_shape,&snapshot->prism.matrix_output_shape};
        float *matrix_float[]={&snapshot->prism.matrix_progress,&snapshot->prism.matrix_morph,
            &snapshot->prism.matrix_step_seconds,&snapshot->prism.matrix_morph_seconds};
        for(int i=0;i<10;++i)*matrix_int[i]=atomic_load_explicit(&source->prism_matrix_int[i],memory_order_relaxed);
        for(int i=0;i<4;++i)*matrix_float[i]=bits_float(atomic_load_explicit(&source->prism_matrix_float[i],memory_order_relaxed));
        snapshot->prism.morph = bits_float(atomic_load_explicit(&source->prism_morph,memory_order_relaxed));
        snapshot->prism.group_octave = bits_float(atomic_load_explicit(&source->prism_group_octave,memory_order_relaxed));
        snapshot->prism.valid = atomic_load_explicit(&source->prism_valid, memory_order_relaxed);
        snapshot->prism.wet = bits_float(atomic_load_explicit(&source->prism_wet, memory_order_relaxed));
        snapshot->prism.dry = bits_float(atomic_load_explicit(&source->prism_dry, memory_order_relaxed));
        for (int i = 0; i < TS_PRISM_LENSES; ++i) {
            float values[6];
            for (int j = 0; j < 6; ++j)
                values[j] = bits_float(atomic_load_explicit(&source->prism_lens[i][j], memory_order_relaxed));
            snapshot->prism.lens[i] = (TsPrismLensView){values[0], values[1], values[2], values[3], values[4], values[5]};
        }
        snapshot->enabled = atomic_load_explicit(&source->enabled,
                                                 memory_order_relaxed);
        snapshot->rolling = atomic_load_explicit(&source->rolling,
                                                 memory_order_relaxed);
        snapshot->held = atomic_load_explicit(&source->held,
                                              memory_order_relaxed);
        snapshot->monitor_enabled = atomic_load_explicit(
            &source->monitor_enabled, memory_order_relaxed);
        snapshot->live_link_available = atomic_load_explicit(
            &source->live_link_available, memory_order_relaxed);
        snapshot->source_switches = (uint8_t)atomic_load_explicit(
            &source->source_switches, memory_order_relaxed);
        snapshot->source_mask = (uint16_t)atomic_load_explicit(
            &source->source_mask, memory_order_relaxed);
        snapshot->active_page = (size_t)atomic_load_explicit(
            &source->active_page, memory_order_relaxed);
        snapshot->active_source_voices = atomic_load_explicit(
            &source->active_source_voices, memory_order_relaxed);
        snapshot->selected_tap = (TsSisterTap)atomic_load_explicit(
            &source->selected_tap, memory_order_relaxed);
        snapshot->capture_state = (TsCaptureState)atomic_load_explicit(
            &source->capture_state, memory_order_relaxed);
        snapshot->capture_destination = atomic_load_explicit(
            &source->capture_destination, memory_order_relaxed);
        snapshot->capture_recorded_frames = atomic_load_explicit(
            &source->capture_recorded_frames, memory_order_relaxed);
        snapshot->capture_capacity_frames = atomic_load_explicit(
            &source->capture_capacity_frames, memory_order_relaxed);
        snapshot->destination_status =
            (TsSisterDestinationStatus)atomic_load_explicit(
                &source->destination_status, memory_order_relaxed);
        snapshot->source_input_peak = bits_float(atomic_load_explicit(
            &source->source_input_peak_bits, memory_order_relaxed));
        for (int tap = 0; tap < TS_SISTER_TAP_COUNT; ++tap)
            snapshot->tap_peak[tap] = bits_float(atomic_load_explicit(
                &source->tap_peak_bits[tap], memory_order_relaxed));
        for (int channel = 0; channel < 2; ++channel) {
            snapshot->output_level[channel] = bits_float(
                atomic_load_explicit(&source->output_level_bits[channel],
                                     memory_order_relaxed));
            snapshot->output_peak_hold[channel] = bits_float(
                atomic_load_explicit(&source->output_peak_hold_bits[channel],
                                     memory_order_relaxed));
            snapshot->output_clip[channel] = atomic_load_explicit(
                &source->output_clip[channel], memory_order_relaxed);
        }
        snapshot->insert.send_pair=atomic_load_explicit(&source->insert_ports[0],memory_order_relaxed);
        snapshot->insert.return_pair=atomic_load_explicit(&source->insert_ports[1],memory_order_relaxed);
        snapshot->insert_inputs=atomic_load_explicit(&source->insert_ports[2],memory_order_relaxed);
        snapshot->insert_outputs=atomic_load_explicit(&source->insert_ports[3],memory_order_relaxed);
        snapshot->insert.send_db=bits_float(atomic_load_explicit(&source->insert_values[0],memory_order_relaxed));
        snapshot->insert.return_db=bits_float(atomic_load_explicit(&source->insert_values[1],memory_order_relaxed));
        snapshot->insert_send_peak=bits_float(atomic_load_explicit(&source->insert_values[2],memory_order_relaxed));
        snapshot->insert_return_peak=bits_float(atomic_load_explicit(&source->insert_values[3],memory_order_relaxed));
        /* A snapshot can be read into fresh storage. Clear unrepresented send
           fields and alignment bytes before reconstructing the return routes. */
        memset(&snapshot->router,0,sizeof(snapshot->router));
        snapshot->router.master_mix=atomic_load_explicit(&source->router_state[TS_ROUTER_COUNT+5],memory_order_relaxed);
        for(int i=0;i<TS_ROUTER_COUNT;++i)snapshot->router.order[i]=atomic_load_explicit(&source->router_state[i],memory_order_relaxed);
        snapshot->router.bypass_mask=atomic_load_explicit(&source->router_state[TS_ROUTER_COUNT],memory_order_relaxed);
        snapshot->router.solo=atomic_load_explicit(&source->router_state[TS_ROUTER_COUNT+1],memory_order_relaxed);
        snapshot->router_enabled=atomic_load_explicit(&source->router_state[TS_ROUTER_COUNT+2],memory_order_relaxed);
        snapshot->router_transition=atomic_load_explicit(&source->router_state[TS_ROUTER_COUNT+3],memory_order_relaxed);
        snapshot->router.send_mask=atomic_load_explicit(&source->router_state[TS_ROUTER_COUNT+4],memory_order_relaxed);
        for(int bus=0;bus<TS_SOURCE_SENDS;++bus) {
            int fields[6];for(int j=0;j<6;++j)fields[j]=atomic_load_explicit(&source->router_state[TS_ROUTER_COUNT+6+bus*6+j],memory_order_relaxed);
            snapshot->router.return_route[bus]=(TsSourceRoute){fields[0],fields[1],fields[2],fields[3],fields[4]};
            snapshot->router.return_level[bus]=fields[5];
        }
        TsRouterView *rv=&snapshot->router_view;
        int *ri[]={&rv->running,&rv->step,&rv->state,&rv->missing,&rv->restore_valid};
        for(int i=0;i<5;++i)*ri[i]=atomic_load_explicit(&source->router_perf_int[i],memory_order_relaxed);
        snapshot->router_saved=snapshot->router;
        snapshot->router_saved.bypass_mask=atomic_load_explicit(&source->router_perf_int[5],memory_order_relaxed);
        snapshot->router_saved.solo=atomic_load_explicit(&source->router_perf_int[6],memory_order_relaxed);
        rv->manual_override=atomic_load_explicit(&source->router_perf_int[7],memory_order_relaxed);
        rv->remaining=bits_float(atomic_load_explicit(&source->router_perf_float[0],memory_order_relaxed));
        for(int i=0;i<TS_ROUTER_COUNT;++i) {
            rv->timer_kind[i]=atomic_load_explicit(&source->router_perf_int[8+i*2],memory_order_relaxed);
            rv->timer_after[i]=atomic_load_explicit(&source->router_perf_int[9+i*2],memory_order_relaxed);
            rv->timer_remaining[i]=bits_float(atomic_load_explicit(&source->router_perf_float[1+i],memory_order_relaxed));
        }
        for(int i=0;i<TS_ROUTER_COUNT*2+2;++i)snapshot->router_peaks[i]=bits_float(atomic_load_explicit(&source->router_peaks[i],memory_order_relaxed));
        snapshot->limiter_enabled = atomic_load_explicit(
            &source->limiter_enabled, memory_order_relaxed);
        snapshot->limiter_ceiling_db = bits_float(atomic_load_explicit(
            &source->limiter_ceiling_db_bits, memory_order_relaxed));
        snapshot->limiter_gain_reduction_db = bits_float(
            atomic_load_explicit(&source->limiter_gain_reduction_db_bits,
                                 memory_order_relaxed));
        snapshot->limiter_input_peak = bits_float(atomic_load_explicit(
            &source->limiter_input_peak_bits, memory_order_relaxed));
        snapshot->master_output_gain = bits_float(atomic_load_explicit(
            &source->master_output_gain_bits, memory_order_relaxed));
        snapshot->overload_count = atomic_load_explicit(
            &source->overload_count, memory_order_relaxed);
        snapshot->warnings = atomic_load_explicit(
            &source->warnings, memory_order_relaxed);
        snapshot->source_target_conflict = atomic_load_explicit(
            &source->source_target_conflict, memory_order_relaxed);
        snapshot->processed_frames = atomic_load_explicit(
            &source->processed_frames, memory_order_relaxed);
        snapshot->fallout_lfo_phase = bits_float(atomic_load_explicit(
            &source->fallout_lfo_phase_bits, memory_order_relaxed));
        snapshot->fallout_rise_phase = bits_float(atomic_load_explicit(
            &source->fallout_rise_phase_bits, memory_order_relaxed));
        snapshot->fallout_rise_complete = atomic_load_explicit(
            &source->fallout_rise_complete, memory_order_relaxed);
        snapshot->fx_transition_progress = bits_float(atomic_load_explicit(
            &source->fx_transition_progress_bits, memory_order_relaxed));
        snapshot->fx_transition_active = atomic_load_explicit(
            &source->fx_transition_active, memory_order_relaxed);
        snapshot->fx_transition_source =
            (TsSisterFxTransitionSource)atomic_load_explicit(
                &source->fx_transition_source, memory_order_relaxed);
        snapshot->fx_transition_target_enabled = atomic_load_explicit(
            &source->fx_transition_target_enabled, memory_order_relaxed);
        snapshot->fx_transition_topology = atomic_load_explicit(
            &source->fx_transition_topology, memory_order_relaxed);
        snapshot->fx_master_transition_progress = bits_float(
            atomic_load_explicit(&source->fx_master_transition_progress_bits,
                                 memory_order_relaxed));
        snapshot->fx_master_transition_active = atomic_load_explicit(
            &source->fx_master_transition_active, memory_order_relaxed);
        snapshot->fx_master_transition_target_enabled = atomic_load_explicit(
            &source->fx_master_transition_target_enabled,
            memory_order_relaxed);
        snapshot->fallout_component_transition_progress = bits_float(
            atomic_load_explicit(
                &source->fallout_component_transition_progress_bits,
                memory_order_relaxed));
        snapshot->fallout_component_transition_active = atomic_load_explicit(
            &source->fallout_component_transition_active,
            memory_order_relaxed);
        snapshot->fallout_component_transition_source =
            (TsSisterFalloutTransitionSource)atomic_load_explicit(
                &source->fallout_component_transition_source,
                memory_order_relaxed);
        snapshot->fallout_component_transition_target_enabled =
            atomic_load_explicit(
                &source->fallout_component_transition_target_enabled,
                memory_order_relaxed);
        snapshot->fallout_master_transition_progress = bits_float(
            atomic_load_explicit(
                &source->fallout_master_transition_progress_bits,
                memory_order_relaxed));
        snapshot->fallout_master_transition_active = atomic_load_explicit(
            &source->fallout_master_transition_active, memory_order_relaxed);
        snapshot->fallout_master_transition_target_enabled =
            atomic_load_explicit(
                &source->fallout_master_transition_target_enabled,
                memory_order_relaxed);
        snapshot->fallout_preset_transition_progress = bits_float(
            atomic_load_explicit(
                &source->fallout_preset_transition_progress_bits,
                memory_order_relaxed));
        snapshot->fallout_preset_transition_active = atomic_load_explicit(
            &source->fallout_preset_transition_active, memory_order_relaxed);
        after = atomic_load_explicit(&source->revision, memory_order_acquire);
        if (before == after && (after & 1u) == 0u) {
            snapshot->revision = after;
            return 1;
        }
    }
    return 0;
}

const char *ts_sister_tap_name(TsSisterTap tap)
{
    if (tap == TS_SISTER_TAP_H1) return "H1";
    if (tap == TS_SISTER_TAP_H2) return "H2";
    if (tap == TS_SISTER_TAP_H3) return "H3";
    if (tap == TS_SISTER_TAP_TAPEHEAD) return "TAPEHEAD";
    return "MIX";
}
