#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "ts_pcm_cache.h"
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#else
#include <sys/mman.h>
#include <unistd.h>
#endif

FILE *ts_pcm_temp(void)
{
#ifdef _WIN32
    wchar_t dir[MAX_PATH+1], name[MAX_PATH+1];
    DWORD len=GetTempPathW(MAX_PATH,dir);
    if (!len || len>=MAX_PATH || !GetTempFileNameW(dir,L"tsp",0,name)) return NULL;
    HANDLE h=CreateFileW(name,GENERIC_READ|GENERIC_WRITE,0,NULL,OPEN_EXISTING,
                         FILE_FLAG_DELETE_ON_CLOSE,NULL);
    if (h==INVALID_HANDLE_VALUE) { DeleteFileW(name); return NULL; }
    int fd=_open_osfhandle((intptr_t)h,_O_BINARY|_O_RDWR);
    if (fd<0) { CloseHandle(h); return NULL; }
    FILE *file=_fdopen(fd,"w+b");
    if (!file) _close(fd);
    return file;
#else
    return tmpfile();
#endif
}

/* Track only mapped buffers. TsSample is also used as a borrowed view, and
   is moved by value. Neither playback nor sample reads consult this list. */
typedef struct PcmView {
    float *data;
    size_t bytes;
#ifdef _WIN32
    HANDLE backing;
#else
    int backing;
#endif
    struct PcmView *next;
} PcmView;
static PcmView *views;
static atomic_flag guard=ATOMIC_FLAG_INIT;
static void lock_views(void) { while (atomic_flag_test_and_set(&guard)) {} }
static void unlock_views(void) { atomic_flag_clear(&guard); }

static float *map_view(PcmView *v)
{
#ifdef _WIN32
    v->data=MapViewOfFile(v->backing,FILE_MAP_COPY,0,0,v->bytes);
    if (!v->data) { CloseHandle(v->backing); free(v); return NULL; }
#else
    v->data=mmap(NULL,v->bytes,PROT_READ|PROT_WRITE,MAP_PRIVATE,v->backing,0);
    if (v->data==MAP_FAILED) { close(v->backing); free(v); return NULL; }
#endif
    lock_views();
    v->next=views;
    views=v;
    unlock_views();
    return v->data;
}

float *ts_pcm_map(FILE *file,size_t bytes)
{
    if (!bytes || fflush(file) || ferror(file)) return NULL;
    PcmView *v=calloc(1,sizeof(*v));
    if (!v) return NULL;
    v->bytes=bytes;
#ifdef _WIN32
    v->backing=CreateFileMappingW((HANDLE)_get_osfhandle(_fileno(file)),NULL,
                                  PAGE_WRITECOPY,0,0,NULL);
    if (!v->backing) { free(v); return NULL; }
#else
    v->backing=dup(fileno(file));
    if (v->backing<0) { free(v); return NULL; }
#endif
    return map_view(v);
}

void ts_pcm_release(float *data)
{
    if (!data) return;
    lock_views();
    PcmView **link=&views;
    while (*link && (*link)->data!=data) link=&(*link)->next;
    PcmView *v=*link;
    if (v) *link=v->next;
    unlock_views();
    if (!v) { free(data); return; }
#ifdef _WIN32
    UnmapViewOfFile(data);
    CloseHandle(v->backing);
#else
    munmap(data,v->bytes);
    close(v->backing);
#endif
    free(v);
}

/* A private view may already have edits. Only share the pristine pages
   when their bytes still match, otherwise the caller makes a deep copy. */
float *ts_pcm_clone_view(const float *data,size_t bytes)
{
    lock_views();
    PcmView *src=views;
    while (src && src->data!=data) src=src->next;
    if (!src || src->bytes!=bytes) { unlock_views(); return NULL; }
    PcmView original=*src;
    unlock_views();
    PcmView *v=calloc(1,sizeof(*v));
    if (!v) return NULL;
    v->bytes=bytes;
#ifdef _WIN32
    if (!DuplicateHandle(GetCurrentProcess(),original.backing,GetCurrentProcess(),
                         &v->backing,0,FALSE,DUPLICATE_SAME_ACCESS)) { free(v); return NULL; }
#else
    v->backing=dup(original.backing);
    if (v->backing<0) { free(v); return NULL; }
#endif
    float *copy=map_view(v);
    if (copy && memcmp(data,copy,bytes)) { ts_pcm_release(copy); return NULL; }
    return copy;
}
