#ifndef TAPESISTER_MEDIA_RELINK_H
#define TAPESISTER_MEDIA_RELINK_H
#include <stddef.h>

#define TS_MEDIA_PATH 4096
/* A reference is shared by every imported instance of the same source. */
typedef enum { TS_MEDIA_MISSING, TS_MEDIA_LINKED, TS_MEDIA_CANDIDATE,
               TS_MEDIA_AMBIGUOUS, TS_MEDIA_IGNORED } TsMediaState;
typedef struct {
    char original[TS_MEDIA_PATH], resolved[TS_MEDIA_PATH], candidate[TS_MEDIA_PATH];
    size_t matches;
    TsMediaState state;
} TsMediaRef;
typedef int (*TsMediaCheck)(const char *path, void *context);
typedef int (*TsMediaCancel)(void *context);
/* Preflight resolves exact paths relative to the RPP, not the process cwd.
   Original spelling is retained. check optionally verifies media readability/type. */
int ts_media_init(TsMediaRef *ref, const char *project, const char *original,
                  TsMediaCheck check, void *context);
/* Explicit Browse or acceptance of a search candidate. Failure leaves ref intact. */
int ts_media_locate(TsMediaRef *ref, const char *path, TsMediaCheck check, void *context);
/* Ignore retains the source identity; a subsequent Browse can relink it. */
void ts_media_ignore(TsMediaRef *ref);
/* Bounded, cancellable folder scan. Case-insensitive ASCII basename matches are
   suggestions only; duplicates require manual selection. Skips links/reparse
   points, does not touch linked/ignored refs. On failure/cancel, no changes. */
int ts_media_scan(TsMediaRef *refs, size_t count, const char *folder, int recursive,
                  size_t entry_limit, TsMediaCheck check, TsMediaCancel cancel, void *context);
#endif
