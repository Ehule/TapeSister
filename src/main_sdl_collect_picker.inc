/* Controller owns the file list. Only explicit choices are pinned for export.
   Gallery/paint snapshots carry labels, never file handles or source pointers. */
typedef struct {
    char *path;
    char label[88];
    int kind,id,chosen;
} CollectItem;
typedef struct {
    CollectItem *item;
    size_t count,capacity;
    char evolution[900],instruments[900];
} CollectList;
static CollectList collect_picker;

static void collect_clear(CollectList *list)
{
    for(size_t i=0;i<list->count;i++)free(list->item[i].path);
    free(list->item);
    *list=(CollectList){0};
}
static int collect_add(CollectList *list,int kind,int id,const char *path,const char *label)
{
    if(list->count==list->capacity){
        size_t cap=list->capacity?2*list->capacity:32;
        if(cap>SIZE_MAX/sizeof(CollectItem))return 0;
        CollectItem *next=realloc(list->item,cap*sizeof *next);
        if(!next)return 0;
        list->item=next;list->capacity=cap;
    }
    char *name=malloc(strlen(path)+1);if(!name)return 0;
    strcpy(name,path);
    CollectItem *it=&list->item[list->count++];
    *it=(CollectItem){.kind=kind,.id=id,.path=name};
    SDL_strlcpy(it->label,label,sizeof it->label);
    return 1;
}
static int collect_order(const void *a,const void *b)
{
    const CollectItem *x=a,*y=b;
    if(x->kind!=y->kind)return x->kind-y->kind;
    if(x->id!=y->id)return y->id-x->id;
    return SDL_strcasecmp(y->label,x->label);
}
static int collect_suffix(const char *name,const char *extension)
{
    size_t len=strlen(name),n=strlen(extension);
    return len>n && !SDL_strcasecmp(name+len-n,extension);
}
static int collect_scan(CollectList *list,const char *root,int kind)
{
    if(!root[0])return 1;
    DIR *dir=opendir(root);
    if(!dir)return errno==ENOENT;
    int ok=1;struct dirent *item;
    while(ok && (item=readdir(dir))){
        const char *name=item->d_name;
        char label[96],path[1200];int category=kind,id=0;
        if(name[0]=='.')continue;
        if(kind==TS_COLLECT_KEEP){
            if(collect_suffix(name,".cwscore"))category=TS_COLLECT_SCORE;
            else if(strncmp(name,"KEEP_",5) || !collect_suffix(name,".wav"))continue;
            if(!project_archive_join(path,sizeof path,root,name)){ok=0;break;}
            SDL_strlcpy(label,name,sizeof label);
        }else{
            if(name[0]!=(kind==TS_COLLECT_EVOLUTION?'G':'I') || strlen(name)!=6 ||
               strspn(name+1,"0123456789")!=5 || !(id=atoi(name+1)))continue;
            snprintf(path,sizeof path,"%s%s",root,name);
            if(kind==TS_COLLECT_EVOLUTION){
                EvoRecipe r;
                if(!evo_recipe(root,id,&r))continue;
                if(r.a || r.b)snprintf(label,sizeof label,"%s   FROM %05d.%d + %05d.%d%s",name,
                    r.a/10,r.a%10,r.b/10,r.b%10,r.state?"   + STATE":"");
                else snprintf(label,sizeof label,"%s   NEW FAMILY / SEED %u",name,r.seed);
            }else{
                PersonalPatch p;unsigned long long hash;
                if(!personal_read_at(root,id,&p,&hash))continue;
                snprintf(label,sizeof label,"%s   %s",name,p.name);
            }
        }
        ok=collect_add(list,category,id,path,label);
    }
    closedir(dir);return ok;
}
static int collect_add_score(CollectList *list,const char *path)
{
    if(!path[0] || !collect_suffix(path,".cwscore"))return 1;
    for(size_t i=0;i<list->count;i++)
        if(list->item[i].kind==TS_COLLECT_SCORE && !strcmp(list->item[i].path,path))return 1;
    char label[96];snprintf(label,sizeof label,"OPEN   %.83s",path_basename(path));
    return collect_add(list,TS_COLLECT_SCORE,0,path,label);
}
static int collect_scan_all(CollectList *list)
{
    collect_clear(list);
    char *e=NULL,*p=NULL;
    if(!*evo.root)e=SDL_GetPrefPath("TapeSister","Evolution");
    if(!*personal.root)p=SDL_GetPrefPath("TapeSister","Instruments");
    if(e || *evo.root)SDL_strlcpy(list->evolution,e?e:evo.root,sizeof list->evolution);
    if(p || *personal.root)SDL_strlcpy(list->instruments,p?p:personal.root,sizeof list->instruments);
    int ok=(!e || strlen(e)<sizeof list->evolution) && (!p || strlen(p)<sizeof list->instruments);
    SDL_free(e);SDL_free(p);
    char local[1024];
    if(collect_library[0]){
        if(!project_archive_join(local,sizeof local,collect_library,"Captures") ||
           !collect_scan(list,local,TS_COLLECT_KEEP))return 0;
    }
    if(!ok || !collect_scan(list,capture_archive_directory(),TS_COLLECT_KEEP) ||
       !collect_scan(list,list->evolution,TS_COLLECT_EVOLUTION) ||
       !collect_scan(list,list->instruments,TS_COLLECT_INSTRUMENT) ||
       !collect_add_score(list,cw.score.path))return 0;
    for(CwWindow *card=cw_cards;card;card=card->next_card)
        if(!collect_add_score(list,card->score.path))return 0;
    if(list->count>1)qsort(list->item,list->count,sizeof *list->item,collect_order);
    return 1;
}
static void collect_update(TsCollectUi *p,int toggle,int clear)
{
    memset(p->row,0,sizeof p->row);memset(p->selected,0,sizeof p->selected);
    p->chosen=p->count=0;
    for(size_t i=0;i<collect_picker.count;i++){
        CollectItem *it=collect_picker.item+i;
        if(it->kind==p->tab){
            int row=p->count++-p->page*TS_COLLECT_ROWS;
            if(clear)it->chosen=0;
            if(row>=0 && row<TS_COLLECT_ROWS){
                if(row==toggle)it->chosen=!it->chosen;
                SDL_strlcpy(p->row[row],it->label,sizeof p->row[row]);
                p->selected[row]=it->chosen;
            }
        }
        p->chosen+=it->chosen;
    }
}
static int collect_ready(TsMosaicGallery *g,char *msg,size_t n)
{
    if(!g || g->preview || g->player.running || g->outgoing>=0 || evo.job.thread){
        snprintf(msg,n,"KEEP OR DISCARD PREVIEW / STOP SEQUENCE AND FINISH GROWING FIRST");return 0;
    }
    if(!g->sets || g->set_index<0 || g->set_index>=g->set_count ||
       !ts_gallery_sequence_valid(&g->sequence) || !g->sequence.length){
        snprintf(msg,n,"ADD A PLAYABLE STEP FIRST");return 0;
    }
    for(int i=0;i<g->sequence.length;i++)
        if(!ts_gallery_step_bounds(g,&g->sequence.step[i],NULL,NULL,NULL,NULL,0)){
            snprintf(msg,n,"CHECK STEP %02d / MISSING CANVAS, MARKER OR PLAYABLE RANGE",i+1);return 0;
        }
    return 1;
}
static int collect_panel_open(TsUiState *ui,TsMosaicGallery *g)
{
    char *msg=ui->mosaic_gallery_status;size_t n=sizeof ui->mosaic_gallery_status;
    if(ui->file_busy || !collect_ready(g,msg,n))return 1;
    if(!collect_scan_all(&collect_picker)){
        snprintf(msg,n,"COULD NOT READ THE CAPTURES OR LIBRARY FOLDERS");return 1;
    }
    TsGallerySetsUi *s=&ui->gallery_sets;
    s->open=3;s->confirm=0;s->collect=(TsCollectUi){.local=collect_library[0]!=0};
    collect_update(&s->collect,-1,0);
    snprintf(msg,n,"ONLY SELECTED EXTRAS WILL BE COPIED / ORIGINALS STAY IN PLACE");
    return 1;
}
static int collect_panel_event(const SDL_Event *event,TsUiState *ui,TsMosaicGallery *g,int x,int y)
{
    TsGallerySetsUi *s=&ui->gallery_sets;
    TsCollectUi *p=&s->collect;
    int key=event->type==SDL_KEYDOWN && !event->key.repeat;
    int click=event->type==SDL_MOUSEBUTTONDOWN && event->button.button==SDL_BUTTON_LEFT;
    SDL_Keycode k=key?event->key.keysym.sym:0;
    int change=0,toggle=-1,clear=0;
#define COLLECT_HIT(X,Y,W) (click && ts_ui_rect_contains((TsUiRect){X,Y,W,24},x,y))
    if(k==SDLK_ESCAPE || COLLECT_HIT(16,16,82)){
        s->open=1;collect_clear(&collect_picker);ui->mosaic_gallery_status[0]=0;return 1;
    }
    if(k==SDLK_RETURN || k==SDLK_KP_ENTER || COLLECT_HIT(388,296,230)){
        if(!ui->file_busy && collect_ready(g,ui->mosaic_gallery_status,sizeof ui->mosaic_gallery_status))
            browser_open(ui,TS_BROWSER_COLLECT_SET);
        return 1;
    }
    if(event->type==SDL_MOUSEWHEEL)change=event->wheel.direction==SDL_MOUSEWHEEL_FLIPPED?
        event->wheel.y:-event->wheel.y;
    else if(k==SDLK_LEFT || COLLECT_HIT(16,296,36))change=-1;
    else if(k==SDLK_RIGHT || COLLECT_HIT(58,296,36))change=1;
    else if(COLLECT_HIT(260,296,122))clear=1;
    else if(click){
        for(int i=0;i<4;i++)if(COLLECT_HIT(16+i*152,52,146)){p->tab=i;p->page=0;}
        for(int i=0;i<TS_COLLECT_ROWS;i++)if(COLLECT_HIT(16,102+i*27,602))toggle=i;
    }else return 1;
#undef COLLECT_HIT
    if(change)p->page=SDL_clamp(p->page+change,0,(SDL_max(1,p->count)-1)/TS_COLLECT_ROWS);
    collect_update(p,toggle,clear);
    if(toggle>=0 || clear)snprintf(ui->mosaic_gallery_status,sizeof ui->mosaic_gallery_status,
        "ONLY SELECTED EXTRAS WILL BE COPIED / ORIGINALS STAY IN PLACE");
    return 1;
}
