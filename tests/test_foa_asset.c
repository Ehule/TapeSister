#include "tapesister/foa_asset.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
int main(void)
{
    float frames[]={.70710678f,.25f,-.5f,1.25f,-.0f,.125f,-1.5f,.875f};
    TsNativeAudio a={frames,2,96000,4,0,TS_NATIVE_FUMA},b={0},c={0};
    CHECK(ts_foa_asset_bytes(&a)==sizeof(frames));CHECK(ts_foa_asset_clone(&b,&a));
    CHECK(ts_foa_asset_equal(&a,&b)&&b.data!=frames&&ts_foa_asset_hash(&a)==ts_foa_asset_hash(&b));
    FILE *f=tmpfile();CHECK(f);CHECK(ts_foa_asset_write(f,&a));CHECK(ftell(f)==20+(long)sizeof(frames));rewind(f);
    CHECK(ts_foa_asset_read(f,sizeof(frames),&c));CHECK(ts_foa_asset_equal(&a,&c));CHECK(ts_foa_asset_hash(&a)==ts_foa_asset_hash(&c));
    float *saved=c.data;rewind(f);CHECK(!ts_foa_asset_read(f,31,&c)&&c.data==saved);
    CHECK(!fseek(f,0,SEEK_END));CHECK(fputc(0,f)!=EOF);rewind(f);CHECK(!ts_foa_asset_read(f,1024,&c)&&c.data==saved);fclose(f);
    f=tmpfile();CHECK(f);CHECK(fputs("TSFOA1\r\n",f)>=0);rewind(f);CHECK(!ts_foa_asset_read(f,1024,&c)&&c.data==saved);fclose(f);
    a.layout=TS_NATIVE_AMBIX;CHECK(!ts_foa_asset_equal(&a,&b));CHECK(ts_foa_asset_hash(&a)!=ts_foa_asset_hash(&b));
    f=tmpfile();CHECK(f);CHECK(ts_foa_asset_write(f,&a));rewind(f);CHECK(ts_foa_asset_read(f,1024,&c));CHECK(c.layout==TS_NATIVE_AMBIX&&ts_foa_asset_equal(&a,&c));fclose(f);
    b.data[3]=NAN;CHECK(!ts_foa_asset_clone(&c,&b));f=tmpfile();CHECK(f);CHECK(!ts_foa_asset_write(f,&b));fclose(f);
    a.channels=2;CHECK(!ts_foa_asset_bytes(&a));free(b.data);free(c.data);
    puts("FOA asset: full-channel clone, persistent roundtrip, format identity, limits and malformed input PASS");return 0;
}
