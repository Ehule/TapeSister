/* SampleSister v1. All control files are per OS user. Only locally staged,
   numbered WAVs can be imported. Neither the manifest nor the sender can
   request a command, an arbitrary file, a tile number or a replacement. */
#define SS_MAX_BATCH 512
struct CrateDelivery {
    unsigned serial, count;
    struct { size_t page; int slot; TsTileId id; } at[SS_MAX_BATCH];
};

static struct {
    int started;
    Uint32 pid, heartbeat, checked;
    unsigned serial;
    char project[4096], base[1536];
    const TsInstrument *first;
} crate_receiver;

static void crate_path(char *out, size_t size, const char *leaf)
{
    snprintf(out, size, "%s%s", crate_receiver.base, leaf);
}
static int crate_move(const char *from, const char *to)
{
    char a[1600], b[1600];
    crate_path(a, sizeof(a), from); crate_path(b, sizeof(b), to);
#ifdef _WIN32
    return MoveFileExA(a,b,MOVEFILE_REPLACE_EXISTING) != 0;
#else
    return rename(a,b) == 0;
#endif
}
static FILE *crate_file(const char *leaf, const char *mode)
{
    char path[1600];
    crate_path(path,sizeof(path),leaf);
    return fopen(path,mode);
}
static void crate_stop(void)
{
    if (crate_receiver.base[0]) {
        char path[1600];
        crate_path(path,sizeof(path),".ready"); remove(path);
        crate_receiver.base[0] = 0;
    }
}
static void crate_start(void)
{
    crate_receiver.started = 1;
    if (SDL_getenv("SAMPLESISTER_PREVIEW")) return;
    char *root = SDL_GetPrefPath("SampleSister","Bridge");
    if (!root) return;
    const char *dir = root;
#ifdef _WIN32
    /* The decoder uses the CRT's narrow paths. Prefer an ASCII short path
       and refuse a lossy conversion when short names are disabled. */
    WCHAR wide[1024], small[1024];
    char local[1200];
    if (!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,root,-1,wide,1024)) {
        SDL_free(root); return;
    }
    DWORD n = GetShortPathNameW(wide,small,1024);
    BOOL lost = FALSE;
    if (!WideCharToMultiByte(CP_ACP,0,n && n < 1024 ? small : wide,-1,local,sizeof(local),
            NULL,GetACP()==CP_UTF8 ? NULL : &lost) || lost) { SDL_free(root); return; }
    dir = local;
    crate_receiver.pid = GetCurrentProcessId();
#else
    crate_receiver.pid = (Uint32)getpid();
#endif
    if (strlen(dir)<1200)
        snprintf(crate_receiver.base,sizeof(crate_receiver.base),"%s/%08x%016llx",
            dir,(unsigned)crate_receiver.pid,(unsigned long long)SDL_GetPerformanceCounter());
    SDL_free(root);
}
static void crate_ack(CrateDelivery *d, int ok, const char *error)
{
    FILE *f = crate_file(".in/reply.tmp","wb");
    if (!f) return;
    if (ok) {
        fprintf(f,"OK\n");
        for (unsigned i=0; i<d->count; ++i)
            fprintf(f,"%zu %d %llu\n",d->at[i].page,d->at[i].slot+1,
                    (unsigned long long)d->at[i].id);
    } else fprintf(f,"ERR\n%.159s\n",error && *error ? error : "Cancelled before publication");
    int bad = ferror(f);
    if (fclose(f)==0 && !bad) (void)crate_move(".in/reply.tmp",".in/reply");
}
static int crate_decode(FolderImportWorker *w)
{
    CrateDelivery *d = w->delivery;
    FILE *f = crate_file(".in/working","rb");
    char line[256], leaf[40], path[1600];
    unsigned serial = 0;
    long long until = 0;
    snprintf(w->error,sizeof(w->error),"Invalid, expired or redirected crate. Review your destination.");
    if (!f) return 0;
    if (!fgets(line,sizeof(line),f) ||
        sscanf(line,"SSCRATE1 %u %u %lld",&serial,&d->count,&until)!=3 ||
        !d->count || d->count>SS_MAX_BATCH || serial!=d->serial ||
        until < (long long)time(NULL) || until > (long long)time(NULL)+120) {
        fclose(f); return 0;
    }
    for (unsigned i=0;i<d->count;++i) {
        if (!fgets(line,sizeof(line),f) || !strchr(line,'\n') || folder_import_cancelled(w)) {
            fclose(f); return 0;
        }
        line[strcspn(line,"\r\n")] = 0;
        snprintf(leaf,sizeof(leaf),".in/%04u.wav",i);
        crate_path(path,sizeof(path),leaf);
        TsAudioImport a;
        ts_audio_import_init(&a);
        int ok = ts_audio_import_decode_cancelable(&a,path,folder_import_cancelled,w,w->error,sizeof(w->error));
        if (ok) {
            SDL_utf8strlcpy(a.sample.name,line,sizeof(a.sample.name));
            ok = ts_sample_folder_stage_audio(w->load,&a,w->error,sizeof(w->error));
        }
        ts_audio_import_free(&a);
        if (!ok) { fclose(f); return 0; }
        TsSampleFolderSummary pos = ts_sample_folder_summary(w->load);
        d->at[i].page=pos.last_page; d->at[i].slot=pos.last_slot; d->at[i].id=pos.last_id;
    }
    fclose(f);
    return ts_sample_folder_finish(w->load,folder_import_cancelled,w,w->error,sizeof(w->error));
}

