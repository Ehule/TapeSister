/* Collect reuses the native, pinned Save worker. No export code runs on the
   device. The only publication is a final sibling-directory rename. */
#include "tapesister/visual_media.h"
#include "tapesister/spatial_source.h"
#include "main_sdl_collect_picker.inc"

typedef struct CollectVisual {
    char source[1024],relative[96];
    int pool;
    struct CollectVisual *next;
} CollectVisual;
struct PerformanceCopy {
    TsGallerySet set;
    CollectList choices;
    char destination[1024],parent[1024],root[1024];
    CollectVisual *visual;
    int visuals;
    FILE *index;
    unsigned files;
};
static void collect_copy_free(PerformanceCopy *c)
{
    if(!c)return;
    while(c->visual){CollectVisual *p=c->visual;c->visual=p->next;free(p);}
    collect_clear(&c->choices);
    free(c);
}
static int collect_error(char *error,size_t size,const char *message,const char *name)
{
    snprintf(error,size,"%s / %.110s",message,name);return 0;
}
/* Portable, unambiguous components for Windows and Linux. Never follow
   directory links while collecting a pool or checking a moved inventory. */
static int collect_leaf(const char *name)
{
    if(!name || !*name || strchr(" .",name[strlen(name)-1]) || strpbrk(name,"/\\:*?\"<>|"))return 0;
    for(const unsigned char *p=(const unsigned char *)name;*p;p++)if(*p<32 || *p==127)return 0;
    size_t n=strcspn(name,".");
    if(n==3 && (!SDL_strncasecmp(name,"CON",3) || !SDL_strncasecmp(name,"PRN",3) ||
                !SDL_strncasecmp(name,"AUX",3) || !SDL_strncasecmp(name,"NUL",3)))return 0;
    if(n==4 && (!SDL_strncasecmp(name,"COM",3) || !SDL_strncasecmp(name,"LPT",3)) &&
        name[3]>='0' && name[3]<='9')return 0;
    return 1;
}
enum { COLLECT_BAD=-1,COLLECT_MISSING,COLLECT_FILE,COLLECT_DIR };
static int collect_kind(const char *path)
{
    ArchiveStat st;
#ifdef _WIN32
    DWORD attr=GetFileAttributesA(path);
    if(attr==INVALID_FILE_ATTRIBUTES){
        DWORD why=GetLastError();
        return why==ERROR_FILE_NOT_FOUND || why==ERROR_PATH_NOT_FOUND?COLLECT_MISSING:COLLECT_BAD;
    }
    if((attr&FILE_ATTRIBUTE_REPARSE_POINT) || archive_stat(path,&st))return COLLECT_BAD;
#else
    if(lstat(path,&st))return errno==ENOENT?COLLECT_MISSING:COLLECT_BAD;
#endif
    return S_ISDIR(st.st_mode)?COLLECT_DIR:S_ISREG(st.st_mode)?COLLECT_FILE:COLLECT_BAD;
}
static int collect_inside(const char *root,const char *relative,char *full,size_t capacity,int kind)
{
    char copy[1024];
    if(SDL_strlcpy(copy,relative,sizeof copy)>=sizeof copy ||
       SDL_strlcpy(full,root,capacity)>=capacity || collect_kind(root)!=COLLECT_DIR)return 0;
    for(char *part=copy;;){
        char *slash=strchr(part,'/');
        if(slash)*slash=0;
        if(!collect_leaf(part) || SDL_strlcat(full,"/",capacity)>=capacity ||
           SDL_strlcat(full,part,capacity)>=capacity || collect_kind(full)!=(slash?COLLECT_DIR:kind))return 0;
        if(!slash)return 1;
        part=slash+1;
    }
}
static int collect_snapshot(ProjectSaveWorker *w,const TsUiState *ui,const char *path,char *error,size_t n)
{
    TsMosaicGallery *g=w->pages.gallery;
    if(!collect_ready(g,error,n))return 0;
    const char *name=path_basename(path);
    if(g->set_index!=ui->gallery_sets.index ||
       strcmp(g->sets[g->set_index].name,ui->gallery_sets.active))
        return collect_error(error,n,"Set changed","reopen Collect");
    if(!collect_leaf(name) || strlen(name)>TS_BROWSER_NAME_MAX-4 ||
       strlen(path)+strlen(name)+6>sizeof w->path || strlen(path)+36>=sizeof collect_library)
        return collect_error(error,n,"Choose a shorter portable folder name",name);
    if(collect_kind(path)!=COLLECT_MISSING)
        return collect_error(error,n,"Choose a new folder",name);
    PerformanceCopy *c=w->collect=calloc(1,sizeof *c);
    if(!c)return collect_error(error,n,"Out of memory",name);
    if(!parent_directory_of(path,c->parent,sizeof c->parent))return collect_error(error,n,"Missing destination parent",path);
    SDL_strlcpy(c->destination,path,sizeof c->destination);
    SDL_strlcpy(c->choices.evolution,collect_picker.evolution,sizeof c->choices.evolution);
    SDL_strlcpy(c->choices.instruments,collect_picker.instruments,sizeof c->choices.instruments);
    for(size_t i=0;i<collect_picker.count;i++){
        CollectItem *it=collect_picker.item+i;
        if(it->chosen && !collect_add(&c->choices,it->kind,it->id,it->path,it->label))
            return collect_error(error,n,"Out of memory",it->label);
    }
    /* Keep stable canvas IDs, even when the opener is not the project root
       or a Form returns to the same canvas multiple times. */
    c->set=g->sets[g->set_index];c->set.plan=g->sequence;
    g->sets=&c->set;g->set_count=1;g->set_index=0;
    int count=0;
    for(int i=0;i<g->count;i++){
        uint64_t id=g->canvas[i].id;
        for(int j=0;j<g->sequence.length;j++)if(g->sequence.step[j].canvas_id==id){
            if(id==g->sequence.step[0].canvas_id)g->active=count;
            g->canvas[count++]=g->canvas[i];break;
        }
    }
    g->count=count;g->root=g->canvas[0].scene;
    w->pages.mosaic=g->canvas[g->active].scene;
    w->state.view.time=0;
    return 1;
}
static int collect_dir(const char *base,const char *name,char *out,size_t cap)
{
    return project_archive_join(out,cap,base,name) && !archive_mkdir(out);
}
/* Stream in bounded chunks. The destination is read back using the same
   inventory check used on the stage computer. */
