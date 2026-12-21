/* Echo Trail is a Free Play performance, independent of campaign scoring. */
static void echo_route_test(void)
{
    unsigned total=0;
    for(unsigned seed=0;seed<1024;seed++){
        TsCwBoard b;ts_cw_init(&b);b.seed=seed;
        TsCwLayout initial=b.board;
        int mode=seed%2?CW_ECHO_GUIDED:CW_ECHO_MEMORY;
        assert(ts_cw_echo_start(&b,mode));
        TsCwEcho *e=&b.board.echo;
        TsCwAction step;
        assert(ts_cw_echo_valid(&b.board) && !ts_cw_drop(&b,&step));
        int moves=0;
        while(e->count<CW_ECHO_BEATS){
            TsCwLayout before=b.board;
            assert(++moves<=8*63);
            assert(ts_cw_pilot(&b,&step) && !step.body && !step.escape);
            assert(e->count>=before.echo.count && e->count<=before.echo.count+1);
            if(e->count>before.echo.count){
                TsCwPiece p=b.board.piece[0];
                assert(ts_cw_echo_cell(e,e->count-1)==p.y*8+p.x);
                assert(ts_cw_echo_valid(&b.board));
                if(seed<16){
                    CwCue cue;cw_pack(&cue,500,&b,b.board.cleared,&step);
                    TsCwBoard fork={0};
                    assert(cw_score_pose(&fork,&cue));
                    assert(!memcmp(&fork.board.echo,e,sizeof *e));
                    assert(ts_cw_echo_direction(&fork.board)==ts_cw_echo_direction(&b.board));
                    CwCue bad=cue;bad.bytes[303]=0xcf;
                    assert(!cw_unpack(&bad,NULL,NULL));
                    bad=cue;bad.bytes[256]=bad.bytes[257];
                    assert(!cw_unpack(&bad,NULL,NULL));
                    bad=cue;bad.bytes[260]=8;
                    assert(!cw_unpack(&bad,NULL,NULL));
                    bad=cue;bad.bytes[70]=1;
                    assert(!cw_unpack(&bad,NULL,NULL));
                }
            }
        }
        total+=moves;
        assert(!ts_cw_pilot(&b,&step) && !b.match && b.board.points==initial.points);
        assert(!memcmp(initial.piece,b.board.piece,sizeof initial.piece));
        assert(ts_cw_undo(&b) && e->count==7);
        assert(ts_cw_pilot(&b,&step) && e->count==8);
        assert(ts_cw_echo_start(&b,CW_ECHO_OFF));
        assert(ts_cw_undo(&b) && !e->mode);
    }
    printf("Echo Trail / 1024 starts / %u steps / every phrase returned home\n",total);
    TsCwBoard b;ts_cw_init(&b);
    b.match=1;assert(!ts_cw_echo_start(&b,CW_ECHO_GUIDED));b.match=0;
    b.board.count=1;b.board.piece[0].x=b.board.piece[0].y=0;
    b.board.posts=UINT64_C(0x102);
    unsigned seed=b.seed;
    assert(!ts_cw_echo_start(&b,CW_ECHO_GUIDED) && b.seed==seed && !b.board.echo.mode);
    b.board.posts=0;b.board.hatch=-1;
    /* Choose two notes out of the offered order. Undo restores their order. */
    b.board.echo=(TsCwEcho){.mode=1,.cell={8,1,2,9}};
    TsCwAction hit;
    assert(ts_cw_move(&b,1,0,CW_STEP,&hit) && b.board.echo.cell[0]==1);
    assert(ts_cw_move(&b,1,0,CW_STEP,&hit) && b.board.echo.cell[1]==2);
    assert(ts_cw_undo(&b) && b.board.echo.count==1 && b.board.echo.cell[1]==8);
    ts_cw_match(&b);assert(!b.board.echo.mode);
}

