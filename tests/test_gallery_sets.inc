static void test_gallery_sets(void)
{
    char e[160]={0};
    TsMosaicGallery *g=ts_gallery_create(scene(.2f,0,0));assert(g);
    for(int i=0;i<3;++i) {
        if(i)assert(ts_gallery_append_prepared(g,scene(.2f,0,0),e,sizeof(e)));
        g->canvas[i].scene->playing=0;
    }
    g->sequence.length=3;g->sequence.last=2;
    for(int i=0;i<3;++i)g->sequence.step[i].canvas_id=g->canvas[i].id;
    TsMosaic *root=g->root;
    assert(!ts_gallery_set_delete(g,e,sizeof(e)));
    assert(ts_gallery_set_rename(g,"Original",e,sizeof(e)));
    assert(!ts_gallery_set_keep(g,"Original",e,sizeof(e)));
    assert(!ts_gallery_set_keep(g,"  ",e,sizeof(e)));
    assert(ts_gallery_set_keep(g,"Second",e,sizeof(e)));
    g->sequence.step[1].repeats=2;
    assert(fabs(ts_gallery_duration(g,&g->sequence)-34)<1e-8);
    uint64_t before=ts_gallery_hash(g);
    TsGalleryShuffle q={.seconds=21,.movements=3,.min_fade=1,.max_fade=2,.pin_first=1,.pin_last=1};
    assert(ts_gallery_shuffle(g,&q,42,e,sizeof(e)));
    assert(g->preview && ts_gallery_hash(g)==before && g->sequence.step[1].repeats==1);
    assert(!ts_gallery_set_delete(g,e,sizeof(e)));
    assert(!ts_gallery_set_rename(g,"Lost",e,sizeof(e)));
    assert(g->sequence.step[0].canvas_id==1 && g->sequence.step[2].canvas_id==3);
    assert(fabs(ts_gallery_duration(g,&g->sequence)-21)<1e-8);
    MKDIR("sets-preview");assert(ts_gallery_save(g,"sets-preview",e,sizeof(e)));
    TsMosaicGallery *copy=ts_gallery_create(ts_mosaic_create());
    assert(ts_gallery_load(copy,"sets-preview",e,sizeof(e)));
    assert(!copy->preview && copy->set_count==2 && copy->set_index==1 && copy->sequence.step[1].repeats==2);
    assert(ts_gallery_hash(copy)==before);
    free_gallery(copy);
    assert(ts_gallery_set_keep(g,"Friday",e,sizeof(e)) && !g->preview);
    assert(ts_gallery_set_select(g,0,e,sizeof(e)) && g->sequence.step[1].repeats==1);
    g->sequence.loop=1;
    assert(ts_gallery_set_select(g,1,e,sizeof(e)) && g->root==root && g->sequence.step[1].repeats==2);
    MKDIR("sets-kept");assert(ts_gallery_save(g,"sets-kept",e,sizeof(e)));
    TsMosaicGalleryCatalog catalog;
    assert(ts_gallery_catalog("sets-kept",&catalog,e,sizeof(e)) && catalog.sequence.step[1].repeats==2);
    copy=ts_gallery_create(ts_mosaic_create());
    assert(ts_gallery_load(copy,"sets-kept",e,sizeof(e)) && ts_gallery_hash(copy)==ts_gallery_hash(g));
    assert(ts_gallery_set_select(copy,2,e,sizeof(e)) && !strcmp(copy->sets[2].name,"Friday"));
    assert(fabs(ts_gallery_duration(copy,&copy->sequence)-21)<1e-8);
    assert(ts_gallery_set_delete(copy,e,sizeof(e)) && copy->set_index==1);
    assert(ts_gallery_set_select(copy,0,e,sizeof(e)) && copy->sequence.loop);
    free_gallery(copy);
    assert(ts_gallery_sequence_prepare(g,e,sizeof(e)) && ts_gallery_sequence_play(g,0,e,sizeof(e)));
    ts_gallery_sequence_pause(g,1);
    assert(!ts_gallery_set_select(g,0,e,sizeof(e)) && !ts_gallery_shuffle(g,&q,1,e,sizeof(e)));
    ts_gallery_sequence_stop(g);
    q.movements=4;assert(!ts_gallery_shuffle(g,&q,1,e,sizeof(e)));
    q.allow_repeats=1;q.max_fade=1;
    assert(ts_gallery_shuffle(g,&q,5,e,sizeof(e)));
    for(int i=0;i<3;++i)assert(g->sequence.step[i].fade_seconds==1);
    assert(g->sequence.step[3].fade_seconds==0);
    TsGallerySequence saved=g->sequence;
    q.seconds=40;assert(!ts_gallery_shuffle(g,&q,4,e,sizeof(e)));
    q.seconds=4;assert(!ts_gallery_shuffle(g,&q,4,e,sizeof(e)));
    q.seconds=NAN;assert(!ts_gallery_shuffle(g,&q,4,e,sizeof(e)));
    assert(!memcmp(&saved,&g->sequence,sizeof(saved)));
    assert(ts_gallery_set_select(g,1,e,sizeof(e)) && !g->preview);
    q.seconds=7;q.movements=1;q.pin_last=0;q.min_fade=q.max_fade=8;
    assert(ts_gallery_shuffle(g,&q,6,e,sizeof(e)) && g->sequence.step[0].fade_seconds==0);
    g->canvas[1].scene->speed=2;g->canvas[2].scene->speed=.5;
    q=(TsGalleryShuffle){.seconds=28,.movements=3,.min_fade=.5,.max_fade=3};
    for(unsigned seed=1;seed<=256;++seed) {
        assert(ts_gallery_shuffle(g,&q,seed,e,sizeof(e)));
        assert(fabs(ts_gallery_duration(g,&g->sequence)-28)<1e-7);
        unsigned mask=0;
        for(int i=0;i<3;++i) {
            const TsGalleryStep *p=&g->sequence.step[i];
            assert(!(mask&(1u<<p->canvas_id)));mask|=1u<<p->canvas_id;
            assert(p->out_seconds<=10.000001 && p->in_seconds>=0);
            if(i<2)assert(p->fade_seconds>=.5 && p->fade_seconds<=3);
        }
    }
    free_gallery(g);
    FILE *f=fopen("sets-kept/gallery.tsg","ab");assert(f);fputs("SET junk\n",f);fclose(f);
    assert(!ts_gallery_catalog("sets-kept",&catalog,e,sizeof(e)));
}
