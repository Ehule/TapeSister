/* Bounded mono clips for game exports. LE float32 blocks, no external paths.
   Only called on the control thread with owned or immutable material data. */
static int game_words(FILE *f,float *samples,unsigned count,int write,float limit)
{
    unsigned char bytes[4096];
    for(unsigned at=0;at<count;){
        unsigned n=SDL_min(count-at,1024u);
        if(!write && fread(bytes,4,n,f)!=n)return 0;
        for(unsigned j=0;j<n;j++){
            uint32_t bits;
            float *sample=samples+at+j;
            if(write){
                memcpy(&bits,sample,4);
                cw_put(bytes+4*j,bits,4);
            }else{
                bits=(uint32_t)cw_get(bytes+4*j,4);
                memcpy(sample,&bits,4);
            }
            if(!isfinite(*sample) || fabsf(*sample)>limit)return 0;
        }
        if(write && fwrite(bytes,4,n,f)!=n)return 0;
        at+=n;
    }
    return 1;
}
static int game_clip(FILE *file,float **data,unsigned *frames,float *gain,unsigned rate,int write)
{
    unsigned char size[4];
    if(write){
        cw_put(size,*frames,4);
        if(fwrite(size,1,4,file)!=4)return 0;
    }else{
        if(fread(size,1,4,file)!=4)return 0;
        *frames=(unsigned)cw_get(size,4);
    }
    if(!*frames)return 1;
    if(*frames<2 || *frames>4u*rate)return 0;
    if(!write)*data=malloc(sizeof(float)* *frames);
    return *data && game_words(file,gain,1,write,3) && *gain>=0 &&
        game_words(file,*data,*frames,write,1);
}
