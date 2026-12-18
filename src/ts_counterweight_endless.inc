/* Each room depends only on its run code and stage. Keep the puzzle stream
   separate from the Free Play walker, clock, floor sound and synthesis. */
static uint32_t mix_room(uint32_t n)
{
    n=(n^(n>>16))*UINT32_C(0x7feb352d);
    n=(n^(n>>15))*UINT32_C(0x846ca68b);
    return n^(n>>16);
}
static int roll_room(uint32_t *s,unsigned count)
{
    *s+=UINT32_C(0x9e3779b9);
    return (int)(mix_room(*s)%count);
}
static uint64_t pos_bit(int n){return UINT64_C(1)<<n;}
static int pick_cell(uint32_t *seed,uint64_t cells)
{
    if(!cells)return -1;
    int start=roll_room(seed,64);
    uint64_t tail=cells&(~UINT64_C(0)<<start);
    return cw_first(tail?tail:cells);
}
static int pick_voice(uint32_t *seed,unsigned *used)
{
    int m=roll_room(seed,CW_PLAYER);
    while(*used&(1u<<m))m=(m+1)%CW_PLAYER;
    *used|=1u<<m;
    return m;
}

/* Reverse one delivery. Each pull leaves a square for the pusher. For a
   double we start with the upper target, pull to the lower target and
   then pull both layers. A separate forward search chooses the solution. */
static int pull_load(TsCwBoard *b,uint32_t *seed,int layers,unsigned *used,int length)
{
    TsCwLayout *a=&b->board;
    uint64_t floor=~(a->posts|a->voids|cw_crates(a));
    int i=a->count,pos=-1,previous=-1;
    for(int h=layers-1;h>=0;h--){
        int mat=pick_voice(seed,used);
        for(int k=0;k<length;k++){
            int best=-1,dir=-1,at=-1;
            uint64_t options=pos>=0?pos_bit(pos):floor&~a->goals;
            uint64_t access=cw_flood(cw_place_bit(a->piece[0]),floor&~(pos<0?0:pos_bit(pos)));
            for(int d=0;d<4;d++){
                if(d==(previous^2))continue;
                uint64_t space=access&cw_shift(floor,d^2)&~a->goals;
                if(h){
                    /* Reserve an onward pull from the split pad. */
                    uint64_t onward=0;
                    for(int j=0;j<4;j++)if(j!=(d^2))
                        onward|=cw_shift((floor&~a->goals)&cw_shift(floor,j^2),j^2);
                    space&=onward;
                }
                uint64_t starts=options&cw_shift(space,d^2);
                if(!starts)continue;
                int n=pick_cell(seed,starts);
                if(pos<0 && (!(cw_shift(pos_bit(n),d)&cw_flood(cw_place_bit(a->piece[0]),
                    floor&~pos_bit(n))) || cw_place_bit(a->piece[0])==pos_bit(n)))continue;
                int score=roll_room(seed,100)+(previous==d?32:0);
                if(score>best){best=score;dir=d;at=n;}
            }
            if(dir<0){
                if(!k)return 0;
                break;
            }
            if(!k){
                a->goals|=pos_bit(at);
                if(a->advanced)a->pad[at]=mat+1;
            }
            previous=dir;
            int delta=dx[dir]+8*dy[dir];
            pos=at+delta;
            int actor=pos+delta;
            a->piece[0].x=actor%8;a->piece[0].y=actor/8;
        }
        if(h){a->extra[i]=1;a->upper[i][0]=mat+1;}
        else a->piece[i]=(TsCwPiece){pos%8,pos/8,mat,weight[mat]};
    }
    b->loading[i]=pos;
    a->count++;
    return 1;
}