static int collect_stream(const char *source,const char *destination,uint64_t *bytes,uint64_t *hash)
{
    if(collect_kind(source)!=COLLECT_FILE)return 0;
    FILE *in=fopen(source,"rb");if(!in)return 0;
    FILE *out=destination?fopen(destination,"wbx"):NULL;
    int ok=!destination || out;
    unsigned char block[65536];*hash=UINT64_C(14695981039346656037);*bytes=0;
    while(ok){
        size_t n=fread(block,1,sizeof block,in);
        if(n){
            if((out && fwrite(block,1,n,out)!=n) || !ts_save_io_poll(out?n:0)){ok=0;break;}
            *bytes+=n;*hash=ts_save_io_hash(*hash,block,n);
        }
        if(n<sizeof block){ok=feof(in) && !ferror(in);break;}
    }
    if(fclose(in))ok=0;
    if(out && fclose(out))ok=0;
    return ok;
}
/* A KEEP or a paired recording can be several hours long. Inspect the
   header and declared byte count of the copy without decoding it in RAM. */
static int collect_recording_valid(const char *path,uint64_t bytes)
{
    FILE *f=fopen(path,"rb");if(!f)return 0;
    unsigned char h[80];size_t n=fread(h,1,sizeof h,f);
    int ok=0;
    if(n>=12 && !memcmp(h,"RIFF",4)){
        uint32_t size;memcpy(&size,h+4,sizeof size);
        TsNativeWavInfo info;rewind(f);
        ok=(uint64_t)SDL_SwapLE32(size)+8<=bytes && ts_native_wav_probe(f,&info);
    }else if(n==80 && bytes>80 && !memcmp(h,"RF64",4) && !memcmp(h+8,"WAVEds64",8)
             && !memcmp(h+72,"data",4)){
        uint64_t size,data;memcpy(&size,h+20,8);memcpy(&data,h+28,8);
        ok=SDL_SwapLE64(size)==bytes-8 && SDL_SwapLE64(data)==bytes-80;
    }
    fclose(f);return ok;
}
static int collect_file(ProjectSaveWorker *w,const char *source,const char *relative,int mutable)
{
    PerformanceCopy *c=w->collect;
    char target[1024];uint64_t bytes,hash;
    if(!project_archive_join(target,sizeof target,c->root,relative) ||
       strlen(c->destination)+14+strlen(relative)>=sizeof target ||
       !ts_save_io_stage("Collecting",relative) || !collect_stream(source,target,&bytes,&hash) ||
       (!bytes && !mutable))return collect_error(w->error,sizeof w->error,"Missing or unwritable",relative);
    if(!strncmp(relative,"Captures/",9) && collect_suffix(relative,".wav") &&
       !collect_recording_valid(target,bytes))
        return collect_error(w->error,sizeof w->error,"Incomplete recording",relative);
    /* Listening decisions are deliberately appendable after handoff. */
    if(!mutable){
        if(fprintf(c->index,"FILE %llu %016llx %s\n",(unsigned long long)bytes,(unsigned long long)hash,relative)<0)
            return collect_error(w->error,sizeof w->error,"Cannot write inventory",relative);
        c->files++;
    }
    return 1;
}
static int collect_capture(ProjectSaveWorker *w,const CollectItem *it)
{
    const char *name=path_basename(it->path);
    char dest[1024],source[1200];
    if(!collect_leaf(name) || !project_archive_join(dest,sizeof dest,"Captures",name))
        return collect_error(w->error,sizeof w->error,"Rename this file before collecting",name);
    if(!collect_file(w,it->path,dest,0))return 0;
    if(it->kind==TS_COLLECT_SCORE){
        if(!project_archive_join(source,sizeof source,w->collect->root,dest) || !cw_score_read(source,NULL))
            return collect_error(w->error,sizeof w->error,"Invalid score",name);
        if(SDL_strlcpy(source,it->path,sizeof source)>=sizeof source)return 0;
        strcpy(strrchr(source,'.'),".wav");
        if(collect_kind(source)!=COLLECT_MISSING){
            strcpy(strrchr(dest,'.'),".wav");
            if(!collect_file(w,source,dest,0))return 0;
        }
    }
    return 1;
}
static int collect_instrument(ProjectSaveWorker *w,int id)
{
    char dir[1024],source[1024],relative[96],label[64];
    PerformanceCopy *c=w->collect;
    snprintf(label,sizeof label,"Instruments/I%05d",id);
    if(!collect_dir(c->root,label,dir,sizeof dir))return collect_error(w->error,sizeof w->error,"Cannot create",label);
    snprintf(source,sizeof source,"%sI%05d",c->choices.instruments,id);
    if(collect_kind(source)!=COLLECT_DIR)return collect_error(w->error,sizeof w->error,"Missing instrument",label);
    for(int i=0;i<2;i++){
        const char *file=i?"patch.txt":"Source.wav";
        snprintf(source,sizeof source,"%sI%05d/%s",c->choices.instruments,id,file);
        snprintf(relative,sizeof relative,"%s/%s",label,file);
        if(!collect_file(w,source,relative,0))return 0;
    }
    char root[900];PersonalPatch patch;unsigned long long signature;
    TsSample sample={0};double peak;
    int ok=project_archive_join(root,sizeof root,c->root,"Instruments/") &&
        personal_read_at(root,id,&patch,&signature) && project_archive_join(source,sizeof source,dir,"Source.wav") &&
        evo_read(&sample,source) && evo_rms(&sample,&peak)>0 && peak<=1 &&
        personal_signature(&sample)==signature;
    ts_sample_free(&sample);
    return ok || collect_error(w->error,sizeof w->error,"Instrument and source do not match",label);
}
static int collect_generation(ProjectSaveWorker *w,int id,unsigned char *needed)
{
    PerformanceCopy *c=w->collect;
    char dir[1024],source[1024],relative[128],label[64];EvoRecipe recipe;
    snprintf(label,sizeof label,"Evolution/G%05d",id);
    snprintf(source,sizeof source,"%sG%05d",c->choices.evolution,id);
    if(collect_kind(source)!=COLLECT_DIR || !evo_recipe(c->choices.evolution,id,&recipe))
        return collect_error(w->error,sizeof w->error,"Missing or invalid generation",label);
    int parents[]={recipe.a,recipe.b};
    for(int k=0;k<2;k++)if(parents[k]){
        if(parents[k]<10 || parents[k]%10>8)return collect_error(w->error,sizeof w->error,"Invalid parent",label);
        needed[parents[k]/10]=1;
    }
    if(!collect_dir(c->root,label,dir,sizeof dir))return collect_error(w->error,sizeof w->error,"Cannot create",label);
    for(int slot=0;slot<=12;slot++){
        if(slot==10 && !recipe.state)continue;
        evo_path(source,c->choices.evolution,id,slot);
        if(slot==12 && collect_kind(source)==COLLECT_MISSING)continue;
        snprintf(relative,sizeof relative,"%s/%.25s",label,path_basename(source));
        if(!collect_file(w,source,relative,slot==12))return 0;
        if(slot<11){
            TsSample sample={0};
            int ok=project_archive_join(source,sizeof source,c->root,relative) && evo_read(&sample,source);
            ts_sample_free(&sample);
            if(!ok)return collect_error(w->error,sizeof w->error,"Invalid family audio",relative);
        }
    }
    return 1;
}
static int collect_choices(ProjectSaveWorker *w)
{
    CollectList *list=&w->collect->choices;
    unsigned char *needed=calloc(EVO_MAX+1,1);
    if(!needed)return collect_error(w->error,sizeof w->error,"Out of memory","family list");
    int ok=1,latest=0;
    for(size_t i=0;ok && i<list->count;i++){
        CollectItem *it=list->item+i;
        if(it->kind==TS_COLLECT_INSTRUMENT)ok=collect_instrument(w,it->id);
        else if(it->kind==TS_COLLECT_EVOLUTION){
            needed[it->id]=1;latest=SDL_max(latest,it->id);
        }else ok=collect_capture(w,it);
    }
    /* Recipe validation requires strictly earlier parents. A descending
       walk visits each ancestor once, without a recursive call stack. */
    for(int id=latest;ok && id>0;id--)if(needed[id])ok=collect_generation(w,id,needed);
    free(needed);return ok;
}
#include "main_sdl_collect_media.inc"
#include "main_sdl_collect_restore.inc"
