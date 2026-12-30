#ifndef TAPESISTER_TAPEHEAD_EMBED_H
#define TAPESISTER_TAPEHEAD_EMBED_H
#include <SDL2/SDL.h>
#include "tapesister/sample_pages.h"
#include "tapesister/ui.h"
#include "tapesister/note_event.h"

#include "tapesister/tapehead_actions.h"
typedef struct {
    SDL_Window *window;
    void *context;
    void (*lock)(void *context);
    void (*unlock)(void *context);
    void (*present)(void *context, const uint32_t *pixels);
} TsTapeHeadHost;
int ts_tapehead_init(const TsTapeHeadHost *host, unsigned rate, char *error, size_t size);
void ts_tapehead_close(void);
int ts_tapehead_sync(TsSamplePages *pages, const TsInstrument *active, unsigned rate,
                     char *error, size_t size);
/* UI service: refresh tile bindings without serializing/hashing the score.
   Explicit sync and a suspended workspace still check for host replacements. */
int ts_tapehead_refresh(TsSamplePages *pages, const TsInstrument *active, unsigned rate,
                        char *error, size_t size);
int ts_tapehead_event(const SDL_Event *event, int x, int y);
void ts_tapehead_tick(void);
void ts_tapehead_service(int draw);
/* UI suspended its periodic sync; export must preserve a pending host load. */
void ts_tapehead_suspend_sync(void);
/* After a successful host project replacement, even if its bytes match the
   last checkpoint. Uncheckpointed live edits must not overwrite a reload. */
void ts_tapehead_project_replaced(void);
void ts_tapehead_project_saved(const TsSisterTracker *tracker);
int ts_tapehead_project_dirty(const TsSisterTracker *tracker);
void ts_tapehead_theme_apply(const TsPalette *palette);
void ts_tapehead_status(const TsUiState *host_ui,unsigned capture);
void ts_tapehead_focus_lost(void);
int ts_tapehead_midi(const TsMidiEvent *event,int allow_note_on);
void ts_tapehead_stop(void);
/* Caller holds ts_tapehead_host_lock across the complete transport group. */
int ts_tapehead_transport_locked(int command); /* 0 pause at row, 1 play/resume, 2 rewind */
const uint32_t *ts_tapehead_frame(void);
/* Cached 128x128 ARGB portrait and its native 632x400 rectangle; zero if hidden. */
unsigned ts_tapehead_logo(const uint32_t **pixels,SDL_Rect *rect);
struct TsMatrixEffects;
const float *ts_tapehead_render_link(unsigned frames,unsigned rate,struct TsMatrixEffects *effects);
const float *ts_tapehead_render(unsigned frames, unsigned rate);
void ts_tapehead_route_outputs(unsigned available);
const TsSourceRouteMix *ts_tapehead_clean_render(void);
TsStereoFrame ts_tapehead_tessa_frame(unsigned frame);
void ts_tapehead_routes_changed(TsTileId tile,TsSourceRoute route);
/* After a project-wide source reset, update tile caches and track routes once. */
void ts_tapehead_all_routes_changed(TsSourceRoute route);
void ts_tapehead_refresh_routes(TsSamplePages *pages,TsInstrument *bank);
int ts_tapehead_action(void);
int ts_tapehead_running(void);
int ts_tapehead_select_pattern(TsPatternId id);
int ts_tapehead_transport_keys_allowed(void);
int ts_tapehead_following(void);
int ts_tapehead_live_editing(void);
int ts_tapehead_block_active(void);
typedef struct {
    int ready, playing, order, pattern, row, bpm, score_bpm, ticks_per_row, channels;
    int performance_solo, block_loop;
    uint32_t score_mutes, performance_mutes;
} TsTapeHeadPerformance;
/* Fixed, non-consuming UI snapshot. Caller holds the host audio lock; never
   exports/hashes a score or consumes the Matrix's activity meters. */
void ts_tapehead_performance_locked(TsTapeHeadPerformance *status);
unsigned ts_tapehead_capture_flags(unsigned frame);
unsigned ts_tapehead_tempo(unsigned frame); /* Audio-thread, most recently rendered block. */
/* Audio-block boundary: zero restores local score timing without rewriting it. */
void ts_tapehead_clock(unsigned bpm);
double ts_tapehead_native_quarter(unsigned bpm);
/* Caller holds host exclusion. Explicit native order/row locate; keep playback. */
int ts_tapehead_locate_locked(unsigned order,unsigned row);
/* Stopped editor only. Zero-based coordinates. Caller holds host exclusion. */
int ts_tapehead_focus_cell_locked(unsigned order,unsigned pattern_index,unsigned row,unsigned channel);
int ts_tapehead_module_audition(void);
void ts_tapehead_set_module_audition(int on);
int ts_tapehead_selected_instrument(void);
TsTileId ts_tapehead_canvas_tile(void); /* UI consumes the double-click target. */
void ts_tapehead_audio_span(unsigned offset,unsigned frames,int seam);
/* UI-thread checkpoint for persistence/host views, not a per-note operation.
   Owns its short audio lock; callers must not wrap it in an outer audio lock. */
int ts_tapehead_export(TsSisterTracker *tracker, char *error, size_t size);
/* Internal callbacks used only by the imported application sources. */
void ts_tapehead_host_lock(void);
void ts_tapehead_host_unlock(void);
void ts_tapehead_host_present(void);
void ts_tapehead_host_mouse(const SDL_Event *event);
void ts_tapehead_host_redraw(void);
/* UI-only: combine the last synced source pan with the resolved clean route. */
void ts_tapehead_scope_source(int lane,uint64_t tile_id,unsigned route_index);
int ts_tapehead_scope_pan(int lane,int source_pan);
/* Small fixed snapshots; caller holds the existing host audio lock. Tile
   activity follows inherited routing, while every sounding track lights. */
enum { TS_TAPEHEAD_ROUTE_ACTIVITY_COUNT=129*16 };
void ts_tapehead_take_route_activity(TsRouteActivity tracks[TS_TRACKER_LANES],
    TsRouteActivity tiles[TS_TAPEHEAD_ROUTE_ACTIVITY_COUNT]);
void ts_tapehead_request(int action);
void ts_tapehead_show_config(void);
int ts_tapehead_config_visible(void);
int ts_tapehead_interpolation_active(void);
int ts_tapehead_preferences_load(const char *path,char *error,size_t size);
int ts_tapehead_preferences_save(const char *path,char *error,size_t size);
int ts_tapehead_palette_import(const char *path,char *error,size_t size);
int ts_tapehead_palette_export(const char *path,char *error,size_t size);
/* Stage XM, MOD or IT without changing the current score or tiles. The caller
   owns the returned pages and installs them only after successful validation. */
int ts_tapehead_module_prepare(const char *path,TsSamplePages *staged,char *error,size_t size);
int ts_tapehead_xm_save(const char *path,char *error,size_t size);
#endif
