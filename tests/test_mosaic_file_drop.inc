static int mosaic_test_drop(MosaicFileDrop *drop,SDL_Window *window,Uint32 type,const char *path)
{
    SDL_Event event;
    SDL_zero(event);
    event.type=type;
    event.drop.windowID=SDL_GetWindowID(window);
    event.drop.file=path?SDL_strdup(path):NULL;
    int handled=mosaic_drop_event(drop,&event,window,&ui,&instrument,&mosaic);
    if(!handled && event.type==SDL_DROPFILE)SDL_free(event.drop.file);
    return handled;
}

static void mosaic_test_wait_drop(MosaicFileDrop *drop,SDL_AudioDeviceID device)
{
    for(int n=0;n<5000 && drop->decoding;++n) {
        mosaic_drop_poll(drop,device,&ui,&instrument,&mosaic);
        SDL_Delay(1);
    }
    assert(!drop->decoding);
}

static void test_mosaic_file_drop(SDL_Window *window,SDL_AudioDeviceID device)
{
    const char *first="mosaic-drop-first.wav", *second="mosaic-drop-second.wav";
    char error[160];
    TsSamplePages pages;
    assert(ts_sample_pages_init(&pages,error,sizeof(error)));
    assert(ts_instrument_sync_selected(&instrument,error,sizeof(error)));
    const TsTileId original_id=instrument.bank[0].tile_id;
    for(int i=1;i<TS_BANK_SLOT_COUNT-1;++i)instrument.bank[i].locked=1;
    pages.mosaic=ui.mosaic;
    mosaic.pages=&pages;
    uint64_t bank_hash=ts_sample_hash(&instrument.current);
    TsSample dropped={0};
    assert(ts_sample_clone(&dropped,&instrument.current,error,sizeof(error)));
    dropped.data[0]=.35f;
    assert(ts_sample_save_wav32f(&dropped,first,error,sizeof(error)));
    ts_sample_free(&dropped);
    TsTuning tuning={57,0};
    assert(ts_sample_save_wav16_tuned_looped(&instrument.current,&tuning,1,3,30,
        TS_LOOP_PING_PONG,second,error,sizeof(error)));
    FILE *bad=fopen("mosaic-drop-bad.wav","wb");assert(bad);
    fputs("not audio",bad);assert(!fclose(bad));
    MosaicFileDrop drop={0};
    ui.mosaic_scroll=3;ui.mosaic_xscroll=25;ui.mosaic_scale=24;ui.mosaic_hscale=.5;
    ui.mosaic->grid=(TsMosaicGrid){1,0,2};ui.mosaic->auto_space=1;
    TsMosaicSource *existing=ts_mosaic_source(ui.mosaic,&instrument.current,error,sizeof(error));
    TsMosaicEvent *edge=ts_mosaic_add(ui.mosaic,existing,4,120);assert(edge);
    edge->duration=2;
    SDL_WarpMouseInWindow(window,200,101);
    SDL_SetModState(KMOD_ALT);
    assert(mosaic_test_drop(&drop,window,SDL_DROPBEGIN,NULL));
    SDL_SetModState(KMOD_NONE);
    assert(mosaic_test_drop(&drop,window,SDL_DROPFILE,first));
    assert(mosaic_test_drop(&drop,window,SDL_DROPFILE,"mosaic-drop-bad.wav"));
    assert(mosaic_test_drop(&drop,window,SDL_DROPFILE,second));
    assert(drop.collecting && drop.collecting->count==3 && !drop.decoding);
    assert(mosaic_test_drop(&drop,window,SDL_DROPCOMPLETE,NULL) && drop.decoding);
    mosaic_test_wait_drop(&drop,device);
    TsMosaicEvent *left=&ui.mosaic->events[1],*right=&ui.mosaic->events[2];
    assert(left->id && right->id && !ui.mosaic->events[3].id);
    assert(left->start==4.5 && right->start==left->start);
    assert(left->x==edge->x+edge->width+TS_MOSAIC_GUTTER);
    assert(right->x==left->x+left->width+TS_MOSAIC_GUTTER);
    assert(!left->looping && left->notes[0]==60 && right->notes[0]==57);
    assert(ui.mosaic_selected==left->id && mosaic_chosen(&ui,2));
    assert(ts_sample_hash(&instrument.current)==bank_hash && ui.project_modified);
    assert(strstr(ui.status,"1 FILES SKIPPED"));
    assert(pages.page_count==2 && ui.sample_page_count==2 && !pages.active_page);
    assert(instrument.selected_slot==0 && instrument.bank[0].tile_id==original_id);
    assert(!instrument.bank[1].occupied && instrument.bank[1].locked);
    TsBankSlot *first_tile=&instrument.bank[TS_BANK_SLOT_COUNT-1];
    TsBankSlot *second_tile=&pages.pages[1]->bank[0];
    assert(first_tile->tile_id && second_tile->tile_id && first_tile->tile_id!=second_tile->tile_id);
    assert(mosaic_same_audio(&first_tile->sample,&left->source->sample));
    assert(mosaic_same_audio(&second_tile->sample,&right->source->sample));
    assert(!strcmp(first_tile->sample.name,left->name) && !strcmp(second_tile->sample.name,right->name));
    assert(right->looping && right->mode==TS_LOOP_PING_PONG && right->first==3 && right->last==30);
    assert(second_tile->has_loop && second_tile->loop_mode==right->mode &&
        second_tile->loop_first==right->first && second_tile->loop_last==right->last);
    assert(ui.mosaic_sources[TS_BANK_SLOT_COUNT-1].source==left->source);
    assert(ts_mosaic_undo(ui.mosaic,0) && edge->id && !left->id && !right->id);
    assert(first_tile->occupied && second_tile->occupied); /* Arrangement undo keeps library sounds. */
    assert(ts_mosaic_undo(ui.mosaic,1) && left->id && right->id);

    assert(mosaic_test_drop(&drop,window,SDL_DROPBEGIN,NULL));
    assert(mosaic_test_drop(&drop,window,SDL_DROPFILE,first));
    assert(mosaic_test_drop(&drop,window,SDL_DROPCOMPLETE,NULL));
    SDL_Event escape;
    SDL_zero(escape);escape.type=SDL_KEYDOWN;escape.key.windowID=SDL_GetWindowID(window);
    escape.key.keysym.sym=SDLK_ESCAPE;
    assert(mosaic_drop_event(&drop,&escape,window,&ui,&instrument,&mosaic));
    mosaic_test_wait_drop(&drop,device);
    assert(!ui.mosaic->events[3].id && !pages.pages[1]->bank[1].occupied && strstr(ui.status,"CANCELLED"));

    /* The scene identity may change while a file is being decoded. */
    assert(mosaic_test_drop(&drop,window,SDL_DROPFILE,first));
    ++drop.decoding->epoch;
    mosaic_test_wait_drop(&drop,device);
    assert(!ui.mosaic->events[3].id && !pages.pages[1]->bank[1].occupied);

    /* A destination claimed while decoding leaves both views untouched. */
    assert(mosaic_test_drop(&drop,window,SDL_DROPFILE,first));
    pages.pages[1]->bank[1].locked=1;
    mosaic_test_wait_drop(&drop,device);
    assert(!ui.mosaic->events[3].id && !pages.pages[1]->bank[1].occupied && strstr(ui.status,"destinations changed"));

    assert(mosaic_test_drop(&drop,window,SDL_DROPBEGIN,NULL));
    assert(mosaic_test_drop(&drop,window,SDL_DROPFILE,"other-project.tsr"));
    assert(!mosaic_test_drop(&drop,window,SDL_DROPCOMPLETE,NULL));
    assert(!drop.decoding);

    /* A saved project contains both the reusable tiles and the placed group. */
    const char *bundle="mosaic-drop-roundtrip";
    const char *project="mosaic-drop-roundtrip/mosaic-drop-roundtrip.tsr";
    static TsInstrument reopened_bank,record_bank;
    ts_instrument_init(&reopened_bank);ts_instrument_init(&record_bank);
    assert(ts_sample_pages_save_project(&pages,&instrument,&record_bank,NULL,project,error,sizeof(error)));
    assert(!remove(first) && !remove(second));
    TsSamplePages reopened;
    assert(ts_sample_pages_init(&reopened,error,sizeof(error)));
    reopened.mosaic=ts_mosaic_create();assert(reopened.mosaic);
    assert(ts_sample_pages_load_project(&reopened,&reopened_bank,&record_bank,project,error,sizeof(error)));
    const TsBankSlot *saved=ts_sample_pages_find_tile(&reopened,&reopened_bank,second_tile->tile_id,NULL);
    TsMosaicEvent *saved_card=ts_mosaic_find(reopened.mosaic,right->id);
    assert(saved && saved_card && saved_card->looping && mosaic_same_audio(&saved->sample,&saved_card->source->sample));
    ts_mosaic_free(reopened.mosaic);
    ts_sample_pages_free(&reopened);
    ts_instrument_free(&reopened_bank);ts_instrument_free(&record_bank);
    assert(project_archive_walk(bundle,"",NULL,1));

    /* Open the imported sound through the real Audio sidebar to edit its tile. */
    assert(mosaic_source_open(0,&audio,&ui,&instrument,&mosaic,&transform,TS_BANK_SLOT_COUNT-1));
    assert(!ui.mosaic_open && instrument.selected_slot==TS_BANK_SLOT_COUNT-1 &&
        mosaic_same_audio(&instrument.current,&left->source->sample));
    mosaic.pages=NULL;
    ts_sample_pages_free(&pages);
    remove("mosaic-drop-bad.wav");
}
