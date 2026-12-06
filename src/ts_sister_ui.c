#include "tapesister/sister_ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int contains(int x, int y, int left, int top, int width, int height)
{
    return x >= left && x < left + width && y >= top && y < top + height;
}

int ts_sister_ui_parameter_lockable(int parameter)
{
    return (parameter>=TS_CF_MIDI_BASE && parameter<TS_CF_MIDI_BASE+TS_SISTER_FX_SLOT_COUNT*TS_CF_MIDI_STRIDE && (parameter-TS_CF_MIDI_BASE)%TS_CF_MIDI_STRIDE<TS_CF_COUNT) ||
           (parameter>=TS_DARK_PARAM_MODE && parameter<TS_DARK_PARAM_END) ||
           (parameter >= 0 && parameter < TS_SISTER_UI_PARAM_COUNT) ||
           ts_sister_ui_slot_offset(parameter) >= 25;
}

int ts_sister_ui_parameter_locked(const TsSisterUiModel *model,
                                  int parameter)
{
    if (model == NULL || !ts_sister_ui_parameter_lockable(parameter)) return 0;
    if(parameter>=TS_CF_MIDI_BASE && parameter<TS_CF_MIDI_BASE+TS_SISTER_FX_SLOT_COUNT*TS_CF_MIDI_STRIDE)
        return (model->parameters.fx.slot[(parameter-TS_CF_MIDI_BASE)/32].filter.locks&(1u<<((parameter-TS_CF_MIDI_BASE)%32)))!=0;
    if (parameter>=TS_DARK_PARAM_MODE && parameter<TS_DARK_PARAM_END)
        return (model->parameters.dark.locks & (1u<<(parameter-TS_DARK_PARAM_MODE)))!=0;
    int offset = ts_sister_ui_slot_offset(parameter);
    if (offset >= 25) return (model->parameters.fx.slot[offset/5].parameter_locks & (1u << (offset%5))) != 0;
    if (parameter < 64)
        return (model->parameter_locks &
                TS_SISTER_UI_PARAMETER_BIT(parameter)) != 0u;
    return (model->parameter_locks_high &
            TS_SISTER_UI_PARAMETER_BIT(parameter - 64)) != 0u;
}

int ts_sister_ui_parameter_lock_toggle(TsSisterUiModel *model,
                                       int parameter)
{
    uint64_t bit;
    if (model == NULL || !ts_sister_ui_parameter_lockable(parameter)) return 0;
    if(parameter>=TS_CF_MIDI_BASE && parameter<TS_CF_MIDI_BASE+TS_SISTER_FX_SLOT_COUNT*TS_CF_MIDI_STRIDE){
        model->parameters.fx.slot[(parameter-TS_CF_MIDI_BASE)/32].filter.locks^=1u<<((parameter-TS_CF_MIDI_BASE)%32);return 1;}
    if (parameter>=TS_DARK_PARAM_MODE && parameter<TS_DARK_PARAM_END) {
        model->parameters.dark.locks ^= 1u<<(parameter-TS_DARK_PARAM_MODE); return 1;
    }
    int offset = ts_sister_ui_slot_offset(parameter);
    if (offset >= 25) {
        model->parameters.fx.slot[offset/5].parameter_locks ^= (uint8_t)(1u << (offset%5));
        return 1;
    }
    if (parameter < 64) {
        bit = TS_SISTER_UI_PARAMETER_BIT(parameter);
        model->parameter_locks ^= bit;
    } else {
        bit = TS_SISTER_UI_PARAMETER_BIT(parameter - 64);
        model->parameter_locks_high ^= bit;
    }
    return 1;
}

static int lock_words_contain(uint64_t locks, uint64_t locks_high,
                              int parameter)
{
    if (parameter < 0 || parameter >= TS_SISTER_UI_PARAM_COUNT) return 0;
    return parameter < 64 ?
        (locks & TS_SISTER_UI_PARAMETER_BIT(parameter)) != 0u :
        (locks_high & TS_SISTER_UI_PARAMETER_BIT(parameter - 64)) != 0u;
}

static void lock_words_add(uint64_t *locks, uint64_t *locks_high,
                           int parameter)
{
    if (locks == NULL || locks_high == NULL || parameter < 0 ||
        parameter >= TS_SISTER_UI_PARAM_COUNT) return;
    if (parameter < 64)
        *locks |= TS_SISTER_UI_PARAMETER_BIT(parameter);
    else
        *locks_high |= TS_SISTER_UI_PARAMETER_BIT(parameter - 64);
}

static void migrate_effect_lock(uint64_t *locks, uint64_t *locks_high,
                                int legacy_parameter, int slot_parameter)
{
    if (locks == NULL || locks_high == NULL) return;
    if (lock_words_contain(*locks, *locks_high, legacy_parameter))
        lock_words_add(locks, locks_high, slot_parameter);
}

void ts_sister_ui_migrate_legacy_effect_locks(uint64_t *locks,
                                              uint64_t *locks_high)
{
    /* The old fixed chain migrates to Distortion, Grain, Delay, Reverb.
       Retain the old bits as historical data and add their slot equivalents. */
    migrate_effect_lock(locks, locks_high, TS_SISTER_UI_PARAM_DISTORTION_GAIN,
        TS_SISTER_UI_SLOT_PARAMETER(0, 0));
    migrate_effect_lock(locks, locks_high, TS_SISTER_UI_PARAM_DISTORTION_DRIVE,
        TS_SISTER_UI_SLOT_PARAMETER(0, 1));
    migrate_effect_lock(locks, locks_high, TS_SISTER_UI_PARAM_DISTORTION_TONE,
        TS_SISTER_UI_SLOT_PARAMETER(0, 2));
    migrate_effect_lock(locks, locks_high, TS_SISTER_UI_PARAM_DISTORTION_MIX,
        TS_SISTER_UI_SLOT_PARAMETER(0, 4));
    migrate_effect_lock(locks, locks_high, TS_SISTER_UI_PARAM_GRAIN_GAIN,
        TS_SISTER_UI_SLOT_PARAMETER(1, 0));
    migrate_effect_lock(locks, locks_high, TS_SISTER_UI_PARAM_GRAIN_SIZE,
        TS_SISTER_UI_SLOT_PARAMETER(1, 1));
    migrate_effect_lock(locks, locks_high, TS_SISTER_UI_PARAM_GRAIN_DENSITY,
        TS_SISTER_UI_SLOT_PARAMETER(1, 2));
    migrate_effect_lock(locks, locks_high, TS_SISTER_UI_PARAM_GRAIN_PITCH,
        TS_SISTER_UI_SLOT_PARAMETER(1, 3));
    migrate_effect_lock(locks, locks_high, TS_SISTER_UI_PARAM_GRAIN_MIX,
        TS_SISTER_UI_SLOT_PARAMETER(1, 4));
    migrate_effect_lock(locks, locks_high, TS_SISTER_UI_PARAM_DELAY_GAIN,
        TS_SISTER_UI_SLOT_PARAMETER(2, 0));
    migrate_effect_lock(locks, locks_high, TS_SISTER_UI_PARAM_DELAY_TIME,
        TS_SISTER_UI_SLOT_PARAMETER(2, 1));
    migrate_effect_lock(locks, locks_high, TS_SISTER_UI_PARAM_DELAY_FEEDBACK,
        TS_SISTER_UI_SLOT_PARAMETER(2, 2));
    migrate_effect_lock(locks, locks_high, TS_SISTER_UI_PARAM_DELAY_MIX,
        TS_SISTER_UI_SLOT_PARAMETER(2, 4));
    migrate_effect_lock(locks, locks_high, TS_SISTER_UI_PARAM_REVERB_GAIN,
        TS_SISTER_UI_SLOT_PARAMETER(3, 0));
    migrate_effect_lock(locks, locks_high, TS_SISTER_UI_PARAM_REVERB_TYPE,
        TS_SISTER_UI_SLOT_PARAMETER(3, 1));
    migrate_effect_lock(locks, locks_high, TS_SISTER_UI_PARAM_REVERB_DECAY,
        TS_SISTER_UI_SLOT_PARAMETER(3, 2));
    migrate_effect_lock(locks, locks_high, TS_SISTER_UI_PARAM_REVERB_MIX,
        TS_SISTER_UI_SLOT_PARAMETER(3, 4));
}

