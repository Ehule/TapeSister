#include "../src/main_sdl_behavior_analysis.inc"

static void sampled_playback(void)
{
    setup(0);
    static float pulse[48000];
    for(int i=9600;i<19200;i++)pulse[i]=.8f;
    for(int i=33600;i<38400;i++)pulse[i]=.4f;
    TsSample source={.data=pulse,.channels=1,.frames=48000,.sample_rate=48000};
    static BehaviorPassage p;
    assert(behavior_read(&p,&source,0,source.frames));
    TsModControls *m=&c.effect[0].modulation;
    behavior_curve(&m->lane[0],&p,1,0,p.bins,0,0);
    assert(ts_matrix_valid(&c));
    FILE *file=tmpfile();assert(file && ts_matrix_write(file,&c));rewind(file);
    ts_matrix_default(&loaded);
    char line[4096];
    while(fgets(line,sizeof line,file)){
        line[strcspn(line,"\r\n")]=0;
        char *eq=strchr(line,'=');assert(eq);*eq++=0;assert(ts_matrix_read(&loaded,line,eq)==1);
    }
    fclose(file);
    assert(ts_matrix_valid(&loaded));
    assert(!memcmp(m,&loaded.effect[0].modulation,sizeof *m));
    c=loaded;
    /* A different, continuous stereo tone under the two sampled bursts.
       The test allocator guard covers the same path as normal playback. */
    assert(ts_matrix_effects_restore(&fx,&c,48000));
    ts_matrix_effects_suspend(&fx,1u);
    static float take[2*48000*2];
    double energy[2][10]={{0}};
    for(int pass=0;pass<2;pass++){
        if(pass){m->map[0].enabled=0;commit();}
        for(int i=0;i<48000;i++){
            float tone=.1f*sinf(6.28318530718f*110*i/48000);
            realtime=1;
            ts_matrix_modulation_begin(&fx);
            TsStereoFrame out=ts_matrix_effects_process(&fx,1,(TsStereoFrame){tone,-tone},(TsStereoFrame){0},1);
            ts_matrix_modulation_end(&fx,1);ts_matrix_effects_tick(&fx);
            realtime=0;
            assert(isfinite(out.l) && fabsf(out.l)<.5f && fabsf(out.r+out.l)<.0001f);
            int frame=pass*48000+i;
            take[2*frame]=out.l;take[2*frame+1]=out.r;
            energy[pass][i/4800]+=out.l*out.l;
        }
    }
    assert(energy[0][3]>energy[0][5]*50 && energy[0][7]>energy[0][5]*5);
    near(energy[1][3],24,.01);near(energy[1][5],24,.01);
    assert(c.effect[1].gain_db==0);
    if(getenv("TS_BEHAVIOR_TAKE")){
        TsSample saved={.data=take,.channels=2,.frames=96000,.sample_rate=48000};
        char error[160];
        assert(ts_sample_save_wav32f(&saved,getenv("TS_BEHAVIOR_TAKE"),error,sizeof error));
    }
    ts_matrix_effects_free(&fx);
}
