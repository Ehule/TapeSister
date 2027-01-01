#ifdef NDEBUG
#undef NDEBUG
#endif
#define SDL_MAIN_HANDLED
#define main tapesister_application_main
#include "../src/main_sdl.c"
#undef main
#include "../src/game_host.inc"
#include <assert.h>

static AudioState sound;
static TsUiState view;
static TsInstrument bank;
static SDL_Window *host;
static SDL_AudioDeviceID device;

static void mechanics(void)
{
    TsCwBoard b;TsCwAction act;ts_cw_init(&b);
    float before[2],after[2];
    ts_cw_balance(&b.board,before);
    assert(ts_cw_move(&b,1,0,CW_PRESS,&act) && act.rub>0 && !act.dx);
    assert(ts_cw_move(&b,1,0,CW_STEP,&act) && b.board.piece[0].x==3 && act.hit>0);
    assert(ts_cw_move(&b,1,0,CW_PUSH,&act) && b.board.piece[1].x==5);
    assert(ts_cw_move(&b,-1,0,CW_PULL,&act) && b.board.piece[1].x==4);
    assert(ts_cw_undo(&b) && ts_cw_undo(&b) && !ts_cw_undo(&b));
    assert(ts_cw_move(&b,-1,0,CW_STEP,&act));
    ts_cw_balance(&b.board,after);
    assert(before[0]!=after[0] && before[1]!=after[1]); /* Player alone. */
    for(int k=0;k<250;k++)ts_cw_tick(&b,.033f);
    assert(fabsf(b.tilt[0]-after[0])<.001f);
    assert(ts_cw_drop(&b,&act) && ts_cw_drop(&b,&act) && act.stacked);
    assert(ts_cw_undo(&b) && !b.board.extra[7]);
    assert(ts_cw_undo(&b) && b.board.count==7);
    for(int seed=0;seed<40;seed++){
        ts_cw_init(&b);b.seed=seed;
        for(int k=0;k<2400;k++){
            assert(ts_cw_pilot(&b,&act));
            assert(b.board.count<=CW_PIECES && b.steps>=0 && b.steps<=64);
            assert(b.walking<80);
            for(int j=0;j<b.board.count;j++){
                TsCwPiece p=b.board.piece[j];assert(ts_cw_at(&b.board,p.x,p.y)==j);
            }
        }
        assert(b.board.count==CW_PIECES);
    }
    TsCwSynth s={0};ts_cw_start(&s);
    for(int k=0;k<60;k++){
        b.floor=k%CW_PLAYER;b.root=k%12;b.scale=k%CW_SCALES;
        unsigned rate=k%3==0?44100:k%3==1?48000:96000;
        ts_cw_prepare(&b,rate,&s.program);
        double root=atan2(s.program.tone[CW_PLATE].sine[0],s.program.tone[CW_PLATE].cosine[0])*rate/(2*M_PI);
        assert(fabs(root-32.7031956626*exp2(b.root/12.))<.0001);
        for(int j=0;j<CW_PIECES;j++)ts_cw_strike(&s,(TsCwAction){j,0,0,1,1});
        double sum=0;
        for(int i=0;i<4096;i++){
            TsStereoFrame f=ts_cw_mix(&s);sum+=fabs(f.l)+fabs(f.r);
            assert(fabsf(f.l)<.7f && fabsf(f.r)<.7f);
        }
        assert(sum>1);
    }
    s.playing=0;
    for(int i=0;i<2000;i++)ts_cw_mix(&s);
    assert(!s.gain && !ts_cw_mix(&s).l);
}

static void match_test(void)
{
    TsCwBoard b;TsCwAction act;ts_cw_init(&b);
    assert(!b.match && ts_cw_goal(&b)==2);
    unsigned wait=b.clock_ms;
    assert(!ts_cw_clock(&b,90000,&act) && b.clock_ms==wait);
    ts_cw_match(&b);
    assert(ts_cw_drop(&b,&act) && ts_cw_undo(&b));
    assert(ts_cw_move(&b,1,0,CW_PUSH,&act) && act.cleared==6);
    assert(b.board.points==200 && b.board.groups==1 && b.board.selected==3);
    assert(ts_cw_at(&b.board,5,5)==-1 && ts_cw_at(&b.board,6,5)==-1);
    float t[2],u[2];ts_cw_balance(&b.board,t);
    b.board.piece[1].kg=200;ts_cw_balance(&b.board,u);
    assert(t[0]==u[0] && t[1]==u[1]);
    assert(ts_cw_undo(&b) && !b.board.cleared && !b.board.points && !b.board.groups);
    b.board.piece[2].y=4; /* Only diagonal contact after this push. */
    assert(ts_cw_move(&b,1,0,CW_PUSH,&act) && !act.cleared);
    b.push_only=1;b.campaign=2;
    for(int stage=1;stage<=120;stage++){
        ts_cw_stage(&b,stage,500);
        int size=ts_cw_goal(&b);
        int socket=b.board.socket;
        if(stage==5 || stage==6)assert(socket && b.board.delivery==(stage==6));
        if(stage>1)assert(b.board.voids && b.board.posts);
        assert(size>=2 && size<=8);
        unsigned sets=ts_cw_sets(&b);
        unsigned bonus=0;
        for(int j=1;j<b.board.count;j++)bonus+=100u*b.board.extra[j];
        assert(!ts_cw_match(&b).cleared && !ts_cw_match(&b).cleared);
        int gate=b.board.gate,fuse=b.board.fuse;
        if(stage==2 || stage==4)assert(gate);
        if(stage==3 || stage==4)assert(fuse);
        assert(!b.history && b.board.remaining>0);
        int done=0,opened=0,broken=0;
        for(int n=0;n<300 && !done;n++){
            if(stage%2)ts_cw_clock(&b,8000,&act);
            assert(ts_cw_pilot(&b,&act));
            assert(!act.over && !(b.board.cleared&(1u<<b.board.selected)));
            if(act.unlocked){assert(act.unlocked==gate && !b.board.gate);opened++;}
            if(act.blast){assert(act.blast==fuse && !b.board.fuse);broken++;}
            done=act.escape;
            for(int i=0;i<b.board.count;i++){
                TsCwPiece p=b.board.piece[i];
                if(!(b.board.cleared&(1u<<i)))assert(ts_cw_at(&b.board,p.x,p.y)==i);
            }
        }
        assert(done && ts_cw_open(&b) && opened==!!gate && broken==!!fuse);
        assert(b.board.groups==sets && b.board.points==500u+bonus+50u*sets*(sets+1)*size+150u*opened+250u*broken+(socket?300:0));
        assert(!ts_cw_clock(&b,60000,&act));
    }
}

static void match_entry_test(void)
{
    TsCwBoard b;TsCwAction act;ts_cw_init(&b);
    /* Finish a pair in Free Play, then turn on Match without moving again. */
    assert(ts_cw_move(&b,1,0,CW_PUSH,&act) && !act.cleared);
    TsCwLayout before=b.board;
    act=ts_cw_match(&b);
    assert(b.match && act.cleared==6 && b.board.points==200 && b.board.groups==1);
    assert(b.history==2 && !b.board.remaining && b.board.selected==3);
    assert(!ts_cw_match(&b).cleared && !ts_cw_match(&b).cleared);
    assert(b.history==2 && b.board.points==200 && ts_cw_undo(&b));
    assert(!memcmp(&b.board,&before,sizeof before));
    assert(ts_cw_undo(&b) && b.board.piece[1].x==4);

    /* A bent triple, an independent stack of three, a diagonal pair and
       a sphere gate all on the same board. A retired slot can't match. */
    ts_cw_init(&b);b.stage=2;
    b.board=(TsCwLayout){.count=10,.gate=32,.hatch=55,.selected=3,.cleared=1u<<9,
        .piece={{7,7,CW_PLAYER,35},{0,0,CW_WOOD,30},{0,1,CW_WOOD,30},{1,1,CW_WOOD,30},
            {6,3,CW_GLASS,20},{3,4,CW_WOOD,30},{4,5,CW_WOOD,30},
            {1,6,CW_ORB,25},{2,6,CW_ORB,25},{3,5,CW_WOOD,30}}};
    b.board.extra[4]=2;b.board.extra[5]=1;
    before=b.board;
    act=ts_cw_match(&b);
    assert(act.cleared==0x19e && act.unlocked==32 && !b.board.gate);
    assert(b.board.groups==2 && act.stack_bonus==200 && b.board.points==1250 && b.board.selected==5);
    assert(ts_cw_undo(&b) && !b.history && !memcmp(&b.board,&before,sizeof before));

    /* Match the entire board, even if the hatch opens partway through. */
    ts_cw_init(&b);b.board.count=9;
    for(int i=1;i<9;i++)b.board.piece[i]=(TsCwPiece){(i-1)%2,2*((i-1)/2),CW_GLASS,20};
    act=ts_cw_match(&b);
    assert(act.cleared==0x1fe && ts_cw_open(&b) && b.board.points==1800);
    assert(b.board.groups==3 && b.board.combo==3 && b.board.selected==0);
    assert(ts_cw_undo(&b) && !ts_cw_open(&b) && !b.board.cleared && !b.history);

    /* Even a like pair directly on adjacent pads stays in a warehouse. */
    ts_cw_init(&b);b.board.goals=UINT64_C(3)<<45;b.board.piece[1].x=5;
    before=b.board;
    assert(!ts_cw_match(&b).cleared && !memcmp(&before,&b.board,sizeof before) && !b.history);
}

static void stack_test(void)
{
    TsCwBoard b;TsCwAction a;
    ts_cw_init(&b);b.stage=5;b.board.extra[1]=2;
    assert(ts_cw_move(&b,-1,0,CW_PULL,&a) && ts_cw_undo(&b));
    assert(!ts_cw_match(&b).cleared);
    assert(!ts_cw_move(&b,-1,0,CW_PULL,&a) && !b.history);
    assert(ts_cw_move(&b,1,0,CW_PUSH,&a) && !a.cleared && ts_cw_undo(&b));
    b.board.socket=5*8+6;b.board.required=CW_STEEL;b.board.delivery=1;
    assert(ts_cw_move(&b,1,0,CW_PUSH,&a) && a.patched && a.stack_bonus==200);
    assert(b.board.points==500 && ts_cw_undo(&b) && !b.board.points);
    b.board.socket=0;b.board.piece[0].x=6;b.board.piece[1].x=7;b.board.piece[2].x=2;
    b.board.points=400;b.board.combo=2;
    assert(ts_cw_move(&b,1,0,CW_PUSH,&a) && a.over && a.penalty==300);
    assert(b.board.points==100 && !b.board.combo && ts_cw_undo(&b));
    assert(b.board.points==400 && b.board.combo==2 && b.board.extra[1]==2);
    b.board.points=50;
    assert(ts_cw_move(&b,1,0,CW_PUSH,&a) && a.penalty==50 && !b.board.points);
}

static void challenge_test(void)
{
    TsCwBoard b;TsCwAction act;ts_cw_init(&b);ts_cw_match(&b);
    TsCwPiece incoming;
    assert(ts_cw_incoming(&b,&incoming));
    assert(!ts_cw_clock(&b,b.clock_ms-1,&act) && b.clock_ms==1);
    assert(ts_cw_clock(&b,1,&act) && act.hit==1 && b.board.count==8);
    assert(ts_cw_at(&b.board,incoming.x,incoming.y)==act.body);
    b.clock_mode=CW_UNTIMED;
    assert(!ts_cw_clock(&b,90000,&act));
    b.board.posts=UINT64_C(1)<<(5*8+5);
    assert(ts_cw_move(&b,1,0,CW_PUSH,&act) && !act.dx && !act.over);
    b.board.posts=UINT64_C(1)<<(5*8+2);
    assert(!ts_cw_move(&b,-1,0,CW_STEP,&act));
    b.board.posts=0;b.push_only=1;
    assert(!ts_cw_move(&b,-1,0,CW_PULL,&act));
    b.push_only=0;
    assert(ts_cw_move(&b,-1,0,CW_PULL,&act) && ts_cw_undo(&b));
    b.board.piece[0].x=6;b.board.piece[1].x=7;b.board.piece[2].x=2;
    b.board.points=300;b.board.combo=2;
    assert(ts_cw_move(&b,1,0,CW_PUSH,&act) && act.over);
    assert(b.board.points==200 && !b.board.combo && (b.board.cleared&2));
    TsCwSynth s={0};ts_cw_start(&s);ts_cw_prepare(&b,48000,&s.program);
    ts_cw_strike(&s,act);assert(s.sweep==1);
    for(int i=0;i<49000;i++)assert(isfinite(ts_cw_mix(&s).l));
    assert(s.sweep<=0 && ts_cw_undo(&b) && b.board.combo==2 && b.board.points==300);
    for(int stage=2;stage<=3;stage++){
        ts_cw_stage(&b,stage,0);
        int gate=b.board.gate,fuse=b.board.fuse;
        assert(ts_cw_pilot(&b,&act) && (act.unlocked || act.blast));
        assert(ts_cw_undo(&b) && b.board.gate==gate && b.board.fuse==fuse && !b.board.points);
    }
    ts_cw_stage(&b,1,0);b.board.piece[1].material=CW_SPACE;
    assert(ts_cw_move(&b,1,0,CW_PRESS,&act) && act.space);
    ts_cw_prepare(&b,48000,&s.program);ts_cw_strike(&s,act);
    assert(s.burst==1);
    for(int i=0;i<4800;i++)assert(fabsf(ts_cw_mix(&s).r)<.7f);
    assert(s.space>.3f && s.tail && fabsf(s.damped[0])>0);
    assert(ts_cw_move(&b,1,0,CW_PUSH,&act));ts_cw_prepare(&b,48000,&s.program);
    assert(s.program.space>0);
}

