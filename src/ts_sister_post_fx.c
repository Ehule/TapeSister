#include "tapesister/sister_post_fx.h"
#include "tapesister/profile.h"
#include <stdatomic.h>
static atomic_uint_least64_t profile_generation=1;
#include "tapesister/matrix_effect_types.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static float clampf(float value, float minimum, float maximum)
{
    if (!isfinite(value)) return minimum;
    if (value < minimum) return minimum;
    if (value > maximum) return maximum;
    return value;
}

static float approach(float current, float target, float coefficient)
{
    if (!isfinite(current)) current = target;
    return current + (target - current) * coefficient;
}

static TsStereoFrame lerp_frame(TsStereoFrame a, TsStereoFrame b, float t)
{
    TsStereoFrame result = {a.l + (b.l - a.l) * t,
                            a.r + (b.r - a.r) * t};
    return ts_stereo_frame_sanitize_inline(result);
}

static TsStereoFrame effect_mix(TsStereoFrame dry, TsStereoFrame wet,
                                float amount, TsSisterFxMixCache *cache)
{
    TsStereoFrame result;
    float dry_gain;
    float wet_gain;
    amount = clampf(amount, 0.0f, 1.0f);
    if (amount <= 0.0f) return ts_stereo_frame_sanitize_inline(dry);
    if (amount >= 1.0f) return ts_stereo_frame_sanitize_inline(wet);
    if (!cache->valid || cache->amount != amount) {
        cache->amount = amount;
        cache->dry_gain = cosf(amount * (float)(M_PI * 0.5));
        cache->wet_gain = sinf(amount * (float)(M_PI * 0.5));
        cache->valid = 1;
    }
    dry_gain = cache->dry_gain;
    wet_gain = cache->wet_gain;
    result.l = dry.l * dry_gain + wet.l * wet_gain;
    result.r = dry.r * dry_gain + wet.r * wet_gain;
    return ts_stereo_frame_sanitize_inline(result);
}

static float makeup_gain_linear(float decibels)
{
    return powf(10.0f, clampf(decibels, -12.0f, 12.0f) * 0.05f);
}

static TsStereoFrame effect_makeup(TsStereoFrame frame, float gain,
                                   float active)
{
    float multiplier = 1.0f + (gain - 1.0f) * clampf(active, 0.0f, 1.0f);
    frame.l *= multiplier;
    frame.r *= multiplier;
    return ts_stereo_frame_sanitize_inline(frame);
}

/* Reverb is most often used as a surrounding field rather than an insert
   replacement. Keep more of the immediate instrument through the middle of
   the control while still reaching exact dry and exact wet at the ends. */
static TsStereoFrame reverb_effect_mix(TsStereoFrame dry, TsStereoFrame wet,
                                       float amount, TsSisterFxMixCache *cache)
{
    TsStereoFrame result;
    float dry_gain;
    float wet_gain;
    amount = clampf(amount, 0.0f, 1.0f);
    if (amount <= 0.0f) return ts_stereo_frame_sanitize_inline(dry);
    if (amount >= 1.0f) return ts_stereo_frame_sanitize_inline(wet);
    if (!cache->valid || cache->amount != amount) {
        cache->amount = amount;
        cache->dry_gain = cosf(amount * amount * (float)(M_PI * 0.5));
        cache->wet_gain = sinf(amount * (float)(M_PI * 0.5));
        cache->valid = 1;
    }
    dry_gain = cache->dry_gain;
    wet_gain = cache->wet_gain;
    result.l = dry.l * dry_gain + wet.l * wet_gain;
    result.r = dry.r * dry_gain + wet.r * wet_gain;
    return ts_stereo_frame_sanitize_inline(result);
}

/* Track only the explicit dry path through the existing serial slot chain.
   The shared send removes that path once, after all slots. This preserves
   each slot's MIX, gain, morph and tail with one pass through its DSP. */
static TsStereoFrame slot_mix(TsStereoFrame input,TsStereoFrame wet,float amount,
    TsSisterFxMixCache *cache,float gain,float active,int reverb,float *direct)
{
    TsStereoFrame out=reverb?reverb_effect_mix(input,wet,amount,cache):effect_mix(input,wet,amount,cache);
    float dry=amount<=0?1:amount>=1?0:cache->dry_gain;
    *direct=dry*(1+(gain-1)*clampf(active,0,1));
    return effect_makeup(out,gain,active);
}

static void ramp_start(TsSisterFxRamp *ramp, float target, uint32_t frames)
{
    if (ramp == NULL) return;
    if (frames == 0u) frames = 1u;
    ramp->target = clampf(target, 0.0f, 1.0f);
    ramp->step = (ramp->target - ramp->current) / (float)frames;
    ramp->remaining = frames;
    ramp->total = frames;
}

static void ramp_reset(TsSisterFxRamp *ramp, float value)
{
    if (ramp == NULL) return;
    ramp->current = ramp->target = clampf(value, 0.0f, 1.0f);
    ramp->step = 0.0f;
    ramp->remaining = 0u;
    ramp->total = 0u;
}

static void ramp_retime(TsSisterFxRamp *ramp, uint32_t frames)
{
    uint64_t scaled;
    uint32_t remaining;
    if (ramp == NULL || ramp->remaining == 0u || ramp->total == 0u) return;
    if (frames == 0u) frames = 1u;
    /* Preserve the completed fraction while changing the clock beneath the
       fade. A 25%-complete hour fade changed to one minute therefore has
       45 seconds left, rather than restarting or ignoring the wheel edit. */
    scaled = (uint64_t)frames * (uint64_t)ramp->remaining;
    remaining = (uint32_t)((scaled + ramp->total - 1u) / ramp->total);
    if (remaining == 0u) remaining = 1u;
    ramp->remaining = remaining;
    ramp->total = frames;
    ramp->step = (ramp->target - ramp->current) / (float)remaining;
}

static void ramp_advance(TsSisterFxRamp *ramp)
{
    if (ramp == NULL || ramp->remaining == 0u) return;
    ramp->current += ramp->step;
    if (--ramp->remaining == 0u) ramp->current = ramp->target;
    ramp->current = clampf(ramp->current, 0.0f, 1.0f);
}

static void read_handoff_begin(TsSisterFxReadHandoff *handoff,
                               uint32_t frames)
{
    if (handoff == NULL || !handoff->initialized) return;
    if (frames == 0u) frames = 1u;
    handoff->from = handoff->previous;
    handoff->total = frames;
    handoff->remaining = frames;
}

static TsStereoFrame read_handoff_apply(TsSisterFxReadHandoff *handoff,
                                        TsStereoFrame current)
{
    TsStereoFrame result = current;
    if (handoff == NULL) return result;
    if (handoff->remaining > 0u && handoff->total > 0u) {
        float amount = 1.0f - (float)handoff->remaining /
                                  (float)handoff->total;
        result = lerp_frame(handoff->from, current, amount);
        --handoff->remaining;
    }
    handoff->previous = result;
    handoff->initialized = 1;
    return result;
}

static float soft_clip(float value)
{
    if (!isfinite(value)) return 0.0f;
    value = value / (1.0f + fabsf(value));
    return fabsf(value) < 1.0e-20f ? 0.0f : value;
}

static float reverb_saturate(float value)
{
    if (!isfinite(value)) return 0.0f;
    value = clampf(value, -3.0f, 3.0f);
    value = tanhf(value);
    return fabsf(value) < 1.0e-20f ? 0.0f : value;
}

static float tape_saturate(float value)
{
    float magnitude;
    float conditioned;
    if (!isfinite(value)) return 0.0f;
    magnitude = fabsf(value);
    if (magnitude <= 0.65f)
        return magnitude < 1.0e-20f ? 0.0f : value;
    conditioned = 0.65f + tanhf((magnitude - 0.65f) * 1.7f) / 1.7f;
    return value < 0.0f ? -conditioned : conditioned;
}

static float flush_tiny(float value)
{
    if (!isfinite(value) || fabsf(value) < 1.0e-20f) return 0.0f;
    return value;
}

static float feedback_condition(float value)
{
    float magnitude;
    float conditioned;
    if (!isfinite(value)) return 0.0f;
    magnitude = fabsf(value);
    if (magnitude <= 0.9f) return flush_tiny(value);
    conditioned = 0.9f + 0.1f * (magnitude - 0.9f) /
                              (0.1f + magnitude - 0.9f);
    return value < 0.0f ? -conditioned : conditioned;
}

const char *ts_sister_reverb_type_name(TsSisterReverbType type)
{
    switch (type) {
    case TS_SISTER_REVERB_PLATE: return "PLATE";
    case TS_SISTER_REVERB_SPRING: return "SPRING";
    case TS_SISTER_REVERB_CATHEDRAL: return "CATHEDRAL";
    default: return "HALL";
    }
}

const char *ts_sister_fx_type_name(TsSisterFxType type)
{
    switch (type) {
    case TS_SISTER_FX_REVERB: return "REVERB";
    case TS_SISTER_FX_DELAY: return "DELAY";
    case TS_SISTER_FX_DISTORTION: return "DISTORTION";
    case TS_SISTER_FX_GRAIN: return "GRAIN";
    case TS_SISTER_FX_TRANSIENT: return "TRANSIENT";
    case TS_SISTER_FX_FILTER: return "FILTER";
    case TS_SISTER_FX_DISPERSION: return "DISPERSE";
    case TS_SISTER_FX_RESONATOR: return "RESONATOR";
    case TS_SISTER_FX_SUNVOX: return "SUNVOX";
    case TS_SISTER_FX_EQ: return "EQ";
    case TS_SISTER_FX_FERRITE: return "FERRITE";
    case TS_SISTER_FX_AUTOPAN: return "AUTO PAN";
    default: return "EMPTY";
    }
}

uint8_t ts_sister_fx_placement_sanitize(uint8_t placement)
{
    placement &= TS_SISTER_FX_PLACE_ALL;
    if ((placement & TS_SISTER_FX_PLACE_PRE) != 0u)
        return TS_SISTER_FX_PLACE_PRE;
    if ((placement & TS_SISTER_FX_PLACE_POST) != 0u)
        return TS_SISTER_FX_PLACE_POST;
    placement &= TS_SISTER_FX_PLACE_HEADS;
    return placement != 0u ? placement : TS_SISTER_FX_PLACE_POST;
}

static TsSisterFxSlotControls slot_controls(
    TsSisterFxType type, int enabled, uint8_t placement, float gain,
    float a, float b, float c, float mix)
{
    TsSisterFxSlotControls slot = {0};
    slot.type = type;
    slot.enabled = enabled != 0;
    slot.placement = ts_sister_fx_placement_sanitize(placement);
    slot.gain_db = gain;
    slot.parameter_a = a;
    slot.parameter_b = b;
    slot.parameter_c = c;
    slot.mix = mix;
    ts_character_filter_default(&slot.filter);
    ts_autopan_settings_default(&slot.autopan);
    ts_master_eq_default(&slot.eq);slot.eq.enabled=1;
    ts_ferrite_default(&slot.ferrite);
    return slot;
}

static uint8_t legacy_targets_to_placement(uint8_t targets)
{
    targets = ts_sister_effect_targets_sanitize(targets);
    if ((targets & TS_SISTER_EFFECT_TARGET_MIX) != 0u)
        return TS_SISTER_FX_PLACE_POST;
    return (uint8_t)((targets & TS_SISTER_EFFECT_TARGET_HEADS) << 1u);
}

int ts_sister_fx_slot_count(int count)
{
    return count < TS_SISTER_FX_SLOT_MIN ? TS_SISTER_FX_SLOT_MIN :
           count > TS_SISTER_FX_SLOT_COUNT ? TS_SISTER_FX_SLOT_COUNT : count;
}

TsSisterFxSlotControls ts_sister_fx_empty_slot(void)
{
    return slot_controls(TS_SISTER_FX_EMPTY, 1, TS_SISTER_FX_PLACE_POST,
                         0, .5f, .5f, .5f, 1);
}

void ts_sister_fx_controls_migrate_legacy(TsSisterFxControls *controls)
{
    if (controls == NULL) return;
    uint32_t ids[TS_SISTER_FX_SLOT_COUNT];
    for(int i=0;i<TS_SISTER_FX_SLOT_COUNT;++i)ids[i]=controls->slot[i].id;
    controls->slot[0] = slot_controls(TS_SISTER_FX_DISTORTION,
        controls->distortion_enabled,
        legacy_targets_to_placement(controls->distortion_targets),
        controls->distortion_gain_db, controls->distortion_drive,
        controls->distortion_tone, 0.5f, controls->distortion_mix);
    controls->slot[1] = slot_controls(TS_SISTER_FX_GRAIN,
        controls->grain_enabled,
        legacy_targets_to_placement(controls->grain_targets),
        controls->grain_gain_db, controls->grain_size,
        controls->grain_density, controls->grain_pitch, controls->grain_mix);
    controls->slot[2] = slot_controls(TS_SISTER_FX_DELAY,
        controls->delay_enabled,
        legacy_targets_to_placement(controls->delay_targets),
        controls->delay_gain_db, controls->delay_time,
        controls->delay_feedback, 0.5f, controls->delay_mix);
    controls->slot[3] = slot_controls(TS_SISTER_FX_REVERB,
        controls->reverb_enabled,
        legacy_targets_to_placement(controls->reverb_targets),
        controls->reverb_gain_db, controls->reverb_size,
        controls->reverb_decay, 0.5f, controls->reverb_mix);
    controls->slot_count = 5; /* Legacy four-effect board plus its original empty row. */
    for (int i = 4; i < TS_SISTER_FX_SLOT_COUNT; ++i)
        controls->slot[i] = ts_sister_fx_empty_slot();
    for(int i=0;i<TS_SISTER_FX_SLOT_COUNT;++i)controls->slot[i].id=ids[i];
}

float ts_sister_reverb_legacy_size(TsSisterReverbType type)
{
    switch (type) {
    case TS_SISTER_REVERB_PLATE: return 0.34f;
    case TS_SISTER_REVERB_SPRING: return 0.22f;
    case TS_SISTER_REVERB_CATHEDRAL: return 0.82f;
    default: return 0.52f;
    }
}

