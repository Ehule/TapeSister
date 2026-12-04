#include "tapesister/foa_asset.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static int valid_float(void)
{return sizeof(float)==4 && FLT_RADIX==2 && FLT_MANT_DIG==24 && FLT_MAX_EXP==128;}
static size_t dimensions(const TsNativeAudio *a)
{
    if(!a || !valid_float() || a->channels!=4 || a->speaker_mask ||
       (a->layout!=TS_NATIVE_FUMA && a->layout!=TS_NATIVE_AMBIX) ||
       a->frames<2 || a->frames>100000000 || a->rate<1000 || a->rate>768000 ||
       a->frames>TS_FOA_ASSET_LIMIT/16) return 0;
    return a->frames*16;
}
size_t ts_foa_asset_bytes(const TsNativeAudio *a)
{return a && a->data?dimensions(a):0;}
static uint32_t bits(float v){uint32_t n;memcpy(&n,&v,4);return n;}
static void put(unsigned char *p,uint32_t v){for(unsigned k=0;k<4;++k)p[k]=(unsigned char)(v>>(k*8));}
static uint32_t get(const unsigned char *p){uint32_t v=0;for(unsigned k=0;k<4;++k)v|=(uint32_t)p[k]<<(k*8);return v;}
static int finite_audio(const TsNativeAudio *a,size_t n)
{for(size_t i=0;i<n/4;++i)if(!isfinite(a->data[i]))return 0;return 1;}
int ts_foa_asset_clone(TsNativeAudio *out,const TsNativeAudio *a)
{
    size_t n=ts_foa_asset_bytes(a);
    if(!out || !n || !finite_audio(a,n))return 0;
    if(out==a)return 1;
    TsNativeAudio next=*a;next.data=malloc(n);if(!next.data)return 0;
    memcpy(next.data,a->data,n);free(out->data);*out=next;return 1;
}
int ts_foa_asset_equal(const TsNativeAudio *a,const TsNativeAudio *b)
{
    if(!a || !b)return 0;
    if(!a->data || !b->data)return !a->data && !b->data;
    size_t n=ts_foa_asset_bytes(a);
    return n && n==ts_foa_asset_bytes(b) && a->layout==b->layout && a->rate==b->rate && !memcmp(a->data,b->data,n);
}
static uint64_t hash_word(uint64_t h,uint32_t v)
{for(unsigned k=0;k<4;++k){h^=(v>>(8*k))&255u;h*=UINT64_C(1099511628211);}return h;}
uint64_t ts_foa_asset_hash(const TsNativeAudio *a)
{
    size_t n=ts_foa_asset_bytes(a);if(!n)return 0;
    uint64_t h=UINT64_C(1469598103934665603);
    h=hash_word(h,(uint32_t)a->layout);h=hash_word(h,a->rate);h=hash_word(h,(uint32_t)a->frames);
    for(size_t i=0;i<n/4;++i)h=hash_word(h,bits(a->data[i]));
    return h;
}
int ts_foa_asset_write(FILE *f,const TsNativeAudio *a)
{
    size_t n=ts_foa_asset_bytes(a);unsigned char header[20],block[4096];
    if(!f || !n || !finite_audio(a,n))return 0;
    memcpy(header,"TSFOA1\r\n",8);put(header+8,(uint32_t)a->layout);put(header+12,a->rate);put(header+16,(uint32_t)a->frames);
    if(fwrite(header,1,sizeof(header),f)!=sizeof(header))return 0;
    for(size_t i=0;i<n/4;){size_t k=n/4-i;if(k>sizeof(block)/4)k=sizeof(block)/4;
        for(size_t j=0;j<k;++j)put(block+j*4,bits(a->data[i+j]));
        if(fwrite(block,4,k,f)!=k)return 0;
        i+=k;
    }
    return !ferror(f);
}
int ts_foa_asset_read(FILE *f,size_t limit,TsNativeAudio *out)
{
    unsigned char header[20],block[4096];TsNativeAudio next={0};
    if(!f || !out || fread(header,1,sizeof(header),f)!=sizeof(header) || memcmp(header,"TSFOA1\r\n",8))return 0;
    uint32_t layout=get(header+8);
    if(layout!=TS_NATIVE_FUMA && layout!=TS_NATIVE_AMBIX)return 0;
    next.layout=(TsNativeLayout)layout;next.rate=get(header+12);next.frames=get(header+16);next.channels=4;
    size_t n=dimensions(&next);if(!n || n>limit)return 0;
    next.data=malloc(n);if(!next.data)return 0;
    for(size_t i=0;i<n/4;){size_t k=n/4-i;if(k>sizeof(block)/4)k=sizeof(block)/4;
        if(fread(block,4,k,f)!=k)goto fail;
        for(size_t j=0;j<k;++j){uint32_t u=get(block+j*4);memcpy(next.data+i+j,&u,4);if(!isfinite(next.data[i+j]))goto fail;}
        i+=k;
    }
    if(fgetc(f)!=EOF || ferror(f))goto fail;
    free(out->data);*out=next;return 1;
fail:
    free(next.data);return 0;
}
