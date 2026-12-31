#ifndef TAPESISTER_UI_H
#define TAPESISTER_UI_H
/* Shared bitmap glyphs for native auxiliary windows (5 x 7). */
const char *ts_ui_glyph(char character);

#include <stdint.h>
#include "tapesister/ui_metrics.h"
#include "tapesister/audition.h"
#include "tapesister/audio_import.h"
#include "tapesister/browser.h"
#include "tapesister/capture.h"
#include "tapesister/config.h"
#include "tapesister/palette.h"
#include "tapesister/performance.h"
#include "tapesister/keyboard_sequence.h"
#include "tapesister/performance_recorder.h"
#include "tapesister/recipe.h"
#include "tapesister/sample.h"
#include "tapesister/mosaic.h"
#include "tapesister/mosaic_gallery.h"
enum { TS_COLLECT_ROWS=7, TS_COLLECT_KEEP=0, TS_COLLECT_SCORE, TS_COLLECT_EVOLUTION, TS_COLLECT_INSTRUMENT };
typedef struct {
    int tab,page,count,chosen,local;
    char row[TS_COLLECT_ROWS][88];
    int selected[TS_COLLECT_ROWS];
} TsCollectUi;
enum { TS_SET_ROWS=4, TS_SET_LENGTH=1, TS_SET_COUNT, TS_SET_MIN, TS_SET_MAX,
       TS_SET_COPY, TS_SET_RENAME, TS_SET_KEEP };
typedef struct {
    int open,edit,confirm,page,variable;
    int count,index,preview;
    TsGalleryShuffle shuffle;
    char names[TS_SET_ROWS][TS_GALLERY_NAME],active[TS_GALLERY_NAME],input[TS_GALLERY_NAME];
    TsCollectUi collect;
    double duration,preview_target,form_position;
    uint32_t seed;
} TsGallerySetsUi;
#include "tapesister/sister_tracker.h"
#include "tapesister/tracker_edit.h"
#include "tapesister/transform.h"
#include "tapesister/dsp_recipe.h"
#include "tapesister/exchange.h"
#include "tapesister/cdp_portal.h"
#include "tapesister/waveform_cache.h"
#include "tapesister/eq_spectrum.h"
#include "../../third_party/tapehead/transport_visuals.h"

enum { TS_UI_WIDTH = 640, TS_UI_HEIGHT = 400 };
/* Shared by the main toolbar and workspace event routing. */
enum { TS_UI_NEW_X = 214, TS_UI_NEW_W = 28,
       TS_UI_CONFIG_X = 246, TS_UI_CONFIG_W = 28,
       TS_UI_FT2_X = 278, TS_UI_FT2_W = 28,
       TS_UI_MOSAIC_X = 310, TS_UI_MOSAIC_W = 46,
       TS_UI_EXPORT_X = 400, TS_UI_EXPORT_W = 40,
       TS_UI_EXIT_X = 442, TS_UI_EXIT_W = 26,
       TS_UI_CDP_X = 470, TS_UI_CDP_W = 22 };
enum { TS_MOSAIC_LIVE_BUTTON_X=106, TS_MOSAIC_LIVE_BUTTON_Y=17,
       TS_MOSAIC_LIVE_BUTTON_W=48, TS_MOSAIC_LIVE_BUTTON_H=13,
       TS_MOSAIC_LIVE_X=464, TS_MOSAIC_LIVE_Y=66,
       TS_MOSAIC_LIVE_W=166, TS_MOSAIC_LIVE_H=314,
       TS_MOSAIC_LIVE_CX=TS_MOSAIC_LIVE_X+83, TS_MOSAIC_LIVE_CY=TS_MOSAIC_LIVE_Y+86,
       TS_MOSAIC_LIVE_RADIUS=44,
       TS_MOSAIC_LIVE_TRANSPORT_Y=183, TS_MOSAIC_LIVE_TRANSPORT_X=8,
       TS_MOSAIC_LIVE_TRANSPORT_STEP=22, TS_MOSAIC_LIVE_TRANSPORT_W=20,
       TS_MOSAIC_LIVE_TRANSPORT_H=20, TS_MOSAIC_LIVE_TRANSPORT_COUNT=7,
       TS_MOSAIC_LIVE_SELECTED_Y=264, TS_MOSAIC_LIVE_FADE_Y=284,
       TS_MOSAIC_LIVE_FLASH_MS=650 };
/* The retired native editor fixture has a fixed eight-column drawing layout.
   The embedded TapeHead workspace owns scrolling across all 32 stored tracks. */
enum { TS_TRACKER_LEGACY_LANES=8, TS_TRACKER_LEN_Y=54, TS_TRACKER_RATIO_Y=64,
       TS_TRACKER_MIX_Y=74, TS_TRACKER_GRID_Y=88,
       TS_TRACKER_LANE_X=32, TS_TRACKER_LANE_WIDTH=72,
       TS_TRACKER_LANE_RIGHT=TS_TRACKER_LANE_X+TS_TRACKER_LEGACY_LANES*TS_TRACKER_LANE_WIDTH,
       TS_TRACKER_FIELD_COUNT=7,
       TS_TRACKER_ROW_HEIGHT=12, TS_TRACKER_VISIBLE_ROWS=19,
       TS_TRACKER_GRID_BOTTOM=TS_TRACKER_GRID_Y+TS_TRACKER_VISIBLE_ROWS*TS_TRACKER_ROW_HEIGHT };
/* Browser identity distinguishes equal audio in different source cards. */
typedef struct {
    int page, slot;
    uint64_t event;
} TsMosaicSourceKey;

typedef struct {
    int len_y,ratio_y,mix_y,name_y,grid_y,rows,bottom,help_y,expanded;
} TsTrackerLayout;
/* One layout for drawing, pointer ownership, scrolling and keyboard paging. */
static inline int ts_tracker_custom_name(const TsTrackerLane *lane,int index)
{
    const char *n=lane->name;
    return n[0] && !(n[0]=='T' && n[1]=='R' && n[2]=='A' && n[3]=='C' &&
        n[4]=='K' && n[5]==' ' && n[6]=='1'+index && !n[7]);
}
static inline TsTrackerLayout ts_tracker_layout(const TsSisterTracker *t,int expanded)
{
    int names=0;
    if(t)for(int i=0;i<TS_TRACKER_LEGACY_LANES;++i)names|=ts_tracker_custom_name(&t->lanes[i],i);
    int top=expanded?4:TS_TRACKER_LEN_Y;
    TsTrackerLayout g={.len_y=top,.ratio_y=top+10,.mix_y=top+20,
        .name_y=names?top+32:-1,.grid_y=top+34+(names?10:0),.expanded=expanded};
    g.rows=((expanded?386:TS_TRACKER_GRID_BOTTOM)-g.grid_y)/TS_TRACKER_ROW_HEIGHT;
    g.bottom=g.grid_y+g.rows*TS_TRACKER_ROW_HEIGHT;g.help_y=expanded?389:319;
    return g;
}
/* The extracted renderer owns glyph geometry and pointer hit testing. */
int ts_tracker_tapehead_field_at(int local);
static inline int ts_tracker_field_at(int local)
{
    return ts_tracker_tapehead_field_at(local);
}
static inline int ts_tracker_direction_x(unsigned ratio)
{
    return 2+((ratio==6 || ratio==8)?5:3)*4+2;
}
enum { TS_IMPORT_PREVIEW_COLUMNS = 568 };
enum { TS_UI_INPUT_LED_X = 184, TS_UI_INPUT_LED_Y = 12,
       TS_UI_INPUT_LED_W = 2, TS_UI_INPUT_LED_H = 9,
       TS_UI_INPUT_LED_STEP_X = 3 };
#define TS_UI_INPUT_ACTIVITY_HOLD_MS 140u
enum {
    TS_UI_MASTER_LIMITER_X = 494,
    TS_UI_MASTER_LIMITER_Y = 5,
    TS_UI_MASTER_LIMITER_W = 28,
    TS_UI_MASTER_OUTPUT_X = 528,
    TS_UI_MASTER_OUTPUT_Y = 5,
    TS_UI_MASTER_OUTPUT_W = 48,
    TS_UI_MASTER_METER_X = 580,
    TS_UI_MASTER_METER_Y = 8
};
enum { TS_WAVE_X = 20, TS_WAVE_Y = 64, TS_WAVE_W = 600, TS_WAVE_H = 134 };
enum { TS_MODAL_PANEL_X = 10, TS_MODAL_PANEL_Y = 40,
       TS_MODAL_PANEL_W = 620, TS_MODAL_PANEL_H = 164 };
