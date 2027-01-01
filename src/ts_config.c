#include "tapesister/config.h"
#include "tapesister/counterweight_patch.h"
#include "tapesister/sister_post_fx.h"
#include "tapesister/performance.h"
#include "tapesister/sister_limiter.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void set_error(char *error, size_t error_size, const char *message)
{
    if (error != NULL && error_size > 0)
        snprintf(error, error_size, "%s", message != NULL ? message : "");
}

void ts_config_init(TsConfig *config)
{
    if (config != NULL) {
        memset(config, 0, sizeof(*config));
        config->grand_theft_audio_enabled = 1;
        config->startup_welcome_sample = 1;
        config->startup_welcome_autoplay = 1;
        config->exit_credits = 1;
        config->playhead_zero_snap = 1;
        config->rotate_wheel_fine = TS_ROTATE_WHEEL_FINE_DEFAULT;
        config->rotate_wheel_coarse = TS_ROTATE_WHEEL_COARSE_DEFAULT;
        config->drone_crossfade_ms = TS_DRONE_CROSSFADE_MS_DEFAULT;
        config->chain_stamp_crossfade_ms = TS_CHAIN_STAMP_CROSSFADE_MS_DEFAULT;
        config->voice_attack_ms = TS_AUDITION_ATTACK_MS_DEFAULT;
        config->tile_fade_ms = TS_TILE_FADE_MS_DEFAULT;
        config->ripple_cut_crop_canvas = 0;
        config->reference_tone_volume = TS_REFERENCE_TONE_VOLUME_DEFAULT;
        config->fm_output_percent = TS_FM_OUTPUT_PERCENT_DEFAULT;
        config->fm_bank_count = 16;
        config->master_output_percent = TS_MASTER_OUTPUT_PERCENT_DEFAULT;
        ts_master_eq_default(&config->master_eq);
        ts_eq_morph_default(&config->eq_morph);
        config->eq_morph_max_seconds=(int)TS_EQ_MORPH_DEFAULT_MAX_SECONDS;
        ts_compressor_default(&config->compressor);
        ts_spatial_default(&config->spatial);
        ts_speakers_default(&config->speakers);
        ts_router_default(&config->router);
        config->router.master_mix = 1;
        ts_matrix_default(&config->matrix);config->matrix.enabled=1;
        ts_router_performance_default(&config->router_performance);
        ts_insert_default(&config->insert);
        config->audio_backend = TS_AUDIO_BACKEND_AUTO;
        config->audio_backend_invalid = 0;
        config->audio_buffer_frames = TS_AUDIO_BUFFER_FRAMES_DEFAULT;
        config->audio_input_range = config->audio_output_range = (TsAudioChannelRange){1, 0};
        config->record_input_channel = TS_RECORD_INPUT_CHANNEL_DEFAULT;
        config->midi_input_channel = TS_MIDI_INPUT_CHANNEL_DEFAULT;
        ts_midi_map_init(&config->midi_map);
        config->record_threshold_db = TS_RECORD_THRESHOLD_DB_DEFAULT;
        config->record_preroll_ms = TS_RECORD_PREROLL_MS_DEFAULT;
        config->record_silence_ms = TS_RECORD_SILENCE_MS_DEFAULT;
        config->record_tail_ms = TS_RECORD_TAIL_MS_DEFAULT;
        config->record_max_seconds = TS_RECORD_MAX_SECONDS_DEFAULT;
        config->arp_slot_max_seconds = 240;
        config->arp_slot_min_full_pattern = 0;
        config->capture_auto_resize = 1;
        config->capture_max_seconds = TS_CAPTURE_MAX_SECONDS_DEFAULT;
        config->capture_channels = TS_CAPTURE_CHANNELS_DEFAULT;
        config->quick_capture_channels = 2;
        config->quick_capture_source = 2; /* OUT */
        config->quick_capture_seconds = 0;
        config->waveform_display_mode = TS_WAVEFORM_DISPLAY_STEREO;
        config->sister_waveform_display_mode = TS_WAVEFORM_DISPLAY_STEREO;
        config->prism_zoya_pose = TS_PRISM_ZOYA_POSE_NEBULA;
        config->prism_morph_seconds = config->prism_step_seconds = 240.f;
        config->mosaic_record_seconds = 0;
        config->mosaic_silence_seconds = 120;
        config->mosaic_silence_db = -60;
        config->sister_memory_mode = TS_SISTER_MEMORY_TAPE;
        config->sister_memory_blend=-1;config->sister_memory_fade_seconds=.2f;
        ts_dark_matter_controls_default(&config->sister_dark);
        config->sister_buffer_seconds = 40;
        config->sister_buffer_channels = 2;
        config->sister_clear_ms = 20;
        config->sister_limiter_enabled = TS_SISTER_LIMITER_DEFAULT_ENABLED;
        config->sister_limiter_ceiling_db =
            TS_SISTER_LIMITER_DEFAULT_CEILING_DB;
        config->sister_limiter_lookahead_ms =
            TS_SISTER_LIMITER_DEFAULT_LOOKAHEAD_MS;
        config->sister_limiter_release_ms =
            TS_SISTER_LIMITER_DEFAULT_RELEASE_MS;
        config->session_log = 1;
        config->pedalboard_slots = TS_SISTER_FX_SLOT_DEFAULT;
        config->sister_fx_effect_transition_ms = 240000;
        config->sister_fx_transition_ms = 240000;
        config->sister_fallout_transition_ms = 240000;
        config->sister_fallout_component_transition_ms = 240000;
        config->sister_fallout_master_transition_ms = 240000;
        config->sister_fallout_rise_seconds = 3600;
        config->sister_capture_channels = 1;
        config->sister_restart_clear = 1;
        config->sister_dry_percent = TS_SISTER_MONITOR_PERCENT_DEFAULT;
        config->sister_wet_percent = TS_SISTER_MONITOR_PERCENT_DEFAULT;
        config->sister_input_percent = TS_SISTER_INPUT_PERCENT_DEFAULT;
        config->sister_tiles_percent = TS_SISTER_SOURCE_PERCENT_DEFAULT;
        config->sister_fm_percent = TS_SISTER_SOURCE_PERCENT_DEFAULT;
        config->sister_ext_percent = TS_SISTER_SOURCE_PERCENT_DEFAULT;
        config->sister_audition_percent = TS_SISTER_SOURCE_PERCENT_DEFAULT;
        config->sister_tapehead_percent = TS_SISTER_SOURCE_PERCENT_DEFAULT;
        config->sister_fx_return_percent = TS_SISTER_FX_RETURN_PERCENT_DEFAULT;
        config->sister_output_percent = TS_SISTER_OUTPUT_PERCENT_DEFAULT;
        config->sister_erase_percent = TS_SISTER_ERASE_PERCENT_DEFAULT;
        config->sister_ghost_percent = TS_SISTER_GHOST_PERCENT_DEFAULT;
        config->sister_window_maximized = 1;
        config->mosaic_toolbar_percent=config->mosaic_sources_percent=100;
        config->sister_window_x = -1;
        config->sister_window_y = -1;
        config->mosaic_looper_x = config->mosaic_looper_y = -1;
        for (size_t recipe = 0; recipe < ts_cdp_factory_recipe_count() &&
                                recipe < TS_CDP_CATALOG_CAPACITY; ++recipe) {
            const TsCdpRecipe *entry = ts_cdp_factory_recipe_at(recipe);
            config->cdp_process_enabled[recipe] =
                entry != NULL ? entry->default_enabled : 0;
        }
    }
}

char *ts_config_field(TsConfig *config, TsConfigField field)
{
    if (config == NULL) return NULL;
    if (field == TS_CONFIG_SAMPLE_PATH) return config->sample_path;
    if (field == TS_CONFIG_FASTTRACKER_PATH) return config->fasttracker_path;
    if (field == TS_CONFIG_EXCHANGE_PATH) return config->exchange_path;
    if (field == TS_CONFIG_CDP_BIN_PATH) return config->cdp_bin_path;
    return NULL;
}

