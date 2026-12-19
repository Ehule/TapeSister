/* Measure the audio independently of the meter by putting the two voices
   on opposite channels. This exercises real input, not the study oscillators. */
static void attraction_audio(void)
{
    TsStereoFrame zero={0},last={0};TsAttractionMeter met;
    ts_matrix_default(&controls);controls.enabled=1;
    assert(ts_matrix_effect_add(&controls,TS_MATRIX_FX_ATTRACTION)==0);
    TsMatrixEffectControls *c=&controls.effect[0];
    assert(ts_attraction_valid(&c->attraction) && !c->attraction.pair && !c->attraction.pull);
    assert(ts_fx_active(&controls,ts_fx_key(ts_fx_port(0))));
    for(int i=0;i<3;i++)assert(ts_mod_field_available(c,0,i));
    assert(ts_matrix_read(&controls,"Matrix.Attraction0","1,1100,150,1,1,1,2,40,-13")<0);
    assert(ts_matrix_read(&controls,"Matrix.Attraction0","1,1100,150,1,1,1,2,40,0,")<0);
    assert(ts_matrix_read(&controls,"Matrix.Attraction0","2,1100,150,1,1,1,2,40,0")<0);
    assert(ts_matrix_read(&controls,"Matrix.Attraction0","1,1100,150,1,1,1,2,400,0")<0);
    restore(&controls);
    for(int i=0;i<4800;i++)ts_matrix_effects_process(&fx,0,zero,zero,1);
    assert(!ts_matrix_attraction_meter(&fx,0,c->id+1,&met));
    double first[2]={0},final[2]={0};int cycles[2]={0};
    for(int i=-12000;i<=13*48000;i++){
        if(!i){c->attraction.pull=1;commit();}
        TsStereoFrame a={.25*sin(6.283185307179586*110*i/48000),0};
        TsStereoFrame b={0,.25*sin(6.283185307179586*111.5*i/48000)};
        TsStereoFrame y=ts_matrix_effects_process(&fx,0,a,b,1);
        assert(y.l==a.l && isfinite(y.r));
        if(i<0)assert(y.r==b.r);
        if(!i || i==6*48000 || i==12*48000){
            assert(ts_matrix_attraction_meter(&fx,0,c->id,&met) && met.in_range);
            assert(fabsf(met.input[0]-110)<.01 && fabsf(met.input[1]-111.5)<.01);
            assert(fabsf(met.output[1]-(111.5-i*(1.5/(12*48000))))<.03);
            assert(fabsf(met.progress-i/(12.f*48000))<.001f);
        }
        for(int k=0;k<2;k++)if(i>12*48000+4800){
            float prev=k?last.r:last.l,x=k?y.r:y.l;
            if(prev<0 && x>=0){
                final[k]=i-x/(x-prev);if(!cycles[k]++)first[k]=final[k];
            }
        }
        last=y;
    }
    for(int k=0;k<2;k++){
        assert(cycles[k]>90);
        assert(fabs(48000.*(cycles[k]-1)/(final[k]-first[k])-110)<.02);
    }
    for(int i=0;i<9600;i++)last=ts_matrix_effects_process(&fx,0,(TsStereoFrame){.15f,0},zero,1);
    assert(ts_matrix_attraction_meter(&fx,0,c->id,&met) && !met.in_range && !met.progress);
    assert(last.l==.15f && !last.r);

    /* The built-in pair is opt-in, bypass restores both wired inputs. */
    c->attraction.pair=1;c->attraction.move=TS_ATTRACT_BOTH;c->b=.005f;c->c=.1f;commit();
    double power=0;
    for(int i=0;i<24000;i++){last=ts_matrix_effects_process(&fx,0,zero,zero,1);power+=last.l*last.l;}
    assert(power>10 && ts_matrix_attraction_meter(&fx,0,c->id,&met));
    assert(fabsf(met.output[0]-110.5)<.005 && fabsf(met.output[1]-111)<.005);
    c->attraction.pull=0;commit();
    for(int i=0;i<9600;i++){
        TsStereoFrame y=ts_matrix_effects_process(&fx,0,zero,zero,1);
        assert(fabsf(last.l-y.l)<.01f);last=y;
    }
    assert(ts_matrix_attraction_meter(&fx,0,c->id,&met) && !met.progress);
    assert(fabsf(met.output[1]-111.5)<.001f && fabsf(met.output[0]-110)<.001f);
    /* With 0.70 s of free phase behind the oscillators, a 0.60 s linear
       glide would end half a cycle out of phase. Require a stable, audible
       unison even when there is too little time for pitch correction. */
    c->attraction.move=TS_ATTRACT_B;c->attraction.pull=1;c->b=.01f;c->c=0;commit();
    power=0;
    for(int i=0;i<43200;i++){
        last=ts_matrix_effects_process(&fx,0,zero,zero,1);
        if(i>=38400)power+=last.l*last.l;
    }
    assert(ts_matrix_attraction_meter(&fx,0,c->id,&met) && met.progress==1);
    assert(fabsf(met.output[1]-110)<.001f && power>100);
    c->b=.005f;
    c->attraction.interval=-12;c->attraction.move=TS_ATTRACT_A;
    c->attraction.pull=1;c->attraction.range=0;c->c=0;commit();
    for(int i=0;i<24000;i++)ts_matrix_effects_process(&fx,0,zero,zero,1);
    assert(ts_matrix_attraction_meter(&fx,0,c->id,&met) && !met.in_range && met.output[0]==110);
    c->attraction.range=3;c->attraction.carve=70;commit();
    for(int i=0;i<24000;i++)ts_matrix_effects_process(&fx,0,zero,zero,1);
    assert(ts_matrix_attraction_meter(&fx,0,c->id,&met) && met.in_range);
    assert(fabsf(met.output[0]-223)<.01 && met.output[1]==111.5f);
    c->enabled=0;commit();
    for(int i=0;i<4800;i++)last=ts_matrix_effects_process(&fx,0,(TsStereoFrame){.2f,0},(TsStereoFrame){0,.1f},1);
    assert(last.l==.2f && last.r==.1f);
}

