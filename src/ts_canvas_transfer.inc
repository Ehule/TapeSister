#include "tapesister/fx_rack.h"
/* A canvas travels as an ordinary single-canvas TSR bundle. Audio and pattern
   assets come from its immutable scene, not the destination's bank identities. */
static int canvas_project_directory(const char *project,char *dir,size_t size,char *error,size_t n)
{
    if(!project || !*project){pages_error(error,n,"Select a TSR project");return 0;}
    FILE *f=fopen(project,"rb");char magic[3];
    if(!f){pages_error(error,n,"Cannot open canvas TSR");return 0;}
    int native=fread(magic,1,3,f)==3 && !memcmp(magic,"TSR",3);fclose(f);
    if(!native){pages_error(error,n,"Select a native TSR project");return 0;}
    int layout=0,record=0,found=0,mosaic=0,tracker=0;size_t count=1,active=0;
    if(!read_manifest(project,dir,size,&layout,&count,&active,&record,&found,&mosaic,&tracker,error,n))return 0;
    if(!found || layout!=2){pages_error(error,n,"This project has no portable Mosaic arrangement");return 0;}
    size_t length=strlen(dir);
    if(length+14>=size){pages_error(error,n,"Canvas path is too long");return 0;}
    strcpy(dir+length,"/project-data");return 1;
}
int ts_sample_pages_canvas_catalog(const char *project,TsMosaicGalleryCatalog *out,char *error,size_t n)
{
    char dir[TS_PROJECT_PATH_MAX],path[TS_PROJECT_PATH_MAX];TsMosaicGalleryCatalog catalog;
    if(!out || !canvas_project_directory(project,dir,sizeof(dir),error,n))return 0;
    if(!ts_gallery_catalog(dir,&catalog,error,n))return 0;
    if(snprintf(path,sizeof(path),"%s/mosaic.tsm",dir)<0 || strlen(dir)+12>=sizeof(path)){pages_error(error,n,"Canvas path is too long");return 0;}
    FILE *f=fopen(path,"rb");if(!f){pages_error(error,n,"Project has no Mosaic arrangement");return 0;}fclose(f);
    if(!catalog.present) {
        const char *name=path_name(project);size_t length=strlen(name);if(length>=4)length-=4;
        size_t used=0;while(used<length && used<TS_GALLERY_NAME-1){unsigned char c=(unsigned char)name[used];catalog.canvas[0].name[used]=(c>=32 && c<=126)?(char)c:'_';++used;}
        catalog.canvas[0].name[used]=0;if(!used)strcpy(catalog.canvas[0].name,"Imported canvas");
    }
    *out=catalog;return 1;
}
int ts_sample_pages_load_canvas(const char *project,int index,TsMosaicCanvas *out,char *error,size_t n)
{
    TsMosaicGalleryCatalog catalog;char dir[TS_PROJECT_PATH_MAX],path[TS_PROJECT_PATH_MAX];
    if(!out || !ts_sample_pages_canvas_catalog(project,&catalog,error,n))return 0;
    if(index<0 || index>=catalog.count){pages_error(error,n,"Canvas is not available");return 0;}
    if(!canvas_project_directory(project,dir,sizeof(dir),error,n))return 0;
    int wrote=catalog.count==1?snprintf(path,sizeof(path),"%s",dir):snprintf(path,sizeof(path),"%s/canvas-%03d",dir,index+1);
    if(wrote<0 || (size_t)wrote>=sizeof(path)){pages_error(error,n,"Canvas path is too long");return 0;}
    size_t length=strlen(path);char arrangement[TS_PROJECT_PATH_MAX];
    if(length+12>=sizeof(arrangement)){pages_error(error,n,"Canvas path is too long");return 0;}
    strcpy(arrangement,path);strcat(arrangement,"/mosaic.tsm");FILE *f=fopen(arrangement,"rb");
    if(!f){pages_error(error,n,"Selected canvas arrangement is missing");return 0;}fclose(f);
    TsMosaic *scene=ts_mosaic_create();if(!scene){pages_error(error,n,"Not enough memory for imported canvas");return 0;}
    char root[TS_PROJECT_PATH_MAX];
    if(!path_directory(project,root,sizeof(root))){ts_mosaic_free(scene);return 0;}
    TsAudioAssets *assets=ts_audio_assets_begin(root,0);
    if(!assets){ts_mosaic_free(scene);pages_error(error,n,"Not enough memory for canvas audio");return 0;}
    int loaded=ts_mosaic_load(scene,path,error,n);ts_audio_assets_end(assets);
    if(!loaded){ts_mosaic_free(scene);return 0;}
    TsMosaicCanvas canvas={.scene=scene,.id=catalog.canvas[index].id,.entry=catalog.canvas[index].entry,.marker=catalog.canvas[index].marker,.scale=24,.hscale=1};
    memcpy(canvas.name,catalog.canvas[index].name,TS_GALLERY_NAME);*out=canvas;return 1;
}
int ts_sample_pages_export_canvas_with_state(const TsMosaicCanvas *canvas,const TsSisterProjectState *state,const char *path,char *error,size_t n)
{
    if(!canvas || !canvas->scene || !path){pages_error(error,n,"Select a canvas to export");return 0;}
    char directory[TS_PROJECT_PATH_MAX];
    if(!path_directory(path,directory,sizeof(directory)) || project_entry_kind(directory)!=PROJECT_ENTRY_MISSING){
        pages_error(error,n,"Choose a new canvas bundle name; existing folders are kept");return 0;
    }
    TsSamplePages *portable=calloc(1,sizeof(*portable));
    if(!portable){pages_error(error,n,"Not enough memory to export canvas");return 0;}
    int ok=ts_sample_pages_init(portable,error,n);
    if(ok) {
        portable->mosaic=canvas->scene;
        ok=ts_sample_pages_enable_gallery(portable,error,n);
        if(ok) {
            TsMosaicCanvas *copy=&portable->gallery->canvas[0];
            memcpy(copy->name,canvas->name,TS_GALLERY_NAME);copy->entry=canvas->entry;copy->marker=canvas->marker;
            /* The bank and tracker are intentionally empty. The scene owns all
               audio, EQ originals and immutable pattern sample assets it uses. */
            TsSisterProjectState *transfer=NULL;
            if(state) {
                transfer=malloc(sizeof(*transfer));
                if(!transfer){pages_error(error,n,"Not enough memory for exported effect routing");ok=0;}
                else {
                    ts_sister_project_state_init(transfer,48000);transfer->matrix=state->matrix;
                    transfer->matrix_layout=state->matrix_layout;int count=0;
                    for(int i=0;i<transfer->matrix_layout.canvas_count;++i) {
                        TsFxCanvasPosition p=transfer->matrix_layout.canvas[i];
                        if(p.kind==3){if(p.canvas && p.canvas!=canvas->id)continue;p.canvas=copy->id;}
                        p.group=0;transfer->matrix_layout.canvas[count++]=p;
                    }
                    transfer->matrix_layout.canvas_count=count;
                }
            }
            if(ok)ok=ts_sample_pages_save_project(portable,portable->pages[0],NULL,transfer,path,error,n);
            free(transfer);
        }
    }
    ts_sample_pages_free(portable);free(portable);return ok;
}

