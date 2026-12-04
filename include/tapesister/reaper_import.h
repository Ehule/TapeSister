#ifndef TAPESISTER_REAPER_IMPORT_H
#define TAPESISTER_REAPER_IMPORT_H

#include <stdio.h>
#include <stddef.h>

enum {
    TS_RPP_INVALID_ITEM = 1u,
    TS_RPP_COMPLEX_SOURCE = 2u,
    TS_RPP_MULTIPLE_TAKES = 4u,
    TS_RPP_UNSUPPORTED_SOURCE = 8u,
    TS_RPP_TAKE_TRANSFORM = 16u
};

enum {
    TS_RPP_ATK_ENCODE = 1u, TS_RPP_ATK_TRANSFORM = 2u,
    TS_RPP_ATK_DECODE = 4u
};

typedef enum {
    TS_RPP_ENCODER_NONE, TS_RPP_ENCODER_POINT, TS_RPP_ENCODER_OMNI,
    TS_RPP_ENCODER_STEREO, TS_RPP_ENCODER_REVIEW
} TsRppEncoder;

/* Read-only inventory: seconds and raw source paths, not yet Mosaic cards.
   A nonzero flag requires an explicit import decision; never silently
   approximate a complex take. Track indices are one-based. */
typedef struct {
    unsigned track, flags;
    char track_name[256], name[256], path[4096], source_type[32];
    double position, length, source_offset, rate, gain, pan;
    double fade_in, fade_out, auto_in, auto_out;
    /* Gain is item trim; take gain and track gain remain separate. */
    double take_gain, track_gain;
    double fade_in_shape, fade_out_shape; /* Raw identifiers, including fractional variants. */
    unsigned track_channels, track_color, atk_hints; /* Track metadata, not source format. */
    TsRppEncoder encoder_hint; /* One known enabled ATK encoder, or review. */
    double section_start, section_length, section_overlap;
    int section_mode; /* -1 when absent; 3 denotes REAPER reverse wrapper. */
    int loop, mute;
} TsRppItem;
typedef int (*TsRppItemVisitor)(const TsRppItem *, void *);

/* Returns zero on malformed/truncated input, I/O error or visitor cancellation.
   Caller must discard partial inventory on failure. Input remains open. */
int ts_rpp_scan(FILE *file, TsRppItemVisitor visit, void *userdata);

typedef enum {
    TS_FOA_FUMA,
    TS_FOA_AMBIX_SN3D
} TsFoaFormat;

/* Non-destructive coincident cardioid stereo monitor. Radians; positive
   azimuth points left, positive elevation up. Input is one intact FOA frame,
   not speaker feeds. No clipping or normalization. Not a UHJ/HRTF decoder.
   Returns zero for invalid parameters, leaving output untouched. */
int ts_foa_stereo_frame(const float input[4], TsFoaFormat format,
                        double azimuth, double elevation, double spread,
                        float output[2]);
#endif
