/* One UI-only catalog for add, replace, standalone and pedalboard browsing.
   Save factory IDs, never row numbers, parameter data or local sample paths. */
static struct {
    char query[32],path[1024];
    unsigned char pin[512],act[TS_ACT_COUNT+1];
    uint64_t patch[512];
    int only_pins,recent[6],count,mode,loaded,save_failed;
} fx_shelf;

static void fx_shelf_start(const char *path)
{
    memset(&fx_shelf,0,sizeof fx_shelf);
    fx_shelf.loaded=1;
    for(int i=0;i<ts_sunvox_factory_count() && i<512;i++){
        TsSunVoxControls c;
        if(ts_sunvox_select(&c,i))fx_shelf.patch[i]=c.patch;
    }
    if(!path || !*path || strlen(path)>=sizeof fx_shelf.path){
        fx_shelf.save_failed=1;return;
    }
    strcpy(fx_shelf.path,path);
    FILE *f=fopen(path,"rb");
    if(!f)return;
    char line[80];
    for(int row=0;row<1024 && fgets(line,sizeof line,f);row++){
        if(!strchr(line,'\n') && !feof(f))break;
        line[strcspn(line,"\r\n")]=0;
        if(line[0]=='A' && line[1]==' '){
            for(int j=1;j<=TS_ACT_COUNT;j++)if(!strcmp(line+2,ts_act(j)->name))fx_shelf.act[j]=1;
            continue;
        }
        if(strlen(line)!=18 || line[1]!=' ' || (line[0]!='P' && line[0]!='R') ||
           strspn(line+2,"0123456789abcdefABCDEF")!=16)continue;
        uint64_t key=strtoull(line+2,NULL,16);
        if(!key)continue;
        for(int i=0;i<512;i++)if(fx_shelf.patch[i]==key){
            if(*line=='P')fx_shelf.pin[i]=1;
            else if(fx_shelf.count<6){
                int j=0;
                while(j<fx_shelf.count && fx_shelf.recent[j]!=i)j++;
                if(j==fx_shelf.count)fx_shelf.recent[fx_shelf.count++]=i;
            }
            break;
        }
    }
    fclose(f);
}
static void fx_shelf_ensure(void)
{
    if(fx_shelf.loaded)return;
    char path[1024]={0},*dir=SDL_GetPrefPath("TapeSister","SunVox");
    if(dir && snprintf(path,sizeof path,"%sFactory.txt",dir)>=(int)sizeof path)path[0]=0;
    SDL_free(dir);
    fx_shelf_start(path);
}
static void fx_shelf_save(void)
{
    if(!*fx_shelf.path)return;
    char temp[1100],error[128];
    snprintf(temp,sizeof temp,"%s-%llu.tmp",fx_shelf.path,(unsigned long long)SDL_GetPerformanceCounter());
    fx_shelf.save_failed=1;
    FILE *f=fopen(temp,"wb");if(!f)return;
    for(int j=1;j<=TS_ACT_COUNT;j++)if(fx_shelf.act[j])fprintf(f,"A %s\n",ts_act(j)->name);
    for(int i=0;i<512;i++)if(fx_shelf.pin[i])
        fprintf(f,"P %016llx\n",(unsigned long long)fx_shelf.patch[i]);
    for(int i=0;i<fx_shelf.count;i++)
        fprintf(f,"R %016llx\n",(unsigned long long)fx_shelf.patch[fx_shelf.recent[i]]);
    int error_seen=ferror(f);
    if(fclose(f) || error_seen){remove(temp);return;}
    fx_shelf.save_failed=!finish_atomic_file(temp,fx_shelf.path,error,sizeof error);
}
static void fx_shelf_toggle(int id)
{
    fx_shelf_ensure();
    if(id<0 || id>=512 || !fx_shelf.patch[id])return;
    fx_shelf.pin[id]^=1;
    fx_shelf_save();
}
static void fx_shelf_remember(int id)
{
    fx_shelf_ensure();
    if(id<0 || id>=512 || !fx_shelf.patch[id] || (fx_shelf.count && fx_shelf.recent[0]==id))return;
    int i=0;
    while(i<fx_shelf.count && fx_shelf.recent[i]!=id)++i;
    if(i==fx_shelf.count && fx_shelf.count<6)fx_shelf.count++;
    if(i==6)i=5;
    memmove(fx_shelf.recent+1,fx_shelf.recent,i*sizeof(int));
    fx_shelf.recent[0]=id;
    fx_shelf_save();
}