enum { TS_ARP_PANEL_X = 10, TS_ARP_PANEL_Y = 112,
       TS_ARP_PANEL_W = 620, TS_ARP_PANEL_H = 199,
       TS_ARP_PANEL_FM_Y = 106, TS_ARP_PANEL_FM_H = 207,
       TS_ARP_PANEL_FM_OFFSET = -6 };
enum { TS_DRONE_WAVE_X = 20, TS_DRONE_WAVE_Y = 77,
       TS_DRONE_WAVE_W = 600, TS_DRONE_WAVE_H = 70 };
enum { TS_TRANSFORM_WAVE_X = 20, TS_TRANSFORM_WAVE_Y = 62,
       TS_TRANSFORM_WAVE_W = 600, TS_TRANSFORM_WAVE_H = 58 };
enum { TS_CONFIG_FIELD_X = 20, TS_CONFIG_FIELD_Y = 63,
       TS_CONFIG_FIELD_W = 600, TS_CONFIG_FIELD_H = 19,
       TS_CONFIG_FIELD_STEP_Y = 28 };
enum { TS_PALETTE_SWATCH_X = 20, TS_PALETTE_SWATCH_Y = 57,
       TS_PALETTE_SWATCH_W = 82, TS_PALETTE_SWATCH_H = 13,
       TS_PALETTE_SWATCH_COLUMNS = 7, TS_PALETTE_SWATCH_STEP_X = 86,
       TS_PALETTE_SWATCH_STEP_Y = 16 };
enum { TS_PALETTE_SLIDER_X = 20, TS_PALETTE_SLIDER_Y = 102,
       TS_PALETTE_SLIDER_W = 220, TS_PALETTE_SLIDER_H = 13,
       TS_PALETTE_SLIDER_STEP_Y = 16,
       TS_PALETTE_CONTRAST_X = 250, TS_PALETTE_CONTRAST_W = 170,
       TS_PALETTE_ACTION_Y = 174 };
enum { TS_CONFIG_ACTION_Y = 246 };
enum { TS_PALETTE_MOSAIC_Y = 153, TS_PALETTE_MOSAIC_H = 16,
       TS_PALETTE_MOSAIC_HIGHLIGHT_X = 72, TS_PALETTE_MOSAIC_HIGHLIGHT_W = 64,
       TS_PALETTE_MOSAIC_TILE_X = 145, TS_PALETTE_MOSAIC_TILE_W = 46,
       TS_PALETTE_MOSAIC_TILE_STEP = 52 };

enum { TS_PALETTE_TAPEHEAD_X = 432, TS_PALETTE_TAPEHEAD_Y = 171,
       TS_PALETTE_TAPEHEAD_W = 7, TS_PALETTE_TAPEHEAD_H = 8,
       TS_PALETTE_TAPEHEAD_STEP_X = 9 };
enum {
    TS_BROWSER_LOCATIONS_X = 478, TS_BROWSER_LOCATIONS_Y = 63, TS_BROWSER_LOCATIONS_W = 100,
    TS_BROWSER_LIST_X = 58,
    TS_BROWSER_LIST_Y = 87,
    TS_BROWSER_LIST_W = 494,
    TS_BROWSER_ROW_H = 17,
    TS_BROWSER_SCROLL_X = 558,
    TS_BROWSER_SCROLL_W = 18,
    TS_BROWSER_SCROLL_H = TS_BROWSER_VISIBLE_ROWS * TS_BROWSER_ROW_H
};

typedef enum {
    TS_FX_EDIT = 0,
    TS_FX_TUNE,
    TS_FX_NOISE,
    TS_FX_SHAPE,
    TS_FX_FAMILY,
    TS_FX_DELAY,
    TS_FX_SPACE,
    TS_FX_LOOP
} TsFxPage;

typedef enum {
    TS_UI_SLIDER_NONE = 0,
    TS_UI_SLIDER_BODY,
    TS_UI_SLIDER_EDGE,
    TS_UI_SLIDER_DRIFT,
    TS_UI_SLIDER_TUNE_FINE,
    TS_UI_SLIDER_TUNE_REFERENCE_VOLUME,
    TS_UI_SLIDER_NOISE_AMOUNT,
    TS_UI_SLIDER_FILTER_CUTOFF,
    TS_UI_SLIDER_FILTER_RESONANCE,
    TS_UI_SLIDER_SHAPER_DRIVE,
    TS_UI_SLIDER_SHAPER_MIX,
    TS_UI_SLIDER_VARIATION_RANGE,
    TS_UI_SLIDER_DELAY_TIME,
    TS_UI_SLIDER_DELAY_FEEDBACK,
    TS_UI_SLIDER_DELAY_DAMPING,
    TS_UI_SLIDER_DELAY_MIX,
    TS_UI_SLIDER_REVERB_DECAY,
    TS_UI_SLIDER_REVERB_DAMPING,
    TS_UI_SLIDER_REVERB_MIX,
    TS_UI_SLIDER_LOOP_CROSSFADE,
    TS_UI_SLIDER_TILE_FADE,
    TS_UI_SLIDER_MASTER_OUTPUT
} TsUiSlider;

typedef enum {
    TS_UI_TUNE_ACTION_NONE = 0,
    TS_UI_TUNE_ACTION_MATERIAL_SEMITONE_DOWN,
    TS_UI_TUNE_ACTION_MATERIAL_SEMITONE_UP,
    TS_UI_TUNE_ACTION_MATERIAL_CENT_DOWN,
    TS_UI_TUNE_ACTION_MATERIAL_CENT_UP,
    TS_UI_TUNE_ACTION_REFERENCE_DOWN,
    TS_UI_TUNE_ACTION_REFERENCE_UP,
    TS_UI_TUNE_ACTION_REFERENCE_TONE,
    TS_UI_TUNE_ACTION_DETECT_OR_MATCH
} TsUiTuneAction;

enum {
    TS_UI_BANK_MOD_SHIFT = 1u << 0,
    TS_UI_BANK_MOD_CTRL = 1u << 1,
    TS_UI_BANK_MOD_ALT = 1u << 2
};

typedef enum {
    TS_UI_BANK_ACTION_AUDITION = 0,
    TS_UI_BANK_ACTION_CAPTURE_CURRENT,
    TS_UI_BANK_ACTION_CAPTURE_LOOP,
    TS_UI_BANK_ACTION_CAPTURE_SELECTION,
    TS_UI_BANK_ACTION_CLONE,
    TS_UI_BANK_ACTION_ROUTING,
    TS_UI_BANK_ACTION_CLEAR,
    TS_UI_BANK_ACTION_TOGGLE_LOCK,
    TS_UI_BANK_ACTION_INVALID
} TsUiBankAction;

typedef struct {
    float level[2];
    float peak_hold[2];
    int clip[2];
    int limiter_enabled;
    float limiter_ceiling_db;
    float limiter_gain_reduction_db;
    float gain;
} TsUiMasterOutputStatus;

typedef enum {
    TS_UI_CONFIG_ACTION_NONE = 0,
    TS_UI_CONFIG_ACTION_SAVE,
    TS_UI_CONFIG_ACTION_USE_CWD,
    TS_UI_CONFIG_ACTION_PALETTE,
    TS_UI_CONFIG_ACTION_CANCEL
} TsUiConfigAction;

typedef enum {
    TS_UI_PALETTE_ACTION_NONE = 0,
    TS_UI_PALETTE_ACTION_LOAD_SHARED,
    TS_UI_PALETTE_ACTION_SAVE_SHARED,
    TS_UI_PALETTE_ACTION_RESET,
    TS_UI_PALETTE_ACTION_DONE,
    TS_UI_PALETTE_ACTION_CANCEL
} TsUiPaletteAction;

typedef enum {
    TS_UI_LOAD_SELECTION_NONE = 0,
    TS_UI_LOAD_SELECTION_PASTE,
    TS_UI_LOAD_SELECTION_FIT,
    TS_UI_LOAD_SELECTION_CANCEL
} TsUiLoadSelectionAction;

typedef enum {
    TS_UI_IMPORT_ACTION_NONE = 0,
    TS_UI_IMPORT_ACTION_SHOW_BROWSER,
    TS_UI_IMPORT_ACTION_SHOW_PREVIEW,
    TS_UI_IMPORT_ACTION_MODE,
    TS_UI_IMPORT_ACTION_ENCODING_PREVIOUS,
    TS_UI_IMPORT_ACTION_ENCODING_NEXT,
    TS_UI_IMPORT_ACTION_ENDIAN,
    TS_UI_IMPORT_ACTION_CHANNELS,
    TS_UI_IMPORT_ACTION_NORMALIZE,
    TS_UI_IMPORT_ACTION_RATE_PREVIOUS,
    TS_UI_IMPORT_ACTION_RATE_NEXT,
    TS_UI_IMPORT_ACTION_OFFSET_PREVIOUS,
    TS_UI_IMPORT_ACTION_OFFSET_NEXT,
    TS_UI_IMPORT_ACTION_AUDITION,
    TS_UI_IMPORT_ACTION_LOOP,
    TS_UI_IMPORT_ACTION_ACCEPT,
    TS_UI_IMPORT_ACTION_ACCEPT_SELECTION,
    TS_UI_IMPORT_ACTION_CANCEL
} TsUiImportAction;

