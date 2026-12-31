/* The album is optional and local. The application and CI contain no
   performance recordings or TapeSister projects. All offsets here are
   relative to one file beside the executable. Never unpack its contents. */
enum { CARDS=12, JACKS=5, EVENTS=23, SPAN=318, LEADS=24, ALL_CARDS=4095 };
enum { STREET, SLEEVE, LOOM, LISTEN, REWIND };
enum { INVENTORY, SOCKETS, PORTS };
typedef struct {
    int source,lane,start,duration,fade_in,fade_out,mask;
    float gain,pan,speed;
} ScoreEvent;
typedef struct {
    char name[12];
    int lane,needed,length;
    Sint16 *samples;
    Uint8 wave[32];
    float level;
} Fragment;
typedef struct {
    Fragment cards[CARDS];
    int order[CARDS];
    ScoreEvent events[EVENTS];
    Sint16 *mix[2];
    SDL_RWops *file;
    Sint64 offset;
    Uint32 size;
} Album;
typedef struct {
    unsigned found,placed;
    Uint8 leads[CARDS];
} Wiring;
typedef struct {
    Album *album;
    Wiring progress;
    int page,back,selected,column,row,hint,failed,exported,drag,mouse_x,mouse_y;
    int playing,seek,solo,tour;
    unsigned cue,audition;
    char notice[88];
    float until;
} Score;
static const char *const jack_names[JACKS]={"PEDAL 24","PEDAL 03","HR 37","HR 38","HR 39"};
static const char *const jack_roles[JACKS]={"BODY","EDGE","FOCUS","PULSE","MEDIA"};
static const Color jack_colors[JACKS]={0xffbd70,0x93ecdd,0x79b5f9,0xfc859b,0xc393f8};
static int bit_count(unsigned v)
{
    int n=0;
    for(;v;v&=v-1)n++;
    return n;
}
static int cable_count(const Wiring *w)
{
    int n=0;
    for(int i=0;i<CARDS;i++)n+=bit_count(w->leads[i]);
    return n;
}
static int complete(const Score *q)
{
    return q->progress.placed==ALL_CARDS && cable_count(&q->progress)==LEADS;
}
static void free_album(Album *a)
{
    if(!a)return;
    if(a->file)SDL_RWclose(a->file);
    for(int i=0;i<CARDS;i++)free(a->cards[i].samples);
    free(a->mix[0]);free(a->mix[1]);free(a);
}
static int read_pcm(SDL_RWops *r,Sint16 **dst,int n)
{
    *dst=malloc((size_t)n*sizeof **dst);
    if(!*dst || SDL_RWread(r,*dst,2,n)!=(size_t)n)return 0;
#if SDL_BYTEORDER == SDL_BIG_ENDIAN
    for(int i=0;i<n;i++)(*dst)[i]=(Sint16)SDL_Swap16((Uint16)(*dst)[i]);
#endif
    return 1;
}
static int read_score(Album *a)
{
    SDL_RWops *r=a->file;
    char magic[8];
    if(SDL_RWread(r,magic,1,8)!=8 || memcmp(magic,"SESTRA13",8))return 0;
    for(int i=0;i<CARDS;i++){
        Fragment *c=&a->cards[i];
        if(SDL_RWread(r,c->name,1,12)!=12 || !c->name[0] || c->name[11])return 0;
        for(int k=0;c->name[k];k++)if(c->name[k]<'A' || c->name[k]>'Z')return 0;
        a->order[i]=c->lane=-1;
    }
    for(int i=0;i<EVENTS;i++){
        int v[10];
        for(int j=0;j<10;j++)v[j]=(Sint32)SDL_ReadLE32(r);
        if((unsigned)v[0]>=CARDS || (unsigned)v[1]>=CARDS || (unsigned)v[2]>=SPAN ||
           v[3]<1 || v[3]>600 || (unsigned)v[4]>1000 || v[5]<-36 || v[5]>36 ||
           v[6]<-1000 || v[6]>1000 || (unsigned)v[7]>(unsigned)v[3] ||
           (unsigned)v[8]>(unsigned)v[3] || v[9]<1 || v[9]>=32 || !(v[9]&3))return 0;
        Fragment *c=&a->cards[v[0]];
        if((c->lane>=0 && c->lane!=v[1]) ||
           (a->order[v[1]]>=0 && a->order[v[1]]!=v[0]))return 0;
        c->lane=v[1];a->order[v[1]]=v[0];c->needed|=v[9];
        a->events[i]=(ScoreEvent){v[0],v[1],v[2],v[3],v[7],v[8],v[9],
                                   v[4]*.001f,v[6]*.001f,exp2f(v[5]/12.f)};
    }
    int cables=0;
    for(int i=0;i<CARDS;i++){
        Fragment *c=&a->cards[i];
        if(c->lane<0)return 0;
        cables+=bit_count(c->needed);
        c->length=(int)SDL_ReadLE32(r);
        if(c->length<12000 || c->length>192000 || !read_pcm(r,&c->samples,c->length))return 0;
        int peak=1;
        for(int j=0;j<c->length;j++){
            int v=abs((int)c->samples[j]);
            peak=SDL_max(peak,v);
        }
        c->level=1.f/peak;
        for(int j=0;j<32;j++)c->wave[j]=(Uint8)(1+5*abs((int)c->samples[c->length/3+j*31])/peak);
    }
    if(cables!=LEADS)return 0;
    for(int i=0;i<2;i++)if(!read_pcm(r,&a->mix[i],SPAN*48000*2))return 0;
    a->size=SDL_ReadLE32(r);a->offset=SDL_RWtell(r);
    return a->size>=22 && a->size<=384*1024*1024 && a->offset>0 &&
           SDL_RWsize(r)==a->offset+a->size && SDL_ReadLE32(r)==0x04034b50u;
}
static Album *load_album(void)
{
    char *root=SDL_GetBasePath(),*path=NULL;
    if(!root)return NULL;
    SDL_asprintf(&path,"%sassets/sestra-i.dat",root);
    SDL_free(root);
    if(!path)return NULL;
    SDL_RWops *r=SDL_RWFromFile(path,"rb");
    SDL_free(path);
    if(!r)return NULL;
    Album *a=calloc(1,sizeof *a);
    if(!a){SDL_RWclose(r);return NULL;}
    a->file=r;
    if(!read_score(a)){free_album(a);return NULL;}
    return a;
}
/* The byte layout is independent of struct padding and CPU byte order.
   A partial, stale or inconsistent patch is ignored as a unit. */