void ts_sister_fx_controls_default(TsSisterFxControls *controls)
{
    if (controls == NULL) return;
    memset(controls, 0, sizeof(*controls));
    controls->enabled = 1;
    controls->reverb_enabled = 1;
    controls->delay_enabled = 1;
    controls->distortion_enabled = 1;
    controls->grain_enabled = 1;
    controls->transition = ts_sister_fx_transition_normalized(10.0f);
    controls->master_transition = controls->transition;
    controls->reverb_type = TS_SISTER_REVERB_HALL;
    controls->reverb_size = 0.58f;
    controls->reverb_decay = 0.42f;
    controls->reverb_targets = TS_SISTER_EFFECT_TARGET_MIX;
    controls->delay_time = 0.38f;
    controls->delay_feedback = 0.32f;
    controls->delay_targets = TS_SISTER_EFFECT_TARGET_MIX;
    controls->distortion_drive = 0.25f;
    controls->distortion_tone = 0.55f;
    controls->distortion_targets = TS_SISTER_EFFECT_TARGET_MIX;
    controls->grain_size = 0.46f;
    controls->grain_density = 0.42f;
    controls->grain_pitch = 0.50f;
    controls->grain_targets = TS_SISTER_EFFECT_TARGET_MIX;
    ts_sister_fx_controls_migrate_legacy(controls);
    controls->slot_count = TS_SISTER_FX_SLOT_DEFAULT;
    ts_sister_fallout_controls_default(&controls->fallout);
    ts_sister_fx_identify(controls);
}

void ts_grain_state_capture(TsSisterFxSlotControls *slot,int index)
{
    if(!slot || (slot->type!=TS_SISTER_FX_GRAIN && slot->type!=TS_SISTER_FX_TRANSIENT) || index<0 || index>=TS_GRAIN_STATES)return;
    TsGrainStates *bank=slot->type==TS_SISTER_FX_TRANSIENT?&slot->transient_states:&slot->grain_states;
    bank->value[index][0]=slot->parameter_a;bank->value[index][1]=slot->parameter_b;bank->value[index][2]=slot->parameter_c;
    bank->power[index]=slot->type==TS_SISTER_FX_TRANSIENT?slot->transient_power:0;
    bank->captured|=(uint8_t)(1u<<index);bank->selected=(uint8_t)(index+1);bank->editing=0;
}
int ts_grain_state_recall(TsSisterFxSlotControls *slot,int index,int editing)
{
    if(!slot || (slot->type!=TS_SISTER_FX_GRAIN && slot->type!=TS_SISTER_FX_TRANSIENT) || index<0 || index>=TS_GRAIN_STATES)return 0;
    TsGrainStates *bank=slot->type==TS_SISTER_FX_TRANSIENT?&slot->transient_states:&slot->grain_states;
    bank->selected=(uint8_t)(index+1);bank->editing=editing!=0;
    if(!(bank->captured&(1u<<index)))return 0;
    slot->parameter_a=bank->value[index][0];slot->parameter_b=bank->value[index][1];slot->parameter_c=bank->value[index][2];
    if(slot->type==TS_SISTER_FX_TRANSIENT)slot->transient_power=bank->power[index];
    if(!++bank->recall_serial)++bank->recall_serial;
    return 1;
}
int ts_grain_state_changed(const TsSisterFxSlotControls *slot)
{
    if(!slot)return 0;
    const TsGrainStates *bank=slot->type==TS_SISTER_FX_TRANSIENT?&slot->transient_states:&slot->grain_states;
    if(!bank->selected || bank->selected>TS_GRAIN_STATES || !(bank->captured&(1u<<(bank->selected-1))))return 0;
    const float *v=bank->value[bank->selected-1];
    return fabsf(v[0]-slot->parameter_a)>1e-6f || fabsf(v[1]-slot->parameter_b)>1e-6f || fabsf(v[2]-slot->parameter_c)>1e-6f ||
        (slot->type==TS_SISTER_FX_TRANSIENT && bank->power[bank->selected-1]!=slot->transient_power);
}

int ts_transient_states_valid(uint8_t power,const TsGrainStates *bank)
{
    if(power>3 || bank->captured>31 || bank->selected>TS_GRAIN_STATES ||
       !isfinite(bank->seconds) || bank->seconds<0 || bank->seconds>600)return 0;
    for(int i=0;i<TS_GRAIN_STATES;++i) {
        if(bank->power[i]>3)return 0;
        for(int p=0;p<3;++p)if(!isfinite(bank->value[i][p]) || bank->value[i][p]<0 || bank->value[i][p]>1)return 0;
    }
    return 1;
}
/* A compact optional record shared by project, preset and Matrix writers.
   Live edit flags and recall command serials deliberately do not persist. */
int ts_transient_states_write(FILE *file,const char *key,uint8_t power,const TsGrainStates *bank)
{
    if(!ts_transient_states_valid(power,bank))return 0;
    if(!power && !bank->captured && !bank->selected && !bank->seconds)return 1;
    if(fprintf(file,"%s=%u,%u,%u,%.9g",key,(unsigned)power,(unsigned)bank->captured,(unsigned)bank->selected,bank->seconds)<0)return 0;
    for(int i=0;i<TS_GRAIN_STATES;++i)
        if(fprintf(file,",%.9g,%.9g,%.9g,%u",bank->value[i][0],bank->value[i][1],bank->value[i][2],(unsigned)bank->power[i])<0)return 0;
    return fputc('\n',file)!=EOF;
}
int ts_transient_states_read(const char *text,uint8_t *power,TsGrainStates *bank)
{
    double value[4+TS_GRAIN_STATES*4];
    for(int i=0;i<4+TS_GRAIN_STATES*4;++i) {
        char *end;value[i]=strtod(text,&end);
        if(end==text || !isfinite(value[i]) || (i<23?*end!=',':*end!=0))return 0;
        text=end+(i<23);
    }
    const int integer_index[]={0,1,2,7,11,15,19,23};
    for(unsigned i=0;i<sizeof(integer_index)/sizeof(*integer_index);++i) {
        double v=value[integer_index[i]],maximum=i==1?31:i==2?TS_GRAIN_STATES:3;
        if(v<0 || v>maximum || floor(v)!=v)return 0;
    }
    TsGrainStates next={0};
    next.captured=(uint8_t)value[1];next.selected=(uint8_t)value[2];
    if(value[3]<0 || value[3]>600)return 0;
    next.seconds=(float)value[3];
    for(int i=0;i<TS_GRAIN_STATES;++i) {
        for(int p=0;p<3;++p) {
            double v=value[4+i*4+p];if(v<0 || v>1)return 0;
            next.value[i][p]=(float)v;
        }
        next.power[i]=(uint8_t)value[7+i*4];
    }
    *power=(uint8_t)value[0];*bank=next;return 1;
}

void ts_sister_fx_identify(TsSisterFxControls *c)
{
    if(!c->next_slot_id)c->next_slot_id=1;
    for(int i=0;i<TS_SISTER_FX_SLOT_COUNT;++i)if(c->slot[i].id>=c->next_slot_id && c->slot[i].id<INT32_MAX)c->next_slot_id=c->slot[i].id+1;
    for(int i=0;i<c->slot_count;++i)if(!c->slot[i].id && c->next_slot_id<INT32_MAX)c->slot[i].id=c->next_slot_id++;
}

void ts_sister_fx_controls_sanitize(TsSisterFxControls *controls)
{
    if (controls == NULL) return;
    controls->slot_count = ts_sister_fx_slot_count(controls->slot_count);
    controls->enabled = controls->enabled != 0;
    controls->reverb_enabled = controls->reverb_enabled != 0;
    controls->delay_enabled = controls->delay_enabled != 0;
    controls->distortion_enabled = controls->distortion_enabled != 0;
    controls->grain_enabled = controls->grain_enabled != 0;
    controls->transition = clampf(controls->transition, 0.0f, 1.0f);
    controls->master_transition = clampf(
        controls->master_transition, 0.0f, 1.0f);
    if (controls->reverb_type < TS_SISTER_REVERB_HALL ||
        controls->reverb_type >= TS_SISTER_REVERB_TYPE_COUNT)
        controls->reverb_type = TS_SISTER_REVERB_HALL;
    controls->reverb_size = clampf(controls->reverb_size, 0.0f, 1.0f);
    controls->reverb_mix = clampf(controls->reverb_mix, 0.0f, 1.0f);
    controls->reverb_decay = clampf(controls->reverb_decay, 0.0f, 1.0f);
    controls->reverb_gain_db = clampf(controls->reverb_gain_db, -12.0f, 12.0f);
    controls->reverb_targets = ts_sister_effect_targets_sanitize(
        controls->reverb_targets);
    controls->delay_time = clampf(controls->delay_time, 0.0f, 1.0f);
    controls->delay_feedback = clampf(controls->delay_feedback, 0.0f, 1.0f);
    controls->delay_mix = clampf(controls->delay_mix, 0.0f, 1.0f);
    controls->delay_gain_db = clampf(controls->delay_gain_db, -12.0f, 12.0f);
    controls->delay_targets = ts_sister_effect_targets_sanitize(
        controls->delay_targets);
    controls->distortion_drive = clampf(controls->distortion_drive, 0.0f, 1.0f);
    controls->distortion_tone = clampf(controls->distortion_tone, 0.0f, 1.0f);
    controls->distortion_mix = clampf(controls->distortion_mix, 0.0f, 1.0f);
    controls->distortion_gain_db = clampf(
        controls->distortion_gain_db, -12.0f, 12.0f);
    controls->distortion_targets = ts_sister_effect_targets_sanitize(
        controls->distortion_targets);
    controls->grain_size = clampf(controls->grain_size, 0.0f, 1.0f);
    controls->grain_density = clampf(controls->grain_density, 0.0f, 1.0f);
    controls->grain_pitch = clampf(controls->grain_pitch, 0.0f, 1.0f);
    controls->grain_mix = clampf(controls->grain_mix, 0.0f, 1.0f);
    controls->grain_gain_db = clampf(controls->grain_gain_db, -12.0f, 12.0f);
    controls->grain_targets = ts_sister_effect_targets_sanitize(
        controls->grain_targets);
    controls->master_feedback = clampf(controls->master_feedback, 0.0f, 1.0f);
    for (size_t i = 0u; i < TS_SISTER_FX_SLOT_COUNT; ++i) {
        TsSisterFxSlotControls *slot = &controls->slot[i];
        if ((int)i >= controls->slot_count) *slot = ts_sister_fx_empty_slot();
        slot->parameter_locks &= 31u;
        if(slot->type==TS_SISTER_FX_FERRITE && !ts_ferrite_valid(&slot->ferrite))ts_ferrite_default(&slot->ferrite);
        if(slot->type==TS_SISTER_FX_EQ && !ts_eq_curve_valid(&slot->eq)){ts_master_eq_default(&slot->eq);slot->eq.enabled=1;}
        if(slot->type==TS_SISTER_FX_AUTOPAN && !ts_autopan_settings_valid(&slot->autopan))ts_autopan_settings_default(&slot->autopan);
        ts_character_filter_sanitize(&slot->filter);
        TsGrainStates *bank=&slot->grain_states;
        bank->captured&=31u;if(bank->selected>TS_GRAIN_STATES)bank->selected=0;
        bank->editing=bank->editing!=0;
        bank->seconds=isfinite(bank->seconds)?clampf(bank->seconds,0,600):0;
        for(int state=0;state<TS_GRAIN_STATES;++state)for(int p=0;p<3;++p)
            bank->value[state][p]=isfinite(bank->value[state][p])?clampf(bank->value[state][p],0,1):.5f;
        slot->transient_power=slot->transient_power>3?3:slot->transient_power;
        bank=&slot->transient_states;
        bank->captured&=31u;if(bank->selected>TS_GRAIN_STATES)bank->selected=0;
        bank->editing=bank->editing!=0;
        bank->seconds=isfinite(bank->seconds)?clampf(bank->seconds,0,600):0;
        for(int state=0;state<TS_GRAIN_STATES;++state) {
            bank->power[state]=bank->power[state]>3?3:bank->power[state];
            for(int p=0;p<3;++p)bank->value[state][p]=isfinite(bank->value[state][p])?clampf(bank->value[state][p],0,1):.5f;
        }
        if (slot->type < TS_SISTER_FX_EMPTY ||
            slot->type >= TS_SISTER_FX_TYPE_COUNT)
            slot->type = TS_SISTER_FX_EMPTY;
        slot->enabled = slot->enabled != 0;
        slot->placement = ts_sister_fx_placement_sanitize(slot->placement);
        slot->gain_db = clampf(slot->gain_db, -12.0f, 12.0f);
        slot->parameter_a = clampf(slot->parameter_a, 0.0f, 1.0f);
        slot->parameter_b = clampf(slot->parameter_b, 0.0f, 1.0f);
        slot->parameter_c = clampf(slot->parameter_c, 0.0f, 1.0f);
        slot->mix = clampf(slot->mix, 0.0f, 1.0f);
    }
    ts_sister_fallout_controls_sanitize(&controls->fallout);
    ts_sister_fx_identify(controls);
}

float ts_sister_fx_transition_ms(float normalized)
{
    normalized = clampf(normalized, 0.0f, 1.0f);
    return 10.0f * powf(360000.0f, normalized);
}

float ts_sister_fx_transition_normalized(float milliseconds)
{
    milliseconds = clampf(milliseconds, 10.0f, 3600000.0f);
    return logf(milliseconds / 10.0f) / logf(360000.0f);
}

float ts_sister_delay_time_ms(float normalized)
{
    /* 8 ms to 2000 ms, logarithmic. */
    normalized = clampf(normalized, 0.0f, 1.0f);
    return 8.0f * powf(250.0f, normalized);
}

float ts_sister_reverb_size_scale(float normalized)
{
    float extreme;
    normalized = clampf(normalized, 0.0f, 1.0f);
    /* Preserve the original close-room-through-deep-field sweep across most
       of the control, then open the final quarter into a second, deliberately
       extreme region.  The top is twice the former maximum physical scale. */
    extreme = normalized * normalized * normalized;
    extreme *= extreme;
    return 0.55f + normalized * 1.20f + extreme * 1.75f;
}

float ts_sister_reverb_decay_seconds(float normalized)
{
    float extreme;
    normalized = clampf(normalized, 0.0f, 1.0f);
    /* A single continuous space: close room through an hour-scale musical
       horizon without a discontinuity between named algorithms. */
    extreme = normalized * normalized * normalized;
    extreme *= extreme;
    return 0.35f * powf(60.0f / 0.35f, normalized) * powf(2.0f, extreme);
}

