#define _XOPEN_SOURCE 700
#include "tapesister/sister_project_state.h"
#include "tapesister/sister_ui.h"

#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

static void state_error(char *error, size_t size, const char *message)
{
    if (error != NULL && size > 0u)
        snprintf(error, size, "%s", message != NULL ? message : "");
}

#include "ts_project_view.inc"

static int state_clock_position_valid(const TsSisterProjectState *s)
{
    return isfinite(s->clock_seconds) && s->clock_seconds>=0 && s->clock_seconds<=1e12 &&
        isfinite(s->clock_beats) && s->clock_beats>=0 && s->clock_beats<=1e15 &&
        isfinite(s->clock_phase) && s->clock_phase>=0 && s->clock_phase<1;
}

static int state_path(const char *project, char *path, size_t size)
{
    const char *slash;
    const char *backslash;
    const char *separator;
    char manifest[1200];
    char line[1024];
    char expected[768];
    FILE *probe;
    int written;
    if (project == NULL || project[0] == '\0') return 0;
    slash = strrchr(project, '/');
    backslash = strrchr(project, '\\');
    separator = slash != NULL && (backslash == NULL || slash > backslash) ?
                slash : backslash;
    if (separator != NULL) {
        size_t directory_length = (size_t)(separator - project);
        if (directory_length + 22u < sizeof(manifest)) {
            memcpy(manifest, project, directory_length);
            manifest[directory_length] = '\0';
            snprintf(manifest + directory_length,
                     sizeof(manifest) - directory_length,
                     "/manifest.txt");
            probe = fopen(manifest, "rb");
            if (probe != NULL) {
                const char *name = separator + 1;
                int matched = fgets(line, sizeof(line), probe) != NULL &&
                              (strcmp(line, "TAPESISTER_PROJECT 2\n") == 0 || strcmp(line, "TAPESISTER_PROJECT 3\n") == 0) &&
                              fgets(line, sizeof(line), probe) != NULL;
                if (matched) {
                    snprintf(expected, sizeof(expected), "project=%s\n", name);
                    matched = strcmp(line, expected) == 0;
                }
                fclose(probe);
                if (matched) {
                    written = snprintf(path, size, "%.*s/sister-state.ini",
                                       (int)directory_length, project);
                    return written >= 0 && (size_t)written < size;
                }
            }
        }
    }
    written = snprintf(path, size, "%s.samples/sister-state.ini", project);
    return written >= 0 && (size_t)written < size;
}

void ts_sister_project_state_init(TsSisterProjectState *state,
                                  uint32_t sample_rate)
{
    if (state == NULL) return;
    memset(state, 0, sizeof(*state));
    state->page_count = 1u;
    ts_mandala_default(&state->mandala);
    ts_master_eq_default(&state->master_eq);
    ts_eq_morph_default(&state->eq_morph);
    ts_compressor_default(&state->compressor);
    ts_spatial_default(&state->spatial);
    ts_router_default(&state->router);
    ts_matrix_default(&state->matrix);ts_matrix_layout_default(&state->matrix_layout);state->performance_transport=1;
    ts_performance_mixer_default(&state->performance_mixer);
    ts_master_clock_default(&state->clock_controls);
    ts_router_performance_default(&state->router_performance);
    ts_keyboard_sequence_bank_default(&state->keyboard_sequence);
    ts_insert_default(&state->insert);
    ts_sister_parameters_default(&state->parameters, sample_rate);
}

void ts_sister_project_state_capture(TsSisterProjectState *state,
                                     const TsSisterRuntime *runtime,
                                     size_t page_count,
                                     const char *selected_preset)
{
    if (state == NULL || runtime == NULL) return;
    ts_sister_project_state_init(state,
        runtime->enabled ? runtime->machine.buffer.sample_rate : 48000u);
    state->source_switches = runtime->source_switches & TS_SISTER_SOURCE_ALL;
    state->page_count = page_count > TS_SISTER_RUNTIME_PAGE_LIMIT ?
                        TS_SISTER_RUNTIME_PAGE_LIMIT : page_count;
    if (state->page_count == 0u) state->page_count = 1u;
    state->active_page = runtime->active_page < state->page_count ?
                         runtime->active_page : 0u;
    memcpy(state->page_masks, runtime->page_source_masks,
           state->page_count * sizeof(state->page_masks[0]));
    state->parameters = runtime->parameters;
    ts_prism_matrix_export(&runtime->prism,&state->parameters.prism);
    state->mandala = runtime->mandala;
    state->master_eq = runtime->master_eq.live;
    state->eq_morph = runtime->master_eq.morph;
    state->compressor=runtime->compressor.controls;
    state->router = ts_router_export(&runtime->router);
    state->matrix=runtime->matrix.controls;state->matrix_layout=runtime->matrix_layout;state->performance_transport=runtime->performance_transport;
    state->performance_mixer=runtime->performance_mixer;
    state->clock_controls=runtime->clock_controls;
    state->clock_seconds=runtime->master_clock.seconds;
    state->clock_beats=runtime->master_clock.beats;
    state->clock_phase=runtime->master_clock.phase;
    state->router_performance = runtime->router.performance;
    state->insert = runtime->insert.controls;
    state->spatial = runtime->spatial.controls;
    state->spatial.rise_trigger = state->spatial.morph_trigger = 0;
    state->parameter_locks = runtime->parameter_locks;
    state->parameter_locks_high = runtime->parameter_locks_high;
    ts_sister_parameters_sanitize(&state->parameters,
        runtime->enabled ? runtime->machine.buffer.sample_rate : 48000u);
    if (selected_preset == NULL) selected_preset = runtime->selected_preset;
    if (selected_preset != NULL)
        snprintf(state->selected_preset, sizeof(state->selected_preset),
                 "%.47s", selected_preset);
    state->selected_preset_modified = runtime->selected_preset_modified;
}

