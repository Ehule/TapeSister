/* Exercises the public card, including the rack path, without an SDL device. */
static TsStereoFrame ns_test_tone(int i,float hz)
{
    float x=.25f*sinf(6.28318530718f*hz*(i%48000)/48000);
    return (TsStereoFrame){x,-x};
}
static void negative_audio(void)
{
    ts_matrix_default(&controls);controls.enabled=1;
    assert(ts_matrix_effect_add(&controls,TS_MATRIX_FX_NEGATIVE_SPACE)==0);
    TsMatrixEffectControls *c=&controls.effect[0];
    assert(ts_fx_active(&controls,ts_fx_key(ts_fx_port(0))));
    for(int i=0;i<3;i++)assert(ts_mod_field_available(c,0,i));
    assert(ts_matrix_read(&controls,"Matrix.NegativeSpace0","1,180,110,0,0,0,0,0,0")<0);
    TsStereoFrame zero={0};TsNegativeMeter met;
    c->negative.medium=TS_NS_EXTERNAL;c->negative.exposure=0;c->b=0;
    restore(&controls);
    assert(!ts_matrix_negative_meter(&fx,0,c->id+1,&met));
    for(int i=0;i<12000;i++){
        TsStereoFrame y=ts_matrix_effects_process(&fx,0,ns_test_tone(i,375),zero,1);
        assert(y.l==0 && y.r==0);
    }
    /* Anti-phase reference, a matching tone only on the left, and a
       missing band on the right. The key must never leak into the mix. */
    double l=0,r=0;
    for(int i=0;i<24000;i++){
        TsStereoFrame a=ns_test_tone(i,375),b=ns_test_tone(i,3000);
        TsStereoFrame y=ts_matrix_effects_process(&fx,0,a,(TsStereoFrame){a.l,b.l},1);
        if(i>12000){l+=y.l*y.l;r+=y.r*y.r;}
    }
    assert(l>150 && r<l*1e-7);
    c->negative.freeze=1;commit();
    for(int i=0;i<24000;i++){
        TsStereoFrame a=ns_test_tone(i,375);
        ts_matrix_effects_process(&fx,0,i?zero:a,a,1);
    }
    assert(ts_matrix_negative_meter(&fx,0,c->id,&met) && met.held);
    c->negative.freeze=0;commit();
    for(int i=0;i<24000;i++){
        TsStereoFrame y=ts_matrix_effects_process(&fx,0,zero,ns_test_tone(i,375),1);
        if(i>20000)assert(fabsf(y.l)+fabsf(y.r)<.00001f);
    }
    /* An open shape must reproduce the carrier, including its phase, at
       one window of latency. Use a non-integral number of cycles per hop. */
    c->negative.shape=TS_NS_OPEN;restore(&controls);
    for(int i=0;i<16000;i++){
        TsStereoFrame y=ts_matrix_effects_process(&fx,0,zero,ns_test_tone(i,718),1);
        if(i>8192){
            float ref=ns_test_tone(i-TS_NS_WINDOW,718).l;
            assert(fabsf(y.l-ref)<.0001f && fabsf(y.r+ref)<.0001f);
        }
    }
    /* Direct generation needs only an output. The same seed and control
       clock must give the same samples for scalar and span processing. */
    c->negative.shape=TS_NS_STORM;c->negative.cycle_ds=5;c->c=1;
    for(int color=0;color<TS_NS_EXTERNAL;color++){
        c->negative.medium=color;restore(&controls);
        float lo=1,hi=0;double power=0;
        TsStereoFrame reference[64],silence[64]={{0}},out[64];
        for(int i=0;i<24000;i++){
            TsStereoFrame y=ts_matrix_effects_process(&fx,0,zero,zero,1);
            assert(isfinite(y.l) && isfinite(y.r));power+=y.l*y.l;
            if(i>=8192 && i<8256)reference[i-8192]=y;
            if((i%512)==511){
                assert(ts_matrix_negative_meter(&fx,0,c->id,&met));
                lo=fminf(lo,met.resolution);hi=fmaxf(hi,met.resolution);
            }
        }
        assert(power>2 && lo<.02f && hi>.98f);
        restore(&controls);
        for(int j=0;j<=8192;j+=64)ts_matrix_effects_process_span(&fx,0,silence,silence,out,64,1);
        assert(!memcmp(reference,out,sizeof out));
    }
    c->enabled=0;restore(&controls);
    TsStereoFrame y=ts_matrix_effects_process(&fx,0,(TsStereoFrame){.1f,.2f},zero,1);
    assert(y.l==.1f && y.r==.2f);
}
static void negative_routing(void)
{
    ts_matrix_default(&controls);controls.enabled=1;
    for(int i=0;i<=16;i++)assert(ts_matrix_effect_add(&controls,i && i<16?TS_MATRIX_FX_SPECTRAL:TS_MATRIX_FX_NEGATIVE_SPACE)==i);
    controls.effect[0].negative.shape=TS_NS_STORM;
    controls.effect[0].negative.erosion[13]=34;
    TsMatrixEffectControls v=*ts_matrix_effect_at(&controls,16);
    v.negative.medium=TS_NS_EXTERNAL;v.negative.erosion[8]=42;v.negative.root_hz=73;
    v.negative.cycle_ds=777;v.negative.exposure=1;v.negative.contrast=75;v.c=.45f;
    assert(ts_fx_set(&controls,16,&v));
    int port=ts_fx_port(16);
    assert(ts_fx_connect(&controls,7,port,1000)==1);
    assert(ts_fx_connect(&controls,7,ts_fx_key(port),1000)==1);
    assert(ts_fx_connect(&controls,port,TS_MATRIX_MAIN,1000)==1);
    roundtrip();
    assert(!memcmp(&copy.effect[0].negative,&controls.effect[0].negative,sizeof v.negative));
    assert(!memcmp(&ts_matrix_effect_at(&copy,16)->negative,&v.negative,sizeof v.negative));
    restore(&copy);
    double power=0;
    for(int i=0;i<16000;i++){TsStereoFrame y=frame(ns_test_tone(i,750).l,0);power+=y.l*y.l;}
    TsNegativeMeter met;
    assert(power>10 && ts_matrix_negative_meter(&fx,16,v.id,&met) && met.shape_present && met.medium_present);
}