float ts_sister_grain_size_ms(float normalized)
{
    /* Percussive dust through long, overlapping atmospheric fragments. */
    return 8.0f * powf(125.0f, clampf(normalized, 0.0f, 1.0f));
}

float ts_sister_grain_density_hz(float normalized)
{
    /* One event every four seconds through a continuous short-grain cloud. */
    return 0.25f * powf(480.0f, clampf(normalized, 0.0f, 1.0f));
}

float ts_sister_grain_pitch_semitones(float normalized)
{
    return -24.0f + 48.0f * clampf(normalized, 0.0f, 1.0f);
}

/* Ring positions are already bounded. Advancing one frame cannot require
   division; keep this exact for non-power-of-two capacities as well. */
static size_t ring_next(size_t at,size_t capacity)
{return at+1u<capacity?at+1u:0u;}

static float delay_read(const float *data, size_t capacity, size_t write,
                        float delay_frames, size_t channel)
{
    double position;
    size_t i0, i1;
    float fraction;
    if (data == NULL || capacity < 2u) return 0.0f;
    delay_frames = clampf(delay_frames, 1.0f, (float)(capacity - 1u));
    position = (double)write - (double)delay_frames;
    while (position < 0.0) position += (double)capacity;
    while (position >= (double)capacity) position -= (double)capacity;
    i0 = (size_t)position; /* Wrapped position is nonnegative. */
    i1 = ring_next(i0,capacity);
    fraction = (float)(position - (double)i0);
    return data[i0 * 2u + channel] +
        (data[i1 * 2u + channel] - data[i0 * 2u + channel]) * fraction;
}

static float reverb_delay_ms(float size, size_t line)
{
    static const float base[TS_SISTER_REVERB_LINES] = {
        17.3f, 23.7f, 31.1f, 41.9f, 53.3f, 67.7f, 82.1f, 101.3f
    };
    float scale;
    if (line >= TS_SISTER_REVERB_LINES) line = 0u;
    size = clampf(size, 0.0f, 1.0f);
    scale = ts_sister_reverb_size_scale(size);
    return base[line] * scale;
}

static int reverb_init(TsSisterReverbState *state, uint32_t rate)
{
    size_t line;
    memset(state, 0, sizeof(*state));
    state->sample_rate = rate;
    state->size_current = 0.58f;
    state->size_target = 0.58f;
    state->decay_current = 0.42f;
    state->gain_current = state->gain_target = 1.0f;
    for (line = 0u; line < TS_SISTER_REVERB_LINES; ++line) {
        size_t capacity = (size_t)ceil((reverb_delay_ms(
            1.0f, line) + 5.0f) * 0.001f * rate) + 2u;
        state->line[line].data = calloc(capacity * 2u, sizeof(float));
        if (state->line[line].data == NULL) return 0;
        state->line[line].capacity_frames = capacity;
        state->line[line].new_delay_frames =
            reverb_delay_ms(state->size_current, line) * 0.001f * rate;
        state->line[line].old_delay_frames = state->line[line].new_delay_frames;
        {
            float phase = (float)line * 0.731f;
            float step = (float)(2.0 * M_PI) *
                (0.037f + 0.011f * (float)line) / rate;
            state->modulation_sin[line] = sinf(phase);
            state->modulation_cos[line] = cosf(phase);
            state->modulation_step_sin[line] = sinf(step);
            state->modulation_step_cos[line] = cosf(step);
        }
    }
    return 1;
}

static void reverb_free(TsSisterReverbState *state)
{
    if (state == NULL) return;
    for (size_t line = 0u; line < TS_SISTER_REVERB_LINES; ++line)
        free(state->line[line].data);
    memset(state, 0, sizeof(*state));
}

static const float sister_delay_tap_cutoff[TS_SISTER_DELAY_TAPS] = {
    1800.0f, 2800.0f, 4500.0f, 8500.0f
};

static int delay_init_state(TsSisterDelayState *state, uint32_t rate)
{
    size_t capacity = (size_t)ceil(2.01 * (double)rate) + 2u;
    memset(state, 0, sizeof(*state));
    state->data = calloc(capacity * 2u, sizeof(float));
    if (state->data == NULL) return 0;
    state->capacity_frames = capacity;
    state->delay_current = ts_sister_delay_time_ms(0.38f) * 0.001f * rate;
    state->delay_target = state->delay_current;
    state->feedback_current = 0.32f;
    state->gain_current = state->gain_target = 1.0f;
    state->follow_coefficient = 1.0f - expf(
        -1.0f / (0.035f * (float)rate));
    for (size_t tap = 0u; tap < TS_SISTER_DELAY_TAPS; ++tap)
        state->tap_alpha[tap] = 1.0f - expf(-(float)(2.0 * M_PI) *
            sister_delay_tap_cutoff[tap] / (float)rate);
    state->feedback_alpha_bright = 1.0f - expf(
        -(float)(2.0 * M_PI) * 5600.0f / (float)rate);
    state->feedback_alpha_dark = 1.0f - expf(
        -(float)(2.0 * M_PI) * 3200.0f / (float)rate);
    state->wow_cos = 1.0f;
    state->flutter_sin = sinf(1.917f);
    state->flutter_cos = cosf(1.917f);
    {
        float wow_step = (float)(2.0 * M_PI) * 0.23f / rate;
        float flutter_step = (float)(2.0 * M_PI) * 3.73f / rate;
        state->wow_step_sin = sinf(wow_step);
        state->wow_step_cos = cosf(wow_step);
        state->flutter_step_sin = sinf(flutter_step);
        state->flutter_step_cos = cosf(flutter_step);
    }
    return 1;
}

static int grain_init_state(TsSisterGrainState *state, uint32_t rate,
                            uint32_t seed)
{
    size_t capacity = (size_t)ceil(5.1 * (double)rate) + 2u;
    memset(state, 0, sizeof(*state));
    state->data = calloc(capacity * 2u, sizeof(float));
    if (state->data == NULL) return 0;
    state->capacity_frames = capacity;
    state->sample_rate = rate;
    state->random_state = seed != 0u ? seed : UINT32_C(0x7f4a7c15);
    state->spawn_threshold = 1.0;
    state->size_current = 0.46f;
    state->density_current = state->density_cached = 0.42f;
    state->density_hz_current = state->density_hz_target =
        ts_sister_grain_density_hz(0.42f);
    state->pitch_current = 0.50f;
    state->gain_current = state->gain_target = 1.0f;
    return 1;
}

static uint32_t grain_random(TsSisterGrainState *state)
{
    uint32_t value = state->random_state;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    state->random_state = value != 0u ? value : UINT32_C(0x7f4a7c15);
    return state->random_state;
}

static float grain_random_unit(TsSisterGrainState *state)
{
    return (float)(grain_random(state) >> 8) * (1.0f / 16777216.0f);
}

static float grain_read(const TsSisterGrainState *state, double position,
                        size_t channel)
{
    size_t i0, i1;
    float fraction;
    if (state->data == NULL || state->capacity_frames < 2u) return 0.0f;
    while (position < 0.0) position += (double)state->capacity_frames;
    while (position >= (double)state->capacity_frames)
        position -= (double)state->capacity_frames;
    i0 = (size_t)position;
    i1 = ring_next(i0,state->capacity_frames);
    fraction = (float)(position - (double)i0);
    return state->data[i0 * 2u + channel] +
        (state->data[i1 * 2u + channel] -
         state->data[i0 * 2u + channel]) * fraction;
}

static void grain_spawn(TsSisterGrainState *state)
{
    TsSisterGrainVoice *voice = NULL;
    uint32_t total;
    double step;
    double travel;
    double lookback;
    float pan;
    for (size_t i = 0u; i < TS_SISTER_GRAIN_VOICES; ++i)
        if (!state->voice[i].active) {
            voice = &state->voice[i];
            break;
        }
    if (voice == NULL) return;
    total = (uint32_t)fmaxf(8.0f, ts_sister_grain_size_ms(
        state->size_current) * 0.001f * state->sample_rate);
    step = pow(2.0, (double)ts_sister_grain_pitch_semitones(
        state->pitch_current) / 12.0);
    travel = ((double)total + 2.0) * step;
    if ((double)state->history_frames <= travel + 3.0) return;
    lookback = travel + (double)total *
        (0.35 + 1.25 * (double)grain_random_unit(state));
    if (lookback > (double)state->history_frames - 2.0)
        lookback = (double)state->history_frames - 2.0;
    if (lookback > (double)state->capacity_frames - 2.0)
        lookback = (double)state->capacity_frames - 2.0;
    pan = -0.75f + grain_random_unit(state) * 1.50f;
    memset(voice, 0, sizeof(*voice));
    voice->read_position = (double)state->write_index - lookback;
    while (voice->read_position < 0.0)
        voice->read_position += (double)state->capacity_frames;
    voice->read_step = step;
    voice->total = total;
    voice->pan_l = sqrtf(1.0f - pan);
    voice->pan_r = sqrtf(1.0f + pan);
    voice->active = 1;
}

void ts_sister_post_fx_free(TsSisterPostFxEngine *engine)
{
    if (engine == NULL) return;
    ts_sister_sunvox_free(engine);
    for (size_t slot = 0u; slot < TS_SISTER_FX_SLOT_COUNT; ++slot)
        for (size_t location = 0u;
             location < TS_SISTER_FX_LOCATION_COUNT; ++location) {
            reverb_free(&engine->reverb[slot][location]);
            free(engine->delay[slot][location].data);
            free(engine->grain[slot][location].data);
            ts_resonator_free(&engine->resonator[slot][location]);
        }
    memset(engine, 0, sizeof(*engine));
}

int ts_sister_post_fx_init(TsSisterPostFxEngine *engine,
                           uint32_t sample_rate)
{
    TsSisterPostFxEngine next;
    if (engine == NULL || sample_rate < 1000u || sample_rate > 384000u)
        return 0;
    memset(&next, 0, sizeof(next));
    next.profile_generation=atomic_fetch_add(&profile_generation,1);
    next.sample_rate = sample_rate;next.timing.sample_rate=sample_rate;
    next.timing.smooth_12ms = 1.0f - expf(-1.0f / (12.0f * 0.001f * (float)sample_rate));
    next.timing.smooth_18ms = 1.0f - expf(-1.0f / (18.0f * 0.001f * (float)sample_rate));
    next.timing.smooth_20ms = 1.0f - expf(-1.0f / (20.0f * 0.001f * (float)sample_rate));
    next.timing.smooth_24ms = 1.0f - expf(-1.0f / (24.0f * 0.001f * (float)sample_rate));
    next.timing.smooth_30ms = 1.0f - expf(-1.0f / (30.0f * 0.001f * (float)sample_rate));
    next.timing.smooth_35ms = 1.0f - expf(-1.0f / (35.0f * 0.001f * (float)sample_rate));
    next.timing.smooth_55ms = 1.0f - expf(-1.0f / (55.0f * 0.001f * (float)sample_rate));
    ts_sister_fx_controls_default(&next.controls);
    next.transition_frames = (uint32_t)fmaxf(1.0f,
        ts_sister_fx_transition_ms(next.controls.transition) * (float)sample_rate / 1000.0f);
    next.master_engage.current = next.master_engage.target = 1.0f;
    for (size_t slot = 0u; slot < TS_SISTER_FX_SLOT_COUNT; ++slot) {
        next.slot[slot].active = next.controls.slot[slot];
        next.processor_id[slot]=next.controls.slot[slot].id;
        ramp_reset(&next.slot[slot].engage,
                   next.controls.slot[slot].enabled ? 1.0f : 0.0f);
        ramp_reset(&next.slot[slot].morph, 0.0f);
        for (size_t location = 0u;
             location < TS_SISTER_FX_LOCATION_COUNT; ++location) {
            uint32_t seed = UINT32_C(0x9e3779b9) ^
                (uint32_t)(slot + 1u) * UINT32_C(0x85ebca6b) ^
                (uint32_t)(location + 1u) * UINT32_C(0xc2b2ae35);
            if (!ts_resonator_init(&next.resonator[slot][location],sample_rate) ||
                !reverb_init(&next.reverb[slot][location], sample_rate) ||
                !delay_init_state(&next.delay[slot][location], sample_rate) ||
                !grain_init_state(&next.grain[slot][location], sample_rate,
                                  seed)) {
                ts_sister_post_fx_free(&next);
                return 0;
            }
            ts_character_filter_init(&next.filter[slot][location],sample_rate);
            ts_ferrite_init(&next.ferrite[slot][location],sample_rate);
            ts_dispersion_init(&next.dispersion[slot][location],sample_rate);
            ts_transient_init(&next.transient[slot][location].dsp, sample_rate);
            next.transient[slot][location].response_cached = .5f;
            next.transient[slot][location].gain_current = 1;
            next.transient[slot][location].gain_target = 1;
            next.distortion[slot][location].drive_current = 0.25f;
            next.distortion[slot][location].tone_current = 0.55f;
            next.distortion[slot][location].gain_current = 1.0f;
            next.distortion[slot][location].gain_target = 1.0f;
        }
    }
    next.processing_slots = next.controls.slot_count;
    next.ready = 1;
    ts_sister_post_fx_free(engine);
    *engine = next;
    return 1;
}

static int slot_structure_equal(const TsSisterFxSlotControls *a,
                                const TsSisterFxSlotControls *b)
{
    return a != NULL && b != NULL && a->type == b->type &&
           a->placement == b->placement && (a->type!=TS_SISTER_FX_SUNVOX ||
           (a->sunvox.patch==b->sunvox.patch && ts_sunvox_quantum(&a->sunvox)==ts_sunvox_quantum(&b->sunvox)));
}

static void slot_begin_morph(TsSisterFxSlotState *state,
                             const TsSisterFxSlotControls *next,
                             uint32_t frames)
{
    if (state == NULL || next == NULL) return;
    state->pending = *next;
    state->has_pending = 1;
    state->warmup=next->type==TS_SISTER_FX_SUNVOX?ts_sunvox_quantum(&next->sunvox):0;
    ramp_reset(&state->morph, 0.0f);
    ramp_start(&state->morph, 1.0f, frames);
}

