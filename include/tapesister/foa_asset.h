#ifndef TAPESISTER_FOA_ASSET_H
#define TAPESISTER_FOA_ASSET_H
#include "tapesister/spatial_source.h"
/* Immutable, confirmed first-order field, separate from the stereo engine.
   Stored in source order, float32 little-endian, without clipping/normalizing.
   The original recording's file bytes/ancillary metadata are not duplicated. */
#define TS_FOA_ASSET_LIMIT ((size_t)1024*1024*1024)
size_t ts_foa_asset_bytes(const TsNativeAudio *a);
int ts_foa_asset_clone(TsNativeAudio *out,const TsNativeAudio *a);
int ts_foa_asset_equal(const TsNativeAudio *a,const TsNativeAudio *b);
uint64_t ts_foa_asset_hash(const TsNativeAudio *a);
/* Caller owns stream; read is transactional. No audio-thread I/O. */
int ts_foa_asset_write(FILE *f,const TsNativeAudio *a);
int ts_foa_asset_read(FILE *f,size_t limit,TsNativeAudio *out);
#endif