int ts_sister_ui_event_point(int event_x, int event_y,
                             int *logical_x, int *logical_y)
{
    if (logical_x == NULL || logical_y == NULL || event_x < 0 || event_y < 0 ||
        event_x >= TS_SISTER_UI_WIDTH || event_y >= TS_SISTER_UI_HEIGHT)
        return 0;

    /* Validate an already mapped point. Native SDL event coordinates are
       converted through ts_sister_ui_window_point before hit testing. */
    *logical_x = event_x;
    *logical_y = event_y;
    return 1;
}

int ts_sister_ui_window_point(int raw_x, int raw_y,
                              int window_width, int window_height,
                              int output_width, int output_height,
                              int *logical_x, int *logical_y)
{
    if (logical_x == NULL || logical_y == NULL || window_width <= 0 ||
        window_height <= 0 || output_width <= 0 || output_height <= 0 ||
        raw_x < 0 || raw_y < 0 || raw_x >= window_width || raw_y >= window_height)
        return 0;
    /* RenderCopy fills both dimensions. Window-to-output DPI scaling cancels
       against output-to-canvas scaling, for events and polled wheel targets. */
    *logical_x = (int)((int64_t)raw_x * TS_SISTER_UI_WIDTH / window_width);
    *logical_y = (int)((int64_t)raw_y * TS_SISTER_UI_HEIGHT / window_height);
    return 1;
}

int ts_sister_ui_fx_scroll(const TsSisterUiModel *model)
{
    if (!model) return 0;
    int max = ts_sister_fx_slot_count(model->parameters.fx.slot_count) - TS_SISTER_UI_FX_VISIBLE;
    if(max<0)max=0;
    return model->fx_scroll < 0 ? 0 : model->fx_scroll > max ? max : model->fx_scroll;
}
void ts_sister_ui_fx_scroll_set(TsSisterUiModel *model, int first)
{
    if (!model) return;
    model->fx_scroll = first;
    model->fx_scroll = ts_sister_ui_fx_scroll(model);
}
void ts_sister_ui_fx_thumb(const TsSisterUiModel *model, int *top, int *height)
{
    int count = ts_sister_fx_slot_count(model->parameters.fx.slot_count);
    if(count<TS_SISTER_UI_FX_VISIBLE)count=TS_SISTER_UI_FX_VISIBLE;
    *height = TS_SISTER_UI_FX_SCROLL_H * TS_SISTER_UI_FX_VISIBLE / count;
    int range = count - TS_SISTER_UI_FX_VISIBLE;
    *top = TS_SISTER_UI_FX_SCROLL_TOP + (range ?
        ts_sister_ui_fx_scroll(model) * (TS_SISTER_UI_FX_SCROLL_H - *height) / range : 0);
}

void ts_sister_ui_model_init(TsSisterUiModel *model, const TsConfig *config)
{
    if (model == NULL) return;
    memset(model, 0, sizeof(*model));
    model->prism_zoya_pose = config != NULL && config->prism_zoya_pose == TS_PRISM_ZOYA_POSE_OFF ?
        TS_PRISM_ZOYA_POSE_OFF : TS_PRISM_ZOYA_POSE_NEBULA;
    model->capture_channels = config != NULL ? config->capture_channels : 1;
    model->waveform_mode = ts_waveform_display_sanitize(
        config != NULL ? config->sister_waveform_display_mode : 0);
    model->routing.limiter_enabled = config != NULL ?
        config->sister_limiter_enabled : TS_SISTER_LIMITER_DEFAULT_ENABLED;
    model->routing.limiter_ceiling_db = config != NULL ?
        config->sister_limiter_ceiling_db :
        TS_SISTER_LIMITER_DEFAULT_CEILING_DB;
    model->routing.master_output_gain = config != NULL ?
        (float)config->master_output_percent / 100.0f : 1.0f;
    model->midi_map = config != NULL ? &config->midi_map : NULL;
    model->selected_tap = TS_SISTER_TAP_MIX;
    model->destination_slot = -1;
    ts_sister_parameters_default(&model->parameters, 48000u);
    if (config != NULL) {
        model->parameters.memory_mode=config->sister_memory_mode;
        model->parameters.memory_blend=config->sister_memory_blend;model->parameters.memory_fade_seconds=config->sister_memory_fade_seconds;
        model->parameters.dark=config->sister_dark;
        model->parameters.buffer_seconds =
            (float)config->sister_buffer_seconds;
        model->parameters.input_gain =
            (float)config->sister_input_percent / 100.0f;
        model->parameters.tiles_gain =
            (float)config->sister_tiles_percent / 100.0f;
        model->parameters.fm_gain =
            (float)config->sister_fm_percent / 100.0f;
        model->parameters.external_gain =
            (float)config->sister_ext_percent / 100.0f;
        model->parameters.preview_gain =
            (float)config->sister_audition_percent / 100.0f;
        model->parameters.fx_return_gain =
            (float)config->sister_fx_return_percent / 100.0f;
        model->parameters.monitor_dry =
            (float)config->sister_dry_percent / 100.0f;
        model->parameters.monitor_wet =
            (float)config->sister_wet_percent / 100.0f;
        model->parameters.mix_output_gain =
            (float)config->sister_output_percent / 100.0f;
        model->parameters.write_erase =
            (float)config->sister_erase_percent / 100.0f;
        model->parameters.ghost_tone =
            (float)config->sister_ghost_percent / 100.0f;
        model->parameters.prism.morph_seconds = config->prism_morph_seconds;
        model->parameters.prism.matrix.step_seconds = config->prism_step_seconds;
        ts_prism_controls_sanitize(&model->parameters.prism);
        model->parameters.fx.fallout.transition =
            ts_sister_fallout_transition_normalized(
                (float)config->sister_fallout_transition_ms);
        model->parameters.fx.slot_count = ts_sister_fx_slot_count(config->pedalboard_slots);
        model->parameters.fx.transition =
            ts_sister_fx_transition_normalized(
                (float)config->sister_fx_effect_transition_ms);
        model->parameters.fx.master_transition =
            ts_sister_fx_transition_normalized(
                (float)config->sister_fx_transition_ms);
        model->parameters.fx.fallout.component_transition =
            ts_sister_fallout_transition_normalized(
                (float)config->sister_fallout_component_transition_ms);
        model->parameters.fx.fallout.master_transition =
            ts_sister_fallout_transition_normalized(
                (float)config->sister_fallout_master_transition_ms);
        model->parameters.fx.fallout.rise_length =
            ts_sister_fallout_rise_normalized(
                (float)config->sister_fallout_rise_seconds);
    }
    snprintf(model->status, sizeof(model->status),
             "SET SOURCES, MONITOR AND CONTROLS, THEN POWER ON");
    model->prism_factory_index=-1;
}

void ts_sister_ui_set_capture_channels(TsSisterUiModel *model,
                                       TsConfig *config, int channels)
{
    int shared_channels = channels == 2 ? 2 : 1;
    if (model != NULL) model->capture_channels = shared_channels;
    if (config != NULL) {
        config->capture_channels = shared_channels;
        /* Retain the old key as a synchronized compatibility alias. */
        config->sister_capture_channels = shared_channels;
    }
}

void ts_sister_ui_model_show(TsSisterUiModel *model)
{
    if (model != NULL) model->visible = 1;
}

void ts_sister_ui_model_hide(TsSisterUiModel *model)
{
    if (model != NULL) model->visible = 0;
}

void ts_sister_ui_model_update(TsSisterUiModel *model,
                               const TsSisterRoutingSnapshot *routing,
                               const TsSisterSnapshot *engine,
                               const TsSisterWaveSnapshot *waveform,
                               const TsSisterParameters *parameters)
{
    if (model == NULL) return;
    if (routing != NULL) {
        model->routing = *routing;
        model->destination_slot = routing->capture_destination;
    }
    if (engine != NULL) model->engine = *engine;
    if (waveform != NULL) model->waveform = *waveform;
    if (parameters != NULL) model->parameters = *parameters;
}

