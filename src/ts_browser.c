#if defined(__linux__) && !defined(_DEFAULT_SOURCE)
#define _DEFAULT_SOURCE
#endif
#include "tapesister/browser.h"
#include "tapesister/visual_media.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#include <winnetwk.h>
#define getcwd _getcwd
#define ts_browser_mkdir(path) _mkdir(path)
#else
#include <dirent.h>
#include <unistd.h>
#ifdef __linux__
#include <mntent.h>
#endif
#define ts_browser_mkdir(path) mkdir(path, 0775)
#endif

/* Session-only UI state shared by the host, palette and SunVox browsers. */
static char recent_directory[TS_BROWSER_PATH_MAX];

static int case_compare(const char *a, const char *b)
{
    for (;;) {
        int ca = tolower((unsigned char)*a++);
        int cb = tolower((unsigned char)*b++);
        if (ca != cb || ca == 0 || cb == 0) return ca - cb;
    }
}

static int entry_compare(const void *left, const void *right)
{
    const TsBrowserEntry *a = (const TsBrowserEntry *)left;
    const TsBrowserEntry *b = (const TsBrowserEntry *)right;
    if (a->is_directory != b->is_directory) return b->is_directory - a->is_directory;
    return case_compare(a->name, b->name);
}

static int ends_with_case(const char *value, const char *suffix)
{
    size_t value_length = strlen(value);
    size_t suffix_length = strlen(suffix);
    return value_length >= suffix_length &&
           case_compare(value + value_length - suffix_length, suffix) == 0;
}

const char *ts_browser_mode_extension(TsBrowserMode mode)
{
    if (mode == TS_BROWSER_EXPORT_PROJECT_ZIP) return ".zip";
    if (mode == TS_BROWSER_LOAD_SUNSYNTH) return ".sunsynth";
    if (mode == TS_BROWSER_TRACKER_PALETTE_IMPORT || mode == TS_BROWSER_TRACKER_PALETTE_EXPORT) return ".pal";
    if (mode == TS_BROWSER_SAVE_RECIPE || mode == TS_BROWSER_IMPORT_CANVAS || mode == TS_BROWSER_EXPORT_CANVAS) return ".tsr";
    if (mode == TS_BROWSER_SAVE_XM) return ".xm";
    if (mode == TS_BROWSER_SAVE_PRESET) return ".tsp";
    if (mode == TS_BROWSER_EXPORT_BANK || mode == TS_BROWSER_COLLECT_SET) return "";
    if (ts_browser_mode_selects_config(mode)) return "";
    return ".wav";
}

const char *ts_browser_mode_title(TsBrowserMode mode)
{
    if (mode == TS_BROWSER_EXPORT_PROJECT_ZIP) return "EXPORT PORTABLE PROJECT ZIP";
    if (mode == TS_BROWSER_COLLECT_SET) return "COLLECT PERFORMANCE / NEW FOLDER";
    if (mode == TS_BROWSER_LOAD_SUNSYNTH) return "CHOOSE SUNVOX PATCH";
    if (mode == TS_BROWSER_IMPORT_AUDIO_FOLDER) return "IMPORT AUDIO FOLDER";
    if (mode == TS_BROWSER_IMPORT_CANVAS) return "IMPORT MOSAIC CANVAS FROM TSR";
    if (mode == TS_BROWSER_EXPORT_CANVAS) return "EXPORT MOSAIC CANVAS / NEW TSR BUNDLE";
    if (mode == TS_BROWSER_MOSAIC_VIDEO) return "CHOOSE MOSAIC IMAGE OR VIDEO";
    if (mode == TS_BROWSER_MOSAIC_VIDEO_POOL) return "CHOOSE IMAGE / VIDEO FOLDER";
    if (mode == TS_BROWSER_LOAD_VIDEO) return "ADD VISUALIZER IMAGE OR VIDEO";
    if (mode == TS_BROWSER_LOAD_VISUAL_FOLDER) return "ADD VISUALIZER MEDIA FOLDER";
    if (mode == TS_BROWSER_TRACKER_PALETTE_IMPORT) return "IMPORT TRACKSISTER / TAPEHEAD PALETTE";
    if (mode == TS_BROWSER_TRACKER_PALETTE_EXPORT) return "EXPORT TRACKSISTER / TAPEHEAD PALETTE";
    if (mode == TS_BROWSER_LOAD_WAV) return "LOAD AUDIO, XM / MOD / IT, TSR, OR TSP";
    if (mode == TS_BROWSER_SAVE_RECIPE) return "SAVE PROJECT AS";
    if (mode == TS_BROWSER_SAVE_XM) return "SAVE XM SONG";
    if (mode == TS_BROWSER_SAVE_PRESET) return "SAVE PROCESS RECIPE";
    if (mode == TS_BROWSER_EXPORT_WAV) return "EXPORT CURRENT WAV";
    if (mode == TS_BROWSER_RENDER_WAV) return "RENDER OFFLINE STEREO WAV";
    if (mode == TS_BROWSER_EXPORT_BANK) return "EXPORT SOUND COLLECTION";
    if (mode == TS_BROWSER_SELECT_SAMPLE_DIRECTORY) return "SELECT SAMPLE FOLDER";
    if (mode == TS_BROWSER_SELECT_FASTTRACKER_EXECUTABLE)
        return "SELECT FASTTRACKER EXECUTABLE";
    if (mode == TS_BROWSER_SELECT_EXCHANGE_DIRECTORY) return "SELECT FT2 EXCHANGE FOLDER";
    if (mode == TS_BROWSER_SELECT_CDP_BIN_DIRECTORY) return "SELECT CDP BIN FOLDER";
    return "FILE BROWSER";
}

