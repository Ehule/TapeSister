/* Two real XM files, decoded via the card loader. Measure the two solo stems
   with their Mosaic fades, then compare their sum with overlapping playback. */
static void mosaic_tracker_cards(void)
{
    audit_blank_song(16);
    TsMosaic *scene=ts_mosaic_create();assert(scene);scene->gain=.5;
    MosaicController c={.pages=test_pages};
    TsMosaic *previous=test_ui->mosaic;test_ui->mosaic=scene;
    test_ui->mosaic_open=1;test_ui->tracker_open=0;
    size_t before=test_pages->page_count;
    xm_fixture("card-one.xm",4,0);xm_fixture("card-two.xm",8,1);
    /* F96 on the first row and D01 on the second. The second XM uses a different
       pitch, channel count and period table. */
    module_patch_byte("card-two.xm",336+9+3,15);
    module_patch_byte("card-two.xm",336+9+4,150);
    module_patch_byte("card-two.xm",336+9+40+3,13);
    module_patch_byte("card-two.xm",336+9+40+4,1);
    module_patch_byte("card-two.xm",336+9+7*5,73);
    MosaicDropBatch batch={.epoch=scene->epoch,.count=2};
    batch.files[0].path="card-one.xm";batch.files[1].path="card-two.xm";
    assert(tracker_card_drop_batch(0,test_audio,test_ui,test_pages,test_bank,&batch));
    assert(fabs(scene->events[1].start-.38)<1e-8);
    scene->events[1].start=.02;++scene->events[1].revision;++scene->revision;
    assert(test_pages->page_count==before);
    TsMosaicEvent *a=&scene->events[0],*b=&scene->events[1];
    assert(a->id && b->id && a->source!=b->source);
    assert(a->source->pattern->sequence_count==19 && fabs(a->duration-.38)<1e-8);
    assert(b->source->pattern->sequence_count==18 && b->source->pattern->sequence[2].row==1);
    assert(b->source->pattern->sequence[0].bpm==150 && fabs(b->duration-.3)<1e-8);
    assert(!a->looping && !b->looping);
    a->fade_out=.36;b->fade_in=.26;
    enum { N=8192 };
    TsStereoFrame *first=calloc(N,sizeof(*first)),*second=calloc(N,sizeof(*second)),*mix=calloc(N,sizeof(*mix));
    assert(first && second && mix);
    TsMosaicEvent saved=*b;memset(b,0,sizeof(*b));++scene->revision;
    pattern_render(scene,first,N,0);
    *b=saved;saved=*a;memset(a,0,sizeof(*a));++scene->revision;
    pattern_render(scene,second,N,0);
    *a=saved;++scene->revision;pattern_render(scene,mix,N,0);
    double energy_a=0,energy_b=0;
    for(int i=2400;i<N;++i){
        energy_a+=fabs(first[i].l);energy_b+=fabs(second[i].l);
        assert(fabs(mix[i].l-first[i].l-second[i].l)<1e-5);
        assert(fabs(mix[i].r-first[i].r-second[i].r)<1e-5);
    }
    assert(energy_a>1 && energy_b>1);
    pattern_render(scene,first,2048,.08);
    assert(pattern_difference(first+512,mix+3840+512,1536)<1e-4);
    free(first);free(second);free(mix);
    TsMosaicSource *original_a=a->source;
    assert(mosaic_enter(0,test_audio,test_ui,test_bank,&c,b->id));
    assert(card_editor && song.numChannels==8 && pattern[0][7].note==73);
    assert(tracker_card_keep(0,test_ui,test_pages,test_bank));
    assert(test_pages->page_count==before+1 && test_pages->tracker.kept_count==1);
    assert(tracker_card_keep(0,test_ui,test_pages,test_bank) && test_pages->page_count==before+1);
    before=test_pages->page_count;
    pattern[0][7].note=66;
    assert(tracker_card_finish(0,test_audio,test_ui,test_pages,test_bank));
    assert(!card_editor && b->source->pattern->patterns[0][0][7][0]==66);
    assert(a->source==original_a && test_pages->page_count==before);
    TsPatternCard *song_card=b->source->pattern;
    TsPatternId chosen=song_card->score.patterns[1]->id;
    TsMosaicSource *ptn=ts_tracker_card_mode(scene,song_card,TS_CARD_PATTERN,chosen,test_error,sizeof(test_error));
    assert(ptn && ptn->pattern->sequence_count==17);
    tracker_card_replace(0,test_ui,b,ptn);
    assert(b->looping && b->source->pattern->mode==TS_CARD_PATTERN);
    b->duration=3;
    assert(ts_mosaic_save(scene,".",test_error,sizeof(test_error)));
    TsMosaicSource *blank=tracker_card_blank(scene,test_error,sizeof(test_error));
    TsMosaicEvent *empty=blank?ts_mosaic_add(scene,blank,1,0):NULL;
    assert(empty && mosaic_enter(0,test_audio,test_ui,test_bank,&c,empty->id));
    assert(card_editor && card_editor->pages.page_count>card_editor->owned);
    assert(pattern[0][0].note==0);
    assert(load_module_instrument(0,test_audio,test_ui,test_bank,test_pages,0,"card-two.xm"));
    assert(test_pages->page_count==before && song.numChannels==8);
    assert(tracker_card_finish(0,test_audio,test_ui,test_pages,test_bank));
    assert(empty->source->pattern->score.channel_count==8 && fabs(empty->duration-.3)<1e-8);
    remove("card-one.xm");remove("card-two.xm");
    TsMosaic *loaded=ts_mosaic_create();assert(loaded && ts_mosaic_load(loaded,".",test_error,sizeof(test_error)));
    assert(loaded->events[0].source->pattern->mode==TS_CARD_SONG);
    assert(loaded->events[1].source->pattern->mode==TS_CARD_PATTERN && loaded->events[1].duration==3);
    assert(loaded->events[1].source->pattern->patterns[0][0][7][0]==66);
    test_ui->mosaic=loaded;
    assert(mosaic_enter(0,test_audio,test_ui,test_bank,&c,loaded->events[0].id));
    assert(song.numChannels==4 && pattern[0][3].note==49);
    assert(tracker_card_finish(0,test_audio,test_ui,test_pages,test_bank));
    test_ui->mosaic=previous;test_ui->tracker_open=1;test_ui->mosaic_open=0;
    ts_mosaic_free(loaded);ts_mosaic_free(scene);
}
