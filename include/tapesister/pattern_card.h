#ifndef TAPESISTER_PATTERN_CARD_H
#define TAPESISTER_PATTERN_CARD_H
#include "tapesister/audition.h"
#include "tapesister/shared_memory.h"
#include "tapesister/sister_tracker.h"
struct TsSamplePages;
struct TsMosaic;
struct TsMosaicSource;
/* Immutable generation. Cards and undo share it; PCM assets are shared with
   the ordinary Mosaic source pool. Only runtime state belongs to instances. */
typedef struct {
    TsTileId tile;
    uint64_t waveform;
    struct TsMosaicSource *audio;
    TsTuning tuning;
    size_t first,last,crossfade;
    int looping;
    TsLoopMode mode;
} TsPatternAsset;
enum { TS_CARD_SNAPSHOT, TS_CARD_SONG, TS_CARD_PATTERN };
typedef unsigned char TsCardCells[256][32][7];
typedef struct {
    double start;
    uint16_t pattern, row, bpm, ticks;
    uint8_t speed;
} TsCardRow;
typedef struct TsPatternCard {
    TsSisterTracker score;
    TsPatternId id;
    uint64_t lineage, acknowledged; /* Last source content explicitly reviewed. */
    unsigned version; /* Human-readable generation within this project. */
    unsigned older; /* UI metadata, refreshed on workspace return. */
    int asset_count, root;
    TsPatternAsset *assets;
    /* Exact FT2 cells, including volume-column effects, indexed row/lane. */
    unsigned char cells[256][32][7];
    int linear, enabled, global_volume;
    uint32_t selected;
    double duration;
    int mode;
    TsCardCells *patterns;
    TsCardRow *sequence;
    size_t sequence_count;
    void *prepared;
} TsPatternCard;
typedef struct {
    void *(*prepare)(const TsPatternCard *);
    void (*free_source)(void *);
    void *(*create)(void);
    int (*reserve)(void *,unsigned);
    void (*free_engine)(void *);
    void (*frame)(void *);
    int (*overflow)(const void *);
    TsStereoFrame (*read)(void *,const TsPatternCard *,const void *,uint64_t,double,int,double,int,int);
    /* Optional validated index hint. Null preserves the ordinary backend API. */
    TsStereoFrame (*read_cached)(void *,const TsPatternCard *,const void *,uint64_t,double,int,double,int,int,unsigned *);
    TsStereoFrame (*read_dj)(void *,const TsPatternCard *,const void *,uint64_t,double,int,double,int,int,unsigned *,double,uint32_t,const TsMemoryMix *);
    void (*cue)(const TsPatternCard *,double,int,double);
} TsPatternBackend;
void ts_pattern_backend(const TsPatternBackend *);
void *ts_pattern_engine_create(void);
int ts_pattern_engine_reserve(void *,unsigned);
uint64_t ts_pattern_hash(const TsPatternCard *);
void ts_pattern_engine_free(void *);
void ts_pattern_engine_frame(void *);
int ts_pattern_engine_overflow(const void *);
TsStereoFrame ts_pattern_read(void *,const TsPatternCard *,const void *,uint64_t,double,int,double,int,int);
TsStereoFrame ts_pattern_read_cached(void *,const TsPatternCard *,const void *,uint64_t,double,int,double,int,int,unsigned *);
TsStereoFrame ts_pattern_read_dj(void *,const TsPatternCard *,const void *,uint64_t,double,int,double,int,int,unsigned *,double,uint32_t,const TsMemoryMix *);
struct TsMosaicSource *ts_pattern_source(struct TsMosaic *,const struct TsSamplePages *,const TsInstrument *,TsPatternId,char *,size_t);
struct TsMosaicSource *ts_tracker_card_source(struct TsMosaic *,const struct TsSamplePages *,
    const TsInstrument *,int,TsPatternId,char *,size_t);
struct TsMosaicSource *ts_tracker_card_mode(struct TsMosaic *,const TsPatternCard *,int,TsPatternId,char *,size_t);
unsigned ts_tracker_card_number(const TsPatternCard *,TsPatternId);
size_t ts_tracker_card_row_at(const TsPatternCard *,double);
void ts_pattern_link_legacy(struct TsMosaic *,TsSisterTracker *);
void ts_pattern_free(TsPatternCard *);
int ts_pattern_prepare(TsPatternCard *);
void ts_pattern_cue(const TsPatternCard *,double,int,double);
const TsPatternAsset *ts_pattern_slot(const TsPatternCard *,unsigned instrument,unsigned slot);
int ts_pattern_save(const TsPatternCard *,const char *,int,char *,size_t);
TsPatternCard *ts_pattern_load(struct TsMosaic *,const char *,int,char *,size_t);
#endif