static void room_test(void)
{
    TsCwBoard b;TsCwAction a;ts_cw_init(&b);ts_cw_match(&b);
    b.campaign=CW_WAREHOUSE;
    for(int level=1;level<=CW_WAREHOUSES;level++){
        ts_cw_stage(&b,level,0);
        assert(b.board.goals && b.warehouse==level && b.board.hatch==-1);
        int pushes=b.board.remaining,done=0;
        assert(pushes>=5 && pushes<=44 && !ts_cw_drop(&b,&a));
        assert(!ts_cw_clock(&b,60000,&a));
        for(int step=0;step<500 && !done;step++){
            assert(ts_cw_pilot(&b,&a));
            if(a.body)pushes--;
            assert(!a.cleared && !a.over);
            done=a.escape;
        }
        assert(done && !pushes && b.board.groups==4 && b.board.points==1000);
    }
    ts_cw_stage(&b,1,0);
    TsCwLayout first=b.board;
    ts_cw_stage(&b,65,4000);
    assert(b.warehouse==65 && b.board.points==4000 && b.board.goals!=first.goals);
    ts_cw_stage(&b,CW_WAREHOUSES+1,0);
    assert(b.warehouse==1 && b.board.goals==first.goals && b.board.voids==first.voids);
    b.campaign=CW_MIXED;
    ts_cw_stage(&b,7+3*CW_CLASSIC_WAREHOUSES,0);
    assert(b.warehouse==1 && b.board.goals==first.goals);
    b.campaign=CW_ADVANCED;
    ts_cw_stage(&b,1+2*CW_CLASSIC_WAREHOUSES,0);
    assert(b.warehouse==1 && b.board.advanced);
    b.campaign=CW_WAREHOUSE;
    assert(ts_cw_read_room(&b,"; a small room\r\n#####\r\n#@$.#\r\n#####\r\n"));
    assert(b.warehouse==-1 && b.board.remaining==1);
    TsCwLayout old=b.board;
    assert(!ts_cw_read_room(&b,"#####\n#$@.#\n#####\n"));
    assert(!ts_cw_read_room(&b,"###\n#$@.\n###\n"));
    assert(!memcmp(&old,&b.board,sizeof old));
    assert(ts_cw_pilot(&b,&a) && b.board.groups==1 && ts_cw_open(&b));
    assert(ts_cw_undo(&b) && !ts_cw_open(&b));
    assert(ts_cw_pilot(&b,&a) && ts_cw_open(&b));

    ts_cw_init(&b);ts_cw_match(&b);b.stage=5;
    b.board.count=6;b.board.remaining=0;
    for(int i=1;i<6;i++)b.board.piece[i]=(TsCwPiece){i,2,CW_GLASS,20};
    b.x=2;b.y=2;b.drop=CW_STEEL;
    assert(!ts_cw_drop(&b,&a)); /* occupied by a different material */
    b.forecast=(TsCwPiece){2,2,CW_GLASS,20};
    assert(ts_cw_clock(&b,b.clock_ms,&a) && a.stacked && a.cleared==62);
    assert(b.board.groups==1 && b.board.points==700 && a.stack_bonus==100);
    assert(ts_cw_undo(&b) && !b.board.extra[2] && !b.board.cleared);
    ts_cw_match(&b);b.drop=CW_GLASS;
    assert(ts_cw_drop(&b,&a) && a.stacked && !a.cleared);
    assert(ts_cw_drop(&b,&a) && b.board.extra[2]==2 && !ts_cw_drop(&b,&a));
    assert(b.board.count==6);
    a=ts_cw_match(&b);
    assert(a.cleared==62 && b.board.points==900 && b.board.groups==1 && a.stack_bonus==200);
    assert(ts_cw_undo(&b) && b.board.extra[2]==2 && !b.board.cleared);
    ts_cw_init(&b);ts_cw_match(&b);
    b.board.required=CW_GLASS;
    b.board.piece[1]=(TsCwPiece){4,5,CW_STEEL,80};
    b.board.socket=5*8+6;
    assert(ts_cw_move(&b,1,0,CW_PUSH,&a) && !a.patched && b.board.socket);
    b.board.piece[1].material=CW_GLASS;
    assert(ts_cw_move(&b,1,0,CW_PUSH,&a) && a.patched && !b.board.socket);
    assert(ts_cw_undo(&b) && b.board.socket && !b.board.points);
}

static void material_test(void)
{
    TsCwBoard b;TsCwAction action;TsCwProgram base,cap;
    ts_cw_init(&b);b.campaign=CW_ADVANCED;b.match=1;b.stage=6;
    TsCwLayout *a=&b.board;
    a->advanced=1;a->count=2;a->remaining=0;
    a->piece[1]=(TsCwPiece){4,5,CW_STONE,100};
    ts_cw_prepare(&b,48000,&base);
    b.x=4;b.y=5;b.drop=CW_STONE;
    assert(ts_cw_drop(&b,&action) && ts_cw_load(a,1)==200);
    assert(!ts_cw_move(&b,-1,0,CW_PULL,&action));
    ts_cw_prepare(&b,48000,&cap);
    assert(cap.tone[1].decay>base.tone[1].decay);
    assert(ts_cw_undo(&b));
    b.forecast=(TsCwPiece){4,5,CW_GLASS,20};
    assert(ts_cw_clock(&b,b.clock_ms,&action) && action.stacked && action.body==1);
    assert(ts_cw_top(a,1)==CW_GLASS && ts_cw_load(a,1)==120);
    ts_cw_prepare(&b,48000,&cap);
    assert(cap.count==base.count && base.tone[1].sine[0]==cap.tone[1].sine[0]);
    assert(base.tone[1].sine[2]!=cap.tone[1].sine[2] && cap.tone[1].brightness>base.tone[1].brightness);
    assert(ts_cw_move(&b,1,0,CW_PUSH,&action) && a->piece[1].x==5 && ts_cw_undo(&b));
    b.x=4;b.y=5;b.drop=CW_GLASS;
    assert(ts_cw_drop(&b,&action) && action.peeled==2 && !action.cleared);
    assert(!a->extra[1] && !a->groups && ts_cw_top(a,1)==CW_STONE && ts_cw_undo(&b));
    b.drop=CW_STEEL;
    assert(ts_cw_drop(&b,&action) && ts_cw_jammed(a,1));
    assert(ts_cw_move(&b,1,0,CW_PUSH,&action) && action.jammed && a->piece[1].x==4);
    b.tilt[0]=9;b.tilt[1]=8;
    assert(!ts_cw_gravity(&b,5000,&action) && a->piece[1].x==4);
    b.tilt[0]=b.tilt[1]=0;
    ts_cw_prepare(&b,48000,&cap);
    assert(cap.tone[1].flutter>1 && cap.tone[1].grain>0);
    b.y=4;
    assert(ts_cw_drop(&b,&action) && action.peeled==6 && action.cleared==4);
    assert(!ts_cw_jammed(a,1) && ts_cw_top(a,1)==CW_GLASS && ts_cw_undo(&b));
    assert(ts_cw_undo(&b) && ts_cw_top(a,1)==CW_GLASS);
    /* Two different bases touch with identical exposed caps on Match entry. */
    ts_cw_match(&b);
    b.drop=CW_WOOD;assert(ts_cw_drop(&b,&action));
    b.drop=CW_GLASS;assert(ts_cw_drop(&b,&action));
    action=ts_cw_match(&b);
    assert(action.peeled==6 && !action.cleared && !ts_cw_mixed(a,1) && !ts_cw_mixed(a,2));
    assert(ts_cw_undo(&b) && ts_cw_mixed(a,1) && ts_cw_mixed(a,2));
    a->count=2;
    a->piece[1].material=CW_STEEL;a->upper[1][0]=CW_WATER+1;
    ts_cw_prepare(&b,44100,&cap);assert(cap.tone[1].flutter>.8f);
    a->piece[1].material=CW_COPPER;a->upper[1][0]=CW_FIRE+1;
    ts_cw_prepare(&b,48000,&cap);
    assert(cap.units[CW_COPPER]==1 && cap.units[CW_FIRE]==1);
    /* 0, 6, 11, 14 accelerate into the following downbeat. */
    assert(cap.rhythm[0].heat && cap.rhythm[0].steps==0x4841);
    a->piece[1].material=CW_GLASS;a->upper[1][0]=CW_WIND+1;
    ts_cw_prepare(&b,96000,&cap);assert(cap.tone[1].sweep==1);
    a->upper[1][0]=CW_SPACE+1;
    ts_cw_prepare(&b,48000,&cap);assert(cap.space>.4f);

    /* Same-material stacks peel on contact too. Their four units would
       otherwise finish this set and swallow both bottom cubes. */
    a->piece[1]=(TsCwPiece){4,5,CW_STONE,100};
    a->piece[2]=(TsCwPiece){6,5,CW_STONE,100};a->count=3;
    a->upper[1][0]=a->upper[2][0]=0;a->extra[1]=a->extra[2]=1;
    assert(ts_cw_move(&b,1,0,CW_PUSH,&action) && action.peeled==6);
    assert(!action.cleared && !a->extra[1] && !a->extra[2] && !a->groups);
    assert(ts_cw_undo(&b) && a->extra[1] && a->extra[2]);
}

static void instability_test(void)
{
    TsCwBoard b;TsCwAction action;
    ts_cw_init(&b);b.match=1;
    TsCwLayout *a=&b.board;
    a->count=2;a->points=500;
    a->piece[1]=(TsCwPiece){6,4,CW_STEEL,80};
    b.tilt[0]=9;b.tilt[1]=8;
    assert(!ts_cw_gravity(&b,6000,&action)); /* classic rules */
    a->advanced=1;a->extra[1]=1;a->upper[1][0]=CW_WATER+1;
    b.loading[1]=35;a->hatch=-1;a->goals=UINT64_C(3)<<37;
    a->pad[37]=CW_STEEL+1;a->pad[38]=CW_WATER+1;
    assert(!ts_cw_gravity(&b,4900,&action));
    b.tilt[1]=0;
    assert(!ts_cw_gravity(&b,100,&action) && !b.slip_ms && b.stress_ms==CW_STRESS_MS);
    b.tilt[1]=8;
    assert(!ts_cw_gravity(&b,4999,&action));
    assert(ts_cw_gravity(&b,1,&action) && action.slid && !action.over && a->piece[1].x==7);
    assert(ts_cw_gravity(&b,5000,&action) && action.over && action.penalty==200);
    assert(a->pending==1 && a->cleared==2 && a->points==300);
    assert(!ts_cw_gravity(&b,2999,&action));
    assert(ts_cw_gravity(&b,1,&action) && action.returned && !a->pending && !a->cleared);
    assert(ts_cw_top(a,1)==CW_WATER && ts_cw_at(a,3,4)==1);
    assert(ts_cw_undo(&b) && a->piece[1].x==7 && a->points==500 && !a->pending);
    b.loading[1]=43; /* The player occupies the original bay. */
    assert(ts_cw_gravity(&b,5000,&action) && action.over && a->load_cell==39);
    assert(ts_cw_at(a,7,4)==CW_POST && ts_cw_at(a,3,5)==0);
    assert(ts_cw_gravity(&b,3000,&action) && action.returned && ts_cw_at(a,7,4)==1);
    assert(ts_cw_undo(&b));
    /* Wrong bottom crosses a pad. Correct bottom settles, top rolls on. */
    a->piece[1].x=4;a->piece[1].y=5;
    a->pad[37]=a->pad[38]=0;
    a->goals=(UINT64_C(1)<<45)|(UINT64_C(1)<<46);
    a->pad[45]=CW_WATER+1;a->pad[46]=CW_STEEL+1;
    assert(ts_cw_move(&b,1,0,CW_PUSH,&action) && !action.delivered && !a->filled);
    assert(ts_cw_move(&b,1,0,CW_PUSH,&action) && action.delivered==CW_STEEL+1);
    assert(a->groups==1 && !a->extra[1] && a->piece[1].material==CW_WATER);
    float anchored[2],loose[2];ts_cw_balance(a,anchored);
    TsCwLayout free_load=*a;free_load.groups=0;ts_cw_balance(&free_load,loose);
    assert(hypotf(anchored[0],anchored[1])<hypotf(loose[0],loose[1]));
    assert(ts_cw_undo(&b) && !a->filled && ts_cw_mixed(a,1));

    /* On delivery floor 7 a free loading bay can strand the cargo.
       Reserve the other square and finish without resetting the room. */
    b.campaign=CW_ADVANCED;ts_cw_stage(&b,13,1000);
    for(int k=0;k<4;k++)assert(ts_cw_pilot(&b,&action));
    b.tilt[0]=9;b.tilt[1]=-9;
    assert(ts_cw_gravity(&b,CW_SLIP_MS,&action) && action.over);
    assert(a->pending==3 && a->load_cell==28 && b.loading[3]==52);
    assert(ts_cw_gravity(&b,CW_RELOAD_MS,&action) && action.returned);
    for(int k=0;k<300 && !action.escape;k++)
        assert(ts_cw_pilot(&b,&action) && !action.reset);
    assert(action.escape && a->filled==a->goals);
}

static void free_gravity_test(void)
{
    TsCwBoard b;TsCwAction a;ts_cw_init(&b);
    b.board=(TsCwLayout){.count=3,.selected=1,.points=500,.combo=2,.hatch=-1};
    b.board.piece[0]=(TsCwPiece){3,3,CW_PLAYER,35};
    b.board.piece[1]=(TsCwPiece){6,4,CW_STEEL,80};
    b.board.piece[2]=(TsCwPiece){7,5,CW_STEEL,80};
    b.board.extra[1]=1;
    b.tilt[0]=9;b.tilt[1]=8;
    assert(!b.match && b.free_gravity && ts_cw_gravity_active(&b));
    assert(!ts_cw_gravity(&b,4999,&a) && b.slip_ms==4999);
    b.free_gravity=0;
    assert(!ts_cw_gravity(&b,8000,&a) && !b.slip_ms && !b.stress_ms);
    b.free_gravity=1;b.yaw=180;
    assert(!ts_cw_gravity(&b,4999,&a));
    assert(ts_cw_gravity(&b,1,&a) && a.slid && !a.over && b.board.piece[1].x==7);
    assert(!a.cleared && !b.board.cleared && !b.board.groups && !a.pushed);
    assert(ts_cw_gravity(&b,5000,&a) && a.slid && a.over && b.board.cleared==2);
    assert(!a.penalty && b.board.points==500 && b.board.combo==2);
    assert(ts_cw_undo(&b) && !b.board.cleared && b.board.piece[1].x==7 && b.board.extra[1]);
    b.board.goals=1;assert(!ts_cw_gravity(&b,5000,&a));
    b.board.goals=0;b.board.form=CW_LINE;assert(!ts_cw_gravity(&b,5000,&a));
    b.board.form=0;b.board.echo.mode=CW_ECHO_GUIDED;assert(!ts_cw_gravity(&b,5000,&a));
    b.board.echo.mode=0;b.board.socket=1;assert(!ts_cw_gravity(&b,5000,&a));
    b.board.socket=0;b.match=1;assert(!ts_cw_gravity(&b,5000,&a));

    TsCwProgram home,turned;
    b.yaw=0;ts_cw_prepare(&b,48000,&home);
    b.yaw=180;ts_cw_prepare(&b,48000,&turned);
    assert(home.tone[1].right>home.tone[1].left);
    assert(fabsf(home.tone[1].right-turned.tone[1].left)<1e-5f);
    assert(fabsf(home.tone[1].left-turned.tone[1].right)<1e-5f);
    assert(home.tone[1].sine[0]==turned.tone[1].sine[0]);
}