float ts_sister_ui_prism_y(float cents)
{
    return 167 - copysignf(fminf(68,68 * log1pf(fabsf(cents) / 12) / log1pf(6400.f / 12)), cents);
}
int ts_sister_ui_prism_matrix_bank_state(int x,int y)
{
    x-=TS_PRISM_BANK_X;y-=TS_PRISM_BANK_Y;
    if(x<0 || y<0 || x>=TS_PRISM_BANK_COLUMNS*TS_PRISM_BANK_DX ||
       y>=2*TS_PRISM_BANK_DY || x%TS_PRISM_BANK_DX>=TS_PRISM_BANK_W ||
       y%TS_PRISM_BANK_DY>=TS_PRISM_BANK_H)return -1;
    int state=y/TS_PRISM_BANK_DY*TS_PRISM_BANK_COLUMNS+x/TS_PRISM_BANK_DX;
    return state<TS_PRISM_STATES?state:-1;
}
int ts_sister_ui_prism_matrix_cell(int x,int y)
{
    x-=TS_PRISM_MATRIX_X;y-=TS_PRISM_MATRIX_Y;
    if(x<0 || y<0 || x>=8*TS_PRISM_MATRIX_DX || y>=8*TS_PRISM_MATRIX_DY ||
       x%TS_PRISM_MATRIX_DX>=TS_PRISM_MATRIX_W || y%TS_PRISM_MATRIX_DY>=TS_PRISM_MATRIX_H)return -1;
    return y/TS_PRISM_MATRIX_DY*8+x/TS_PRISM_MATRIX_DX;
}

void ts_sister_ui_prism_point_f(TsPrismLensView ray, float *x, float *y)
{
    *x = 308 + 100 * ray.refraction_pan;
    *y = ts_sister_ui_prism_y(ray.refraction_cents);
}

void ts_sister_ui_prism_point(TsPrismLensView ray, int *x, int *y)
{
    float px,py;ts_sister_ui_prism_point_f(ray,&px,&py);
    *x=(int)lrintf(px);*y=(int)lrintf(py);
}

float ts_sister_ui_prism_pitch_at_y(float y)
{
    float distance = fmaxf(-68, fminf(68, 167 - y));
    return copysignf(12 * expm1f(fabsf(distance) * log1pf(6400.f / 12) / 68), distance);
}

int ts_sister_ui_prism_strip_hit(int x, int y)
{
    x-=TS_PRISM_STRIP_X;
    if(x<0 || x>=TS_PRISM_LENSES*TS_PRISM_STRIP_STEP ||
       y<TS_PRISM_STRIP_Y || y>=TS_PRISM_STRIP_Y+TS_PRISM_STRIP_H ||
       x%TS_PRISM_STRIP_STEP>=TS_PRISM_STRIP_W)return -1;
    return x/TS_PRISM_STRIP_STEP;
}

int ts_sister_ui_prism_hit(const TsSisterUiModel *model, int x, int y)
{
    if (!model || model->fx_page != 3 || model->preset_manage_open ||
        model->midi_learn_active) return -1;
    int strip=ts_sister_ui_prism_strip_hit(x,y);
    if(strip>=0)return strip<model->parameters.prism.lenses ? strip : -1;
    TsPrismView v = model->routing.prism.valid && !model->prism_matrix_edit ? model->routing.prism :
        ts_prism_control_view(&model->parameters.prism);
    int best = -1, distance = 65;
    int selected=model->prism_selected-1;
    if(selected>=0 && selected<model->parameters.prism.lenses) {
        int px,py;ts_sister_ui_prism_point(v.lens[selected],&px,&py);
        int d=(x-px)*(x-px)+(y-py)*(y-py);
        if(d<distance){best=selected;distance=d;}
    }
    /* Muted/solo-excluded handles remain available, including the body anchor. */
    for (int i = 0; i < model->parameters.prism.lenses; ++i) {
        int px, py; ts_sister_ui_prism_point(v.lens[i], &px, &py);
        int dx = x - px, dy = y - py;
        int d = dx * dx + dy * dy;
        if (d < distance) { distance = d; best = i; }
    }
    return best;
}