int ts_sister_project_state_apply(const TsSisterProjectState *state,
                                  TsSisterRuntime *runtime,
                                  const TsInstrument *active_instrument)
{
    if (state == NULL || runtime == NULL || state->page_count == 0u ||
        state->page_count > TS_SISTER_RUNTIME_PAGE_LIMIT ||
        state->active_page >= state->page_count || !ts_master_clock_valid(&state->clock_controls) || !state_clock_position_valid(state) || !ts_mandala_valid(&state->mandala) || !ts_matrix_layout_valid(&state->matrix_layout)) return 0;
    if(!ts_matrix_effects_restore(&runtime->matrix_effects,&state->matrix,
        runtime->router.sample_rate?runtime->router.sample_rate:48000))return 0;
    runtime->source_switches = state->source_switches & TS_SISTER_SOURCE_ALL;
    memset(runtime->page_source_masks, 0, sizeof(runtime->page_source_masks));
    memcpy(runtime->page_source_masks, state->page_masks,
           state->page_count * sizeof(state->page_masks[0]));
    runtime->active_page = state->active_page;
    ts_sister_runtime_set_parameters(runtime, &state->parameters);
    /* Project Open restores a state, not a live pedalboard gesture. Otherwise
       a saved OFF master inherits the old/default ON level and can fade a
       wet-only route into silence minutes after loading. Live edits continue
       to use set_parameters and their configured transition clocks. */
    if(!ts_sister_post_fx_sync_controls(&runtime->post_fx,&runtime->parameters.fx))return 0;
    ts_master_eq_set(&runtime->master_eq,&state->master_eq);
    ts_master_eq_morph_set(&runtime->master_eq,&state->eq_morph);
    ts_compressor_set(&runtime->compressor,&state->compressor);
    ts_spatial_recall(&runtime->spatial,&state->spatial);
    ts_sister_runtime_set_router(runtime,&state->router);
    ts_matrix_set(&runtime->matrix,&state->matrix,runtime->router.sample_rate);
    /* Recall the saved law immediately, even if a live A/B fade was already
       heading towards that same choice when the project was opened. */
    runtime->matrix.main_clip_current=(float)ts_matrix_main_clip(&runtime->matrix.controls);
    runtime->matrix.main_clip_remaining=0;
    runtime->matrix_layout=state->matrix_layout;
    runtime->mandala = state->mandala;
    runtime->performance_transport=state->performance_transport&7u;
    runtime->performance_mixer=state->performance_mixer;
    runtime->clock_controls=state->clock_controls;
    runtime->master_clock=(TsMasterClock){.seconds=state->clock_seconds,
        .beats=state->clock_beats,.phase=state->clock_phase};
    runtime->router.transport.restore_valid=0;
    ts_router_performance_set(&runtime->router,&state->router_performance);
    ts_sister_runtime_set_insert(runtime,&state->insert);
    runtime->parameter_locks = state->parameter_locks;
    runtime->parameter_locks_high = state->parameter_locks_high;
    ts_sister_runtime_set_selected_preset(runtime, state->selected_preset);
    if (state->selected_preset_modified)
        ts_sister_runtime_mark_selected_preset_modified(runtime);
    if (active_instrument != NULL)
        (void)ts_sister_runtime_validate_source_mask(runtime, active_instrument);
    /* Publish once more after active-page validation so snapshots never expose
       a restored bit whose tile is absent or malformed in the loaded page. */
    ts_sister_runtime_set_sources(runtime, runtime->source_switches);
    return 1;
}