static void pressure_test(void)
{
    TsCwBoard b;TsCwAction action;TsCwProgram p;
    ts_cw_init(&b);b.match=1;
    TsCwLayout *a=&b.board;a->advanced=1;a->count=3;
    a->piece[1]=(TsCwPiece){5,4,CW_STONE,100};
    a->piece[2]=(TsCwPiece){5,5,CW_GLASS,20};a->extra[2]=1;
    b.tilt[0]=7;assert(!ts_cw_strain(&b));
    b.tilt[0]=8;assert(!ts_cw_gravity(&b,6000,&action) && !b.stress_ms);
    ts_cw_prepare(&b,48000,&p);assert(p.creak>0 && p.strain>0 && p.strain<.5f);
    b.tilt[0]=9;float drive=ts_cw_strain(&b);
    assert(!ts_cw_gravity(&b,2500,&action) && b.stress_ms==2500 && !b.slip_ms);
    assert(ts_cw_strain(&b)>drive && ts_cw_strain(&b)<1);
    b.tilt[0]=10.99f;
    assert(!ts_cw_gravity(&b,30000,&action) && b.stress_ms==CW_STRESS_MS && !b.slip_ms);
    b.tilt[0]=11;
    assert(!ts_cw_gravity(&b,4999,&action) && b.slip_ms==4999);
    ts_cw_prepare(&b,48000,&p);assert(p.creak>1 && p.strain==1);
    b.clean=1;ts_cw_prepare(&b,48000,&p);assert(!p.strain && !p.creak);
    assert(ts_cw_gravity(&b,1,&action) && action.slid && action.body==2);
    b.clean=0;b.tilt[0]=7;
    assert(ts_cw_gravity(&b,1,&action) && action.restored && !b.stress_ms && !b.slip_ms);
    TsCwSynth s={0};ts_cw_prepare(&b,48000,&s.program);ts_cw_start(&s);
    ts_cw_strike(&s,action);assert(s.voice[CW_PLATE].ring && s.burst && !s.voice[0].hit);
    assert(!ts_cw_gravity(&b,1000,&action));
    ts_cw_strike(&s,(TsCwAction){.body=2,.slid=1,.over=1});
    assert(s.sweep && s.voice[CW_PLATE].hit && s.voice[CW_PLATE].rub);
    for(int i=0;i<48000;i++){
        TsStereoFrame f=ts_cw_mix(&s);assert(isfinite(f.l) && isfinite(f.r));
    }
}

static void advanced_test(void)
{
    TsCwBoard b;TsCwAction action;ts_cw_init(&b);
    b.match=1;b.campaign=CW_ADVANCED;b.push_only=1;b.clock_mode=CW_RUSH;
    int doubles=0,jams=0,slips=0;
    for(int stage=1;stage<=128;stage++){
        b.floor=(stage-1)*7%CW_PLAYER;ts_cw_stage(&b,stage,0);
        TsCwLayout *a=&b.board;
        assert(a->advanced && !!a->goals==stage%2);
        if(a->goals){
            assert(b.warehouse==1+stage/2 && !ts_cw_drop(&b,&action));
            doubles+=a->count<5;
        }else{
            assert(ts_cw_mixed(a,a->selected));
            jams+=ts_cw_jammed(a,a->selected);
        }
        int escaped=0;
        for(int step=0;step<500 && !escaped;step++){
            for(int j=0;j<15;j++){
                ts_cw_tick(&b,.1f);ts_cw_trim(&b,100);
                if(ts_cw_gravity(&b,100,&action))slips+=action.slid;
                else ts_cw_clock(&b,100,&action);
            }
            assert(ts_cw_pilot(&b,&action) && !action.reset);
            escaped=action.escape;
        }
        assert(escaped && ts_cw_open(&b));
        if(a->goals)assert(a->groups==4 && a->filled==a->goals);
    }
    assert(doubles==62 && jams>0 && !slips);
    /* Start a new search after a real push and undo. */
    ts_cw_stage(&b,1,0);
    do{assert(ts_cw_pilot(&b,&action));}while(!action.body);
    assert(ts_cw_undo(&b) && !b.board.remaining);
    for(int i=0;i<200;i++){
        assert(ts_cw_pilot(&b,&action) && !action.reset);
        if(action.escape)break;
    }
    assert(action.escape);

    /* A changed room may still have a plausible final push, even if
       those pieces can no longer satisfy the set quota. Never repeat
       that push and its undo indefinitely. */
    ts_cw_stage(&b,2,0);
    for(int i=0;i<200 && b.board.remaining>1;i++)assert(ts_cw_pilot(&b,&action));
    assert(b.board.remaining==1 && b.board.groups==2);
    b.board.groups=0;
    int stopped=0;
    for(int i=0;i<200;i++){
        TsCwLayout before=b.board;
        if(!ts_cw_pilot(&b,&action)){
            assert(!memcmp(&before,&b.board,sizeof before));
            stopped=1;break;
        }
        assert(!action.reset && !action.escape);
    }
    assert(stopped && ts_cw_recover(&b,&action,0));
    for(int i=0;i<200 && !action.escape;i++)assert(ts_cw_pilot(&b,&action) && !action.reset);
    assert(action.escape);
}

static void endless_test(void)
{
    TsCwBoard b;ts_cw_init(&b);b.campaign=CW_ENDLESS;b.match=b.push_only=1;
    b.clock_mode=CW_RUSH;b.puzzle_seed=0x2cd10ffu;
    TsCwAction act;TsCwPiece drop;
    unsigned cages=0,slides=0;
    const int levels[]={1,2,9,12,19,26,27,38,49,51,71,82,102,129,201,310,502,513,10001,99999998};
    for(unsigned j=0;j<sizeof levels/sizeof *levels;j++){
        int stage=levels[j];
        ts_cw_stage(&b,stage,500);
        assert(!b.warehouse && b.board.remaining>0 && !!b.board.goals==!(stage%2));
        TsCwLayout opening=b.board;
        b.floor=(b.floor+5)%CW_PLAYER;b.seed++;
        ts_cw_stage(&b,stage,500);
        assert(b.board.posts==opening.posts && b.board.voids==opening.voids &&
            !memcmp(b.board.piece,opening.piece,sizeof opening.piece));
        assert(ts_cw_check(&b)==CW_SOLVABLE);
        TsCwBoard saved=b;
        assert(ts_cw_hint(&b,&act,&drop) && !memcmp(&b,&saved,sizeof b));
        cages+=!!b.board.chute;
        int done=0;
        for(int k=0;k<600 && !done;k++){
            for(int t=0;t<15;t++){
                ts_cw_tick(&b,.1f);ts_cw_trim(&b,100);
                if(ts_cw_gravity(&b,100,&act))slides+=act.slid && act.delivered;
                else ts_cw_clock(&b,100,&act);
            }
            assert(ts_cw_pilot(&b,&act) && !act.reset);done=act.escape;
        }
        assert(done && ts_cw_open(&b) && b.board.points>500);
    }
    assert(cages>=3 && cages==slides);
    /* Scoring a split, retrying and solving the same split again pays once. */
    ts_cw_stage(&b,36,700);
    do{assert(ts_cw_pilot(&b,&act));}while(!act.delivered);
    unsigned points=b.board.points;
    assert(points>700 && ts_cw_recover(&b,&act,1) && act.reset==2);
    assert(b.board.points==points);
    do{assert(ts_cw_pilot(&b,&act));}while(!act.delivered);
    assert(b.board.points==points);
    do{assert(ts_cw_pilot(&b,&act));}while(!act.delivered);
    assert(b.board.points>points);
    /* The player can still walk here. The crate on the last row cannot
       be pushed back to its pad. Restoring an XSB must keep that room. */
    assert(ts_cw_read_room(&b,"#######\n#     #\n# @$ .#\n#     #\n#######\n"));
    assert(ts_cw_move(&b,0,-1,CW_STEP,&act) && ts_cw_move(&b,1,0,CW_STEP,&act));
    assert(ts_cw_move(&b,0,1,CW_PUSH,&act) && act.body);
    assert(ts_cw_check(&b)==CW_BLOCKED);
    points=b.board.points;
    assert(ts_cw_recover(&b,&act,0) && act.reset==1 && b.board.points==points);
    assert(b.warehouse==-1 && ts_cw_check(&b)==CW_SOLVABLE);
    assert(ts_cw_recover(&b,&act,1) && act.reset==2 && b.warehouse==-1);
    assert(ts_cw_hint(&b,&act,&drop) && act.dx==1);
    ts_cw_match(&b);assert(ts_cw_check(&b)==CW_UNCERTAIN && !ts_cw_recover(&b,&act,0));
}

static void shapes_test(void)
{
    TsCwBoard b;ts_cw_init(&b);b.campaign=CW_SHAPES;
    b.puzzle_seed=0x02cd10ffu;b.match=1;b.clock_mode=CW_RUSH;
    TsCwAction act;TsCwPiece drop;
    const int levels[]={1,2,3,4,5,6,9,10,11,12,13,14,15,21,27,51,87,500,99999999};
    double voicing[CW_FORMS][4]={{0}};
    for(unsigned k=0;k<sizeof levels/sizeof *levels;k++){
        int stage=levels[k];
        ts_cw_stage(&b,stage,600);
        TsCwLayout start=b.board;
        assert(start.form==1+(stage-1)%5 && start.count==5 && start.remaining>0);
        assert(!ts_cw_open(&b) && ts_cw_fit(&start)!=15 && start.hatch>=0 && start.hatch<64);
        unsigned used=0;
        for(int i=0;i<4;i++){
            int m=start.piece[i+1].material;
            assert(m>=0 && m<CW_PLAYER);
            if(stage>10){assert(start.labels[i]==m+1 && !(used&(1u<<m)));used|=1u<<m;}
            else assert(!start.labels[i] && m==start.piece[1].material);
        }
        b.seed++;b.floor=(b.floor+1)%CW_PLAYER;
        ts_cw_stage(&b,stage,600);
        assert(start.hatch==b.board.hatch && start.posts==b.board.posts && start.voids==b.board.voids);
        assert(!memcmp(start.piece,b.board.piece,sizeof start.piece));
        assert(!memcmp(start.footprint,b.board.footprint,4) && !memcmp(start.labels,b.board.labels,4));
        assert(!ts_cw_drop(&b,&act) && !ts_cw_incoming(&b,&drop) && !ts_cw_clock(&b,60000,&act));
        assert(ts_cw_check(&b)==CW_SOLVABLE);
        TsCwBoard saved=b;
        assert(ts_cw_hint(&b,&act,&drop) && !memcmp(&b,&saved,sizeof b));
        int done=0;
        for(int step=0;step<500 && !done;step++){
            assert(ts_cw_pilot(&b,&act) && !act.reset && !act.over);
            if(act.cleared){
                assert(act.cleared==30 && ts_cw_fit(&b.board)==15 && ts_cw_open(&b));
                if(stage<=5){
                    TsCwProgram prog;ts_cw_prepare(&b,48000,&prog);
                    for(int i=1;i<=4;i++){
                        TsCwPiece p=b.board.piece[i];int rank=0;
                        for(int j=1;j<=4;j++){
                            TsCwPiece q=b.board.piece[j];
                            rank+=q.y*8+q.x<p.y*8+p.x;
                        }
                        assert(prog.tone[i].bloom>0 && prog.tone[i].release_decay>0);
                        voicing[stage][rank]=prog.tone[i].sine[0];
                    }
                    for(int j=1;j<stage;j++)assert(memcmp(voicing[j],voicing[stage],sizeof voicing[j]));
                }
            }
            done=act.escape;
        }
        assert(done && b.board.groups==1 && b.board.points==1000 && b.board.hatch==start.hatch);
        assert(b.board.piece[0].y*8+b.board.piece[0].x==start.hatch);
    }
    /* A touching line cannot satisfy a square, nor can a square with
       swapped labels. Moving the right arrangement off centre works. */
    b.match=0;b.history=0;
    b.board=(TsCwLayout){.form=CW_SQUARE,.footprint={0,1,8,9},.count=5,.hatch=63,
        .piece={{0,0,CW_PLAYER,10},{1,4,CW_WOOD,10},{2,4,CW_WOOD,10},
                {3,4,CW_WOOD,10},{4,4,CW_WOOD,10}}};
    assert(!ts_cw_match(&b).cleared && !ts_cw_open(&b));
    ts_cw_match(&b);
    b.board.piece[3]=(TsCwPiece){1,5,CW_GLASS,10};b.board.piece[4].x=2;b.board.piece[4].y=5;
    b.board.labels[2]=CW_WOOD+1;b.board.labels[3]=CW_GLASS+1;
    assert(!ts_cw_match(&b).cleared && ts_cw_fit(&b.board)!=15);
    ts_cw_match(&b);
    b.board.piece[3].material=CW_WOOD;b.board.piece[4].material=CW_GLASS;
    assert(ts_cw_match(&b).cleared==30 && ts_cw_open(&b));
    assert(ts_cw_undo(&b) && !ts_cw_open(&b) && !b.board.cleared);
    /* All four corners are stranded. No rim pushes, pulls or extra
       arrivals can replace them. Recover, undo and solve again. */
    ts_cw_stage(&b,1,600);
    b.board=(TsCwLayout){.form=CW_SQUARE,.footprint={0,1,8,9},.count=5,.hatch=9,.points=600,
        .piece={{1,0,CW_PLAYER,10},{0,0,CW_WOOD,10},{7,0,CW_WOOD,10},
                {0,7,CW_WOOD,10},{7,7,CW_WOOD,10}}};
    b.push_only=0;
    assert(!ts_cw_move(&b,1,0,CW_PULL,&act));
    assert(ts_cw_move(&b,-1,0,CW_PUSH,&act) && !act.over && b.board.piece[0].x==1);
    assert(ts_cw_check(&b)==CW_BLOCKED);
    assert(ts_cw_recover(&b,&act,0) && act.reset==2 && b.board.points==600);
    assert(ts_cw_pilot(&b,&act) && act.cleared && b.board.points==1000);
    assert(ts_cw_undo(&b) && ts_cw_check(&b)==CW_SOLVABLE && !b.board.remaining);
    assert(ts_cw_pilot(&b,&act) && act.cleared && b.board.points==1000);
    assert(ts_cw_recover(&b,&act,1) && ts_cw_pilot(&b,&act) && act.cleared && b.board.points==1000);
    b.campaign=CW_MIXED;ts_cw_stage(&b,1,0);
    assert(!b.board.form && ts_cw_sets(&b)==3);
}