TsSisterUiHit ts_sister_ui_hit_test_model(const TsSisterUiModel *model,
                                          int x, int y)
{
    TsSisterUiHit hit = {TS_SISTER_UI_ACTION_NONE, 0, 0.0f};
    static const TsSisterUiAction transport[5] = {
        TS_SISTER_UI_ACTION_POWER, TS_SISTER_UI_ACTION_ROLL,
        TS_SISTER_UI_ACTION_HOLD, TS_SISTER_UI_ACTION_CLEAR,
        TS_SISTER_UI_ACTION_MONITOR
    };
    if (model != NULL && model->fallout_lfo_open) {
        static const uint32_t targets[13] = {
            TS_SISTER_FALLOUT_LFO_MIX, TS_SISTER_FALLOUT_LFO_FEEDBACK,
            TS_SISTER_FALLOUT_LFO_NOISE, TS_SISTER_FALLOUT_LFO_DROP_RATE,
            TS_SISTER_FALLOUT_LFO_PAN_RATE, TS_SISTER_FALLOUT_LFO_SKIP_SPAN,
            TS_SISTER_FALLOUT_LFO_SKIP_RATE,
            TS_SISTER_FALLOUT_LFO_BIT_QUALITY,
            TS_SISTER_FALLOUT_LFO_BIT_RESOLUTION,
            TS_SISTER_FALLOUT_LFO_BIT_RATE, TS_SISTER_FALLOUT_LFO_PITCH,
            TS_SISTER_FALLOUT_LFO_PITCH_RAMP,
            TS_SISTER_FALLOUT_LFO_PITCH_RATE
        };
        if (contains(x, y, 474, 72, 76, 22)) {
            hit.action = TS_SISTER_UI_ACTION_FALLOUT_LFO_DIALOG;
            return hit;
        }
        if (contains(x, y, 300, 72, 72, 22) ||
            contains(x, y, 378, 72, 88, 22)) {
            hit.action = TS_SISTER_UI_ACTION_FALLOUT_RISE_MODE;
            hit.index = contains(x, y, 300, 72, 72, 22) ?
                TS_SISTER_FALLOUT_RISE_SAW :
                TS_SISTER_FALLOUT_RISE_ONE_SHOT;
            return hit;
        }
        for (int target = 0; target < 13; ++target) {
            int column = target / 7;
            int row = target % 7;
            int base_x = 90 + column * 240;
            if (contains(x, y, base_x + 144, 112 + row * 25, 34, 22)) {
                hit.action = TS_SISTER_UI_ACTION_FALLOUT_LFO_TARGET;
                hit.index = (int)targets[target];
                return hit;
            }
            if (contains(x, y, base_x + 184, 112 + row * 25, 34, 22)) {
                hit.action = TS_SISTER_UI_ACTION_FALLOUT_RISE_TARGET;
                hit.index = (int)targets[target];
                return hit;
            }
        }
        return hit;
    }
    if (model != NULL && model->preset_manage_open) {
        if (contains(x, y, 180, 160, 24, 18))
            hit.action = TS_SISTER_UI_ACTION_PRESET_PREVIOUS;
        else if (contains(x, y, 436, 160, 24, 18))
            hit.action = TS_SISTER_UI_ACTION_PRESET_NEXT;
        else if (contains(x, y, 180, 200, 128, 22))
            hit.action = TS_SISTER_UI_ACTION_PRESET_SAVE_AS;
        else if (contains(x, y, 332, 200, 128, 22))
            hit.action = TS_SISTER_UI_ACTION_PRESET_OVERWRITE;
        else if (contains(x, y, 180, 230, 128, 22))
            hit.action = TS_SISTER_UI_ACTION_PRESET_RENAME;
        else if (contains(x, y, 332, 230, 128, 22))
            hit.action = TS_SISTER_UI_ACTION_PRESET_DELETE;
        else if (contains(x, y, 180, 260, 128, 22))
            hit.action = TS_SISTER_UI_ACTION_PRESET_CONFIRM;
        else if (contains(x, y, 332, 260, 128, 22))
            hit.action = TS_SISTER_UI_ACTION_PRESET_CANCEL;
        return hit;
    }
    if (model && model->fx_remove_confirmation) {
        if (contains(x,y,164,208,132,22)) hit.action = TS_SISTER_UI_ACTION_FX_REMOVE_CONFIRM;
        else if (contains(x,y,332,208,132,22)) hit.action = TS_SISTER_UI_ACTION_FX_REMOVE_CANCEL;
        return hit;
    }
    if (model && model->fx_page == 1 && contains(x,y,0,0,436,36)) {
        int count=model->board_count>0?model->board_count:1;
        if(contains(x,y,10,8,26,22)){hit.action=TS_SISTER_UI_ACTION_BOARD_TABS;hit.index=-8;}
        else if(contains(x,y,404,8,26,22)){hit.action=TS_SISTER_UI_ACTION_BOARD_TABS;hit.index=8;}
        else for(int i=0;i<8;++i)if(contains(x,y,40+i*45,8,43,22) && model->board_tab_first+i<count){
            hit.action=TS_SISTER_UI_ACTION_BOARD_SELECT;hit.index=model->board_tab_first+i;break;
        }
        return hit;
    }
    for (int control = 0; control < 5; ++control) {
        static const int left[5] = {TS_SISTER_UI_POWER_X, 152, 194, 236, 284};
        static const int width[5] = {TS_SISTER_UI_POWER_W, 38, 38, 44, 50};
        if (contains(x, y, left[control], TS_SISTER_UI_HEADER_Y,
                     width[control], TS_SISTER_UI_HEADER_H)) {
            hit.action = transport[control];
            return hit;
        }
    }
    if (contains(x, y, 494, 8, 30, TS_SISTER_UI_HEADER_H)) {
        hit.action = TS_SISTER_UI_ACTION_LIMITER_TOGGLE;
        return hit;
    }
    if (contains(x, y, 528, 8, 48, 22)) {
        hit.action = TS_SISTER_UI_ACTION_MASTER_OUTPUT;
        hit.index = TS_SISTER_UI_PARAM_MASTER_OUTPUT;
        hit.normalized = (float)(x - 528) / 47.0f;
        return hit;
    }
    if (contains(x,y,TS_SISTER_UI_MODE_X,TS_SISTER_UI_HEADER_Y,
                 TS_SISTER_UI_MODE_W,TS_SISTER_UI_HEADER_H)) {
        hit.action=TS_SISTER_UI_ACTION_PARAMETER; hit.index=TS_DARK_PARAM_MODE;
        hit.normalized=model && model->parameters.memory_mode==TS_SISTER_MEMORY_DARK?0:1; return hit;
    }
    if (model != NULL && model->fx_page == 0 &&
        model->parameters.memory_mode!=TS_SISTER_MEMORY_DARK &&
        contains(x, y, 600, 40, 24, 18)) {
        hit.action = TS_SISTER_UI_ACTION_WAVE_MODE;
        return hit;
    }
    if((!model || model->fx_page==0) && y>=40 && y<58 && x>=10 && x<582){
        hit.action=TS_SISTER_UI_ACTION_PARAMETER;hit.index=x<330?TS_MEMORY_PARAM_BLEND:TS_MEMORY_PARAM_FADE;
        hit.normalized=x<330?(x-10)/307.f:(x-338)/243.f;return hit;}
    if (contains(x, y, 350, 8, 86, TS_SISTER_UI_HEADER_H)) {
        hit.action = TS_SISTER_UI_ACTION_PARAMETER;
        hit.index = TS_SISTER_UI_PARAM_BUFFER_SECONDS;
        hit.normalized = (float)(x - 350) / 85.0f;
        return hit;
    }
    if (contains(x, y, 440, 8, 50, TS_SISTER_UI_HEADER_H)) {
        hit.action = TS_SISTER_UI_ACTION_PAGE;
        return hit;
    }
    if (contains(x, y, 230, 370, 28, 22)) {
        hit.action = TS_SISTER_UI_ACTION_PRESET_PREVIOUS;
        return hit;
    }
    if (contains(x, y, 264, 370, 130, 22)) {
        hit.action = TS_SISTER_UI_ACTION_PRESET_MANAGE;
        return hit;
    }
    if (contains(x, y, 400, 370, 28, 22)) {
        hit.action = TS_SISTER_UI_ACTION_PRESET_NEXT;
        return hit;
    }
    if (model != NULL && model->fx_page == 3) {
        if(model->prism_panel==3 && contains(x,y,480,78,136,22)) {
            hit.action=TS_SISTER_UI_ACTION_PARAMETER;hit.index=TS_SISTER_UI_PARAM_PRISM_TIME;
            hit.normalized=(float)(x-480)/135;return hit;
        }
        if(model->prism_panel==3 && y>=40 && y<345)return hit;
        if(model->prism_panel==1) {
            static const int sliders[][5]={
                {308,280,154,TS_SISTER_UI_PARAM_PRISM_MORPH,18},
                {472,280,144,TS_SISTER_UI_PARAM_PRISM_TIME,18},
                {308,308,154,TS_SISTER_UI_PARAM_PRISM_SEQ_RATE,18},
                {16,332,144,TS_SISTER_UI_PARAM_PRISM_RATE,18},
                {170,332,144,TS_SISTER_UI_PARAM_PRISM_OCTAVE,18}};
            for(unsigned i=0;i<sizeof(sliders)/sizeof(*sliders);++i) {
                const int *s=sliders[i];
                if(contains(x,y,s[0],s[1],s[2],s[4])) {
                    hit.action=TS_SISTER_UI_ACTION_PARAMETER;hit.index=s[3];hit.normalized=(float)(x-s[0])/(s[2]-1);return hit;
                }
            }
        }
        if (contains(x, y, 16, 48, 96, 22)) hit.action = TS_SISTER_UI_ACTION_PRISM_TOGGLE;
        else if (contains(x, y, 122, 48, 116, 22)) hit.action = TS_SISTER_UI_ACTION_PRISM_MODE;
        else if (model->prism_panel==0 && contains(x, y, 16, 332, 144, 18)) {
            hit.action = TS_SISTER_UI_ACTION_PARAMETER;
            hit.index = TS_SISTER_UI_PARAM_PRISM_DRY;
            hit.normalized = (float)(x - 16) / 143;
        }
        else if (model->prism_panel==0 && contains(x, y, 170, 332, 144, 18)) {
            hit.action = TS_SISTER_UI_ACTION_PARAMETER;
            hit.index = TS_SISTER_UI_PARAM_PRISM_COLOR;
            hit.normalized = (float)(x - 170) / 143;
        }
        else if (contains(x, y, TS_PRISM_REC_X, TS_PRISM_FOOTER_Y,
                          TS_PRISM_REC_W, TS_PRISM_FOOTER_H))
            hit.action = TS_SISTER_UI_ACTION_RECORD_FILE;
        else {
            for (int i = 0; model->prism_panel==0 && i < 8; ++i) {
                int px = 16 + (i % 4) * 154, py = 280 + (i / 4) * 28;
                if (contains(x, y, px, py, 144, 18)) {
                    hit.action = TS_SISTER_UI_ACTION_PARAMETER;
                    hit.index = TS_SISTER_UI_PARAM_PRISM_LENSES + i;
                    hit.normalized = (float)(x - px) / 143;
                    return hit;
                }
            }
            if (contains(x, y, 10, 370, 58, 22)) hit.action = TS_SISTER_UI_ACTION_TAP;
            else if (contains(x, y, 74, 370, 44, 22)) hit.action = TS_SISTER_UI_ACTION_CAPTURE_FORMAT;
            else if (contains(x, y, 124, 370, 100, 22)) hit.action = TS_SISTER_UI_ACTION_DESTINATION;
            else if (contains(x, y, 450, 370, 82, 22)) hit.action = TS_SISTER_UI_ACTION_CAPTURE;
            else if (contains(x, y, 538, 370, 92, 22)) hit.action = TS_SISTER_UI_ACTION_OVERDUB;
        }
        return hit;
    }
    if (model != NULL && model->fx_page == 2) {
        static const int toggle[7][5] = {
            {TS_SISTER_UI_FALLOUT_POWER, 16, 50, 86, 22},
            {TS_SISTER_UI_FALLOUT_NOISE_TYPE, 16, 84, 76, 18},
            {TS_SISTER_UI_FALLOUT_DROP, 16, 116, 76, 18},
            {TS_SISTER_UI_FALLOUT_PAN, 16, 150, 76, 18},
            {TS_SISTER_UI_FALLOUT_SKIP, 16, 184, 76, 18},
            {TS_SISTER_UI_FALLOUT_BIT, 16, 218, 76, 18},
            {TS_SISTER_UI_FALLOUT_PITCH, 16, 252, 76, 18}
        };
        static const int slider[][5] = {
            {TS_SISTER_UI_PARAM_FALLOUT_MIX, 120, 52, 165, 18},
            {TS_SISTER_UI_PARAM_FALLOUT_FEEDBACK, 300, 52, 220, 18},
            {TS_SISTER_UI_PARAM_FALLOUT_NOISE, 120, 84, 400, 18},
            {TS_SISTER_UI_PARAM_FALLOUT_DROP_RATE, 120, 116, 400, 18},
            {TS_SISTER_UI_PARAM_FALLOUT_PAN_RATE, 120, 150, 400, 18},
            {TS_SISTER_UI_PARAM_FALLOUT_SKIP_SPAN, 120, 184, 190, 18},
            {TS_SISTER_UI_PARAM_FALLOUT_SKIP_RATE, 330, 184, 190, 18},
            {TS_SISTER_UI_PARAM_FALLOUT_BIT_QUALITY, 120, 218, 125, 18},
            {TS_SISTER_UI_PARAM_FALLOUT_BIT_RESOLUTION, 260, 218, 125, 18},
            {TS_SISTER_UI_PARAM_FALLOUT_BIT_RATE, 400, 218, 120, 18},
            {TS_SISTER_UI_PARAM_FALLOUT_PITCH, 120, 252, 125, 18},
            {TS_SISTER_UI_PARAM_FALLOUT_PITCH_RAMP, 260, 252, 125, 18},
            {TS_SISTER_UI_PARAM_FALLOUT_PITCH_RATE, 400, 252, 120, 18},
            {TS_SISTER_UI_PARAM_FALLOUT_TRANSITION, 120, 284, 125, 18},
            {TS_SISTER_UI_PARAM_FALLOUT_COMPONENT_TRANSITION, 260, 284, 125, 18},
            {TS_SISTER_UI_PARAM_FALLOUT_MASTER_TRANSITION, 400, 284, 120, 18}
        };
        if (contains(x, y, 10, 316, 86, 22)) {
            hit.action = TS_SISTER_UI_ACTION_FALLOUT_RISE_RETRIGGER;
            return hit;
        }
        for (int i = 0; i < 7; ++i) {
            if (contains(x, y, toggle[i][1], toggle[i][2],
                         toggle[i][3], toggle[i][4])) {
                hit.action = TS_SISTER_UI_ACTION_FALLOUT_TOGGLE;
                hit.index = toggle[i][0];
                return hit;
            }
        }
        for (size_t i = 0u; i < sizeof(slider) / sizeof(slider[0]); ++i) {
            if (contains(x, y, slider[i][1], slider[i][2],
                         slider[i][3], slider[i][4])) {
                hit.action = TS_SISTER_UI_ACTION_PARAMETER;
                hit.index = slider[i][0];
                hit.normalized = (float)(x - slider[i][1]) /
                                 (float)(slider[i][3] - 1);
                return hit;
            }
        }
        if (contains(x, y, 548, 55, 74, 22)) {
            hit.action = TS_SISTER_UI_ACTION_FALLOUT_LFO_DIALOG;
            return hit;
        }
        if (contains(x, y, 546, 101, 20, 127)) {
            hit.action = TS_SISTER_UI_ACTION_PARAMETER;
            hit.index = TS_SISTER_UI_PARAM_FALLOUT_LFO_RATE;
            hit.normalized = 1.0f - (float)(y - 101) / 126.0f;
            return hit;
        }
        if (contains(x, y, 567, 101, 20, 127)) {
            hit.action = TS_SISTER_UI_ACTION_PARAMETER;
            hit.index = TS_SISTER_UI_PARAM_FALLOUT_LFO_INTENSITY;
            hit.normalized = 1.0f - (float)(y - 101) / 126.0f;
            return hit;
        }
        if (contains(x, y, 588, 101, 20, 127)) {
            hit.action = TS_SISTER_UI_ACTION_PARAMETER;
            hit.index = TS_SISTER_UI_PARAM_FALLOUT_RISE_LENGTH;
            hit.normalized = 1.0f - (float)(y - 101) / 126.0f;
            return hit;
        }
        if (contains(x, y, 609, 101, 20, 127)) {
            hit.action = TS_SISTER_UI_ACTION_PARAMETER;
            hit.index = TS_SISTER_UI_PARAM_FALLOUT_RISE_INTENSITY;
            hit.normalized = 1.0f - (float)(y - 101) / 126.0f;
            return hit;
        }
        if (contains(x, y, 10, 370, 58, 22)) hit.action = TS_SISTER_UI_ACTION_TAP;
        else if (contains(x, y, 74, 370, 44, 22)) hit.action = TS_SISTER_UI_ACTION_CAPTURE_FORMAT;
        else if (contains(x, y, 124, 370, 100, 22)) hit.action = TS_SISTER_UI_ACTION_DESTINATION;
        else if (contains(x, y, 450, 370, 82, 22)) hit.action = TS_SISTER_UI_ACTION_CAPTURE;
        else if (contains(x, y, 538, 370, 92, 22)) hit.action = TS_SISTER_UI_ACTION_OVERDUB;
        return hit;
    }
    if (model != NULL && model->fx_page == 1) {
        if (contains(x, y, TS_SISTER_UI_FX_REC_X, TS_SISTER_UI_FX_REC_Y,
                     TS_SISTER_UI_FX_REC_W, TS_SISTER_UI_FX_REC_H)) {
            hit.action = TS_SISTER_UI_ACTION_RECORD_FILE;
            return hit;
        }
        if (contains(x,y,10,332,28,22)) { hit.action=TS_SISTER_UI_ACTION_FX_REMOVE; return hit; }
        if (contains(x,y,40,332,32,22)) { hit.action=TS_SISTER_UI_ACTION_FX_ADD_COUNT; return hit; }
        if (contains(x,y,74,332,28,22)) { hit.action=TS_SISTER_UI_ACTION_FX_ADD; return hit; }
        if (contains(x,y,TS_SISTER_UI_FX_SCROLL_X,TS_SISTER_UI_FX_TOP,TS_SISTER_UI_FX_SCROLL_W,240)) {
            hit.action = TS_SISTER_UI_ACTION_FX_SCROLL;
            hit.index = y < TS_SISTER_UI_FX_SCROLL_TOP ? -1 : 1;
            if (y >= TS_SISTER_UI_FX_SCROLL_TOP && y < TS_SISTER_UI_FX_SCROLL_BOTTOM) {
                hit.action = TS_SISTER_UI_ACTION_FX_SCROLL_TRACK;
                hit.index = y;
            }
            return hit;
        }
        int first = ts_sister_ui_fx_scroll(model);
        for (int visible = 0; visible < TS_SISTER_UI_FX_VISIBLE; ++visible) {
            int row = first + visible;
            if(row>=model->parameters.fx.slot_count)break;
            int top = TS_SISTER_UI_FX_TOP + 4 + visible * TS_SISTER_UI_FX_ROW_STEP;
            int field_count = (model->parameters.fx.slot[row].type == TS_SISTER_FX_GRAIN ||
                               model->parameters.fx.slot[row].type == TS_SISTER_FX_TRANSIENT ||
                               model->parameters.fx.slot[row].type >= TS_SISTER_FX_FILTER) ? 5 : 4;
            int field_width = field_count == 5 ? 70 : 88;
            int field_step = field_count == 5 ? 74 : 92;
            if (contains(x, y, 16, top - 2, 40, 22)) {
                hit.action = TS_SISTER_UI_ACTION_FX_SLOT_TOGGLE;
                hit.index = row;
                return hit;
            }
            if (contains(x, y, 60, top - 2, 90, 22)) {
                hit.action = TS_SISTER_UI_ACTION_FX_SLOT_TYPE;
                hit.index = row;
                return hit;
            }
            if (model->parameters.fx.slot[row].type != TS_SISTER_FX_EMPTY) {
                for (int field = 0; field < field_count; ++field) {
                    if((model->parameters.fx.slot[row].type==TS_SISTER_FX_EQ || model->parameters.fx.slot[row].type==TS_SISTER_FX_FERRITE) && field>0 && field<4)continue;
                    int left = 156 + field * field_step;
                    if (contains(x, y, left, top, field_width, 18)) {
                        hit.action = TS_SISTER_UI_ACTION_PARAMETER;
                        hit.index = TS_SISTER_UI_SLOT_PARAMETER(
                            row, field_count == 4 && field == 3 ? 4 : field);
                        hit.normalized = (float)(x - left) /
                                         (float)(field_width - 1);
                        return hit;
                    }
                }
            }
            if(model->parameters.fx.slot[row].type==TS_SISTER_FX_SUNVOX && contains(x,y,330,top+22,80,18)){hit.action=TS_SISTER_UI_ACTION_SUNVOX_EDIT;hit.index=row;return hit;}
            if((model->parameters.fx.slot[row].type==TS_SISTER_FX_EQ || model->parameters.fx.slot[row].type==TS_SISTER_FX_FERRITE) && contains(x,y,330,top+22,80,18)){hit.action=TS_SISTER_UI_ACTION_EQ_EDIT;hit.index=row;return hit;}
            if(model->parameters.fx.slot[row].type==TS_SISTER_FX_AUTOPAN && contains(x,y,330,top+22,80,18)){hit.action=TS_SISTER_UI_ACTION_AUTOPAN_EDIT;hit.index=row;return hit;}
            if(model->parameters.fx.slot[row].type==TS_SISTER_FX_FILTER && contains(x,y,330,top+22,80,18)){hit.action=TS_SISTER_UI_ACTION_FILTER_EDIT;hit.index=row;return hit;}
            if(model->parameters.fx.slot[row].type==TS_SISTER_FX_TRANSIENT && contains(x,y,320,top+22,66,18)) {
                hit.action=TS_SISTER_UI_ACTION_TRANSIENT_POWER;hit.index=row;return hit;
            }
            if((model->parameters.fx.slot[row].type==TS_SISTER_FX_GRAIN || model->parameters.fx.slot[row].type==TS_SISTER_FX_TRANSIENT) && y>=top+22 && y<top+40) {
                for(int state=0;state<TS_GRAIN_STATES;++state)if(contains(x,y,392+state*22,top+22,18,18)) {
                    hit.action=TS_SISTER_UI_ACTION_GRAIN_STATE;hit.index=(row<<8)|state;return hit;
                }
                if(contains(x,y,508,top+22,112,18)) {
                    hit.action=TS_SISTER_UI_ACTION_GRAIN_TIME;hit.index=row;
                    hit.normalized=(float)(x-508)/111;return hit;
                }
            }
            for (int placement = 0; placement < 5; ++placement) {
                if (contains(x, y, 60 + placement * 52,
                             top + 22, 46, 18)) {
                    hit.action = TS_SISTER_UI_ACTION_FX_SLOT_PLACEMENT;
                    hit.index = (row << 8) | (1 << placement);
                    return hit;
                }
            }
            if (contains(x,y,596,top,24,18)) { hit.action=TS_SISTER_UI_ACTION_FX_SLOT_DELETE; hit.index=row; return hit; }
            if (row > 0 && contains(x, y, 542, top, 24, 18)) {
                hit.action = TS_SISTER_UI_ACTION_FX_SLOT_MOVE;
                hit.index = row << 8;
                return hit;
            }
            if (row + 1 < model->parameters.fx.slot_count && contains(x, y, 568, top, 24, 18)) {
                hit.action = TS_SISTER_UI_ACTION_FX_SLOT_MOVE;
                hit.index = (row << 8) | 1;
                return hit;
            }
        }
        if (contains(x, y, 10, TS_SISTER_UI_FX_CLOCK_Y, 92, 22)) {
            hit.action = TS_SISTER_UI_ACTION_FX_TOGGLE;
            hit.index = TS_SISTER_UI_FX_MASTER;
            return hit;
        }
        if (contains(x, y, TS_SISTER_UI_FX_EFFECT_X, TS_SISTER_UI_FX_CLOCK_Y, TS_SISTER_UI_FX_CLOCK_W, 18)) {
            hit.action = TS_SISTER_UI_ACTION_PARAMETER;
            hit.index = TS_SISTER_UI_PARAM_FX_TRANSITION;
            hit.normalized = (float)(x - TS_SISTER_UI_FX_EFFECT_X) / (TS_SISTER_UI_FX_CLOCK_W-1);
            return hit;
        }
        if (contains(x, y, TS_SISTER_UI_FX_MASTER_X, TS_SISTER_UI_FX_CLOCK_Y, TS_SISTER_UI_FX_CLOCK_W, 18)) {
            hit.action = TS_SISTER_UI_ACTION_PARAMETER;
            hit.index = TS_SISTER_UI_PARAM_MASTER_FX_TRANSITION;
            hit.normalized = (float)(x - TS_SISTER_UI_FX_MASTER_X) / (TS_SISTER_UI_FX_CLOCK_W-1);
            return hit;
        }
        if (contains(x, y, 110, 332, 300, 18)) {
            hit.action = TS_SISTER_UI_ACTION_PARAMETER;
            hit.index = TS_SISTER_UI_PARAM_MASTER_FX_FEEDBACK;
            hit.normalized = (float)(x - 110) / 299.0f;
            return hit;
        }
        if (contains(x, y, 10, 370, 58, 22)) hit.action = TS_SISTER_UI_ACTION_TAP;
        else if (contains(x, y, 74, 370, 44, 22)) hit.action = TS_SISTER_UI_ACTION_CAPTURE_FORMAT;
        else if (contains(x, y, 124, 370, 100, 22)) hit.action = TS_SISTER_UI_ACTION_DESTINATION;
        else if (contains(x, y, 450, 370, 82, 22)) hit.action = TS_SISTER_UI_ACTION_CAPTURE;
        else if (contains(x, y, 538, 370, 92, 22)) hit.action = TS_SISTER_UI_ACTION_OVERDUB;
        return hit;
    }
    {
        if(model && model->matrix_routing &&
           contains(x,y,TS_SISTER_UI_ROUTE_X,TS_SISTER_UI_ROUTE_Y,
                    TS_SISTER_UI_ROUTE_W,TS_SISTER_UI_ROUTE_H)) {
            hit.action=TS_SISTER_UI_ACTION_SOURCE_TILES;return hit;
        }
        static const int source_left[6] = {10, 58, 90, 128, 170, 334};
        static const int source_width[6] = {44, 28, 34, 38, 48, 44};
        for (int source = 0; source < TS_SISTER_SOURCE_COUNT; ++source) {
            if (model && model->matrix_routing) break;
            if (!contains(x, y, source_left[source], 172,
                          source_width[source], 20)) continue;
            hit.action = (TsSisterUiAction)(TS_SISTER_UI_ACTION_SOURCE_TILES + source);
            hit.index = source;
            return hit;
        }
    }
    if (contains(x, y, 222, 172, 52, 20)) {
        hit.action = TS_SISTER_UI_ACTION_TAPEHEAD_SONG;
        return hit;
    }
    if (contains(x, y, 278, 172, 52, 20)) {
        hit.action = TS_SISTER_UI_ACTION_TAPEHEAD_PATTERN;
        return hit;
    }
    if (model && model->parameters.memory_mode==TS_SISTER_MEMORY_DARK) {
        if(contains(x,y,10,62,303,18)) {
            hit.action=TS_SISTER_UI_ACTION_PARAMETER;hit.index=TS_DARK_PARAM_ALGORITHM;
            hit.normalized=((model->parameters.dark.algorithm+1)%TS_DARK_ALGORITHM_COUNT)/(float)(TS_DARK_ALGORITHM_COUNT-1);
            return hit;
        }
        if(contains(x,y,322,62,148,18) && model->parameters.dark.algorithm!=TS_DARK_LEGACY) {
            hit.action=TS_SISTER_UI_ACTION_PARAMETER;hit.index=TS_DARK_PARAM_SIZE;
            hit.normalized=((model->parameters.dark.size+1)%3)/2.f;return hit;
        }
        static const int ids[3][4]={
            {TS_DARK_PARAM_FEEDBACK,TS_DARK_PARAM_BLUR,TS_DARK_PARAM_DRIFT,TS_DARK_PARAM_DRIVE},
            {TS_DARK_PARAM_REPLACE,TS_DARK_PARAM_DAMP,TS_DARK_PARAM_REVERSE,TS_SISTER_UI_PARAM_WIDTH},
            {TS_SISTER_UI_PARAM_FILTER_TYPE,TS_SISTER_UI_PARAM_FILTER_CUTOFF,TS_SISTER_UI_PARAM_FILTER_Q,TS_SISTER_UI_PARAM_FILTER_GAIN}};
        for(int row=0;row<3;++row) for(int col=0;col<4;++col) {
            int left=10+col*155,top=202+row*28;
            if(contains(x,y,left,top,148,18)) {
                hit.action=TS_SISTER_UI_ACTION_PARAMETER;hit.index=ids[row][col];
                hit.normalized=(float)(x-left)/147;
                if(hit.index==TS_DARK_PARAM_REVERSE)hit.normalized=model->parameters.dark.reverse?0:1;
                return hit;
            }
        }
        for(int col=0;col<4;++col) if(contains(x,y,10+col*155,308,148,18)) {
            static const int ids2[4]={TS_SISTER_UI_PARAM_INPUT_GAIN,TS_SISTER_UI_PARAM_MONITOR_DRY,TS_SISTER_UI_PARAM_MONITOR_WET,TS_SISTER_UI_PARAM_MIX_OUTPUT};
            hit.action=TS_SISTER_UI_ACTION_PARAMETER;hit.index=ids2[col];hit.normalized=(float)(x-10-col*155)/147;return hit;
        }
        for(int col=0;col<2;++col) if(contains(x,y,10+col*155,286,148,18)) {
            hit.action=TS_SISTER_UI_ACTION_PARAMETER;
            hit.index=col?TS_SISTER_UI_PARAM_DECORRELATE:TS_SISTER_UI_PARAM_DUCK;
            hit.normalized=(float)(x-10-col*155)/147;return hit;
        }
        if(y>=194 && y<328)return hit;
    }
    for (int control = 0; control < 6; ++control) {
        if(model && model->matrix_routing && control<5)continue;
        static const int parameters[6] = {
            TS_SISTER_UI_PARAM_TILES_GAIN,
            TS_SISTER_UI_PARAM_FM_GAIN,
            TS_SISTER_UI_PARAM_EXT_GAIN,
            TS_SISTER_UI_PARAM_PREVIEW_GAIN,
            TS_SISTER_UI_PARAM_TAPEHEAD_GAIN,
            TS_SISTER_UI_PARAM_FX_RETURN_GAIN
        };
        int left = 529 + control * 16;
        if (contains(x, y, left, 194, 15, 84)) {
            hit.action = TS_SISTER_UI_ACTION_PARAMETER;
            hit.index = parameters[control];
            hit.normalized = 1.0f - (float)(y - 194) / 83.0f;
            return hit;
        }
    }
    /* Three compact head rows: three continuous fields plus H2 feedback. */
    for (int row = 0; row < 3; ++row) {
        int top = 202 + row * 28;
        for (int field = 0; field < 4; ++field) {
            int left = 72 + field * 120;
            int width = field == 3 ? 88 : 110;
            if (contains(x, y, left, top, width, 18)) {
                static const int parameter[3][4] = {
                    {TS_SISTER_UI_PARAM_H1_LEVEL, TS_SISTER_UI_PARAM_H1_TIME,
                     TS_SISTER_UI_PARAM_H1_FEEDBACK,
                     TS_SISTER_UI_PARAM_FILTER_CUTOFF},
                    {TS_SISTER_UI_PARAM_H2_LEVEL, TS_SISTER_UI_PARAM_H2_SCRUB,
                     TS_SISTER_UI_PARAM_H2_RATE, TS_SISTER_UI_PARAM_H2_FEEDBACK},
                    {TS_SISTER_UI_PARAM_H3_LEVEL, TS_SISTER_UI_PARAM_H3_SPAN,
                     TS_SISTER_UI_PARAM_H3_RATE, TS_SISTER_UI_PARAM_FILTER_Q}
                };
                hit.action = TS_SISTER_UI_ACTION_PARAMETER;
                hit.index = parameter[row][field];
                hit.normalized = (float)(x - left) / 109.0f;
                return hit;
            }
        }
    }
    for (int control = 0; control < 7; ++control) {
        static const int parameters[7] = {
            TS_SISTER_UI_PARAM_WOW, TS_SISTER_UI_PARAM_DROP,
            TS_SISTER_UI_PARAM_DUCK, TS_SISTER_UI_PARAM_DECORRELATE,
            TS_SISTER_UI_PARAM_WIDTH, TS_SISTER_UI_PARAM_FILTER_TYPE,
            TS_SISTER_UI_PARAM_FILTER_GAIN
        };
        if (contains(x, y, 10 + control * 88, 286, 82, 18)) {
            hit.action = TS_SISTER_UI_ACTION_PARAMETER;
            hit.index = parameters[control];
            hit.normalized = (float)(x - (10 + control * 88)) / 81.0f;
            return hit;
        }
    }
    for (int control = 0; control < 6; ++control) {
        static const int parameters[6] = {
            TS_SISTER_UI_PARAM_INPUT_GAIN,
            TS_SISTER_UI_PARAM_MONITOR_DRY,
            TS_SISTER_UI_PARAM_MONITOR_WET,
            TS_SISTER_UI_PARAM_MIX_OUTPUT,
            TS_SISTER_UI_PARAM_WRITE_ERASE,
            TS_SISTER_UI_PARAM_GHOST_TONE
        };
        int left = 10 + control * 103;
        if (contains(x, y, left, 308, 98, 18)) {
            hit.action = TS_SISTER_UI_ACTION_PARAMETER;
            hit.index = parameters[control];
            hit.normalized = (float)(x - left) / 97.0f;
            return hit;
        }
    }
    if (contains(x, y, 10, 330, 124, 18)) {
        hit.action = TS_SISTER_UI_ACTION_PARAMETER;
        hit.index = TS_SISTER_UI_PARAM_SOAK;
        hit.normalized = (float)(x - 10) / 123.0f;
        return hit;
    }
    if (contains(x, y, 140, 330, 124, 18)) {
        hit.action = TS_SISTER_UI_ACTION_PARAMETER;
        hit.index = TS_SISTER_UI_PARAM_BLEED;
        hit.normalized = (float)(x - 140) / 123.0f;
        return hit;
    }
    for (int target = 0; target < TS_SISTER_EFFECT_PROCESSOR_COUNT; ++target) {
        if (contains(x, y, 276 + target * 58, 330, 52, 18)) {
            hit.action = TS_SISTER_UI_ACTION_EFFECT_TARGET;
            hit.index = 1u << target;
            return hit;
        }
    }
    if (contains(x, y, 10, 370, 58, 22)) hit.action = TS_SISTER_UI_ACTION_TAP;
    else if (contains(x, y, 74, 370, 44, 22)) hit.action = TS_SISTER_UI_ACTION_CAPTURE_FORMAT;
    else if (contains(x, y, 124, 370, 100, 22)) hit.action = TS_SISTER_UI_ACTION_DESTINATION;
    else if (contains(x, y, 450, 370, 82, 22)) hit.action = TS_SISTER_UI_ACTION_CAPTURE;
    else if (contains(x, y, 538, 370, 92, 22)) hit.action = TS_SISTER_UI_ACTION_OVERDUB;
    return hit;
}

