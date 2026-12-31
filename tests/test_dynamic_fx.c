#ifdef NDEBUG
#undef NDEBUG
#endif
#include "tapesister/matrix_effects.h"
#include "tapesister/fx_rack.h"
#include "tapesister/mosaic.h"
#include "tapesister/profile.h"
#include <assert.h>
#include "tapesister/matrix_modulation.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

static TsMatrixControls controls,copy,snapshot;
static TsRoutingMatrix m;
static TsMatrixEffects fx;
static TsMatrixSpan span;
static TsStereoFrame live[TS_MATRIX_ROWS-TS_MATRIX_NODES];
static TsStereoFrame pass(void *x,int node,TsStereoFrame in)
{(void)x;(void)node;return in;}
static void block(void *x,int n,const TsStereoFrame *in,const TsStereoFrame *k,TsStereoFrame *out,unsigned frames)
{(void)x;(void)n;(void)k;memcpy(out,in,frames*sizeof(*in));}
static TsStereoFrame frame(float l,float r)
{
    TsSourceRouteMix sums={0};live[0]=(TsStereoFrame){l,r};
    ts_matrix_process_sparse(&m,&sums,live,pass,NULL);return m.output[0];
}
static void restore(const TsMatrixControls *c)
{
    ts_matrix_init(&m);assert(ts_matrix_set(&m,c,48000));
    assert(ts_matrix_effects_restore(&fx,c,48000));m.effects=&fx;
}
static void commit(void)
{
    TsMatrixEffectPlan plan;
    assert(ts_matrix_effects_stage(&fx,&controls,48000,&plan));
    ts_matrix_effects_commit(&fx,&controls,48000,&plan);
    assert(ts_matrix_set_live(&m,&controls,48000));
    ts_matrix_effects_collect(&fx,&plan);ts_matrix_effects_discard(&plan);
}
static void roundtrip(void)
{
    FILE *f=tmpfile();assert(f && ts_matrix_write(f,&controls));rewind(f);
    ts_matrix_default(&copy);char line[16384];int end=0;
    while(fgets(line,sizeof(line),f)) {
        char *value=strchr(line,'=');assert(value);*value++=0;
        value[strcspn(value,"\r\n")]=0;
        if(!strcmp(line,"Matrix.RackEnd")){assert(!ts_matrix_valid(&copy));end=1;}
        assert(ts_matrix_read(&copy,line,value)==1);
    }
    assert(end && !ferror(f) && ts_matrix_valid(&copy));fclose(f);
    assert(ts_matrix_effect_count(&copy)==ts_matrix_effect_count(&controls));
    for(int i=0;i<controls.rack->count;++i) {
        const TsRackCard *a=&controls.rack->card[i],*b=&copy.rack->card[i];
        assert(a->fx->id==b->fx->id && a->fx->type==b->fx->type && a->insert==b->insert);
        assert(a->fx->mix==b->fx->mix && a->fx->enabled==b->fx->enabled);
    }
    for(int i=0;i<controls.rack->links;++i) {
        TsRackCable e=controls.rack->cable[i];
        assert(ts_rack_gain(copy.rack,e.from,e.to,e.key)==e.gain);
    }
}
static void populated(void)
{
    ts_matrix_default(&controls);controls.enabled=1;
    for(int i=0;i<16;++i)assert(ts_matrix_effect_add(&controls,TS_MATRIX_FX_COMPRESSOR)==i);
    controls.row[33].matrix_gain[47]=700;
    controls.row[7].matrix_gain[17]=1000;
    controls.row[17].matrix_gain[TS_MATRIX_MAIN]=1000;
}
static void insert_and_image(void)
{
    populated();snapshot=controls;
    assert(ts_matrix_effect_add(&controls,TS_MATRIX_FX_SPECTRAL)==16);
    assert(!snapshot.rack && ts_matrix_effect_count(&controls)==17);
    assert(!memcmp(snapshot.row,controls.row,sizeof(controls.row)));
    restore(&controls);
    assert(frame(.25f,-.125f).l==.25f);
    snapshot=controls;
    assert(ts_rack_insert(&controls,17,17));commit();
    assert(snapshot.rack->card[0].insert==-1 && controls.row[33].matrix_gain[47]==700);
    roundtrip();restore(&copy);
    assert(frame(.25f,-.125f).l==.25f);
    fx.photo_mask=4095;
    for(int i=0;i<64000;++i)frame(.25f,-.125f);
    assert(fabsf(frame(.25f,-.125f).l)<.0001f);
    assert(ts_matrix_effect_add(&controls,TS_MATRIX_FX_AUTOPAN)==17);commit();
    assert(fabsf(frame(.25f,-.125f).l)<.0001f); /* original filter state survived */
    fx.photo_mask=0;
    for(int i=0;i<100000;++i)frame(.25f,-.125f);
    assert(frame(.25f,-.125f).l==.25f);
    ts_matrix_effect_remove(&controls,0);
    assert(controls.rack->card[0].insert==-1);
    assert(ts_matrix_effect_add(&controls,TS_MATRIX_FX_EQ)==0 && controls.effect[0].id==19);
}
static void graph(void)
{
    populated();controls.row[17].matrix_gain[0]=0;
    assert(ts_matrix_effect_add(&controls,TS_MATRIX_FX_SPECTRAL)==16);
    assert(ts_matrix_effect_add(&controls,TS_MATRIX_FX_SPECTRAL)==17);
    TsRackPort a=ts_rack_port(17),b=ts_rack_port(18);
    assert(ts_rack_connect(&controls,17,b,0,500));
    assert(ts_rack_connect(&controls,b,a,0,1000)); /* reverse creation order */
    assert(ts_rack_connect(&controls,a,TS_MATRIX_MAIN,0,1000));
    snapshot=controls;
    assert(!ts_rack_connect(&controls,a,b,0,1000)); /* dynamic loop */
    assert(!ts_rack_connect(&controls,a,17,0,1000)); /* crosses original graph */
    assert(!ts_rack_connect(&controls,b,a,1,1000)); /* invalid detector */
    assert(controls.rack==snapshot.rack);
    assert(ts_matrix_connect(&controls,0,17,1000)==0);
    assert(ts_rack_connect(&controls,7,a,0,250));
    assert(ts_rack_connect(&controls,a,185,0,500));
    assert(ts_rack_connect(&controls,a,47,0,200));
    assert(ts_matrix_effect_add(&controls,TS_MATRIX_FX_COMPRESSOR)==18);
    assert(ts_rack_connect(&controls,a,ts_rack_port(19),1,1000));
    roundtrip();restore(&copy);
    TsStereoFrame result=frame(.25f,-.125f);
    assert(result.l==.1875f && result.r==-.09375f && m.output[127].l==.09375f);
    for(int i=0;i<64;++i)span.live[i][0]=(TsStereoFrame){.25f,-.125f};
    ts_matrix_process_span(&m,&span,64,block,NULL);
    for(int i=0;i<64;++i)assert(!memcmp(&result,&span.result[i].output[0],sizeof(result)));
    assert(ts_rack_remove(&controls,18));assert(ts_rack_find(controls.rack,b)<0);
    assert(!ts_rack_gain(controls.rack,17,b,0));assert(ts_rack_gain(snapshot.rack,17,b,0)==500);
    commit();assert(frame(.25f,-.125f).l==.0625f);
    assert(ts_rack_clear(&controls));commit();assert(frame(.25f,-.125f).l==0);
}
static void growth(void)
{
    populated();controls.row[7].matrix_gain[17]=0;
    TsRackPort prev=7;
    for(int i=16;i<129;++i) {
        assert(ts_matrix_effect_add(&controls,TS_MATRIX_FX_SPECTRAL)==i);
        TsRackPort next=ts_rack_port(ts_matrix_effect_at(&controls,i)->id);
        assert(ts_rack_connect(&controls,prev,next,0,1000));prev=next;
    }
    assert(ts_rack_connect(&controls,prev,7,0,1000));
    assert(ts_matrix_effect_count(&controls)==129);
    roundtrip();restore(&copy);assert(frame(.25f,-.125f).l==.25f);
    assert(ts_matrix_read(&copy,"Matrix.RackCard","-1")<0);
    assert(ts_matrix_read(&copy,"Matrix.IOVersion","3")<0);
    ts_matrix_default(&copy);assert(ts_matrix_read(&copy,"Matrix.IOVersion","2")==1);
    assert(ts_matrix_read(&copy,"Matrix.RackCard","9999")<0);
    assert(ts_matrix_read(&copy,"Matrix.RackEnd","9999999999999999999999,0")<0);
    assert(!ts_matrix_valid(&copy));
}
static void audio_types(void)
{
    populated();
    for(int type=1;type<TS_MATRIX_FX_TYPES;++type) {
        int slot=ts_matrix_effect_add(&controls,type);
        if(type==TS_MATRIX_FX_MODULATOR){
            assert(slot>=16);
            assert(ts_fx_connect(&controls,17,ts_fx_key(ts_fx_port(slot)),1000)==1);
            assert(ts_fx_connect(&controls,17,ts_fx_port(slot),1000)<0);
            continue;
        }
        assert(slot>=TS_MATRIX_EFFECT_CAPACITY);
        uint32_t id=ts_matrix_effect_at(&controls,slot)->id;
        if(ts_matrix_terminal(type)){
            assert(!ts_rack_insert(&controls,id,17));
            assert(ts_rack_connect(&controls,17,ts_rack_port(id),0,1000));
        }
        else assert(ts_rack_insert(&controls,id,17));
    }
    roundtrip();restore(&copy);
    for(int i=0;i<512;++i) {
        TsStereoFrame out=frame(i?.1f:.5f,-.2f);
        assert(isfinite(out.l) && isfinite(out.r));
    }
}
static void tails(void)
{
    /* A numbered delay has no ordinary routes left. Its only listener
       is a rack effect. Compare its impulse to an ordinary connected delay. */
    static TsStereoFrame reference[48000];
    const TsStereoFrame zero={0};
    populated();
    ts_matrix_effect_default(&controls.effect[0],TS_SISTER_FX_DELAY,1);
    controls.row[17].matrix_gain[TS_MATRIX_MAIN]=0;
    controls.effect[0].a=.1f;
    assert(ts_matrix_effect_add(&controls,TS_MATRIX_FX_SPECTRAL)==16);
    assert(ts_rack_connect(&controls,17,ts_rack_port(17),0,1000));
    assert(ts_rack_connect(&controls,ts_rack_port(17),TS_MATRIX_MAIN,0,1000));
    restore(&controls);
    int heard=0;
    for(int i=0;i<48000;++i) {
        reference[i]=ts_matrix_effects_process(&fx,0,i?zero:(TsStereoFrame){.5f,-.3f},zero,1);
        if(i>0 && fabsf(reference[i].l)>.001f)heard=1;
    }
    assert(heard);
    restore(&controls);
    for(int i=0;i<48000;++i) {
        TsStereoFrame out=ts_matrix_effects_process(&fx,0,i?zero:(TsStereoFrame){.5f,-.3f},zero,0);
        assert(!memcmp(reference+i,&out,sizeof(out)));
    }
}
/* A wet-only delay distinguishes a return fader from merely multiplying
   the dry send. An impulse at zero gain can be heard later only in POST. */
