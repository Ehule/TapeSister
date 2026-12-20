/* Use the user-facing window and clipboard path. The other UI tests launch
   with persistence disabled so no run reads or writes a player's saves. */
static void progress_test(void)
{
    const char *path="cw-progress-test.txt";
    remove(path);
    SDL_setenv("TAPESISTER_COUNTERWEIGHT_PROGRESS",path,1);
    launch();
    assert(!cw.game.match && cw.game.stage==1);
    assert(!SDL_SetClipboardText(" wh-20\r\n"));press(SDLK_v,KMOD_CTRL);
    assert(cw.game.match && cw.game.campaign==CW_WAREHOUSE && cw.game.warehouse==20);
    assert(cw.game.stage==20 && !cw.game.stage_start);
    assert(!SDL_SetClipboardText("WH-20-1234-1"));click_control(CW_DROP);
    assert(cw.game.board.points==1234 && cw.game.floor==1);
    TsCwLayout start=cw.game.board;
    press(SDLK_q,0);click_control(CW_NEXT);
    char *code=SDL_GetClipboardText();
    assert(code && !strcmp(code,"WH-20-1234-1"));SDL_free(code);
    const char *bad[]={"","W","WH-","WH-0","WH-100000000","WH-3-4294967296-0",
        "WH-1-4-99","MX-1_","CW-FF-1","CS-01234567-2x","NA-1","WH-20-1"};
    for(size_t i=0;i<SDL_arraysize(bad);i++){
        assert(!SDL_SetClipboardText(bad[i]));press(SDLK_v,KMOD_CTRL);
        assert(cw.game.stage==20 && cw.game.stage_start==1234 && cw.game.floor==2);
    }
    int walked=0,pushed=0;
    for(int k=0;k<60 && (!walked || !pushed);k++){
        TsCwAction act;TsCwPiece drop;
        assert(ts_cw_hint(&cw.game,&act,&drop) && !act.arrival && !act.ballast);
        TsCwPiece from=cw.game.board.piece[act.body];
        TsCwLayout before;memcpy(&before,&cw.game.board,sizeof before);
        int history=cw.game.history;
        click_control(CW_HINT);
        assert(cw.hint.kind==(act.body?CW_CUE_PUSH:CW_CUE_WALK));
        assert(cw.hint.body==act.body && cw.hint.x==from.x+act.dx && cw.hint.y==from.y+act.dy);
        assert(history==cw.game.history && !memcmp(&before,&cw.game.board,sizeof before));
        press(SDLK_RIGHTBRACKET,0);cw_motion(device,&sound,cw.turn_at+CW_TURN_MS);
        cw_draw(SDL_GetTicks());press(SDLK_g,0);cw_draw(SDL_GetTicks());press(SDLK_g,0);
        assert(cw.hint.kind && !cw.pilot);
        press(SDLK_i,0);assert(!cw.hint.kind);press(SDLK_i,0);assert(cw.hint.kind);
        cw_walk(device,&sound,act.dx,act.dy,act.body?CW_PUSH:CW_STEP,SDL_GetTicks());
        assert(!cw.hint.kind && cw.game.board.piece[act.body].x==from.x+act.dx &&
               cw.game.board.piece[act.body].y==from.y+act.dy);
        if(act.body)pushed++;else walked++;
    }
    assert(walked && pushed);
    press(SDLK_ESCAPE,0);assert(!cw.window);
    launch();
    assert(cw.game.stage==20 && cw.game.warehouse==20 && cw.game.floor==1 && cw.game.match);
    assert(!cw.sound.playing && !cw.pilot && !cw.game.history && !cw.hint.kind);
    assert(cw.game.board.points==1234 && !memcmp(cw.game.board.piece,start.piece,sizeof start.piece));
    assert(!SDL_SetClipboardText("WH-9"));press(SDLK_v,KMOD_CTRL);
    assert(cw.practice && cw.game.stage==9 && !cw.game.board.points);
    press(SDLK_ESCAPE,0);launch();assert(cw.game.stage==20 && cw.game.board.points==1234);
    assert(!SDL_SetClipboardText("CS-02CD10FF-15"));press(SDLK_v,KMOD_CTRL);
    assert(cw.game.board.form==CW_ZIGZAG && cw.game.puzzle_seed==0x02cd10ffu);
    press(SDLK_ESCAPE,0);launch();
    assert(cw.game.stage==15 && cw.game.campaign==CW_SHAPES && cw.game.puzzle_seed==0x02cd10ffu);
    for(int i=0;i<3;i++)press(SDLK_j,KMOD_SHIFT);
    assert(cw.game.stage==20 && cw.game.warehouse==20 && cw.game.stage_start==1234);
    /* Even Esc during the drop must unlock the next room. */
    for(int step=0;!cw.flight && step<500;step++){
        TsCwAction act;assert(ts_cw_pilot(&cw.game,&act));
        cw_action(device,&sound,act,0,SDL_GetTicks());
    }
    assert(cw.flight==1);
    unsigned points=cw.game.board.points;
    assert(points>1234);
    press(SDLK_ESCAPE,0);launch();
    assert(cw.game.stage==21 && cw.game.warehouse==21 && cw.game.board.points==points);
    assert(ts_cw_read_room(&cw.game,"#####\n#@$.#\n#####\n"));
    press(SDLK_ESCAPE,0);launch();assert(cw.game.stage==21 && cw.game.warehouse==21);
    press(SDLK_y,0);assert(cw.game.stage==15 && cw.game.puzzle_seed==0x02cd10ffu);
    cw_close(device,&sound,1);
    /* Read a pre-expansion save directly, including its original floor, score and siblings. */
    FILE *old=fopen(path,"wb");assert(old);
    fputs("WH-24-4000-1\nMX-3-200-2\nAD-9-500-3\n",old);assert(!fclose(old));
    launch();assert(cw.game.stage==24 && cw.game.warehouse==24 && cw.game.stage_start==4000);
    assert(cw.game.floor==1 && cw.levels[CW_ADVANCED].stage==9);
    press(SDLK_F6,0);assert(cw.game.stage==1 && cw.game.campaign==CW_ADVENTURE);
    assert(!SDL_SetClipboardText("AV-6-2000-2"));press(SDLK_v,KMOD_CTRL);
    press(SDLK_ESCAPE,0);launch();
    assert(cw.game.stage==6 && cw.game.campaign==CW_ADVENTURE && cw.game.stage_start==2000);
    assert(cw.levels[CW_WAREHOUSE].stage==24 && cw.levels[CW_WAREHOUSE].points==4000);
    click_control(CW_NEXT);code=SDL_GetClipboardText();
    assert(code && !strcmp(code,"AV-6-2000-2"));SDL_free(code);
    assert(!SDL_SetClipboardText("WH-64-4000-1"));press(SDLK_v,KMOD_CTRL);
    for(int step=0;!cw.flight && step<500;step++){
        TsCwAction act;assert(ts_cw_pilot(&cw.game,&act));
        cw_action(device,&sound,act,0,SDL_GetTicks());
    }
    assert(cw.flight==1);press(SDLK_ESCAPE,0);launch();
    assert(cw.game.stage==65 && cw.game.warehouse==65 && cw.game.stage_start==5000);
    assert(cw.levels[CW_MIXED].stage==3 && cw.levels[CW_ADVANCED].stage==9);
    cw_close(device,&sound,1);
    assert(!remove(path));
    SDL_setenv("TAPESISTER_COUNTERWEIGHT_PROGRESS","off",1);
}