int ts_browser_mode_edits_filename(TsBrowserMode mode)
{
    if (mode == TS_BROWSER_TRACKER_PALETTE_EXPORT || mode == TS_BROWSER_EXPORT_PROJECT_ZIP || mode == TS_BROWSER_COLLECT_SET) return 1;
    return mode == TS_BROWSER_EXPORT_CANVAS || mode == TS_BROWSER_SAVE_XM || mode == TS_BROWSER_SAVE_RECIPE || mode == TS_BROWSER_SAVE_PRESET ||
           mode == TS_BROWSER_RENDER_WAV || mode == TS_BROWSER_EXPORT_WAV || mode == TS_BROWSER_EXPORT_BANK;
}

int ts_browser_edits_text(const TsBrowser *browser)
{
    return browser != NULL && (browser->creating_directory ||
                               ts_browser_mode_edits_filename(browser->mode));
}

int ts_browser_mode_selects_config(TsBrowserMode mode)
{
    return mode == TS_BROWSER_SELECT_SAMPLE_DIRECTORY ||
           mode == TS_BROWSER_SELECT_FASTTRACKER_EXECUTABLE ||
           mode == TS_BROWSER_SELECT_EXCHANGE_DIRECTORY ||
           mode == TS_BROWSER_SELECT_CDP_BIN_DIRECTORY;
}

int ts_browser_mode_selects_directory(TsBrowserMode mode)
{
    return mode == TS_BROWSER_IMPORT_AUDIO_FOLDER || mode == TS_BROWSER_MOSAIC_VIDEO_POOL || mode == TS_BROWSER_LOAD_VISUAL_FOLDER || mode == TS_BROWSER_SELECT_SAMPLE_DIRECTORY ||
           mode == TS_BROWSER_SELECT_EXCHANGE_DIRECTORY ||
           mode == TS_BROWSER_SELECT_CDP_BIN_DIRECTORY;
}

int ts_browser_mode_allows_create_directory(TsBrowserMode mode)
{
    if (mode == TS_BROWSER_TRACKER_PALETTE_EXPORT || mode == TS_BROWSER_EXPORT_PROJECT_ZIP || mode == TS_BROWSER_COLLECT_SET) return 1;
    return mode == TS_BROWSER_EXPORT_CANVAS || mode == TS_BROWSER_SAVE_XM || mode == TS_BROWSER_SAVE_RECIPE || mode == TS_BROWSER_SAVE_PRESET ||
           mode == TS_BROWSER_RENDER_WAV || mode == TS_BROWSER_EXPORT_WAV || mode == TS_BROWSER_EXPORT_BANK;
}

