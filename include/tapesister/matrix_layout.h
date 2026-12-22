#ifndef TAPESISTER_MATRIX_LAYOUT_H
#define TAPESISTER_MATRIX_LAYOUT_H

#include "tapesister/routing_matrix.h"
#include "tapesister/mosaic_gallery.h"
#include "tapesister/sister_tracker.h"

/* Presentation metadata only. Neither the graph nor the audio callback reads it.
   Tracks and fixed buses use their index; tiles/cards/effect instances use their stable identity. */
enum { TS_MATRIX_LAYOUT_PAGES=1024,
       TS_MATRIX_LAYOUT_ROWS=TS_TRACKER_LANES+TS_MATRIX_LAYOUT_PAGES*TS_BANK_SLOT_COUNT+TS_MATRIX_ROWS+TS_MOSAIC_EVENTS };
/* Keep room for all processors and interface endpoints even when the player
   has positioned the full complement of individual track/tile/card sources. */
enum { TS_FX_CANVAS_SOURCE_POSITIONS=TS_GALLERY_LIMIT*TS_MOSAIC_EVENTS+256,
       TS_FX_CANVAS_POSITIONS=TS_FX_CANVAS_SOURCE_POSITIONS+TS_MATRIX_ROWS+TS_MATRIX_DESTINATIONS };
enum { TS_FX_CANVAS_SPLIT_MIN=640, TS_FX_CANVAS_SPLIT_DEFAULT=1000, TS_FX_CANVAS_SPLIT_MAX=1040 };
/* Zero scale is the legacy/default size; saved custom sizes use .25..4. */
typedef struct { uint64_t id; int kind; float x,y,scale; uint64_t canvas; uint32_t color; char name[64]; uint32_t group; int grid_sized; } TsFxCanvasPosition;
enum { TS_FX_LABEL_LIMIT=64, TS_FX_LABEL_TEXT=256 };
typedef struct {float x,y,scale;char text[TS_FX_LABEL_TEXT];uint32_t group;} TsFxCanvasLabel;
enum { TS_FX_HEADING_LIMIT=TS_GALLERY_LIMIT+1 };
/* Canvas zero is OTHER SOURCES. Empty text remembers a deleted heading. */
typedef struct {uint64_t canvas;TsFxCanvasLabel label;} TsFxCanvasHeading;
/* Presentation-only endpoint for the inherited Mosaic bus, never an audio port. */
enum { TS_FX_MOSAIC_BUS=TS_MATRIX_DESTINATIONS, TS_FX_DESTINATIONS, TS_FX_CABLE_STYLES=2048 };
typedef struct {uint64_t source,canvas;int kind,destination;uint32_t target,color;} TsFxCableStyle;
enum { TS_FX_GROUP_LIMIT=64, TS_PANEL_SLOTS=8 };
enum { TS_PANEL_EMPTY,TS_PANEL_KNOB,TS_PANEL_XY,TS_PANEL_SWITCH,TS_PANEL_METER,TS_PANEL_WAVE,TS_PANEL_KINDS };
typedef struct {
    uint64_t patch;
    uint32_t target;
    uint8_t type,kind,x,y;
} TsPanelControl;
typedef struct {uint32_t id,color;float x,y,w,h,opacity;char name[48];unsigned char folded;TsPanelControl panel[TS_PANEL_SLOTS];} TsFxCanvasGroup;
typedef struct {
    int group_count;TsFxCanvasGroup groups[TS_FX_GROUP_LIMIT];
    uint64_t row_id[TS_MATRIX_LAYOUT_ROWS];
    unsigned char row_kind[TS_MATRIX_LAYOUT_ROWS];
    int row_count;
    unsigned char column[TS_MATRIX_DESTINATIONS];
    /* View metadata; stable effect IDs survive removal and slot reuse. */
    int canvas_count,canvas_view,canvas_straight,canvas_snap,canvas_split,canvas_flow,canvas_snap_ports;
    uint32_t canvas_flow_color;
    float canvas_x,canvas_y,canvas_zoom;
    TsFxCanvasPosition canvas[TS_FX_CANVAS_POSITIONS];
    int label_count;
    TsFxCanvasLabel labels[TS_FX_LABEL_LIMIT];
    int heading_count;TsFxCanvasHeading headings[TS_FX_HEADING_LIMIT];
    int cable_count;TsFxCableStyle cables[TS_FX_CABLE_STYLES];
} TsMatrixLayout;

TsFxCanvasGroup *ts_matrix_layout_group(TsMatrixLayout *layout,uint32_t id);
void ts_matrix_layout_default(TsMatrixLayout *layout);
int ts_matrix_layout_valid(const TsMatrixLayout *layout);
int ts_matrix_layout_write(FILE *file,const TsMatrixLayout *layout);
int ts_matrix_layout_read(TsMatrixLayout *layout,const char *key,const char *value);
int ts_matrix_layout_rename_movement(TsMatrixLayout *,TsMosaicGallery *,int,
    const char *,char *,size_t);
#endif
