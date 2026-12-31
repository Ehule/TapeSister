/* Slot 2 and slot 3 play successively on the very same tracker lane. */
static void memory_fixture(unsigned from,unsigned to,unsigned ms)
{
    FILE *f=fopen("test.tsdj","wb");assert(f);
    fprintf(f,"TAPESISTER_DJ 2\nXM 0 0 0 10000 0 1250 - First\n"
              "XM 0 0 150 10000 0 1250 - Second\n"
              "MEMORY 1 %u 1 %u %u 1 2 1 2 END\n",from,to,ms);
    assert(!fclose(f));
}
static void mosaic_memory(void)
{
    audit_blank_song(16);
    TsMosaic *m=ts_mosaic_create(),*old=test_ui->mosaic;assert(m);m->gain=1;
    test_ui->mosaic=m;test_ui->mosaic_open=1;test_ui->tracker_open=0;
    xm_fixture("01.xm",4,0);xm_fixture("02.xm",8,1);
    memory_fixture(2,3,25);
    assert(!tracker_dj_load(0,test_audio,test_ui,test_pages,test_bank,"test.tsdj"));
    memory_fixture(3,3,50);
    assert(!tracker_dj_load(0,test_audio,test_ui,test_pages,test_bank,"test.tsdj"));
    assert(!ts_mosaic_end(m));
    memory_fixture(3,3,25);
    assert(tracker_dj_load(0,test_audio,test_ui,test_pages,test_bank,"test.tsdj"));
    TsMosaicEvent *a=&m->events[0],*b=&m->events[1];
    assert(ts_memory_pair(a,b) && !ts_memory_pair(b,a));
    TsMemoryMix mix={a->memory_out,.42,0,0};
    assert(ts_memory_gain(&mix,mix.side.key,3)==1 && ts_memory_gain(&mix,mix.side.key+1,3)==0);
    mix.incoming=1;mix.progress=.68;
    assert(ts_memory_gain(&mix,0,0)>.99 && ts_memory_gain(&mix,0,3)==0);
    assert(!ts_memory_gain(&mix,mix.side.key,0));
    assert(ts_mosaic_save(m,".",test_error,sizeof(test_error)));
    TsMosaic *copy=ts_mosaic_create();assert(copy && ts_mosaic_load(copy,".",test_error,sizeof(test_error)));
    assert(ts_memory_pair(&copy->events[0],&copy->events[1]));
    ts_mosaic_free(copy);
    double origin=b->start+.05;
    TsStereoFrame solo[512],other[512];
    pattern_render(m,solo,512,origin+.009);
    a->memory_out.key=b->memory_in.key=ts_pattern_slot(a->source->pattern,1,2)->waveform;
    pattern_render(m,other,512,origin+.009);
    assert(pattern_difference(solo+128,other+128,384)>.001);
    for(int i=128;i<512;++i)assert(fabs(other[i].l)+fabs(other[i].r)<1e-5);
    a->memory_out.key=b->memory_in.key=mix.side.key;
    ts_mosaic_seek(m,origin-.01);
    assert(memory_hold_phrase(m,a,b));
    for(int i=0;i<5060;++i)ts_mosaic_read(m,48000);
    assert(m->memory_hold && m->time>=origin-1e-6 && m->time<=origin+.02501);
    memory_release_phrase(m);
    for(int i=0;i<3000;++i)ts_mosaic_read(m,48000);
    assert(!m->memory_hold && m->time>origin+.025);
    b->start+=.01;assert(!ts_memory_pair(a,b));
    test_ui->dj_open=test_ui->dj_drag=0;test_ui->mosaic=old;
    test_ui->mosaic_open=0;test_ui->tracker_open=1;
    ts_mosaic_free(m);
    remove("test.tsdj");remove("01.xm");remove("02.xm");
}
