#ifndef TS_PCM_CACHE_H
#define TS_PCM_CACHE_H
#include <stdio.h>
/* Ownership passes to the caller on success. Release via ts_sample_free. */
FILE *ts_pcm_temp(void);
float *ts_pcm_map(FILE *file, size_t bytes);
float *ts_pcm_clone_view(const float *data,size_t bytes);
void ts_pcm_release(float *data);
#endif