typedef enum {
    TS_UI_EXCHANGE_NONE = 0,
    TS_UI_EXCHANGE_SEND,
    TS_UI_EXCHANGE_RECEIVE
} TsUiExchangeDialog;

typedef enum {
    TS_UI_EXCHANGE_ACTION_NONE = 0,
    TS_UI_EXCHANGE_ACTION_SEND_ONE_INSTRUMENT,
    TS_UI_EXCHANGE_ACTION_SEND_SEPARATE_INSTRUMENTS,
    TS_UI_EXCHANGE_ACTION_SEND_ALL_PAGES,
    TS_UI_EXCHANGE_ACTION_CHECK_INBOX,
    TS_UI_EXCHANGE_ACTION_TOGGLE_NEW_INSTANCE,
    TS_UI_EXCHANGE_ACTION_IMPORT,
    TS_UI_EXCHANGE_ACTION_LATER
} TsUiExchangeAction;

typedef enum {
    TS_UI_DRONE_ACTION_NONE = 0,
    TS_UI_DRONE_ACTION_PREVIEW,
    TS_UI_DRONE_ACTION_STOP,
    TS_UI_DRONE_ACTION_COPY,
    TS_UI_DRONE_ACTION_REPLACE,
    TS_UI_DRONE_ACTION_CANCEL
} TsUiDroneAction;

typedef enum {
    TS_UI_TRANSFORM_ACTION_NONE = 0,
    TS_UI_TRANSFORM_ACTION_RECIPE,
    TS_UI_TRANSFORM_ACTION_SELECTION,
    TS_UI_TRANSFORM_ACTION_WHOLE,
    TS_UI_TRANSFORM_ACTION_RENDER,
    TS_UI_TRANSFORM_ACTION_APPLY,
    TS_UI_TRANSFORM_ACTION_AUDITION,
    TS_UI_TRANSFORM_ACTION_SAVE,
    TS_UI_TRANSFORM_ACTION_BACK
} TsUiTransformAction;

typedef enum {
    TS_UI_FM_ACTION_NONE = 0,
    TS_UI_FM_ACTION_RANDOMIZE,
    TS_UI_FM_ACTION_APPLY,
    TS_UI_FM_ACTION_AUDITION,
    TS_UI_FM_ACTION_HOLD,
    TS_UI_FM_ACTION_DRONE,
    TS_UI_FM_ACTION_EXTREME,
    TS_UI_FM_ACTION_CHAIN,
    TS_UI_FM_ACTION_BANK_MAKER,
    TS_UI_FM_ACTION_PITCH_LOCK,
    TS_UI_FM_ACTION_PITCH_ROOT,
    TS_UI_FM_ACTION_PITCH_SCALE,
    TS_UI_FM_ACTION_APPLY_PITCHES,
    TS_UI_FM_ACTION_BANK_REPLACE,
    TS_UI_FM_ACTION_BANK_NEW_PAGE,
    TS_UI_FM_ACTION_BANK_CANCEL,
    TS_UI_FM_ACTION_OVERWRITE,
    TS_UI_FM_ACTION_NEW_PAGE,
    TS_UI_FM_ACTION_CANCEL_FULL,
    TS_UI_FM_ACTION_OUTPUT_TRIM,
    TS_UI_FM_ACTION_BACK,
    TS_UI_FM_ACTION_UNISON,
    TS_UI_FM_ACTION_VOICE_BANK,
    TS_UI_FM_ACTION_COUNT
} TsUiFmAction;

typedef enum {
    TS_TRANSFORM_BACKEND_CDP = 0,
    TS_TRANSFORM_BACKEND_DSP
} TsTransformBackend;

typedef enum {
    TS_UI_WAVE_ACTION_NONE = 0,
    TS_UI_WAVE_ACTION_PLAY_ALL,
    TS_UI_WAVE_ACTION_PLAY_SELECTION,
    TS_UI_WAVE_ACTION_PLAY_VIEW,
    TS_UI_WAVE_ACTION_CROP,
    TS_UI_WAVE_ACTION_ZOOM_SELECTION,
    TS_UI_WAVE_ACTION_SELECT_ALL,
    TS_UI_WAVE_ACTION_SELECT_WAVE,
    TS_UI_WAVE_ACTION_SHOW_ALL,
    TS_UI_WAVE_ACTION_CLEAR_ALL,
    TS_UI_WAVE_ACTION_CYCLE_PANEL,
    TS_UI_WAVE_ACTION_SELECT_VIEW
} TsUiWaveAction;

typedef enum {
    TS_UI_CANVAS_ACTION_NONE = 0,
    TS_UI_CANVAS_ACTION_HALF,
    TS_UI_CANVAS_ACTION_DOUBLE,
    TS_UI_CANVAS_ACTION_GRID_COARSER,
    TS_UI_CANVAS_ACTION_GRID_FINER,
    TS_UI_CANVAS_ACTION_GRID_SNAP
} TsUiCanvasAction;

typedef enum {
    TS_UI_LOOP_START = 0,
    TS_UI_LOOP_LOCK_START,
    TS_UI_LOOP_LOCKED,
    TS_UI_LOOP_LOCK_RELEASE
} TsUiLoopCommand;

typedef enum {
    TS_UI_PANEL_SAMPLE_TILES = 0,
    TS_UI_PANEL_KEYBOARD,
    TS_UI_PANEL_CDP,
    TS_UI_PANEL_DSP
} TsUiPanel;

typedef enum {
    TS_UI_WAVEFORM_MAIN = 0,
    TS_UI_WAVEFORM_TRANSFORM,
    TS_UI_WAVEFORM_DRONE,
    TS_UI_WAVEFORM_FM,
    TS_UI_WAVEFORM_COUNT
} TsUiWaveformKind;

typedef struct {
    uint32_t pixels[TS_UI_WIDTH * TS_UI_HEIGHT];
} TsFramebuffer;

/* Optional native-pixel waveform; the surrounding UI stays 640x400. */
typedef struct {
    uint32_t *pixels;
    uint32_t *coarse;
    uint32_t *raster, *background, *presented;
    void *scene_state; /* UI-owned native-scene raster key, freed with the surface. */
    int scene_raster;
    int *logical_x;
    TsWaveformColumn *columns;
    int width, height, valid;
    int x, y, logical_width, logical_height, output_x, output_y;
    const TsSample *source;
    const float *source_data;
    size_t source_frames, first, last;
    uint8_t source_channels;
    int detect_zero_crossings;
    uint64_t source_revision, analysis_count;
    uint32_t source_visual_revision;
    uint64_t raster_analysis, raster_count;
    uint32_t raster_colors[5];
    size_t raster_selection_first, raster_selection_last;
    double raster_padding;
    int raster_mode, raster_selected, raster_valid, sample_raster, raster_changed;
    int dirty_x, dirty_y, dirty_w, dirty_h;
} TsUiWaveformDetail;

typedef struct {
    uint32_t *pixels,*base;
    uint8_t *disc_alpha,*ring_alpha;
    uint16_t *phase;
    unsigned *ring_pixels,ring_count;
    int width,height,x,y,valid,changed;
    double scale;
    uint32_t keys[8],last_phase;
    uint64_t raster_count;
} TsUiLooperCircle;

int ts_ui_waveform_detail_resize(TsUiWaveformDetail *detail, int width, int height);
void ts_ui_waveform_detail_begin(TsUiWaveformDetail *detail);
/* Up to two independently cached regions in one native window. */
void ts_ui_waveform_details_begin(TsUiWaveformDetail details[2], int output_width, int output_height);
void ts_ui_eq_details_begin(TsUiWaveformDetail details[2], int output_width, int output_height);
int ts_ui_waveform_detail_finish(TsUiWaveformDetail *detail, const TsFramebuffer *frame);
void ts_ui_waveform_detail_free(TsUiWaveformDetail *detail);

/* High-resolution wheels, touchpads, and queued SDL wheel events can keep
   emitting after the pointer crosses a parameter or application window. */
#define TS_UI_WHEEL_HANDOFF_QUIET_MS 120u

typedef struct {
    int target;
    uint32_t last_event_ms;
    int active;
    int suppress_until_quiet;
} TsUiWheelGuard;

