/* Seat every note in the player's walkable component. No solver runs on
   the audio thread. For score branches, validate the same invariant before
   using a saved cell as an index. */
int ts_cw_echo_valid(const TsCwLayout *a)
{
    const TsCwEcho *e=&a->echo;
    if(!e->mode)return 1;
    if(e->mode>CW_ECHO_MEMORY || e->count>CW_ECHO_BEATS ||
       ts_cw_fixed_loads(a) || a->pending || e->home>=64)return 0;
    int prev[64];reach(a,prev);
    if(prev[e->home]==-2)return 0;
    uint64_t used=UINT64_C(1)<<e->home;
    for(int i=0;i<4;i++){
        unsigned n=e->cell[i];
        if(n>=64 || (int)n==a->hatch || prev[n]==-2 || (used&(UINT64_C(1)<<n)))return 0;
        used|=UINT64_C(1)<<n;
    }
    return 1;
}

int ts_cw_echo_start(TsCwBoard *b,int mode)
{
    TsCwLayout *a=&b->board;
    if(!mode){
        a->echo=(TsCwEcho){0};b->steps=0;
        /* A later undo of a cube move must not unexpectedly start a song. */
        for(int i=0;i<b->history;i++)b->undo[i].echo=(TsCwEcho){0};
        return 1;
    }
    if((unsigned)mode>CW_ECHO_MEMORY || b->match || ts_cw_fixed_loads(a) || a->pending)return 0;
    int prev[64],available[64],count=0;reach(a,prev);
    for(int i=0;i<64;i++)if(prev[i]>=0 && i!=a->hatch)available[count++]=i;
    if(count<4)return 0;
    TsCwEcho e={.home=a->piece[0].y*8+a->piece[0].x,.mode=mode};
    /* Bias toward separated targets without rejecting small rooms. */
    for(int i=0;i<4;i++){
        int best=0,weight=-1;
        for(int j=0;j<count;j++){
            int n=available[j],nearest=15;
            for(int k=0;k<=i;k++){
                int other=k==i?e.home:e.cell[k];
                int d=abs(other%8-n%8)+abs(other/8-n/8);
                if(d<nearest)nearest=d;
            }
            int score=nearest+(int)(next_choice(b)%6);
            if(score>weight){weight=score;best=j;}
        }
        e.cell[i]=(unsigned char)available[best];available[best]=available[--count];
    }
    a->echo=e;b->steps=0;reset_stress(b);
    return 1;
}

/* Choose the nearest unplayed pad, then only the required answer. Follow
   the first step of the shortest walking path, including around obstacles. */
int ts_cw_echo_direction(const TsCwLayout *a)
{
    const TsCwEcho *e=&a->echo;
    if(!e->mode || e->count>=CW_ECHO_BEATS)return -1;
    int prev[64],best=-1,shortest=64;reach(a,prev);
    int end=e->count<4?4:e->count+1;
    for(int i=e->count;i<end;i++){
        int n=ts_cw_echo_cell(e,i),distance=0,dir=-1;
        if(n>=64)continue;
        while(prev[n]>=0){
            dir=prev[n];n-=dx[dir]+8*dy[dir];distance++;
        }
        if(distance && distance<shortest){best=dir;shortest=distance;}
    }
    return best;
}