int ts_sample_pages_export_canvas(const TsMosaicCanvas *canvas,const char *path,char *error,size_t n)
{return ts_sample_pages_export_canvas_with_state(canvas,NULL,path,error,n);}

/* A saved effect slot is a project-local address, not an effect identity.
   Clone only the instance graph reachable from the selected cards, then map
   both signal and detector destinations. Fixed buses remain destination-owned. */
static int canvas_effect_destination(int d)
{
    if(d>=TS_MATRIX_EFFECT_BASE && d<TS_MATRIX_PROCESSOR_END)return d-TS_MATRIX_EFFECT_BASE;
    if(d>=TS_MATRIX_EFFECT_SC_BASE && d<TS_MATRIX_INSTANCE_DESTINATIONS)return d-TS_MATRIX_EFFECT_SC_BASE;
    return -1;
}
static unsigned canvas_route_effects(const TsSourceRoute *r)
{
    unsigned used=0;if(!r->matrix_enabled)return 0;
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)
        if(r->matrix_gain[TS_MATRIX_EFFECT_BASE+i] || r->matrix_gain[TS_MATRIX_EFFECT_SC_BASE+i])used|=1u<<i;
    return used;
}
static unsigned canvas_effect_closure(unsigned used,const TsMatrixControls *matrix)
{
    for(unsigned before=~used;before!=used;) {
        before=used;
        for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)if(used&(1u<<i))used|=canvas_route_effects(&matrix->row[TS_MATRIX_EFFECT_BASE+i]);
    }
    return used;
}
unsigned ts_sample_pages_external_effect_roots(const TsSamplePages *pages,const TsInstrument *bank)
{
    unsigned roots=0;if(!pages)return 0;
    for(size_t p=0;p<pages->page_count;++p) {
        const TsInstrument *page=ts_sample_pages_page(pages,bank,p);if(!page)continue;
        for(int i=0;i<TS_BANK_SLOT_COUNT;++i)if(page->bank[i].occupied)roots|=canvas_route_effects(&page->bank[i].output_route);
    }
    for(int i=0;i<TS_TRACKER_LANES;++i)roots|=canvas_route_effects(&pages->tracker.lanes[i].output_route);
    return roots;
}
unsigned ts_sample_pages_gallery_suspended_effects(const TsSamplePages *pages,const TsInstrument *bank,
    const TsMatrixControls *matrix,TsGalleryEffectActivity *cache,unsigned external_roots)
{
    return ts_gallery_suspended_effects(pages?pages->gallery:NULL,matrix,cache,
        external_roots|ts_sample_pages_external_effect_roots(pages,bank));
}
unsigned ts_gallery_suspended_effects(const TsMosaicGallery *g,const TsMatrixControls *matrix,
    TsGalleryEffectActivity *cache,unsigned external_roots)
{
    if(!g || !matrix || !matrix->enabled || !cache)return 0;
    unsigned owned=0,awake=external_roots|(matrix->rack?matrix->rack->roots:0),edges[TS_MATRIX_EFFECT_CAPACITY];
    for(int c=0;c<g->count;++c) {
        const TsMosaic *m=g->canvas[c].scene;if(!m)continue;
        if(cache->canvas[c].scene!=m || cache->canvas[c].epoch!=m->epoch || cache->canvas[c].revision!=m->revision) {
            unsigned roots=0;
            for(int e=0;e<TS_MOSAIC_EVENTS;++e)if(m->events[e].id)roots|=canvas_route_effects(&m->events[e].output_route);
            cache->canvas[c].scene=m;cache->canvas[c].epoch=m->epoch;
            cache->canvas[c].revision=m->revision;cache->canvas[c].roots=roots;
        }
        unsigned roots=cache->canvas[c].roots;owned|=roots;
        if(c==g->active || c==g->outgoing)awake|=roots;
    }
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)edges[i]=canvas_route_effects(&matrix->row[TS_MATRIX_EFFECT_BASE+i]);
    for(unsigned before=~owned;before!=owned;) {
        before=owned;for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)if(owned&(1u<<i))owned|=edges[i];
    }
    /* Configured external owners protect their tails even while silent.
       Unowned processors and fixed buses are project-wide, never parked. */
    for(int row=0;row<TS_MATRIX_ROWS;++row) {
        int slot=ts_matrix_effect_index(row);
        if(slot<0 || !(owned&(1u<<slot)))awake|=canvas_route_effects(&matrix->row[row]);
    }
    for(unsigned before=~awake;before!=awake;) {
        before=awake;for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)if(awake&(1u<<i))awake|=edges[i];
    }
    return owned&~awake;
}
unsigned ts_sample_pages_canvas_exclusive_effects(const TsSamplePages *pages,const TsInstrument *bank,const TsMosaic *target,const TsMatrixControls *matrix)
{
    if(!pages || !target || !matrix)return 0;
    unsigned candidate=0,shared=0;
    for(int i=0;i<TS_MOSAIC_EVENTS;++i)if(target->events[i].id)candidate|=canvas_route_effects(&target->events[i].output_route);
    candidate=canvas_effect_closure(candidate,matrix);
    int count=pages->gallery?pages->gallery->count:1;
    for(int c=0;c<count;++c) {
        const TsMosaic *scene=pages->gallery?pages->gallery->canvas[c].scene:pages->mosaic;
        if(!scene || scene==target)continue;
        for(int i=0;i<TS_MOSAIC_EVENTS;++i)if(scene->events[i].id)shared|=canvas_route_effects(&scene->events[i].output_route);
    }
    for(size_t p=0;p<pages->page_count;++p) {
        const TsInstrument *page=ts_sample_pages_page(pages,bank,p);if(!page)continue;
        for(int i=0;i<TS_BANK_SLOT_COUNT;++i)if(page->bank[i].occupied)shared|=canvas_route_effects(&page->bank[i].output_route);
    }
    for(int i=0;i<TS_TRACKER_LANES;++i)shared|=canvas_route_effects(&pages->tracker.lanes[i].output_route);
    for(int row=0;row<TS_MATRIX_ROWS;++row) {
        int slot=ts_matrix_effect_index(row);
        if(slot<0 || !(candidate&(1u<<slot)))shared|=canvas_route_effects(&matrix->row[row]);
    }
    if(matrix->rack) {
        shared|=matrix->rack->roots;
        for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)
            if(ts_rack_uses(matrix,TS_MATRIX_EFFECT_BASE+i))shared|=1u<<i;
    }
    return candidate&~canvas_effect_closure(shared,matrix);
}
/* Resolve saved sends in the source project before allocating any addresses
   in the destination. Never interpret a source-project ID in another project. */
