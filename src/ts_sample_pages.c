#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include "tapesister/sample_pages.h"
#include "tapesister/sample_folder.h"
#include "tapesister/audio_assets.h"
#include "tapesister/mosaic.h"
#include "tapesister/mosaic_gallery.h"

#include <errno.h>
#include <ctype.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <stdatomic.h>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#include <wchar.h>
#include <io.h>
#define TS_PAGES_MKDIR(path) _mkdir(path)
#define TS_PAGES_RMDIR(path) _rmdir(path)
#else
#include <dirent.h>
#include <unistd.h>
#define TS_PAGES_MKDIR(path) mkdir(path, 0775)
#define TS_PAGES_RMDIR(path) rmdir(path)
#endif

enum { TS_PROJECT_PATH_MAX = TS_PROJECT_RECOVERY_PATH_MAX, TS_PROJECT_PAGE_LIMIT = 1024 };
static void project_save_completed(void);

static void pages_error(char *error, size_t error_size, const char *message)
{
    if (error != NULL && error_size > 0u)
        snprintf(error, error_size, "%s", message != NULL ? message : "");
}

static void swap_instruments(TsInstrument *first, TsInstrument *second)
{
    unsigned char scratch[4096];
    unsigned char *left = (unsigned char *)first;
    unsigned char *right = (unsigned char *)second;
    size_t remaining = sizeof(*first);
    while (remaining > 0u) {
        size_t amount = remaining < sizeof(scratch) ? remaining : sizeof(scratch);
        memcpy(scratch, left, amount);
        memcpy(left, right, amount);
        memcpy(right, scratch, amount);
        left += amount;
        right += amount;
        remaining -= amount;
    }
}

static TsInstrument *new_page(char *error, size_t error_size)
{
    TsInstrument *page = (TsInstrument *)malloc(sizeof(*page));
    if (page == NULL) {
        pages_error(error, error_size, "Out of memory creating Sample page");
        return NULL;
    }
    ts_instrument_init(page);
    return page;
}

int ts_sample_pages_init(TsSamplePages *pages,
                         char *error, size_t error_size)
{
    if (pages == NULL) {
        pages_error(error, error_size, "Sample page storage is unavailable");
        return 0;
    }
    memset(pages, 0, sizeof(*pages));
    ts_sister_tracker_init(&pages->tracker);
    pages->pages = (TsInstrument **)calloc(1u, sizeof(*pages->pages));
    if (pages->pages == NULL) {
        pages_error(error, error_size, "Out of memory creating Sample pages");
        return 0;
    }
    pages->pages[0] = new_page(error, error_size);
    if (pages->pages[0] == NULL) {
        free(pages->pages);
        memset(pages, 0, sizeof(*pages));
        return 0;
    }
    pages->page_count = 1u;
    pages->page_capacity = 1u;
    pages->active_page = 0u;
    pages->active_live = 1;
    pages_error(error, error_size, "");
    return 1;
}

int ts_sample_pages_enable_gallery(TsSamplePages *pages,char *error,size_t n)
{
    if(!pages || !pages->mosaic){pages_error(error,n,"Mosaic is unavailable");return 0;}
    if(!pages->gallery)pages->gallery=ts_gallery_create(pages->mosaic);
    if(!pages->gallery){pages_error(error,n,"Not enough memory for Gallery");return 0;}return 1;
}
TsMosaic *ts_sample_pages_mosaic_root(const TsSamplePages *pages)
{return pages?(pages->gallery?pages->gallery->root:pages->mosaic):NULL;}
void ts_sample_pages_free(TsSamplePages *pages)
{
    if (pages == NULL) return;
    ts_gallery_free(pages->gallery);
    ts_sister_tracker_free(&pages->tracker);
    if (pages->pages != NULL) {
        for (size_t page = 0; page < pages->page_count; ++page) {
            if (pages->pages[page] == NULL) continue;
            ts_instrument_free(pages->pages[page]);
            free(pages->pages[page]);
        }
        free(pages->pages);
    }
    memset(pages, 0, sizeof(*pages));
}

size_t ts_sample_pages_count(const TsSamplePages *pages)
{
    return pages != NULL ? pages->page_count : 0u;
}

size_t ts_sample_pages_active(const TsSamplePages *pages)
{
    return pages != NULL ? pages->active_page : 0u;
}

const TsInstrument *ts_sample_pages_page(const TsSamplePages *pages,
                                         const TsInstrument *active,
                                         size_t page)
{
    if (pages == NULL || page >= pages->page_count) return NULL;
    if (pages->active_live && page == pages->active_page) return pages->mosaic_bank ? pages->mosaic_bank : active;
    return pages->pages[page];
}

TsInstrument *ts_sample_pages_page_mut(TsSamplePages *pages,
                                       TsInstrument *active, size_t page)
{
    return (TsInstrument *)ts_sample_pages_page(pages, active, page);
}

const TsBankSlot *ts_sample_pages_find_tile(const TsSamplePages *pages,
                                           const TsInstrument *active,
                                           TsTileId id, TsTileLocation *location)
{
    if (!pages || !ts_tile_id_valid(id)) return NULL;
    for (size_t page = 0; page < pages->page_count; ++page) {
        const TsInstrument *bank = ts_sample_pages_page(pages, active, page);
        if (!bank) continue;
        for (int slot = 0; slot < TS_BANK_SLOT_COUNT; ++slot)
            if (bank->bank[slot].occupied && bank->bank[slot].tile_id == id) {
                if (location) { location->page = page; location->slot = slot; }
                return &bank->bank[slot];
            }
    }
    return NULL;
}

static int compare_tile_ids(const void *a, const void *b)
{
    TsTileId left = *(const TsTileId *)a, right = *(const TsTileId *)b;
    return (left > right) - (left < right);
}

int ts_sample_pages_validate_tile_ids(const TsSamplePages *pages,
                                      const TsInstrument *active,
                                      char *error, size_t error_size)
{
    TsTileId *ids;
    size_t count = 0;
    if (!pages || !pages->page_count || pages->page_count > TS_PROJECT_PAGE_LIMIT ||
        pages->active_page >= pages->page_count) {
        pages_error(error, error_size, "Invalid Sample page registry"); return 0;
    }
    ids = malloc(pages->page_count * TS_BANK_SLOT_COUNT * sizeof(*ids));
    if (!ids) { pages_error(error, error_size, "Out of memory validating tile IDs"); return 0; }
    for (size_t page = 0; page < pages->page_count; ++page) {
        const TsInstrument *bank = ts_sample_pages_page(pages, active, page);
        if (!bank) goto invalid;
        for (int slot = 0; slot < TS_BANK_SLOT_COUNT; ++slot) {
            if (!bank->bank[slot].occupied) continue;
            if (!ts_tile_id_valid(bank->bank[slot].tile_id)) goto invalid;
            ids[count++] = bank->bank[slot].tile_id;
        }
    }
    qsort(ids, count, sizeof(*ids), compare_tile_ids);
    for (size_t i = 1; i < count; ++i) if (ids[i] == ids[i - 1]) goto invalid;
    free(ids);
    return 1;
invalid:
    free(ids);
    pages_error(error, error_size, "Invalid or duplicate project tile ID");
    return 0;
}

