#include "tapesister/reaper_preview.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define PI 3.14159265358979323846
static int err(char *e,size_t n,const char *s){if(e && n)snprintf(e,n,"%s",s);return 0;}
static int collect(const TsRppItem *i,void *v)
{
    TsRppPreview *p=v;
    if(p->card_count>=TS_RPP_PREVIEW_LIMIT)return 0;
    p->cards[p->card_count++].item=*i;return 1;
}
void ts_rpp_preview_free(TsRppPreview *p)
{
    if(!p)return;
    for(size_t i=0;i<p->asset_count;++i){ts_native_audio_free(&p->assets[i].audio);ts_native_audio_free(&p->assets[i].foa);}
    free(p->assets);free(p->cards);free(p);
}
TsRppPreview *ts_rpp_preview_open(const char *path,char *error,size_t size)
{
    if(!path || !*path){err(error,size,"Choose an RPP file");return NULL;}
    FILE *f=fopen(path,"rb");if(!f){err(error,size,"Cannot open REAPER project");return NULL;}
    TsRppPreview *p=calloc(1,sizeof(*p));
    if(p){p->cards=calloc(TS_RPP_PREVIEW_LIMIT,sizeof(*p->cards));p->assets=calloc(TS_RPP_PREVIEW_LIMIT,sizeof(*p->assets));}
    int ok=p && p->cards && p->assets && ts_rpp_scan(f,collect,p);fclose(f);
    if(!ok || !p->card_count){ts_rpp_preview_free(p);err(error,size,"Invalid, empty or over-capacity REAPER project");return NULL;}
    char project[TS_MEDIA_PATH];
    int n=snprintf(project,sizeof(project),"%s%s",strchr(path,'/') || strchr(path,'\\')?"":"./",path);
    if(n<0 || (size_t)n>=sizeof(project)){ts_rpp_preview_free(p);err(error,size,"Project path too long");return NULL;}
    for(size_t j=0;j<p->card_count;++j){
        TsRppPreviewCard *c=&p->cards[j];size_t k=0;
        if(!c->item.path[0]){c->asset=SIZE_MAX;continue;}
        while(k<p->asset_count && strcmp(p->assets[k].ref.original,c->item.path))++k;
        if(k==p->asset_count){
            if(!ts_media_init(&p->assets[k].ref,project,c->item.path,NULL,NULL)){
                ts_rpp_preview_free(p);err(error,size,"Invalid source reference");return NULL;
            }
            ++p->asset_count;
        }
        c->asset=k;
    }
    return p;
}
int ts_rpp_preview_scan_folder(TsRppPreview *p,const char *folder,int accept_unique,char *e,size_t n)
{
    if(!p || !p->asset_count)return err(e,n,"No media references");
    TsMediaRef *r=malloc(p->asset_count*sizeof(*r));if(!r)return err(e,n,"Not enough memory for folder scan");
    for(size_t i=0;i<p->asset_count;++i)r[i]=p->assets[i].ref;
    int ok=ts_media_scan(r,p->asset_count,folder,1,200000,NULL,NULL,NULL);
    if(ok){for(size_t i=0;i<p->asset_count;++i){if(accept_unique && r[i].state==TS_MEDIA_CANDIDATE)(void)ts_media_locate(&r[i],r[i].candidate,NULL,NULL);p->assets[i].ref=r[i];}}
    free(r);return ok?1:err(e,n,"Folder search failed or exceeded scan limit");
}
void ts_rpp_preview_inspect(TsRppPreview *p)
{
    if(!p)return;
    p->multichannel=p->unknown_four=0;
    for(size_t i=0;i<p->asset_count;++i){
        TsRppPreviewAsset *a=&p->assets[i];a->inspected=0;memset(&a->info,0,sizeof(a->info));
        if(a->ref.state!=TS_MEDIA_LINKED)continue;
        FILE *f=fopen(a->ref.resolved,"rb");if(!f)continue;
        a->inspected=ts_native_wav_probe(f,&a->info);fclose(f);
        if(a->inspected && a->info.channels>2){++p->multichannel;if(a->info.channels==4 && a->info.layout==TS_NATIVE_UNKNOWN)++p->unknown_four;}
    }
}
/* Distinct deterministic track colours; raw REAPER PEAKCOL is platform-dependent. */
static uint32_t color(unsigned track)
{
    double h=fmod((double)track*.618033988749895,1.)*6.;unsigned sector=(unsigned)h;
    double f=h-sector,p=.27,q=.79-(.79-p)*f,t=p+(.79-p)*f;
    double rgb[6][3]={{.79,t,p},{q,.79,p},{p,.79,t},{p,q,.79},{t,p,.79},{.79,p,q}};
    return UINT32_C(0xff000000)|((uint32_t)(rgb[sector][0]*255)<<16)|((uint32_t)(rgb[sector][1]*255)<<8)|(uint32_t)(rgb[sector][2]*255);
}
static TsRppPreviewStatus decode(TsRppPreviewAsset *a,const TsRppPreviewOptions *o,size_t *remaining)
{
    a->detail="ready";
    if(a->ref.state!=TS_MEDIA_LINKED){a->detail="missing media";return TS_RPP_MISSING;}
    if(!a->inspected){a->detail="unrecognized WAV header or format";return TS_RPP_BAD_MEDIA;}
    unsigned ch=a->info.channels;TsNativeLayout layout=a->info.layout;
    if(ch>2){
        if(ch!=4){a->detail="not four-channel first-order FOA";return TS_RPP_UNSUPPORTED;}
        if(o->multichannel==TS_NATIVE_PRESERVE){a->detail="silent multichannel selected";return TS_RPP_UNSUPPORTED;}
        if(layout==TS_NATIVE_UNKNOWN)layout=o->untagged_four;
        if(layout!=TS_NATIVE_FUMA && layout!=TS_NATIVE_AMBIX){a->detail="unconfirmed FOA layout";return TS_RPP_UNSUPPORTED;}
    }
    if(a->info.frames<2 || a->info.frames>100000000 || a->info.frames>SIZE_MAX/ch/sizeof(float)){a->detail="unsupported source size";return TS_RPP_BAD_MEDIA;}
    size_t native_bytes=a->info.frames*ch*sizeof(float),output_channels=ch<=2?ch:o->multichannel==TS_NATIVE_MONO?1:2;
    size_t output_bytes=a->info.frames*output_channels*sizeof(float);
    if(native_bytes>*remaining || (ch>2 && output_bytes>*remaining-native_bytes)){a->detail="staging memory limit";return TS_RPP_BAD_MEDIA;}
    FILE *f=fopen(a->ref.resolved,"rb");if(!f){a->detail="cannot reopen media";return TS_RPP_MISSING;}
    TsNativeAudio raw={0};int ok=ts_native_wav_read(f,native_bytes,&raw);fclose(f);
    if(!ok || raw.frames!=a->info.frames || raw.channels!=ch || raw.rate!=a->info.rate || raw.layout!=a->info.layout){ts_native_audio_free(&raw);a->detail="damaged or changed WAV";return TS_RPP_BAD_MEDIA;}
    if(ch<=2){a->audio=raw;*remaining-=native_bytes;return TS_RPP_READY;}
    raw.layout=layout;TsFoaCardTransform transform;TsFoaMonitor monitor;
    if(!ts_foa_card_prepare(&transform,layout,0,0,0,1) || !ts_foa_monitor_prepare(&monitor,(unsigned)output_channels,0,0,PI/2)){ts_native_audio_free(&raw);return TS_RPP_UNSUPPORTED;}
    TsNativeAudio converted={malloc(output_bytes),raw.frames,raw.rate,(unsigned)output_channels,0,TS_NATIVE_UNKNOWN};
    if(!converted.data){ts_native_audio_free(&raw);return TS_RPP_BAD_MEDIA;}
    for(size_t j=0;j<raw.frames;++j){double field[4];if(!ts_foa_card_frame(&raw,&transform,(double)j,1,field) || !ts_foa_monitor_frame(&monitor,field,converted.data+j*output_channels)){ts_native_audio_free(&raw);ts_native_audio_free(&converted);return TS_RPP_BAD_MEDIA;}}
    if(o->retain_foa){a->foa=raw;*remaining-=native_bytes;}else ts_native_audio_free(&raw);
    a->audio=converted;*remaining-=output_bytes;return TS_RPP_READY;
}
int ts_rpp_preview_prepare(TsRppPreview *p,const TsRppPreviewOptions *o,char *e,size_t n)
{
    if(!p || !o || !o->memory_budget || o->multichannel<TS_NATIVE_PRESERVE || o->multichannel>TS_NATIVE_STEREO || (o->untagged_four!=TS_NATIVE_UNKNOWN && o->untagged_four!=TS_NATIVE_FUMA && o->untagged_four!=TS_NATIVE_AMBIX))return err(e,n,"Invalid preview settings");
    p->ready=p->unavailable=p->limited=0;size_t remaining=o->memory_budget;
    ts_rpp_preview_inspect(p);
    for(size_t k=0;k<p->asset_count;++k){ts_native_audio_free(&p->assets[k].audio);ts_native_audio_free(&p->assets[k].foa);}
    for(size_t k=0;k<p->asset_count;++k)p->assets[k].status=decode(&p->assets[k],o,&remaining);
    for(size_t j=0;j<p->card_count;++j){
        TsRppPreviewCard *c=&p->cards[j];const TsRppItem *i=&c->item;
        c->status=TS_RPP_UNSUPPORTED;c->first=c->last=0;c->looping=c->gain_limited=0;c->color=color(i->track);
        double gain=i->gain*i->take_gain*i->track_gain;
        c->gain=isfinite(gain)&&gain>=0?fmin(2,gain):0;c->gain_limited=gain>2;
        c->fade_in=i->auto_in>0?i->auto_in:i->fade_in;c->fade_out=i->auto_out>0?i->auto_out:i->fade_out;
        if(!isfinite(i->position)||!isfinite(i->length)||i->position<0||i->position>86400||i->length<=0||i->length>86400||!isfinite(gain)||gain<0||!isfinite(c->fade_in)||!isfinite(c->fade_out)||c->fade_in<0||c->fade_out<0||c->fade_in>86400||c->fade_out>86400)c->status=TS_RPP_BAD_RANGE;
        else if(!i->flags && c->asset<p->asset_count){
            TsRppPreviewAsset *a=&p->assets[c->asset];c->status=a->status;
            if(c->status==TS_RPP_READY){
                double first=round(i->source_offset*a->audio.rate),span=round(i->length*a->audio.rate),end=first+span;
                if(first<0 || first>=a->audio.frames || span<1)c->status=TS_RPP_BAD_RANGE;
                else if(i->loop && end>(double)a->audio.frames+1 && first!=0)c->status=TS_RPP_UNSUPPORTED;
                else {c->first=(size_t)first;c->last=(size_t)fmin(end,(double)a->audio.frames);c->looping=i->loop && end>(double)a->audio.frames+1;if(c->last<=c->first)c->status=TS_RPP_BAD_RANGE;}
            }
        }
        if(c->status==TS_RPP_READY){++p->ready;p->limited+=c->gain_limited!=0;}else ++p->unavailable;
    }
    return 1;
}
const char *ts_rpp_preview_status(TsRppPreviewStatus s)
{
    switch(s){case TS_RPP_READY:return "ready";case TS_RPP_MISSING:return "missing";case TS_RPP_UNSUPPORTED:return "unsupported";case TS_RPP_BAD_MEDIA:return "unreadable/limit";case TS_RPP_BAD_RANGE:return "invalid range";default:return "unknown";}
}