TsSisterUiHit ts_sister_ui_hit_test(int x, int y)
{
    return ts_sister_ui_hit_test_model(NULL, x, y);
}

int ts_sister_ui_midi_target(TsSisterUiHit hit, char *target,
                             size_t target_size)
{
    const char *name = NULL;
    int result;
    if (target == NULL || target_size == 0u) return 0;
    target[0] = '\0';
    if (hit.action == TS_SISTER_UI_ACTION_PARAMETER ||
        hit.action == TS_SISTER_UI_ACTION_MASTER_OUTPUT) {
        if (hit.index == TS_SISTER_UI_PARAM_MASTER_OUTPUT)
            name = "sister.param.master_output";
        else {
            result = snprintf(target, target_size, "sister.param.%03d",
                              hit.index);
            return result > 0 && (size_t)result < target_size;
        }
    } else if (hit.action == TS_SISTER_UI_ACTION_PRISM_TOGGLE) name = "sister.prism.toggle";
    else if (hit.action == TS_SISTER_UI_ACTION_PRISM_MODE) name = "sister.prism.mode";
    else if (hit.action == TS_SISTER_UI_ACTION_POWER) name = "sister.power";
    else if (hit.action == TS_SISTER_UI_ACTION_ROLL) name = "sister.roll";
    else if (hit.action == TS_SISTER_UI_ACTION_HOLD) name = "sister.hold";
    else if (hit.action == TS_SISTER_UI_ACTION_MONITOR) name = "sister.monitor";
    else if (hit.action == TS_SISTER_UI_ACTION_LIMITER_TOGGLE)
        name = "sister.limiter";
    else if (hit.action >= TS_SISTER_UI_ACTION_SOURCE_TILES &&
             hit.action <= TS_SISTER_UI_ACTION_SOURCE_TRACK) {
        static const char *const sources[6] = {
            "tiles", "fm", "external", "preview", "tapehead", "tracker"
        };
        result = snprintf(target, target_size, "sister.source.%s",
                          sources[hit.action - TS_SISTER_UI_ACTION_SOURCE_TILES]);
        return result > 0 && (size_t)result < target_size;
    } else if (hit.action == TS_SISTER_UI_ACTION_TAPEHEAD_SONG)
        name = "sister.tapehead.song";
    else if (hit.action == TS_SISTER_UI_ACTION_TAPEHEAD_PATTERN)
        name = "sister.tapehead.pattern";
    else if (hit.action == TS_SISTER_UI_ACTION_CAPTURE)
        name = "sister.capture";
    else if (hit.action == TS_SISTER_UI_ACTION_FX_TOGGLE) {
        result = snprintf(target, target_size, "sister.fx.toggle.%d", hit.index);
        return result > 0 && (size_t)result < target_size;
    } else if (hit.action == TS_SISTER_UI_ACTION_FX_SLOT_TOGGLE) {
        result = snprintf(target, target_size, "sister.fx.slot.%d.toggle",
                          hit.index + 1);
        return result > 0 && (size_t)result < target_size;
    } else if (hit.action == TS_SISTER_UI_ACTION_FALLOUT_TOGGLE) {
        result = snprintf(target, target_size, "sister.fallout.toggle.%d",
                          hit.index);
        return result > 0 && (size_t)result < target_size;
    } else if (hit.action == TS_SISTER_UI_ACTION_FALLOUT_RISE_RETRIGGER)
        name = "sister.fallout.rise.retrigger";
    if (name == NULL) return 0;
    result = snprintf(target, target_size, "%s", name);
    return result > 0 && (size_t)result < target_size;
}

