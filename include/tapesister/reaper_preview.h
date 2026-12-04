#ifndef TAPESISTER_REAPER_PREVIEW_H
#define TAPESISTER_REAPER_PREVIEW_H
#include "tapesister/reaper_import.h"
#include "tapesister/media_relink.h"
#include "tapesister/spatial_source.h"
#define TS_RPP_PREVIEW_LIMIT 1024u
/* Deliberately an ordinary Mosaic playback preview, not native FOA storage. */
typedef enum { TS_RPP_READY, TS_RPP_MISSING, TS_RPP_UNSUPPORTED, TS_RPP_BAD_MEDIA, TS_RPP_BAD_RANGE } TsRppPreviewStatus;
typedef struct {
    TsMediaRef ref;
    TsNativeWavInfo info;
    TsNativeAudio audio; /* mono/stereo monitoring proxy */
    TsNativeAudio foa;   /* retained confirmed four-channel source */
    const char *detail; /* static diagnostic string, no path ownership */
    TsRppPreviewStatus status;
    int inspected;
} TsRppPreviewAsset;
typedef struct {
    TsRppItem item;
    size_t asset, first, last;
    double gain, fade_in, fade_out;
    uint32_t color;
    int looping, gain_limited;
    TsRppPreviewStatus status;
} TsRppPreviewCard;
typedef struct {
    TsRppPreviewAsset *assets;
    TsRppPreviewCard *cards;
    size_t asset_count, card_count, ready, unavailable, limited, multichannel, unknown_four;
} TsRppPreview;
typedef struct {
    TsNativePlayback multichannel; /* PRESERVE = no converted FOA preview; mark unsupported */
    TsNativeLayout untagged_four; /* UNKNOWN by default; explicitly select FUMA or AMBIX */
    size_t memory_budget;
    int retain_foa; /* retain native samples alongside explicit mono/stereo monitor */
} TsRppPreviewOptions;
/* Open preflight; caller owns the plan and may manually relink refs before prepare. */
TsRppPreview *ts_rpp_preview_open(const char *path, char *error, size_t size);
void ts_rpp_preview_free(TsRppPreview *p);
int ts_rpp_preview_scan_folder(TsRppPreview *p,const char *folder, int accept_unique, char *error,size_t size);
/* Header-only probe, including after relinking. Returns counts in p. */
void ts_rpp_preview_inspect(TsRppPreview *p);
/* Decode off the audio thread; errors are represented per card. No live scene modified. */
int ts_rpp_preview_prepare(TsRppPreview *p,const TsRppPreviewOptions *o,char *error,size_t size);
const char *ts_rpp_preview_status(TsRppPreviewStatus s);
#endif
