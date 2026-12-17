#ifndef TAPESISTER_FX_RACK_H
#define TAPESISTER_FX_RACK_H
#include "tapesister/routing_matrix.h"

/* A cable endpoint is either an original row/column or a persistent card
   identity. A key on a new compressor is a separate input, never a port
   number in the old sidechain, speaker or device ranges. */
typedef int64_t TsRackPort;
enum { TS_RACK_BASE=TS_MATRIX_DESTINATIONS };
static inline TsRackPort ts_rack_port(uint32_t id) {return (TsRackPort)TS_RACK_BASE+id;}
typedef struct {
    TsRackPort from,to;
    int key,gain;
} TsRackCable;
typedef struct {
    const TsMatrixEffectControls *fx;
    int insert; /* -1 for a freely patched card, otherwise after this row */
    uint64_t needs; /* ONLY original processor rows. No bit per dynamic card. */
    int connected;
} TsRackCard;
typedef struct TsFxRack {
    int count,links;
    TsRackCard *card;
    TsRackCable *cable;
    int *order;
    uint64_t incoming[TS_MATRIX_PROCESSOR_END];
    unsigned roots;
    int sealed;
} TsFxRack;
static inline int ts_rack_count(const TsMatrixControls *c)
{return c && c->rack?c->rack->count:0;}
int ts_rack_find(const TsFxRack *rack,TsRackPort port);
int ts_rack_source(const TsMatrixControls *c,int row);
int ts_rack_insert(TsMatrixControls *c,uint32_t id,int row);
int ts_rack_connect(TsMatrixControls *c,TsRackPort from,TsRackPort to,int key,int gain);
int ts_rack_gain(const TsFxRack *rack,TsRackPort from,TsRackPort to,int key);
int ts_rack_edit(TsMatrixControls *c,const TsMatrixEffectControls *fx);
int ts_rack_remove(TsMatrixControls *c,uint32_t id);
int ts_rack_add(TsMatrixControls *c,int type,const TsSunVoxControls *patch);
int ts_rack_has(const TsMatrixControls *c,int type);
int ts_rack_uses(const TsMatrixControls *c,int row);
int ts_rack_clear(TsMatrixControls *c);
struct TsMatrixEffects;
void ts_rack_start(struct TsMatrixEffects *,unsigned frames);
void ts_rack_row(struct TsMatrixEffects *,int row,TsStereoFrame *,unsigned frames);
void ts_rack_flush(struct TsMatrixEffects *,int row,TsSourceRouteMix *,unsigned frames);
#endif
