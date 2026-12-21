/* Use stable, bundle-relative references for both renderers. A media folder
   means the same flat list of supported files as in the visual chooser. */
#define COLLECT_MEDIA "Performance/Media/"
static int collect_visual(ProjectSaveWorker *w,const char *source,int pool,char *result,size_t size)
{
    PerformanceCopy *c=w->collect;
    for(CollectVisual *v=c->visual;v;v=v->next)if(v->pool==pool && !strcmp(v->source,source)){
        return SDL_strlcpy(result,v->relative,size)<size;
    }
    CollectVisual *v=calloc(1,sizeof *v);if(!v)return 0;
    v->next=c->visual;c->visual=v;v->pool=pool;
    if(SDL_strlcpy(v->source,source,sizeof v->source)>=sizeof v->source ||
       collect_kind(source)!=(pool?COLLECT_DIR:COLLECT_FILE) || (!pool && !ts_visual_media_path(source)))
        return collect_error(w->error,sizeof w->error,"Check visual source",path_basename(source));
    char item[64];
    snprintf(item,sizeof item,"Media/V%05d%s",++c->visuals,pool?"":strrchr(source,'.'));
    if(!pool){
        if(!collect_file(w,source,item,0))return 0;
    }else{
        char folder[1024];
        if(!collect_dir(c->root,item,folder,sizeof folder))return 0;
        DIR *dir=opendir(source);
        if(!dir)return collect_error(w->error,sizeof w->error,"Cannot open visual pool",path_basename(source));
        struct dirent *entry;int ok=1,count=0;
        while(ok && (entry=readdir(dir))){
            char from[1536],relative[512];const char *file=entry->d_name;
            if(file[0]=='.' || !ts_visual_media_path(file))continue;
            if(!collect_leaf(file) || !project_archive_join(from,sizeof from,source,file) ||
               !project_archive_join(relative,sizeof relative,item,file)){
                ok=collect_error(w->error,sizeof w->error,"Rename visual for transfer",file);break;
            }
            if(collect_kind(from)==COLLECT_DIR)continue;
            ok=collect_file(w,from,relative,0);count++;
        }
        closedir(dir);
        if(!ok)return 0;
        if(!count)return collect_error(w->error,sizeof w->error,"Empty visual pool",path_basename(source));
    }
    snprintf(v->relative,sizeof v->relative,"Performance/%s",item);
    return SDL_strlcpy(result,v->relative,size)<size;
}
/* Windows' Mandala loader uses native separators, even for a TSR opened
   through the cross-platform browser. */
static int collect_prefix(const char *path,const char *prefix)
{
    for(;*prefix;prefix++,path++){
        unsigned char a=(unsigned char)*path,b=(unsigned char)*prefix;
#ifdef _WIN32
        a=a=='\\'?'/':tolower(a);
        b=b=='\\'?'/':tolower(b);
#endif
        if(a!=b)return 0;
    }
    return 1;
}
static int collect_map_media(ProjectSaveWorker *w,const char *local)
{
    TsMosaicGallery *g=w->pages.gallery;
    if(!g)return 1;
    for(int i=0;i<g->count;i++){
        TsMosaic *scene=g->canvas[i].scene;
        for(int j=0;j<TS_MOSAIC_EVENTS;j++){
            TsMosaicEvent *e=scene->events+j;
            if(!e->id || !e->source || !*e->source->video_path)continue;
            TsMosaicSource *original=e->source;char relative[1024];
            if(local){
                if(!collect_prefix(original->video_path,local))continue;
                if(!project_archive_join(relative,sizeof relative,"Performance",original->video_path+strlen(local)))return 0;
            }else if(!collect_visual(w,original->video_path,original->video_pool,relative,sizeof relative))return 0;
            /* A snapshot has a private list for these lightweight video
               sources. Never edit a path on the live canvas. */
            e->source=ts_mosaic_video_source(scene,relative,original->video_pool);
            if(!e->source)return 0;
            /* The UI fingerprint describes the live, absolute reference. */
            if(local)e->source->hash=original->hash;
        }
    }
    return 1;
}
static int collect_relative_paths(ProjectSaveWorker *w,const char *path)
{
    char folder[1024],root[1024];
    if(!parent_directory_of(path,folder,sizeof folder))strcpy(folder,".");
    if(!project_archive_join(root,sizeof root,folder,"Performance"))return 0;
    if(strlen(root)!=strlen(collect_library) || !collect_prefix(root,collect_library))return 1;
    if(SDL_strlcat(root,"/",sizeof root)>=sizeof root)return 0;
    char *video=w->state.mandala.video_path;
    if(collect_prefix(video,root)){
        char relative[sizeof w->state.mandala.video_path];
        if(!project_archive_join(relative,sizeof relative,"Performance",video+strlen(root)))return 0;
        for(char *p=relative;*p;p++)if(*p=='\\')*p='/';
        SDL_strlcpy(video,relative,sizeof relative);
    }
    w->control.collected_performance=1;
    return collect_map_media(w,root);
}
static int collect_resolve_visuals(const TsSamplePages *pages,const char *root,char *error,size_t n)
{
    TsMosaicGallery *g=pages->gallery;
    for(int i=0;i<(g?g->count:1);i++){
        TsMosaic *scene=g?g->canvas[i].scene:pages->mosaic;
        for(TsMosaicSource *v=scene?scene->sources:NULL;v;v=v->next){
            if(strncmp(v->video_path,COLLECT_MEDIA,strlen(COLLECT_MEDIA)))continue;
            char path[sizeof v->video_path];
            if(!collect_inside(root,v->video_path+strlen("Performance/"),path,sizeof path,
                               v->video_pool?COLLECT_DIR:COLLECT_FILE))
                return collect_error(error,n,"Cannot find collected visual",v->video_path);
            SDL_strlcpy(v->video_path,path,sizeof v->video_path);
            v->hash=ts_save_io_hash(UINT64_C(1469598103934665603),path,strlen(path))^(unsigned)v->video_pool;
        }
    }
    return 1;
}