int ts_sample_pages_move_tile(TsSamplePages *pages, TsInstrument *active,
                              TsTileLocation source, TsTileLocation destination,
                              char *error, size_t error_size)
{
    TsInstrument *from, *to, *a = NULL, *b = NULL;
    TsBankSlot moved;
    int ok = 0;
    if (!pages || pages->mosaic_bank || source.slot < 0 || destination.slot < 0 ||
        source.slot >= TS_BANK_SLOT_COUNT || destination.slot >= TS_BANK_SLOT_COUNT ||
        !(from = ts_sample_pages_page_mut(pages, active, source.page)) ||
        !(to = ts_sample_pages_page_mut(pages, active, destination.page)) ||
        !from->bank[source.slot].occupied || from->bank[source.slot].locked ||
        to->bank[destination.slot].occupied || to->bank[destination.slot].locked) {
        pages_error(error, error_size, "Move needs an unlocked tile and empty destination"); return 0;
    }
    a = new_page(error, error_size);
    if (!a || !ts_instrument_clone(a, from, error, error_size)) goto done;
    b = from == to ? a : new_page(error, error_size);
    if (!b || (b != a && !ts_instrument_clone(b, to, error, error_size))) goto done;
    if (b != a && !ts_instrument_sync_selected(b, error, error_size)) goto done;
    /* Selecting the original slot flushes its live editor before moving it. */
    if (!ts_instrument_sync_selected(a, error, error_size) ||
        !ts_instrument_select_bank(a, source.slot, error, error_size)) goto done;
    moved = a->bank[source.slot];
    a->bank[source.slot] = b->bank[destination.slot];
    b->bank[destination.slot] = moved;
    int selected_a = from->selected_slot == source.slot && a == b ?
                     destination.slot : from->selected_slot;
    /* Slot-local lineage cannot point into another bank. */
    if (a != b) b->bank[destination.slot].parent_slot = -1;
    for (int i = 0; i < TS_BANK_SLOT_COUNT; ++i) {
        if (a->bank[i].parent_slot == source.slot)
            a->bank[i].parent_slot = a == b ? destination.slot : -1;
    }
    if (a->family_anchor_slot == source.slot)
        a->family_anchor_slot = a == b ? destination.slot : selected_a;
    if (a->family_last_slot == source.slot)
        a->family_last_slot = a == b ? destination.slot : -1;
    /* Do not flush the old live editor back into a slot now holding another tile. */
    a->selected_slot = -1;
    if (!ts_instrument_select_bank(a, selected_a, error, error_size)) goto done;
    if (a != b) {
        int selected_b = to->selected_slot;
        b->selected_slot = -1;
        if (!ts_instrument_select_bank(b, selected_b, error, error_size)) goto done;
    }
    swap_instruments(from, a);
    if (a != b) swap_instruments(to, b);
    ok = 1;
done:
    if (b && b != a) { ts_instrument_free(b); free(b); }
    if (a) { ts_instrument_free(a); free(a); }
    return ok;
}

int ts_sample_pages_append(TsSamplePages *pages, char *error, size_t error_size)
{
    if(!pages || !pages->pages){pages_error(error,error_size,"Sample page storage is unavailable");return 0;}
    TsInstrument **grown;
    TsInstrument *page;
    size_t capacity;
    if (pages->page_count >= TS_PROJECT_PAGE_LIMIT) {
        pages_error(error, error_size, "Sample page limit reached");
        return 0;
    }
    page = new_page(error, error_size);
    if (page == NULL) return 0;
    if (pages->page_count == pages->page_capacity) {
        capacity = pages->page_capacity < 4u ? 4u : pages->page_capacity * 2u;
        grown = (TsInstrument **)realloc(pages->pages,
                                         capacity * sizeof(*grown));
        if (grown == NULL) {
            ts_instrument_free(page);
            free(page);
            pages_error(error, error_size, "Out of memory growing Sample pages");
            return 0;
        }
        pages->pages = grown;
        pages->page_capacity = capacity;
    }
    pages->pages[pages->page_count++] = page;
    return 1;
}

int ts_sample_pages_switch(TsSamplePages *pages, TsInstrument *active,
                           size_t page, char *error, size_t error_size)
{
    if(pages && pages->mosaic_bank) {
        pages_error(error,error_size,"Return to Mosaic before changing Sample pages");return 0;
    }
    if (pages == NULL || active == NULL || !pages->active_live ||
        page >= pages->page_count) {
        pages_error(error, error_size, "Invalid Sample page switch");
        return 0;
    }
    if (page == pages->active_page) {
        pages_error(error, error_size, "");
        return 1;
    }
    swap_instruments(active, pages->pages[pages->active_page]);
    swap_instruments(active, pages->pages[page]);
    pages->active_page = page;
    pages_error(error, error_size, "");
    return 1;
}

int ts_sample_pages_append_and_switch(TsSamplePages *pages,
                                      TsInstrument *active,
                                      size_t *new_page,
                                      char *error, size_t error_size)
{
    if(pages && pages->mosaic_bank) {
        pages_error(error,error_size,"Return to Mosaic before changing Sample pages");return 0;
    }
    size_t page;
    if (new_page != NULL) *new_page = 0u;
    if (pages == NULL || active == NULL || !pages->active_live) {
        pages_error(error, error_size, "Sample page storage is unavailable");
        return 0;
    }
    page = pages->page_count;
    if (!ts_sample_pages_append(pages, error, error_size)) return 0;
    if (!ts_sample_pages_switch(pages, active, page, error, error_size)) {
        TsInstrument *discard = pages->pages[page];
        ts_instrument_free(discard);
        free(discard);
        pages->pages[page] = NULL;
        --pages->page_count;
        return 0;
    }
    if (new_page != NULL) *new_page = page;
    pages_error(error, error_size, "");
    return 1;
}

int ts_sample_pages_remove_last_and_switch(TsSamplePages *pages,
                                           TsInstrument *active,
                                           size_t destination_page,
                                           char *error, size_t error_size)
{
    if(pages && pages->mosaic_bank) {
        pages_error(error,error_size,"Return to Mosaic before changing Sample pages");return 0;
    }
    size_t last;
    TsInstrument *discard;
    if (pages == NULL || active == NULL || !pages->active_live ||
        pages->page_count < 2u || destination_page >= pages->page_count - 1u) {
        pages_error(error, error_size, "Invalid Sample page removal");
        return 0;
    }
    last = pages->page_count - 1u;
    if (pages->active_page != last) {
        pages_error(error, error_size, "Only the active last Sample page can be removed");
        return 0;
    }
    if (!ts_sample_pages_switch(pages, active, destination_page,
                                error, error_size)) return 0;
    discard = pages->pages[last];
    ts_instrument_free(discard);
    free(discard);
    pages->pages[last] = NULL;
    --pages->page_count;
    pages_error(error, error_size, "");
    return 1;
}

int ts_sample_pages_park(TsSamplePages *pages, TsInstrument *active,
                         char *error, size_t error_size)
{
    if(pages && pages->mosaic_bank) {
        pages_error(error,error_size,"Return to Mosaic before changing Sample pages");return 0;
    }
    if (pages == NULL || active == NULL || !pages->active_live ||
        pages->active_page >= pages->page_count) {
        pages_error(error, error_size, "Sample page is already parked");
        return 0;
    }
    swap_instruments(active, pages->pages[pages->active_page]);
    pages->active_live = 0;
    pages_error(error, error_size, "");
    return 1;
}

int ts_sample_pages_unpark(TsSamplePages *pages, TsInstrument *active,
                           char *error, size_t error_size)
{
    if(pages && pages->mosaic_bank) {
        pages_error(error,error_size,"Return to Mosaic before changing Sample pages");return 0;
    }
    if (pages == NULL || active == NULL || pages->active_live ||
        pages->active_page >= pages->page_count) {
        pages_error(error, error_size, "Sample page is already active");
        return 0;
    }
    swap_instruments(active, pages->pages[pages->active_page]);
    pages->active_live = 1;
    pages_error(error, error_size, "");
    return 1;
}

typedef struct {
    size_t page;
    int slot;
} KeepDestination;

static int find_empty_destination(TsSamplePages *pages,
                                  TsInstrument *active_sample,
                                  size_t *page_out, int *slot_out,
                                  char *error, size_t error_size)
{
    for (;;) {
        for (size_t page = 0; page < pages->page_count; ++page) {
            TsInstrument *instrument = ts_sample_pages_page_mut(
                pages, active_sample, page);
            for (int slot = 0; slot < TS_BANK_SLOT_COUNT; ++slot) {
                if (!instrument->bank[slot].occupied) {
                    *page_out = page;
                    *slot_out = slot;
                    return 1;
                }
            }
        }
        if (!ts_sample_pages_append(pages, error, error_size)) return 0;
    }
}