static void music_test(void)
{
    static TsCwSynth synth,release,reference;
    TsCwBoard b;ts_cw_init(&b);
    ts_cw_start(&synth);
    for(int i=1;i<=5;i++){
        b.board.count=i+1;b.board.piece[i].material=CW_COPPER;
        ts_cw_prepare(&b,48000,&synth.program);
        int beats=0;
        for(int j=0;j<16;j++)beats+=(synth.program.rhythm[0].steps>>j)&1;
        assert(beats==i && synth.program.units[CW_COPPER]==i);
    }
    b.board.extra[2]=1;
    b.board.piece[5].material=CW_WIND;
    ts_cw_prepare(&b,48000,&synth.program);
    assert(synth.program.wind>0 && synth.program.units[CW_COPPER]==5);
    float ratio=synth.program.fm_step;
    double floor=synth.program.tone[CW_PLATE].sine[0];
    b.fm_octave++;ts_cw_prepare(&b,48000,&synth.program);
    assert(fabs(synth.program.fm_step-2*ratio)<.00001);
    assert(synth.program.tone[CW_PLATE].sine[0]==floor);
    ts_cw_mix(&synth);assert(synth.metal[0].peak>0);
    for(int i=0;i<777;i++)ts_cw_mix(&synth);
    reference=synth;
    ts_cw_transition(&synth,&release,1);
    b.floor=CW_FIRE;ts_cw_prepare(&b,48000,&synth.program);
    TsStereoFrame r=ts_cw_mix(&reference),x=ts_cw_mix(&synth);
    assert(r.l==x.l && r.r==x.r && synth.fade_left==47999);
    for(int i=0;i<47999;i++){x=ts_cw_mix(&synth);assert(isfinite(x.l) && isfinite(x.r));}
    assert(!synth.fade_left && !synth.previous && synth.step==4);
    TsCwBinding list[]={{5,CW_GOLD,0},{8,CW_COPPER,0}};
    synth.bindings=list;synth.binding_count=2;synth.binding_epoch=9;
    float l=1,rgt=1;
    ts_cw_modulate(&synth,10,5,&l,&rgt);assert(l==1 && rgt==1);
    ts_cw_modulate(&synth,9,8,&l,&rgt);assert(fabsf(l-.9f)<.0001 && l==rgt);
}

static void all_hits_off_test(void)
{
    /* A whole bar must match the same metal sequence and drone without
       action events, including Echo Trail and the tilt warning. */
    static TsCwSynth live,reference;
    TsCwBoard b;ts_cw_init(&b);
    b.bpm=120;b.tilt[0]=13;
    int metal[]={CW_COPPER,CW_ARGENT,CW_GOLD,CW_BRASS,CW_STEEL};
    b.board.count=1+CW_METALS;
    for(int i=0;i<CW_METALS;i++)b.board.piece[1+i].material=metal[i];
    ts_cw_prepare(&b,48000,&reference.program);
    reference.program.creak=0;
    b.quiet_robot=CW_ALL_HITS_OFF;
    b.board.echo=(TsCwEcho){.mode=CW_ECHO_GUIDED,.cell={8,1,2,9},.count=4};
    b.board.advanced=1;
    ts_cw_prepare(&b,48000,&live.program);
    ts_cw_start(&live);ts_cw_start(&reference);
    assert(live.program.creak>0 && live.program.echo_count==4);
    unsigned heard=0;
    for(int n=0;n<96000;n++){
        if(n%1200==0){
            ts_cw_strike(&live,(TsCwAction){.body=0,.hit=.68f,.rub=.4f});
            ts_cw_strike(&live,(TsCwAction){.body=1,.hit=1,.rub=.84f,.over=1,.slid=1});
            ts_cw_strike(&live,(TsCwAction){.body=2,.blast=1,.jammed=1,.delivered=1,.space=1});
            ts_cw_strike(&live,(TsCwAction){.restored=1});
        }
        TsStereoFrame a=ts_cw_mix(&live),r=ts_cw_mix(&reference);
        assert(a.l==r.l && a.r==r.r);
        for(int m=0;m<CW_METALS;m++)if(live.metal[m].peak)heard|=1u<<m;
    }
    assert(heard==(1u<<CW_METALS)-1 && !live.echo_active && !live.echo_pulse);
    assert(!live.burst && !live.sweep && !live.voice[CW_PLATE].ring);
    b.quiet_robot=CW_HITS_ON;ts_cw_prepare(&b,48000,&live.program);
    ts_cw_strike(&live,(TsCwAction){.body=1,.hit=1});
    assert(live.voice[1].hit==1 && live.voice[CW_PLATE].hit>0);
}

static void hatch_decay_test(void)
{
    /* Compare the same push as an ordinary match and as the final set.
       Subtracting the two mixes excludes the continuous plate and FM. */
    static TsCwSynth end,early;
    const int rates[]={44100,48000,96000};
    for(unsigned i=0;i<sizeof rates/sizeof *rates;i++){
        int rate=rates[i];
        TsCwBoard b;TsCwAction act;ts_cw_init(&b);b.match=1;b.quiet_robot=CW_ALL_HITS_OFF;
        b.board.cleared=0x78;b.board.groups=2;b.bpm=0;
        memset(&end,0,sizeof end);ts_cw_prepare(&b,rate,&end.program);ts_cw_start(&end);
        for(int n=0;n<rate/4;n++)ts_cw_mix(&end);
        early=end;
        assert(ts_cw_move(&b,1,0,CW_PUSH,&act) && act.cleared==6 && ts_cw_open(&b));
        ts_cw_prepare(&b,rate,&end.program);ts_cw_strike(&end,act);
        TsCwBoard other=b;other.board.groups=1;
        ts_cw_prepare(&other,rate,&early.program);ts_cw_strike(&early,act);
        double energy=0;
        for(int n=0;n<rate;n++){
            if(n==rate/2)ts_cw_prepare(&b,rate,&end.program);
            TsStereoFrame a=ts_cw_mix(&end),c=ts_cw_mix(&early);
            if(n>=rate/2)energy+=fabs(a.l-c.l)+fabs(a.r-c.r);
        }
        assert(energy>1 && early.voice[1].left<.00001f);
        assert(end.voice[1].release>.13f && end.voice[1].release<.19f);
        assert(end.voice[2].release && !end.voice[3].release && !end.voice[3].left);
        early=end;
        for(int n=0;n<6*rate;n++)ts_cw_mix(&end);
        assert(!end.voice[1].release && end.voice[2].right<.00001f);
        assert(ts_cw_undo(&b));ts_cw_prepare(&b,rate,&early.program);
        for(int n=0;n<rate/4;n++)ts_cw_mix(&early);
        assert(!early.voice[1].release && early.voice[1].left>.1f);
    }
}

static void timbre_test(void)
{
    TsCwBoard b;ts_cw_init(&b);
    TsCwSynth driven={0},dry={0};ts_cw_start(&driven);
    b.tilt[0]=6.5f;assert(ts_cw_strain(&b)==0);
    b.tilt[0]=9;assert(ts_cw_strain(&b)==.5f);
    b.tilt[0]=12;b.quiet_robot=1;
    ts_cw_prepare(&b,48000,&driven.program);
    ts_cw_strike(&driven,(TsCwAction){0,1,0,0,.14f,0});
    ts_cw_strike(&driven,(TsCwAction){1,0,0,.29f,0,0});
    assert(!driven.voice[0].rub && !driven.voice[1].hit && !driven.voice[CW_PLATE].ring);
    ts_cw_strike(&driven,(TsCwAction){1,1,0,.78f,.71f,0});
    assert(!driven.voice[1].hit && driven.voice[1].rub>0);
    ts_cw_strike(&driven,(TsCwAction){2,0,0,1,0,0});
    assert(driven.voice[2].hit==1 && driven.voice[CW_PLATE].hit>0);
    dry=driven;b.clean=1;ts_cw_prepare(&b,48000,&dry.program);
    double diff=0;
    for(int i=0;i<4096;i++){
        TsStereoFrame a=ts_cw_mix(&driven),d=ts_cw_mix(&dry);
        assert(fabsf(a.l)<.7f && fabsf(a.r)<.7f);
        diff+=fabs(a.l-d.l);
    }
    assert(diff>1 && driven.strain==1 && !dry.strain);
    b.tone=CW_SUB_TONE;ts_cw_prepare(&b,48000,&dry.program);
    b.tone=CW_BELL_TONE;ts_cw_prepare(&b,48000,&driven.program);
    assert(dry.program.tone[1].sine[0]<driven.program.tone[1].sine[0]);
}

static void press(int k,int mod)
{
    SDL_Event e;SDL_zero(e);
    e.type=SDL_KEYDOWN;e.key.windowID=cw.id;e.key.keysym.sym=k;e.key.keysym.mod=mod;
    assert(cw_event(&e,host,device,&sound,&view,&bank));
    e.type=SDL_KEYUP;
    if(cw.window)assert(cw_event(&e,host,device,&sound,&view,&bank));
}
static double render(int blocks)
{
    float buf[512];double energy=0;
    for(int i=0;i<blocks;i++){
        audio_callback(&sound,(Uint8 *)buf,sizeof buf);
        for(int n=0;n<512;n++){assert(isfinite(buf[n]));energy+=fabs(buf[n]);}
    }
    return energy;
}
/* Measure the same stereo callback for the startup audition and the board.
   A duplicated mono voice has two channels here. Count the welcome's pauses
   too, and leave room for the different crest factors of speech and a drone. */
static double output_power(int blocks)
{
    double power=0;
    for(int i=0;i<blocks;i++){
        float samples[512];
        audio_callback(&sound,(Uint8 *)samples,sizeof samples);
        for(int j=0;j<512;j++){
            assert(isfinite(samples[j]) && fabsf(samples[j])<.8f);
            power+=samples[j]*samples[j];
        }
    }
    return power/(blocks*512);
}

static void level_test(void)
{
    char error[160];
    assert(ts_instrument_load_wav(&bank,"assets/tapesister_welcome.wav",error,sizeof error));
    view.audition_source=TS_AUDITION_CURRENT;
    sound.fm_output_gain=sound.fm_output_target=TS_FM_OUTPUT_PERCENT_DEFAULT*.01f;
    begin_audition(device,&sound,&view,&bank,TS_AUDITION_ALL,1.,48000);
    int blocks=(int)(sound.range_end/256)+1;
    assert(sound.playing && blocks>100);
    double reference=output_power(blocks);
    assert(!sound.playing && reference>.001);
    TsCwBoard board;
    TsCwSynth synth={0};
    ts_cw_init(&board);
    ts_cw_prepare(&board,48000,&synth.program);
    ts_cw_start(&synth);
    sound.counterweight=&synth;
    double plate=output_power(blocks);
    /* The FM editor's own trim must not attenuate a second instrument. */
    sound.fm_output_gain=sound.fm_output_target=0;
    double independent=output_power(blocks);
    printf("Welcome / plate / FM trim off, stereo RMS %.1f / %.1f / %.1f dBFS\n",
           10*log10(reference),10*log10(plate),10*log10(independent));
    /* Keep the fresh board within 1.5 dB of the welcome reference. */
    assert(fabs(10*log10(plate/reference))<1.5);
    assert(independent>plate*.65 && independent<plate*1.5);
    board.level=0;
    ts_cw_prepare(&board,48000,&synth.program);
    render(10);
    assert(output_power(8)==0);
    sound.counterweight=NULL;
    sound.fm_output_gain=sound.fm_output_target=1;
    sound.sample=NULL;
    ts_instrument_free(&bank);
    ts_instrument_init(&bank);
}

static void launch(void)
{
    /* Clear the entire event union, including modifier and repeat fields. */
    SDL_Event e;SDL_zero(e);
    e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_F11;e.key.windowID=SDL_GetWindowID(host);
    if(!performance_transport.visible)
        assert(workspace_function_key_event(&e,host,device,&sound,&view,NULL,&bank,NULL,48000));
    assert(performance_transport.visible && performance_transport.id);
    SDL_zero(e);e.type=SDL_MOUSEBUTTONDOWN;e.button.windowID=performance_transport.id;
    e.button.x=610;e.button.y=26;e.button.button=SDL_BUTTON_LEFT;
    assert(performance_event(&e,host,device,&sound,&view,NULL,&bank,NULL,48000));
    assert(cw.window && cw.atlas && cw.zoya && cw.stage && cw.shaft && cw.elements && cw.gates && !sound.counterweight);
    assert(!cw_event(&e,host,device,&sound,&view,&bank));
}

static void click_control(int id)
{
    SDL_Event e;SDL_zero(e);e.type=SDL_MOUSEBUTTONDOWN;e.button.windowID=cw.id;
    e.button.button=SDL_BUTTON_LEFT;
    SDL_Rect r=cw_control_rect(id);
    e.button.x=r.x+r.w/2;e.button.y=r.y+r.h/2;
    assert(cw_event(&e,host,device,&sound,&view,&bank));
    e.type=SDL_MOUSEBUTTONUP;
    assert(cw_event(&e,host,device,&sound,&view,&bank));
}