static int valid_patch(const Album *a,const Wiring *w)
{
    if(w->found>ALL_CARDS || (w->placed&~w->found))return 0;
    for(int i=0;i<CARDS;i++){
        unsigned possible=(w->placed&(1u<<i))?(unsigned)a->cards[i].needed:0;
        if(w->leads[i]&~possible)return 0;
    }
    return 1;
}
static void progress_io(Score *q,int save)
{
    if(!q->album->file)return;
    char *dir=SDL_GetPrefPath("TapeSister","LowMarket"),*path=NULL;
    if(dir)SDL_asprintf(&path,"%ssestra-i.sav",dir);
    SDL_free(dir);
    SDL_RWops *r=path?SDL_RWFromFile(path,save?"wb":"rb"):NULL;
    SDL_free(path);
    if(save){
        const Wiring *w=&q->progress;
        q->failed=!r || !SDL_WriteLE32(r,0x13015345) || !SDL_WriteLE32(r,w->found) ||
            !SDL_WriteLE32(r,w->placed) || SDL_RWwrite(r,w->leads,1,CARDS)!=CARDS;
    }else if(r && SDL_ReadLE32(r)==0x13015345){
        Wiring w={0};w.found=SDL_ReadLE32(r);w.placed=SDL_ReadLE32(r);
        if(SDL_RWread(r,w.leads,1,CARDS)==CARDS && valid_patch(q->album,&w))q->progress=w;
    }
    if(r && SDL_RWclose(r) && save)q->failed=1;
}
static int export_chapter(Score *q)
{
    Album *a=q->album;
    if(!a || !a->file || !complete(q) || SDL_RWseek(a->file,a->offset,RW_SEEK_SET)!=a->offset)return 0;
    char *dir=SDL_GetPrefPath("TapeSister","LowMarket"),*path=NULL;
    if(dir)SDL_asprintf(&path,"%sSestra-I-%08x.zip",dir,(unsigned)SDL_GetPerformanceCounter());
    SDL_free(dir);
    if(!path)return 0;
    SDL_RWops *existing=SDL_RWFromFile(path,"rb");
    if(existing){SDL_RWclose(existing);SDL_free(path);return 0;}
    SDL_RWops *out=SDL_RWFromFile(path,"wb");
    SDL_free(path);
    if(!out)return 0;
    Uint8 buffer[32768];
    Uint32 left=a->size;
    while(left){
        size_t n=SDL_min((Uint32)sizeof buffer,left);
        if(SDL_RWread(a->file,buffer,1,n)!=n || SDL_RWwrite(out,buffer,1,n)!=n)break;
        left-=(Uint32)n;
    }
    return SDL_RWclose(out)==0 && !left;
}