static void slot_advance(TsSisterFxSlotState *state, uint32_t frames)
{
    if (state == NULL) return;
    ramp_advance(&state->engage);
    if(state->warmup)--state->warmup;else ramp_advance(&state->morph);
    if (state->retiring) {
        ramp_advance(&state->removal);
        if (state->removal.remaining) return;
        state->retiring = 0;
        state->active = ts_sister_fx_empty_slot();
        state->has_pending = 0;
        ramp_reset(&state->morph, 0);
        ramp_reset(&state->engage, state->has_queued ? (float)state->queued.enabled : 1);
        if (state->has_queued) {
            TsSisterFxSlotControls queued = state->queued;
            state->has_queued = 0;
            if (queued.type != TS_SISTER_FX_EMPTY) slot_begin_morph(state, &queued, frames);
        }
        return;
    }
    if (!state->has_pending || state->morph.remaining != 0u) return;
    if (state->morph.target >= 0.5f) state->active = state->pending;
    state->has_pending = 0;
    ramp_reset(&state->morph, 0.0f);
    if (state->has_queued) {
        TsSisterFxSlotControls queued = state->queued;
        state->has_queued = 0;
        slot_begin_morph(state, &queued, frames);
    }
}

int ts_sister_post_fx_reconfigure(TsSisterPostFxEngine *engine,
                                  uint32_t sample_rate)
{
    TsSisterFxControls controls;
    TsSisterPostFxEngine next;
    if (engine == NULL) return 0;
    controls = engine->controls;
    memset(&next, 0, sizeof(next));
    if (!ts_sister_post_fx_init(&next, sample_rate)) return 0;
    if(!ts_sister_post_fx_sync_controls(&next,&controls)){ts_sister_post_fx_free(&next);return 0;}
    ts_sister_post_fx_free(engine);
    *engine = next;
    return 1;
}

void ts_sister_post_fx_set_controls(TsSisterPostFxEngine *engine,
                                    const TsSisterFxControls *controls)
{
    TsSisterFxControls next;
    if (engine == NULL || controls == NULL) return;
    next = *controls;
    /* Slot state is authoritative in the pedalboard schema. Legacy named
       controls are translated explicitly by old preset/project loaders. */
    ts_sister_fx_controls_sanitize(&next);
    if(!ts_sister_sunvox_ready(engine,&next))return;
    ts_sister_sunvox_set(engine,&next);
    if(engine->controls.slot_count==next.slot_count) {
        int order[TS_SISTER_FX_SLOT_COUNT],permutation=1,moved=0;
        for(int i=0;i<next.slot_count;++i){order[i]=-1;for(int j=0;j<next.slot_count;++j)if(next.slot[i].id==engine->controls.slot[j].id){order[i]=j;break;}if(order[i]<0)permutation=0;moved|=order[i]!=i;}
        if(permutation && moved) {
            TsSisterFxSlotState old[TS_SISTER_FX_SLOT_COUNT];TsSisterFxSlotControls before[TS_SISTER_FX_SLOT_COUNT];
            memcpy(old,engine->slot,sizeof(old));memcpy(before,engine->controls.slot,sizeof(before));
            for(int i=0;i<next.slot_count;++i){engine->slot[i]=old[order[i]];engine->controls.slot[i]=before[order[i]];}
        }
    }
    for(int i=0;i<next.slot_count;++i) {
        int found=0;for(int j=0;j<TS_SISTER_FX_SLOT_COUNT;++j)found|=engine->processor_id[j]==next.slot[i].id;
        if(found)continue;
        for(int j=0;j<TS_SISTER_FX_SLOT_COUNT;++j) {
            int used=0;for(int k=0;k<TS_SISTER_FX_SLOT_COUNT;++k){const TsSisterFxSlotState *v=&engine->slot[k];
                used|=(k<next.slot_count && next.slot[k].id==engine->processor_id[j]) ||
                    (v->active.type && v->active.id==engine->processor_id[j]) ||
                    (v->has_pending && v->pending.type && v->pending.id==engine->processor_id[j]);}
            if(!used){engine->processor_id[j]=next.slot[i].id;
                for(int location=0;location<TS_SISTER_FX_LOCATION_COUNT;++location){
                    ts_effect_eq_init(&engine->eq[j][location],engine->sample_rate);
                    ts_ferrite_init(&engine->ferrite[j][location],engine->sample_rate);}
                break;}
        }
    }
    {
        uint32_t effect_frames = (uint32_t)fmaxf(1.0f,
            ts_sister_fx_transition_ms(next.transition) *
            (float)engine->sample_rate / 1000.0f);
        uint32_t master_frames = (uint32_t)fmaxf(1.0f,
            ts_sister_fx_transition_ms(next.master_transition) *
            (float)engine->sample_rate / 1000.0f);
        engine->transition_frames = effect_frames;
        if (next.transition != engine->controls.transition) {
            for (size_t slot = 0u; slot < (size_t)next.slot_count; ++slot) {
                ramp_retime(&engine->slot[slot].engage, effect_frames);
                ramp_retime(&engine->slot[slot].morph, effect_frames);
            }
        }
        if (next.master_transition != engine->controls.master_transition)
            ramp_retime(&engine->master_engage, master_frames);
        if (next.enabled != engine->controls.enabled)
            ramp_start(&engine->master_engage, next.enabled ? 1.0f : 0.0f,
                       master_frames);
        for (size_t slot = 0u; slot < TS_SISTER_FX_SLOT_COUNT; ++slot) {
            TsSisterFxSlotState *state = &engine->slot[slot];
            const TsSisterFxSlotControls *requested = &next.slot[slot];
            if ((int)slot >= next.slot_count && (int)slot < engine->controls.slot_count) {
                state->has_queued = 0;
                if (!state->retiring) {
                    state->retiring = 1;
                    ramp_reset(&state->removal, 0);
                    ramp_start(&state->removal, 1, (uint32_t)fmaxf(1, engine->sample_rate * .02f));
                }
                continue;
            }
            if (state->retiring) {
                if ((int)slot < next.slot_count) { state->queued = *requested; state->has_queued = 1; }
                continue;
            }
            if (requested->enabled != engine->controls.slot[slot].enabled)
                ramp_start(&state->engage,
                           requested->enabled ? 1.0f : 0.0f, effect_frames);
            if (!state->has_pending) {
                if (slot_structure_equal(&state->active, requested))
                    state->active = *requested;
                else
                    slot_begin_morph(state, requested, effect_frames);
            } else if (slot_structure_equal(&state->pending, requested)) {
                state->pending = *requested;
                if (state->morph.target < 0.5f)
                    ramp_start(&state->morph, 1.0f, effect_frames);
            } else if (slot_structure_equal(&state->active, requested)) {
                state->active = *requested;
                ramp_start(&state->morph, 0.0f, effect_frames);
            } else {
                state->queued = *requested;
                state->has_queued = 1;
            }
        }
    }
    if (engine->processing_slots < next.slot_count)
        engine->processing_slots = next.slot_count;
    engine->controls = next;
}

int ts_sister_post_fx_sync_controls(TsSisterPostFxEngine *engine,
                                     const TsSisterFxControls *controls)
{
    TsSisterFxControls next;
    if (engine == NULL || controls == NULL) return 0;
    next = *controls;
    ts_sister_fx_controls_sanitize(&next);
    TsSisterSunVoxPlan plan;
    if(!ts_sister_sunvox_stage(engine,&next,&plan))return 0;
    ts_sister_sunvox_commit(engine,&plan);
    ts_sister_post_fx_set_controls(engine, &next);
    engine->profile_generation=atomic_fetch_add(&profile_generation,1);
    engine->processing_slots = next.slot_count;
    for(int i=0;i<TS_SISTER_FX_SLOT_COUNT;++i)engine->processor_id[i]=next.slot[i].id;
    ramp_reset(&engine->master_engage, next.enabled ? 1.0f : 0.0f);
    for (size_t slot = 0u; slot < TS_SISTER_FX_SLOT_COUNT; ++slot) {
        const TsSisterFxSlotControls *control = &next.slot[slot];
        TsSisterFxSlotState *slot_state = &engine->slot[slot];
        slot_state->active = *control;slot_state->warmup=0;
        slot_state->has_pending = slot_state->has_queued = slot_state->retiring = 0;
        ramp_reset(&slot_state->morph, 0.0f);
        ramp_reset(&slot_state->engage, control->enabled ? 1.0f : 0.0f);
        for (size_t location = 0u;
             location < TS_SISTER_FX_LOCATION_COUNT; ++location) {
            ts_effect_eq_init(&engine->eq[slot][location],engine->sample_rate);
            ts_ferrite_init(&engine->ferrite[slot][location],engine->sample_rate);
            ts_autopan_init(&engine->autopan[slot][location],engine->sample_rate,control->id+(uint32_t)location*0x9e3779b9u);
            TsSisterReverbState *reverb = &engine->reverb[slot][location];
            TsSisterDelayState *delay = &engine->delay[slot][location];
            TsSisterDistortionState *distortion =
                &engine->distortion[slot][location];
            TsSisterGrainState *grain = &engine->grain[slot][location];
            reverb->gain_db_cached = delay->gain_db_cached =
                distortion->gain_db_cached = grain->gain_db_cached = control->gain_db;
            grain->density_cached = control->parameter_b;
            reverb->size_current = reverb->size_target = control->parameter_a;
            reverb->gain_current = reverb->gain_target =
                makeup_gain_linear(control->gain_db);
            for (size_t line = 0u; line < TS_SISTER_REVERB_LINES; ++line) {
                float frames = reverb_delay_ms(control->parameter_a, line) *
                               0.001f * engine->sample_rate;
                reverb->line[line].old_delay_frames = frames;
                reverb->line[line].new_delay_frames = frames;
                reverb->line[line].transition_remaining = 0u;
                reverb->line[line].transition_total = 0u;
            }
            delay->delay_current = ts_sister_delay_time_ms(
                control->parameter_a) * 0.001f * engine->sample_rate;
            delay->delay_target = delay->delay_current;
            delay->gain_current = delay->gain_target =
                makeup_gain_linear(control->gain_db);
            distortion->drive_current = control->parameter_a;
            distortion->tone_current = control->parameter_b;
            distortion->gain_current = distortion->gain_target =
                makeup_gain_linear(control->gain_db);
            grain->size_current = control->parameter_a;
            grain->density_current = control->parameter_b;
            grain->density_hz_current = grain->density_hz_target =
                ts_sister_grain_density_hz(control->parameter_b);
            grain->pitch_current = control->parameter_c;
            grain->state_serial=control->grain_states.recall_serial;grain->state_remaining=0;
            grain->gain_current = grain->gain_target =
                makeup_gain_linear(control->gain_db);
            TsCharacterFilter *filter=&engine->filter[slot][location];
            memcpy(filter->smooth,control->filter.value,sizeof(filter->smooth));filter->initialized=1;
            filter->mix=control->mix;filter->gain=filter->gain_target=makeup_gain_linear(control->gain_db);
            TsDispersion *dispersion=&engine->dispersion[slot][location];
            TsResonator *resonator=&engine->resonator[slot][location];
            dispersion->a=resonator->a=control->parameter_a;
            dispersion->b=resonator->b=control->parameter_b;
            dispersion->c=resonator->c=control->parameter_c;
            dispersion->mix=resonator->mix=control->mix;
            dispersion->gain=resonator->gain=dispersion->gain_target=resonator->gain_target=makeup_gain_linear(control->gain_db);
            dispersion->gain_db=resonator->gain_db=control->gain_db;
            TsSisterTransientState *transient = &engine->transient[slot][location];
            transient->gain_db_cached = control->gain_db;
            transient->gain_current = transient->gain_target = makeup_gain_linear(control->gain_db);
            transient->mix_current = control->mix;
            transient->response_cached = control->parameter_c;
            transient->state_serial=control->transient_states.recall_serial;
            transient->state_remaining=transient->response_countdown=0;
            if(control->type == TS_SISTER_FX_TRANSIENT)
                ts_transient_sync(&transient->dsp, (TsTransientControls){
                    (control->parameter_a-.5f)*30*(1+control->transient_power),
                    (control->parameter_b-.5f)*48*(1+control->transient_power),
                    .25f*powf(16,control->parameter_c)});
        }
    }
    ts_sister_sunvox_collect(engine,&plan);ts_sister_sunvox_discard(&plan);
    return 1;
}

static TsStereoFrame distortion_process(const TsSisterFxTiming *engine,
                                        TsSisterDistortionState *state,
                                        const TsSisterFxSlotControls *control,
                                        TsStereoFrame input, float gate, float *direct)
{
    TsStereoFrame wet = {0.0f, 0.0f};
    float values[2] = {input.l, input.r};
    float *outputs[2] = {&wet.l, &wet.r};
    float active;
    if (state->gain_db_cached != control->gain_db) {
        state->gain_db_cached = control->gain_db;
        state->gain_target = makeup_gain_linear(control->gain_db);
    }
    state->drive_current = approach(state->drive_current,
        control->parameter_a, engine->smooth_20ms);
    state->tone_current = approach(state->tone_current,
        control->parameter_b, engine->smooth_20ms);
    state->mix_current = approach(state->mix_current,
        control->mix, engine->smooth_20ms);
    state->gain_current = approach(state->gain_current,
        state->gain_target, engine->smooth_20ms);
    state->route_current = approach(state->route_current,
        clampf(gate, 0.0f, 1.0f), engine->smooth_12ms);
    active = clampf(gate, 0.0f, 1.0f);
    if (state->mix_current <= FLT_EPSILON && control->mix <= 0.0f)
        { *direct=1+(state->gain_current-1)*active;
          return effect_makeup(input, state->gain_current, active); }
    if (!state->coefficients_valid || state->drive_cached != state->drive_current ||
        state->tone_cached != state->tone_current) {
        state->drive_cached = state->drive_current;
        state->tone_cached = state->tone_current;
        state->drive_gain = powf(60.0f, state->drive_current);
        float cutoff = 700.0f * powf(22.0f, state->tone_current);
        state->tone_coefficient = 1.0f - expf((float)(-2.0 * M_PI) * cutoff /
                                             engine->sample_rate);
        state->coefficients_valid = 1;
    }
    float drive = state->drive_gain;
    float coefficient = state->tone_coefficient;
    for (size_t channel = 0u; channel < 2u; ++channel) {
        float midpoint = 0.5f * (state->previous_input[channel] + values[channel]);
        float a = tanhf(midpoint * drive + 0.08f * midpoint * midpoint * drive);
        float b = tanhf(values[channel] * drive + 0.08f * values[channel] *
                        values[channel] * drive);
        float shaped = 0.5f * (a + b);
        float dc;
        state->previous_input[channel] = values[channel];
        state->tone_state[channel] +=
            (shaped - state->tone_state[channel]) * coefficient;
        dc = state->tone_state[channel] - state->dc_x1[channel] +
             0.995f * state->dc_y1[channel];
        state->dc_x1[channel] = state->tone_state[channel];
        state->dc_y1[channel] = dc;
        *outputs[channel] = soft_clip(dc * (1.35f - 0.35f * state->drive_current));
    }
    wet = ts_stereo_frame_sanitize_inline(wet);
    return slot_mix(input,wet,clampf(state->mix_current*active,0,1),
        &state->mix_cache,state->gain_current,active,0,direct);
}