/* One resolver for the learn overlay and actual pedalboard click.  Stable
   board/child IDs, not display rows, survive a tab switch or slot reorder. */
int ts_sister_ui_midi_target_model(const TsSisterUiModel *model, TsSisterUiHit hit,
                                   char *target, size_t size)
{
    if(!target || !size)return 0;
    target[0]=0;
    if(!model || model->fx_page!=1)return ts_sister_ui_midi_target(hit,target,size);
    unsigned board=model->board_midi_id;
    int offset=hit.action==TS_SISTER_UI_ACTION_PARAMETER?ts_sister_ui_slot_offset(hit.index):-1;
    int row=-1,field=0,toggle=0;
    if(offset>=0){row=offset/5;field=offset%5;}
    else if(hit.action==TS_SISTER_UI_ACTION_FX_SLOT_TOGGLE){row=hit.index;toggle=1;}
    else if(hit.action==TS_SISTER_UI_ACTION_GRAIN_TIME){row=hit.index;field=510;}
    else if(hit.action==TS_SISTER_UI_ACTION_TRANSIENT_POWER){row=hit.index;field=511;toggle=1;}
    else if(hit.action==TS_SISTER_UI_ACTION_GRAIN_STATE){row=hit.index>>8;field=500+(hit.index&255);toggle=1;}
    if(row>=0) {
        if(row>=model->parameters.fx.slot_count)return 0;
        const TsSisterFxSlotControls *slot=&model->parameters.fx.slot[row];
        if(!slot->id || slot->type==TS_SISTER_FX_EMPTY)return 0;
        if(field>=500 && field<500+TS_GRAIN_STATES) {
            if(slot->type!=TS_SISTER_FX_GRAIN && slot->type!=TS_SISTER_FX_TRANSIENT)return 0;
            const TsGrainStates *states=slot->type==TS_SISTER_FX_TRANSIENT?&slot->transient_states:&slot->grain_states;
            if(!(states->captured&(1u<<(field-500))))return 0; /* recall only; never overwrite a capture */
        }
        int n=snprintf(target,size,"board.%s.%u.%u.%d",toggle?"toggle":"param",board,slot->id,field);
        return n>0 && (size_t)n<size;
    }
    if(board) {
        int n=0;
        if(hit.action==TS_SISTER_UI_ACTION_FX_TOGGLE)
            n=snprintf(target,size,"board.toggle.%u.0.0",board);
        else if(hit.action==TS_SISTER_UI_ACTION_PARAMETER &&
            (hit.index==TS_SISTER_UI_PARAM_FX_TRANSITION || hit.index==TS_SISTER_UI_PARAM_MASTER_FX_TRANSITION))
            n=snprintf(target,size,"board.param.%u.0.%d",board,hit.index==TS_SISTER_UI_PARAM_MASTER_FX_TRANSITION);
        else if(hit.action==TS_SISTER_UI_ACTION_PARAMETER && hit.index==TS_SISTER_UI_PARAM_MASTER_FX_FEEDBACK)
            return 0; /* added boards use the FX Canvas feedback path, not P1 */
        else return ts_sister_ui_midi_target(hit,target,size);
        return n>0 && (size_t)n<size;
    }
    /* Preserve existing P1-wide mappings. */
    return ts_sister_ui_midi_target(hit,target,size);
}

