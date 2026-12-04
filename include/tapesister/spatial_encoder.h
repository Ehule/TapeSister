#ifndef TAPESISTER_SPATIAL_ENCODER_H
#define TAPESISTER_SPATIAL_ENCODER_H
#include "tapesister/reaper_import.h"
#include "tapesister/spatial_source.h"

/* Import plan, not a modification of the asset. A matching saved encoder is
   suggested even when auto-enable is off; review prevents ambiguous guesses. */
typedef struct {
    TsRppEncoder suggested;
    int enabled, route_bus, review;
} TsFoaAssignment;
TsFoaAssignment ts_foa_assignment(unsigned channels, TsNativeLayout layout,
    TsRppEncoder hint, TsNativePlayback playback, int auto_encode, int auto_route);
/* Explicit instance toggle. Off always restores ordinary mono/stereo routing.
   A native FOA source cannot be enabled as a mono/stereo encoder. */
int ts_foa_assignment_toggle(TsFoaAssignment *assignment, unsigned channels,
    int enabled, int route_bus);

/* FuMa WXYZ plane-wave, omni or stereo pair. Angles in radians, positive left
   and up. Stereo uses a half-gain plane wave per channel for headroom; not an
   exact reconstruction of an ATK plugin. Prepared per instance, never baked. */
typedef struct { unsigned channels; double matrix[4][2]; } TsFoaEncoder;
int ts_foa_encoder_prepare(TsFoaEncoder *out, TsRppEncoder mode, unsigned channels,
    double azimuth, double elevation, double spread);
/* Source remains untouched. For mono, right is not read. Output is transactional. */
int ts_foa_encoder_frame(const TsFoaEncoder *encoder, const float *input,
    double gain, double field[4]);
#endif