static void echo_music_test(void)
{
    const unsigned rates[]={8000,44100,48000,96000,192000};
    for(unsigned i=0;i<sizeof(rates)/sizeof(*rates);i++){
        TsCwBoard b;ts_cw_init(&b);b.bpm=120;
        assert(ts_cw_echo_start(&b,CW_ECHO_GUIDED));
        TsCwAction action;
        while(ts_cw_pilot(&b,&action)){}
        TsCwSynth s={0},plain={0},filtered={0};
        ts_cw_prepare(&b,rates[i],&s.program);ts_cw_start(&s);
        assert(s.program.echo_count==8);
        TsCwFilterPlan plan;ts_cw_filter_prepare(&b,rates[i],&plan);
        TsCwFilter fx={.target=1};ts_cw_filter_set(&fx,&plan);
        filtered.program=s.program;ts_cw_start(&filtered);
        ts_cw_echo_start(&b,0);ts_cw_prepare(&b,rates[i],&plain.program);ts_cw_start(&plain);
        double heard[8]={0};
        /* Two complete bars. The second must sound every earned note. */
        for(unsigned j=0;j<4*rates[i];j++){
            TsStereoFrame echo=ts_cw_mix(&s),base=ts_cw_mix(&plain),take;
            assert(isfinite(echo.l) && isfinite(echo.r) && fabsf(echo.l)<.70f && fabsf(echo.r)<.70f);
            if(j>=2*rates[i])heard[j*4/rates[i]-8]+=fabs(echo.l-base.l)+fabs(echo.r-base.r);
            TsStereoFrame wet=ts_cw_process(&filtered,&fx,(TsStereoFrame){0},.8f,&take);
            assert(!wet.l && !wet.r && !filtered.echo_active && !take.l && !take.r);
            assert(filtered.step==s.step && filtered.phase==s.phase);
        }
        for(int n=0;n<8;n++)assert(heard[n]>1);
        assert(fx.echo_dip>=0 && !filtered.voice[CW_PLATE].y[0]);
        /* A real input is carved, never boosted. Compare with the same
           filter plan and a silent rhythm clock at the same settled gain. */
        TsCwFilter reference=fx;
        reference.echo_dip=0;
        TsCwSynth clean=filtered;
        clean.program.echo_count=clean.echo_seen=0;clean.echo_pulse=0;
        double reduction=0;
        for(unsigned n=0;n<rates[i]/4;n++){
            TsStereoFrame in={.4f,.3f},take;
            TsStereoFrame cut=ts_cw_process(&filtered,&fx,in,1,&take);
            TsStereoFrame raw=ts_cw_process(&clean,&reference,in,1,&take);
            assert(fabsf(cut.l)<=fabsf(raw.l) && fabsf(cut.r)<=fabsf(raw.r));
            reduction+=fabs(raw.l-cut.l)+fabs(raw.r-cut.r);
        }
        assert(reduction>1);
        b.bpm=0;b.board.echo=(TsCwEcho){.count=1,.mode=1,.cell={2,3,4,5}};
        ts_cw_prepare(&b,rates[i],&plain.program);
        ts_cw_mix(&plain);assert(plain.echo_active==1);
    }
}

static void echo_controls_test(void)
{
    launch();click_control(CW_ECHO);
    assert(cw.game.board.echo.mode==CW_ECHO_GUIDED && cw.sound.playing);
    assert(render(12)>0);
    press(SDLK_i,0);assert(!cw.pilot && cw.until);
    click_control(CW_NEXT);assert(cw.game.board.echo.mode==CW_ECHO_MEMORY);
    click_control(CW_DROP);assert(!strncmp(cw.message,"ECHO / ",7));
    press(SDLK_F3,0);assert(!cw.game.board.echo.mode);
    press(SDLK_F3,KMOD_SHIFT);assert(cw.game.board.echo.mode==CW_ECHO_MEMORY);
    press(SDLK_F2,0);click_control(CW_SCORE_RECORD);assert(cw.score.recording);
    press(SDLK_p,0);assert(cw.pilot);
    for(int n=0;cw.pilot && n<505;n++){
        cw_update(device,&sound,cw.next);
        assert(render(1)>0);
        if(n==2)press(SDLK_g,0);
    }
    assert(!cw.pilot && cw.game.board.echo.count==8 && cw.sound.playing);
    assert(cw.sound.program.echo_count==8 && !cw.rescue_at);
    assert(render(40)>0);
    press(SDLK_F2,0);click_control(CW_SCORE_RECORD);
    assert(!cw.score.unsaved && !cw.score.recording && cw.score.duration>200);
    char path[1200];SDL_strlcpy(path,cw.score.path,sizeof path);
    press(SDLK_z,0);assert(cw.sound.program.echo_count==7);
    assert(cw_score_load(path) && !remove(path));
    click_control(CW_SCORE_REPLAY);assert(cw.score.home);
    for(unsigned n=0;n<500 && cw.sound.program.echo_count<8;n++){
        assert(render(1)>0);cw_update(device,&sound,SDL_GetTicks());
    }
    assert(cw.score.home && cw.sound.program.echo_count==8);
    press(SDLK_BACKSPACE,0);
    assert(!cw.score.home && cw.game.board.echo.count==7);
    press(SDLK_m,0);assert(cw.game.match && !cw.sound.program.echo_count);
    press(SDLK_ESCAPE,0);
}