static int write_parameters(FILE *file, const TsSisterParameters *p)
{
    if (p->fx.slot_count < TS_SISTER_FX_SLOT_MIN || p->fx.slot_count > TS_SISTER_FX_SLOT_COUNT) return 0;
    if (fprintf(file,"MemoryMode=%d\nMemoryBlend=%.9g\nMemoryFadeSeconds=%.9g\n",p->memory_mode,p->memory_blend,p->memory_fade_seconds)<0 ||
        !ts_dark_matter_controls_write(file,"DarkMatter",&p->dark)) return 0;
    ts_prism_write_extensions(file, &p->prism);
    if (fprintf(file, "PrismInputShape=%d\nPrismOutputShape=%d\nPrismColor=%.9g\n",
        p->prism.input_shape, p->prism.output_shape, p->prism.color) < 0) return 0;
    if (fprintf(file, "PrismDryLevel=%.9g\nPrismMuteMask=%d\nPrismSoloMask=%d\n",
        p->prism.dry_level, p->prism.mute_mask, p->prism.solo_mask) < 0) return 0;
    if (fprintf(file, "PrismEnabled=%d\nPrismMode=%d\nPrismLenses=%d\nPrismSpread=%.9g\nPrismDrift=%.9g\nPrismFocus=%.9g\nPrismStereo=%.9g\nPrismBody=%.9g\nPrismMix=%.9g\nPrismOutputDb=%.9g\n",
        p->prism.enabled, p->prism.mode, p->prism.lenses, p->prism.spread, p->prism.drift, p->prism.focus, p->prism.stereo, p->prism.body, p->prism.mix, p->prism.output_db) < 0) return 0;
    for (int i = 0; i < TS_PRISM_LENSES; ++i)
        if (fprintf(file, "PrismPitchOffset%d=%.9g\nPrismPanOffset%d=%.9g\nPrismTrimDb%d=%.9g\n",
            i, p->prism.pitch_offset[i], i, p->prism.pan_offset[i], i, p->prism.trim_db[i]) < 0) return 0;
    if (fprintf(file,
        "H1Level=%.9g\nH1TimeMs=%.9g\nH1Feedback=%.9g\n"
        "H2Level=%.9g\nH2Scrub=%.9g\nH2Rate=%d\nH2Feedback=%.9g\n"
        "H3Level=%.9g\nH3Span=%.9g\nH3Rate=%d\nWow=%.9g\nDrop=%.9g\n"
        "DuckEnabled=%d\nDuckMode=%d\nDuckSensitivity=%.9g\nDecor=%d\n"
        "Width=%.9g\nFilterType=%d\nFilterCutoff=%.9g\nFilterQ=%.9g\n"
        "FilterGain=%.9g\nInput=%.9g\nTilesGain=%.9g\nFmGain=%.9g\n"
        "ExternalGain=%.9g\nPreviewGain=%.9g\nTapeheadGain=%.9g\nDry=%.9g\nWet=%.9g\nOut=%.9g\n"
        "FxReturnGain=%.9g\n"
        "Erase=%.9g\nGhostTone=%.9g\nSoak=%.9g\nBleed=%.9g\n"
        "SoakTargets=%u\nReverbType=%d\nReverbSize=%.9g\nReverbMix=%.9g\n"
        "FxEnabled=%d\nReverbEnabled=%d\nDelayEnabled=%d\n"
        "DistortionEnabled=%d\nGrainEnabled=%d\n"
        "FxTransition=%.9g\nMasterFxTransition=%.9g\n"
        "ReverbDecay=%.9g\nReverbGainDb=%.9g\nReverbTargets=%u\nDelayTime=%.9g\n"
        "DelayFeedback=%.9g\nDelayMix=%.9g\nDelayGainDb=%.9g\nDelayTargets=%u\n"
        "DistortionDrive=%.9g\nDistortionTone=%.9g\nDistortionMix=%.9g\n"
        "DistortionGainDb=%.9g\nDistortionTargets=%u\n"
        "GrainSize=%.9g\nGrainDensity=%.9g\nGrainPitch=%.9g\n"
        "GrainMix=%.9g\nGrainGainDb=%.9g\nGrainTargets=%u\n"
        "MasterFxFeedback=%.9g\nBufferSeconds=%.9g\n"
        "FalloutEnabled=%d\nFalloutMix=%.9g\nFalloutFeedback=%.9g\n"
        "FalloutNoise=%.9g\nFalloutNoiseType=%d\nFalloutTransition=%.9g\n"
        "FalloutDropEnabled=%d\nFalloutDropRate=%.9g\n"
        "FalloutPanEnabled=%d\nFalloutPanRate=%.9g\n"
        "FalloutSkipEnabled=%d\nFalloutSkipSpan=%.9g\nFalloutSkipRate=%.9g\n"
        "FalloutBitEnabled=%d\nFalloutBitQuality=%.9g\n"
        "FalloutBitResolution=%.9g\nFalloutBitRate=%.9g\n"
        "FalloutPitchEnabled=%d\nFalloutPitch=%.9g\n"
        "FalloutPitchRamp=%.9g\nFalloutPitchRate=%.9g\n"
        "FalloutComponentTransition=%.9g\nFalloutMasterTransition=%.9g\n"
        "FalloutLfoRate=%.9g\nFalloutLfoIntensity=%.9g\n"
        "FalloutLfoTargets=%u\nFalloutRiseMode=%d\n"
        "FalloutRiseLength=%.9g\nFalloutRiseIntensity=%.9g\n"
        "FalloutRiseTargets=%u\n",
        p->head1_level, p->head1_time_ms, p->head1_feedback,
        p->head2_level, p->head2_scrub, p->head2_rate_index, p->head2_feedback,
        p->head3_level, p->head3_span, p->head3_rate_index, p->wow, p->drop,
        p->duck_enabled, p->duck_mode, p->duck_sensitivity,
        p->decorrelation_enabled, p->width, p->filter_type,
        p->filter_cutoff_hz, p->filter_q, p->filter_gain_db,
        p->input_gain, p->tiles_gain, p->fm_gain, p->external_gain,
        p->preview_gain, p->tapehead_gain, p->monitor_dry, p->monitor_wet,
        p->mix_output_gain,
        p->fx_return_gain,
        p->write_erase, p->ghost_tone, p->soak, p->bleed,
        (unsigned)p->soak_targets, p->fx.reverb_type, p->fx.reverb_size,
        p->fx.reverb_mix,
        p->fx.enabled, p->fx.reverb_enabled, p->fx.delay_enabled,
        p->fx.distortion_enabled, p->fx.grain_enabled,
        p->fx.transition, p->fx.master_transition,
        p->fx.reverb_decay, p->fx.reverb_gain_db,
        (unsigned)p->fx.reverb_targets,
        p->fx.delay_time, p->fx.delay_feedback, p->fx.delay_mix,
        p->fx.delay_gain_db, (unsigned)p->fx.delay_targets,
        p->fx.distortion_drive,
        p->fx.distortion_tone, p->fx.distortion_mix,
        p->fx.distortion_gain_db, (unsigned)p->fx.distortion_targets,
        p->fx.grain_size, p->fx.grain_density, p->fx.grain_pitch,
        p->fx.grain_mix, p->fx.grain_gain_db,
        (unsigned)p->fx.grain_targets,
        p->fx.master_feedback,
        p->buffer_seconds, p->fx.fallout.enabled, p->fx.fallout.mix,
        p->fx.fallout.feedback, p->fx.fallout.noise,
        p->fx.fallout.noise_type, p->fx.fallout.transition,
        p->fx.fallout.drop_enabled, p->fx.fallout.drop_rate,
        p->fx.fallout.pan_enabled, p->fx.fallout.pan_rate,
        p->fx.fallout.skip_enabled, p->fx.fallout.skip_span,
        p->fx.fallout.skip_rate, p->fx.fallout.bit_enabled,
        p->fx.fallout.bit_quality, p->fx.fallout.bit_resolution,
        p->fx.fallout.bit_rate, p->fx.fallout.pitch_enabled,
        p->fx.fallout.pitch, p->fx.fallout.pitch_ramp,
        p->fx.fallout.pitch_rate, p->fx.fallout.component_transition,
        p->fx.fallout.master_transition,
        p->fx.fallout.lfo_rate,
        p->fx.fallout.lfo_intensity,
        (unsigned)p->fx.fallout.lfo_targets, p->fx.fallout.rise_mode,
        p->fx.fallout.rise_length, p->fx.fallout.rise_intensity,
        (unsigned)p->fx.fallout.rise_targets) < 0) return 0;
    if (fprintf(file, "SlotCount=%d\n", p->fx.slot_count) < 0) return 0;
    if(fprintf(file,"NextSlotId=%u\n",p->fx.next_slot_id)<0)return 0;
    for (int index = 0; index < p->fx.slot_count; ++index) {
        const TsSisterFxSlotControls *slot = &p->fx.slot[index];
        if(fprintf(file,"Slot%dId=%u\n",index+1,slot->id)<0)return 0;
        if(slot->type==TS_SISTER_FX_SUNVOX){char key[48];snprintf(key,sizeof(key),"Slot%dSunVox",index+1);if(!ts_sunvox_write(file,key,&slot->sunvox))return 0;}
        if (fprintf(file,
            "Slot%dType=%d\nSlot%dEnabled=%d\nSlot%dPlacement=%u\n"
            "Slot%dGainDb=%.9g\nSlot%dA=%.9g\nSlot%dB=%.9g\n"
            "Slot%dC=%.9g\nSlot%dMix=%.9g\n",
            index + 1, slot->type, index + 1, slot->enabled,
            index + 1, (unsigned)slot->placement,
            index + 1, slot->gain_db, index + 1, slot->parameter_a,
            index + 1, slot->parameter_b, index + 1, slot->parameter_c,
            index + 1, slot->mix) < 0) return 0;
        if (fprintf(file, "Slot%dLocks=%u\n", index + 1, (unsigned)slot->parameter_locks) < 0) return 0;
        char transient_key[40];snprintf(transient_key,sizeof(transient_key),"Slot%dTransient",index+1);
        if(!ts_transient_states_write(file,transient_key,slot->transient_power,&slot->transient_states))return 0;
        if(slot->type==TS_SISTER_FX_FERRITE){snprintf(transient_key,sizeof(transient_key),"Slot%dFerrite",index+1);if(!ts_ferrite_write(file,transient_key,&slot->ferrite))return 0;}
        if(slot->type==TS_SISTER_FX_EQ){snprintf(transient_key,sizeof(transient_key),"Slot%dEq",index+1);if(!ts_eq_curve_write(file,transient_key,&slot->eq))return 0;}
        if(slot->type==TS_SISTER_FX_AUTOPAN){snprintf(transient_key,sizeof(transient_key),"Slot%dAutoPan",index+1);if(!ts_autopan_write(file,transient_key,&slot->autopan))return 0;}
        if(slot->type==TS_SISTER_FX_FILTER || slot->filter.captured){snprintf(transient_key,sizeof(transient_key),"Slot%dFilter",index+1);if(!ts_character_filter_write(file,transient_key,&slot->filter))return 0;}
        const TsGrainStates *bank=&slot->grain_states;
        if(fprintf(file,"Slot%dStateMask=%u\nSlot%dStateSelected=%u\nSlot%dStateSeconds=%.9g\n",
            index+1,(unsigned)bank->captured,index+1,(unsigned)bank->selected,index+1,bank->seconds)<0)return 0;
        for(int state=0;state<TS_GRAIN_STATES;++state)for(int p=0;p<3;++p)
            if(fprintf(file,"Slot%dState%d%c=%.9g\n",index+1,state+1,'A'+p,bank->value[state][p])<0)return 0;
    }
    return 1;
}