static int join_path(const char *directory, const char *name, char *path, size_t path_size)
{
    int written;
    if (directory == NULL || name == NULL || path == NULL || path_size == 0) return 0;
    size_t length = strlen(directory);
    int has_separator = length > 0 && directory[length - 1] == '/';
#ifdef _WIN32
    has_separator = has_separator || (length > 0 && directory[length - 1] == '\\');
#endif
    written = snprintf(path, path_size, "%s%s%s", directory,
                       length == 0 || has_separator ? "" : "/", name);
#ifdef _WIN32
    /* FindFirstFile needs a native search path, including at drive/share roots. */
    for (char *at = path; *at; ++at) if (*at == '/') *at = '\\';
#endif
    return written >= 0 && (size_t)written < path_size;
}

int ts_browser_path_is_directory(const char *path)
{
    if(!path || !*path)return 0;
#ifdef _WIN32
    struct _stat info;
    return _stat(path, &info) == 0 && (info.st_mode & _S_IFDIR) != 0;
#else
    struct stat info;
    return stat(path, &info) == 0 && S_ISDIR(info.st_mode);
#endif
}

int ts_browser_path_exists(const char *path)
{
#ifdef _WIN32
    struct _stat info;
    return path != NULL && _stat(path, &info) == 0;
#else
    struct stat info;
    return path != NULL && stat(path, &info) == 0;
#endif
}

static int mode_accepts(const TsBrowser *browser, const char *name)
{
    if (browser->mode == TS_BROWSER_LOAD_VIDEO || browser->mode == TS_BROWSER_MOSAIC_VIDEO) {
        return ts_visual_media_path(name);
    }
    if (browser->mode == TS_BROWSER_LOAD_WAV)
        return name != NULL && name[0] != '\0';
    if (browser->mode == TS_BROWSER_EXPORT_BANK) return 0;
    if (ts_browser_mode_selects_directory(browser->mode)) return 0;
    if (browser->mode == TS_BROWSER_SELECT_FASTTRACKER_EXECUTABLE) return 1;
    return ends_with_case(name, ts_browser_mode_extension(browser->mode));
}

static int maximum_scroll(const TsBrowser *browser)
{
    int maximum = browser->entry_count - TS_BROWSER_VISIBLE_ROWS;
    return maximum > 0 ? maximum : 0;
}

void ts_browser_set_scroll(TsBrowser *browser, int first_row)
{
    int maximum = maximum_scroll(browser);
    if (first_row < 0) first_row = 0;
    if (first_row > maximum) first_row = maximum;
    browser->scroll = first_row;
}

static void reveal_selection(TsBrowser *browser)
{
    if (browser->selected < browser->scroll) browser->scroll = browser->selected;
    if (browser->selected >= browser->scroll + TS_BROWSER_VISIBLE_ROWS)
        browser->scroll = browser->selected - TS_BROWSER_VISIBLE_ROWS + 1;
    ts_browser_set_scroll(browser, browser->scroll);
}

static void remember_directory(const char *path)
{
    char absolute[TS_BROWSER_PATH_MAX];
#ifdef _WIN32
    if (!_fullpath(absolute, path, sizeof(absolute))) return;
#else
    if (path[0] == '/') {
        if (strlen(path) >= sizeof(absolute)) return;
        snprintf(absolute, sizeof(absolute), "%s", path);
    } else {
        char cwd[TS_BROWSER_PATH_MAX];
        if (!getcwd(cwd, sizeof(cwd)) ||
            !join_path(cwd, path, absolute, sizeof(absolute))) return;
    }
#endif
    snprintf(recent_directory, sizeof(recent_directory), "%s", absolute);
}

void ts_browser_init(TsBrowser *browser)
{
    memset(browser, 0, sizeof(*browser));
    browser->selected = -1;
    browser->action_focus = -1;
    if (getcwd(browser->directory, sizeof(browser->directory)) == NULL)
        snprintf(browser->directory, sizeof(browser->directory), ".");
    snprintf(browser->visited_directory, sizeof(browser->visited_directory), "%s", browser->directory);
    if (!recent_directory[0]) remember_directory(browser->directory);
}

