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
        snprintf(msg,sizeof(msg),"%zu source files are missing. Scan the project directory and subfolders, or leave them unresolved for this preview?",missing);
        const SDL_MessageBoxButtonData choices[]={
            {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT,0,"Cancel"},
            {0,1,"Leave unresolved"},{0,2,"Scan project folder"}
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
            snprintf(msg,sizeof(msg),"%zu unique filename matches and %zu ambiguous references. Accept the unique matches? Filename matching alone cannot verify content.",candidates,ambiguous);
            const SDL_MessageBoxButtonData confirm[]={
                {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT,0,"Cancel"},{0,1,"Leave unresolved"},{0,2,"Accept unique matches"}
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
    TsRppPreviewOptions o={TS_NATIVE_PRESERVE,TS_NATIVE_UNKNOWN,(size_t)1024*1024*1024};
    if(p->multichannel) {
        snprintf(msg,sizeof(msg),"%zu multichannel WAV sources detected. This test branch can only create ordinary mono/stereo cards; native multichannel storage and routing are not ready. Original files are not modified.",p->multichannel);
        const SDL_MessageBoxButtonData choices[]={
            {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT,0,"Cancel"},
            {0,1,"Leave multichannel silent"},{0,2,"FOA stereo preview"},{0,3,"FOA mono preview"}
        };
        int choice=rpp_preview_choice(window,"REAPER spatial preview",msg,choices,4);
        if(choice<=0)goto cancel;
        if(choice>=2)o.multichannel=choice==2?TS_NATIVE_STEREO:TS_NATIVE_MONO;
        if(choice>=2 && p->unknown_four) {
            snprintf(msg,sizeof(msg),"%zu unmarked four-channel sources. Only select FuMa or AmbiX if you know these recordings use that format. Tagged sources keep their own interpretation. Other channel layouts remain silent.",p->unknown_four);
            const SDL_MessageBoxButtonData layouts[]={
                {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT,0,"Cancel"},{0,1,"Leave unknown silent"},
                {0,2,"Interpret unknown as FuMa"},{0,3,"Interpret unknown as AmbiX"}
            };
            choice=rpp_preview_choice(window,"Confirm unmarked FOA format",msg,layouts,4);
            if(choice<=0)goto cancel;
            o.untagged_four=choice==2?TS_NATIVE_FUMA:choice==3?TS_NATIVE_AMBIX:TS_NATIVE_UNKNOWN;
        }
    }
    if(!ts_rpp_preview_prepare(p,&o,error,sizeof(error)))goto fail;
    snprintf(msg,sizeof(msg),"%zu editable audio cards, %zu unavailable cards, %zu gain limits.\n\nThis is a linear arrangement preview. Fades are linear approximations; FX, automation, encoder hints and native FOA routing are not applied. Unavailable cards are silent placeholders and cannot yet be relinked after import. Add a NEW Gallery canvas?",p->ready,p->unavailable,p->limited);
    const SDL_MessageBoxButtonData confirm[]={
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT,0,"Cancel"},
        {0,1,"Add preview canvas"}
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
        double end=0,extent=0;
        for(size_t i=0;i<p->card_count;++i){
            end=fmax(end,p->cards[i].item.position+p->cards[i].item.length);
            extent=fmax(extent,scene->events[i].x+scene->events[i].width);
        }
        canvas->scale=end>0?fmax(.000001,fmin(24,350/end)):24;
        canvas->hscale=extent>0?fmax(TS_MOSAIC_MIN_HSCALE,fmin(1,450/extent)):1;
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
