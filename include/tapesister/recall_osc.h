#ifndef TAPESISTER_RECALL_OSC_H
#define TAPESISTER_RECALL_OSC_H
#include <stdint.h>
#include "spectral.h"
/* Open/send/close only on the UI thread. Host is a numeric IPv4 address. */
typedef struct TsRecallSocket TsRecallSocket;
TsRecallSocket *ts_recall_open(const char *host,unsigned port);
int ts_recall_send(TsRecallSocket *,uint32_t id,uint32_t session,uint32_t seq,
                   uint32_t total,uint32_t hits,float level);
int ts_recall_transport(TsRecallSocket *,uint32_t session,uint32_t sequence,
                        int source,int playing,uint32_t position_ms,uint32_t duration_ms);
int ts_recall_project(TsRecallSocket *,uint32_t session,uint32_t seq,uint32_t cycles,
                      const uint8_t *grid,uint8_t rms,uint8_t brightness,uint8_t amount,int automatic);
typedef struct {
    uint32_t sequence;
    int count;
    uint8_t seen[144];
    uint32_t rgb[TS_SP_PIXELS];
} TsRecallPreview;
int ts_recall_request_preview(TsRecallSocket *s,uint32_t session,uint32_t seq);
int ts_recall_preview_part(TsRecallPreview *state,uint32_t seq,uint32_t part,
                           const uint8_t data[1152],TsSpectralPhoto *photo);
int ts_recall_receive(TsRecallSocket *s,uint32_t session,uint32_t sent,uint32_t *last,
                      uint8_t *grid,TsRecallPreview *state,TsSpectralPhoto *photo);
int ts_recall_ingest(TsRecallSocket *,uint32_t session,uint32_t sent,uint32_t *last,uint8_t *grid);
void ts_recall_close(TsRecallSocket *);
#endif