static int canvas_input_gain(const TsMatrixControls *c,const TsSourceRoute *r,int slot,int key)
{
    int port=ts_fx_port(slot);
    if(slot<TS_MATRIX_EFFECT_CAPACITY)return r->matrix_gain[key?ts_fx_key(port):port];
    return ts_source_fx_gain(r,ts_matrix_effect_at(c,slot)->id,key);
}
static int canvas_remap_source(TsSourceRoute *r,const TsMatrixControls *src,const TsMatrixControls *dst,const int *map)
{
    TsSourceRoute out=*r;out.fx=NULL;
    for(int d=0;d<TS_MATRIX_DESTINATIONS;++d)if(canvas_effect_destination(d)>=0)out.matrix_gain[d]=0;
    for(int i=0;i<ts_fx_limit(src);++i)if(map[i]>=0)for(int key=0;key<2;++key) {
        int gain=canvas_input_gain(src,r,i,key);if(!gain)continue;
        int d=ts_fx_port(map[i]);if(key)d=ts_fx_key(d);
        if(d<TS_MATRIX_DESTINATIONS)out.matrix_gain[d]=gain;
        else if(!ts_source_fx_set(&out,ts_matrix_effect_at(dst,map[i])->id,key,gain))return 0;
    }
    *r=out;return 1;
}
static int canvas_source_slot(int d)
{return d>=TS_FX_FIRST_PORT?ts_fx_slot(d):canvas_effect_destination(d);}
int ts_sample_pages_load_canvas_routed(const char *project,int index,const TsMatrixControls *destination,
    const TsMatrixLayout *layout,uint64_t identity,uint64_t replaced,TsMosaicCanvas *out,TsCanvasRoutingImport *routing,char *error,size_t n)
{
    if(!destination || !layout || !out || !routing || !identity){pages_error(error,n,"Invalid canvas import destination");return 0;}
    TsMosaicCanvas canvas={0};TsSisterProjectState *source=calloc(1,sizeof(*source));
    int *map=NULL;
    TsCanvasRoutingImport *next=calloc(1,sizeof(*next));int ok=0,present=0;
    if(!source || !next){pages_error(error,n,"Not enough memory for canvas effects");goto done;}
    if(!ts_sample_pages_load_canvas(project,index,&canvas,error,n))goto done;
    if(!ts_sister_project_state_load(source,project,48000,&present,error,n))goto done;
    const TsMatrixControls *src=&source->matrix;
    int limit=ts_fx_limit(src);
    map=malloc((size_t)limit*sizeof(int));
    if(!map){pages_error(error,n,"Cannot reserve effect map");goto done;}
    for(int i=0;i<limit;++i)map[i]=-1;
    for(int i=0;i<TS_MOSAIC_EVENTS;++i)if(canvas.scene->events[i].id){
        TsSourceRoute *r=&canvas.scene->events[i].output_route;if(!r->matrix_enabled)continue;
        if(r->fx)for(unsigned j=0;j<r->fx->count;++j)
            if(ts_fx_find(src,r->fx->send[j].id)<0)goto missing;
        for(int j=0;j<limit;++j)if(canvas_input_gain(src,r,j,0) || canvas_input_gain(src,r,j,1))map[j]=-2;
    }
    /* Follow output/key cables and incoming modulators. Fixed buses belong
       to the destination, as in the original movement importer. */
    int changed=1;
    while(changed){
        changed=0;
        for(int i=0;i<limit;++i){
            const TsMatrixEffectControls *v=ts_matrix_effect_at(src,i);
            if(map[i]==-1 && v->id && v->type==TS_MATRIX_FX_MODULATOR)
                for(unsigned j=0;j<v->modulation.map_count;++j){
                    int target=ts_fx_find(src,v->modulation.map[j].target);
                    if(target>=0 && map[target]!=-1){map[i]=-2;break;}
                }
            if(map[i]!=-2)continue;
            if(!present || !v->id)goto missing;
            if(!destination->enabled){pages_error(error,n,"Enable FX Canvas routing before importing linked effects");goto done;}
            map[i]=-3;changed=1;
            for(int d=0;d<ts_fx_ports(src);++d){
                int slot=canvas_source_slot(d);
                if(slot>=0 && map[slot]==-1 && ts_fx_gain(src,ts_fx_port(i),d))map[slot]=-2;
            }
            if(src->rack)for(int k=0;k<src->rack->count;++k)if(src->rack->card[k].insert==ts_fx_port(i)){
                pages_error(error,n,"Unlink the experimental inline insert before exporting this movement");goto done;
            }
        }
    }
    next->matrix=*destination;next->layout=*layout;
    for(int i=0;i<limit;++i)if(map[i]==-3){
        const TsMatrixEffectControls *v=ts_matrix_effect_at(src,i);
        int slot=ts_matrix_port_add(&next->matrix,v->type);
        if(slot<0)slot=ts_rack_add(&next->matrix,v->type,&v->sunvox);
        if(slot<0)goto conflict;
        map[i]=slot;++next->effects;
        if(slot<TS_MATRIX_EFFECT_CAPACITY)for(int row=0;row<TS_MATRIX_ROWS;++row)
            if(destination->row[row].matrix_gain[ts_fx_port(slot)] || destination->row[row].matrix_gain[ts_fx_key(ts_fx_port(slot))]){
                pages_error(error,n,"Destination has cables to empty effect slots. Clear those cables first.");goto done;
            }
    }
    for(int i=0;i<limit;++i)if(map[i]>=0){
        TsMatrixEffectControls copy=*ts_matrix_effect_at(src,i);
        copy.id=ts_matrix_effect_at(&next->matrix,map[i])->id;
        if(copy.type==TS_MATRIX_FX_MODULATOR){
            TsModControls *m=&copy.modulation;unsigned keep=0;
            for(unsigned j=0;j<m->map_count;++j){
                int target=ts_fx_find(src,m->map[j].target);if(target<0 || map[target]<0)continue;
                m->map[keep]=m->map[j];m->map[keep++].target=ts_matrix_effect_at(&next->matrix,map[target])->id;
            }
            m->map_count=keep;memset(m->map+keep,0,(TS_MOD_MAPS-keep)*sizeof(m->map[0]));
        }
        if(!ts_fx_set(&next->matrix,map[i],&copy))goto conflict;
        const TsRackCard *card=i>=TS_MATRIX_EFFECT_CAPACITY?&src->rack->card[i-TS_MATRIX_EFFECT_CAPACITY]:NULL;
        int from=ts_fx_port(i);
        if(!ts_fx_pan(&next->matrix,ts_fx_port(map[i]),card?card->pan:src->row[from].pan,card?card->width:src->row[from].width))goto conflict;
    }
    for(int delay=0;delay<2;++delay)for(int i=0;i<limit;++i)if(map[i]>=0){
        int from=ts_fx_port(i),to=ts_fx_port(map[i]);
        for(int d=0;d<ts_fx_ports(src);++d){
            int gain=ts_fx_gain(src,from,d);
            if(!gain || ts_fx_delayed(src,from,d)!=delay)continue;
            int slot=canvas_source_slot(d),mapped=d;
            if(slot>=0){
                if(map[slot]<0)goto missing;
                mapped=ts_fx_port(map[slot]);if(ts_fx_is_key(d))mapped=ts_fx_key(mapped);
            }
            if(!ts_fx_patch(&next->matrix,to,mapped,gain,delay))goto conflict;
        }
    }
    if(!ts_matrix_valid(&next->matrix))goto conflict;
    for(int i=0;i<TS_MOSAIC_EVENTS;++i)if(canvas.scene->events[i].id && canvas.scene->events[i].output_route.matrix_enabled)
        if(!canvas_remap_source(&canvas.scene->events[i].output_route,src,&next->matrix,map))goto conflict;
    /* Loaded scenes have no undo history; their first edit must capture the
       remapped routes, never the addresses from the original project. */
    canvas.scene->history_count=canvas.scene->history_cursor=canvas.scene->history_first=0;
    ++canvas.scene->revision;
    int count=0;float bottom=0;
    for(int i=0;i<next->layout.canvas_count;++i) {
        TsFxCanvasPosition p=next->layout.canvas[i];if(replaced && p.kind==3 && p.canvas==replaced)continue;
        next->layout.canvas[count++]=p;if(p.y>bottom)bottom=p.y;
    }
    next->layout.canvas_count=count;
    float top=0;int have_top=0;
    for(int i=0;i<source->matrix_layout.canvas_count;++i) {
        TsFxCanvasPosition p=source->matrix_layout.canvas[i];int keep=p.kind==3 && (p.canvas==canvas.id || !p.canvas);
        if(p.kind==4)for(int j=0;j<limit;++j)if(map[j]>=0 && p.id==ts_matrix_effect_at(src,j)->id)keep=1;
        if(keep && (!have_top || p.y<top)){top=p.y;have_top=1;}
    }
    for(int i=0;i<source->matrix_layout.canvas_count;++i) {
        TsFxCanvasPosition p=source->matrix_layout.canvas[i];int keep=0;
        if(p.kind==3 && (p.canvas==canvas.id || !p.canvas) && ts_mosaic_find(canvas.scene,p.id)){p.canvas=identity;keep=1;}
        if(p.kind==4)for(int j=0;j<limit;++j)if(map[j]>=0 && p.id==ts_matrix_effect_at(src,j)->id){p.id=ts_matrix_effect_at(&next->matrix,map[j])->id;keep=1;break;}
        if(!keep)continue;
        if(next->layout.canvas_count>=TS_FX_CANVAS_POSITIONS){pages_error(error,n,"FX canvas layout is full; nothing imported");goto done;}
        p.y+=bottom+320-top;p.group=0;next->layout.canvas[next->layout.canvas_count++]=p;
    }
    if(!ts_matrix_layout_valid(&next->layout)){pages_error(error,n,"Imported FX layout exceeds the canvas limits");goto done;}
    canvas.id=identity;*out=canvas;*routing=*next;ok=1;goto done;
missing:
    pages_error(error,n,"Source canvas refers to a missing effect. Import cancelled.");goto done;
conflict:
    pages_error(error,n,"Could not prepare imported effects and routing. Import cancelled.");
done:
    free(map);
    if(!ok)ts_mosaic_free(canvas.scene);
    free(source);free(next);return ok;
}
