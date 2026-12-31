/* Render the actual Mosaic song performances, including native tracker
   effects, tempo scaling, phrase loops and per-voice gain changes. */
static int dj_render_set(const char *src,const char *out)
{
    static AudioState a;
    static TsUiState u;
    static TsInstrument bank;
    static TsSamplePages pages;
    SDL_Window *window=NULL;FILE *file=NULL;int ok=0;
    char error[192]={0};
    if(!dj_path(src) || !out || !*out)return 2;
    SDL_setenv("SDL_VIDEODRIVER","dummy",1);
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER)!=0)return 1;
    window=SDL_CreateWindow("Shared Memory",0,0,640,400,SDL_WINDOW_HIDDEN);
    if(!window){SDL_Quit();return 1;}
    ts_ui_init(&u);ts_instrument_init(&bank);
    TsTapeHeadHost host={.window=window};
    a.output_rate=48000;
    if(!ts_sample_pages_init(&pages,error,sizeof(error)) ||
       !ts_tapehead_init(&host,48000,error,sizeof(error)))goto finish;
    u.tracker=&pages.tracker;
    TsMosaic *m=ts_mosaic_create();a.mosaic=u.mosaic=pages.mosaic=m;
    if(!m || !tracker_dj_load(0,&a,&u,&pages,&bank,src))goto finish;
    uint64_t total=(uint64_t)ceil(ts_mosaic_end(m)*48000);
    if(!total || total>(UINT32_MAX-48)/8){snprintf(error,sizeof(error),"Set exceeds WAV size limit");goto finish;}
    file=fopen(out,"wbx");
    if(!file){snprintf(error,sizeof(error),"Choose a new, writable output filename");goto finish;}
    OfflineOptions options={.rate=48000,.bits=32};
    if(!offline_wav_header(file,&options,total))goto finish;
    m->playing=1;
    for(uint64_t at=0;at<total;){
        unsigned n=(unsigned)(total-at>512?512:total-at);
        float data[1024];ts_mosaic_begin_block(m,n);
        for(unsigned j=0;j<n;++j){
            TsStereoFrame frame=ts_mosaic_read(m,48000);
            data[j*2]=frame.l;data[j*2+1]=frame.r;
        }
        if(fwrite(data,sizeof(float),2*n,file)!=2*n)goto finish;
        at+=n;
    }
    ok=1;
finish:
    if(file){
        if(fclose(file))ok=0;
        if(!ok)remove(out);
    }
    if(!ok)fprintf(stderr,"DJ render failed. %s\n",*error?error:u.status);
    ts_tapehead_close();ts_mosaic_free(pages.mosaic);pages.mosaic=NULL;ts_sample_pages_free(&pages);
    ts_instrument_free(&bank);SDL_DestroyWindow(window);SDL_Quit();
    return ok?0:1;
}