/* UI-owned, bounded overview of an unfinished take; never a playable source. */
#define TS_MOSAIC_RECORD_PEAKS 1024
typedef struct {
    uint64_t epoch;
    double start, x;
    size_t frames, frames_per_peak;
    float peaks[TS_MOSAIC_RECORD_PEAKS];
} TsMosaicRecordPreview;

/* SDL motion events report a button mask, but that mask can outlive the
   window that received the corresponding button-down. Require an explicit
   local press before motion is allowed to edit a value. */
typedef struct {
    int target;
    uint32_t button_mask;
    int active;
} TsUiPointerDrag;

typedef struct {
    uint64_t waveform_revisions[TS_UI_WAVEFORM_COUNT];
    TsUiWheelGuard wheel_guard;
    char performance_tooltip[160], performance_hover[160], performance_hover_status[160];
    uint32_t performance_hover_due;
    /* UI-only, recent audio callback load; negative means unavailable. */
    double audio_cpu_percent;
    int mosaic_gallery_pinned;
    char audio_activity[24];
    TsKeyboardMask active_notes;
    TsKeyboardSequenceSettings keyboard_sequence;
    TsKeyboardSequenceSettings keyboard_sequence_clipboard;
    int keyboard_sequence_clipboard_valid;
    uint32_t keyboard_sequence_clear_deadline;
    int keyboard_sequence_open, keyboard_sequence_edit, keyboard_sequence_drag;
    int keyboard_sequence_running, keyboard_sequence_current, keyboard_sequence_step;
    double keyboard_sequence_progress;
    float keyboard_sequence_level;
    int keyboard_sequence_slot;
    TsKeyboardSlotSequence keyboard_slot_sequence;
    int keyboard_slot_running;
    double keyboard_slot_remaining;
    uint16_t keyboard_sequence_occupied;
    uint16_t tile_launcher_mask;
    int play_on_select; /* Sample-bank click auditions; off selects for editing only. */
    int mouse_note;
    int keyboard_pointer_drag;
    int selecting;
    int bank_clear_armed;
    int playback_active;
    int startup_welcome_installed;
    int startup_welcome_autoplay;
    int startup_welcome_playback_requested;
    int text_cursor_visible;
    int show_keyboard;
    int keyboard_sustain;
    int keyboard_octave;
    int keyboard_base_note;
    int show_recipes;
    int show_ingredients;
    int cdp_page;
    int cdp_user_pins;
    int cdp_create; /* The current CREATE waveform has a CDP variation. */
    int cdp_creating;
    TsPortalUi portal;
    int dsp_page;
    TsCdpCatalogView cdp_catalog;
    TsCdpRecipeValues cdp_presets[TS_CDP_CATALOG_CAPACITY];
    TsDspRecipeValues dsp_presets[TS_DSP_FACTORY_RECIPE_COUNT];
    TsCaptureState capture_state;
    int capture_overdub;
    int quick_capture_active, quick_capture_page, quick_capture_slot;
    int captured_tile_page, captured_tile_slot;
    uint32_t captured_tile_until_ms;
    int external_record_bank;
    int sample_page;
    int sample_page_count;
    int monitor_enabled;
    TsRecordSource record_source;
    TsRecordSource mosaic_record_source;
    int input_meter_active;
    int input_clipping;
    float input_level;
    float input_peak;
    float input_threshold;
    uint32_t input_sample_rate;
    uint8_t input_available_channels;
    uint8_t input_activity_mask;
    size_t input_wave_columns;
    float input_wave_minimum[TS_WAVE_W];
    float input_wave_maximum[TS_WAVE_W];
    int capture_destination_slot;
    int capture_source_slot;
    int capture_channels;
    int sister_enabled;
    int sister_rolling;
    int sister_held;
    int sister_monitor_enabled;
    int sister_capture_active;
    int sister_warning;
    uint16_t sister_source_mask;
    int sister_portal_hovered;
    int sister_portal_pressed;
    TsUiMasterOutputStatus master_output;
    int master_output_dragging;
    TsMasterEqControls canvas_eq;int canvas_eq_open,canvas_eq_busy;
    uint64_t tracker_card_target,tracker_card_epoch;
    int tracker_card_page,tracker_card_editing,tracker_card_loading;
    int mosaic_context_open,mosaic_context_x,mosaic_context_y;
    int effect_eq_open;
    uint32_t effect_eq_midi_board, effect_eq_midi_child;
    int master_eq_open, master_eq_band, master_eq_drag, master_eq_reset_pending, master_eq_probe_x;
    unsigned master_eq_rate;
    int master_eq_presets_open, master_eq_spectrum_off;
    int eq_morph_running, eq_morph_reverse;
    int eq_morph_selected, eq_morph_editing;
    double eq_morph_position;
    double eq_morph_drag_max;
    uint32_t master_eq_spectrum_tick;
    TsEqSpectrumView master_eq_spectrum;
    int router_open, router_drag, router_drop, router_transition;
    int router_performance_open, router_slot, router_step, router_timer_stage;
    TsRouterControls router_live;
    TsRouterView router_view;
    int insert_open, insert_drag, insert_apply_pending, insert_send_choice, insert_return_choice;
    unsigned insert_inputs, insert_outputs, insert_offered_outputs;
    char insert_send_device[TS_CONFIG_PATH_MAX], insert_return_device[TS_CONFIG_PATH_MAX];
    char insert_device_status[160];
    int insert_restart_required;
    char insert_active_device[2][160];
    float insert_send_peak, insert_return_peak;
    unsigned insert_rates[2], insert_buffers[2], insert_gaps[2], insert_drops[2];
    float insert_queue_ms[2];
    unsigned insert_master_rate, insert_master_buffer;
    unsigned router_enabled;
    float router_peaks[TS_ROUTER_COUNT*2+2];
    size_t capture_recorded_frames;
    size_t capture_capacity_frames;
    TsSisterTracker *tracker;
    TsTrackerEdit *tracker_edit;
    int tracker_open, tracker_field, tracker_scroll, tracker_hex_digit, tracker_hex_value;
    int tracker_return_mosaic;
    uint32_t tracker_return_window_id;
    const uint32_t *tracker_embedded_frame; /* 632x400 host-owned embedded workspace. */
    int tracker_repeat_control, tracker_repeat_delta, tracker_repeat_button, tracker_follow_hold;
    uint32_t tracker_repeat_next, tracker_cursor_epoch;
    unsigned tracker_breathe_frame; /* Tapehead's original 120-frame breathing cycle. */
    int tracker_expanded,tracker_hover_x,tracker_hover_y;
    unsigned tracker_block,tracker_block_rows,tracker_block_lanes;
    unsigned tracker_running, tracker_row, tracker_heard_pattern, tracker_missing;
    unsigned tracker_master_row;
    unsigned tracker_lane_row[TS_TRACKER_LANES];
    unsigned tracker_lane_phase[TS_TRACKER_LANES]; /* lag/sync/lead LED bits */
    uint32_t tracker_solo;
    TsMosaic *mosaic;
    uint64_t mosaic_selected, mosaic_editing;
    uint64_t mosaic_selection[TS_MOSAIC_EVENTS];
    uint64_t mosaic_selection_order[TS_MOSAIC_EVENTS], mosaic_selection_serial;
    int dj_open, dj_index, dj_drag;
    int mosaic_open, mosaic_playing, mosaic_recording, mosaic_engine_stopped;
    struct TsMosaicGallery *mosaic_gallery; /* Non-owning transport registry. */
    int gallery_press_view,gallery_press_x,gallery_press_y,gallery_release_action;
    uint32_t gallery_press_at;
    int mosaic_gallery_open,mosaic_gallery_detached,mosaic_gallery_selected,mosaic_gallery_rename,mosaic_gallery_delete;
    int mosaic_gallery_count,mosaic_gallery_active,mosaic_gallery_fading;
    double mosaic_gallery_fade,mosaic_gallery_progress;
    char mosaic_gallery_names[16][48],mosaic_gallery_name[48];
    int mosaic_gallery_entry[16],mosaic_gallery_marker[16],mosaic_gallery_marker_valid[16];
    char mosaic_gallery_status[160];
    int gallery_sequence_open,gallery_sequence_selected,gallery_sequence_page;
    int gallery_sequence_edit; /* 1 IN time, 2 OUT time, 3 fade seconds. */
    char gallery_sequence_text[32];
    TsGallerySetsUi gallery_sets;
    TsGallerySequence gallery_sequence;
    TsGallerySequencePlayer gallery_player;
    int gallery_step_canvas[TS_GALLERY_SEQUENCE_STEPS],gallery_step_valid[TS_GALLERY_SEQUENCE_STEPS];
    double gallery_step_start[TS_GALLERY_SEQUENCE_STEPS],gallery_step_end[TS_GALLERY_SEQUENCE_STEPS];
    double gallery_step_progress;
    int mosaic_canvas_import_count,mosaic_canvas_import_selected,mosaic_canvas_import_pending;
    int mosaic_canvas_import_replace,mosaic_canvas_import_confirm;
    uint64_t mosaic_canvas_import_target;
    char mosaic_canvas_import_path[1024],mosaic_canvas_import_names[16][48];
    int mosaic_live_open, mosaic_live_advanced, mosaic_live_keys;
    int mosaic_source_keys, mosaic_source_key_count; /* Explicit Mosaic QWERTY/MIDI owner. */
    int mosaic_live_drag, mosaic_live_grab_x, mosaic_live_grab_y, mosaic_live_play_all;
    int mosaic_live_drag_before_x, mosaic_live_drag_before_y;
    int mosaic_live_flash; /* Last Previous/Next action, 1=previous, 5=next. */
    uint32_t mosaic_live_flash_at;
    int mosaic_live_output_width, mosaic_live_output_height; /* Runtime display aspect, never saved. */
    int mosaic_sequence_running,mosaic_sequence_finishing,mosaic_sequence_index,mosaic_sequence_count;
    int mosaic_sequence_selection_owned;
    uint64_t mosaic_sequence_id;
    double mosaic_sequence_duration;
    char mosaic_live_hover[40];
    int mosaic_live_recording, mosaic_live_finishing, mosaic_live_loops;
    double mosaic_live_seconds, mosaic_live_duration, mosaic_live_quarter;
    int mosaic_live_master,mosaic_live_paused;
    char mosaic_live_keyboard[48];
    TsMosaicSourceKey mosaic_live_key;
    int mosaic_live_key_valid;
    char mosaic_live_status[160],mosaic_live_archive[1200];
    TsMosaicLive mosaic_live[TS_MOSAIC_EVENTS]; /* UI snapshot under output exclusion. */
    TsMosaicRecordPreview mosaic_live_preview;
    uint32_t mosaic_live_rate;
    int mosaic_marker_selected, mosaic_marker_open, mosaic_marker_field;
    int mosaic_marker_range_pending; /* 0: none, 1: cue section, 2: explicit marker span. */
    int mosaic_marker_drag, mosaic_views_open;
    double mosaic_marker_preview;
    char mosaic_marker_name[32], mosaic_marker_time[32], mosaic_marker_status[80];
    int mosaic_loop_drag, mosaic_loop_open, mosaic_loop_field;
    TsMosaicRange mosaic_loop_preview;
    char mosaic_loop_text[2][32], mosaic_loop_status[80];
    int mosaic_align_open;
    int mosaic_grid_open;
    TsMosaicGrid mosaic_grid_edit;
    double mosaic_grid_quarter;
    int mosaic_array_open, mosaic_array_mode, mosaic_array_field, mosaic_array_sources;
    uint64_t mosaic_array_epoch;
    double mosaic_array_time, mosaic_array_x;
    TsMosaicRange mosaic_array_range;
    TsMosaicGrid mosaic_array_grid;
    char mosaic_array_count[12], mosaic_array_steps[12], mosaic_array_status[160];
    int mosaic_video_open;uint64_t mosaic_video_id,mosaic_video_epoch;
    double mosaic_video_time,mosaic_video_x;
    int mosaic_spacing_confirm, mosaic_scatter_open, mosaic_scatter_copies;
    int mosaic_scatter_cluster, mosaic_scatter_overlap, mosaic_scatter_count, mosaic_scatter_valid;
    int mosaic_scatter_field;
    int mosaic_scatter_keep_positions, mosaic_scatter_page;
    /* Preview recipe only; applied values live in ordinary card mix fields. */
    struct { int mode; double low, high; } mosaic_scatter_mix[3]; /* IN, OUT, PAN; KEEP/SET/RANDOM. */
    TsMosaicPitchSettings mosaic_scatter_pitch;
    double mosaic_scatter_start, mosaic_scatter_end;
    char mosaic_scatter_text[32], mosaic_scatter_status[80];
    char mosaic_scatter_notes[80];
    TsMosaicSourceKey mosaic_source_picks[TS_MOSAIC_EVENTS];
    int mosaic_source_pick_count;
    int mosaic_record_length_drag, mosaic_record_length_before;
    TsMosaicRecordPreview mosaic_record_preview;
    int mosaic_edit_choice;
    int mosaic_pattern_choice, mosaic_pattern_all, mosaic_pattern_selected;
    uint64_t mosaic_pattern_owner;
    unsigned mosaic_pattern_number, mosaic_pattern_version;
    uint8_t mosaic_pattern_pending[TS_MOSAIC_EVENTS];
    int mosaic_seconds_only; /* Project display preference; no effect on timing. */
    int mosaic_follow, mosaic_box, mosaic_box_x, mosaic_box_y, mosaic_box_end_x, mosaic_box_end_y;
    int mosaic_ghost_count;
    int mosaic_grab; /* Staged transform: 1 G move, 2 S duration scale. */
    double mosaic_grab_x, mosaic_grab_time;
    int mosaic_scale_anchor; /* 0 top, 1 bottom, 2 center, independently per card. */
    double mosaic_scale_delta;
    uint64_t mosaic_resize_event;
    int mosaic_resize_part; /* Visible duration grip: 1 top edge, 2 bottom edge. */
    TsMosaicEvent mosaic_ghosts[TS_MOSAIC_EVENTS];
    struct {
        const TsSample *sample;
        const char *name; /* Card name for placed entries, filename for originals. */
        TsMosaicSource *source;
        uint64_t event;
        int bank_slot, bank_page;
        unsigned input_first, input_channels;
        uint64_t hash;
    } mosaic_sources[TS_MOSAIC_EVENTS + TS_BANK_SLOT_COUNT];
    unsigned mosaic_input_channels;
    uint64_t mosaic_route_id,mosaic_route_epoch;
    TsMosaicRouting mosaic_route_draft;
    int mosaic_route_drag,mosaic_route_point,mosaic_route_dry;
    int mosaic_source_filter;
    int mosaic_source_filter_pages[TS_MOSAIC_BROWSER_COUNT];
    int mosaic_source_count, mosaic_source_page, mosaic_source_selected;
    int mosaic_bank_count, mosaic_source_pages, mosaic_source_offset;
    double mosaic_time, mosaic_scroll, mosaic_xscroll, mosaic_scale, mosaic_hscale;
    uint64_t mosaic_loaded_view_epoch; /* Preserve restored selection through controller reset. */
    int project_save_new_bundle; /* The active legacy TSR is retained during migration. */
    uint32_t project_save_window_id; /* Save overlay owner; never serialized. */
    uint64_t mosaic_card_mix_event;
    uint64_t mosaic_hover_event; /* Screen-space pick; never changes the selection. */
    int mosaic_card_mix_part; /* Hover/drag: 1 fade-in, 2 fade-out, 3 pan. */
    int mosaic_card_mix_group;
    char mosaic_source_hover[128];
    TsKeyboardMask staged_notes;
    uint32_t overlay_until_ms;
    int workbench_loop_active;
    int workbench_loop_persistent;
    int play_view; /* Explicit canvas range mode; never enabled by zoom itself. */
    int bank_view_slot;
    int load_bank_slot;
    int playhead_bank_slot;
    int renaming_bank_slot;
    int renaming_recipe_slot;
    int export_choice_open;
    int overdub_confirm_open;
    int overdub_confirm_slot;
    int file_busy;
    int file_busy_phase;
    int import_percent;
    char file_busy_label[24];
    char file_busy_detail[160],file_busy_asset[160];
    TsUiExchangeDialog exchange_dialog;
    TsExchangeLayout exchange_layout;
    int exchange_item_count;
    int exchange_force_new_instance;
    int load_selection_choice_open;
    TsPerformanceFileState file_record_state;
    uint32_t file_record_rate;
    uint64_t file_record_frames;
    int import_preview_open;
    int import_preview_available;
    int import_preview_raw;
    int import_preview_active;
    int import_preview_note_count;
    int import_preview_selecting;
    int import_preview_selection_dragged;
    int import_preview_selection_start_x;
    int import_preview_has_selection;
    size_t import_preview_selection_anchor;
    size_t import_preview_selection_first;
    size_t import_preview_selection_last;
    size_t import_preview_playhead;
    size_t import_preview_view_first;
    size_t import_preview_view_last;
    int import_preview_loop;
    int import_preview_waveform_ready;
    float import_preview_minimum[2][TS_IMPORT_PREVIEW_COLUMNS];
    float import_preview_maximum[2][TS_IMPORT_PREVIEW_COLUMNS];
    TsRawImportSettings import_raw_settings;
    const TsSample *import_preview_sample;
    TsAudioImportKind import_preview_kind;
    char import_preview_name[128];
    char import_preview_message[160];
    int drone_open;
    int drone_preview_active;
    int drone_crossfade_dragging;
    int drone_crossfade_drag_start_x;
    int transform_open;
    int fm_open;
    TsFmPage fm_page;
    int fm_voice_bank;
    int basic_create_index; /* Next Shift-Create waveform, session-local. */
    TsFmPatch fm_patch;
    const TsSample *fm_preview_sample;
    void *fm_preview_job; /* SDL worker owned and joined by the application. */
    uint32_t fm_preview_serial, fm_preview_seed, fm_preview_due;
    int fm_preview_pending;
    int fm_source_slot, fm_source_page;
    uint64_t fm_source_hash;
    int fm_held_notes;
    int keyboard_hold; /* Explicit session latch, shared by tile/FM keyboard. */
    int fm_full_choice_open;
    int fm_bank_choice_open;
    int fm_output_dragging;
    char fm_message[96];
    int transform_rendering;
    int transform_preview_available;
    int transform_preview_active;
    int transform_runtime_available;
    TsTransformBackend transform_backend;
    int transform_recipe_index;
    int transform_dsp_slot;
    int transform_selection_dragging;
    int transform_selection_drag_mode;
    size_t transform_selection_anchor;
    size_t transform_selection_length;
    size_t transform_selection_grab;
    TsTransformScope transform_scope;
    TsCdpRecipeValues transform_values;
    TsDspRecipeValues transform_dsp_values;
    const TsSample *transform_preview_sample;
    size_t transform_preview_first;
    size_t transform_preview_last;
    TsCdpSafetyStatus transform_safety;
    char transform_message[96];
    int exit_confirm_open;
    int exit_has_unsaved;
    int exit_choice;
    int exit_after_save;
    int exit_for_new; /* Shared confirmation/save flow; completion starts a blank project. */
    int new_project_pending;
    int project_overwrite_confirm_open;
    char project_path[TS_BROWSER_PATH_MAX];
    uint64_t saved_state_hash;
    uint64_t saved_ui_hash;
    uint32_t project_check_ms;
    int project_modified;
    int config_open;
    int palette_open;
    int palette_entry;
    int palette_channel;
    TsConfigField config_field;
    size_t config_cursor;
    int dragging_loop_endpoint;
    int loop_drag_started;
    int tape_dragging;
    int tape_drag_button;
    int wave_pointer_pending;
    int wave_pointer_button;
    int wave_pointer_start_x;
    int selecting_button;
    int amplitude_draw_mode;
    int amplitude_draw_dragging;
    int amplitude_last_x;
    size_t amplitude_last_frame;
    float amplitude_last_gain;
    int amplitude_profile_first_x;
    int amplitude_profile_last_x;
    float amplitude_profile[TS_WAVE_W];
    uint8_t amplitude_profile_set[TS_WAVE_W];
    float amplitude_polyline_base[TS_WAVE_W];
    uint8_t amplitude_polyline_base_set[TS_WAVE_W];
    int amplitude_polyline_mode;
    int amplitude_polyline_anchor_x;
    size_t amplitude_polyline_anchor_frame;
    float amplitude_polyline_anchor_gain;
    int amplitude_polyline_cursor_x;
    size_t amplitude_polyline_cursor_frame;
    float amplitude_polyline_cursor_gain;
    TsAmplitudeGesture amplitude_gesture;
    TsMaterialMacroGesture material_macro_gesture;
    float material_macro_amount;
    uint32_t material_macro_last_audition_ms;
    int material_macro_dragging;
    int material_macro_wheel_active;
    TsPostEditKind tape_drag_kind;
    TsFxPage fx_page;
    TsAuditionSource audition_source;
    TsAuditionSource playhead_source;
    TsBrowser browser;
    TsConfig config;
    int midi_learn_active;
    char midi_learn_pending[TS_MIDI_TARGET_ID_MAX];
    uint32_t midi_activity_until_ms;
    uint32_t midi_learn_escape_ms;
    TsConfig config_before_edit;
    TsPalette palette;
    TsPalette palette_before_edit;
    TsPalette palette_suggestions;
    TsRecipeBank recipes;
    TsTuning pitch_suggestion;
    TsTuning tune_reference;
    float pitch_confidence;
    int tune_reference_active;
    float warp_amount;
    TsWarpGesture warp_gesture;
    uint32_t warp_last_audition_ms;
    int warp_dragging;
    int warp_wheel_active;
    float smear_amount;
    TsSmearGesture smear_gesture;
    uint32_t smear_last_audition_ms;
    int smear_dragging;
    int smear_wheel_active;
    float tear_amount;
    TsTearGesture tear_gesture;
    uint32_t tear_last_audition_ms;
    int tear_dragging;
    int tear_wheel_active;
    TsStretchGesture stretch_gesture;
    int stretch_wheel_active;
    float stretch_wheel_semitones;
    int has_stretch_readout;
    float stretch_pitch_semitones;
    float stretch_duration_ratio;
    TsCanvasGesture canvas_gesture;
    int canvas_capture_raw_x;
    int canvas_capture_raw_y;
    int canvas_drag_logical_x;
    size_t canvas_drag_start_frames;
    float drone_effective_crossfade_ms;
    const TsSample *drone_preview_sample;
    size_t drone_source_first;
    size_t drone_source_last;
    size_t drone_split_frame;
    size_t drone_output_frames;
    size_t drone_overlap_frames;
    size_t drone_crossfade_drag_start_frames;
    uint64_t drone_source_hash;
    int drone_source_slot;
    int has_pitch_suggestion;
    size_t selection_anchor;
    size_t tape_source_first;
    size_t tape_source_last;
    size_t tape_grab_offset;
    int64_t tape_destination;
    size_t playhead_frame;
    size_t playhead_frames;
    const TsSample *playhead_sample;
    size_t parent_view_first;
    size_t parent_view_last;
    char bank_rename[128];
    size_t bank_rename_cursor;
    char recipe_rename[TS_RECIPE_NAME_MAX + 1];
    size_t recipe_rename_cursor;
    char load_selection_name[128];
    char exchange_name[96];
    char overlay[80];
    char status[160];
} TsUiState;