/* Keep clips beside the project portable without copying large media into a
   save. Missing references stay intact so the editor can replace them. */
static void video_reference(TsMandalaConfig *config,const char *state_path,int loading)
{
    if(!config->video_path[0])return;
    char directory[2048],absolute[4096],candidate[4096];
    snprintf(directory,sizeof(directory),"%s",state_path);
    char *end=NULL;
    for(char *p=directory;*p;++p)if(*p=='/' || *p=='\\')end=p;
    if(end)end[1]=0;else snprintf(directory,sizeof(directory),".");
#ifdef _WIN32
    if(!_fullpath(absolute,directory,sizeof(absolute)))return;
#else
    char *resolved=realpath(directory,NULL);
    if(!resolved)return;
    snprintf(absolute,sizeof(absolute),"%s",resolved);free(resolved);
#endif
    for(char *p=absolute;*p;++p)if(*p=='\\')*p='/';
    size_t n=strlen(absolute);
    if(n && absolute[n-1]!='/'){absolute[n++]='/';absolute[n]=0;}
    int is_absolute=config->video_path[0]=='/' || config->video_path[0]=='\\' ||
        (isalpha((unsigned char)config->video_path[0]) && config->video_path[1]==':');
    if(loading) {
        if(is_absolute)return;
        if(snprintf(candidate,sizeof(candidate),"%s%s",absolute,config->video_path)>=(int)sizeof(config->video_path))return;
#ifdef _WIN32
        if(_fullpath(absolute,candidate,sizeof(absolute)))snprintf(candidate,sizeof(candidate),"%s",absolute);
#else
        char *resolved=realpath(candidate,NULL);
        if(resolved){snprintf(candidate,sizeof(candidate),"%s",resolved);free(resolved);}
#endif
    } else {
        if(!is_absolute)return;
        snprintf(candidate,sizeof(candidate),"%s",config->video_path);
        for(char *p=candidate;*p;++p)if(*p=='\\')*p='/';
        /* Try the sidecar directory, then its parent (the project folder). */
        for(int parent=0;parent<2;++parent) {
#ifdef _WIN32
            int match=!_strnicmp(candidate,absolute,n);
#else
            int match=!strncmp(candidate,absolute,n);
#endif
            if(match) {
                char relative[1024];snprintf(relative,sizeof(relative),"%s%s",parent?"../":"",candidate+n);
                snprintf(candidate,sizeof(candidate),"%s",relative);break;
            }
            if(n<2)return;
            absolute[--n]=0;char *slash=strrchr(absolute,'/');if(!slash)return;
            n=(size_t)(slash-absolute)+1;absolute[n]=0;
            if(parent==1)return;
        }
    }
    if(strlen(candidate)>=sizeof(config->video_path))return;
    memset(config->video_path,0,sizeof(config->video_path));
    memcpy(config->video_path,candidate,strlen(candidate));
}