typedef struct {TsStereoFrame samples[480];int pos;} TimelineDelay;
static TsStereoFrame delayed_return(void *opaque,int node,TsStereoFrame in)
{
    if(node!=TS_MATRIX_EFFECT_BASE)return in;
    TimelineDelay *d=opaque;TsStereoFrame out=d->samples[d->pos];
    d->samples[d->pos]=in;d->pos=(d->pos+1)%480;return out;
}
static void test_timeline_delay(int post)
{
    ts_matrix_default(&controls);controls.enabled=1;memset(live,0,sizeof(live));
    assert(ts_matrix_effect_add(&controls,TS_MATRIX_FX_PEDALBOARD)==0);
    assert(ts_fx_connect(&controls,TS_MATRIX_EFFECT_BASE,ts_matrix_output_destination(1),1000)==1);
    restore(&controls);
    TsMosaic *scene=ts_mosaic_create();assert(scene);scene->gain=1;scene->playing=1;
    TsMosaicEvent *e=ts_mosaic_add(scene,ts_mosaic_input_source(scene,1,2),0,0);assert(e);
    e->routing.post=post;e->fade_in=.02;e->duration=.04;
    e->output_route.matrix_gain[TS_MATRIX_EFFECT_BASE]=1000;
    TimelineDelay delay={0};
    for(int n=0;n<2400;++n){
        if(!(n%127))ts_mosaic_begin_block(scene,127);
        TsStereoFrame pulse={n==0 || n==1800?.5f:0,0};
        ts_mosaic_input_frame(&pulse,2);
        TsTimelineReturn wet;TsTimelineFrame frame={.capacity=1,.returns=&wet};
        TsSourceRouteMix sum={.timeline=&frame};
        ts_mosaic_read_routed(scene,48000,&sum);
        ts_matrix_process_sparse(&m,&sum,live,delayed_return,&delay);
        if(n==480)assert(fabsf(m.output[1].l-(post?.25f:0))<1e-5f);
        if(n==2280)assert(fabsf(m.output[1].l-(post?0:.5f))<1e-5f);
    }
    ts_mosaic_input_frame(NULL,0);ts_mosaic_free(scene);
}

