#ifndef TS_COUNTERWEIGHT_PATCH_H
#define TS_COUNTERWEIGHT_PATCH_H
#include <stdint.h>
#include <stdio.h>

/* Reopen a playable starting point. Never put solver state, pointers to
   samples, running transports or the live score in graph snapshots. */
typedef struct {
    uint32_t puzzle_seed,stage;
    unsigned char campaign,match,clock_mode,pace,root,scale,octave,fm_octave;
    unsigned char tone,floor,bpm,fade,pin,quiet,clean,level,resonance,blend;
} TsCwPatch;
void ts_cw_patch_default(TsCwPatch *);
int ts_cw_patch_valid(const TsCwPatch *);
int ts_cw_patch_write(FILE *,const char *,const TsCwPatch *);
int ts_cw_patch_read(TsCwPatch *,const char *);
#endif
