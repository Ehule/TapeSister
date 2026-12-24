#ifndef TAPESISTER_ROUTING_MATRIX_H
#define TAPESISTER_ROUTING_MATRIX_H
#include "tapesister/source_route.h"
#include "tapesister/matrix_effect_types.h"
#include <stdio.h>

/* Saved IDs 0..6 are the original processors, destinations 7..14 are physical
   outputs. Source rows 7..14 are the original inputs/buses. Compressor is
   appended at row/destination 15; 16 is a detector-only destination and,
   independently, the TrackSister source bus row. Destination IDs are unchanged.
   TS_MATRIX_NODES remains the legacy output/input offset, not a node count. */
enum { TS_MATRIX_MAIN, TS_MATRIX_SISTER, TS_MATRIX_PRISM, TS_MATRIX_BOARD,
       TS_MATRIX_FALLOUT, TS_MATRIX_EQ, TS_MATRIX_LIMITER, TS_MATRIX_NODES };
enum { TS_MATRIX_INPUTS=TS_AUDIO_PAIR_CAPACITY, TS_MATRIX_OUTPUTS=TS_AUDIO_PAIR_CAPACITY,
       TS_MATRIX_FM=11, TS_MATRIX_LINK, TS_MATRIX_MOSAIC, TS_MATRIX_TILES,
       TS_MATRIX_COMPRESSOR, TS_MATRIX_TRACKER, TS_MATRIX_SHARED_ROWS, TS_MATRIX_SIDECHAIN=16,
       TS_MATRIX_EFFECT_BASE=17, TS_MATRIX_PROCESSOR_END=33,
       TS_MATRIX_EXTRA_INPUT_BASE=33, TS_MATRIX_TESSA=TS_MATRIX_EXTRA_INPUT_BASE+TS_AUDIO_PAIR_CAPACITY-4,
       TS_TESSA_OUTPUTS=3, TS_MATRIX_ROWS=TS_MATRIX_TESSA+TS_TESSA_OUTPUTS,
       TS_MATRIX_EFFECT_SC_BASE=33,
       TS_MATRIX_PROCESSORS=8+TS_MATRIX_EFFECT_CAPACITY, TS_MATRIX_DELAY=64, TS_MATRIX_NAME=24 };
enum { TS_MATRIX_HEADROOM_AUTO, TS_MATRIX_HEADROOM_FLOAT, TS_MATRIX_HEADROOM_CLIP };
typedef struct {
    int enabled, feedback;
    /* Imported serial effects retain their full dry/wet output. Bit MAIN
       retains the ordinary program input ceiling; other nodes stay wet-only. */
    unsigned serial_mask;
    /* AUTO preserves historical files. Overrides change MAIN headroom only,
       independently of imported processor laws and source-send plumbing. */
    int main_headroom;
    /* Explicit full-signal pedalboard mode; independent of legacy imports. */
    int board_insert;
    TsSourceRoute row[TS_MATRIX_ROWS];
    uint64_t delayed[TS_MATRIX_ROWS];
    uint32_t next_effect_id;
    /* Original 16 ports keep their exact file and routing meaning. Further
       cards are immutable value snapshots shared by the UI, undo and save. */
    TsMatrixEffectControls effect[TS_MATRIX_EFFECT_CAPACITY];
    const struct TsFxRack *rack;
    char input_name[TS_MATRIX_INPUTS][TS_MATRIX_NAME];
    char output_name[TS_MATRIX_OUTPUTS][TS_MATRIX_NAME];
} TsMatrixControls;
static inline int ts_matrix_main_clip(const TsMatrixControls *c)
{return c && (c->main_headroom==TS_MATRIX_HEADROOM_CLIP ||
    (c->main_headroom==TS_MATRIX_HEADROOM_AUTO && (c->serial_mask&(1u<<TS_MATRIX_MAIN))));}
typedef struct {
    TsMatrixControls controls;
    struct TsMatrixEffects *effects; /* borrowed for the current runtime render */
    TsSourceRouteVoice voice[TS_MATRIX_ROWS];
    int order[TS_MATRIX_PROCESSORS], ready;
    /* Prepared on graph edits. Runtime still honors retiring route slews. */
    uint16_t processors[TS_MATRIX_PROCESSORS];
    unsigned processor_count, edge_count;
    struct { uint16_t source,destination; float gain,left,right; }
        edges[TS_MATRIX_PROCESSORS*TS_MATRIX_INSTANCE_DESTINATIONS];
    uint16_t sources[TS_MATRIX_ROWS];unsigned source_count,input_pairs;
    int tessa_send,tessa_feedback;
    int tessa_patched; /* Compiled on graph edits, never scan the rack in ASIO. */
    unsigned position;
    TsStereoFrame history[TS_MATRIX_ROWS][TS_MATRIX_DELAY];
    float input_peak[TS_MATRIX_DESTINATIONS], output_peak[TS_MATRIX_ROWS], decay;
    float board_insert_current, main_clip_current, mode_follow;
    unsigned main_clip_remaining;
    float hardware_peak[TS_MATRIX_OUTPUTS]; /* After OUT gain and hardware guard. */
    TsStereoFrame output[TS_MATRIX_OUTPUTS], sidechain, spatial_input;
    uint64_t output_destinations[3]; /* Previous frame's owned physical outputs. */
    float speaker_output[TS_SOURCE_SPEAKERS];
} TsRoutingMatrix;
typedef TsStereoFrame (*TsMatrixProcess)(void *,int,TsStereoFrame);
/* Bounded by the existing feedback delay: every feedback read in a span
   precedes the corresponding history write. Caller owns all scratch. */