/* Tapehead ft2_pattern_draw.c / ft2_transport_visuals.h (BSD-3-Clause).
   One source-row mapping for drawing, marks, cursor and pointer editing.
   Normal lanes scroll through the master band. LEN/FT lanes remain on a page
   until their actual audio head crosses the viewport boundary. */
typedef struct {
    int playing, following, master_row, master_top, extent;
    int top[TS_TRACKER_LANES], transport_rows[TS_TRACKER_LANES];
    uint8_t independent[TS_TRACKER_LANES], fast[TS_TRACKER_LANES];
} TsTrackerView;
static inline TsTrackerView ts_tracker_view(const TsUiState *ui,const TsTrackerPattern *p)
{
    const TsSisterTracker *t=ui->tracker;
    TsTrackerLayout g=ts_tracker_layout(t,ui->tracker_expanded);
    TsTrackerView v={0};
    if(!p || !t)return v;
    v.playing=ui->tracker_running && ui->tracker_heard_pattern==p->id;
    v.following=v.playing && t->follow && !ui->tracker_follow_hold;
    v.master_row=v.playing?(int)ui->tracker_master_row:t->editor_row;
    v.master_top=v.following?v.master_row-g.rows/2:ui->tracker_scroll;
    v.extent=p->rows;
    int longest=0,shared=p->rows;
    if(!t->length_bypass && !ui->tracker_block) {
        for(int lane=0;lane<TS_TRACKER_LANES;++lane)
            if(t->lanes[lane].length>longest)longest=t->lanes[lane].length;
        if(longest>v.extent)v.extent=longest;
        shared=t->control_lane>=0?t->lanes[t->control_lane].length:longest;
        if(!shared)shared=p->rows;
    }
    for(int lane=0;lane<TS_TRACKER_LANES;++lane) {
        const TsTrackerLane *l=&t->lanes[lane];
        v.fast[lane]=l->mode==TS_TRACKER_PATTERN && !ui->tracker_block;
        v.independent[lane]=!ui->tracker_block && tapeheadTrackUsesIndependentTransportVisual(
            v.following,v.fast[lane],!t->length_bypass && l->length,false);
        int rows=t->length_bypass || ui->tracker_block || (v.fast[lane] && !t->fasttracks_uses_length)?
            p->rows:l->length?l->length:shared;
        v.transport_rows[lane]=rows>0?rows:1;
        v.top[lane]=v.independent[lane]?
            tapeheadTransportVisualPageStart((int)(ui->tracker_lane_row[lane]%(unsigned)v.transport_rows[lane]),g.rows):v.master_top;
    }
    return v;
}
static inline int ts_tracker_view_row(const TsUiState *ui,const TsTrackerPattern *p,int lane,int y)
{
    TsTrackerLayout g=ts_tracker_layout(ui->tracker,ui->tracker_expanded);
    if(lane<0 || lane>=TS_TRACKER_LANES || y<g.grid_y || y>=g.bottom)return -1;
    TsTrackerView v=ts_tracker_view(ui,p);
    return v.top[lane]+(y-g.grid_y)/TS_TRACKER_ROW_HEIGHT;
}

