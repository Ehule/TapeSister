/* Limit conversion to a short excerpt of each source. All buffers, path
   handling and resampling stay off the real-time thread. */
static void import_sound(SoundBank *b,const void *data,size_t frames,
                         SDL_AudioFormat fmt,unsigned channels,unsigned rate)
{
    if(!data || !frames || channels<1 || channels>2 || rate<8000 || rate>192000 ||
       b->count>=MARKET_TILES)return;
    int stride=channels*SDL_AUDIO_BITSIZE(fmt)/8;
    if(stride<=0 || stride>8)return;
    frames=SDL_min(frames,8u*rate);
    int bytes=(int)frames*stride;
    int wanted=(int)lround(frames*(double)TILE_RATE/rate);
    SDL_AudioStream *stream=SDL_NewAudioStream(fmt,(Uint8)channels,(int)rate,AUDIO_F32SYS,1,TILE_RATE);
    if(!stream)return;
    float *dst=b->pcm[b->count];
    int n=0;
    /* SDL2 resamplers retain a filter tail. Supply a guard region even
       for exact chunk multiples and read only the source duration. */
    Uint8 guard[8192*8];
    memset(guard,fmt==AUDIO_U8?128:0,sizeof guard);
    if(!SDL_AudioStreamPut(stream,data,bytes) && !SDL_AudioStreamPut(stream,guard,8192*stride)
       && !SDL_AudioStreamFlush(stream))
        n=SDL_AudioStreamGet(stream,dst,wanted*(int)sizeof(float))/(int)sizeof(float);
    SDL_FreeAudioStream(stream);
    if(n<TILE_RATE/20)return;
    double mean=0;
    for(int i=0;i<n;i++){
        if(!isfinite(dst[i]) || fabsf(dst[i])>128)return;
        mean+=dst[i];
    }
    float dc=(float)(mean/n),peak=0;
    for(int i=0;i<n;i++)peak=fmaxf(peak,fabsf(dst[i]-dc));
    if(peak<.00001f)return;
    float gain=fminf(4.f,.21f/peak);
    for(int i=0;i<n;i++)dst[i]=(dst[i]-dc)*gain*fminf(1,SDL_min(i,n-1-i)/192.f);
    b->length[b->count++]=(unsigned)n;
}
static void import_wav(SoundBank *b,const char *path)
{
    SDL_RWops *file=SDL_RWFromFile(path,"rb");
    if(!file)return;
    Sint64 size=SDL_RWsize(file);
    if(size<44 || size>32*1024*1024){SDL_RWclose(file);return;}
    SDL_AudioSpec spec;
    Uint8 *data=NULL;
    Uint32 bytes=0;
    if(!SDL_LoadWAV_RW(file,1,&spec,&data,&bytes))return;
    unsigned stride=spec.channels*SDL_AUDIO_BITSIZE(spec.format)/8;
    if(stride)import_sound(b,data,bytes/stride,spec.format,spec.channels,spec.freq);
    SDL_FreeWAV(data);
}
static int SDLCALL read_folder(void *arg)
{
    Materials *a=arg;
    SoundBank *b=calloc(1,sizeof *b);
    Entries d={0};
    if(b && list_entries(&d,a->request,0)){
        for(int i=0;i<d.count && i<128 && b->count<MARKET_TILES;i++){
            if(SDL_AtomicGet(&a->cancel))break;
            char *path=child_path(d.path,d.names[i]);
            if(path)import_wav(b,path);
            SDL_free(path);
        }
    }
    clear_entries(&d);
    a->result=b;
    SDL_AtomicSet(&a->done,1);
    return 0;
}
static void notify_source(Materials *a,const char *msg)
{
    SDL_strlcpy(a->notice,msg,sizeof a->notice);
    a->until=SDL_GetTicks()+3200;
}
static void accept_sounds(Materials *a,SoundBank *b,const char *origin,const char *error)
{
    if(!b || !b->count){free(b);notify_source(a,error);return;}
    char msg[42];
    snprintf(msg,sizeof msg,"%s  /  %u LOADED",origin,b->count);
    SDL_strlcpy(a->origin,origin,sizeof a->origin);
    swap_bank(b);
    notify_source(a,msg);
}
static void finish_read(Materials *a,int close)
{
    if(!a->worker || (!close && !SDL_AtomicGet(&a->done)))return;
    if(close)SDL_AtomicSet(&a->cancel,1);
    SDL_WaitThread(a->worker,NULL);a->worker=NULL;
    SDL_free(a->request);a->request=NULL;
    if(close)free(a->result);
    else accept_sounds(a,a->result,"FOLDER","NO USABLE WAV / SOUNDS KEPT");
    a->result=NULL;
}
static void start_read(Materials *a,const char *path)
{
    if(a->worker || !path || !*path)return;
    a->request=SDL_strdup(path);
    SDL_AtomicSet(&a->done,0);SDL_AtomicSet(&a->cancel,0);
    if(a->request)a->worker=SDL_CreateThread(read_folder,"LowMarketWav",a);
    if(!a->worker){
        SDL_free(a->request);a->request=NULL;
        notify_source(a,"CANNOT OPEN / SOUNDS KEPT");
    }
    a->picking=0;
}
static void use_project(Materials *a)
{
    if(!a->provider || a->worker)return;
    MarketClip clips[MARKET_TILES]={0};
    int count=a->provider(a->owner,clips,MARKET_TILES);
    SoundBank *b=count>0?calloc(1,sizeof *b):NULL;
    if(b)for(int i=0;i<count && i<MARKET_TILES;i++)
        import_sound(b,clips[i].data,clips[i].frames,AUDIO_F32SYS,clips[i].channels,clips[i].rate);
    accept_sounds(a,b,"MOSAIC","NO AUDIO CARDS / SOUNDS KEPT");
}
static void picker_open(Market *m)
{
    Materials *a=&m->materials;
    if(a->worker)return;
#ifdef _WIN32
    const char *home=SDL_getenv("USERPROFILE"),*root="";
#else
    const char *home=SDL_getenv("HOME"),*root="/";
#endif
    Entries *d=&a->folders;
    if(!list_entries(d,d->path?d->path:home,1) && !list_entries(d,root,1)){
        notify_source(a,"CANNOT OPEN FOLDER");return;
    }
    memset(m->keys,0,sizeof m->keys);
    a->picking=1;m->help=0;
}
static int picker_key(Materials *a,int key,int repeat)
{
    Entries *d=&a->folders;
    char *path=NULL;
    switch(key){
    case SDL_SCANCODE_ESCAPE:case SDL_SCANCODE_F:
        if(!repeat)a->picking=0;
        break;
    case SDL_SCANCODE_L:if(!repeat)start_read(a,d->path);break;
    case SDL_SCANCODE_DOWN:if(d->choice+1<d->count)d->choice++;break;
    case SDL_SCANCODE_UP:if(d->choice>0)d->choice--;break;
    case SDL_SCANCODE_PAGEDOWN:d->choice=SDL_max(0,SDL_min(d->count-1,d->choice+9));break;
    case SDL_SCANCODE_PAGEUP:d->choice=SDL_max(0,d->choice-9);break;
    case SDL_SCANCODE_LEFT:if(!repeat)path=parent_path(d->path);break;
    case SDL_SCANCODE_RIGHT:case SDL_SCANCODE_RETURN:
        if(!repeat && d->count)path=child_path(d->path,d->names[d->choice]);
        break;
    default:return 0;
    }
    if(path && !list_entries(d,path,1))notify_source(a,"FOLDER UNAVAILABLE");
    SDL_free(path);
    return 1;
}
