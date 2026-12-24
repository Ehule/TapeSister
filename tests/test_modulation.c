#ifdef NDEBUG
#undef NDEBUG
#endif
#include "tapesister/matrix_effects.h"
#include "tapesister/matrix_modulation.h"
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static TsMatrixControls c,loaded;
static TsMatrixEffects fx,span;
/* Linker wrappers observe this flag across calls the compiler treats as
   builtins. Keep the stores around non-realtime cleanup observable. */
static volatile int realtime;
#ifdef TS_MOD_TEST_ALLOCATIONS
void *__real_malloc(size_t);void *__real_calloc(size_t,size_t);void *__real_realloc(void *,size_t);void __real_free(void *);
void *__wrap_malloc(size_t n){assert(!realtime);return __real_malloc(n);}
void *__wrap_calloc(size_t n,size_t s){assert(!realtime);return __real_calloc(n,s);}
void *__wrap_realloc(void *p,size_t n){assert(!realtime);return __real_realloc(p,n);}
void __wrap_free(void *p){assert(!realtime);__real_free(p);}
#endif
static void near(double a,double b,double e){if(fabs(a-b)>e)fprintf(stderr,"%.12g != %.12g (%.3g)\n",a,b,e);assert(fabs(a-b)<=e);}
static void curves(void)
{
    TsModControls a,b;ts_mod_default(&a);assert(ts_mod_valid(&a));b=a;
    ts_mod_shape(&a.lane[0],2,8);ts_mod_shape(&b.lane[0],2,8);
    assert(!memcmp(&a,&b,sizeof(a)));ts_mod_shape(&b.lane[0],2,8);assert(memcmp(&a,&b,sizeof(a)));
    TsModLane square=a.lane[0];ts_mod_shape(&square,3,8);
    near(ts_mod_value(&square,.25),1,0);near(ts_mod_value(&square,.75),0,0);near(ts_mod_value(&square,1),1,0);
    ts_mod_resize(&square,64);assert(square.count==64);
    near(ts_mod_value(&square,.25),1,0);near(ts_mod_value(&square,.75),0,0);
    ts_mod_resize(&square,5);assert(square.count==5);near(ts_mod_value(&square,.25),1,0);near(ts_mod_value(&square,.75),0,0);
    ts_mod_resize(&square,2);assert(square.count==2 && square.point[0].x==0 && square.point[1].x==1);
    ts_mod_resize(&square,5);near(ts_mod_value(&square,.25),1,0);near(ts_mod_value(&square,.75),0,0);
    TsModLane *l=&a.lane[0];assert(l->point[0].y==l->point[7].y);
    l->count=2;l->point[0]=(TsModPoint){0,0};l->point[1]=(TsModPoint){1,1};l->smooth=0;
    near(ts_mod_value(l,.25),.25,1e-7);l->smooth=1;near(ts_mod_value(l,.25),.15625,1e-7);
    for(int i=0;i<=1000;++i){float v=ts_mod_value(l,i/1000.);assert(v>=0 && v<=1);}
    TsModState s={0};l->seconds=2;ts_mod_advance(&s,&a,48000,48000,.5);near(s.phase[0],.5,1e-12);
    ts_mod_advance(&s,&a,48000,48000,.5);near(s.phase[0],0,1e-12);
    l->timing=TS_MOD_TEMPO;l->beats=4;ts_mod_advance(&s,&a,48000,48000,.25);near(s.phase[0],0,1e-12);
    l->mode=TS_MOD_ONESHOT;ts_mod_advance(&s,&a,96000,48000,.25);near(s.phase[0],1,1e-12);
    ++a.retrigger;ts_mod_advance(&s,&a,0,48000,.25);near(s.phase[0],0,1e-12);
    b=a;assert(ts_mod_read(&a,"Header","1,17,0")==-1 && !memcmp(&a,&b,sizeof(a)));
    assert(ts_mod_read(&a,"Header","1,1,0")==1 && !ts_mod_valid(&a));
    assert(ts_mod_read(&a,"End","1")==-1);assert(ts_mod_read(&a,"Lane0","1,0,0,2,nan,4,0,0")==-1);
}
static void setup(int board)
{
    ts_matrix_default(&c);c.enabled=1;
    assert(ts_matrix_effect_add(&c,TS_MATRIX_FX_MODULATOR)==0);
    assert(ts_matrix_effect_add(&c,board?TS_MATRIX_FX_PEDALBOARD:TS_SISTER_FX_TRANSIENT)==1);
    if(board){c.effect[1].board.slot[0].type=TS_SISTER_FX_TRANSIENT;c.effect[1].board.slot[0].enabled=1;}
    TsModControls *m=&c.effect[0].modulation;m->map_count=1;m->lane[0].seconds=.2f;
    m->map[0]=(TsModMap){.target=c.effect[1].id,.type=board?TS_SISTER_FX_TRANSIENT:TS_SISTER_FX_TRANSIENT,
        .child=board?c.effect[1].board.slot[0].id:0,.field=TS_MOD_GAIN,.enabled=1,.low=0,.high=1};
    assert(ts_matrix_valid(&c));
}
static void codec_and_identity(void)
{
    setup(1);TsModControls *m=&c.effect[0].modulation;
    m->lane[1].driver=TS_DRIVER_CONTRAST;m->lane[1].first_bin=10;m->lane[1].last_bin=20;
    float light[48]={0},previous=0;light[2]=1;light[11]=.75f;
    near(ts_mod_image(&m->lane[1],light,&previous),.75,1e-6);
    strcpy(m->surface.title[0],"BREATH");m->surface.stored=1;m->surface.excluded=4;
    m->surface.corner[0][0]=.8f;m->surface.x=.4f;m->surface.y=.7f;
    near(ts_mod_blend(&m->surface,.5f,.5f,0),.7f,1e-6);
    near(ts_mod_blend(&m->surface,0,0,0),.8f,1e-6);
    m->lane[0].driver=TS_DRIVER_KNOB;m->lane[0].read_id=7;m->lane[0].read_child=43;
    m->lane[0].read_field=TS_MOD_SUNVOX;m->lane[0].read_type=12;
    m->lane[0].read_patch=UINT64_C(0xef1234501a555666);m->lane[0].read_initial=32768;
    m->lane[3].response=1;m->lane[3].attack=.27f;m->lane[3].release=.82f;
    m->lane[3].band=3;m->lane[2].restart=TS_RESTART_CUE;
    ts_mod_shape(&m->lane[0],2,64);m->lane[1].mode=TS_MOD_ONESHOT;m->lane[1].timing=TS_MOD_TEMPO;m->lane[1].beats=7.5f;
    m->lane[2].unlinked=1;m->lane[2].frequency=.5f;ts_mod_shape(&m->lane[2],3,5);ts_mod_resize(&m->lane[2],2);
    int choir=ts_matrix_effect_add(&c,TS_MATRIX_FX_PARTIALS);
    assert(choir>=0);
    TsMatrixEffectControls *v=&c.effect[choir];
    v->tuning.custom=1;v->tuning.pitch[3]=-23;v->tuning.weight[7]=11;
    for(int i=0;i<4;i++){
        TsModMap pair={.target=v->id,.field=TS_MOD_PAIR+i,.type=v->type};
        assert(ts_mod_bind(v,&pair) && ts_mod_apply(v,&pair,.37f));
        near(ts_mod_parameter_normalized(v,&pair),.37,1e-6);
    }
    assert(!ts_mod_field_available(v,0,TS_MOD_PART_FADE+8));
    for(int field=TS_MOD_PART_LEVEL;field<TS_MOD_PART_FADE+8;field++){
        TsModMap part={.target=v->id,.field=field,.type=v->type};
        assert(ts_mod_bind(v,&part) && ts_mod_apply(v,&part,.67f));
        near(ts_mod_parameter_normalized(v,&part),.67,1e-6);
    }
    assert(!ts_voice_snap_scale(v,0,1));
    assert(ts_voice_snap_scale(v,(1u<<1)|(1u<<8),1));
    assert((33+(int)lroundf(v->a*36))%12==1);
    for(int i=0;i<8;i++){
        int pc=(25+v->tuning.pitch[i])%12;
        assert(pc==1 || pc==8);
    }
    snprintf(m->lane[0].name,sizeof(m->lane[0].name),"SLOW WEATHER");
    FILE *f=tmpfile();assert(f && ts_matrix_write(f,&c));rewind(f);ts_matrix_default(&loaded);
    char line[4096];while(fgets(line,sizeof(line),f)) {line[strcspn(line,"\r\n")]=0;char *eq=strchr(line,'=');assert(eq);*eq++=0;assert(ts_matrix_read(&loaded,line,eq)==1);}
    fclose(f);assert(ts_matrix_valid(&loaded));
    assert(!memcmp(m,&loaded.effect[0].modulation,sizeof(*m)));
    assert(!memcmp(&v->tuning,&loaded.effect[choir].tuning,sizeof(v->tuning)));
    char key[32];snprintf(key,sizeof(key),"Matrix.Tuning%d",choir);
    assert(ts_matrix_read(&loaded,key,"1,-25,100")==-1);
    assert(ts_matrix_read(&loaded,key,"1,7,101")==-1);
    ts_matrix_effect_remove(&loaded,choir);
    ts_matrix_effect_remove(&c,choir);
    assert(ts_mod_target(&c,&m->map[0])==1);
    TsSisterFxSlotControls tmp=c.effect[1].board.slot[0];c.effect[1].board.slot[0]=c.effect[1].board.slot[2];c.effect[1].board.slot[2]=tmp;
    assert(ts_mod_target(&c,&m->map[0])==1);assert(ts_mod_apply(&c.effect[1],&m->map[0],0));near(c.effect[1].board.slot[2].gain_db,-12,1e-6);near(c.effect[1].board.slot[0].gain_db,0,1e-6);
    c.effect[1].board.slot[2].type=TS_SISTER_FX_DELAY;assert(ts_mod_target(&c,&m->map[0])<0);
    c=loaded;assert(ts_matrix_connect(&c,TS_MATRIX_EFFECT_BASE,TS_MATRIX_EFFECT_BASE+1,1000)==-1);
    c.row[TS_MATRIX_EFFECT_BASE+1].matrix_gain[TS_MATRIX_EFFECT_BASE]=1000;assert(!ts_matrix_valid(&c));c=loaded;
    int second=ts_matrix_effect_add(&c,TS_MATRIX_FX_MODULATOR);assert(second==2);
    c.effect[second].modulation.map_count=1;c.effect[second].modulation.map[0]=c.effect[0].modulation.map[0];assert(!ts_matrix_valid(&c));
    c=loaded;ts_matrix_effect_remove(&c,1);assert(ts_matrix_valid(&c) && ts_mod_target(&c,&c.effect[0].modulation.map[0])<0);
    int again=ts_matrix_effect_add(&c,TS_MATRIX_FX_PEDALBOARD);assert(again==1 && ts_mod_target(&c,&c.effect[0].modulation.map[0])<0);
}
static TsStereoFrame sample(TsMatrixEffects *f,int target)
{
    realtime=1;
    ts_matrix_modulation_begin(f);
    TsStereoFrame out=ts_matrix_effects_process(f,target,(TsStereoFrame){.2f,.3f},(TsStereoFrame){0},1);
    ts_matrix_modulation_end(f,1);ts_matrix_effects_tick(f);realtime=0;return out;
}
static void commit(void)
{
    TsMatrixEffectPlan p;assert(ts_matrix_effects_stage(&fx,&c,48000,&p));
    ts_matrix_effects_commit(&fx,&c,48000,&p);ts_matrix_effects_discard(&p);
}
static void playback(int board)
{
    setup(board);ts_matrix_effects_init(&fx);ts_matrix_effects_init(&span);
    assert(ts_matrix_effects_restore(&fx,&c,48000));assert(ts_matrix_effects_restore(&span,&c,48000));
    /* The unconnected control card must not force every audio span to one frame. */
    ts_matrix_effects_suspend(&fx,1u);ts_matrix_effects_suspend(&span,1u);
    assert(ts_matrix_effects_span_limit(&span,512)==320);
    TsStereoFrame in[512],out[512];float smallest=1,largest=0;
    for(int i=0;i<512;++i)in[i]=(TsStereoFrame){.2f,.3f};
    for(unsigned total=0;total<48000;) {
        unsigned frames=ts_matrix_effects_span_limit(&span,TS_MATRIX_DELAY);if(total+frames>48000)frames=48000-total;
        realtime=1;ts_matrix_modulation_begin(&span);ts_matrix_effects_process_span(&span,1,in,NULL,out,frames,1);ts_matrix_modulation_end(&span,frames);realtime=0;
        for(unsigned i=0;i<frames;++i){TsStereoFrame v=sample(&fx,1);if(fabsf(v.l-out[i].l)>1e-6)fprintf(stderr,"frame=%u span=%u offset=%u\n",total+i,frames,i);near(v.l,out[i].l,1e-6);near(v.r,out[i].r,1e-6);if(total>2400){smallest=fminf(smallest,v.l);largest=fmaxf(largest,v.l);}}
        total+=frames;
    }
    assert(largest>smallest*3);near(c.effect[1].gain_db,0,1e-8);near(c.effect[1].board.slot[0].gain_db,0,1e-8);
    near(ts_matrix_modulation_phase(&fx,c.effect[0].id,0),ts_matrix_modulation_phase(&span,c.effect[0].id,0),1e-8);
    double phase=ts_matrix_modulation_phase(&fx,c.effect[0].id,0);
    ts_matrix_effects_suspend(&fx,3u);for(int i=0;i<480;++i)sample(&fx,1);near(ts_matrix_modulation_phase(&fx,c.effect[0].id,0),phase,1e-12);
    ts_matrix_effects_suspend(&fx,1u);c.effect[0].enabled=0;commit();
    TsStereoFrame restored={0};for(int i=0;i<24000;++i)restored=sample(&fx,1);near(restored.l,.2,2e-5);
    c.effect[0].enabled=1;c.effect[0].modulation.lane[0].mode=TS_MOD_ONESHOT;
    c.effect[0].modulation.lane[0].timing=TS_MOD_TEMPO;c.effect[0].modulation.lane[0].beats=1;++c.effect[0].modulation.retrigger;
    commit();fx.mod_quarter=.25;for(int i=0;i<6000;++i)sample(&fx,1);near(ts_matrix_modulation_phase(&fx,c.effect[0].id,0),.5,1e-9);
    for(int i=0;i<18000;++i)sample(&fx,1);near(ts_matrix_modulation_phase(&fx,c.effect[0].id,0),1,1e-12);
    c.effect[0].modulation.map[0].enabled=0;commit();for(int i=0;i<600;++i)sample(&fx,1);near(ts_matrix_modulation_phase(&fx,c.effect[0].id,0),1,1e-12);
    ts_matrix_effects_free(&fx);ts_matrix_effects_free(&span);
}
static void late_assignment(void)
{
    setup(0);c.effect[0].modulation.map_count=0;assert(ts_matrix_effects_restore(&fx,&c,48000));
    c.effect[0].modulation.map_count=1;c.effect[0].modulation.map[0]=(TsModMap){.target=c.effect[1].id,.type=TS_SISTER_FX_TRANSIENT,.field=TS_MOD_GAIN,.enabled=1,.low=0,.high=0};commit();
    TsStereoFrame v={0};for(int i=0;i<24000;++i)v=sample(&fx,1);near(v.l,.2*pow(10,-12*.05),1e-5);
    ts_matrix_effect_remove(&c,0);commit();for(int i=0;i<24000;++i)v=sample(&fx,1);near(v.l,.2,2e-5);ts_matrix_effects_free(&fx);
    setup(0);assert(ts_matrix_effects_restore(&fx,&c,48000));sample(&fx,1);
    ts_matrix_effect_remove(&c,0);ts_matrix_effect_remove(&c,1);commit();
    ts_matrix_modulation_begin(&fx);assert(!fx.mod_mask && !fx.mod_targets && !fx.mod_remaining);ts_matrix_effects_free(&fx);
}
static void influence(void)
{
    for(int board=0;board<2;++board)for(int n=0;n<=2;++n){setup(board);c.effect[0].mix=n*.5f;
        c.effect[0].modulation.map[0].high=0;assert(ts_matrix_effects_restore(&fx,&c,48000));
        TsStereoFrame v={0};for(int i=0;i<24000;++i)v=sample(&fx,1);
        near(v.l,.2*pow(10,(-12*n*.5)*.05),2e-5);ts_matrix_effects_free(&fx);}
}
static void independent_time(void)
{
    TsModControls c;ts_mod_default(&c);TsModLane *l=&c.lane[0];l->seconds=4;l->frequency=1;l->unlinked=1;ts_mod_shape(l,1,3);
    near(ts_mod_value(l,.125),1,1e-6);near(ts_mod_value(l,.25),0,1e-6);
    l->seconds=8;near(ts_mod_value(l,.0625),1,1e-6);assert(l->frequency==1);
    l->frequency=.5f;near(ts_mod_value(l,.125),1,1e-6);assert(l->seconds==8);
    TsModLane old=*l;ts_mod_bake(l);assert(l->count==64 && l->cycles==4);
    for(unsigned i=0;i<l->count;++i)near(l->point[i].y,ts_mod_value(&old,l->point[i].x),1e-7);
    TsModPoint points[64];memcpy(points,l->point,sizeof(points));ts_mod_resize(l,2);ts_mod_resize(l,64);assert(!memcmp(points,l->point,sizeof(points)));
    assert(ts_mod_valid(&c));
}
static void control_chain(void)
{
    setup(0);int up=ts_matrix_effect_add(&c,TS_MATRIX_FX_MODULATOR);assert(up==2);
    TsModControls *m=&c.effect[up].modulation;m->map_count=1;
    m->map[0]=(TsModMap){.target=c.effect[0].id,.type=TS_MATRIX_FX_MODULATOR,.field=TS_MOD_MIX,.enabled=1,.low=.5,.high=.5};
    c.effect[0].modulation.map[0].high=0;assert(ts_matrix_valid(&c));
    assert(ts_mod_can_connect(&c,c.effect[up].id,c.effect[0].id));assert(!ts_mod_can_connect(&c,c.effect[0].id,c.effect[up].id));
    unsigned char order[TS_MATRIX_EFFECT_CAPACITY];assert(ts_mod_order(&c,order)==2 && order[0]==up && order[1]==0);
    assert(ts_matrix_effects_restore(&fx,&c,48000));TsStereoFrame v={0};for(int i=0;i<24000;++i)v=sample(&fx,1);near(v.l,.2*pow(10,-6*.05),2e-5);
    c.effect[up].enabled=0;commit();for(int i=0;i<24000;++i)v=sample(&fx,1);near(v.l,.2*pow(10,-12*.05),2e-5);
    c.effect[0].modulation.map[c.effect[0].modulation.map_count++]=(TsModMap){.target=c.effect[up].id,.type=TS_MATRIX_FX_MODULATOR,.field=TS_MOD_MIX,.enabled=1};assert(!ts_matrix_valid(&c));
    ts_matrix_effects_free(&fx);
}
static void audio_key(void)
{
    setup(0);c.effect[0].modulation.audio_amount=1;c.effect[0].a=c.effect[0].b=0;c.effect[0].modulation.map[0].high=0;
    assert(ts_matrix_destination_active(&c,TS_MATRIX_EFFECT_SC_BASE));
    assert(ts_matrix_connect(&c,TS_MATRIX_EFFECT_BASE+1,TS_MATRIX_EFFECT_SC_BASE,1000)==1 && ts_matrix_valid(&c));
    assert(ts_matrix_effects_restore(&fx,&c,48000));assert(ts_matrix_effects_restore(&span,&c,48000));
    TsStereoFrame input[256],key[256],out[256],silent[256];TsStereoFrame last={0};
    for(unsigned total=0;total<48000;){unsigned frames=ts_matrix_effects_span_limit(&span,TS_MATRIX_DELAY);if(total+frames>48000)frames=48000-total;
        for(unsigned j=0;j<frames;++j){input[j]=(TsStereoFrame){.2,.3};key[j]=(TsStereoFrame){total+j<24000?1:0,0};}
        realtime=1;ts_matrix_modulation_begin(&span);ts_matrix_effects_process_span(&span,0,input,key,silent,frames,0);ts_matrix_effects_process_span(&span,1,input,NULL,out,frames,1);ts_matrix_modulation_end(&span,frames);
        for(unsigned j=0;j<frames;++j){ts_matrix_modulation_begin(&fx);TsStereoFrame zero=ts_matrix_effects_process(&fx,0,(TsStereoFrame){0},key[j],0);assert(!zero.l && !zero.r);
            last=ts_matrix_effects_process(&fx,1,input[j],(TsStereoFrame){0},1);ts_matrix_modulation_end(&fx,1);if(fabs(last.l-out[j].l)>1e-6)fprintf(stderr,"key frame %u span %u j%u\n",total+j,frames,j);near(last.l,out[j].l,1e-6);if(total+j==23999)near(last.l,.2*pow(10,-12*.05),2e-5);}
        realtime=0;total+=frames;
    }
    near(last.l,.2,2e-5);ts_matrix_effects_free(&fx);ts_matrix_effects_free(&span);
}
static void sun_maps(void)
{
    setup(0);
    ts_matrix_effect_default(&c.effect[1],TS_MATRIX_FX_SUNVOX,c.effect[1].id);
    TsMatrixEffectControls *d=c.effect+1;
    assert(ts_sunvox_select(&d->sunvox,235));
    TsSunVoxEngine *engine=ts_sunvox_new(&d->sunvox,48000);assert(engine);
    TsModMap *map=c.effect[0].modulation.map;
    map->type=d->type;
    for(map->field=TS_MOD_SUNVOX;map->field<TS_MOD_FIELDS;map->field++)if(ts_mod_bind(d,map))break;
    assert(map->field<TS_MOD_FIELDS && map->patch && ts_matrix_valid(&c));
    assert(ts_matrix_effects_restore(&fx,&c,48000));
    realtime=1;
    ts_matrix_modulation_begin(&fx);
    ts_matrix_modulation_end(&fx,1);
    assert(ts_mod_apply(d,map,.25f) && d->sunvox.value[map->field-TS_MOD_SUNVOX]==8192);
    realtime=0;
    ts_matrix_effects_free(&fx);ts_sunvox_free(engine);
    FILE *file=tmpfile();assert(file && ts_matrix_write(file,&c));rewind(file);
    ts_matrix_default(&loaded);
    char line[8192];while(fgets(line,sizeof(line),file)){
        line[strcspn(line,"\r\n")]=0;char *eq=strchr(line,'=');assert(eq);*eq++=0;
        assert(ts_matrix_read(&loaded,line,eq)==1);
    }
    fclose(file);
    assert(ts_matrix_valid(&loaded));
    TsModMap *saved=loaded.effect[0].modulation.map;
    assert(map->patch==saved->patch && ts_mod_matches(loaded.effect+1,saved));
    assert(ts_sunvox_select(&d->sunvox,236));
    assert(!ts_mod_apply(d,map,.8f) && ts_mod_target(&c,map)<0);
    setup(1);
    d=c.effect+1;
    d->board.slot[0].type=TS_SISTER_FX_SUNVOX;
    assert(ts_sunvox_select(&d->board.slot[0].sunvox,235));
    map->type=TS_SISTER_FX_SUNVOX;map->field=saved->field;
    assert(ts_mod_bind(d,map) && ts_mod_apply(d,map,.5f));
    assert(d->board.slot[0].sunvox.value[map->field-TS_MOD_SUNVOX]==16384);
}
static void live_voices(void)
{
    static float sample_data[1600];
    for(int j=0;j<1600;j++)sample_data[j]=.4f*sinf(.17f*j);
    TsSample tile={.frames=1600,.sample_rate=16000,.channels=1,.data=sample_data};
    const TsSample *tiles[]={&tile,&tile};
    for(int type=TS_MATRIX_FX_PARTIALS;type<TS_MATRIX_FX_TYPES;type++){
        if(!ts_matrix_voice(type))continue;
        ts_matrix_default(&c);c.enabled=1;
        assert(ts_matrix_effect_add(&c,type)==0);
        c.effect[0].mix=1;
        if(type==TS_MATRIX_FX_PARTIALS || type==TS_MATRIX_FX_CHORD_GRAIN){
            c.effect[0].tuning.custom=1;
            c.effect[0].tuning.pair[0]=.65f;
            for(int i=0;i<7;i++)c.effect[0].tuning.weight[i]=0;
            c.effect[0].tuning.weight[7]=100;c.effect[0].tuning.pair[3]=.3f;
        }
        assert(ts_matrix_effects_restore(&fx,&c,16000));
        for(int k=0;k<3;k++)assert(ts_mod_field_available(c.effect,0,k));
        int reader=type==TS_MATRIX_FX_SHUTTLE || type==TS_MATRIX_FX_WAVESET || type==TS_MATRIX_FX_TILE_SCAN || type==TS_MATRIX_FX_CHORD_GRAIN;
        if(reader){
            TsVoiceBank *b=ts_voice_bank_new(tiles,2);
            assert(b && ts_matrix_voice_swap(&fx,0,c.effect[0].id,&b) && !b);
        }
        double energy=0;
        realtime=1;
        for(int j=0;j<32000;j++){
            float x=reader || type==TS_MATRIX_FX_PARTIALS?0:sample_data[j%1600];
            TsStereoFrame out=ts_matrix_effects_process(&fx,0,(TsStereoFrame){x,-x},
                                    (TsStereoFrame){.22f*cosf(.22f*j),-.14f*sinf(.06f*j)},1);
            assert(isfinite(out.l) && isfinite(out.r) && fabsf(out.l)<3 && fabsf(out.r)<3);
            energy+=fabsf(out.l)+fabsf(out.r);
        }
        realtime=0;
        assert(energy>1);
        if(reader){
            TsVoiceBank *b=NULL;assert(ts_matrix_voice_swap(&fx,0,c.effect[0].id,&b) && b);free(b);
        }
        ts_matrix_effects_free(&fx);
    }
}
static void voice_commands(void)
{
    static TsStereoFrame table[TS_VOICE_TABLE_SIZE],held[TS_VOICE_TABLE_SIZE];
    for(int type=TS_MATRIX_FX_BEAST;type<TS_MATRIX_FX_TYPES;type++){
        if(!ts_matrix_voice(type))continue;
        ts_matrix_default(&c);c.enabled=1;assert(ts_matrix_effect_add(&c,type)==0);
        TsMatrixEffectControls *e=c.effect;
        e->mix=1;e->b=.23f;
        if(type==TS_MATRIX_FX_STRING)e->hit_exciter=1;
        if(type==TS_MATRIX_FX_BEAUTY)e->line_time[2]=124;
        if(type==TS_MATRIX_FX_BEAUTY || type==TS_MATRIX_FX_STRING){
            FILE *out=tmpfile();assert(out && ts_matrix_write(out,&c));rewind(out);
            char row[2048];ts_matrix_default(&loaded);
            while(fgets(row,sizeof row,out)){
                row[strcspn(row,"\r\n")]=0;
                char *eq=strchr(row,'=');assert(eq);*eq++=0;
                assert(ts_matrix_read(&loaded,row,eq)==1);
            }
            fclose(out);
            assert(loaded.effect[0].hit_exciter==e->hit_exciter && loaded.effect[0].line_time[2]==e->line_time[2]);
            assert(ts_matrix_read(&loaded,"Matrix.Returns0","100,125,100,100")==-1);
            assert(ts_matrix_read(&loaded,"Matrix.Excite0","2")==-1);
        }
        assert(ts_matrix_effects_restore(&fx,&c,16000));
        assert(ts_matrix_voice_command(&fx,0,e->id+1,TS_VOICE_STATUS,NULL)<0);
        if(type==TS_MATRIX_FX_BEAST){
            float raw[]={.125f,-.25f,.5f};
            TsSample sample={.channels=1,.frames=3,.sample_rate=48000,.data=raw};
            const TsSample *samples[]={&sample};
            TsVoiceBank *b=ts_voice_bank_new(samples,1);
            assert(ts_matrix_voice_swap(&fx,0,e->id,&b));free(b);
            assert(ts_matrix_voice_command(&fx,0,e->id,TS_VOICE_HOLD_A,NULL)==1);
            assert(ts_matrix_voice_command(&fx,0,e->id,TS_VOICE_COPY_TABLE,table)==1);
            assert(table[0].l==.125f && table[4095].r==.125f);
        }
        double start=0,end=0;
        for(int j=0;j<48000;j++){
            if(type==TS_MATRIX_FX_STRING && j==100)ts_matrix_recall_note(&fx,&c.row[0]);
            if(type==TS_MATRIX_FX_BEAUTY && j==4000)
                assert(!ts_matrix_voice_command(&fx,0,e->id,TS_VOICE_CLEAR,NULL));
            if(type==TS_MATRIX_FX_MORPH && j==3000){
                assert(ts_matrix_voice_command(&fx,0,e->id,TS_VOICE_HOLD_A,NULL)==1);
                assert(ts_matrix_voice_command(&fx,0,e->id,TS_VOICE_HOLD_B,NULL)==3);
                assert(ts_matrix_voice_command(&fx,0,e->id,TS_VOICE_HOLD_B,NULL)==1);
            }
            float a=j<4000 && type!=TS_MATRIX_FX_STRING?.3f*sinf(j*.17f):0;
            TsStereoFrame y=ts_matrix_effects_process(&fx,0,(TsStereoFrame){a,a},(TsStereoFrame){-a,a},1);
            if(j<4000)start+=fabsf(y.l);
            if(j>=47000)end+=fabsf(y.l);
        }
        assert(start>.01);
        if(type==TS_MATRIX_FX_BEAST){
            assert(ts_matrix_voice_command(&fx,0,e->id,TS_VOICE_COPY_TABLE,held)==1);
            assert(!memcmp(table,held,sizeof table));
        }
        if(type==TS_MATRIX_FX_STRING || type==TS_MATRIX_FX_BEAUTY || type==TS_MATRIX_FX_RING)assert(end<.0001);
        if(type==TS_MATRIX_FX_MORPH)assert(end>.01);
        ts_matrix_effects_free(&fx);
    }
}
static void rhythms(void)
{
    setup(0);
    TsModControls *m=&c.effect[0].modulation;
    for(unsigned k=0;k<3;k++)for(unsigned n=1;n<=16;n++)for(unsigned h=1;h<=n;h++){
        TsModLane *a=m->lane;
        assert(ts_mod_rhythm(a,k,n,h,5,100) && ts_mod_valid(m));
        if(!k){
            unsigned count=0;
            for(unsigned i=0;i<n;i++)count+=ts_mod_value(a,(i+.1)/n)>.5f;
            assert(count==h);
        }
    }
    TsModLane untouched=m->lane[3];
    for(unsigned kind=0;kind<2;kind++)for(uint32_t seed=0;seed<128;seed++){
        assert(ts_mod_attractor(m,0,kind,seed) && ts_mod_valid(m));
        TsModLane repeat=m->lane[1];
        assert(ts_mod_attractor(m,0,kind,seed));
        assert(!memcmp(&repeat,m->lane+1,sizeof repeat));
        assert(!memcmp(&untouched,m->lane+3,sizeof untouched));
        assert(m->lane[0].point[0].y==m->lane[0].point[m->lane[0].count-1].y);
    }
    m->lane[0].restart=TS_RESTART_HIT;
    assert(ts_matrix_effects_restore(&fx,&c,48000));
    for(int i=0;i<3200;i++)sample(&fx,1);
    assert(ts_matrix_modulation_phase(&fx,c.effect[0].id,0)>.01);
    ts_matrix_recall_note(&fx,&c.row[0]);sample(&fx,1);
    assert(ts_matrix_modulation_phase(&fx,c.effect[0].id,0)<.001);
    ts_matrix_effects_free(&fx);
}
static void band_capture(void)
{
    static TsBandHistory h;
    setup(0);
    TsModControls *m=&c.effect[0].modulation;
    for(int i=0;i<4;i++)m->lane[i].band=i+1;
    m->lane[1].band=1;
    m->lane[0].response=m->lane[1].response=1;m->lane[1].attack=1;
    m->lane[1].release=1;
    assert(ts_matrix_effects_restore(&fx,&c,48000));
    realtime=1;
    for(int i=0;i<48000;i++){
        float v=.22f*sinf(i*6.2831853f*76/48000);
        ts_matrix_modulation_begin(&fx);
        ts_matrix_effects_process(&fx,0,(TsStereoFrame){0},(TsStereoFrame){v,-v},0);
        ts_matrix_modulation_end(&fx,1);
    }
    realtime=0;
    assert(ts_matrix_band_history(&fx,c.effect[0].id,&h));
    assert(h.count==150 && h.data[0][149]>.3f && h.data[3][149]<.04f);
    assert(h.valid[1]==150 && h.data[0][12]>h.data[1][12]*2);
    for(int i=0;i<48000;i++){
        ts_matrix_modulation_begin(&fx);
        ts_matrix_effects_process(&fx,0,(TsStereoFrame){0},(TsStereoFrame){0},0);
        ts_matrix_modulation_end(&fx,1);
    }
    static TsBandHistory silent;
    assert(ts_matrix_band_history(&fx,c.effect[0].id,&silent));
    assert(!silent.data[0][299] && silent.data[1][299]>.15f);
    TsModControls recent=*m;
    silent.valid[2]=3;
    assert(ts_mod_keep_bands(&recent,&silent)==4 && recent.lane[2].seconds==.05f);
    TsModControls partial=*m;partial.lane[0].driver=TS_DRIVER_FADER;partial.lane[2].enabled=0;
    assert(ts_mod_keep_bands(&partial,&h)==2 && partial.lane[0].band==1 && partial.lane[2].band==3);
    assert(ts_mod_keep_bands(m,&h)==4 && ts_mod_valid(m));
    near(m->lane[0].seconds,1,1e-6);
    assert(!m->lane[0].band && ts_mod_value(m->lane,.99)>.3f);
    assert(!ts_mod_keep_bands(m,&h));
    m->lane[0].band=5;assert(!ts_mod_valid(m));
    ts_matrix_effects_free(&fx);
}
static void benchmark(void)
{
    setup(1);c.effect[1].board.count=8;c.effect[0].modulation.map_count=8;
    for(int i=0;i<8;++i){c.effect[1].board.slot[i].type=TS_SISTER_FX_TRANSIENT;c.effect[0].modulation.map[i]=(TsModMap){.target=c.effect[1].id,.child=c.effect[1].board.slot[i].id,.type=TS_SISTER_FX_TRANSIENT,.field=TS_MOD_GAIN,.lane=(unsigned)i%4,.enabled=1,.low=.4f,.high=.6f};}
    TsStereoFrame input[512],output[512];for(int i=0;i<512;++i)input[i]=(TsStereoFrame){.1,.1};
    for(int mode=0;mode<2;++mode) {
        c.effect[0].enabled=mode;assert(ts_matrix_effects_restore(&fx,&c,48000));
        clock_t start=clock();unsigned total=48000*20;
        while(total){unsigned n=ts_matrix_effects_span_limit(&fx,TS_MATRIX_DELAY);if(n>total)n=total;ts_matrix_modulation_begin(&fx);ts_matrix_effects_process_span(&fx,1,input,NULL,output,n,1);ts_matrix_modulation_end(&fx,n);total-=n;}
        double secs=(double)(clock()-start)/CLOCKS_PER_SEC;
        printf("8 neutral pedals / 4 lanes / 8 maps, modulation %s: %.3f ms per 512 frames (%.3f%% one-core audio budget), memory %.1f KiB\n",mode?"ON":"OFF",secs/20*512/48000*1000,secs/20*100,ts_matrix_effects_memory(&fx)/1024.);
        ts_matrix_effects_free(&fx);
    }
}
#include "test_behavior_playback.inc"
static void ecology_links(void)
{
    setup(0);int src=ts_matrix_effect_add(&c,TS_MATRIX_FX_PARTIALS);
    TsModLane *l=c.effect[0].modulation.lane;
    l->driver=TS_DRIVER_KNOB;l->read_id=c.effect[src].id;l->read_type=c.effect[src].type;l->read_field=TS_MOD_MIX;
    c.effect[src].mix=.75f;
    assert(ts_matrix_valid(&c) && ts_matrix_effects_restore(&fx,&c,48000));
    TsStereoFrame v={0};
    for(int i=0;i<24000;i++)v=sample(&fx,1);
    near(v.l,.2*pow(10,6*.05),2e-5);
    l->read_id=88888;commit();for(int i=0;i<24000;i++)v=sample(&fx,1);
    near(v.l,.2,2e-5);
    l->point[0]=(TsModPoint){0,0};l->point[1]=(TsModPoint){1,1};l->count=2;
    c.effect[0].modulation.map[0].high=.75f;l->driver=TS_DRIVER_HITS;commit();
    for(int i=0;i<24000;i++)v=sample(&fx,1);
    near(v.l,.2*pow(10,-12*.05),2e-5);
    fx.hit_serial++;for(int i=0;i<24000;i++)v=sample(&fx,1);
    near(v.l,.2*pow(10,6*.05),2e-5);
    l->driver=TS_DRIVER_CUES;commit();fx.cue_serial++;
    for(int i=0;i<24000;i++)v=sample(&fx,1);
    near(v.l,.2*pow(10,-12*.05),2e-5);
    ts_matrix_effects_free(&fx);
    setup(0);int up=ts_matrix_effect_add(&c,TS_MATRIX_FX_MODULATOR);
    TsModControls *m=&c.effect[up].modulation;m->map_count=1;
    m->map[0]=(TsModMap){.target=c.effect[0].id,.type=TS_MATRIX_FX_MODULATOR,.field=TS_MOD_RATE,.enabled=1,.low=1,.high=1};
    assert(ts_matrix_valid(&c) && ts_matrix_effects_restore(&fx,&c,48000));
    for(int i=0;i<1200;i++)sample(&fx,1);
    near(ts_matrix_modulation_phase(&fx,c.effect[0].id,0),.5,.005);
    ts_matrix_effects_free(&fx);
}
/* Test every registered DSP program, not just the default for each engine. */
static void program_check(int id)
{
    const TsAct *p=ts_act(id);
    for(int mode=0;mode<3;mode++){
        ts_matrix_default(&c);c.enabled=1;
        assert(ts_matrix_effect_add(&c,p->type)==0 && ts_act_setup(c.effect,id));
        TsMatrixEffectControls *v=c.effect;
        for(unsigned j=0;j<6;j++){
            char label[64];
            TsModMap map={.target=v->id,.type=v->type,.field=j<3?j:TS_MOD_ACT+j-3,.enabled=1,.high=1};
            assert(ts_mod_bind(v,&map));
            ts_mod_parameter_name(v,0,map.field,label,sizeof label);
            assert(p->control[j] && !strcmp(label,p->control[j]));
            near(ts_mod_parameter_normalized(v,&map),p->initial[j]*.01,1e-5);
            if(mode)assert(ts_mod_apply(v,&map,(float)(mode-1)));
        }
        assert(ts_matrix_effect_valid(v));
        assert(ts_matrix_effects_restore(&fx,&c,mode==2?48000:8000));
        realtime=1;
        double energy=0;
        for(int n=0;n<16000;n++){
            TsStereoFrame x={.21f*sinf(n*.073f),-.13f*cosf(n*.14f)},key={.17f*cosf(n*.043f),.12f*sinf(n*.099f)};
            if(v->type==TS_MATRIX_FX_SOURCE)x=(TsStereoFrame){0};
            if(mode && n==4096)x=(TsStereoFrame){NAN,INFINITY};
            TsStereoFrame y=ts_matrix_effects_process(&fx,0,x,key,1);
            assert(isfinite(y.l) && isfinite(y.r) && fabsf(y.l)<8 && fabsf(y.r)<8);
            if(!mode)energy+=fabsf(y.l)+fabsf(y.r);
        }
        if(!mode && v->type==TS_MATRIX_FX_READER){
            realtime=0;
            static float tile[30001];
            for(int i=0;i<30001;i++)tile[i]=.3f*cosf(.07f*i);
            TsSample selection={.data=tile,.frames=30001,.channels=1,.sample_rate=11025};
            TsVoiceBank *bank=ts_flop_bank_new(&selection);
            assert(bank && ts_matrix_voice_swap(&fx,0,v->id,&bank) && !bank);
            realtime=1;
            assert(ts_matrix_voice_command(&fx,0,v->id,TS_VOICE_STRIKE,NULL)==2);
            double loaded=0;
            for(int j=0;j<16000;j++){
                TsStereoFrame y=ts_matrix_effects_process(&fx,0,(TsStereoFrame){0},(TsStereoFrame){0},1);
                loaded+=fabsf(y.l)+fabsf(y.r);
            }
            assert(isfinite(loaded) && loaded>.1);
            TsActView loaded_view;
            assert(ts_matrix_act_view(&fx,0,v->id,&loaded_view) && loaded_view.seconds>2.7f);
            assert(ts_matrix_voice_swap(&fx,0,v->id,&bank) && bank);
            realtime=0;
            free(bank);
            realtime=1;
        }
        TsActView view;
        assert(ts_matrix_act_view(&fx,0,v->id,&view) && view.id==v->id);
        if(!mode && id==13){
            fx.photo_valid=1;
            memset(fx.photo_row,0,sizeof fx.photo_row);
            double dark=0,bright=0;
            for(int i=0;i<8192;i++){
                if(i==4096)for(int j=0;j<48;j++)fx.photo_row[j]=1;
                float amplitude=fabsf(ts_matrix_effects_process(&fx,0,(TsStereoFrame){.1f*sinf(.09f*i),0},(TsStereoFrame){0},1).l);
                if(i>=2048 && i<4096)dark+=amplitude;
                if(i>=6144)bright+=amplitude;
            }
            assert(bright>dark*4);
        }
        if(!mode && id==4)assert(view.position[0]>70 && view.position[0]<200 && view.position[1]>80);
        if(!mode && id==113){
            unsigned total=0;
            for(int i=0;i<TS_ACT_PIXELS;i++)for(int j=0;j<TS_ACT_ROWS;j++)total+=view.history[i][j];
            assert(total);
        }
        if(!mode && energy<.001)fprintf(stderr,"Silent program %s\n",p->name);
        assert(mode || energy>.001);
        realtime=0;
        ts_matrix_effects_free(&fx);
    }
}
static TsStereoFrame field_output(int mode,int high,TsStereoFrame a,TsStereoFrame b)
{
    ts_matrix_default(&c);c.enabled=1;
    assert(ts_matrix_effect_add(&c,TS_MATRIX_FX_FIELD)==0 && ts_act_setup(c.effect,114));
    c.effect->a=mode*.2f;c.effect->b=(float)high;
    assert(ts_matrix_effects_restore(&fx,&c,48000));
    TsStereoFrame result={0};
    for(int i=0;i<4800;i++)result=ts_matrix_effects_process(&fx,0,a,b,1);
    ts_matrix_effects_free(&fx);return result;
}
static void field_roundtrip(void)
{
    TsStereoFrame a={.31f,-.19f},b={.22f,.08f};
    for(int mode=0;mode<=4;mode+=mode==0?1:3){
        TsStereoFrame u=field_output(mode,0,a,b),v=field_output(mode,1,a,b);
        int inverse=mode==4?5:mode+2;
        TsStereoFrame l=field_output(inverse,0,u,v),r=field_output(inverse,1,u,v);
        near(l.l,a.l,.0001);near(l.r,a.r,.0001);near(r.l,b.l,.0001);near(r.r,b.r,.0001);
    }
}
static void ppooll_invalid_input(void)
{
    const int ids[]={6,28,64}; /* arpanner, eq@, kompressor */
    for(unsigned i=0;i<sizeof ids/sizeof ids[0];i++){
        ts_matrix_default(&c);c.enabled=1;
        int id=ids[i];
        assert(ts_matrix_effect_add(&c,ts_act(id)->type)==0 && ts_act_setup(c.effect,id));
        assert(ts_matrix_effects_restore(&fx,&c,48000));
        TsStereoFrame in[8]={{NAN,INFINITY},{.25f,-.35f}},out[8];
        realtime=1;
        TsStereoFrame y=ts_matrix_effects_process(&fx,0,in[0],in[0],1);
        assert(isfinite(y.l) && isfinite(y.r));
        ts_matrix_effects_process_span(&fx,0,in,in,out,8,1);
        for(int j=0;j<8;j++)assert(isfinite(out[j].l) && isfinite(out[j].r));
        assert(fabsf(out[1].l)+fabsf(out[1].r)>.001f);
        realtime=0;
        ts_matrix_effects_free(&fx);
    }
}
static void ppooll(void)
{
    int count=0;
    ppooll_invalid_input();
    field_roundtrip();
    ts_matrix_default(&c);c.enabled=1;
    assert(ts_matrix_effect_add(&c,TS_MATRIX_FX_BUFFER)==0 && ts_act_setup(c.effect,101));
    assert(ts_matrix_effects_restore(&fx,&c,8000));
    uint32_t rec_id=c.effect->id;
    assert(ts_matrix_voice_command(&fx,0,rec_id,TS_VOICE_STATUS,NULL)==1);
    assert(ts_matrix_voice_command(&fx,0,rec_id,TS_VOICE_HOLD_A,NULL)==0);
    for(unsigned j=0;j<480015;j++)sample(&fx,0);
    assert(ts_matrix_voice_command(&fx,0,rec_id,TS_VOICE_STATUS,NULL)==121);
    assert(ts_matrix_buffer_copy(&fx,0,rec_id,0,0,NULL)==480000);
    assert(ts_matrix_voice_command(&fx,0,rec_id,TS_VOICE_CLEAR,NULL)==1);
    ts_matrix_effects_free(&fx);
    assert(!ts_act(0) && !ts_act(TS_ACT_COUNT+1));
    for(int id=1;id<=TS_ACT_COUNT;id++){
        const TsAct *act=ts_act(id);
        assert(act && act->name);
        for(int i=1;i<id;i++)assert(strcmp(act->name,ts_act(i)->name));
        ts_matrix_default(&c);c.enabled=1;
        if(!act->type){assert(!ts_act_setup(c.effect,id));continue;}
        count++;
        if(ts_act_program(act->type)){program_check(id);ts_matrix_default(&c);c.enabled=1;}
        assert(ts_matrix_effect_add(&c,act->type)==0 && ts_act_setup(c.effect,id));
        TsMatrixEffectControls *v=c.effect;
        assert(!strcmp(ts_matrix_effect_title(v),act->name) && ts_matrix_valid(&c));
        if(id==83)strcpy(v->note,"to PA = A + B\nmerge below 200 Hz");
        const TsModControls *motion=&v->modulation;
        if(id==1)near(ts_mod_blend(&motion->surface,.3f,.9f,2),.7,1e-6);
        if(id==80)for(int i=0;i<4;i++)near(ts_mod_blend(&motion->surface,1,0,i),i==1,1e-6);
        if(id==71)assert(motion->count==8 && motion->lane[7].count>16);
        if(id==99)for(unsigned i=0;i<motion->lane[0].count;i++)
            assert(motion->lane[0].point[i].y==0 || motion->lane[0].point[i].y==1);
        if(id==27 || id==108)assert(motion->lane[0].mode==TS_MOD_ONESHOT &&
                                    motion->lane[0].restart==TS_RESTART_KEY);
        for(int k=0;k<ts_act_fields(v->type);k++)v->knob[k]=ts_act_steps(v->type,k);
        if(ts_act_fields(v->type)){
            TsModMap m={.target=v->id,.type=v->type,.field=TS_MOD_ACT,.enabled=1,.high=1};
            assert(ts_mod_bind(v,&m) && ts_mod_apply(v,&m,.73f));
            near(ts_mod_parameter_normalized(v,&m),.73,1e-6);
        }
        FILE *out=tmpfile();assert(out && ts_matrix_write(out,&c));rewind(out);
        char row[4096];ts_matrix_default(&loaded);
        while(fgets(row,sizeof row,out)){
            row[strcspn(row,"\r\n")]=0;
            char *eq=strchr(row,'=');assert(eq);*eq++=0;
            assert(ts_matrix_read(&loaded,row,eq)==1);
        }
        fclose(out);
        assert(ts_matrix_valid(&loaded) && loaded.effect[0].act==id);
        assert(!memcmp(v->knob,loaded.effect[0].knob,sizeof v->knob));
        if(id==83){
            assert(!strcmp(v->note,loaded.effect[0].note));
            assert(ts_matrix_read(&loaded,"Matrix.Note0","4142ff")==-1);
            assert(!strcmp(v->note,loaded.effect[0].note));
        }
        assert(ts_matrix_read(&loaded,"Matrix.Act0","256")==-1);
        assert(ts_matrix_read(&loaded,"Matrix.Act0","33,0,0,1,4,0,0,101,3,0,0")==-1);
        assert(loaded.effect[0].act==id);
    }
    assert(count>=150);
    TsStereoFrame z={0};
    TsActView view;
    ts_matrix_default(&c);c.enabled=1;
    for(int j=0;j<2;j++)assert(ts_matrix_effect_add(&c,TS_MATRIX_FX_KAFKA)==j);
    c.effect[0].mix=c.effect[1].mix=1;
    assert(ts_matrix_effects_restore(&fx,&c,16000));
    uint32_t id=c.effect[0].id;
    assert(ts_matrix_voice_command(&fx,0,id,TS_VOICE_HOLD_A,NULL)==1);
    realtime=1;
    double heard=0;
    for(int j=0;j<12000;j++){
        float a=.21f*sinf(.125f*j);TsStereoFrame x={a,-a};
        TsStereoFrame y=ts_matrix_effects_process(&fx,0,x,z,1);
        near(y.l,0,1e-6);
        y=ts_matrix_effects_process(&fx,1,x,z,1);heard+=fabsf(y.l);
    }
    assert(heard>1 && ts_matrix_act_view(&fx,1,c.effect[1].id,&view));
    near(view.seconds,40,1e-5);
    assert(ts_matrix_voice_command(&fx,1,c.effect[1].id,TS_VOICE_CLEAR,NULL)==0);
    for(int j=0;j<5000;j++)near(ts_matrix_effects_process(&fx,1,z,z,1).l,0,1e-6);
    assert(ts_matrix_voice_command(&fx,0,id,TS_VOICE_STATUS,NULL)==1);
    realtime=0;ts_matrix_effects_free(&fx);

    /* A whole 3s tile at half the engine rate. The last quarter must be
       readable even though the other voice banks cap tiles at 2s. */
    static float data[24000];
    for(int i=18000;i<24000;i++)data[i]=.25f;
    TsSample tile={.data=data,.sample_rate=8000,.frames=24000,.channels=1};
    TsVoiceBank *bank=ts_flop_bank_new(&tile);
    ts_matrix_default(&c);c.enabled=1;
    assert(ts_matrix_effect_add(&c,TS_MATRIX_FX_FLOP)==0);
    TsMatrixEffectControls *v=c.effect;
    v->a=.75f;v->b=.25f;v->c=.75f;v->knob[F_ONCE]=1;v->knob[F_REVERSE]=1;v->knob[F_FADE]=0;
    assert(ts_matrix_effects_restore(&fx,&c,16000));
    assert(bank && ts_matrix_voice_swap(&fx,0,v->id,&bank) && !bank);
    memset(data,0,sizeof data);
    realtime=1;
    heard=0;
    for(int i=0;i<6000;i++)heard+=ts_matrix_effects_process(&fx,0,z,z,1).l;
    assert(heard>1400 && ts_matrix_voice_command(&fx,0,v->id,TS_VOICE_STATUS,NULL)==3);
    for(int i=0;i<200;i++)near(ts_matrix_effects_process(&fx,0,z,z,1).l,0,0);
    assert(ts_matrix_voice_command(&fx,0,v->id,TS_VOICE_STRIKE,NULL)==2);
    near(ts_matrix_effects_process(&fx,0,z,z,1).l,.25f,1e-5);
    assert(ts_matrix_act_view(&fx,0,v->id,&view) && view.seconds==3);
    realtime=0;
    assert(ts_matrix_voice_swap(&fx,0,v->id,&bank) && bank);free(bank);
    ts_matrix_effects_free(&fx);

    ts_matrix_default(&c);c.enabled=1;
    assert(ts_matrix_effect_add(&c,TS_MATRIX_FX_BUFFER)==0);
    assert(ts_matrix_effect_add(&c,TS_MATRIX_FX_FLOP)==1);
    c.effect[1].knob[F_FADE]=0;
    c.row[TS_MATRIX_EFFECT_BASE].matrix_gain[TS_MATRIX_EFFECT_BASE+1]=1000;
    assert(ts_matrix_effects_restore(&fx,&c,16000));
    assert(ts_matrix_voice_command(&fx,1,c.effect[1].id,TS_VOICE_STATUS,NULL)==4);
    for(int i=0;i<3200;i++)ts_matrix_effects_process(&fx,0,(TsStereoFrame){.36f,-.2f},z,1);
    ts_matrix_effects_end_frame(&fx);
    assert(ts_matrix_voice_command(&fx,0,c.effect[0].id,TS_VOICE_HOLD_A,NULL)==1);
    near(ts_matrix_effects_process(&fx,1,z,z,1).l,.36f,1e-5);
    assert(ts_matrix_voice_command(&fx,0,c.effect[0].id,TS_VOICE_CLEAR,NULL)==1);
    near(ts_matrix_effects_process(&fx,1,z,z,1).l,0,1e-6);
    ts_matrix_effects_free(&fx);
}
static void shared_buffer(void)
{
    enum { RATE=8000, CAP=60*RATE, LENGTH=CAP+233 };
    ts_matrix_default(&c);c.enabled=1;
    assert(ts_matrix_effect_add(&c,TS_MATRIX_FX_BUFFER)==0);
    for(int i=1;i<=2;i++){
        assert(ts_matrix_effect_add(&c,TS_MATRIX_FX_HEAD)==i);
        c.effect[i].b=i==1?.75f:.25f;
        c.effect[i].a=.3f;c.effect[i].c=.084f;
        c.row[TS_MATRIX_EFFECT_BASE].matrix_gain[TS_MATRIX_EFFECT_BASE+i]=1000;
    }
    uint32_t id=c.effect[0].id;
    assert(ts_matrix_valid(&c));
    assert(ts_matrix_effects_restore(&fx,&c,RATE) && ts_matrix_effects_restore(&span,&c,RATE));
    assert(ts_matrix_voice_command(&fx,1,c.effect[1].id,TS_VOICE_STATUS,NULL)==1);
    TsStereoFrame input[TS_MATRIX_DELAY],tape[TS_MATRIX_DELAY],out[2][TS_MATRIX_DELAY],z={0};
    double difference=0;
    realtime=1;
    for(int first=0;first<LENGTH;){
        unsigned n=1+(first%TS_MATRIX_DELAY);
        if(n>LENGTH-first)n=LENGTH-first;
        for(unsigned j=0;j<n;j++)input[j]=(TsStereoFrame){(float)((first+j)%149)/151.f,-(float)((first+j)%71)/80.f};
        ts_matrix_effects_process_span(&span,0,input,NULL,tape,n,1);
        for(int i=0;i<2;i++)ts_matrix_effects_process_span(&span,i+1,tape,NULL,out[i],n,1);
        ts_matrix_effects_end_frame(&span);
        for(unsigned j=0;j<n;j++){
            TsStereoFrame live=ts_matrix_effects_process(&fx,0,input[j],z,1);
            for(int i=0;i<2;i++){
                TsStereoFrame y=ts_matrix_effects_process(&fx,i+1,live,z,1);
                near(y.l,out[i][j].l,1e-6);near(y.r,out[i][j].r,1e-6);
            }
            difference+=fabs(out[0][j].l-out[1][j].l);
            ts_matrix_effects_end_frame(&fx);
        }
        first+=n;
    }
    assert(difference>CAP*.05);
    assert(!ts_matrix_buffer_copy(&fx,0,id,0,0,NULL));
    assert(ts_matrix_voice_command(&fx,0,id,TS_VOICE_HOLD_A,NULL)==121);
    assert(ts_matrix_buffer_copy(&fx,0,id,0,0,NULL)==CAP);
    float frames[6];
    assert(!ts_matrix_buffer_copy(&fx,0,id+1,0,3,frames));
    assert(!ts_matrix_buffer_copy(&fx,0,id,CAP-1,3,frames));
    for(int i=0;i<4000;i++){
        ts_matrix_effects_process(&fx,0,z,z,1);
        ts_matrix_effects_process(&fx,1,z,z,1);
        ts_matrix_effects_end_frame(&fx);
    }
    for(unsigned first=0;first<=CAP-3;first+=CAP-3){
        assert(ts_matrix_buffer_copy(&fx,0,id,first,3,frames)==3);
        for(int j=0;j<3;j++){
            unsigned offset=LENGTH-CAP+first+j;
            near(frames[j*2],(offset%149)/151.f,1e-6);
            near(frames[j*2+1],-(int)(offset%71)/80.f,1e-6);
        }
    }
    assert(ts_matrix_voice_command(&fx,0,id,TS_VOICE_CLEAR,NULL)==1);
    assert(!ts_matrix_buffer_copy(&fx,0,id,0,0,NULL));
    assert(!ts_matrix_effects_process(&fx,1,z,z,1).l);
    realtime=0;
    ts_matrix_effects_free(&fx);ts_matrix_effects_free(&span);
}
int main(int argc,char **argv)
{
    (void)argv;curves();codec_and_identity();sampled_playback();playback(0);playback(1);late_assignment();influence();independent_time();control_chain();ecology_links();audio_key();band_capture();rhythms();live_voices();ppooll();shared_buffer();voice_commands();sun_maps();if(argc>1)benchmark();
    puts("Curves, random persistence, stable assignments, scalar/span playback, tempo, sleep and baseline restoration passed.");return 0;
}