static int endless_cargo(TsCwBoard *b,uint32_t *seed,int hinge)
{
    int advanced=b->stage>25,rotation=roll_room(seed,4);
    int width=hinge?6:6+roll_room(seed,b->stage<=10?1:3);
    int height=6+roll_room(seed,2);
    int ox=hinge?0:roll_room(seed,9-width),oy=roll_room(seed,9-height);
    int walls=b->stage<=10?0:b->stage<=25?2:b->stage<=100?4:3;
    int divider=b->stage>200 && !hinge?3+roll_room(seed,width-5):0;
    int door=1+roll_room(seed,height-2);
    uint64_t floor=0;
    for(int y=0;y<height;y++)for(int x=0;x<width;x++){
        if(divider && x==divider && y!=door && (b->stage>500 || y!=height-1-door))continue;
        if(hinge && x==5 && y+oy==3)continue;
        floor|=pos_bit(cell(x+ox,y+oy,rotation));
    }
    /* Leave a connected walkable floor, cutting notches and inside posts. */
    for(int k=0;k<walls+(divider?0:2);k++){
        int n=pick_cell(seed,floor);
        uint64_t rest=floor^pos_bit(n);
        if(cw_flood(rest&(~rest+1),rest)==rest)floor=rest;
    }
    if(cw_flood(floor&(~floor+1),floor)!=floor)return 0;
    int actor=pick_cell(seed,floor);
    TsCwLayout *a=&b->board;
    *a=(TsCwLayout){.count=1,.selected=1,.points=b->stage_start,.advanced=advanced,.hatch=-1};
    a->piece[0]=(TsCwPiece){actor%8,actor/8,CW_PLAYER,weight[CW_PLAYER]};
    a->voids=cw_flood(~floor&UINT64_C(0xff818181818181ff),~floor);
    a->posts=~(floor|a->voids);
    int loads=b->stage<=10?2:b->stage<=25?3:hinge || b->stage>50?2:3;
    unsigned used=0;
    for(int i=0;i<loads;i++){
        int layers=advanced && (!i || (loads==2 && !hinge))?2:1;
        int length=b->stage<=10?1+roll_room(seed,2):b->stage<=25?2+roll_room(seed,2):
                   b->stage<=50?3:b->stage<=100?4:4+roll_room(seed,3);
        if(!pull_load(b,seed,layers,&used,length))return 0;
    }
    if(hinge){
        /* A separate chute has no square behind the last load. Its brake
           opens after three deliveries. The exit stays on the main deck. */
        int n=cell(6,3,rotation),goal=cell(7,3,rotation),i=a->count++,m=pick_voice(seed,&used);
        a->chute=i;a->piece[i]=(TsCwPiece){n%8,n/8,m,35};b->loading[i]=n;
        a->pad[goal]=m+1;a->goals|=pos_bit(goal);
        uint64_t channel=pos_bit(n)|pos_bit(goal);
        a->voids&=~channel;a->posts&=~channel;
    }
    b->reserved=0;b->initial_count=a->count;
    return advanced?delivery_solve(b):warehouse_solve(b);
}

