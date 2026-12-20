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
    assert(l>150 && r<l*1e-7 && c->negative.influence==100);
    /* A rejected frequency in B should reopen in linear amplitude, with
       no dry A contribution and the same analysis latency. */
    for(int amount=0;amount<=100;amount+=25){
        c->negative.influence=(uint16_t)amount;commit();
        double signal=0,residual=0;
        for(int i=0;i<16384;i++){
            TsStereoFrame b=ns_test_tone(i,3000);
            TsStereoFrame y=ts_matrix_effects_process(&fx,0,ns_test_tone(i,375),b,1);
            if(i<8192)continue;
            float ref=ns_test_tone(i-TS_NS_WINDOW,3000).l,expected=(1-.01f*amount)*ref;
            signal+=ref*ref;
            residual+=(y.l-expected)*(y.l-expected)+(y.r+expected)*(y.r+expected);
        }
        assert(signal>1 && residual<1e-7*signal);
    }
    c->negative.freeze=1;commit();
    for(int i=0;i<24000;i++){
        TsStereoFrame a=ns_test_tone(i,375);
        ts_matrix_effects_process(&fx,0,i?zero:a,a,1);
    }
    assert(ts_matrix_negative_meter(&fx,0,c->id,&met) && met.held);
    /* Keep the frozen shape across an empty external window. Let the
       overlap tail finish. No stale medium or output may be displayed. */
    for(int i=0;i<8192;i++){
        TsStereoFrame y=ts_matrix_effects_process(&fx,0,zero,zero,1);
        if(i>2*TS_NS_WINDOW)assert(y.l==0 && y.r==0);
    }
    assert(ts_matrix_negative_meter(&fx,0,c->id,&met) && met.held && !met.medium_present);
    int seen=0;
    for(int i=0;i<TS_NS_BANDS;i++){
        if(met.mask[i]>0)seen=1;
        assert(!met.material[i] && !met.result[i]);
    }
    assert(seen);
    c->negative.influence=0;c->negative.invert=1;commit();
    for(int i=0;i<8192;i++){
        TsStereoFrame y=ts_matrix_effects_process(&fx,0,zero,ns_test_tone(i,375),1);
        if(i>2*TS_NS_WINDOW)assert(fabsf(y.l-ns_test_tone(i-TS_NS_WINDOW,375).l)<1e-4f);
    }
    c->negative.freeze=0;c->negative.invert=0;c->negative.influence=100;commit();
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
    v.negative.influence=37;
    v.negative.cycle_ds=777;v.negative.exposure=1;v.negative.contrast=75;v.c=.45f;
    assert(ts_fx_set(&controls,16,&v));
    int port=ts_fx_port(16);
    assert(ts_fx_connect(&controls,7,port,1000)==1);
    assert(ts_fx_connect(&controls,7,ts_fx_key(port),1000)==1);
    assert(ts_fx_connect(&controls,port,TS_MATRIX_MAIN,1000)==1);
    roundtrip();
    assert(!memcmp(&copy.effect[0].negative,&controls.effect[0].negative,sizeof v.negative));
    /* V1 remains the on-disk default. V2 requires one bounded influence. */
    char base[240]="2,180,110,0,0,12,50,0,0";
    for(int j=0;j<TS_NS_POINTS;j++)strcat(base,",0");
    char value[256];
    const char *bad[]={"",",101",",-1",",75,25",",3x"};
    for(int j=0;j<5;j++){
        snprintf(value,sizeof value,"%s%s",base,bad[j]);
        assert(ts_matrix_read(&copy,"Matrix.NegativeSpace0",value)==-1);
    }
    assert(copy.effect[0].negative.influence==100);
    v.negative.influence=101;assert(!ts_matrix_effect_valid(&v));v.negative.influence=37;
    assert(!memcmp(&ts_matrix_effect_at(&copy,16)->negative,&v.negative,sizeof v.negative));
    restore(&copy);
    double power=0;
    for(int i=0;i<16000;i++){TsStereoFrame y=frame(ns_test_tone(i,750).l,0);power+=y.l*y.l;}
    TsNegativeMeter met;
    assert(power>10 && ts_matrix_negative_meter(&fx,16,v.id,&met) && met.shape_present && met.medium_present);
}
