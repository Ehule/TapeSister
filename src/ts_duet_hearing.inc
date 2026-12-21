/* Stage 09. Called only by the LAN worker. Each 20 ms physical-input
   observation may carry one separate authenticated mono audio packet. */
#if defined(DU_OPENSSL) && !defined(_WIN32)
#include <openssl/evp.h>
#include <openssl/rand.h>
#endif

enum { DU_PCM=320, DU_WIRE=16+12+DU_PCM*2+16, DU_TAPS=64 };

typedef struct {
    float tail[DU_TAPS];
    float weights[DU_PCM][DU_TAPS];
    unsigned rate;
} DuConverter;

/* Windowed low-pass with fractional delays for e.g. 44.1 kHz input.
   A fixed half-filter delay avoids looking beyond the current buffer. */
static void du_mono(DuConverter *d,const float *input,unsigned rate,int16_t *pcm){
    unsigned frames=rate/50;
    if(d->rate!=rate){
        const double tau=6.283185307179586;
        d->rate=rate;
        memset(d->tail,0,sizeof d->tail);
        for(unsigned i=0;i<DU_PCM;i++){
            double pos=(double)i*frames/DU_PCM,frac=pos-floor(pos),sum=0;
            for(unsigned j=0;j<DU_TAPS;j++){
                double t=j+frac-32.0,x=t*tau*6800/rate;
                double w=(fabs(x)<1e-10?1:sin(x)/x)*(.5+.5*cos(tau*t/64));
                d->weights[i][j]=(float)w;sum+=w;
            }
            for(unsigned j=0;j<DU_TAPS;j++)d->weights[i][j]/=(float)sum;
        }
    }
    float buf[DU_MAX_HOP+DU_TAPS];
    memcpy(buf,d->tail,sizeof d->tail);
    double mid=0,lr=0;
    for(unsigned i=0;i<frames;i++){
        double a=input[2*i],b=input[2*i+1];
        mid+=(a+b)*(a+b);lr+=a*a+b*b;
    }
    for(unsigned i=0;i<frames;i++){
        float a=input[2*i],b=input[2*i+1];
        buf[i+DU_TAPS]=mid<.25*lr?a:.5f*(a+b);
    }
    for(unsigned i=0;i<DU_PCM;i++){
        unsigned pos=DU_TAPS+i*frames/DU_PCM;
        double v=0;
        for(unsigned j=0;j<DU_TAPS;j++)v+=d->weights[i][j]*buf[pos-j];
        pcm[i]=(int16_t)lround(fmax(-1.,fmin(v,1.))*32767.);
    }
    memcpy(d->tail,buf+frames,sizeof d->tail);
}

static int du_seal_audio(unsigned char *data,const int16_t *pcm){
    unsigned char *nonce=data+16,*body=data+28,*tag=data+28+DU_PCM*2;
#ifdef _WIN32
    BCRYPT_ALG_HANDLE alg=NULL;
    BCRYPT_KEY_HANDLE key=NULL;
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO auth;
    memset(&auth,0,sizeof auth);
    auth.cbSize=sizeof auth;auth.dwInfoVersion=1;
    auth.pbNonce=nonce;auth.cbNonce=12;
    auth.pbAuthData=data;auth.cbAuthData=16;
    auth.pbTag=tag;auth.cbTag=16;
    ULONG written=0;
    int ok=BCryptGenRandom(NULL,nonce,12,BCRYPT_USE_SYSTEM_PREFERRED_RNG)==0 &&
        BCryptOpenAlgorithmProvider(&alg,BCRYPT_AES_ALGORITHM,NULL,0)==0 &&
        BCryptSetProperty(alg,BCRYPT_CHAINING_MODE,(PUCHAR)BCRYPT_CHAIN_MODE_GCM,
                          sizeof(BCRYPT_CHAIN_MODE_GCM),0)==0 &&
        BCryptGenerateSymmetricKey(alg,&key,NULL,0,duet.audio_key,32,0)==0 &&
        BCryptEncrypt(key,(PUCHAR)pcm,DU_PCM*2,&auth,NULL,0,body,DU_PCM*2,&written,0)==0 &&
        written==DU_PCM*2;
    if(key)BCryptDestroyKey(key);
    if(alg)BCryptCloseAlgorithmProvider(alg,0);
    return ok;
#elif defined(DU_OPENSSL)
    EVP_CIPHER_CTX *ctx=EVP_CIPHER_CTX_new();
    int n=0;
    int ok=ctx && RAND_bytes(nonce,12)==1 &&
        EVP_EncryptInit_ex(ctx,EVP_aes_256_gcm(),NULL,duet.audio_key,nonce)==1 &&
        EVP_EncryptUpdate(ctx,NULL,&n,data,16)==1 &&
        EVP_EncryptUpdate(ctx,body,&n,(const unsigned char *)pcm,DU_PCM*2)==1 && n==DU_PCM*2 &&
        EVP_EncryptFinal_ex(ctx,tag,&n)==1 && n==0 &&
        EVP_CIPHER_CTX_ctrl(ctx,EVP_CTRL_GCM_GET_TAG,16,tag)==1;
    EVP_CIPHER_CTX_free(ctx);
    return ok;
#else
    (void)nonce;(void)body;(void)tag;(void)pcm;return 0;
#endif
}

static int du_audio_packet(unsigned char *data,DuConverter *converter,const float *samples,
                           unsigned rate,unsigned session,unsigned seq,unsigned frame){
    int16_t pcm[DU_PCM];
    uint32_t header[]={SDL_SwapLE32(session),SDL_SwapLE32(seq),SDL_SwapLE32(frame)};
    memcpy(data,"A3LE",4);
    memcpy(data+4,header,sizeof header);
    du_mono(converter,samples,rate,pcm);
#if SDL_BYTEORDER == SDL_BIG_ENDIAN
    for(unsigned i=0;i<DU_PCM;i++)pcm[i]=(int16_t)SDL_Swap16((uint16_t)pcm[i]);
#endif
    return du_seal_audio(data,pcm);
}