static int SDLCALL folder_import_main(void *userdata);
static void crate_poll(TsUiState *ui, TsInstrument *instrument, TsSamplePages *pages, int blocked)
{
    if (!crate_receiver.started) crate_start();
    if (!crate_receiver.base[0] || !pages->page_count) return;
    Uint32 now = SDL_GetTicks();
    if (!crate_receiver.serial || crate_receiver.first != pages->pages[0] ||
        strcmp(crate_receiver.project,ui->project_path)) {
        ++crate_receiver.serial;
        crate_receiver.first=pages->pages[0];
        snprintf(crate_receiver.project,sizeof(crate_receiver.project),"%s",ui->project_path);
        crate_receiver.heartbeat=now-1000u;
    }
    if (now-crate_receiver.heartbeat>=1000u) {
        crate_receiver.heartbeat=now;
        FILE *f=crate_file(".tmp","wb");
        if (f) {
            const char *token=SDL_getenv("SAMPLESISTER_LAUNCH");
            char name[256];
            SDL_utf8strlcpy(name,ui->project_path[0]?path_basename(ui->project_path):"Untitled",sizeof(name));
            name[strcspn(name,"\r\n")]=0;
            fprintf(f,"SSCRATE1\n%u\n%u\n%.48s\n%s\n",crate_receiver.serial,
                (unsigned)crate_receiver.pid,token?token:"-",name);
            if (!fclose(f)) (void)crate_move(".tmp",".ready");
        }
    }
    if (folder_import_worker || now-crate_receiver.checked<125u) return;
    crate_receiver.checked=now;
    /* Claim exactly once. The sender can withdraw an unclaimed request. */
    char path[1600];
    crate_path(path,sizeof(path),".in/request");
    struct stat st;
    if (stat(path,&st) || !crate_move(".in/request",".in/working")) return;
    if (blocked || ui->file_busy || ui_dialog_open(ui) || pages->mosaic_bank || !pages->active_live) {
        crate_ack(NULL,0,"TapeSister is busy. Finish recording, editing or the open dialog and retry.");
        return;
    }
    FolderImportWorker *w=calloc(1,sizeof(*w));
    if (w) w->delivery=calloc(1,sizeof(CrateDelivery));
    if (!w || !w->delivery) {
        free(w); crate_ack(NULL,0,"Out of memory"); return;
    }
    w->delivery->serial=crate_receiver.serial;
    w->load=ts_sample_folder_prepare(pages,instrument,w->error,sizeof(w->error));
    if (w->load) w->thread=SDL_CreateThread(folder_import_main,"SampleSister Crate",w);
    if (!w->thread) {
        crate_ack(NULL,0,w->load?"Cannot start decoder":w->error);
        ts_sample_folder_dispose(w->load); free(w->delivery); free(w); return;
    }
    folder_import_worker=w;
    ui->file_busy=1;
    snprintf(ui->file_busy_label,sizeof(ui->file_busy_label),"RECEIVING");
    snprintf(ui->status,sizeof(ui->status),"RECEIVING SAMPLESISTER CRATE - ESC TO CANCEL");
}