void ts_tracker_tapehead_render(TsFramebuffer *fb,const TsUiState *ui);
void ts_ui_init(TsUiState *ui);
void ts_ui_update_input_activity(TsUiState *ui,
                                 uint32_t hold_until_ms[8],
                                 uint32_t now_ms,
                                 uint32_t available_channels,
                                 uint32_t detected_mask);
void ts_ui_waveform_cache_invalidate(TsUiState *ui, TsUiWaveformKind kind);
void ts_ui_waveform_cache_reset_counters(void);
uint64_t ts_ui_waveform_cache_rebuild_count(TsUiWaveformKind kind);
int ts_ui_request_startup_welcome(TsUiState *ui, int splash_complete,
                                  int audio_ready);
const TsTuning *ts_ui_audition_tuning(const TsUiState *ui,
                                      const TsInstrument *instrument);
const TsTuning *ts_ui_display_tuning(const TsUiState *ui,
                                     const TsInstrument *instrument);
enum {
    TS_MOSAIC_MIX_X = 104, TS_MOSAIC_MIX_STEP = 84, TS_MOSAIC_MIX_W = 76,
    TS_MOSAIC_CANVAS_RIGHT = 565,
    TS_MOSAIC_SOURCE_PAGE_Y = 342,
    TS_ROUTE_DRAW_X=112, TS_ROUTE_DRAW_Y=148, TS_ROUTE_DRAW_W=416, TS_ROUTE_DRAW_H=128,
    TS_ROUTE_CURVE_X=100, TS_ROUTE_CURVE_Y=101, TS_ROUTE_CURVE_STEP=89,
    TS_MOSAIC_SOURCE_KEYS_X = 64, TS_MOSAIC_SOURCE_KEYS_Y = 62,
    TS_MOSAIC_CANVAS_BOTTOM = 358, TS_MOSAIC_CANVAS_HEIGHT = 292,
    TS_MOSAIC_CARD_MIN_PIXELS = 2, TS_MOSAIC_CARD_HIT_PIXELS = 8,
    TS_MOSAIC_MARKER_Y = 362, TS_MOSAIC_MARKER_X = 118, TS_MOSAIC_MARKER_STEP = 32,
    TS_MOSAIC_ENV_X = 568, TS_MOSAIC_ENV_RIGHT = 630,
    TS_MOSAIC_ENV_TOP = 86, TS_MOSAIC_ENV_BOTTOM = 335,
    TS_MOSAIC_ENV_PAD = 3,
    TS_MOSAIC_ENV_TOGGLE_X = 632, TS_MOSAIC_ENV_TOGGLE_Y = 68,
    TS_MOSAIC_ENV_TOGGLE_W = 8, TS_MOSAIC_ENV_TOGGLE_H = 16,
    TS_MOSAIC_MIX_Y = 380, TS_MOSAIC_SPEED_X = 500, TS_MOSAIC_SPEED_W = 128,
    TS_MOSAIC_LENGTH_LABEL_X = 204, TS_MOSAIC_LENGTH_X = 302, TS_MOSAIC_LENGTH_W = 98,
    TS_MOSAIC_REC_TILE_X = 322, TS_MOSAIC_REC_TILE_Y = 39, TS_MOSAIC_REC_TILE_W = 64,
    TS_MOSAIC_FX_X=442, TS_MOSAIC_FX_Y=28, TS_MOSAIC_FX_W=82, TS_MOSAIC_FX_H=10,
    TS_MOSAIC_TIME_X=530, TS_MOSAIC_TIME_Y=28, TS_MOSAIC_TIME_W=100, TS_MOSAIC_TIME_H=10,
    TS_MOSAIC_FOLLOW_X = 446, TS_MOSAIC_FOLLOW_W = 52,
    TS_MOSAIC_GRID_X = 164, TS_MOSAIC_GRID_Y = 56, TS_MOSAIC_GRID_W = 36, TS_MOSAIC_GRID_H = 10,
    TS_MOSAIC_FIT_X = 504, TS_MOSAIC_FIT_W = 52,
    TS_MOSAIC_ZOOM_OUT_X = 560, TS_MOSAIC_ZOOM_IN_X = 588, TS_MOSAIC_ZOOM_W = 24
};
static inline int ts_ui_mosaic_canvas_right(const TsUiState *ui)
{return ui->config.mosaic_volume_hidden?TS_MOSAIC_ENV_RIGHT+1:TS_MOSAIC_CANVAS_RIGHT;}
/* Logical card-handle coordinates; false when too small or off the viewport. */
int ts_ui_mosaic_marker_y(const TsUiState *ui, int index);
int ts_ui_mosaic_fade_handle(const TsUiState *ui, const TsMosaicEvent *event,
                            int part, double *x, double *y);
