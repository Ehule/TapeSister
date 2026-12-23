/* DUET4 automatic setup on a trusted, private point-to-point network.
 * Only the worker owns this state. The connected UDP socket restricts the
 * peer. The return cookie checks reachability before Tessa wraps the keys.
 * This does not authenticate first contact against an active LAN attacker. */
#if defined(_WIN32) || defined(DU_OPENSSL)
#ifndef _WIN32
#include <openssl/rsa.h>
#include <openssl/bn.h>
#include <openssl/opensslv.h>
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
#include <openssl/core_names.h>
#endif
#endif
typedef struct {
#ifdef _WIN32
    BCRYPT_KEY_HANDLE private_key;
    BCRYPT_ALG_HANDLE provider;
#else
    EVP_PKEY *private_key;
#endif
    unsigned char request[4+16+256+32],ping[20];
    Uint32 sent,alive;
    int ready,pending;
} DuPair;

static void du_pair_free(DuPair *p){
#ifdef _WIN32
    if(p->private_key)BCryptDestroyKey(p->private_key);
    if(p->provider)BCryptCloseAlgorithmProvider(p->provider,0);
#else
    EVP_PKEY_free(p->private_key);
#endif
    memset(p,0,sizeof *p);
}
static int du_random(unsigned char *buf,int n){
#ifdef _WIN32
    return BCryptGenRandom(NULL,buf,(ULONG)n,BCRYPT_USE_SYSTEM_PREFERRED_RNG)==0;
#else
    return RAND_bytes(buf,n)==1;
#endif
}
static int du_pair_init(DuPair *p){
    unsigned char *modulus=p->request+20;
#ifdef _WIN32
    struct { BCRYPT_RSAKEY_BLOB header; unsigned char data[3+256]; } blob;
    ULONG len=0;
    if(BCryptOpenAlgorithmProvider(&p->provider,BCRYPT_RSA_ALGORITHM,NULL,0)!=0 ||
       BCryptGenerateKeyPair(p->provider,&p->private_key,2048,0)!=0 ||
       BCryptFinalizeKeyPair(p->private_key,0)!=0 ||
       BCryptExportKey(p->private_key,NULL,BCRYPT_RSAPUBLIC_BLOB,(PUCHAR)&blob,sizeof blob,&len,0)!=0 ||
       len!=sizeof(blob.header)+259 || blob.header.cbPublicExp!=3 ||
       blob.header.cbModulus!=256 || memcmp(blob.data,"\1\0\1",3))return 0;
    memcpy(modulus,blob.data+3,256);
#else
    EVP_PKEY_CTX *ctx=EVP_PKEY_CTX_new_id(EVP_PKEY_RSA,NULL);
    int ok=ctx && EVP_PKEY_keygen_init(ctx)>0 &&
        EVP_PKEY_CTX_set_rsa_keygen_bits(ctx,2048)>0 && EVP_PKEY_keygen(ctx,&p->private_key)>0;
    EVP_PKEY_CTX_free(ctx);
    if(!ok)return 0;
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
    BIGNUM *n=NULL;
    ok=EVP_PKEY_get_bn_param(p->private_key,OSSL_PKEY_PARAM_RSA_N,&n)>0 && BN_bn2binpad(n,modulus,256)==256;
    BN_free(n);
    if(!ok)return 0;
#else
    const RSA *rsa=EVP_PKEY_get0_RSA(p->private_key);
    if(!rsa || BN_bn2binpad(RSA_get0_n(rsa),modulus,256)!=256)return 0;
#endif
#endif
    p->sent=SDL_GetTicks()-1000;
    return 1;
}
static int du_unwrap(DuPair *p,unsigned char *data,unsigned char *out){
#ifdef _WIN32
    BCRYPT_OAEP_PADDING_INFO pad={BCRYPT_SHA256_ALGORITHM,NULL,0};
    ULONG n=0;
    return BCryptDecrypt(p->private_key,data,256,&pad,NULL,0,out,256,&n,BCRYPT_PAD_OAEP)==0 &&
           (n==48 || n==80)?(int)n:0;
#else
    EVP_PKEY_CTX *ctx=EVP_PKEY_CTX_new(p->private_key,NULL);
    size_t n=256;
    int ok=ctx && EVP_PKEY_decrypt_init(ctx)>0 &&
        EVP_PKEY_CTX_set_rsa_padding(ctx,RSA_PKCS1_OAEP_PADDING)>0 &&
        EVP_PKEY_CTX_set_rsa_oaep_md(ctx,EVP_sha256())>0 &&
        EVP_PKEY_CTX_set_rsa_mgf1_md(ctx,EVP_sha256())>0 &&
        EVP_PKEY_decrypt(ctx,out,&n,data,256)>0;
    EVP_PKEY_CTX_free(ctx);
    return ok && (n==48 || n==80)?(int)n:0;
#endif
}
static void du_pair_tick(DuPair *p,DuSocket sock,Uint32 now){
    if(p->ready && now-p->alive>=1600 && !atomic_load(&duet.online)){
        p->ready=0;
        atomic_store(&duet.linked,0);
        atomic_store(&duet.supports_audio,0);
        du_disarm();
    }
    if(now-p->sent<(p->ready?400u:1000u))return;
    p->sent=now;
    if(!p->ready){
        memcpy(p->request,"D4HI",4);
        p->pending=du_random(p->request+4,16);
        if(p->pending)(void)send(sock,(char *)p->request,276,0);
    }else{
        unsigned char b[52];
        memcpy(p->ping,"D4PI",4);
        if(!du_random(p->ping+4,16))return;
        memcpy(b,p->ping,20);
        if(du_mac(b,20,b+20))(void)send(sock,(char *)b,sizeof b,0);
    }
}
static void du_pair_recv(DuPair *p,DuSocket sock,char *b,int len){
    if(p->ready){
        if(len==52 && !memcmp(b,"D4PO",4) && !memcmp(b+4,p->ping+4,16) && du_valid(b,len)){
            p->alive=SDL_GetTicks();
            atomic_store(&duet.linked,1);
        }
        return;
    }
    if(!p->pending)return;
    if(len==52 && !memcmp(b,"D4CH",4) && !memcmp(b+4,p->request+4,16)){
        memcpy(p->request,"D4OK",4);
        memcpy(p->request+276,b+20,32);
        (void)send(sock,(char *)p->request,sizeof p->request,0);
    }else if(len==260 && !memcmp(b,"D4KY",4)){
        unsigned char clear[256];
        int n=du_unwrap(p,(unsigned char *)b+4,clear);
        if(!n || memcmp(clear,p->request+4,16))return;
        du_disarm();
        memcpy(duet.key,clear+16,32);
        memset(duet.audio_key,0,32);
        if(n==80)memcpy(duet.audio_key,clear+48,32);
        atomic_store(&duet.supports_audio,n==80);
        p->pending=0;p->ready=1;
        p->alive=SDL_GetTicks();p->sent=p->alive-400;
    }
}
#endif