int ts_browser_refresh(TsBrowser *browser)
{
    char previous[TS_BROWSER_NAME_MAX + 1] = "";
    if (browser->selected >= 0 && browser->selected < browser->entry_count)
        snprintf(previous, sizeof(previous), "%s", browser->entries[browser->selected].name);
#ifdef _WIN32
    {
        WIN32_FIND_DATAA item;
        HANDLE search;
        char pattern[TS_BROWSER_PATH_MAX + 4];
        if (!join_path(browser->directory, "*", pattern, sizeof(pattern))) {
            snprintf(browser->message, sizeof(browser->message), "DIRECTORY PATH IS TOO LONG");
            return 0;
        }
        search = FindFirstFileA(pattern, &item);
        if (search == INVALID_HANDLE_VALUE) {
            DWORD error = GetLastError();
            /* An accessible empty directory is a successful navigation. */
            if (error != ERROR_FILE_NOT_FOUND || !ts_browser_path_is_directory(browser->directory)) {
                snprintf(browser->message, sizeof(browser->message),
                         "COULD NOT OPEN DIRECTORY (WINDOWS %lu)", (unsigned long)error);
                return 0;
            }
        }
        browser->entry_count = 0;
        if (search != INVALID_HANDLE_VALUE) do {
            TsBrowserEntry *entry;
            int is_directory;
            if (item.cFileName[0] == '.' || (item.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN))
                continue;
            is_directory = (item.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            if (!is_directory && !mode_accepts(browser, item.cFileName)) continue;
            entry = &browser->entries[browser->entry_count++];
            {
                size_t length = strlen(item.cFileName);
                if (length > TS_BROWSER_NAME_MAX) length = TS_BROWSER_NAME_MAX;
                memcpy(entry->name, item.cFileName, length);
                entry->name[length] = '\0';
            }
            entry->is_directory = is_directory;
        } while (browser->entry_count < TS_BROWSER_MAX_ENTRIES && FindNextFileA(search, &item));
        if (search != INVALID_HANDLE_VALUE) FindClose(search);
    }
#else
    {
        DIR *directory = opendir(browser->directory);
        struct dirent *item;
        if (directory == NULL) {
            snprintf(browser->message, sizeof(browser->message), "COULD NOT OPEN DIRECTORY: %.118s",
                     strerror(errno));
            return 0;
        }
        browser->entry_count = 0;
        while ((item = readdir(directory)) != NULL &&
               browser->entry_count < TS_BROWSER_MAX_ENTRIES) {
            TsBrowserEntry *entry;
            char path[TS_BROWSER_PATH_MAX];
            if (item->d_name[0] == '.') continue;
            if (!join_path(browser->directory, item->d_name, path, sizeof(path))) continue;
            int is_directory;
#if defined(_DIRENT_HAVE_D_TYPE) && defined(DT_UNKNOWN)
            /* Network mounts often supply the type in readdir. Follow links
               and fall back to stat only when the directory entry needs it. */
            if (item->d_type != DT_UNKNOWN && item->d_type != DT_LNK)
                is_directory = item->d_type == DT_DIR;
            else
#endif
                is_directory = ts_browser_path_is_directory(path);
            if (!is_directory && !mode_accepts(browser, item->d_name)) continue;
            entry = &browser->entries[browser->entry_count++];
            snprintf(entry->name, sizeof(entry->name), "%s", item->d_name);
            entry->is_directory = is_directory;
        }
        closedir(directory);
    }
#endif
    qsort(browser->entries, (size_t)browser->entry_count, sizeof(browser->entries[0]),
          entry_compare);
    browser->selected = browser->entry_count > 0 ? 0 : -1;
    for (int i = 0; i < browser->entry_count; ++i)
        if (strcmp(browser->entries[i].name, previous) == 0) browser->selected = i;
    browser->scroll = 0;
    reveal_selection(browser);
    browser->overwrite_armed = 0;
    if (browser->mode == TS_BROWSER_IMPORT_AUDIO_FOLDER)
        snprintf(browser->message, sizeof(browser->message), "CURRENT FOLDER");
    else
        snprintf(browser->message, sizeof(browser->message), "%d ITEMS", browser->entry_count);
    snprintf(browser->visited_directory, sizeof(browser->visited_directory), "%s", browser->directory);
    if (browser->mode != TS_BROWSER_CLOSED && !ts_browser_mode_selects_config(browser->mode))
        remember_directory(browser->directory);
    return 1;
}

/* Keep the path and listing together. Failed navigation must not leave stale
   entries under a new path, appending the same child on every retry. */
static int change_directory(TsBrowser *browser, const char *path)
{
    char previous[TS_BROWSER_PATH_MAX];
    snprintf(previous, sizeof(previous), "%s", browser->directory);
    snprintf(browser->directory, sizeof(browser->directory), "%s", path);
    if (ts_browser_refresh(browser)) return 1;
    snprintf(browser->directory, sizeof(browser->directory), "%s", previous);
    return 0;
}

int ts_browser_open(TsBrowser *browser, TsBrowserMode mode, const char *default_filename)
{
    /* A caller-supplied directory (recovery, explicit navigation, fixtures)
       takes precedence. Otherwise use the latest folder visited in any file
       browser. Config path pickers retain their configured starting point. */
    int restore = !ts_browser_mode_selects_config(mode) && recent_directory[0] &&
        !strcmp(browser->directory, browser->visited_directory);
    if (restore)
        snprintf(browser->directory, sizeof(browser->directory), "%s", recent_directory);
    browser->locations = NULL;
    browser->import_as_raw = 0;
    browser->mode = mode;
    browser->filename_focus = ts_browser_mode_edits_filename(mode);
    browser->action_focus = browser->filename_focus ? -2 : -1;
    browser->dragging_scrollbar = 0;
    browser->creating_directory = 0;
    browser->saved_filename[0] = '\0';
    browser->overwrite_armed = 0;
    snprintf(browser->filename, sizeof(browser->filename), "%s",
             default_filename != NULL ? default_filename : "");
    browser->filename_cursor = strlen(browser->filename);
    if (ts_browser_refresh(browser)) return 1;
    if (restore) {
        char cwd[TS_BROWSER_PATH_MAX];
        if (getcwd(cwd, sizeof(cwd)) && strcmp(cwd, browser->directory)) {
            snprintf(browser->directory, sizeof(browser->directory), "%s", cwd);
            browser->entry_count = 0; browser->selected = -1; browser->scroll = 0;
            if (ts_browser_refresh(browser)) {
                snprintf(browser->message, sizeof(browser->message),
                         "LAST FOLDER UNAVAILABLE - USING WORKING DIRECTORY");
                return 1;
            }
        }
    }
    return 0;
}

void ts_browser_close(TsBrowser *browser)
{
    browser->locations = NULL;
    browser->mode = TS_BROWSER_CLOSED;
    browser->action_focus = -1;
    browser->dragging_scrollbar = 0;
    browser->creating_directory = 0;
    browser->saved_filename[0] = '\0';
    browser->overwrite_armed = 0;
}

static int valid_directory_name(const char *name)
{
    const unsigned char *at = (const unsigned char *)name;
    size_t length;
    if (name == NULL || name[0] == '\0' || strcmp(name, ".") == 0 ||
        strcmp(name, "..") == 0) return 0;
    length = strlen(name);
    if (length > TS_BROWSER_NAME_MAX || name[length - 1u] == ' ' ||
        name[length - 1u] == '.') return 0;
    while (*at != '\0') {
        if (*at < 32u || strchr("\\/:*?\"<>|", *at) != NULL) return 0;
        ++at;
    }
    return 1;
}

int ts_browser_begin_create_directory(TsBrowser *browser)
{
    if (browser == NULL || browser->creating_directory ||
        !ts_browser_mode_allows_create_directory(browser->mode)) return 0;
    snprintf(browser->saved_filename, sizeof(browser->saved_filename), "%s",
             browser->filename);
    browser->filename[0] = '\0';
    browser->filename_cursor = 0u;
    browser->filename_focus = 1;
    browser->action_focus = -2;
    browser->creating_directory = 1;
    browser->overwrite_armed = 0;
    snprintf(browser->message, sizeof(browser->message),
             "TYPE A NEW FOLDER NAME, THEN CREATE");
    return 1;
}

void ts_browser_cancel_create_directory(TsBrowser *browser)
{
    if (browser == NULL || !browser->creating_directory) return;
    snprintf(browser->filename, sizeof(browser->filename), "%s",
             browser->saved_filename);
    browser->filename_cursor = strlen(browser->filename);
    browser->saved_filename[0] = '\0';
    browser->creating_directory = 0;
    browser->filename_focus = ts_browser_mode_edits_filename(browser->mode);
    browser->action_focus = browser->filename_focus ? -2 : -1;
    browser->overwrite_armed = 0;
    snprintf(browser->message, sizeof(browser->message), "NEW FOLDER CANCELLED");
}

int ts_browser_create_directory(TsBrowser *browser)
{
    char path[TS_BROWSER_PATH_MAX];
    char saved[TS_BROWSER_NAME_MAX + 1];
    if (browser == NULL || !browser->creating_directory) return 0;
    if (!valid_directory_name(browser->filename)) {
        snprintf(browser->message, sizeof(browser->message),
                 "ENTER A VALID FOLDER NAME");
        return 0;
    }
    if (!join_path(browser->directory, browser->filename, path, sizeof(path))) {
        snprintf(browser->message, sizeof(browser->message),
                 "NEW FOLDER PATH IS TOO LONG");
        return 0;
    }
    if (ts_browser_path_exists(path)) {
        snprintf(browser->message, sizeof(browser->message),
                 "A FILE OR FOLDER ALREADY USES THAT NAME");
        return 0;
    }
    if (ts_browser_mkdir(path) != 0) {
        snprintf(browser->message, sizeof(browser->message),
                 "COULD NOT CREATE FOLDER: %.117s", strerror(errno));
        return 0;
    }
    snprintf(saved, sizeof(saved), "%s", browser->saved_filename);
    if (!change_directory(browser, path)) return 0;
    browser->creating_directory = 0;
    browser->saved_filename[0] = '\0';
    snprintf(browser->filename, sizeof(browser->filename), "%s", saved);
    browser->filename_cursor = strlen(browser->filename);
    browser->filename_focus = ts_browser_mode_edits_filename(browser->mode);
    browser->action_focus = browser->filename_focus ? -2 : -1;
    snprintf(browser->message, sizeof(browser->message), "FOLDER CREATED - READY TO SAVE");
    return 1;
}

void ts_browser_move_selection(TsBrowser *browser, int amount)
{
    if (browser->entry_count <= 0) return;
    browser->selected += amount;
    if (browser->selected < 0) browser->selected = 0;
    if (browser->selected >= browser->entry_count) browser->selected = browser->entry_count - 1;
    browser->overwrite_armed = 0;
    reveal_selection(browser);
}

void ts_browser_select(TsBrowser *browser, int index)
{
    if (index < 0 || index >= browser->entry_count) return;
    browser->selected = index;
    browser->overwrite_armed = 0;
    reveal_selection(browser);
    if (!browser->entries[index].is_directory)
        snprintf(browser->filename, sizeof(browser->filename), "%s",
                 browser->entries[index].name);
    browser->filename_cursor = strlen(browser->filename);
}

void ts_browser_scroll(TsBrowser *browser, int rows)
{
    ts_browser_set_scroll(browser, browser->scroll + rows);
}

int ts_browser_selected_path(const TsBrowser *browser, char *path, size_t path_size)
{
    if (browser->selected < 0 || browser->selected >= browser->entry_count) return 0;
    return join_path(browser->directory, browser->entries[browser->selected].name,
                     path, path_size);
}

int ts_browser_enter_selected_directory(TsBrowser *browser)
{
    char path[TS_BROWSER_PATH_MAX];
    if (browser->selected < 0 || browser->selected >= browser->entry_count ||
        !browser->entries[browser->selected].is_directory) return 0;
    if (!ts_browser_selected_path(browser, path, sizeof(path))) {
        snprintf(browser->message, sizeof(browser->message), "DIRECTORY PATH IS TOO LONG");
        return 0;
    }
    return change_directory(browser, path);
}

/* Address input and discovered locations are absolute. Keep relative startup
   and recovery paths supported by the existing navigation code. */
static size_t root_length(const char *path)
{
#ifdef _WIN32
    if (isalpha((unsigned char)path[0]) && path[1] == ':' && path[2] == '\\') return 3;
    if (path[0] == '\\' && path[1] == '\\') {
        const char *share = strchr(path + 2, '\\');
        if (!share || share == path + 2 || !share[1] || share[1] == '\\') return 0;
        const char *end = strchr(share + 1, '\\');
        return end ? (size_t)(end - path) : strlen(path);
    }
    return 0;
#else
    return path[0] == '/' ? 1 : 0;
#endif
}

int ts_browser_go_to_directory(TsBrowser *browser, const char *path)
{
    char target[TS_BROWSER_PATH_MAX];
    size_t length = strlen(path);
    if (length >= sizeof(target)) {
        snprintf(browser->message, sizeof(browser->message), "FOLDER PATH IS TOO LONG");
        return 0;
    }
#ifdef _WIN32
    /* SDL's address field is UTF-8. The existing file browser and its file
       operations use the Windows ANSI code page. Reject lossy conversion. */
    wchar_t wide[TS_BROWSER_PATH_MAX];
    BOOL substituted = FALSE;
    UINT cp = GetACP();
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide, TS_BROWSER_PATH_MAX) ||
        !WideCharToMultiByte(cp, cp == CP_UTF8 ? 0 : WC_NO_BEST_FIT_CHARS, wide, -1,
                             target, sizeof(target), NULL, cp == CP_UTF8 ? NULL : &substituted) ||
        substituted) {
        snprintf(browser->message, sizeof(browser->message), "FOLDER PATH CANNOT BE REPRESENTED");
        return 0;
    }
    length = strlen(target);
    for (char *p = target; *p; ++p) if (*p == '/') *p = '\\';
    const char separator = '\\';