int ts_ui_mosaic_pan_handle(const TsUiState *ui, const TsMosaicEvent *event,
                           double *x, double *y, double *span);
int ts_ui_mosaic_resize_handle(const TsUiState *,const TsMosaicEvent *,int part,
                               double *x,double *y,double *radius);
/* Shared geometry for both renderers and the staged transform controller. */
void ts_ui_mosaic_scale_event(const TsMosaicEvent *,TsMosaicEvent *,double delta,int anchor);
void ts_ui_mosaic_transform_event(const TsUiState *,const TsMosaicEvent *,TsMosaicEvent *);
double ts_ui_mosaic_volume_y(const TsUiState *ui, double time);
double ts_ui_mosaic_volume_time(const TsUiState *ui, double y);
enum { TS_GALLERY_PRESS_MS=220 };
static inline int ts_ui_gallery_view(const TsUiState *ui)
{return ui->gallery_sequence_open?(ui->gallery_sets.open?4:3):ui->mosaic_canvas_import_count?2:1;}
void ts_ui_render_gallery(TsFramebuffer *fb,const TsUiState *ui);
void ts_ui_render_mosaic_choice(TsFramebuffer *fb, const TsUiState *ui);
void ts_ui_render(TsFramebuffer *fb, const TsUiState *ui, const TsInstrument *instrument);
void ts_ui_render_project_save_overlay(TsFramebuffer *fb,const TsUiState *ui);
void ts_ui_cpu_label(char *text, size_t size, double percent);
int ts_ui_cpu_contains(const TsUiState *ui, int x, int y);
int ts_ui_foreground_panel_open(const TsUiState *ui);
int ts_ui_keyboard_sequence_visible(const TsUiState *ui);
void ts_ui_draw_tile_state_borders(TsFramebuffer *fb, int slot,
                                   int active, int sister_source,
                                   const TsPalette *palette);
void ts_ui_render_file_recording(TsFramebuffer *fb, const TsUiState *ui);
int ts_ui_write_ppm(const TsFramebuffer *fb, const char *path);
int ts_ui_key_from_point(int x, int y);
int ts_ui_key_from_point_for_base(int x, int y, int keyboard_base_note);
int ts_ui_keyboard_base_note(const TsUiState *ui);
size_t ts_ui_right_drag_playhead_frame(size_t anchor, size_t pointer,
                                       size_t selection_first,
                                       size_t selection_last,
                                       size_t sample_frames);