/* Route the same live stereo pair through a wet-only 10 ms delay and
   directly to Main. A hardware-row leak would be audible at both ends
   and during the gap, even if the two card gains were correct. */
static TsStereoFrame input_at(int n)
{return (TsStereoFrame){.1f+.04f*sinf(n*.07f),-.08f+.03f*cosf(n*.13f)};}

static void test_wet_dry(int dry_first)
{
    ts_matrix_default(&controls);controls.enabled=1;memset(live,0,sizeof(live));
    assert(ts_matrix_effect_add(&controls,TS_MATRIX_FX_PEDALBOARD)==0);
    assert(ts_fx_connect(&controls,TS_MATRIX_EFFECT_BASE,TS_MATRIX_MAIN,1000)==1);
    restore(&controls);
    TsMosaic *scene=ts_mosaic_create();assert(scene);scene->gain=1;scene->playing=1;
    TsMosaicSource *input=ts_mosaic_input_source(scene,1,2);assert(input);
    TsMosaicEvent *wet=ts_mosaic_add(scene,input,dry_first?.05:0,0);
    TsMosaicEvent *dry=ts_mosaic_add(scene,input,dry_first?0:.05,0);
    assert(wet && dry);
    wet->duration=dry->duration=.15;wet->routing.post=1;
    wet->output_route.matrix_gain[TS_MATRIX_EFFECT_BASE]=1000;
    dry->output_route.matrix_gain[TS_MATRIX_MAIN]=1000;
    TimelineDelay delay={0};
    for(int n=0;n<11000;++n){
        if(!(n%127))ts_mosaic_begin_block(scene,127);
        live[0]=input_at(n);ts_mosaic_input_frame(live,2);
        TsTimelineReturn ret;TsTimelineFrame host={.capacity=1,.returns=&ret};
        TsSourceRouteMix sum={.timeline=&host};
        ts_mosaic_read_routed(scene,48000,&sum);
        ts_matrix_process_sparse(&m,&sum,live,delayed_return,&delay);
        TsStereoFrame out=m.output[0];
        if(n>=1200 && n<9400){
            float t=fminf(1,fmaxf(0,(n-2400)/4800.f));
            float d=dry_first?1-t:t;
            TsStereoFrame echo=n>=480+2400*dry_first?input_at(n-480):(TsStereoFrame){0};
            assert(fabsf(out.l-(d*live[0].l+(1-d)*echo.l))<.0002f);
            assert(fabsf(out.r-(d*live[0].r+(1-d)*echo.r))<.0002f);
        }else if(n>9800)assert(!out.l && !out.r);
    }
    ts_mosaic_input_frame(NULL,0);ts_mosaic_free(scene);
}