#else
    memcpy(target, path, length + 1);
    const char separator = '/';
#endif
    size_t root = root_length(target);
    if (!root) {
        snprintf(browser->message, sizeof(browser->message),
#ifdef _WIN32
                 "ENTER A DRIVE PATH OR \\\\SERVER\\SHARE"
#else
                 "ENTER AN ABSOLUTE MOUNTED FOLDER PATH"
#endif
        );
        return 0;
    }
    while (length > root && target[length - 1] == separator) target[--length] = 0;
    return change_directory(browser, target);
}

int ts_browser_parent(TsBrowser *browser)
{
    char parent[TS_BROWSER_PATH_MAX];
    snprintf(parent, sizeof(parent), "%s", browser->directory);
#ifdef _WIN32
    for (char *p = parent; *p; ++p) if (*p == '/') *p = '\\';
    const char separator = '\\';
#else
    const char separator = '/';
#endif
    size_t root = root_length(parent), length = strlen(parent);
    while (length > root && parent[length - 1] == separator) parent[--length] = 0;
    if (length <= root) return 0;
    char *slash = strrchr(parent, separator);
    if (!slash) strcpy(parent, ".");
    else parent[(size_t)(slash - parent) < root ? root : (size_t)(slash - parent)] = 0;
    return change_directory(browser, parent);
}

