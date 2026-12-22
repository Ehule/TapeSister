/* The library owns no live DSP. Read or write a detached graph on the UI
   thread and use the same transactional paste as an ordinary selection. */
#include "ts_matrix_starters.inc"
enum { FX_INSTRUMENT_MENU=5,FX_LIBRARY_ROWS=7,FX_LIBRARY_X=(MATRIX_W-824)/2,FX_LIBRARY_Y=(MATRIX_H-516)/2 };
typedef struct { char name[25];int cards,tile,id; } FxInstrumentEntry;
static struct {
    char root[900],name[25],notice[100];
    int first,total,selected,starters;
    FxInstrumentEntry row[FX_LIBRARY_ROWS];
} fx_library;
static int keep_place(SDL_AudioDeviceID,TsUiState *,TsSamplePages *,TsInstrument *,TsInstrument **);

static int fx_instrument_header(FILE *f,FxInstrumentEntry *p)
{
    char line[96];int used=0;
    if(!fgets(line,sizeof line,f) ||
       sscanf(line,"TSFX1 %8d %1d%n",&p->cards,&p->tile,&used)!=2 || strcmp(line+used,"\n") ||
       p->cards<1 || p->cards>TS_FX_CANVAS_POSITIONS || (unsigned)p->tile>1 ||
       !fgets(line,sizeof line,f))return 0;
    size_t n=strcspn(line,"\n");
    if(!n || n>=sizeof p->name || line[n]!='\n' || line[0]==' ')return 0;
    for(size_t i=0;i<n;i++)if((unsigned char)line[i]<32 || (unsigned char)line[i]>126)return 0;
    memcpy(p->name,line,n);p->name[n]=0;return 1;
}
static int fx_instrument_write(FILE *f,FxClipboard *clip,const char *name,int tile)
{
    if(!clip->count || !*name)return 0;
    MatrixSnapshot *s=calloc(1,sizeof *s);if(!s)return 0;
    ts_matrix_default(&s->controls);ts_matrix_layout_default(&s->layout);
    s->controls.enabled=s->controls.feedback=1;
    for(int i=0;i<TS_MATRIX_ROWS;i++)s->controls.row[i]=(TsSourceRoute){.matrix_enabled=1};
    memset(s->controls.output_name,0,sizeof s->controls.output_name);
    int ok=fx_rebind_cards(s,clip);
    if(ok){
        for(int i=0;i<clip->count;i++){
            TsFxCanvasPosition p=clip->position[i];p.id=clip->paste_id[i];p.group=0;p.canvas=0;
            s->layout.canvas[s->layout.canvas_count++]=p;
        }
        ok=fx_paste_panel(&s->layout,clip) && fprintf(f,"TSFX1 %d %d\n%s\n",clip->count,tile,name)>0 &&
            ts_matrix_write(f,&s->controls) && ts_matrix_layout_write(f,&s->layout) &&
            fputs("End=1\n",f)>=0;
    }
    free(s);return ok;
}
static int fx_instrument_read(FILE *f,FxClipboard *clip)
{
    FxInstrumentEntry p={0};char line[8192];int end=0;
    if(!fx_instrument_header(f,&p))return 0;
    MatrixSnapshot *s=calloc(1,sizeof *s);if(!s)return 0;
    ts_matrix_default(&s->controls);ts_matrix_layout_default(&s->layout);
    while(fgets(line,sizeof line,f)){
        char *nl=strchr(line,'\n'),*v=strchr(line,'=');
        if(!nl || !v)break;
        *nl=0;
        if(!strcmp(line,"End=1")){end=fgetc(f)==EOF && !ferror(f);break;}
        *v++=0;
        int result=!strncmp(line,"Matrix.",7)?ts_matrix_read(&s->controls,line,v):
                   ts_matrix_layout_read(&s->layout,line,v);
        if(result!=1)break;
    }
    int ok=end && s->layout.canvas_count==p.cards && ts_matrix_valid(&s->controls) &&
           ts_matrix_effect_count(&s->controls)==p.cards && ts_matrix_layout_valid(&s->layout) &&
           fx_allocate_clip(clip,p.cards);
    for(int i=0;ok && i<p.cards;i++){
        TsFxCanvasPosition pos=s->layout.canvas[i];
        int slot=pos.kind==4 && pos.id<=UINT32_MAX?ts_fx_find(&s->controls,(uint32_t)pos.id):-1;
        if(slot<0){ok=0;break;}
        clip->slot[i]=slot;clip->position[i]=pos;
    }
    if(ok){
        clip->controls=s->controls;clip->count=p.cards;
        if(s->layout.group_count==1)clip->instrument=s->layout.groups[0];
    }
    else fx_release_clip(clip);
    free(s);return ok;
}
static int fx_library_order(const void *a,const void *b)
{return *(const int *)b-*(const int *)a;}
static int *fx_library_ids(int *count)
{
    *count=0;
    DIR *d=*fx_library.root?opendir(fx_library.root):NULL;
    if(!d){strcpy(fx_library.notice,"Cannot open the instrument folder.");return NULL;}
    struct dirent *entry;int *ids=NULL,n=0;
    while((entry=readdir(d))){
        const char *name=entry->d_name;
        if(*name!='C' || strlen(name)!=6 || strspn(name+1,"0123456789")!=5)continue;
        if(!(n%64)){
            int *more=realloc(ids,(size_t)(n+64)*sizeof *ids);
            if(!more)break;
            ids=more;
        }
        ids[n++]=atoi(name+1);
    }
    closedir(d);
    if(n)qsort(ids,n,sizeof *ids,fx_library_order);
    *count=n;
    return ids;
}
static void fx_library_scan(int first)
{
    memset(fx_library.row,0,sizeof fx_library.row);
    int n=0,*ids=fx_library_ids(&n);
    fx_library.first=SDL_clamp(first,0,n?((n-1)/FX_LIBRARY_ROWS)*FX_LIBRARY_ROWS:0);
    fx_library.total=n;
    for(int i=0;i<FX_LIBRARY_ROWS && i+fx_library.first<n;i++){
        int id=ids[fx_library.first+i];char path[1024];
        snprintf(path,sizeof path,"%sC%05d/Patch.tsfx",fx_library.root,id);
        FILE *f=fopen(path,"rb");FxInstrumentEntry p={.id=id};
        if(f && fx_instrument_header(f,&p))fx_library.row[i]=p;
        if(f)fclose(f);
    }
    free(ids);
}
static void fx_library_open(void)
{
    memset(&fx_library,0,sizeof fx_library);
    char *root=SDL_GetPrefPath("TapeSister","Instruments");
    if(root && strlen(root)<sizeof fx_library.root)strcpy(fx_library.root,root);
    SDL_free(root);
    for(int i=0;i<fx_canvas.count;i++)
        fx_library.selected+=fx_canvas.node[i].row.kind==4 && fx_chosen(fx_canvas.node[i].row);
    fx_library_scan(0);fx_library.starters=!fx_library.total;
    fx_canvas.popup=FX_INSTRUMENT_MENU;matrix_window.drag=0;matrix_window.dirty=1;
}
static int fx_library_save(TsInstrument *bank,int tile)
{
    if(!*fx_library.root || !*fx_library.name || !fx_library.selected || !mx_editable())return 0;
    TsSample view={0};
    if(tile){
        if(!bank || !bank->current.data || !bank->current.frames || !bank->current.sample_rate)return 0;
        view=bank->current;
        if(bank->has_selection){
            if(bank->selection_last>view.frames || bank->selection_first>=bank->selection_last)return 0;
            view.frames=bank->selection_last-bank->selection_first;view.data+=view.channels*bank->selection_first;
        }
        view.frames=SDL_min(view.frames,(size_t)15*view.sample_rate);
    }
    int id=0;char folder[944],path[1024],tmp[1024],sample[1024],err[160];
    do {
        if(++id>99999)return 0;
        snprintf(folder,sizeof folder,"%sC%05d",fx_library.root,id);
        if(!archive_mkdir(folder))break;
        if(errno!=EEXIST)return 0;
    }while(1);
    snprintf(tmp,sizeof tmp,"%s/Patch.tmp",folder);
    snprintf(path,sizeof path,"%s/Patch.tsfx",folder);
    snprintf(sample,sizeof sample,"%s/Reference.wav",folder);
    FxClipboard *clip=calloc(1,sizeof *clip);
    if(clip)fx_collect_cards(clip);
    FILE *f=clip?fopen(tmp,"wb"):NULL;
    int ok=f && fx_instrument_write(f,clip,fx_library.name,tile);
    if(f && fclose(f))ok=0;
    if(clip){fx_release_clip(clip);free(clip);}
    if(ok && tile)ok=ts_sample_save_wav32f(&view,sample,err,sizeof err);
    if(!ok || rename(tmp,path)){remove(tmp);remove(sample);archive_rmdir(folder);return 0;}
    fx_library_scan(0);fx_library.starters=0;return 1;
}
static int fx_library_tile(int row,SDL_AudioDeviceID device,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    FxInstrumentEntry p=fx_library.row[row];
    if(!p.tile || !p.id)return 0;
    char path[1024],err[160];TsSample copy={0};
    snprintf(path,sizeof path,"%sC%05d/Reference.wav",fx_library.root,p.id);
    TsInstrument *tile=malloc(sizeof *tile);if(!tile)return 0;
    ts_instrument_init(tile);
    int ok=ts_sample_load_wav(&copy,path,err,sizeof err) && copy.frames<=(size_t)15*copy.sample_rate;
    if(ok){
        snprintf(copy.name,sizeof copy.name,"%s",p.name);
        ok=ts_instrument_import_sample(tile,&copy,0,0,0,TS_LOOP_FORWARD,err,sizeof err) &&
           keep_place(device,ui,pages,bank,&tile);
    }
    if(tile){ts_instrument_free(tile);free(tile);}
    ts_sample_free(&copy);
    if(ok)ui->project_modified=1;
    return ok;
}
static void fx_library_add(int row,SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    char path[1024];snprintf(path,sizeof path,"%sC%05d/Patch.tsfx",fx_library.root,fx_library.row[row].id);
    FxClipboard *clip=calloc(1,sizeof *clip);
    if(!clip){strcpy(fx_library.notice,"Out of memory.");return;}
    int ok=0;
    if(fx_library.starters){
        if(fx_allocate_clip(clip,4) && starter_build(&clip->controls,row)){
            clip->count=4;
            for(int i=0;i<4;i++){
                clip->slot[i]=i;
                clip->position[i]=(TsFxCanvasPosition){.kind=4,.id=clip->controls.effect[i].id,
                    .x=i==3?304:i*304,.y=i==3?-208:0,.color=fx_color(1+i)};
            }
            ok=1;
        }
    }else{
        FILE *f=fopen(path,"rb");
        ok=f && fx_instrument_read(f,clip);if(f)fclose(f);
    }
    if(ok){
        /* Keep a recalled network together, clear of the current cards. */
        float top=0,bottom=-1e7f,left=1e7f;
        for(int j=0;j<fx_canvas.count;j++)top=fminf(top,fx_canvas.node[j].y);
        for(int j=0;j<clip->count;j++){
            TsFxCanvasPosition p=clip->position[j];left=fminf(left,p.x);
            bottom=fmaxf(bottom,p.y+FX_NODE_H*(p.scale?p.scale:1));
        }
        for(int j=0;j<clip->count;j++){
            clip->position[j].y+=top-bottom-144;
            clip->position[j].x-=left;
        }
        fx_paste_cards(clip,device,audio,ui,pages,bank);
        if(clip->pastes){fx_canvas.popup=0;fx_fit_selection(1);}
        else strcpy(fx_library.notice,"Cannot add this patch. Check routing, feedback and free memory.");
    }else strcpy(fx_library.notice,"Patch is missing or damaged. Your canvas is unchanged.");
    fx_release_clip(clip);free(clip);
}
static void fx_library_paint(void)
{
    int x=FX_LIBRARY_X,y=FX_LIBRARY_Y;char line[80];
    mx_rect(x,y,824,516,FX_CABLE);mx_rect(x+2,y+2,820,512,FX_PANEL);
    fx_panel_text(x+20,y+18,690,25,"CANVAS INSTRUMENTS",FX_FOCUS,2,1);
    fx_button(x+734,y+12,72,"ESC",0);
    mx_rect(x+304,y+58,1,388,FX_EDGE);
    fx_panel_text(x+20,y+65,268,20,"SAVE A SELECTION",FX_TEXT,2,1);
    snprintf(line,sizeof line,"%d ADDED CARDS SELECTED",fx_library.selected);
    fx_panel_text(x+20,y+100,270,22,line,FX_CABLE,1,1);
    mx_rect(x+20,y+130,264,42,FX_BG);
    fx_panel_text(x+28,y+139,248,32,*fx_library.name?fx_library.name:"Type a name",*fx_library.name?FX_TEXT:FX_DIM,2,2);
    fx_button(x+20,y+190,264,"SAVE PATCH",fx_library.selected && *fx_library.name);
    fx_button(x+20,y+230,264,"SAVE + TILE",0);
    fx_panel_text(x+20,y+278,264,70,"Save a new copy with its internal cables, assigned knobs and curves.",FX_TEXT,1,4);
    fx_panel_text(x+20,y+350,264,102,"+ TILE includes up to 15 seconds of the current Sample selection. Use TO TILE to bring the reference back separately.",FX_DIM,1,6);
    fx_button(x+324,y+58,148,"STARTERS",fx_library.starters);
    fx_button(x+484,y+58,148,"MY PATCHES",!fx_library.starters);
    snprintf(line,sizeof line,"%d SAVED",fx_library.total);
    fx_panel_text(x+660,y+69,146,20,line,FX_DIM,1,1);
    if(fx_library.starters){
        for(int i=0;i<TS_STARTER_COUNT;i++){
            int sy=y+98+i*76;
            mx_rect(x+322,sy,484,70,FX_BG);mx_rect(x+322,sy,4,70,fx_color(i+1));
            fx_panel_text(x+338,sy+10,350,24,starter_names[i],FX_TEXT,2,1);
            fx_panel_text(x+338,sy+40,360,20,starter_notes[i],FX_DIM,1,1);
            fx_button(x+704,sy+19,86,"ADD",1);
        }
        fx_panel_text(x+324,y+410,470,50,"Connect the right card to Main. Feed the left card, or for Afterimage feed the lower Modulator port.",FX_TEXT,1,3);
    }else{
        if(!fx_library.total)fx_panel_text(x+324,y+126,470,76,"Select a few cards and type a name. Your instruments will appear here in every project.",FX_DIM,2,4);
        for(int i=0;i<FX_LIBRARY_ROWS && fx_library.first+i<fx_library.total;i++){
            FxInstrumentEntry p=fx_library.row[i];int sy=y+98+i*45;
            mx_rect(x+322,sy,484,43,FX_BG);
            fx_panel_text(x+330,sy+3,288,21,p.id?p.name:"Unavailable",FX_TEXT,2,1);
            if(!p.id)continue;
            snprintf(line,sizeof line,"C%05d  /  %d CARDS",p.id,p.cards);
            fx_panel_text(x+330,sy+25,240,16,line,FX_DIM,1,1);
            fx_button(x+624,sy+7,66,"ADD",1);
            if(p.tile)fx_button(x+696,sy+7,104,"TO TILE",0);
        }
        fx_button(x+324,y+423,90,"PREV",0);fx_button(x+716,y+423,90,"NEXT",0);
        snprintf(line,sizeof line,"%d - %d / %d",fx_library.total?fx_library.first+1:0,SDL_min(fx_library.first+FX_LIBRARY_ROWS,fx_library.total),fx_library.total);
        fx_panel_text(x+486,y+428,220,20,line,FX_TEXT,1,1);
    }
    mx_rect(x+20,y+465,784,1,FX_EDGE);
    fx_panel_text(x+20,y+480,784,32,*fx_library.notice?fx_library.notice:"New cards arrive selected. Connect your own sources and outputs. Ctrl+Z undoes the addition.",FX_CABLE,1,2);
}
static int fx_library_event(SDL_Event *e,int x,int y,int wheel,SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    x-=FX_LIBRARY_X;y-=FX_LIBRARY_Y;
    int save=0,tile=0;matrix_window.dirty=1;
    if(e->type==SDL_KEYDOWN){
        SDL_Keycode k=e->key.keysym.sym;size_t n=strlen(fx_library.name);
        if(k==SDLK_ESCAPE)fx_canvas.popup=0;
        else if(k==SDLK_BACKSPACE && n)fx_library.name[n-1]=0;
        else if(k==SDLK_RETURN && !e->key.repeat)save=1;
        else if(k>=32 && k<127 && (n || k!=' ') && n+1<sizeof fx_library.name &&
                !(e->key.keysym.mod&(KMOD_CTRL|KMOD_ALT|KMOD_GUI))){
            fx_library.name[n]=(char)toupper(k);fx_library.name[n+1]=0;
        }
    }else if(wheel && !fx_library.starters)fx_library_scan(fx_library.first+(wheel<0?1:-1)*FX_LIBRARY_ROWS);
    else if(e->type==SDL_MOUSEBUTTONDOWN){
        if(e->button.button!=SDL_BUTTON_LEFT || x<0 || y<0 || x>=824 || y>=516 || (x>=734 && y<42))fx_canvas.popup=0;
        else if(x>=20 && x<284 && ((y>=190 && y<218) || (y>=230 && y<258))){save=1;tile=y>=230;}
        else if(y>=58 && y<86 && ((x>=324 && x<472) || (x>=484 && x<632))){
            fx_library.starters=x<472;*fx_library.notice=0;
        }else if(fx_library.starters){
            if(x>=704 && x<790 && y>=98 && y<98+76*TS_STARTER_COUNT && (y-98)%76>=19 && (y-98)%76<47)
                fx_library_add((y-98)/76,device,audio,ui,pages,bank);
        }else if(y>=423 && y<451){
            if(x>=324 && x<414)fx_library_scan(fx_library.first-FX_LIBRARY_ROWS);
            if(x>=716 && x<806)fx_library_scan(fx_library.first+FX_LIBRARY_ROWS);
        }else if(y>=98 && y<98+45*FX_LIBRARY_ROWS){
            int row=(y-98)/45;
            if(!fx_library.row[row].id || (y-98)%45<7 || (y-98)%45>=35)return 1;
            if(x>=624 && x<690)fx_library_add(row,device,audio,ui,pages,bank);
            else if(x>=696 && x<800 && fx_library.row[row].tile){
                if(fx_library_tile(row,device,ui,pages,bank))
                    snprintf(fx_library.notice,sizeof fx_library.notice,"Sample copy at page %d, tile %d.",ui->captured_tile_page+1,ui->captured_tile_slot+1);
                else strcpy(fx_library.notice,"Check the reference file and free Sample slots.");
            }
        }
    }
    if(save){
        if(!*fx_library.name || !fx_library.selected)strcpy(fx_library.notice,"Select added cards and enter a name first.");
        else if(fx_library_save(bank,tile)){
            snprintf(fx_library.notice,sizeof fx_library.notice,"Saved %s%s.",fx_library.name,tile?" with a reference":"");
            *fx_library.name=0;
        }else strcpy(fx_library.notice,tile?"Check the current Sample tile and library folder.":"Could not save this selection.");
    }
    return 1;
}