#include "ts_prism_help.inc"

void ts_sister_ui_prism_zoya_tick(TsPrismZoyaVisual *v,uint32_t now,int enabled,int visible)
{
    if(!v)return;
    enabled=!!enabled;
    int was_visible=v->visible;
    int rising=enabled && (!v->initialized || !v->enabled);
    v->initialized=1;v->enabled=enabled;v->visible=enabled && visible;
    /* Hidden/minimized/page-away work never accumulates or queues an intro.
       Returning to an already running Prism shows the settled manifestation. */
    if(!v->visible) {
        v->introducing=0;v->elapsed_ms=TS_PRISM_ZOYA_INTRO_MS;v->last_ms=0;
        if(v->apparition>0)v->apparition_spent=1;
        v->apparition=0;v->coherent_ms=0;return;
    }
    uint32_t stamp=now-now%33u;
    uint32_t delta=was_visible ? stamp-v->last_ms : 0;
    v->last_ms=stamp;
    if(delta>100u)delta=33u;
    v->ambient_ms+=delta;
    if(rising) { v->introducing=1;v->started_ms=now; }
    if(v->introducing) {
        uint32_t elapsed=now-v->started_ms; /* SDL tick rollover is intentional. */
        if(elapsed>=TS_PRISM_ZOYA_INTRO_MS) {
            v->introducing=0;v->elapsed_ms=TS_PRISM_ZOYA_INTRO_MS;
        } else v->elapsed_ms=(elapsed/33u)*33u;
    }
}

