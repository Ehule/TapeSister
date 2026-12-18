static void test_gallery_marker_plan(void)
{
    char e[160]={0};
    TsMosaicGallery *g=ts_gallery_create(scene(.25f,0,0));assert(g);
    TsMosaic *a=g->root;
    a->playing=0;
    /* Out of order, empty, duplicate, outside the material. */
    a->markers[1]=(TsMosaicMarker){.stored=1,.time=8};
    a->markers[4]=(TsMosaicMarker){.stored=1,.time=2};
    a->markers[6]=(TsMosaicMarker){.stored=1,.time=5};
    a->markers[7]=(TsMosaicMarker){.stored=1,.time=5};
    a->markers[9]=(TsMosaicMarker){.stored=1,.time=11};
    TsGalleryShuffle q={.seconds=4,.movements=1,.in_mode=TS_GALLERY_MARKERS_ONLY,.out_mode=TS_GALLERY_MARKERS_ONLY};
    assert(ts_gallery_shuffle(g,&q,42,e,sizeof(e)));
    assert(ts_gallery_duration(g,&g->sequence)==3); /* nearest, never an arbitrary timestamp */
    TsGalleryStep *p=g->sequence.step;
    assert(p->in_marker>=0 && p->out_marker>=0);
    q.seconds=4.5; /* prefer the shorter plan on an equal miss */
    assert(ts_gallery_shuffle(g,&q,39,e,sizeof(e)));
    assert(ts_gallery_duration(g,&g->sequence)==3);
    q.pin_first=q.pin_last=1;
    assert(ts_gallery_shuffle(g,&q,42,e,sizeof(e)));
    assert(p->in_marker==4 && p->out_marker==1 && ts_gallery_duration(g,&g->sequence)==6);
    q.pin_first=q.pin_last=0;q.seconds=4;
    for(int im=0;im<TS_GALLERY_MODES;++im)for(int om=0;om<TS_GALLERY_MODES;++om) {
        q.in_mode=im;q.out_mode=om;
        assert(ts_gallery_shuffle(g,&q,17,e,sizeof(e)));
        double duration=ts_gallery_duration(g,&g->sequence);
        assert(fabs(duration-(im==TS_GALLERY_MARKERS_ONLY && om==TS_GALLERY_MARKERS_ONLY?3:4))<1e-7);
        if(im==TS_GALLERY_FREE)assert(p->in_marker==TS_GALLERY_POINT_TIME);
        if(om==TS_GALLERY_FREE)assert(p->out_marker==TS_GALLERY_POINT_TIME);
        if(im==TS_GALLERY_MARKERS_ONLY)assert(p->in_marker>=0);
        if(om==TS_GALLERY_MARKERS_ONLY)assert(p->out_marker>=0);
        if(im || om)assert(p->in_marker>=0 || p->out_marker>=0);
    }
    assert(ts_gallery_set_select(g,0,e,sizeof(e)));
    assert(ts_gallery_append_prepared(g,scene(.2f,0,0),e,sizeof(e)));
    TsMosaic *b=g->canvas[1].scene;
    b->playing=0;b->speed=b->speed_current=2;
    g->sequence.length=2;g->sequence.last=1;g->sequence.step[1].canvas_id=g->canvas[1].id;
    q=(TsGalleryShuffle){.seconds=8,.movements=2,.pin_first=1,.pin_last=1,.min_fade=1,.max_fade=2,
        .in_mode=TS_GALLERY_MARKER_AWARE,.out_mode=TS_GALLERY_MARKER_AWARE};
    assert(ts_gallery_shuffle(g,&q,23,e,sizeof(e))); /* missing markers can fall back */
    assert(fabs(ts_gallery_duration(g,&g->sequence)-8)<1e-7 && p[1].in_marker<0 && p[1].out_marker<0);
    TsGallerySequence old=g->sequence;
    q.in_mode=q.out_mode=TS_GALLERY_MARKERS_ONLY;
    assert(!ts_gallery_shuffle(g,&q,23,e,sizeof(e)) && !memcmp(&old,&g->sequence,sizeof(old)));
    b->markers[5]=(TsMosaicMarker){.stored=1,.time=1};
    b->markers[2]=(TsMosaicMarker){.stored=1,.time=9};
    q.seconds=8.5;
    assert(ts_gallery_shuffle(g,&q,23,e,sizeof(e)));
    assert(p[0].in_marker==4 && p[0].out_marker==1 && p[1].in_marker==5 && p[1].out_marker==2);
    assert(fabs(p[0].fade_seconds-1.5)<1e-8 && p[1].fade_seconds==0);
    assert(ts_gallery_set_keep(g,"Linked",e,sizeof(e)));
    MKDIR("linked-sets");assert(ts_gallery_save(g,"linked-sets",e,sizeof(e)));
    TsMosaicGallery *copy=ts_gallery_create(ts_mosaic_create());assert(copy);
    assert(ts_gallery_load(copy,"linked-sets",e,sizeof(e)));
    assert(copy->sequence.step[0].in_marker==4 && copy->sequence.step[1].out_marker==2);
    assert(fabs(ts_gallery_duration(copy,&copy->sequence)-8.5)<1e-8);
    copy->canvas[1].scene->markers[2].time=8;
    assert(fabs(ts_gallery_duration(copy,&copy->sequence)-8)<1e-8);
    copy->canvas[1].scene->markers[2].stored=0;
    assert(ts_gallery_duration(copy,&copy->sequence)<0);
    free_gallery(copy);
    q.min_fade=q.max_fade=2.01;
    assert(!ts_gallery_shuffle(g,&q,97,e,sizeof(e)) && !g->preview);
    q.min_fade=q.max_fade=1;q.movements=3;
    assert(!ts_gallery_shuffle(g,&q,42,e,sizeof(e)));
    q.allow_repeats=1;
    assert(ts_gallery_shuffle(g,&q,42,e,sizeof(e)) && g->sequence.length==3);
    q.out_mode=TS_GALLERY_MODES;
    assert(!ts_gallery_shuffle(g,&q,97,e,sizeof(e)));
    free_gallery(g);
}
