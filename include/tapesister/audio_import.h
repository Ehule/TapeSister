#ifndef TAPESISTER_AUDIO_IMPORT_H
#define TAPESISTER_AUDIO_IMPORT_H

#include <stddef.h>
#include <stdint.h>

#include "tapesister/sample.h"
#include "tapesister/spatial_source.h"

typedef enum {
    TS_RAW_UNSIGNED_8 = 0,
    TS_RAW_SIGNED_8,
    TS_RAW_SIGNED_16,
    TS_RAW_SIGNED_24,
    TS_RAW_SIGNED_32,
    TS_RAW_FLOAT_32,
    TS_RAW_ENCODING_COUNT
} TsRawEncoding;

typedef enum {
    TS_RAW_LITTLE_ENDIAN = 0,
    TS_RAW_BIG_ENDIAN
} TsRawByteOrder;

typedef struct {
    TsRawEncoding encoding;
    TsRawByteOrder byte_order;
    uint32_t sample_rate;
    uint8_t channels;
    size_t byte_offset;
    int normalize;
} TsRawImportSettings;

typedef enum {
    TS_AUDIO_IMPORT_UNKNOWN = 0,
    TS_AUDIO_IMPORT_WAV,
    TS_AUDIO_IMPORT_FLAC,
    TS_AUDIO_IMPORT_MP3,
    TS_AUDIO_IMPORT_OGG_VORBIS,
    TS_AUDIO_IMPORT_RAW
} TsAudioImportKind;

typedef enum {
    TS_MODULE_NONE = 0, TS_MODULE_XM, TS_MODULE_MOD, TS_MODULE_IT
} TsModuleKind;
/* Includes Amiga-style MOD.song filenames. This classifies the requested
   import route; the module loader still validates the actual file contents. */
TsModuleKind ts_module_kind(const char *path);
const char *ts_module_kind_name(TsModuleKind kind);

typedef struct {
    TsSample sample;
    TsTuning tuning;
    size_t loop_first;
    size_t loop_last;
    TsLoopMode loop_mode;
    TsAudioImportKind kind;
    int has_loop;
} TsAudioImport;

typedef int (*TsAudioImportCancelCheck)(void *userdata);

void ts_raw_import_settings_default(TsRawImportSettings *settings);
const char *ts_raw_encoding_name(TsRawEncoding encoding);
size_t ts_raw_encoding_bytes(TsRawEncoding encoding);
const char *ts_audio_import_kind_name(TsAudioImportKind kind);
TsAudioImportKind ts_audio_import_detect_kind(const char *path);

/* Inspect source channels before any decoder downmix or sample publication.
   Layout is unknown unless recognized metadata identifies it. Successful probe
   is not complete media validation. Run off the audio thread. */
typedef struct {
    TsAudioImportKind kind;
    unsigned channels, sample_rate;
    TsNativeLayout layout;
    uint32_t speaker_mask;
} TsAudioImportInfo;
int ts_audio_import_probe(TsAudioImportInfo *info, const char *path,
                          char *error, size_t error_size);

void ts_audio_import_init(TsAudioImport *imported);
void ts_audio_import_free(TsAudioImport *imported);

/* Decode a recognized audio file. WAV retains sampler tuning and loop chunks;
   FLAC, MP3 and Ogg Vorbis are decoded by pinned, in-process miniaudio. */
int ts_audio_import_decode(TsAudioImport *imported, const char *path,
                           char *error, size_t error_size);
/* Worker callback. Approximate encoded byte position, 100 after decode. */
typedef void (*TsImportProgress)(void *userdata, int percent);
int ts_audio_import_decode_progress(
    TsAudioImport *imported, const char *path,
    TsAudioImportCancelCheck cancel_check, void *cancel_userdata, TsImportProgress progress,
    char *error, size_t error_size);
int ts_audio_import_decode_cancelable(
    TsAudioImport *imported, const char *path,
    TsAudioImportCancelCheck cancel_check, void *cancel_userdata,
    char *error, size_t error_size);

/* Copy [first, last) into a standalone import, preserving loop metadata only
   when the complete source loop remains inside the chosen range. */
int ts_audio_import_copy_range(TsAudioImport *destination,
                               const TsAudioImport *source,
                               size_t first, size_t last,
                               char *error, size_t error_size);

/* Interpret any ordinary file as PCM-like sample data. The operation is
   transactional: imported is unchanged when validation or decoding fails. */
int ts_audio_import_decode_raw(TsAudioImport *imported, const char *path,
                               const TsRawImportSettings *settings,
                               char *error, size_t error_size);
int ts_audio_import_decode_raw_cancelable(
    TsAudioImport *imported, const char *path,
    const TsRawImportSettings *settings,
    TsAudioImportCancelCheck cancel_check, void *cancel_userdata,
    char *error, size_t error_size);

#endif