int ts_sample_pages_keep_record_bank(TsSamplePages *pages,
                                     TsInstrument *active_sample,
                                     TsInstrument *record_bank,
                                     size_t *copied,
                                     size_t *first_page,
                                     size_t *last_page,
                                     char *error, size_t error_size)
{
    KeepDestination destinations[TS_BANK_SLOT_COUNT];
    int sources[TS_BANK_SLOT_COUNT];
    size_t source_count = 0u;
    size_t old_page_count;
    size_t copied_count = 0u;
    if (copied != NULL) *copied = 0u;
    if (first_page != NULL) *first_page = 0u;
    if (last_page != NULL) *last_page = 0u;
    if (pages == NULL || record_bank == NULL ||
        (pages->active_live && active_sample == NULL)) {
        pages_error(error, error_size, "Sample page storage is unavailable");
        return 0;
    }
    for (int slot = 0; slot < TS_BANK_SLOT_COUNT; ++slot)
        if (record_bank->bank[slot].occupied) sources[source_count++] = slot;
    if (source_count == 0u) {
        pages_error(error, error_size, "");
        return 1;
    }
    old_page_count = pages->page_count;
    for (size_t index = 0; index < source_count; ++index) {
        TsInstrument *destination;
        if (!find_empty_destination(pages, active_sample,
                                    &destinations[index].page,
                                    &destinations[index].slot,
                                    error, error_size)) goto rollback;
        destination = ts_sample_pages_page_mut(
            pages, active_sample, destinations[index].page);
        if (!ts_instrument_copy_bank_slot_from(
                destination, destinations[index].slot,
                record_bank, sources[index], error, error_size)) goto rollback;
        ++copied_count;
    }
    if (!ts_instrument_bank_clear_all(record_bank, error, error_size))
        return 0;
    if (copied != NULL) *copied = copied_count;
    if (first_page != NULL) *first_page = destinations[0].page + 1u;
    if (last_page != NULL) *last_page = destinations[copied_count - 1u].page + 1u;
    pages_error(error, error_size, "");
    return 1;

rollback:
    for (size_t index = 0; index < copied_count; ++index) {
        TsInstrument *destination = ts_sample_pages_page_mut(
            pages, active_sample, destinations[index].page);
        char ignored[80];
        (void)ts_instrument_bank_clear(destination,
                                       destinations[index].slot,
                                       ignored, sizeof(ignored));
    }
    while (pages->page_count > old_page_count) {
        size_t last = pages->page_count - 1u;
        ts_instrument_free(pages->pages[last]);
        free(pages->pages[last]);
        pages->pages[last] = NULL;
        --pages->page_count;
    }
    return 0;
}

static const char *path_name(const char *path)
{
    const char *slash = path != NULL ? strrchr(path, '/') : NULL;
    const char *backslash = path != NULL ? strrchr(path, '\\') : NULL;
    const char *separator = slash != NULL &&
                            (backslash == NULL || slash > backslash) ?
                            slash : backslash;
    return separator != NULL ? separator + 1 : path;
}

static int path_directory(const char *path, char *directory, size_t size)
{
    const char *name;
    size_t length;
    if (path == NULL || path[0] == '\0' || directory == NULL || size == 0u)
        return 0;
    name = path_name(path);
    length = name != NULL && name > path ? (size_t)(name - path - 1) : 0u;
    if (length == 0u) {
        if (size < 2u) return 0;
        directory[0] = '.';
        directory[1] = '\0';
        return 1;
    }
    if (length >= size) return 0;
    memcpy(directory, path, length);
    directory[length] = '\0';
    return 1;
}

static int project_stem(const char *path, char *stem, size_t size)
{
    const char *name = path_name(path);
    size_t length = name != NULL ? strlen(name) : 0u;
    if (length <= 4u || name[length - 4u] != '.' ||
        (name[length - 3u] != 't' && name[length - 3u] != 'T') ||
        (name[length - 2u] != 's' && name[length - 2u] != 'S') ||
        (name[length - 1u] != 'r' && name[length - 1u] != 'R') ||
        length - 4u >= size) return 0;
    memcpy(stem, name, length - 4u);
    stem[length - 4u] = '\0';
    return stem[0] != '\0';
}

static int path_component_equal(const char *first, const char *second)
{
#ifdef _WIN32
    if (first == NULL || second == NULL) return first == second;
    while (*first != '\0' && *second != '\0') {
        unsigned char left = (unsigned char)*first++;
        unsigned char right = (unsigned char)*second++;
        if (left >= 'A' && left <= 'Z') left = (unsigned char)(left + 'a' - 'A');
        if (right >= 'A' && right <= 'Z') right = (unsigned char)(right + 'a' - 'A');
        if (left != right) return 0;
    }
    return *first == *second;
#else
    return first != NULL && second != NULL && strcmp(first, second) == 0;
#endif
}

static int bundle_is_owned(const char *directory, const char *project_name);

int ts_sample_pages_bundle_project_path(const char *requested_path,
                                        char *project_path,
                                        size_t project_path_size,
                                        char *error, size_t error_size)
{
    char requested_copy[TS_PROJECT_PATH_MAX];
    char directory[TS_PROJECT_PATH_MAX];
    char stem[512];
    char name_copy[768];
    const char *name;
    const char *directory_name;
    int written;
    if (requested_path == NULL ||
        snprintf(requested_copy, sizeof(requested_copy), "%s", requested_path) < 0 ||
        strlen(requested_path) >= sizeof(requested_copy) ||
        project_path == NULL || project_path_size == 0u ||
        !path_directory(requested_copy, directory, sizeof(directory)) ||
        !project_stem(requested_copy, stem, sizeof(stem))) {
        pages_error(error, error_size, "Enter a valid TSR project name");
        return 0;
    }
    name = path_name(requested_copy);
    if (name == NULL || snprintf(name_copy, sizeof(name_copy), "%s", name) < 0 ||
        strlen(name) >= sizeof(name_copy)) {
        pages_error(error, error_size, "Project filename is too long");
        return 0;
    }
    name = name_copy;
    directory_name = path_name(directory);
    if (directory_name != NULL &&
        (path_component_equal(directory_name, stem) ||
         bundle_is_owned(directory, name))) {
        written = snprintf(project_path, project_path_size, "%s", requested_copy);
    } else if (strcmp(directory, ".") == 0) {
        written = snprintf(project_path, project_path_size, "%s/%s", stem, name);
    } else {
        written = snprintf(project_path, project_path_size, "%s/%s/%s",
                           directory, stem, name);
    }
    if (written < 0 || (size_t)written >= project_path_size) {
        pages_error(error, error_size, "Project bundle path is too long");
        return 0;
    }
    pages_error(error, error_size, "");
    return 1;
}

static int companion_path(const char *project, char *directory, size_t size,
                          char *error, size_t error_size)
{
    int written = snprintf(directory, size, "%s.samples", project);
    if (written < 0 || (size_t)written >= size) {
        pages_error(error, error_size, "Project path is too long");
        return 0;
    }
    return 1;
}

