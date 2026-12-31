/* Synthetic hardware frames, without a device or an audio file. */
static TsSourceRouteMix input_at(TsMosaic *m,double time)
{
    TsSourceRouteMix mix;
    ts_mosaic_seek(m,time-.010);m->playing=1;ts_mosaic_begin_block(m,11);
    for(int n=0;n<=10;++n){
        mix=(TsSourceRouteMix){0};
        TsStereoFrame bus=ts_mosaic_read_routed(m,1000,&mix);
        assert(!bus.l && !bus.r);
    }
    return mix;
}
static void test_mosaic_inputs(void)
{
    TsMosaic *m=ts_mosaic_create();assert(m);m->gain=1;
    assert(!ts_mosaic_input_source(m,0,1) && !ts_mosaic_input_source(m,256,1));
    assert(!ts_mosaic_input_source(m,2,2) && !ts_mosaic_input_source(m,255,2));
    assert(!ts_mosaic_input_source(m,1,0) && !ts_mosaic_input_source(m,1,3));
    TsMosaicSource *in=ts_mosaic_input_source(m,1,2);assert(in && !in->sample.data);
    assert(in==ts_mosaic_input_source(m,1,2));
    /* Deliberately author the later card first. */
    TsMosaicEvent *b=ts_mosaic_add(m,in,1,120);assert(b && !ts_mosaic_input_patched(b));
    TsMosaicEvent *a=ts_mosaic_copy(m,b->id,0,0);assert(a);
    assert(!strcmp(b->name,"IN 1/2 A") && !strcmp(a->name,"IN 1/2 B"));
    a->duration=b->duration=2;
    a->output_route.matrix_gain[TS_MATRIX_BOARD]=1000;
    b->output_route.matrix_gain[TS_MATRIX_PRISM]=1000;
    assert(ts_mosaic_input_patched(a) && ts_mosaic_end(m)==3);
    TsStereoFrame pairs[TS_AUDIO_PAIR_CAPACITY]={{.4f,-.2f},{.6f,.1f}};
    ts_mosaic_input_frame(pairs,4);m->playing=1;
    /* Membership changes in the middle of blocks, with no bus double. */
    for(int n=0;n<3000;++n){
        if(n%97==0)ts_mosaic_begin_block(m,97);
        TsSourceRouteMix mix={0};TsStereoFrame bus=ts_mosaic_read_routed(m,1000,&mix);
        assert(bus.l==0 && bus.r==0);
        if(n<5 || n>=2998)continue;
        float t=fmaxf(0,fminf(1,(n-1000)/1000.f));
        assert(fabsf(mix.graph[TS_MATRIX_BOARD].l-.4f*(1-t))<.0005f);
        assert(fabsf(mix.graph[TS_MATRIX_PRISM].r+.2f*t)<.0005f);
        assert(fabsf(mix.reference.l-.4f)<.0005f);
    }
    TsSourceRouteMix mix=input_at(m,1.25);
    assert(fabsf(mix.graph[TS_MATRIX_BOARD].l-.3f)<1e-5f && fabsf(mix.graph[TS_MATRIX_PRISM].l-.1f)<1e-5f);
    b->muted=1;mix=input_at(m,1.75);
    assert(mix.graph[TS_MATRIX_BOARD].l==.4f && !mix.graph[TS_MATRIX_PRISM].l);
    b->muted=0;b->solo=1;mix=input_at(m,1.25);
    assert(mix.graph[TS_MATRIX_PRISM].l==.4f && !mix.graph[TS_MATRIX_BOARD].l);b->solo=0;
    /* The mono lane, even on the same connector, has its own envelope. */
    TsMosaicEvent *mono=ts_mosaic_add(m,ts_mosaic_input_source(m,2,1),1,240);assert(mono);
    mono->output_route.matrix_gain[TS_MATRIX_MAIN]=1000;mono->duration=2;
    mix=input_at(m,1.5);
    assert(mix.graph[TS_MATRIX_MAIN].l==-.2f && mix.graph[TS_MATRIX_MAIN].r==-.2f);
    assert(fabsf(mix.graph[TS_MATRIX_PRISM].l-.2f)<1e-5f);
    mono->gain=.5f;mono->pan=-1;mono->fade_in=1;mix=input_at(m,1.5);
    assert(fabsf(mix.graph[TS_MATRIX_MAIN].l+.05f)<1e-5f && mix.graph[TS_MATRIX_MAIN].r==0);
    ts_mosaic_input_frame(pairs,1);mix=input_at(m,1.25);assert(!mix.reference.l && !mix.reference.r);
    ts_mosaic_input_frame(NULL,0);mix=input_at(m,1.25);assert(!mix.reference.l && !mix.reference.r);
    ts_mosaic_input_frame(pairs,4);
    /* Nested and coincident windows, followed by an actual gap. */
    b->start=.5;b->duration=1;
    TsMosaicEvent *c=ts_mosaic_copy(m,b->id,.5,360);assert(c);
    c->output_route.matrix_gain[TS_MATRIX_PRISM]=0;c->output_route.matrix_gain[TS_MATRIX_EQ]=1000;
    for(int i=0;i<3;++i){
        mix=input_at(m,.75+i*.25);float expected=i==1?.2f:.1f;
        assert(fabsf(mix.graph[TS_MATRIX_PRISM].l-expected)<1e-5f);
        assert(fabsf(mix.graph[TS_MATRIX_EQ].l-expected)<1e-5f);
        assert(fabsf(mix.graph[TS_MATRIX_BOARD].l+2*expected-.4f)<1e-5f);
    }
    mono->start=3;mix=input_at(m,2.5);assert(!mix.reference.l && !mix.reference.r);
    ts_mosaic_audition(m,a->id);assert(!m->audition_id);
    m->playing=0;ts_mosaic_begin_block(m,8);
    for(int i=0;i<8;++i){mix=(TsSourceRouteMix){0};ts_mosaic_read_routed(m,1000,&mix);}
    assert(mix.reference.l==0 && mix.reference.r==0);
    ts_mosaic_input_frame(NULL,0);ts_mosaic_free(m);
}
static void test_input_storage(void)
{
    TsMosaic *m=ts_mosaic_create(),*loaded=ts_mosaic_create();assert(m && loaded);m->gain=1;
    TsMosaicSource *s=ts_mosaic_input_source(m,255,1);assert(s);
    TsStereoFrame frame[TS_AUDIO_PAIR_CAPACITY]={0};frame[127].l=.5f;
    for(int j=0;j<20;++j){
        TsMosaicEvent *e=ts_mosaic_add(m,s,j,0);assert(e);e->duration=1.5;
        assert(ts_source_fx_set(&e->output_route,1+j,0,1000));
    }
    assert(!strcmp(m->events[19].name,"IN 255 T"));
    char error[160];const char *dir="mosaic-input-storage";MKDIR(dir);
    assert(ts_mosaic_save(m,dir,error,sizeof(error)));
    assert(!fopen("mosaic-input-storage/mosaic-000.wav","rb"));
    assert(ts_mosaic_load(loaded,dir,error,sizeof(error)) && ts_mosaic_hash(loaded)==ts_mosaic_hash(m));
    assert(!loaded->playing && !loaded->sources->sample.data && !loaded->sources->next);
    ts_mosaic_input_frame(frame,255);
    TsSourceRouteMix mix=input_at(loaded,19.25);assert(mix.fx_count==2);
    for(unsigned j=0;j<2;++j){
        const TsFxContribution *c=ts_source_fx_frame(&mix,j);assert(c && c->sends->send[0].id==19+j);
        assert(fabsf(c->frame.l-.25f)<1e-5f && c->frame.l==c->frame.r);
    }
    ts_mosaic_input_frame(NULL,0);
    uint64_t before=ts_mosaic_hash(loaded);
    FILE *f=fopen("mosaic-input-storage/mosaic.tsm","r+b");assert(f);char line[4096];long at=0;
    while(fgets(line,sizeof(line),f) && strncmp(line,"INPUT ",6))at=ftell(f);
    assert(!fseek(f,at,SEEK_SET) && fputs("INPUT 255 2\n",f)>=0 && !fclose(f));
    assert(!ts_mosaic_load(loaded,dir,error,sizeof(error)) && ts_mosaic_hash(loaded)==before);
    remove("mosaic-input-storage/mosaic.tsm");RMDIR(dir);ts_mosaic_free(m);ts_mosaic_free(loaded);
}