static void temple_test(void)
{
    launch();
    press(SDLK_c,KMOD_SHIFT);assert(cw.actor==CW_ACTOR_ZOYA);
    cw_close(device,&sound,1);launch();
    assert(cw.actor==CW_ACTOR_ZOYA && !cw.sound.playing);
    press(SDLK_c,0);assert(cw.actor==CW_ACTOR_CAT);
    click_control(CW_GRAVITY);assert(!cw.game.free_gravity);
    press(SDLK_F5,0);assert(cw.game.free_gravity);
    click_control(CW_TURN);
    cw_motion(device,&sound,cw.turn_at+CW_TURN_MS);
    assert(cw.game.yaw==90 && !cw.turn_by);
    press(SDLK_HOME,0);cw_motion(device,&sound,cw.turn_at+2*CW_TURN_MS);
    assert(!cw.game.yaw && !cw.turn_by);
    press(SDLK_SPACE,0);press(SDLK_F4,0);assert(cw.spin==CW_SYNC);
    cw.game.bpm=60;
    Uint32 now=cw.motion_at+100;
    cw.sound.frames+=48000;
    cw_motion(device,&sound,now);
    assert(fabsf(cw.game.yaw-11.25f)<.001f);
    cw_motion(device,&sound,now+50);
    assert(fabsf(cw.game.yaw-11.25f)<.001f);
    click_control(CW_SPIN);assert(cw.spin==CW_PER_PUSH);
    press(SDLK_d,KMOD_CTRL);assert(!cw.turn_by);
    press(SDLK_d,KMOD_SHIFT);assert(cw.turn_by==90);
    cw_close(device,&sound,1);

    launch();
    TsCwPiece box={6,4,CW_GLASS,20};
    for(int deg=0;deg<360;deg+=5){
        cw.game.yaw=deg;cw_pose_update();
        SDL_FPoint p=cw_project(box.x,box.y,CW_CUBE*.5f);
        assert(cw_cube_hit(box,1,(SDL_Point){(int)p.x,(int)p.y}));
        assert(!cw_cube_hit(box,1,(SDL_Point){0,0}));
    }
    cw.game.yaw=0;
    /* Turn on Match while standing over the last opening. */
    press(SDLK_d,KMOD_SHIFT);
    TsCwLayout *board=&cw.game.board;
    board->groups=2;board->hatch=board->piece[0].x+8*board->piece[0].y;
    press(SDLK_m,0);
    assert(cw.flight==1 && cw.jump && cw.hatch_at && ts_cw_open(&cw.game));
    now=cw.flight_at;cw_scene(now+CW_DOOR_MS/2);
    SDL_Rect pose={376,260,98,98};
    float angle=cw_exit_pose(&pose,(SDL_Point){425,337},(CW_JUMP_MS+90)/2);
    assert(fabsf(angle-180)<.01f && pose.y<200);
    cw_update(device,&sound,now+CW_EXIT_MS);assert(cw.flight==1 && !cw.hatch_at);
    cw_update(device,&sound,now+CW_EXIT_MS+CW_JUMP_MS);
    assert(cw.flight==2 && !cw.jump && cw.game.stage==2);
    cw_close(device,&sound,1);

    launch();
    assert(ts_cw_read_room(&cw.game,"#####\n#@$.#\n#####\n"));
    press(SDLK_c,KMOD_SHIFT);assert(cw.actor==CW_ACTOR_ZOYA);
    SDL_Rect turn=cw_control_rect(CW_TURN);
    assert(cw_hit(turn.x+5,turn.y+5)==CW_TURN && cw_hit(800,116)==-1);
    press(SDLK_d,KMOD_SHIFT);
    assert(cw.flight==1 && cw.jump);
    cw_draw(cw.flight_at+CW_JUMP_MS/2);
    press(SDLK_c,0);assert(cw.actor==CW_ACTOR_CAT);
    cw_close(device,&sound,1);

    launch();
    assert(ts_cw_read_room(&cw.game,"######\n# @$.#\n######\n"));
    press(SDLK_d,KMOD_SHIFT);
    assert(ts_cw_open(&cw.game) && cw.hatch_at && !cw.flight);
    press(SDLK_a,0);assert(!cw.flight);
    press(SDLK_a,0);assert(cw.flight==1 && !cw.jump);
    cw_update(device,&sound,cw.flight_at+CW_EXIT_MS);
    assert(cw.flight==2);
    cw_close(device,&sound,1);
}

/* Material codes belong in the reference grid only. */
static void shape_piece_labels_test(Uint32 now)
{
    assert(cw.game.board.form && cw.game.board.labels[0]);
    SDL_Texture *target=SDL_CreateTexture(cw.r,SDL_PIXELFORMAT_ARGB8888,
                                        SDL_TEXTUREACCESS_TARGET,CW_W,CW_H);
    assert(target);
    size_t bytes=(size_t)CW_W*CW_H*4;
    void *labeled=malloc(bytes),*plain=malloc(bytes);
    assert(labeled && plain && SDL_SetRenderTarget(cw.r,target)==0);
    int grid=cw.grid,material=cw.game.board.labels[0];
    for(int overhead=0;overhead<=1;overhead++){
        cw.grid=overhead;
        cw_color(CW_INK,255);SDL_RenderClear(cw.r);cw_scene(now);
        assert(!SDL_RenderReadPixels(cw.r,NULL,SDL_PIXELFORMAT_ARGB8888,labeled,CW_W*4));
        cw.game.board.labels[0]=0;
        cw_color(CW_INK,255);SDL_RenderClear(cw.r);cw_scene(now);
        assert(!SDL_RenderReadPixels(cw.r,NULL,SDL_PIXELFORMAT_ARGB8888,plain,CW_W*4));
        cw.game.board.labels[0]=material;
        assert((memcmp(labeled,plain,bytes)!=0)==overhead);
    }
    cw.grid=grid;
    assert(!SDL_SetRenderTarget(cw.r,NULL));
    SDL_DestroyTexture(target);free(labeled);free(plain);
}

static void rescue_prompt_test(void)
{
    /* Autopilot can lose its route while legal drops are still available. */
    cw.game.board.remaining=0;
    assert(ts_cw_check(&cw.game)==CW_UNCERTAIN);
    press(SDLK_p,0);cw_update(device,&sound,cw.next);
    assert(!cw.pilot && !cw.rescue_at && !cw.game.board.remaining);

    /* Walk above the crate and strand it on the bottom row of a local room. */
    cw.game.board.points=1250;
    assert(ts_cw_read_room(&cw.game,"#######\n#     #\n# @$ .#\n#     #\n#######\n"));
    press(SDLK_w,0);press(SDLK_d,0);press(SDLK_s,KMOD_SHIFT);
    Uint32 now=SDL_GetTicks();
    cw_update(device,&sound,now);
    assert(cw.rescue_at && cw.game.board.piece[1].y==2 && cw.game.history==1);
    TsCwBoard blocked=cw.game;
    cw_draw(now);
    /* No timeout, click-through, held movement or repeated Enter from a drop. */
    click_control(CW_RESCUE);click_control(CW_MATCH);press(SDLK_p,0);press(SDLK_d,KMOD_SHIFT);
    SDL_Event key;SDL_zero(key);
    key.type=SDL_KEYDOWN;key.key.windowID=cw.id;key.key.keysym.sym=SDLK_RETURN;key.key.repeat=1;
    assert(cw_event(&key,host,device,&sound,&view,&bank));
    key.key.repeat=0;key.key.timestamp=cw.rescue_at-2;
    assert(cw_event(&key,host,device,&sound,&view,&bank));
    cw_update(device,&sound,now+2600);cw_update(device,&sound,now+60000);
    assert(cw.rescue_at && !cw.pilot && !cw.held_x && !cw.held_y);
    assert(!memcmp(&blocked,&cw.game,sizeof blocked));
    assert(cw.sound.playing && cw.writer && sound.cw_recorder && render(5)>0);
    click_control(CW_CANCEL_RESET);
    assert(!cw.rescue_at && !memcmp(&blocked,&cw.game,sizeof blocked));
    cw_update(device,&sound,SDL_GetTicks());
    assert(!cw.rescue_at && cw.game.history==1);

    /* Autopilot also asks. Escape dismisses only the question. */
    press(SDLK_p,0);cw_update(device,&sound,cw.next);
    assert(cw.rescue_at && !cw.pilot && cw.game.board.piece[1].y==2);
    press(SDLK_ESCAPE,0);assert(cw.window && !cw.rescue_at && cw.game.history==1);
    press(SDLK_p,0);cw_update(device,&sound,cw.next);
    assert(cw.rescue_at);press(SDLK_z,0);
    assert(!cw.rescue_at && !cw.game.history && cw.game.board.piece[1].y==1);

    /* Reset returns to the opening, while manual Rescue can rewind one push. */
    press(SDLK_s,KMOD_SHIFT);cw_update(device,&sound,SDL_GetTicks());
    assert(cw.rescue_at);click_control(CW_CONFIRM_RESET);
    assert(!cw.rescue_at && !cw.game.history && cw.game.warehouse==-1);
    assert(!memcmp(&cw.game.board,&cw.game.custom,sizeof cw.game.board));
    press(SDLK_w,0);press(SDLK_d,0);press(SDLK_s,KMOD_SHIFT);
    cw_update(device,&sound,SDL_GetTicks());
    assert(cw.rescue_at);press(SDLK_RETURN,0);
    assert(!cw.rescue_at && cw.game.board.points==1250 && cw.game.board.piece[1].y==1);
    press(SDLK_w,0);press(SDLK_d,0);press(SDLK_s,KMOD_SHIFT);
    cw_update(device,&sound,SDL_GetTicks());press(SDLK_ESCAPE,0);click_control(CW_RESCUE);
    assert(!cw.rescue_at && cw.game.board.piece[0].y==0 && cw.game.board.piece[1].y==1);
    assert(cw.sound.playing && cw.writer && cw.game.board.points==1250 && render(5)>0);
}