void ts_sister_ui_prism_nebula_update(TsSisterUiModel *m,uint32_t now,
                                     int visible,const TsPrismPatch *matrix_pair,float matrix_morph)
{
    TsPrismZoyaVisual *v=&m->prism_zoya;
    uint32_t previous=v->ambient_ms;
    ts_sister_ui_prism_zoya_tick(v,now,m->parameters.prism.enabled,
        visible && m->prism_zoya_pose!=TS_PRISM_ZOYA_POSE_OFF);
    if(!v->visible)return;
    const TsPrismControls *c=&m->parameters.prism;
    TsPrismPatch live;memcpy(&live,c,sizeof(live));
    const TsPrismPatch *a=&live,*b=a;
    float t=0;
    if(matrix_pair) {a=&matrix_pair[0];b=&matrix_pair[1];t=matrix_morph;}
    else if(c->morph_enabled && ts_prism_pair_ready(c)) {
        a=ts_prism_endpoint_patch(c,0);b=ts_prism_endpoint_patch(c,1);
        t=m->routing.prism.valid?m->routing.prism.morph:c->morph;
    }
#define VISUAL(field) v->field=a->field+(b->field-a->field)*t
    VISUAL(spread);VISUAL(drift);VISUAL(focus);VISUAL(body);VISUAL(color);VISUAL(mix);
#undef VISUAL
    v->dry=a->dry_level+(b->dry_level-a->dry_level)*t;
    uint32_t delta=v->ambient_ms-previous;
    int coherent=v->focus>=.995f && v->drift<=.002f && v->spread<=.005f &&
        v->dry<=.005f && v->mix>=.95f && !v->introducing;
    if(!coherent) {
        v->coherent_ms=0;v->apparition_spent=0;
        v->apparition=fmaxf(0,v->apparition-delta/800.f);
    } else if(!v->apparition_spent) {
        v->coherent_ms+=delta;
        float appear=fminf(1,fmaxf(0,(v->coherent_ms-3000.f)/1500.f));
        float depart=fminf(1,fmaxf(0,(v->coherent_ms-6500.f)/1800.f));
        v->apparition=appear*(1-depart);
        if(v->coherent_ms>=8300u){v->apparition=0;v->apparition_spent=1;}
    }
}