static int finish_atomic(const char *temporary, const char *destination,
                         char *error, size_t error_size)
{
#ifdef _WIN32
    if (MoveFileExA(temporary, destination,
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return 1;
#else
    if (rename(temporary, destination) == 0) return 1;
#endif
    if (error != NULL && error_size > 0u)
        snprintf(error, error_size, "Could not replace project file: %s",
                 strerror(errno));
    return 0;
}

static int save_instrument_atomic(const TsInstrument *instrument,
                                  const char *destination,
                                  char *error, size_t error_size)
{
    char temporary[TS_PROJECT_PATH_MAX + 32];
    if(!ts_instrument_check_save(instrument,error,error_size))return 0;
    if(!ts_save_io_stage("Saving bank",destination))return 0;
    /* Shared banks are small metadata records. Always rewrite them so every
       referenced asset is registered in this transaction before publication. */
    if(!ts_audio_assets_writing()) {
        uint64_t signature=ts_instrument_save_signature(instrument);
        if(!ts_save_io_stage("Checking saved bank",destination))return 0;
        int reused=ts_save_io_reuse(destination,signature);if(reused)return reused>0;
    }
    int written = snprintf(temporary, sizeof(temporary),
                           "%s.tapesister-tmp", destination);
    if (written < 0 || (size_t)written >= sizeof(temporary)) {
        pages_error(error, error_size, "Project path is too long");
        return 0;
    }
    if (!ts_instrument_save_recipe(instrument, temporary, error, error_size)) {
        return 0;
    }
    return finish_atomic(temporary, destination, error, error_size);
}

static int remove_tree(const char *path)
{
#ifdef _WIN32
    {
        DWORD attributes = GetFileAttributesA(path);
        if (attributes == INVALID_FILE_ATTRIBUTES)
            return GetLastError() == ERROR_FILE_NOT_FOUND ||
                   GetLastError() == ERROR_PATH_NOT_FOUND;
        if ((attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
            return (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0 ?
                   RemoveDirectoryA(path) != 0 : DeleteFileA(path) != 0;
        if ((attributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
            return DeleteFileA(path) != 0;
    }
    {
        WIN32_FIND_DATAA entry;
        HANDLE search;
        char pattern[TS_PROJECT_PATH_MAX];
        char child[TS_PROJECT_PATH_MAX];
        if (snprintf(pattern, sizeof(pattern), "%s/*", path) < 0 ||
            strlen(path) + 3u >= sizeof(pattern)) return 0;
        search = FindFirstFileA(pattern, &entry);
        if (search != INVALID_HANDLE_VALUE) {
            do {
                if (strcmp(entry.cFileName, ".") == 0 ||
                    strcmp(entry.cFileName, "..") == 0) continue;
                if (snprintf(child, sizeof(child), "%s/%s", path,
                             entry.cFileName) < 0 ||
                    strlen(path) + strlen(entry.cFileName) + 2u >= sizeof(child) ||
                    !remove_tree(child)) {
                    FindClose(search);
                    return 0;
                }
            } while (FindNextFileA(search, &entry));
            FindClose(search);
        }
    }
#else
    {
        struct stat info;
        if (lstat(path, &info) != 0) return errno == ENOENT;
        if (!S_ISDIR(info.st_mode)) return unlink(path) == 0;
    }
    {
        DIR *directory = opendir(path);
        struct dirent *entry;
        char child[TS_PROJECT_PATH_MAX];
        if (directory == NULL) return 0;
        while ((entry = readdir(directory)) != NULL) {
            if (strcmp(entry->d_name, ".") == 0 ||
                strcmp(entry->d_name, "..") == 0) continue;
            if (snprintf(child, sizeof(child), "%s/%s", path,
                         entry->d_name) < 0 ||
                strlen(path) + strlen(entry->d_name) + 2u >= sizeof(child) ||
                !remove_tree(child)) {
                closedir(directory);
                return 0;
            }
        }
        closedir(directory);
    }
#endif
    return TS_PAGES_RMDIR(path) == 0;
}

static int rename_directory(const char *source, const char *destination)
{
#ifdef _WIN32
    return MoveFileExA(source, destination, MOVEFILE_WRITE_THROUGH) != 0;
#else
    return rename(source, destination) == 0;
#endif
}

static void sample_safe_name(const char *source, char *safe, size_t size)
{
    size_t used = 0u;
    int separator = 0;
    if (safe == NULL || size == 0u) return;
    if (source == NULL) source = "sample";
    while (*source != '\0' && used + 1u < size) {
        unsigned char ch = (unsigned char)*source++;
        if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9')) {
            safe[used++] = (char)ch;
            separator = 0;
        } else if (!separator && used > 0u) {
            safe[used++] = '-';
            separator = 1;
        }
    }
    while (used > 0u && safe[used - 1u] == '-') --used;
    if (used == 0u) {
        snprintf(safe, size, "sample");
        return;
    }
    safe[used] = '\0';
}

static int make_directory(const char *path, const char *description,
                          char *error, size_t error_size)
{
    if (TS_PAGES_MKDIR(path) == 0) return 1;
    if (error != NULL && error_size > 0u)
        snprintf(error, error_size, "Could not create %s: %s",
                 description, strerror(errno));
    return 0;
}

static int write_partial_marker(const char *directory, int preserving,
                                char *error, size_t error_size)
{
    char path[TS_PROJECT_PATH_MAX];
    FILE *file;
    if (snprintf(path, sizeof(path), "%s/.tapesister-partial", directory) < 0 ||
        strlen(directory) + 21u >= sizeof(path)) {
        pages_error(error, error_size, "Project staging path is too long");
        return 0;
    }
    file = fopen(path, "wb");
    if (file == NULL) {
        pages_error(error, error_size, "Could not mark project staging folder");
        return 0;
    }
    {
        int failed = fputs(preserving ? "TapeSister preservation pending\n" :
                           "TapeSister partial project\n", file) == EOF;
        if (fclose(file) != 0) failed = 1;
        if (!failed) return 1;
        remove(path);
        pages_error(error, error_size, "Could not mark project staging folder");
        return 0;
    }
}

static int stage_is_owned(const char *directory)
{
    char marker[TS_PROJECT_PATH_MAX];
    char text[64];
    if (snprintf(marker, sizeof(marker), "%s/.tapesister-partial", directory) < 0 ||
        strlen(directory) + 21u >= sizeof(marker)) return 0;
#ifdef _WIN32
    DWORD attributes = GetFileAttributesA(marker);
    if (attributes == INVALID_FILE_ATTRIBUTES ||
        (attributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY))) return 0;
#else
    struct stat info;
    if (lstat(marker, &info) != 0 || !S_ISREG(info.st_mode)) return 0;
#endif
    FILE *file = fopen(marker, "rb");
    if (!file) return 0;
    int owned = fgets(text, sizeof(text), file) != NULL &&
                !strcmp(text, "TapeSister partial project\n") && fgetc(file) == EOF && !ferror(file);
    fclose(file);
    return owned;
}

static int bundle_is_owned(const char *directory, const char *project_name)
{
    char manifest[TS_PROJECT_PATH_MAX];
    char line[1024];
    FILE *file;
    int matched = 0;
    if (snprintf(manifest, sizeof(manifest), "%s/manifest.txt", directory) < 0 ||
        strlen(directory) + 14u >= sizeof(manifest)) return 0;
    file = fopen(manifest, "rb");
    if (file == NULL) return 0;
    if (fgets(line, sizeof(line), file) != NULL &&
        (strcmp(line, "TAPESISTER_PROJECT 2\n") == 0 || strcmp(line, "TAPESISTER_PROJECT 3\n") == 0) &&
        fgets(line, sizeof(line), file) != NULL) {
        char expected[768];
        snprintf(expected, sizeof(expected), "project=%s\n", project_name);
        matched = strcmp(line, expected) == 0;
    }
    fclose(file);
    return matched;
}

static int write_instrument_references(const TsInstrument *instrument,
                                 const char *directory,
                                 char *error, size_t error_size)
{
    char path[TS_PROJECT_PATH_MAX];
    char safe[96];
    if (!make_directory(directory, "project sample folder", error, error_size))
        return 0;
    for (int slot = 0; slot < TS_BANK_SLOT_COUNT; ++slot) {
        const TsBankSlot *member = &instrument->bank[slot];
        if (!member->occupied) continue;
        int live=slot==instrument->selected_slot && instrument->current.data;
        const TsSample *audio=live?&instrument->current:&member->sample;
        sample_safe_name(audio->name, safe, sizeof(safe));
        if (snprintf(path, sizeof(path), "%s/%02d_%s.tsa", directory,
                     slot + 1, safe) < 0 ||
            strlen(directory) + strlen(safe) + 9u >= sizeof(path)) {
            pages_error(error, error_size, "Project WAV path is too long");
            return 0;
        }
        if (!ts_audio_assets_save_ref(audio,path,error,error_size)) return 0;
        project_save_completed();
    }
    return 1;
}

static int write_manifest_members(FILE *file, const TsInstrument *instrument,
                                  const char *group, const char *directory)
{
    char safe[96];
    for (int slot = 0; slot < TS_BANK_SLOT_COUNT; ++slot) {
        const TsBankSlot *member = &instrument->bank[slot];
        if (!member->occupied) continue;
        int live=slot==instrument->selected_slot && instrument->current.data;
        const TsSample *audio=live?&instrument->current:&member->sample;
        sample_safe_name(audio->name, safe, sizeof(safe));
        TsTuning tuning=live?instrument->tuning:member->tuning;
        TsTuning audible=live?instrument->audible_tuning:member->audible_tuning;
        int has_loop=live?instrument->has_loop:member->has_loop;
        size_t first=live?instrument->loop_first:member->loop_first;
        size_t last=live?instrument->loop_last:member->loop_last;
        TsLoopMode mode=live?instrument->loop_mode:member->loop_mode;
        float crossfade=live?instrument->loop_crossfade_ms:member->loop_crossfade_ms;
        if (fprintf(file,
                    "sample=%s,%d,samples/%s/%02d_%s.tsa,%u,%u,%zu,%d,%.9g,%d,%.9g,%d,%zu,%zu,%d,%.9g\n",
                    group, slot + 1, directory, slot + 1, safe,
                    (unsigned)audio->channels,
                    (unsigned)audio->sample_rate,
                    audio->frames,
                    tuning.root_note, tuning.fine_tune_cents,
                    audible.root_note, audible.fine_tune_cents,
                    has_loop, first, last, mode, crossfade) < 0)
            return 0;
    }
    return 1;
}

static int validate_saved_instrument(const char *path,
                                     char *error, size_t error_size)
{
    return ts_save_io_stage("Validating bank",path) &&
        ts_instrument_validate_recipe(path,error,error_size);
}

#include "ts_project_files.inc"
#include "ts_project_recovery.inc"
#include "ts_project_save_io.inc"

static int save_project_transaction(const TsSamplePages *pages,
                                 const TsInstrument *active_sample,
                                 const TsInstrument *record_bank,
                                 const TsSisterProjectState *sister_state,
                                 const char *path,
                                 char *error, size_t error_size)
{
    char directory[TS_PROJECT_PATH_MAX];
    char stem[512];
    char staging[TS_PROJECT_PATH_MAX] = {0};
    char backup[TS_PROJECT_PATH_MAX];
    char project_data[TS_PROJECT_PATH_MAX];
    char samples[TS_PROJECT_PATH_MAX];
    char destination[TS_PROJECT_PATH_MAX];
    char manifest[TS_PROJECT_PATH_MAX];
    char state_path[TS_PROJECT_PATH_MAX];
    char sample_directory[TS_PROJECT_PATH_MAX];
    ProjectFiles owned = {0}, moves = {0};
    size_t moved = 0;
    char group[64];
    FILE *file;
    int record_present;
    int had_existing;
    size_t sample_count = 0u;
    const char *project_name = path ? path_name(path) : NULL;
    if (pages == NULL || path == NULL || path[0] == '\0' ||
        pages->page_count == 0u ||
        (pages->active_live && active_sample == NULL)) {
        pages_error(error, error_size, "No paged project to save");
        return 0;
    }
    if (!ts_sample_pages_validate_tile_ids(pages, active_sample, error, error_size) ||
        !ts_sister_tracker_validate(&pages->tracker, error, error_size)) return 0;
    for(size_t page=0;page<pages->page_count;++page)
        if(!ts_instrument_check_save(ts_sample_pages_page(pages,active_sample,page),error,error_size))return 0;
    if(record_bank && !ts_instrument_check_save(record_bank,error,error_size))return 0;
    if (!path_directory(path, directory, sizeof(directory)) ||
        !project_stem(path, stem, sizeof(stem)) ||
        (!path_component_equal(path_name(directory), stem) &&
         !bundle_is_owned(directory, project_name))) {
        pages_error(error, error_size,
                    "TSR project must be saved inside its named project folder");
        return 0;
    }
    TsProjectRecovery recovery;
    if (!ts_sample_pages_recovery_info(path, &recovery, error, error_size)) return 0;
    if (recovery.from_transaction) {
        pages_error(error, error_size, "Recovery folders are protected. Open a copy or Save As elsewhere");
        return 0;
    }
    if (snprintf(staging, sizeof(staging), "%s.tapesister-partial", directory) < 0 ||
        snprintf(backup, sizeof(backup), "%s.tapesister-backup", directory) < 0 ||
        strlen(directory) + 21u >= sizeof(staging) ||
        strlen(directory) + 20u >= sizeof(backup)) {
        pages_error(error, error_size, "Project transaction path is too long");
        return 0;
    }
    int existing_kind = project_entry_kind(directory);
    if (existing_kind != PROJECT_ENTRY_MISSING && existing_kind != PROJECT_ENTRY_DIRECTORY) {
        pages_error(error, error_size, "Project destination must be a real folder, not a link or file");
        return 0;
    }
    had_existing = existing_kind == PROJECT_ENTRY_DIRECTORY;
    if (had_existing && !bundle_is_owned(directory, project_name)) {
        pages_error(error, error_size,
                    "A folder with that name exists but is not this TapeSister project");
        return 0;
    }
    if (project_entry_kind(backup) != PROJECT_ENTRY_MISSING) {
        pages_error(error, error_size,
                    "A previous project backup needs attention before saving");
        return 0;
    }
    if (project_entry_kind(staging) != PROJECT_ENTRY_MISSING) {
        if (project_entry_kind(staging) != PROJECT_ENTRY_DIRECTORY ||
            !stage_is_owned(staging)) {
            pages_error(error, error_size,
                        "A project staging folder already exists and could not be recovered");
            return 0;
        }
        project_save_retain(staging,NULL,0);
        if(project_entry_kind(staging)!=PROJECT_ENTRY_MISSING) {
            pages_error(error,error_size,"Could not preserve the earlier interrupted save; recovery required");return 0;
        }
        (void)ts_save_io_stage("Retained earlier attempt",ts_save_io_control()?ts_save_io_control()->recovery:staging);
    }
    if (!make_directory(staging, "project staging folder", error, error_size) ||
        !write_partial_marker(staging, 0, error, error_size)) goto failed;
    if (snprintf(project_data, sizeof(project_data), "%s/project-data", staging) < 0 ||
        snprintf(samples, sizeof(samples), "%s/samples", staging) < 0 ||
        strlen(staging) + 14u >= sizeof(project_data) ||
        strlen(staging) + 9u >= sizeof(samples) ||
        !make_directory(project_data, "project data folder", error, error_size) ||
        !make_directory(samples, "project sample folder", error, error_size)) goto failed;
    char asset_directory[TS_PROJECT_PATH_MAX];
    if(!project_join(asset_directory,sizeof(asset_directory),samples,"audio") ||
       !make_directory(asset_directory,"shared audio folder",error,error_size))goto failed;
    if (snprintf(destination, sizeof(destination), "%s/%s", staging,
                 project_name) < 0 ||
        strlen(staging) + strlen(project_name) + 2u >= sizeof(destination)) {
        pages_error(error, error_size, "Project file path is too long");
        goto failed;
    }
    if (!save_instrument_atomic(ts_sample_pages_page(pages, active_sample, 0u),
                                destination, error, error_size) ||
        !validate_saved_instrument(destination, error, error_size)) goto failed;
    project_save_completed();
    for (size_t page = 1u; page < pages->page_count; ++page) {
        if (snprintf(destination, sizeof(destination), "%s/page-%03zu.tsr",
                     project_data, page + 1u) < 0 ||
            strlen(project_data) + 24u >= sizeof(destination)) {
            pages_error(error, error_size, "Project page path is too long");
            goto failed;
        }
        if (!save_instrument_atomic(ts_sample_pages_page(pages, active_sample, page),
                                    destination, error, error_size) ||
            !validate_saved_instrument(destination, error, error_size)) goto failed;
        project_save_completed();
    }
    if(!ts_save_io_stage("Saving arrangement",project_data))goto failed;
    if(pages->gallery) {
        if(!ts_gallery_save(pages->gallery,project_data,error,error_size))goto failed;
    } else if(!ts_mosaic_save(pages->mosaic,project_data,error,error_size))goto failed;
    if (snprintf(destination, sizeof(destination), "%s/sister-tracker.tst", project_data) < 0 ||
        strlen(project_data) + 20u >= sizeof(destination) ||
        !ts_sister_tracker_save_file(&pages->tracker, destination, error, error_size)) goto failed;
    {
        TsSisterTracker check;
        ts_sister_tracker_init(&check);
        int valid = ts_sister_tracker_load_file(&check, destination, error, error_size);
        ts_sister_tracker_free(&check);
        if (!valid) goto failed;
    }
    record_present = record_bank != NULL && ts_instrument_bank_count(record_bank) > 0;
    if (record_present) {
        if (snprintf(destination, sizeof(destination), "%s/record-bank.tsr",
                     project_data) < 0 ||
            strlen(project_data) + 18u >= sizeof(destination)) {
            pages_error(error, error_size, "Record Bank path is too long");
            goto failed;
        }
        if (!save_instrument_atomic(record_bank, destination, error, error_size) ||
            !validate_saved_instrument(destination, error, error_size)) goto failed;
        project_save_completed();
    }
    for (size_t page = 0u; page < pages->page_count; ++page) {
        const TsInstrument *instrument = ts_sample_pages_page(
            pages, active_sample, page);
        snprintf(group, sizeof(group), "page-%03zu", page + 1u);
        if (snprintf(sample_directory, sizeof(sample_directory), "%s/%s",
                     samples, group) < 0 ||
            strlen(samples) + strlen(group) + 2u >= sizeof(sample_directory) ||
            !write_instrument_references(instrument, sample_directory,
                                   error, error_size)) goto failed;
        sample_count += (size_t)ts_instrument_bank_count(instrument);
    }
    if (record_present) {
        if (snprintf(sample_directory, sizeof(sample_directory),
                     "%s/record-bank", samples) < 0 ||
            strlen(samples) + 13u >= sizeof(sample_directory) ||
            !write_instrument_references(record_bank, sample_directory,
                                   error, error_size)) goto failed;
        sample_count += (size_t)ts_instrument_bank_count(record_bank);
    }
    if (sister_state != NULL) {
        int state_present = 0;
        if (sister_state->page_count != pages->page_count ||
            sister_state->active_page != pages->active_page) {
            pages_error(error, error_size,
                        "Sister state does not match the project pages");
            goto failed;
        }
        if (snprintf(state_path, sizeof(state_path), "%s/sister-state.ini",
                     staging) < 0 || strlen(staging) + 19u >= sizeof(state_path)) {
            pages_error(error, error_size, "Sister project state path is too long");
            goto failed;
        }
        TsSisterProjectState *validated_state=malloc(sizeof(*validated_state));
        if(!validated_state){pages_error(error,error_size,"Cannot allocate project save validation");goto failed;}
        int valid=ts_sister_project_state_save_file(
                sister_state, state_path, error, error_size) &&
            ts_sister_project_state_load_file(
                validated_state, state_path, 48000u,
                &state_present, error, error_size) &&
            state_present && validated_state->page_count == pages->page_count &&
            validated_state->active_page == pages->active_page;
        free(validated_state);
        if(!valid) {
            if (error != NULL && error_size > 0u && error[0] == '\0')
                pages_error(error, error_size,
                            "Could not validate Sister project state");
            goto failed;
        }
    }
    if (snprintf(manifest, sizeof(manifest), "%s/manifest.txt", staging) < 0 ||
        strlen(staging) + 14u >= sizeof(manifest)) {
        pages_error(error, error_size, "Project manifest path is too long");
        goto failed;
    }
    file = fopen(manifest, "wb");
    if (file == NULL) {
        pages_error(error, error_size, "Could not create project page manifest");
        goto failed;
    }
    if (fprintf(file,
                "TAPESISTER_PROJECT 3\nproject=%s\npage_count=%zu\n"
                "active_page=%zu\nrecord_bank=%d\n"
                "sister_state=%d\nsample_format=WAV_FLOAT32_SHARED\nsample_count=%zu\nmosaic=%d\nsister_tracker=1\n",
                project_name, pages->page_count, pages->active_page,
                record_present, sister_state != NULL, sample_count, pages->mosaic != NULL) < 0)
        goto manifest_failed;
    if (ts_save_io_control() && ts_save_io_control()->collected_performance &&
        fputs("performance=1\n", file) < 0) goto manifest_failed;
    for (size_t page = 0u; page < pages->page_count; ++page) {
        snprintf(group, sizeof(group), "page-%03zu", page + 1u);
        if (!write_manifest_members(file,
                ts_sample_pages_page(pages, active_sample, page),
                group, group)) goto manifest_failed;
    }
    if (record_present &&
        !write_manifest_members(file, record_bank,
                                "record-bank", "record-bank"))
        goto manifest_failed;
    if(!ts_save_io_stage("Verifying files",staging) ||
       !project_save_reuse_manifest(file) ||
       !project_write_inventory(file, staging, error, error_size)) goto manifest_failed;
    {
        int write_failed = ferror(file);
        int close_failed = fclose(file) != 0;
        if (write_failed || close_failed) {
            pages_error(error, error_size, "Could not finish project page manifest");
            goto failed;
        }
    }
    if(!ts_save_io_stage("Checking previous save",directory))goto failed;
    if (had_existing) {
        ProjectPreservation plan = {directory, staging, &owned, &moves};
        if (!project_read_ownership(directory, project_name, &owned, error, error_size) ||
            !project_children(directory, "", project_preserve_visit, &plan, error, error_size)) goto failed;
        if(!ts_save_io_poll(0))goto failed;
        /* The short commit/rollback transaction is deliberately not cancellable. */
        if(ts_save_io_control())ts_save_io_control()->committing=1;
        (void)ts_save_io_stage("Committing",directory);
        if (!rename_directory(directory, backup)) {
            pages_error(error, error_size, "Could not prepare the existing project for replacement");
            goto failed;
        }
        /* A durable phase marker prevents a later retry from mistaking a
           user-bearing stage for disposable output, even if its backup was
           moved elsewhere during manual recovery. */
        if (moves.count && !write_partial_marker(staging, 1, error, error_size)) goto rollback;
        for (; moved < moves.count; ++moved) {
            if (!project_move_user(backup, staging, moves.files[moved].path)) {
                char from[TS_PROJECT_PATH_MAX], to[TS_PROJECT_PATH_MAX];
                /* A filesystem can report an I/O failure after a rename has
                   taken effect. Do not erase an ambiguously moved entry. */
                if (!project_join(from, sizeof(from), backup, moves.files[moved].path) ||
                    !project_join(to, sizeof(to), staging, moves.files[moved].path) ||
                    project_entry_kind(from) <= PROJECT_ENTRY_MISSING ||
                    project_entry_kind(to) != PROJECT_ENTRY_MISSING) goto recovery_required;
                project_file_error(error, error_size, "Could not preserve user entry", moves.files[moved].path);
                goto rollback;
            }
        }
    }
    if(ts_save_io_control())ts_save_io_control()->committing=1;
    (void)ts_save_io_stage("Committing",directory);
    if (!rename_directory(staging, directory)) {
        pages_error(error, error_size, "Could not publish the complete project folder");
        if (had_existing) goto rollback;
        goto failed;
    }
    if (snprintf(destination, sizeof(destination), "%s/.tapesister-partial",
                 directory) >= 0 && strlen(directory) + 21u < sizeof(destination) && remove(destination)!=0)
        if(ts_save_io_control())snprintf(ts_save_io_control()->recovery,sizeof(ts_save_io_control()->recovery),"%s",directory);
    if (had_existing && !remove_tree(backup))
        if(ts_save_io_control())snprintf(ts_save_io_control()->recovery,sizeof(ts_save_io_control()->recovery),"%s",backup);
    project_files_free(&owned);
    project_files_free(&moves);
    pages_error(error, error_size, "");
    return 1;

rollback:
    /* Never clean a staging folder that holds the sole copy of a user entry.
       A retained backup also blocks automatic stage cleanup on the next save. */
    {
        int restored = 1;
        while (moved > 0) {
            --moved;
            if (!project_move_user(staging, backup, moves.files[moved].path)) restored = 0;
        }
        if (!restored || !rename_directory(backup, directory)) goto recovery_required;
        if (moves.count) (void)write_partial_marker(staging, 0, NULL, 0);
    }
    goto failed;

recovery_required:
    pages_error(error, error_size,
        "Save failed; recovery required. Keep both .tapesister-partial and .tapesister-backup folders");
    project_files_free(&owned);
    project_files_free(&moves);
    return 0;

manifest_failed:
    fclose(file);
    pages_error(error, error_size, "Could not write project page manifest");
failed:
    project_files_free(&owned);
    project_files_free(&moves);
    if (staging[0] && stage_is_owned(staging)) project_save_retain(staging,error,error_size);
    return 0;
}

int ts_sample_pages_save_project_controlled(const TsSamplePages *pages,
    const TsInstrument *active,const TsInstrument *record,const TsSisterProjectState *state,
    const char *path,TsSaveControl *control,char *error,size_t size)
{
    TsSaveControl local={0};if(!control)control=&local;
    control->bytes=0;control->completed=0;control->was_cancelled=0;control->committing=0;
    control->recovery[0]=0;
    TsSaveControl *previous=ts_save_io_bind(control);
    ProjectSaveReuse reuse={0};project_save_reuse_begin(&reuse,path);
    TsAudioAssets *assets=reuse.staging[0]?ts_audio_assets_begin(reuse.staging,1):NULL;
    control->reuse=project_save_reuse;control->reuse_userdata=&reuse;
    control->total=pages?pages->page_count:0;
    if(pages)for(size_t i=0;i<pages->page_count;++i)
        control->total+=(size_t)ts_instrument_bank_count(ts_sample_pages_page(pages,active,i));
    if(record && ts_instrument_bank_count(record))control->total+=1u+(size_t)ts_instrument_bank_count(record);
    if(error && size)error[0]=0;
    int ok=assets && ts_save_io_stage("Preparing",path) && save_project_transaction(pages,active,record,state,path,error,size);
    if(control->was_cancelled && error && size)snprintf(error,size,"Save cancelled; previous project kept");
    if(!ok && error && size && !error[0])snprintf(error,size,"Project save failed (I/O or invalid state)");
    (void)ts_save_io_stage(ok?"Saved":control->was_cancelled?"Cancelled":"Failed",control->recovery[0]?control->recovery:path);
    ts_audio_assets_end(assets);
    project_save_reuse_end(&reuse);control->reuse=NULL;control->reuse_userdata=NULL;
    ts_save_io_bind(previous);return ok;
}

int ts_sample_pages_save_project(const TsSamplePages *pages,const TsInstrument *active,
    const TsInstrument *record,const TsSisterProjectState *state,const char *path,char *error,size_t size)
{return ts_sample_pages_save_project_controlled(pages,active,record,state,path,NULL,error,size);}

static int read_manifest(const char *project, char *directory,
                         size_t directory_size, int *layout,
                         size_t *page_count, size_t *active_page,
                         int *record_present, int *found, int *mosaic_present,
                         int *tracker_present,
                         char *error, size_t error_size)
{
    char path[TS_PROJECT_PATH_MAX];
    char expected[768];
    char line[1024];
    FILE *file;
    int version;
    int tracker_seen = 0;
    if (!path_directory(project, directory, directory_size) ||
        snprintf(path, sizeof(path), "%s/manifest.txt", directory) < 0 ||
        strlen(directory) + 14u >= sizeof(path)) {
        pages_error(error, error_size, "Project manifest path is too long");
        return 0;
    }
    file = fopen(path, "rb");
    if (file != NULL) {
        if (fgets(line, sizeof(line), file) != NULL &&
            strncmp(line, "TAPESISTER_PROJECT ", 19u) == 0) {
            if (sscanf(line, "TAPESISTER_PROJECT %d", &version) != 1 ||
                (version != 2 && version != 3)) {
                fclose(file);
                pages_error(error, error_size,
                            "Unsupported TapeSister project manifest version");
                return 0;
            }
            if (fgets(line, sizeof(line), file) == NULL) {
                fclose(file);
                pages_error(error, error_size, "Malformed TapeSister project manifest");
                return 0;
            }
            snprintf(expected, sizeof(expected), "project=%s", path_name(project));
            line[strcspn(line, "\r\n")] = '\0';
            if (strcmp(line, expected) != 0) {
                fclose(file);
                pages_error(error, error_size,
                            "Project manifest names a different TSR file");
                return 0;
            }
            if (fgets(line, sizeof(line), file) == NULL ||
                sscanf(line, "page_count=%zu", page_count) != 1 ||
                fgets(line, sizeof(line), file) == NULL ||
                sscanf(line, "active_page=%zu", active_page) != 1 ||
                fgets(line, sizeof(line), file) == NULL ||
                sscanf(line, "record_bank=%d", record_present) != 1 ||
                *page_count == 0u || *page_count > TS_PROJECT_PAGE_LIMIT ||
                *active_page >= *page_count ||
                (*record_present != 0 && *record_present != 1)) {
                fclose(file);
                pages_error(error, error_size, "Malformed TapeSister project manifest");
                return 0;
            }
            while(fgets(line,sizeof(line),file)) {
                if (strncmp(line, "sister_tracker=", 15) == 0) {
                    char trailing;
                    line[strcspn(line, "\r\n")] = '\0';
                    if (tracker_seen++ || sscanf(line, "sister_tracker=%d%c", tracker_present, &trailing) != 1 ||
                        (*tracker_present != 0 && *tracker_present != 1)) {
                        fclose(file); pages_error(error, error_size, "Unsupported SisterTracker manifest entry"); return 0;
                    }
                }
                if(strncmp(line,"mosaic=",7)==0) {
                    if(sscanf(line,"mosaic=%d",mosaic_present)!=1 || (*mosaic_present!=0 && *mosaic_present!=1)) {
                        fclose(file);pages_error(error,error_size,"Malformed Mosaic manifest entry");return 0;
                    }
                }
            }
            if(ferror(file)){fclose(file);pages_error(error,error_size,"Could not read project manifest");return 0;}
            fclose(file);
            *layout = 2;
            *found = 1;
            return 1;
        }
        fclose(file);
    } else if (errno != ENOENT) {
        pages_error(error, error_size, "Could not open project page manifest");
        return 0;
    }
    if (!companion_path(project, directory, directory_size,
                        error, error_size) ||
        snprintf(path, sizeof(path), "%s/manifest.txt", directory) < 0 ||
        strlen(directory) + 14u >= sizeof(path)) return 0;
    file = fopen(path, "rb");
    if (file == NULL) {
        if (errno == ENOENT) {
            *found = 0;
            *layout = 0;
            return 1;
        }
        pages_error(error, error_size, "Could not open project page manifest");
        return 0;
    }
    *found = 1;
    if (fgets(line, sizeof(line), file) == NULL ||
        sscanf(line, "TAPESISTER_PAGES %d", &version) != 1 || version != 1 ||
        fgets(line, sizeof(line), file) == NULL ||
        sscanf(line, "page_count=%zu", page_count) != 1 ||
        fgets(line, sizeof(line), file) == NULL ||
        sscanf(line, "active_page=%zu", active_page) != 1 ||
        fgets(line, sizeof(line), file) == NULL ||
        sscanf(line, "record_bank=%d", record_present) != 1 ||
        *page_count == 0u || *page_count > TS_PROJECT_PAGE_LIMIT ||
        *active_page >= *page_count ||
        (*record_present != 0 && *record_present != 1)) {
        fclose(file);
        pages_error(error, error_size, "Malformed project page manifest");
        return 0;
    }
    fclose(file);
    *layout = 1;
    return 1;
}

struct TsSampleProjectLoad {
    TsSamplePages pages;
    TsInstrument record;
    TsMosaic *mosaic;
    int published;
};

void ts_sample_pages_dispose_project(TsSampleProjectLoad *load)
{
    if (!load) return;
    ts_sample_pages_free(&load->pages);
    ts_instrument_free(&load->record);
    ts_mosaic_free(load->mosaic);
    free(load);
}

const TsSamplePages *ts_sample_pages_prepared_pages(const TsSampleProjectLoad *load)
{
    return load && !load->published ? &load->pages : NULL;
}

#include "ts_canvas_transfer.inc"

TsSampleProjectLoad *ts_sample_pages_prepare_project(const char *path, int with_mosaic,
                                                     char *error, size_t error_size)
{
    TsMosaic *mosaic_loaded = NULL;
    TsAudioAssets *assets = NULL;
    TsSamplePages loaded;
    TsInstrument loaded_record;
    char directory[TS_PROJECT_PATH_MAX];
    char page_path[TS_PROJECT_PATH_MAX];
    size_t page_count = 1u;
    size_t active_page = 0u;
    int record_present = 0;
    int manifest_found = 0, mosaic_present = 0;
    int tracker_present = 0;
    int layout = 0;
    int loaded_ready = 0;
    TsSampleProjectLoad *load = NULL;
    if (path == NULL || path[0] == '\0') {
        pages_error(error, error_size, "Project path is empty");
        return NULL;
    }
    memset(&loaded, 0, sizeof(loaded));
    ts_instrument_init(&loaded_record);
    if (!ts_sample_pages_init(&loaded, error, error_size)) goto failed;
    loaded_ready = 1;
    loaded.active_live = 0;
    if(!path_directory(path,directory,sizeof(directory)) || !(assets=ts_audio_assets_begin(directory,0))) {
        pages_error(error,error_size,"Could not prepare project audio storage");goto failed;
    }
    if (!ts_instrument_load_recipe(loaded.pages[0], path, error, error_size))
        goto failed;
    if (!read_manifest(path, directory, sizeof(directory), &layout,
                       &page_count, &active_page, &record_present,
                       &manifest_found, &mosaic_present, &tracker_present, error, error_size)) goto failed;
    /* A shared bank is never a complete standalone project. Losing its
       manifest must fail instead of silently opening only page one. */
    FILE *native_header=fopen(path,"rb");char native_magic[8];
    int shared_native=native_header && fread(native_magic,1,8,native_header)==8 && !memcmp(native_magic,"TSR42\r\n\032",8);
    if(native_header)fclose(native_header);
    if(shared_native) {
        char manifest_path[TS_PROJECT_PATH_MAX],header[64];
        FILE *project_manifest=NULL;
        if(project_join(manifest_path,sizeof(manifest_path),directory,"manifest.txt"))project_manifest=fopen(manifest_path,"rb");
        int complete=project_manifest && fgets(header,sizeof(header),project_manifest) && !strcmp(header,"TAPESISTER_PROJECT 3\n");
        if(project_manifest)fclose(project_manifest);
        if(!manifest_found || layout!=2 || !complete) {
            pages_error(error,error_size,"TSR42 needs its complete project folder and version 3 manifest");goto failed;
        }
    }
    if (manifest_found) {
        while (loaded.page_count < page_count)
            if (!ts_sample_pages_append(&loaded, error, error_size)) goto failed;
        for (size_t page = 1u; page < page_count; ++page) {
            if (snprintf(page_path, sizeof(page_path),
                         layout == 2 ? "%s/project-data/page-%03zu.tsr" :
                                       "%s/page-%03zu.tsr",
                         directory, page + 1u) < 0 ||
                strlen(directory) + (layout == 2 ? 37u : 24u) >=
                    sizeof(page_path)) {
                pages_error(error, error_size, "Project page path is too long");
                goto failed;
            }
            if (!ts_instrument_load_recipe(loaded.pages[page], page_path,
                                           error, error_size)) goto failed;
        }
        if (record_present) {
            if (snprintf(page_path, sizeof(page_path),
                         layout == 2 ? "%s/project-data/record-bank.tsr" :
                                       "%s/record-bank.tsr",
                         directory) < 0 ||
                strlen(directory) + (layout == 2 ? 31u : 18u) >=
                    sizeof(page_path)) {
                pages_error(error, error_size, "Record Bank path is too long");
                goto failed;
            }
            if (!ts_instrument_load_recipe(&loaded_record, page_path,
                                           error, error_size)) goto failed;
        }
    }
    if (layout == 2) {
        if (snprintf(page_path, sizeof(page_path), "%s/project-data/sister-tracker.tst", directory) < 0 ||
            strlen(directory) + 33u >= sizeof(page_path)) {
            pages_error(error, error_size, "SisterTracker path is too long"); goto failed;
        }
        FILE *check = fopen(page_path, "rb");
        if (check) {
            fclose(check);
            if (!ts_sister_tracker_load_file(&loaded.tracker, page_path, error, error_size)) goto failed;
        } else if (tracker_present || errno != ENOENT) {
            pages_error(error, error_size, "SisterTracker data is missing or unreadable"); goto failed;
        }
    }
    if (!ts_sample_pages_validate_tile_ids(&loaded, NULL, error, error_size)) goto failed;
    if(mosaic_present) {
        if(strlen(directory)+25 >= sizeof(page_path))goto failed;
        strcpy(page_path,directory);strcat(page_path,"/project-data/mosaic.tsm");
        FILE *check=fopen(page_path,"r");
        if(!check){pages_error(error,error_size,"Mosaic arrangement is missing from this project");goto failed;}
        if(!with_mosaic){char header[64];int gallery=fgets(header,sizeof(header),check) && !strncmp(header,"TAPESISTER_MOSAIC_GALLERY ",25);
            if(gallery){fclose(check);pages_error(error,error_size,"Gallery projects require a Mosaic-enabled host");goto failed;}}
        fclose(check);
    }
    if (with_mosaic) {
        mosaic_loaded = ts_mosaic_create();
        if (!mosaic_loaded) {
            pages_error(error, error_size, "Out of memory preparing Mosaic");
            goto failed;
        }
        loaded.mosaic=mosaic_loaded;
        if(!ts_sample_pages_enable_gallery(&loaded,error,error_size))goto failed;
        if (layout == 2) {
            if (strlen(directory)+14 >= sizeof(page_path)) goto failed;
            memcpy(page_path,directory,strlen(directory));
            strcpy(page_path+strlen(directory),"/project-data");
            if (!ts_gallery_load(loaded.gallery,page_path,error,error_size))goto failed;
            for(int i=0;i<loaded.gallery->count;++i)ts_pattern_link_legacy(loaded.gallery->canvas[i].scene,&loaded.tracker);
            loaded.mosaic=ts_gallery_active(loaded.gallery);
        }
    }
    load = malloc(sizeof(*load));
    if (!load) {
        pages_error(error, error_size, "Out of memory preparing project");
        goto failed;
    }
    loaded.active_page = active_page;
    *load = (TsSampleProjectLoad){.pages=loaded, .record=loaded_record, .mosaic=mosaic_loaded};
    ts_audio_assets_end(assets);
    pages_error(error, error_size, "");
    return load;

failed:
    ts_audio_assets_end(assets);
    ts_mosaic_free(mosaic_loaded);
    if (loaded_ready) ts_sample_pages_free(&loaded);
    ts_instrument_free(&loaded_record);
    return NULL;
}

int ts_sample_pages_publish_project(TsSamplePages *pages, TsInstrument *active_sample,
                                    TsInstrument *record_bank, TsSampleProjectLoad *load,
                                    char *error, size_t error_size)
{
    if (!load || load->published || !pages || !active_sample || !record_bank ||
        !pages->active_live || pages->mosaic_bank || pages->active_page >= pages->page_count ||
        !!pages->mosaic != !!load->mosaic) {
        pages_error(error, error_size, "Return to a Sample page before opening a project");
        return 0;
    }
    /* Both registries own their parked slots. Keep the old live bank in its
       retired registry until disposal, and leave the new active slot empty. */
    swap_instruments(active_sample, pages->pages[pages->active_page]);
    swap_instruments(active_sample, load->pages.pages[load->pages.active_page]);
    swap_instruments(record_bank, &load->record);
    TsMosaic *target = ts_sample_pages_mosaic_root(pages);
    TsSamplePages retired = *pages;
    *pages = load->pages;
    load->pages = retired;
    load->pages.active_live = 0;
    pages->active_live = 1;
    pages->mosaic = target;
    if (target) {
        /* Keep the model address used by UI/audio; retire old sources later. */
        ts_mosaic_publish_loaded(target,load->mosaic);
        ts_gallery_rebind_root(pages->gallery,target);
        ts_gallery_rebind_root(load->pages.gallery,load->mosaic);
        pages->mosaic=ts_gallery_active(pages->gallery);
    }
    load->published = 1;
    pages_error(error, error_size, "");
    return 1;
}

int ts_sample_pages_load_project(TsSamplePages *pages,
                                 TsInstrument *active_sample,
                                 TsInstrument *record_bank,
                                 const char *path,
                                 char *error, size_t error_size)
{
    if (!pages || !active_sample || !record_bank || !pages->active_live || pages->mosaic_bank) {
        pages_error(error, error_size, "Return to a Sample page before opening a project");
        return 0;
    }
    TsSampleProjectLoad *load = ts_sample_pages_prepare_project(path, pages->mosaic != NULL,
                                                               error, error_size);
    if (!load) return 0;
    int ok = ts_sample_pages_publish_project(pages, active_sample, record_bank, load, error, error_size);
    ts_sample_pages_dispose_project(load);
    return ok;
}

#include "ts_sample_folder.inc"