typedef struct {
    TsStereoFrame output[TS_MATRIX_OUTPUTS], spatial_input;
    float speaker_output[TS_SOURCE_SPEAKERS];
} TsMatrixOutput;
typedef struct {
    TsSourceRouteMix sums[TS_MATRIX_DELAY];
    TsStereoFrame live[TS_MATRIX_DELAY][TS_MATRIX_ROWS-TS_MATRIX_NODES];
    TsMatrixOutput result[TS_MATRIX_DELAY];
} TsMatrixSpan;
typedef void (*TsMatrixProcessSpan)(void *,int,const TsStereoFrame *,
    const TsStereoFrame *,TsStereoFrame *,unsigned);
/* Stable topology only; callers split at control/engine boundaries. Unlike
   the frame API, processors must not depend on other nodes' mutable state. */
void ts_matrix_process_span(TsRoutingMatrix *m,TsMatrixSpan *span,unsigned frames,
    TsMatrixProcessSpan fn,void *context);
unsigned ts_matrix_span_limit(const TsRoutingMatrix *m,unsigned requested);
/* Only the original processor/sidechain destinations can be feedback edges. */
static inline uint64_t ts_matrix_feedback_bit(int d)
{ return d>=0 && d<TS_MATRIX_INSTANCE_DESTINATIONS ? UINT64_C(1)<<d : 0; }
int ts_matrix_tessa_patched(const TsMatrixControls *c);
void ts_matrix_default(TsMatrixControls *c);
int ts_matrix_valid(const TsMatrixControls *c);
/* Returns 0 for an unapproved loop, -1 for invalid arguments, 1 on success. */
int ts_matrix_connect(TsMatrixControls *c,int row,int destination,int gain);
void ts_matrix_cut_feedback(TsMatrixControls *c);
void ts_matrix_init(TsRoutingMatrix *m);
int ts_matrix_set(TsRoutingMatrix *m,const TsMatrixControls *c,unsigned rate);
/* Live edits slew the MAIN compatibility clamp. Activation and changed laws
   still snap through ts_matrix_set(); project recall also resets the fade. */
int ts_matrix_set_live(TsRoutingMatrix *m,const TsMatrixControls *c,unsigned rate);
void ts_matrix_process(TsRoutingMatrix *m,TsSourceRouteMix *sums,
    const TsStereoFrame live[TS_MATRIX_ROWS-TS_MATRIX_NODES],TsMatrixProcess fn,void *context);
/* Same processing/order, with complete graph ownership metadata in sums.
   Newly disconnected output pairs are explicitly cleared on their next frame. */
void ts_matrix_process_sparse(TsRoutingMatrix *m,TsSourceRouteMix *sums,
    const TsStereoFrame live[TS_MATRIX_ROWS-TS_MATRIX_NODES],TsMatrixProcess fn,void *context);
int ts_matrix_write(FILE *f,const TsMatrixControls *c);
int ts_matrix_read(TsMatrixControls *c,const char *key,const char *value);
const char *ts_matrix_node_name(int node);
/* IDs 0..14 retain their original saved meaning. New ports are appended. */
/* Pair indices are zero based; these functions preserve every pre-I/O ID. */
static inline int ts_matrix_input_row(int pair)
{return pair<4?TS_MATRIX_NODES+pair:TS_MATRIX_EXTRA_INPUT_BASE+pair-4;}
static inline int ts_matrix_input_pair(int row)
{return row>=TS_MATRIX_NODES && row<11?row-TS_MATRIX_NODES:row>=TS_MATRIX_EXTRA_INPUT_BASE && row<TS_MATRIX_TESSA?row-TS_MATRIX_EXTRA_INPUT_BASE+4:-1;}
static inline int ts_matrix_output_destination(int pair)
{return pair<8?TS_MATRIX_NODES+pair:TS_MATRIX_EXTRA_OUTPUT_BASE+pair-8;}
static inline int ts_matrix_output_pair(int destination)
{return destination>=TS_MATRIX_NODES && destination<15?destination-TS_MATRIX_NODES:destination>=TS_MATRIX_EXTRA_OUTPUT_BASE && destination<TS_MATRIX_DESTINATIONS?destination-TS_MATRIX_EXTRA_OUTPUT_BASE+8:-1;}
int ts_matrix_is_processor(int id);
int ts_matrix_is_output(int id);
int ts_matrix_processor(int index);
int ts_matrix_effect_index(int node);
int ts_matrix_sidechain_for(int node);
int ts_matrix_destination_active(const TsMatrixControls *c,int destination);
int ts_matrix_effect_add(TsMatrixControls *c,int type);
/* Only for operations explicitly targeting the original packed ports. */
int ts_matrix_port_add(TsMatrixControls *c,int type);
int ts_matrix_effect_count(const TsMatrixControls *c);
const TsMatrixEffectControls *ts_matrix_effect_at(const TsMatrixControls *c,int slot);
int ts_matrix_order(const TsMatrixControls *c,int *out);
void ts_matrix_effect_remove(TsMatrixControls *c,int slot);
/* Translate a source's old routing into the matrix without changing the source. */
TsSourceRoute ts_matrix_source_route(TsSourceRoute route);
#endif
