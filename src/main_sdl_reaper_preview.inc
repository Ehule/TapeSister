/* Experimental REAPER import: build a private scene before publishing.
   No changes to the audio callback or existing canvas. Not the native FOA editor. */
#include "tapesister/reaper_preview_mosaic.h"

static int rpp_preview_choice(SDL_Window *window,const char *title,const char *message,
                              const SDL_MessageBoxButtonData *buttons,int count)
{
    SDL_MessageBoxData box={SDL_MESSAGEBOX_INFORMATION,window,title,message,count,buttons,NULL};
    int chosen=-1;
    return SDL_ShowMessageBox(&box,&chosen)==0?chosen:-1;
}
static int rpp_preview_extension(const char *path)
{
    size_t n=path?strlen(path):0;
    return n>=4 && path[n-4]=='.' &&
        tolower((unsigned char)path[n-3])=='r' &&
        tolower((unsigned char)path[n-2])=='p' &&
        tolower((unsigned char)path[n-1])=='p';
}
static void rpp_preview_drop(SDL_Window *window,SDL_AudioDeviceID device,AudioState *audio,
    TsUiState *ui,TsInstrument *bank,MosaicController *c,const char *path)
{
    if(!c->pages || ui_dialog_open(ui) || ui->midi_learn_active || ui->router_open ||
       ui->master_eq_open || ui->mosaic_grab || mosaic_gallery_busy(audio,ui,c) ||
       ui->mosaic_playing || (c->pages->gallery && (c->pages->gallery->player.running ||
       c->pages->gallery->outgoing>=0 || c->pages->gallery->count>=TS_GALLERY_LIMIT))) {
        snprintf(ui->status,sizeof(ui->status),"STOP PLAYBACK / CLOSE EDITORS / CHECK GALLERY SPACE FIRST");return;
    }
    char error[160]={0},msg[512],directory[TS_MEDIA_PATH];
    TsRppPreview *p=ts_rpp_preview_open(path,error,sizeof(error));
    if(!p)goto fail;
    size_t missing=0;
    for(size_t i=0;i<p->asset_count;++i)missing+=p->assets[i].ref.state!=TS_MEDIA_LINKED;
    if(missing) {
        snprintf(msg,sizeof(msg),"%zu source files are missing.\n\nScan: search the project folder and subfolders.\nIgnore: leave missing sources silent.\nCancel: do not import.",missing);
        const SDL_MessageBoxButtonData choices[]={
            {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT,0,"Cancel"},
            {0,1,"Ignore"},{0,2,"Scan"}
        };
        int choice=rpp_preview_choice(window,"Missing REAPER audio",msg,choices,3);
        if(choice<=0)goto cancel;
        if(choice==2) {
            int n=snprintf(directory,sizeof(directory),"%s",path);
            if(n<0 || (size_t)n>=sizeof(directory)){snprintf(error,sizeof(error),"Project path too long");goto fail;}
            char *last=NULL;
            for(char *s=directory;*s;++s)if(*s=='/' || *s=='\\')last=s;
            if(last)last[1]=0;else strcpy(directory,".");
            if(!ts_rpp_preview_scan_folder(p,directory,0,error,sizeof(error)))goto fail;
            size_t candidates=0,ambiguous=0;
            for(size_t i=0;i<p->asset_count;++i){
                candidates+=p->assets[i].ref.state==TS_MEDIA_CANDIDATE;
                ambiguous+=p->assets[i].ref.state==TS_MEDIA_AMBIGUOUS;
            }
            snprintf(msg,sizeof(msg),"%zu unique filename matches; %zu ambiguous.\n\nUse: accept unique matches only.\nIgnore: leave these sources unresolved.\nFilename matching cannot verify content.",candidates,ambiguous);
            const SDL_MessageBoxButtonData confirm[]={
                {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT,0,"Cancel"},{0,1,"Ignore"},{0,2,"Use"}
            };
            choice=rpp_preview_choice(window,"Review relocated sources",msg,confirm,3);
            if(choice<=0)goto cancel;
            if(choice==2)for(size_t i=0;i<p->asset_count;++i){
                TsMediaRef *r=&p->assets[i].ref;
                if(r->state==TS_MEDIA_CANDIDATE)(void)ts_media_locate(r,r->candidate,NULL,NULL);
            }
        }
    }
    ts_rpp_preview_inspect(p);
    TsRppPreviewOptions o={TS_NATIVE_PRESERVE,TS_NATIVE_UNKNOWN,(size_t)1024*1024*1024,1};
    if(p->multichannel) {
        snprintf(msg,sizeof(msg),"%zu multichannel WAV sources detected.\n\nStereo / Mono: retain confirmed four-channel FOA\nand create a decoded monitor.\nSilent: leave multichannel sources silent.\nNative bus and spatial editing are not ready.\nOriginal files are not modified.",p->multichannel);
        const SDL_MessageBoxButtonData choices[]={
            {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT,0,"Cancel"},
            {0,1,"Silent"},{0,2,"Stereo"},{0,3,"Mono"}
        };
        int choice=rpp_preview_choice(window,"REAPER spatial preview",msg,choices,4);
        if(choice<=0)goto cancel;
        if(choice>=2)o.multichannel=choice==2?TS_NATIVE_STEREO:TS_NATIVE_MONO;
        if(choice>=2 && p->unknown_four) {
            snprintf(msg,sizeof(msg),"%zu unmarked four-channel sources.\n\nFuMa: legacy ATK B-format (WXYZ).\nAmbiX: ACN/SN3D.\nSilent: do not guess the format.\nSelect a format only if you know it is correct.\nTagged sources keep their own interpretation.",p->unknown_four);
            const SDL_MessageBoxButtonData layouts[]={
                {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT,0,"Cancel"},{0,1,"Silent"},
                {0,2,"FuMa"},{0,3,"AmbiX"}
            };
            choice=rpp_preview_choice(window,"Confirm unmarked FOA format",msg,layouts,4);
            if(choice<=0)goto cancel;
            o.untagged_four=choice==2?TS_NATIVE_FUMA:choice==3?TS_NATIVE_AMBIX:TS_NATIVE_UNKNOWN;
        }
    }
    if(!ts_rpp_preview_prepare(p,&o,error,sizeof(error)))goto fail;
    size_t retained=0,missing_cards=0,unsupported=0,bad_media=0,bad_range=0;
    for(size_t j=0;j<p->card_count;++j){
        const TsRppPreviewCard *card=&p->cards[j];
        if(card->status==TS_RPP_READY && card->asset<p->asset_count && p->assets[card->asset].foa.data)++retained;
        else if(card->status==TS_RPP_MISSING)++missing_cards;
        else if(card->status==TS_RPP_UNSUPPORTED)++unsupported;
        else if(card->status==TS_RPP_BAD_MEDIA)++bad_media;
        else if(card->status==TS_RPP_BAD_RANGE)++bad_range;
    }
    snprintf(msg,sizeof(msg),"%zu playable cards (%zu with retained FOA).\n%zu missing / %zu unsupported / %zu unreadable or limit / %zu invalid range.\n%zu gain limits.\n\nLinear fades; no FX or automation.\nFOA uses decoded monitoring; spatial editor and bus pending.\nSilent cards show the reason in their name.\n\nAdd a new Gallery canvas?",p->ready,retained,missing_cards,unsupported,bad_media,bad_range,p->limited);
    const SDL_MessageBoxButtonData confirm[]={
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT,0,"Cancel"},
        {0,1,"Add"}
    };
    if(rpp_preview_choice(window,"Review REAPER import",msg,confirm,2)!=1)goto cancel;
    TsMosaic *scene=ts_rpp_preview_scene(p,1,error,sizeof(error));
    if(!scene)goto fail;
    /* Enable/append while excluding the audio callback; decoding and source
       cloning have already completed. Never replace or start another canvas. */
    if(device)SDL_LockAudioDevice(device);
    int ok=ts_sample_pages_enable_gallery(c->pages,error,sizeof(error));
    TsMosaicGallery *g=c->pages->gallery;
    if(ok)ok=ts_gallery_append_prepared(g,scene,error,sizeof(error));
    if(ok) {
        const char *name=path;
        for(const char *s=path;*s;++s)if(*s=='/' || *s=='\\')name=s+1;
        TsMosaicCanvas *canvas=&g->canvas[g->count-1];
        snprintf(canvas->name,sizeof(canvas->name),"RPP %.42s",name);
        mosaic_fit_view(scene,ts_ui_mosaic_canvas_right(ui),
            &canvas->scale,&canvas->hscale,&canvas->xscroll);
        canvas->scroll=0;
        audio->gallery=ui->mosaic_gallery=g;
        ui->mosaic_gallery_selected=g->count-1;
        mosaic_gallery_snapshot(ui,g);
    }
    if(device)SDL_UnlockAudioDevice(device);
    if(!ok){ts_mosaic_free(scene);goto fail;}
    ui->project_modified=1;ui->mosaic_gallery_open=1;
    matrix_window.dirty=1;mx_rows(c->pages,bank);
    snprintf(ui->status,sizeof(ui->status),"RPP PREVIEW ADDED / %zu AUDIO + %zu SILENT / ENTER NEW CANVAS IN GALLERY",p->ready,p->unavailable);
    snprintf(ui->mosaic_gallery_status,sizeof(ui->mosaic_gallery_status),"%s",ui->status);
    ts_rpp_preview_free(p);return;
cancel:
    snprintf(ui->status,sizeof(ui->status),"REAPER IMPORT CANCELLED / CURRENT CANVAS UNCHANGED");
    ts_rpp_preview_free(p);return;
fail:
    snprintf(ui->status,sizeof(ui->status),"REAPER PREVIEW: %.110s",error[0]?error:"Import failed");
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"REAPER preview failed",ui->status,window);
    ts_rpp_preview_free(p);
}