static void add_location(TsBrowserLocations *locations, const char *path)
{
    if (!path || !root_length(path) || strlen(path) >= TS_BROWSER_PATH_MAX ||
        locations->count >= (int)(sizeof(locations->paths) / sizeof(locations->paths[0]))) return;
    for (int i = 0; i < locations->count; ++i)
        if (!strcmp(locations->paths[i], path)) return;
    locations->labels[locations->count][0] = 0;
    strcpy(locations->paths[locations->count++], path);
}

#ifdef __linux__
static void add_gvfs_locations(TsBrowserLocations *locations)
{
    char dir[TS_BROWSER_PATH_MAX];
    const char *runtime = getenv("XDG_RUNTIME_DIR");
    if (runtime && runtime[0] == '/') {
        if (!join_path(runtime, "gvfs", dir, sizeof(dir))) return;
    } else snprintf(dir, sizeof(dir), "/run/user/%lu/gvfs", (unsigned long)getuid());
    DIR *gvfs = opendir(dir);
    if (!gvfs) return;
    struct dirent *entry;
    while ((entry = readdir(gvfs)) != NULL) {
        char path[TS_BROWSER_PATH_MAX];
        if (entry->d_name[0] != '.' && join_path(dir, entry->d_name, path, sizeof(path)))
            add_location(locations, path);
    }
    closedir(gvfs);
}
#endif

