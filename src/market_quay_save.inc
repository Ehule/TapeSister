/* Eight small personal choices. No chapter data, audio, wall clock or names. */
static void quay_memory(Market *m,int writing)
{
    Quay *q=&m->quay;
    if(!writing){
        q->ink=0x449;q->aperture=2;q->notch=2;q->boat=16;q->drone=1;
    }else if(!q->changed)return;
#ifdef TS_SESTRA_TEST
    return;  /* Unit tests never visit the listener's preferences. */
#endif
    char *base=SDL_GetPrefPath("TapeSister","LowMarket"),*path=NULL;
    if(base)SDL_asprintf(&path,"%squay-v1.sav",base);
    SDL_free(base);
    if(!path)return;
    Uint8 v[]={ 'Q','Y',1,q->ink&255,q->ink>>8,q->edition,q->notch,
                q->aperture,q->tea,q->drone,q->scan,m->creamery.mirror };
    if(writing){
        char *tmp=NULL;
        if(SDL_asprintf(&tmp,"%s.new",path)>0){
            SDL_RWops *f=SDL_RWFromFile(tmp,"wb");
            int ok=f && SDL_RWwrite(f,v,1,sizeof v)==sizeof v;
            if(f && SDL_RWclose(f))ok=0;
            if(ok){
#ifdef _WIN32
                /* Windows rename does not replace. Hold a recovery copy. */
                char *prev=NULL;
                if(SDL_asprintf(&prev,"%s.old",path)>0){
                    remove(prev);
                    int held=rename(path,prev)==0;
                    ok=rename(tmp,path)==0;
                    if(!ok && held)rename(prev,path);
                    else if(held)remove(prev);
                    SDL_free(prev);
                }else ok=0;
#else
                ok=rename(tmp,path)==0;
#endif
            }
            q->failed=!ok;if(ok)q->changed=0;
        }
        SDL_free(tmp);
    }else{
        SDL_RWops *f=SDL_RWFromFile(path,"rb");
        if(f){
            if(SDL_RWsize(f)==sizeof v && SDL_RWread(f,v,1,sizeof v)==sizeof v &&
               !memcmp(v,"QY\1",3) && v[4]<16 && v[5]<3 && v[6]<5 &&
               v[7]<4 && v[8]<2 && v[9]<3 && v[10]<3 && v[11]<4){
                q->ink=v[3]+256*v[4];q->edition=v[5];q->notch=v[6];
                q->aperture=v[7];q->tea=v[8];q->drone=v[9];q->scan=v[10];
                m->creamery.mirror=v[11];
            }
            SDL_RWclose(f);
        }
    }
    SDL_free(path);
}
static void quay_load(Market *m)
{
    quay_memory(m,0);
    quay_audio_load();
    SDL_RWops *f=sestra_media("quay.png");
    if(!f)return;
    int w=0,h=0;
    Uint8 *pixels=NULL;
    Sint64 bytes=SDL_RWsize(f);
    if(bytes>0 && bytes<16000000){
        Uint8 *buf=malloc((size_t)bytes);
        if(buf && SDL_RWread(f,buf,1,(size_t)bytes)==(size_t)bytes &&
           stbi_info_from_memory(buf,(int)bytes,&w,&h,NULL) &&
           w>=512 && h>=128 && w<=4096 && h<=2048)
            pixels=stbi_load_from_memory(buf,(int)bytes,&w,&h,NULL,3);
        free(buf);
    }
    SDL_RWclose(f);
    m->quay.horizon=(Atlas){pixels,w,h,0};
}
