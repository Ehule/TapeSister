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
    int key,gain,delayed;
} TsRackCable;
typedef struct {
    const TsMatrixEffectControls *fx;
    int insert; /* -1 for a freely patched card, otherwise after this row */
    uint64_t needs; /* ONLY original processor rows. No bit per dynamic card. */
    int connected,pan,width;
} TsRackCard;
typedef struct TsFxRack {
    int count,links;
    TsRackCard *card;
    TsRackCable *cable;
    int *order;
    /* One-based cable indices by source. Zero terminates each list. */
    int *heads,*next;
    uint64_t incoming[TS_MATRIX_PROCESSOR_END];
    unsigned roots;
    int sealed;
} TsFxRack;
static inline int ts_rack_count(const TsMatrixControls *c)
{return c && c->rack?c->rack->count:0;}
/* Canvas ports are temporary lookup keys. Project files retain the original
   I/O numbers and use permanent effect IDs for all extra audio and key pins. */
enum { TS_FX_FIRST_PORT=TS_MATRIX_DESTINATIONS+1 };
static inline int ts_fx_limit(const TsMatrixControls *c)
{return TS_MATRIX_EFFECT_CAPACITY+ts_rack_count(c);}
static inline int ts_fx_ports(const TsMatrixControls *c)
{return TS_FX_FIRST_PORT+2*ts_rack_count(c);}
static inline int ts_fx_slot(int port)
{return port>=TS_FX_FIRST_PORT?TS_MATRIX_EFFECT_CAPACITY+(port-TS_FX_FIRST_PORT)/2:ts_matrix_effect_index(port);}
static inline int ts_fx_port(int slot)
{return slot<TS_MATRIX_EFFECT_CAPACITY?TS_MATRIX_EFFECT_BASE+slot:TS_FX_FIRST_PORT+2*(slot-TS_MATRIX_EFFECT_CAPACITY);}
static inline int ts_fx_key(int port)
{return port>=TS_FX_FIRST_PORT?port+1:ts_matrix_sidechain_for(port);}
static inline int ts_fx_is_key(int port)
{return port>=TS_FX_FIRST_PORT?((port-TS_FX_FIRST_PORT)&1):port==TS_MATRIX_SIDECHAIN ||
    (port>=TS_MATRIX_EFFECT_SC_BASE && port<TS_MATRIX_INSTANCE_DESTINATIONS);}
static inline int ts_fx_active(const TsMatrixControls *c,int dest)
{
    if(dest<TS_FX_FIRST_PORT)return ts_matrix_destination_active(c,dest);
    const TsMatrixEffectControls *v=ts_matrix_effect_at(c,ts_fx_slot(dest));
    return v && (ts_fx_is_key(dest)?v->type==TS_MATRIX_FX_COMPRESSOR || v->type==TS_MATRIX_FX_MODULATOR:
                  v->type!=TS_MATRIX_FX_MODULATOR);
}
static inline TsRackPort ts_fx_address(const TsMatrixControls *c,int port)
{
    if(port<TS_FX_FIRST_PORT)return port;
    const TsMatrixEffectControls *v=ts_matrix_effect_at(c,ts_fx_slot(port));
    return v?ts_rack_port(v->id):-1;
}
int ts_fx_find(const TsMatrixControls *,uint32_t);
int ts_fx_set(TsMatrixControls *,int,const TsMatrixEffectControls *);
int ts_fx_gain(const TsMatrixControls *,int,int);
int ts_fx_connect(TsMatrixControls *,int,int,int);
int ts_fx_patch(TsMatrixControls *,int,int,int,int);
int ts_fx_pan(TsMatrixControls *,int,int,int);
int ts_fx_delayed(const TsMatrixControls *,int,int);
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
TsFxMixScratch *ts_rack_scratch(const struct TsMatrixEffects *);
void ts_rack_start(struct TsMatrixEffects *,unsigned frames,TsSourceRouteMix *);
void ts_rack_row(struct TsMatrixEffects *,int row,TsStereoFrame *,unsigned frames);
void ts_rack_flush(struct TsMatrixEffects *,int row,TsSourceRouteMix *,unsigned frames);
#endif
