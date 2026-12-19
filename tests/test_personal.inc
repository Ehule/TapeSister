static void personal_test_key(SDL_Keycode sym,int mod,int up)
{
    SDL_Event e={0};
    e.type=up?SDL_KEYUP:SDL_KEYDOWN;
    e.key.windowID=performance_transport.id;
    e.key.keysym.sym=sym;
    e.key.keysym.mod=mod;
    assert(performance_event(&e,NULL,0,&audio,&ui,&pages,&bank,NULL,48000));
}

static void personal_test_click(int x,int y)
{
    SDL_Event e={0};
    e.type=SDL_MOUSEBUTTONDOWN;e.button.windowID=performance_transport.id;
    e.button.x=x;e.button.y=y;e.button.button=SDL_BUTTON_LEFT;
    assert(performance_event(&e,NULL,0,&audio,&ui,&pages,&bank,NULL,48000));
    e.type=SDL_MOUSEBUTTONUP;
    assert(performance_event(&e,NULL,0,&audio,&ui,&pages,&bank,NULL,48000));
}

static void personal_test(void)
{
    char root[128],path[256];
    snprintf(root,sizeof root,"personal-test-%llu",(unsigned long long)SDL_GetPerformanceCounter());
    assert(!archive_mkdir(root));
    snprintf(personal.root,sizeof personal.root,"%s/",root);
    static float pcm[3200];
    for(int i=0;i<3200;i++)pcm[i]=.3f*sinf(.037f*i);
    TsSample original=bank.current;
    bank.current=(TsSample){.data=pcm,.channels=2,.frames=1600,.sample_rate=8000};
    bank.has_selection=1;bank.selection_first=250;bank.selection_last=1250;
    uint64_t before=personal_signature(&bank.current);
    performance_show(&ui,&audio);
    assert(performance_transport.visible);
    personal_test_key(SDLK_i,KMOD_CTRL,0);
    assert(personal.open && !personal.source.data);
    personal_test_click(40,160);
    assert(personal.source.frames==1000 && !memcmp(personal.source.data,pcm+500,8000));
    personal_test_click(42,200);
    personal_test_key(SDLK_a,0,0);personal_test_key(SDLK_b,0,0);personal_test_key(SDLK_RETURN,0,0);
    assert(!strcmp(personal.patch.name,"AB"));
    personal_test_click(30,265);personal_test_key(SDLK_w,0,0);personal_test_key(SDLK_RETURN,0,0);
    personal_test_click(190,265);personal_test_click(459,265);
    personal_test_click(362,265);personal_test_click(372,265);personal_test_click(713,265);
    PersonalMap m=personal.patch.map[0];
    assert(!strcmp(m.name,"W") && m.target==PI_TONE && personal.patch.map[1].target==PI_LEVEL);
    assert(m.curve==1 && m.lo==100 && m.hi==0 && m.value==50 && fabsf(personal_value(m)-.75f)<1e-6f);
    personal_test_click(342,156);assert(personal.id==1);
    PersonalPatch saved=personal.patch;
    personal_test_key(SDLK_z,0,0);
    TsStereoFrame first[512];double sum=0;
    for(int i=0;i<512;i++){first[i]=personal_frame(&audio.personal,48000);sum+=fabsf(first[i].l);}
    assert(sum>1);
    personal_test_key(SDLK_z,0,1);
    for(int i=0;i<1100;i++)personal_frame(&audio.personal,48000);
    assert(!audio.personal.gate && !audio.personal.env);
    personal_test_click(555,156);assert(personal.bypass && audio.personal.target[PI_DRIVE]==0);
    personal_test_click(568,265);personal_test_click(451,156);
    assert(!personal.bypass && personal.patch.map[0].value==50);
    personal_test_click(568,265);personal_test_click(333,160);assert(personal.id==2);
    personal_test_key(SDLK_LEFT,0,0);
    assert(personal.id==1 && !strcmp(saved.name,personal.patch.name));
    for(int i=0;i<4;i++){
        PersonalMap a=saved.map[i],b=personal.patch.map[i];
        assert(!strcmp(a.name,b.name) && a.target==b.target && a.value==b.value &&
               a.lo==b.lo && a.hi==b.hi && a.curve==b.curve);
    }
    personal_test_key(SDLK_z,0,0);
    for(int i=0;i<512;i++){
        TsStereoFrame out=personal_frame(&audio.personal,48000);
        assert(first[i].l==out.l && first[i].r==out.r);
    }
    personal_test_key(SDLK_ESCAPE,0,0);
    assert(!audio.personal.gate && !performance_transport.visible);
    performance_show(&ui,&audio);
    personal_test_key(SDLK_RIGHT,0,0);
    assert(personal.id==2);
    snprintf(path,sizeof path,"%s/I00001/Source.wav",root);assert(!remove(path));
    assert(!personal_load(0,&audio,1) && personal.id==2);
    assert(personal_signature(&bank.current)==before);
    for(int i=1;i<=2;i++){
        snprintf(path,sizeof path,"%s/I%05d/Source.wav",root,i);remove(path);
        snprintf(path,sizeof path,"%s/I%05d/patch.txt",root,i);assert(!remove(path));
        snprintf(path,sizeof path,"%s/I%05d",root,i);assert(!archive_rmdir(path));
    }
    assert(!archive_rmdir(root));
    ts_sample_free(&personal.source);audio.personal=(PersonalVoice){0};
    performance_close();bank.current=original;bank.has_selection=0;
}