static void callback_test(void)
{
    launch();assert(render(5)==0);
    cw_pose_update();
    SDL_Point center=cw_site(3.5f,3.5f),left=cw_site(0,7),right=cw_site(7,0);
    cw.game.tilt[0]=10;cw_pose_update();
    assert(cw_site(3.5f,3.5f).x==center.x && cw_site(3.5f,3.5f).y==center.y);
    assert(cw_site(0,7).y<left.y-40 && cw_site(7,0).y>right.y+40);
    SDL_Point body=cw_site(6,5);cw_pick(body.x,body.y-30);assert(cw.game.board.selected==2);
    cw.game.board.selected=1;cw.game.tilt[0]=0;cw.dirty=1;
    /* Keep the whole frame intact on small displays and restore hit testing. */
    SDL_SetWindowSize(cw.window,960,540);
    assert(SDL_RenderSetLogicalSize(cw.r,CW_W,CW_H)==0);
    cw_draw(SDL_GetTicks());
    assert(!SDL_GetRenderTarget(cw.r));
    float x,y;
    SDL_RenderWindowToLogical(cw.r,420,21,&x,&y);
    assert(cw_hit((int)x,(int)y)==CW_AUTO);
    if(SDL_RenderTargetSupported(cw.r))assert(cw.frame && !cw.frame_failed);
    press(SDLK_p,0);assert(cw.pilot && sound.counterweight);
    assert(render(40)>1);
    press(SDLK_d,KMOD_SHIFT);assert(!cw.pilot && cw.game.board.piece[1].x==5);
    press(SDLK_z,0);assert(cw.game.board.piece[1].x==4);
    press(SDLK_q,0);assert(cw.game.floor==CW_GLASS && cw.game.drop==CW_WOOD);
    press(SDLK_f,0);assert(cw.game.floor==CW_WOOD);
    press(SDLK_e,0);assert(cw.game.drop==CW_STONE && cw.game.floor==CW_WOOD);
    press(SDLK_b,0);assert(cw.sound.program.quiet_robot==CW_AVATAR_OFF);
    click_control(CW_HITS);assert(cw.sound.program.quiet_robot==CW_ALL_HITS_OFF);
    assert(view.config.counterweight_quiet_robot==CW_ALL_HITS_OFF);
    press(SDLK_b,0);assert(cw.sound.program.quiet_robot==CW_HITS_ON);
    press(SDLK_b,KMOD_SHIFT);assert(cw.sound.program.quiet_robot==CW_ALL_HITS_OFF);
    press(SDLK_x,0);assert(cw.game.clean);
    TsSample preview={0};
    ts_fm_patch_basic(&view.fm_patch,TS_FM_WAVE_SINE);
    assert(render_fm_workspace(device,&sound,&view,&bank,&preview));
    assert(cw.sound.fm.frames>4096 && cw.sound.fm.frames<=4*48000 && cw.sound.fm.data!=preview.data);
    assert(render(8)>0 && cw.sound.fm_level==1 && cw.sound.fm_position>0);
    float slice[1024];memcpy(slice,cw.sound.fm.data+1024,sizeof slice);
    ts_fm_patch_basic(&view.fm_patch,TS_FM_WAVE_SQUARE);
    assert(render_fm_workspace(device,&sound,&view,&bank,&preview));
    assert(memcmp(slice,cw.sound.fm.data+1024,sizeof slice)!=0);
    ts_sample_free(&preview);view.fm_preview_sample=NULL;
    assert(render(8)>0 && cw.sound.fm_level==1);
    press(SDLK_v,0);assert(view.config.counterweight_tone==CW_PLATE_TONE);
    assert(render(8)>0 && !cw.sound.fm_level);
    press(SDLK_RETURN,0);assert(cw.fall && cw.game.board.count==8);
    cw_update(device,&sound,SDL_GetTicks()+400);assert(!cw.fall);
    cw_record(device,&sound);assert(cw.writer && sound.cw_recorder);
    assert(render(30)>1);
    view.fm_open=1;view.mosaic_recording=1;
    cw_mosaic(device,&sound,&view);
    assert(cw.ready && !cw.writer && strstr(cw.message,"STOP MOSAIC RECORDING"));
    view.mosaic_recording=0;
    cw_mosaic(device,&sound,&view);
    assert(!cw.ready && view.fm_open);
    view.fm_open=0;
    assert(!cw.writer && !sound.cw_recorder);
    TsMosaic *m=view.mosaic;
    TsMosaicEvent *card=ts_mosaic_find(m,view.mosaic_selected);
    assert(card && !card->looping && card->source->sample.frames==30*256);
    assert(!remove(cw.capture.path));
    bank.current=card->source->sample;
    cw_tile(device,&bank);
    assert(cw.sound.texture[cw.game.board.selected].data);
    bank.current=(TsSample){0};
    cw.game.board.selected=1;
    m->playing=1;
    assert(render(3)>0);
    double time=m->time;uint64_t revision=m->revision;
    TsMosaicVoice *v=&m->voices[card-m->events];
    float base=v->target_left;
    cw_link(device,&view);
    assert(render(3)>0 && v->target_left<base && (cw.sound.card_seen&2));
    int selected=cw.game.board.selected;
    TsCwLayout layout;
    memcpy(&layout,&cw.game.board,sizeof layout);
    TsCwSynth reference=cw.sound;
    press(SDLK_c,0);assert(cw.actor==CW_ACTOR_SASNA);cw_draw(SDL_GetTicks());
    click_control(CW_ACTOR);assert(cw.actor==CW_ACTOR_ZOYA);cw_draw(SDL_GetTicks());
    click_control(CW_ACTOR);assert(cw.actor==CW_ACTOR_CAT);
    press(SDLK_k,0);assert(cw.game.push_only);press(SDLK_k,0);
    press(SDLK_t,0);assert(cw.game.clock_mode==CW_SLOW && cw.game.clock_ms==45000);
    press(SDLK_g,0);assert(cw.grid);
    cw_pick(CW_GX+CW_CELL*3+6,CW_GY+CW_CELL*5+6);assert(cw.game.board.selected==0);
    cw_pick(CW_GX+CW_CELL*4+6,CW_GY+CW_CELL*5+6);assert(cw.game.board.selected==1);
    cw_draw(SDL_GetTicks());press(SDLK_g,0);assert(!cw.grid);
    press(SDLK_m,0);assert(cw.game.match && cw.game.stage==1);
    assert(cw.game.floor==CW_WOOD && cw.game.quiet_robot && cw.sound.card_seen);
    assert(!memcmp(&layout,&cw.game.board,sizeof layout));
    for(int j=0;j<4096;j++){
        TsStereoFrame x=ts_cw_mix(&reference),y=ts_cw_mix(&cw.sound);
        assert(x.l==y.l && x.r==y.r);
    }
    assert(render(2)>0 && v->target_left<base);
    press(SDLK_d,KMOD_SHIFT);assert(cw.clearing==6 && cw.sound.program.cleared==6);
    press(SDLK_z,0);assert(!cw.clearing && !cw.sound.program.cleared);
    press(SDLK_m,0);assert(!cw.game.match && cw.game.board.selected==selected);
    assert(render(2)>0 && v->target_left<base && cw.sound.texture[7].data);
    cw_link(device,&view);
    assert(render(3)>0 && v->target_left==base && m->time>time && m->revision==revision);
    press(SDLK_p,0);press(SDLK_BACKSPACE,KMOD_SHIFT);
    assert(sound.engine_stopped && !cw.pilot && !cw.sound.playing);
    render(4);assert(render(2)==0);sound.engine_stopped=0;
    press(SDLK_ESCAPE,0);cw_update(device,&sound,SDL_GetTicks()+300);
    assert(!cw.window && !sound.counterweight && !sound.cw_recorder);
    launch();assert(cw.game.quiet_robot==CW_ALL_HITS_OFF && cw.game.tone==CW_PLATE_TONE);
    press(SDLK_SPACE,0);assert(render(10)>0);
    cw_record(device,&sound);assert(cw.writer);
    press(SDLK_m,0);press(SDLK_p,0);cw.pace=0;
    Uint32 now=SDL_GetTicks();
    for(int k=0;k<100 && cw.game.stage==1;k++){cw_update(device,&sound,now+=600);assert(render(1)>0);}
    assert(cw.game.stage==2 && cw.game.board.points==1200 && cw.pilot);
    assert(cw.game.floor==CW_FIRE && cw.sound.previous && cw.sound.fade_left);
    assert(cw.sound.previous->voice[5].release>0 && !cw.sound.voice[5].release);
    assert(cw.writer && sound.cw_recorder);
    cw_finish_recording(device,&sound);assert(!remove(cw.capture.path));
    press(SDLK_l,0);assert(cw.panel);cw_draw(now);press(SDLK_ESCAPE,0);assert(!cw.panel);
    cw_update(device,&sound,now+=500);assert(!cw.flight);
    press(SDLK_j,0);assert(cw.game.warehouse && !cw.pilot);
    cw_draw(now);press(SDLK_g,0);cw_draw(now);
    cw_record(device,&sound);assert(cw.writer);
    for(int i=0;i<1100;i++){render(1);if(i%50==0)SDL_Delay(1);}
    cw_mosaic(device,&sound,&view);assert(cw.reader);
    for(int i=0;i<2000 && cw.reader;i++){SDL_Delay(1);cw_update(device,&sound,now++);}
    card=ts_mosaic_find(view.mosaic,view.mosaic_selected);
    assert(!cw.reader && card && card->source->sample.frames==1100*256);
    assert(!remove(cw.capture.path));
    cw_close(device,&sound,1);assert(!sound.counterweight);

    launch();press(SDLK_c,0);press(SDLK_d,KMOD_SHIFT);
    assert(!cw.game.match && !cw.game.board.cleared && cw.actor==CW_ACTOR_SASNA);
    press(SDLK_m,0);
    assert(cw.clearing==6 && cw.sound.program.cleared==6 && !cw.started);
    assert(cw.game.board.points==200 && !cw.sound.program.units[CW_STEEL]);
    press(SDLK_z,0);assert(!cw.clearing && cw.sound.program.units[CW_STEEL]==2);
    click_control(CW_MATCH);assert(!cw.game.match);
    cw.game.x=2;cw.game.y=6;cw.game.drop=CW_WOOD;
    press(SDLK_RETURN,0);assert(cw.fall);
    click_control(CW_MATCH);
    assert(!cw.fall && cw.clearing==6 && cw.sound.program.cleared==6);
    assert(cw.actor==CW_ACTOR_SASNA && cw.sound.playing && cw.game.board.points==200);
    cw_close(device,&sound,1);

    /* The last group can resolve during a drop. No gap before landing. */
    launch();press(SDLK_m,0);press(SDLK_SPACE,0);
    cw.game.board.groups=2;cw.game.x=4;cw.game.y=5;cw.game.drop=CW_STEEL;
    cw.game.board.hatch=cw.game.board.piece[0].x+8*cw.game.board.piece[0].y;
    press(SDLK_RETURN,0);
    assert(!cw.flight && !cw.hatch_at);
    assert(cw.fall && ts_cw_open(&cw.game) && !(cw.sound.program.cleared&2));
    assert(render(50)>0 && cw.sound.voice[1].left>.1f && !cw.sound.voice[1].release);
    cw_land(device,&sound);
    assert(cw.jump && cw.flight==1 && cw.hatch_at);
    assert((cw.sound.program.cleared&2) && cw.sound.voice[1].release==1);
    assert(render(50)>0 && cw.sound.voice[1].release>.5f);
    cw_close(device,&sound,1);

    launch();press(SDLK_j,KMOD_SHIFT);
    assert(cw.game.campaign==CW_ADVANCED && cw.game.board.goals);
    cw.game.tilt[0]=10;cw.game.tilt[1]=4;cw_pose_update();
    SDL_FPoint cap=cw_project(1,1,2*CW_CUBE);
    /* A second card can render between showing this stack and picking it. */
    cw.game.yaw=180;cw_pose_update();cw.game.yaw=0;
    cw.game.board.selected=0;cw_pick((int)cap.x,(int)cap.y);
    assert(cw.game.board.selected==1);
    cw_draw(now);press(SDLK_g,0);cw_draw(now);press(SDLK_g,0);
    press(SDLK_p,0);
    for(int k=0;k<250 && cw.game.stage<3;k++){cw_update(device,&sound,now+=600);render(1);}
    assert(cw.game.stage==3 && cw.pilot);
    cw_close(device,&sound,1);

    launch();press(SDLK_n,0);
    assert(cw.game.campaign==CW_ENDLESS && cw.game.match);
    unsigned seed=cw.game.puzzle_seed;
    click_control(CW_HINT);assert(strstr(cw.message,"HINT") && !cw.game.history);
    press(SDLK_c,KMOD_CTRL);press(SDLK_n,KMOD_SHIFT);
    press(SDLK_v,KMOD_CTRL);assert(cw.game.puzzle_seed==seed && cw.game.stage==1);
    press(SDLK_SPACE,0);cw_record(device,&sound);assert(cw.writer);
    rescue_prompt_test();
    cw_finish_recording(device,&sound);assert(!remove(cw.capture.path));
    cw_close(device,&sound,1);

    launch();click_control(CW_ENTER_SHAPES);
    assert(cw.game.campaign==CW_SHAPES && cw.game.match && cw.game.board.form==CW_LINE);
    assert(!SDL_SetClipboardText("CS-02CD10FF-15"));press(SDLK_v,KMOD_CTRL);
    assert(cw.game.stage==15 && cw.game.board.form==CW_ZIGZAG && cw.game.board.labels[0]);
    shape_piece_labels_test(now);
    int grid=cw.grid;press(SDLK_g,0);assert(cw.grid!=grid);cw_draw(now);
    for(int id=CW_HINT;id<=CW_RESCUE;id++){
        SDL_Rect r=cw_rect[id];
        assert(r.y+r.h<54 && cw_hit(r.x+1,r.y+1)==id);
        click_control(id);
    }
    press(SDLK_i,0);assert(strstr(cw.message,"HINT"));
    press(SDLK_r,0);assert(cw.game.stage==15);
    press(SDLK_g,0);cw_draw(now);
    click_control(CW_HINT);assert(strstr(cw.message,"HINT") && !cw.game.history);
    assert(cw_hit(42,194)==-1 && cw_hit(204,194)==-1);
    press(SDLK_h,0);assert(cw_hit(230,29)==-1);press(SDLK_ESCAPE,0);
    press(SDLK_F2,0);assert(cw_hit(386,29)==-1);press(SDLK_ESCAPE,0);
    press(SDLK_c,KMOD_CTRL);press(SDLK_y,KMOD_SHIFT);
    press(SDLK_n,0);assert(cw.game.campaign==CW_ENDLESS && !cw.game.board.form);
    press(SDLK_v,KMOD_CTRL);
    assert(cw.game.campaign==CW_SHAPES && cw.game.puzzle_seed==0x02cd10ffu && cw.game.stage==15);
    assert(!SDL_SetClipboardText("CS-02CD10FF-0"));press(SDLK_v,KMOD_CTRL);
    assert(cw.game.stage==15);
    cw_close(device,&sound,1);
}

static void bank_wait(void)
{
    Uint32 start=SDL_GetTicks();
    while(cw.job && SDL_GetTicks()-start<15000){
        cw_bank_finish(device);SDL_Delay(2);
    }
    assert(!cw.job);
}

static void bank_test(void)
{
    cw_destination=&bank;cw_library=&bank;
    cw_show(host,device,&sound,&view);
    cw.recipe.seed=12345;
    uint32_t puzzle=cw.game.puzzle_seed;
    int selected=bank.selected_slot;
    press(SDLK_u,0);assert(cw.panel==2);
    press(SDLK_SPACE,0);
    click_control(CW_ROLL);assert(cw.job && !cw.sound.bank);
    assert(render(5)>0);
    bank_wait();
    assert(cw.sound.bank==&cw.materials && cw.recipe.source==CW_GENERATE);
    for(int i=0;i<CW_SLOTS;i++)assert(cw.materials.texture[i].frames);
    cw_draw(SDL_GetTicks());
    TsCwSynth native=cw.sound;native.bank=NULL;
    double delta=0;
    for(int i=0;i<16000;i++){
        TsStereoFrame x=ts_cw_mix(&native),y=ts_cw_mix(&cw.sound);
        delta+=fabs(x.l-y.l);assert(fabsf(y.l)<.7f && fabsf(y.r)<.7f);
    }
    assert(delta>1);
    cw.material=CW_STEEL;
    click_control(CW_BANK_LOCK);uint32_t keep=cw.recipe.parent[CW_STEEL];
    click_control(CW_EVOLVE);bank_wait();
    assert(cw.recipe.parent[CW_STEEL]==keep && !cw.recipe.variation[CW_STEEL]);
    assert(cw.recipe.variation[CW_COPPER] && cw.game.puzzle_seed==puzzle);
    click_control(CW_KEEP);assert(bank.selected_slot==selected);
    int added=-1;
    for(int i=0;i<TS_BANK_SLOT_COUNT;i++)if(bank.bank[i].occupied && i!=selected)added=i;
    assert(added>=0 && bank.bank[added].sample.data!=cw.materials.texture[CW_STEEL].data);
    uint64_t id=view.mosaic->next_id;
    click_control(CW_KEEP_CARD);
    TsMosaicEvent *e=ts_mosaic_find(view.mosaic,id);
    assert(e && !e->looping && e->source->sample.data!=cw.materials.texture[CW_STEEL].data);
    view.mosaic_selected=id;cw.material=CW_BRASS;
    click_control(CW_REPLACE_CARD);assert(cw.recipe.reference[CW_BRASS]==id);
    click_control(CW_LEVEL_BANK);bank_wait();
    assert(cw.recipe.reference[CW_BRASS]==id && (cw.recipe.cards&(1u<<CW_BRASS)));
    assert(cw.recipe.parent[CW_STEEL]==keep && cw.recipe.source==CW_LIBRARY);
    click_control(CW_LEVEL_BANK);click_control(CW_LEVEL_BANK);bank_wait();
    click_control(CW_FROM_LIBRARY);assert(cw.recipe.source==CW_LIBRARY);
    assert(cw.recipe.reference[CW_BRASS] && cw.recipe.parent[CW_STEEL]==keep);
    assert(cw.sound.bank && render(4)>0);
    click_control(CW_SOURCE);assert(!cw.sound.bank);
    press(SDLK_ESCAPE,0);assert(!cw.panel && cw.window);
    cw_close(device,&sound,1);
}

