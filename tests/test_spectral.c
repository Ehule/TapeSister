#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <math.h>
#include <string.h>
#include "tapesister/spectral.h"

static void masks(void)
{
    TsSpectralRecipe p=ts_spectral_default();
    assert(ts_spectral_valid(&p));
    assert(ts_spectral_mask(0,0)==0x4a9);
    assert(ts_spectral_mask(9,1)==0xab5); /* A natural minor = C major */
    for(int k=0;k<12;k++)for(int j=0;j<TS_SP_SCALES;j++){
        p.root=k;p.scale=j;p.mask=ts_spectral_mask(k,j);
        assert(ts_spectral_valid(&p) && ts_spectral_anchor(&p)==k);
    }
    TsSpectral s={0};
    p.scale=TS_SP_CUSTOM;p.mask=0;
    assert(!ts_spectral_valid(&p));
    ts_spectral_configure(&s,&p,NULL);ts_spectral_run(&s,1);
    assert(!s.running);
    for(p.mask=1;p.mask<=4095;p.mask++){
        ts_spectral_configure(&s,&p,NULL);
        if(!s.running)ts_spectral_run(&s,1);
        s.wait[1]=0;
        float l,r;ts_spectral_sample(&s,48000,&l,&r);
        int active=0;
        for(int i=0;i<TS_SP_VOICES;i++)if(s.voice[i].held){
            active++;assert(p.mask&(1u<<(s.voice[i].note%12)));
        }
        assert(active==3);
        for(int x=0;x<48;x++)assert(!!s.grid[x]==!!(p.mask&(1u<<(x/4))));
    }
}

static void blending(void)
{
    const int full[]={192,208,48,96,64,192,128};
    for(int i=0;i<TS_SP_BLENDS;i++){
        assert(ts_spectral_blend(i,64,192,0)==64);
        assert(ts_spectral_blend(i,64,192,100)==full[i]);
        assert(ts_spectral_blend(i,64,192,50)==(64+full[i])/2);
    }
    assert(ts_spectral_blend(TS_SP_OVERLAY,192,64,100)==161);
}

static int different(TsSpectralRecipe p,TsSpectralRecipe q,const uint8_t *a,const uint8_t *b)
{
    TsSpectral x={0},y={0};
    ts_spectral_configure(&x,&p,a);ts_spectral_run(&x,1);
    ts_spectral_configure(&y,&q,b);ts_spectral_run(&y,1);
    int changed=0;
    for(int i=0;i<48000;i++){
        float l,r,u,v;
        if(i%137==0)ts_spectral_configure(&y,&q,b);
        ts_spectral_sample(&x,48000,&l,&r);ts_spectral_sample(&y,48000,&u,&v);
        if(l!=u || r!=v)changed++;
    }
    return changed;
}
int main(void)
{
    masks();blending();
    TsSpectralRecipe p=ts_spectral_default();
    uint8_t black[TS_SP_N]={0},white[TS_SP_N],excluded[TS_SP_N];
    memset(white,255,sizeof white);
    for(int i=0;i<TS_SP_N;i++)excluded[i]=(p.mask&(1u<<((i%48)/4)))?0:255;
    assert(!different(p,p,black,excluded));
    assert(!different(p,p,white,white));
    assert(different(p,p,white,black)>40000);
    p.mix=0;
    assert(!different(p,p,black,white));
    TsSpectralRecipe q=p;q.seed++;
    assert(different(p,q,white,white)>40000);
    p.seconds=3;p.mix=100;p.blend=TS_SP_NORMAL;
    TsSpectral s={0};float l,r;
    ts_spectral_configure(&s,&p,black);ts_spectral_run(&s,1);
    for(int i=0;i<10*8000;i++){
        ts_spectral_sample(&s,8000,&l,&r);
        assert(!l && !r);
    }
    assert(s.cycles>=2); /* black cannot stall automatic recall */
    p.fm=TS_SP_FREE;p.volume=100;
    ts_spectral_configure(&s,&p,white);
    for(int i=0;i<10*8000;i++){
        ts_spectral_sample(&s,8000,&l,&r);
        assert(isfinite(l) && fabsf(l)<1 && isfinite(r) && fabsf(r)<1);
    }
    assert(s.rms>0 && s.brightness>0);
    ts_spectral_run(&s,0);
    for(int i=0;i<8000;i++)ts_spectral_sample(&s,8000,&l,&r);
    assert(!l && !r && !s.release);
    return 0;
}