/* One stereo instrument through 20 actual pedalboard instances. Send
   each transparent board to a separate output so swapped or doubled
   paths are visible, including the transition across slots 16 and 17. */
static void input_pedalboards(int post)
{
    ts_matrix_default(&controls);controls.enabled=1;memset(live,0,sizeof(live));
    TsMosaic *scene=ts_mosaic_create();assert(scene);scene->gain=1;
    TsMosaicSource *input=ts_mosaic_input_source(scene,1,2);assert(input);
    for(int i=0;i<20;++i){
        int slot=ts_matrix_effect_add(&controls,TS_MATRIX_FX_PEDALBOARD);assert(slot==i);
        int port=ts_fx_port(slot);
        assert(ts_fx_connect(&controls,port,ts_matrix_output_destination(i+1),1000)==1);
        TsMosaicEvent *card=ts_mosaic_add(scene,input,.02*i,0);assert(card);card->duration=.03;
        card->routing.post=post;
        if(slot<TS_MATRIX_EFFECT_CAPACITY)card->output_route.matrix_gain[port]=1000;
        else assert(ts_source_fx_set(&card->output_route,ts_matrix_effect_at(&controls,slot)->id,0,1000));
    }
    restore(&controls);
    TsFxMixScratch *previous=ts_source_fx_bind(ts_rack_scratch(&fx));
    TsStereoFrame stereo={.25f,-.125f};ts_mosaic_input_frame(&stereo,2);scene->playing=1;
    for(int n=0;n<19680;++n){
        if(!(n%127))ts_mosaic_begin_block(scene,127);
        TsTimelineReturn wet[20];TsTimelineFrame host={.capacity=20,.returns=wet};
        TsSourceRouteMix sum={.timeline=&host};
        TsStereoFrame bus=ts_mosaic_read_routed(scene,48000,&sum);
        assert(host.count==(post?20u:0u));
        /* Full drive on the way in. Returns follow the overlap. */
        if(post && n==1200){
            assert(sum.graph[17].l==.25f && sum.graph[18].l==.25f);
            assert(fabsf(wet[0].gain-.5f)<1e-4f && fabsf(wet[1].gain-.5f)<1e-4f);
        }
        ts_matrix_process_sparse(&m,&sum,live,pass,NULL);
        assert(!bus.l && !bus.r && !m.output[0].l && !m.output[0].r);
        if(n<100 || n>=19580)continue;
        for(int j=0;j<20;++j){
            int at=n-960*j;
            float in=j?at/480.f:1.f,out=j<19?(1440-at)/480.f:1.f;
            float share=fmaxf(0,fminf(1,fminf(in,out)));
            assert(fabsf(m.output[j+1].l-.25f*share)<.0002f);
            assert(fabsf(m.output[j+1].r+.125f*share)<.0002f);
        }
    }
    ts_mosaic_input_frame(NULL,0);ts_source_fx_bind(previous);ts_mosaic_free(scene);
}
static void direct_sources(void)
{
    populated();memset(live,0,sizeof(live));
    assert(ts_matrix_effect_add(&controls,TS_MATRIX_FX_SPECTRAL)==16);
    int d=ts_fx_port(16);
    assert(ts_fx_connect(&controls,d,TS_MATRIX_MAIN,1000)==1);
    restore(&controls);
    TsFxMixScratch *scratch=ts_rack_scratch(&fx);assert(scratch);
    TsFxMixScratch *previous=ts_source_fx_bind(scratch);
    TsSourceRoute route={.matrix_enabled=TS_ROUTE_BUS_AND_SENDS,.pan=50};
    assert(ts_source_fx_set(&route,17,0,500));
    TsSourceRouteVoice v={0};ts_source_route_set(&v,route,48000);
    TsSourceRouteMix clean={0},bus={0},sum={0};
    TsStereoFrame dry=ts_source_route_frame(&v,(TsStereoFrame){.5f,-.25f},&clean);
    assert(dry.l==.25f && dry.r==-.25f && clean.fx_count==1);
    ts_source_route_add(&bus,&clean,.5f);ts_source_route_graph_copy(&sum,&bus);
    ts_source_route_graph_scale(&sum,.5f);
    ts_matrix_process_sparse(&m,&sum,live,pass,NULL);
    assert(m.output[0].l==.03125f && m.output[0].r==-.03125f);
    memset(&span,0,sizeof(span));
    for(int i=0;i<64;++i){
        for(int j=1;j<=80;++j){
            assert(ts_source_fx_set(&route,17,0,j));
            memset(&v,0,sizeof(v));ts_source_route_set(&v,route,48000);
            ts_source_route_frame(&v,(TsStereoFrame){.25f,-.125f},&span.sums[i]);
        }
        assert(span.sums[i].fx_count==80);
    }
    ts_matrix_process_span(&m,&span,64,block,NULL);
    for(int i=0;i<64;++i)assert(fabsf(span.result[i].output[0].l-.405f)<1e-6f);
    assert(ts_source_fx_bind(previous)==scratch);
    assert(ts_matrix_effect_add(&controls,TS_MATRIX_FX_MODULATOR)==17);
    TsMatrixEffectControls mod=*ts_matrix_effect_at(&controls,17);
    mod.modulation.map_count=1;
    mod.modulation.map[0]=(TsModMap){.target=17,.type=TS_MATRIX_FX_SPECTRAL,.field=TS_MOD_GAIN,.enabled=1,.low=0,.high=1};
    assert(ts_fx_set(&controls,17,&mod) && ts_mod_target(&controls,&mod.modulation.map[0])==16);
    roundtrip();restore(&copy);
    ts_matrix_modulation_begin(&fx);ts_matrix_modulation_end(&fx,64);
    assert(ts_matrix_modulation_phase(&fx,mod.id,0)>0);
    assert(ts_matrix_effect_add(&controls,TS_MATRIX_FX_SPECTRAL)==18);
    assert(ts_fx_connect(&controls,d,ts_fx_port(18),1000)==1);
    assert(ts_fx_connect(&controls,ts_fx_port(18),d,1000)==0);
    controls.feedback=1;
    assert(ts_fx_connect(&controls,ts_fx_port(18),d,1000)==1);
    assert(ts_fx_delayed(&controls,ts_fx_port(18),d) && ts_fx_gain(&controls,ts_fx_port(18),d)==500);
    roundtrip();assert(ts_fx_delayed(&copy,ts_fx_port(18),d));
    ts_matrix_cut_feedback(&copy);assert(!ts_fx_gain(&copy,ts_fx_port(18),d) && ts_fx_gain(&copy,d,ts_fx_port(18))==1000);
}
static uint64_t test_clock(void){static uint64_t ticks;return ++ticks;}
static void dynamic_profile(void)
{
    populated();
    assert(ts_matrix_effect_add(&controls,TS_MATRIX_FX_PEDALBOARD)==16);
    TsMatrixEffectControls v=*ts_matrix_effect_at(&controls,16);
    v.board.slot[0].type=TS_SISTER_FX_DISTORTION;v.board.slot[0].mix=.7f;
    v.board.slot[0].enabled=1;
    assert(ts_fx_set(&controls,16,&v));
    for(int i=17;i<=32;++i)assert(ts_matrix_effect_add(&controls,TS_MATRIX_FX_SPECTRAL)==i);
    assert(ts_fx_connect(&controls,17,ts_fx_port(16),1000)==1);
    assert(ts_fx_connect(&controls,ts_fx_port(16),ts_fx_port(32),1000)==1);
    assert(ts_fx_connect(&controls,ts_fx_port(32),TS_MATRIX_MAIN,1000)==1);
    restore(&controls);
    assert(ts_profile_init(test_clock,1000000));ts_profile_enable(1);
    for(int i=0;i<96;++i){
        ts_profile_lane_begin(1);frame(.1f,-.2f);ts_profile_lane_end(1);
    }
    TsProfileSnapshot p;ts_profile_snapshot(&p);
    assert(ts_profile_card_count()>=33 && p.effect[0].samples==0);
    TsProfileEffectValue b=ts_profile_card_read(&p,16),e=ts_profile_card_read(&p,32);
    assert(b.identity.id==17 && b.blocks.ticks && e.identity.id==33 && e.blocks.ticks);
    TsProfileChildValue child=ts_profile_child_read(&p,17*TS_PROFILE_BOARD_SLOTS);
    assert(child.board==17 && child.effect.samples && !p.child[0].effect.samples);
    char report[16384];ts_profile_report(report,sizeof(report));
    assert(strstr(report,"#33 SPECTRAL RETURN") && strstr(report,"BOARD #17"));
    ts_profile_reset();ts_profile_snapshot(&p);
    assert(!ts_profile_card_read(&p,16).samples && !ts_profile_card_read(&p,32).samples);
    ts_profile_enable(0);
}
#include "test_attraction.inc"
#include "test_negative_space.inc"
int main(void)
{
    ts_matrix_effects_init(&fx);
    insert_and_image();graph();growth();audio_types();tails();direct_sources();test_timeline_delay(0);test_timeline_delay(1);test_wet_dry(0);test_wet_dry(1);input_pedalboards(0);input_pedalboards(1);dynamic_profile();attraction_audio();attraction_routing();
    negative_audio();negative_routing();
    ts_matrix_effects_free(&fx);
    puts("Dynamic FX routing, spans, image release, 129 cards, audio types, delay tails and recall passed");
    return 0;
}
