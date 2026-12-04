#ifndef TAPESISTER_SPATIAL_SOURCE_H
#define TAPESISTER_SPATIAL_SOURCE_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef enum { TS_NATIVE_UNKNOWN, TS_NATIVE_SPEAKERS, TS_NATIVE_FUMA, TS_NATIVE_AMBIX } TsNativeLayout;
typedef enum { TS_NATIVE_PRESERVE, TS_NATIVE_MONO, TS_NATIVE_STEREO } TsNativePlayback;
typedef struct {
    float *data;
    size_t frames;
    unsigned rate, channels;
    uint32_t speaker_mask;
    TsNativeLayout layout;
} TsNativeAudio;
/* Metadata-only preflight for supported native RIFF WAVs. No samples allocated
   or read. Call before legacy mono/stereo decoding, independently of the import
   destination. The data header is checked, not the complete audio payload.
   Unknown or unmarked multichannel layouts remain unknown. */
typedef struct {
    size_t frames;
    unsigned rate, channels, bits;
    uint32_t speaker_mask;
    TsNativeLayout layout;
} TsNativeWavInfo;
int ts_native_wav_probe(FILE *file, TsNativeWavInfo *info);

/* Returns planned channel count, zero for unresolved layouts or invalid choices.
   Mono and stereo never change under a multichannel-only playback default. */
unsigned ts_native_playback_channels(unsigned channels, TsNativeLayout layout, TsNativePlayback mode);
/* Native interleaved RIFF WAV, PCM8/16/24/32 or float32, including WAVEEX.
   No channel remapping. Unmarked four-channel audio remains unknown. Original
   bytes are not changed. Caller supplies a memory limit and initialized result.
   On failure the previous result remains intact. Not an audio-thread operation. */
int ts_native_wav_read(FILE *file, size_t max_bytes, TsNativeAudio *result);
void ts_native_audio_free(TsNativeAudio *audio);

/* Internal bus convention matches existing TapeSister spatial engine: FuMa WXYZ.
   Each card gets an independent prepared matrix; angles are radians. Positive
   yaw rotates front toward left; positive pitch rotates front toward up;
   positive roll rotates left toward up. Directivity scales only XYZ (0..1). */
typedef struct { TsNativeLayout layout; double matrix[4][4]; } TsFoaCardTransform;
int ts_foa_card_prepare(TsFoaCardTransform *transform, TsNativeLayout layout,
                       double yaw, double pitch, double roll, double directivity);
/* Fractional source frame interpolation, no allocations. A valid prepared
   transform must match the asset's interpreted layout. Gain includes fades.
   Returns zero for invalid/out-of-range data; output remains unchanged. */
int ts_foa_card_frame(const TsNativeAudio *audio, const TsFoaCardTransform *transform,
                     double source_frame, double gain, double field[4]);
/* Caller clears the bus each sample, then adds independently transformed cards. */
int ts_foa_bus_add(double bus[4], const double field[4]);
/* Prepared mono or stereo coincident virtual cardioids, not UHJ. The same
   decoder can be applied to a single card or the summed bus. */
typedef struct { unsigned channels; double matrix[2][4]; } TsFoaMonitor;
int ts_foa_monitor_prepare(TsFoaMonitor *monitor, unsigned channels,
                          double azimuth, double elevation, double spread);
int ts_foa_monitor_frame(const TsFoaMonitor *monitor, const double field[4], float *output);
#endif
