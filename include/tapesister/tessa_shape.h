#ifndef TAPESISTER_TESSA_SHAPE_H
#define TAPESISTER_TESSA_SHAPE_H
#include <stdint.h>
#include <stdio.h>
/* 12 seconds at 25 Hz. Bytes encode sqrt(amplitude), never audio or phase.
   Bin k corresponds to k * 48000 / 2048 Hz regardless of the output device. */
enum { TS_TESSA_FRAMES=300, TS_TESSA_BINS=1024, TS_TESSA_PROMPT=240,
       TS_TESSA_BYTES=TS_TESSA_FRAMES*TS_TESSA_BINS };
typedef struct {
    uint32_t seed;
    char prompt[TS_TESSA_PROMPT+1];
    uint8_t levels[TS_TESSA_BYTES];
} TsTessaShape;
/* Snapshots carry small, stable handles. Zero means no shape. */
uint32_t ts_tessa_intern(const TsTessaShape *shape);
const TsTessaShape *ts_tessa_get(uint32_t handle);
int ts_tessa_write(FILE *f,const char *prefix,int slot,uint32_t handle);
/* Discard a partial record at file boundaries, including early exits. */
void ts_tessa_read_reset(void);
int ts_tessa_read(uint32_t *handle,const char *row,const char *hex);
#endif