static TsStereoFrame grain_process(const TsSisterFxTiming *engine,
                                   TsSisterGrainState *state,
                                   const TsSisterFxSlotControls *control,
                                   TsStereoFrame input, float gate, float *direct, int fast_silence)
{
    TsStereoFrame wet = {0.0f, 0.0f};
    float energy = 0.0f;
    float active;
    if (state->gain_db_cached != control->gain_db) {
        state->gain_db_cached = control->gain_db;
        state->gain_target = makeup_gain_linear(control->gain_db);
    }
    float target[3]={control->parameter_a,control->parameter_b,control->parameter_c};
    if(state->state_serial!=control->grain_states.recall_serial) {
        state->state_serial=control->grain_states.recall_serial;
        state->state_from[0]=state->size_current;state->state_from[1]=state->density_current;state->state_from[2]=state->pitch_current;
        memcpy(state->state_to,target,sizeof(target));
        state->state_density_from=state->density_hz_current;
        state->state_density_to=ts_sister_grain_density_hz(target[1]);
        state->state_total=state->state_remaining=state->state_serial && !control->grain_states.editing?
            (uint32_t)(control->grain_states.seconds*engine->sample_rate):0;
    }
    /* Manual parameter edits cancel the current recall. A subsequent recall
       starts at the audible position, including when the old ramp is unfinished. */
    if(state->state_remaining && (control->grain_states.editing || memcmp(state->state_to,target,sizeof(target))))state->state_remaining=0;
    if(state->state_remaining) {
        float t=1.0f-(float)(--state->state_remaining)/(float)state->state_total;
        for(int p=0;p<3;++p)target[p]=state->state_from[p]+(state->state_to[p]-state->state_from[p])*t;
        state->density_hz_target=state->state_density_from+(state->state_density_to-state->state_density_from)*t;
        state->density_cached=target[1];
    } else if(state->density_cached!=target[1]) {
        state->density_cached=target[1];state->density_hz_target=ts_sister_grain_density_hz(target[1]);
    }
    state->size_current=approach(state->size_current,target[0],engine->smooth_30ms);
    state->density_current=approach(state->density_current,target[1],engine->smooth_30ms);
    state->density_hz_current=approach(state->density_hz_current,state->density_hz_target,engine->smooth_30ms);
    state->pitch_current=approach(state->pitch_current,target[2],engine->smooth_24ms);
    state->mix_current = approach(state->mix_current,
        control->mix, engine->smooth_20ms);
    state->gain_current = approach(state->gain_current,
        state->gain_target, engine->smooth_20ms);
    state->route_current = approach(state->route_current,
        clampf(gate, 0.0f, 1.0f), engine->smooth_12ms);
    active = clampf(gate, 0.0f, 1.0f);

    state->spawn_phase += state->density_hz_current /
                          (double)engine->sample_rate;
    if (state->spawn_phase >= state->spawn_threshold) {
        state->spawn_phase -= state->spawn_threshold;
        /* Built-in asynchronous scheduling prevents sparse clouds from
           becoming a rigid pulse train. The mean interval remains one grain
           period, and the deterministic target-local PRNG keeps recalls
           reproducible. */
        state->spawn_threshold = 0.70 +
            0.60 * (double)grain_random_unit(state);
        if (active > 1.0e-5f &&
            (state->mix_current > FLT_EPSILON || control->mix > 0.0f))
            grain_spawn(state);
    }
    /* All reads precede this frame's write. Exact empty history means every
       interpolation is zero, even when input resumes on this sample. */
    int empty=fast_silence && !state->nonzero_samples;
    if(empty) {
        /* Advance voice positions/ages exactly; never freeze the schedule. */
        for(size_t i=0;i<TS_SISTER_GRAIN_VOICES;++i) {
            TsSisterGrainVoice *voice=&state->voice[i];
            if(!voice->active)continue;
            if(voice->age>=voice->total){voice->active=0;continue;}
            voice->read_position+=voice->read_step;
            while(voice->read_position>=(double)state->capacity_frames)
                voice->read_position-=(double)state->capacity_frames;
            ++voice->age;
            if(voice->age>=voice->total)voice->active=0;
        }
    } else {
    for (size_t i = 0u; i < TS_SISTER_GRAIN_VOICES; ++i) {
        TsSisterGrainVoice *voice = &state->voice[i];
        float phase;
        float window;
        if (!voice->active) continue;
        if (voice->age >= voice->total) {
            voice->active = 0;
            continue;
        }
        phase = voice->total > 1u ?
            (float)voice->age / (float)(voice->total - 1u) : 1.0f;
        /* A squared parabolic window is a close, deliberately cheap Hann
           analogue. At maximum density this avoids millions of sinf calls
           per second on the X220/X230 while retaining a smooth zero-valued
           attack and release. */
        window = 4.0f * phase * (1.0f - phase);
        window *= window;
        wet.l += grain_read(state, voice->read_position, 0u) *
                 window * voice->pan_l;
        wet.r += grain_read(state, voice->read_position, 1u) *
                 window * voice->pan_r;
        energy += window * window;
        voice->read_position += voice->read_step;
        while (voice->read_position >= (double)state->capacity_frames)
            voice->read_position -= (double)state->capacity_frames;
        ++voice->age;
        if (voice->age >= voice->total) voice->active = 0;
    }
    }
    if (energy > 1.0f) {
        float normalization = 1.0f / sqrtf(energy);
        wet.l *= normalization;
        wet.r *= normalization;
    }
    wet.l = feedback_condition(wet.l * 0.86f);
    wet.r = feedback_condition(wet.r * 0.86f);
    wet = ts_stereo_frame_sanitize_inline(wet);

    state->nonzero_samples-=(state->data[state->write_index*2]!=0)+(state->data[state->write_index*2+1]!=0);
    state->data[state->write_index * 2u] = input.l * active;
    state->data[state->write_index * 2u + 1u] = input.r * active;
    state->nonzero_samples+=(state->data[state->write_index*2]!=0)+(state->data[state->write_index*2+1]!=0);
    state->write_index = ring_next(state->write_index,state->capacity_frames);
    if (state->history_frames < state->capacity_frames)
        ++state->history_frames;

    return slot_mix(input,wet,clampf(state->mix_current*active,0,1),
        &state->mix_cache,state->gain_current,active,0,direct);
}

static TsStereoFrame delay_process(const TsSisterFxTiming *engine,
                                   TsSisterDelayState *state,
                                   const TsSisterFxSlotControls *control,
                                   TsStereoFrame input, float gate, float *direct, int fast_silence)
{
    TsStereoFrame wet = {0.0f, 0.0f};
    TsStereoFrame feedback_read = {0.0f, 0.0f};
    static const float tap_ratio[TS_SISTER_DELAY_TAPS] = {
        0.29f, 0.47f, 0.71f, 1.0f
    };
    static const float tap_weight[TS_SISTER_DELAY_TAPS] = {
        0.30f, 0.38f, 0.48f, 0.72f
    };
    static const float tap_pan_l[TS_SISTER_DELAY_TAPS] = {
        0.89442719f, 0.48989795f, 0.8f, 0.63245553f
    };
    static const float tap_pan_r[TS_SISTER_DELAY_TAPS] = {
        0.44721360f, 0.87177979f, 0.6f, 0.77459667f
    };
    float requested = ts_sister_delay_time_ms(control->parameter_a) *
                      0.001f * engine->sample_rate;
    float difference;
    float follow;
    float wow_frames;
    float flutter_frames;
    float mod_l;
    float mod_r;
    float active;
    if (state->gain_db_cached != control->gain_db) {
        state->gain_db_cached = control->gain_db;
        state->gain_target = makeup_gain_linear(control->gain_db);
    }
    state->delay_target = requested;
    difference = state->delay_target - state->delay_current;
    follow = difference * state->follow_coefficient;
    /* A lengthening delay reads the tape as slowly as half speed; a
       shortening delay reads it as fast as double speed. The resulting
       octave-down/octave-up limits make abrupt wheel moves dramatic but
       continuous, while slow LFO movement follows naturally. */
    follow = clampf(follow, -1.0f, 0.5f);
    if (fabsf(difference) <= fabsf(follow))
        state->delay_current = state->delay_target;
    else
        state->delay_current += follow;
    state->feedback_current = approach(state->feedback_current,
        control->parameter_b, engine->smooth_20ms);
    state->mix_current = approach(state->mix_current,
        control->mix, engine->smooth_20ms);
    state->gain_current = approach(state->gain_current,
        state->gain_target, engine->smooth_20ms);
    state->route_current = approach(state->route_current,
        clampf(gate, 0.0f, 1.0f), engine->smooth_12ms);
    active = clampf(gate, 0.0f, 1.0f);
    if (!state->has_history &&
        ((state->mix_current <= FLT_EPSILON && control->mix <= 0.0f) ||
         active <= FLT_EPSILON))
        { *direct=1+(state->gain_current-1)*active;
          return effect_makeup(input, state->gain_current, active); }
    if (active *
        fmaxf(fabsf(input.l), fabsf(input.r)) > 1.0e-12f)
        state->has_history = 1;
    /* Ring occupancy is exact: a quiet gap is not proof that an echo ended.
       Keep smoothing, phase, ring cursors and transitions advancing when empty. */
    int empty=fast_silence && !state->nonzero_samples && !input.l && !input.r;
    for(int t=0;empty && t<TS_SISTER_DELAY_TAPS;++t)empty=!state->tap_tone[t][0] && !state->tap_tone[t][1];
    empty=empty && !state->feedback_tone[0] && !state->feedback_tone[1];
    if(empty)goto delay_advance;
    wow_frames = (0.03f + 0.16f * control->parameter_a) * 0.001f *
                 engine->sample_rate;
    flutter_frames = 0.012f * 0.001f * engine->sample_rate;
    mod_l = state->wow_sin * wow_frames +
            state->flutter_sin * flutter_frames;
    mod_r = (-0.216440f * state->wow_sin +
              0.976296f * state->wow_cos) * wow_frames +
            (0.613746f * state->flutter_sin +
             0.789504f * state->flutter_cos) * flutter_frames;
    for (size_t tap = 0u; tap < TS_SISTER_DELAY_TAPS; ++tap) {
        float delay_frames = state->delay_current * tap_ratio[tap];
        float read_l = delay_read(state->data, state->capacity_frames,
            state->write_index, delay_frames + mod_l * tap_ratio[tap], 0u);
        float read_r = delay_read(state->data, state->capacity_frames,
            state->write_index, delay_frames + mod_r * tap_ratio[tap], 1u);
        float alpha = state->tap_alpha[tap];
        float center;
        float side;
        state->tap_tone[tap][0] +=
            (read_l - state->tap_tone[tap][0]) * alpha;
        state->tap_tone[tap][1] +=
            (read_r - state->tap_tone[tap][1]) * alpha;
        state->tap_tone[tap][0] = flush_tiny(state->tap_tone[tap][0]);
        state->tap_tone[tap][1] = flush_tiny(state->tap_tone[tap][1]);
        center = (state->tap_tone[tap][0] +
                  state->tap_tone[tap][1]) * 0.5f;
        side = (state->tap_tone[tap][0] -
                state->tap_tone[tap][1]) * 0.5f;
        wet.l += tap_weight[tap] *
            (center * tap_pan_l[tap] + side * 0.55f);
        wet.r += tap_weight[tap] *
            (center * tap_pan_r[tap] - side * 0.55f);
        if (tap == TS_SISTER_DELAY_TAPS - 1u) {
            feedback_read.l = read_l * 0.94f + read_r * 0.06f;
            feedback_read.r = read_r * 0.94f + read_l * 0.06f;
        }
    }
    {
        float feedback_alpha = state->feedback_alpha_bright +
            (state->feedback_alpha_dark - state->feedback_alpha_bright) *
            state->feedback_current;
        state->feedback_tone[0] +=
            (feedback_read.l - state->feedback_tone[0]) * feedback_alpha;
        state->feedback_tone[1] +=
            (feedback_read.r - state->feedback_tone[1]) * feedback_alpha;
        state->feedback_tone[0] = flush_tiny(state->feedback_tone[0]);
        state->feedback_tone[1] = flush_tiny(state->feedback_tone[1]);
    }
    state->nonzero_samples-=(state->data[state->write_index*2]!=0)+(state->data[state->write_index*2+1]!=0);
    state->data[state->write_index * 2u] = feedback_condition(tape_saturate(
        input.l * active +
        state->feedback_tone[0] * (state->feedback_current * 1.08f)));
    state->data[state->write_index * 2u + 1u] = feedback_condition(tape_saturate(
        input.r * active +
        state->feedback_tone[1] * (state->feedback_current * 1.08f)));
    state->nonzero_samples+=(state->data[state->write_index*2]!=0)+(state->data[state->write_index*2+1]!=0);
delay_advance:
    state->write_index = ring_next(state->write_index,state->capacity_frames);
    {
        float wow_sin = state->wow_sin;
        float wow_cos = state->wow_cos;
        float flutter_sin = state->flutter_sin;
        float flutter_cos = state->flutter_cos;
        state->wow_sin = wow_sin * state->wow_step_cos +
                         wow_cos * state->wow_step_sin;
        state->wow_cos = wow_cos * state->wow_step_cos -
                         wow_sin * state->wow_step_sin;
        state->flutter_sin = flutter_sin * state->flutter_step_cos +
                             flutter_cos * state->flutter_step_sin;
        state->flutter_cos = flutter_cos * state->flutter_step_cos -
                             flutter_sin * state->flutter_step_sin;
    }
    if (++state->modulation_renormalize >= 4096u) {
        float wow_magnitude = sqrtf(state->wow_sin * state->wow_sin +
                                    state->wow_cos * state->wow_cos);
        float flutter_magnitude = sqrtf(
            state->flutter_sin * state->flutter_sin +
            state->flutter_cos * state->flutter_cos);
        state->modulation_renormalize = 0u;
        if (wow_magnitude > 0.0f && isfinite(wow_magnitude)) {
            state->wow_sin /= wow_magnitude;
            state->wow_cos /= wow_magnitude;
        }
        if (flutter_magnitude > 0.0f && isfinite(flutter_magnitude)) {
            state->flutter_sin /= flutter_magnitude;
            state->flutter_cos /= flutter_magnitude;
        }
    }
    wet.l = tape_saturate(wet.l);
    wet.r = tape_saturate(wet.r);
    return slot_mix(input,wet,clampf(state->mix_current*active,0,1),
        &state->mix_cache,state->gain_current,active,0,direct);
}

