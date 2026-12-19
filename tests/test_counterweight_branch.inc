/* Drive F2 through the SDL controller. The writer receives the board's
   real stereo callback. Only synthesized material is used in this case. */
static void score_branch_test(void)
{
    cw_show(host,device,&sound,&view);
    cw.recipe.seed=12345;
    press(SDLK_u,0);click_control(CW_ROLL);bank_wait();
    TsCwBankRecipe initial=cw.recipe;
    assert(initial.source==CW_GENERATE && initial.parent[CW_STEEL]);
    press(SDLK_F2,0);click_control(CW_SCORE_PAIR);
    assert(cw.score.recording && cw.score.paired && cw.writer && !cw.panel);
    assert(render(90)>0);
    press(SDLK_d,KMOD_SHIFT);
    assert(cw.game.board.piece[1].x==5);
    /* A long rest is elapsed musical time, not a stream of dummy moves. */
    assert(render(90)>0);
    press(SDLK_a,0);
    assert(render(90)>0);
    press(SDLK_F2,0);click_control(CW_SCORE_RECORD);
    assert(!cw.writer && !cw.score.paired && !cw.score.unsaved && cw.ready);
    assert(cw.score.duration==1440 && ts_performance_recorder_frames(&cw.capture)==69120);
    char original[1200],wav[1200],sibling[1216];
    SDL_strlcpy(original,cw.score.path,sizeof original);
    SDL_strlcpy(wav,cw.capture.path,sizeof wav);
    SDL_strlcpy(sibling,wav,sizeof sibling);strcpy(strrchr(sibling,'.'),".cwscore");
    assert(!strcmp(sibling,original));
    printf("Pair %s / %s, %u cues, %u ms\n",wav,original,cw.score.count,cw.score.duration);
    assert(cw_score_load(original) && cw.score.has_bank);
    assert(cw.score.bank.seed==initial.seed && cw.score.bank.parent[CW_STEEL]==initial.parent[CW_STEEL]);
    press(SDLK_u,0);click_control(CW_SOURCE);assert(!cw.sound.bank);
    press(SDLK_F2,0);
    click_control(CW_SCORE_NEXT);
    unsigned fork=cw.score.fork;
    assert(fork && cw_cue_time(cw.score.cue+fork)==480);
    click_control(CW_SCORE_NEXT);
    assert(cw_cue_time(cw.score.cue+cw.score.fork)==960);
    click_control(CW_SCORE_PREV);assert(cw.score.fork==fork);
    cw_draw(SDL_GetTicks());
    CwCue point=cw.score.cue[fork];
    /* Keeping the board still for five minutes must preserve the entire rest.
       Advance just the score clock so this remains a fast regression. */
    assert(cw_elapsed(&cw.score,cw.score.origin+UINT64_C(300)*48000)==300000);
    for(int pass=0;pass<2;pass++){
        click_control(CW_SCORE_REPLAY);assert(cw.score.home);
        Uint32 now=SDL_GetTicks();
        render(89);cw_update(device,&sound,now+475);assert(cw.game.board.piece[1].x==4);
        render(1);cw_update(device,&sound,now+480);assert(cw.game.board.piece[1].x==5);
        render(90);cw_update(device,&sound,now+960);
        assert(cw.score.cursor==cw.score.count && cw.score.home);
        render(90);cw_update(device,&sound,now+1440);assert(!cw.score.home);
        press(SDLK_F2,0);
    }
    click_control(CW_SCORE_BANK);
    bank_wait();
    assert(cw.sound.bank && cw.recipe.source==CW_GENERATE && cw.recipe.seed==initial.seed);
    assert(cw.recipe.parent[CW_STEEL]==initial.parent[CW_STEEL]);
    click_control(CW_SCORE_BRANCH);
    assert(cw.score.recording && cw.writer && cw.game.board.piece[1].x==5);
    assert(!cw.game.history && !cw.game.steps && !cw.pilot);
    assert(cw.score.count==1 && !cw_cue_time(cw.score.cue));
    render(40);press(SDLK_p,0);assert(cw.pilot);
    cw_update(device,&sound,cw.next);render(30);
    press(SDLK_LEFT,0);assert(!cw.pilot && cw.score.recording);
    render(30);press(SDLK_BACKSPACE,0);
    assert(!cw.score.recording && !cw.writer && !cw.score.unsaved);
    assert(strcmp(original,cw.score.path) && strcmp(wav,cw.capture.path));
    char branch[1200],branch_wav[1200];
    SDL_strlcpy(branch,cw.score.path,sizeof branch);SDL_strlcpy(branch_wav,cw.capture.path,sizeof branch_wav);
    assert(cw_score_load(branch) && cw.score.count>1);
    assert(cw_score_load(original) && !memcmp(&point,cw.score.cue+fork,sizeof point));
    assert(cw.score.duration==1440);
    /* The first format lacks continuation state. Preserve replay and
       never manufacture bindings or a branch from absent bytes. */
    unsigned char old[16]="CWSCORE\1";
    cw_put(old+8,1,4);cw_put(old+12,200,4);
    char legacy[1220];
    snprintf(legacy,sizeof legacy,"%s.v1",original);
    FILE *file=fopen(legacy,"wbx");assert(file);
    assert(fwrite(old,1,16,file)==16);
    cw.score.cue[0].bytes[255]=0;
    assert(fwrite(cw.score.cue,1,256,file)==256 && !fclose(file));
    assert(cw_score_load(legacy) && !cw.score.has_bank);
    assert(cw_hit(cw_rect[CW_SCORE_BRANCH].x+8,cw_rect[CW_SCORE_BRANCH].y+8)!=CW_SCORE_BRANCH);
    assert(!remove(legacy));
    cw_close(device,&sound,1);
    if(!SDL_getenv("TS_KEEP_SCORE_TEST")){
        assert(!remove(wav) && !remove(original));
        assert(!remove(branch_wav) && !remove(branch));
    }
}