void ts_browser_list_locations(TsBrowserLocations *locations)
{
    locations->count = locations->first = 0;
    locations->selected = -1;
    locations->cursor = locations->select_all = 0;
    locations->address[0] = locations->message[0] = 0;
#ifdef _WIN32
    DWORD drives = GetLogicalDrives();
    char path[] = "A:\\";
    for (int i = 0; i < 26; ++i) if (drives & (1UL << i)) {
        path[0] = (char)('A' + i);
        add_location(locations, path);
        char drive[] = { path[0], ':', 0 };
        char *label = locations->labels[locations->count - 1];
        DWORD capacity = TS_BROWSER_NAME_MAX - 4;
        if (WNetGetConnectionA(drive, label + 5, &capacity) == NO_ERROR) {
            memcpy(label, path, 3);
            memcpy(label + 3, "  ", 2);
        }
    }
#else
#ifdef __linux__
    add_gvfs_locations(locations);
    FILE *mounts = setmntent("/proc/self/mounts", "r");
    if (mounts) {
        struct mntent *m;
        while ((m = getmntent(mounts)) != NULL) {
            if (!strcmp(m->mnt_type, "cifs") || !strcmp(m->mnt_type, "smb3") ||
                !strncmp(m->mnt_type, "nfs", 3) || !strcmp(m->mnt_type, "fuse.sshfs") ||
                !strcmp(m->mnt_type, "davfs") || !strncmp(m->mnt_dir, "/mnt/", 5) ||
                !strncmp(m->mnt_dir, "/media/", 7) || !strncmp(m->mnt_dir, "/run/media/", 11))
                add_location(locations, m->mnt_dir);
        }
        endmntent(mounts);
    }
#endif
    add_location(locations, getenv("HOME"));
    add_location(locations, "/");
#endif
}