static void card_links_test(void)
{
    TsMosaic *original=view.mosaic,*m=ts_mosaic_create();assert(m);
    view.mosaic=sound.mosaic=m;
    uint64_t selected=view.mosaic_selected;
    memset(view.mosaic_selection,0,sizeof view.mosaic_selection);
    view.mosaic_selected=0;
    cw_show(host,device,&sound,&view);
    press(SDLK_l,KMOD_SHIFT);assert(cw.panel==4 && !cw.links.automatic);
    click_control(CW_LINK_ROLL);assert(!cw.sound.bank && strstr(cw.message,"NO ELIGIBLE"));
    cw.links.random=7531;
    float data[4096]={0};
    for(int i=1024;i<4096;i++)data[i]=.25f*sinf(.031f*i);
    TsSample sample={.data=data,.frames=4096,.sample_rate=48000,.channels=1};
    char error[80];
    TsMosaicSource *source=ts_mosaic_source(m,&sample,error,sizeof error);assert(source);
    const char *names[]={"Bow","Hiss","Felt","Wire","Reed","Cymbal","Grain","River","Tape","Air","Hum","Bell"};
    for(int i=0;i<CW_SLOTS;i++){
        TsMosaicEvent *e=ts_mosaic_add(m,source,i,0);assert(e);
        snprintf(e->name,sizeof e->name,"%s",names[i]);e->first=1024+i;
    }
    TsMosaicEvent *silent=ts_mosaic_add(m,source,15,0);assert(silent);silent->last=1024;
    snprintf(silent->name,sizeof silent->name,"Rest");
    TsMosaicSource *video=ts_mosaic_video_source(m,"test.mp4",0);
    assert(video && ts_mosaic_add(m,video,16,0));
    uint64_t rev=m->revision;
    uint32_t seed=cw.game.puzzle_seed;
    click_control(CW_LINK_POOL);
    click_control(CW_LINK_ROLL);assert(!cw.sound.bank);
    view.mosaic_selected=silent->id;
    click_control(CW_LINK_ROLL);assert(!cw.sound.bank && strstr(cw.message,"NO AUDIBLE"));
    view.mosaic_selected=m->events[0].id;
    click_control(CW_LINK_ROLL);
    for(int i=0;i<CW_SLOTS;i++)assert(cw.recipe.reference[i]==view.mosaic_selected);
    click_control(CW_LINK_MANAGE);assert(cw.panel==2);
    cw.material=CW_STEEL;click_control(CW_BANK_LOCK);
    float *locked=cw.materials.texture[CW_STEEL].data;
    click_control(CW_BANK_LINKS);assert(cw.panel==4);
    click_control(CW_LINK_POOL);click_control(CW_LINK_AUTO);
    assert(cw.recipe.cards==(1u<<CW_SLOTS)-1 && cw.sound.bank && cw.recipe.source==CW_LIBRARY);
    for(int i=1;i<CW_SLOTS;i++){
        TsMosaicEvent *e=ts_mosaic_find(m,cw.recipe.reference[i]);
        TsCwTexture t=cw.materials.texture[i];
        assert(e && t.data!=data && t.frames==4096-e->first && t.data[600]==data[e->first+600]);
        for(int k=0;k<i;k++)assert(cw.recipe.reference[k]!=e->id);
    }
    assert(cw.materials.texture[CW_STEEL].data==locked && cw.recipe.reference[CW_STEEL]==view.mosaic_selected);
    press(SDLK_SPACE,0);assert(render(6)>0 && !m->playing);
    assert(cw.sound.voice[1].last_sample!=0);
    press(SDLK_ESCAPE,0);cw.game.board.selected=1;click_control(CW_LINK);
    press(SDLK_l,0);click_control(CW_BIND);assert(cw.sound.binding_count==1);
    click_control(CW_SOUND_LINKS);assert(cw.panel==4);
    click_control(CW_LINK_PIECES);click_control(CW_LINK_AUTO);
    assert(cw.links.pieces && !(cw.links.pieces&3u) && cw.sound.link[1].id==view.mosaic_selected);
    for(int i=1;i<cw.game.board.count;i++)if(cw_linkable_cube(i)){
        assert(cw.sound.link[i].id);
        for(int j=0;j<i;j++)assert(cw.sound.link[i].id!=cw.sound.link[j].id);
    }
    int count=cw.game.board.count;
    uint64_t stayed=cw.sound.link[2].id;
    cw_drop_here(device,&sound,SDL_GetTicks());
    assert(cw.game.board.count==count+1 && cw.sound.link[count].id && cw.sound.link[2].id==stayed);
    press(SDLK_z,0);assert(!cw.sound.link[count].id && cw.sound.link[2].id==stayed);
    cw_draw(SDL_GetTicks());
    click_control(CW_LINK_GROUPS);click_control(CW_LINK_AUTO);
    assert(cw.links.automatic==7 && cw.sound.binding_count==CW_SLOTS+1);
    assert(!cw_binding(m,view.mosaic_selected)->shuffled);
    for(int i=1;i<cw.sound.binding_count;i++){
        const TsCwBinding *b=cw.sound.bindings+i;
        assert(b[-1].id<b->id && b->shuffled && cw.sound.program.units[b->material]);
    }
    float l=1,r=1;
    ts_cw_modulate(&cw.sound,m->epoch,cw.sound.link[2].id,&l,&r);
    assert((cw.sound.card_seen&4) && l<1 && r<1);
    cw_draw(SDL_GetTicks());
    assert(m->time==0 && m->revision==rev && cw.game.puzzle_seed==seed);
    click_control(CW_LINK_MANAGE);assert(cw.sound.binding_count==1 && cw.links.automatic==3);
    click_control(CW_LINK_PIECES);click_control(CW_LINK_MANAGE);
    assert(!cw.links.pieces && cw.sound.link[1].id==view.mosaic_selected && cw.links.automatic==1);
    click_control(CW_LINK_AUTO);click_control(CW_LINK_GROUPS);click_control(CW_LINK_AUTO);
    click_control(CW_LINK_SOUNDS);cw_draw(SDL_GetTicks());
    TsCwBankRecipe before=cw.recipe;
    press(SDLK_r,KMOD_SHIFT);
    assert(!memcmp(&cw.recipe,&before,sizeof before));
    press(SDLK_j,0);
    assert(memcmp(&cw.recipe,&before,sizeof before) && cw.materials.texture[CW_STEEL].data==locked);
    assert(cw.links.pieces && cw.sound.binding_count==CW_SLOTS+1);
    click_control(CW_LINK_AUTO);before=cw.recipe;
    press(SDLK_j,0);assert(!memcmp(&cw.recipe,&before,sizeof before));
    assert(cw.links.pieces && m->revision==rev);
    int i=1;while(i<CW_PIECES && !cw.sound.link[i].id)i++;
    assert(i<CW_PIECES);
    ts_mosaic_delete(m,cw.sound.link[i].id);cw_links_refresh(device);
    assert(!cw.sound.link[i].id && cw.sound.binding_count==CW_SLOTS);
    view.mosaic=sound.mosaic=original;view.mosaic_selected=selected;
    cw_links_refresh(device);
    assert(!cw.links.pieces && !cw.sound.binding_count && cw.sound.bank && render(2)>0);
    cw_close(device,&sound,1);ts_mosaic_free(m);
}

static void score_test(void)
{
    assert(cw_score_path("room.CWSCORE") && !cw_score_path("recording.cwscore.wav") && !cw_score_path(NULL));
    /* Check layouts with goals, locks, stacks, missing floor, and forms. */
    TsCwBoard pose;ts_cw_init(&pose);
    for(int kind=0;kind<CW_CAMPAIGNS;kind++)for(int lv=1;lv<=10;lv+=3){
        TsCwBoard b;ts_cw_init(&b);b.match=1;b.campaign=kind;ts_cw_stage(&b,lv,135);
        for(int n=0;n<12;n++){
            TsCwAction action={0},read={0};CwCue cue;
            if(n && !ts_cw_pilot(&b,&action))break;
            cw_pack(&cue,n*100,&b,b.board.cleared,&action);
            assert(cw_unpack(&cue,&pose,&read));
            assert(pose.puzzle_seed==b.puzzle_seed && pose.stage==b.stage);
            assert(pose.board.count==b.board.count && pose.board.goals==b.board.goals);
            assert(pose.board.cleared==b.board.cleared && ts_cw_open(&pose)==ts_cw_open(&b));
            assert(read.body==action.body && fabsf(read.hit-action.hit)<.003f);
            for(int i=0;i<pose.board.count;i++){
                assert(ts_cw_top(&pose.board,i)==ts_cw_top(&b.board,i));
                assert(ts_cw_load(&pose.board,i)==ts_cw_load(&b.board,i));
            }
            cue.bytes[85]=3;assert(!cw_unpack(&cue,NULL,NULL));
        }
    }
    view.config.counterweight_quiet_robot=CW_ALL_HITS_OFF;
    cw_show(host,device,&sound,&view);press(SDLK_l,0);click_control(CW_SCORE_OPEN);
    assert(cw.panel==3);cw_draw(SDL_GetTicks());
    click_control(CW_SCORE_RECORD);assert(cw.score.recording && !cw.panel);
    assert(render(30)>0);
    press(SDLK_d,KMOD_SHIFT);assert(cw.game.board.piece[1].x==5);
    assert(render(60)>0);press(SDLK_F2,0);click_control(CW_SCORE_RECORD);
    assert(!cw.score.recording && !cw.score.unsaved && cw.score.duration==480 && cw.score.count>=2);
    assert(cw_cue_time(cw.score.cue+1)==160 && cw.score.path[0]);
    char path[1200];SDL_strlcpy(path,cw.score.path,sizeof path);
    char session[1200];
    cw.recipe.seed=12345;cw_bank_action(CW_ROLL,1,device,&view,&bank);bank_wait();
    assert(cw.materials.texture[0].frames>100);
    float saved_sample=cw.materials.texture[0].data[100];
    assert(cw_export_session(session,sizeof session));
    cw.materials.texture[0].data[100]=.875f;
    int session_root=cw.game.root;cw.game.root=(session_root+1)%12;
    assert(cw_import_session(session,device,&sound));
    assert(cw.materials.texture[0].data[100]==saved_sample);
    assert(cw.game.root==session_root && cw.score.duration==480 && cw.score.count>=2);
    assert(!remove(session));
    CwCue *prior=cw.score.cue;
    FILE *bad=fopen("cw-test-takes/invalid.cwscore","wb");assert(bad);
    fputs("CWSCORE",bad);fclose(bad);
    assert(!cw_import_session("cw-test-takes/invalid.cwscore",device,&sound) && cw.score.cue==prior);
    assert(!cw_score_load("cw-test-takes/invalid.cwscore") && cw.score.cue==prior);
    assert(!remove("cw-test-takes/invalid.cwscore"));
    cw_close(device,&sound,1);cw_show(host,device,&sound,&view);
    SDL_Event file;SDL_zero(file);file.type=SDL_DROPFILE;file.drop.windowID=cw.id;
    file.drop.file=SDL_strdup(path);
    assert(cw_event(&file,host,device,&sound,&view,&bank));
    assert(cw.score.count>=2 && cw.panel==3 && !remove(path));
    press(SDLK_u,0);click_control(CW_FROM_LIBRARY);bank_wait();assert(cw.sound.bank);
    press(SDLK_F2,0);
    TsCwLayout home=cw.game.board;
    click_control(CW_SCORE_REPLAY);assert(cw.score.home && cw.sound.bank && !cw.panel);
    press(SDLK_d,KMOD_SHIFT);assert(cw.game.board.piece[1].x==4);
    Uint32 now=SDL_GetTicks();
    assert(render(29)>0);cw_update(device,&sound,now+=154);
    assert(cw.game.board.piece[1].x==4);
    assert(render(1)>0);cw_update(device,&sound,now+=6);
    assert(cw.game.board.piece[1].x==5 && !cw.sound.voice[1].rub && !cw.sound.voice[1].hit);
    click_control(CW_KEY);int root=cw.game.root;
    assert(render(60)>0);cw_update(device,&sound,now+=320);
    assert(!cw.score.home && !cw.sound.playing && cw.game.root==root);
    assert(cw.game.board.count==home.count && cw.game.board.selected==home.selected);
    assert(cw.game.board.piece[1].x==home.piece[1].x && cw.game.board.points==home.points);
    press(SDLK_F2,0);click_control(CW_SCORE_LOOP);click_control(CW_SCORE_REPLAY);
    press(SDLK_b,KMOD_SHIFT);assert(cw.sound.program.quiet_robot==CW_AVATAR_OFF);
    assert(render(30)>0);cw_update(device,&sound,now+=160);
    assert(cw.game.board.piece[1].x==5 && cw.sound.voice[1].rub>0);
    assert(render(61)>0);cw_update(device,&sound,now+=330);
    assert(cw.score.home && cw.score.loop && cw.game.board.piece[1].x==4);
    press(SDLK_BACKSPACE,0);assert(!cw.score.home && !cw.sound.playing);
    cw_close(device,&sound,1);
}

static void meter_test(void)
{
    const unsigned rates[]={44100,48000,96000,192000};
    for(unsigned i=0;i<sizeof(rates)/sizeof(*rates);i++){
        TsCwBoard b;ts_cw_init(&b);
        TsCwSynth s={0};TsCwFilter fx={.target=.95f};
        ts_cw_prepare(&b,rates[i],&s.program);ts_cw_start(&s);
        TsCwFilterPlan plan;
        ts_cw_filter_prepare(&b,rates[i],&plan);ts_cw_filter_set(&fx,&plan);
        for(int segment=0;segment<6;segment++){
            float peak[2]={0};
            s.peak[0]=s.peak[1]=0;
            if(segment)fx.target=segment==1?1:segment==2?0:segment==3?.5f:segment==4?.05f:1;
            for(int k=0;k<8192;k++){
                TsStereoFrame in={0},take;
                if(segment==3)in=(TsStereoFrame){.17f*sinf(.04f*k),-.23f*cosf(.18f*k)};
                if(segment==4 && !k)in=(TsStereoFrame){NAN,INFINITY};
                if(segment==5 && !k)in=(TsStereoFrame){-1e20f,1e20f};
                TsStereoFrame out=ts_cw_process(&s,&fx,in,.38f,&take);
                assert(isfinite(out.l) && isfinite(out.r) && isfinite(take.l) && isfinite(take.r));
                peak[0]=fmaxf(peak[0],fabsf(take.l));
                peak[1]=fmaxf(peak[1],fabsf(take.r));
            }
            assert(s.peak[0]==peak[0] && s.peak[1]==peak[1]);
            if(!segment)assert(peak[0]>0 && peak[0]<.035f);
        }
    }
}