static int endless_match(TsCwBoard *b,uint32_t *seed,int attempt)
{
    TsCwLayout *a=&b->board;
    int rotation=roll_room(seed,4),width=row_width(b),sets=(int)ts_cw_sets(b);
    int hatch=cell(roll_room(seed,8),7,rotation);
    *a=(TsCwLayout){.count=1,.points=b->stage_start,.selected=1,.hatch=hatch,.advanced=b->stage>25};
    a->piece[0]=(TsCwPiece){hatch%8,hatch/8,CW_PLAYER,weight[CW_PLAYER]};
    unsigned used=(1u<<CW_FIRE)|(1u<<CW_GOLD)|(1u<<CW_ARGENT);
    for(int k=0;k<sets;k++){
        int start=roll_room(seed,9-width),m=pick_voice(seed,&used);
        int y=sets==3?1+2*k:1+4*k;
        for(int j=0;j<width;j++){
            int n=cell(start+j,y,rotation),i=a->count++;
            a->piece[i]=(TsCwPiece){n%8,n/8,m,weight[m]};
            a->extra[i]=!(j%2) && j/2<ts_cw_goal(b)-width;
        }
    }
    int blocks=b->stage<=10?2:b->stage<=25?6:b->stage<=50?8:b->stage<=100?10:12;
    if(b->stage>200 && attempt<5){
        int x=3+roll_room(seed,2),door=1+roll_room(seed,6);
        for(int y=0;y<8;y++){
            int n=cell(x,y,rotation);
            if(y!=door && (b->stage>500 || y!=7-door) && ts_cw_vacant(a,n%8,n/8))
                a->posts|=pos_bit(n);
        }
    }
    for(int k=0;k<blocks;k++){
        int n=roll_room(seed,64);
        if(!ts_cw_vacant(a,n%8,n/8))continue;
        if(n%8==0 || n%8==7 || n<8 || n>=56)a->voids|=pos_bit(n);
        else if(b->stage>10)a->posts|=pos_bit(n);
    }
    uint64_t floor=~(a->voids|a->posts);
    if(cw_flood(pos_bit(hatch),floor)!=floor)return 0;
    if(!scramble(b,attempt))return 0;
    uint64_t targets=0;
    if(!verify_route(b,&targets))return 0;
    if(b->stage>10){
        int gate=roll_room(seed,b->stage>25?3:2);
        if(!add_gate(b,targets,gate==2?DOCK:gate) && attempt<2)return 0;
        if(b->stage>50 && !a->socket)add_gate(b,targets,DOCK);
        if(b->stage>100 && !a->gate && !a->fuse)add_gate(b,targets,FIRE_GATE);
    }
    if(a->advanced)cover_load(b);
    b->initial_count=a->count;
    return a->remaining;
}

/* A spare, constructive solution needs neither a search allocation nor
   a special exception to the rules. Only use it if all candidates failed. */
static void reserve_room(TsCwBoard *b,uint32_t *seed)
{
    TsCwLayout *a=&b->board;
    int cargo=!(b->stage%2),rotation=roll_room(seed,4);
    int start=cell(7,7,rotation),rows=cargo?3:(int)ts_cw_sets(b);
    *a=(TsCwLayout){.count=1,.selected=1,.hatch=cargo?-1:cell(0,0,rotation),
                    .points=b->stage_start,.advanced=!cargo && b->stage>25};
    a->piece[0]=(TsCwPiece){start%8,start/8,CW_PLAYER,weight[CW_PLAYER]};
    unsigned used=0;
    for(int k=0;k<rows;k++){
        int y=1+2*k,m=pick_voice(seed,&used),width=cargo?1:row_width(b);
        for(int j=0;j<width;j++){
            int n=cell(1+j+(j==width-1),y,rotation),i=a->count++;
            a->piece[i]=(TsCwPiece){n%8,n/8,m,weight[m]};
            a->extra[i]=!cargo && !(j%2) && j/2<ts_cw_goal(b)-width;
        }
        if(cargo)a->goals|=pos_bit(cell(1,y,rotation));
        b->route[a->remaining++]=(TsCwPush){a->count-1,(2+rotation)%4};
    }
    b->initial_count=a->count;
    b->reserved=UINT64_MAX;
}

/* Prefer rooms with longer verified solutions. Cap candidate work and
   require an independently playable route all the way to the exit. */
static void endless_stage(TsCwBoard *b)
{
    uint32_t seed=mix_room(b->puzzle_seed^((uint32_t)b->stage*UINT32_C(0xd1b54a35)));
    int hinge=b->stage>100 && b->stage%8==6;
    int cargo=!(b->stage%2);
    int wanted=b->stage<=10?3:b->stage<=25?6:b->stage<=50?8:b->stage<=100?11:
               b->stage<=200?13:b->stage<=500?15:18;
    TsCwBoard best;
    int longest=0;
    for(int attempt=0;attempt<10;attempt++){
        TsCwBoard trial=*b;
        trial.match=1;trial.steps=0;
        int count=cargo?endless_cargo(&trial,&seed,hinge):endless_match(&trial,&seed,attempt);
        if(count<=longest)continue;
        TsCwBoard replay=trial;
        if(!verified(&replay))continue;
        longest=count;best=trial;
        if(longest>=wanted)break;
    }
    if(longest){
        best.match=b->match;*b=best;
        return;
    }
    reserve_room(b,&seed);
}
