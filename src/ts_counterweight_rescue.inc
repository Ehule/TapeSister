static int fixed_plan(TsCwBoard *b,int *status)
{
    if(b->board.form)return shapes_plan(b,status,NULL);
    return b->board.advanced?delivery_plan(b,status):warehouse_plan(b,status);
}

/* Validate the actual move sequence, including excavation, splitting,
   final gravity delivery and access to the hatch. Only use private copies. */
static int verified(TsCwBoard *test)
{
    TsCwLayout *a=&test->board;
    test->steps=0;
    TsCwAction act;
    if(!test->match || a->pending)return 0;
    if(a->advanced && !a->goals){
        for(int j=0;j<CW_PIECES && !ts_cw_open(test);j++)
            if(!pilot_uncover(test,&act))break;
    }
    if(!ts_cw_open(test) && !ts_cw_hinged(a) && !a->remaining && ts_cw_fixed_loads(a)){
        if(!fixed_plan(test,NULL))return 0;
    }
    for(int k=a->remaining;k>0 && !ts_cw_open(test);k--){
        if(!route_push(test,NULL))return 0;
        while(test->steps){
            int d=test->path[--test->steps];
            if(!ts_cw_move(test,dx[d],dy[d],CW_PUSH,&act) || act.over)return 0;
        }
        if(a->remaining!=k-1)return 0;
    }
    if(ts_cw_hinged(a)){
        /* Maximum selectable mass must work even from the far side. */
        a->piece[a->chute].kg=200;
        ts_cw_balance(a,test->tilt);
        if(!gravity_step(test,CW_SLIP_MS,&act) || !act.delivered)return 0;
    }
    return ts_cw_open(test) && path(test,a->hatch,NULL);
}

/* If the player (or a slide) displaced a cube, try to rejoin the
   original solution with one legal push instead of rewinding the room.
   Revalidate through the exit before trusting any earlier route. */
static int rejoin_route(TsCwBoard *b)
{
    TsCwLayout *a=&b->board;
    if(ts_cw_fixed_loads(a) || a->remaining || !b->match || !b->history)return 0;
    const TsCwLayout *old=&b->undo[b->history-1];
    int k=old->remaining;
    if(!k || k>=CW_PUSHES || a->cleared!=old->cleared || a->count!=old->count)return 0;
    for(int i=1;i<a->count;i++){
        if(a->cleared&(1u<<i))continue;
        int x=old->piece[i].x-a->piece[i].x,y=old->piece[i].y-a->piece[i].y;
        if(abs(x)+abs(y)!=1)continue;
        TsCwBoard trial=*b;
        TsCwPush push={i,x>0?0:y>0?1:x<0?2:3};
        trial.route[k]=push;trial.board.remaining=k+1;
        if(!verified(&trial))return 0;
        b->route[k]=push;a->remaining=k+1;b->steps=0;
        return 1;
    }
    return 0;
}

/* Test mobility from the whole reachable component, including pulling,
   rim disposal and drops. A missed search deadline cannot trigger a reset. */
int ts_cw_check(const TsCwBoard *b)
{
    const TsCwLayout *a=&b->board;
    if(!b->match || a->pending)return CW_UNCERTAIN;
    if(ts_cw_hinged(a))return CW_SOLVABLE;
    TsCwBoard test=*b;
    if(ts_cw_open(b)){
        test.steps=0;
        if(path(&test,a->hatch,NULL))return CW_SOLVABLE;
    }else if(ts_cw_fixed_loads(a)){
        if(a->remaining && verified(&test))return CW_SOLVABLE;
        test=*b;
        int status=CW_UNCERTAIN;
        if(fixed_plan(&test,&status))return CW_SOLVABLE;
        return status;
    }else if(a->remaining && verified(&test))return CW_SOLVABLE;

    int prev[64];
    reach(a,prev);
    for(int n=0;n<64;n++)if(prev[n]!=-2){
        for(int d=0;d<4;d++){
            int x=n%8+dx[d],y=n/8+dy[d];
            int i=ts_cw_at(a,x,y);
            if(i<=0 || ts_cw_jammed(a,i))continue;
            int tx=x+dx[d],ty=y+dy[d];
            if(ts_cw_vacant(a,tx,ty) || fits(b,a,i,tx,ty) ||
               (!a->goals && a->piece[i].material!=CW_ORB && ts_cw_at(a,tx,ty)==CW_RIM))
                return CW_UNCERTAIN;
            if(!a->goals && !b->push_only && !a->extra[i] && n!=a->hatch &&
               ts_cw_at(a,n%8-dx[d],n/8-dy[d])==CW_EMPTY)return CW_UNCERTAIN;
        }
    }
    if(!a->goals){
        if(!ts_cw_full(a))for(int n=0;n<64;n++)
            if(ts_cw_vacant(a,n%8,n/8))return CW_UNCERTAIN;
        for(int i=1;i<a->count;i++)
            if(ts_cw_can_stack(a,i,a->piece[i].material))return CW_UNCERTAIN;
    }
    return CW_BLOCKED;
}

int ts_cw_recover(TsCwBoard *b,TsCwAction *act,int restart)
{
    if(!b->match || !b->custom.count)return 0;
    unsigned points=b->board.points,paid=b->board.credited;
    if(paid<b->board.earned)paid=b->board.earned;
    int found=0,searches=0;
    for(int k=b->history-1;!restart && k>=0;k--){
        TsCwBoard test=*b;
        test.board=b->undo[k];
        if(test.board.pending)continue;
        if(ts_cw_fixed_loads(&test.board) && !ts_cw_open(&test) && !ts_cw_hinged(&test.board)){
            if(++searches>3)break;
            if(!fixed_plan(&test,NULL))continue;
        }
        TsCwBoard replay=test;
        if(!verified(&replay))continue;
        b->board=test.board;
        memcpy(b->route,test.route,sizeof b->route);
        found=1;break;
    }
    if(!found){
        b->board=b->custom;
        memcpy(b->route,b->opening_route,sizeof b->route);
        b->reserved=b->opening_reserved;
    }
    b->board.points=points;b->board.credited=paid;
    b->history=b->steps=b->turn=b->rest=b->walking=0;
    memset(b->visits,0,sizeof b->visits);
    b->forecast.material=-1;b->clock_ms=ts_cw_interval(b);
    b->trim_ms=0;reset_stress(b);
    *act=(TsCwAction){.reset=found?1:2};
    return 1;
}

static int pilot_recover(TsCwBoard *b,TsCwAction *act)
{
    return ts_cw_recover(b,act,0);
}

int ts_cw_hint(const TsCwBoard *b,TsCwAction *act,TsCwPiece *drop)
{
    if(!b->match || b->board.pending)return 0;
    TsCwBoard test=*b;
    rejoin_route(&test);
    if(!verified(&test))return 0;
    test=*b;test.steps=0;
    if(!ts_cw_pilot(&test,act) || act->reset)return 0;
    *drop=(TsCwPiece){test.x,test.y,test.drop,0};
    return 1;
}