static void test_routing_curves(void)
{
    TsMosaic *m=ts_mosaic_create();assert(m);m->gain=1;
    TsMosaicEvent *a=ts_mosaic_add(m,ts_mosaic_input_source(m,1,2),0,0);
    TsMosaicEvent *b=ts_mosaic_add(m,ts_mosaic_input_source(m,3,2),1,0);
    TsMosaicEvent *c=ts_mosaic_add(m,ts_mosaic_input_source(m,5,2),0,0);
    a->duration=b->duration=2;
    a->output_route.matrix_gain[17]=b->output_route.matrix_gain[18]=c->output_route.matrix_gain[19]=1000;
    TsStereoFrame pairs[]={{.5f,-.25f},{-.25f,.5f},{.1f,-.2f}};
    ts_mosaic_input_frame(pairs,6);
    TsSourceRouteMix mix=input_at(m,1.5);
    assert(mix.graph[17].l==.5f && mix.graph[18].l==-.25f);
    a->routing.group=b->routing.group=7;
    const float expected[]={.25f,.38268343f,.03205860f,.15625f,192/255.f};
    b->routing.draw[16]=192;b->routing.draw[32]=96;b->routing.draw[64]=255;
    for(int shape=0;shape<=TS_FADE_DRAW;++shape){
        b->routing.curve=shape;
        mix=input_at(m,1.25);
        float in=expected[shape],out=shape==TS_FADE_POWER?.92387953f:1-in;
        assert(fabsf(mix.graph[17].l-.5f*out)<1e-5f && fabsf(mix.graph[18].r-.5f*in)<1e-5f);
        assert(mix.graph[19].l==.1f && mix.graph[19].r==-.2f);
        uint8_t band[TS_MOSAIC_EVENTS]={0};ts_mosaic_input_plot(m,0,1.25,.001,1,band);
        assert(band[1]==(uint8_t)(255*in+.5f));
    }
    mix=input_at(m,1.5);assert(fabsf(mix.graph[18].r-.5f*96/255)<1e-5f);
    b->routing.post=1;assert(ts_mosaic_post_target(m,b,NULL));
    c->output_route.matrix_gain[18]=1000;assert(!ts_mosaic_post_target(m,b,NULL));
    c->output_route.matrix_gain[18]=0;
    TsMosaicEvent *tiles=ts_mosaic_add(m,ts_mosaic_input_source(m,TS_MOSAIC_TILES,2),0,0);
    assert(tiles);tiles->output_route.matrix_gain[20]=1000;
    TsTimelineReturn wet[4];TsTimelineFrame host={.tiles={.3f,-.2f},.returns=wet,.capacity=4};
    ts_mosaic_seek(m,1.49);m->playing=1;ts_mosaic_begin_block(m,11);
    for(int i=0;i<11;++i){
        host.count=0;mix=(TsSourceRouteMix){.timeline=&host};ts_mosaic_read_routed(m,1000,&mix);
    }
    assert(host.tiles_taken && mix.graph[20].l==.3f && mix.graph[20].r==-.2f);
    assert(host.count==1 && mix.graph[18].r==.5f && fabsf(wet[0].gain-96/255.f)<1e-5f);
    ts_mosaic_input_frame(NULL,0);
    char error[160];const char *dir="mosaic-routing-storage";MKDIR(dir);
    TsMosaic *loaded=ts_mosaic_create();
    assert(ts_mosaic_save(m,dir,error,sizeof(error)) && ts_mosaic_load(loaded,dir,error,sizeof(error)));
    assert(ts_mosaic_hash(loaded)==ts_mosaic_hash(m));
    assert(!memcmp(&loaded->events[1].routing,&b->routing,sizeof(b->routing)));
    assert(loaded->events[3].source->input_first==TS_MOSAIC_TILES);
    uint64_t before=ts_mosaic_hash(loaded);
    FILE *f=fopen("mosaic-routing-storage/mosaic.tsm","r+b");assert(f);char line[4096];long at=0;
    while(fgets(line,sizeof(line),f) && strncmp(line,"ROUTING ",8))at=ftell(f);
    assert(!fseek(f,at,SEEK_SET) && fputs("ROUTING 0 0 9 ",f)>=0 && !fclose(f));
    assert(!ts_mosaic_load(loaded,dir,error,sizeof(error)) && ts_mosaic_hash(loaded)==before);
    remove("mosaic-routing-storage/mosaic.tsm");RMDIR(dir);ts_mosaic_free(m);ts_mosaic_free(loaded);
}

