#ifndef TS_COUNTERWEIGHT_PATCH_H
#define TS_COUNTERWEIGHT_PATCH_H
#include <stdint.h>
#include <stdio.h>

enum { CW_INSTRUMENT, CW_FILTER, CW_HYBRID, CW_ROUTES };
enum { CW_NATIVE, CW_GENERATE, CW_LIBRARY, CW_SOURCES };
enum { CW_LEVEL_OFF, CW_LEVEL_NEW, CW_LEVEL_VARY, CW_LEVEL_MODES };
enum { CW_SLOTS=12, CW_DEFAULT_LEVEL=32 };
/* Keep 0 and 1 compatible with the original quiet_robot toggle. */
enum { CW_HITS_ON, CW_AVATAR_OFF, CW_ALL_HITS_OFF, CW_HIT_MODES };
enum { CW_ACTOR_CAT, CW_ACTOR_SASNA, CW_ACTOR_ZOYA, CW_ACTORS };
typedef struct {
    uint32_t seed,parent[CW_SLOTS],variation[CW_SLOTS];
    uint64_t reference[CW_SLOTS]; /* Tile ID or, when marked, Mosaic event ID. */
    unsigned short locked,cards;
    unsigned char source;
} TsCwBankRecipe;

/* Reopen a playable starting point. Never put solver state, pointers to
   samples, running transports or the live score in graph snapshots. */
typedef struct {
    TsCwBankRecipe bank;
    uint32_t puzzle_seed,stage;
    unsigned char route,balance;
    unsigned char campaign,match,clock_mode,pace,root,scale,octave,fm_octave;
    unsigned char tone,floor,bpm,fade,pin,quiet,clean,level,resonance,blend,per_level;
} TsCwPatch;
void ts_cw_patch_default(TsCwPatch *);
int ts_cw_patch_valid(const TsCwPatch *);
int ts_cw_patch_write(FILE *,const char *,const TsCwPatch *);
int ts_cw_patch_read(TsCwPatch *,const char *);
#endif
