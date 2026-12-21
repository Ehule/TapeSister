static void adventure_test(void)
{
    TsCwBoard b;ts_cw_init(&b);b.campaign=CW_ADVENTURE;b.match=1;
    for(int level=1;level<=CW_CHAMBERS;level++){
        ts_cw_stage(&b,level,75);
        TsCwPassage p=ts_cw_passage(&b);
        uint64_t spans=p.span[0]|p.span[1];
        assert(p.name && p.key[0] && p.span[0] && (p.key[1]!=0)==(level>4));
        assert(b.board.remaining && (b.board.voids&spans)==spans);
        assert(!(b.board.posts&spans) && ts_cw_check(&b)==CW_SOLVABLE);
        int escape=0;
        for(int i=0;!escape && i<200;i++){
            TsCwAction hint,act;TsCwPiece drop;
            assert(ts_cw_hint(&b,&hint,&drop));
            uint64_t old=b.board.voids;
            assert(ts_cw_pilot(&b,&act) && act.body==hint.body && act.dx==hint.dx && act.dy==hint.dy);
            if(old!=b.board.voids){
                uint64_t raised=old&~b.board.voids;
                assert(act.pushed && act.unlocked && (raised==p.span[0] || raised==p.span[1]));
                TsCwBoard retry=b;
                assert(ts_cw_undo(&retry) && retry.board.voids==old);
                assert(ts_cw_check(&retry)==CW_SOLVABLE);
                assert(ts_cw_move(&retry,act.dx,act.dy,CW_PUSH,&hint) && hint.unlocked);
                assert(retry.board.voids==b.board.voids);
                assert(ts_cw_recover(&retry,&hint,1) && (retry.board.voids&spans)==spans);
            }
            escape=act.escape;
        }
        assert(escape && !(b.board.voids&spans) && ts_cw_open(&b));
        assert(b.board.points==75+250u*(b.board.count-1));
    }
    ts_cw_stage(&b,CW_CHAMBERS+1,0);
    assert(!strcmp(ts_cw_passage(&b).name,"THREAD THE REEL"));
    assert(ts_cw_read_room(&b,"#####\n#@$.#\n#####\n") && !ts_cw_passage(&b).name);
}

static void movement_test(void)
{
    launch();assert(!cw.per_level);
    click_control(CW_ENTER_ADVENTURE);
    assert(cw.game.campaign==CW_ADVENTURE && cw.game.stage==1 && cw.game.match);
    press(SDLK_SPACE,0);cw.recipe.seed=54283;
    press(SDLK_u,0);assert(cw.panel==2);
    click_control(CW_LEVEL_BANK);assert(cw.job && cw.per_level==CW_LEVEL_NEW);
    bank_wait();
    cw.material=CW_STEEL;click_control(CW_BANK_LOCK);
    uint32_t steel=cw.recipe.parent[CW_STEEL],copper=cw.recipe.parent[CW_COPPER];
    float *old=cw.materials.texture[CW_COPPER].data;
    assert(steel && copper && old && render(10)>0);
    press(SDLK_ESCAPE,0);press(SDLK_r,KMOD_SHIFT);
    assert(!cw.job && cw.recipe.parent[CW_COPPER]==copper);
    for(int i=0;!cw.flight && i<80;i++){
        TsCwAction act;assert(ts_cw_pilot(&cw.game,&act));
        cw_action(device,&sound,act,0,SDL_GetTicks());
        if(cw.lifting){cw_draw(cw.lift_at+180);press(SDLK_g,0);cw_draw(cw.lift_at+200);press(SDLK_g,0);}
    }
    assert(cw.flight==1);
    cw_update(device,&sound,cw.flight_at+CW_EXIT_MS+CW_JUMP_MS);
    assert(cw.job && cw.game.stage==2 && cw.sound.previous==&cw.release);
    bank_wait();
    assert(cw.recipe.parent[CW_COPPER]!=copper && cw.recipe.parent[CW_STEEL]==steel);
    assert(cw.release.bank->texture[CW_COPPER].data==old && cw.retired.texture[CW_COPPER].data==old);
    assert(cw.materials.texture[CW_COPPER].data!=old && render(50)>0);
    cw_update(device,&sound,cw.flight_at+450);assert(!cw.flight);
    press(SDLK_u,0);click_control(CW_LEVEL_BANK);
    assert(cw.per_level==CW_LEVEL_VARY);bank_wait();
    copper=cw.recipe.parent[CW_COPPER];
    uint32_t variant=cw.recipe.variation[CW_COPPER];assert(variant);
    cw_links_room(device);cw_links_room(device);bank_wait();
    assert(cw.recipe.parent[CW_COPPER]==copper && cw.recipe.variation[CW_COPPER]!=variant);
    assert(cw.recipe.parent[CW_STEEL]==steel && !cw.recipe.variation[CW_STEEL]);
    cw_links_room(device);click_control(CW_LEVEL_BANK);bank_wait();
    assert(!cw.per_level && !view.config.counterweight_per_level);
    TsCwBankRecipe held=cw.recipe;cw_links_room(device);
    assert(!cw.job && !memcmp(&held,&cw.recipe,sizeof held));
    assert(render(1250)>0 && !cw.sound.previous);
    cw_close(device,&sound,1);
    assert(!sound.counterweight);
    /* Drain the host output after the last live block, then verify silence. */
    render(4);
    assert(render(5)==0);
}