void ts_browser_set_filename(TsBrowser *browser, const char *filename)
{
    snprintf(browser->filename, sizeof(browser->filename), "%s",
             filename != NULL ? filename : "");
    browser->filename_cursor = strlen(browser->filename);
    browser->overwrite_armed = 0;
}

void ts_browser_append_filename(TsBrowser *browser, const char *text)
{
    size_t used = strlen(browser->filename);
    size_t cursor = browser->filename_cursor > used ? used : browser->filename_cursor;
    while (text != NULL && *text != '\0' && used < TS_BROWSER_NAME_MAX) {
        unsigned char c = (unsigned char)*text++;
        if (c >= 32u && c <= 126u && c != '/' && c != '\\') {
            memmove(browser->filename + cursor + 1u, browser->filename + cursor,
                    used - cursor + 1u);
            browser->filename[cursor++] = (char)c;
            ++used;
        }
    }
    browser->filename_cursor = cursor;
    browser->overwrite_armed = 0;
}

void ts_browser_backspace_filename(TsBrowser *browser)
{
    size_t length = strlen(browser->filename);
    size_t cursor = browser->filename_cursor > length ? length : browser->filename_cursor;
    if (cursor > 0) {
        memmove(browser->filename + cursor - 1u, browser->filename + cursor,
                length - cursor + 1u);
        browser->filename_cursor = cursor - 1u;
    }
    browser->overwrite_armed = 0;
}

void ts_browser_delete_filename(TsBrowser *browser)
{
    size_t length = strlen(browser->filename);
    size_t cursor = browser->filename_cursor > length ? length : browser->filename_cursor;
    if (cursor < length)
        memmove(browser->filename + cursor, browser->filename + cursor + 1u,
                length - cursor);
    browser->filename_cursor = cursor;
    browser->overwrite_armed = 0;
}

void ts_browser_move_filename_cursor(TsBrowser *browser, int amount)
{
    size_t length = strlen(browser->filename);
    ptrdiff_t position = (ptrdiff_t)(browser->filename_cursor > length ?
                         length : browser->filename_cursor) + amount;
    if (position < 0) position = 0;
    if ((size_t)position > length) position = (ptrdiff_t)length;
    browser->filename_cursor = (size_t)position;
}

void ts_browser_set_filename_cursor(TsBrowser *browser, size_t position)
{
    size_t length = strlen(browser->filename);
    browser->filename_cursor = position > length ? length : position;
}

int ts_browser_destination_path(const TsBrowser *browser, char *path, size_t path_size)
{
    char name[TS_BROWSER_NAME_MAX + 1];
    const char *extension;
    int written;
    if (!ts_browser_mode_edits_filename(browser->mode)) return 0;
    if (browser->filename[0] == '\0') return 0;
    extension = ts_browser_mode_extension(browser->mode);
    if (extension[0] == '\0')
        snprintf(name, sizeof(name), "%s", browser->filename);
    else if (ends_with_case(browser->filename, extension))
        snprintf(name, sizeof(name), "%s", browser->filename);
    else {
        written = snprintf(name, sizeof(name), "%s%s", browser->filename, extension);
        if (written < 0 || (size_t)written >= sizeof(name)) return 0;
    }
    return join_path(browser->directory, name, path, path_size);
}