int ts_ui_keyboard_set_octave(TsUiState *ui, int octave);
int ts_ui_keyboard_cycle_octave(TsUiState *ui, int amount);
int ts_ui_keyboard_shift_semitone(TsUiState *ui, int amount);
uint32_t ts_ui_mosaic_card_color(const TsPalette *,const TsMosaicEvent *);
void ts_ui_render_eq(TsFramebuffer *,const TsUiState *);
void ts_ui_ferrite_render(TsFramebuffer *,const TsFerriteControls *,int,unsigned);
TsUiRect ts_ui_program_eq_rect(int control);
int ts_ui_program_eq_control(int x,int y);
int ts_ui_master_eq_node(const TsUiState *ui,int x,int y);
int ts_ui_master_eq_visible(const TsUiState *ui);
typedef enum { TS_EQ_CAPTURE_EMPTY, TS_EQ_CAPTURE_READY, TS_EQ_CAPTURE_EDITING, TS_EQ_CAPTURE_CHANGED } TsEqCaptureVisual;
TsEqCaptureVisual ts_ui_eq_capture_visual(const TsUiState *ui,int state);
void ts_ui_eq_morph_status(const TsUiState *ui,char *text,size_t size);
void ts_ui_eq_morph_help(const TsUiState *ui,int x,int y,char *text,size_t size);
int ts_ui_master_eq_preset_at(int x,int y);
int ts_ui_master_eq_control(int x,int y);
int ts_ui_master_eq_midi_target(const TsUiState *ui,int x,int y,char *target,size_t size);
int ts_ui_master_limiter_contains(int x, int y);
int ts_ui_master_output_contains(int x, int y);
float ts_ui_master_output_normalized_from_x(int x);
int ts_ui_config_field_from_point(int x, int y);
TsUiImportAction ts_ui_import_action_from_point(int x, int y);
int ts_ui_import_waveform_contains(int x, int y);
size_t ts_ui_import_frame_from_x(size_t frames, int x);
size_t ts_ui_config_cursor_from_point(const TsUiState *ui,
                                      TsConfigField field, int x);
TsUiConfigAction ts_ui_config_action_from_point(int x, int y);
int ts_ui_palette_entry_from_point(int x, int y);
int ts_ui_palette_tapehead_swatch_from_point(int x, int y);
int ts_ui_palette_channel_from_point(int x, int y, int *value);
TsUiPaletteAction ts_ui_palette_action_from_point(int x, int y);
TsUiLoadSelectionAction ts_ui_load_selection_action_from_point(int x, int y);
TsUiExchangeAction ts_ui_exchange_action_from_point(TsUiExchangeDialog dialog,
                                                     int x, int y);
TsUiDroneAction ts_ui_drone_action_from_point(int x, int y);
TsUiTransformAction ts_ui_transform_action_from_point(int x, int y);
int ts_ui_fm_button_from_point(int x, int y);
TsFmPage ts_ui_fm_page_from_point(int x, int y);
int ts_ui_fm_control_from_point(int x, int y);
int ts_ui_fm_voice_from_point(int x, int y);
int ts_ui_fm_voice_index(const TsUiState *ui, int column);
int ts_ui_fm_control_index(const TsUiState *ui, int column);
uint32_t ts_ui_fm_mutation_from_point(int x, int y);
TsUiFmAction ts_ui_fm_action_from_point(int x, int y);
TsUiFmAction ts_ui_fm_bank_action_from_point(int x, int y);
TsUiFmAction ts_ui_fm_full_action_from_point(int x, int y);
int ts_ui_fm_range_contains(int x, int y);
uint32_t ts_ui_direction_from_point(int fm, int x, int y);
int ts_ui_fm_pitch_root_contains(int x, int y);
int ts_ui_fm_pitch_scale_contains(int x, int y);
int ts_ui_transform_control_from_point(int x, int y);
int ts_ui_transform_mix_contains(int x, int y);
int ts_ui_transform_waveform_contains(int x, int y);
int ts_ui_amplitude_draw_toggle_contains(int x, int y);
int ts_ui_amplitude_draw_start_contains(int x, int y);
int ts_ui_amplitude_draw_local_x(int x);
TsUiTuneAction ts_ui_tune_action_from_point(int x, int y);
TsUiWaveAction ts_ui_wave_action_from_point(int x, int y);
TsUiCanvasAction ts_ui_canvas_action_from_point(int x, int y);
int ts_ui_capture_button_from_point(int x, int y);
int ts_ui_capture_channels_button_from_point(int x, int y);
int ts_ui_overdub_button_from_point(int x, int y);
int ts_ui_new_page_button_from_point(int x, int y);
int ts_ui_record_keep_button_from_point(int x, int y);
int ts_ui_monitor_button_from_point(int x, int y);
int ts_ui_logo_contains(int x, int y);
int ts_ui_fm_background_click_allowed(const TsUiState *ui, int x, int y);
int ts_ui_wheel_guard_accept(TsUiWheelGuard *guard, int target,
                             uint32_t now_ms);
void ts_ui_wheel_guard_interrupt(TsUiWheelGuard *guard, uint32_t now_ms);
void ts_ui_pointer_drag_begin(TsUiPointerDrag *drag, int target,
                              uint32_t button_mask);
void ts_ui_pointer_drag_cancel(TsUiPointerDrag *drag);
int ts_ui_pointer_drag_accept_motion(TsUiPointerDrag *drag, int target,
                                     uint32_t button_state);
int ts_ui_waveform_mode_contains(int x, int y);
int ts_ui_record_source_button_from_point(int x, int y);
int ts_ui_canvas_edge_from_point(int x, int y);
int ts_ui_drone_waveform_contains(int x, int y);
int ts_ui_drone_crossfade_handle_from_point(const TsUiState *ui, int x, int y);
TsUiSlider ts_ui_slider_from_point(const TsUiState *ui, int x, int y);
float ts_ui_tile_fade_normalized(int milliseconds);
int ts_ui_tile_fade_ms(float normalized);
int ts_ui_tile_fade_all_from_point(int x, int y);
int ts_ui_midi_learn_chord(int control_down, int shift_down);
int ts_ui_palette_cycle_entry(int entry, int amount);
int ts_ui_palette_cycle_channel(int channel, int amount);
TsConfigField ts_ui_config_cycle_field(TsConfigField field, int amount);
void ts_ui_begin_palette_edit(TsUiState *ui);
void ts_ui_finish_palette_edit(TsUiState *ui, int cancel);
int ts_ui_bank_slot_from_point(int x, int y);
int ts_ui_midi_target_from_point(const TsUiState *ui, int x, int y,
                                 char *target, size_t target_size);
int ts_ui_mosaic_live_contains(const TsUiState *ui,int x,int y);
void ts_ui_mosaic_live_origin(const TsUiState *ui,int *x,int *y);
void ts_ui_mosaic_live_circle_scale(const TsUiState *ui,double *x,double *y);
int ts_ui_mosaic_sequence_list(const TsUiState *ui,int *slots);
int ts_ui_mosaic_looper_circle(TsUiLooperCircle *,const TsUiState *,int width,int height);
void ts_ui_mosaic_looper_circle_free(TsUiLooperCircle *);
const char *ts_ui_mosaic_live_transport_command(int index);
const char *ts_ui_mosaic_live_help(const char *command);
const char *ts_ui_mosaic_live_command_at(const TsUiState *ui,int x,int y);
int ts_ui_recipe_slot_from_point(int x, int y);
int ts_ui_cdp_slot_from_point(int x, int y);
int ts_ui_cdp_page_from_point(int x, int y);
void ts_ui_refresh_cdp_catalog(TsUiState *ui);
int ts_ui_dsp_page_from_point(int x, int y);
TsUiBankAction ts_ui_bank_action(int right_button, unsigned modifiers);
int ts_ui_execute_bank_action(TsInstrument *instrument, int slot,
                              TsUiBankAction action,
                              char *error, size_t error_size);
int ts_ui_tape_action(int right_button, unsigned modifiers, TsPostEditKind *kind);
void ts_ui_cycle_panel(TsUiState *ui);
TsUiPanel ts_ui_panel(const TsUiState *ui);
void ts_ui_select_panel(TsUiState *ui, TsUiPanel panel);
int ts_ui_transform_auto_audition_allowed(const TsUiState *ui);
TsUiLoopCommand ts_ui_loop_command(const TsUiState *ui, int shift_pressed);
int ts_ui_loop_transport_can_stop(const TsUiState *ui, int force);
int ts_ui_space_plays_selection(const TsInstrument *instrument);
void ts_ui_reset_parent_view(TsUiState *ui, size_t frames);
int ts_ui_zoom_parent_view(TsUiState *ui, size_t frames, size_t anchor,
                           float anchor_ratio, float scale);
int ts_ui_pan_parent_view(TsUiState *ui, size_t frames, ptrdiff_t amount);
size_t ts_ui_parent_frame_from_x(const TsUiState *ui, size_t frames, int x, int width);
void ts_ui_reset_import_view(TsUiState *ui, size_t frames);
void ts_ui_performance_hover(TsUiState *ui, int x, int y, uint32_t now, int blocked);
int ts_ui_zoom_import_view(TsUiState *ui, size_t frames, size_t anchor,
                           float anchor_ratio, float scale);
int ts_ui_pan_import_view(TsUiState *ui, size_t frames, ptrdiff_t amount);
size_t ts_ui_import_frame_from_view_x(const TsUiState *ui, size_t frames,
                                      int x);

#endif