static TsStereoFrame reverb_process(const TsSisterFxTiming *engine,
                                    TsSisterReverbState *state,
                                    const TsSisterFxSlotControls *control,
                                    TsStereoFrame input, float gate, float *direct, int fast_silence)
{
    float read_l[TS_SISTER_REVERB_LINES];
    float read_r[TS_SISTER_REVERB_LINES];
    float mean_l = 0.0f, mean_r = 0.0f;
    float damping;
    float active;
    TsStereoFrame wet = {0.0f, 0.0f};
    static const float output_l[TS_SISTER_REVERB_LINES] = {
         1.0f, -1.0f,  1.0f,  1.0f, -1.0f,  1.0f, -1.0f, -1.0f
    };
    static const float output_r[TS_SISTER_REVERB_LINES] = {
        -1.0f,  1.0f,  1.0f, -1.0f,  1.0f,  1.0f, -1.0f, -1.0f
    };
    if (state->gain_db_cached != control->gain_db) {
        state->gain_db_cached = control->gain_db;
        state->gain_target = makeup_gain_linear(control->gain_db);
    }
    if (control->parameter_a != state->size_target) {
        int interrupted = 0;
        state->size_target = control->parameter_a;
        for (size_t line = 0u; line < TS_SISTER_REVERB_LINES; ++line)
            interrupted |= state->line[line].transition_remaining > 0u;
        if (interrupted)
            read_handoff_begin(&state->read_handoff,
                (uint32_t)(0.060f * engine->sample_rate));
        for (size_t line = 0u; line < TS_SISTER_REVERB_LINES; ++line) {
            state->line[line].old_delay_frames =
                state->line[line].new_delay_frames;
            state->line[line].new_delay_frames = reverb_delay_ms(
                state->size_target, line) * 0.001f * engine->sample_rate;
            state->line[line].transition_total =
                (uint32_t)(0.060f * engine->sample_rate);
            state->line[line].transition_remaining =
                state->line[line].transition_total;
        }
    }
    state->mix_current = approach(state->mix_current,
        control->mix, engine->smooth_24ms);
    state->gain_current = approach(state->gain_current,
        state->gain_target, engine->smooth_20ms);
    state->decay_current = approach(state->decay_current,
        control->parameter_b, engine->smooth_35ms);
    state->size_current = approach(state->size_current,
        control->parameter_a, engine->smooth_55ms);
    state->route_current = approach(state->route_current,
        clampf(gate, 0.0f, 1.0f), engine->smooth_18ms);
    active = clampf(gate, 0.0f, 1.0f);
    if (!state->has_history &&
        ((state->mix_current <= FLT_EPSILON && control->mix <= 0.0f) ||
         active <= FLT_EPSILON))
        { *direct=1+(state->gain_current-1)*active;
          return effect_makeup(input, state->gain_current, active); }
    if (active *
        fmaxf(fabsf(input.l), fabsf(input.r)) > 1.0e-12f)
        state->has_history = 1;
    if (!state->feedback_valid || state->feedback_decay_cached != state->decay_current ||
        state->feedback_size_cached != state->size_target) {
        float decay_seconds = ts_sister_reverb_decay_seconds(state->decay_current);
        for (size_t line = 0u; line < TS_SISTER_REVERB_LINES; ++line) {
            float seconds = state->line[line].new_delay_frames / engine->sample_rate;
            state->feedback_gain[line] = powf(0.001f, seconds / decay_seconds);
        }
        state->feedback_decay_cached = state->decay_current;
        state->feedback_size_cached = state->size_target;
        state->feedback_valid = 1;
    }
    /* Ring occupancy is exact: a quiet gap is not proof that an echo ended.
       Keep smoothing, phase, ring cursors and transitions advancing when empty. */
    int empty=fast_silence && !state->nonzero_samples && !input.l && !input.r;
    for(int i=0;empty && i<TS_SISTER_REVERB_LINES;++i)empty=!state->line[i].damping[0] && !state->line[i].damping[1];
    damping = 0.90f + (1.0f - state->size_current) * 0.05f +
              (1.0f - state->decay_current) * 0.03f;
    for (size_t line = 0u; line < TS_SISTER_REVERB_LINES; ++line) {
        TsSisterReverbLine *delay = &state->line[line];
        float depth_frames = (0.08f + state->size_current * 0.48f) *
                             0.001f * engine->sample_rate;
        float oscillator_sin = state->modulation_sin[line];
        float oscillator_cos = state->modulation_cos[line];
        float mod_l = oscillator_sin * depth_frames;
        float mod_r = (-0.159519f * oscillator_sin +
                        0.987195f * oscillator_cos) * depth_frames;
        if(empty) {
            read_l[line]=read_r[line]=0;
            if(delay->transition_remaining)--delay->transition_remaining;
        } else {
        read_l[line] = delay_read(delay->data, delay->capacity_frames,
                                  delay->write_index,
                                  delay->new_delay_frames + mod_l, 0u);
        read_r[line] = delay_read(delay->data, delay->capacity_frames,
                                  delay->write_index,
                                  delay->new_delay_frames + mod_r, 1u);
        if (delay->transition_remaining > 0u) {
            float amount = 1.0f - (float)delay->transition_remaining /
                                      (float)delay->transition_total;
            read_l[line] = read_l[line] * amount +
                delay_read(delay->data, delay->capacity_frames,
                           delay->write_index,
                           delay->old_delay_frames + mod_l, 0u) *
                (1.0f - amount);
            read_r[line] = read_r[line] * amount +
                delay_read(delay->data, delay->capacity_frames,
                           delay->write_index,
                           delay->old_delay_frames + mod_r, 1u) *
                (1.0f - amount);
            --delay->transition_remaining;
        }
        mean_l += read_l[line] * (1.0f / (float)TS_SISTER_REVERB_LINES);
        mean_r += read_r[line] * (1.0f / (float)TS_SISTER_REVERB_LINES);
        wet.l += (read_l[line] * output_l[line] +
                  read_r[line] * output_r[line] * 0.16f) * 0.35355339f;
        wet.r += (read_r[line] * output_r[line] -
                  read_l[line] * output_l[line] * 0.16f) * 0.35355339f;
        }
        state->modulation_sin[line] =
            oscillator_sin * state->modulation_step_cos[line] +
            oscillator_cos * state->modulation_step_sin[line];
        state->modulation_cos[line] =
            oscillator_cos * state->modulation_step_cos[line] -
            oscillator_sin * state->modulation_step_sin[line];
    }
    if (++state->modulation_renormalize >= 4096u) {
        state->modulation_renormalize = 0u;
        for (size_t line = 0u; line < TS_SISTER_REVERB_LINES; ++line) {
            float magnitude = sqrtf(
                state->modulation_sin[line] * state->modulation_sin[line] +
                state->modulation_cos[line] * state->modulation_cos[line]);
            if (magnitude > 0.0f && isfinite(magnitude)) {
                state->modulation_sin[line] /= magnitude;
                state->modulation_cos[line] /= magnitude;
            } else {
                state->modulation_sin[line] = 0.0f;
                state->modulation_cos[line] = 1.0f;
            }
        }
    }
    /* Retain the spacious common mode as well as the decorrelated output
       vectors. Omitting it makes a centered sustained source appear wide but
       lets its reverb body vanish through matrix cancellation. */
    wet.l += mean_l * 1.15f + mean_r * 0.08f;
    wet.r += mean_r * 1.15f + mean_l * 0.08f;
    for (size_t line = 0u; line < TS_SISTER_REVERB_LINES; ++line) {
        TsSisterReverbLine *delay = &state->line[line];
        if(empty){delay->write_index=ring_next(delay->write_index,delay->capacity_frames);continue;}
        float gain = state->feedback_gain[line];
        float matrix_l = 2.0f * mean_l - read_l[line];
        float matrix_r = 2.0f * mean_r - read_r[line];
        float polarity = output_l[line];
        float inject_l = active *
            (input.l * (0.155f + 0.006f * (float)line +
                        0.035f * polarity) +
             input.r * polarity * 0.045f);
        float inject_r = active *
            (input.r * (0.155f + 0.006f * (float)line +
                        0.035f * output_r[line]) -
             input.l * output_r[line] * 0.045f);
        delay->damping[0] += (matrix_l - delay->damping[0]) * damping;
        delay->damping[1] += (matrix_r - delay->damping[1]) * damping;
        delay->damping[0] = flush_tiny(delay->damping[0]);
        delay->damping[1] = flush_tiny(delay->damping[1]);
        state->nonzero_samples-=(delay->data[delay->write_index*2]!=0)+(delay->data[delay->write_index*2+1]!=0);
        delay->data[delay->write_index * 2u] = reverb_saturate(
            inject_l + delay->damping[0] * gain);
        delay->data[delay->write_index * 2u + 1u] = reverb_saturate(
            inject_r + delay->damping[1] * gain);
        state->nonzero_samples+=(delay->data[delay->write_index*2]!=0)+(delay->data[delay->write_index*2+1]!=0);
        delay->write_index = ring_next(delay->write_index,delay->capacity_frames);
    }
    wet.l = feedback_condition(wet.l);
    wet.r = feedback_condition(wet.r);
    wet = ts_stereo_frame_sanitize_inline(wet);
    wet = read_handoff_apply(&state->read_handoff, wet);
    return slot_mix(input,wet,clampf(state->mix_current*active,0,1),
        &state->mix_cache,state->gain_current,active,1,direct);
}

static TsStereoFrame transient_process(const TsSisterFxTiming *engine,
    TsSisterTransientState *state, const TsSisterFxSlotControls *control,
    TsStereoFrame input, float gate, float *direct)
{
    float power=1+control->transient_power;
    float target[3]={(control->parameter_a-.5f)*30*power,
        (control->parameter_b-.5f)*48*power,control->parameter_c};
    const TsGrainStates *bank=&control->transient_states;
    if(state->state_serial!=bank->recall_serial) {
        state->state_serial=bank->recall_serial;
        state->state_from[0]=(float)state->dsp.attack_db;
        state->state_from[1]=(float)state->dsp.sustain_db;
        state->state_from[2]=state->response_cached;
        memcpy(state->state_to,target,sizeof(target));
        state->state_total=state->state_remaining=state->state_serial && !bank->editing?
            (uint32_t)(bank->seconds*engine->sample_rate):0;
    }
    if(state->state_remaining && (bank->editing || memcmp(state->state_to,target,sizeof(target))))state->state_remaining=0;
    if(state->state_remaining) {
        float t=1-(float)(--state->state_remaining)/state->state_total;
        for(int p=0;p<3;++p)target[p]=state->state_from[p]+(state->state_to[p]-state->state_from[p])*t;
    }
    TsTransientControls c={target[0],target[1],state->dsp.controls.response};
    /* Response coefficients update at most once per millisecond during a
       timed glide. The existing 12 ms slew keeps these updates continuous. */
    if(state->response_countdown)--state->response_countdown;
    if(state->response_cached!=target[2] && (!state->state_remaining || !state->response_countdown)) {
        state->response_cached=target[2];
        c.response=.25f*powf(16,target[2]);
        state->response_countdown=engine->sample_rate/1000;
    }
    ts_transient_set(&state->dsp,c);
    if(state->gain_db_cached!=control->gain_db) {
        state->gain_db_cached=control->gain_db;
        state->gain_target=makeup_gain_linear(control->gain_db);
    }
    state->mix_current=approach(state->mix_current,control->mix,engine->smooth_20ms);
    state->gain_current=approach(state->gain_current,state->gain_target,engine->smooth_20ms);
    TsStereoFrame wet=ts_transient_process(&state->dsp,input);
    float amount=clampf(state->mix_current*gate,0,1);
    /* A dynamics processor is strongly correlated with its input. Linear
       interpolation keeps neutral settings exactly neutral at every MIX. */
    *direct=(1-amount)*(1+(state->gain_current-1)*gate);
    return effect_makeup(lerp_frame(input,wet,amount),state->gain_current,gate);
}

