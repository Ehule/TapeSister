/* Two performances share the same change points, different memories and
   source audio. Exercise the actual renderer, including direct and routed mix. */
static void test_gallery_form(void)
{
    char e[160]={0};
    TsMosaicGallery *g=ts_gallery_create(scene(.1f,0,1));assert(g);
    uint64_t original[3];
    for(int c=0;c<3;c++){
        if(c)assert(ts_gallery_append_prepared(g,scene(.1f+.05f*c,0,1),e,sizeof e));
        TsMosaic *m=g->canvas[c].scene;m->playing=0;
        m->events[0].output_route.mix_enabled=0;
        for(int j=1;j<3;j++){
            TsMosaicEvent *ev=ts_mosaic_add(m,m->events[0].source,0,40*j);assert(ev);
            ev->duration=10;ev->looping=1;ev->output_route=m->events[0].output_route;
        }
        original[c]=ts_mosaic_hash(m);
    }
    TsGallerySequence *s=&g->sequence;
    s->length=4;s->last=3;
    for(int i=0;i<4;i++){
        s->step[i].canvas_id=g->canvas[i<2?i:2].id;
        s->step[i].fade_seconds=.1;
        s->step[i].role=i<2?TS_FORM_MEMORY:i==2?TS_FORM_RETURN:TS_FORM_PIN;
    }
    s->step[0].repeats=2;
    s->step[2].out_marker=TS_GALLERY_POINT_TIME;s->step[2].out_seconds=5;
    ts_gallery_form_default(&s->form);
    s->form.max_cards=3;
    s->form.min_chance=s->form.max_chance=100;
    TsGallerySequence plan=*s,first,second,again;
    assert(ts_gallery_form_plan(g,s,&first,e,sizeof e));
    assert(first.form.mode==TS_FORM_TAKE && first.step[2].returned==1);
    assert(ts_gallery_form_plan(g,s,&again,e,sizeof e) && !memcmp(&first,&again,sizeof first));
    assert(!memcmp(&first.step[3],&s->step[3],sizeof(TsGalleryStep)));
    assert(fabs(ts_gallery_duration(g,&first)-44.6)<1e-7);
    assert(!memcmp(s,&plan,sizeof plan));
    s->form.seed=32;
    assert(ts_gallery_form_plan(g,s,&second,e,sizeof e) && second.step[2].returned==2);
    assert(first.step[2].canvas_id!=second.step[2].canvas_id);
    assert(ts_gallery_duration(g,&second)==ts_gallery_duration(g,&first));
    s->form.min_chance=s->form.max_chance=0;
    assert(ts_gallery_form_plan(g,s,&again,e,sizeof e) && !again.step[2].returned);
    *s=plan;
    /* At this cue the curve is sampled after 29.7 / 44.6 seconds. */
    for(int i=0;i<TS_FORM_POINTS;i++)s->form.recurrence[i]=i>=5?100:0;
    s->form.min_chance=0;
    assert(ts_gallery_form_plan(g,s,&again,e,sizeof e) && again.step[2].returned);
    s->step[1].role=0;s->step[0].role=0;
    assert(!ts_gallery_form_plan(g,s,&again,e,sizeof e) && strstr(e,"CUE 03"));
    *s=plan;s->form.density[4]=101;assert(!ts_gallery_sequence_valid(s));
    *s=plan;s->step[2].role|=TS_FORM_PIN;assert(!ts_gallery_sequence_valid(s));
    *s=plan;s->loop=1;assert(!ts_gallery_form_plan(g,s,&again,e,sizeof e));
    *s=plan;
    g->canvas[0].scene->speed=2;
    assert(ts_gallery_form_plan(g,s,&again,e,sizeof e));
    assert(again.step[2].out_seconds==10 && fabs(ts_gallery_duration(g,&again)-34.6)<1e-7);
    g->canvas[0].scene->speed=1;
    uint64_t hash=ts_gallery_hash(g);
    assert(ts_gallery_shuffle_preview(g,&first,e,sizeof e));
    assert(ts_gallery_hash(g)==hash && ts_gallery_set_select(g,0,e,sizeof e));
    assert(!memcmp(s,&plan,sizeof plan));
    for(int pass=0;pass<2;pass++){
        assert(ts_gallery_shuffle_preview(g,pass?&second:&first,e,sizeof e));
        assert(ts_gallery_set_keep(g,pass?"Night B":"Night A",e,sizeof e));
        assert(ts_gallery_set_select(g,0,e,sizeof e));
    }
    MKDIR("form");assert(ts_gallery_save(g,"form",e,sizeof e));
    TsMosaicGallery *loaded=ts_gallery_create(ts_mosaic_create());assert(loaded);
    assert(ts_gallery_load(loaded,"form",e,sizeof e));
    assert(ts_gallery_hash(g)==ts_gallery_hash(loaded));
    TsMosaicGalleryCatalog cat;assert(ts_gallery_catalog("form",&cat,e,sizeof e));
    assert(cat.sequence.form.mode==TS_FORM_PLAN && cat.sequence.step[3].role==TS_FORM_PIN);
    assert(ts_gallery_sequence_prepare(loaded,e,sizeof e));
    for(int pass=0;pass<2;pass++){
        assert(ts_gallery_set_select(loaded,pass+1,e,sizeof e));
        assert(loaded->sequence.step[2].returned==pass+1);
        assert(ts_gallery_sequence_play(loaded,2,e,sizeof e));
        assert(loaded->active==pass);
        render(loaded,5200);
        assert(loaded->active==2 && !ts_gallery_active(loaded)->layer_rate);
        ts_gallery_sequence_stop(loaded);
    }
    free_gallery(loaded);
    for(int i=0;i<3;i++)assert(ts_mosaic_hash(g->canvas[i].scene)==original[i]);
    assert(ts_gallery_set_select(g,1,e,sizeof e));
    s->length=1;s->first=s->last=0;s->step[0].repeats=1;
    s->step[0].out_marker=TS_GALLERY_POINT_TIME;s->step[0].out_seconds=1;
    for(int j=0;j<TS_FORM_POINTS;j++)s->form.density[j]=j<4?0:100;
    assert(ts_gallery_sequence_prepare(g,e,sizeof e) && ts_gallery_sequence_play(g,0,e,sizeof e));
    render(g,100);
    TsSourceRouteMix low={0},high={0};
    ts_gallery_read(g,1000,&low);TsStereoFrame a=ts_gallery_read(g,1000,NULL);
    render(g,600);
    ts_gallery_read(g,1000,&high);TsStereoFrame b=ts_gallery_read(g,1000,NULL);
    assert(a.l>0 && fabsf(b.l-3*a.l)<.0001f && low.graph[7].l>0 &&
           fabsf(high.graph[7].l-3*low.graph[7].l)<.0001f);
    ts_gallery_sequence_stop(g);
    s->loop=1;
    assert(ts_gallery_sequence_play(g,0,e,sizeof e));render(g,1100);
    assert(g->player.running && g->root->layer_rate>0);
    ts_gallery_sequence_stop(g);
    assert(!g->root->section_transport && ts_mosaic_hash(g->root)==original[0]);
    FILE *bad=fopen("form/gallery.tsg","r+b");assert(bad);
    char line[256];long pos=0;
    while(fgets(line,sizeof line,bad) && strncmp(line,"POINT ",6))pos=ftell(bad);
    assert(!fseek(bad,pos,SEEK_SET) && fputs("POINT 999 0\n",bad)>=0);fclose(bad);
    assert(!ts_gallery_catalog("form",&cat,e,sizeof e));
    free_gallery(g);
}