static void filter_test(void)
{
    const unsigned rates[]={44100,48000,96000};
    for(int r=0;r<3;r++){
        TsCwBoard b;ts_cw_init(&b);
        TsCwSynth s={0};TsCwFilter fx={.target=1};
        ts_cw_prepare(&b,rates[r],&s.program);ts_cw_start(&s);
        TsCwFilterPlan plan;
        ts_cw_filter_prepare(&b,rates[r],&plan);ts_cw_filter_set(&fx,&plan);
        TsStereoFrame take,in={0};
        for(int k=0;k<2048;k++){
            TsStereoFrame out=ts_cw_process(&s,&fx,in,.80f,&take);
            assert(!out.l && !out.r);
        }
        assert(s.frames==2048 && !s.voice[CW_PLATE].y[0]); /* No wasted oscillator work. */
        b.board.advanced=1;b.board.extra[1]=2;
        b.board.upper[1][0]=CW_WIND+1;b.board.upper[1][1]=CW_FIRE+1;
        b.tilt[0]=10;b.resonance=1;
        ts_cw_filter_prepare(&b,rates[r],&plan);
        assert((plan.active&(1u<<CW_FIRE)) && (plan.active&(1u<<CW_WIND)));
        ts_cw_filter_set(&fx,&plan);
        double energy=0,diff=0;
        for(int k=0;k<12000;k++){
            in.l=.3f*sinf(6.2831853f*440*k/rates[r]);
            TsStereoFrame out=ts_cw_process(&s,&fx,in,.8f,&take);
            assert(isfinite(out.l) && out.r==0 && fabsf(out.l)<2 && out.l==take.l);
            energy+=fabs(out.l);diff+=fabs(out.l-in.l);
        }
        assert(energy>1 && diff>1);
        fx.target=.5f;
        for(int k=0;k<3000;k++)ts_cw_process(&s,&fx,in,.8f,&take);
        assert(fx.amount==.5f && s.voice[CW_PLATE].y[0] && take.r!=0);
        s.playing=0;
        for(int k=0;k<3000;k++)ts_cw_process(&s,&fx,in,.8f,&take);
        assert(ts_cw_process(&s,&fx,in,.8f,&take).l==in.l);
    }
}

static void sestra_launch_test(void)
{
    assert(view.config.grand_theft_audio_enabled && !market_active());
    SDL_Event e={0};
    e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_F11;e.key.windowID=SDL_GetWindowID(host);
    if(!performance_transport.visible)
        assert(workspace_function_key_event(&e,host,device,&sound,&view,NULL,&bank,NULL,48000));
    assert(performance_transport.visible && performance_city);
    e.key.windowID=performance_transport.id;e.key.keysym.sym=SDLK_g;
    view.config.grand_theft_audio_enabled=0;
    performance_event(&e,host,device,&sound,&view,NULL,&bank,NULL,48000);
    assert(!market_active());
    view.config.grand_theft_audio_enabled=1;
    assert(performance_event(&e,host,device,&sound,&view,NULL,&bank,NULL,48000));
    assert(market_active());render(10);assert(sound.city_sound.live);
    market_close();render(60);assert(!sound.city_sound.live);
    SDL_zero(e);e.type=SDL_MOUSEBUTTONDOWN;e.button.windowID=performance_transport.id;
    e.button.button=SDL_BUTTON_LEFT;e.button.x=725;e.button.y=26;
    assert(performance_event(&e,host,device,&sound,&view,NULL,&bank,NULL,48000));
    assert(market_active());market_close();
}

static void game_config_test(void)
{
    static TsConfig cfg;
    char error[256];
    const char *path="counterweight-switch-test.ini";
    FILE *f=fopen(path,"wbx");assert(f);
    fputs("[Games]\ncounterweight=No\ngrand_theft_audio=yes\n",f);fclose(f);
    assert(ts_config_load(&cfg,path,error,sizeof error));
    assert(cfg.counterweight_disabled && cfg.grand_theft_audio_enabled);
    assert(ts_config_save(&cfg,path,error,sizeof error));
    ts_config_init(&cfg);
    assert(!cfg.counterweight_disabled && cfg.grand_theft_audio_enabled);
    assert(ts_config_load(&cfg,path,error,sizeof error));
    assert(cfg.counterweight_disabled && cfg.grand_theft_audio_enabled);
    /* Missing keys inherit the default. Both generations of explicit
       opt-outs must survive saving and reopening the portable settings. */
    const char *cases[]={"counterweight=yes","sestra=no","grand_theft_audio=no","sestra=yes"};
    for(int i=0;i<4;i++){
        int enabled=i==0 || i==3;
        f=fopen(path,"wb");assert(f);
        fprintf(f,"[Games]\n%s\n",cases[i]);fclose(f);
        assert(ts_config_load(&cfg,path,error,sizeof error));
        assert(cfg.grand_theft_audio_enabled==enabled);
        assert(ts_config_save(&cfg,path,error,sizeof error));
        ts_config_init(&cfg);
        assert(ts_config_load(&cfg,path,error,sizeof error));
        assert(cfg.grand_theft_audio_enabled==enabled);
    }
    f=fopen(path,"wb");assert(f);fputs("counterweight=maybe\n",f);fclose(f);
    assert(!ts_config_load(&cfg,path,error,sizeof error));
    assert(remove(path)==0);
}

static void canvas_test(void)
{
    static TsMatrixControls c,copy;
    ts_matrix_default(&c);c.enabled=1;
    for(int i=0;i<=16;i++)
        assert(ts_matrix_effect_add(&c,i && i<16?TS_MATRIX_FX_RECALL:TS_MATRIX_FX_COUNTERWEIGHT)==i);
    uint32_t first=c.effect[0].id,second=ts_matrix_effect_at(&c,16)->id;
    assert(ts_fx_connect(&c,ts_fx_port(0),ts_matrix_output_destination(0),1000)==1);
    assert(ts_fx_connect(&c,ts_fx_port(16),ts_matrix_output_destination(0),1000)==1);
    assert(ts_matrix_effects_restore(&sound.sister.matrix_effects,&c,48000));
    assert(ts_matrix_set(&sound.sister.matrix,&c,48000));
    matrix_window.controls=view.config.matrix=c;
    assert(!view.config.counterweight_disabled);
    view.config.counterweight_disabled=1;
    cw_show(host,device,&sound,&view);
    cw_open_card(host,device,&sound,&view,first);
    assert(!cw.window && !cw_cards && !sound.cw_tracks);
    assert(ts_fx_find(&view.config.matrix,first)==0 && ts_fx_find(&view.config.matrix,second)==16);
    view.config.counterweight_disabled=0;
    cw_open_card(host,device,&sound,&view,first);
    CwWindow *one=cw_cards;assert(one && one->window);
    cw_open_card(host,device,&sound,&view,second);
    CwWindow *two=cw_cards;assert(two && two!=one && two->window);
    cw_open_card(host,device,&sound,&view,first);
    assert(cw_cards==two && two->next_card==one && !one->next_card);
    /* Clear the entire SDL union, including keyboard modifiers and repeat. */
    SDL_Event e;SDL_zero(e);e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_SPACE;
    assert(e.key.keysym.mod==KMOD_NONE && !e.key.repeat);
    e.key.windowID=one->id;
    assert(cw_event(&e,host,device,&sound,&view,&bank));
    assert(!sound.counterweight && render(10)>0 && one->sound.frames==2560 && !two->sound.frames);
    e.key.windowID=two->id;
    assert(cw_event(&e,host,device,&sound,&view,&bank));
    assert(render(10)>0 && two->sound.frames==2560 && one->sound.frames==5120);
    cw_focus=two;
    assert(lroundf(100*two->game.level)==CW_DEFAULT_LEVEL);
    two->game.quiet_robot=CW_ALL_HITS_OFF;
    two->game.level=.62f; /* Pre-calibration setup saved explicitly. */
    two->game.root=9;two->game.puzzle_seed=UINT32_MAX;two->game.octave=0;
    two->panel=2;two->route=CW_FILTER;two->balance=35;
    cw_publish(device,&sound,NULL);cw_draw(SDL_GetTicks());
    assert(two->track.filter.target==1);
    two->panel=0;
    two->recipe.locked=3;two->recipe.seed=7654;two->per_level=CW_LEVEL_VARY;
    cw_store_patch(device,&sound,&view);
    cw_focus=&cw;
    FILE *f=tmpfile();assert(f && ts_matrix_write(f,&sound.sister.matrix.controls));rewind(f);
    ts_matrix_default(&copy);char line[16384];
    while(fgets(line,sizeof line,f)){
        char *value=strchr(line,'=');assert(value);*value++=0;
        value[strcspn(value,"\r\n")]=0;assert(ts_matrix_read(&copy,line,value)==1);
    }
    fclose(f);
    assert(ts_matrix_valid(&copy) && copy.effect[0].counterweight.root==2);
    TsCwPatch patch=ts_matrix_effect_at(&copy,16)->counterweight;
    assert(patch.quiet==CW_ALL_HITS_OFF && patch.per_level==CW_LEVEL_VARY);
    assert(!ts_cw_patch_read(&patch,"4,3,0,50,"));
    assert(patch.route==CW_FILTER && patch.balance==35 && patch.level==62);
    assert(patch.bank.locked==3 && patch.bank.seed==7654);
    assert(patch.root==9 && patch.puzzle_seed==UINT32_MAX && !patch.octave);
    patch.quiet=CW_HIT_MODES;assert(!ts_cw_patch_valid(&patch));
    assert(!ts_cw_patch_read(&patch,"1,0,243,99999999999999999999"));
    assert(!ts_cw_patch_read(&patch,"1,0,1,0,0,0,1,12,0,1,3,0,0,60,6,0,0,0,62,64,72"));
    e.key.keysym.sym=SDLK_ESCAPE;
    assert(cw_event(&e,host,device,&sound,&view,&bank));
    cw_update(device,&sound,SDL_GetTicks()+200);
    assert(cw_cards==one && !one->next_card && sound.cw_tracks==&one->track);
    cw_open_card(host,device,&sound,&view,second);
    assert(cw_cards->game.root==9 && !cw_cards->sound.playing && fabsf(cw_cards->game.level-.62f)<1.e-6f);
    assert(cw_cards->game.quiet_robot==CW_ALL_HITS_OFF && cw_cards->per_level==CW_LEVEL_VARY);
    cw_close_all(device,&sound);assert(!sound.cw_tracks && !cw_cards);
    assert(render(5)==0);
}

/* Compare DSP at a fixed saved level, independent of the fresh-board
   preset. Timing is informational. A noisy runner must never fail on speed. */
#include <time.h>
static int board_cost(void)
{
    static const char *const paths[]={"F11","Instrument","Filter","Hybrid"};
    for(int mode=0;mode<4;mode++){
        TsCwBoard b;ts_cw_init(&b);b.level=.62f;
        TsCwSynth s={0};TsCwFilter fx={.target=mode==2?1.f:mode==3?.5f:0.f};
        ts_cw_prepare(&b,48000,&s.program);ts_cw_start(&s);
        TsCwFilterPlan plan;ts_cw_filter_prepare(&b,48000,&plan);ts_cw_filter_set(&fx,&plan);
        float sample[1024];
        for(int j=0;j<1024;j++)sample[j]=.21f*sinf(2*3.14159265f*7*j/1024.f);
        double power=0;
        clock_t start=clock();
        for(int i=0;i<650;i++){
            if(i%64==0)ts_cw_strike(&s,(TsCwAction){.hit=.7f,.rub=.2f});
            for(int j=0;j<1024;j++){
                TsStereoFrame in={sample[j],sample[1023-j]},take;
                TsStereoFrame out=mode?ts_cw_process(&s,&fx,in,.8f,&take):ts_cw_mix(&s);
                power+=out.l*out.l+out.r*out.r;
            }
        }
        assert(isfinite(power) && power>0);
        printf("%s  %.2f ns/frame  energy %.9f\n",paths[mode],
               1e9*(clock()-start)/650/1024/CLOCKS_PER_SEC,power);
    }
    return 0;
}

#include "test_counterweight_progress.inc"
#include "test_counterweight_adventure.inc"
#include "test_counterweight_branch.inc"
#include "test_counterweight_echo.inc"
int main(int argc,char **argv)
{
    if(argc==2 && !strcmp(argv[1],"--cost"))return board_cost();
    int branch=argc==2 && !strcmp(argv[1],"--branch");
    int echo=argc==2 && !strcmp(argv[1],"--echo");
    if(echo){echo_route_test();echo_music_test();}
    else if(!branch){
        mechanics();free_gravity_test();
        material_test();instability_test();pressure_test();advanced_test();endless_test();
        match_test();match_entry_test();stack_test();challenge_test();timbre_test();room_test();music_test();
        all_hits_off_test();hatch_decay_test();
        shapes_test();adventure_test();
    }
    SDL_SetMainReady();
    SDL_setenv("TAPESISTER_COUNTERWEIGHT_PROGRESS","off",1);
    SDL_setenv("SDL_AUDIODRIVER","dummy",1);SDL_setenv("SDL_VIDEODRIVER","dummy",1);
    SDL_setenv("SDL_RENDER_DRIVER","software",1);
    SDL_setenv("TAPESISTER_CAPTURES","cw-test-takes",1);
    assert(!SDL_Init(SDL_INIT_AUDIO|SDL_INIT_VIDEO|SDL_INIT_TIMER));
    host=SDL_CreateWindow("Test",0,0,640,400,0);assert(host);
    device=game_host_open(&sound,&view,&bank);
    assert(device);
    if(echo)echo_controls_test();
    else if(branch)score_branch_test();
    else{
        meter_test();
        filter_test();
        level_test();
        temple_test();
        progress_test();movement_test();
        callback_test();
        game_config_test();
        sestra_launch_test();
        canvas_test();
        bank_test();
        card_links_test();
        score_test();
    }
    game_host_close(device,&sound,&bank);
    SDL_DestroyWindow(host);
    SDL_Quit();puts("Counterweight OK");return 0;
}