int ts_sister_project_state_save_file(const TsSisterProjectState *state,
                                      const char *path,
                                      char *error, size_t error_size)
{
    char temporary[1224];
    FILE *file;
    int failed;
    if (state == NULL || state->page_count == 0u ||
        state->page_count > TS_SISTER_RUNTIME_PAGE_LIMIT ||
        state->active_page >= state->page_count || !project_view_valid(&state->view) ||
        !ts_master_clock_valid(&state->clock_controls) || !state_clock_position_valid(state) ||
        path == NULL || path[0] == '\0' ||
        snprintf(temporary, sizeof(temporary), "%s.tapesister-tmp", path) < 0 ||
        strlen(path) + 20u >= sizeof(temporary)) {
        state_error(error, error_size, "Invalid Sister project state");
        return 0;
    }
    file = fopen(temporary, "wb");
    if (file == NULL) {
        state_error(error, error_size, "Could not create Sister project state");
        return 0;
    }
    const char *state_header=state->clock_controls.enabled || state->clock_controls.position_custom?
        "TapeSister Sister Project State / Clock Routes 1":"TapeSister Sister Project State";
    failed = fprintf(file,
        "%s\nVersion=%d\nPageCount=%zu\n"
        "ActivePage=%zu\nRoutes=%u\nSelectedPreset=%s\n"
        "SelectedPresetModified=%d\nParameterLocks=%016" PRIX64
        "\nParameterLocksHigh=%016" PRIX64 "\n",
        state_header, TS_SISTER_PROJECT_STATE_VERSION, state->page_count, state->active_page,
        (unsigned)(state->source_switches & TS_SISTER_SOURCE_ALL),
        state->selected_preset, state->selected_preset_modified != 0,
        state->parameter_locks, state->parameter_locks_high) < 0;
    for (size_t page = 0u; page < state->page_count && !failed; ++page)
        failed = fprintf(file, "Mask.%zu=%04X\n", page,
                         state->page_masks[page]) < 0;
    if (!failed) {TsMandalaConfig visual=state->mandala;video_reference(&visual,path,0);failed=!ts_mandala_write(file,&visual);}
    if (!failed) failed = !write_parameters(file, &state->parameters);
    if (!failed) failed = !ts_master_eq_write(file,&state->master_eq);
    if (!failed) failed = !ts_eq_morph_write(file,&state->eq_morph);
    if (!failed) failed = !ts_spatial_write(file,&state->spatial);
    if (!failed) failed = !ts_router_write(file,&state->router);
    if (!failed) failed = !ts_compressor_write(file,&state->compressor);
    if (!failed) failed = !ts_matrix_write(file,&state->matrix);
    if (!failed) failed = !ts_matrix_layout_write(file,&state->matrix_layout);
    if (!failed) failed = !ts_router_performance_write(file,&state->router_performance);
    if (!failed) failed = !ts_master_clock_write(file,&state->clock_controls);
    if (!failed) failed = fprintf(file,"Clock.Cursor=%.17g %.17g %.17g\n",
        state->clock_seconds,state->clock_beats,state->clock_phase)<0;
    if (!failed) failed = fprintf(file,"PerformanceTransport=%u\nPerformance.Restart=%u\nPerformance.ArpSync=%u\nPerformance.AlwaysOnTop=%u\n",
        state->performance_transport&7u,state->performance_mixer.restart,state->performance_mixer.arp_sync,state->performance_mixer.always_on_top)<0;
    for(int i=0;!failed && i<4;++i)failed=fprintf(file,"Performance.Gain%d=%.9g\n",i,state->performance_mixer.gain[i])<0;
    for(int i=0;!failed && i<TS_PERFORMANCE_INPUTS;++i)
        if(state->performance_mixer.input_enabled[i] || state->performance_mixer.input_gain[i]!=1)
            failed=fprintf(file,"Performance.Input%d=%u %.9g\n",i,
                state->performance_mixer.input_enabled[i],state->performance_mixer.input_gain[i])<0;
    if (!failed) failed = !ts_keyboard_sequence_bank_write(file,&state->keyboard_sequence);
    if (!failed) failed = !project_view_write(file,&state->view);
    if (!failed) failed = !ts_insert_write(file,&state->insert);
    if (fclose(file) != 0) failed = 1;
    if (!failed) {
#ifdef _WIN32
        failed = !MoveFileExA(temporary, path,
                              MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
#else
        failed = rename(temporary, path) != 0;
#endif
    }
    if (failed) {
        remove(temporary);
        state_error(error, error_size,
                    "Could not atomically save Sister project state");
        return 0;
    }
    state_error(error, error_size, "");
    return 1;
}

int ts_sister_project_state_save(const TsSisterProjectState *state,
                                 const char *project_path,
                                 char *error, size_t error_size)
{
    char path[1200];
    if (!state_path(project_path, path, sizeof(path))) {
        state_error(error, error_size, "Invalid Sister project path");
        return 0;
    }
    return ts_sister_project_state_save_file(state, path, error, error_size);
}

static char *trim(char *text)
{
    char *end;
    while (*text != '\0' && isspace((unsigned char)*text)) ++text;
    end = text + strlen(text);
    while (end > text && isspace((unsigned char)end[-1])) --end;
    *end = '\0';
    return text;
}

static int parse_float_value(const char *text, float *value)
{
    char *end;
    double parsed;
    errno = 0;
    parsed = strtod(text, &end);
    if (errno != 0 || end == text || *trim(end) != '\0' || !isfinite(parsed)) return 0;
    *value = (float)parsed;
    return isfinite(*value);
}

static int parse_size_value(const char *text, size_t *value)
{
    char *end;
    unsigned long long parsed;
    errno = 0;
    parsed = strtoull(text, &end, 10);
    if (errno != 0 || end == text || *trim(end) != '\0' || parsed > SIZE_MAX) return 0;
    *value = (size_t)parsed;
    return 1;
}

static int parse_int_value(const char *text, int *value)
{
    char *end;
    long parsed;
    errno = 0;
    parsed = strtol(text, &end, 10);
    if (errno != 0 || end == text || *trim(end) != '\0' ||
        parsed < -2147483647L - 1L || parsed > 2147483647L) return 0;
    *value = (int)parsed;
    return 1;
}

static int parse_u64_hex_value(const char *text, uint64_t *value)
{
    char *end;
    unsigned long long parsed;
    errno = 0;
    parsed = strtoull(text, &end, 16);
    if (errno != 0 || end == text || *trim(end) != '\0') return 0;
    *value = (uint64_t)parsed;
    return 1;
}

static int assign_parameter(TsSisterParameters *p, const char *key,
                            const char *value)
{
    int integer;
    int slot_number;
    char slot_field[32];
#define PF(name, member) if (strcmp(key, name) == 0) return parse_float_value(value, &p->member)
#define PI(name, member) if (strcmp(key, name) == 0) return parse_int_value(value, &p->member)
    if(!strcmp(key,"NextSlotId")){if(!parse_int_value(value,&integer) || integer<0)return 0;p->fx.next_slot_id=(uint32_t)integer;return 1;}
    if (strcmp(key, "SlotCount") == 0) {
        if (!parse_int_value(value, &integer) || integer < TS_SISTER_FX_SLOT_MIN || integer > TS_SISTER_FX_SLOT_COUNT) return 0;
        p->fx.slot_count = integer;
        for(int i=integer;i<TS_SISTER_FX_SLOT_COUNT;++i)p->fx.slot[i]=ts_sister_fx_empty_slot();
        return 1;
    }
    if (sscanf(key, "Slot%d%31s", &slot_number, slot_field) == 2 &&
        slot_number >= 1 && slot_number <= TS_SISTER_FX_SLOT_COUNT) {
        if (slot_number > p->fx.slot_count) p->fx.slot_count = slot_number;
        TsSisterFxSlotControls *slot = &p->fx.slot[slot_number - 1];
        if(!strcmp(slot_field,"Id")){if(!parse_int_value(value,&integer) || integer<0)return 0;slot->id=(uint32_t)integer;return 1;}
        if(!strcmp(slot_field,"Ferrite"))return ts_ferrite_read(&slot->ferrite,value);
        if(!strcmp(slot_field,"Eq"))return ts_eq_curve_read(&slot->eq,value);
        if(!strcmp(slot_field,"AutoPan"))return ts_autopan_read(&slot->autopan,value);
        if(!strncmp(slot_field,"SunVox.",7))return ts_sunvox_read(&slot->sunvox,slot_field+7,value)==1;
        if(!strcmp(slot_field,"Filter"))return ts_character_filter_read(&slot->filter,value);
        if(!strcmp(slot_field,"Transient"))return ts_transient_states_read(value,&slot->transient_power,&slot->transient_states);
        if(!strcmp(slot_field,"StateSeconds"))return parse_float_value(value,&slot->grain_states.seconds);
        if(!strcmp(slot_field,"StateMask") || !strcmp(slot_field,"StateSelected")) {
            int maximum=!strcmp(slot_field,"StateMask")?31:TS_GRAIN_STATES;
            if(!parse_int_value(value,&integer) || integer<0 || integer>maximum)return 0;
            if(maximum==31)slot->grain_states.captured=(uint8_t)integer;else slot->grain_states.selected=(uint8_t)integer;
            return 1;
        }
        int state;char parameter,extra;
        if(sscanf(slot_field,"State%d%c%c",&state,&parameter,&extra)==2 && state>=1 && state<=TS_GRAIN_STATES && parameter>='A' && parameter<='C')
            return parse_float_value(value,&slot->grain_states.value[state-1][parameter-'A']);
        if (strcmp(slot_field, "Locks") == 0) {
            if (!parse_int_value(value, &integer) || integer < 0 || integer > 31) return 0;
            slot->parameter_locks = (uint8_t)integer; return 1;
        }
        if (strcmp(slot_field, "Type") == 0) {
            if (!parse_int_value(value, &integer)) return 0;
            slot->type = (TsSisterFxType)integer;
            return 1;
        }
        if (strcmp(slot_field, "Enabled") == 0)
            return parse_int_value(value, &slot->enabled);
        if (strcmp(slot_field, "Placement") == 0) {
            if (!parse_int_value(value, &integer) || integer < 0 ||
                integer > 255) return 0;
            slot->placement = (uint8_t)integer;
            return 1;
        }
        if (strcmp(slot_field, "GainDb") == 0)
            return parse_float_value(value, &slot->gain_db);
        if (strcmp(slot_field, "A") == 0)
            return parse_float_value(value, &slot->parameter_a);
        if (strcmp(slot_field, "B") == 0)
            return parse_float_value(value, &slot->parameter_b);
        if (strcmp(slot_field, "C") == 0)
            return parse_float_value(value, &slot->parameter_c);
        if (strcmp(slot_field, "Mix") == 0)
            return parse_float_value(value, &slot->mix);
        return 1;
    }
    if (!strncmp(key, "P2.", 3) || !strncmp(key, "P3.", 3) || !strncmp(key, "P4.", 3)) return ts_prism_read_field(&p->prism,key,value)>0;
    for (int i = 0; i < TS_PRISM_LENSES; ++i) {
        char lens_key[40];
        snprintf(lens_key, sizeof(lens_key), "PrismPitchOffset%d", i);
        if (!strcmp(key, lens_key)) return parse_float_value(value, &p->prism.pitch_offset[i]);
        snprintf(lens_key, sizeof(lens_key), "PrismPanOffset%d", i);
        if (!strcmp(key, lens_key)) return parse_float_value(value, &p->prism.pan_offset[i]);
        snprintf(lens_key, sizeof(lens_key), "PrismTrimDb%d", i);
        if (!strcmp(key, lens_key)) return parse_float_value(value, &p->prism.trim_db[i]);
    }
    PF("PrismDryLevel", prism.dry_level);
    PI("PrismMuteMask", prism.mute_mask);
    PI("PrismSoloMask", prism.solo_mask);
    PI("PrismInputShape", prism.input_shape);
    PI("PrismOutputShape", prism.output_shape);
    PF("PrismColor", prism.color);
    PI("PrismEnabled", prism.enabled);
    PI("PrismMode", prism.mode);
    PI("PrismLenses", prism.lenses);
    PF("PrismSpread", prism.spread);
    PF("PrismDrift", prism.drift);
    PF("PrismFocus", prism.focus);
    PF("PrismStereo", prism.stereo);
    PF("PrismBody", prism.body);
    PF("PrismMix", prism.mix);
    PF("PrismOutputDb", prism.output_db);
    PI("MemoryMode", memory_mode);
    PF("MemoryBlend", memory_blend);
    PF("MemoryFadeSeconds", memory_fade_seconds);
    if (!strcmp(key,"DarkMatter")) return ts_dark_matter_controls_read(&p->dark,value);
    PF("H1Level", head1_level); PF("H1TimeMs", head1_time_ms); PF("H1Feedback", head1_feedback);
    PF("H2Level", head2_level); PF("H2Scrub", head2_scrub); PI("H2Rate", head2_rate_index);
    PF("H2Feedback", head2_feedback); PF("H3Level", head3_level); PF("H3Span", head3_span);
    PI("H3Rate", head3_rate_index); PF("Wow", wow); PF("Drop", drop);
    PI("DuckEnabled", duck_enabled);
    if (strcmp(key, "DuckMode") == 0) { if (!parse_int_value(value, &integer)) return 0; p->duck_mode = (TsSisterDuckMode)integer; return 1; }
    PF("DuckSensitivity", duck_sensitivity); PI("Decor", decorrelation_enabled);
    PF("Width", width);
    if (strcmp(key, "FilterType") == 0) { if (!parse_int_value(value, &integer)) return 0; p->filter_type = (TsSisterFilterType)integer; return 1; }
    PF("FilterCutoff", filter_cutoff_hz); PF("FilterQ", filter_q); PF("FilterGain", filter_gain_db);
    PF("Input", input_gain); PF("TilesGain", tiles_gain); PF("FmGain", fm_gain);
    PF("ExternalGain", external_gain); PF("PreviewGain", preview_gain);
    PF("TapeheadGain", tapehead_gain);
    PF("Dry", monitor_dry); PF("Wet", monitor_wet);
    PF("Out", mix_output_gain); PF("FxReturnGain", fx_return_gain);
    PF("Erase", write_erase); PF("GhostTone", ghost_tone);
    PF("Soak", soak); PF("Bleed", bleed);
    if (strcmp(key, "SoakTargets") == 0) {
        if (!parse_int_value(value, &integer) || integer < 0 ||
            integer > 255) return 0;
        p->soak_targets = (uint8_t)integer;
        return 1;
    }
    if (strcmp(key, "ReverbType") == 0) {
        if (!parse_int_value(value, &integer)) return 0;
        p->fx.reverb_type = (TsSisterReverbType)integer;
        p->fx.reverb_size = ts_sister_reverb_legacy_size(
            p->fx.reverb_type);
        return 1;
    }
    PF("ReverbSize", fx.reverb_size);
    PI("FxEnabled", fx.enabled); PI("ReverbEnabled", fx.reverb_enabled);
    PI("DelayEnabled", fx.delay_enabled);
    PI("DistortionEnabled", fx.distortion_enabled);
    PI("GrainEnabled", fx.grain_enabled);
    if (strcmp(key, "FxTransition") == 0) {
        if (!parse_float_value(value, &p->fx.transition)) return 0;
        p->fx.master_transition = p->fx.transition;
        return 1;
    }
    PF("MasterFxTransition", fx.master_transition);
    PF("ReverbMix", fx.reverb_mix); PF("ReverbDecay", fx.reverb_decay);
    PF("ReverbGainDb", fx.reverb_gain_db);
    PF("DelayTime", fx.delay_time); PF("DelayFeedback", fx.delay_feedback);
    PF("DelayMix", fx.delay_mix); PF("DelayGainDb", fx.delay_gain_db);
    PF("DistortionDrive", fx.distortion_drive);
    PF("DistortionTone", fx.distortion_tone); PF("DistortionMix", fx.distortion_mix);
    PF("DistortionGainDb", fx.distortion_gain_db);
    PF("GrainSize", fx.grain_size); PF("GrainDensity", fx.grain_density);
    PF("GrainPitch", fx.grain_pitch); PF("GrainMix", fx.grain_mix);
    PF("GrainGainDb", fx.grain_gain_db);
    PF("MasterFxFeedback", fx.master_feedback);
    PF("BufferSeconds", buffer_seconds);
    PI("FalloutEnabled", fx.fallout.enabled);
    PF("FalloutMix", fx.fallout.mix); PF("FalloutFeedback", fx.fallout.feedback);
    PF("FalloutNoise", fx.fallout.noise);
    if (strcmp(key, "FalloutNoiseType") == 0) {
        if (!parse_int_value(value, &integer)) return 0;
        p->fx.fallout.noise_type = (TsSisterFalloutNoiseType)integer;
        return 1;
    }
    PF("FalloutTransition", fx.fallout.transition);
    if (strcmp(key, "FalloutComponentTransition") == 0) {
        if (!parse_float_value(value,
                               &p->fx.fallout.component_transition)) return 0;
        p->fx.fallout.master_transition =
            p->fx.fallout.component_transition;
        return 1;
    }
    PF("FalloutMasterTransition", fx.fallout.master_transition);
    PI("FalloutDropEnabled", fx.fallout.drop_enabled);
    PF("FalloutDropRate", fx.fallout.drop_rate);
    PI("FalloutPanEnabled", fx.fallout.pan_enabled);
    PF("FalloutPanRate", fx.fallout.pan_rate);
    PI("FalloutSkipEnabled", fx.fallout.skip_enabled);
    PF("FalloutSkipSpan", fx.fallout.skip_span); PF("FalloutSkipRate", fx.fallout.skip_rate);
    PI("FalloutBitEnabled", fx.fallout.bit_enabled);
    PF("FalloutBitQuality", fx.fallout.bit_quality);
    PF("FalloutBitResolution", fx.fallout.bit_resolution); PF("FalloutBitRate", fx.fallout.bit_rate);
    PI("FalloutPitchEnabled", fx.fallout.pitch_enabled);
    PF("FalloutPitch", fx.fallout.pitch); PF("FalloutPitchRamp", fx.fallout.pitch_ramp);
    PF("FalloutPitchRate", fx.fallout.pitch_rate);
    PF("FalloutLfoRate", fx.fallout.lfo_rate);
    PF("FalloutLfoIntensity", fx.fallout.lfo_intensity);
    if (strcmp(key, "FalloutLfoTargets") == 0) {
        if (!parse_int_value(value, &integer) || integer < 0) return 0;
        p->fx.fallout.lfo_targets = (uint32_t)integer;
        return 1;
    }
    if (strcmp(key, "FalloutRiseMode") == 0) {
        if (!parse_int_value(value, &integer)) return 0;
        p->fx.fallout.rise_mode = (TsSisterFalloutRiseMode)integer;
        return 1;
    }
    PF("FalloutRiseLength", fx.fallout.rise_length);
    PF("FalloutRiseIntensity", fx.fallout.rise_intensity);
    if (strcmp(key, "FalloutRiseTargets") == 0) {
        if (!parse_int_value(value, &integer) || integer < 0) return 0;
        p->fx.fallout.rise_targets = (uint32_t)integer;
        return 1;
    }
    if (strcmp(key, "ReverbTargets") == 0 ||
        strcmp(key, "DelayTargets") == 0 ||
        strcmp(key, "DistortionTargets") == 0 ||
        strcmp(key, "GrainTargets") == 0) {
        uint8_t *target = strcmp(key, "ReverbTargets") == 0 ?
            &p->fx.reverb_targets : strcmp(key, "DelayTargets") == 0 ?
            &p->fx.delay_targets : strcmp(key, "DistortionTargets") == 0 ?
            &p->fx.distortion_targets : &p->fx.grain_targets;
        if (!parse_int_value(value, &integer) || integer < 0 || integer > 255)
            return 0;
        *target = (uint8_t)integer; return 1;
    }
#undef PF
#undef PI
    return 1;
}

static int state_load_file(TsSisterProjectState *state, TsSisterProjectState *loaded,
                                      const char *path,
                                      uint32_t sample_rate, int *present,
                                      char *error, size_t error_size)
{
    char line[4096];
    FILE *file;
    int line_number = 0, header = 0, version = 0, have_pages = 0;
    unsigned view_fields=0;
    if (present != NULL) *present = 0;
    if (state == NULL || path == NULL || path[0] == '\0') return 0;
    file = fopen(path, "rb");
    if (file == NULL) {
        if (errno == ENOENT) {
            ts_sister_project_state_init(state, sample_rate);
            state_error(error, error_size, "");
            return 1;
        }
        state_error(error, error_size, "Could not open Sister project state");
        return 0;
    }
    ts_sister_project_state_init(loaded, sample_rate);
    loaded->parameters.fx.slot_count = 5; /* Legacy files had five rows before explicit counts. */
    memset(loaded->page_masks, 0, sizeof(loaded->page_masks));
    while (fgets(line, sizeof(line), file) != NULL) {
        char *key = trim(line), *value;
        ++line_number;
        if (*key == '\0' || *key == ';' || *key == '#') continue;
        if (!header) {
            if (strcmp(key, "TapeSister Sister Project State") != 0 &&
                strcmp(key,"TapeSister Sister Project State / Clock Routes 1") != 0) goto malformed;
            header = 1;
            continue;
        }
        value = strchr(key, '=');
        if (value == NULL) goto malformed;
        *value++ = '\0'; key = trim(key); value = trim(value);
        if (strcmp(key, "Version") == 0) {
            int parsed;
            if (!parse_int_value(value, &parsed) || parsed < 1) goto malformed;
            version = parsed;
        } else if (strcmp(key, "PageCount") == 0) {
            if (!parse_size_value(value, &loaded->page_count) || loaded->page_count == 0u ||
                loaded->page_count > TS_SISTER_RUNTIME_PAGE_LIMIT) goto malformed;
            have_pages = 1;
        } else if (strcmp(key, "ActivePage") == 0) {
            if (!parse_size_value(value, &loaded->active_page)) goto malformed;
        } else if (strcmp(key, "Routes") == 0) {
            int parsed;
            if (!parse_int_value(value, &parsed) || parsed < 0) goto malformed;
            loaded->source_switches = (uint8_t)parsed & TS_SISTER_SOURCE_ALL;
        } else if (strcmp(key, "SelectedPreset") == 0) {
            if (strlen(value) > TS_SISTER_PROJECT_PRESET_NAME_MAX) goto malformed;
            snprintf(loaded->selected_preset, sizeof(loaded->selected_preset), "%s", value);
        } else if (strcmp(key, "SelectedPresetModified") == 0) {
            if (!parse_int_value(value, &loaded->selected_preset_modified) ||
                (loaded->selected_preset_modified != 0 &&
                 loaded->selected_preset_modified != 1)) goto malformed;
        } else if (strcmp(key, "ParameterLocks") == 0) {
            if (!parse_u64_hex_value(value, &loaded->parameter_locks))
                goto malformed;
        } else if (strcmp(key, "ParameterLocksHigh") == 0) {
            if (!parse_u64_hex_value(value, &loaded->parameter_locks_high))
                goto malformed;
        } else if (!strncmp(key,"ProjectView.",12)) {
            if(!project_view_read(&loaded->view,&view_fields,key,value))goto malformed;
        } else if (strncmp(key, "Mask.", 5u) == 0) {
            size_t page;
            char *end;
            unsigned long parsed_mask;
            if (!parse_size_value(key + 5, &page) || page >= TS_SISTER_RUNTIME_PAGE_LIMIT) goto malformed;
            errno = 0; parsed_mask = strtoul(value, &end, 16);
            if (errno != 0 || end == value || *trim(end) != '\0' || parsed_mask > 0xffffu) goto malformed;
            loaded->page_masks[page] = (uint16_t)parsed_mask;
        } else if (!strncmp(key,"Mandala.",8)) {
            if(ts_mandala_read(&loaded->mandala,key,value)<0)goto malformed;
        } else if (!strcmp(key,"PerformanceTransport")) {
            int mask;if(!parse_int_value(value,&mask) || mask<0 || mask>7)goto malformed;loaded->performance_transport=(unsigned)mask;
        } else if (!strncmp(key,"Performance.Input",17)) {
            int channel,enabled;float gain;char extra;
            if(!parse_int_value(key+17,&channel) || channel<0 || channel>=TS_PERFORMANCE_INPUTS ||
               sscanf(value,"%d %f %c",&enabled,&gain,&extra)!=2 || (enabled!=0 && enabled!=1) ||
               !isfinite(gain) || gain<0 || gain>2)goto malformed;
            loaded->performance_mixer.input_enabled[channel]=(uint8_t)enabled;
            loaded->performance_mixer.input_gain[channel]=gain;
        } else if (!strncmp(key,"Performance.Gain",16)) {
            int channel;float gain;
            if(!parse_int_value(key+16,&channel) || channel<0 || channel>3 ||
               !parse_float_value(value,&gain) || gain<0 || gain>2)goto malformed;
            loaded->performance_mixer.gain[channel]=gain;
        } else if (!strcmp(key,"Performance.Restart") || !strcmp(key,"Performance.ArpSync") || !strcmp(key,"Performance.AlwaysOnTop")) {
            int v,clock=!strcmp(key,"Performance.ArpSync");
            if(!parse_int_value(value,&v) || v<0 || v>(clock?3:1))goto malformed;
            if(clock)loaded->performance_mixer.arp_sync=v;
            else if(!strcmp(key,"Performance.Restart"))loaded->performance_mixer.restart=v;
            else loaded->performance_mixer.always_on_top=v;
        } else if (!strcmp(key,"Clock.Cursor")) {
            char extra;
            if(sscanf(value,"%lf %lf %lf %c",&loaded->clock_seconds,
                &loaded->clock_beats,&loaded->clock_phase,&extra)!=3)goto malformed;
        } else if (!strncmp(key,"Clock.",6)) {
            if(ts_master_clock_read(&loaded->clock_controls,key,value)!=1)goto malformed;
        } else if (!strncmp(key,"Arp.",4)) {
            if(ts_keyboard_sequence_bank_read(&loaded->keyboard_sequence,key,value)<0)goto malformed;
        } else if (!strncmp(key,"Spatial.",8)) {
            if(ts_spatial_read(&loaded->spatial,key,value)<0)goto malformed;
        } else if (!strncmp(key,"Insert.",7)) {
            if(ts_insert_read(&loaded->insert,key,value)<0)goto malformed;
        } else if (!strncmp(key,"RouterPerf.",11)) {
            if(ts_router_performance_read(&loaded->router_performance,key,value)<0)goto malformed;
        } else if ((!strncmp(key,"MatrixLayout.",13) || !strncmp(key,"FxCanvas.",9))) {
            if(ts_matrix_layout_read(&loaded->matrix_layout,key,value)<0)goto malformed;
        } else if (!strncmp(key,"Matrix.",7)) {
            if(ts_matrix_read(&loaded->matrix,key,value)<0)goto malformed;
        } else if (!strncmp(key,"Router.",7)) {
            if(ts_router_read(&loaded->router,key,value)<0)goto malformed;
        } else if (!strncmp(key,"Compressor.",11)) {
            if(ts_compressor_read(&loaded->compressor,key,value)<0)goto malformed;
        } else if (!strncmp(key,"EqMorph.",8)) {
            if(ts_eq_morph_read(&loaded->eq_morph,key,value)<0)goto malformed;
        } else if (!strncmp(key,"MasterEq.",9)) {
            if(ts_master_eq_read(&loaded->master_eq,key,value)<0)goto malformed;
        } else if (!assign_parameter(&loaded->parameters, key, value)) goto malformed;
    }
    for(int i=0;i<loaded->parameters.fx.slot_count;++i)if(loaded->parameters.fx.slot[i].type==TS_SISTER_FX_SUNVOX && !ts_sunvox_valid(&loaded->parameters.fx.slot[i].sunvox))goto malformed;
    if (ferror(file) || !header || !version || !have_pages || !ts_master_clock_valid(&loaded->clock_controls) || !state_clock_position_valid(loaded) || !ts_matrix_valid(&loaded->matrix) || !ts_matrix_layout_valid(&loaded->matrix_layout) ||
        loaded->active_page >= loaded->page_count ||
        (view_fields && (view_fields&31)!=31) || !project_view_valid(&loaded->view)) goto malformed;
    fclose(file);
    if (version < 12 /* FX slot migration predates Prism */) {
        ts_sister_fx_controls_migrate_legacy(&loaded->parameters.fx);
        ts_sister_ui_migrate_legacy_effect_locks(
            &loaded->parameter_locks, &loaded->parameter_locks_high);
    }
    ts_sister_parameters_sanitize(&loaded->parameters, sample_rate);
    ts_keyboard_sequence_bank_sanitize(&loaded->keyboard_sequence);
    if(version<24)loaded->router.bypass_mask |= 1u<<TS_ROUTER_INSERT;
    video_reference(&loaded->mandala,path,1);
    *state = *loaded;
    if (present != NULL) *present = 1;
    state_error(error, error_size, "");
    return 1;
malformed:
    fclose(file);
    if (error != NULL && error_size > 0u)
        snprintf(error, error_size,
                 "Malformed Sister project state at line %d", line_number);
    return 0;
}

int ts_sister_project_state_load_file(TsSisterProjectState *state,
                                      const char *path,
                                      uint32_t sample_rate, int *present,
                                      char *error, size_t error_size)
{
    /* Canvas presentation metadata can be large. Keep transactional parsing
       off the caller's stack, including nested validation during project save. */
    if(present)*present=0;
    if(!state || !path || !path[0])return 0;
    TsSisterProjectState *loaded=malloc(sizeof(*loaded));
    if(!loaded){state_error(error,error_size,"Cannot allocate Sister project state");return 0;}
    int ok=state_load_file(state,loaded,path,sample_rate,present,error,error_size);
    ts_tessa_read_reset();
    free(loaded);return ok;
}

int ts_sister_project_state_load(TsSisterProjectState *state,
                                 const char *project_path,
                                 uint32_t sample_rate, int *present,
                                 char *error, size_t error_size)
{
    char path[1200];
    if (!state_path(project_path, path, sizeof(path))) {
        state_error(error, error_size, "Invalid Sister project path");
        return 0;
    }
    return ts_sister_project_state_load_file(
        state, path, sample_rate, present, error, error_size);
}