static void attraction_routing(void)
{
    ts_matrix_default(&controls);controls.enabled=1;
    assert(ts_matrix_effect_add(&controls,TS_MATRIX_FX_ATTRACTION)==0);
    for(int i=1;i<16;i++)assert(ts_matrix_effect_add(&controls,TS_MATRIX_FX_SPECTRAL)==i);
    assert(ts_matrix_effect_add(&controls,TS_MATRIX_FX_ATTRACTION)==16);
    int port=ts_fx_port(16),key=ts_fx_key(port);
    assert(ts_fx_active(&controls,key) && ts_fx_active(&controls,port));
    TsMatrixEffectControls v=*ts_matrix_effect_at(&controls,16);
    v.attraction=(TsAttractionControls){1103,177,0,1,TS_ATTRACT_BOTH,2,67,-5};
    assert(ts_fx_set(&controls,16,&v));controls.effect[0].attraction=v.attraction;
    controls.effect[0].attraction.base10=2110;controls.effect[0].attraction.pair=1;
    assert(ts_fx_connect(&controls,7,port,500)==1);
    assert(ts_fx_connect(&controls,7,key,250)==1);
    assert(ts_fx_connect(&controls,port,TS_MATRIX_MAIN,1000)==1);
    roundtrip();
    assert(!memcmp(&copy.effect[0].attraction,&controls.effect[0].attraction,sizeof v.attraction));
    assert(!memcmp(&ts_matrix_effect_at(&copy,16)->attraction,&v.attraction,sizeof v.attraction));
    restore(&copy);
    TsStereoFrame y=frame(.25f,-.125f);
    assert(fabsf(y.l-.1875f)<.00001 && fabsf(y.r+.09375f)<.00001);
    TsAttractionMeter met;assert(ts_matrix_attraction_meter(&fx,16,v.id,&met));
    assert(!met.in_range && !met.progress);
    v.attraction.pair=1;v.attraction.pull=0;
    assert(ts_fx_set(&controls,16,&v));commit();
    for(int i=0;i<4800;i++)frame(0,0);
    assert(ts_matrix_attraction_meter(&fx,16,v.id,&met));
    assert(fabsf(met.input[0]-110.3f)<.001 && fabsf(met.input[1]-112.07f)<.001);
}
