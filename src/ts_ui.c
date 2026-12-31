#include "tapesister/profile.h"
#include "tapesister/ui.h"
#include "tapesister/spatial_ui.h"
#include "tapesister/source_route_ui.h"
#include "tapesister/input_monitor.h"
#include "tapesister/sister_ui.h"
#include "tapesister/version.h"
#include "tapesister/waveform_cache.h"

#include <math.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ts_sister_portal_mask.inc"
#include "ts_sister_spirit_mask.inc"

_Static_assert(sizeof(TAPESISTER_BUILD_MARKER) <=
                   TAPESISTER_BUILD_MARKER_MAX_CHARS + 1,
               "TAPESISTER_BUILD_MARKER must fit the six-character UI badge");

#define RGB(r,g,b) (0xff000000u | ((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(b))

static const TsPalette *render_palette;
static TsThemeGroup render_group = TS_THEME_CANVAS;
static TsWaveformCache waveform_caches[TS_UI_WAVEFORM_COUNT];
static int waveform_caches_initialized;

static void master_output_fader(TsFramebuffer *fb, float gain, int x, int y);
static void master_output_meter(TsFramebuffer *fb,
                                const TsUiMasterOutputStatus *output,
                                int x, int y);
static void master_output_diagnostic(char *label, size_t label_size,
                                     const TsUiMasterOutputStatus *output);

enum {
    TS_KEYBOARD_WHITE_COUNT = 20,
    TS_KEYBOARD_BLACK_COUNT = 14,
    TS_KEYBOARD_X = 10,
    TS_KEYBOARD_Y = 330,
    TS_KEYBOARD_RIGHT = 622,
    TS_KEYBOARD_WHITE_HEIGHT = 49,
    TS_KEYBOARD_BLACK_WIDTH = 22,
    TS_KEYBOARD_BLACK_HEIGHT = 31
};

typedef struct TsKeyboardLayout {
    int white_notes[TS_KEYBOARD_WHITE_COUNT];
    int black_notes[TS_KEYBOARD_BLACK_COUNT];
    int black_left[TS_KEYBOARD_BLACK_COUNT];
    int white_width;
    int white_count;
    int black_count;
} TsKeyboardLayout;

/* The lower-row overlap (, L . ; /) is documented in Quick Reference. */
static const char *const keyboard_key_labels[TS_KEYBOARD_NOTE_COUNT] = {
    "Z","S","X","D","C","V","G","B","H","N","J","M",
    "Q","2","W","3","E","R","5","T","6","Y","7","U",
    "I","9","O","0","P","[","=","]","ENT"
};

static int keyboard_note_is_black(int midi_note)
{
    int pitch_class = midi_note % 12;
    if (pitch_class < 0) pitch_class += 12;
    return pitch_class == 1 || pitch_class == 3 || pitch_class == 6 ||
           pitch_class == 8 || pitch_class == 10;
}

static void keyboard_layout(int keyboard_base_note, TsKeyboardLayout *layout)
{
    if (layout == NULL) return;
    memset(layout, 0, sizeof(*layout));
    int whites = 0;
    for (int note = 0; note < TS_KEYBOARD_NOTE_COUNT; ++note)
        whites += !keyboard_note_is_black(keyboard_base_note + note);
    layout->white_width = (TS_KEYBOARD_RIGHT - TS_KEYBOARD_X) / whites;
    for (int note = 0; note < TS_KEYBOARD_NOTE_COUNT; ++note) {
        if (keyboard_note_is_black(keyboard_base_note + note)) {
            int left = TS_KEYBOARD_X + layout->white_count * layout->white_width - TS_KEYBOARD_BLACK_WIDTH / 2;
            if (left < TS_KEYBOARD_X) left = TS_KEYBOARD_X;
            if (left + TS_KEYBOARD_BLACK_WIDTH > TS_KEYBOARD_RIGHT)
                left = TS_KEYBOARD_RIGHT - TS_KEYBOARD_BLACK_WIDTH;
            layout->black_notes[layout->black_count] = note;
            layout->black_left[layout->black_count++] = left;
        } else layout->white_notes[layout->white_count++] = note;
    }
}

void ts_ui_update_input_activity(TsUiState *ui,
                                 uint32_t hold_until_ms[8],
                                 uint32_t now_ms,
                                 uint32_t available_channels,
                                 uint32_t detected_mask)
{
    uint8_t held = 0u;
    if (ui == NULL || hold_until_ms == NULL) return;
    if (available_channels > TS_INPUT_DEVICE_CHANNEL_MAX)
        available_channels = 0u;
    for (uint32_t channel = 0u; channel < 8;
         ++channel) {
        uint32_t bit = UINT32_C(1) << channel;
        if (channel >= available_channels) {
            hold_until_ms[channel] = 0u;
        } else if ((detected_mask & bit) != 0u) {
            hold_until_ms[channel] =
                now_ms + TS_UI_INPUT_ACTIVITY_HOLD_MS;
        }
        if (channel < available_channels &&
            (int32_t)(hold_until_ms[channel] - now_ms) > 0)
            held |= (uint8_t)bit;
    }
    ui->input_available_channels = (uint8_t)available_channels;
    ui->input_activity_mask = held;
}

static TsWaveformCache *waveform_cache(TsUiWaveformKind kind)
{
    if (!waveform_caches_initialized) {
        for (int i = 0; i < TS_UI_WAVEFORM_COUNT; ++i)
            ts_waveform_cache_init(&waveform_caches[i]);
        waveform_caches_initialized = 1;
    }
    return kind >= 0 && kind < TS_UI_WAVEFORM_COUNT ?
           &waveform_caches[kind] : NULL;
}

void ts_ui_waveform_cache_invalidate(TsUiState *ui, TsUiWaveformKind kind)
{
    if (ui == NULL || kind < 0 || kind >= TS_UI_WAVEFORM_COUNT) return;
    ++ui->waveform_revisions[kind];
    if (ui->waveform_revisions[kind] == 0u)
        ui->waveform_revisions[kind] = 1u;
}

void ts_ui_waveform_cache_reset_counters(void)
{
    for (int i = 0; i < TS_UI_WAVEFORM_COUNT; ++i) {
        TsWaveformCache *cache = waveform_cache((TsUiWaveformKind)i);
        ts_waveform_cache_init(cache);
    }
}

uint64_t ts_ui_waveform_cache_rebuild_count(TsUiWaveformKind kind)
{
    TsWaveformCache *cache = waveform_cache(kind);
    return cache != NULL ? cache->rebuild_count : 0u;
}

static const TsPalette *active_palette(void)
{
    static TsPalette fallback;
    static int initialized;
    if (!initialized) {
        ts_palette_default(&fallback);
        initialized = 1;
    }
    return render_palette != NULL ? render_palette : &fallback;
}

#define PAL_TEXT (ts_theme_legacy(active_palette(), render_group, TS_COLOR_TEXT, TS_PALETTE_PATTERN_TEXT))
#define PAL_BLOCK (ts_theme_legacy(active_palette(), render_group, TS_COLOR_SELECTION, TS_PALETTE_BLOCK_MARK))
#define PAL_BLOCK_TEXT (ts_theme_legacy(active_palette(), render_group, TS_COLOR_SELECTEDTEXT, TS_PALETTE_TEXT_ON_BLOCK))
#define PAL_MOUSE (ts_theme_legacy(active_palette(), render_group, TS_COLOR_FOCUS, TS_PALETTE_MOUSE))
#define PAL_DESKTOP (ts_theme_legacy(active_palette(), render_group, TS_COLOR_BACKGROUND, TS_PALETTE_DESKTOP))
#define PAL_BUTTON (ts_theme_legacy(active_palette(), render_group, TS_COLOR_CONTROL, TS_PALETTE_BUTTONS))
#define PAL_NOTE (ts_theme_legacy(active_palette(), render_group, TS_COLOR_DATA1, TS_PALETTE_PATTERN_NOTE))
#define PAL_INSTRUMENT (ts_theme_legacy(active_palette(), render_group, TS_COLOR_DATA4, TS_PALETTE_PATTERN_INSTRUMENT))
#define PAL_VOLUME (ts_theme_legacy(active_palette(), render_group, TS_COLOR_DATA5, TS_PALETTE_PATTERN_VOLUME))
#define PAL_TUNING (ts_theme_legacy(active_palette(), render_group, TS_COLOR_DATA3, TS_PALETTE_PATTERN_TUNING))
#define PAL_EFFECT (ts_theme_legacy(active_palette(), render_group, TS_COLOR_DATA2, TS_PALETTE_PATTERN_EFFECT))
#define PAL_WAVE_SELECTION (ts_theme_legacy(active_palette(), render_group, TS_COLOR_SELECTION, TS_PALETTE_WAVE_SELECTION))
#define PAL_ACTIVE_TILE (ts_theme_legacy(active_palette(), render_group, TS_COLOR_FOCUS, TS_PALETTE_ACTIVE_TILE))
#define PAL_WAVE_LEFT (ts_theme_legacy(active_palette(), render_group, TS_COLOR_DATA1, TS_PALETTE_STEREO_WAVE_LEFT))
#define PAL_WAVE_RIGHT (ts_theme_legacy(active_palette(), render_group, TS_COLOR_DATA2, TS_PALETTE_STEREO_WAVE_RIGHT))
#define PAL_WAVE_SUM (ts_theme_legacy(active_palette(), render_group, TS_COLOR_DATA4, TS_PALETTE_STEREO_WAVE_SUM))

#ifndef TS_MIDI_LEARN_AVAILABLE_COLOR
#define TS_MIDI_LEARN_AVAILABLE_COLOR (ts_theme_color(active_palette(), TS_THEME_MIDI, TS_COLOR_DATA2, 0xff35ffffu))
#endif
#ifndef TS_MIDI_LEARN_MAPPED_COLOR
#define TS_MIDI_LEARN_MAPPED_COLOR (ts_theme_color(active_palette(), TS_THEME_MIDI, TS_COLOR_DATA3, 0xff258cffu))
#endif
#ifndef TS_MIDI_LEARN_SELECTED_COLOR
#define TS_MIDI_LEARN_SELECTED_COLOR (ts_theme_color(active_palette(), TS_THEME_MIDI, TS_COLOR_FOCUS, 0xffd8ffffu))
#endif

int ts_ui_logo_contains(int x, int y)
{
    return x >= 0 && x < 160 && y >= 0 && y < 32;
}

int ts_ui_fm_background_click_allowed(const TsUiState *ui, int x, int y)
{
    if (ui == NULL || !ui->fm_open || ui->fm_bank_choice_open ||
        ui->fm_full_choice_open)
        return 0;
    return ts_ui_logo_contains(x, y) ||
           (ui->show_keyboard && ts_ui_key_from_point(x, y) >= 0) ||
           (!ui->show_keyboard && !ui->show_recipes &&
            !ui->show_ingredients && ts_ui_bank_slot_from_point(x, y) >= 0);
}

int ts_ui_wheel_guard_accept(TsUiWheelGuard *guard, int target,
                             uint32_t now_ms)
{
    uint32_t elapsed;
    if (guard == NULL || target < 0) return 0;
    if (!guard->active) {
        guard->target = target;
        guard->last_event_ms = now_ms;
        guard->active = 1;
        return 1;
    }
    elapsed = now_ms - guard->last_event_ms;
    if (guard->suppress_until_quiet) {
        if (elapsed < TS_UI_WHEEL_HANDOFF_QUIET_MS) {
            /* Residual events extend the block until the stream really ends. */
            guard->last_event_ms = now_ms;
            return 0;
        }
        guard->suppress_until_quiet = 0;
    }
    if (target != guard->target && elapsed < TS_UI_WHEEL_HANDOFF_QUIET_MS) {
        /* Briefly protect the previous control, but do not let rejected
           events prolong the handoff forever while the performer scrolls. */
        return 0;
    }
    guard->target = target;
    guard->last_event_ms = now_ms;
    return 1;
}

void ts_ui_wheel_guard_interrupt(TsUiWheelGuard *guard, uint32_t now_ms)
{
    if (guard == NULL) return;
    guard->last_event_ms = now_ms;
    guard->active = 1;
    guard->suppress_until_quiet = 1;
}

void ts_ui_pointer_drag_begin(TsUiPointerDrag *drag, int target,
                              uint32_t button_mask)
{
    if (drag == NULL) return;
    drag->target = target;
    drag->button_mask = button_mask;
    drag->active = target >= 0 && button_mask != 0u;
}

void ts_ui_pointer_drag_cancel(TsUiPointerDrag *drag)
{
    if (drag == NULL) return;
    drag->target = -1;
    drag->button_mask = 0u;
    drag->active = 0;
}

int ts_ui_pointer_drag_accept_motion(TsUiPointerDrag *drag, int target,
                                     uint32_t button_state)
{
    if (drag == NULL || !drag->active) return 0;
    if ((button_state & drag->button_mask) == 0u) {
        ts_ui_pointer_drag_cancel(drag);
        return 0;
    }
    return target == drag->target;
}

int ts_ui_waveform_mode_contains(int x, int y)
{
    return x >= 600 && x < 624 && y >= 43 && y < 60;
}

typedef struct {
    int x;
    int width;
    const char *label;
} TsPanelButton;

static const TsPanelButton config_buttons[] = {
    {20, 96, "SAVE CONFIG"}, {121, 76, "USE CWD"},
    {202, 76, "PALETTE"}, {283, 68, "CANCEL"}, {356, 104, "TRANSPORT"}
};

static const TsPanelButton palette_buttons[] = {
    {20, 96, "LOAD SHARED"}, {121, 96, "SAVE SHARED"},
    {222, 61, "RESET"}, {288, 54, "DONE"}, {347, 66, "CANCEL"}
};

typedef struct {
    TsUiWaveAction action;
    int x;
    int width;
    const char *label;
} TsWaveButton;

static const TsWaveButton wave_buttons[] = {
    {TS_UI_WAVE_ACTION_PLAY_ALL, 10, 58, "PLAY ALL"},
    {TS_UI_WAVE_ACTION_PLAY_SELECTION, 70, 58, "PLAY SEL"},
    {TS_UI_WAVE_ACTION_PLAY_VIEW, 130, 64, "PLAY VIEW"},
    {TS_UI_WAVE_ACTION_CROP, 196, 36, "CROP"},
    {TS_UI_WAVE_ACTION_ZOOM_SELECTION, 234, 58, "ZOOM SEL"},
    {TS_UI_WAVE_ACTION_SELECT_ALL, 294, 52, "SEL ALL"},
    {TS_UI_WAVE_ACTION_SELECT_WAVE, 348, 58, "SEL WAVE"},
    {TS_UI_WAVE_ACTION_SELECT_VIEW, 408, 58, "SEL VIEW"},
    {TS_UI_WAVE_ACTION_SHOW_ALL, 468, 58, "SHOW ALL"},
    {TS_UI_WAVE_ACTION_CLEAR_ALL, 528, 64, "CLEAR ALL"},
    {TS_UI_WAVE_ACTION_CYCLE_PANEL, 594, 36, "BANK"}
};

enum {
    TS_CANVAS_CONTROLS_Y = TS_WAVE_Y + TS_WAVE_H - 19,
    TS_CANVAS_CONTROLS_H = 17,
    TS_CANVAS_DRAW_X = TS_WAVE_X + TS_WAVE_W - 54,
    TS_CANVAS_DRAW_Y = TS_WAVE_Y + 4,
    TS_CANVAS_DRAW_W = 50,
    TS_CANVAS_READOUT_GAP = 8,
    TS_CANVAS_LEFT_HANDLE_X = TS_WAVE_X + 3,
    TS_CANVAS_RIGHT_HANDLE_X = TS_WAVE_X + TS_WAVE_W - 11,
    TS_CANVAS_HANDLE_Y = TS_WAVE_Y + 48,
    TS_CANVAS_HANDLE_W = 8,
    TS_CANVAS_HANDLE_H = 36
};

enum {
    TS_TUNE_MATERIAL_SEMI_DOWN_X = 10,
    TS_TUNE_MATERIAL_SEMI_UP_X = 66,
    TS_TUNE_MATERIAL_CENT_DOWN_X = 122,
    TS_TUNE_MATERIAL_CENT_UP_X = 168,
    TS_TUNE_REFERENCE_DOWN_X = 214,
    TS_TUNE_REFERENCE_NOTE_X = 252,
    TS_TUNE_REFERENCE_UP_X = 320,
    TS_TUNE_REFERENCE_FINE_X = 358,
    TS_TUNE_REFERENCE_TONE_X = 438,
    TS_TUNE_REFERENCE_VOLUME_X = 514,
    TS_TUNE_DETECT_X = 572
};

static int sample_tile_number(const TsUiState *ui,int slot)
{
    return slot+1+((ui->external_record_bank || ui->mosaic_editing)?0:ui->sample_page*TS_BANK_SLOT_COUNT);
}

static void clear(TsFramebuffer *fb, uint32_t color)
{
    for (int i = 0; i < TS_UI_WIDTH * TS_UI_HEIGHT; ++i) fb->pixels[i] = color;
}

static void rect(TsFramebuffer *fb, int x, int y, int w, int h, uint32_t color)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > TS_UI_WIDTH) w = TS_UI_WIDTH - x;
    if (y + h > TS_UI_HEIGHT) h = TS_UI_HEIGHT - y;
    if (w <= 0 || h <= 0) return;
    for (int py = y; py < y + h; ++py)
        for (int px = x; px < x + w; ++px) fb->pixels[py * TS_UI_WIDTH + px] = color;
}

void ts_ui_draw_tile_state_borders(TsFramebuffer *fb, int slot,
                                   int active, int sister_source,
                                   const TsPalette *palette)
{
    int x;
    int y;
    uint32_t active_color;
    if (fb == NULL || palette == NULL || slot < 0 ||
        slot >= TS_BANK_SLOT_COUNT || (!active && !sister_source)) return;
    x = 10 + (slot % 8) * 77;
    y = 330 + (slot / 8) * 25;
    active_color = ts_theme_legacy(palette,TS_THEME_CANVAS,TS_COLOR_FOCUS,TS_PALETTE_ACTIVE_TILE);
    if (sister_source) {
        uint32_t horizontal =
            ts_theme_legacy(palette,TS_THEME_CANVAS,TS_COLOR_DATA1,TS_PALETTE_SISTER_SOURCE_HORIZONTAL);
        uint32_t vertical =
            ts_theme_legacy(palette,TS_THEME_CANVAS,TS_COLOR_DATA2,TS_PALETTE_SISTER_SOURCE_VERTICAL);
        rect(fb, x - 2, y - 2, 76, 2, horizontal);
        rect(fb, x - 2, y + 23, 76, 2, horizontal);
        rect(fb, x - 2, y, 2, 23, vertical);
        rect(fb, x + 72, y, 2, 23, vertical);
    }
    if (active && sister_source) {
        rect(fb, x + 1, y + 1, 70, 1, active_color);
        rect(fb, x + 1, y + 21, 70, 1, active_color);
        rect(fb, x + 1, y + 1, 1, 21, active_color);
        rect(fb, x + 70, y + 1, 1, 21, active_color);
    } else if (active) {
        rect(fb, x - 2, y - 2, 76, 3, active_color);
        rect(fb, x - 2, y + 22, 76, 3, active_color);
        rect(fb, x - 2, y - 2, 3, 27, active_color);
        rect(fb, x + 71, y - 2, 3, 27, active_color);
    }
}

static void wave_rect(TsFramebuffer *fb, int x, int y, int w, int h, uint32_t color)
{
    if (x < TS_WAVE_X) { w -= TS_WAVE_X - x; x = TS_WAVE_X; }
    if (y < TS_WAVE_Y) { h -= TS_WAVE_Y - y; y = TS_WAVE_Y; }
    if (x + w > TS_WAVE_X + TS_WAVE_W) w = TS_WAVE_X + TS_WAVE_W - x;
    if (y + h > TS_WAVE_Y + TS_WAVE_H) h = TS_WAVE_Y + TS_WAVE_H - y;
    if (w > 0 && h > 0) rect(fb, x, y, w, h, color);
}

static void recording_button_outline(TsFramebuffer *fb, int x, int y,
                                     int w, int h, int visible)
{
    if (fb == NULL || !visible) return;
    /* Match the hollow active-tile frame so a live print remains obvious
       even when the operator is watching the waveform instead of status. */
    rect(fb, x - 2, y - 2, w + 4, 3, PAL_ACTIVE_TILE);
    rect(fb, x - 2, y + h, w + 4, 3, PAL_ACTIVE_TILE);
    rect(fb, x - 2, y - 2, 3, h + 5, PAL_ACTIVE_TILE);
    rect(fb, x + w - 1, y - 2, 3, h + 5, PAL_ACTIVE_TILE);
}

static uint32_t blend_color(uint32_t background, uint32_t foreground,
                            unsigned foreground_percent)
{
    unsigned background_percent;
    unsigned red;
    unsigned green;
    unsigned blue;
    if (foreground_percent > 100u) foreground_percent = 100u;
    background_percent = 100u - foreground_percent;
    red = (((background >> 16) & 0xffu) * background_percent +
           ((foreground >> 16) & 0xffu) * foreground_percent) / 100u;
    green = (((background >> 8) & 0xffu) * background_percent +
             ((foreground >> 8) & 0xffu) * foreground_percent) / 100u;
    blue = ((background & 0xffu) * background_percent +
            (foreground & 0xffu) * foreground_percent) / 100u;
    return RGB(red, green, blue);
}

static void wave_blend_rect(TsFramebuffer *fb, int x, int y, int w, int h,
                            uint32_t color, unsigned opacity_percent)
{
    if (x < TS_WAVE_X) { w -= TS_WAVE_X - x; x = TS_WAVE_X; }
    if (y < TS_WAVE_Y) { h -= TS_WAVE_Y - y; y = TS_WAVE_Y; }
    if (x + w > TS_WAVE_X + TS_WAVE_W) w = TS_WAVE_X + TS_WAVE_W - x;
    if (y + h > TS_WAVE_Y + TS_WAVE_H) h = TS_WAVE_Y + TS_WAVE_H - y;
    if (w <= 0 || h <= 0) return;
    for (int py = y; py < y + h; ++py)
        for (int px = x; px < x + w; ++px) {
            size_t at = (size_t)py * TS_UI_WIDTH + (size_t)px;
            fb->pixels[at] = blend_color(fb->pixels[at], color, opacity_percent);
        }
}

static void wave_line(TsFramebuffer *fb, int x0, int y0, int x1, int y1, uint32_t color)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1;
    int sx = x0 < x1 ? 1 : -1;
    int dy = -(y1 > y0 ? y1 - y0 : y0 - y1);
    int sy = y0 < y1 ? 1 : -1;
    int error = dx + dy;
    for (;;) {
        if (x0 >= TS_WAVE_X && x0 < TS_WAVE_X + TS_WAVE_W &&
            y0 >= TS_WAVE_Y && y0 < TS_WAVE_Y + TS_WAVE_H)
            fb->pixels[y0 * TS_UI_WIDTH + x0] = color;
        if (x0 == x1 && y0 == y1) break;
        {
            int twice = error * 2;
            if (twice >= dy) { error += dy; x0 += sx; }
            if (twice <= dx) { error += dx; y0 += sy; }
        }
    }
}

static void ui_line(TsFramebuffer *fb, int x0, int y0, int x1, int y1,
                    uint32_t color)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1;
    int sx = x0 < x1 ? 1 : -1;
    int dy = -(y1 > y0 ? y1 - y0 : y0 - y1);
    int sy = y0 < y1 ? 1 : -1;
    int error = dx + dy;
    if (fb == NULL) return;
    for (;;) {
        if (x0 >= 0 && x0 < TS_UI_WIDTH && y0 >= 0 && y0 < TS_UI_HEIGHT)
            fb->pixels[y0 * TS_UI_WIDTH + x0] = color;
        if (x0 == x1 && y0 == y1) break;
        {
            int twice = error * 2;
            if (twice >= dy) { error += dy; x0 += sx; }
            if (twice <= dx) { error += dx; y0 += sy; }
        }
    }
}

static void ui_marker(TsFramebuffer *fb, int x, int y, uint32_t color)
{
    rect(fb, x - 2, y - 1, 5, 3, color);
    rect(fb, x - 1, y - 2, 3, 5, color);
}

const char *ts_ui_glyph(char c)
{
    switch (c) {
    case 'a': return "00000000000111000001011111000101111";
    case 'b': return "10000100001011011001100011000111110";
    case 'c': return "00000000000111110000100001000001111";
    case 'd': return "00001000010110110011100011000101111";
    case 'e': return "00000000000111010001111111000001111";
    case 'f': return "00110010010100011100010000100001000";
    case 'g': return "00000011111000110001011110000101110";
    case 'h': return "10000100001011011001100011000110001";
    case 'i': return "00100000000110000100001000010001110";
    case 'j': return "00010000000011000010000101001001100";
    case 'k': return "10000100001001010100110001010010010";
    case 'l': return "01100001000010000100001000010001110";
    case 'm': return "00000000001101010101101011010110101";
    case 'n': return "00000000001011011001100011000110001";
    case 'o': return "00000000000111010001100011000101110";
    case 'p': return "00000111101000110001111101000010000";
    case 'q': return "00000011111000110001011110000100001";
    case 'r': return "00000000001011111000100001000010000";
    case 's': return "00000000000111110000011100000111110";
    case 't': return "01000010001110001000010000100100110";
    case 'u': return "00000000001000110001100011001101101";
    case 'v': return "00000000001000110001100010101000100";
    case 'w': return "00000000001000110001101011010101010";
    case 'x': return "00000000001000101010001000101010001";
    case 'y': return "00000100011000110001011110000101110";
    case 'z': return "00000000001111100010001000100011111";
    case '!': return "00100001000010000100001000000000100";
    case '"': return "01010010100101000000000000000000000";
    case '$': return "00100011111010001110001011111000100";
    case '%': return "11001110100010001000101100011000000";
    case '&': return "01100100101010001000101011001001101";
    case '\'': return "00100001000100000000000000000000000";
    case '(': return "00010001000100001000010000010000010";
    case ')': return "01000001000001000010000100010001000";
    case '*': return "00000101010111011111011101010100000";
    case ',': return "00000000000000000000001000010001000";
    case ';': return "00000001000010000000001000010001000";
    case '=': return "00000000001111100000111110000000000";
    case '?': return "01110100010000100010001000000000100";
    case '@': return "01110100011011110101101111000001110";
    case '[': return "01110010000100001000010000100001110";
    case ']': return "01110000100001000010000100001001110";
    case '^': return "00100010101000100000000000000000000";
    case '`': return "01000001000001000000000000000000000";
    case '{': return "00010001000010001000001000010000010";
    case '}': return "01000001000010000010001000010001000";
    case '|': return "00100001000010000100001000010000100";
    case 'A': return "01110100011000111111100011000110001";
    case 'B': return "11110100011000111110100011000111110";
    case 'C': return "01111100001000010000100001000001111";
    case 'D': return "11110100011000110001100011000111110";
    case 'E': return "11111100001000011110100001000011111";
    case 'F': return "11111100001000011110100001000010000";
    case 'G': return "01111100001000010111100011000101111";
    case 'H': return "10001100011000111111100011000110001";
    case 'I': return "11111001000010000100001000010011111";
    case 'J': return "00111000100001000010000101001001100";
    case 'K': return "10001100101010011000101001001010001";
    case 'L': return "10000100001000010000100001000011111";
    case 'M': return "10001110111010110101100011000110001";
    case 'N': return "10001110011010110011100011000110001";
    case 'O': return "01110100011000110001100011000101110";
    case 'P': return "11110100011000111110100001000010000";
    case 'Q': return "01110100011000110001101011001001101";
    case 'R': return "11110100011000111110101001001010001";
    case 'S': return "01111100001000001110000010000111110";
    case 'T': return "11111001000010000100001000010000100";
    case 'U': return "10001100011000110001100011000101110";
    case 'V': return "10001100011000110001100010101000100";
    case 'W': return "10001100011000110101101011010101010";
    case 'X': return "10001100010101000100010101000110001";
    case 'Y': return "10001100010101000100001000010000100";
    case 'Z': return "11111000010001000100010001000011111";
    case '0': return "01110100011001110101110011000101110";
    case '1': return "00100011000010000100001000010001110";
    case '2': return "01110100010000100010001000100011111";
    case '3': return "11110000010000101110000010000111110";
    case '4': return "00010001100101010010111110001000010";
    case '5': return "11111100001000011110000010000111110";
    case '6': return "01110100001000011110100011000101110";
    case '7': return "11111000010001000100010000100001000";
    case '8': return "01110100011000101110100011000101110";
    case '9': return "01110100011000101111000010000101110";
    case '.': return "00000000000000000000000000010000100";
    case ':': return "00000001000010000000001000010000000";
    case '-': return "00000000000000011111000000000000000";
    case '+': return "00000001000010011111001000010000000";
    case '<': return "00001000100100010000010000001000001";
    case '>': return "10000010000001000001000100100010000";
    case '#': return "01010010101111101010111110101000000";
    case '/': return "00001000100001000100010001000010000";
    case '\\': return "10000010000010000100000100000100001";
    case '~': return "00000000000100110110000000000000000";
    case '_': return "00000000000000000000000000000011111";
    default:  return "00000000000000000000000000000000000";
    }
}

static const char *glyph(char c){return ts_ui_glyph(c);}

static void text(TsFramebuffer *fb, int x, int y, const char *value, uint32_t color, int scale)
{
    for (; *value; ++value, x += 6 * scale) {
        char c = *value >= 'a' && *value <= 'z' ? (char)(*value - 32) : *value;
        const char *bits = ts_ui_glyph(c);
        for (int gy = 0; gy < 7; ++gy)
            for (int gx = 0; gx < 5; ++gx)
                if (bits[gy * 5 + gx] == '1')
                    rect(fb, x + gx * scale, y + gy * scale, scale, scale, color);
    }
}

static void text_case(TsFramebuffer *fb, int x, int y, const char *value, uint32_t color, int scale)
{
    for (; *value; ++value, x += 6 * scale) {
        char c = *value;
        const char *bits = ts_ui_glyph(c);
        for (int gy = 0; gy < 7; ++gy)
            for (int gx = 0; gx < 5; ++gx)
                if (bits[gy * 5 + gx] == '1')
                    rect(fb, x + gx * scale, y + gy * scale, scale, scale, color);
    }
}

static void wave_text(TsFramebuffer *fb, int x, int y, const char *value,
                      uint32_t color, int scale)
{
    for (; *value; ++value, x += 6 * scale) {
        char c = *value >= 'a' && *value <= 'z' ? (char)(*value - 32) : *value;
        const char *bits = ts_ui_glyph(c);
        for (int gy = 0; gy < 7; ++gy)
            for (int gx = 0; gx < 5; ++gx)
                if (bits[gy * 5 + gx] == '1')
                    wave_rect(fb, x + gx * scale, y + gy * scale,
                              scale, scale, color);
    }
}

static uint32_t contrast_color(uint32_t base, int contrast, float scale)
{
    float exponent;
    float multiplier;
    int red;
    int green;
    int blue;
    if (contrast < 1) contrast = 1;
    if (contrast > 100) contrast = 100;
    exponent = (float)contrast / 40.0f;
    multiplier = powf(scale, exponent);
    red = (int)((float)((base >> 16) & 0xffu) * multiplier + 0.5f);
    green = (int)((float)((base >> 8) & 0xffu) * multiplier + 0.5f);
    blue = (int)((float)(base & 0xffu) * multiplier + 0.5f);
    if (red > 255) red = 255;
    if (green > 255) green = 255;
    if (blue > 255) blue = 255;
    return RGB(red, green, blue);
}

static uint32_t palette_blend(uint32_t background, uint32_t foreground,
                              int percent)
{
    uint32_t red;
    uint32_t green;
    uint32_t blue;
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    red = (((background >> 16) & 0xffu) * (uint32_t)(100 - percent) +
           ((foreground >> 16) & 0xffu) * (uint32_t)percent) / 100u;
    green = (((background >> 8) & 0xffu) * (uint32_t)(100 - percent) +
             ((foreground >> 8) & 0xffu) * (uint32_t)percent) / 100u;
    blue = ((background & 0xffu) * (uint32_t)(100 - percent) +
            (foreground & 0xffu) * (uint32_t)percent) / 100u;
    return 0xff000000u | (red << 16) | (green << 8) | blue;
}

enum {
    MIDI_LEARN_AVAILABLE = 0,
    MIDI_LEARN_MAPPED,
    MIDI_LEARN_SELECTED
};

static uint32_t midi_learn_color(int state)
{
    if (state == MIDI_LEARN_SELECTED) return TS_MIDI_LEARN_SELECTED_COLOR;
    if (state == MIDI_LEARN_MAPPED) return TS_MIDI_LEARN_MAPPED_COLOR;
    return TS_MIDI_LEARN_AVAILABLE_COLOR;
}

static int midi_learn_target_state(const TsMidiMap *map, const char *pending,
                                   const char *target)
{
    if (pending != NULL && strcmp(pending, target) == 0)
        return MIDI_LEARN_SELECTED;
    if (ts_midi_map_find_target_const(map, target) != NULL)
        return MIDI_LEARN_MAPPED;
    return MIDI_LEARN_AVAILABLE;
}

static void midi_learn_tint(TsFramebuffer *fb, int x, int y, int w, int h,
                            int state)
{
    uint32_t color = midi_learn_color(state);
    if (fb == NULL) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > TS_UI_WIDTH) w = TS_UI_WIDTH - x;
    if (y + h > TS_UI_HEIGHT) h = TS_UI_HEIGHT - y;
    if (w <= 0 || h <= 0) return;
    for (int row = 0; row < h; ++row)
        for (int column = 0; column < w; ++column) {
            int border = row < 2 || row >= h - 2 || column < 2 ||
                         column >= w - 2;
            if (!border && ((row + column) & 1) != 0) continue;
            if (border && state == MIDI_LEARN_AVAILABLE &&
                ((row + column) & 1) != 0) continue;
            fb->pixels[(y + row) * TS_UI_WIDTH + x + column] =
                palette_blend(
                    fb->pixels[(y + row) * TS_UI_WIDTH + x + column],
                    color,
                    border && state != MIDI_LEARN_AVAILABLE ? 100 :
                    state == MIDI_LEARN_SELECTED ? 82 : 55);
        }
}

void ts_ui_mosaic_live_origin(const TsUiState *ui,int *x,int *y)
{
    int px=ui->config.mosaic_looper_x,py=ui->config.mosaic_looper_y;
    *x=px<0?TS_MOSAIC_LIVE_X:px>TS_UI_WIDTH-TS_MOSAIC_LIVE_W?TS_UI_WIDTH-TS_MOSAIC_LIVE_W:px;
    *y=py<0?TS_MOSAIC_LIVE_Y:py<32?32:py>TS_UI_HEIGHT-TS_MOSAIC_LIVE_H?TS_UI_HEIGHT-TS_MOSAIC_LIVE_H:py;
}
void ts_ui_mosaic_live_circle_scale(const TsUiState *ui,double *x,double *y)
{
    double sx=ui->mosaic_live_output_width>0?(double)ui->mosaic_live_output_width/TS_UI_WIDTH:1;
    double sy=ui->mosaic_live_output_height>0?(double)ui->mosaic_live_output_height/TS_UI_HEIGHT:1;
    double uniform=fmin(sx,sy);*x=uniform/sx;*y=uniform/sy;
}
const char *ts_ui_mosaic_live_transport_command(int index)
{
    static const char *commands[]={"cycle","previous_loop","play","stop_capture","halt","next_loop","finish_sequence"};
    return index>=0 && index<TS_MOSAIC_LIVE_TRANSPORT_COUNT?commands[index]:NULL;
}
int ts_ui_mosaic_sequence_list(const TsUiState *ui,int *slots)
{
    const TsMosaic *m=ui->mosaic;int count=ts_mosaic_sequence_order(m,slots);
    for(int i=0;i<TS_MOSAIC_EVENTS;++i)if(m->events[i].id && m->events[i].live &&
        !m->events[i].source->pattern && m->events[i].live_order<0)slots[count++]=i;
    return count;
}
const char *ts_ui_mosaic_live_help(const char *command)
{
    if(!command)return "DRAG HEADER / DOUBLE CLICK TO DOCK";
    if(!strcmp(command,"cycle"))return "CYCLE / CONTINUE SEQUENCE";
    if(!strcmp(command,"finish_sequence"))return "FINISH THIS SEQUENCE PASS";
    if(!strcmp(command,"primary"))return "RECORD / NEXT LAYER";
    if(!strcmp(command,"first_loop"))return "FIRST LOOP / PLAY";
    if(!strcmp(command,"previous_loop"))return "PREVIOUS LOOP / PLAY";
    if(!strcmp(command,"next_loop"))return "NEXT LOOP / PLAY";
    if(!strcmp(command,"last_loop"))return "LAST LOOP / PLAY";
    if(!strcmp(command,"play"))return "PLAY SELECTED / ALL";
    if(!strcmp(command,"stop_capture"))return "PAUSE / STOP RECORDING";
    if(!strcmp(command,"halt"))return "STOP RECORDING + ALL LOOPS";
    if(!strcmp(command,"scope"))return "PLAY / STOP / FINISH SCOPE";
    if(!strcmp(command,"stop_all"))return "STOP ALL LOOP PLAYERS";
    if(!strcmp(command,"finish_all"))return "FADE ALL LOOP PLAYERS";
    if(!strcmp(command,"stop_one"))return "STOP SELECTED LOOP";
    if(!strcmp(command,"stop"))return "STOP SELECTED / SEQ IF OWNED";
    if(!strcmp(command,"finish_loop"))return "FADE SELECTED LOOP";
    if(!strcmp(command,"finish_fade"))return "FADE CLICK / WHEEL / RESET";
    if(!strcmp(command,"role"))return "TIMELINE / LOOP EVENT";
    return "LOOPER PERFORMANCE CONTROL";
}
int ts_ui_mosaic_live_contains(const TsUiState *ui,int x,int y)
{
    if(!ui || !ui->mosaic_live_open)return 0;
    int px,py;ts_ui_mosaic_live_origin(ui,&px,&py);
    return ui->mosaic_live_advanced?x>=120 && x<630 && y>=78 && y<350:
        x>=px && x<px+TS_MOSAIC_LIVE_W && y>=py && y<py+TS_MOSAIC_LIVE_H;
}
/* Share performance hit regions between normal input and MIDI Learn. The
   central primary target always starts/advances continuous separate layers. */
const char *ts_ui_mosaic_live_command_at(const TsUiState *ui,int x,int y)
{
    if(!ts_ui_mosaic_live_contains(ui,x,y))return NULL;
    if(!ui->mosaic_live_advanced) {
        int px,py;ts_ui_mosaic_live_origin(ui,&px,&py);x-=px;y-=py;
        double sx,sy;ts_ui_mosaic_live_circle_scale(ui,&sx,&sy);
        double dx=(x-83)/sx,dy=(y-86)/sy;
        if(dx*dx+dy*dy<=TS_MOSAIC_LIVE_RADIUS*TS_MOSAIC_LIVE_RADIUS)return "primary";
        if(y>=TS_MOSAIC_LIVE_TRANSPORT_Y && y<TS_MOSAIC_LIVE_TRANSPORT_Y+TS_MOSAIC_LIVE_TRANSPORT_H && x>=8) {
            int index=(x-8)/TS_MOSAIC_LIVE_TRANSPORT_STEP;
            if((x-8)%TS_MOSAIC_LIVE_TRANSPORT_STEP<TS_MOSAIC_LIVE_TRANSPORT_W)
                return ts_ui_mosaic_live_transport_command(index);
        }
        if(y>=220 && y<236) {
            if(x>=8 && x<80)return "scope";
            if(x>=86 && x<158)return "role";
        }
        if(y>=TS_MOSAIC_LIVE_SELECTED_Y && y<TS_MOSAIC_LIVE_SELECTED_Y+16) {
            if(x>=8 && x<80)return ui->mosaic_live_play_all?"stop_all":"stop_one";
            if(x>=86 && x<158)return ui->mosaic_live_play_all?"finish_all":"finish_loop";
        }
        if(y>=TS_MOSAIC_LIVE_FADE_Y && y<TS_MOSAIC_LIVE_FADE_Y+16 && x>=8 && x<158)
            return "finish_fade";
    } else if(ui->mosaic_live_advanced==2) {
        if(y>=84 && y<100 && x>=500 && x<608)return "capture_setup";
        if(y>=106 && y<122) {
            if(x>=132 && x<224)return "sequence_all";
            if(x>=232 && x<392)return "sequence_member";
            if(x>=402 && x<490)return "sequence_up";
            if(x>=500 && x<608)return "sequence_down";
        }
        if(y>=240 && y<256) {
            if(x>=132 && x<282)return "step_length";
            if(x>=292 && x<442)return "length_mode";
            if(x>=452 && x<608)return "step_fade";
        }
        if(y>=268 && y<284) {
            if(x>=132 && x<282)return "finish_fade";
            if(x>=292 && x<442)return "finish_loop";
        }
        if(y>=310 && y<326) {
            if(x>=132 && x<224)return "cycle";
            if(x>=232 && x<342)return "finish_sequence";
            if(x>=352 && x<502)return "sequence_stop";
        }
    } else {
        if(y>=84 && y<100 && x>=500 && x<608)return "sequence_setup";
        if(y>=106 && y<122) {
            const char *commands[]={"record","stop_capture","discard_partial","stop_all"};
            for(int i=0;i<4;++i)if(x>=132+i*104 && x<228+i*104)return commands[i];
        }
        if(y>=224 && y<240) {
            if(x>=132 && x<232)return "role";
            if(x>=340 && x<430)return "launch";
            if(x>=438 && x<528)return "stop";
            if(x>=536 && x<608)return "restart";
        }
    }
    return NULL;
}

static void main_midi_learn_overlay(TsFramebuffer *fb, const TsUiState *ui)
{
    char target[TS_MIDI_TARGET_ID_MAX];
    int state;
    if (fb == NULL || ui == NULL || !ui->midi_learn_active) return;
    if(ui->master_eq_open || ui->router_open || (ui->tracker_open && ui->tracker_expanded))goto learn_footer;
    state = midi_learn_target_state(&ui->config.midi_map,
                                    ui->midi_learn_pending,
                                    "main.master_output");
    midi_learn_tint(fb, TS_UI_MASTER_OUTPUT_X, TS_UI_MASTER_OUTPUT_Y,
                    TS_UI_MASTER_OUTPUT_W, 22, state);
    if(ui->mosaic_open) {
        if(ui->mosaic_live_open) {
            if(!ui->mosaic_live_advanced) {
                int px,py;ts_ui_mosaic_live_origin(ui,&px,&py);
                double sx,sy;ts_ui_mosaic_live_circle_scale(ui,&sx,&sy);
                int rx=(int)lrint(TS_MOSAIC_LIVE_RADIUS*sx),ry=(int)lrint(TS_MOSAIC_LIVE_RADIUS*sy);
                snprintf(target,sizeof(target),"mosaic.live.primary");
                state=midi_learn_target_state(&ui->config.midi_map,ui->midi_learn_pending,target);
                midi_learn_tint(fb,px+83-rx,py+86-ry,2*rx+1,2*ry+1,state);
                static const struct {int x,y,w,h;} controls[]={
                    {8,220,72,16},{86,220,72,16},
                    {8,TS_MOSAIC_LIVE_SELECTED_Y,72,16},{86,TS_MOSAIC_LIVE_SELECTED_Y,72,16},
                    {8,TS_MOSAIC_LIVE_FADE_Y,150,16}};
                for(size_t i=0;i<sizeof(controls)/sizeof(controls[0]);++i) {
                    snprintf(target,sizeof(target),"mosaic.live.%s",ts_ui_mosaic_live_command_at(ui,px+controls[i].x,py+controls[i].y));
                    state=midi_learn_target_state(&ui->config.midi_map,ui->midi_learn_pending,target);
                    midi_learn_tint(fb,px+controls[i].x,py+controls[i].y,controls[i].w,controls[i].h,state);
                }
                for(int i=0;i<TS_MOSAIC_LIVE_TRANSPORT_COUNT;++i) {
                    snprintf(target,sizeof(target),"mosaic.live.%s",ts_ui_mosaic_live_transport_command(i));
                    state=midi_learn_target_state(&ui->config.midi_map,ui->midi_learn_pending,target);
                    midi_learn_tint(fb,px+8+i*TS_MOSAIC_LIVE_TRANSPORT_STEP,py+TS_MOSAIC_LIVE_TRANSPORT_Y,
                        TS_MOSAIC_LIVE_TRANSPORT_W,TS_MOSAIC_LIVE_TRANSPORT_H,state);
                }
                goto learn_footer;
            }
            if(ui->mosaic_live_advanced==2) {
                static const struct {int x,y,w;const char *command;} controls[]={
                    {132,106,92,"sequence_all"},{232,106,160,"sequence_member"},{402,106,88,"sequence_up"},{500,106,108,"sequence_down"},
                    {132,240,150,"step_length"},{292,240,150,"length_mode"},{452,240,156,"step_fade"},
                    {132,268,150,"finish_fade"},{292,268,150,"finish_loop"},
                    {132,310,92,"cycle"},{232,310,110,"finish_sequence"},{352,310,150,"sequence_stop"}};
                for(size_t n=0;n<sizeof(controls)/sizeof(controls[0]);++n) {
                    snprintf(target,sizeof(target),"mosaic.live.%s",controls[n].command);
                    state=midi_learn_target_state(&ui->config.midi_map,ui->midi_learn_pending,target);
                    midi_learn_tint(fb,controls[n].x,controls[n].y,controls[n].w,16,state);
                }
                goto learn_footer;
            }
            const char *commands[]={"record","stop_capture","discard_partial","stop_all"};
            for(int i=0;i<4;++i) {
                snprintf(target,sizeof(target),"mosaic.live.%s",commands[i]);
                state=midi_learn_target_state(&ui->config.midi_map,ui->midi_learn_pending,target);
                midi_learn_tint(fb,132+i*104,106,96,16,state);
            }
            const char *loop[]={"launch","stop","restart"};
            for(int i=0;i<3;++i) {
                snprintf(target,sizeof(target),"mosaic.live.%s",loop[i]);
                state=midi_learn_target_state(&ui->config.midi_map,ui->midi_learn_pending,target);
                midi_learn_tint(fb,340+i*98,224,i==2?72:90,16,state);
            }
            goto learn_footer;
        }
        if(!ts_ui_foreground_panel_open(ui) && !ui->file_busy) {
            for(int i=0;i<TS_MOSAIC_MARKERS;++i) {
                snprintf(target,sizeof(target),"mosaic.marker.%02d.trigger",i+1);
                state=midi_learn_target_state(&ui->config.midi_map,ui->midi_learn_pending,target);
                midi_learn_tint(fb,TS_MOSAIC_MARKER_X+i*TS_MOSAIC_MARKER_STEP,TS_MOSAIC_MARKER_Y,30,16,state);
            }
            state=midi_learn_target_state(&ui->config.midi_map,ui->midi_learn_pending,"mosaic.marker_loop");
            midi_learn_tint(fb,64,TS_MOSAIC_MARKER_Y,44,16,state);
        }
        goto learn_footer;
    }
    if(ui->tracker_open)goto learn_footer;
    state = midi_learn_target_state(&ui->config.midi_map,
                                    ui->midi_learn_pending,
                                    "main.tile_fade");
    midi_learn_tint(fb, 239, 42, 64, 22, state);
    if (!ui->show_keyboard && !ui->show_recipes && !ui->show_ingredients) {
        for (int slot = 0; slot < 16; ++slot) {
            int column = slot % 8;
            int row = slot / 8;
            snprintf(target, sizeof(target), "tile.%02d.launch", slot + 1);
            state = midi_learn_target_state(&ui->config.midi_map,
                                            ui->midi_learn_pending, target);
            midi_learn_tint(fb, 10 + column * 77, 330 + row * 25, 72, 24,
                            state);
        }
    }
learn_footer:
    rect(fb, 0, TS_UI_HEIGHT - 16, TS_UI_WIDTH, 16, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(12, 12, 12)));
    text(fb, 10, TS_UI_HEIGHT - 12,
         ui->midi_learn_pending[0] != '\0' ?
         "MIDI LEARN: MOVE OR PRESS A CONTROL  ESC CANCELS" :
         "MIDI LEARN: CLICK A HIGHLIGHTED CONTROL  ESC ESC EXITS",
         TS_MIDI_LEARN_AVAILABLE_COLOR, 1);
}

static void bevel_frame(TsFramebuffer *fb, int x, int y, int w, int h,
                        uint32_t fill, uint32_t light, uint32_t dark)
{
    rect(fb, x, y, w, h, fill);
    rect(fb, x, y, w, 2, light);
    rect(fb, x, y, 2, h, light);
    rect(fb, x, y + h - 2, w, 2, dark);
    rect(fb, x + w - 2, y, 2, h, dark);
}

static void frame(TsFramebuffer *fb, int x, int y, int w, int h, uint32_t fill, uint32_t light)
{
    uint32_t desktop_light = contrast_color(
        PAL_DESKTOP, active_palette()->desktop_contrast, 1.5f);
    uint32_t desktop_dark = contrast_color(
        PAL_DESKTOP, active_palette()->desktop_contrast, 0.5f);
    bevel_frame(fb, x, y, w, h, fill, light != 0 ? light : desktop_light,
                desktop_dark);
}

static void button_with_inset(TsFramebuffer *fb, int x, int y, int w, const char *label, int active,int inset)
{
    uint32_t fill = active ? PAL_BLOCK : PAL_BUTTON;
    uint32_t light = contrast_color(
        PAL_BUTTON, active_palette()->buttons_contrast, 1.5f);
    uint32_t dark = contrast_color(
        PAL_BUTTON, active_palette()->buttons_contrast, 0.5f);
    bevel_frame(fb, x, y, w, 23, fill, light, dark);
    text(fb, x + inset, y + 8, label, active ? PAL_BLOCK_TEXT : ts_theme_color(active_palette(), render_group, TS_COLOR_TEXT, RGB(245, 242, 235)), 1);
}
static void button(TsFramebuffer *fb,int x,int y,int w,const char *label,int active)
{button_with_inset(fb,x,y,w,label,active,6);}
static void compact_toolbar_button(TsFramebuffer *fb,int x,int w,const char *label)
{button_with_inset(fb,x,4,w,label,0,(w-(int)strlen(label)*6+1)/2);}

static void sister_portal_render(TsFramebuffer *fb, const TsUiState *ui)
{
    const uint32_t background = ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(12, 12, 12));
    uint32_t accent = ui->sister_warning ? PAL_VOLUME :
                      ui->sister_enabled ? PAL_WAVE_RIGHT : PAL_EFFECT;
    int state = ui->sister_portal_pressed ? 2 :
                ui->sister_portal_hovered ? 1 : 0;
    int accent_strength = 50 + state * 20;
    int text_strength = 58 + state * 16;
    int subtitle_strength = 34 + state * 16;
    int border_strength = 14 + state * 15;
    uint32_t border = palette_blend(background, accent, border_strength);
    uint32_t emblem = palette_blend(background, accent, accent_strength);
    uint32_t title = palette_blend(background, PAL_TEXT, text_strength);
    uint32_t subtitle = palette_blend(background, accent, subtitle_strength);
    rect(fb, 3, 3, 154, 1, border);
    rect(fb, 3, 29, 154, 1, border);
    rect(fb, 3, 3, 1, 27, border);
    rect(fb, 156, 3, 1, 27, border);
    for (int y = 0; y < TS_SISTER_PORTAL_MASK_HEIGHT; ++y)
        for (int x = 0; x < TS_SISTER_PORTAL_MASK_WIDTH; ++x) {
            size_t bit = (size_t)y * TS_SISTER_PORTAL_MASK_WIDTH + (size_t)x;
            if ((ts_sister_portal_mask[bit >> 3] &
                 (unsigned char)(0x80u >> (bit & 7u))) != 0u)
                rect(fb, 7 + x, 2 + y, 1, 1, emblem);
        }
    text(fb, 55, 7, "TAPESISTER", title, 1);
    if(ui->mosaic_open) {
        /* Separate labeled targets fit below the title without covering the
           Sister subtitle or the timeline's status line. Logo still opens Sister. */
        rect(fb,55,17,25,13,border);rect(fb,56,18,23,11,background);
        text(fb,59,20,"SIS",subtitle,1);
        rect(fb,82,17,22,13,border);rect(fb,83,18,20,11,background);
        text(fb,87,20,"DJ",ui->dj_open?PAL_VOLUME:PAL_TEXT,1);
    } else text(fb, 55, 18, "SISTER MACHINE", subtitle, 1);
    text(fb, 121, 7, TAPESISTER_BUILD_MARKER, PAL_EFFECT, 1);
    if (ui->sister_enabled && !ui->mosaic_open)
        rect(fb, 55, 27, 83, 2,
             palette_blend(background,
                           ui->sister_rolling && !ui->sister_held ?
                           PAL_WAVE_LEFT : PAL_BUTTON,
                           55 + state * 15));
    if (ui->mosaic_open)return; /* Separate compact buttons own the lower row. */
    if (ui->sister_held) {
        rect(fb, 141, 18, 2, 7, PAL_TUNING);
        rect(fb, 145, 18, 2, 7, PAL_TUNING);
    } else if (ui->sister_rolling) {
        for (int row = 0; row < 7; ++row) {
            int width = 4 - (row > 3 ? row - 3 : 3 - row);
            rect(fb, 141, 18 + row, width, 1, PAL_WAVE_LEFT);
        }
    }
    if (ui->sister_monitor_enabled)
        text(fb, 148, 18, "M", PAL_WAVE_SUM, 1);
}

static void mini_button(TsFramebuffer *fb, int x, int y, int w,
                        const char *label, int active)
{
    uint32_t fill = active ? PAL_BLOCK : PAL_BUTTON;
    uint32_t light = contrast_color(
        PAL_BUTTON, active_palette()->buttons_contrast, 1.5f);
    uint32_t dark = contrast_color(
        PAL_BUTTON, active_palette()->buttons_contrast, 0.5f);
    bevel_frame(fb, x, y, w, TS_CANVAS_CONTROLS_H, fill, light, dark);
    text(fb, x + 4, y + 5, label, active ? PAL_BLOCK_TEXT : PAL_TEXT, 1);
}

static void slider(TsFramebuffer *fb, int x, int y, int w, const char *label, float value,
                   uint32_t color)
{
    text(fb, x, y, label, ts_theme_color(active_palette(), render_group, TS_COLOR_TEXT, RGB(222, 218, 214)), 1);
    rect(fb, x, y + 13, w, 6, ts_theme_color(active_palette(), render_group, TS_COLOR_CONTROL, RGB(12, 12, 12)));
    rect(fb, x + 1, y + 14, (int)((w - 2) * value), 4, color);
    int knob = x + (int)((w - 6) * value);
    rect(fb, knob, y + 10, 6, 12, PAL_MOUSE);
}

static void bipolar_slider(TsFramebuffer *fb, int x, int y, int w,
                           const char *label, float value, uint32_t color)
{
    int center;
    int knob;
    int fill_first;
    int fill_last;
    if (value < -1.0f) value = -1.0f;
    if (value > 1.0f) value = 1.0f;
    text(fb, x, y, label, ts_theme_color(active_palette(), render_group, TS_COLOR_TEXT, RGB(222, 218, 214)), 1);
    rect(fb, x, y + 13, w, 6, ts_theme_color(active_palette(), render_group, TS_COLOR_CONTROL, RGB(12, 12, 12)));
    center = x + (w - 6) / 2;
    knob = x + (int)lrintf((float)(w - 6) * (value + 1.0f) * 0.5f);
    fill_first = knob < center ? knob + 3 : center + 3;
    fill_last = knob < center ? center + 3 : knob + 3;
    if (fill_last > fill_first)
        rect(fb, fill_first, y + 14, fill_last - fill_first, 4, color);
    rect(fb, center + 2, y + 12, 2, 8, color);
    rect(fb, knob, y + 10, 6, 12, PAL_MOUSE);
}

static void compact_slider(TsFramebuffer *fb, int x, int y, int w,
                           const char *label, float value, int numeric,
                           uint32_t color, int active)
{
    char shown[8];
    int track_x = x + 54;
    int track_w = w - 78;
    int knob;
    if (value < 0.0f) value = 0.0f;
    if (value > 1.0f) value = 1.0f;
    if (active) rect(fb, x - 4, y + 1, 3, 11, PAL_MOUSE);
    text(fb, x, y + 3, label, active ? PAL_MOUSE : ts_theme_color(active_palette(), render_group, TS_COLOR_TEXT, RGB(222, 218, 214)), 1);
    rect(fb, track_x, y + 5, track_w, 4, ts_theme_color(active_palette(), render_group, TS_COLOR_CONTROL, RGB(8, 8, 8)));
    rect(fb, track_x + 1, y + 6, (int)((track_w - 2) * value), 2, color);
    knob = track_x + (int)((track_w - 4) * value);
    rect(fb, knob, y + 2, 4, 10, PAL_MOUSE);
    snprintf(shown, sizeof(shown), "%3d", numeric);
    text(fb, x + w - 20, y + 3, shown, active ? PAL_MOUSE : PAL_EFFECT, 1);
}

static void browser_locations_render(TsFramebuffer *fb, const TsBrowserLocations *places)
{
    text(fb, 56, 45, "LOCATIONS", PAL_NOTE, 1);
    text(fb, 56, 70, "CHOOSE A DRIVE OR MOUNTED FOLDER", PAL_TEXT, 1);
    char range[40];
    snprintf(range, sizeof(range), "%d-%d OF %d", places->count ? places->first + 1 : 0,
             (places->first + TS_BROWSER_VISIBLE_ROWS < places->count ? places->first + TS_BROWSER_VISIBLE_ROWS : places->count), places->count);
    text(fb, 478, 70, range, PAL_TEXT, 1);
    rect(fb, TS_BROWSER_LIST_X, TS_BROWSER_LIST_Y, 518, TS_BROWSER_SCROLL_H, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(8, 8, 8)));
    for (int row = 0; row < TS_BROWSER_VISIBLE_ROWS && places->first + row < places->count; ++row) {
        int i = places->first + row, y = TS_BROWSER_LIST_Y + row * TS_BROWSER_ROW_H;
        int selected = places->selected == i;
        if (selected) rect(fb, TS_BROWSER_LIST_X, y, 518, TS_BROWSER_ROW_H, PAL_BLOCK);
        const char *path = places->labels[i][0] ? places->labels[i] : places->paths[i];
        size_t len = strlen(path);
        text_case(fb, 64, y + 5, path + (len > 83 ? len - 83 : 0),
                  selected ? PAL_BLOCK_TEXT : PAL_INSTRUMENT, 1);
    }
#ifdef _WIN32
    text(fb, 58, 281, "OR TYPE / PASTE A FOLDER PATH:  Z:\\  OR  \\\\SERVER\\SHARE", PAL_TEXT, 1);
#else
    text(fb, 58, 281, "OR TYPE / PASTE A MOUNTED FOLDER PATH", PAL_TEXT, 1);
#endif
    size_t offset = places->cursor > 82 ? places->cursor - 82 : 0;
    char shown[84];
    snprintf(shown, sizeof(shown), "%.83s", places->address + offset);
    rect(fb, 58, 294, 518, 24, places->select_all ? PAL_BLOCK : ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(8, 8, 8)));
    text_case(fb, 64, 302, shown, places->select_all ? PAL_BLOCK_TEXT : PAL_TEXT, 1);
    if (places->selected < 0)
        rect(fb, 64 + (int)(places->cursor - offset) * 6, 300, 1, 11, PAL_MOUSE);
    button(fb, 58, 326, 120, "OPEN FOLDER", 1);
    button(fb, 188, 326, 84, "BACK", 0);
    char message[89];
    snprintf(message, sizeof(message), "%.88s", places->message);
    text(fb, 58, 358, message, PAL_VOLUME, 1);
}

static void browser_render_themed_impl(TsFramebuffer *fb, const TsBrowser *browser,
                           int cursor_visible, int file_busy,
                           int import_preview_available)
{
    char shown[96];
    char footer[40];
    const char *directory = browser->directory;
    size_t directory_length = strlen(directory);
    rect(fb, 0, 32, TS_UI_WIDTH, TS_UI_HEIGHT - 48, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(12, 12, 12)));
    frame(fb, 20, 34, 600, 342, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(36, 33, 37)), PAL_MOUSE);
    rect(fb, 22, 36, 596, 28, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(12, 12, 12)));
    if (browser->locations) {
        browser_locations_render(fb, browser->locations);
        return;
    }
    if (browser->mode == TS_BROWSER_LOAD_WAV) {
        button(fb, 34, 39, 108, "FILE BROWSER", 1);
        button(fb, 150, 39, 96,
               import_preview_available ? "PREVIEW" : "PREVIEW --", 0);
        button(fb, 262, 39, 126, "IMPORT FOLDER", browser->action_focus == 1);
        text(fb, 402, 45, "AUDIO / SONG / PROJECT", PAL_NOTE, 1);
    } else if(browser->mode==TS_BROWSER_SAVE_RECIPE || browser->mode==TS_BROWSER_SAVE_XM) {
        button(fb,34,39,138,"TSR PROJECT",browser->mode==TS_BROWSER_SAVE_RECIPE);
        button(fb,180,39,110,"XM SONG",browser->mode==TS_BROWSER_SAVE_XM);
        text(fb,304,45,browser->mode==TS_BROWSER_SAVE_XM?"SCORE + MONO SAMPLES":"COMPLETE TAPESISTER PROJECT",PAL_NOTE,1);
    } else
        text(fb, 56, 45, ts_browser_mode_title(browser->mode), PAL_NOTE, 1);
    if (!browser->creating_directory)
        button(fb, TS_BROWSER_LOCATIONS_X, TS_BROWSER_LOCATIONS_Y, TS_BROWSER_LOCATIONS_W, "LOCATIONS", 0);
    if (directory_length > 68) directory += directory_length - 68;
    text_case(fb, 56, 70, directory, PAL_INSTRUMENT, 1);

    rect(fb, TS_BROWSER_LIST_X, TS_BROWSER_LIST_Y, TS_BROWSER_LIST_W,
         TS_BROWSER_SCROLL_H, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(8, 8, 8)));
    for (int row = 0; row < TS_BROWSER_VISIBLE_ROWS; ++row) {
        int index = browser->scroll + row;
        int y = TS_BROWSER_LIST_Y + row * TS_BROWSER_ROW_H;
        if (index >= browser->entry_count) break;
        if (index == browser->selected)
            rect(fb, TS_BROWSER_LIST_X + 1, y + 1, TS_BROWSER_LIST_W - 2,
                 TS_BROWSER_ROW_H - 1, PAL_BLOCK);
        snprintf(shown, sizeof(shown), browser->entries[index].is_directory ?
                 "[DIR] %.72s" : "      %.72s", browser->entries[index].name);
        text_case(fb, TS_BROWSER_LIST_X + 6, y + 6, shown,
             index == browser->selected ? PAL_BLOCK_TEXT :
             browser->entries[index].is_directory ? PAL_INSTRUMENT : PAL_TEXT, 1);
    }
    if (browser->mode == TS_BROWSER_IMPORT_AUDIO_FOLDER && !browser->entry_count) {
        text(fb, 64, 104, "AUDIO FILES ARE HIDDEN IN THIS FOLDER PICKER", PAL_TEXT, 1);
        text(fb, 64, 122, "IMPORT FOLDER LOADS SOUNDS FROM THE CURRENT FOLDER", PAL_EFFECT, 1);
    }

    rect(fb, TS_BROWSER_SCROLL_X, TS_BROWSER_LIST_Y, TS_BROWSER_SCROLL_W,
         TS_BROWSER_SCROLL_H, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(16, 16, 16)));
    {
        int thumb_h = browser->entry_count <= TS_BROWSER_VISIBLE_ROWS ? TS_BROWSER_SCROLL_H :
                      TS_BROWSER_SCROLL_H * TS_BROWSER_VISIBLE_ROWS / browser->entry_count;
        int maximum_scroll = browser->entry_count - TS_BROWSER_VISIBLE_ROWS;
        int travel;
        int thumb_y;
        if (thumb_h < 18) thumb_h = 18;
        travel = TS_BROWSER_SCROLL_H - thumb_h;
        thumb_y = TS_BROWSER_LIST_Y + (maximum_scroll > 0 ?
                  browser->scroll * travel / maximum_scroll : 0);
        frame(fb, TS_BROWSER_SCROLL_X + 2, thumb_y, TS_BROWSER_SCROLL_W - 4, thumb_h,
              PAL_BUTTON, PAL_MOUSE);
    }

    if (ts_browser_edits_text(browser)) {
        const char *filename = browser->filename;
        size_t length = strlen(filename);
        size_t cursor = browser->filename_cursor > length ? length :
                        browser->filename_cursor;
        size_t first = length > 78 ? length - 78 : 0;
        text(fb, 58, 282,
             browser->creating_directory ? "NEW FOLDER NAME" :
             (browser->mode == TS_BROWSER_EXPORT_BANK || browser->mode == TS_BROWSER_COLLECT_SET) ? "COLLECTION FOLDER" : "FILENAME",
             PAL_EFFECT, 1);
        rect(fb, 58, 294, 518, 24, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(8, 8, 8)));
        if (cursor < first) first = cursor;
        if (cursor > first + 78) first = cursor - 78;
        filename += first;
        snprintf(shown, sizeof(shown), "%.78s", filename);
        text_case(fb, 64, 303, shown, browser->filename_focus ? PAL_MOUSE : PAL_TEXT, 1);
        if (browser->filename_focus && cursor_visible) {
            int cursor_x = 64 + (int)(cursor - first) * 6;
            if (cursor_x > 572) cursor_x = 572;
            rect(fb, cursor_x, 301, 2, 11, PAL_MOUSE);
        }
    } else if (browser->mode == TS_BROWSER_LOAD_WAV) {
        frame(fb, 58, 279, 12, 12, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(8, 8, 8)), PAL_MOUSE);
        if (browser->import_as_raw) text(fb, 61, 281, "X", PAL_MOUSE, 1);
        text(fb, 78, 282, "IMPORT AS RAW (R)", browser->import_as_raw ? PAL_MOUSE : PAL_TEXT, 1);
        text(fb, 248, 282, browser->import_as_raw ? "OPEN: PREVIEW RAW DATA" : browser->preview_loading ? "LOADING - SPACE / ESC CANCELS" :
             browser->preview_playing ? "PLAYING - SPACE STOPS PREVIEW" : "QWERTY: PITCH / SPACE: PLAY FILE", PAL_MOUSE, 1);
        TsModuleKind module = ts_module_kind(browser->filename);
        text(fb, 58, 300,
             browser->import_as_raw ? "ANY FILE AS SAMPLE BYTES - OPEN TO PREVIEW AND ADJUST" :
             module == TS_MODULE_IT ? "IT CONVERSION: SOME EFFECTS AND VOICE BEHAVIOR WILL DIFFER" :
             module ? "OPEN IMPORTS THE SONG AND SAMPLE TILES - UP TO 32 TRACKS" :
             "AUDIO AUTO-DECODE; SHIFT+CLICK SKIPS PREVIEW; OTHER FILES: RAW",
             PAL_EFFECT, 1);
    } else if (browser->mode == TS_BROWSER_IMPORT_AUDIO_FOLDER) {
        text(fb, 58, 282, "WAV / FLAC / MP3 / OGG - THIS FOLDER ONLY", PAL_MOUSE, 1);
        text(fb, 58, 300, "FILLS EMPTY UNLOCKED TILES; ADDS SAMPLE PAGES AS NEEDED", PAL_EFFECT, 1);
    } else if (browser->mode == TS_BROWSER_IMPORT_CANVAS) {
        text(fb,58,282,"CHOOSE A TSR / THEN CHOOSE ONE CANVAS",PAL_MOUSE,1);
        text(fb,58,300,"ADDS A PAGE / USES THIS PROJECT'S SHARED EFFECTS",PAL_EFFECT,1);
    } else if (browser->mode == TS_BROWSER_LOAD_VISUAL_FOLDER) {
        text(fb,58,282,"PHOTOS + VIDEOS / SHUFFLED / THIS FOLDER ONLY",PAL_MOUSE,1);
        text(fb,58,300,"OPEN THE FOLDER, THEN CHOOSE USE FOLDER",PAL_EFFECT,1);
    } else if (browser->mode == TS_BROWSER_LOAD_VIDEO || browser->mode == TS_BROWSER_MOSAIC_VIDEO) {
        text(fb, 58, 300, "PNG / JPG / BMP / TGA + VIDEO / GIF - SOUND OFF", PAL_EFFECT, 1);
    } else if (browser->mode == TS_BROWSER_TRACKER_PALETTE_IMPORT) {
        text(fb, 58, 300, "SELECT A SHARED TAPEHEAD / TAPESISTER .PAL FILE", PAL_EFFECT, 1);
    } else if (ts_browser_mode_selects_directory(browser->mode)) {
        text(fb, 58, 300, "NAVIGATE, THEN USE THIS FOLDER", PAL_EFFECT, 1);
    } else {
        text(fb, 58, 300, "SELECT AN EXECUTABLE FILE", PAL_EFFECT, 1);
    }

    button(fb, 58, 326, 72, "UP DIR", browser->action_focus == 0);
    if (ts_browser_mode_allows_create_directory(browser->mode))
        button(fb, 135, 326, 84,
               browser->creating_directory ? "BACK" : "NEW DIR",
               browser->creating_directory || browser->action_focus == 1);
    button(fb, 224, 326, 120,
           file_busy ? "PLEASE WAIT" :
           browser->overwrite_armed ? "OVERWRITE?" :
           browser->creating_directory ? "CREATE" :
           browser->mode == TS_BROWSER_IMPORT_AUDIO_FOLDER ? "IMPORT FOLDER" :
           ts_browser_mode_selects_directory(browser->mode) ? "USE FOLDER" :
           browser->mode == TS_BROWSER_SELECT_FASTTRACKER_EXECUTABLE ? "USE FILE" :
           (browser->mode == TS_BROWSER_LOAD_VIDEO || browser->mode == TS_BROWSER_MOSAIC_VIDEO) ? "ADD MEDIA" :
           (browser->mode == TS_BROWSER_TRACKER_PALETTE_IMPORT || browser->mode == TS_BROWSER_IMPORT_CANVAS) ? "IMPORT" :
           browser->mode == TS_BROWSER_LOAD_WAV ? "OPEN" :
           (browser->mode == TS_BROWSER_SAVE_RECIPE ||
            browser->mode == TS_BROWSER_SAVE_PRESET || browser->mode == TS_BROWSER_SAVE_XM) ? "SAVE" : "EXPORT",
           file_busy || browser->overwrite_armed || browser->creating_directory ||
           browser->action_focus == 2);
    button(fb, 349, 326, 84, "CANCEL", browser->action_focus == 3);
    snprintf(footer, sizeof(footer), "%.24s", browser->overwrite_armed ?
             "CONFIRM FILE OVERWRITE" : browser->message);
    text(fb, 441, 334, footer,
         browser->overwrite_armed ? PAL_VOLUME : ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(190, 185, 190)), 1);
}
static void browser_render(TsFramebuffer *fb,const TsBrowser *browser,int cursor_visible,int file_busy,int import_preview_available)
{ TsThemeGroup old=render_group; render_group=TS_THEME_BROWSER; browser_render_themed_impl(fb,browser,cursor_visible,file_busy,import_preview_available); render_group=old; }


enum {
    TS_IMPORT_WAVE_X = 36,
    TS_IMPORT_WAVE_Y = 90,
    TS_IMPORT_WAVE_W = TS_IMPORT_PREVIEW_COLUMNS,
    TS_IMPORT_WAVE_H = 82
};

int ts_ui_import_waveform_contains(int x, int y)
{
    return x >= TS_IMPORT_WAVE_X &&
           x < TS_IMPORT_WAVE_X + TS_IMPORT_WAVE_W &&
           y >= TS_IMPORT_WAVE_Y &&
           y < TS_IMPORT_WAVE_Y + TS_IMPORT_WAVE_H;
}

size_t ts_ui_import_frame_from_x(size_t frames, int x)
{
    if (frames == 0u) return 0u;
    if (x <= TS_IMPORT_WAVE_X) return 0u;
    if (x >= TS_IMPORT_WAVE_X + TS_IMPORT_WAVE_W) return frames - 1u;
    return (size_t)(x - TS_IMPORT_WAVE_X) * frames / TS_IMPORT_WAVE_W;
}

size_t ts_ui_import_frame_from_view_x(const TsUiState *ui, size_t frames,
                                      int x)
{
    size_t first;
    size_t last;
    size_t span;
    if (ui == NULL || frames == 0u) return 0u;
    first = ui->import_preview_view_first;
    last = ui->import_preview_view_last;
    if (last <= first || last > frames) {
        first = 0u;
        last = frames;
    }
    span = last - first;
    if (x <= TS_IMPORT_WAVE_X) return first;
    if (x >= TS_IMPORT_WAVE_X + TS_IMPORT_WAVE_W) return last - 1u;
    return first + (size_t)(x - TS_IMPORT_WAVE_X) * span / TS_IMPORT_WAVE_W;
}

static void import_wave_render(TsFramebuffer *fb, const TsUiState *ui,
                               const TsSample *sample)
{
    size_t view_first = ui->import_preview_view_first;
    size_t view_last = ui->import_preview_view_last;
    size_t view_span;
    if (sample != NULL && sample->frames > 0u &&
        (view_last <= view_first || view_last > sample->frames)) {
        view_first = 0u;
        view_last = sample->frames;
    }
    view_span = view_last > view_first ? view_last - view_first : 0u;
    rect(fb, TS_IMPORT_WAVE_X, TS_IMPORT_WAVE_Y,
         TS_IMPORT_WAVE_W, TS_IMPORT_WAVE_H, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(7, 7, 8)));
    if (sample != NULL && sample->frames > 0u &&
        view_span > 0u && ui->import_preview_has_selection &&
        ui->import_preview_selection_last > view_first &&
        ui->import_preview_selection_first < view_last) {
        size_t shown_first = ui->import_preview_selection_first < view_first ?
                             view_first : ui->import_preview_selection_first;
        size_t shown_last = ui->import_preview_selection_last > view_last ?
                            view_last : ui->import_preview_selection_last;
        int first_x = TS_IMPORT_WAVE_X +
            (int)((shown_first - view_first) * TS_IMPORT_WAVE_W / view_span);
        int last_x = TS_IMPORT_WAVE_X +
            (int)((shown_last - view_first) * TS_IMPORT_WAVE_W / view_span);
        if (last_x <= first_x) last_x = first_x + 1;
        if (last_x > TS_IMPORT_WAVE_X + TS_IMPORT_WAVE_W)
            last_x = TS_IMPORT_WAVE_X + TS_IMPORT_WAVE_W;
        rect(fb, first_x, TS_IMPORT_WAVE_Y, last_x - first_x,
             TS_IMPORT_WAVE_H, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(42, 5, 48)));
    }
    rect(fb, TS_IMPORT_WAVE_X, TS_IMPORT_WAVE_Y + TS_IMPORT_WAVE_H / 2,
         TS_IMPORT_WAVE_W, 1, ts_theme_color(active_palette(), render_group, TS_COLOR_EDGE, RGB(52, 48, 55)));
    if (sample == NULL || sample->data == NULL || sample->frames == 0u ||
        !ui->import_preview_waveform_ready) return;
    for (int x = 0; x < TS_IMPORT_WAVE_W; ++x) {
        if (sample->channels == 1u) {
            float low = ui->import_preview_minimum[0][x];
            float high = ui->import_preview_maximum[0][x];
            {
                int center = TS_IMPORT_WAVE_Y + TS_IMPORT_WAVE_H / 2;
                int y0 = center - (int)lrintf(high * (TS_IMPORT_WAVE_H / 2 - 2));
                int y1 = center - (int)lrintf(low * (TS_IMPORT_WAVE_H / 2 - 2));
                if (y1 < y0) { int swap = y0; y0 = y1; y1 = swap; }
                rect(fb, TS_IMPORT_WAVE_X + x, y0, 1, y1 - y0 + 1, PAL_MOUSE);
            }
        } else {
            for (uint8_t channel = 0u; channel < 2u; ++channel) {
                float low = ui->import_preview_minimum[channel][x];
                float high = ui->import_preview_maximum[channel][x];
                int half = TS_IMPORT_WAVE_H / 2;
                int center = TS_IMPORT_WAVE_Y + (int)channel * half + half / 2;
                {
                    int y0 = center - (int)lrintf(high * (half / 2 - 2));
                    int y1 = center - (int)lrintf(low * (half / 2 - 2));
                    if (y1 < y0) { int swap = y0; y0 = y1; y1 = swap; }
                    rect(fb, TS_IMPORT_WAVE_X + x, y0, 1, y1 - y0 + 1,
                         channel == 0u ? PAL_INSTRUMENT : PAL_TUNING);
                }
            }
        }
    }
    if (ui->import_preview_has_selection && view_span > 0u &&
        ui->import_preview_selection_last > view_first &&
        ui->import_preview_selection_first < view_last) {
        size_t shown_first = ui->import_preview_selection_first < view_first ?
                             view_first : ui->import_preview_selection_first;
        size_t shown_last = ui->import_preview_selection_last > view_last ?
                            view_last : ui->import_preview_selection_last;
        int first_x = TS_IMPORT_WAVE_X +
            (int)((shown_first - view_first) *
                  TS_IMPORT_WAVE_W / view_span);
        int last_x = TS_IMPORT_WAVE_X +
            (int)((shown_last - view_first) *
                  TS_IMPORT_WAVE_W / view_span);
        if (last_x >= TS_IMPORT_WAVE_X + TS_IMPORT_WAVE_W)
            last_x = TS_IMPORT_WAVE_X + TS_IMPORT_WAVE_W - 1;
        rect(fb, first_x, TS_IMPORT_WAVE_Y, 1, TS_IMPORT_WAVE_H, PAL_EFFECT);
        rect(fb, last_x, TS_IMPORT_WAVE_Y, 1, TS_IMPORT_WAVE_H, PAL_EFFECT);
    }
    if (view_span > 0u && ui->import_preview_playhead >= view_first &&
        ui->import_preview_playhead < view_last) {
        int playhead_x = TS_IMPORT_WAVE_X +
            (int)((ui->import_preview_playhead - view_first) *
                  TS_IMPORT_WAVE_W / view_span);
        if (playhead_x >= TS_IMPORT_WAVE_X + TS_IMPORT_WAVE_W)
            playhead_x = TS_IMPORT_WAVE_X + TS_IMPORT_WAVE_W - 1;
        rect(fb, playhead_x, TS_IMPORT_WAVE_Y, 1, TS_IMPORT_WAVE_H, ts_theme_legacy(active_palette(),TS_THEME_BROWSER,TS_COLOR_PLAYHEAD,TS_PALETTE_PATTERN_VOLUME));
    }
}

static void import_preview_render(TsFramebuffer *fb, const TsUiState *ui)
{
    char detail[128];
    char selection[128];
    char rate[32];
    char offset[48];
    const TsSample *sample = ui->import_preview_sample;
    double seconds = sample != NULL && sample->sample_rate > 0u ?
                     (double)sample->frames / sample->sample_rate : 0.0;
    rect(fb, 0, 32, TS_UI_WIDTH, TS_UI_HEIGHT - 48, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(12, 12, 12)));
    frame(fb, 20, 34, 600, 342, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(36, 33, 37)), PAL_MOUSE);
    rect(fb, 22, 36, 596, 28, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(12, 12, 12)));
    button(fb, 34, 39, 108, "FILE BROWSER", 0);
    button(fb, 150, 39, 96, "PREVIEW", 1);
    text_case(fb, 262, 45, ui->import_preview_name, PAL_EFFECT, 1);
    snprintf(detail, sizeof(detail), "%s  %u HZ  %u CH  %.3F SEC",
             ts_audio_import_kind_name(ui->import_preview_kind),
             sample != NULL ? sample->sample_rate : 0u,
             sample != NULL ? sample->channels : 0u, seconds);
    text(fb, 36, 70, detail, PAL_INSTRUMENT, 1);
    import_wave_render(fb, ui, sample);

    button(fb, 36, 188, 88, ui->import_preview_raw ? "RAW DATA" : "AUTO", 1);
    if (ui->import_preview_raw) {
        button(fb, 132, 188, 24, "<", 0);
        button(fb, 160, 188, 112,
               ts_raw_encoding_name(ui->import_raw_settings.encoding), 0);
        button(fb, 276, 188, 24, ">", 0);
        button(fb, 308, 188, 80,
               ui->import_raw_settings.byte_order == TS_RAW_BIG_ENDIAN ?
               "BIG END" : "LITTLE END",
               ui->import_raw_settings.byte_order == TS_RAW_BIG_ENDIAN);
        button(fb, 396, 188, 70,
               ui->import_raw_settings.channels == 2u ? "STEREO" : "MONO",
               ui->import_raw_settings.channels == 2u);
        button(fb, 474, 188, 130,
               ui->import_raw_settings.normalize ? "NORMALIZE ON" : "NORMALIZE OFF",
               ui->import_raw_settings.normalize);

        snprintf(rate, sizeof(rate), "%u HZ", ui->import_raw_settings.sample_rate);
        button(fb, 36, 218, 24, "<", 0);
        button(fb, 64, 218, 104, rate, 0);
        button(fb, 172, 218, 24, ">", 0);
        snprintf(offset, sizeof(offset), "OFFSET %zu", ui->import_raw_settings.byte_offset);
        button(fb, 214, 218, 24, "<", 0);
        button(fb, 242, 218, 184, offset, 0);
        button(fb, 430, 218, 24, ">", 0);
        text(fb, 466, 226, "SHIFT = LARGE STEP", ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(190, 185, 190)), 1);
    } else {
        text(fb, 132, 196,
             "AUTO: WAV / FLAC / MP3 / OGG. RAW REINTERPRETS THE FILE BYTES.",
             PAL_EFFECT, 1);
    }
    if (ui->import_preview_has_selection && sample != NULL) {
        double selected_seconds = sample->sample_rate > 0u ?
            (double)(ui->import_preview_selection_last -
                     ui->import_preview_selection_first) /
            sample->sample_rate : 0.0;
        snprintf(selection, sizeof(selection),
                 "SELECTED %zu FRAMES / %.3F SEC - ZERO-CROSSING SNAPPED",
                 ui->import_preview_selection_last -
                 ui->import_preview_selection_first, selected_seconds);
    } else
        snprintf(selection, sizeof(selection),
                 "CLICK SETS PLAYHEAD - DRAG SELECTS AN IMPORT RANGE");
    text(fb, 36, 246, selection, PAL_INSTRUMENT, 1);
    {
        char message[97];
        snprintf(message, sizeof(message), "%.96s", ui->import_preview_message);
        text(fb, 36, 260, message, PAL_EFFECT, 1);
    }
    button(fb, 36, 286, 100,
           ui->import_preview_active ? "STOP PREVIEW" : "PLAY PREVIEW",
           ui->import_preview_active);
    button(fb, 142, 286, 70,
           ui->import_preview_loop ? "LOOP ON" : "LOOP OFF",
           ui->import_preview_loop);
    button(fb, 218, 286, 96, "IMPORT ALL", 1);
    button(fb, 320, 286, 148, "IMPORT SELECTION",
           ui->import_preview_has_selection);
    button(fb, 474, 286, 130, "BACK TO FILES", 0);
    char keyboard[96];
    snprintf(keyboard, sizeof(keyboard), "QWERTY C%d  %d/5 NOTES  F1-F8 OCTAVE  C4 ORIGINAL PITCH",
             ts_ui_keyboard_base_note(ui) / 12 - 1, ui->import_preview_note_count);
    text(fb, 65, 316, keyboard, PAL_EFFECT, 1);
    mini_button(fb,514,312,90,ui->keyboard_sustain?"SUSTAIN ON":"SUSTAIN OFF",ui->keyboard_sustain);
    text(fb, 65, 330,
         "WHEEL ZOOM  SHIFT+WHEEL PAN  0 FULL  SPACE PLAY/STOP",
         ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(190, 185, 190)), 1);
    text(fb, 47, 344,
         "ENTER ALL  SHIFT+ENTER SELECTION  L LOOP  CTRL+R AUTO/RAW  ESC BACK",
         ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(190, 185, 190)), 1);
}

static void config_render(TsFramebuffer *fb, const TsUiState *ui)
{
    frame(fb, TS_MODAL_PANEL_X, TS_MODAL_PANEL_Y,
          TS_MODAL_PANEL_W, TS_CONFIG_ACTION_Y - TS_MODAL_PANEL_Y + 40, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(36, 33, 37)), PAL_MOUSE);
    text(fb, 20, 45, "CONFIGURATION", PAL_NOTE, 1);
    text(fb, 442, 45, "BLANK OK / DBL-CLICK BROWSE", PAL_EFFECT, 1);
    for (int i = 0; i < TS_CONFIG_FIELD_COUNT; ++i) {
        const char *value = ts_config_field_const(&ui->config, (TsConfigField)i);
        size_t length = strlen(value);
        size_t cursor = i == (int)ui->config_field ? ui->config_cursor : length;
        size_t first = length > 96u ? length - 96u : 0u;
        int y = TS_CONFIG_FIELD_Y + i * TS_CONFIG_FIELD_STEP_Y;
        char shown[97];
        if (cursor > length) cursor = length;
        if (cursor < first) first = cursor;
        if (cursor > first + 96u) first = cursor - 96u;
        snprintf(shown, sizeof(shown), "%.96s", value + first);
        text(fb, TS_CONFIG_FIELD_X, y - 9,
             ts_config_field_name((TsConfigField)i),
             i == (int)ui->config_field ? PAL_EFFECT : ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(190, 185, 190)), 1);
        rect(fb, TS_CONFIG_FIELD_X, y,
             TS_CONFIG_FIELD_W, TS_CONFIG_FIELD_H, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(8, 8, 8)));
        text_case(fb, TS_CONFIG_FIELD_X + 6, y + 6, shown,
             i == (int)ui->config_field ? PAL_MOUSE : PAL_INSTRUMENT, 1);
        if (i == (int)ui->config_field && ui->text_cursor_visible)
            rect(fb, TS_CONFIG_FIELD_X + 6 + (int)(cursor - first) * 6,
                 y + 3, 2, 13, PAL_MOUSE);
    }
    for (size_t i = 0; i < sizeof(config_buttons) / sizeof(config_buttons[0]); ++i)
        button(fb, config_buttons[i].x, TS_CONFIG_ACTION_Y,
               config_buttons[i].width, config_buttons[i].label, 0);
    text(fb, 364, TS_CONFIG_ACTION_Y + 24, "TAB FIELD  CTRL BACKSPACE CLEAR", PAL_TUNING, 1);
}

static int drone_crossfade_range(const TsUiState *ui, size_t *first, size_t *last)
{
    size_t right_frames;
    if (first != NULL) *first = 0;
    if (last != NULL) *last = 0;
    if (ui == NULL || ui->drone_output_frames == 0 ||
        ui->drone_source_last <= ui->drone_split_frame ||
        ui->drone_overlap_frames == 0)
        return 0;
    right_frames = ui->drone_source_last - ui->drone_split_frame;
    if (right_frames > ui->drone_output_frames ||
        ui->drone_overlap_frames > right_frames)
        return 0;
    if (first != NULL) *first = right_frames - ui->drone_overlap_frames;
    if (last != NULL) *last = right_frames;
    return 1;
}

int ts_ui_drone_waveform_contains(int x, int y)
{
    return x >= TS_DRONE_WAVE_X && x < TS_DRONE_WAVE_X + TS_DRONE_WAVE_W &&
           y >= TS_DRONE_WAVE_Y && y < TS_DRONE_WAVE_Y + TS_DRONE_WAVE_H;
}

int ts_ui_drone_crossfade_handle_from_point(const TsUiState *ui, int x, int y)
{
    size_t first;
    size_t last;
    int first_x;
    int last_x;
    if (!ts_ui_drone_waveform_contains(x, y) ||
        !drone_crossfade_range(ui, &first, &last))
        return 0;
    first_x = TS_DRONE_WAVE_X +
              (int)(first * TS_DRONE_WAVE_W / ui->drone_output_frames);
    last_x = TS_DRONE_WAVE_X +
             (int)(last * TS_DRONE_WAVE_W / ui->drone_output_frames);
    if (abs(x - first_x) <= 5 && abs(x - last_x) <= 5)
        return x <= first_x + (last_x - first_x) / 2 ? 1 : 2;
    if (abs(x - first_x) <= 5) return 1;
    if (abs(x - last_x) <= 5) return 2;
    return 0;
}

static void mini_playhead(TsFramebuffer *fb, const TsUiState *ui,
                          const TsSample *sample, int x, int y,
                          int width, int height, size_t first, size_t last);

static void drone_waveform(TsFramebuffer *fb, const TsUiState *ui)
{
    const TsSample *sample = ui->drone_preview_sample;
    size_t crossfade_first = 0;
    size_t crossfade_last = 0;
    int has_crossfade = drone_crossfade_range(
        ui, &crossfade_first, &crossfade_last);
    int center = TS_DRONE_WAVE_Y + TS_DRONE_WAVE_H / 2;
    rect(fb, TS_DRONE_WAVE_X, TS_DRONE_WAVE_Y,
         TS_DRONE_WAVE_W, TS_DRONE_WAVE_H, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(8, 8, 8)));
    for (int x = TS_DRONE_WAVE_X; x < TS_DRONE_WAVE_X + TS_DRONE_WAVE_W;
         x += 50)
        rect(fb, x, TS_DRONE_WAVE_Y, 1, TS_DRONE_WAVE_H, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(35, 32, 36)));
    if (has_crossfade) {
        int first_x = TS_DRONE_WAVE_X +
                      (int)(crossfade_first * TS_DRONE_WAVE_W /
                            ui->drone_output_frames);
        int last_x = TS_DRONE_WAVE_X +
                     (int)(crossfade_last * TS_DRONE_WAVE_W /
                           ui->drone_output_frames);
        if (last_x <= first_x) last_x = first_x + 1;
        rect(fb, first_x, TS_DRONE_WAVE_Y, last_x - first_x,
             TS_DRONE_WAVE_H, PAL_WAVE_SELECTION);
    }
    rect(fb, TS_DRONE_WAVE_X, center, TS_DRONE_WAVE_W, 1, ts_theme_color(active_palette(), render_group, TS_COLOR_EDGE, RGB(80, 73, 81)));
    if (sample != NULL && sample->data != NULL && sample->frames > 0) {
        TsWaveformRequest request;
        TsWaveformCache *cache = waveform_cache(TS_UI_WAVEFORM_DRONE);
        memset(&request, 0, sizeof(request));
        request.sample = sample;
        request.last = sample->frames;
        request.width = TS_DRONE_WAVE_W;
        request.revision = ui->waveform_revisions[TS_UI_WAVEFORM_DRONE];
        (void)ts_waveform_cache_prepare(cache, &request);
        for (int column = 0; column < TS_DRONE_WAVE_W; ++column) {
            const TsWaveformColumn *analysis = &cache->columns[column];
            size_t first = analysis->first;
            size_t last = analysis->last;
            float minimum = analysis->minimum;
            float maximum = analysis->maximum;
            int y0;
            int y1;
            uint32_t color;
            if (minimum < -1.0f) minimum = -1.0f;
            if (minimum > 1.0f) minimum = 1.0f;
            if (maximum < -1.0f) maximum = -1.0f;
            if (maximum > 1.0f) maximum = 1.0f;
            y0 = center - (int)lrintf(maximum * (TS_DRONE_WAVE_H / 2 - 3));
            y1 = center - (int)lrintf(minimum * (TS_DRONE_WAVE_H / 2 - 3));
            color = has_crossfade && first < crossfade_last && last > crossfade_first ?
                    PAL_BLOCK_TEXT : PAL_NOTE;
            wave_line(fb, TS_DRONE_WAVE_X + column, y0,
                      TS_DRONE_WAVE_X + column, y1, color);
        }
    } else {
        text(fb, 224, 108, "PREVIEW WAVEFORM UNAVAILABLE", PAL_EFFECT, 1);
    }
    rect(fb, TS_DRONE_WAVE_X, TS_DRONE_WAVE_Y, 3, TS_DRONE_WAVE_H, PAL_TUNING);
    rect(fb, TS_DRONE_WAVE_X + TS_DRONE_WAVE_W - 3, TS_DRONE_WAVE_Y,
         3, TS_DRONE_WAVE_H, PAL_TUNING);
    if (has_crossfade) {
        int first_x = TS_DRONE_WAVE_X +
                      (int)(crossfade_first * TS_DRONE_WAVE_W /
                            ui->drone_output_frames);
        int last_x = TS_DRONE_WAVE_X +
                     (int)(crossfade_last * TS_DRONE_WAVE_W /
                           ui->drone_output_frames);
        rect(fb, first_x - 1, TS_DRONE_WAVE_Y, 3, TS_DRONE_WAVE_H, PAL_EFFECT);
        rect(fb, last_x - 1, TS_DRONE_WAVE_Y, 3, TS_DRONE_WAVE_H, PAL_EFFECT);
    }
    mini_playhead(fb, ui, sample,
                  TS_DRONE_WAVE_X, TS_DRONE_WAVE_Y,
                  TS_DRONE_WAVE_W, TS_DRONE_WAVE_H,
                  0u, sample != NULL ? sample->frames : 0u);
}

static void drone_render(TsFramebuffer *fb, const TsUiState *ui)
{
    char crossfade[64];
    char output[64];
    frame(fb, TS_MODAL_PANEL_X, TS_MODAL_PANEL_Y,
          TS_MODAL_PANEL_W, TS_MODAL_PANEL_H, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(36, 33, 37)), PAL_MOUSE);
    text(fb, 20, 47, "DRONE MAKER", PAL_NOTE, 1);
    snprintf(crossfade, sizeof(crossfade), "CROSSFADE: %.2F MS",
             ui->drone_effective_crossfade_ms);
    text(fb, 414, 47, crossfade, PAL_EFFECT, 1);
    text(fb, 20, 63, "WHEEL COARSE  SHIFT+WHEEL FINE  DRAG EDGES - ZERO SNAP",
         ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(190, 185, 190)), 1);
    snprintf(output, sizeof(output), "OUT %zu  SPLIT %zu",
             ui->drone_output_frames, ui->drone_split_frame);
    text(fb, 476, 63, output, PAL_TUNING, 1);
    drone_waveform(fb, ui);
    button(fb, 20, 161, 110, "PREVIEW LOOP", ui->drone_preview_active);
    button(fb, 136, 161, 60, "STOP", 0);
    button(fb, 202, 161, 120, "COPY NEW TILE", 0);
    button(fb, 328, 161, 132, "REPLACE SELECTION", 0);
    button(fb, 466, 161, 80, "CANCEL", 0);
    text(fb, 20, 190, "P PREVIEW  SPACE STOP  C COPY  R REPLACE  ESC CANCEL",
         ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(190, 185, 190)), 1);
}

static int transform_frame_x(size_t frame, size_t first, size_t last)
{
    if (last <= first || frame <= first) return TS_TRANSFORM_WAVE_X;
    if (frame >= last) return TS_TRANSFORM_WAVE_X + TS_TRANSFORM_WAVE_W;
    return TS_TRANSFORM_WAVE_X +
           (int)((frame - first) * TS_TRANSFORM_WAVE_W / (last - first));
}

static void mini_playhead(TsFramebuffer *fb, const TsUiState *ui,
                          const TsSample *sample, int x, int y,
                          int width, int height, size_t first, size_t last)
{
    size_t frame_at;
    int marker_x;
    if (fb == NULL || ui == NULL || sample == NULL ||
        !ui->playback_active || ui->playhead_sample != sample ||
        ui->playhead_frames == 0u || last <= first || width <= 0) return;
    frame_at = ui->playhead_frame;
    if (frame_at < first || frame_at >= last) return;
    marker_x = x + (int)((frame_at - first) * (size_t)width / (last - first));
    if (marker_x >= x + width) marker_x = x + width - 1;
    rect(fb, marker_x, y, 1, height, ts_theme_legacy(active_palette(),render_group,TS_COLOR_PLAYHEAD,TS_PALETTE_PATTERN_VOLUME));
    rect(fb, marker_x > x ? marker_x - 1 : marker_x, y, 3, 3, ts_theme_legacy(active_palette(),render_group,TS_COLOR_PLAYHEAD,TS_PALETTE_PATTERN_VOLUME));
}

static void transform_waveform(TsFramebuffer *fb, const TsUiState *ui,
                               const TsInstrument *instrument)
{
    const TsSample *sample = &instrument->current;
    size_t first = instrument->view_first;
    size_t last = instrument->view_last;
    int middle = TS_TRANSFORM_WAVE_Y + TS_TRANSFORM_WAVE_H / 2;
    rect(fb, TS_TRANSFORM_WAVE_X, TS_TRANSFORM_WAVE_Y,
         TS_TRANSFORM_WAVE_W, TS_TRANSFORM_WAVE_H, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(8, 8, 8)));
    if (sample->data == NULL || sample->frames == 0u) return;
    if (last <= first || last > sample->frames) { first = 0u; last = sample->frames; }
    if (instrument->has_selection && instrument->selection_last > first &&
        instrument->selection_first < last) {
        int x0 = transform_frame_x(instrument->selection_first, first, last);
        int x1 = transform_frame_x(instrument->selection_last, first, last);
        if (x0 < TS_TRANSFORM_WAVE_X) x0 = TS_TRANSFORM_WAVE_X;
        if (x1 > TS_TRANSFORM_WAVE_X + TS_TRANSFORM_WAVE_W)
            x1 = TS_TRANSFORM_WAVE_X + TS_TRANSFORM_WAVE_W;
        rect(fb, x0, TS_TRANSFORM_WAVE_Y, x1 - x0,
             TS_TRANSFORM_WAVE_H, PAL_WAVE_SELECTION);
    }
    rect(fb, TS_TRANSFORM_WAVE_X, middle, TS_TRANSFORM_WAVE_W, 1, PAL_BUTTON);
    TsWaveformRequest request;
    TsWaveformCache *cache = waveform_cache(TS_UI_WAVEFORM_TRANSFORM);
    memset(&request, 0, sizeof(request));
    request.sample = sample;
    request.first = first;
    request.last = last;
    request.width = TS_TRANSFORM_WAVE_W;
    request.replacement = ui->transform_preview_sample;
    request.replacement_first = ui->transform_preview_first;
    request.replacement_last = ui->transform_preview_last;
    request.revision = ui->waveform_revisions[TS_UI_WAVEFORM_TRANSFORM];
    (void)ts_waveform_cache_prepare(cache, &request);
    for (int column = 0; column < TS_TRANSFORM_WAVE_W; ++column) {
        const TsWaveformColumn *analysis = &cache->columns[column];
        size_t begin = analysis->first;
        size_t end = analysis->last;
        float low = analysis->minimum;
        float high = analysis->maximum;
        int y0;
        int y1;
        y0 = middle - (int)lrintf(high * (TS_TRANSFORM_WAVE_H / 2 - 4));
        y1 = middle - (int)lrintf(low * (TS_TRANSFORM_WAVE_H / 2 - 4));
        if (y0 > y1) { int swap = y0; y0 = y1; y1 = swap; }
        if (y0 < TS_TRANSFORM_WAVE_Y) y0 = TS_TRANSFORM_WAVE_Y;
        if (y1 >= TS_TRANSFORM_WAVE_Y + TS_TRANSFORM_WAVE_H)
            y1 = TS_TRANSFORM_WAVE_Y + TS_TRANSFORM_WAVE_H - 1;
        rect(fb, TS_TRANSFORM_WAVE_X + column, y0, 1,
             y1 > y0 ? y1 - y0 + 1 : 1,
             ui->transform_preview_available &&
             end > ui->transform_preview_first &&
             begin < ui->transform_preview_last ? PAL_EFFECT :
             instrument->has_selection && end > instrument->selection_first &&
             begin < instrument->selection_last ? PAL_BLOCK_TEXT : PAL_NOTE);
    }
    if (instrument->has_selection) {
        int x0 = transform_frame_x(instrument->selection_first, first, last);
        int x1 = transform_frame_x(instrument->selection_last, first, last);
        if (x0 >= TS_TRANSFORM_WAVE_X &&
            x0 < TS_TRANSFORM_WAVE_X + TS_TRANSFORM_WAVE_W)
            rect(fb, x0, TS_TRANSFORM_WAVE_Y, 2, TS_TRANSFORM_WAVE_H, PAL_EFFECT);
        if (x1 > TS_TRANSFORM_WAVE_X &&
            x1 <= TS_TRANSFORM_WAVE_X + TS_TRANSFORM_WAVE_W)
            rect(fb, x1 - 2, TS_TRANSFORM_WAVE_Y, 2, TS_TRANSFORM_WAVE_H, PAL_EFFECT);
    }
    if (ui->playhead_sample == ui->transform_preview_sample &&
        ui->transform_preview_sample != NULL && ui->playhead_frames > 0u) {
        size_t span = ui->transform_preview_last > ui->transform_preview_first ?
                      ui->transform_preview_last - ui->transform_preview_first : 0u;
        size_t mapped = ui->transform_preview_first +
            (size_t)((double)ui->playhead_frame * (double)span /
                     (double)ui->playhead_frames);
        TsUiState mapped_ui = *ui;
        mapped_ui.playhead_sample = sample;
        mapped_ui.playhead_frame = mapped;
        mini_playhead(fb, &mapped_ui, sample,
                      TS_TRANSFORM_WAVE_X, TS_TRANSFORM_WAVE_Y,
                      TS_TRANSFORM_WAVE_W, TS_TRANSFORM_WAVE_H, first, last);
    } else {
        mini_playhead(fb, ui, sample,
                      TS_TRANSFORM_WAVE_X, TS_TRANSFORM_WAVE_Y,
                      TS_TRANSFORM_WAVE_W, TS_TRANSFORM_WAVE_H, first, last);
    }
}

static void transform_control(TsFramebuffer *fb, const TsCdpRecipe *recipe,
                              const TsCdpRecipeValues *values, size_t index,
                              uint32_t sample_rate)
{
    const TsCdpControlSpec *control = &recipe->controls[index];
    int x = 20 + (int)index * 150;
    float value = ts_cdp_control_quantize(control, values->controls[index]);
    float amount = control->maximum > control->minimum ?
                   (value - control->minimum) /
                   (control->maximum - control->minimum) : 0.0f;
    char shown[48];
    ts_cdp_control_format(control, value, sample_rate, recipe->analysis_points,
                          recipe->analysis_overlap, shown, sizeof(shown));
    text(fb, x, 155, control->label, PAL_TUNING, 1);
    text(fb, x + 62, 155, shown, PAL_EFFECT, 1);
    frame(fb, x, 166, 140, 18, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(12, 12, 12)), PAL_BUTTON);
    rect(fb, x + 3, 169, (int)lrintf(amount * 134.0f), 12, PAL_BLOCK);
}

static void dsp_transform_control(TsFramebuffer *fb,
                                  const TsDspRecipe *recipe,
                                  const TsDspRecipeValues *values,
                                  size_t index)
{
    const TsDspRecipeControl *control;
    float amount;
    int x;
    char shown[48];
    if (recipe == NULL || values == NULL || index >= recipe->control_count) return;
    control = &recipe->controls[index];
    amount = values->controls[index];
    if (amount < 0.0f) amount = 0.0f;
    if (amount > 1.0f) amount = 1.0f;
    x = 20 + (int)index * 150;
    ts_dsp_recipe_control_format(control, amount, shown, sizeof(shown));
    text(fb, x, 155, control->label, PAL_TUNING, 1);
    text(fb, x + 62, 155, shown, PAL_EFFECT, 1);
    frame(fb, x, 166, 140, 18, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(12, 12, 12)), PAL_BUTTON);
    rect(fb, x + 3, 169, (int)lrintf(amount * 134.0f), 12, PAL_BLOCK);
}

static void transform_render(TsFramebuffer *fb, const TsUiState *ui,
                             const TsInstrument *instrument)
{
    const int dsp = ui->transform_backend == TS_TRANSFORM_BACKEND_DSP;
    const TsCdpRecipe *recipe = dsp ? NULL :
        ts_cdp_factory_recipe_at((size_t)ui->transform_recipe_index);
    const TsDspRecipe *dsp_recipe = dsp && ui->transform_dsp_slot >= 0 ?
        ts_dsp_factory_recipe_at((size_t)ui->transform_dsp_slot) : NULL;
    const char *name;
    const char *description;
    char mix[32];
    char selection[48];
    if (!dsp && recipe == NULL) recipe = ts_cdp_factory_recipe_at(0u);
    if ((dsp && dsp_recipe == NULL) || (!dsp && recipe == NULL)) return;
    name = dsp ? dsp_recipe->display_name : recipe->display_name;
    description = dsp ? dsp_recipe->description : recipe->description;
    frame(fb, 10, 40, 620, 264, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(36, 33, 37)), PAL_MOUSE);
    text(fb, 20, 46, "TRANSFORM", PAL_NOTE, 1);
    text(fb, dsp ? 476 : 452, 46, dsp ? "NATIVE DSP" : "OFFLINE CDP8",
         PAL_EFFECT, 1);
    transform_waveform(fb, ui, instrument);
    button(fb, 20, 126, 94, name, 1);
    text(fb, 124, 134, description, PAL_INSTRUMENT, 1);
    if (dsp) {
        for (size_t i = 0; i < dsp_recipe->control_count; ++i)
            dsp_transform_control(fb, dsp_recipe, &ui->transform_dsp_values, i);
        button(fb, 20, 190, 112, "AUTO PREVIEW", ui->transform_rendering);
    } else {
        for (size_t i = 0; i < recipe->control_count; ++i)
            transform_control(fb, recipe, &ui->transform_values, i,
                              instrument->current.sample_rate);
        if (recipe->mix_policy == TS_CDP_MIX_UNSUPPORTED)
            snprintf(mix, sizeof(mix), "MIX N/A");
        else
            snprintf(mix, sizeof(mix), "MIX %d%%",
                     (int)lrintf(ui->transform_values.mix * 100.0f));
        button(fb, 20, 190, 112, mix, 0);
    }
    button(fb, 142, 190, 110, "SELECTION",
           ui->transform_scope == TS_TRANSFORM_SELECTION &&
           instrument->has_selection);
    button(fb, 258, 190, 78, "WHOLE",
           ui->transform_scope == TS_TRANSFORM_WHOLE);
    snprintf(selection, sizeof(selection), instrument->has_selection ?
             "SEL %zu:%zu" : "NO SELECTION",
             instrument->selection_first, instrument->selection_last);
    text(fb, 350, 198, selection,
         instrument->has_selection ? PAL_TUNING : ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(150, 145, 150)), 1);
    button(fb, 20, 220, 80, ui->transform_rendering ? "WORKING" : "RENDER",
           ui->transform_rendering);
    button(fb, 106, 220, 74, "APPLY", ui->transform_preview_available);
    button(fb, 186, 220, 92,
           ui->transform_preview_active ? "STOP" : "AUDITION",
           ui->transform_preview_active);
    button(fb, 284, 220, 110, "SAVE/UPDATE", 0);
    button(fb, 400, 220, 70, ui->transform_rendering ? "CANCEL" : "BACK", 0);
    text(fb, 480, 228,
         ui->transform_preview_available ? ts_cdp_safety_name(ui->transform_safety) :
         dsp || ui->transform_runtime_available ? "READY" : "NO RUNTIME",
         ui->transform_safety == TS_CDP_SAFETY_HOT ? PAL_VOLUME : PAL_EFFECT, 1);
    text(fb, 20, 254, ui->transform_message, PAL_MOUSE, 1);
    text(fb, 20, 273,
         dsp ? "SPACE AUDITIONS  U SAVES PRESET  ESC CANCELS OR RETURNS" :
         ui->transform_runtime_available ?
         "CLICK NAME NEW TAKE  ENTER RENDERS  U SAVES  ESC RETURNS" :
         "SET CDP BIN PATH IN CONFIG - REQUIRED PROCESS WILL BE NAMED",
         dsp || ui->transform_runtime_available ? PAL_TUNING : PAL_VOLUME, 1);
}

#include "ts_ui_waveform_detail.inc"

static const int direction_offsets[] = {0, 68, 126, 206};
static const int direction_widths[] = {64, 54, 76, 100};
static const char *direction_names[] = {"DRONE", "PERC", "MELODIC", "EXPERIMENTAL"};

uint32_t ts_ui_direction_from_point(int fm, int x, int y)
{
    int left = fm ? 20 : 112;
    int top = fm ? 94 : TS_CANVAS_CONTROLS_Y;
    if (y < top || y >= top + 16) return 0;
    for (int i = 0; i < 4; ++i)
        if (x >= left + direction_offsets[i] && x < left + direction_offsets[i] + direction_widths[i])
            return 1u << i;
    return 0;
}

static void direction_buttons(TsFramebuffer *fb, int fm, uint32_t mask)
{
    int left = fm ? 20 : 112;
    int top = fm ? 94 : TS_CANVAS_CONTROLS_Y;
    for (int i = 0; i < 4; ++i)
        mini_button(fb, left + direction_offsets[i], top, direction_widths[i], direction_names[i], (mask & (1u << i)) != 0);
}

static void fm_render(TsFramebuffer *fb, const TsUiState *ui,
                      const TsInstrument *instrument)
{
    static const char *lock_names[5] = {"PITCH", "WAVE", "LFO", "FILTER", "STRUCT"};
    static const uint32_t lock_bits[5] = {
        TS_FM_MUTATE_PITCH, TS_FM_MUTATE_WAVE, TS_FM_MUTATE_LFO,
        TS_FM_MUTATE_FILTER, TS_FM_MUTATE_STRUCTURE
    };
    const TsSample *preview = ui->fm_preview_sample;
    frame(fb, 10, 38, 620, 276, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(36, 33, 37)), PAL_MOUSE);
    text(fb, 20, 46, "FM SOUND LOGIC", PAL_NOTE, 1);
    mini_button(fb,178,42,78,"UNISON",ui->fm_patch.structure==TS_FM_STRUCTURE_UNISON);
    if (ts_fm_voice_count(&ui->fm_patch) > TS_FM_OPERATOR_COUNT)
        mini_button(fb,262,42,90,ui->fm_voice_bank?"VOICES 7-12":"VOICES 1-6",ui->fm_voice_bank);
    if(ui->fm_preview_pending || ui->fm_preview_job)
        text(fb,370,46,"UPDATING",PAL_MOUSE,1);
    text(fb, 474, 46, ui->fm_patch.structure == TS_FM_STRUCTURE_UNISON ?
         "12-VOICE UNISON" : "SIX-VOICE FM", PAL_EFFECT, 1);
    frame(fb, 20, 62, 600, 29, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(8, 8, 8)), PAL_BUTTON);
    rect(fb, 22, 76, 596, 1, PAL_BUTTON);
    if (preview != NULL && preview->data != NULL && preview->frames > 1u) {
        TsWaveformRequest request={0};request.sample=preview;request.last=preview->frames;
        request.width=596;request.revision=ui->waveform_revisions[TS_UI_WAVEFORM_FM];
        TsWaveformCache *cache=waveform_cache(TS_UI_WAVEFORM_FM);
        (void)ts_waveform_cache_prepare(cache,&request);
        detail_sample(fb,0,22,63,596,44,&request,TS_WAVEFORM_DISPLAY_STEREO,
            PAL_INSTRUMENT,PAL_WAVE_RIGHT,PAL_INSTRUMENT,PAL_WAVE_RIGHT,0,0,0,2);
        for (int column = 0; column < 596; ++column) {
            float low=cache->columns[column].left_minimum;
            float high=cache->columns[column].left_maximum;
            {
                int y0 = 76 - (int)lrintf(high * 12.0f);
                int y1 = 76 - (int)lrintf(low * 12.0f);
                if (y0 < 64) y0 = 64;
                if (y1 > 89) y1 = 89;
                rect(fb, 22 + column, y0, 1, y1 - y0 + 1, PAL_INSTRUMENT);
            }
        }
    }
    detail_capture_slot(fb,0);
    mini_playhead(fb, ui, preview, 22, 63, 596, 27,
                  0u, preview != NULL ? preview->frames : 0u);
    direction_buttons(fb, 1, ui->fm_patch.directions |
                      (ui->fm_patch.drone_mode ? TS_FM_DIRECTION_DRONE : 0u));
    text(fb, 342, 99, "COMBINE SOUND DIRECTIONS", PAL_TUNING, 1);
    for (int page = 0; page < TS_FM_PAGE_COUNT; ++page) {
        int x = 20 + page * 86;
        button(fb, x, 116, 82, ts_fm_page_name((TsFmPage)page),
               ui->fm_page == (TsFmPage)page);
    }
    for (int column = 0; column < TS_FM_OPERATOR_COUNT; ++column) {
        int x = 20 + column * 100;
        int control = ts_ui_fm_control_index(ui, column);
        int voice = ts_ui_fm_voice_index(ui, column);
        if (control < 0) continue;
        char label[24];
        char value[32];
        float amount = ts_fm_control_normalized(&ui->fm_patch, ui->fm_page, control);
        int disabled = !ts_fm_control_available(&ui->fm_patch, ui->fm_page, control);
        ts_fm_control_format(&ui->fm_patch, ui->fm_page, control,
                             label, sizeof(label), value, sizeof(value));
        text(fb, x, 146, label, disabled ? ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(112, 108, 114)) : PAL_TUNING, 1);
        text(fb, x, 158, value, disabled ? ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(112, 108, 114)) : PAL_EFFECT, 1);
        frame(fb, x, 171, 94, 17, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(12, 12, 12)), PAL_BUTTON);
        rect(fb, x + 3, 174, (int)lrintf(amount * 88.0f), 11,
             disabled ? ts_theme_color(active_palette(), render_group, TS_COLOR_EDGE, RGB(70, 66, 72)) : PAL_BLOCK);
        if (voice >= 0) button(fb, x, 193, 94,
               (ui->fm_patch.active_mask & (1u << voice)) != 0u ?
               "VOICE ON" : "VOICE OFF",
               (ui->fm_patch.active_mask & (1u << voice)) != 0u);
    }
    if (ui->fm_page == TS_FM_PAGE_PITCH) {
        static const char *pitch_classes[12] = {
            "C", "C#", "D", "D#", "E", "F",
            "F#", "G", "G#", "A", "A#", "B"
        };
        char root[24];
        char scale[32];
        text(fb, 20, 225, "RANDOM PITCH", PAL_NOTE, 1);
        button(fb, 96, 218, 112,
               ui->fm_patch.pitch_lock ? "PITCH LOCK" : "PITCH OPEN",
               ui->fm_patch.pitch_lock);
        snprintf(root, sizeof(root), "ROOT %s",
                 pitch_classes[ui->fm_patch.pitch_root]);
        button(fb, 214, 218, 96, root, 0);
        snprintf(scale, sizeof(scale), "SCALE %s",
                 ts_fm_pitch_scale_name(ui->fm_patch.pitch_scale));
        button(fb, 316, 218, 132, scale, 0);
        button(fb, 454, 218, 166, "APPLY PITCHES", 0);
    } else {
        text(fb, 20, 225, "MUTATE", PAL_NOTE, 1);
        for (int lock = 0; lock < 5; ++lock)
            button(fb, 76 + lock * 108, 218, 102, lock_names[lock],
                   (ui->fm_patch.mutation_mask & lock_bits[lock]) != 0u);
    }
    button(fb, 20, 252, 88, "RANDOMIZE", 0);
    button(fb, 114, 252, 90, "MAKE BANK", 0);
    button(fb, 210, 252, 66, "APPLY", 0);
    button(fb, 282, 252, 84, "AUDITION", 0);
    button(fb, 372, 252, 70, ui->keyboard_hold ? "HOLD ON" : "HOLD",
           ui->keyboard_hold);
    button(fb, 448, 252, 64, "BACK", 0);
    {
        char output[24];
        snprintf(output, sizeof(output), "OUT %03d", ui->config.fm_output_percent);
        slider(fb, 518, 252, 102, output,
               (float)ui->config.fm_output_percent / 100.0f, PAL_EFFECT);
    }
    {
        char count[24];
        snprintf(count, sizeof(count), "COUNT %d", ui->config.fm_bank_count);
        button(fb, 20, 278, 86, count, 0);
    }
    button(fb, 112, 278, 100, "EXTREME", ui->fm_patch.extreme_mode);
    button(fb, 218, 278, 86,
           instrument != NULL && instrument->family_trajectory ?
           "CHAIN ON" : "CHAIN OFF",
           instrument != NULL && instrument->family_trajectory);
    {
        char range[32];
        float amount = instrument != NULL ? instrument->family_mutation : 0.0f;
        if (amount < 0.0f) amount = 0.0f;
        if (amount > 1.0f) amount = 1.0f;
        snprintf(range, sizeof(range), "RANGE %d", (int)lrintf(amount * 100.0f));
        text(fb, 314, 286, range, PAL_TUNING, 1);
        frame(fb, 386, 279, 234, 20, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(12, 12, 12)), PAL_BUTTON);
        rect(fb, 389, 282, (int)lrintf(amount * 228.0f), 14, PAL_BLOCK);
    }
    text(fb, 20, 306, ui->fm_message, PAL_MOUSE, 1);
    if (ui->fm_bank_choice_open) {
        frame(fb, 62, 218, 516, 92, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(28, 25, 30)), PAL_VOLUME);
        char title[64], detail[80];
        snprintf(title, sizeof(title), "MAKE A %d-SOUND FM BANK?", ui->config.fm_bank_count);
        snprintf(detail, sizeof(detail), "TILE 01 IS THE PATCH; %d VARIATIONS AT THIS RANGE", ui->config.fm_bank_count - 1);
        text(fb, 82, 226, title, PAL_NOTE, 1);
        text(fb, 82, 242, detail, PAL_MOUSE, 1);
        text(fb, 82, 257,
             "REPLACE AFFECTS ONLY COUNT TILES; PROTECTED TILES ARE SAFE",
             PAL_TUNING, 1);
        button(fb, 82, 278, 132, "REPLACE PAGE", 0);
        button(fb, 220, 278, 150, "NEW SAMPLE PAGE", 1);
        button(fb, 376, 278, 94, "CANCEL", 0);
    } else if (ui->fm_full_choice_open) {
        frame(fb, 72, 226, 496, 80, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(28, 25, 30)), PAL_VOLUME);
        text(fb, 92, 234, "THIS SAMPLE PAGE IS FULL", PAL_NOTE, 1);
        text(fb, 92, 250,
             "OVERWRITE THIS TILE OR CONTINUE THE CHAIN ON A NEW PAGE?",
             PAL_MOUSE, 1);
        button(fb, 92, 274, 126, "OVERWRITE", 0);
        button(fb, 224, 274, 150, "NEW SAMPLE PAGE", 1);
        button(fb, 380, 274, 94, "CANCEL", 0);
    }
}

static int palette_mosaic_x(int slot)
{
    return slot?TS_PALETTE_MOSAIC_TILE_X+(slot-1)*TS_PALETTE_MOSAIC_TILE_STEP:TS_PALETTE_MOSAIC_HIGHLIGHT_X;
}
static int palette_mosaic_width(int slot)
{
    return slot?TS_PALETTE_MOSAIC_TILE_W:TS_PALETTE_MOSAIC_HIGHLIGHT_W;
}
static void palette_render(TsFramebuffer *fb, const TsUiState *ui)
{
    static const char *const short_names[TS_PALETTE_TAPESISTER_COLOR_COUNT] = {
        "TITLE", "ACTIVE", "ACT TEXT", "POINTER", "DESKTOP", "CONTROLS", "WAVE",
        "PRIMARY", "EDGE/ZERO", "LOOP", "EFFECT", "SPARE", "WAVE SEL", "ACT TILE",
        "WAVE LEFT", "WAVE RIGHT", "WAVE SUM", "SISTER H", "SISTER V"
    };
    static const char *const channel_names[3] = {"RED", "GREEN", "BLUE"};
    char value[48];
    uint32_t selected = ui->palette.colors[ui->palette_entry];
    frame(fb, TS_MODAL_PANEL_X, TS_MODAL_PANEL_Y,
          TS_MODAL_PANEL_W, TS_MODAL_PANEL_H, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(36, 33, 37)), PAL_MOUSE);
    text(fb, 20, 45, "PALETTE EDITOR", PAL_NOTE, 1);
    text(fb, 438, 45, "LIVE TAPESISTER COLORS", PAL_EFFECT, 1);
    for (int color = 0; color < TS_PALETTE_TAPESISTER_COLOR_COUNT; ++color) {
        int column = color % TS_PALETTE_SWATCH_COLUMNS;
        int row = color / TS_PALETTE_SWATCH_COLUMNS;
        int x = TS_PALETTE_SWATCH_X + column * TS_PALETTE_SWATCH_STEP_X;
        int y = TS_PALETTE_SWATCH_Y + row * TS_PALETTE_SWATCH_STEP_Y;
        uint32_t entry = ui->palette.colors[color];
        rect(fb, x, y, TS_PALETTE_SWATCH_W, TS_PALETTE_SWATCH_H,
             color == ui->palette_entry ? PAL_BLOCK : ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(18, 18, 18)));
        if (color == ui->palette_entry) {
            rect(fb, x, y, TS_PALETTE_SWATCH_W, 1, PAL_MOUSE);
            rect(fb, x, y + TS_PALETTE_SWATCH_H - 1, TS_PALETTE_SWATCH_W, 1, PAL_MOUSE);
            rect(fb, x, y, 1, TS_PALETTE_SWATCH_H, PAL_MOUSE);
            rect(fb, x + TS_PALETTE_SWATCH_W - 1, y, 1, TS_PALETTE_SWATCH_H, PAL_MOUSE);
        }
        rect(fb, x + 3, y + 3, 11, 7, entry);
        text(fb, x + 18, y + 3, short_names[color],
             color == ui->palette_entry ? PAL_BLOCK_TEXT : ts_theme_color(active_palette(), render_group, TS_COLOR_TEXT, RGB(222, 218, 214)), 1);
    }
    snprintf(value, sizeof(value), "%s  #%06X",
             ui->palette_entry<TS_PALETTE_TAPESISTER_COLOR_COUNT?short_names[ui->palette_entry]:ts_palette_color_name((TsPaletteColor)ui->palette_entry),
             (unsigned)(selected & 0xffffffu));
    /* The palette now has three swatch rows. Keep the selected-color readout
       in the free lower-middle lane rather than painting across row three. */
    text(fb, 250, 139, value, PAL_INSTRUMENT, 1);
    for (int component = 0; component < 3; ++component) {
        float amount = ts_palette_component(&ui->palette,
                       (TsPaletteColor)ui->palette_entry, component) / 255.0f;
        int y = TS_PALETTE_SLIDER_Y + component * TS_PALETTE_SLIDER_STEP_Y;
        compact_slider(fb, TS_PALETTE_SLIDER_X, y, TS_PALETTE_SLIDER_W,
                       channel_names[component], amount,
                       ts_palette_component(&ui->palette,
                           (TsPaletteColor)ui->palette_entry, component),
                       component == 0 ? PAL_TEXT : component == 1 ?
                       PAL_INSTRUMENT : PAL_TUNING,
                       component == ui->palette_channel);
    }
    compact_slider(fb, TS_PALETTE_CONTRAST_X, TS_PALETTE_SLIDER_Y,
                   TS_PALETTE_CONTRAST_W, "DESKTOP",
                   (float)(ui->palette.desktop_contrast - 1) / 99.0f,
                   ui->palette.desktop_contrast, PAL_DESKTOP,
                   ui->palette_channel == 3);
    compact_slider(fb, TS_PALETTE_CONTRAST_X,
                   TS_PALETTE_SLIDER_Y + TS_PALETTE_SLIDER_STEP_Y,
                   TS_PALETTE_CONTRAST_W, "BUTTONS",
                   (float)(ui->palette.buttons_contrast - 1) / 99.0f,
                   ui->palette.buttons_contrast, PAL_BUTTON,
                   ui->palette_channel == 4);
    text(fb, 432, 106, "COLOR", PAL_TUNING, 1);
    frame(fb, 432, 116, 70, 38, selected, PAL_MOUSE);
    text(fb, 510, 106, "WAVE SEL", PAL_TUNING, 1);
    frame(fb, 510, 116, 108, 38, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(8, 8, 8)), PAL_MOUSE);
    rect(fb, 538, 119, 40, 32, PAL_WAVE_SELECTION);
    rect(fb, 513, 135, 102, 1, ts_theme_color(active_palette(), render_group, TS_COLOR_EDGE, RGB(74, 67, 75)));
    for (int x = 516; x < 612; x += 8) {
        int height = 8 + ((x / 8) % 4) * 4;
        rect(fb, x, 136 - height / 2, 1, height,
             x >= 538 && x < 578 ? PAL_BLOCK_TEXT : PAL_NOTE);
    }
    text(fb, 541, 121, "0.25S", PAL_EFFECT, 1);
    text(fb,20,157,"MOSAIC",PAL_TUNING,1);
    for(int slot=0;slot<TS_PALETTE_MOSAIC_COLOR_COUNT;++slot) {
        int color=TS_PALETTE_MOSAIC_HIGHLIGHT+slot,x=palette_mosaic_x(slot),w=palette_mosaic_width(slot);
        int active=color==ui->palette_entry;
        frame(fb,x,TS_PALETTE_MOSAIC_Y,w,TS_PALETTE_MOSAIC_H,active?PAL_BLOCK:ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(18,18,18)),active?PAL_MOUSE:ts_theme_color(active_palette(), render_group, TS_COLOR_EDGE, RGB(70,61,75)));
        rect(fb,x+3,TS_PALETTE_MOSAIC_Y+3,11,10,ui->palette.colors[color]);
        char label[12];if(slot)snprintf(label,sizeof(label),"%d",slot);else snprintf(label,sizeof(label),"HILITE");
        text(fb,x+18,TS_PALETTE_MOSAIC_Y+5,label,active?PAL_BLOCK_TEXT:ts_theme_color(active_palette(), render_group, TS_COLOR_TEXT, RGB(222,218,214)),1);
    }
    text(fb, TS_PALETTE_TAPEHEAD_X, 159, "TAPEHEAD EYEDROPPER", PAL_TUNING, 1);
    for (int swatch = 0; swatch < ts_palette_tapehead_swatch_count(); ++swatch) {
        TsPaletteColor source = ts_palette_tapehead_swatch_color(swatch);
        int x = TS_PALETTE_TAPEHEAD_X + swatch * TS_PALETTE_TAPEHEAD_STEP_X;
        int defined = ts_palette_color_is_defined(&ui->palette_suggestions, source);
        uint32_t color = defined ? ui->palette_suggestions.colors[source] :
                                   ts_theme_color(active_palette(), render_group, TS_COLOR_GRID, RGB(92, 88, 92));
        rect(fb, x, TS_PALETTE_TAPEHEAD_Y, TS_PALETTE_TAPEHEAD_W,
             TS_PALETTE_TAPEHEAD_H, color);
        if (!defined) {
            rect(fb, x + 1, TS_PALETTE_TAPEHEAD_Y + 1, 1,
                 TS_PALETTE_TAPEHEAD_H - 2, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(42, 40, 42)));
            rect(fb, x + TS_PALETTE_TAPEHEAD_W - 2,
                 TS_PALETTE_TAPEHEAD_Y + 1, 1,
                 TS_PALETTE_TAPEHEAD_H - 2, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(42, 40, 42)));
        }
    }
    for (size_t i = 0; i < sizeof(palette_buttons) / sizeof(palette_buttons[0]); ++i)
        button(fb, palette_buttons[i].x, TS_PALETTE_ACTION_Y,
               palette_buttons[i].width, palette_buttons[i].label,
               i + 1u == TS_UI_PALETTE_ACTION_DONE);
    text(fb, 462, 187, "PGUP/DN COLOR  ARROWS", PAL_TUNING, 1);
}

int ts_ui_request_startup_welcome(TsUiState *ui, int splash_complete,
                                  int audio_ready)
{
    if (ui == NULL || !splash_complete || ui->startup_welcome_playback_requested)
        return 0;
    ui->startup_welcome_playback_requested = 1;
    return ui->startup_welcome_installed && ui->startup_welcome_autoplay && audio_ready;
}

void ts_ui_init(TsUiState *ui)
{
    memset(ui, 0, sizeof(*ui));
    ui->audio_cpu_percent=-1;
    ui->play_on_select = 1;
    ts_portal_ui_init(&ui->portal);
    ts_raw_import_settings_default(&ui->import_raw_settings);
    for (int i = 0; i < TS_UI_WAVEFORM_COUNT; ++i)
        ui->waveform_revisions[i] = 1u;
    ts_warp_gesture_init(&ui->warp_gesture);
    ts_smear_gesture_init(&ui->smear_gesture);
    ts_tear_gesture_init(&ui->tear_gesture);
    ts_stretch_gesture_init(&ui->stretch_gesture);
    ts_canvas_gesture_init(&ui->canvas_gesture);
    ts_amplitude_gesture_init(&ui->amplitude_gesture);
    ts_material_macro_gesture_init(&ui->material_macro_gesture);
    ui->amplitude_profile_first_x = TS_WAVE_W;
    ui->amplitude_profile_last_x = -1;
    ui->mouse_note = -1;
    ui->bank_view_slot = -1;
    ui->load_bank_slot = -1;
    ui->playhead_bank_slot = -1;
    ui->drone_source_slot = -1;
    ui->capture_destination_slot = -1;
    ui->quick_capture_page=ui->quick_capture_slot=-1;
    ui->captured_tile_page=ui->captured_tile_slot=-1;
    ui->capture_source_slot = -1;
    ui->overdub_confirm_slot = -1;
    ui->capture_state = TS_CAPTURE_IDLE;
    ui->external_record_bank = 0;
    ui->record_source = TS_RECORD_SOURCE_EXT;
    ui->mosaic_record_source = TS_RECORD_SOURCE_DRY;
    ui->master_output.gain = 1.0f;
    ui->master_output.limiter_ceiling_db = -1.0f;
    ui->renaming_bank_slot = -1;
    ui->renaming_recipe_slot = -1;
    ui->audition_source = TS_AUDITION_CURRENT;
    ui->show_keyboard = 1;
    ui->keyboard_octave = 4;
    ui->keyboard_base_note = TS_KEYBOARD_BASE_NOTE;
    ts_keyboard_sequence_settings_default(&ui->keyboard_sequence);
    ui->keyboard_sequence_level = 1;
    ui->keyboard_sequence_current = -1;
    ui->tune_reference.root_note = TS_KEYBOARD_BASE_NOTE;
    ui->tune_reference.fine_tune_cents = 0.0f;
    ui->show_recipes = 0;
    ui->cdp_page = 0;
    ui->dsp_page = 0;
    ts_browser_init(&ui->browser);
    ts_config_init(&ui->config);
    ui->router_live=ui->config.router;
    ts_ui_refresh_cdp_catalog(ui);
    ts_palette_default(&ui->palette);
    ui->palette_entry = TS_PALETTE_PATTERN_TEXT;
    ui->palette_channel = 0;
    ts_recipe_bank_init(&ui->recipes);
    ui->transform_scope = TS_TRANSFORM_WHOLE;
    ui->transform_backend = TS_TRANSFORM_BACKEND_CDP;
    ui->transform_recipe_index = -1;
    ui->transform_dsp_slot = -1;
    ui->transform_safety = TS_CDP_SAFETY_INVALID;
    ui->fm_page = TS_FM_PAGE_PITCH;
    snprintf(ui->fm_message, sizeof(ui->fm_message),
             "ADJUST A PAGE OR PLAY THE SYNTH");
    for (size_t recipe = 0; recipe < ts_cdp_factory_recipe_count(); ++recipe)
        ts_cdp_recipe_values_default(ts_cdp_factory_recipe_at(recipe),
                                     &ui->cdp_presets[recipe]);
    for (size_t recipe = 0; recipe < ts_dsp_factory_recipe_count(); ++recipe)
        ts_dsp_recipe_values_default(ts_dsp_factory_recipe_at(recipe),
                                     &ui->dsp_presets[recipe]);
    ui->transform_values = ui->cdp_presets[0];
    snprintf(ui->transform_message, sizeof(ui->transform_message),
             "SELECT A SCOPE AND RENDER");
    snprintf(ui->status, sizeof(ui->status), "READY - SELECT A TILE, LOAD, OR CREATE");
}

void ts_ui_refresh_cdp_catalog(TsUiState *ui)
{
    if (ui == NULL) return;
    ts_cdp_catalog_view_build(&ui->cdp_catalog,
                              ui->config.cdp_process_enabled,
                              TS_CDP_CATALOG_CAPACITY);
    if (ui->cdp_page < 0 || ui->cdp_page >= TS_CDP_VISIBLE_BANK_COUNT)
        ui->cdp_page = 0;
}

int ts_ui_config_field_from_point(int x, int y)
{
    if (x < TS_CONFIG_FIELD_X || x >= TS_CONFIG_FIELD_X + TS_CONFIG_FIELD_W)
        return -1;
    for (int field = 0; field < TS_CONFIG_FIELD_COUNT; ++field) {
        int top = TS_CONFIG_FIELD_Y + field * TS_CONFIG_FIELD_STEP_Y;
        if (y >= top && y < top + TS_CONFIG_FIELD_H) return field;
    }
    return -1;
}

TsUiImportAction ts_ui_import_action_from_point(int x, int y)
{
    if (y >= 39 && y < 62) {
        if (x >= 34 && x < 142) return TS_UI_IMPORT_ACTION_SHOW_BROWSER;
        if (x >= 150 && x < 246) return TS_UI_IMPORT_ACTION_SHOW_PREVIEW;
    }
    if (y >= 188 && y < 211) {
        if (x >= 36 && x < 124) return TS_UI_IMPORT_ACTION_MODE;
        if (x >= 132 && x < 156) return TS_UI_IMPORT_ACTION_ENCODING_PREVIOUS;
        if (x >= 276 && x < 300) return TS_UI_IMPORT_ACTION_ENCODING_NEXT;
        if (x >= 308 && x < 388) return TS_UI_IMPORT_ACTION_ENDIAN;
        if (x >= 396 && x < 466) return TS_UI_IMPORT_ACTION_CHANNELS;
        if (x >= 474 && x < 604) return TS_UI_IMPORT_ACTION_NORMALIZE;
    }
    if (y >= 218 && y < 241) {
        if (x >= 36 && x < 60) return TS_UI_IMPORT_ACTION_RATE_PREVIOUS;
        if (x >= 172 && x < 196) return TS_UI_IMPORT_ACTION_RATE_NEXT;
        if (x >= 214 && x < 238) return TS_UI_IMPORT_ACTION_OFFSET_PREVIOUS;
        if (x >= 430 && x < 454) return TS_UI_IMPORT_ACTION_OFFSET_NEXT;
    }
    if (y >= 286 && y < 309) {
        if (x >= 36 && x < 136) return TS_UI_IMPORT_ACTION_AUDITION;
        if (x >= 142 && x < 212) return TS_UI_IMPORT_ACTION_LOOP;
        if (x >= 218 && x < 314) return TS_UI_IMPORT_ACTION_ACCEPT;
        if (x >= 320 && x < 468)
            return TS_UI_IMPORT_ACTION_ACCEPT_SELECTION;
        if (x >= 474 && x < 604) return TS_UI_IMPORT_ACTION_CANCEL;
    }
    return TS_UI_IMPORT_ACTION_NONE;
}

size_t ts_ui_config_cursor_from_point(const TsUiState *ui,
                                      TsConfigField field, int x)
{
    const char *value;
    size_t length;
    size_t cursor;
    size_t first;
    size_t clicked;
    if (ui == NULL || (int)field < 0 || (int)field >= TS_CONFIG_FIELD_COUNT) return 0;
    value = ts_config_field_const(&ui->config, field);
    if (value == NULL) return 0;
    length = strlen(value);
    cursor = field == ui->config_field ? ui->config_cursor : length;
    if (cursor > length) cursor = length;
    first = length > 96u ? length - 96u : 0u;
    if (cursor < first) first = cursor;
    if (cursor > first + 96u) first = cursor - 96u;
    if (x <= TS_CONFIG_FIELD_X + 6) return first;
    clicked = first + (size_t)((x - (TS_CONFIG_FIELD_X + 6) + 3) / 6);
    return clicked > length ? length : clicked;
}

TsUiConfigAction ts_ui_config_action_from_point(int x, int y)
{
    if (y < TS_CONFIG_ACTION_Y || y >= TS_CONFIG_ACTION_Y + 23)
        return TS_UI_CONFIG_ACTION_NONE;
    for (size_t i = 0; i < sizeof(config_buttons) / sizeof(config_buttons[0]); ++i)
        if (x >= config_buttons[i].x &&
            x < config_buttons[i].x + config_buttons[i].width)
            return (TsUiConfigAction)(i + 1u);
    return TS_UI_CONFIG_ACTION_NONE;
}

int ts_ui_palette_entry_from_point(int x, int y)
{
    for (int color = 0; color < TS_PALETTE_TAPESISTER_COLOR_COUNT; ++color) {
        int column = color % TS_PALETTE_SWATCH_COLUMNS;
        int row = color / TS_PALETTE_SWATCH_COLUMNS;
        int left = TS_PALETTE_SWATCH_X + column * TS_PALETTE_SWATCH_STEP_X;
        int top = TS_PALETTE_SWATCH_Y + row * TS_PALETTE_SWATCH_STEP_Y;
        if (x >= left && x < left + TS_PALETTE_SWATCH_W &&
            y >= top && y < top + TS_PALETTE_SWATCH_H) return color;
    }
    if(y>=TS_PALETTE_MOSAIC_Y && y<TS_PALETTE_MOSAIC_Y+TS_PALETTE_MOSAIC_H)
        for(int slot=0;slot<TS_PALETTE_MOSAIC_COLOR_COUNT;++slot)
            if(x>=palette_mosaic_x(slot) && x<palette_mosaic_x(slot)+palette_mosaic_width(slot))return TS_PALETTE_MOSAIC_HIGHLIGHT+slot;
    return -1;
}

int ts_ui_palette_tapehead_swatch_from_point(int x, int y)
{
    if (y < TS_PALETTE_TAPEHEAD_Y ||
        y >= TS_PALETTE_TAPEHEAD_Y + TS_PALETTE_TAPEHEAD_H ||
        x < TS_PALETTE_TAPEHEAD_X) return -1;
    for (int swatch = 0; swatch < ts_palette_tapehead_swatch_count(); ++swatch) {
        int left = TS_PALETTE_TAPEHEAD_X + swatch * TS_PALETTE_TAPEHEAD_STEP_X;
        if (x >= left && x < left + TS_PALETTE_TAPEHEAD_W) return swatch;
    }
    return -1;
}

static int slider_value_from_point(int x, int left, int width, int maximum)
{
    int track_left = left + 54;
    int track_width = width - 78;
    if (x < track_left || x >= track_left + track_width) return -1;
    return (x - track_left) * maximum / (track_width - 1);
}

int ts_ui_palette_channel_from_point(int x, int y, int *value)
{
    if (value != NULL) *value = -1;
    for (int channel = 0; channel < 3; ++channel) {
        int top = TS_PALETTE_SLIDER_Y + channel * TS_PALETTE_SLIDER_STEP_Y;
        if (x >= TS_PALETTE_SLIDER_X &&
            x < TS_PALETTE_SLIDER_X + TS_PALETTE_SLIDER_W &&
            y >= top && y < top + TS_PALETTE_SLIDER_H) {
            if (value != NULL)
                *value = slider_value_from_point(x, TS_PALETTE_SLIDER_X,
                                                  TS_PALETTE_SLIDER_W, 255);
            return channel;
        }
    }
    for (int contrast = 0; contrast < 2; ++contrast) {
        int top = TS_PALETTE_SLIDER_Y + contrast * TS_PALETTE_SLIDER_STEP_Y;
        if (x >= TS_PALETTE_CONTRAST_X &&
            x < TS_PALETTE_CONTRAST_X + TS_PALETTE_CONTRAST_W &&
            y >= top && y < top + TS_PALETTE_SLIDER_H) {
            int adjusted = slider_value_from_point(x, TS_PALETTE_CONTRAST_X,
                                                    TS_PALETTE_CONTRAST_W, 99);
            if (value != NULL && adjusted >= 0) *value = adjusted + 1;
            return contrast + 3;
        }
    }
    return -1;
}

TsUiPaletteAction ts_ui_palette_action_from_point(int x, int y)
{
    if (y < TS_PALETTE_ACTION_Y || y >= TS_PALETTE_ACTION_Y + 23)
        return TS_UI_PALETTE_ACTION_NONE;
    for (size_t i = 0; i < sizeof(palette_buttons) / sizeof(palette_buttons[0]); ++i)
        if (x >= palette_buttons[i].x &&
            x < palette_buttons[i].x + palette_buttons[i].width)
            return (TsUiPaletteAction)(i + 1u);
    return TS_UI_PALETTE_ACTION_NONE;
}

TsUiLoadSelectionAction ts_ui_load_selection_action_from_point(int x, int y)
{
    if (y < 132 || y >= 155) return TS_UI_LOAD_SELECTION_NONE;
    if (x >= 146 && x < 242) return TS_UI_LOAD_SELECTION_PASTE;
    if (x >= 272 && x < 368) return TS_UI_LOAD_SELECTION_FIT;
    if (x >= 398 && x < 494) return TS_UI_LOAD_SELECTION_CANCEL;
    return TS_UI_LOAD_SELECTION_NONE;
}

TsUiExchangeAction ts_ui_exchange_action_from_point(TsUiExchangeDialog dialog,
                                                     int x, int y)
{
    if (dialog == TS_UI_EXCHANGE_SEND) {
        if (y >= 112 && y < 135) {
            if (x >= 126 && x < 246)
                return TS_UI_EXCHANGE_ACTION_SEND_ONE_INSTRUMENT;
            if (x >= 254 && x < 374)
                return TS_UI_EXCHANGE_ACTION_SEND_SEPARATE_INSTRUMENTS;
            if (x >= 382 && x < 514)
                return TS_UI_EXCHANGE_ACTION_SEND_ALL_PAGES;
        }
        if (y >= 158 && y < 181) {
            if (x >= 128 && x < 240) return TS_UI_EXCHANGE_ACTION_CHECK_INBOX;
            if (x >= 250 && x < 390)
                return TS_UI_EXCHANGE_ACTION_TOGGLE_NEW_INSTANCE;
            if (x >= 400 && x < 512) return TS_UI_EXCHANGE_ACTION_LATER;
        }
    } else if (dialog == TS_UI_EXCHANGE_RECEIVE && y >= 158 && y < 181) {
        if (x >= 184 && x < 316) return TS_UI_EXCHANGE_ACTION_IMPORT;
        if (x >= 330 && x < 456) return TS_UI_EXCHANGE_ACTION_LATER;
    }
    return TS_UI_EXCHANGE_ACTION_NONE;
}

TsUiDroneAction ts_ui_drone_action_from_point(int x, int y)
{
    if (y < 161 || y >= 184) return TS_UI_DRONE_ACTION_NONE;
    if (x >= 20 && x < 130) return TS_UI_DRONE_ACTION_PREVIEW;
    if (x >= 136 && x < 196) return TS_UI_DRONE_ACTION_STOP;
    if (x >= 202 && x < 322) return TS_UI_DRONE_ACTION_COPY;
    if (x >= 328 && x < 460) return TS_UI_DRONE_ACTION_REPLACE;
    if (x >= 466 && x < 546) return TS_UI_DRONE_ACTION_CANCEL;
    return TS_UI_DRONE_ACTION_NONE;
}

TsUiTransformAction ts_ui_transform_action_from_point(int x, int y)
{
    if (x >= 20 && x < 114 && y >= 126 && y < 149)
        return TS_UI_TRANSFORM_ACTION_RECIPE;
    if (x >= 142 && x < 252 && y >= 190 && y < 213)
        return TS_UI_TRANSFORM_ACTION_SELECTION;
    if (x >= 258 && x < 336 && y >= 190 && y < 213)
        return TS_UI_TRANSFORM_ACTION_WHOLE;
    if (y >= 220 && y < 243) {
        if (x >= 20 && x < 100) return TS_UI_TRANSFORM_ACTION_RENDER;
        if (x >= 106 && x < 180) return TS_UI_TRANSFORM_ACTION_APPLY;
        if (x >= 186 && x < 278) return TS_UI_TRANSFORM_ACTION_AUDITION;
        if (x >= 284 && x < 394) return TS_UI_TRANSFORM_ACTION_SAVE;
        if (x >= 400 && x < 470) return TS_UI_TRANSFORM_ACTION_BACK;
    }
    return TS_UI_TRANSFORM_ACTION_NONE;
}

int ts_ui_transform_control_from_point(int x, int y)
{
    if (y < 155 || y >= 184) return -1;
    for (int index = 0; index < TS_CDP_CONTROL_COUNT; ++index) {
        int left = 20 + index * 150;
        if (x >= left && x < left + 140) return index;
    }
    return -1;
}

int ts_ui_transform_mix_contains(int x, int y)
{
    return x >= 20 && x < 132 && y >= 190 && y < 213;
}

int ts_ui_transform_waveform_contains(int x, int y)
{
    return x >= TS_TRANSFORM_WAVE_X &&
           x < TS_TRANSFORM_WAVE_X + TS_TRANSFORM_WAVE_W &&
           y >= TS_TRANSFORM_WAVE_Y &&
           y < TS_TRANSFORM_WAVE_Y + TS_TRANSFORM_WAVE_H;
}

int ts_ui_amplitude_draw_toggle_contains(int x, int y)
{
    return x >= TS_WAVE_X + TS_WAVE_W - 54 &&
           x < TS_WAVE_X + TS_WAVE_W - 4 &&
           y >= TS_WAVE_Y + 4 && y < TS_WAVE_Y + 21;
}

int ts_ui_amplitude_draw_start_contains(int x, int y)
{
    return x >= TS_WAVE_X - 6 && x < TS_WAVE_X + TS_WAVE_W + 6 &&
           y >= TS_WAVE_Y && y < TS_WAVE_Y + TS_WAVE_H;
}

int ts_ui_amplitude_draw_local_x(int x)
{
    if (x <= TS_WAVE_X + 3) return 0;
    if (x >= TS_WAVE_X + TS_WAVE_W - 4) return TS_WAVE_W - 1;
    x -= TS_WAVE_X;
    if (x < 0) return 0;
    if (x >= TS_WAVE_W) return TS_WAVE_W - 1;
    return x;
}

TsUiTuneAction ts_ui_tune_action_from_point(int x, int y)
{
    if (y < 261 || y >= 285) return TS_UI_TUNE_ACTION_NONE;
    if (x >= TS_TUNE_MATERIAL_SEMI_DOWN_X && x < 62)
        return TS_UI_TUNE_ACTION_MATERIAL_SEMITONE_DOWN;
    if (x >= TS_TUNE_MATERIAL_SEMI_UP_X && x < 118)
        return TS_UI_TUNE_ACTION_MATERIAL_SEMITONE_UP;
    if (x >= TS_TUNE_MATERIAL_CENT_DOWN_X && x < 164)
        return TS_UI_TUNE_ACTION_MATERIAL_CENT_DOWN;
    if (x >= TS_TUNE_MATERIAL_CENT_UP_X && x < 210)
        return TS_UI_TUNE_ACTION_MATERIAL_CENT_UP;
    if (x >= TS_TUNE_REFERENCE_DOWN_X && x < 248)
        return TS_UI_TUNE_ACTION_REFERENCE_DOWN;
    if (x >= TS_TUNE_REFERENCE_UP_X && x < 354)
        return TS_UI_TUNE_ACTION_REFERENCE_UP;
    if (x >= TS_TUNE_REFERENCE_TONE_X && x < 510)
        return TS_UI_TUNE_ACTION_REFERENCE_TONE;
    if (x >= TS_TUNE_DETECT_X && x < 630)
        return TS_UI_TUNE_ACTION_DETECT_OR_MATCH;
    return TS_UI_TUNE_ACTION_NONE;
}

int ts_ui_fm_button_from_point(int x, int y)
{
    return x >= 506 && x < 630 && y >= 261 && y < 285;
}

TsFmPage ts_ui_fm_page_from_point(int x, int y)
{
    if (y < 116 || y >= 140) return (TsFmPage)-1;
    for (int page = 0; page < TS_FM_PAGE_COUNT; ++page)
        if (x >= 20 + page * 86 && x < 102 + page * 86) return (TsFmPage)page;
    return (TsFmPage)-1;
}

int ts_ui_fm_control_from_point(int x, int y)
{
    if (y < 146 || y >= 188) return -1;
    for (int control = 0; control < TS_FM_OPERATOR_COUNT; ++control)
        if (x >= 20 + control * 100 && x < 114 + control * 100) return control;
    return -1;
}

int ts_ui_fm_voice_from_point(int x, int y)
{
    if (y < 193 || y >= 217) return -1;
    for (int voice = 0; voice < TS_FM_OPERATOR_COUNT; ++voice)
        if (x >= 20 + voice * 100 && x < 114 + voice * 100) return voice;
    return -1;
}

int ts_ui_fm_voice_index(const TsUiState *ui, int column)
{
    int voice;
    if (!ui || column < 0 || column >= TS_FM_OPERATOR_COUNT) return -1;
    voice = column + (ui->fm_voice_bank && ts_fm_voice_count(&ui->fm_patch) > TS_FM_OPERATOR_COUNT ? TS_FM_OPERATOR_COUNT : 0);
    return voice < ts_fm_voice_count(&ui->fm_patch) ? voice : -1;
}

int ts_ui_fm_control_index(const TsUiState *ui, int column)
{
    if (!ui || column < 0 || column >= TS_FM_OPERATOR_COUNT) return -1;
    return ui->fm_page <= TS_FM_PAGE_LFO_TYPE ? ts_ui_fm_voice_index(ui, column) : column;
}

uint32_t ts_ui_fm_mutation_from_point(int x, int y)
{
    static const uint32_t bits[5] = {
        TS_FM_MUTATE_PITCH, TS_FM_MUTATE_WAVE, TS_FM_MUTATE_LFO,
        TS_FM_MUTATE_FILTER, TS_FM_MUTATE_STRUCTURE
    };
    if (y < 218 || y >= 242) return 0u;
    for (int lock = 0; lock < 5; ++lock)
        if (x >= 76 + lock * 108 && x < 178 + lock * 108) return bits[lock];
    return 0u;
}

TsUiFmAction ts_ui_fm_action_from_point(int x, int y)
{
    if (y >= 42 && y < 58) {
        if (x >= 178 && x < 256) return TS_UI_FM_ACTION_UNISON;
        if (x >= 262 && x < 352) return TS_UI_FM_ACTION_VOICE_BANK;
    }
    if (y >= 218 && y < 242) {
        if (x >= 96 && x < 208) return TS_UI_FM_ACTION_PITCH_LOCK;
        if (x >= 214 && x < 310) return TS_UI_FM_ACTION_PITCH_ROOT;
        if (x >= 316 && x < 448) return TS_UI_FM_ACTION_PITCH_SCALE;
        if (x >= 454 && x < 620) return TS_UI_FM_ACTION_APPLY_PITCHES;
    }
    if (y >= 252 && y < 276) {
        if (x >= 20 && x < 108) return TS_UI_FM_ACTION_RANDOMIZE;
        if (x >= 114 && x < 204) return TS_UI_FM_ACTION_BANK_MAKER;
        if (x >= 210 && x < 276) return TS_UI_FM_ACTION_APPLY;
        if (x >= 282 && x < 366) return TS_UI_FM_ACTION_AUDITION;
        if (x >= 372 && x < 442) return TS_UI_FM_ACTION_HOLD;
        if (x >= 448 && x < 512) return TS_UI_FM_ACTION_BACK;
        if (x >= 518 && x < 620) return TS_UI_FM_ACTION_OUTPUT_TRIM;
    }
    if (y >= 278 && y < 302) {
        if (x >= 20 && x < 106) return TS_UI_FM_ACTION_COUNT;
        if (x >= 112 && x < 212) return TS_UI_FM_ACTION_EXTREME;
        if (x >= 218 && x < 304) return TS_UI_FM_ACTION_CHAIN;
    }
    return TS_UI_FM_ACTION_NONE;
}

TsUiFmAction ts_ui_fm_bank_action_from_point(int x, int y)
{
    if (y < 278 || y >= 302) return TS_UI_FM_ACTION_NONE;
    if (x >= 82 && x < 214) return TS_UI_FM_ACTION_BANK_REPLACE;
    if (x >= 220 && x < 370) return TS_UI_FM_ACTION_BANK_NEW_PAGE;
    if (x >= 376 && x < 470) return TS_UI_FM_ACTION_BANK_CANCEL;
    return TS_UI_FM_ACTION_NONE;
}

TsUiFmAction ts_ui_fm_full_action_from_point(int x, int y)
{
    if (y < 274 || y >= 298) return TS_UI_FM_ACTION_NONE;
    if (x >= 92 && x < 218) return TS_UI_FM_ACTION_OVERWRITE;
    if (x >= 224 && x < 374) return TS_UI_FM_ACTION_NEW_PAGE;
    if (x >= 380 && x < 474) return TS_UI_FM_ACTION_CANCEL_FULL;
    return TS_UI_FM_ACTION_NONE;
}

int ts_ui_fm_range_contains(int x, int y)
{
    return x >= 386 && x < 620 && y >= 278 && y < 302;
}

int ts_ui_fm_pitch_root_contains(int x, int y)
{
    return x >= 214 && x < 310 && y >= 218 && y < 242;
}

int ts_ui_fm_pitch_scale_contains(int x, int y)
{
    return x >= 316 && x < 448 && y >= 218 && y < 242;
}

TsUiWaveAction ts_ui_wave_action_from_point(int x, int y)
{
    if (y < 289 || y >= 312) return TS_UI_WAVE_ACTION_NONE;
    for (size_t i = 0; i < sizeof(wave_buttons) / sizeof(wave_buttons[0]); ++i)
        if (x >= wave_buttons[i].x &&
            x < wave_buttons[i].x + wave_buttons[i].width)
            return wave_buttons[i].action;
    return TS_UI_WAVE_ACTION_NONE;
}

TsUiCanvasAction ts_ui_canvas_action_from_point(int x, int y)
{
    if (y < TS_CANVAS_CONTROLS_Y ||
        y >= TS_CANVAS_CONTROLS_Y + TS_CANVAS_CONTROLS_H)
        return TS_UI_CANVAS_ACTION_NONE;
    if (x >= 24 && x < 52) return TS_UI_CANVAS_ACTION_HALF;
    if (x >= 56 && x < 84) return TS_UI_CANVAS_ACTION_DOUBLE;
    if (x >= 456 && x < 476) return TS_UI_CANVAS_ACTION_GRID_COARSER;
    if (x >= 538 && x < 558) return TS_UI_CANVAS_ACTION_GRID_FINER;
    if (x >= 562 && x < 615) return TS_UI_CANVAS_ACTION_GRID_SNAP;
    return TS_UI_CANVAS_ACTION_NONE;
}

int ts_ui_capture_button_from_point(int x, int y)
{
    return x >= 536 && x < 630 && y >= 313 && y < 330;
}

int ts_ui_capture_channels_button_from_point(int x, int y)
{
    return x >= 350 && x < 378 && y >= 313 && y < 330;
}

int ts_ui_overdub_button_from_point(int x, int y)
{
    return x >= 382 && x < 456 && y >= 313 && y < 330;
}

int ts_ui_new_page_button_from_point(int x, int y)
{
    return x >= 461 && x < 531 && y >= 313 && y < 330;
}

int ts_ui_record_keep_button_from_point(int x, int y)
{
    return x >= 400 && x < 456 && y >= 313 && y < 330;
}

int ts_ui_monitor_button_from_point(int x, int y)
{
    return x >= 461 && x < 531 && y >= 313 && y < 330;
}

int ts_ui_record_source_button_from_point(int x, int y)
{
    return x >= 320 && x < 395 && y >= 313 && y < 330;
}

int ts_ui_canvas_edge_from_point(int x, int y)
{
    if (y < TS_CANVAS_HANDLE_Y || y >= TS_CANVAS_HANDLE_Y + TS_CANVAS_HANDLE_H)
        return 0;
    if (x >= TS_CANVAS_LEFT_HANDLE_X &&
        x < TS_CANVAS_LEFT_HANDLE_X + TS_CANVAS_HANDLE_W) return 1;
    if (x >= TS_CANVAS_RIGHT_HANDLE_X &&
        x < TS_CANVAS_RIGHT_HANDLE_X + TS_CANVAS_HANDLE_W) return 2;
    return 0;
}

static int point_in_slider(int x, int y, int left, int top, int width)
{
    return x >= left && x < left + width && y >= top && y < top + 24;
}

TsUiSlider ts_ui_slider_from_point(const TsUiState *ui, int x, int y)
{
    if (ts_ui_master_output_contains(x, y))
        return TS_UI_SLIDER_MASTER_OUTPUT;
    if (x >= 240 && x < 302 && y >= 42 && y < 64)
        return TS_UI_SLIDER_TILE_FADE;
    if (point_in_slider(x, y, 10, 233, 72)) return TS_UI_SLIDER_BODY;
    if (point_in_slider(x, y, 88, 233, 72)) return TS_UI_SLIDER_EDGE;
    if (point_in_slider(x, y, 166, 233, 72)) return TS_UI_SLIDER_DRIFT;
    if (ui == NULL) return TS_UI_SLIDER_NONE;
    switch (ui->fx_page) {
    case TS_FX_TUNE:
        if (point_in_slider(x, y, TS_TUNE_REFERENCE_FINE_X, 261, 76))
            return TS_UI_SLIDER_TUNE_FINE;
        if (point_in_slider(x, y, TS_TUNE_REFERENCE_VOLUME_X, 261, 54))
            return TS_UI_SLIDER_TUNE_REFERENCE_VOLUME;
        break;
    case TS_FX_NOISE:
        if (point_in_slider(x, y, 118, 261, 180)) return TS_UI_SLIDER_NOISE_AMOUNT;
        break;
    case TS_FX_SHAPE:
        if (point_in_slider(x, y, 104, 261, 94)) return TS_UI_SLIDER_FILTER_CUTOFF;
        if (point_in_slider(x, y, 202, 261, 80)) return TS_UI_SLIDER_FILTER_RESONANCE;
        if (point_in_slider(x, y, 384, 261, 92)) return TS_UI_SLIDER_SHAPER_DRIVE;
        if (point_in_slider(x, y, 480, 261, 92)) return TS_UI_SLIDER_SHAPER_MIX;
        break;
    case TS_FX_FAMILY:
        if (point_in_slider(x, y, 10, 261, 380)) return TS_UI_SLIDER_VARIATION_RANGE;
        break;
    case TS_FX_DELAY:
        if (point_in_slider(x, y, 118, 261, 92)) return TS_UI_SLIDER_DELAY_TIME;
        if (point_in_slider(x, y, 220, 261, 92)) return TS_UI_SLIDER_DELAY_FEEDBACK;
        if (point_in_slider(x, y, 322, 261, 92)) return TS_UI_SLIDER_DELAY_DAMPING;
        if (point_in_slider(x, y, 424, 261, 92)) return TS_UI_SLIDER_DELAY_MIX;
        break;
    case TS_FX_SPACE:
        if (point_in_slider(x, y, 118, 261, 120)) return TS_UI_SLIDER_REVERB_DECAY;
        if (point_in_slider(x, y, 250, 261, 120)) return TS_UI_SLIDER_REVERB_DAMPING;
        if (point_in_slider(x, y, 382, 261, 120)) return TS_UI_SLIDER_REVERB_MIX;
        break;
    case TS_FX_LOOP:
        if (point_in_slider(x, y, 365, 261, 212)) return TS_UI_SLIDER_LOOP_CROSSFADE;
        break;
    default:
        break;
    }
    return TS_UI_SLIDER_NONE;
}

int ts_ui_master_limiter_contains(int x, int y)
{
    return x >= TS_UI_MASTER_LIMITER_X &&
           x < TS_UI_MASTER_LIMITER_X + TS_UI_MASTER_LIMITER_W &&
           y >= TS_UI_MASTER_LIMITER_Y && y < TS_UI_MASTER_LIMITER_Y + 22;
}

int ts_ui_master_output_contains(int x, int y)
{
    return x >= TS_UI_MASTER_OUTPUT_X &&
           x < TS_UI_MASTER_OUTPUT_X + TS_UI_MASTER_OUTPUT_W &&
           y >= TS_UI_MASTER_OUTPUT_Y && y < TS_UI_MASTER_OUTPUT_Y + 22;
}

float ts_ui_master_output_normalized_from_x(int x)
{
    float normalized = (float)(x - (TS_UI_MASTER_OUTPUT_X + 4)) / 39.0f;
    if (normalized < 0.0f) return 0.0f;
    if (normalized > 1.0f) return 1.0f;
    return normalized;
}

float ts_ui_tile_fade_normalized(int milliseconds)
{
    float amount;
    if (milliseconds <= TS_TILE_FADE_MS_MIN) return 0.0f;
    if (milliseconds >= TS_TILE_FADE_MS_MAX) return 1.0f;
    amount = (float)milliseconds / (float)TS_TILE_FADE_MS_MAX;
    return sqrtf(amount);
}

int ts_ui_tile_fade_ms(float normalized)
{
    if (normalized <= 0.0f) return TS_TILE_FADE_MS_MIN;
    if (normalized >= 1.0f) return TS_TILE_FADE_MS_MAX;
    return (int)lrintf(normalized * normalized *
                       (float)TS_TILE_FADE_MS_MAX);
}

int ts_ui_tile_fade_all_from_point(int x, int y)
{
    return x >= 154 && x < 232 && y >= 313 && y < 330;
}

int ts_ui_midi_learn_chord(int control_down, int shift_down)
{
    return control_down != 0 && shift_down != 0;
}

static int cycle_index(int value, int amount, int count)
{
    int result;
    if (count <= 0) return 0;
    result = (value + amount) % count;
    return result < 0 ? result + count : result;
}

int ts_ui_keyboard_base_note(const TsUiState *ui)
{
    int note = ui != NULL ? ui->keyboard_base_note : TS_KEYBOARD_BASE_NOTE;
    if (note < 0) note = 0;
    if (note > 104) note = 104;
    return note;
}

int ts_ui_keyboard_set_octave(TsUiState *ui, int octave)
{
    if (ui == NULL) return 4;
    if (octave < 0) octave = 0;
    if (octave > 7) octave = 7;
    ui->keyboard_octave = octave;
    ui->keyboard_base_note = (octave + 1) * 12;
    return octave;
}

int ts_ui_keyboard_cycle_octave(TsUiState *ui, int amount)
{
    if (ui == NULL) return 4;
    ui->keyboard_octave = cycle_index(ui->keyboard_octave, amount, 8);
    ui->keyboard_base_note = (ui->keyboard_octave + 1) * 12;
    return ui->keyboard_octave;
}

int ts_ui_keyboard_shift_semitone(TsUiState *ui, int amount)
{
    int note;
    if (ui == NULL) return TS_KEYBOARD_BASE_NOTE;
    note = ui->keyboard_base_note + amount;
    if (note < 0) note = 0;
    if (note > 104) note = 104;
    ui->keyboard_base_note = note;
    ui->keyboard_octave = note / 12 - 1;
    if (ui->keyboard_octave < 0) ui->keyboard_octave = 0;
    if (ui->keyboard_octave > 7) ui->keyboard_octave = 7;
    return note;
}

int ts_ui_palette_cycle_entry(int entry, int amount)
{
    int index=entry>=TS_PALETTE_MOSAIC_HIGHLIGHT?TS_PALETTE_TAPESISTER_COLOR_COUNT+entry-TS_PALETTE_MOSAIC_HIGHLIGHT:entry;
    index=cycle_index(index,amount,TS_PALETTE_TAPESISTER_COLOR_COUNT+TS_PALETTE_MOSAIC_COLOR_COUNT);
    return index<TS_PALETTE_TAPESISTER_COLOR_COUNT?index:TS_PALETTE_MOSAIC_HIGHLIGHT+index-TS_PALETTE_TAPESISTER_COLOR_COUNT;
}

int ts_ui_palette_cycle_channel(int channel, int amount)
{
    return cycle_index(channel, amount, 5);
}

TsConfigField ts_ui_config_cycle_field(TsConfigField field, int amount)
{
    return (TsConfigField)cycle_index((int)field, amount, TS_CONFIG_FIELD_COUNT);
}

void ts_ui_begin_palette_edit(TsUiState *ui)
{
    if (ui == NULL) return;
    ui->palette_before_edit = ui->palette;
    ui->palette_suggestions = ui->palette;
    ui->palette_open = 1;
    ui->config_open = 0;
}

void ts_ui_finish_palette_edit(TsUiState *ui, int cancel)
{
    if (ui == NULL) return;
    if (cancel) ui->palette = ui->palette_before_edit;
    ui->palette_open = 0;
    ui->config_open = 1;
}

void ts_ui_cycle_panel(TsUiState *ui)
{
    if (ui == NULL) return;
    if (ui->show_keyboard) {
        ui->show_keyboard = 0;
    } else if (!ui->show_recipes && !ui->show_ingredients) {
        ui->show_recipes = 1;
    } else if (ui->show_recipes) {
        ui->show_recipes = 0;
        ui->show_ingredients = 1;
    } else {
        ui->show_ingredients = 0;
        ui->show_keyboard = 1;
    }
}

TsUiPanel ts_ui_panel(const TsUiState *ui)
{
    if (ui == NULL) return TS_UI_PANEL_SAMPLE_TILES;
    if (ui->show_keyboard) return TS_UI_PANEL_KEYBOARD;
    if (ui->show_recipes) return TS_UI_PANEL_CDP;
    if (ui->show_ingredients) return TS_UI_PANEL_DSP;
    return TS_UI_PANEL_SAMPLE_TILES;
}

void ts_ui_select_panel(TsUiState *ui, TsUiPanel panel)
{
    if (ui == NULL || panel < TS_UI_PANEL_SAMPLE_TILES || panel > TS_UI_PANEL_DSP)
        return;
    if (panel == TS_UI_PANEL_CDP && ui->show_recipes) {
        ui->cdp_page = (ui->cdp_page + 1) % TS_CDP_VISIBLE_BANK_COUNT;
        return;
    }
    if (panel == TS_UI_PANEL_DSP && ui->show_ingredients) {
        ui->dsp_page = (ui->dsp_page + 1) % TS_DSP_BANK_COUNT;
        return;
    }
    ui->show_keyboard = panel == TS_UI_PANEL_KEYBOARD;
    ui->show_recipes = panel == TS_UI_PANEL_CDP;
    ui->show_ingredients = panel == TS_UI_PANEL_DSP;
}

int ts_ui_transform_auto_audition_allowed(const TsUiState *ui)
{
    return ui == NULL || !ui->workbench_loop_active;
}

TsUiLoopCommand ts_ui_loop_command(const TsUiState *ui, int shift_pressed)
{
    if (ui != NULL && ui->workbench_loop_persistent)
        return shift_pressed ? TS_UI_LOOP_LOCK_RELEASE : TS_UI_LOOP_LOCKED;
    return shift_pressed ? TS_UI_LOOP_LOCK_START : TS_UI_LOOP_START;
}

int ts_ui_loop_transport_can_stop(const TsUiState *ui, int force)
{
    return force || ui == NULL || !ui->workbench_loop_persistent;
}

int ts_ui_space_plays_selection(const TsInstrument *instrument)
{
    return instrument != NULL && instrument->has_selection &&
           instrument->selection_last > instrument->selection_first &&
           instrument->selection_last <= instrument->current.frames;
}

void ts_ui_reset_parent_view(TsUiState *ui, size_t frames)
{
    if (ui == NULL) return;
    ui->parent_view_first = 0;
    ui->parent_view_last = frames;
}

static void valid_parent_view(const TsUiState *ui, size_t frames,
                              size_t *first, size_t *last)
{
    *first = ui != NULL ? ui->parent_view_first : 0;
    *last = ui != NULL ? ui->parent_view_last : frames;
    if (*last <= *first || *last > frames) {
        *first = 0;
        *last = frames;
    }
}

int ts_ui_zoom_parent_view(TsUiState *ui, size_t frames, size_t anchor,
                           float anchor_ratio, float scale)
{
    size_t first, last, span, new_span, new_first;
    if (ui == NULL || frames < 2 || scale <= 0.0f) return 0;
    valid_parent_view(ui, frames, &first, &last);
    span = last - first;
    new_span = (size_t)lrintf((float)span * scale);
    if (new_span < 16u) new_span = frames < 16u ? frames : 16u;
    if (new_span > frames) new_span = frames;
    if (new_span == span) return 0;
    if (anchor > frames) anchor = frames;
    if (anchor_ratio < 0.0f) anchor_ratio = 0.0f;
    if (anchor_ratio > 1.0f) anchor_ratio = 1.0f;
    {
        size_t before = (size_t)lrintf((float)new_span * anchor_ratio);
        new_first = anchor > before ? anchor - before : 0;
    }
    if (new_first + new_span > frames) new_first = frames - new_span;
    ui->parent_view_first = new_first;
    ui->parent_view_last = new_first + new_span;
    return 1;
}

int ts_ui_pan_parent_view(TsUiState *ui, size_t frames, ptrdiff_t amount)
{
    size_t first, last, span, new_first;
    if (ui == NULL || frames < 2 || amount == 0) return 0;
    valid_parent_view(ui, frames, &first, &last);
    span = last - first;
    if (span >= frames) return 0;
    if (amount < 0) {
        size_t magnitude = (size_t)(-amount);
        new_first = magnitude > first ? 0 : first - magnitude;
    } else {
        new_first = first + (size_t)amount;
        if (new_first + span > frames) new_first = frames - span;
    }
    if (new_first == first) return 0;
    ui->parent_view_first = new_first;
    ui->parent_view_last = new_first + span;
    return 1;
}

size_t ts_ui_parent_frame_from_x(const TsUiState *ui, size_t frames, int x, int width)
{
    size_t first, last;
    if (width <= 0 || frames == 0) return 0;
    valid_parent_view(ui, frames, &first, &last);
    if (x < 0) x = 0;
    if (x >= width - 1) return last;
    return first + (size_t)x * (last - first) / (size_t)width;
}

void ts_ui_reset_import_view(TsUiState *ui, size_t frames)
{
    if (ui == NULL) return;
    ui->import_preview_view_first = 0u;
    ui->import_preview_view_last = frames;
}

static void valid_import_view(const TsUiState *ui, size_t frames,
                              size_t *first, size_t *last)
{
    *first = ui != NULL ? ui->import_preview_view_first : 0u;
    *last = ui != NULL ? ui->import_preview_view_last : frames;
    if (*last <= *first || *last > frames) {
        *first = 0u;
        *last = frames;
    }
}

int ts_ui_zoom_import_view(TsUiState *ui, size_t frames, size_t anchor,
                           float anchor_ratio, float scale)
{
    size_t first, last, span, new_span, new_first;
    if (ui == NULL || frames < 2u || scale <= 0.0f) return 0;
    valid_import_view(ui, frames, &first, &last);
    span = last - first;
    new_span = (size_t)lrintf((float)span * scale);
    if (new_span < 16u) new_span = frames < 16u ? frames : 16u;
    if (new_span > frames) new_span = frames;
    if (new_span == span) return 0;
    if (anchor > frames) anchor = frames;
    if (anchor_ratio < 0.0f) anchor_ratio = 0.0f;
    if (anchor_ratio > 1.0f) anchor_ratio = 1.0f;
    {
        size_t before = (size_t)lrintf((float)new_span * anchor_ratio);
        new_first = anchor > before ? anchor - before : 0u;
    }
    if (new_first + new_span > frames) new_first = frames - new_span;
    ui->import_preview_view_first = new_first;
    ui->import_preview_view_last = new_first + new_span;
    return 1;
}

int ts_ui_pan_import_view(TsUiState *ui, size_t frames, ptrdiff_t amount)
{
    size_t first, last, span, new_first;
    if (ui == NULL || frames < 2u || amount == 0) return 0;
    valid_import_view(ui, frames, &first, &last);
    span = last - first;
    if (span >= frames) return 0;
    if (amount < 0) {
        size_t magnitude = (size_t)(-amount);
        new_first = magnitude > first ? 0u : first - magnitude;
    } else {
        new_first = first + (size_t)amount;
        if (new_first + span > frames) new_first = frames - span;
    }
    if (new_first == first) return 0;
    ui->import_preview_view_first = new_first;
    ui->import_preview_view_last = new_first + span;
    return 1;
}


static int frame_x(size_t frame_index, size_t view_first, size_t view_last)
{
    if (view_last <= view_first) return TS_WAVE_X;
    if (frame_index <= view_first) return TS_WAVE_X;
    if (frame_index >= view_last) return TS_WAVE_X + TS_WAVE_W;
    return TS_WAVE_X + (int)((frame_index - view_first) * TS_WAVE_W /
                             (view_last - view_first));
}

const TsTuning *ts_ui_audition_tuning(const TsUiState *ui,
                                      const TsInstrument *instrument)
{
    (void)ui;
    return instrument != NULL ? &instrument->tuning : NULL;
}

const TsTuning *ts_ui_display_tuning(const TsUiState *ui,
                                     const TsInstrument *instrument)
{
    (void)ui;
    return instrument != NULL ? &instrument->audible_tuning : NULL;
}

static float input_dbfs(float level)
{
    if (!isfinite(level) || level <= 0.000001f) return -120.0f;
    return 20.0f * log10f(level);
}

static int input_meter_y(float level)
{
    float db = input_dbfs(level);
    /* The recorder accepts thresholds down to -90 dBFS.  Use the same
       complete range so the threshold line remains spatially truthful. */
    if (db < -90.0f) db = -90.0f;
    if (db > 0.0f) db = 0.0f;
    return TS_WAVE_Y + TS_WAVE_H - 4 -
           (int)lrintf((db + 90.0f) / 90.0f * (TS_WAVE_H - 8));
}

static void live_input_render(TsFramebuffer *fb, const TsUiState *ui)
{
    const int waveform_width = TS_WAVE_W - 28;
    const int meter_x = TS_WAVE_X + TS_WAVE_W - 18;
    const int meter_y = TS_WAVE_Y + 4;
    const int meter_h = TS_WAVE_H - 8;
    char title[112];
    char threshold[24];
    float level_db = input_dbfs(ui->input_level);
    float peak_db = input_dbfs(ui->input_peak);
    int level_y = input_meter_y(ui->input_level);
    int peak_y = input_meter_y(ui->input_peak);
    int threshold_y = input_meter_y(ui->input_threshold);
    uint32_t meter_color = ui->input_clipping ? ts_theme_color(active_palette(), render_group, TS_COLOR_ERROR, RGB(255, 74, 58)) : PAL_VOLUME;
    frame(fb, 10, 40, 620, 164, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(42, 39, 42)), ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(105, 98, 105)));
    if (ui->capture_state == TS_CAPTURE_RECORDING && ui->input_sample_rate > 0u)
        snprintf(title, sizeof(title),
                 "%s  %+.1F DBFS   PEAK %+.1F DBFS   REC %.2F S",
                 ui->quick_capture_active ? "CAPTURE" : "INPUT", level_db, peak_db,
                 (double)ui->capture_recorded_frames / ui->input_sample_rate);
    else
        snprintf(title, sizeof(title),
                 "INPUT  %+.1F DBFS   PEAK %+.1F DBFS   ARMED",
                 level_db, peak_db);
    text(fb, 20, 49, title, ui->input_clipping ? ts_theme_color(active_palette(), render_group, TS_COLOR_DATA1, RGB(255, 96, 72)) : PAL_INSTRUMENT, 1);
    wave_rect(fb, TS_WAVE_X, TS_WAVE_Y, TS_WAVE_W, TS_WAVE_H, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(8, 8, 8)));
    for (int y = TS_WAVE_Y + 20; y < TS_WAVE_Y + TS_WAVE_H; y += 20)
        wave_rect(fb, TS_WAVE_X, y, waveform_width, 1,
                  contrast_color(PAL_DESKTOP,
                                 active_palette()->desktop_contrast, 0.72f));
    wave_rect(fb, TS_WAVE_X, TS_WAVE_Y + TS_WAVE_H / 2,
              waveform_width, 1, PAL_BUTTON);
    if (ui->capture_state == TS_CAPTURE_RECORDING && ui->input_wave_columns > 0u) {
        size_t visible = ui->input_wave_columns;
        if (visible > (size_t)waveform_width) visible = (size_t)waveform_width;
        for (size_t column = 0; column < visible; ++column) {
            float low = ui->input_wave_minimum[column];
            float high = ui->input_wave_maximum[column];
            int middle = TS_WAVE_Y + TS_WAVE_H / 2;
            int y0 = middle - (int)lrintf(high * (TS_WAVE_H / 2 - 6));
            int y1 = middle - (int)lrintf(low * (TS_WAVE_H / 2 - 6));
            if (y0 < TS_WAVE_Y + 2) y0 = TS_WAVE_Y + 2;
            if (y1 > TS_WAVE_Y + TS_WAVE_H - 2) y1 = TS_WAVE_Y + TS_WAVE_H - 2;
            wave_line(fb, TS_WAVE_X + (int)column, y0,
                      TS_WAVE_X + (int)column, y1, PAL_NOTE);
        }
    } else {
        text(fb, 202, 126, "WAITING FOR THRESHOLD", ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(120, 113, 121)), 2);
    }
    wave_rect(fb, meter_x, meter_y, 12, meter_h, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(24, 24, 24)));
    if (level_y < meter_y) level_y = meter_y;
    if (level_y > meter_y + meter_h) level_y = meter_y + meter_h;
    wave_rect(fb, meter_x + 2, level_y, 8,
              meter_y + meter_h - level_y, meter_color);
    wave_rect(fb, meter_x - 2, peak_y, 16, 2,
              ui->input_clipping ? ts_theme_color(active_palette(), render_group, TS_COLOR_ERROR, RGB(255, 74, 58)) : PAL_EFFECT);
    if(!ui->quick_capture_active) {
        wave_rect(fb, meter_x - 4, threshold_y, 20, 2, PAL_TUNING);
        snprintf(threshold, sizeof(threshold), "TH %.0F", input_dbfs(ui->input_threshold));
        wave_text(fb, meter_x - 48,
                  threshold_y > TS_WAVE_Y + 10 ? threshold_y - 9 : threshold_y + 3,
                  threshold, PAL_TUNING, 1);
    }
    if (ui->input_clipping)
        wave_text(fb, meter_x - 34, TS_WAVE_Y + 5, "CLIP", ts_theme_color(active_palette(), render_group, TS_COLOR_ERROR, RGB(255, 74, 58)), 1);
}

int ts_ui_foreground_panel_open(const TsUiState *ui)
{
    if (ui == NULL) return 0;
    return ui->mosaic_route_id || ui->mosaic_array_open || ui->mosaic_grid_open || ui->mosaic_video_open || (ui->mosaic_gallery_open && !ui->mosaic_gallery_detached) || ui->router_open || ui->master_eq_open || ui->mosaic_marker_open || ui->mosaic_views_open || ui->mosaic_align_open || ui->mosaic_loop_open || ui->mosaic_scatter_open || ui->mosaic_spacing_confirm || ui->mosaic_edit_choice || ui->mosaic_pattern_choice || ui->portal.open || ui->exit_confirm_open || ui->project_overwrite_confirm_open ||
           ui->overdub_confirm_open || ui->fm_open ||
           ui->transform_open || ui->drone_open || ui->import_preview_open ||
           ui->exchange_dialog != TS_UI_EXCHANGE_NONE ||
           ui->load_selection_choice_open || ui->palette_open ||
           ui->config_open || ui->browser.mode != TS_BROWSER_CLOSED ||
           ui->renaming_bank_slot >= 0 || ui->renaming_recipe_slot >= 0 ||
           ui->export_choice_open;
}

#include "ts_cdp_portal_ui.inc"
void ts_ui_cpu_label(char *label, size_t size, double percent)
{
    if(!isfinite(percent) || percent<0)snprintf(label,size,"CPU --");
    else if(percent>999.9)snprintf(label,size,"CPU >999%%");
    else snprintf(label,size,"CPU %.1F%%",percent);
}

int ts_ui_cpu_contains(const TsUiState *ui,int x,int y)
{
    if(!ui || ui->tracker_open || ui->portal.open)return 0;
    return x>=8 && x<94 && y>=380 && y<398;
}

static void cpu_readout_render(TsFramebuffer *fb,const TsUiState *ui,int y)
{
    char label[24];ts_ui_cpu_label(label,sizeof(label),ui->audio_cpu_percent);
    uint32_t color=ts_theme_color(active_palette(),render_group,
        ui->audio_cpu_percent<0?TS_COLOR_DIM:ui->audio_cpu_percent>=100?TS_COLOR_ERROR:
        ui->audio_cpu_percent>=90?TS_COLOR_WARNING:TS_COLOR_ACTIVITY,
        ui->audio_cpu_percent<0?RGB(160,149,172):ui->audio_cpu_percent>=100?RGB(235,119,125):
        ui->audio_cpu_percent>=90?RGB(223,188,114):RGB(138,221,180));
    (void)y;
    rect(fb,8,380,86,18,ts_theme_color(active_palette(),render_group,TS_COLOR_PANEL,RGB(24,23,29)));
    text(fb,12,381,label,color,1);
    text(fb,12,390,ui->audio_activity[0]?ui->audio_activity:"WAITING",color,1);
}

#include "ts_mosaic_ui.inc"
#include "ts_tracker_ui.inc"
#include "ts_keyboard_sequence_ui.inc"
#include "ts_master_eq_ui.inc"
#include "ts_router_ui.inc"
#include "ts_performance_help.inc"

static void project_overwrite_render(TsFramebuffer *fb,const TsUiState *ui)
{
    const char *name = ui->project_path;
    char shown_name[49];
    const char *slash = strrchr(name, '/');
    const char *backslash = strrchr(name, '\\');
    if (backslash != NULL && (slash == NULL || backslash > slash))
        slash = backslash;
    if (slash != NULL) name = slash + 1;
    snprintf(shown_name, sizeof(shown_name), "%.48s", name);
    frame(fb, 146, 122, 348, 132, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(36, 33, 37)), PAL_MOUSE);
    text(fb, 166, 137, ui->project_save_new_bundle?"SAVE IN NEW PROJECT BUNDLE?":"OVERWRITE ACTIVE PROJECT?", PAL_NOTE, 1);
    text(fb, 166, 158, shown_name, PAL_EFFECT, 1);
    text(fb, 166, 176, ui->project_save_new_bundle?"THE ORIGINAL TSR WILL BE KEPT":"THIS REPLACES THE CURRENT TSR FILE", PAL_VOLUME, 1);
    button(fb, 166, 200, 136, ui->project_save_new_bundle?"SAVE BUNDLE":"OVERWRITE", 1);
    button(fb, 318, 200, 156, "CANCEL", 0);
    text(fb, 166, 238, "ENTER/Y/CTRL+S CONFIRM   ESC/N CANCEL",
         ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(190, 185, 190)), 1);
}
static void project_saving_render(TsFramebuffer *fb,const TsUiState *ui)
{
    frame(fb, 34, 130, 572, 150, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(12,12,12)), PAL_VOLUME);
    text(fb, 54, 146, "SAVING PORTABLE PROJECT", PAL_VOLUME, 2);
    text(fb, 54, 182, ui->file_busy_detail, PAL_VOLUME, 1);
    char asset[85];snprintf(asset,sizeof(asset),"%.84s",ui->file_busy_asset);
    text(fb, 54, 204, asset, PAL_NOTE, 1);
    text(fb, 54, 246, "ESC / CLICK TO CANCEL - CLOSE CANCELS THEN ASKS ABOUT UNSAVED WORK", PAL_VOLUME, 1);

}

void ts_ui_render_project_save_overlay(TsFramebuffer *fb,const TsUiState *ui)
{
    render_palette=&ui->palette;render_group=TS_THEME_CANVAS;
    memset(fb->pixels,0,sizeof(fb->pixels));
    if(ui->browser.mode==TS_BROWSER_SAVE_RECIPE)
        browser_render(fb,&ui->browser,ui->text_cursor_visible,ui->file_busy,0);
    if(ui->project_overwrite_confirm_open)project_overwrite_render(fb,ui);
    if(ui->file_busy)project_saving_render(fb,ui);
}

void ts_ui_render(TsFramebuffer *fb, const TsUiState *ui, const TsInstrument *instrument)
{
    render_palette = &ui->palette;
    render_group = TS_THEME_CANVAS;
    if(ui->portal.open) { render_group=TS_THEME_PORTAL; portal_render(fb,ui); if(ui->file_busy && !strcmp(ui->file_busy_label,"SAVING"))project_saving_render(fb,ui); return; }
    if(ui->tracker_open && ui->tracker) {
        render_group=TS_THEME_TRACKER;
        if(ui->tracker_embedded_frame) {
            memset(fb->pixels,0,sizeof(fb->pixels));
            for(int y=0;y<400;++y)for(int x=0;x<632;++x)
                fb->pixels[y*TS_UI_WIDTH+x+4]=ui->tracker_embedded_frame[y*632+x]|0xff000000u;
        } else tracker_render(fb,ui,instrument);
        if(ui->browser.mode!=TS_BROWSER_CLOSED)
            browser_render(fb,&ui->browser,ui->text_cursor_visible,ui->file_busy,0);
        if(ui->project_overwrite_confirm_open)project_overwrite_render(fb,ui);
        master_eq_render(fb,ui);router_render(fb,ui);main_midi_learn_overlay(fb,ui);if(ui->file_busy && !strcmp(ui->file_busy_label,"SAVING"))project_saving_render(fb,ui);return;
    }
    if(ui->mosaic_open && ui->mosaic) {
        render_group=TS_THEME_MOSAIC;mosaic_render(fb,ui,instrument);mosaic_context_render(fb,ui);mosaic_routing_render(fb,ui);
        master_eq_render(fb,ui);router_render(fb,ui);main_midi_learn_overlay(fb,ui);
        /* Every active browser owns the foreground over Mosaic too. */
        render_group=TS_THEME_CANVAS;
        if(ui->browser.mode!=TS_BROWSER_CLOSED)
            browser_render(fb,&ui->browser,ui->text_cursor_visible,ui->file_busy,0);
        if(ui->project_overwrite_confirm_open)project_overwrite_render(fb,ui);
        if(ui->file_busy && !strcmp(ui->file_busy_label,"SAVING"))project_saving_render(fb,ui);
        return;
    }
    const TsTuning *display_tuning = &ui->tune_reference;
    int showing_bank = ui->bank_view_slot >= 0 && ui->bank_view_slot < TS_BANK_SLOT_COUNT;
    int showing_parent = !showing_bank && ui->audition_source == TS_AUDITION_PARENT;
    const TsBankSlot *shown_slot = showing_bank ? &instrument->bank[ui->bank_view_slot] : NULL;
    const TsSample *sample = showing_bank ? &shown_slot->sample :
                             showing_parent ? &instrument->parent : &instrument->current;
    size_t view_first = instrument->view_first;
    size_t view_last = instrument->view_last;
    size_t selection_first = instrument->selection_first;
    size_t selection_last = instrument->selection_last;
    size_t loop_first = instrument->loop_first;
    size_t loop_last = instrument->loop_last;
    uint32_t grid_divisions = instrument->grid_divisions;
    int grid_snap = instrument->grid_snap;
    int has_selection = !showing_bank && instrument->has_selection;
    int has_loop = showing_bank ? shown_slot->has_loop : instrument->has_loop;
    TsLoopMode display_loop_mode = showing_bank ? shown_slot->loop_mode :
                                                  instrument->loop_mode;
    if (showing_bank) {
        view_first = 0;
        view_last = sample->frames;
        selection_first = selection_last = 0;
        loop_first = shown_slot->loop_first;
        loop_last = shown_slot->loop_last;
        grid_divisions = shown_slot->edit.grid_divisions;
        grid_snap = shown_slot->edit.grid_snap;
    } else if (showing_parent) {
        valid_parent_view(ui, instrument->parent.frames, &view_first, &view_last);
        selection_first += instrument->crop_first;
        selection_last += instrument->crop_first;
        loop_first += instrument->crop_first;
        loop_last += instrument->crop_first;
    }
    clear(fb, PAL_DESKTOP);

    rect(fb, 0, 0, TS_UI_WIDTH, 32, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(12, 12, 12)));
    sister_portal_render(fb, ui);
    {
        uint8_t channels = ui->input_available_channels <=
                           TS_INPUT_DEVICE_CHANNEL_MAX ?
                           ui->input_available_channels : 0u;
        char input_label[8];snprintf(input_label,sizeof(input_label),"IN%u",channels);
        text(fb,160,13,ui->sister_capture_active?"REC":input_label,ui->sister_capture_active?PAL_VOLUME:PAL_TEXT,1);
    }
    for (int channel = 0; channel < 8; ++channel) {
        int x = TS_UI_INPUT_LED_X + channel * TS_UI_INPUT_LED_STEP_X;
        uint32_t color = channel >= ui->input_available_channels ?
                         ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(22, 22, 22)) :
                         (ui->input_activity_mask & (uint8_t)(1u << channel)) != 0u ?
                         PAL_WAVE_LEFT : PAL_BUTTON;
        rect(fb, x, TS_UI_INPUT_LED_Y,
             TS_UI_INPUT_LED_W, TS_UI_INPUT_LED_H, color);
    }
    button(fb, TS_UI_MASTER_LIMITER_X, TS_UI_MASTER_LIMITER_Y,
           TS_UI_MASTER_LIMITER_W, "EQ", ui->master_eq_open);
    master_output_fader(fb, ui->master_output.gain,
                        TS_UI_MASTER_OUTPUT_X, TS_UI_MASTER_OUTPUT_Y);
    master_output_meter(fb, &ui->master_output,
                        TS_UI_MASTER_METER_X, TS_UI_MASTER_METER_Y);
    rect(fb, 576, 12, 3, 9,
         ui->midi_activity_until_ms != 0u ? PAL_TUNING : ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(22, 22, 22)));
    button(fb, TS_UI_NEW_X, 4, TS_UI_NEW_W, "NEW", ui->exit_for_new);
    button(fb, TS_UI_CONFIG_X, 4, TS_UI_CONFIG_W, "CFG", ui->config_open);
    button(fb, TS_UI_FT2_X, 4, TS_UI_FT2_W, "FT2", ui->exchange_dialog != TS_UI_EXCHANGE_NONE);
    button(fb, TS_UI_MOSAIC_X, 4, TS_UI_MOSAIC_W, ui->mosaic_editing?"BACK":"MOSAIC", ui->mosaic_editing != 0 || ui->mosaic_playing);
    button(fb, 360, 4, 38, "SAVE", 0);
    compact_toolbar_button(fb,TS_UI_EXPORT_X,TS_UI_EXPORT_W,"EXPORT");
    compact_toolbar_button(fb,TS_UI_EXIT_X,TS_UI_EXIT_W,"EXIT");
    compact_toolbar_button(fb,TS_UI_CDP_X,TS_UI_CDP_W,"CDP");

    frame(fb, 10, 40, 620, 164, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(42, 39, 42)), ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(105, 98, 105)));
    if (sample->frames) {
        char tile[96], info[112];
        int tile_number = showing_bank ? sample_tile_number(ui,ui->bank_view_slot) :
                          sample_tile_number(ui,instrument->selected_slot);
        snprintf(tile, sizeof(tile), "TILE %02d %c %.24s", tile_number,
                 sample->channels == 2u ? 'S' : 'M', sample->name);
        if(ui->mosaic_editing) {
            const TsMosaicEvent *owner=ui->mosaic?ts_mosaic_find(ui->mosaic,ui->mosaic_editing):NULL;
            snprintf(tile,sizeof(tile),"%s %llu COPY %.24s",owner && owner->live?"LOOP":"CARD",(unsigned long long)ui->mosaic_editing,sample->name);
        }
        if (showing_bank && shown_slot->occupied) {
            snprintf(info, sizeof(info), "BANK %02d %s  %.2F SEC",
                     sample_tile_number(ui,ui->bank_view_slot),
                     ts_bank_capture_name(shown_slot->capture_kind),
                     (double)sample->frames / sample->sample_rate);
        }
        else if (showing_bank)
            snprintf(info, sizeof(info), "BANK %02d EMPTY - SILENCE",
                     sample_tile_number(ui,ui->bank_view_slot));
        else if(ui->mosaic_editing)
            snprintf(info,sizeof(info),"MOSAIC COPY / BACK TO MOSAIC");
        else
            snprintf(info, sizeof(info), "ORIGINAL TILE %02d  %u HZ %.2F SEC",
                     sample_tile_number(ui,instrument->selected_slot), sample->sample_rate,
                     (double)sample->frames / sample->sample_rate);
        text(fb, 20, 49, tile, PAL_INSTRUMENT, 1);
        text(fb, 310, 49, info, PAL_EFFECT, 1);
    } else {
        char empty[40];
        snprintf(empty, sizeof(empty), "TILE %02d EMPTY", sample_tile_number(ui,instrument->selected_slot));
        text(fb, 20, 49, empty, PAL_INSTRUMENT, 1);
    }
    {
        char fade[16];
        float amount = ts_ui_tile_fade_normalized(ui->config.tile_fade_ms);
        if (ui->config.tile_fade_ms <= 0)
            snprintf(fade, sizeof(fade), "FADE 0");
        else if (ui->config.tile_fade_ms < 1000)
            snprintf(fade, sizeof(fade), "FADE %dMS", ui->config.tile_fade_ms);
        else
            snprintf(fade, sizeof(fade), "FADE %.1FS",
                     (double)ui->config.tile_fade_ms / 1000.0);
        text(fb, 240, 45, fade, PAL_VOLUME, 1);
        rect(fb, 240, 58, 62, 3, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(18, 18, 18)));
        rect(fb, 240, 58, (int)lrintf(amount * 62.0f), 3, PAL_VOLUME);
        rect(fb, 239 + (int)lrintf(amount * 62.0f), 56, 3, 7, PAL_MOUSE);
    }
    mini_button(fb,568,43,28,"EQ",instrument->tile_eq.enabled);
    mini_button(fb, 600, 43, 24,
                ts_waveform_display_letter((TsWaveformDisplayMode)
                                           ui->config.waveform_display_mode),
                ui->config.waveform_display_mode != TS_WAVEFORM_DISPLAY_STEREO);
    uint64_t profile_wave = ts_profile_begin(TS_PROF_WAVEFORM);
    wave_rect(fb, TS_WAVE_X, TS_WAVE_Y, TS_WAVE_W, TS_WAVE_H, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(8, 8, 8)));
    if (grid_divisions < TS_GRID_DIVISION_MIN ||
        grid_divisions > TS_GRID_DIVISION_MAX ||
        (grid_divisions & (grid_divisions - 1u)) != 0u)
        grid_divisions = TS_GRID_DIVISION_DEFAULT;
    if (!showing_parent && sample->frames > 0 && view_last > view_first) {
        uint32_t grid_color = contrast_color(
            PAL_DESKTOP, active_palette()->desktop_contrast,
            grid_snap ? 1.35f : 0.72f);
        size_t quotient = sample->frames / grid_divisions;
        size_t remainder = sample->frames % grid_divisions;
        for (uint32_t division = 0; division <= grid_divisions; ++division) {
            size_t frame = quotient * division + remainder * division / grid_divisions;
            if (frame >= view_first && frame <= view_last) {
                int x = frame_x(frame, view_first, view_last);
                if (x == TS_WAVE_X + TS_WAVE_W) --x;
                wave_rect(fb, x, TS_WAVE_Y, 1, TS_WAVE_H, grid_color);
            }
        }
    }
    {
        TsWaveformDisplayMode mode = ts_waveform_display_sanitize(
            ui->config.waveform_display_mode);
        int stereo_lanes = sample->channels == 2u &&
                           mode == TS_WAVEFORM_DISPLAY_STEREO;
        if (stereo_lanes) {
            int lane_height = TS_WAVE_H / 2;
            int left_middle = TS_WAVE_Y + lane_height / 2;
            int right_middle = TS_WAVE_Y + lane_height +
                               (TS_WAVE_H - lane_height) / 2;
            wave_rect(fb, TS_WAVE_X, left_middle, TS_WAVE_W, 1, PAL_BUTTON);
            wave_rect(fb, TS_WAVE_X, TS_WAVE_Y + lane_height,
                      TS_WAVE_W, 1,
                      contrast_color(PAL_DESKTOP,
                                     active_palette()->desktop_contrast, 0.72f));
            wave_rect(fb, TS_WAVE_X, right_middle, TS_WAVE_W, 1, PAL_BUTTON);
            wave_text(fb, TS_WAVE_X + 4, TS_WAVE_Y + 4,
                      "L", PAL_WAVE_LEFT, 1);
            wave_text(fb, TS_WAVE_X + 4, TS_WAVE_Y + lane_height + 4,
                      "R", PAL_WAVE_RIGHT, 1);
        } else {
            for (int y = TS_WAVE_Y + 20; y < TS_WAVE_Y + TS_WAVE_H; y += 20)
                wave_rect(fb, TS_WAVE_X, y, TS_WAVE_W, 1,
                          contrast_color(PAL_DESKTOP,
                              active_palette()->desktop_contrast, 0.72f));
            wave_rect(fb, TS_WAVE_X, TS_WAVE_Y + TS_WAVE_H / 2,
                      TS_WAVE_W, 1, PAL_BUTTON);
        }
    }

    if (has_loop && loop_last > view_first && loop_first < view_last) {
        int lx0 = frame_x(loop_first, view_first, view_last);
        int lx1 = frame_x(loop_last, view_first, view_last);
        wave_rect(fb, lx0, TS_WAVE_Y, lx1 - lx0, TS_WAVE_H, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(5, 24, 48)));
    }

    if (has_selection && selection_last > view_first &&
        selection_first < view_last) {
        int sx0 = frame_x(selection_first, view_first, view_last);
        int sx1 = frame_x(selection_last, view_first, view_last);
        /* Blend over the already-rendered grid instead of painting an opaque
           block. This preserves both vertical snap divisions and horizontal
           amplitude guides through the selection. */
        wave_blend_rect(fb, sx0, TS_WAVE_Y, sx1 - sx0, TS_WAVE_H,
                        PAL_WAVE_SELECTION, 45u);
    }
    if (sample->frames && view_last > view_first) {
        TsWaveformRequest request;
        TsWaveformCache *cache = waveform_cache(TS_UI_WAVEFORM_MAIN);
        if (view_last > sample->frames) view_last = sample->frames;
        memset(&request, 0, sizeof(request));
        request.sample = sample;
        request.first = view_first;
        request.last = view_last;
        request.width = TS_WAVE_W;
        request.detect_zero_crossings = 1;
        request.revision = ui->waveform_revisions[TS_UI_WAVEFORM_MAIN];
        (void)ts_waveform_cache_prepare(cache, &request);
        detail_render(fb,ui,&request,cache->rebuild_count,has_selection,selection_first,selection_last);
        int previous_y[2] = {0, 0};
        int detailed = view_last - view_first <= TS_WAVE_W;
        for (int x = 0; x < TS_WAVE_W; ++x) {
            const TsWaveformColumn *analysis = &cache->columns[x];
            size_t begin = analysis->first;
            size_t end = analysis->last;
            int middle = TS_WAVE_Y + TS_WAVE_H / 2;
            int selected = has_selection && end > selection_first &&
                           begin < selection_last;
            TsWaveformDisplayColumn display = ts_waveform_display_column(
                analysis, sample->channels,
                (TsWaveformDisplayMode)ui->config.waveform_display_mode);
            uint32_t color = selected ? PAL_BLOCK_TEXT :
                             ui->config.waveform_display_mode ==
                                 TS_WAVEFORM_DISPLAY_MONO_SUM ? PAL_WAVE_SUM :
                             PAL_WAVE_LEFT;
            /* Join the actual last frame of one bucket to the first of the
               next. At sample zoom use linear interpolation between frames,
               so the display remains continuous even below one frame/pixel. */
            TsWaveformDisplayMode wave_mode = (TsWaveformDisplayMode)ui->config.waveform_display_mode;
            TsStereoFrame head, tail;
            if (detailed) {
                double at = (double)view_first + (double)x *
                    (double)(view_last - view_first) / TS_WAVE_W;
                size_t index = (size_t)at;
                TsStereoFrame a = ts_sample_read_frame(sample, index);
                TsStereoFrame b = ts_sample_read_frame(sample, index + 1u < view_last ? index + 1u : index);
                float fraction = (float)(at - index);
                head = ts_waveform_display_frame((TsStereoFrame){
                    a.l + (b.l-a.l)*fraction, a.r + (b.r-a.r)*fraction}, sample->channels, wave_mode);
                tail = head;
                display.left_minimum = display.left_maximum = head.l;
                display.right_minimum = display.right_maximum = head.r;
            } else {
                head = ts_waveform_display_frame(ts_sample_read_frame(sample, begin), sample->channels, wave_mode);
                tail = ts_waveform_display_frame(ts_sample_read_frame(sample, end-1u), sample->channels, wave_mode);
            }
            for (int lane = 0; lane < (display.stereo ? 2 : 1); ++lane) {
                int height = display.stereo ? TS_WAVE_H/2 : TS_WAVE_H;
                int center = TS_WAVE_Y + lane*height + height/2;
                int scale = height/2 - (display.stereo ? 4 : 6);
                int head_y = center-(int)lrintf((lane ? head.r : head.l)*scale);
                int tail_y = center-(int)lrintf((lane ? tail.r : tail.l)*scale);
                uint32_t lane_color = lane ? (selected ? PAL_TUNING : PAL_WAVE_RIGHT) : color;
                if (x > 0) wave_line(fb, TS_WAVE_X+x-1, previous_y[lane], TS_WAVE_X+x, head_y, lane_color);
                previous_y[lane] = tail_y;
            }
            if (display.stereo) {
                int lane_height = TS_WAVE_H / 2;
                int left_middle = TS_WAVE_Y + lane_height / 2;
                int right_middle = TS_WAVE_Y + lane_height +
                                   (TS_WAVE_H - lane_height) / 2;
                int left_scale = lane_height / 2 - 4;
                int right_scale = (TS_WAVE_H - lane_height) / 2 - 4;
                int left_y0 = left_middle - (int)lrintf(
                    display.left_maximum * left_scale);
                int left_y1 = left_middle - (int)lrintf(
                    display.left_minimum * left_scale);
                int right_y0 = right_middle - (int)lrintf(
                    display.right_maximum * right_scale);
                int right_y1 = right_middle - (int)lrintf(
                    display.right_minimum * right_scale);
                uint32_t right_color = selected ? PAL_TUNING : PAL_WAVE_RIGHT;
                wave_line(fb, TS_WAVE_X + x, left_y0,
                          TS_WAVE_X + x, left_y1, color);
                wave_line(fb, TS_WAVE_X + x, right_y0,
                          TS_WAVE_X + x, right_y1, right_color);
            } else {
                int y0 = middle - (int)lrintf(display.left_maximum * (TS_WAVE_H / 2 - 6));
                int y1 = middle - (int)lrintf(display.left_minimum * (TS_WAVE_H / 2 - 6));
                wave_line(fb, TS_WAVE_X + x, y0,
                          TS_WAVE_X + x, y1, color);
            }
            if (analysis->has_zero_crossing) {
                if (display.stereo) {
                    int lane_height = TS_WAVE_H / 2;
                    int left_middle = TS_WAVE_Y + lane_height / 2;
                    int right_middle = TS_WAVE_Y + lane_height +
                                       (TS_WAVE_H - lane_height) / 2;
                    if (analysis->zero_crossing_channels & 1u)
                        wave_rect(fb, TS_WAVE_X + x, left_middle - 1, 1, 3, PAL_VOLUME);
                    if (analysis->zero_crossing_channels & 2u)
                        wave_rect(fb, TS_WAVE_X + x, right_middle - 1, 1, 3, PAL_VOLUME);
                } else {
                    wave_rect(fb, TS_WAVE_X + x, middle - 1,
                              1, 3, PAL_VOLUME);
                }
            }
        }
        detail_capture_coarse(fb);
    ts_profile_end(TS_PROF_WAVEFORM, profile_wave);
    } else {
        text(fb, showing_bank ? 199 : 211, 135,
             showing_bank ? "EMPTY BANK SLOT" : "DROP WAV HERE",
             ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(120, 113, 121)), 2);
    }

    if (!showing_bank && !showing_parent && ui->amplitude_draw_dragging &&
        ui->amplitude_profile_last_x >= ui->amplitude_profile_first_x) {
        int middle = TS_WAVE_Y + TS_WAVE_H / 2;
        int previous_x = -1;
        int previous_top = middle;
        int previous_bottom = middle;
        for (int x = ui->amplitude_profile_first_x;
             x <= ui->amplitude_profile_last_x; ++x) {
            int top;
            int bottom;
            int amount;
            if (x < 0 || x >= TS_WAVE_W || !ui->amplitude_profile_set[x])
                continue;
            amount = (int)lrintf(ui->amplitude_profile[x] * 0.5f *
                                 (float)(TS_WAVE_H / 2 - 8));
            top = middle - amount;
            bottom = middle + amount;
            if (previous_x >= 0) {
                wave_line(fb, TS_WAVE_X + previous_x, previous_top,
                          TS_WAVE_X + x, top, PAL_EFFECT);
                wave_line(fb, TS_WAVE_X + previous_x, previous_bottom,
                          TS_WAVE_X + x, bottom, PAL_EFFECT);
            }
            previous_x = x;
            previous_top = top;
            previous_bottom = bottom;
        }
        if (ui->amplitude_profile_first_x >= 0 &&
            ui->amplitude_profile_first_x < TS_WAVE_W &&
            ui->amplitude_profile_set[ui->amplitude_profile_first_x]) {
            int amount = (int)lrintf(
                ui->amplitude_profile[ui->amplitude_profile_first_x] * 0.5f *
                (float)(TS_WAVE_H / 2 - 8));
            wave_line(fb, TS_WAVE_X + ui->amplitude_profile_first_x,
                      middle - amount,
                      TS_WAVE_X + ui->amplitude_profile_first_x,
                      middle + amount, PAL_EFFECT);
        }
        if (ui->amplitude_profile_last_x >= 0 &&
            ui->amplitude_profile_last_x < TS_WAVE_W &&
            ui->amplitude_profile_set[ui->amplitude_profile_last_x]) {
            int amount = (int)lrintf(
                ui->amplitude_profile[ui->amplitude_profile_last_x] * 0.5f *
                (float)(TS_WAVE_H / 2 - 8));
            wave_line(fb, TS_WAVE_X + ui->amplitude_profile_last_x,
                      middle - amount,
                      TS_WAVE_X + ui->amplitude_profile_last_x,
                      middle + amount, PAL_EFFECT);
        }
    }

    if (ui->tape_dragging && !showing_bank && !showing_parent &&
        ui->tape_source_last > ui->tape_source_first &&
        ui->tape_source_last <= instrument->current.frames) {
        size_t source_length = ui->tape_source_last - ui->tape_source_first;
        int64_t destination = ui->tape_destination;
        int first_visible = TS_WAVE_X + (int)((destination - (int64_t)view_first) *
                            TS_WAVE_W / (int64_t)(view_last - view_first));
        int last_visible = TS_WAVE_X + (int)(((destination + (int64_t)source_length) -
                           (int64_t)view_first) * TS_WAVE_W /
                           (int64_t)(view_last - view_first));
        int clipped_first = first_visible < TS_WAVE_X ? TS_WAVE_X : first_visible;
        int clipped_last = last_visible > TS_WAVE_X + TS_WAVE_W ?
                           TS_WAVE_X + TS_WAVE_W : last_visible;
        for (int x = clipped_first; x < clipped_last; ++x) {
            int64_t frame_begin = (int64_t)view_first +
                                  (int64_t)(x - TS_WAVE_X) *
                                  (int64_t)(view_last - view_first) / TS_WAVE_W;
            int64_t frame_end = (int64_t)view_first +
                                (int64_t)(x - TS_WAVE_X + 1) *
                                (int64_t)(view_last - view_first) / TS_WAVE_W;
            int64_t source_begin = frame_begin - destination +
                                   (int64_t)ui->tape_source_first;
            int64_t source_end = frame_end - destination +
                                 (int64_t)ui->tape_source_first;
            if (source_begin < (int64_t)ui->tape_source_first)
                source_begin = (int64_t)ui->tape_source_first;
            if (source_end > (int64_t)ui->tape_source_last)
                source_end = (int64_t)ui->tape_source_last;
            if (source_end <= source_begin &&
                source_begin >= (int64_t)ui->tape_source_first &&
                source_begin < (int64_t)ui->tape_source_last)
                source_end = source_begin + 1;
            if (source_begin < source_end) {
                float low[2] = {1.0f, 1.0f};
                float high[2] = {-1.0f, -1.0f};
                TsWaveformDisplayMode mode = ts_waveform_display_sanitize(
                    ui->config.waveform_display_mode);
                int lanes = instrument->current.channels == 2u &&
                            mode == TS_WAVEFORM_DISPLAY_STEREO ? 2 : 1;
                for (int64_t source_at = source_begin; source_at < source_end; ++source_at) {
                    TsStereoFrame value = ts_waveform_display_frame(
                        ts_sample_read_frame(&instrument->current, (size_t)source_at),
                        instrument->current.channels, mode);
                    float values[2] = {value.l, value.r};
                    for (int lane = 0; lane < lanes; ++lane) {
                        if (values[lane] < low[lane]) low[lane] = values[lane];
                        if (values[lane] > high[lane]) high[lane] = values[lane];
                    }
                }
                for (int lane = 0; lane < lanes; ++lane) {
                    int height = lanes == 2 ?
                        (lane == 0 ? TS_WAVE_H / 2 : TS_WAVE_H - TS_WAVE_H / 2) :
                        TS_WAVE_H;
                    int middle = TS_WAVE_Y + lane * (TS_WAVE_H / 2) + height / 2;
                    int scale = height / 2 - (lanes == 2 ? 4 : 6);
                    int y0 = middle - (int)(high[lane] * scale);
                    int y1 = middle - (int)(low[lane] * scale);
                    if (y0 == y1) wave_rect(fb, x, y0 - 1, 1, 3, PAL_EFFECT);
                    else wave_line(fb, x, y0, x, y1, PAL_EFFECT);
                }
            }
        }
        if (clipped_last > clipped_first) {
            wave_rect(fb, clipped_first, TS_WAVE_Y + 2, clipped_last - clipped_first, 2,
                 PAL_EFFECT);
            wave_rect(fb, clipped_first, TS_WAVE_Y + TS_WAVE_H - 4,
                 clipped_last - clipped_first, 2, PAL_EFFECT);
            wave_rect(fb, clipped_first, TS_WAVE_Y + 2, 2, TS_WAVE_H - 4, PAL_EFFECT);
            wave_rect(fb, clipped_last - 2, TS_WAVE_Y + 2, 2, TS_WAVE_H - 4, PAL_EFFECT);
        }
    }

    if (has_loop && loop_last > view_first && loop_first < view_last) {
        int lx0 = frame_x(loop_first, view_first, view_last);
        int lx1 = frame_x(loop_last, view_first, view_last);
        wave_rect(fb, lx0, TS_WAVE_Y, 2, TS_WAVE_H, PAL_TUNING);
        wave_rect(fb, lx1 - 2, TS_WAVE_Y, 2, TS_WAVE_H, PAL_TUNING);
        wave_rect(fb, lx0, TS_WAVE_Y, 7, 4, PAL_TUNING);
        wave_rect(fb, lx1 - 7, TS_WAVE_Y + TS_WAVE_H - 4, 7, 4, PAL_TUNING);
        {
            int cy = TS_WAVE_Y + 10;
            int center = (lx0 + lx1) / 2;
            if (ts_loop_base_mode(display_loop_mode) != TS_LOOP_REVERSE) {
                wave_line(fb, center - 8, cy, center + 8, cy, PAL_TUNING);
                wave_line(fb, center + 8, cy, center + 3, cy - 4, PAL_TUNING);
                wave_line(fb, center + 8, cy, center + 3, cy + 4, PAL_TUNING);
            }
            if (ts_loop_base_mode(display_loop_mode) != TS_LOOP_FORWARD) {
                int offset = ts_loop_base_mode(display_loop_mode) == TS_LOOP_PING_PONG ? 18 : 0;
                wave_line(fb, center - 8, cy + offset, center + 8, cy + offset, PAL_TUNING);
                wave_line(fb, center - 8, cy + offset, center - 3, cy + offset - 4, PAL_TUNING);
                wave_line(fb, center - 8, cy + offset, center - 3, cy + offset + 4, PAL_TUNING);
            }
        }
    }

    if (has_selection && selection_last > selection_first &&
        selection_last > view_first && selection_first < view_last &&
        sample->sample_rate > 0) {
        char duration[40];
        size_t visible_first = selection_first > view_first ?
                               selection_first : view_first;
        int selection_x = frame_x(visible_first, view_first, view_last);
        double seconds = (double)(selection_last - selection_first) /
                         (double)sample->sample_rate;
        snprintf(duration, sizeof(duration), "SEL %.3F SEC", seconds);
        wave_text(fb, selection_x + 4, TS_WAVE_Y + 5, duration, PAL_EFFECT, 1);
    }

    if (ui->has_stretch_readout) {
        char pitch[64];
        snprintf(pitch, sizeof(pitch), "PITCH %+.2F ST  TIME X%.3F",
                 ui->stretch_pitch_semitones,
                 ui->stretch_duration_ratio);
        wave_text(fb, TS_WAVE_X + TS_WAVE_W - 200, TS_WAVE_Y + 5,
                  pitch, PAL_EFFECT, 1);
    }

    {
        int playhead_x = -1;
        uint32_t playhead_color = PAL_MOUSE;
        int playback_matches = ui->playback_active && ui->playhead_frames > 0 &&
            ((showing_bank && ui->playhead_bank_slot == ui->bank_view_slot) ||
             (!showing_bank && ui->playhead_bank_slot < 0 &&
              ui->playhead_source == ui->audition_source));
        if (playback_matches && ui->playhead_frame >= view_first &&
            ui->playhead_frame <= view_last) {
            playhead_color = ui->playhead_source == TS_AUDITION_PARENT ?
                             PAL_INSTRUMENT : PAL_MOUSE;
            playhead_x = frame_x(ui->playhead_frame, view_first, view_last);
        } else if (!showing_bank && instrument->has_playhead) {
            size_t editor_playhead = ui->audition_source == TS_AUDITION_PARENT ?
                instrument->crop_first + instrument->playhead_frame :
                instrument->playhead_frame;
            if (editor_playhead >= view_first && editor_playhead <= view_last)
                playhead_x = frame_x(editor_playhead, view_first, view_last);
        }
        if (playhead_x >= TS_WAVE_X && playhead_x <= TS_WAVE_X + TS_WAVE_W) {
            if (playhead_x == TS_WAVE_X + TS_WAVE_W) --playhead_x;
            playhead_color=ts_theme_color(active_palette(),render_group,TS_COLOR_PLAYHEAD,playhead_color);
            wave_rect(fb, playhead_x, TS_WAVE_Y, 2, TS_WAVE_H, playhead_color);
            wave_rect(fb, playhead_x - 2, TS_WAVE_Y, 6, 3, playhead_color);
        }
    }

    if (!showing_bank && !showing_parent && sample->frames >= TS_CANVAS_MIN_FRAMES) {
        char divisions[16];
        uint32_t handle_color = ui->canvas_gesture.active ? PAL_MOUSE : PAL_EFFECT;
        if (ui->canvas_gesture.active && sample->sample_rate > 0 &&
            ui->canvas_drag_start_frames > 0) {
            char canvas[64];
            int canvas_width;
            int canvas_x;
            double seconds = (double)sample->frames / sample->sample_rate;
            double change = ((double)sample->frames -
                             (double)ui->canvas_drag_start_frames) /
                            sample->sample_rate;
            snprintf(canvas, sizeof(canvas), "CANVAS %.3F S (%+.3F S)",
                     seconds, change);
            canvas_width = (int)strlen(canvas) * 6 - 1;
            canvas_x = TS_CANVAS_DRAW_X - TS_CANVAS_READOUT_GAP - canvas_width;
            if (canvas_x < TS_WAVE_X + 4) canvas_x = TS_WAVE_X + 4;
            wave_text(fb, canvas_x, TS_WAVE_Y + 5, canvas, PAL_EFFECT, 1);
        }
        wave_rect(fb, TS_CANVAS_LEFT_HANDLE_X, TS_CANVAS_HANDLE_Y,
                  TS_CANVAS_HANDLE_W, 2, handle_color);
        wave_rect(fb, TS_CANVAS_LEFT_HANDLE_X,
                  TS_CANVAS_HANDLE_Y + TS_CANVAS_HANDLE_H - 2,
                  TS_CANVAS_HANDLE_W, 2, handle_color);
        wave_rect(fb, TS_CANVAS_LEFT_HANDLE_X, TS_CANVAS_HANDLE_Y,
                  2, TS_CANVAS_HANDLE_H, handle_color);
        wave_rect(fb, TS_CANVAS_LEFT_HANDLE_X + TS_CANVAS_HANDLE_W - 2,
                  TS_CANVAS_HANDLE_Y, 2, TS_CANVAS_HANDLE_H, handle_color);
        wave_rect(fb, TS_CANVAS_RIGHT_HANDLE_X, TS_CANVAS_HANDLE_Y,
                  TS_CANVAS_HANDLE_W, 2, handle_color);
        wave_rect(fb, TS_CANVAS_RIGHT_HANDLE_X,
                  TS_CANVAS_HANDLE_Y + TS_CANVAS_HANDLE_H - 2,
                  TS_CANVAS_HANDLE_W, 2, handle_color);
        wave_rect(fb, TS_CANVAS_RIGHT_HANDLE_X, TS_CANVAS_HANDLE_Y,
                  2, TS_CANVAS_HANDLE_H, handle_color);
        wave_rect(fb, TS_CANVAS_RIGHT_HANDLE_X + TS_CANVAS_HANDLE_W - 2,
                  TS_CANVAS_HANDLE_Y, 2, TS_CANVAS_HANDLE_H, handle_color);
        mini_button(fb, 24, TS_CANVAS_CONTROLS_Y, 28, "/2", 0);
        mini_button(fb, 56, TS_CANVAS_CONTROLS_Y, 28, "X2", 0);
        mini_button(fb, 456, TS_CANVAS_CONTROLS_Y, 20, "<", 0);
        snprintf(divisions, sizeof(divisions), "DIV %u", grid_divisions);
        mini_button(fb, 480, TS_CANVAS_CONTROLS_Y, 54, divisions, 0);
        mini_button(fb, 538, TS_CANVAS_CONTROLS_Y, 20, ">", 0);
        mini_button(fb, 562, TS_CANVAS_CONTROLS_Y, 53,
                    grid_snap == TS_GRID_SNAP_ALL ? "SNAP" :
                    grid_snap == TS_GRID_SNAP_MOVE_ONLY ? "MOVE" : "OFF",
                    grid_snap != TS_GRID_SNAP_OFF);
        mini_button(fb, TS_CANVAS_DRAW_X, TS_CANVAS_DRAW_Y,
                    TS_CANVAS_DRAW_W, "DRAW", ui->amplitude_draw_mode);
    }

    if (ui->input_meter_active) live_input_render(fb, ui);
    text(fb, 90, TS_CANVAS_CONTROLS_Y + 5, "NEW", PAL_TUNING, 1);
    direction_buttons(fb, 0, (uint32_t)ui->config.create_directions);

    button(fb, 10, 205, 70, "LOAD", ui->browser.mode == TS_BROWSER_LOAD_WAV);
    button(fb, 85, 205, 82, ui->cdp_creating ? "CDP..." : ui->cdp_create ? "CREATE+CDP" : "CREATE", ui->cdp_create);
    button(fb, 172, 205, 70, "VARY", 0);
    button(fb, 247, 205, 78,
           ui->workbench_loop_persistent ? "LOOP LOCK" : "LOOP",
           ui->workbench_loop_active);
    button(fb, 330, 205, 72, "DRONE FX", ui->drone_open);

    bipolar_slider(fb, 10, 233, 72, "BODY",
                   ui->material_macro_gesture.active &&
                   ui->material_macro_gesture.macro ==
                       TS_MATERIAL_MACRO_BODY ?
                   ui->material_macro_amount : 0.0f, PAL_INSTRUMENT);
    bipolar_slider(fb, 88, 233, 72, "EDGE",
                   ui->material_macro_gesture.active &&
                   ui->material_macro_gesture.macro ==
                       TS_MATERIAL_MACRO_EDGE ?
                   ui->material_macro_amount : 0.0f, PAL_VOLUME);
    bipolar_slider(fb, 166, 233, 72, "DRIFT",
                   ui->material_macro_gesture.active &&
                   ui->material_macro_gesture.macro ==
                       TS_MATERIAL_MACRO_DRIFT ?
                   ui->material_macro_amount : 0.0f, PAL_TUNING);
    slider(fb, 244, 233, 86, "WARP", ui->warp_amount, PAL_MOUSE);
    slider(fb, 505, 205, 125, "SMEAR", ui->smear_amount, PAL_MOUSE);
    slider(fb, 407, 205, 93, "TEAR", ui->tear_amount, PAL_EFFECT);
    button(fb, 335, 233, 34, "EDIT", ui->fx_page == TS_FX_EDIT);
    button(fb, 372, 233, 34, "TUNE", ui->fx_page == TS_FX_TUNE);
    button(fb, 409, 233, 36, "NOIS", ui->fx_page == TS_FX_NOISE);
    button(fb, 448, 233, 38, "SHAP", ui->fx_page == TS_FX_SHAPE);
    button(fb, 489, 233, 34, "VAR", ui->fx_page == TS_FX_FAMILY);
    button(fb, 526, 233, 36, "DELY", ui->fx_page == TS_FX_DELAY);
    button(fb, 565, 233, 29, "SPC", ui->fx_page == TS_FX_SPACE);
    button(fb, 597, 233, 33, "LOOP", ui->fx_page == TS_FX_LOOP);

    if (ui->fx_page == TS_FX_EDIT) {
        button(fb, 10, 261, 55, "COPY", 0);
        button(fb, 69, 261, 47, "CUT", 0);
        button(fb, 120, 261, 61, "PASTE", 0);
        button(fb, 185, 261, 47, "FIT", 0);
        button(fb, 236, 261, 55, "REV", 0);
        button(fb, 295, 261, 65, "NORM", 0);
        button(fb, 364, 261, 55, "-3 DB", 0);
        button(fb, 423, 261, 55, "+3 DB", 0);
        button(fb, 482, 261, 69, "FADE IN", 0);
        button(fb, 555, 261, 75, "FADE OUT", 0);
    } else if (ui->fx_page == TS_FX_TUNE) {
        char root[32];
        char note[12];
        char frequency[32];
        char fine[32];
        snprintf(root, sizeof(root), "REF %s",
                 ts_midi_note_name(display_tuning->root_note, note, sizeof(note)));
        snprintf(fine, sizeof(fine), "R %+.0F C",
                 display_tuning->fine_tune_cents);
        snprintf(frequency, sizeof(frequency), "%.2F HZ",
                 ts_tuning_frequency(display_tuning));
        char reference_volume[16];
        snprintf(reference_volume, sizeof(reference_volume), "V%d",
                 ui->config.reference_tone_volume);
        button(fb, TS_TUNE_MATERIAL_SEMI_DOWN_X, 261, 52, "MAT -ST", 0);
        button(fb, TS_TUNE_MATERIAL_SEMI_UP_X, 261, 52, "MAT +ST", 0);
        button(fb, TS_TUNE_MATERIAL_CENT_DOWN_X, 261, 42, "-1 C", 0);
        button(fb, TS_TUNE_MATERIAL_CENT_UP_X, 261, 42, "+1 C", 0);
        button(fb, TS_TUNE_REFERENCE_DOWN_X, 261, 34, "R-", 0);
        button(fb, TS_TUNE_REFERENCE_NOTE_X, 261, 64, root, 1);
        button(fb, TS_TUNE_REFERENCE_UP_X, 261, 34, "R+", 0);
        slider(fb, TS_TUNE_REFERENCE_FINE_X, 261, 76, fine,
               (display_tuning->fine_tune_cents + 100.0f) / 200.0f, PAL_TUNING);
        button(fb, TS_TUNE_REFERENCE_TONE_X, 261, 72, frequency,
               ui->tune_reference_active);
        slider(fb, TS_TUNE_REFERENCE_VOLUME_X, 261, 54, reference_volume,
               (float)ui->config.reference_tone_volume / 100.0f, PAL_VOLUME);
        button(fb, TS_TUNE_DETECT_X, 261, 58,
               ui->has_pitch_suggestion ? "MATCH" : "DETECT",
               ui->has_pitch_suggestion);
    } else if (ui->fx_page == TS_FX_NOISE) {
        char color[32];
        button(fb, 10, 261, 94, instrument->process.noise_enabled ? "NOISE ON" : "NOISE OFF",
               instrument->process.noise_enabled);
        slider(fb, 118, 261, 180, "AMOUNT", instrument->process.noise_amount, PAL_NOTE);
        snprintf(color, sizeof(color), "COLOR %s", ts_noise_color_name(instrument->process.noise_color));
        button(fb, 312, 261, 150, color, 0);
    } else if (ui->fx_page == TS_FX_SHAPE) {
        char filter[28];
        char shaper[28];
        float cutoff = logf(instrument->process.filter_cutoff_hz / 20.0f) /
                       logf(1000.0f);
        float drive = (instrument->process.shaper_drive - 1.0f) / 15.0f;
        snprintf(filter, sizeof(filter), "FILTER %s",
                 instrument->process.filter_enabled ?
                 ts_filter_mode_name(instrument->process.filter_mode) : "OFF");
        snprintf(shaper, sizeof(shaper), "SHAPER %s",
                 instrument->process.shaper_enabled ?
                 ts_shaper_mode_name(instrument->process.shaper_mode) : "OFF");
        button(fb, 10, 261, 90, filter, instrument->process.filter_enabled);
        slider(fb, 104, 261, 94, "CUTOFF", cutoff, PAL_INSTRUMENT);
        slider(fb, 202, 261, 80, "RES", instrument->process.filter_resonance, PAL_TUNING);
        button(fb, 286, 261, 94, shaper, instrument->process.shaper_enabled);
        slider(fb, 384, 261, 92, "DRIVE", drive, PAL_VOLUME);
        slider(fb, 480, 261, 92, "MIX", instrument->process.shaper_mix, PAL_EFFECT);
    } else if (ui->fx_page == TS_FX_FAMILY) {
        char mutation[32];
        snprintf(mutation, sizeof(mutation), "RANGE %d",
                 (int)lrintf(instrument->family_mutation * 100.0f));
        slider(fb, 10, 261, 380, mutation, instrument->family_mutation, PAL_VOLUME);
        button(fb, 398, 261, 100,
               instrument->family_trajectory ? "CHAIN ON" : "CHAIN OFF",
               instrument->family_trajectory);
        button(fb, 506, 261, 124, "FM LOGIC", ui->fm_open);
    } else if (ui->fx_page == TS_FX_DELAY) {
        button(fb, 10, 261, 94, instrument->process.delay_enabled ? "DELAY ON" : "DELAY OFF",
               instrument->process.delay_enabled);
        slider(fb, 118, 261, 92, "TIME",
               (instrument->process.delay_seconds - 0.005f) / 0.995f, PAL_NOTE);
        slider(fb, 220, 261, 92, "FEEDBACK", instrument->process.delay_feedback / 0.85f, PAL_VOLUME);
        slider(fb, 322, 261, 92, "DAMP", instrument->process.delay_damping, PAL_TUNING);
        slider(fb, 424, 261, 92, "MIX", instrument->process.delay_mix, PAL_EFFECT);
    } else if (ui->fx_page == TS_FX_SPACE) {
        button(fb, 10, 261, 94, instrument->process.reverb_enabled ? "SPACE ON" : "SPACE OFF",
               instrument->process.reverb_enabled);
        slider(fb, 118, 261, 120, "DECAY", instrument->process.reverb_decay / 0.9f, PAL_NOTE);
        slider(fb, 250, 261, 120, "DAMP", instrument->process.reverb_damping, PAL_TUNING);
        slider(fb, 382, 261, 120, "MIX", instrument->process.reverb_mix, PAL_EFFECT);
    } else {
        char crossfade[32];
        char mode[32];
        float display_crossfade = showing_bank ? shown_slot->loop_crossfade_ms :
                                                instrument->loop_crossfade_ms;
        button(fb, 10, 261, 74, "SET LOOP", has_loop);
        button(fb, 89, 261, 64, "CLEAR", 0);
        button(fb, 158, 261, 84, "PLAY LOOP", ui->playback_active);
        snprintf(mode, sizeof(mode), "MODE %.9s", ts_loop_mode_name(display_loop_mode));
        button(fb, 247, 261, 108, mode, display_loop_mode != TS_LOOP_FORWARD);
        snprintf(crossfade, sizeof(crossfade), "XFADE %.1F MS", display_crossfade);
        slider(fb, 365, 261, 212, crossfade, display_crossfade / 50.0f,
               PAL_TUNING);
    }

    for (size_t i = 0; i < 9u; ++i)
        button(fb, wave_buttons[i].x, 289, wave_buttons[i].width,
               wave_buttons[i].label, wave_buttons[i].action == TS_UI_WAVE_ACTION_PLAY_VIEW && ui->play_view);
    if (!ui->show_keyboard && !ui->show_recipes && !ui->show_ingredients)
        button(fb, wave_buttons[9].x, 289, wave_buttons[9].width,
               ui->bank_clear_armed ? "CONFIRM" : "CLEAR ALL",
               ui->bank_clear_armed);
    button(fb, wave_buttons[10].x, 289, wave_buttons[10].width,
           ui->show_keyboard ? "BANK" : ui->show_recipes ? "DSP" :
           ui->show_ingredients ? "KEYS" : "CDP", !ui->show_keyboard);

    if (ui->show_keyboard) {
        char keyboard_hint[96];
        char base_note[8];
        if (ui->capture_state == TS_CAPTURE_ARMED_WAITING_FOR_TRIGGER)
            snprintf(keyboard_hint, sizeof(keyboard_hint),
                     "KEY %s  SHIFT+CLICK STAGES / CLICK LAUNCHES",
                     ts_midi_note_name(ts_ui_keyboard_base_note(ui),
                                       base_note, sizeof(base_note)));
        else
            snprintf(keyboard_hint, sizeof(keyboard_hint),
                     "%s  CTRL+CLICK SEQ / SHIFT+CLICK HOLD",
                     ts_midi_note_name(ts_ui_keyboard_base_note(ui),
                                       base_note, sizeof(base_note)));
        mini_button(fb,10,313,46,"ARP",ui->keyboard_sequence_running || ui->keyboard_sequence_open);
        char short_hint[39];snprintf(short_hint,sizeof(short_hint),"%.38s",keyboard_hint);
        text(fb, 62, 318, short_hint, ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(184, 180, 184)), 1);
        char cap_label[16];snprintf(cap_label,sizeof(cap_label),"CAP %s",
            ui->config.quick_capture_source==TS_RECORD_SOURCE_OUTPUT?"OUT":
            ui->config.quick_capture_source==TS_RECORD_SOURCE_DRY?"DRY":
            ui->config.quick_capture_source==TS_RECORD_SOURCE_EXT?"EXT":"FM");
        mini_button(fb,298,313,76,ui->quick_capture_active?"STOP TILE":cap_label,ui->quick_capture_active);
        mini_button(fb,380,313,74,
            ui->file_record_state==TS_PERFORMANCE_FILE_STOPPING?"FILE WAIT":
            ui->file_record_state==TS_PERFORMANCE_FILE_RECORDING?"STOP FILE":"REC FILE",
            ui->file_record_state==TS_PERFORMANCE_FILE_RECORDING && ui->text_cursor_visible);
        mini_button(fb,460,313,72,ui->keyboard_hold?"HOLD ON":"HOLD",ui->keyboard_hold);
        if(ui->mosaic_editing) {
            const TsMosaicEvent *e=ts_mosaic_find(ui->mosaic,ui->mosaic_editing);
            mini_button(fb,540,313,90,e && e->looping?"EVENT LOOP":"EVENT ONCE",e && e->looping);
        } else mini_button(fb,540,313,90,ui->keyboard_sustain?"SUSTAIN ON":"SUSTAIN OFF",ui->keyboard_sustain);
        TsKeyboardLayout layout;
        int keyboard_base_note = ts_ui_keyboard_base_note(ui);
        keyboard_layout(keyboard_base_note, &layout);
        for (int i = 0; i < layout.white_count; ++i) {
            char label[8];
            int label_x;
            int key = layout.white_notes[i];
            int active = (ui->active_notes & (UINT64_C(1) << key)) != 0;
            int staged = (ui->staged_notes & (UINT64_C(1) << key)) != 0;
            rect(fb, TS_KEYBOARD_X + i * layout.white_width,
                 TS_KEYBOARD_Y, layout.white_width - 1,
                 TS_KEYBOARD_WHITE_HEIGHT,
                 staged ? PAL_TUNING : keyboard_sequence_color(ui, keyboard_base_note + key, 0,
                     active ? PAL_MOUSE : ts_theme_color(active_palette(), render_group, TS_COLOR_TEXT, RGB(220, 216, 207))));
            int ordinal = keyboard_sequence_ordinal(ui, keyboard_base_note + key);
            if (ordinal) {
                char number[8]; snprintf(number, sizeof(number), "%02d", ordinal);
                text(fb, TS_KEYBOARD_X + i * layout.white_width + (layout.white_width - 12) / 2, TS_KEYBOARD_Y + 25,
                     number, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(16, 35, 41)), 1);
                if (active) rect(fb, TS_KEYBOARD_X + i * layout.white_width + 4,
                                 TS_KEYBOARD_Y + 45, layout.white_width - 9, 2, PAL_MOUSE);
            }
            if (!ordinal && keyboard_base_note + key <= 127) {
                const char *hint = keyboard_key_labels[key];
                text(fb, TS_KEYBOARD_X + i * layout.white_width +
                     (layout.white_width - (int)strlen(hint) * 6) / 2,
                     TS_KEYBOARD_Y + 32, hint, ts_theme_color(active_palette(), render_group, TS_COLOR_EDGE, RGB(72, 68, 72)), 1);
            }
            if (keyboard_base_note + key > 127) snprintf(label, sizeof(label), "--");
            else ts_midi_note_name(keyboard_base_note + key, label, sizeof(label));
            label_x = TS_KEYBOARD_X + i * layout.white_width +
                      (layout.white_width - 1 -
                       (int)strlen(label) * 6) / 2;
            text(fb, label_x, TS_KEYBOARD_Y + 41, label,
                 ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(24, 24, 24)), 1);
        }
        for (int i = 0; i < layout.black_count; ++i) {
            char label[8];
            int left = layout.black_left[i];
            int label_x;
            int key = layout.black_notes[i];
            int active = (ui->active_notes & (UINT64_C(1) << key)) != 0;
            int staged = (ui->staged_notes & (UINT64_C(1) << key)) != 0;
            rect(fb, left, TS_KEYBOARD_Y, TS_KEYBOARD_BLACK_WIDTH,
                 TS_KEYBOARD_BLACK_HEIGHT,
                 staged ? PAL_TUNING : keyboard_sequence_color(ui, keyboard_base_note + key, 1,
                     active ? PAL_VOLUME : ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(18, 18, 18))));
            int ordinal = keyboard_sequence_ordinal(ui, keyboard_base_note + key);
            if (ordinal) {
                char number[8]; snprintf(number, sizeof(number), "%02d", ordinal);
                text(fb, left + (TS_KEYBOARD_BLACK_WIDTH - 12) / 2, TS_KEYBOARD_Y + 5, number, ts_theme_color(active_palette(), render_group, TS_COLOR_TEXT, RGB(218, 241, 238)), 1);
                if (active) rect(fb, left + 3, TS_KEYBOARD_Y + 28, TS_KEYBOARD_BLACK_WIDTH - 6, 2, PAL_VOLUME);
            }
            if (!ordinal && keyboard_base_note + key <= 127) {
                const char *hint = keyboard_key_labels[key];
                text(fb, left + (TS_KEYBOARD_BLACK_WIDTH - (int)strlen(hint) * 6) / 2,
                     TS_KEYBOARD_Y + 5, hint, ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(150, 146, 150)), 1);
            }
            if (keyboard_base_note + key > 127) snprintf(label, sizeof(label), "--");
            else ts_midi_note_name(keyboard_base_note + key, label, sizeof(label));
            label_x = left +
                      (TS_KEYBOARD_BLACK_WIDTH - (int)strlen(label) * 6) / 2;
            text(fb, label_x, TS_KEYBOARD_Y + 19, label,
                 ui->keyboard_sequence_current == keyboard_base_note + key ? ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(24, 24, 24)) :
                 active || staged ? PAL_BLOCK_TEXT : ts_theme_color(active_palette(), render_group, TS_COLOR_TEXT, RGB(220, 216, 207)), 1);
        }
    } else if (ui->show_recipes) {
        mini_button(fb, 10, 312, 48, ui->cdp_user_pins ? "PIN 1" : "CDP 1", ui->cdp_page == 0);
        mini_button(fb, 62, 312, 48, ui->cdp_user_pins ? "PIN 2" : "CDP 2", ui->cdp_page == 1);
        mini_button(fb, 114, 312, 64, "PORTAL", 0);
        mini_button(fb, 182, 312, 48, "PINS", ui->cdp_user_pins);
        text(fb, 242, 318,
             "LEFT APPLY  MIDDLE EDIT  CTRL+SHIFT+P PORTAL",
             ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(184, 180, 184)), 1);
        for (int i = 0; i < TS_RECIPE_SLOT_COUNT; ++i) {
            const TsCdpRecipe *recipe =
                ts_cdp_catalog_recipe_for_slot(&ui->cdp_catalog,
                                               (size_t)ui->cdp_page,
                                               (size_t)i);
            int recipe_index = ts_cdp_catalog_index_for_slot(
                &ui->cdp_catalog, (size_t)ui->cdp_page, (size_t)i);
            char label[24];
            int x = 10 + (i % 8) * 77;
            int y = 330 + (i / 8) * 25;
            if(ui->cdp_user_pins) {
                int pin=ui->cdp_page*16+i;
                const TsPortalRecipe *r=&ui->portal.library.pins[pin];
                snprintf(label,sizeof(label),"%02d %.6s",pin+1,r->process_id[0]?r->name:"EMPTY");
                button(fb,x,y,72,label,0);
                if(r->process_id[0])rect(fb,x+2,y+2,3,19,PAL_EFFECT);
                continue;
            }
            if (recipe != NULL)
                snprintf(label, sizeof(label), "%02d %.5s", i + 1,
                         recipe->display_name);
            else
                snprintf(label, sizeof(label), "%02d EMPTY", i + 1);
            button(fb, x, y, 72, label,
                   ui->transform_recipe_index == recipe_index);
            if (recipe != NULL) rect(fb, x + 2, y + 2, 3, 19, PAL_EFFECT);
        }
    } else if (ui->show_ingredients) {
        mini_button(fb, 10, 312, 48, "DSP 1", ui->dsp_page == 0);
        mini_button(fb, 62, 312, 48, "DSP 2", ui->dsp_page == 1);
        text(fb, 120, 318,
             ui->dsp_page == 0 ?
             "PROCESS  LEFT APPLY  MIDDLE EDIT     4 TOGGLES PAGE" :
             "PRIMITIVES  LEFT APPLY  MIDDLE EDIT  4 TOGGLES PAGE",
             ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(184, 180, 184)), 1);
        for (int i = 0; i < TS_RECIPE_SLOT_COUNT; ++i) {
            const TsDspRecipe *slot =
                ts_dsp_factory_recipe_for_slot((size_t)ui->dsp_page, (size_t)i);
            char label[24];
            int x = 10 + (i % 8) * 77;
            int y = 330 + (i / 8) * 25;
            snprintf(label, sizeof(label), "%02d %.7s", i + 1,
                     slot != NULL ? slot->display_name : "EMPTY");
            button(fb, x, y, 72, label,
                   ui->transform_dsp_slot ==
                   ui->dsp_page * TS_DSP_BANK_SLOT_COUNT + i);
            if (slot != NULL)
                rect(fb, x + 2, y + 2, 3, 19,
                     ui->dsp_page == 0 ? PAL_INSTRUMENT : PAL_EFFECT);
        }
    } else {
        char quick_label[16];
        snprintf(quick_label,sizeof(quick_label),"CAP %s",ui->config.quick_capture_source==TS_RECORD_SOURCE_OUTPUT?"OUT":
            ui->config.quick_capture_source==TS_RECORD_SOURCE_DRY?"DRY":ui->config.quick_capture_source==TS_RECORD_SOURCE_EXT?"EXT":"FM");
        const char *capture_label = ui->external_record_bank ?
                                    (ui->capture_state == TS_CAPTURE_RECORDING ? "STOP REC" :
                                     ui->capture_state == TS_CAPTURE_ARMED_WAITING_FOR_TRIGGER ?
                                     "REC ARMED" : "REC ARM") :
                                    (ui->capture_state == TS_CAPTURE_RECORDING ? "STOP" :
                                     ui->capture_state == TS_CAPTURE_ARMED_WAITING_FOR_TRIGGER ?
                                     "ARMED" : quick_label);
        char page_hint[112];
        const char *bank_hint =
            ui->capture_state == TS_CAPTURE_ARMED_WAITING_FOR_TRIGGER ?
            "CLICK OCCUPIED SOURCE  TARGET STAYS ARMED" :
            ui->capture_state == TS_CAPTURE_RECORDING ?
            "PERFORMING  CLICK STOP TO KEEP EARLY" :
            ui->fx_page == TS_FX_EDIT ?
            "PASTE REPLACES RANGE  NO RANGE PASTES IN PLACE  FIT STRETCHES" :
            ui->fx_page == TS_FX_FAMILY && instrument->has_selection ?
            "CREATE FRESH STAMP  VARY ANSWERS SCULPTED SELECTION" :
            ui->fx_page == TS_FX_FAMILY ?
            "CREATE FRESH SOURCE  ALT+CREATE SPECTRAL PADS" :
            ui->play_on_select ? "CLICK LAUNCH  CLICK AGAIN RELEASE" : "CLICK SELECTS FOR EDITING";
        if (ui->external_record_bank)
            bank_hint = ui->capture_state == TS_CAPTURE_ARMED_WAITING_FOR_TRIGGER ?
                        "REC BANK ARMED  MAKE SOUND  THRESHOLD STARTS TAPE" :
                        ui->capture_state == TS_CAPTURE_RECORDING ?
                        "REC BANK RECORDING INPUT  STOP KEEPS TAKE" :
                        instrument->family_trajectory ?
                        "REC BANK  CHAIN ON  TAKES ADVANCE AND REARM" :
                        "REC BANK  SELECT EMPTY TILE  REC ARM  SHIFT+1";
        else {
            snprintf(page_hint, sizeof(page_hint), "SAMPLE %d/%d  %.11s",
                     ui->sample_page + 1,
                     ui->sample_page_count > 0 ? ui->sample_page_count : 1,
                     bank_hint);
            bank_hint = page_hint;
        }
        text(fb, 11, 318, bank_hint,
             ui->external_record_bank ? PAL_VOLUME : ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(184, 180, 184)), 1);
        if (ui->external_record_bank) {
            mini_button(fb, 320, 313, 75,
                        ui->record_source == TS_RECORD_SOURCE_SYNTH ? "SRC FM" :
                        ui->record_source == TS_RECORD_SOURCE_OUTPUT ? "SRC OUT" :
                        ui->record_source == TS_RECORD_SOURCE_DRY ? "SRC DRY" : "SRC EXT",
                        ui->record_source == TS_RECORD_SOURCE_SYNTH);
            mini_button(fb, 400, 313, 56, "KEEP", 0);
            if (ui->record_source == TS_RECORD_SOURCE_EXT)
                mini_button(fb, 461, 313, 70,
                            ui->monitor_enabled ? "MON ON" : "MONITOR",
                            ui->monitor_enabled);
        } else {
            int capture_channels = ui->capture_state != TS_CAPTURE_IDLE ?
                                   ui->capture_channels :
                                   ui->config.quick_capture_channels;
            mini_button(fb, 154, 313, 78, "FADE ALL",
                        ui->tile_launcher_mask != 0u);
            mini_button(fb,250,313,94,"PLAY ON SEL",ui->play_on_select);
            mini_button(fb, 350, 313, 28,
                        capture_channels == 2 ? "S" : "M",
                        capture_channels == 2);
            mini_button(fb, 382, 313, 74, "OVERDUB", ui->capture_overdub);
            mini_button(fb, 461, 313, 70, "+ PAGE", 0);
        }
        mini_button(fb, 536, 313, 94, capture_label,
                    ui->capture_state != TS_CAPTURE_IDLE);
        for (int i = 0; i < TS_BANK_SLOT_COUNT; ++i) {
            const TsBankSlot *slot = &instrument->bank[i];
            char label[24];
            int x = 10 + (i % 8) * 77;
            int y = 330 + (i / 8) * 25;
            if (slot->occupied)
                snprintf(label, sizeof(label), "%02d %.7s", sample_tile_number(ui,i), slot->sample.name);
            else
                snprintf(label, sizeof(label), "%02d ---", sample_tile_number(ui,i));
            button(fb, x, y, 72, label, slot->occupied);
            if (slot->occupied && slot->has_loop)
                rect(fb, x + 66, y + 4, 3, 15, PAL_TUNING);
            if (i == ui->bank_view_slot) rect(fb, x + 4, y + 4, 64, 2, PAL_EFFECT);
            if (i == ui->capture_source_slot) {
                rect(fb, x + 4, y + 4, 3, 15, PAL_NOTE);
                text(fb, x + 10, y + 8, "SRC", PAL_NOTE, 1);
            }
            if (i == ui->capture_destination_slot) {
                uint32_t record_color = ts_theme_color(active_palette(),render_group,TS_COLOR_RECORD,ui->text_cursor_visible ? PAL_VOLUME : PAL_EFFECT);
                rect(fb, x - 2, y - 2, 76, 3, record_color);
                rect(fb, x - 2, y + 22, 76, 3, record_color);
                rect(fb, x - 2, y - 2, 3, 27, record_color);
                rect(fb, x + 71, y - 2, 3, 27, record_color);
            }
            if ((ui->tile_launcher_mask & (uint16_t)(1u << i)) != 0u) {
                rect(fb, x + 4, y + 18, 64, 2, PAL_VOLUME);
                rect(fb, x + 4, y + 4, 2, 16, PAL_VOLUME);
            }
            if(ui->quick_capture_active && ui->sample_page==ui->quick_capture_page && i==ui->quick_capture_slot)
                text(fb,x+24,y+8,"REC",PAL_VOLUME,1);
            if(ui->captured_tile_until_ms && ui->sample_page==ui->captured_tile_page && i==ui->captured_tile_slot)
                rect(fb,x+4,y+20,64,2,PAL_VOLUME);
            ts_ui_draw_tile_state_borders(
                fb, i, i == instrument->selected_slot,
                (ui->sister_source_mask & (uint16_t)(1u << i)) != 0u,
                active_palette());
        }
    }
    rect(fb, 0, 386, TS_UI_WIDTH, 14, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(10, 10, 10)));
    {
        char status_line[83],output_info[24],diagnostic[48],filename[36];
        const char *name=ui->project_path;
        for(const char *c=name;*c;++c)if(*c=='/' || *c=='\\')name=c+1;
        if(!*name)name="Untitled";
        int available=35-(ui->project_modified?1:0);
        if(strlen(name)>(size_t)available)snprintf(filename,sizeof(filename),"%.*s...%s",available-3,name,ui->project_modified?"*":"");
        else snprintf(filename,sizeof(filename),"%s%s",name,ui->project_modified?"*":"");
        master_output_diagnostic(output_info,sizeof(output_info),&ui->master_output);
        snprintf(diagnostic,sizeof(diagnostic),"UNDO %02d/%02d  %s",instrument->undo_count,TS_HISTORY_DEPTH,output_info);
        int diagnostic_x=402-(int)strlen(diagnostic)*6;
        int status_chars=(diagnostic_x-108)/6;
        snprintf(status_line,sizeof(status_line),"%.*s",status_chars,ui->performance_tooltip[0]?ui->performance_tooltip:ui->status);
        text(fb,100,389,status_line,PAL_MOUSE,1);
        text(fb,diagnostic_x,389,diagnostic,ui->master_output.limiter_gain_reduction_db>.05f?PAL_VOLUME:PAL_EFFECT,1);
        text(fb,418,389,filename,ui->project_modified?PAL_VOLUME:PAL_NOTE,1);
        cpu_readout_render(fb,ui,386);
    }

    if (ui->exit_confirm_open && ui->exit_for_new) {
        frame(fb, 88, 118, 464, 150, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(36, 33, 37)), PAL_MOUSE);
        text(fb, 104, 134, "START A NEW PROJECT?", PAL_NOTE, 1);
        text(fb, 104, 156, "CLEARS TILES, TRACKS, MOSAIC, ROUTING AND EFFECTS", PAL_VOLUME, 1);
        text(fb, 104, 173, ui->exit_has_unsaved ?
             "UNSAVED CHANGES WILL BE LOST. SAVE BEFORE CLEARING?" :
             "SAVE A COPY BEFORE CLEARING?", PAL_NOTE, 1);
        button(fb, 104, 199, 132, "SAVE & NEW", ui->exit_choice == 0);
        button(fb, 244, 199, 140, "DISCARD & NEW", ui->exit_choice == 1);
        button(fb, 392, 199, 144, "CANCEL", ui->exit_choice == 2);
        text(fb, 104, 244, "TAB/ARROWS CHOOSE  ENTER CONFIRMS  ESC CANCELS", PAL_NOTE, 1);
    } else if (ui->exit_confirm_open) {
        frame(fb, 154, 128, 332, 130, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(36, 33, 37)), PAL_MOUSE);
        text(fb, 172, 143, "EXIT TAPESISTER?", PAL_NOTE, 1);
        text(fb, 172, 164,
             ui->exit_has_unsaved ? "UNSAVED CHANGES WILL BE LOST" : "CLOSE TAPESISTER",
             ui->exit_has_unsaved ? PAL_VOLUME : ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(190, 185, 190)), 1);
        if (ui->exit_has_unsaved) {
            button(fb, 172, 188, 88, "SAVE", ui->exit_choice == 0);
            button(fb, 266, 188, 88, "EXIT", ui->exit_choice == 1);
            button(fb, 360, 188, 108, "CANCEL", ui->exit_choice == 2);
        } else {
            button(fb, 172, 188, 136, "EXIT", ui->exit_choice == 0);
            button(fb, 324, 188, 144, "CANCEL", ui->exit_choice == 1);
        }
        text(fb, 172, 230, "TAB/ARROWS CHOOSE  ENTER CONFIRMS  ESC CANCELS",
             ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(190, 185, 190)), 1);
    } else if (ui->project_overwrite_confirm_open) {
        project_overwrite_render(fb,ui);
    } else if (ui->overdub_confirm_open) {
        char target[80];
        frame(fb, 146, 122, 348, 132, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(36, 33, 37)), PAL_MOUSE);
        text(fb, 166, 137, "OVERDUB TARGET?", PAL_NOTE, 1);
        snprintf(target, sizeof(target),
                 "MIX A NEW PERFORMANCE INTO TILE %02d",
                 ui->overdub_confirm_slot + 1);
        text(fb, 166, 158, target, PAL_EFFECT, 1);
        text(fb, 166, 176, "THIS IS ONE UNDO/REDO OPERATION", PAL_VOLUME, 1);
        button(fb, 166, 200, 136, "OVERDUB", 1);
        button(fb, 318, 200, 156, "CANCEL", 0);
        text(fb, 166, 238, "ENTER/Y CONFIRM   ESC/N CANCEL", ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(190, 185, 190)), 1);
    } else if (ui->fm_open)
        fm_render(fb, ui, instrument);
    else if (ui->transform_open)
        transform_render(fb, ui, instrument);
    else if (ui->drone_open)
        drone_render(fb, ui);
    else if (ui->exchange_dialog != TS_UI_EXCHANGE_NONE) {
        char count[80];
        frame(fb, 110, 54, 420, 140, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(36, 33, 37)), PAL_MOUSE);
        if (ui->exchange_dialog == TS_UI_EXCHANGE_SEND) {
            text(fb, 128, 68, "SEND TAPESISTER BANK TO TAPEHEAD", PAL_NOTE, 1);
            snprintf(count, sizeof(count), "%d TILES  %d SAMPLE PAGE%s",
                     ui->exchange_item_count,
                     ui->sample_page_count > 0 ? ui->sample_page_count : 1,
                     ui->sample_page_count == 1 ? "" : "S");
            text(fb, 128, 88, count, PAL_EFFECT, 1);
            button(fb, 126, 112, 120, "PAGE -> ONE", 0);
            button(fb, 254, 112, 120, "PAGE -> SPLIT", 0);
            button(fb, 382, 112, 132, "ALL PAGES",
                   ui->sample_page_count > 1 && !ui->external_record_bank);
            text(fb, 128, 140,
                 "ALL PAGES MAPS EACH PAGE TO ONE TAPEHEAD INSTRUMENT",
                 PAL_INSTRUMENT, 1);
            button(fb, 128, 158, 112, "CHECK INBOX", 0);
            button(fb, 250, 158, 140, "NEW INSTANCE",
                   ui->exchange_force_new_instance);
            button(fb, 400, 158, 112, "CANCEL", 0);
        } else {
            text(fb, 128, 68, "TAPEHEAD TRANSFER FOUND", PAL_NOTE, 1);
            snprintf(count, sizeof(count), "%d SAMPLES -> TILES 01-16",
                     ui->exchange_item_count);
            text(fb, 128, 88, count, PAL_EFFECT, 1);
            text(fb, 128, 106,
                 ui->exchange_layout == TS_EXCHANGE_LAYOUT_SEPARATE_INSTRUMENTS ?
                 "SOURCE: SEPARATE FT2 INSTRUMENTS" :
                 "SOURCE: SAMPLES FROM ONE FT2 INSTRUMENT",
                 PAL_INSTRUMENT, 1);
            text(fb, 128, 124,
                 "IMPORT REPLACES THE CURRENT TAPESISTER BANK", PAL_VOLUME, 1);
            text(fb, 128, 140, ui->exchange_name, PAL_EFFECT, 1);
            button(fb, 184, 158, 132, "IMPORT", 0);
            button(fb, 330, 158, 126, "LATER", 0);
        }
    }
    else if (ui->import_preview_open)
        import_preview_render(fb, ui);
    else if (ui->load_selection_choice_open) {
        char source[58];
        snprintf(source, sizeof(source), "%.52s", ui->load_selection_name);
        frame(fb, 126, 78, 388, 108, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(36, 33, 37)), PAL_MOUSE);
        text(fb, 146, 91, "LOAD WAV INTO SELECTION?", PAL_NOTE, 1);
        text(fb, 146, 108, source, PAL_EFFECT, 1);
        button(fb, 146, 132, 96, "PASTE", 0);
        button(fb, 272, 132, 96, "FIT", 1);
        button(fb, 398, 132, 96, "CANCEL", 0);
        text(fb, 146, 164, "P/ENTER EXACT   F FITS RANGE   ESC CANCEL", ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(190, 185, 190)), 1);
    } else if (ui->palette_open)
        palette_render(fb, ui);
    else if (ui->config_open)
        config_render(fb, ui);
    else if (ui->browser.mode != TS_BROWSER_CLOSED)
        browser_render(fb, &ui->browser, ui->text_cursor_visible, ui->file_busy,
                       ui->import_preview_available);
    else if (ui->renaming_bank_slot >= 0) {
        size_t length = strlen(ui->bank_rename);
        size_t cursor = ui->bank_rename_cursor > length ? length : ui->bank_rename_cursor;
        size_t first = length > 62 ? length - 62 : 0;
        char shown[63];
        char title[40];
        if (cursor < first) first = cursor;
        if (cursor > first + 62) first = cursor - 62;
        snprintf(shown, sizeof(shown), "%.62s", ui->bank_rename + first);
        frame(fb, 104, 306, 432, 76, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(36, 33, 37)), PAL_MOUSE);
        snprintf(title, sizeof(title), "RENAME SOUND %02d", sample_tile_number(ui,ui->renaming_bank_slot));
        text(fb, 116, 316, title, PAL_NOTE, 1);
        rect(fb, 116, 332, 408, 23, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(8, 8, 8)));
        text_case(fb, 122, 340, shown, PAL_MOUSE, 1);
        if (ui->text_cursor_visible)
            rect(fb, 122 + (int)(cursor - first) * 6, 338, 2, 11, PAL_MOUSE);
        text(fb, 116, 365, "ENTER ACCEPTS   ESC CANCELS", ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(190, 185, 190)), 1);
    } else if (ui->renaming_recipe_slot >= 0) {
        size_t length = strlen(ui->recipe_rename);
        size_t cursor = ui->recipe_rename_cursor > length ? length :
                        ui->recipe_rename_cursor;
        char title[40];
        frame(fb, 160, 306, 320, 76, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(36, 33, 37)), PAL_MOUSE);
        snprintf(title, sizeof(title), "RENAME RECIPE %02d", ui->renaming_recipe_slot + 1);
        text(fb, 172, 316, title, PAL_NOTE, 1);
        rect(fb, 172, 332, 296, 23, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(8, 8, 8)));
        text_case(fb, 178, 340, ui->recipe_rename, PAL_MOUSE, 1);
        if (ui->text_cursor_visible)
            rect(fb, 178 + (int)cursor * 6, 338, 2, 11, PAL_MOUSE);
        text(fb, 172, 365, "ENTER ACCEPTS   ESC CANCELS", ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(190, 185, 190)), 1);
    } else if (ui->export_choice_open) {
        frame(fb, 154, 135, 332, 112, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(36, 33, 37)), PAL_MOUSE);
        text(fb, 172, 150, "EXPORT WHAT?", PAL_NOTE, 1);
        button(fb, 172, 176, 136, "SELECTED WAV", 0);
        button(fb, 324, 176, 144, "COLLECTION", 0);
        text(fb, 172, 218, "C SELECTED  F FULL COLLECTION   ESC CANCEL", ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(190, 185, 190)), 1);
    }

    keyboard_sequence_panel(fb, ui);
    if (ui->capture_state == TS_CAPTURE_RECORDING && (!ui->quick_capture_active || ui->text_cursor_visible)) {
        size_t capacity = ui->capture_capacity_frames;
        size_t recorded = ui->capture_recorded_frames;
        int progress = capacity > 0u ?
                       (int)((double)recorded * TS_UI_WIDTH / (double)capacity) : 0;
        if (progress < 0) progress = 0;
        if (progress > TS_UI_WIDTH) progress = TS_UI_WIDTH;
        rect(fb, 0, 0, TS_UI_WIDTH, 3, PAL_VOLUME);
        rect(fb, 0, TS_UI_HEIGHT - 3, TS_UI_WIDTH, 3, PAL_VOLUME);
        rect(fb, 0, 0, 3, TS_UI_HEIGHT, PAL_VOLUME);
        rect(fb, TS_UI_WIDTH - 3, 0, 3, TS_UI_HEIGHT, PAL_VOLUME);
        rect(fb, 0, 32, TS_UI_WIDTH, 4, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(30, 8, 8)));
        rect(fb, 0, 32, progress, 4, PAL_VOLUME);
    }
    if (ui->overlay[0] != '\0') {
        if (strcmp(ui->overlay, "SAVING") == 0) {
            frame(fb, 210, 146, 220, 84, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(12, 12, 12)), PAL_VOLUME);
            text(fb, 272, 181, "SAVING", PAL_VOLUME, 2);
        } else {
            int scale = strlen(ui->overlay) <= 46u ? 2 : 1;
            int width = (int)strlen(ui->overlay) * 6 * scale;
            int x = (TS_UI_WIDTH - width) / 2;
            frame(fb, 24, 126, 592, 76, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(12, 12, 12)), PAL_VOLUME);
            if (x < 34) x = 34;
            text(fb, x, 153, ui->overlay, PAL_VOLUME, scale);
        }
    }
    if (ui->file_busy) {
        char busy[64];
        int dots = ui->file_busy_phase % 4 + 1;
        if (strcmp(ui->file_busy_label, "SAVING") == 0) {
            project_saving_render(fb,ui);
            return;
        }
        snprintf(busy, sizeof(busy), "%s%.*s",
                 ui->file_busy_label[0] != '\0' ? ui->file_busy_label : "WORKING",
                 dots, "....");
        frame(fb, 154, 142, 332, 94, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(12, 12, 12)), PAL_VOLUME);
        if (!strcmp(ui->file_busy_label,"DECODING") && ui->import_percent>0) {
            if (ui->import_percent>=100) snprintf(busy,sizeof(busy),"BUILDING WAVEFORM");
            else snprintf(busy,sizeof(busy),"DECODING %d%%",ui->import_percent);
            rect(fb,174,188,290,6,PAL_EFFECT);
            rect(fb,174,188,290*ui->import_percent/100,6,PAL_VOLUME);
        }
        text(fb, 174, 158, busy, PAL_VOLUME, 2);
        text(fb, 174, 207,
             strcmp(ui->file_busy_label, "DECODING") == 0 ?
             "ESC OR CANCEL STOPS DECODING" :
             "PLEASE WAIT - FILE OPERATION IN PROGRESS",
             ts_theme_color(active_palette(), render_group, TS_COLOR_DIM, RGB(190, 185, 190)), 1);
    }
    if (!ui->exit_confirm_open && !ui->project_overwrite_confirm_open && !ui->file_busy &&
        ui->browser.mode==TS_BROWSER_CLOSED) master_eq_render(fb,ui);
    router_render(fb,ui);
    main_midi_learn_overlay(fb, ui);
}

/* This is drawn after every main-window panel, including Portal and browser,
   so a long recording cannot become invisible when changing workspaces. */
void ts_ui_render_file_recording(TsFramebuffer *fb, const TsUiState *ui)
{
    if(!fb || !ui)return;
    render_palette=&ui->palette;
    uint32_t recording=ts_theme_legacy(&ui->palette,TS_THEME_TRANSPORT,TS_COLOR_RECORD,TS_PALETTE_PATTERN_VOLUME);
    if(ui->quick_capture_active) {
        uint64_t seconds=ui->input_sample_rate?ui->capture_recorded_frames/ui->input_sample_rate:0;
        char label[88];
        snprintf(label,sizeof(label),"CAP %02d:%02d  %02llu:%02llu:%02llu  PLAYBACK CONTINUES",
            ui->quick_capture_page+1,ui->quick_capture_slot+1,(unsigned long long)(seconds/3600),
            (unsigned long long)(seconds/60%60),(unsigned long long)(seconds%60));
        if(ui->text_cursor_visible) {
            rect(fb,0,0,640,2,recording);rect(fb,0,398,640,2,recording);
            rect(fb,0,0,2,400,recording);rect(fb,638,0,2,400,recording);
        }
        if(ui->tracker_open && ui->tracker_embedded_frame)return;
        rect(fb,3,382,634,15,ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(12,12,12)));text(fb,104,387,label,recording,1);
        mini_button(fb,544,382,86,"STOP TILE",ui->text_cursor_visible);
        if(!ui->tracker_open && !ui->portal.open)cpu_readout_render(fb,ui,386);return;
    }
    if(ui->tracker_open && ui->tracker_embedded_frame) {
        /* Keep the full pattern grid visible. The embedded panel owns its
           button/timer, while this shared border survives pattern-only view. */
        if((ui->file_record_state==TS_PERFORMANCE_FILE_RECORDING ||
            ui->file_record_state==TS_PERFORMANCE_FILE_STOPPING) && ui->text_cursor_visible) {
            rect(fb,0,0,640,2,recording);rect(fb,0,398,640,2,recording);
            rect(fb,0,0,2,400,recording);rect(fb,638,0,2,400,recording);
        }
        return;
    }
    if(ui->tracker_open && ui->tracker_expanded)return;
    if(ui->file_record_state!=TS_PERFORMANCE_FILE_RECORDING &&
       ui->file_record_state!=TS_PERFORMANCE_FILE_STOPPING) {
        if(ui->fm_open && !ui->mosaic_editing && !ui->external_record_bank) {
            const char *source=ui->config.quick_capture_source==TS_RECORD_SOURCE_OUTPUT?"OUT":
                ui->config.quick_capture_source==TS_RECORD_SOURCE_DRY?"DRY":
                ui->config.quick_capture_source==TS_RECORD_SOURCE_EXT?"EXT":"FM";
            char label[16];snprintf(label,sizeof(label),"CAP %s",source);
            mini_button(fb,456,382,80,label,0);
        }
        mini_button(fb,544,382,86,"REC FILE",0);
        return;
    }
    uint32_t color=recording;
    uint64_t seconds=ui->file_record_rate?ui->file_record_frames/ui->file_record_rate:0;
    char label[88];
    snprintf(label,sizeof(label),"FILE %s  %02llu:%02llu:%02llu  CTRL+SHIFT+F STOP",
             ui->file_record_state==TS_PERFORMANCE_FILE_STOPPING?"FINISHING":"RECORDING",
             (unsigned long long)(seconds/3600),
             (unsigned long long)(seconds/60%60),(unsigned long long)(seconds%60));
    rect(fb,0,0,640,3,color);rect(fb,0,397,640,3,color);
    rect(fb,0,0,3,400,color);rect(fb,637,0,3,400,color);
    rect(fb,3,32,634,3,ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(30,8,8)));
    int pulse=(int)((ui->file_record_frames/1024u)%620u);
    rect(fb,3+pulse,32,14,3,color);
    rect(fb,3,382,634,15,ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(12,12,12)));
    text(fb,104,387,label,color,1);
    mini_button(fb,544,382,86,ui->file_record_state==TS_PERFORMANCE_FILE_STOPPING?"WAIT":"STOP FILE",
                ui->text_cursor_visible);
    if(!ui->tracker_open && !ui->portal.open)cpu_readout_render(fb,ui,386);
}

int ts_ui_write_ppm(const TsFramebuffer *fb, const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    fprintf(f, "P6\n%d %d\n255\n", TS_UI_WIDTH, TS_UI_HEIGHT);
    for (int i = 0; i < TS_UI_WIDTH * TS_UI_HEIGHT; ++i) {
        unsigned char rgb[3] = {
            (unsigned char)(fb->pixels[i] >> 16),
            (unsigned char)(fb->pixels[i] >> 8),
            (unsigned char)fb->pixels[i]
        };
        fwrite(rgb, 1, 3, f);
    }
    return fclose(f) == 0;
}

int ts_ui_key_from_point(int x, int y)
{
    return ts_ui_key_from_point_for_base(x, y, TS_KEYBOARD_BASE_NOTE);
}

int ts_ui_key_from_point_for_base(int x, int y, int keyboard_base_note)
{
    TsKeyboardLayout layout;
    int index;
    if (x < TS_KEYBOARD_X || x >= TS_KEYBOARD_RIGHT ||
        y < TS_KEYBOARD_Y ||
        y >= TS_KEYBOARD_Y + TS_KEYBOARD_WHITE_HEIGHT)
        return -1;
    keyboard_layout(keyboard_base_note, &layout);
    if (y < TS_KEYBOARD_Y + TS_KEYBOARD_BLACK_HEIGHT) {
        for (int i = 0; i < layout.black_count; ++i) {
            int left = layout.black_left[i];
            if (x >= left && x < left + TS_KEYBOARD_BLACK_WIDTH)
                return keyboard_base_note + layout.black_notes[i] <= 127 ? layout.black_notes[i] : -1;
        }
    }
    index = (x - TS_KEYBOARD_X) / layout.white_width;
    return index >= 0 && index < layout.white_count &&
           keyboard_base_note + layout.white_notes[index] <= 127 ? layout.white_notes[index] : -1;
}

size_t ts_ui_right_drag_playhead_frame(size_t anchor, size_t pointer,
                                       size_t selection_first,
                                       size_t selection_last,
                                       size_t sample_frames)
{
    size_t frame = pointer >= anchor ? selection_first : selection_last;
    if (sample_frames == 0) return 0;
    if (frame >= sample_frames) frame = sample_frames - 1u;
    return frame;
}

int ts_ui_bank_slot_from_point(int x, int y)
{
    int column;
    int row;
    if (x < 10 || x >= 626 || y < 330 || y >= 379) return -1;
    column = (x - 10) / 77;
    row = (y - 330) / 25;
    if (column < 0 || column >= 8 || row < 0 || row >= 2) return -1;
    if ((x - 10) % 77 >= 72 || (y - 330) % 25 >= 24) return -1;
    return row * 8 + column;
}

int ts_ui_midi_target_from_point(const TsUiState *ui, int x, int y,
                                 char *target, size_t target_size)
{
    int slot;
    TsUiSlider slider;
    int result;
    if (ui == NULL || target == NULL || target_size == 0u) return 0;
    target[0] = '\0';
    if(ui->router_open)return router_midi_target(ui,x,y,target,target_size);
    if(ui->master_eq_open)return ts_ui_master_eq_midi_target(ui,x,y,target,target_size);
    if(ui->mosaic_open) {
        const char *live_command=ts_ui_mosaic_live_command_at(ui,x,y);
        if(live_command) {
            snprintf(target,target_size,"mosaic.live.%s",live_command);return 1;
        }
        if(ts_ui_mosaic_live_contains(ui,x,y))return 0;
        if(ts_ui_foreground_panel_open(ui) || ui->file_busy)return 0;
        if(!ui->mosaic_live_open && ui->mosaic)for(int i=TS_MOSAIC_EVENTS;i-->0;) {
            const TsMosaicEvent *e=&ui->mosaic->events[i];if(!e->id || !e->live)continue;
            double left=151+(e->x-ui->mosaic_xscroll)*ui->mosaic_hscale;
            double top=66+(e->start-ui->mosaic_scroll)*ui->mosaic_scale;
            if(x>=151 && x<ts_ui_mosaic_canvas_right(ui) && y>=66 && y<TS_MOSAIC_CANVAS_BOTTOM &&
               x>=left && x<left+e->width*ui->mosaic_hscale && y>=top && y<top+e->duration*ui->mosaic_scale) {
                snprintf(target,target_size,"mosaic.live.%llu.toggle",(unsigned long long)e->id);return 1;
            }
        }
        if(y>=TS_MOSAIC_MARKER_Y && y<TS_MOSAIC_MARKER_Y+16 &&
           x>=TS_MOSAIC_MARKER_X && x<TS_MOSAIC_MARKER_X+TS_MOSAIC_MARKERS*TS_MOSAIC_MARKER_STEP &&
           (x-TS_MOSAIC_MARKER_X)%TS_MOSAIC_MARKER_STEP<30)
            result=snprintf(target,target_size,"mosaic.marker.%02d.trigger",(x-TS_MOSAIC_MARKER_X)/TS_MOSAIC_MARKER_STEP+1);
        else if(x>=64 && x<108 && y>=TS_MOSAIC_MARKER_Y && y<TS_MOSAIC_MARKER_Y+16)
            result=snprintf(target,target_size,"mosaic.marker_loop");
        else if(ts_ui_master_output_contains(x,y))result=snprintf(target,target_size,"main.master_output");
        else return 0;
        return result>0 && (size_t)result<target_size;
    }
    if(ui->tracker_open) {
        if(ui->tracker_expanded || !ts_ui_master_output_contains(x,y))return 0;
        result=snprintf(target,target_size,"main.master_output");
        return result>0 && (size_t)result<target_size;
    }
    slot = !ui->show_keyboard && !ui->show_recipes && !ui->show_ingredients ?
           ts_ui_bank_slot_from_point(x, y) : -1;
    if (slot >= 0) {
        result = snprintf(target, target_size, "tile.%02d.launch", slot + 1);
        return result > 0 && (size_t)result < target_size;
    }
    slider = ts_ui_slider_from_point(ui, x, y);
    if (slider == TS_UI_SLIDER_MASTER_OUTPUT)
        result = snprintf(target, target_size, "main.master_output");
    else if (slider == TS_UI_SLIDER_TILE_FADE)
        result = snprintf(target, target_size, "main.tile_fade");
    else return 0;
    return result > 0 && (size_t)result < target_size;
}

int ts_ui_recipe_slot_from_point(int x, int y)
{
    return ts_ui_bank_slot_from_point(x, y);
}

int ts_ui_cdp_slot_from_point(int x, int y)
{
    return ts_ui_bank_slot_from_point(x, y);
}

int ts_ui_cdp_page_from_point(int x, int y)
{
    if (y < 312 || y >= 326) return -1;
    if (x >= 10 && x < 58) return 0;
    if (x >= 62 && x < 110) return 1;
    return -1;
}

int ts_ui_dsp_page_from_point(int x, int y)
{
    return ts_ui_cdp_page_from_point(x, y);
}

TsUiBankAction ts_ui_bank_action(int right_button, unsigned modifiers)
{
    unsigned relevant = modifiers & (TS_UI_BANK_MOD_SHIFT |
                                     TS_UI_BANK_MOD_CTRL |
                                     TS_UI_BANK_MOD_ALT);
    if (right_button)
        return relevant == TS_UI_BANK_MOD_SHIFT ? TS_UI_BANK_ACTION_CLEAR :
               relevant == 0 ? TS_UI_BANK_ACTION_ROUTING : TS_UI_BANK_ACTION_INVALID;
    if (relevant == 0) return TS_UI_BANK_ACTION_AUDITION;
    if (relevant == TS_UI_BANK_MOD_SHIFT) return TS_UI_BANK_ACTION_CAPTURE_CURRENT;
    if (relevant == TS_UI_BANK_MOD_ALT) return TS_UI_BANK_ACTION_CAPTURE_LOOP;
    if (relevant == TS_UI_BANK_MOD_CTRL) return TS_UI_BANK_ACTION_CAPTURE_SELECTION;
    if (relevant == (TS_UI_BANK_MOD_CTRL | TS_UI_BANK_MOD_SHIFT))
        return TS_UI_BANK_ACTION_CLONE;
    if (relevant == (TS_UI_BANK_MOD_CTRL | TS_UI_BANK_MOD_ALT))
        return TS_UI_BANK_ACTION_TOGGLE_LOCK;
    return TS_UI_BANK_ACTION_INVALID;
}

int ts_ui_execute_bank_action(TsInstrument *instrument, int slot,
                              TsUiBankAction action,
                              char *error, size_t error_size)
{
    if (instrument == NULL || slot < 0 || slot >= TS_BANK_SLOT_COUNT) {
        if (error != NULL && error_size > 0)
            snprintf(error, error_size, "Invalid bank slot");
        return 0;
    }
    if (action == TS_UI_BANK_ACTION_CAPTURE_CURRENT)
        return ts_instrument_bank_capture(instrument, slot,
                                          TS_BANK_CAPTURE_CURRENT,
                                          error, error_size);
    if (action == TS_UI_BANK_ACTION_CAPTURE_LOOP)
        return ts_instrument_bank_capture(instrument, slot,
                                          TS_BANK_CAPTURE_LOOP,
                                          error, error_size);
    if (action == TS_UI_BANK_ACTION_CAPTURE_SELECTION)
        return ts_instrument_bank_capture(instrument, slot,
                                          TS_BANK_CAPTURE_SELECTION,
                                          error, error_size);
    if (action == TS_UI_BANK_ACTION_CLONE)
        return ts_instrument_copy_selected(instrument, slot, error, error_size);
    if (action == TS_UI_BANK_ACTION_CLEAR)
        return ts_instrument_bank_clear(instrument, slot, error, error_size);
    if (action == TS_UI_BANK_ACTION_TOGGLE_LOCK)
        return ts_instrument_bank_toggle_locked(instrument, slot, error, error_size);
    if (action == TS_UI_BANK_ACTION_AUDITION) {
        /* Current loop/selection edits are live in the editor. Reloading the
           same slot here would discard them before the tile launcher reads it. */
        if (slot == instrument->selected_slot && instrument->bank[slot].occupied)
            return ts_instrument_sync_selected(instrument, error, error_size);
        return ts_instrument_select_bank(instrument, slot, error, error_size);
    }
    if (action == TS_UI_BANK_ACTION_ROUTING) {
        if (!instrument->bank[slot].occupied) {
            if (error != NULL && error_size > 0)
                snprintf(error, error_size, "Bank slot is empty");
            return 0;
        }
        if (error != NULL && error_size > 0) error[0] = '\0';
        return 1;
    }
    if (error != NULL && error_size > 0)
        snprintf(error, error_size, "Unsupported bank command");
    return 0;
}

int ts_ui_tape_action(int right_button, unsigned modifiers, TsPostEditKind *kind)
{
    unsigned relevant = modifiers & (TS_UI_BANK_MOD_SHIFT |
                                     TS_UI_BANK_MOD_CTRL |
                                     TS_UI_BANK_MOD_ALT);
    if (kind == NULL ||
        (relevant != TS_UI_BANK_MOD_SHIFT && relevant != TS_UI_BANK_MOD_CTRL))
        return 0;
    if (relevant == TS_UI_BANK_MOD_SHIFT)
        *kind = right_button ? TS_POST_COPY_OVERWRITE : TS_POST_COPY_MIX;
    else
        *kind = right_button ? TS_POST_MOVE_OVERWRITE : TS_POST_MOVE_MIX;
    return 1;
}

static float sister_clamp(float value)
{
    if (!isfinite(value)) return 0.0f;
    if (value < -1.0f) return -1.0f;
    if (value > 1.0f) return 1.0f;
    return value;
}

static void sister_wave_column(const TsSisterWaveSnapshot *wave, int px, int width,
                                int channel, float *low, float *high)
{
    size_t first=(size_t)px*TS_SISTER_WAVE_BIN_COUNT/width;
    size_t last=(size_t)(px+1)*TS_SISTER_WAVE_BIN_COUNT/width;
    if(last<=first)last=first+1;
    *low=1;*high=-1;
    for(size_t i=first;i<last;++i) {
        const TsSisterWaveBin *s=&wave->bins[i];
        float lo=channel==0?s->left_minimum:channel==1?s->right_minimum:0.5f*(s->left_minimum+s->right_minimum);
        float hi=channel==0?s->left_maximum:channel==1?s->right_maximum:0.5f*(s->left_maximum+s->right_maximum);
        if(lo<*low)*low=lo;if(hi>*high)*high=hi;
    }
}

static void sister_wave_lane(TsFramebuffer *fb,
                             const TsSisterWaveSnapshot *wave,
                             int x, int y, int width, int height,
                             int slot, int channel, uint32_t color)
{
    int middle=y+height/2;
    rect(fb,x,middle,width,1,ts_theme_color(active_palette(), render_group, TS_COLOR_EDGE, RGB(55,52,57)));
    TsUiWaveformDetail *d=detail_region(slot,x,y,width,height);
    if(d) {
        detail_background(d,fb);
        for(int px=0;px<d->width;++px) {
            float lo,hi;sister_wave_column(wave,px,d->width,channel,&lo,&hi);
            detail_line(d,px,detail_y(d,lo,0,0,3),px,detail_y(d,hi,0,0,3),color);
        }
        d->valid=1;
    }
    for(int px=0;px<width;++px) {
        float low,high;sister_wave_column(wave,px,width,channel,&low,&high);
        int y0=middle-(int)lrintf(sister_clamp(high)*(height/2-3));
        int y1=middle-(int)lrintf(sister_clamp(low)*(height/2-3));
        if(y0>y1){int swap=y0;y0=y1;y1=swap;}
        rect(fb,x+px,y0,1,y1-y0+1,color);
    }
    detail_capture_slot(fb,slot);
}

static void sister_marker(TsFramebuffer *fb, float normalized,
                          int x, int width, int y, int height,
                          uint32_t color, int shape, int pixel_offset)
{
    int marker_x;
    if (!isfinite(normalized)) return;
    if (normalized < 0.0f) normalized = 0.0f;
    if (normalized > 1.0f) normalized = 1.0f;
    marker_x = x + (int)lrintf(normalized * (float)(width - 1)) +
               pixel_offset;
    if (marker_x < x) marker_x = x;
    if (marker_x >= x + width) marker_x = x + width - 1;
    rect(fb, marker_x, y, 2, height, color);
    if (shape == 0) rect(fb, marker_x - 2, y, 6, 4, color);
    else if (shape == 1) rect(fb, marker_x - 3, y + height - 4, 8, 4, color);
    else {
        rect(fb, marker_x - 3, y, 8, 2, color);
        rect(fb, marker_x - 1, y + 2, 4, 2, color);
    }
}

static void sister_head_markers(TsFramebuffer *fb,
                                const float normalized[TS_SISTER_HEAD_COUNT],
                                int x, int width, int y, int height)
{
    const uint32_t colors[TS_SISTER_HEAD_COUNT] = {
        PAL_NOTE, PAL_EFFECT, PAL_TUNING
    };
    static const int shapes[TS_SISTER_HEAD_COUNT] = {1, 2, 0};
    int position[TS_SISTER_HEAD_COUNT];
    int offset[TS_SISTER_HEAD_COUNT] = {0, 0, 0};
    for (size_t i = 0u; i < TS_SISTER_HEAD_COUNT; ++i) {
        float value = isfinite(normalized[i]) ? normalized[i] : 0.0f;
        if (value < 0.0f) value = 0.0f;
        if (value > 1.0f) value = 1.0f;
        position[i] = (int)lrintf(value * (float)(width - 1));
    }
    /* Free-running heads legitimately cross. When two markers occupy the same
       display column, separate only their rendering by two pixels so one
       color cannot overwrite another and masquerade as a head-identity jump.
       The published audio positions remain exact and unchanged. */
    if (abs(position[0] - position[1]) <= 1 &&
        abs(position[1] - position[2]) <= 1 &&
        abs(position[0] - position[2]) <= 1) {
        offset[0] = -3;
        offset[1] = 0;
        offset[2] = 3;
    } else if (abs(position[0] - position[1]) <= 1) {
        offset[0] = -2;
        offset[1] = 2;
    }
    if (offset[0] == 0 && offset[1] == 0 && offset[2] == 0 &&
        abs(position[1] - position[2]) <= 1) {
        if (offset[1] == 0) offset[1] = -2;
        offset[2] = 2;
    }
    if (offset[0] == 0 && offset[1] == 0 && offset[2] == 0 &&
        abs(position[0] - position[2]) <= 1) {
        if (offset[0] == 0) offset[0] = -2;
        if (offset[2] == 0) offset[2] = 2;
    }
    for (size_t i = 0u; i < TS_SISTER_HEAD_COUNT; ++i)
        sister_marker(fb, normalized[i], x, width, y, height,
                      colors[i], shapes[i], offset[i]);
}

static uint32_t sister_dim_color(uint32_t color)
{
    unsigned red = (color >> 16) & 0xffu;
    unsigned green = (color >> 8) & 0xffu;
    unsigned blue = color & 0xffu;
    return RGB(12u + red * 2u / 5u,
               12u + green * 2u / 5u,
               12u + blue * 2u / 5u);
}

static void sister_parameter_state(TsFramebuffer *fb, int x, int y, int width,
                                   const char *label, float amount,
                                   uint32_t color, int locked)
{
    char value[32];
    if (!isfinite(amount)) amount = 0.0f;
    if (amount < 0.0f) amount = 0.0f;
    if (amount > 1.0f) amount = 1.0f;
    if (locked) color = sister_dim_color(color);
    rect(fb, x, y, width, 18, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(24, 23, 25)));
    rect(fb, x + 1, y + 14, (int)lrintf((width - 2) * amount), 3, color);
    snprintf(value, sizeof(value), "%s %02d", label, (int)lrintf(amount * 99.0f));
    text(fb, x + 3, y + 3, value, color, 1);
}

static void sister_percent_parameter_state(TsFramebuffer *fb, int x, int y,
                                           int width, const char *label,
                                           float amount, int maximum_percent,
                                           uint32_t color, int locked)
{
    char value[32];
    if (!isfinite(amount)) amount = 0.0f;
    if (amount < 0.0f) amount = 0.0f;
    if (amount > 1.0f) amount = 1.0f;
    if (locked) color = sister_dim_color(color);
    rect(fb, x, y, width, 18, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(24, 23, 25)));
    rect(fb, x + 1, y + 14, (int)lrintf((width - 2) * amount), 3, color);
    snprintf(value, sizeof(value), "%s %03d", label,
             (int)lrintf(amount * (float)maximum_percent));
    text(fb, x + 3, y + 3, value, color, 1);
}

static void sister_db_parameter_state(TsFramebuffer *fb, int x, int y,
                                      int width, const char *label,
                                      float decibels, uint32_t color,
                                      int locked)
{
    char value[32];
    float amount;
    if (!isfinite(decibels)) decibels = 0.0f;
    if (decibels < -12.0f) decibels = -12.0f;
    if (decibels > 12.0f) decibels = 12.0f;
    amount = (decibels + 12.0f) / 24.0f;
    if (locked) color = sister_dim_color(color);
    rect(fb, x, y, width, 18, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(24, 23, 25)));
    rect(fb, x + 1, y + 14, (int)lrintf((width - 2) * amount), 3, color);
    snprintf(value, sizeof(value), "%s %+.0fDB", label, decibels);
    text(fb, x + 3, y + 3, value, color, 1);
}

static void sister_value_parameter_state(TsFramebuffer *fb, int x, int y,
                                         int width, const char *value,
                                         float amount, uint32_t color,
                                         int locked)
{
    amount = sister_clamp(amount);
    if (locked) color = sister_dim_color(color);
    rect(fb, x, y, width, 18, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(24, 23, 25)));
    rect(fb, x + 1, y + 14, (int)lrintf((width - 2) * amount), 3, color);
    text(fb, x + 3, y + 3, value, color, 1);
}

static void sister_vertical_mixer(TsFramebuffer *fb, int x, int y,
                                  const TsSisterUiModel *model)
{
    static const char *const labels[6] = {"T", "F", "E", "A", "H", "X"};
    const float amounts[6] = {
        model->parameters.tiles_gain / 4.0f,
        model->parameters.fm_gain / 4.0f,
        model->parameters.external_gain / 4.0f,
        model->parameters.preview_gain / 4.0f,
        model->parameters.tapehead_gain / 4.0f,
        model->parameters.fx_return_gain / 2.0f
    };
    const uint32_t colors[6] = {
        PAL_NOTE, PAL_EFFECT, PAL_WAVE_RIGHT, PAL_MOUSE, PAL_VOLUME,
        PAL_INSTRUMENT
    };
    const int parameters[6] = {
        TS_SISTER_UI_PARAM_TILES_GAIN, TS_SISTER_UI_PARAM_FM_GAIN,
        TS_SISTER_UI_PARAM_EXT_GAIN, TS_SISTER_UI_PARAM_PREVIEW_GAIN,
        TS_SISTER_UI_PARAM_TAPEHEAD_GAIN,
        TS_SISTER_UI_PARAM_FX_RETURN_GAIN
    };
    const int track_y = y + 22;
    const int track_height = 84;
    rect(fb, x, y, 104, 110, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(24, 23, 25)));
    text(fb, x + 37, y + 3, "MIXER", PAL_MOUSE, 1);
    for (int control = 0; control < 6; ++control) {
        if(model->matrix_routing && control<5) {
            if(!control){text(fb,x+8,y+48,"LEVELS",PAL_MOUSE,1);text(fb,x+8,y+65,"IN F9",PAL_MOUSE,1);}
            continue;
        }
        float amount = amounts[control];
        int lane_x = x + 3 + control * 16;
        int handle_y;
        int unity_y;
        int locked = ts_sister_ui_parameter_locked(model, parameters[control]);
        uint32_t color = locked ? sister_dim_color(colors[control]) :
                                 colors[control];
        if (!isfinite(amount)) amount = 0.0f;
        if (amount < 0.0f) amount = 0.0f;
        if (amount > 1.0f) amount = 1.0f;
        text(fb, lane_x + 4, y + 12, labels[control], color, 1);
        rect(fb, lane_x + 5, track_y, 4, track_height, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(7, 7, 8)));
        unity_y = track_y + (int)lrintf(
            (track_height - 1) * (control == 5 ? 0.5f : 0.75f));
        rect(fb, lane_x + 2, unity_y, 10, 1, PAL_BUTTON);
        handle_y = track_y + (int)lrintf(
            (track_height - 1) * (1.0f - amount));
        rect(fb, lane_x + 1, handle_y - 1, 12, 3, color);
    }
}

static void sister_fallout_time_label(char *text_value, size_t size,
                                      float milliseconds)
{
    if (milliseconds < 1000.0f)
        snprintf(text_value, size, "%.0FMS", milliseconds);
    else if (milliseconds < 10000.0f)
        snprintf(text_value, size, "%.1FS", milliseconds / 1000.0f);
    else if (milliseconds < 60000.0f)
        snprintf(text_value, size, "%.0FS", milliseconds / 1000.0f);
    else if (milliseconds < 3600000.0f)
        snprintf(text_value, size, "%.1FM", milliseconds / 60000.0f);
    else
        snprintf(text_value, size, "%.0FH", milliseconds / 3600000.0f);
}

static void sister_transition_progress(TsFramebuffer *fb, int x, int y,
                                       int width, float progress, int active,
                                       uint32_t color)
{
    progress = sister_clamp(progress);
    rect(fb, x, y, width, 4, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(24, 23, 25)));
    if (active)
        rect(fb, x, y, (int)lrintf((float)width * progress), 4, color);
    else
        rect(fb, x, y + 1, width, 1, sister_dim_color(color));
}

static float sister_meter_normalized(float amplitude)
{
    float decibels;
    if (!isfinite(amplitude) || amplitude <= 0.000001f) return 0.0f;
    decibels = 20.0f * log10f(amplitude);
    if (decibels <= -48.0f) return 0.0f;
    if (decibels >= 0.0f) return 1.0f;
    return (decibels + 48.0f) / 48.0f;
}

static void master_output_fader(TsFramebuffer *fb, float gain,
                                int x, int y)
{
    char label[16];
    int fill;
    int handle;
    int text_x;
    if (!isfinite(gain)) gain = 1.0f;
    gain = sister_clamp(gain);
    if (gain <= 0.0001f)
        snprintf(label, sizeof(label), "OUT -INF");
    else
        snprintf(label, sizeof(label), "OUT %+.0F", 20.0f * log10f(gain));
    rect(fb, x, y, 48, 22, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(24, 23, 25)));
    text_x = x + (48 - (int)strlen(label) * 6) / 2;
    text(fb, text_x, y + 2, label, PAL_MOUSE, 1);
    rect(fb, x + 4, y + 15, 40, 3, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(7, 7, 8)));
    fill = (int)lrintf(39.0f * gain);
    if (fill > 0) rect(fb, x + 4, y + 15, fill + 1, 3, PAL_INSTRUMENT);
    handle = x + 4 + fill;
    rect(fb, handle, y + 13, 2, 7, PAL_MOUSE);
}

static void master_output_meter(TsFramebuffer *fb,
                                const TsUiMasterOutputStatus *output,
                                int x, int y)
{
    static const char *const names[2] = {"L", "R"};
    const uint32_t colors[4] = {
        ts_theme_color(active_palette(), render_group, TS_COLOR_DATA4, RGB(48, 184, 88)), ts_theme_color(active_palette(), render_group, TS_COLOR_DATA4, RGB(210, 196, 46)),
        ts_theme_color(active_palette(), render_group, TS_COLOR_DATA1, RGB(236, 126, 38)), ts_theme_color(active_palette(), render_group, TS_COLOR_ERROR, RGB(226, 48, 44))
    };
    float ceiling = output->limiter_ceiling_db;
    int ceiling_x;
    if (!isfinite(ceiling)) ceiling = TS_SISTER_LIMITER_DEFAULT_CEILING_DB;
    ceiling_x = (int)lrintf(42.0f * sister_meter_normalized(
        powf(10.0f, ceiling / 20.0f)));
    if (ceiling_x < 0) ceiling_x = 0;
    if (ceiling_x > 41) ceiling_x = 41;
    for (int channel = 0; channel < 2; ++channel) {
        int lane_y = y + 1 + channel * 11;
        int width = 42;
        int fill = (int)lrintf((float)width * sister_meter_normalized(
            output->level[channel]));
        int peak = (int)lrintf((float)(width - 1) *
            sister_meter_normalized(output->peak_hold[channel]));
        static const int boundaries[4] = {32, 37, 39, 42};
        int start = 0;
        text(fb, x, lane_y - 1, names[channel], PAL_MOUSE, 1);
        rect(fb, x + 8, lane_y, width, 6, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(7, 7, 8)));
        for (int zone = 0; zone < 4; ++zone) {
            int end = fill < boundaries[zone] ? fill : boundaries[zone];
            if (end > start)
                rect(fb, x + 8 + start, lane_y + 1,
                     end - start, 4, colors[zone]);
            start = boundaries[zone];
            if (fill <= start) break;
        }
        rect(fb, x + 8 + ceiling_x, lane_y, 1, 6, PAL_BUTTON);
        if (peak > 0) rect(fb, x + 8 + peak, lane_y, 1, 6,
                           output->clip[channel] ? colors[3] :
                           PAL_MOUSE);
        if (output->clip[channel])
            rect(fb, x + 48, lane_y, 2, 6, colors[3]);
    }
}

static void master_output_diagnostic(char *label, size_t label_size,
                                     const TsUiMasterOutputStatus *output)
{
    if (label == NULL || label_size == 0u) return;
    if (output == NULL || !output->limiter_enabled)
        snprintf(label, label_size, "LIM OFF");
    else if (output->limiter_gain_reduction_db > 0.05f)
        snprintf(label, label_size, "GR-%.1F",
                 output->limiter_gain_reduction_db);
    else
        snprintf(label, label_size, "GR 0.0");
}

static TsUiMasterOutputStatus master_output_from_routing(
    const TsSisterRoutingSnapshot *routing)
{
    TsUiMasterOutputStatus output = {0};
    if (routing == NULL) return output;
    for (int channel = 0; channel < 2; ++channel) {
        output.level[channel] = routing->output_level[channel];
        output.peak_hold[channel] = routing->output_peak_hold[channel];
        output.clip[channel] = routing->output_clip[channel];
    }
    output.limiter_enabled = routing->limiter_enabled;
    output.limiter_ceiling_db = routing->limiter_ceiling_db;
    output.limiter_gain_reduction_db = routing->limiter_gain_reduction_db;
    output.gain = routing->master_output_gain;
    return output;
}

static uint32_t sister_transition_caption_color(float progress,
                                                 uint32_t background,
                                                 uint32_t foreground)
{
    unsigned strength;
    progress = sister_clamp(progress);
    strength = 30u + (unsigned)lrintf((1.0f - progress) * 70.0f);
    return blend_color(background, foreground, strength);
}

static const char *sister_fallout_transition_source_name(
    TsSisterFalloutTransitionSource source)
{
    switch (source) {
    case TS_SISTER_FALLOUT_TRANSITION_MASTER: return "FALLOUT";
    case TS_SISTER_FALLOUT_TRANSITION_DROP: return "DROP";
    case TS_SISTER_FALLOUT_TRANSITION_PAN: return "PAN";
    case TS_SISTER_FALLOUT_TRANSITION_SKIP: return "SKIP";
    case TS_SISTER_FALLOUT_TRANSITION_BIT: return "BIT";
    case TS_SISTER_FALLOUT_TRANSITION_PITCH: return "PITCH";
    default: return NULL;
    }
}

static const char *sister_fx_transition_source_name(
    TsSisterFxTransitionSource source)
{
    static const char *const slots[] = {
        "SLOT 1","SLOT 2","SLOT 3","SLOT 4","SLOT 5","SLOT 6","SLOT 7","SLOT 8","SLOT 9","SLOT 10",
        "SLOT 11","SLOT 12","SLOT 13","SLOT 14","SLOT 15","SLOT 16","SLOT 17","SLOT 18","SLOT 19","SLOT 20"};
    int slot = (int)source - TS_SISTER_FX_TRANSITION_SLOT_1;
    if (slot >= 0 && slot < TS_SISTER_FX_SLOT_COUNT) return slots[slot];
    switch (source) {
    case TS_SISTER_FX_TRANSITION_MASTER: return "MASTER FX";
    case TS_SISTER_FX_TRANSITION_REVERB: return "REVERB";
    case TS_SISTER_FX_TRANSITION_DELAY: return "DELAY";
    case TS_SISTER_FX_TRANSITION_DISTORTION: return "DISTORTION";
    case TS_SISTER_FX_TRANSITION_GRAIN: return "GRAIN";
    case TS_SISTER_FX_TRANSITION_SLOT_1: return "SLOT 1";
    case TS_SISTER_FX_TRANSITION_SLOT_2: return "SLOT 2";
    case TS_SISTER_FX_TRANSITION_SLOT_3: return "SLOT 3";
    case TS_SISTER_FX_TRANSITION_SLOT_4: return "SLOT 4";
    case TS_SISTER_FX_TRANSITION_SLOT_5: return "SLOT 5";
    default: return NULL;
    }
}

static void sister_transition_caption(char *caption, size_t size,
                                      const char *source,
                                      int target_enabled)
{
    if (caption == NULL || size == 0u) return;
    if (source == NULL) {
        caption[0] = '\0';
        return;
    }
    snprintf(caption, size, "%s %s", source,
             target_enabled ? "ON" : "OFF");
}

static void sister_fallout_lfo_panel(TsFramebuffer *fb,
                                     const TsSisterFalloutControls *controls)
{
    const int track_y = 101;
    const int track_height = 127;
    const int lane_x[4] = {551, 572, 593, 614};
    const float amount[4] = {controls->lfo_rate, controls->lfo_intensity,
                             controls->rise_length, controls->rise_intensity};
    const uint32_t color[4] = {PAL_TUNING, PAL_EFFECT, PAL_NOTE, PAL_EFFECT};
    char value[24];
    float hz = ts_sister_fallout_lfo_hz(controls->lfo_rate);
    float period = 1.0f / hz;
    float rise = ts_sister_fallout_rise_seconds(controls->rise_length);
    rect(fb, 540, 48, 90, 256, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(15, 14, 16)));
    button(fb, 548, 55, 74, "MOD", controls->lfo_targets != 0u ||
           controls->rise_targets != 0u);
    text(fb, 548, 79, "LFO", PAL_TUNING, 1);
    text(fb, 591, 79, "RISE", PAL_NOTE, 1);
    text(fb, 551, 90, "R", PAL_TUNING, 1);
    text(fb, 573, 90, "D", PAL_EFFECT, 1);
    text(fb, 594, 90, "T", PAL_NOTE, 1);
    text(fb, 615, 90, "D", PAL_EFFECT, 1);
    for (int lane = 0; lane < 4; ++lane) {
        int handle_y = track_y + (int)lrintf(
            (track_height - 1) * (1.0f - sister_clamp(amount[lane])));
        rect(fb, lane_x[lane] + 3, track_y, 4, track_height, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(7, 7, 8)));
        rect(fb, lane_x[lane] - 1, handle_y - 1, 13, 3, color[lane]);
    }
    if (period >= 3600.0f)
        snprintf(value, sizeof(value), "%.0FM", period / 60.0f);
    else if (period >= 60.0f)
        snprintf(value, sizeof(value), "%.1FM", period / 60.0f);
    else if (period >= 1.0f)
        snprintf(value, sizeof(value), "%.1FS", period);
    else
        snprintf(value, sizeof(value), "%.2FHZ", hz);
    text(fb, 544, 235, value, PAL_TUNING, 1);
    snprintf(value, sizeof(value), "%d%%",
             (int)lrintf(controls->lfo_intensity * 100.0f));
    text(fb, 568, 247, value, PAL_EFFECT, 1);
    if (rise >= 3600.0f)
        snprintf(value, sizeof(value), "%.0FH", rise / 3600.0f);
    else if (rise >= 60.0f)
        snprintf(value, sizeof(value), "%.0FM", rise / 60.0f);
    else
        snprintf(value, sizeof(value), "%.0FS", rise);
    text(fb, 590, 235, value, PAL_NOTE, 1);
    snprintf(value, sizeof(value), "%d%%",
             (int)lrintf(controls->rise_intensity * 100.0f));
    text(fb, 610, 247, value, PAL_EFFECT, 1);
    text(fb, 548, 267, ts_sister_fallout_rise_mode_name(controls->rise_mode),
         PAL_NOTE, 1);
    text(fb, 548, 278, "CLICK MOD", PAL_MOUSE, 1);
}

static void sister_fallout_lfo_dialog(TsFramebuffer *fb,
                                      const TsSisterFalloutControls *controls)
{
    static const char *const labels[13] = {
        "MIX", "FEEDBACK", "NOISE", "DROP RATE", "PAN RATE",
        "SKIP SPAN", "SKIP RATE", "BIT SAMPLE", "BIT DEPTH",
        "BIT RATE", "PITCH RATIO", "PITCH RAMP", "PITCH RATE"
    };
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
    rect(fb, 70, 52, 500, 292, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(8, 8, 9)));
    rect(fb, 70, 52, 500, 1, PAL_EFFECT);
    rect(fb, 70, 343, 500, 1, PAL_EFFECT);
    rect(fb, 70, 52, 1, 292, PAL_EFFECT);
    rect(fb, 569, 52, 1, 292, PAL_EFFECT);
    text(fb, 90, 62, "FALLOUT MODULATION", PAL_TEXT, 1);
    text(fb, 90, 79, "RISE MODE", PAL_MOUSE, 1);
    button(fb, 300, 72, 72, "SAW",
           controls->rise_mode == TS_SISTER_FALLOUT_RISE_SAW);
    button(fb, 378, 72, 88, "1-SHOT",
           controls->rise_mode == TS_SISTER_FALLOUT_RISE_ONE_SHOT);
    button(fb, 474, 72, 76, "CLOSE", 0);
    text(fb, 234, 99, "LFO", PAL_TUNING, 1);
    text(fb, 274, 99, "RISE", PAL_NOTE, 1);
    text(fb, 474, 99, "LFO", PAL_TUNING, 1);
    text(fb, 514, 99, "RISE", PAL_NOTE, 1);
    for (int target = 0; target < 13; ++target) {
        int column = target / 7;
        int row = target % 7;
        int base_x = 90 + column * 240;
        int row_y = 112 + row * 25;
        button(fb, base_x, row_y, 138, labels[target], 0);
        button(fb, base_x + 144, row_y, 34, "L",
               (controls->lfo_targets & targets[target]) != 0u);
        button(fb, base_x + 184, row_y, 34, "R",
               (controls->rise_targets & targets[target]) != 0u);
    }
    text(fb, 90, 302, "RISE MOVES CENTER / LFO OSCILLATES AROUND IT",
         PAL_MOUSE, 1);
    text(fb, 90, 316, "ALL RISE TARGETS SHARE THE MAIN RETRIGGER",
         PAL_MOUSE, 1);
}

static void sister_fallout_modulation_status(TsFramebuffer *fb,
                                             const TsSisterUiModel *model)
{
    float rise;
    float lfo;
    int rise_x;
    int rise_y;
    int lfo_x;
    char label[32];
    if (fb == NULL || model == NULL) return;
    rise = sister_clamp(model->routing.fallout_rise_phase);
    lfo = sister_clamp(model->routing.fallout_lfo_phase);

    button(fb, 10, 316, 86, "RETRIGGER", 0);
    snprintf(label, sizeof(label), model->routing.fallout_rise_complete ?
             "RISE DONE" : "RISE %d%%", (int)lrintf(rise * 100.0f));
    text(fb, 110, 316, label, PAL_NOTE, 1);
    ui_line(fb, 110, 345, 285, 319, PAL_NOTE);
    ui_line(fb, 285, 319, 285, 345, PAL_NOTE);
    if (model->routing.fallout_rise_complete) {
        rise_x = 285;
        rise_y = 345;
    } else {
        rise_x = 110 + (int)lrintf(rise * 175.0f);
        rise_y = 345 - (int)lrintf(rise * 26.0f);
    }
    ui_marker(fb, rise_x, rise_y, PAL_NOTE);

    snprintf(label, sizeof(label), "LFO %d%%",
             (int)lrintf(lfo * 100.0f));
    text(fb, 340, 316, label, PAL_TUNING, 1);
    ui_line(fb, 340, 332, 520, 332, PAL_TUNING);
    lfo_x = 340 + (int)lrintf(lfo * 180.0f);
    ui_marker(fb, lfo_x, 332, PAL_TUNING);
}

static void sister_choice_parameter_state(TsFramebuffer *fb, int x, int y,
                                          int width, const char *label,
                                          const char *choice, float amount,
                                          uint32_t color, int locked)
{
    char value[32];
    if (locked) color = sister_dim_color(color);
    if (!isfinite(amount)) amount = 0.0f;
    amount = sister_clamp(amount);
    rect(fb, x, y, width, 18, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(24, 23, 25)));
    if (amount > 0.0f)
        rect(fb, x + 1, y + 14,
             (int)lrintf((float)(width - 2) * amount), 3, color);
    snprintf(value, sizeof(value), "%s %s", label, choice);
    text(fb, x + 3, y + 3, value, color, 1);
}

static void sister_target_toggle(TsFramebuffer *fb, int x, int y, int width,
                                 const char *label, int active,
                                 uint32_t color)
{
    rect(fb, x, y, width, 18, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(24, 23, 25)));
    if (active) {
        rect(fb, x + 1, y + 1, width - 2, 2, color);
        rect(fb, x + 1, y + 14, width - 2, 3, color);
    }
    text(fb, x + 8, y + 5, label, active ? color : PAL_MOUSE, 1);
}

static void sister_compact_button(TsFramebuffer *fb, int x, int y, int width,
                                   const char *label, int active)
{
    bevel_frame(fb, x, y, width, TS_SISTER_UI_HEADER_H,
        active ? PAL_BLOCK : PAL_BUTTON,
        contrast_color(PAL_BUTTON, active_palette()->buttons_contrast, 1.5f),
        contrast_color(PAL_BUTTON, active_palette()->buttons_contrast, 0.5f));
    text(fb, x + (width - (int)strlen(label)*6)/2, y + 5, label,
        active ? PAL_BLOCK_TEXT : ts_theme_color(active_palette(), render_group,
            TS_COLOR_TEXT, RGB(245, 242, 235)), 1);
}

static uint32_t sister_spirit_hash(int x, int y)
{
    uint32_t value = (uint32_t)x * UINT32_C(0x45d9f3b) ^
                     (uint32_t)y * UINT32_C(0x119de1f3);
    value ^= value >> 16;
    value *= UINT32_C(0x7feb352d);
    value ^= value >> 15;
    return value;
}

static int sister_spirit_level(const TsSisterUiModel *model)
{
    uint32_t elapsed;
    if (model->power_visual == TS_SISTER_UI_POWER_VISUAL_ON) {
        elapsed = model->power_visual_elapsed_ms;
        if (elapsed < 100u) return 12;
        if (elapsed < 250u) return 12 + (int)((elapsed - 100u) * 80u / 150u);
        if (elapsed < 450u) return 92;
        if (elapsed < 700u) return 92 - (int)((elapsed - 450u) * 92u / 250u);
        return 0;
    }
    if (model->power_visual == TS_SISTER_UI_POWER_VISUAL_OFF) {
        elapsed = model->power_visual_elapsed_ms;
        if (elapsed < 3200u)
            return 12 + (int)((3200u - elapsed) * 50u / 3200u);
    }
    return model->routing.enabled ? 0 : 12;
}

static int sister_spirit_dust_level(const TsSisterUiModel *model)
{
    uint32_t elapsed;
    if (model->power_visual == TS_SISTER_UI_POWER_VISUAL_ON) {
        elapsed = model->power_visual_elapsed_ms;
        if (elapsed < 100u) return 30;
        if (elapsed < 250u) return 30 - (int)((elapsed - 100u) * 18u / 150u);
        if (elapsed < 450u) return 12;
        if (elapsed < 700u) return 12 - (int)((elapsed - 450u) * 12u / 250u);
        return 0;
    }
    if (model->power_visual == TS_SISTER_UI_POWER_VISUAL_OFF) {
        elapsed = model->power_visual_elapsed_ms;
        if (elapsed < 3200u)
            return 14 + (int)(elapsed * 16u / 3200u);
    }
    return model->routing.enabled ? 0 : 30;
}

static void sister_spirit_glyph(TsFramebuffer *fb, int x, int y,
                                const char *bits, uint32_t color, int scale)
{
    for (int gy = 0; gy < 7; ++gy)
        for (int gx = 0; gx < 5; ++gx)
            if (bits[gy * 5 + gx] == '1')
                rect(fb, x + gx * scale, y + gy * scale,
                     scale, scale, color);
}

static void sister_spirit_cyrillic_title(TsFramebuffer *fb, int x, int y,
                                         uint32_t color, int scale)
{
    static const char cyrillic_i[] =
        "10001100111010111001100011000110001";
    static const char cyrillic_ya[] =
        "01111100011000101111001010100110001";
    static const char cyrillic_sha[] =
        "10101101011010110101101011010111111";
    const char *const letters[] = {
        glyph('C'), glyph('E'), glyph('C'), glyph('T'), glyph('P'),
        cyrillic_i, glyph('H'), glyph('C'), glyph('K'), glyph('A'),
        cyrillic_ya, NULL, glyph('M'), glyph('A'), cyrillic_sha,
        cyrillic_i, glyph('H'), glyph('A')
    };
    for (size_t letter = 0u; letter < sizeof(letters) / sizeof(letters[0]);
         ++letter, x += 6 * scale)
        if (letters[letter] != NULL)
            sister_spirit_glyph(fb, x, y, letters[letter], color, scale);
}

static void sister_spirit_dust_render(TsFramebuffer *fb,
                                      const TsSisterUiModel *model,
                                      uint32_t background)
{
    const int canvas_x = 10;
    const int canvas_y = 40;
    const int canvas_width = 620;
    const int canvas_height = 126;
    int level = sister_spirit_dust_level(model);
    int count = 72 + level * 3;
    uint32_t phase = model->magnetic_phase & 7u;
    if (level <= 0) return;
    if (count > 192) count = 192;
    for (int particle = 0; particle < count; ++particle) {
        uint32_t hash = sister_spirit_hash(particle + 701, particle * 17 + 43);
        uint32_t second = sister_spirit_hash(particle * 29 + 113,
                                             particle + 991);
        int local_x = (int)(hash % (uint32_t)(canvas_width - 8));
        int local_y = (int)((hash >> 11) % (uint32_t)(canvas_height - 8));
        int shape = (int)((hash >> 20) % 100u);
        int intensity = level + 5 + (int)((hash >> 25) % 15u);
        int width = 1;
        int height = 1;

        /* Most grains stay near their source, while enough escape to fill the
           chassis like dispersed oxide rather than a localized bitmap. */
        if ((hash & 3u) != 0u) {
            int other_x = (int)(second % (uint32_t)(canvas_width - 8));
            int other_y = (int)((second >> 11) % (uint32_t)(canvas_height - 8));
            local_x = (local_x + other_x) / 2;
            local_y = (local_y + other_y) / 2;
        }
        if (((hash >> 8) & 7u) == phase)
            local_x += ((hash >> 16) & 1u) != 0u ? 1 : -1;
        if (shape >= 68 && shape < 88)
            width = 2;
        else if (shape >= 88 && shape < 95)
            height = 2;
        else if (shape >= 95 && shape < 99) {
            width = 2;
            height = 2;
            intensity += 8;
        } else if (shape >= 99) {
            width = 3;
            intensity += 12;
        }
        if (intensity > 62) intensity = 62;
        rect(fb, canvas_x + 4 + local_x, canvas_y + 4 + local_y,
             width, height,
             palette_blend(background, PAL_EFFECT, intensity));
    }
}

static void sister_spirit_render(TsFramebuffer *fb,
                                 const TsSisterUiModel *model)
{
    const uint32_t background = ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(7, 7, 8));
    const int origin_x = (TS_SISTER_UI_WIDTH - TS_SISTER_SPIRIT_MASK_WIDTH) / 2;
    const int origin_y = 43;
    int level = sister_spirit_level(model);
    uint32_t phase = model->magnetic_phase & 7u;
    if (level <= 0) return;
    sister_spirit_dust_render(fb, model, background);
    for (int y = 0; y < TS_SISTER_SPIRIT_MASK_HEIGHT; ++y) {
        for (int x = 0; x < TS_SISTER_SPIRIT_MASK_WIDTH; ++x) {
            size_t bit = (size_t)y * TS_SISTER_SPIRIT_MASK_WIDTH + (size_t)x;
            uint32_t hash;
            int waveform;
            int density;
            int intensity;
            int offset_x = 0;
            int width = 1;
            if ((ts_sister_spirit_mask[bit >> 3] &
                 (unsigned char)(0x80u >> (bit & 7u))) == 0u)
                continue;
            hash = sister_spirit_hash(x, y);
            waveform = y >= 52 && y <= 78;
            density = level + (waveform ? 24 : 0);
            if (density > 100) density = 100;
            if ((int)(hash % 100u) >= density) continue;
            intensity = level + (waveform ? 14 : 0);
            if (intensity > 100) intensity = 100;
            if (level <= 20 && ((hash >> 12) & 7u) == phase)
                offset_x = ((hash >> 15) & 1u) != 0u ? 1 : -1;
            if (((hash >> 17) % 13u) == 0u) width = 2;
            rect(fb, origin_x + x + offset_x, origin_y + y, width, 1,
                 palette_blend(
                     background, PAL_EFFECT, intensity));
        }
    }
    {
        uint32_t title = palette_blend(background, PAL_MOUSE, 17);
        uint32_t subtitle = palette_blend(background, PAL_MOUSE, 14);
        sister_spirit_cyrillic_title(fb, 212, 113, title, 2);
        text(fb, 236, 133, "SISTER MACHINE", title, 2);
        text(fb, 227, 153, "SIGNAL PROCESSING / TAPE SYSTEM", subtitle, 1);
    }
}

#include "ts_prism_ui.inc"
#include "ts_dark_matter_ui.inc"
#include "ts_character_filter_ui.inc"
#include "ts_meta_fx_ui.inc"

void ts_sister_ui_render(TsFramebuffer *fb, const TsSisterUiModel *model,
                         const TsPalette *palette)
{
    static const char *const tap_names[TS_SISTER_TAP_COUNT] = {
        "MIX", "H1", "H2", "H3", "TAPEHEAD"
    };
    TsWaveformDisplayMode mode;
    char line[160];
    char preset_label[20];
    TsUiMasterOutputStatus master_output;
    unsigned long long overload_display;
    if (fb == NULL || model == NULL || palette == NULL) return;
    render_palette = palette;
    render_group = model->fx_page==1?TS_THEME_PEDALBOARD:model->fx_page==2?TS_THEME_FALLOUT:model->fx_page==3?TS_THEME_PRISM:TS_THEME_SISTER;
    master_output = master_output_from_routing(&model->routing);
    clear(fb, PAL_DESKTOP);
    rect(fb, 0, 0, TS_SISTER_UI_WIDTH, 36, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(12, 12, 12)));
    sister_compact_button(fb, TS_SISTER_UI_POWER_X, TS_SISTER_UI_HEADER_Y,
        TS_SISTER_UI_POWER_W, "POWER", model->routing.enabled);
    sister_compact_button(fb, TS_SISTER_UI_MODE_X, TS_SISTER_UI_HEADER_Y,
        TS_SISTER_UI_MODE_W, model->parameters.memory_mode==TS_SISTER_MEMORY_DARK ?
        "DARK MATTER" : "TAPE", model->parameters.memory_mode==TS_SISTER_MEMORY_DARK);
    if (ts_sister_ui_parameter_locked(model,TS_DARK_PARAM_MODE))
        rect(fb,TS_SISTER_UI_MODE_X+2,TS_SISTER_UI_HEADER_Y+2,2,2,PAL_MOUSE);
    sister_compact_button(fb, 152, 8, 38, "ROLL", model->routing.rolling);
    sister_compact_button(fb, 194, 8, 38, "HOLD", model->routing.held);
    sister_compact_button(fb, 236, 8, 44, "CLEAR", model->engine.clear_state != TS_SISTER_CLEAR_IDLE);
    sister_compact_button(fb, 284, 8, 50, "MONITOR", model->routing.monitor_enabled);
    {
        float target = model->parameters.buffer_seconds;
        float current = (float)model->engine.duration_seconds;
        float amount = (target - (float)TS_SISTER_MIN_SECONDS) /
            (float)(TS_SISTER_MAX_SECONDS - TS_SISTER_MIN_SECONDS);
        int locked = ts_sister_ui_parameter_locked(
            model, TS_SISTER_UI_PARAM_BUFFER_SECONDS);
        uint32_t color = locked ? sister_dim_color(PAL_TUNING) : PAL_TUNING;
        char canvas[32];
        if (model->engine.resize_pending)
            snprintf(canvas, sizeof(canvas), "BUF %.0F>%.0F", current, target);
        else
            snprintf(canvas, sizeof(canvas), "BUFFER %.0FS", target);
        sister_choice_parameter_state(fb, 350, 8, 86, "", canvas,
            model->engine.resize_pending, PAL_TUNING, locked);
        rect(fb, 351, 23, (int)lrintf(84.0f * sister_clamp(amount)), 3,
             color);
    }
    sister_compact_button(fb, 440, 8, 50,
           model->fx_page == 0 ? "FX" :
           model->fx_page == 1 ? "FALL" :
           model->fx_page == 2 ? "PRISM" : "TAPE",
           model->fx_page != 0);
    sister_compact_button(fb, 494, 8, 30, "EQ", 0);
    master_output_fader(fb, model->routing.master_output_gain, 528, 8);
    master_output_meter(fb, &master_output, 580, 8);
    rect(fb, 576, 12, 3, 9,
         model->midi_activity ? PAL_TUNING : ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(22, 22, 22)));

    if (model->fx_page == 3) {
        uint64_t profile_prism = ts_profile_begin(TS_PROF_PRISM_UI);
        sister_prism_render(fb, model);
        ts_profile_end(TS_PROF_PRISM_UI, profile_prism);
        goto sister_footer;
    }
    if (model->fx_page == 2) {
        const TsSisterFalloutControls *f = &model->parameters.fx.fallout;
        char transition_caption[24];
        char preset_transition[24];
        char component_transition[24];
        char master_transition[24];
        sister_fallout_time_label(preset_transition, sizeof(preset_transition),
            ts_sister_fallout_transition_ms(f->transition));
        sister_fallout_time_label(component_transition,
            sizeof(component_transition),
            ts_sister_fallout_transition_ms(f->component_transition));
        sister_fallout_time_label(master_transition, sizeof(master_transition),
            ts_sister_fallout_transition_ms(f->master_transition));
        rect(fb, 10, 42, 620, 268, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(9, 9, 10)));
        button(fb, 16, 50, 86, f->enabled ? "FALLOUT ON" : "FALLOUT",
               f->enabled);
        sister_percent_parameter_state(fb, 120, 52, 165, "MIX", f->mix,
            100, PAL_EFFECT, ts_sister_ui_parameter_locked(
                model, TS_SISTER_UI_PARAM_FALLOUT_MIX));
        sister_percent_parameter_state(fb, 300, 52, 220, "FEEDBACK", f->feedback,
            120, PAL_TUNING, ts_sister_ui_parameter_locked(
                model, TS_SISTER_UI_PARAM_FALLOUT_FEEDBACK));

        button(fb, 16, 84, 76,
               ts_sister_fallout_noise_type_name(f->noise_type),
               f->noise > 0.0f);
        sister_percent_parameter_state(fb, 120, 84, 400, "NOISE", f->noise,
            100, PAL_WAVE_SUM, ts_sister_ui_parameter_locked(
                model, TS_SISTER_UI_PARAM_FALLOUT_NOISE));
        button(fb, 16, 116, 76, "DROP", f->drop_enabled);
        sister_percent_parameter_state(fb, 120, 116, 400, "RATE", f->drop_rate,
            100, PAL_VOLUME, ts_sister_ui_parameter_locked(
                model, TS_SISTER_UI_PARAM_FALLOUT_DROP_RATE));
        button(fb, 16, 150, 76, "PAN", f->pan_enabled);
        sister_percent_parameter_state(fb, 120, 150, 400, "RATE", f->pan_rate,
            100, PAL_WAVE_RIGHT, ts_sister_ui_parameter_locked(
                model, TS_SISTER_UI_PARAM_FALLOUT_PAN_RATE));
        button(fb, 16, 184, 76, "SKIP", f->skip_enabled);
        sister_percent_parameter_state(fb, 120, 184, 190, "SPAN", f->skip_span,
            100, PAL_EFFECT, ts_sister_ui_parameter_locked(
                model, TS_SISTER_UI_PARAM_FALLOUT_SKIP_SPAN));
        sister_percent_parameter_state(fb, 330, 184, 190, "RATE", f->skip_rate,
            100, PAL_EFFECT, ts_sister_ui_parameter_locked(
                model, TS_SISTER_UI_PARAM_FALLOUT_SKIP_RATE));
        button(fb, 16, 218, 76, "BIT", f->bit_enabled);
        sister_percent_parameter_state(fb, 120, 218, 125, "SAMPLE", f->bit_quality,
            100, PAL_TUNING, ts_sister_ui_parameter_locked(
                model, TS_SISTER_UI_PARAM_FALLOUT_BIT_QUALITY));
        sister_percent_parameter_state(fb, 260, 218, 125, "BITS", f->bit_resolution,
            100, PAL_TUNING, ts_sister_ui_parameter_locked(
                model, TS_SISTER_UI_PARAM_FALLOUT_BIT_RESOLUTION));
        sister_percent_parameter_state(fb, 400, 218, 120, "RATE", f->bit_rate,
            100, PAL_TUNING, ts_sister_ui_parameter_locked(
                model, TS_SISTER_UI_PARAM_FALLOUT_BIT_RATE));
        button(fb, 16, 252, 76, "PITCH", f->pitch_enabled);
        sister_percent_parameter_state(fb, 120, 252, 125, "RATIO", f->pitch,
            100, PAL_NOTE, ts_sister_ui_parameter_locked(
                model, TS_SISTER_UI_PARAM_FALLOUT_PITCH));
        sister_percent_parameter_state(fb, 260, 252, 125, "RAMP", f->pitch_ramp,
            100, PAL_NOTE, ts_sister_ui_parameter_locked(
                model, TS_SISTER_UI_PARAM_FALLOUT_PITCH_RAMP));
        sister_percent_parameter_state(fb, 400, 252, 120, "RATE", f->pitch_rate,
            100, PAL_NOTE, ts_sister_ui_parameter_locked(
                model, TS_SISTER_UI_PARAM_FALLOUT_PITCH_RATE));
        sister_choice_parameter_state(fb, 120, 284, 125, "PRESET",
            preset_transition, f->transition, PAL_NOTE,
            ts_sister_ui_parameter_locked(
                model, TS_SISTER_UI_PARAM_FALLOUT_TRANSITION));
        sister_choice_parameter_state(fb, 260, 284, 125, "PARTS",
            component_transition, f->component_transition, PAL_EFFECT,
            ts_sister_ui_parameter_locked(
                model, TS_SISTER_UI_PARAM_FALLOUT_COMPONENT_TRANSITION));
        sister_choice_parameter_state(fb, 400, 284, 120, "MASTER",
            master_transition, f->master_transition, PAL_MOUSE,
            ts_sister_ui_parameter_locked(
                model, TS_SISTER_UI_PARAM_FALLOUT_MASTER_TRANSITION));
        sister_fallout_lfo_panel(fb, f);
        if (model->routing.fallout_master_transition_active) {
            rect(fb, 548, 314, 74, 11, PAL_DESKTOP);
            sister_transition_caption(transition_caption,
                sizeof(transition_caption), "FALLOUT",
                model->routing.fallout_master_transition_target_enabled);
            text(fb, 548, 316, transition_caption,
                sister_transition_caption_color(
                    model->routing.fallout_master_transition_progress,
                    PAL_DESKTOP, PAL_MOUSE), 1);
        } else if (model->routing.fallout_component_transition_active) {
            rect(fb, 548, 314, 74, 11, PAL_DESKTOP);
            sister_transition_caption(transition_caption,
                sizeof(transition_caption),
                sister_fallout_transition_source_name(
                    model->routing.fallout_component_transition_source),
                model->routing.fallout_component_transition_target_enabled);
            text(fb, 548, 316, transition_caption,
                sister_transition_caption_color(
                    model->routing.fallout_component_transition_progress,
                    PAL_DESKTOP, PAL_EFFECT), 1);
        } else if (model->routing.fallout_preset_transition_active) {
            rect(fb, 548, 314, 74, 11, PAL_DESKTOP);
            text(fb, 548, 316, "PRESET",
                sister_transition_caption_color(
                    model->routing.fallout_preset_transition_progress,
                    PAL_DESKTOP, PAL_NOTE), 1);
        }
        sister_transition_progress(fb, 548, 326, 74,
            model->routing.fallout_master_transition_progress,
            model->routing.fallout_master_transition_active, PAL_MOUSE);
        sister_transition_progress(fb, 548, 333, 74,
            model->routing.fallout_component_transition_progress,
            model->routing.fallout_component_transition_active, PAL_EFFECT);
        sister_transition_progress(fb, 548, 340, 74,
            model->routing.fallout_preset_transition_progress,
            model->routing.fallout_preset_transition_active, PAL_NOTE);
        sister_fallout_modulation_status(fb, model);
        goto sister_footer;
    }

    if (model->fx_page == 1) {
        uint32_t header=ts_theme_color(active_palette(),render_group,TS_COLOR_BACKGROUND,RGB(12,12,12));
        rect(fb,0,0,436,36,header);
        int boards=model->board_count>0?model->board_count:1;
        uint32_t pulse=palette_blend(header,RGB(98,230,112),52+model->board_pulse*6);
        sister_compact_button(fb,10,8,26,"<",model->board_tab_first>0);
        for(int i=0;i<8 && model->board_tab_first+i<boards;++i){char name[12];
            int at=model->board_tab_first+i,x=40+i*45;snprintf(name,sizeof(name),"P%d",at+1);
            sister_compact_button(fb,x,8,43,name,at==model->board_selected);
            if(model->board_receiving&(UINT32_C(1)<<(at%32))) {
                rect(fb,x-1,7,45,1,pulse);
                rect(fb,x-1,26,45,1,pulse);
                rect(fb,x-1,8,1,18,pulse);
                rect(fb,x+43,8,1,18,pulse);
            }
        }
        sister_compact_button(fb,404,8,26,">",model->board_tab_first+8<boards);
        char effect_transition_caption[24];
        char master_transition_caption[24];
        int first = ts_sister_ui_fx_scroll(model);
        for (int visible = 0; visible < TS_SISTER_UI_FX_VISIBLE; ++visible) {
            int row = first + visible;
            if(row>=model->parameters.fx.slot_count)break;
            const TsSisterFxSlotControls *slot =
                &model->parameters.fx.slot[row];
            int top = TS_SISTER_UI_FX_TOP + visible * TS_SISTER_UI_FX_ROW_STEP;
            int fields = (slot->type == TS_SISTER_FX_GRAIN || slot->type == TS_SISTER_FX_TRANSIENT || slot->type >= TS_SISTER_FX_FILTER) ? 5 : 4;
            int field_width = fields == 5 ? 70 : 88;
            int field_step = fields == 5 ? 74 : 92;
            uint32_t color = slot->type == TS_SISTER_FX_REVERB ?
                ts_theme_color(palette, TS_THEME_PEDALBOARD, TS_COLOR_DATA6, palette->colors[TS_PALETTE_STEREO_WAVE_RIGHT]) : slot->type == TS_SISTER_FX_DELAY ?
                PAL_EFFECT : slot->type == TS_SISTER_FX_DISTORTION ?
                PAL_VOLUME : slot->type == TS_SISTER_FX_TRANSIENT ? PAL_TUNING : PAL_NOTE;
            char number[8];
            const char *description = slot->type == TS_SISTER_FX_REVERB ?
                "TAIL-SAFE SPACE" : slot->type == TS_SISTER_FX_DELAY ?
                "4-HEAD TAPE" : slot->type == TS_SISTER_FX_DISTORTION ?
                "RAT / 2X" : slot->type == TS_SISTER_FX_GRAIN ?
                "24 VOICES" : slot->type == TS_SISTER_FX_TRANSIENT ?
                "STEREO ENVELOPE" : slot->type==TS_SISTER_FX_DISPERSION?"8 ALL-PASS STAGES":slot->type==TS_SISTER_FX_RESONATOR?"6 TUNED COMBS":slot->type==TS_SISTER_FX_AUTOPAN?"STEREO MOTION":slot->type==TS_SISTER_FX_EQ?"FIVE BANDS":"NO PROCESSOR";
            rect(fb, 10, top, 610, TS_SISTER_UI_FX_ROW_H, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(10, 10, 11)));
            snprintf(number, sizeof(number), "%d", row + 1);
            button(fb, 16, top + 2, 40, number, slot->enabled);
            button(fb, 60, top + 2, 90,
                   ts_sister_fx_type_name(slot->type),
                   slot->type != TS_SISTER_FX_EMPTY);
            if (slot->type != TS_SISTER_FX_EMPTY) {
                int parameter = TS_SISTER_UI_SLOT_PARAMETER(row, 0);
                sister_db_parameter_state(fb, 156, top + 4, field_width,
                    "GAIN", slot->gain_db, color,
                    ts_sister_ui_parameter_locked(model, parameter));
                if(slot->type==TS_SISTER_FX_SUNVOX) {
                    for(int k=0;k<3;++k){TsSunVoxParameter p;char label[24];float value=ts_sunvox_normalized(&slot->sunvox,k);
                        if(ts_sunvox_parameter(&slot->sunvox,k,&p))snprintf(label,sizeof(label),"%.6s %.0F",p.name,value*100);
                        else snprintf(label,sizeof(label),"--");
                        sister_value_parameter_state(fb,156+field_step*(k+1),top+4,field_width,label,value,color,ts_sister_ui_parameter_locked(model,parameter+k+1));}
                    sister_percent_parameter_state(fb,156+field_step*4,top+4,field_width,"MIX",slot->mix,100,color,ts_sister_ui_parameter_locked(model,parameter+4));
                } else if(slot->type==TS_SISTER_FX_EQ || slot->type==TS_SISTER_FX_FERRITE) {
                    text(fb,244,top+10,slot->type==TS_SISTER_FX_EQ?"FIVE-BAND PARAMETRIC EQ":slot->ferrite.mode?"FERRITE EXPERIMENTAL":"FERRITE OG",color,1);
                    sister_percent_parameter_state(fb,156+field_step*4,top+4,field_width,"MIX",slot->mix,100,color,ts_sister_ui_parameter_locked(model,parameter+4));
                } else if(slot->type==TS_SISTER_FX_AUTOPAN) {
                    for(int k=0;k<3;++k){float v=k==0?slot->parameter_a:k==1?slot->parameter_b:slot->parameter_c;char label[48];
                        if(k==0)snprintf(label,sizeof(label),"HZ %.2F",.01f*powf(10000,v));else snprintf(label,sizeof(label),k==1?"DEP %.0F%%":"PAN %+.0F",k==1?v*100:(v*2-1)*100);
                        sister_value_parameter_state(fb,156+field_step*(k+1),top+4,field_width,label,v,color,ts_sister_ui_parameter_locked(model,parameter+k+1));}
                    sister_percent_parameter_state(fb,156+field_step*4,top+4,field_width,"MIX",slot->mix,100,color,ts_sister_ui_parameter_locked(model,parameter+4));
                } else if(slot->type==TS_SISTER_FX_FILTER) {
                    const TsCharacterFilterControls *c=&slot->filter;
                    int focus=c->value[TS_CF_ROUTE]>=.75f && c->value[TS_CF_FOCUS]>=.5f?8:0;
                    const int ids[3]={TS_CF_L_CUT+focus,TS_CF_L_RES+focus,TS_CF_L_DRIVE+focus};
                    for(int k=0;k<3;++k){char s[32];float v=c->value[ids[k]];
                        if(k==0){float hz=ts_character_filter_cutoff(v);if(hz>=1000)snprintf(s,sizeof(s),"CUT %.1FK",hz/1000);else snprintf(s,sizeof(s),"CUT %.0F",hz);}
                        else if(k==1)snprintf(s,sizeof(s),"RES %.0F%%",100*v);else snprintf(s,sizeof(s),"DRV +%.1F",24*v);
                        sister_value_parameter_state(fb,156+field_step*(k+1),top+4,field_width,s,c->value[ids[k]],PAL_WAVE_RIGHT,
                            ts_sister_ui_parameter_locked(model,parameter+k+1) || (c->locks&(1u<<ids[k])));}
                    sister_percent_parameter_state(fb,156+field_step*4,top+4,field_width,"MIX",slot->mix,100,PAL_WAVE_RIGHT,ts_sister_ui_parameter_locked(model,parameter+4));
                } else if (slot->type == TS_SISTER_FX_DISPERSION || slot->type == TS_SISTER_FX_RESONATOR) {
                    const char *names[2][3]={{"FREQ","Q","SPREAD"},{"ROOT","DECAY","DAMP"}};
                    for(int k=0;k<3;++k){float value=k==0?slot->parameter_a:k==1?slot->parameter_b:slot->parameter_c;char label[24];
                        if(slot->type==TS_SISTER_FX_RESONATOR && !k)snprintf(label,sizeof(label),"NOTE %.1F",ts_resonator_note(value));
                        else snprintf(label,sizeof(label),"%s %.0F%%",names[slot->type==TS_SISTER_FX_RESONATOR][k],value*100);
                        sister_value_parameter_state(fb,156+field_step*(k+1),top+4,field_width,label,value,color,ts_sister_ui_parameter_locked(model,parameter+k+1));}
                    sister_percent_parameter_state(fb,156+field_step*4,top+4,field_width,"MIX",slot->mix,100,color,ts_sister_ui_parameter_locked(model,parameter+4));
                } else if (slot->type == TS_SISTER_FX_TRANSIENT) {
                    char label[24];
                    snprintf(label,sizeof(label),"ATK %+.1f",(slot->parameter_a-.5f)*30*(1+slot->transient_power));
                    sister_value_parameter_state(fb,156+field_step,top+4,field_width,
                        label,slot->parameter_a,color,ts_sister_ui_parameter_locked(model,parameter+1));
                    snprintf(label,sizeof(label),"SUS %+.1f",(slot->parameter_b-.5f)*48*(1+slot->transient_power));
                    sister_value_parameter_state(fb,156+field_step*2,top+4,field_width,
                        label,slot->parameter_b,color,ts_sister_ui_parameter_locked(model,parameter+2));
                    snprintf(label,sizeof(label),"RESP %.2fX",.25f*powf(16,slot->parameter_c));
                    sister_value_parameter_state(fb,156+field_step*3,top+4,field_width,
                        label,slot->parameter_c,color,ts_sister_ui_parameter_locked(model,parameter+3));
                    sister_percent_parameter_state(fb,156+field_step*4,top+4,field_width,
                        "MIX",slot->mix,100,color,ts_sister_ui_parameter_locked(model,parameter+4));
                } else if (slot->type == TS_SISTER_FX_GRAIN) {
                    char a[20], b[20], c[20];
                    snprintf(a, sizeof(a), "SIZE %.0f",
                        ts_sister_grain_size_ms(slot->parameter_a));
                    snprintf(b, sizeof(b), "DENS %.1f",
                        ts_sister_grain_density_hz(slot->parameter_b));
                    snprintf(c, sizeof(c), "PITCH %+.1f",
                        ts_sister_grain_pitch_semitones(slot->parameter_c));
                    sister_value_parameter_state(fb, 156 + field_step,
                        top + 4, field_width, a, slot->parameter_a, color,
                        ts_sister_ui_parameter_locked(model, parameter + 1));
                    sister_value_parameter_state(fb, 156 + field_step * 2,
                        top + 4, field_width, b, slot->parameter_b, color,
                        ts_sister_ui_parameter_locked(model, parameter + 2));
                    sister_value_parameter_state(fb, 156 + field_step * 3,
                        top + 4, field_width, c, slot->parameter_c, color,
                        ts_sister_ui_parameter_locked(model, parameter + 3));
                    sister_percent_parameter_state(fb, 156 + field_step * 4,
                        top + 4, field_width, "MIX", slot->mix, 100, color,
                        ts_sister_ui_parameter_locked(model, parameter + 4));
                } else {
                    const char *a = slot->type == TS_SISTER_FX_REVERB ?
                        "SIZE" : slot->type == TS_SISTER_FX_DELAY ?
                        "TIME" : "DRIVE";
                    const char *b = slot->type == TS_SISTER_FX_REVERB ?
                        "DECAY" : slot->type == TS_SISTER_FX_DELAY ?
                        "FEED" : "TONE";
                    sister_percent_parameter_state(fb, 156 + field_step,
                        top + 4, field_width, a, slot->parameter_a, 100, color,
                        ts_sister_ui_parameter_locked(model, parameter + 1));
                    sister_percent_parameter_state(fb, 156 + field_step * 2,
                        top + 4, field_width, b, slot->parameter_b, 100, color,
                        ts_sister_ui_parameter_locked(model, parameter + 2));
                    sister_percent_parameter_state(fb, 156 + field_step * 3,
                        top + 4, field_width, "MIX", slot->mix, 100, color,
                        ts_sister_ui_parameter_locked(model, parameter + 4));
                }
            }
            if(model->board_selected)text(fb,60,top+31,"SERIAL / CANVAS INPUT",PAL_MOUSE,1);
            else {
            sister_target_toggle(fb, 60, top + 26, 46, "PRE",
                slot->placement & TS_SISTER_FX_PLACE_PRE, PAL_WAVE_LEFT);
            sister_target_toggle(fb, 112, top + 26, 46, "H1",
                slot->placement & TS_SISTER_FX_PLACE_H1, PAL_NOTE);
            sister_target_toggle(fb, 164, top + 26, 46, "H2",
                slot->placement & TS_SISTER_FX_PLACE_H2, PAL_EFFECT);
            sister_target_toggle(fb, 216, top + 26, 46, "H3",
                slot->placement & TS_SISTER_FX_PLACE_H3, PAL_TUNING);
            sister_target_toggle(fb, 268, top + 26, 46, "POST",
                slot->placement & TS_SISTER_FX_PLACE_POST, PAL_WAVE_RIGHT);
            }
            if(slot->type==TS_SISTER_FX_TRANSIENT) {
                char power[16];snprintf(power,sizeof(power),"PWR %uX",1u+slot->transient_power);
                button(fb,320,top+26,66,power,slot->transient_power!=0);
            } else if(slot->type==TS_SISTER_FX_EQ || slot->type==TS_SISTER_FX_FERRITE) {
                sister_compact_button(fb,330,top+26,80,slot->type==TS_SISTER_FX_EQ?"EDIT EQ":"EDIT FERRITE",1);
            } else if(slot->type==TS_SISTER_FX_AUTOPAN) {
                sister_compact_button(fb,330,top+26,80,"EDIT PAN",0);
            } else if(slot->type==TS_SISTER_FX_SUNVOX) {
                sister_compact_button(fb,330,top+26,80,"EDIT SUNVOX",0);
                char name[30];snprintf(name,sizeof(name),"%.29s",ts_sunvox_name(&slot->sunvox));text(fb,420,top+31,name,PAL_WAVE_RIGHT,1);
            } else if(slot->type==TS_SISTER_FX_FILTER) {
                sister_compact_button(fb,330,top+26,80,"EDIT FILTER",0);
                char s[32];ts_character_filter_label(&slot->filter,TS_CF_ROUTE,s,sizeof(s));text(fb,420,top+31,s,PAL_WAVE_RIGHT,1);
            } else text(fb, 330, top + 31, description, PAL_MOUSE, 1);
            if(slot->type==TS_SISTER_FX_GRAIN || slot->type==TS_SISTER_FX_TRANSIENT) {
                const TsGrainStates *bank=slot->type==TS_SISTER_FX_TRANSIENT?&slot->transient_states:&slot->grain_states;
                for(int state=0;state<TS_GRAIN_STATES;++state) {
                    int active=bank->selected==state+1,stored=(bank->captured&(1u<<state))!=0;
                    uint32_t fill=stored?RGB(48,88,65):RGB(70,68,75);
                    if(active && stored)fill=RGB(74,193,108);
                    if(active && bank->editing)fill=RGB(67,135,222);
                    if(active && ts_grain_state_changed(slot))fill=RGB(229,165,58);
                    int left=392+state*22;
                    rect(fb,left,top+26,18,18,active?PAL_TEXT:PAL_DESKTOP);
                    rect(fb,left+2,top+28,14,14,fill);
                    if(stored && !active)rect(fb,left+7,top+33,4,4,RGB(110,190,140));
                    if(slot->type==TS_SISTER_FX_TRANSIENT) {
                        char digit[2]={(char)('1'+state),0};text(fb,left+6,top+31,digit,PAL_TEXT,1);
                    }
                }
                char glide[24];snprintf(glide,sizeof(glide),"GLIDE %.1FS",bank->seconds);
                text(fb,510,top+28,glide,PAL_MOUSE,1);
                rect(fb,508,top+40,112,3,PAL_DESKTOP);
                rect(fb,508,top+40,(int)(112*log1pf(bank->seconds*10)/logf(6001.f)),3,PAL_NOTE);
            }
            button(fb,596,top+4,24,"X",0);
            if (row > 0) button(fb, 542, top + 4, 24, "UP", 0);
            if (row + 1 < model->parameters.fx.slot_count) button(fb, 568, top + 4, 24, "DN", 0);
        }
        {
            int thumb_y, thumb_h;
            ts_sister_ui_fx_thumb(model, &thumb_y, &thumb_h);
            rect(fb, TS_SISTER_UI_FX_SCROLL_X, TS_SISTER_UI_FX_SCROLL_TOP,
                 TS_SISTER_UI_FX_SCROLL_W, TS_SISTER_UI_FX_SCROLL_H, PAL_DESKTOP);
            rect(fb, TS_SISTER_UI_FX_SCROLL_X+2, thumb_y,
                 TS_SISTER_UI_FX_SCROLL_W-4, thumb_h, PAL_MOUSE);
            button(fb, TS_SISTER_UI_FX_SCROLL_X, TS_SISTER_UI_FX_TOP, TS_SISTER_UI_FX_SCROLL_W, "^", first>0);
            button(fb, TS_SISTER_UI_FX_SCROLL_X, TS_SISTER_UI_FX_SCROLL_BOTTOM, TS_SISTER_UI_FX_SCROLL_W, "v",
                   first+TS_SISTER_UI_FX_VISIBLE < model->parameters.fx.slot_count);
            button(fb,10,332,28,"-",model->parameters.fx.slot_count>TS_SISTER_FX_SLOT_MIN);
            char count[8]; snprintf(count,sizeof(count),"%d",model->fx_add_count>0?model->fx_add_count:1);
            text(fb,46,337,count,PAL_MOUSE,1);
            button(fb,74,332,28,"+",model->parameters.fx.slot_count<TS_SISTER_FX_SLOT_COUNT);
        }
        {
            char effect_transition[24];
            char master_transition[24];
            sister_fallout_time_label(effect_transition,
                sizeof(effect_transition),
                ts_sister_fx_transition_ms(model->parameters.fx.transition));
            sister_fallout_time_label(master_transition,
                sizeof(master_transition), ts_sister_fx_transition_ms(
                    model->parameters.fx.master_transition));
            sister_choice_parameter_state(fb, TS_SISTER_UI_FX_EFFECT_X, TS_SISTER_UI_FX_CLOCK_Y, TS_SISTER_UI_FX_CLOCK_W,
                "EFFECT TRANSITION", effect_transition,
                model->parameters.fx.transition, PAL_EFFECT,
                ts_sister_ui_parameter_locked(
                    model, TS_SISTER_UI_PARAM_FX_TRANSITION));
            button(fb, 10, TS_SISTER_UI_FX_CLOCK_Y, 92,
                   model->parameters.fx.enabled ? "MASTER FX ON" : "MASTER FX",
                   model->parameters.fx.enabled);
            sister_choice_parameter_state(fb, TS_SISTER_UI_FX_MASTER_X, TS_SISTER_UI_FX_CLOCK_Y, TS_SISTER_UI_FX_CLOCK_W,
                "MASTER TRANSITION", master_transition,
                model->parameters.fx.master_transition, PAL_MOUSE,
                ts_sister_ui_parameter_locked(
                    model, TS_SISTER_UI_PARAM_MASTER_FX_TRANSITION));
        }
        if(model->board_selected)text(fb,114,337,"PATCH FEEDBACK IN FX CANVAS",PAL_MOUSE,1);
        else {
        sister_percent_parameter_state(fb, 110, 332, 300, "FX FEEDBACK",
            model->parameters.fx.master_feedback, 100, PAL_TUNING,
            ts_sister_ui_parameter_locked(
                model, TS_SISTER_UI_PARAM_MASTER_FX_FEEDBACK));
        text(fb, 420, 337, "0-135%", PAL_MOUSE, 1);
        }
        if (model->routing.fx_transition_active) {
            if (model->routing.fx_transition_topology)
                snprintf(effect_transition_caption,
                    sizeof(effect_transition_caption), "%s MORPH",
                    sister_fx_transition_source_name(
                        model->routing.fx_transition_source));
            else
                sister_transition_caption(effect_transition_caption,
                    sizeof(effect_transition_caption),
                    sister_fx_transition_source_name(
                        model->routing.fx_transition_source),
                    model->routing.fx_transition_target_enabled);
            text(fb, TS_SISTER_UI_FX_EFFECT_X, 314, effect_transition_caption,
                sister_transition_caption_color(
                    model->routing.fx_transition_progress,
                    PAL_DESKTOP, PAL_EFFECT), 1);
        }
        sister_transition_progress(fb, TS_SISTER_UI_FX_EFFECT_X, TS_SISTER_UI_FX_PROGRESS_Y, TS_SISTER_UI_FX_CLOCK_W,
            model->routing.fx_transition_progress,
            model->routing.fx_transition_active, PAL_EFFECT);
        if (model->routing.fx_master_transition_active) {
            sister_transition_caption(master_transition_caption,
                sizeof(master_transition_caption), "MASTER FX",
                model->routing.fx_master_transition_target_enabled);
            text(fb, TS_SISTER_UI_FX_MASTER_X, 314, master_transition_caption,
                sister_transition_caption_color(
                    model->routing.fx_master_transition_progress,
                    PAL_DESKTOP, PAL_MOUSE), 1);
        }
        sister_transition_progress(fb, TS_SISTER_UI_FX_MASTER_X, TS_SISTER_UI_FX_PROGRESS_Y, TS_SISTER_UI_FX_CLOCK_W,
            model->routing.fx_master_transition_progress,
            model->routing.fx_master_transition_active, PAL_MOUSE);
        button(fb, TS_SISTER_UI_FX_REC_X, TS_SISTER_UI_FX_REC_Y,
            TS_SISTER_UI_FX_REC_W,
            model->file_capture_state == TS_PERFORMANCE_FILE_STOPPING ? "FILE WAIT" :
            model->file_capture_state == TS_PERFORMANCE_FILE_RECORDING ? "STOP FILE" : "REC FILE",
            model->file_capture_state == TS_PERFORMANCE_FILE_RECORDING && model->text_cursor_visible);
        goto sister_footer;
    }

    {
        float blend=model->parameters.memory_blend>=0?model->parameters.memory_blend:(float)model->parameters.memory_mode;
        float heard=model->routing.enabled?sister_clamp(model->engine.dark_blend):blend;
        char label[64];snprintf(label,sizeof(label),"TAPE %.0F%% / DARK %.0F%%",100*(1-heard),100*heard);
        sister_value_parameter_state(fb,10,40,308,label,heard,PAL_WAVE_RIGHT,0);
        int cursor=11+(int)(305*heard);rect(fb,cursor,41,2,16,PAL_VOLUME);
        rect(fb,11+(int)(305*blend),55,2,3,PAL_MOUSE);
        snprintf(label,sizeof(label),"MODE FADE %.2F S",model->parameters.memory_fade_seconds);
        sister_value_parameter_state(fb,338,40,244,label,logf(model->parameters.memory_fade_seconds/.02f)/logf(6000),PAL_TUNING,0);
    }
    rect(fb, 10, 62, 620, 104, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(7, 7, 8)));
    if (model->parameters.memory_mode==TS_SISTER_MEMORY_DARK) sister_dark_memories(fb,model);
    else if (model->routing.enabled &&
        model->power_visual == TS_SISTER_UI_POWER_VISUAL_NONE) {
        mode = ts_waveform_display_sanitize(model->waveform_mode);
        if (mode == TS_WAVEFORM_DISPLAY_STEREO && model->waveform.channels == 2u) {
            text(fb, 14, 67, "L", PAL_WAVE_LEFT, 1);
            text(fb, 14, 120, "R", PAL_WAVE_RIGHT, 1);
            sister_wave_lane(fb, &model->waveform, 26, 62, 600, 49, 0, 0, PAL_WAVE_LEFT);
            sister_wave_lane(fb, &model->waveform, 26, 115, 600, 51, 1, 1, PAL_WAVE_RIGHT);
        } else {
            int channel = mode == TS_WAVEFORM_DISPLAY_RIGHT ? 1 :
                          mode == TS_WAVEFORM_DISPLAY_MONO_SUM ? 2 : 0;
            uint32_t color = mode == TS_WAVEFORM_DISPLAY_RIGHT ? PAL_WAVE_RIGHT :
                             mode == TS_WAVEFORM_DISPLAY_MONO_SUM ? PAL_WAVE_SUM :
                             PAL_WAVE_LEFT;
            sister_wave_lane(fb, &model->waveform, 14, 62, 612, 104, 0, channel, color);
        }
        sister_marker(fb, model->engine.write_normalized, 26, 600, 62, 104,
                      PAL_VOLUME, 0, 0);
        sister_head_markers(fb, model->engine.head_normalized,
                            26, 600, 62, 104);
    }
    if (!model->routing.enabled ||
        model->power_visual != TS_SISTER_UI_POWER_VISUAL_NONE)
        sister_spirit_render(fb, model);
    if(model->parameters.memory_mode!=TS_SISTER_MEMORY_DARK) button(fb, 600, 40, 24,
           ts_waveform_display_letter(model->waveform_mode),
           model->waveform_mode != TS_WAVEFORM_DISPLAY_STEREO);
    if(model->matrix_routing)sister_compact_button(fb,TS_SISTER_UI_ROUTE_X,
        TS_SISTER_UI_ROUTE_Y,TS_SISTER_UI_ROUTE_W,"F9 ROUTE",1);
    else {
    button(fb, 10, 172, 44, "TILES",
           model->routing.source_switches & TS_SISTER_SOURCE_TILES);
    button(fb, 58, 172, 28, "FM",
           model->routing.source_switches & TS_SISTER_SOURCE_FM);
    button(fb, 90, 172, 34, "EXT",
           model->routing.source_switches & TS_SISTER_SOURCE_EXT);
    button(fb, 128, 172, 38, "AUD",
           model->routing.source_switches & TS_SISTER_SOURCE_PREVIEW);
    button(fb, 170, 172, 48, "TH SRC",
           model->routing.source_switches & TS_SISTER_SOURCE_TAPEHEAD);
    }
    button(fb, 222, 172, 52, "TH SONG", model->tapehead_song_playing);
    button(fb, 278, 172, 52, "TH PATT", model->tapehead_pattern_playing);
    if (!model->matrix_routing)
        button(fb, 334, 172, 44, "TRACK",
               model->routing.source_switches & TS_SISTER_SOURCE_TRACK);
    /* Diagnostics share a bounded two-line well beside the source buttons.
       The TRACK switch occupies the old head-meter text position. */
    char source_status[35];
    snprintf(source_status, sizeof(source_status), "%s %04X V%02d IN%.2F",
             model->routing.live_link_available ? "LINK" : "WAIT",
             model->routing.source_mask, model->routing.active_source_voices,
             model->routing.source_input_peak);
    tracker_tiny(fb, 384, 175, source_status,
         model->routing.warnings ? PAL_VOLUME : PAL_MOUSE);
    overload_display = model->routing.overload_count > 9999u ?
        9999u : (unsigned long long)model->routing.overload_count;
    snprintf(source_status, sizeof(source_status), "H1%.2F H2%.2F H3%.2F O%04llu%s",
             model->routing.tap_peak[TS_SISTER_TAP_H1],
             model->routing.tap_peak[TS_SISTER_TAP_H2],
             model->routing.tap_peak[TS_SISTER_TAP_H3],
             overload_display,
             model->routing.overload_count > 9999u ? "+" : "");
    tracker_tiny(fb, 384, 186, source_status,
         model->routing.overload_count != 0u ? PAL_VOLUME : PAL_TUNING);
    if(model->parameters.memory_mode==TS_SISTER_MEMORY_DARK) sister_dark_controls(fb,model);
    else {
    sister_vertical_mixer(fb, 526, 172, model);

    text(fb, 10, 207, "H1", PAL_NOTE, 1);
    sister_parameter_state(fb, 72, 202, 110, "LEVEL",
        model->parameters.head1_level, PAL_NOTE,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_H1_LEVEL));
    sister_parameter_state(fb, 192, 202, 110, "TIME",
        model->parameters.head1_time_ms / 4000.0f, PAL_NOTE,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_H1_TIME));
    sister_parameter_state(fb, 312, 202, 110, "FEED",
        model->parameters.head1_feedback, PAL_NOTE,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_H1_FEEDBACK));
    sister_parameter_state(fb, 432, 202, 88, "CUTOFF",
        log10f(model->parameters.filter_cutoff_hz / 20.0f) / 3.0f,
        PAL_INSTRUMENT,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_FILTER_CUTOFF));
    text(fb, 10, 235, "H2", PAL_EFFECT, 1);
    sister_parameter_state(fb, 72, 230, 110, "LEVEL",
        model->parameters.head2_level, PAL_EFFECT,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_H2_LEVEL));
    sister_parameter_state(fb, 192, 230, 110, "SCRUB",
        model->parameters.head2_scrub, PAL_EFFECT,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_H2_SCRUB));
    sister_parameter_state(fb, 312, 230, 110, "RATE",
        model->parameters.head2_rate_index / 9.0f, PAL_EFFECT,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_H2_RATE));
    sister_parameter_state(fb, 432, 230, 88, "FEED",
        model->parameters.head2_feedback, PAL_EFFECT,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_H2_FEEDBACK));
    text(fb, 10, 263, "H3", PAL_TUNING, 1);
    sister_parameter_state(fb, 72, 258, 110, "LEVEL",
        model->parameters.head3_level, PAL_TUNING,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_H3_LEVEL));
    sister_parameter_state(fb, 192, 258, 110, "SPAN",
        model->parameters.head3_span, PAL_TUNING,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_H3_SPAN));
    sister_parameter_state(fb, 312, 258, 110, "RATE",
        model->parameters.head3_rate_index / 9.0f, PAL_TUNING,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_H3_RATE));
    sister_parameter_state(fb, 432, 258, 88, "FILTER Q",
        (model->parameters.filter_q - 0.1f) / 19.9f, PAL_INSTRUMENT,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_FILTER_Q));

    sister_parameter_state(fb, 10, 286, 82, "WOW",
        model->parameters.wow / 10.0f, PAL_TUNING,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_WOW));
    sister_parameter_state(fb, 98, 286, 82, "DROP",
        model->parameters.drop / 100.0f, PAL_EFFECT,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_DROP));
    sister_parameter_state(fb, 186, 286, 82, "DUCK",
        model->parameters.duck_enabled ?
            model->parameters.duck_sensitivity : 0.0f,
        PAL_VOLUME,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_DUCK));
    sister_choice_parameter_state(fb, 274, 286, 82, "DECOR",
        model->parameters.decorrelation_enabled ? "ON" : "OFF",
        model->parameters.decorrelation_enabled, PAL_WAVE_RIGHT,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_DECORRELATE));
    sister_parameter_state(fb, 362, 286, 82, "WIDTH",
        model->parameters.width, PAL_WAVE_LEFT,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_WIDTH));
    sister_choice_parameter_state(fb, 450, 286, 82, "FILTER",
        ts_sister_filter_type_name(model->parameters.filter_type),
        model->parameters.filter_type != TS_SISTER_FILTER_BYPASS,
        PAL_INSTRUMENT,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_FILTER_TYPE));
    sister_parameter_state(fb, 538, 286, 82, "GAIN",
        (model->parameters.filter_gain_db + 24.0f) / 48.0f, PAL_INSTRUMENT,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_FILTER_GAIN));

    sister_percent_parameter_state(fb, 10, 308, 98, "INPUT",
        model->parameters.input_gain / 2.0f, 200, PAL_VOLUME,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_INPUT_GAIN));
    sister_percent_parameter_state(fb, 113, 308, 98, "DRY",
        model->parameters.monitor_dry, 100, PAL_WAVE_LEFT,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_MONITOR_DRY));
    sister_percent_parameter_state(fb, 216, 308, 98, "WET",
        model->parameters.monitor_wet, 100, PAL_WAVE_RIGHT,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_MONITOR_WET));
    sister_percent_parameter_state(fb, 319, 308, 98, "OUT",
        model->parameters.mix_output_gain / 4.0f, 400, PAL_INSTRUMENT,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_MIX_OUTPUT));
    sister_percent_parameter_state(fb, 422, 308, 98, "ERASE",
        model->parameters.write_erase, 100, PAL_VOLUME,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_WRITE_ERASE));
    sister_percent_parameter_state(fb, 525, 308, 99, "GHOST",
        model->parameters.ghost_tone, 100, PAL_EFFECT,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_GHOST_TONE));

    }

    sister_percent_parameter_state(fb, 10, 330, 124, "SOAK",
        model->parameters.soak, 100, PAL_WAVE_RIGHT,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_SOAK));
    sister_percent_parameter_state(fb, 140, 330, 124, "BLEED",
        model->parameters.bleed, 100, PAL_EFFECT,
        ts_sister_ui_parameter_locked(model, TS_SISTER_UI_PARAM_BLEED));
    sister_target_toggle(fb, 276, 330, 52, "H1",
        model->parameters.soak_targets & TS_SISTER_EFFECT_TARGET_H1, PAL_NOTE);
    sister_target_toggle(fb, 334, 330, 52, "H2",
        model->parameters.soak_targets & TS_SISTER_EFFECT_TARGET_H2, PAL_EFFECT);
    sister_target_toggle(fb, 392, 330, 52, "H3",
        model->parameters.soak_targets & TS_SISTER_EFFECT_TARGET_H3, PAL_TUNING);
    sister_target_toggle(fb, 450, 330, 52, "MIX",
        model->parameters.soak_targets & TS_SISTER_EFFECT_TARGET_MIX,
        PAL_WAVE_RIGHT);
    text(fb, 510, 336, "STEREO WEAVE", PAL_MOUSE, 1);

sister_footer:
    if (model->routing.capture_state == TS_CAPTURE_RECORDING) {
        uint64_t capacity = model->routing.capture_capacity_frames;
        uint64_t recorded = model->routing.capture_recorded_frames;
        int progress = capacity > 0u ?
            (int)((double)recorded * 620.0 / (double)capacity) : 0;
        if (progress < 0) progress = 0;
        if (progress > 620) progress = 620;
        rect(fb, 10, 40, 620, 3, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(30, 8, 8)));
        rect(fb, 10, 40, progress, 3, PAL_VOLUME);
    } else if (model->file_capture_state == TS_PERFORMANCE_FILE_RECORDING ||
               model->file_capture_state == TS_PERFORMANCE_FILE_STOPPING) {
        int pulse = (int)((model->file_capture_frames / 1024u) % 620u);
        rect(fb, 10, 40, 620, 3, ts_theme_color(active_palette(), render_group, TS_COLOR_PANEL, RGB(30, 8, 8)));
        rect(fb, 10 + pulse, 40, pulse > 606 ? 620 - pulse : 14, 3,
             PAL_VOLUME);
    }
    if (model->file_capture_state == TS_PERFORMANCE_FILE_RECORDING ||
        model->file_capture_state == TS_PERFORMANCE_FILE_STOPPING) {
        snprintf(line, sizeof(line), "FILE %s",
                 model->file_capture_state == TS_PERFORMANCE_FILE_STOPPING ?
                 "FINISHING WAV" : "RECORDING PERFORMANCE");
    } else if(model->fx_page==3 && model->prism_panel==3 && model->routing.capture_state!=TS_CAPTURE_RECORDING) {
        snprintf(line,sizeof(line),"%.100s",model->status);
    } else {
        snprintf(line, sizeof(line), "TARGET %s  %.80s",
                 model->destination_mode == TS_SISTER_UI_DEST_FILE ? "FILE" :
                 model->destination_slot >= 0 ? "READY" : "--",
                 model->routing.capture_state == TS_CAPTURE_RECORDING ?
                 "RECORDING - MONITOR LEVELS DO NOT CHANGE CAPTURE" :
                 model->status);
    }
    if(model->fx_page==3) {
        char help[192]="",row[64];
        if(model->prism_hover_valid)
            ts_sister_ui_prism_help(model,model->prism_hover_x,model->prism_hover_y,help,sizeof(help));
        if(!help[0])snprintf(help,sizeof(help),"%s",line);
        const char *remaining=help;
        for(int i=0;i<2 && *remaining;++i) {
            size_t length=strlen(remaining);
            if(length>63) {
                length=63;
                while(length && remaining[length]!=' ')--length;
                if(!length)length=63;
            }
            memcpy(row,remaining,length);row[length]=0;
            text(fb,10,351+i*9,row,ts_theme_color(active_palette(), render_group, TS_COLOR_DATA3, RGB(119,190,255)),1);
            remaining+=length;while(*remaining==' ')++remaining;
        }
    } else {
        line[56]='\0';
        text(fb, 10, 355, line,
             model->routing.source_target_conflict ? PAL_VOLUME : PAL_MOUSE, 1);
    }
    {
        char output_info[24];
        int output_x;
        master_output_diagnostic(output_info, sizeof(output_info),
                                 &master_output);
        output_x = 630 - (int)strlen(output_info) * 6;
        rect(fb, output_x - 6, 351,
             TS_SISTER_UI_WIDTH - output_x + 6, 15, PAL_DESKTOP);
        text(fb, output_x, 355, output_info,
             master_output.limiter_gain_reduction_db > 0.05f ?
             PAL_VOLUME : PAL_EFFECT, 1);
    }

    button(fb, 10, 370, 58,
           model->destination_mode == TS_SISTER_UI_DEST_FILE &&
           model->selected_tap == TS_SISTER_TAP_MIX ? "OUT" :
           tap_names[model->selected_tap], 1);
    button(fb, 74, 370, 44, model->capture_channels == 2 ? "S" : "M", model->capture_channels == 2);
    button(fb, 124, 370, 100,
           model->destination_mode == TS_SISTER_UI_DEST_FILE ? "FILE" :
           model->destination_mode == TS_SISTER_UI_DEST_NEXT_EMPTY ?
           "NEXT EMPTY" : "CURRENT", 0);
    button(fb, 230, 370, 28, "<", 0);
    snprintf(preset_label, sizeof(preset_label), "%.17s%s",
             model->preset_name[0] != '\0' ? model->preset_name : "PRESET",
             model->preset_modified ? "*" : "");
    button(fb, 264, 370, 130, preset_label, 0);
    button(fb, 400, 370, 28, ">", 0);
    {
        int file_recording =
            model->file_capture_state == TS_PERFORMANCE_FILE_RECORDING ||
            model->file_capture_state == TS_PERFORMANCE_FILE_STOPPING;
        int recording = model->routing.capture_state == TS_CAPTURE_RECORDING;
        int capturing = file_recording || (recording && !model->capture_overdub);
        int overdubbing = recording && model->capture_overdub;
        button(fb, 450, 370, 82,
               model->file_capture_state == TS_PERFORMANCE_FILE_STOPPING ?
               "WAIT" : capturing ? "STOP" : "CAPTURE",
               file_recording || (model->routing.capture_state != TS_CAPTURE_IDLE &&
               !model->capture_overdub));
        button(fb, 538, 370, 92, overdubbing ? "STOP" : "OVERDUB",
               model->routing.capture_state != TS_CAPTURE_IDLE &&
               model->capture_overdub);
        if (file_recording) {
            uint64_t seconds = model->file_capture_sample_rate > 0u ?
                model->file_capture_frames / model->file_capture_sample_rate : 0u;
            uint64_t raw_hours = seconds / 3600u;
            uint16_t hours = (uint16_t)(raw_hours > 9999u ? 9999u : raw_hours);
            char duration[24];
            snprintf(duration, sizeof(duration), "REC %02u:%02llu:%02llu",
                     (unsigned)hours,
                     (unsigned long long)((seconds / 60u) % 60u),
                     (unsigned long long)(seconds % 60u));
            if(model->fx_page==3) {
                rect(fb,326,332,304,17,PAL_DESKTOP);
                text(fb,326,337,duration,PAL_INSTRUMENT,1);
            } else {
                rect(fb, 444, 351, 108, 15, PAL_DESKTOP);
                text(fb, 450, 355, duration, PAL_INSTRUMENT, 1);
            }
        }
        recording_button_outline(
            fb, capturing ? 450 : 538, 370, capturing ? 82 : 92, 22,
            (recording || file_recording) && model->text_cursor_visible);
    }

    if(model->fx_page==3) {
        mini_button(fb,TS_PRISM_SUSTAIN_X,TS_PRISM_FOOTER_Y,TS_PRISM_SUSTAIN_W,
            model->keyboard_sustain?"SUSTAIN ON":"SUSTAIN OFF",model->keyboard_sustain);
        mini_button(fb,TS_PRISM_REC_X,TS_PRISM_FOOTER_Y,TS_PRISM_REC_W,
            model->file_capture_state==TS_PERFORMANCE_FILE_STOPPING ? "FILE WAIT" :
            model->file_capture_state==TS_PERFORMANCE_FILE_RECORDING ? "STOP FILE" : "REC FILE",
            model->file_capture_state==TS_PERFORMANCE_FILE_RECORDING && model->text_cursor_visible);
    } else mini_button(fb,356,350,82,model->keyboard_sustain?"SUSTAIN ON":"SUSTAIN OFF",model->keyboard_sustain);

    if (model->fx_remove_confirmation) {
        char prompt[72];
        rect(fb,100,140,440,106,PAL_DESKTOP);
        rect(fb,100,140,440,1,PAL_MOUSE); rect(fb,100,245,440,1,PAL_MOUSE);
        snprintf(prompt,sizeof(prompt),"REMOVE LAST %d SLOT(S)?",model->fx_remove_confirmation);
        text(fb,120,158,prompt,PAL_TEXT,1);
        text(fb,120,180,"ITS EFFECT AND SETTINGS WILL BE REMOVED.",PAL_MOUSE,1);
        button(fb,164,208,132,"REMOVE",0); button(fb,332,208,132,"CANCEL",1);
    } else if (model->fallout_lfo_open) {
        sister_fallout_lfo_dialog(fb, &model->parameters.fx.fallout);
    } else if (model->preset_manage_open) {
        char preset_count[16];
        char managed_name[48];
        rect(fb, 160, 130, 320, 170, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(8, 8, 9)));
        rect(fb, 160, 130, 320, 1, PAL_MOUSE);
        rect(fb, 160, 299, 320, 1, PAL_MOUSE);
        rect(fb, 160, 130, 1, 170, PAL_MOUSE);
        rect(fb, 479, 130, 1, 170, PAL_MOUSE);
        text(fb, 180, 145,
             model->fx_page == 2 ? "FALLOUT PRESET MANAGER" :
             model->fx_page == 1 ? "SISTER + FX PRESET MANAGER" :
                                   "SISTER PRESET MANAGER",
             PAL_TEXT, 1);
        snprintf(preset_count, sizeof(preset_count), "%02zu/%02zu",
                 model->preset_position, model->preset_count);
        text(fb, 426, 145, preset_count, PAL_MOUSE, 1);
        button(fb, 180, 160, 24, "<", 0);
        button(fb, 436, 160, 24, ">", 0);
        snprintf(managed_name, sizeof(managed_name), "%.35s%s",
                 model->preset_editing ? model->preset_edit_name :
                                         model->preset_name,
                 !model->preset_editing && model->preset_modified ? "*" : "");
        text(fb, 212, 165, managed_name,
             model->preset_editing ? PAL_NOTE : PAL_MOUSE, 1);
        if (model->preset_editing && model->text_cursor_visible) {
            size_t length = strlen(model->preset_edit_name);
            size_t cursor = model->preset_edit_cursor > length ? length :
                            model->preset_edit_cursor;
            rect(fb, 212 + (int)cursor * 6, 163, 2, 11, PAL_NOTE);
        }
        if (model->preset_factory && model->preset_modified)
            text(fb, 180, 187, "FACTORY MODIFIED - SAVE AS ONLY", PAL_TUNING, 1);
        else if (model->preset_factory)
            text(fb, 180, 187, "FACTORY - RECALL ONLY", PAL_TUNING, 1);
        else if (model->preset_modified)
            text(fb, 180, 187, "MODIFIED - OVERWRITE OR SAVE AS", PAL_NOTE, 1);
        else if (model->preset_position > 0u)
            text(fb, 180, 187, "USER PRESET", PAL_MOUSE, 1);
        else
            text(fb, 180, 187, "CUSTOM - SAVE AS TO CREATE PRESET", PAL_MOUSE, 1);
        button(fb, 180, 200, 128, "SAVE AS", model->preset_editing == 1);
        button(fb, 332, 200, 128, "OVERWRITE", model->preset_confirmation == 1);
        button(fb, 180, 230, 128, "RENAME", model->preset_editing == 2);
        button(fb, 332, 230, 128, "DELETE", model->preset_confirmation == 2);
        button(fb, 180, 260, 128, "CONFIRM", model->preset_editing || model->preset_confirmation);
        button(fb, 332, 260, 128, "CANCEL", 0);
    }
    if (model->midi_learn_active && !model->fallout_lfo_open &&
        !model->preset_manage_open) {
        char target[TS_MIDI_TARGET_ID_MAX];
        for (int y = 0; y < TS_SISTER_UI_HEIGHT; y += 2)
            for (int x = 0; x < TS_SISTER_UI_WIDTH; x += 2) {
                TsSisterUiHit hit = ts_sister_ui_hit_test_model(model, x, y);
                if (!ts_sister_ui_midi_target_model(model, hit, target, sizeof(target)))
                    continue;
                {
                    int state = midi_learn_target_state(
                        model->midi_map, model->midi_learn_pending, target);
                    uint32_t color = midi_learn_color(state);
                    uint32_t *pixel = &fb->pixels[y * TS_UI_WIDTH + x];
                    *pixel = palette_blend(*pixel, color,
                                           state == MIDI_LEARN_SELECTED ? 82 :
                                           state == MIDI_LEARN_MAPPED ? 90 : 55);
                    if (state != MIDI_LEARN_AVAILABLE && x + 1 < TS_UI_WIDTH &&
                        y + 1 < TS_SISTER_UI_HEIGHT) {
                        uint32_t *diagonal =
                            &fb->pixels[(y + 1) * TS_UI_WIDTH + x + 1];
                        *diagonal = palette_blend(
                            *diagonal, color,
                            state == MIDI_LEARN_SELECTED ? 82 : 90);
                    }
                    if (state == MIDI_LEARN_SELECTED &&
                        x + 1 < TS_UI_WIDTH) {
                        uint32_t *horizontal = &fb->pixels[
                            y * TS_UI_WIDTH + x + 1];
                        *horizontal = palette_blend(*horizontal, color, 72);
                    }
                }
            }
        rect(fb, 0, 351, TS_SISTER_UI_WIDTH, 16, ts_theme_color(active_palette(), render_group, TS_COLOR_BACKGROUND, RGB(12, 12, 12)));
        text(fb, 10, 355,
             model->midi_learn_pending[0] != '\0' ?
             "MIDI LEARN: MOVE OR PRESS A CONTROL  ESC CANCELS" :
             "MIDI LEARN: CLICK A HIGHLIGHTED CONTROL  ESC ESC EXITS",
             TS_MIDI_LEARN_AVAILABLE_COLOR, 1);
    }
}

#include "ts_spatial_ui.inc"
#include "ts_source_route_ui.inc"

void ts_ui_render_eq(TsFramebuffer *fb,const TsUiState *ui)
{
    render_palette=&ui->palette;render_group=TS_THEME_EQ;
    rect(fb,0,0,TS_UI_WIDTH,TS_UI_HEIGHT,PAL_DESKTOP);
    text(fb,20,16,ui->effect_eq_open?"TAPESISTER / EFFECT EQ":"TAPESISTER / MASTER EQ",PAL_TEXT,1);
    master_eq_render(fb,ui);text(fb,20,386,ui->status,PAL_TEXT,1);
}

#include "ts_ferrite_ui.inc"