static TsStereoFrame slot_effect_process(TsSisterPostFxEngine *engine,
                                         size_t slot, size_t location,
                                         const TsSisterFxSlotControls *control,
                                         TsStereoFrame input, float gate, float *direct)
{
    *direct=1;
    if (engine == NULL || control == NULL ||
        slot >= TS_SISTER_FX_SLOT_COUNT ||
        location >= TS_SISTER_FX_LOCATION_COUNT)
        return input;
    if(control->type==TS_SISTER_FX_SUNVOX)return ts_sister_sunvox_process(engine,control,(unsigned)location,input,gate,direct);
    int dry_insertion = control->type != TS_SISTER_FX_EMPTY && control->mix == 0 &&
        engine->slot[slot].active.type == TS_SISTER_FX_EMPTY;
    for(size_t i=0;i<TS_SISTER_FX_SLOT_COUNT;++i)if(control->id && engine->processor_id[i]==control->id){slot=i;break;}
    if (dry_insertion) {
        /* Dormant native processors may retain old mix smoothing. A new dry
           child must not expose that stale wet level during its crossfade. */
        engine->reverb[slot][location].mix_current = 0;
        engine->delay[slot][location].mix_current = 0;
        engine->distortion[slot][location].mix_current = 0;
        engine->grain[slot][location].mix_current = 0;
        engine->transient[slot][location].mix_current = 0;
        engine->filter[slot][location].mix = 0;
        engine->dispersion[slot][location].mix = 0;
        engine->resonator[slot][location].mix = 0;
    }
    switch (control->type) {
    case TS_SISTER_FX_FERRITE: {
        TsFerrite *f=&engine->ferrite[slot][location];
        if(f->rate!=engine->sample_rate)ts_ferrite_init(f,engine->sample_rate);
        if(dry_insertion)f->mix=0;
        ts_ferrite_process(f,&control->ferrite,&input.l,&input.r,control->mix,control->gain_db,gate,direct);
        return input;
    }
    case TS_SISTER_FX_EQ: {
        TsEffectEq *q=&engine->eq[slot][location];
        if(q->dsp.sample_rate!=engine->timing.sample_rate)ts_effect_eq_init(q,engine->timing.sample_rate);
        if(dry_insertion)q->mix=0;
        return ts_effect_eq_process(q,&control->eq,input,control->mix,control->gain_db,gate,direct);
    }
    case TS_SISTER_FX_AUTOPAN: {
        TsAutoPan *p=&engine->autopan[slot][location];
        if(!p->sample_rate)ts_autopan_init(p,engine->timing.sample_rate,control->id+(uint32_t)location*0x9e3779b9u);
        ts_autopan_configure(p,&control->autopan,control->parameter_a,control->parameter_b,control->parameter_c,control->mix,control->gain_db);
        ts_autopan_transport(p,engine->timing.quarter,engine->timing.transport_serial);
        return ts_autopan_process(p,input,gate,direct);
    }
    case TS_SISTER_FX_REVERB:
        return reverb_process(&engine->timing, &engine->reverb[slot][location],
                              control, input, gate, direct,1);
    case TS_SISTER_FX_DELAY:
        return delay_process(&engine->timing, &engine->delay[slot][location],
                             control, input, gate, direct,1);
    case TS_SISTER_FX_DISTORTION:
        return distortion_process(&engine->timing,
            &engine->distortion[slot][location], control, input, gate, direct);
    case TS_SISTER_FX_DISPERSION:
        return ts_dispersion_process(&engine->dispersion[slot][location],input,control->parameter_a,control->parameter_b,control->parameter_c,control->mix,control->gain_db,gate,direct);
    case TS_SISTER_FX_RESONATOR:
        return ts_resonator_process(&engine->resonator[slot][location],input,control->parameter_a,control->parameter_b,control->parameter_c,control->mix,control->gain_db,gate,direct);
    case TS_SISTER_FX_FILTER: {
        TsCharacterFilter *f=&engine->filter[slot][location];
        TsStereoFrame out=ts_character_filter_process(f,&control->filter,input,control->mix,control->gain_db,gate);
        *direct=(1-f->mix)*(1+(f->gain-1)*gate);return out;
    }
    case TS_SISTER_FX_TRANSIENT:
        return transient_process(&engine->timing, &engine->transient[slot][location],
                                 control, input, gate, direct);
    case TS_SISTER_FX_GRAIN:
        return grain_process(&engine->timing, &engine->grain[slot][location],
                             control, input, gate, direct, 1);
    default:
        return input;
    }
}

void ts_sister_post_fx_observe_eq(TsSisterPostFxEngine *engine,uint32_t id,TsEqSpectrum *spectrum)
{ engine->eq_spectrum=spectrum;engine->eq_spectrum_id=id; }
static void observe_eq_location(TsSisterPostFxEngine *engine,size_t slot,size_t location,TsStereoFrame out)
{
    if(!engine->eq_spectrum || slot>=(size_t)engine->controls.slot_count)return;
    const TsSisterFxSlotControls *c=&engine->controls.slot[slot];
    if(c->id==engine->eq_spectrum_id && c->type==TS_SISTER_FX_EQ && (c->placement&(1u<<location)))
        ts_eq_spectrum_push(&engine->eq_spectrum[location],out,engine->sample_rate);
}
static TsStereoFrame process_location(TsSisterPostFxEngine *engine,
                                      size_t location, TsStereoFrame input,
                                      int explicit_mono, int advance_frame, float send_amount)
{
    uint8_t placement_bit;
    float master_gain;
    TsStereoFrame output;
    if (engine == NULL || !engine->ready ||
        location >= TS_SISTER_FX_LOCATION_COUNT)
        return ts_stereo_frame_sanitize_inline(input);
    input = ts_stereo_frame_sanitize_inline(input);
    if (explicit_mono) {
        if(engine->eq_spectrum)for(int i=0;i<engine->controls.slot_count;++i)
            observe_eq_location(engine,(size_t)i,location,(TsStereoFrame){input.l,input.l});
        if (advance_frame) {
            uint32_t frames = engine->transition_frames;
            for (size_t slot = 0u; slot < (size_t)engine->processing_slots; ++slot)
                slot_advance(&engine->slot[slot], frames);
            ramp_advance(&engine->master_engage);
        }
        return (TsStereoFrame){input.l, input.l};
    }
    placement_bit = (uint8_t)(1u << location);
    output = input;TsStereoFrame reference=input;float direct=1;
    for (size_t slot = 0u; slot < (size_t)engine->processing_slots; ++slot) {
        TsSisterFxSlotState *state = &engine->slot[slot];
        if (state->active.type == TS_SISTER_FX_EMPTY && !state->has_pending) continue;
        uint64_t measured=ts_profile_child_begin(0,(unsigned)slot);
        TsStereoFrame slot_input = output;
        TsStereoFrame active_output = output;
        TsStereoFrame pending_output = output;
        float gate = state->engage.current,active_dry=1,pending_dry=1;
        if ((state->active.placement & placement_bit) != 0u)
            active_output = slot_effect_process(engine, slot, location,
                                                &state->active, output, gate, &active_dry);
        TsStereoFrame old_reference=ts_sister_sunvox_dry(engine,&state->active,(unsigned)location,reference),next_reference=reference;
        int same_processor=state->active.id==state->pending.id && state->active.type==state->pending.type &&
            (state->active.placement&placement_bit) && (state->pending.placement&placement_bit) &&
            (state->active.type!=TS_SISTER_FX_SUNVOX || (state->active.sunvox.patch==state->pending.sunvox.patch && ts_sunvox_quantum(&state->active.sunvox)==ts_sunvox_quantum(&state->pending.sunvox)));
        if (state->has_pending) {
            if(same_processor){pending_output=active_output;pending_dry=active_dry;next_reference=old_reference;}
            else next_reference=ts_sister_sunvox_dry(engine,&state->pending,(unsigned)location,reference);
            if (!same_processor && (state->pending.placement & placement_bit) != 0u)
                pending_output = slot_effect_process(
                    engine, slot, location, &state->pending, output, gate, &pending_dry);
            output = lerp_frame(active_output, pending_output,
                                state->morph.current);
        } else {
            output = active_output;
        }
        TsStereoFrame slot_reference=reference;reference=state->has_pending?lerp_frame(old_reference,next_reference,state->morph.current):old_reference;
        float slot_direct = state->has_pending ? active_dry+(pending_dry-active_dry)*state->morph.current : active_dry;
        if (state->retiring) {
            output = lerp_frame(output, slot_input, state->removal.current);
            reference=lerp_frame(reference,slot_reference,state->removal.current);
            slot_direct += (1-slot_direct)*state->removal.current;
        }
        direct *= slot_direct;
        if(engine->eq_spectrum)observe_eq_location(engine,slot,location,output);
        if(measured){const TsSisterFxSlotControls *v=&state->active;
            TsProfileEffectIdentity id={.generation=engine->profile_generation,.id=v->id,.type=v->type==TS_SISTER_FX_FERRITE?TS_MATRIX_FX_FERRITE:v->type==TS_SISTER_FX_EQ?TS_MATRIX_FX_EQ:v->type==TS_SISTER_FX_AUTOPAN?TS_MATRIX_FX_AUTOPAN:v->type==TS_SISTER_FX_SUNVOX?TS_MATRIX_FX_SUNVOX:v->type>=TS_SISTER_FX_FILTER?v->type+1:v->type,.patch=v->sunvox.patch,.quantum=v->type==TS_SISTER_FX_SUNVOX?ts_sunvox_quantum(&v->sunvox):0};
            ts_profile_child_end(0,(unsigned)slot,0,&id,measured,state->has_pending);
        }
    }
    input=reference;
    master_gain = clampf(engine->master_engage.current, 0.0f, 1.0f);
    /* Master is the final return valve. Keep the exact-zero case explicit so
       no processor state, tail, malformed sample, or individual switch can
       contribute even a floating-point residue once the master reaches dry. */
    if(send_amount>=1) {
        output.l=(output.l-input.l*direct)*master_gain;
        output.r=(output.r-input.r*direct)*master_gain;
    } else {
        TsStereoFrame send={(output.l-input.l*direct)*master_gain,
                            (output.r-input.r*direct)*master_gain};
        if(master_gain<=0)output=input;
        else if(master_gain<1)output=lerp_frame(input,output,master_gain);
        if(send_amount>0)output=lerp_frame(output,send,send_amount);
    }
    if (advance_frame) {
        uint32_t frames = engine->transition_frames;
        for (size_t slot = 0u; slot < (size_t)engine->processing_slots; ++slot)
            slot_advance(&engine->slot[slot], frames);
        ramp_advance(&engine->master_engage);
        while (engine->processing_slots > engine->controls.slot_count) {
            const TsSisterFxSlotState *last = &engine->slot[engine->processing_slots-1];
            if (last->retiring || last->has_pending || last->active.type != TS_SISTER_FX_EMPTY) break;
            --engine->processing_slots;
        }
    }
    return ts_stereo_frame_sanitize_inline(output);
}

TsStereoFrame ts_sister_post_fx_process_pre(TsSisterPostFxEngine *engine,
                                            TsStereoFrame input,
                                            int explicit_mono)
{
    return process_location(engine, 0u, input, explicit_mono, 0, 0);
}

TsStereoFrame ts_sister_post_fx_process(TsSisterPostFxEngine *engine,
                                        size_t target_index,
                                        TsStereoFrame input,
                                        int explicit_mono)
{
    if (target_index >= TS_SISTER_EFFECT_PROCESSOR_COUNT)
        return ts_stereo_frame_sanitize_inline(input);
    return process_location(engine, target_index + 1u, input, explicit_mono,
                            target_index == TS_SISTER_EFFECT_PROCESSOR_COUNT - 1u, 0);
}

TsStereoFrame ts_sister_post_fx_process_send(TsSisterPostFxEngine *engine,TsStereoFrame input)
{
    if(!engine || !engine->ready)return (TsStereoFrame){0,0};
    return process_location(engine,TS_SISTER_FX_LOCATION_COUNT-1,input,0,1,1);
}

TsStereoFrame ts_sister_post_fx_process_matrix(TsSisterPostFxEngine *engine, TsStereoFrame input, float insert)
{
    return process_location(engine,TS_SISTER_FX_LOCATION_COUNT-1,input,0,1,1-clampf(insert,0,1));
}

/* Fixed upper bound: twenty slots, two morph endpoints, five locations.
   Invoked only for requested block snapshots. No allocation, locks or history. */
TsSisterFxView ts_sister_post_fx_view(const TsSisterPostFxEngine *engine)
{
    TsSisterFxView view = {0};
    if (!engine || !engine->ready) return view;
    float master = clampf(engine->master_engage.current,0,1);
    for (unsigned slot=0; slot<TS_SISTER_FX_SLOT_COUNT; ++slot) {
        const TsSisterFxSlotState *s=&engine->slot[slot];
        for (unsigned side=0; side<(s->has_pending?2u:1u); ++side) {
            const TsSisterFxSlotControls *c=side?&s->pending:&s->active;
            if (c->type<=TS_SISTER_FX_EMPTY || c->type>=TS_SISTER_FX_TYPE_COUNT) continue;
            float mix=0,a=0,b=0;
            for (unsigned loc=0; loc<TS_SISTER_FX_LOCATION_COUNT; ++loc) {
                if (!(c->placement&(1u<<loc))) continue;
                float wet=0,x=0,y=0;
                switch(c->type) {
                case TS_SISTER_FX_REVERB:
                    wet=engine->reverb[slot][loc].mix_current;
                    x=engine->reverb[slot][loc].size_current;y=engine->reverb[slot][loc].decay_current;break;
                case TS_SISTER_FX_DELAY:
                    wet=engine->delay[slot][loc].mix_current;
                    x=engine->sample_rate?engine->delay[slot][loc].delay_current/engine->sample_rate:0;
                    y=engine->delay[slot][loc].feedback_current;break;
                case TS_SISTER_FX_DISTORTION:
                    wet=engine->distortion[slot][loc].mix_current;
                    x=engine->distortion[slot][loc].drive_current;y=engine->distortion[slot][loc].tone_current;break;
                case TS_SISTER_FX_TRANSIENT: {
                    const TsSisterTransientState *t=&engine->transient[slot][loc];
                    x=.5f+(float)t->dsp.attack_db/30;
                    y=.5f+(float)t->dsp.sustain_db/48;
                    wet=t->mix_current*fmaxf(fabsf(2*x-1),fabsf(2*y-1));break;
                }
                case TS_SISTER_FX_FERRITE:
                    wet=engine->ferrite[slot][loc].mix;break;
                case TS_SISTER_FX_FILTER:
                    wet=engine->filter[slot][loc].mix;
                    x=engine->filter[slot][loc].smooth[TS_CF_L_CUT];y=engine->filter[slot][loc].smooth[TS_CF_L_RES];break;
                case TS_SISTER_FX_GRAIN:
                    wet=engine->grain[slot][loc].mix_current;
                    x=engine->grain[slot][loc].size_current;y=engine->grain[slot][loc].density_current;break;
                default:break;
                }
                /* Multiple head placements are one effect, not extra loudness. */
                if (wet>mix) {mix=wet;a=x;b=y;}
            }
            float weight=master*clampf(s->engage.current,0,1)*clampf(mix,0,1);
            if(s->has_pending)weight*=side?s->morph.current:1-s->morph.current;
            if(s->retiring)weight*=1-s->removal.current;
            unsigned type=(unsigned)c->type-1;
            view.value[type][0]+=weight;
            view.value[type][1]+=weight*a;
            view.value[type][2]+=weight*b;
        }
    }
    return view;
}

float ts_sister_post_fx_master_engage(const TsSisterPostFxEngine *engine)
{
    return engine != NULL && engine->ready ?
        clampf(engine->master_engage.current, 0.0f, 1.0f) : 0.0f;
}

TsSisterFxTransitionStatus ts_sister_post_fx_transition_status(
    const TsSisterPostFxEngine *engine)
{
    TsSisterFxTransitionStatus effect =
        ts_sister_post_fx_effect_transition_status(engine);
    TsSisterFxTransitionStatus master =
        ts_sister_post_fx_master_transition_status(engine);
    return master.active ? master : effect;
}

