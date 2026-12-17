#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <math.h>
#include <string.h>
#include "tapesister/spectral.h"
#include "tapesister/recall_osc.h"
#include "tapesister/matrix_effects.h"

static void masks(void)
{
    TsSpectralRecipe p=ts_spectral_default();p.drone=0;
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
        for(int x=0;x<48;x++)assert(!!s.field.grid[x]==!!(p.mask&(1u<<(x/4))));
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
static void drone_and_details(void)
{
    static TsSpectralPhoto raw,view;
    static TsSpectralMixer mix;
    TsSpectralRecipe p=ts_spectral_default();
    p.mask=0x20d;p.root=2;p.scale=TS_SP_CUSTOM;p.seconds=3;
    assert(p.drone);
    raw.width=384;raw.height=216;
    for(int i=0;i<TS_SP_PIXELS;i++)
        raw.rgb[i]=(i%384<32 && i%2)?0xffff8040u:0xff204060u;
    TsSpectralField field={0};
    for(int d=0;d<TS_SP_DETAIL;d++){
        p.detail=d;ts_spectral_prepare(&field,&p,&raw,&view);
        assert(view.width==(12<<d) && view.height==field.rows);
        /* C# is not in the chord. Its image remains in the view and the
           filter map, but not in the played grid. */
        assert(view.rgb[view.width/12]==0xff204060u && field.photo[4]>0);
        assert(field.fine[4]==0 && field.grid[4]==0);
        if(!d)assert(view.rgb[0]==0xff8f6050u);
        if(d==5)assert(view.rgb[1]==0xffff8040u);
    }
    ts_spectral_attach(&mix.pad[0],&p,&field);
    p.seed++;ts_spectral_configure(&mix.pad[1],&p,NULL);
    ts_spectral_play(&mix,1);
    float l,r;
    for(int j=0;j<96000;j++){
        if(j==16000)ts_spectral_play(&mix,3);
        if(j==32000)ts_spectral_play(&mix,1);
        ts_spectral_mix(&mix,8000,&l,&r);
        assert(isfinite(l) && isfinite(r));
        for(int k=0;k<12;k++){
            TsSpectralVoice *v=&mix.pad[0].voice[k];
            assert(v->held==((p.mask>>k)&1));
            if(v->held)assert(v->note%12==k && v->target>0);
        }
    }
    assert(mix.pad[0].cycles>=2 && mix.sounding==1);
    ts_spectral_play(&mix,0);
    for(int j=0;j<4000;j++)ts_spectral_mix(&mix,8000,&l,&r);
    assert(!mix.sounding && !l && !r);
}

static void thumbnail(void)
{
    static TsRecallPreview state;
    static TsSpectralPhoto photo;
    uint8_t data[1152];
    for(int i=0;i<1152;i+=2){data[i]=0xf8;data[i+1]=0;}
    assert(!ts_recall_preview_part(&state,1,145,data,&photo));
    assert(!ts_recall_preview_part(&state,1,3,data,&photo));
    assert(!ts_recall_preview_part(&state,1,3,data,&photo) && state.count==1);
    for(int i=143;i>0;i--)assert(!ts_recall_preview_part(&state,2,i,data,&photo));
    assert(!ts_recall_preview_part(&state,1,0,data,&photo) && !photo.width);
    assert(ts_recall_preview_part(&state,2,0,data,&photo));
    assert(photo.width==384 && photo.height==216 && photo.rgb[0]==0xffff0000u && photo.rgb[82943]==0xffff0000u);
}

static double measured(int key,unsigned mask,float hz,int light)
{
    static TsMatrixControls controls;
    static TsMatrixEffects fx;
    ts_matrix_default(&controls);controls.enabled=1;
    int slot=ts_matrix_effect_add(&controls,TS_MATRIX_FX_SPECTRAL);
    assert(slot>=0);
    controls.effect[slot].b=0;controls.effect[slot].c=(float)key;
    ts_matrix_effects_init(&fx);
    assert(ts_matrix_effects_restore(&fx,&controls,48000));
    fx.photo_mask=mask;
    for(int k=0;k<48;k++)fx.photo_row[k]=light==2?k<24:light;
    double power=0;
    for(int i=0;i<24000;i++){
        float x=.1f*sinf(6.28318531f*hz*i/48000);
        TsStereoFrame y=ts_matrix_effects_process(&fx,slot,(TsStereoFrame){x,0},(TsStereoFrame){0,0},1);
        assert(isfinite(y.l) && !y.r);
        if(i>=12000)power+=y.l*y.l;
    }
    ts_matrix_effects_free(&fx);
    return power;
}
static void filtering(void)
{
    double dry=measured(0,0,440,0);
    assert(dry>59 && dry<61);
    assert(measured(0,1,440,1)>.99*dry);
    assert(measured(0,1,440,0)<.0001*dry);
    assert(measured(0,1,90,2)>10*measured(0,1,5000,2));
    assert(measured(1,1u<<9,440,1)>8*measured(1,1,440,1));
    assert(!measured(1,4095,0,1));
}

int main(void)
{
    masks();blending();drone_and_details();thumbnail();filtering();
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