const char *ts_config_field_const(const TsConfig *config, TsConfigField field)
{
    return ts_config_field((TsConfig *)config, field);
}

const char *ts_config_field_name(TsConfigField field)
{
    if (field == TS_CONFIG_SAMPLE_PATH) return "SAMPLE PATH";
    if (field == TS_CONFIG_FASTTRACKER_PATH) return "FASTTRACKER EXECUTABLE";
    if (field == TS_CONFIG_EXCHANGE_PATH) return "FT2 EXCHANGE PATH";
    if (field == TS_CONFIG_CDP_BIN_PATH) return "CDP BIN PATH";
    return "PATH";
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

static int copy_value(char *destination, const char *value,
                      char *error, size_t error_size)
{
    size_t length = strlen(value);
    if (length >= TS_CONFIG_PATH_MAX) {
        set_error(error, error_size, "A configured path is too long");
        return 0;
    }
    memcpy(destination, value, length + 1u);
    return 1;
}

static int game_switch(const char *value)
{
    char word[4]={0};
    if(strlen(value)>3)return -1;
    for(int i=0;value[i];i++)word[i]=(char)tolower((unsigned char)value[i]);
    if(!strcmp(word,"yes") || !strcmp(word,"1"))return 1;
    if(!strcmp(word,"no") || !strcmp(word,"0"))return 0;
    return -1;
}

static int parse_boolean(const char *value, int *destination)
{
    if (strcmp(value, "0") == 0) { *destination = 0; return 1; }
    if (strcmp(value, "1") == 0) { *destination = 1; return 1; }
    return 0;
}

static int parse_clamped_integer(const char *value, int minimum, int maximum,
                                 int *destination)
{
    char *end;
    long parsed;
    errno = 0;
    parsed = strtol(value, &end, 10);
    if (errno != 0 || end == value || *end != '\0') return 0;
    if (parsed < minimum) parsed = minimum;
    if (parsed > maximum) parsed = maximum;
    *destination = (int)parsed;
    return 1;
}

static int parse_clamped_float(const char *value, float minimum, float maximum,
                               float *destination)
{
    char *end;
    float parsed;
    errno = 0;
    parsed = strtof(value, &end);
    if (errno != 0 || end == value || *end != '\0' || !isfinite(parsed))
        return 0;
    if (parsed < minimum) parsed = minimum;
    if (parsed > maximum) parsed = maximum;
    *destination = parsed;
    return 1;
}

static int parse_dsp_preset(const char *key, const char *value,
                            TsConfig *config)
{
    int slot;
    float controls[TS_DSP_CONTROL_COUNT];
    char trailing;
    if (sscanf(key, "DspPreset%2d%c", &slot, &trailing) != 1 ||
        slot < 1 || slot > TS_DSP_FACTORY_RECIPE_COUNT)
        return 0;
    if (sscanf(value, "%f,%f,%f,%f%c", &controls[0], &controls[1],
               &controls[2], &controls[3], &trailing) != TS_DSP_CONTROL_COUNT)
        return -1;
    for (int index = 0; index < TS_DSP_CONTROL_COUNT; ++index)
        if (!isfinite(controls[index]) || controls[index] < 0.0f ||
            controls[index] > 1.0f) return -1;
    --slot;
    memcpy(config->dsp_factory_controls[slot], controls, sizeof(controls));
    config->dsp_factory_overridden[slot] = 1;
    return 1;
}

static int parse_cdp_preset(const char *key, const char *value,
                            TsConfig *config)
{
    int slot = -1;
    float controls[TS_CDP_CONTROL_COUNT];
    float mix;
    unsigned long long seed;
    char trailing;
    if (strncmp(key, "CdpPreset.", 10u) == 0) {
        slot = ts_cdp_recipe_index_for_id(key + 10u);
        if (slot < 0) return 0;
    } else {
        if (sscanf(key, "CdpPreset%2d%c", &slot, &trailing) != 1 ||
            slot < 1 || slot > TS_CDP_FACTORY_RECIPE_COUNT)
            return 0;
        --slot;
    }
    if (sscanf(value, "%f,%f,%f,%f,%f,%llu%c", &controls[0], &controls[1],
               &controls[2], &controls[3], &mix, &seed, &trailing) != 6)
        return -1;
    for (int index = 0; index < TS_CDP_CONTROL_COUNT; ++index)
        if (!isfinite(controls[index])) return -1;
    if (!isfinite(mix) || mix < 0.0f || mix > 1.0f) return -1;
    memcpy(config->cdp_factory_controls[slot], controls, sizeof(controls));
    config->cdp_factory_mix[slot] = mix;
    config->cdp_factory_seed[slot] = (uint64_t)seed;
    config->cdp_factory_overridden[slot] = 1;
    return 1;
}

static int parse_cdp_process(const char *key, const char *value,
                             TsConfig *config)
{
    int index;
    int enabled;
    if (strncmp(key, "CdpProcess.", 11u) != 0) return 0;
    index = ts_cdp_recipe_index_for_id(key + 11u);
    if (index < 0 || !parse_boolean(value, &enabled)) return -1;
    config->cdp_process_enabled[index] = enabled;
    return 1;
}

static int config_load_file(TsConfig *config, const char *path,
                   char *error, size_t error_size)
{
    FILE *file;
    char line[4096];
    TsConfig loaded;
    int line_number = 0;
    int saw_insert = 0;
    int saw_fx_effect_transition = 0;
    int saw_fallout_master_transition = 0;
    int saw_capture_channels = 0;
    int saw_sister_capture_channels = 0;
    if (config == NULL || path == NULL || path[0] == '\0') {
        set_error(error, error_size, "Invalid config destination");
        return 0;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        if (errno == ENOENT) {
            ts_config_init(config);
            set_error(error, error_size, "");
            return 1;
        }
        snprintf(error, error_size, "Could not open config: %s", strerror(errno));
        return 0;
    }
    ts_config_init(&loaded);
    /* Files written before MasterMix existed retain the original signal path. */
    loaded.router.master_mix = 0;loaded.matrix.enabled=0;
    while (fgets(line, sizeof(line), file) != NULL) {
        char *key;
        char *value;
        char *equals;
        ++line_number;
        key = trim(line);
        if (*key == '\0' || *key == ';' || *key == '#') continue;
        if (*key == '[') continue;
        equals = strchr(key, '=');
        if (equals == NULL) {
            snprintf(error, error_size, "Malformed config line %d", line_number);
            fclose(file);
            return 0;
        }
        *equals = '\0';
        value = trim(equals + 1);
        key = trim(key);
        if(!strcmp(key,"counterweight") || !strcmp(key,"sestra") || !strcmp(key,"grand_theft_audio")){
            int on=game_switch(value);
            if(on<0){
                snprintf(error,error_size,"Expected yes/no on game config line %d",line_number);
                fclose(file);return 0;
            }
            if(!strcmp(key,"counterweight"))loaded.counterweight_disabled=!on;
            else loaded.grand_theft_audio_enabled=on;
        } else if (!strncmp(key,"Speakers.",9)) {
            if(ts_speakers_read(&loaded.speakers,key,value)<0) {fclose(file);set_error(error,error_size,"Invalid speaker setup");return 0;}
        } else if (!strncmp(key,"Spatial.",8)) {
            if(ts_spatial_read(&loaded.spatial,key,value)<0) {
                snprintf(error,error_size,"Invalid Spatial field on config line %d",line_number);
                fclose(file);return 0;
            }
        } else if (!strncmp(key,"Insert.",7)) {
            saw_insert=1;
            if(ts_insert_read(&loaded.insert,key,value)<0) {
                snprintf(error,error_size,"Invalid Insert on config line %d",line_number);
                fclose(file);return 0;
            }
        } else if (!strncmp(key,"RouterPerf.",11)) {
            if(ts_router_performance_read(&loaded.router_performance,key,value)<0) {
                snprintf(error,error_size,"Invalid Router performance on config line %d",line_number);
                fclose(file);return 0;
            }
        } else if (!strncmp(key,"Matrix.",7)) {
            if(ts_matrix_read(&loaded.matrix,key,value)<0) {fclose(file);set_error(error,error_size,"Invalid routing matrix");return 0;}
        } else if (!strncmp(key,"Router.",7)) {
            if(ts_router_read(&loaded.router,key,value)<0) {
                snprintf(error,error_size,"Invalid router on config line %d",line_number);
                fclose(file);return 0;
            }
        } else if (!strncmp(key,"Compressor.",11)) {
            if(ts_compressor_read(&loaded.compressor,key,value)<0) {fclose(file);set_error(error,error_size,"Invalid compressor");return 0;}
        } else if (!strcmp(key,"eq_morph_max_seconds")) {
            if(!parse_clamped_integer(value,1,(int)TS_EQ_MORPH_MAX_SECONDS,&loaded.eq_morph_max_seconds)) {
                snprintf(error,error_size,"Invalid EQ morph maximum on config line %d",line_number);fclose(file);return 0;
            }
        } else if (!strncmp(key,"EqMorph.",8)) {
            if(ts_eq_morph_read(&loaded.eq_morph,key,value)<0) {
                snprintf(error,error_size,"Invalid EQ morph on config line %d",line_number);fclose(file);return 0;
            }
        } else if (!strncmp(key, "MasterEq.", 9)) {
            if (ts_master_eq_read(&loaded.master_eq,key,value)<0) {
                snprintf(error,error_size,"Invalid master EQ on config line %d",line_number);
                fclose(file);return 0;
            }
        } else if (strcmp(key, "SamplePath") == 0) {
            if (!copy_value(loaded.sample_path, value, error, error_size)) { fclose(file); return 0; }
        } else if (strcmp(key, "FastTrackerPath") == 0) {
            if (!copy_value(loaded.fasttracker_path, value, error, error_size)) { fclose(file); return 0; }
        } else if (strcmp(key, "ExchangePath") == 0) {
            if (!copy_value(loaded.exchange_path, value, error, error_size)) { fclose(file); return 0; }
        } else if (strcmp(key, "CdpBinPath") == 0) {
            if (!copy_value(loaded.cdp_bin_path, value, error, error_size)) { fclose(file); return 0; }
        } else if (strcmp(key, "record_input_device") == 0) {
            if (!copy_value(loaded.record_input_device, value, error, error_size)) { fclose(file); return 0; }
        } else if (strcmp(key, "insert_send_device") == 0) {
            if (!copy_value(loaded.insert_send_device, value, error, error_size)) { fclose(file); return 0; }
        } else if (strcmp(key, "insert_return_device") == 0) {
            if (!copy_value(loaded.insert_return_device, value, error, error_size)) { fclose(file); return 0; }
        } else if (strcmp(key, "startup_welcome_sample") == 0) {
            if (!parse_boolean(value, &loaded.startup_welcome_sample)) { snprintf(error, error_size, "Invalid boolean on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "startup_welcome_autoplay") == 0) {
            if (!parse_boolean(value, &loaded.startup_welcome_autoplay)) { snprintf(error, error_size, "Invalid boolean on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "exit_credits") == 0) {
            if (!parse_boolean(value, &loaded.exit_credits)) { snprintf(error, error_size, "Invalid boolean on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "playhead_zero_snap") == 0) {
            if (!parse_boolean(value, &loaded.playhead_zero_snap)) { snprintf(error, error_size, "Invalid boolean on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "rotate_wheel_fine") == 0) {
            if (!parse_clamped_integer(value, TS_ROTATE_WHEEL_FINE_MIN, TS_ROTATE_WHEEL_FINE_MAX, &loaded.rotate_wheel_fine)) { snprintf(error, error_size, "Invalid integer on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "rotate_wheel_coarse") == 0) {
            if (!parse_clamped_integer(value, TS_ROTATE_WHEEL_COARSE_MIN, TS_ROTATE_WHEEL_COARSE_MAX, &loaded.rotate_wheel_coarse)) { snprintf(error, error_size, "Invalid integer on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "drone_crossfade_ms") == 0) {
            if (!parse_clamped_integer(value, TS_DRONE_CROSSFADE_MS_MIN, TS_DRONE_CROSSFADE_MS_MAX, &loaded.drone_crossfade_ms)) { snprintf(error, error_size, "Invalid integer on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "chain_stamp_crossfade_ms") == 0) {
            if (!parse_clamped_integer(value, TS_CHAIN_STAMP_CROSSFADE_MS_MIN, TS_CHAIN_STAMP_CROSSFADE_MS_MAX, &loaded.chain_stamp_crossfade_ms)) { snprintf(error, error_size, "Invalid integer on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "voice_attack_ms") == 0) {
            if (!parse_clamped_integer(value, TS_AUDITION_ATTACK_MS_MIN, TS_AUDITION_ATTACK_MS_MAX, &loaded.voice_attack_ms)) { snprintf(error, error_size, "Invalid integer on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "tile_fade_ms") == 0) {
            if (!parse_clamped_integer(value, TS_TILE_FADE_MS_MIN, TS_TILE_FADE_MS_MAX, &loaded.tile_fade_ms)) { snprintf(error, error_size, "Invalid integer on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "ripple_cut_crop_canvas") == 0) {
            if (!parse_boolean(value, &loaded.ripple_cut_crop_canvas)) { snprintf(error, error_size, "Invalid boolean on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "reference_tone_volume") == 0) {
            if (!parse_clamped_integer(value, TS_REFERENCE_TONE_VOLUME_MIN, TS_REFERENCE_TONE_VOLUME_MAX, &loaded.reference_tone_volume)) { snprintf(error, error_size, "Invalid integer on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "create_directions") == 0) {
            if (!parse_clamped_integer(value, 0, 15, &loaded.create_directions)) { snprintf(error, error_size, "Invalid Create directions on line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key,"counterweight_tone")==0) {
            if(!parse_clamped_integer(value,0,3,&loaded.counterweight_tone))loaded.counterweight_tone=0;
        } else if (strcmp(key,"counterweight_quiet_robot")==0) {
            if(!parse_clamped_integer(value,0,CW_HIT_MODES-1,&loaded.counterweight_quiet_robot))
                loaded.counterweight_quiet_robot=CW_HITS_ON;
        } else if (strcmp(key,"counterweight_per_level")==0) {
            if(!parse_clamped_integer(value,0,CW_LEVEL_MODES-1,&loaded.counterweight_per_level))
                loaded.counterweight_per_level=CW_LEVEL_OFF;
        } else if (strcmp(key,"counterweight_actor")==0) {
            if(!parse_clamped_integer(value,0,CW_ACTORS-1,&loaded.counterweight_actor))
                loaded.counterweight_actor=CW_ACTOR_CAT;
        } else if (strcmp(key, "fm_bank_count") == 0) {
            if (!parse_clamped_integer(value, 1, 16, &loaded.fm_bank_count)) { snprintf(error, error_size, "Invalid FM bank count on line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "fm_output_percent") == 0) {
            if (!parse_clamped_integer(value, TS_FM_OUTPUT_PERCENT_MIN, TS_FM_OUTPUT_PERCENT_MAX, &loaded.fm_output_percent)) { snprintf(error, error_size, "Invalid FM output level on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "master_output_percent") == 0) {
            if (!parse_clamped_integer(value, TS_MASTER_OUTPUT_PERCENT_MIN, TS_MASTER_OUTPUT_PERCENT_MAX, &loaded.master_output_percent)) { snprintf(error, error_size, "Invalid master output level on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "record_input_channel") == 0) {
            if (!parse_clamped_integer(value, TS_RECORD_INPUT_CHANNEL_MIN, TS_RECORD_INPUT_CHANNEL_MAX, &loaded.record_input_channel)) { snprintf(error, error_size, "Invalid integer on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "record_threshold_db") == 0) {
            if (!parse_clamped_integer(value, TS_RECORD_THRESHOLD_DB_MIN, TS_RECORD_THRESHOLD_DB_MAX, &loaded.record_threshold_db)) { snprintf(error, error_size, "Invalid integer on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "record_preroll_ms") == 0) {
            if (!parse_clamped_integer(value, TS_RECORD_PREROLL_MS_MIN, TS_RECORD_PREROLL_MS_MAX, &loaded.record_preroll_ms)) { snprintf(error, error_size, "Invalid integer on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "record_silence_ms") == 0) {
            if (!parse_clamped_integer(value, TS_RECORD_SILENCE_MS_MIN, TS_RECORD_SILENCE_MS_MAX, &loaded.record_silence_ms)) { snprintf(error, error_size, "Invalid integer on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "record_tail_ms") == 0) {
            if (!parse_clamped_integer(value, TS_RECORD_TAIL_MS_MIN, TS_RECORD_TAIL_MS_MAX, &loaded.record_tail_ms)) { snprintf(error, error_size, "Invalid integer on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "arp_slot_min_full_pattern") == 0) {
            if (!parse_boolean(value, &loaded.arp_slot_min_full_pattern)) { snprintf(error, error_size, "Invalid arp_slot_min_full_pattern on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "arp_slot_max_seconds") == 0) {
            if (!parse_clamped_integer(value, 1, 14400, &loaded.arp_slot_max_seconds)) { snprintf(error, error_size, "Invalid arp_slot_max_seconds on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "record_max_seconds") == 0) {
            if (!parse_clamped_integer(value, TS_RECORD_MAX_SECONDS_MIN, TS_RECORD_MAX_SECONDS_MAX, &loaded.record_max_seconds)) { snprintf(error, error_size, "Invalid integer on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "prism_morph_seconds") == 0) {
            if (!parse_clamped_float(value, .05f, 3600.f, &loaded.prism_morph_seconds)) { snprintf(error, error_size, "Invalid prism_morph_seconds on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "prism_step_seconds") == 0) {
            if (!parse_clamped_float(value, 0, 3600.f, &loaded.prism_step_seconds)) { snprintf(error, error_size, "Invalid prism_step_seconds on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "mosaic_record_seconds") == 0) {
            if (!parse_clamped_integer(value, 0, 3600, &loaded.mosaic_record_seconds)) { snprintf(error, error_size, "Invalid mosaic_record_seconds on config line %d", line_number); fclose(file); return 0; }
            if(loaded.mosaic_record_seconds>0 && loaded.mosaic_record_seconds<10)loaded.mosaic_record_seconds=10;
        } else if (strcmp(key, "mosaic_silence_seconds") == 0) {
            if (!parse_clamped_integer(value, 0, 3600, &loaded.mosaic_silence_seconds)) { snprintf(error, error_size, "Invalid mosaic_silence_seconds on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "mosaic_silence_db") == 0) {
            if (!parse_clamped_integer(value, -90, 0, &loaded.mosaic_silence_db)) { snprintf(error, error_size, "Invalid mosaic_silence_db on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "capture_auto_resize") == 0) {
            if (!parse_boolean(value, &loaded.capture_auto_resize)) { snprintf(error, error_size, "Invalid boolean on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "capture_max_seconds") == 0) {
            if (!parse_clamped_integer(value, TS_CAPTURE_MAX_SECONDS_MIN, TS_CAPTURE_MAX_SECONDS_MAX, &loaded.capture_max_seconds)) { snprintf(error, error_size, "Invalid integer on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "quick_capture_channels") == 0) {
            if (!parse_clamped_integer(value, 1, 2, &loaded.quick_capture_channels)) { snprintf(error,error_size,"Invalid quick capture channels"); fclose(file); return 0; }
        } else if (strcmp(key, "quick_capture_source") == 0) {
            if (!parse_clamped_integer(value, 0, 3, &loaded.quick_capture_source)) { snprintf(error,error_size,"Invalid quick capture source"); fclose(file); return 0; }
        } else if (strcmp(key, "quick_capture_seconds") == 0) {
            if (!parse_clamped_integer(value, 0, 3600, &loaded.quick_capture_seconds)) { snprintf(error,error_size,"Invalid quick capture length"); fclose(file); return 0; }
        } else if (strcmp(key, "capture_channels") == 0) {
            if (!parse_clamped_integer(value, TS_CAPTURE_CHANNELS_MIN, TS_CAPTURE_CHANNELS_MAX, &loaded.capture_channels)) { snprintf(error, error_size, "Invalid integer on config line %d", line_number); fclose(file); return 0; }
            saw_capture_channels = 1;
        } else if (strcmp(key, "waveform_display_mode") == 0) {
            if (!parse_clamped_integer(value, 0, TS_WAVEFORM_DISPLAY_COUNT - 1, &loaded.waveform_display_mode)) { snprintf(error, error_size, "Invalid waveform mode on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "sister_waveform_display_mode") == 0) {
            if (!parse_clamped_integer(value, 0, TS_WAVEFORM_DISPLAY_COUNT - 1, &loaded.sister_waveform_display_mode)) { snprintf(error, error_size, "Invalid Sister waveform mode on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "prism_zoya_pose") == 0) {
            if (strcmp(value, "nebula") == 0 || strcmp(value, "meditation") == 0 ||
                strcmp(value, "standing") == 0)
                loaded.prism_zoya_pose = TS_PRISM_ZOYA_POSE_NEBULA;
            else if (strcmp(value, "off") == 0)
                loaded.prism_zoya_pose = TS_PRISM_ZOYA_POSE_OFF;
            else {
                snprintf(error, error_size,
                         "Invalid Prism appearance on config line %d: use nebula or off",
                         line_number);
                fclose(file);
                return 0;
            }
        } else if (!strcmp(key,"sister_memory_mode")) {
            if (!parse_clamped_integer(value,0,1,&loaded.sister_memory_mode)) { fclose(file); snprintf(error,error_size,"Invalid Sister memory mode"); return 0; }
        } else if (!strcmp(key,"sister_memory_blend") || !strcmp(key,"sister_memory_fade_seconds")) {
            char *end;float v=strtof(value,&end);
            if(end==value || *end || !isfinite(v) || (!strcmp(key,"sister_memory_blend")?(v < -1 || v > 1):(v < .02f || v > 120))){fclose(file);snprintf(error,error_size,"Invalid Sister crossfade");return 0;}
            if(!strcmp(key,"sister_memory_blend"))loaded.sister_memory_blend=v;else loaded.sister_memory_fade_seconds=v;
        } else if (!strcmp(key,"sister_dark_matter")) {
            if (!ts_dark_matter_controls_read(&loaded.sister_dark,value)) { fclose(file); snprintf(error,error_size,"Invalid Dark Matter controls"); return 0; }
        } else if (strcmp(key, "sister_buffer_seconds") == 0) {
            if (!parse_clamped_integer(value, 1, 120, &loaded.sister_buffer_seconds)) { snprintf(error, error_size, "Invalid Sister duration on config line %d", line_number); fclose(file); return 0; }
            if (loaded.sister_buffer_seconds < 5) loaded.sister_buffer_seconds = 5;
            if (loaded.sister_buffer_seconds > 60) loaded.sister_buffer_seconds = 60;
        } else if (strcmp(key, "sister_buffer_channels") == 0) {
            if (!parse_clamped_integer(value, 1, 2, &loaded.sister_buffer_channels)) { snprintf(error, error_size, "Invalid Sister channels on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "sister_clear_ms") == 0) {
            if (!parse_clamped_integer(value, 1, 1000, &loaded.sister_clear_ms)) { snprintf(error, error_size, "Invalid Sister clear time on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "sister_limiter_enabled") == 0) {
            if (!parse_boolean(value, &loaded.sister_limiter_enabled)) { snprintf(error, error_size, "Invalid limiter switch on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "sister_limiter_ceiling_db") == 0) {
            if (!parse_clamped_float(value, TS_SISTER_LIMITER_CEILING_DB_MIN, TS_SISTER_LIMITER_CEILING_DB_MAX, &loaded.sister_limiter_ceiling_db)) { snprintf(error, error_size, "Invalid limiter ceiling on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "sister_limiter_lookahead_ms") == 0) {
            if (!parse_clamped_float(value, TS_SISTER_LIMITER_LOOKAHEAD_MS_MIN, TS_SISTER_LIMITER_LOOKAHEAD_MS_MAX, &loaded.sister_limiter_lookahead_ms)) { snprintf(error, error_size, "Invalid limiter lookahead on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "sister_limiter_release_ms") == 0) {
            if (!parse_clamped_float(value, TS_SISTER_LIMITER_RELEASE_MS_MIN, TS_SISTER_LIMITER_RELEASE_MS_MAX, &loaded.sister_limiter_release_ms)) { snprintf(error, error_size, "Invalid limiter release on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "session_log") == 0) {
            if (!parse_boolean(value, &loaded.session_log)) { snprintf(error, error_size, "Invalid session log switch on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "pedalboard_slots") == 0 || strcmp(key, "PedalboardSlots") == 0) {
            if (!parse_clamped_integer(value, TS_SISTER_FX_SLOT_MIN, TS_SISTER_FX_SLOT_COUNT,
                                       &loaded.pedalboard_slots)) {
                snprintf(error, error_size, "Invalid pedalboard slot default on config line %d", line_number);
                fclose(file); return 0;
            }
        } else if (strcmp(key, "sister_fx_effect_transition_ms") == 0) {
            if (!parse_clamped_integer(value, 10, 3600000, &loaded.sister_fx_effect_transition_ms)) { snprintf(error, error_size, "Invalid individual FX transition time on config line %d", line_number); fclose(file); return 0; }
            saw_fx_effect_transition = 1;
        } else if (strcmp(key, "sister_fx_transition_ms") == 0) {
            if (!parse_clamped_integer(value, 10, 3600000, &loaded.sister_fx_transition_ms)) { snprintf(error, error_size, "Invalid FX transition time on config line %d", line_number); fclose(file); return 0; }
            if (!saw_fx_effect_transition)
                loaded.sister_fx_effect_transition_ms =
                    loaded.sister_fx_transition_ms;
        } else if (strcmp(key, "sister_fallout_transition_ms") == 0) {
            if (!parse_clamped_integer(value, 10, 3600000, &loaded.sister_fallout_transition_ms)) { snprintf(error, error_size, "Invalid Fallout preset transition time on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "sister_fallout_component_transition_ms") == 0) {
            if (!parse_clamped_integer(value, 10, 3600000, &loaded.sister_fallout_component_transition_ms)) { snprintf(error, error_size, "Invalid Fallout component transition time on config line %d", line_number); fclose(file); return 0; }
            if (!saw_fallout_master_transition)
                loaded.sister_fallout_master_transition_ms =
                    loaded.sister_fallout_component_transition_ms;
        } else if (strcmp(key, "sister_fallout_master_transition_ms") == 0) {
            if (!parse_clamped_integer(value, 10, 3600000, &loaded.sister_fallout_master_transition_ms)) { snprintf(error, error_size, "Invalid Fallout master transition time on config line %d", line_number); fclose(file); return 0; }
            saw_fallout_master_transition = 1;
        } else if (strcmp(key, "sister_fallout_rise_seconds") == 0) {
            if (!parse_clamped_integer(value, 1, 14400, &loaded.sister_fallout_rise_seconds)) { snprintf(error, error_size, "Invalid Fallout rise time on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "sister_capture_channels") == 0) {
            if (!parse_clamped_integer(value, 1, 2, &loaded.sister_capture_channels)) { snprintf(error, error_size, "Invalid Sister capture format on config line %d", line_number); fclose(file); return 0; }
            saw_sister_capture_channels = 1;
        } else if (strcmp(key, "sister_restart_clear") == 0) {
            if (!parse_boolean(value, &loaded.sister_restart_clear)) { snprintf(error, error_size, "Invalid Sister restart policy on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "sister_dry_percent") == 0) {
            if (!parse_clamped_integer(value, TS_SISTER_MONITOR_PERCENT_MIN, TS_SISTER_MONITOR_PERCENT_MAX, &loaded.sister_dry_percent)) { snprintf(error, error_size, "Invalid Sister dry level on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "sister_wet_percent") == 0) {
            if (!parse_clamped_integer(value, TS_SISTER_MONITOR_PERCENT_MIN, TS_SISTER_MONITOR_PERCENT_MAX, &loaded.sister_wet_percent)) { snprintf(error, error_size, "Invalid Sister wet level on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "sister_input_percent") == 0) {
            if (!parse_clamped_integer(value, TS_SISTER_INPUT_PERCENT_MIN, TS_SISTER_INPUT_PERCENT_MAX, &loaded.sister_input_percent)) { snprintf(error, error_size, "Invalid Sister input level on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "sister_tiles_percent") == 0) {
            if (!parse_clamped_integer(value, TS_SISTER_SOURCE_PERCENT_MIN, TS_SISTER_SOURCE_PERCENT_MAX, &loaded.sister_tiles_percent)) { snprintf(error, error_size, "Invalid Sister TILES trim on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "sister_fm_percent") == 0) {
            if (!parse_clamped_integer(value, TS_SISTER_SOURCE_PERCENT_MIN, TS_SISTER_SOURCE_PERCENT_MAX, &loaded.sister_fm_percent)) { snprintf(error, error_size, "Invalid Sister FM trim on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "sister_ext_percent") == 0) {
            if (!parse_clamped_integer(value, TS_SISTER_SOURCE_PERCENT_MIN, TS_SISTER_SOURCE_PERCENT_MAX, &loaded.sister_ext_percent)) { snprintf(error, error_size, "Invalid Sister EXT trim on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "sister_audition_percent") == 0) {
            if (!parse_clamped_integer(value, TS_SISTER_SOURCE_PERCENT_MIN, TS_SISTER_SOURCE_PERCENT_MAX, &loaded.sister_audition_percent)) { snprintf(error, error_size, "Invalid Sister AUDITION trim on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "sister_tapehead_percent") == 0) {
            if (!parse_clamped_integer(value, TS_SISTER_SOURCE_PERCENT_MIN, TS_SISTER_SOURCE_PERCENT_MAX, &loaded.sister_tapehead_percent)) { snprintf(error, error_size, "Invalid Sister TAPEHEAD trim on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "sister_fx_return_percent") == 0) {
            if (!parse_clamped_integer(value, TS_SISTER_FX_RETURN_PERCENT_MIN, TS_SISTER_FX_RETURN_PERCENT_MAX, &loaded.sister_fx_return_percent)) { snprintf(error, error_size, "Invalid Sister FX return level on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "sister_output_percent") == 0) {
            if (!parse_clamped_integer(value, TS_SISTER_OUTPUT_PERCENT_MIN, TS_SISTER_OUTPUT_PERCENT_MAX, &loaded.sister_output_percent)) { snprintf(error, error_size, "Invalid Sister output level on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "sister_erase_percent") == 0) {
            if (!parse_clamped_integer(value, TS_SISTER_ERASE_PERCENT_MIN, TS_SISTER_ERASE_PERCENT_MAX, &loaded.sister_erase_percent)) { snprintf(error, error_size, "Invalid Sister erase strength on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "sister_ghost_percent") == 0) {
            if (!parse_clamped_integer(value, TS_SISTER_GHOST_PERCENT_MIN, TS_SISTER_GHOST_PERCENT_MAX, &loaded.sister_ghost_percent)) { snprintf(error, error_size, "Invalid Sister Ghost Tone on config line %d", line_number); fclose(file); return 0; }
        } else if (!strcmp(key,"visual_quality") || !strcmp(key,"visual_display") || !strcmp(key,"visual_fullscreen")) {
            int *field=!strcmp(key,"visual_quality")?&loaded.visual_quality:!strcmp(key,"visual_display")?&loaded.visual_display:&loaded.visual_fullscreen;
            int maximum=!strcmp(key,"visual_quality")?2:!strcmp(key,"visual_display")?63:1;
            if(!parse_clamped_integer(value,0,maximum,field)){fclose(file);set_error(error,error_size,"Invalid visualizer preference");return 0;}
        } else if (strcmp(key, "sister_window_maximized") == 0) {
            if (!parse_boolean(value, &loaded.sister_window_maximized)) { snprintf(error, error_size, "Invalid Sister window maximize setting on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "sister_window_x") == 0) {
            if (!parse_clamped_integer(value, -32768, 32767, &loaded.sister_window_x)) { snprintf(error, error_size, "Invalid Sister window X on config line %d", line_number); fclose(file); return 0; }
        } else if (strcmp(key, "sister_window_y") == 0) {
            if (!parse_clamped_integer(value, -32768, 32767, &loaded.sister_window_y)) { snprintf(error, error_size, "Invalid Sister window Y on config line %d", line_number); fclose(file); return 0; }
        } else if (!strcmp(key,"mosaic_toolbar_percent") || !strcmp(key,"mosaic_sources_percent")) {
            int *field=!strcmp(key,"mosaic_toolbar_percent")?&loaded.mosaic_toolbar_percent:&loaded.mosaic_sources_percent;
            if(!parse_clamped_integer(value,50,100,field)){fclose(file);set_error(error,error_size,"Invalid Mosaic view size");return 0;}
        } else if (!strcmp(key,"fx_inspector_hidden")) {
            if(!parse_boolean(value,&loaded.fx_inspector_hidden)){fclose(file);set_error(error,error_size,"Invalid FX inspector visibility");return 0;}
        } else if (strcmp(key, "mosaic_volume_hidden") == 0) {
            if (!parse_clamped_integer(value, 0, 1, &loaded.mosaic_volume_hidden)) { snprintf(error,error_size,"Invalid Mosaic volume visibility on config line %d",line_number);fclose(file);return 0; }
        } else if (strcmp(key, "mosaic_looper_x") == 0) {
            if (!parse_clamped_integer(value, -1, 639, &loaded.mosaic_looper_x)) { snprintf(error,error_size,"Invalid looper X on config line %d",line_number);fclose(file);return 0; }
        } else if (strcmp(key, "mosaic_looper_y") == 0) {
            if (!parse_clamped_integer(value, -1, 399, &loaded.mosaic_looper_y)) { snprintf(error,error_size,"Invalid looper Y on config line %d",line_number);fclose(file);return 0; }
        } else if (strcmp(key, "midi_learn_takeover") == 0) {
            if (!ts_midi_takeover_parse(value, &loaded.midi_map.takeover)) {
                snprintf(error, error_size,
                         "Invalid MIDI takeover mode on config line %d",
                         line_number);
                fclose(file); return 0;
            }
        } else if (strncmp(key, "MidiMap.", 8u) == 0) {
            TsMidiSource source;
            int trigger_on_zero;
            if (!ts_midi_mapping_source_parse(
                    value, &source, &trigger_on_zero) ||
                !ts_midi_map_assign_trigger(
                    &loaded.midi_map, key + 8u, source, trigger_on_zero)) {
                snprintf(error, error_size,
                         "Invalid MIDI mapping on config line %d", line_number);
                fclose(file); return 0;
            }
        } else {
            int process = parse_cdp_process(key, value, &loaded);
            int dsp = process == 0 ? parse_dsp_preset(key, value, &loaded) : 0;
            int cdp = process == 0 && dsp == 0 ?
                      parse_cdp_preset(key, value, &loaded) : 0;
            if (process < 0 || dsp < 0 || cdp < 0 ||
                (process == 0 && strncmp(key, "CdpProcess.", 11u) == 0) ||
                (dsp == 0 && strncmp(key, "DspPreset", 9u) == 0) ||
                (cdp == 0 && strncmp(key, "CdpPreset", 9u) == 0)) {
                snprintf(error, error_size, "Invalid transform preset on config line %d", line_number);
                fclose(file); return 0;
            }
        }
    }
    if (ferror(file)) {
        set_error(error, error_size, "Could not finish reading config");
        fclose(file);
        return 0;
    }
    fclose(file);
    if (!saw_capture_channels && saw_sister_capture_channels)
        loaded.capture_channels = loaded.sister_capture_channels;
    loaded.sister_capture_channels = loaded.capture_channels;
    if(!ts_speakers_valid(&loaded.speakers)){set_error(error,error_size,"Invalid or duplicate speaker outputs");return 0;}
    if(!ts_matrix_valid(&loaded.matrix)){set_error(error,error_size,"Invalid routing matrix graph");return 0;}
    if(!saw_insert)loaded.router.bypass_mask |= 1u<<TS_ROUTER_INSERT;
    *config = loaded;
    set_error(error, error_size, "");
    return 1;
}

int ts_config_load(TsConfig *config, const char *path,
                   char *error, size_t error_size)
{
    int ok=config_load_file(config,path,error,error_size);
    ts_tessa_read_reset();
    return ok;
}

int ts_config_save(const TsConfig *config, const char *path,
                   char *error, size_t error_size)
{
    FILE *file;
    int write_failed;
    if (config == NULL || path == NULL || path[0] == '\0') {
        set_error(error, error_size, "Invalid config source");
        return 0;
    }
    file = fopen(path, "wb");
    if (file == NULL) {
        snprintf(error, error_size, "Could not create config: %s", strerror(errno));
        return 0;
    }
    int session_write_failed = fprintf(file,"; Automatic local Audio Health session recording (0 disables next launch).\nsession_log=%d\n",config->session_log)<0;
    int layout_write_failed=fprintf(file,"mosaic_toolbar_percent=%d\nmosaic_sources_percent=%d\n",
        config->mosaic_toolbar_percent>=50 && config->mosaic_toolbar_percent<=100?config->mosaic_toolbar_percent:100,
        config->mosaic_sources_percent>=50 && config->mosaic_sources_percent<=100?config->mosaic_sources_percent:100)<0;
    int visual_write_failed = fprintf(file,"; Visualizer presentation only (project seed lives in sister-state.ini).\nvisual_quality=%d\nvisual_display=%d\nvisual_fullscreen=%d\n",config->visual_quality,config->visual_display,config->visual_fullscreen)<0;
    write_failed = fprintf(file,
                "; TapeSister paths. Blank values disable that shortcut.\n"
                "[Paths]\n"
                "SamplePath=%s\n"
                "FastTrackerPath=%s\n"
                "ExchangePath=%s\n"
                "; Optional development/runtime override containing compatible CDP8 executables.\n"
                "CdpBinPath=%s\n"
                "\n[Games]\n"
                "counterweight=%s\n"
                "sestra=%s\n"
                "\n[Startup]\n"
                "startup_welcome_sample=%d\n"
                "startup_welcome_autoplay=%d\n"
                "\n[Credits]\n"
                "; Two-second farewell after a confirmed quit; Shift+F12 always opens credits.\n"
                "exit_credits=%d\n"
                "\n[Waveform]\n"
                "playhead_zero_snap=%d\n"
                "rotate_wheel_fine=%d\n"
                "rotate_wheel_coarse=%d\n"
                "drone_crossfade_ms=%d\n"
                "chain_stamp_crossfade_ms=%d\n"
                "ripple_cut_crop_canvas=%d\n"
                "reference_tone_volume=%d\n"
                "\n[Audition]\n"
                "; FM LOGIC output trim applied to monitoring, Sister FM, and synth capture.\n"
                "fm_output_percent=%d\n"
                "create_directions=%d\n"
                "fm_bank_count=%d\n"
                "counterweight_tone=%d\n"
                "counterweight_quiet_robot=%d\n"
                "counterweight_actor=%d\n"
                "counterweight_per_level=%d\n"
                "; Per-voice note-on de-click ramp in milliseconds; 0 disables it, 20 is the maximum.\n"
                "voice_attack_ms=%d\n"
                "; Mouse-launched tile fade in/out; 0 disables it, 30000 is the maximum.\n"
                "; Each edge is capped at 20%% of the tile or loop duration.\n"
                "tile_fade_ms=%d\n"
                "\n[External Recording]\n"
                "; Blank uses the operating system default capture device. Otherwise use the exact SDL device name.\n"
                "record_input_device=%s\n"
                "; 0=MIX mono, 1=LEFT mono, 2=RIGHT mono, 3=STEREO L/R.\n"
                "record_input_channel=%d\n"
                "; Threshold in dBFS; lower values trigger on quieter sounds.\n"
                "record_threshold_db=%d\n"
                "; Audio retained before threshold crossing so attacks are not clipped.\n"
                "record_preroll_ms=%d\n"
                "; Quiet time required before automatic stop begins.\n"
                "record_silence_ms=%d\n"
                "; Extra quiet tape kept after silence detection.\n"
                "record_tail_ms=%d\n"
                "; Safety limit for one captured tile.\n"
                "record_max_seconds=%d\n"
                "\n[ARP Slot Sequencing]\n"
                "; Slot-time fader ceiling; 1200 allows 20 minutes, up to 14400.\n"
                "arp_slot_max_seconds=%d\n"
                "; 1 requires a full inner pattern before each outer change.\n"
                "arp_slot_min_full_pattern=%d\n"
                "\n[Mosaic Recording]\n"
                "; Independent card duration: 0=unlimited, otherwise 10..3600 seconds.\n"
                "mosaic_record_seconds=%d\n"
                "; Unlimited takes stop after this continuous quiet interval; 0 disables.\n"
                "mosaic_silence_seconds=%d\n"
                "; Quiet threshold in dBFS, -90..0. Finite takes keep their exact duration.\n"
                "mosaic_silence_db=%d\n"
                "\n[Quick Capture]\n"
                "; Source: 0=EXT, 1=FM, 2=OUT, 3=DRY performance. Stereo for internal sources.\n"
                "quick_capture_source=%d\n"
                "quick_capture_channels=%d\n"
                "; 0=until stopped; otherwise exact duration in seconds, 1..3600.\n"
                "quick_capture_seconds=%d\n"
                "\n[Internal Capture]\n"
                "; Resize the armed blank tile to the completed Capture duration.\n"
                "capture_auto_resize=%d\n"
                "; Hard safety limit when automatic Capture resizing is enabled.\n"
                "capture_max_seconds=%d\n"
                "; Shared Capture format: 1=M, 2=S. Both UI buttons mirror this value.\n"
                "; Overdub always follows its target shape.\n"
                "capture_channels=%d\n"
                "\n[Prism]\n"
                "; Prism particles: nebula (default) or off. Legacy poses use nebula.\n"
                "prism_zoya_pose=%s\n"
                "; Startup durations in seconds: 0.05..3600. Saved sounds retain their times.\n"
                "prism_morph_seconds=%.9g\n"
                "prism_step_seconds=%.9g\n"
                "\n[Sister Machine]\n"
                "; Display modes: 0=STEREO, 1=LEFT, 2=RIGHT, 3=MONO SUM.\n"
                "waveform_display_mode=%d\n"
                "sister_waveform_display_mode=%d\n"
                "sister_buffer_seconds=%d\n"
                "sister_buffer_channels=%d\n"
                "sister_clear_ms=%d\n"
                "; Final stereo safety limiter; UI switch is a session-only override.\n"
                "sister_limiter_enabled=%d\n"
                "; Ceiling -12..0 dBFS, lookahead 0.1..10 ms, release 10..2000 ms.\n"
                "sister_limiter_ceiling_db=%.3g\n"
                "sister_limiter_lookahead_ms=%.3g\n"
                "sister_limiter_release_ms=%.3g\n"
                "; Final attenuation after the limiter: 0=mute, 100=unity.\n"
                "master_output_percent=%d\n"
                "; Default individual Reverb/Delay/Distortion ramp: 10 ms to 60 minutes.\n"
                "# Pedalboard slots for NEW projects only (1..20). Saved projects retain their count.\n"
                "pedalboard_slots=%d\n"
                "sister_fx_effect_transition_ms=%d\n"
                "; Default Master FX gate ramp: 10 ms to 60 minutes.\n"
                "sister_fx_transition_ms=%d\n"
                "; Default Fallout preset crossfade: 10 ms to 60 minutes.\n"
                "sister_fallout_transition_ms=%d\n"
                "; Default Fallout component ramp: 10 ms to 60 minutes.\n"
                "sister_fallout_component_transition_ms=%d\n"
                "; Default Fallout master gate ramp: 10 ms to 60 minutes.\n"
                "sister_fallout_master_transition_ms=%d\n"
                "; Default Fallout RISE length: 1 second to 4 hours.\n"
                "sister_fallout_rise_seconds=%d\n"
                "; Compatibility alias for capture_channels; kept synchronized.\n"
                "sister_capture_channels=%d\n"
                "sister_restart_clear=%d\n"
                "; Source trims feed the normalized Sister input mixer; INPUT remains its master.\n"
                "sister_input_percent=%d\n"
                "sister_tiles_percent=%d\n"
                "sister_fm_percent=%d\n"
                "sister_ext_percent=%d\n"
                "sister_audition_percent=%d\n"
                "sister_tapehead_percent=%d\n"
                "; Completed post-effects return, before linked safety and Master FX Feedback tap.\n"
                "sister_fx_return_percent=%d\n"
                "; Dry and wet affect monitoring only.\n"
                "sister_dry_percent=%d\n"
                "sister_wet_percent=%d\n"
                "; Post-filter MIX output gain; 400 compensates conservative internal headroom.\n"
                "sister_output_percent=%d\n"
                "; Per-pass write erase: 100=full replacement, 20=retain 80%%.\n"
                "sister_erase_percent=%d\n"
                "; Per-pass spectral aging of retained old tape; 0 is exact bypass.\n"
                "sister_ghost_percent=%d\n"
                "; Open the independent Sister window maximized: 1=yes, 0=no.\n"
                "sister_window_maximized=%d\n"
                "sister_window_x=%d\n"
                "sister_window_y=%d\n"
                "\n[Mosaic]\n"
                "; Hide volume editor and expand canvas; Shift+V toggles. Envelope stays active.\n"
                "mosaic_volume_hidden=%d\n"
                "; Hide FX Canvas inspector and expand the graph. I toggles.\n"
                "fx_inspector_hidden=%d\n"
                "; Floating performance panel position; -1 restores the right-side default.\n"
                "mosaic_looper_x=%d\n"
                "mosaic_looper_y=%d\n"
                "\n[DSP Presets]\n"
                "; SAVE/UPDATE writes normalized macro values here.\n",
                config->sample_path, config->fasttracker_path,
                config->exchange_path, config->cdp_bin_path,
                config->counterweight_disabled?"no":"yes",
                config->grand_theft_audio_enabled?"yes":"no",
                config->startup_welcome_sample,
                config->startup_welcome_autoplay, config->exit_credits, config->playhead_zero_snap,
                config->rotate_wheel_fine,
                config->rotate_wheel_coarse,
                config->drone_crossfade_ms,
                config->chain_stamp_crossfade_ms,
                config->ripple_cut_crop_canvas ? 1 : 0,
                config->reference_tone_volume,
                config->fm_output_percent,
                config->create_directions, config->fm_bank_count,
                config->counterweight_tone, config->counterweight_quiet_robot,
                config->counterweight_actor,config->counterweight_per_level,
                config->voice_attack_ms,
                config->tile_fade_ms,
                config->record_input_device,
                config->record_input_channel,
                config->record_threshold_db,
                config->record_preroll_ms,
                config->record_silence_ms,
                config->record_tail_ms,
                config->record_max_seconds,
                config->arp_slot_max_seconds,
                config->arp_slot_min_full_pattern,
                config->mosaic_record_seconds,
                config->mosaic_silence_seconds,
                config->mosaic_silence_db,
                config->quick_capture_source,
                config->quick_capture_channels,
                config->quick_capture_seconds,
                config->capture_auto_resize ? 1 : 0,
                config->capture_max_seconds,
                config->capture_channels,
                config->prism_zoya_pose == TS_PRISM_ZOYA_POSE_OFF ? "off" : "nebula",
                config->prism_morph_seconds,
                config->prism_step_seconds,
                config->waveform_display_mode,
                config->sister_waveform_display_mode,
                config->sister_buffer_seconds,
                config->sister_buffer_channels,
                config->sister_clear_ms,
                config->sister_limiter_enabled ? 1 : 0,
                config->sister_limiter_ceiling_db,
                config->sister_limiter_lookahead_ms,
                config->sister_limiter_release_ms,
                config->master_output_percent,
                ts_sister_fx_slot_count(config->pedalboard_slots),
                config->sister_fx_effect_transition_ms,
                config->sister_fx_transition_ms,
                config->sister_fallout_transition_ms,
                config->sister_fallout_component_transition_ms,
                config->sister_fallout_master_transition_ms,
                config->sister_fallout_rise_seconds,
                config->capture_channels,
                config->sister_restart_clear ? 1 : 0,
                config->sister_input_percent,
                config->sister_tiles_percent,
                config->sister_fm_percent,
                config->sister_ext_percent,
                config->sister_audition_percent,
                config->sister_tapehead_percent,
                config->sister_fx_return_percent,
                config->sister_dry_percent,
                config->sister_wet_percent,
                config->sister_output_percent,
                config->sister_erase_percent,
                config->sister_ghost_percent,
                config->sister_window_maximized ? 1 : 0,
                config->sister_window_x,
                config->sister_window_y,
                config->mosaic_volume_hidden ? 1 : 0,
                config->fx_inspector_hidden ? 1 : 0,
                config->mosaic_looper_x, config->mosaic_looper_y) < 0;
    if(fprintf(file,"sister_memory_blend=%.9g\nsister_memory_fade_seconds=%.9g\n",config->sister_memory_blend,config->sister_memory_fade_seconds)<0)write_failed=1;
    for (int slot = 0; slot < TS_DSP_FACTORY_RECIPE_COUNT && !write_failed; ++slot) {
        if (!config->dsp_factory_overridden[slot]) continue;
        write_failed = fprintf(file, "DspPreset%02d=%.9g,%.9g,%.9g,%.9g\n",
                               slot + 1,
                               config->dsp_factory_controls[slot][0],
                               config->dsp_factory_controls[slot][1],
                               config->dsp_factory_controls[slot][2],
                               config->dsp_factory_controls[slot][3]) < 0;
    }
    if (!write_failed) write_failed = fprintf(file,"\n[Dark Matter]\nsister_memory_mode=%d\n",config->sister_memory_mode)<0 ||
        !ts_dark_matter_controls_write(file,"sister_dark_matter",&config->sister_dark);
    if (!write_failed)
        write_failed = fprintf(file,
                               "\n[CDP Processes]\n"
                               "; Stable recipe IDs: 1 enables a process, 0 hides it.\n"
                               "; At most 32 enabled processes are displayed.\n") < 0;
    for (size_t recipe = 0; recipe < ts_cdp_factory_recipe_count() &&
                            recipe < TS_CDP_CATALOG_CAPACITY && !write_failed;
         ++recipe) {
        const TsCdpRecipe *entry = ts_cdp_factory_recipe_at(recipe);
        if (entry == NULL) continue;
        write_failed = fprintf(file, "CdpProcess.%s=%d\n", entry->id,
                               config->cdp_process_enabled[recipe] ? 1 : 0) < 0;
    }
    if (!write_failed)
        write_failed = fprintf(file,
                               "\n[CDP Presets]\n"
                               "; Four musical values, MIX, and the accepted variation seed.\n") < 0;
    for (int slot = 0; slot < TS_CDP_FACTORY_RECIPE_COUNT && !write_failed; ++slot) {
        const TsCdpRecipe *recipe = ts_cdp_factory_recipe_at((size_t)slot);
        if (!config->cdp_factory_overridden[slot]) continue;
        write_failed = fprintf(file,
                               "CdpPreset.%s=%.9g,%.9g,%.9g,%.9g,%.9g,%llu\n",
                               recipe != NULL ? recipe->id : "unknown",
                               config->cdp_factory_controls[slot][0],
                               config->cdp_factory_controls[slot][1],
                               config->cdp_factory_controls[slot][2],
                               config->cdp_factory_controls[slot][3],
                               config->cdp_factory_mix[slot],
                               (unsigned long long)config->cdp_factory_seed[slot]) < 0;
    }
    if (!write_failed)
        write_failed = fprintf(file,
                               "\n[MIDI Learn]\n"
                               "; Global mappings. Channels are written 1-16.\n"
                               "; Pickup waits for a fader to cross the current value.\n"
                               "midi_learn_takeover=%s\n",
                               ts_midi_takeover_name(config->midi_map.takeover)) < 0;
    for (size_t index = 0; index < config->midi_map.count && !write_failed;
         ++index) {
        char source[40];
        const TsMidiMapping *mapping = &config->midi_map.mappings[index];
        if (!ts_midi_mapping_source_format(mapping, source, sizeof(source))) {
            write_failed = 1;
            break;
        }
        write_failed = fprintf(file, "MidiMap.%s=%s\n", mapping->target,
                               source) < 0;
    }
    if (!write_failed) write_failed = fprintf(file,"\n[Master EQ]\n") < 0 ||
        !ts_master_eq_write(file,&config->master_eq) || !ts_eq_morph_write(file,&config->eq_morph) ||
        fprintf(file,"eq_morph_max_seconds=%d\n",config->eq_morph_max_seconds)<0;
    if(!write_failed)write_failed=!ts_spatial_write(file,&config->spatial);
    if(!write_failed)write_failed=!ts_speakers_write(file,&config->speakers);
    if(!write_failed)write_failed=!ts_router_write(file,&config->router);
    if(!write_failed)write_failed=!ts_compressor_write(file,&config->compressor);
    if(!write_failed)write_failed=!ts_matrix_write(file,&config->matrix);
    if(!write_failed)write_failed=!ts_router_performance_write(file,&config->router_performance);
    if(!write_failed)write_failed=!ts_insert_write(file,&config->insert);
    if(!write_failed)write_failed=fprintf(file,"insert_send_device=%s\ninsert_return_device=%s\n",
        config->insert_send_device,config->insert_return_device)<0;
    write_failed |= visual_write_failed | session_write_failed | layout_write_failed;
    if (fclose(file) != 0) write_failed = 1;
    if (write_failed) {
        set_error(error, error_size, "Could not finish writing config");
        return 0;
    }
    set_error(error, error_size, "");
    return 1;
}

float ts_mosaic_record_length_normalized(int seconds)
{ return seconds<=0?1.f:.98f*logf(fmaxf(10,fminf(3600,seconds))/10.f)/logf(360.f); }
int ts_mosaic_record_length_seconds(float amount)
{ return amount>=.99f?0:(int)lroundf(10.f*powf(360.f,fmaxf(0,fminf(.98f,amount))/.98f)); }
