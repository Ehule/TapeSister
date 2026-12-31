#ifdef NDEBUG
#undef NDEBUG
#endif
#include "tapesister/matrix_effects.h"
#include "tapesister/fx_rack.h"
#include "tapesister/matrix_modulation.h"
#include <assert.h>
#include <string.h>
#include <stdlib.h>

static TsMatrixControls matrix,copy;
static TsMatrixEffects fx;
static const TsStereoFrame zero={0};
static float power(TsStereoFrame f)
{
    assert(isfinite(f.l) && isfinite(f.r) && fabsf(f.l)<=2 && fabsf(f.r)<=2);
    return f.l*f.l+f.r*f.r;
}
static void bank_test(void)
{
    assert(!ts_orbit_preset(0) && !ts_orbit_preset(101));
    unsigned seen=0;
    for(unsigned i=1;i<=100;i++){
        const TsOrbitPreset *r=ts_orbit_preset(i);
        unsigned a=r->algorithm;seen|=1u<<a;
        assert(*r->name && a<TS_ORB_COUNT && (i>12 || a+1==i));
        TsOrbitControls p;float mix;
        assert(ts_orbit_load(&p,&mix,i) && ts_orbit_valid(&p));
        for(unsigned j=0;j<ts_orbit_count(a);j++){
            float u=ts_orbit_units(a,j,j?p.a[j-1]:mix);
            if(fabsf(u-r->value[j])>.005f)fprintf(stderr,"preset %u field %u %f != %f\n",i,j,u,r->value[j]);
            assert(fabsf(u-r->value[j])<.005f);
        }
        TsOrbit *o=ts_orbit_new(12000);assert(o);
        if(i==85){assert(mix==0 && p.b[0]>0);p.morph=1;}
        ts_orbit_set(o,&p);
        double energy=0,stereo=0;
        for(int j=0;j<30000;j++){
            TsStereoFrame in=j<8000?(TsStereoFrame){.35f*sinf(.194f*j),.27f*cosf(.241f*j)}:zero;
            TsStereoFrame out=ts_orbit_process(o,in);
            energy+=power(out);stereo+=fabsf(out.l-out.r);
        }
        if(energy<1e-8 || stereo<1e-6)fprintf(stderr,"silent preset %u\n",i);
        assert(energy>1e-8 && stereo>1e-6);
        ts_orbit_free(o);
    }
    assert(seen==(1u<<TS_ORB_COUNT)-1);
    assert(!strcmp(ts_orbit_preset(71)->name,"Splitter Verb"));
    assert(ts_orbit_preset(71)->value[7]==10.4f && ts_orbit_preset(71)->value[3]==143);
    assert(ts_orbit_preset(97)->value[6]==-2410 && ts_orbit_preset(97)->value[7]==-2410);
    assert(ts_orbit_preset(95)->hold==TS_ORB_INFINITE);
}
static void switching(void)
{
    TsOrbit *o=ts_orbit_new(48000);assert(o);
    TsOrbitControls p;float mix;
    size_t bytes=ts_orbit_bytes(o);
    for(int n=0;n<160;n++){
        assert(ts_orbit_load(&p,&mix,1+n%100));
        p.sync=1;p.stereo=1;p.morph=n*.006f;
        ts_orbit_set(o,&p);ts_orbit_clock(o,n%2?.75:.25);
        for(int j=0;j<4096;j++){
            if(j==1500){p.morph=1;p.hold=n%3;ts_orbit_set(o,&p);}
            power(ts_orbit_process(o,(TsStereoFrame){j?32:NAN,j?-32:INFINITY}));
        }
    }
    assert(bytes==ts_orbit_bytes(o));
    /* Wrapping back to a previously loud engine cannot expose stale audio. */
    for(int i=1;i<=2;i++){
        ts_orbit_load(&p,&mix,i);ts_orbit_set(o,&p);
        for(int j=0;j<30000;j++)if(power(ts_orbit_process(o,zero))>0)assert(j<3000);
    }
    ts_orbit_free(o);
}
static void freeze_test(void)
{
    TsOrbit *x=ts_orbit_new(12000),*y=ts_orbit_new(12000);
    TsOrbitControls p;float mix;
    ts_orbit_load(&p,&mix,8);
    ts_orbit_set(x,&p);ts_orbit_set(y,&p);
    double tail=0;
    for(int i=0;i<48000;i++){
        if(i==6000){p.hold=TS_ORB_FREEZE;ts_orbit_set(x,&p);ts_orbit_set(y,&p);}
        TsStereoFrame hit={.5f,-.23f};
        TsStereoFrame a=ts_orbit_process(x,i==0 || i>=6000?hit:zero);
        TsStereoFrame b=ts_orbit_process(y,i==0?hit:zero);
        assert(a.l==b.l && a.r==b.r);
        if(i>=36000)tail+=power(a);
    }
    assert(tail>.0001);ts_orbit_free(x);ts_orbit_free(y);
}
static void splitter_pulse(void)
{
    /* Compare with an identical unmodulated tail to measure the envelope,
       independent of the texture or the level of individual reflections. */
    TsOrbit *pulse=ts_orbit_new(12000),*flat=ts_orbit_new(12000);
    TsOrbitControls p;float mix;ts_orbit_load(&p,&mix,71);
    ts_orbit_set(pulse,&p);p.a[7]=0;ts_orbit_set(flat,&p);
    int peaks=0,up=0;
    for(int i=0;i<72000;i++){
        TsStereoFrame in={.17f*sinf(.12f*i),.19f*cosf(.21f*i)};
        float a=power(ts_orbit_process(pulse,in)),b=power(ts_orbit_process(flat,in));
        if(i<12000 || b<1.e-8f)continue;
        if(a>.8f*b && !up){peaks++;up=1;}
        if(a<.1f*b)up=0;
    }
    assert(peaks==52); /* 10.4 Hz for five seconds */
    ts_orbit_free(pulse);ts_orbit_free(flat);
}
static void shimmer_delay(void)
{
    TsOrbit *down=ts_orbit_new(12000),*flat=ts_orbit_new(12000);
    TsOrbitControls p;float mix;ts_orbit_load(&p,&mix,97);
    ts_orbit_set(down,&p);p.a[5]=p.a[6]=.5f;ts_orbit_set(flat,&p);
    double diff=0;
    for(int i=0;i<30000;i++){
        TsStereoFrame in={.17f*sinf(.112f*i),.13f*cosf(.091f*i)};
        TsStereoFrame a=ts_orbit_process(down,in),b=ts_orbit_process(flat,in);
        if(i<12000)assert(a.l==b.l && a.r==b.r);
        diff+=fabsf(a.l-b.l)+fabsf(a.r-b.r);
    }
    assert(diff>1);ts_orbit_free(down);ts_orbit_free(flat);
}
static int onset(float quarter)
{
    TsOrbit *x=ts_orbit_new(12000);TsOrbitControls p;float mix;
    ts_orbit_load(&p,&mix,9);p.a[7]=0;p.sync=1;ts_orbit_set(x,&p);ts_orbit_clock(x,quarter);
    int i=0;
    for(;i<20000;i++)if(power(ts_orbit_process(x,i?zero:(TsStereoFrame){1,0}))>1e-10f)break;
    ts_orbit_free(x);return i;
}
static void roundtrip(int slot)
{
    FILE *f=tmpfile();assert(f && ts_matrix_write(f,&matrix));rewind(f);
    ts_matrix_default(&copy);char line[16384];int seen=0;
    while(fgets(line,sizeof line,f)){
        char *v=strchr(line,'=');assert(v);*v++=0;v[strcspn(v,"\r\n")]=0;
        if(strstr(line,"Orbit")){
            seen++;assert(!ts_matrix_valid(&copy));
            assert(ts_matrix_read(&copy,line,"1,71,0,0,0,nan")==-1);
        }
        assert(ts_matrix_read(&copy,line,v)==1);
    }
    assert(seen==1 && !ferror(f) && ts_matrix_valid(&copy));fclose(f);
    const TsMatrixEffectControls *a=ts_matrix_effect_at(&matrix,slot),*b=ts_matrix_effect_at(&copy,slot);
    assert(a && b && fabsf(a->mix-b->mix)<1e-5 && !memcmp(&a->orbit,&b->orbit,sizeof a->orbit));
}
static void integration(int slot)
{
    ts_matrix_default(&matrix);matrix.enabled=1;
    for(int i=0;i<slot;i++)assert(ts_matrix_effect_add(&matrix,TS_MATRIX_FX_COMPRESSOR)==i);
    assert(ts_matrix_effect_add(&matrix,TS_MATRIX_FX_ORBIT)==slot);
    TsMatrixEffectControls c=*ts_matrix_effect_at(&matrix,slot);
    assert(c.orbit.preset==71);
    assert(!ts_mod_field_available(&c,0,TS_MOD_ORBIT+10));
    ts_orbit_load(&c.orbit,&c.mix,5);
    c.orbit.b[4]=.4216f;c.orbit.hold=TS_ORB_FREEZE_A;c.orbit.sync=1;
    for(unsigned f=TS_MOD_ORBIT;f<=TS_MOD_ORBIT_MORPH;f++){
        TsModMap m={.type=c.type,.target=c.id,.field=f};
        assert(ts_mod_bind(&c,&m) && ts_mod_apply(&c,&m,.31f));
        assert(ts_mod_parameter_normalized(&c,&m)==.31f);
    }
    assert(ts_fx_set(&matrix,slot,&c));roundtrip(slot);
    if(!slot){
        ts_orbit_load(&c.orbit,&c.mix,71);c.mix=1;
        assert(ts_fx_set(&matrix,slot,&c));
        ts_matrix_effects_init(&fx);assert(ts_matrix_effects_restore(&fx,&matrix,48000));
        double total=0;
        for(int i=0;i<26000;i++){
            float v=power(ts_matrix_effects_process(&fx,0,i?zero:(TsStereoFrame){.8f,0},zero,1));
            if(i<6864)assert(v==0);
            total+=v;
        }
        assert(total>1e-5);
        ts_matrix_effects_free(&fx);
    }
}
int main(void)
{
    bank_test();switching();freeze_test();splitter_pulse();shimmer_delay();
    assert(abs(onset(.5f)-onset(.25f)-3000)<2);
    integration(0);integration(TS_MATRIX_EFFECT_CAPACITY);
    return 0;
}