TsSisterFxTransitionStatus ts_sister_post_fx_effect_transition_status(
    const TsSisterPostFxEngine *engine)
{
    const TsSisterFxRamp *latest = NULL;
    TsSisterFxTransitionStatus status = {
        1.0f, TS_SISTER_FX_TRANSITION_NONE, 0, 0, 0
    };
    if (engine == NULL || !engine->ready) return status;
    for (size_t slot = 0u; slot < TS_SISTER_FX_SLOT_COUNT; ++slot) {
        const TsSisterFxRamp *ramps[2] = {
            &engine->slot[slot].engage, &engine->slot[slot].morph
        };
        for (size_t kind = 0u; kind < 2u; ++kind) {
            if (ramps[kind]->remaining == 0u ||
                ramps[kind]->total == 0u) continue;
            if (latest == NULL || ramps[kind]->remaining > latest->remaining) {
                latest = ramps[kind];
                status.source = (TsSisterFxTransitionSource)(
                    TS_SISTER_FX_TRANSITION_SLOT_1 + slot);
                status.topology = kind == 1u;
            }
        }
    }
    if (latest == NULL) return status;
    status.active = 1;
    status.target_enabled = latest->target >= 0.5f;
    status.progress = clampf(
        1.0f - (float)latest->remaining / (float)latest->total,
        0.0f, 1.0f);
    return status;
}

TsSisterFxTransitionStatus ts_sister_post_fx_master_transition_status(
    const TsSisterPostFxEngine *engine)
{
    TsSisterFxTransitionStatus status = {
        1.0f, TS_SISTER_FX_TRANSITION_NONE, 0, 0, 0
    };
    if (engine == NULL || !engine->ready ||
        engine->master_engage.remaining == 0u ||
        engine->master_engage.total == 0u) return status;
    status.active = 1;
    status.source = TS_SISTER_FX_TRANSITION_MASTER;
    status.target_enabled = engine->master_engage.target >= 0.5f;
    status.progress = clampf(
        1.0f - (float)engine->master_engage.remaining /
               (float)engine->master_engage.total,
        0.0f, 1.0f);
    return status;
}

float ts_sister_post_fx_transition_progress(
    const TsSisterPostFxEngine *engine, int *active)
{
    TsSisterFxTransitionStatus status =
        ts_sister_post_fx_transition_status(engine);
    if (active != NULL) *active = status.active;
    return status.progress;
}

size_t ts_sister_post_fx_memory_bytes(const TsSisterPostFxEngine *engine)
{
    size_t bytes = 0u;
    if (engine == NULL) return 0u;
    for (size_t slot = 0u; slot < TS_SISTER_FX_SLOT_COUNT; ++slot)
        for (size_t location = 0u;
             location < TS_SISTER_FX_LOCATION_COUNT; ++location) {
            bytes += engine->resonator[slot][location].capacity*12*sizeof(float);
            bytes += engine->delay[slot][location].capacity_frames *
                     2u * sizeof(float);
            bytes += engine->grain[slot][location].capacity_frames *
                     2u * sizeof(float);
            for (size_t line = 0u; line < TS_SISTER_REVERB_LINES; ++line)
                bytes += engine->reverb[slot][location].line[line].capacity_frames *
                         2u * sizeof(float);
        }
    return bytes+ts_sister_sunvox_memory(engine);
}

/* Standalone Matrix nodes call the same DSP kernels as pedalboard slots. */
struct TsSisterSingleFx {
    TsSisterFxTiming timing;
    TsSisterFxSlotControls controls;
    union {
        TsSisterReverbState reverb;
        TsSisterDelayState delay;
        TsSisterDistortionState distortion;
        TsSisterGrainState grain;
        TsSisterTransientState transient;
        TsCharacterFilter filter;
        TsDispersion dispersion;
        TsAutoPan autopan;
        TsEffectEq eq;
        TsFerrite ferrite;
        TsResonator resonator;
    } state;
};
TsSisterSingleFx *ts_sister_single_fx_new(TsSisterFxType type,unsigned rate,uint32_t seed)
{
    if(type<=TS_SISTER_FX_EMPTY || type>=TS_SISTER_FX_TYPE_COUNT || rate<1000 || rate>384000)return NULL;
    TsSisterSingleFx *f=calloc(1,sizeof(*f));if(!f)return NULL;
    f->timing.sample_rate=rate;
#define FX_SMOOTH(n) f->timing.smooth_##n##ms=1-expf(-1.f/(.001f*(n)*rate))
    FX_SMOOTH(12);FX_SMOOTH(18);FX_SMOOTH(20);FX_SMOOTH(24);
    FX_SMOOTH(30);FX_SMOOTH(35);FX_SMOOTH(55);
#undef FX_SMOOTH
    f->controls=(TsSisterFxSlotControls){type,1,TS_SISTER_FX_PLACE_POST,0,.5f,.5f,.5f,1,0};
    int ok=1;
    switch(type) {
    case TS_SISTER_FX_FERRITE:ts_ferrite_init(&f->state.ferrite,rate);ts_ferrite_default(&f->controls.ferrite);break;
    case TS_SISTER_FX_EQ:ts_effect_eq_init(&f->state.eq,rate);ts_master_eq_default(&f->controls.eq);f->controls.eq.enabled=1;break;
    case TS_SISTER_FX_AUTOPAN:ts_autopan_init(&f->state.autopan,rate,seed);ts_autopan_settings_default(&f->controls.autopan);break;
    case TS_SISTER_FX_DISPERSION:ts_dispersion_init(&f->state.dispersion,rate);break;
    case TS_SISTER_FX_RESONATOR:ok=ts_resonator_init(&f->state.resonator,rate);break;
    case TS_SISTER_FX_REVERB:ok=reverb_init(&f->state.reverb,rate);break;
    case TS_SISTER_FX_DELAY:ok=delay_init_state(&f->state.delay,rate);break;
    case TS_SISTER_FX_GRAIN:ok=grain_init_state(&f->state.grain,rate,seed);break;
    case TS_SISTER_FX_DISTORTION:
        f->state.distortion.drive_current=.25f;f->state.distortion.tone_current=.55f;
        f->state.distortion.gain_current=f->state.distortion.gain_target=1;break;
    case TS_SISTER_FX_FILTER:
        ts_character_filter_default(&f->controls.filter);ts_character_filter_init(&f->state.filter,rate);break;
    case TS_SISTER_FX_TRANSIENT:
        ts_transient_init(&f->state.transient.dsp,rate);f->state.transient.response_cached=.5f;
        f->state.transient.gain_current=f->state.transient.gain_target=1;break;
    default:ok=0;break;
    }
    if(!ok){ts_sister_single_fx_free(f);return NULL;}return f;
}
void ts_sister_single_fx_free(TsSisterSingleFx *f)
{
    if(!f)return;
    if(f->controls.type==TS_SISTER_FX_REVERB)reverb_free(&f->state.reverb);
    if(f->controls.type==TS_SISTER_FX_DELAY)free(f->state.delay.data);
    if(f->controls.type==TS_SISTER_FX_GRAIN)free(f->state.grain.data);
    if(f->controls.type==TS_SISTER_FX_RESONATOR)ts_resonator_free(&f->state.resonator);
    free(f);
}
void ts_sister_single_fx_set(TsSisterSingleFx *f,const TsSisterFxSlotControls *c)
{
    if(!f || !c || c->type!=f->controls.type)return;
    f->controls=*c;
    if(c->type==TS_SISTER_FX_FERRITE && !ts_ferrite_valid(&f->controls.ferrite))ts_ferrite_default(&f->controls.ferrite);
    if(c->type==TS_SISTER_FX_AUTOPAN)ts_autopan_configure(&f->state.autopan,&c->autopan,c->parameter_a,c->parameter_b,c->parameter_c,c->mix,c->gain_db);
    ts_character_filter_sanitize(&f->controls.filter);f->controls.gain_db=clampf(c->gain_db,-12,12);
    f->controls.parameter_a=clampf(c->parameter_a,0,1);f->controls.parameter_b=clampf(c->parameter_b,0,1);
    f->controls.parameter_c=clampf(c->parameter_c,0,1);f->controls.mix=clampf(c->mix,0,1);
    f->controls.transient_power=c->transient_power>3?3:c->transient_power;
    if(!ts_transient_states_valid(f->controls.transient_power,&c->transient_states))
        memset(&f->controls.transient_states,0,sizeof(f->controls.transient_states));
}
void ts_sister_single_fx_transport(TsSisterSingleFx *f,double quarter,uint32_t serial)
{if(f && f->controls.type==TS_SISTER_FX_AUTOPAN)ts_autopan_transport(&f->state.autopan,quarter,serial);}
TsStereoFrame ts_sister_single_fx_process(TsSisterSingleFx *f,TsStereoFrame input,float gate)
{
    if(!f)return input;float direct=1;
    switch(f->controls.type) {
    case TS_SISTER_FX_FERRITE:ts_ferrite_process(&f->state.ferrite,&f->controls.ferrite,&input.l,&input.r,f->controls.mix,f->controls.gain_db,gate,&direct);return input;
    case TS_SISTER_FX_EQ:return ts_effect_eq_process(&f->state.eq,&f->controls.eq,ts_stereo_frame_sanitize_inline(input),f->controls.mix,f->controls.gain_db,gate,&direct);
    case TS_SISTER_FX_AUTOPAN:return ts_autopan_process(&f->state.autopan,ts_stereo_frame_sanitize_inline(input),gate,&direct);
    case TS_SISTER_FX_REVERB:return reverb_process(&f->timing,&f->state.reverb,&f->controls,input,gate,&direct,1);
    case TS_SISTER_FX_DELAY:return delay_process(&f->timing,&f->state.delay,&f->controls,input,gate,&direct,1);
    case TS_SISTER_FX_DISTORTION:return distortion_process(&f->timing,&f->state.distortion,&f->controls,input,gate,&direct);
    case TS_SISTER_FX_GRAIN:return grain_process(&f->timing,&f->state.grain,&f->controls,input,gate,&direct,1);
    case TS_SISTER_FX_DISPERSION:return ts_dispersion_process(&f->state.dispersion,input,f->controls.parameter_a,f->controls.parameter_b,f->controls.parameter_c,f->controls.mix,f->controls.gain_db,gate,&direct);
    case TS_SISTER_FX_RESONATOR:return ts_resonator_process(&f->state.resonator,input,f->controls.parameter_a,f->controls.parameter_b,f->controls.parameter_c,f->controls.mix,f->controls.gain_db,gate,&direct);
    case TS_SISTER_FX_FILTER:return ts_character_filter_process(&f->state.filter,&f->controls.filter,input,f->controls.mix,f->controls.gain_db,gate);
    case TS_SISTER_FX_TRANSIENT:return transient_process(&f->timing,&f->state.transient,&f->controls,input,gate,&direct);
    default:return input;
    }
}
void ts_sister_single_fx_process_span(TsSisterSingleFx *f,const TsStereoFrame *input,
    const float *gate,TsStereoFrame *output,unsigned frames)
{
    if(!f){memcpy(output,input,frames*sizeof(*output));return;}
    switch(f->controls.type) {
    case TS_SISTER_FX_FERRITE:
    case TS_SISTER_FX_EQ:for(unsigned j=0;j<frames;++j)output[j]=ts_sister_single_fx_process(f,input[j],gate[j]);break;
    case TS_SISTER_FX_AUTOPAN:for(unsigned j=0;j<frames;++j)output[j]=ts_autopan_process(&f->state.autopan,ts_stereo_frame_sanitize_inline(input[j]),gate[j],NULL);break;
    case TS_SISTER_FX_REVERB:for(unsigned j=0;j<frames;++j){float direct=1;output[j]=reverb_process(&f->timing,&f->state.reverb,&f->controls,input[j],gate[j],&direct,1);}break;
    case TS_SISTER_FX_DELAY:for(unsigned j=0;j<frames;++j){float direct=1;output[j]=delay_process(&f->timing,&f->state.delay,&f->controls,input[j],gate[j],&direct,1);}break;
    case TS_SISTER_FX_DISTORTION:for(unsigned j=0;j<frames;++j){float direct=1;output[j]=distortion_process(&f->timing,&f->state.distortion,&f->controls,input[j],gate[j],&direct);}break;
    case TS_SISTER_FX_GRAIN:for(unsigned j=0;j<frames;++j){float direct=1;output[j]=grain_process(&f->timing,&f->state.grain,&f->controls,input[j],gate[j],&direct,1);}break;
    case TS_SISTER_FX_DISPERSION:for(unsigned j=0;j<frames;++j){float direct=1;output[j]=ts_dispersion_process(&f->state.dispersion,input[j],f->controls.parameter_a,f->controls.parameter_b,f->controls.parameter_c,f->controls.mix,f->controls.gain_db,gate[j],&direct);}break;
    case TS_SISTER_FX_RESONATOR:for(unsigned j=0;j<frames;++j){float direct=1;output[j]=ts_resonator_process(&f->state.resonator,input[j],f->controls.parameter_a,f->controls.parameter_b,f->controls.parameter_c,f->controls.mix,f->controls.gain_db,gate[j],&direct);}break;
    case TS_SISTER_FX_FILTER:for(unsigned j=0;j<frames;++j){output[j]=ts_character_filter_process(&f->state.filter,&f->controls.filter,input[j],f->controls.mix,f->controls.gain_db,gate[j]);}break;
    case TS_SISTER_FX_TRANSIENT:for(unsigned j=0;j<frames;++j){float direct=1;output[j]=transient_process(&f->timing,&f->state.transient,&f->controls,input[j],gate[j],&direct);}break;
    default:for(unsigned j=0;j<frames;++j)output[j]=input[j];break;
    }
}
size_t ts_sister_single_fx_memory(const TsSisterSingleFx *f)
{
    if(!f)return 0;size_t n=sizeof(*f);
    if(f->controls.type==TS_SISTER_FX_REVERB)for(int i=0;i<TS_SISTER_REVERB_LINES;++i)n+=f->state.reverb.line[i].capacity_frames*2*sizeof(float);
    if(f->controls.type==TS_SISTER_FX_DELAY)n+=f->state.delay.capacity_frames*2*sizeof(float);
    if(f->controls.type==TS_SISTER_FX_GRAIN)n+=f->state.grain.capacity_frames*2*sizeof(float);
    if(f->controls.type==TS_SISTER_FX_RESONATOR)n+=f->state.resonator.capacity*12*sizeof(float);
    return n;
}
