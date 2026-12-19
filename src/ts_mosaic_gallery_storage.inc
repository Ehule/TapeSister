static int gallery_line(FILE *f,char *line,size_t n)
{
    if(!fgets(line,(int)n,f))return 0;
    size_t len=strlen(line);
    if(len && line[len-1]=='\n'){line[--len]=0;if(len && line[len-1]=='\r')line[--len]=0;}
    return 1;
}
static int gallery_path(char *out,size_t n,const char *dir,int count,int i)
{
    int wrote=count==1?snprintf(out,n,"%s",dir):snprintf(out,n,"%s/canvas-%03d",dir,i+1);
    return wrote>=0 && (size_t)wrote<n;
}
static int gallery_name_decode(char *out,const char *hex)
{
    size_t n=strlen(hex);if(!n || n%2 || n>=TS_GALLERY_NAME*2)return 0;
    for(size_t i=0;i<n;i+=2) {
        unsigned v=0;for(int k=0;k<2;++k){int c=hex[i+k];if(c>='0' && c<='9')c-='0';else if(c>='a' && c<='f')c=c-'a'+10;else return 0;v=v*16+(unsigned)c;}
        if(v<32 || v>126)return 0;out[i/2]=(char)v;
    }
    out[n/2]=0;return 1;
}
int ts_gallery_save(const TsMosaicGallery *g,const char *dir,char *e,size_t n)
{
    if(!g || !dir || g->count<1 || g->count>TS_GALLERY_LIMIT || g->active<0 || g->active>=g->count ||
       !g->next_id || g->next_id==UINT64_MAX || !isfinite(g->fade_seconds) || g->fade_seconds<0 || g->fade_seconds>30 ||
       !g->sets || g->set_count<1 || g->set_count>GALLERY_FILE_MAX_SETS || g->set_index<0 || g->set_index>=g->set_count)
        return gallery_error(e,n,"Invalid Gallery settings");
    for(int i=0;i<g->set_count;++i)
        if(!ts_gallery_sequence_valid(ts_gallery_set_plan(g,i)))return gallery_error(e,n,"Invalid saved set");
    int version=g->set_count==1 && !strcmp(g->sets[0].name,"Sequence 1")?2:3;
    for(int i=0;i<g->set_count;i++)if(ts_gallery_set_plan(g,i)->form.mode)version=4;
    char path[2048];
    for(int i=0;i<g->count;++i) {
        const TsMosaicCanvas *c=&g->canvas[i];
        if(!c->scene || !c->id || c->id>=g->next_id || c->entry<0 || c->entry>TS_GALLERY_MARKER || c->marker<0 || c->marker>=TS_MOSAIC_MARKERS ||
           !c->name[0] || !memchr(c->name,0,TS_GALLERY_NAME))return gallery_error(e,n,"Invalid canvas definition");
        for(const unsigned char *p=(const unsigned char *)c->name;*p;++p)if(*p<32 || *p>126)return gallery_error(e,n,"Invalid canvas name");
        for(int j=0;j<i;++j)if(g->canvas[j].id==c->id || g->canvas[j].scene==c->scene)return gallery_error(e,n,"Duplicate canvas identity");
        if(!gallery_path(path,sizeof(path),dir,g->count,i))return gallery_error(e,n,"Gallery path is too long");
        if(g->count>1 && GALLERY_MKDIR(path) && errno!=EEXIST)return gallery_error(e,n,"Cannot create canvas folder");
        if(!ts_mosaic_save(c->scene,path,e,n))return 0;
    }
    if(snprintf(path,sizeof(path),"%s/gallery.tsg",dir)<0 || strlen(dir)+13>=sizeof(path))return gallery_error(e,n,"Gallery path is too long");
    FILE *f=fopen(path,"wb");if(!f)return gallery_error(e,n,"Cannot write Gallery manifest");
    int ok=fprintf(f,"TAPESISTER_GALLERY %d\nCOUNT %d %d %llu %.17g\n",version,g->count,g->active,(unsigned long long)g->next_id,g->fade_seconds)>0;
    for(int i=0;i<g->count && ok;++i) {
        const TsMosaicCanvas *c=&g->canvas[i];
        ok=fprintf(f,"CANVAS %llu %d %d ",(unsigned long long)c->id,c->entry,c->marker)>0;
        for(const unsigned char *p=(const unsigned char *)c->name;*p && ok;++p)ok=fprintf(f,"%02x",*p)>0;
        if(ok)ok=fputc('\n',f)!=EOF;
    }
    if(ok && version>=3)ok=fprintf(f,"SETS %d %d\n",g->set_count,g->set_index)>0;
    for(int k=0;k<g->set_count && ok;++k) {
        if(version>=3) {
            ok=fputs("SET ",f)>=0;
            for(const unsigned char *p=(const unsigned char *)g->sets[k].name;*p && ok;++p)ok=fprintf(f,"%02x",*p)>0;
            if(ok)ok=fputc('\n',f)!=EOF;
        }
        const TsGallerySequence *s=ts_gallery_set_plan(g,k);
        if(ok && version==4){
            const TsGalleryForm *v=&s->form;
            ok=fprintf(f,"FORM %d %u %d %d %d %d\n",v->mode,(unsigned)v->seed,
                v->min_cards,v->max_cards,v->min_chance,v->max_chance)>0;
            if(v->mode)for(int j=0;ok && j<TS_FORM_POINTS;j++)
                ok=fprintf(f,"POINT %d %d\n",v->density[j],v->recurrence[j])>0;
        }
        if(ok)ok=fprintf(f,"SEQUENCE %d %d %d %d\n",s->length,s->loop,s->first,s->last)>0;
        for(int i=0;i<s->length && ok;++i) {
            const TsGalleryStep *p=&s->step[i];
            ok=fprintf(f,"STEP %llu %d %d %.17g %.17g %.17g %d %d\n",(unsigned long long)p->canvas_id,
                p->in_marker,p->out_marker,p->in_seconds,p->out_seconds,p->fade_seconds,p->repeats,p->curve)>0;
            if(ok && s->form.mode)ok=fprintf(f,"CUE %d %d\n",p->role,p->returned)>0;
        }
    }
    if(ok)ok=fputs("END\n",f)>=0;
    if(fclose(f))ok=0;if(!ok)return gallery_error(e,n,"Cannot finish Gallery manifest");
    if(g->count>1) {
        snprintf(path,sizeof(path),"%s/mosaic.tsm",dir);f=fopen(path,"wb");
        if(!f)return gallery_error(e,n,"Cannot write Gallery compatibility guard");
        ok=fputs("TAPESISTER_MOSAIC_GALLERY 1\n",f)>=0;
        if(fclose(f))ok=0;if(!ok)return gallery_error(e,n,"Cannot finish Gallery compatibility guard");
    }
    return 1;
}
static int gallery_read_catalog(const char *dir,TsMosaicGalleryCatalog *out,TsMosaicGallery *staging,char *e,size_t n)
{
    int set_count=1,set_index=0;
    TsGallerySet *sets=NULL;
    char path[2048],line[256],extra;TsMosaicGalleryCatalog catalog={0};
    if(!dir || !out || snprintf(path,sizeof(path),"%s/gallery.tsg",dir)<0 || strlen(dir)+13>=sizeof(path))return gallery_error(e,n,"Gallery path is too long");
    FILE *f=fopen(path,"rb");
    if(!f) {
        if(errno!=ENOENT)return gallery_error(e,n,"Cannot read Gallery manifest");
        catalog.count=1;catalog.next_id=2;catalog.fade_seconds=2;catalog.canvas[0].id=1;
        ts_gallery_sequence_default(&catalog.sequence,1);
        snprintf(catalog.canvas[0].name,TS_GALLERY_NAME,"Canvas 1");*out=catalog;return 1;
    }
    int count,active,version;unsigned long long next;double fade;
    if(!gallery_line(f,line,sizeof(line)) || sscanf(line,"TAPESISTER_GALLERY %d %c",&version,&extra)!=1 || (version<1 || version>4) ||
       !gallery_line(f,line,sizeof(line)) || sscanf(line,"COUNT %d %d %llu %lf %c",&count,&active,&next,&fade,&extra)!=4 ||
       count<1 || count>TS_GALLERY_LIMIT || active<0 || active>=count || !next || next==UINT64_MAX || !isfinite(fade) || fade<0 || fade>30)goto invalid;
    for(int i=0;i<count;++i) {
        unsigned long long id;int entry,marker;char name[TS_GALLERY_NAME*2];
        if(!gallery_line(f,line,sizeof(line)) || sscanf(line,"CANVAS %llu %d %d %95s %c",&id,&entry,&marker,name,&extra)!=4 ||
           !id || id>=next || entry<0 || entry>TS_GALLERY_MARKER || marker<0 || marker>=TS_MOSAIC_MARKERS)goto invalid;
        for(int j=0;j<i;++j)if(catalog.canvas[j].id==id)goto invalid;
        TsMosaicCanvasInfo *c=&catalog.canvas[i];c->id=id;c->entry=entry;c->marker=marker;
        if(!gallery_name_decode(c->name,name))goto invalid;
    }
    ts_gallery_sequence_default(&catalog.sequence,catalog.canvas[0].id);
    if(version>=3) {
        if(!gallery_line(f,line,sizeof(line)) || sscanf(line,"SETS %d %d %c",&set_count,&set_index,&extra)!=2 ||
           set_count<1 || set_count>GALLERY_FILE_MAX_SETS || set_index<0 || set_index>=set_count)goto invalid;
        if(staging) {
            sets=calloc((size_t)set_count,sizeof(*sets));
            if(!sets){fclose(f);return gallery_error(e,n,"Not enough memory for saved sets");}
        }
    }
    /* Import browsers only need the selected plan. Validate the others while
       streaming them past, with no new allocation obligation for callers. */
    if(version>=2)for(int k=0;k<set_count;++k) {
        TsGallerySequence plan;
        ts_gallery_sequence_default(&plan,catalog.canvas[0].id);
        TsGallerySequence *s=&plan;
        if(version>=3) {
            char hex[TS_GALLERY_NAME*2],name[TS_GALLERY_NAME];
            if(!gallery_line(f,line,sizeof(line)) || sscanf(line,"SET %95s %c",hex,&extra)!=1 ||
               !gallery_name_decode(name,hex) || !name[strspn(name," ")])goto invalid;
            if(sets) {
                for(int j=0;j<k;++j)if(!strcmp(sets[j].name,name))goto invalid;
                strcpy(sets[k].name,name);
            }
        }
        if(version==4){
            TsGalleryForm *v=&s->form;
            unsigned long long seed;
            if(!gallery_line(f,line,sizeof(line)) ||
               sscanf(line,"FORM %d %llu %d %d %d %d %c",&v->mode,&seed,
                      &v->min_cards,&v->max_cards,&v->min_chance,&v->max_chance,&extra)!=6 ||
               seed>UINT32_MAX || (!v->mode && (seed || v->min_cards || v->max_cards || v->min_chance || v->max_chance)))goto invalid;
            v->seed=(uint32_t)seed;
            if(v->mode)for(int j=0;j<TS_FORM_POINTS;j++)
                if(!gallery_line(f,line,sizeof(line)) ||
                   sscanf(line,"POINT %d %d %c",&v->density[j],&v->recurrence[j],&extra)!=2)goto invalid;
        }
        if(!gallery_line(f,line,sizeof(line)) || sscanf(line,"SEQUENCE %d %d %d %d %c",&s->length,&s->loop,&s->first,&s->last,&extra)!=4 ||
           s->length<1 || s->length>TS_GALLERY_SEQUENCE_STEPS)goto invalid;
        for(int i=0;i<s->length;++i) {
            TsGalleryStep *p=&s->step[i];unsigned long long id;
            if(!gallery_line(f,line,sizeof(line)) || sscanf(line,"STEP %llu %d %d %lf %lf %lf %d %d %c",&id,
                &p->in_marker,&p->out_marker,&p->in_seconds,&p->out_seconds,&p->fade_seconds,&p->repeats,&p->curve,&extra)!=8)goto invalid;
            p->canvas_id=id;
            if(s->form.mode && (!gallery_line(f,line,sizeof(line)) ||
               sscanf(line,"CUE %d %d %c",&p->role,&p->returned,&extra)!=2))goto invalid;
        }
        if(!ts_gallery_sequence_valid(s))goto invalid;
        if(sets)sets[k].plan=plan;
        if(k==set_index)catalog.sequence=plan;
    }
    if(!gallery_line(f,line,sizeof(line)) || strcmp(line,"END") || fgets(line,sizeof(line),f) || ferror(f))goto invalid;
    if(sets) {
        free(staging->sets);staging->sets=sets;
        staging->set_count=set_count;staging->set_index=set_index;staging->preview=0;
    }
    fclose(f);catalog.count=count;catalog.active=active;catalog.next_id=next;catalog.fade_seconds=fade;catalog.present=1;*out=catalog;return 1;
invalid:
    free(sets);fclose(f);return gallery_error(e,n,"Malformed or unsupported Gallery manifest");
}
int ts_gallery_catalog(const char *dir,TsMosaicGalleryCatalog *out,char *e,size_t n)
{return gallery_read_catalog(dir,out,NULL,e,n);}
int ts_gallery_load(TsMosaicGallery *g,const char *dir,char *e,size_t n)
{
    if(!g || g->count!=1 || g->canvas[0].scene!=g->root)return gallery_error(e,n,"Gallery load requires fresh staging storage");
    TsMosaicGalleryCatalog catalog;if(!gallery_read_catalog(dir,&catalog,g,e,n))return 0;
    if(!catalog.present)return ts_mosaic_load(g->root,dir,e,n);
    for(int i=0;i<catalog.count;++i) {
        if(i && !ts_gallery_add(g,e,n))return 0;
        TsMosaicCanvas *c=&g->canvas[i];TsMosaicCanvasInfo *info=&catalog.canvas[i];
        c->id=info->id;c->entry=info->entry;c->marker=info->marker;memcpy(c->name,info->name,TS_GALLERY_NAME);
        char path[2048];if(!gallery_path(path,sizeof(path),dir,catalog.count,i))return gallery_error(e,n,"Gallery path is too long");
        char file[2048];int wrote=snprintf(file,sizeof(file),"%s/mosaic.tsm",path);
        if(wrote<0 || (size_t)wrote>=sizeof(file))return gallery_error(e,n,"Gallery path is too long");
        FILE *check=fopen(file,"rb");if(!check)return gallery_error(e,n,"Canvas arrangement is missing or unreadable");fclose(check);
        if(!ts_mosaic_load(c->scene,path,e,n))return 0;
    }
    g->active=catalog.active;g->next_id=catalog.next_id;g->fade_seconds=catalog.fade_seconds;g->sequence=catalog.sequence;return 1;
}
