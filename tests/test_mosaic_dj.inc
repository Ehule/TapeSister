/* Import the exact SampleSister exchange format through the real card loader.
   The two modules are generated locally by the embedded tracker fixtures. */
static void dj_fixture(const char *second)
{
    FILE *f=fopen("test.tsdj","wb");assert(f);
    fprintf(f,"TAPESISTER_DJ 1\r\nXM 0 0 0 10000 0 1250 - First\r\n%s\r\n",second);
    assert(!fclose(f));
}
static void dj_click(MosaicController *c,int x,int y)
{
    SDL_Event ev={0};ev.type=SDL_MOUSEBUTTONDOWN;ev.button.button=SDL_BUTTON_LEFT;
    assert(dj_event(&ev,0,test_audio,test_ui,c,x,y,KMOD_NONE));
    ev.type=SDL_MOUSEBUTTONUP;
    dj_event(&ev,0,test_audio,test_ui,c,x,y,KMOD_NONE);
}
static void mosaic_dj_set(void)
{
    audit_blank_song(16);
    TsMosaic *m=ts_mosaic_create(),*previous=test_ui->mosaic;assert(m);m->gain=1;
    test_ui->mosaic=m;test_ui->mosaic_open=1;test_ui->tracker_open=0;
    MosaicController controller={.pages=test_pages};
    size_t pages=test_pages->page_count;
    xm_fixture("01.xm",4,0);
    const char *good="XM 20 300 50 12500 1 1250 8A Second song";
    dj_fixture(good);
    assert(!tracker_dj_load(0,test_audio,test_ui,test_pages,test_bank,"test.tsdj")); /* missing */
    xm_fixture("02.xm",8,1);
    dj_fixture("XM 20 300 50 12500 1 1250 99A Bad key");
    assert(!tracker_dj_load(0,test_audio,test_ui,test_pages,test_bank,"test.tsdj"));
    dj_fixture("XM 20 900 50 12500 1 1250 8A Beyond end");
    assert(!tracker_dj_load(0,test_audio,test_ui,test_pages,test_bank,"test.tsdj"));
    assert(!ts_mosaic_end(m) && !m->markers[0].stored);
    dj_fixture(good);
    assert(tracker_dj_load(0,test_audio,test_ui,test_pages,test_bank,"test.tsdj"));
    assert(test_ui->dj_open && test_pages->page_count==pages);
    assert(!tracker_dj_load(0,test_audio,test_ui,test_pages,test_bank,"test.tsdj")); /* busy canvas */
    TsMosaicEvent *a=&m->events[0],*b=&m->events[1];
    assert(a->source!=b->source && !a->looping && !b->looping);
    assert(fabs(a->fade_out-.05)<1e-8 && a->fade_out==b->fade_in);
    assert(fabs(b->start-.33)<1e-8 && fabs(b->duration-.224)<1e-8);
    assert(m->markers[1].stored && m->markers[1].time==b->start);
    assert(b->dj_mute==1 && b->dj_tempo==1.25 && b->dj_in==.02);
    assert(ts_mosaic_undo(m,0) && !ts_mosaic_end(m) && !m->markers[0].stored);
    assert(ts_mosaic_undo(m,1) && ts_mosaic_end(m)>.55);
    TsDjList list;ts_dj_list(&list,m,-1,.36);assert(list.index==0 && list.count==2);
    ts_dj_list(&list,m,-1,.41);assert(list.index==1);
    assert(ts_mosaic_save(m,".",test_error,sizeof(test_error)));
    TsMosaic *copy=ts_mosaic_create();assert(copy && ts_mosaic_load(copy,".",test_error,sizeof(test_error)));
    assert(copy->events[1].dj_mute==1 && copy->events[1].dj_in==.02 && copy->events[1].dj_tempo==1.25);
    assert(copy->events[1].duration==b->duration && !copy->dj_left);
    ts_mosaic_free(copy);
    assert(b->fade_out>0 && b->fade_out<b->duration-b->fade_in);
    uint64_t before=ts_mosaic_hash(m);
    dj_click(&controller,60,192);assert(a->dj_mute==1 && b->dj_mute==1);
    assert(before!=ts_mosaic_hash(m));
    dj_click(&controller,60,192);assert(!a->dj_mute);
    assert(before==ts_mosaic_hash(m));
    TsFramebuffer *fb=malloc(sizeof(*fb));assert(fb);ts_ui_render(fb,test_ui,test_bank);free(fb);
    dj_click(&controller,120,275);assert(m->dj_left==a->id && m->dj_right==b->id && m->dj_fader<.02);
    dj_click(&controller,320,302);assert(!m->dj_left);
    dj_click(&controller,415,302);assert(m->repeat && m->loop_range.start==b->start && m->time==b->start);
    dj_click(&controller,510,302);assert(!m->repeat);
    dj_click(&controller,64,302);assert(m->time==0);
    TsStereoFrame plain[640],fast[640],silent[640];
    pattern_render(m,plain,640,0);
    a->dj_tempo=1.25;pattern_render(m,fast,640,0);
    /* Same sample pitch up to the first tracker tick, despite a faster clock. */
    assert(pattern_difference(plain,fast,640)<1e-6);
    a->dj_mute=15;pattern_render(m,silent,640,0);
    assert(pattern_difference(plain,silent,640)>.0001);
    for(int n=0;n<640;++n)assert(!silent[n].l && !silent[n].r);
    /* An all-muted B underneath a live A isolates the fader at mid-mix. */
    a->dj_tempo=0;a->dj_mute=0;b->dj_mute=255;
    dj_click(&controller,116,275);pattern_render(m,plain,640,.342);
    dj_click(&controller,524,275);pattern_render(m,silent,640,.342);
    dj_click(&controller,325,302);pattern_render(m,fast,640,.342);
    assert(pattern_difference(plain+256,silent+256,384)>.0001);
    assert(pattern_difference(plain+256,fast+256,384)>.0001);
    for(int n=256;n<640;++n)assert(fabs(silent[n].l)+fabs(silent[n].r)<1e-5);
    test_ui->dj_open=test_ui->dj_drag=0;test_ui->mosaic=previous;
    test_ui->mosaic_open=0;test_ui->tracker_open=1;
    ts_mosaic_free(m);
    remove("test.tsdj");remove("01.xm");remove("02.xm");
}
