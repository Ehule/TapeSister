#ifndef TAPESISTER_RECALL_OSC_H
#define TAPESISTER_RECALL_OSC_H
#include <stdint.h>
/* Open/send/close only on the UI thread. Host is a numeric IPv4 address. */
typedef struct TsRecallSocket TsRecallSocket;
TsRecallSocket *ts_recall_open(const char *host,unsigned port);
int ts_recall_send(TsRecallSocket *,uint32_t id,uint32_t session,uint32_t seq,
                   uint32_t total,uint32_t hits,float level);
int ts_recall_project(TsRecallSocket *,uint32_t session,uint32_t seq,uint32_t cycles,
                      const uint8_t *grid,uint8_t rms,uint8_t brightness,uint8_t amount,int automatic);
int ts_recall_ingest(TsRecallSocket *,uint32_t session,uint32_t sent,uint32_t *last,uint8_t *grid);
void ts_recall_close(TsRecallSocket *);
#endif
