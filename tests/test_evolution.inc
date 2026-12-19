static void evolution_test(void)
{
    snprintf(evo.root,sizeof evo.root,"evolution-test-%llu/",(unsigned long long)SDL_GetPerformanceCounter());
    char dir[1024];
    strcpy(dir,evo.root);dir[strlen(dir)-1]=0;
    assert(!archive_mkdir(dir));
    evo.distance=60;evo.seed=41;evo.locks=EVO_GAPS;
    static float pcm[3200];
    for(int i=0;i<1600;i++)pcm[2*i]=2*(pcm[2*i+1]=i>=700 && i<900?0:.2f*sinf(.07f*i));
    TsInstrument *source=calloc(1,sizeof *source);
    assert(source);
    source->current=(TsSample){.data=pcm,.frames=1600,.sample_rate=8000,.channels=2};
    source->has_selection=1;source->selection_first=250;source->selection_last=1250;
    uint64_t before=ts_sample_save_signature(&source->current);
    evo_grow(source,1);assert(evo.job.thread);evo_finish();
    assert(evo.current.id==1 && evo.current.seed==41);
    TsSample root={0},a={0},b={0};
    assert(evo_load(&root,10) && root.frames==1000 && !memcmp(root.data,pcm+500,8000));
    double match=0,peak;
    uint64_t hashes[8];
    for(int i=0;i<8;i++){
        TsSample s={0};
        assert(evo_load(&s,11+i) && s.frames==1000);
        double rms=evo_rms(&s,&peak);
        assert(rms>.001 && peak<=.94001);
        if(i)assert(fabs(rms-match)<1e-6);
        match=rms;
        for(int k=450;k<650;k++)assert(!s.data[2*k] && !s.data[2*k+1]);
        hashes[i]=ts_sample_save_signature(&s);
        for(int k=0;k<i;k++)assert(hashes[i]!=hashes[k]);
        ts_sample_free(&s);
        assert(evo_panel(24+i*115,410,0,0,0)==24+i);
    }
    assert(evo_load(&a,12) && evo_load(&b,16));
    evo_action(25,0,&audio,NULL);evo_action(8,0,&audio,NULL);
    evo_action(27,0,&audio,NULL);evo_vote(4);
    evo_action(29,0,&audio,NULL);evo_action(9,0,&audio,NULL);
    assert(evo.a==12 && evo.b==16);
    char path[1024];
    evo_path(path,evo.root,1,3);
    evo_drop(path);assert(evo.donor.data);
    evo_drop("missing-file.wav");assert(evo.donor.data);
    evo_grow(NULL,0);assert(evo.job.thread);evo_finish();
    assert(evo.current.id==2 && evo.current.state && !evo.donor.data);
    evo_action(22,0,&audio,NULL);
    assert(evo.donor.data && evo.a==12 && evo.b==16 && evo.seed==42);
    TsSample one={0},two={0},three={0};
    assert(evo_child(&one,&a,&b,&evo.donor,&evo.current,1));
    assert(evo_child(&two,&a,&b,NULL,&evo.current,1));
    assert(evo_child(&three,&a,&a,&evo.donor,&evo.current,1));
    assert(memcmp(one.data,two.data,8000) && memcmp(one.data,three.data,8000));
    ts_sample_free(&one);ts_sample_free(&two);ts_sample_free(&three);
    evo_grow(NULL,0);assert(evo.job.thread);evo_finish();
    assert(evo.current.id==3);
    for(int i=1;i<=8;i++){
        assert(evo_load(&one,20+i) && evo_load(&two,30+i));
        assert(!memcmp(one.data,two.data,8000));
        ts_sample_free(&one);ts_sample_free(&two);
    }
    evo_action(10,0,&audio,NULL);
    assert(evo.current.id==1 && evo.chosen==2 && evo.vote[4]==4);
    evo_browse(0);assert(evo.current.id==3);
    EvoRecipe r={.seed=55,.locks=EVO_IMAGE,.distance=90};
    assert(evo_child(&one,&root,&b,NULL,&r,1));
    for(int i=0;i<1000;i++)assert(one.data[2*i]==2*one.data[2*i+1]);
    assert(ts_sample_save_signature(&source->current)==before);
    ts_sample_free(&one);ts_sample_free(&a);ts_sample_free(&b);ts_sample_free(&root);
    evo_stop(0,&audio);free(source);
    for(int i=1;i<=3;i++){
        for(int j=0;j<=12;j++){evo_path(path,evo.root,i,j);remove(path);}
        snprintf(path,sizeof path,"%sG%05d",evo.root,i);assert(!archive_rmdir(path));
    }
    assert(!archive_rmdir(dir));
}
