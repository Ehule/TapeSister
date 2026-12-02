static int mosaic_test_drop(MosaicFileDrop *drop,SDL_Window *window,Uint32 type,const char *path)
{
    SDL_Event event;
    SDL_zero(event);
    event.type=type;
    event.drop.windowID=SDL_GetWindowID(window);
    event.drop.file=path?SDL_strdup(path):NULL;
    int handled=mosaic_drop_event(drop,&event,window,&ui,&mosaic);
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
    uint64_t bank_hash=ts_sample_hash(&instrument.current);
    assert(ts_sample_save_wav32f(&instrument.current,first,error,sizeof(error)));
    TsTuning tuning={57,0};
    assert(ts_sample_save_wav16_tuned(&instrument.current,&tuning,second,error,sizeof(error)));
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
    assert(ts_mosaic_undo(ui.mosaic,0) && edge->id && !left->id && !right->id);
    assert(ts_mosaic_undo(ui.mosaic,1) && left->id && right->id);

    assert(mosaic_test_drop(&drop,window,SDL_DROPBEGIN,NULL));
    assert(mosaic_test_drop(&drop,window,SDL_DROPFILE,first));
    assert(mosaic_test_drop(&drop,window,SDL_DROPCOMPLETE,NULL));
    SDL_Event escape;
    SDL_zero(escape);escape.type=SDL_KEYDOWN;escape.key.windowID=SDL_GetWindowID(window);
    escape.key.keysym.sym=SDLK_ESCAPE;
    assert(mosaic_drop_event(&drop,&escape,window,&ui,&mosaic));
    mosaic_test_wait_drop(&drop,device);
    assert(!ui.mosaic->events[3].id && strstr(ui.status,"CANCELLED"));

    /* The scene identity may change while a file is being decoded. */
    assert(mosaic_test_drop(&drop,window,SDL_DROPFILE,first));
    ++drop.decoding->epoch;
    mosaic_test_wait_drop(&drop,device);
    assert(!ui.mosaic->events[3].id);

    assert(mosaic_test_drop(&drop,window,SDL_DROPBEGIN,NULL));
    assert(mosaic_test_drop(&drop,window,SDL_DROPFILE,"other-project.tsr"));
    assert(!mosaic_test_drop(&drop,window,SDL_DROPCOMPLETE,NULL));
    assert(!drop.decoding);
    remove(first);remove(second);remove("mosaic-drop-bad.wav");
}