/* Compare the sum of both paths with an independent uninterrupted voice,
   across multiple wraps, including an INF player scheduled after the inputs. */
static void test_card_tap(int live)
{
    TsMosaic *m=live_fixture(),*ref=live_fixture();
    TsMosaicEvent *feed=&m->events[0],*original=&ref->events[0];
    feed->live=original->live=live;feed->looping=original->looping=!live;
    feed->duration=original->duration=live?.25:3.4;
    feed->gain=original->gain=.68f;feed->pan=original->pan=.4f;
    TsMosaicSource *src=ts_mosaic_input_source(m,TS_MOSAIC_CARD,2);assert(src);
    TsMosaicEvent *a=ts_mosaic_add(m,src,0,0);a->duration=2;
    a->routing.donor=feed->id;a->output_route.matrix_gain[17]=1000;
    TsMosaicEvent *b=ts_mosaic_copy(m,a->id,1,0);assert(b);b->duration=2.5;
    b->output_route.matrix_gain[17]=0;b->output_route.matrix_gain[18]=1000;
    /* Put the source last and let the same timeline launch it normally. */
    m->events[3]=*feed;*feed=(TsMosaicEvent){0};feed=&m->events[3];
    if(live)original->duration=3.5;
    m->playing=ref->playing=1;double energy=0;
    for(int n=0;n<3400;++n){
        if(n%127==0){ts_mosaic_begin_block(m,127);ts_mosaic_begin_block(ref,127);}
        TsTimelineFrame host={0};TsSourceRouteMix mix={.timeline=&host};
        TsStereoFrame dry=ts_mosaic_read_routed(m,1000,&mix),raw=ts_mosaic_read(ref,1000);
        assert(!dry.l && !dry.r);
        float share=fmaxf(0,fminf(1,n/1000.f-1));
        assert(fabsf(mix.graph[17].l-raw.l*(1-share))<.00001f);
        assert(fabsf(mix.graph[18].r-raw.r*share)<.00001f);
        energy+=fabs(raw.r);
    }
    assert(energy>25);
    if(live){
        char error[160];const char *dir="mosaic-route-loop";MKDIR(dir);
        TsMosaic *loaded=ts_mosaic_create();
        assert(ts_mosaic_save(m,dir,error,sizeof(error)) && ts_mosaic_load(loaded,dir,error,sizeof(error)));
        TsMosaicEvent *card=ts_mosaic_find(loaded,a->id);
        assert(card && card->routing.donor==feed->id && ts_mosaic_find(loaded,card->routing.donor)->live);
        ts_mosaic_free(loaded);remove("mosaic-route-loop/mosaic.tsm");remove("mosaic-route-loop/mosaic-001.wav");RMDIR(dir);
    }
    feed->muted=1;
    for(int i=0;i<12;++i){
        TsTimelineFrame host={0};TsSourceRouteMix mix={.timeline=&host};
        ts_mosaic_read_routed(m,1000,&mix);
        if(i>6)assert(!mix.graph[18].l && !mix.graph[18].r);
    }
    ts_mosaic_free(ref);ts_mosaic_free(m);
}
