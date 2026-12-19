/* Unlike the ordinary warehouse, a delivery has an identity and can leave
   a second cube behind. A byte per load holds its cell, with bit 6 for
   the exposed second layer or bit 7 for a completed load. */
typedef struct {
    uint64_t access;
    unsigned char load[4],piece,dir,depth;
    unsigned parent;
} CwDeliveryNode;

static int delivery_plan(TsCwBoard *b,int *status)
{
    TsCwLayout *a=&b->board;
    const uint64_t floor=~(a->posts|a->voids);
    uint64_t live[CW_PLAYER]={0};
    if(a->count>5 || a->pending)return 0;
    for(int n=0;n<64;n++)if(a->pad[n]){
        /* Backwards reachability for this material's destination only. */
        uint64_t old,cells=UINT64_C(1)<<n;
        do{
            old=cells;
            for(int d=0;d<4;d++)cells|=cw_shift(cells,d)&floor&cw_shift(floor,d^2);
        }while(cells!=old);
        live[a->pad[n]-1]=cells;
    }
    CwDeliveryNode start={0};
    uint64_t boxes=0;
    for(int i=1;i<a->count;i++){
        if(i==a->chute || (a->cleared&(1u<<i))){start.load[i-1]=128;continue;}
        TsCwPiece p=a->piece[i];
        if(!(cw_place_bit(p)&live[p.material])){
            if(status)*status=CW_BLOCKED;
            return 0;
        }
        start.load[i-1]=p.y*8+p.x;
        boxes|=cw_place_bit(p);
    }
    start.access=cw_flood(cw_place_bit(a->piece[0]),floor&~boxes);
    CwDeliveryNode *q=malloc(CW_SEARCH*sizeof(*q));
    unsigned *slots=calloc(CW_SEARCH*2,sizeof(*slots));
    unsigned size=1;
    int length=0,cutoff=0;
    if(!q || !slots)goto done;
    q[0]=start;
    for(unsigned head=0;head<size;head++){
        CwDeliveryNode cur=q[head];
        if(cur.depth>=CW_PUSHES){cutoff=1;continue;}
        boxes=0;
        for(int j=0;j<a->count-1;j++)
            if(cur.load[j]<128)boxes|=UINT64_C(1)<<(cur.load[j]&63);
        for(int i=1;i<a->count;i++){
            int value=cur.load[i-1];
            if(value==128)continue;
            uint64_t from=UINT64_C(1)<<(value&63);
            int layer=value>>6,mat=ts_cw_layer(a,i,layer);
            for(int d=0;d<4;d++){
                if(!(cw_shift(from,d^2)&cur.access))continue;
                uint64_t to=cw_shift(from,d)&live[mat]&~boxes;
                if(!to)continue;
                int pos=cw_first(to);
                int delivered=a->pad[pos]==mat+1;
                int complete=delivered && layer==a->extra[i];
                if(delivered && !complete && !(live[ts_cw_top(a,i)]&to))continue;
                CwDeliveryNode next=cur;
                next.load[i-1]=complete?128:pos+64*(layer+delivered);
                uint64_t occupied=(boxes^from)|(complete?0:to);
                next.access=cw_flood(from,floor&~occupied);
                uint32_t key;
                memcpy(&key,next.load,sizeof key);
                uint64_t z=(key^next.access)*UINT64_C(0x9e3779b97f4a7c15);
                unsigned h=(unsigned)((z^(z>>27))&(CW_SEARCH*2-1));
                while(slots[h] && (q[slots[h]].access!=next.access ||
                      memcmp(q[slots[h]].load,next.load,sizeof next.load)))
                    h=(h+1)%(CW_SEARCH*2);
                if(slots[h])continue;
                if(size==CW_SEARCH)goto done;
                unsigned k=size++;
                slots[h]=k;
                next.parent=head;next.piece=i;next.dir=d;next.depth++;
                q[k]=next;
                if(!occupied){
                    for(;k;k=q[k].parent){
                        b->route[length].piece=q[k].piece;
                        b->route[length++].dir=q[k].dir;
                    }
                    a->remaining=length;
                    goto done;
                }
            }
        }
    }
    if(status && !cutoff)*status=CW_BLOCKED;
done:
    free(q);free(slots);return length;
}

static int delivery_solve(TsCwBoard *b){return delivery_plan(b,NULL);}

/* Each digit is the ordinal of a pad in reading order. Two digits are
   bottom then top. Zero leaves a starting cell free. */
static void delivery_load(TsCwBoard *b,const unsigned char order[4],int index)
{
    static const int voices[][4]={
        {CW_STEEL,CW_WATER,CW_COPPER,CW_FIRE},
        {CW_STONE,CW_GLASS,CW_GOLD,CW_SPACE},
        {CW_GLASS,CW_WIND,CW_BRASS,CW_ARGENT},
        {CW_COPPER,CW_FIRE,CW_WOOD,CW_WATER},
        {CW_GOLD,CW_SPACE,CW_ARGENT,CW_STEEL},
        {CW_BRASS,CW_GLASS,CW_FIRE,CW_WIND}
    };
    const int *palette=voices[index%6];
    TsCwLayout *a=&b->board;
    int goal[4],k=0;
    for(int n=0;n<64;n++)if(a->goals&(UINT64_C(1)<<n))goal[k++]=n;
    a->count=1;a->advanced=1;a->groups=0;a->remaining=0;
    k=0;
    for(int j=0;j<4;j++)if(order[j]){
        int i=a->count++,double_load=order[j]>=10;
        b->loading[i]=8*a->piece[j+1].y+a->piece[j+1].x;
        TsCwPiece p=a->piece[j+1];
        for(int h=0;h<=double_load;h++){
            int target=double_load && !h?order[j]/10:order[j]%10;
            int m=palette[k++];
            a->pad[goal[target-1]]=m+1;
            if(!h)a->piece[i]=(TsCwPiece){p.x,p.y,m,weight[m]};
            else {a->extra[i]=1;a->upper[i][0]=m+1;a->selected=i;}
        }
    }
    b->initial_count=a->count;
}

/* Verified assignments for the bundled layouts. The stored data only
   describes the puzzle. Autopilot computes a path from the live board. */
static const unsigned char deliveries[][4]={
    {13, 2, 4, 0}, /*  1   8 pushes */
    {31, 4, 2, 0}, /*  2   7 pushes */
    {24, 1, 0, 3}, /*  3  22 pushes */
    {31, 4, 0, 2}, /*  4  14 pushes */
    { 1, 2, 0,43}, /*  5  16 pushes */
    { 0, 1, 3,24}, /*  6  19 pushes */
    { 0, 1, 3,42}, /*  7  29 pushes */
    { 4, 0,23, 1}, /*  8  18 pushes */
    {41, 2, 3, 0}, /*  9  18 pushes */
    { 1, 3,24, 0}, /* 10  16 pushes */
    {32, 0, 1, 4}, /* 11  11 pushes */
    {23, 4, 0, 1}, /* 12  18 pushes */
    { 2, 1,43, 0}, /* 13  14 pushes */
    {23, 0, 1, 4}, /* 14  24 pushes */
    { 0,24, 3, 1}, /* 15  18 pushes */
    { 0,24,13, 0}, /* 16  19 pushes */
    {21, 3, 4, 0}, /* 17  14 pushes */
    { 1, 0,23, 4}, /* 18  13 pushes */
    { 1, 4, 3, 2}, /* 19  12 pushes */
    { 0, 1, 2,34}, /* 20  15 pushes */
    {31, 0, 2, 4}, /* 21  17 pushes */
    { 0,42, 3, 1}, /* 22  16 pushes */
    {23, 0, 1, 4}, /* 23  22 pushes */
    { 3, 1, 2, 4}, /* 24  12 pushes */
    { 2, 0, 1,43}, /* 25  17 pushes */
    { 0,23, 1, 4}, /* 26  13 pushes */
    {31, 2, 0, 4}, /* 27  12 pushes */
    { 0,31, 2, 4}, /* 28  18 pushes */
    { 3,24, 1, 0}, /* 29  19 pushes */
    { 0,34, 1, 2}, /* 30  18 pushes */
    {31,24, 0, 0}, /* 31  17 pushes */
    {32, 0, 4, 1}, /* 32  23 pushes */
    { 1,32, 0, 4}, /* 33  24 pushes */
    {41,23, 0, 0}, /* 34  24 pushes */
    { 0, 1,24, 3}, /* 35  14 pushes */
    { 3,21, 0, 4}, /* 36  14 pushes */
    { 1,23, 0, 4}, /* 37  28 pushes */
    { 4,12, 3, 0}, /* 38  19 pushes */
    {34, 0, 2, 1}, /* 39  17 pushes */
    {31,24, 0, 0}, /* 40  23 pushes */
    { 1, 0, 2,43}, /* 41  36 pushes */
    {12, 0, 3, 4}, /* 42  11 pushes */
    { 0, 0,24,31}, /* 43  14 pushes */
    {34, 2, 0, 1}, /* 44  17 pushes */
    {31, 2, 0, 4}, /* 45  30 pushes */
    {21,34, 0, 0}, /* 46  18 pushes */
    {13, 2, 0, 4}, /* 47  16 pushes */
    {32, 4, 0, 1}, /* 48  20 pushes */
    { 0, 0,31,42}, /* 49  32 pushes */
    { 0, 2, 3,14}, /* 50  23 pushes */
    {32, 1, 4, 0}, /* 51  24 pushes */
    { 0,31, 0,24}, /* 52  16 pushes */
    {21, 3, 4, 0}, /* 53  19 pushes */
    { 0,42, 1, 3}, /* 54  21 pushes */
    { 0,12,34, 0}, /* 55  25 pushes */
    { 2, 3, 0,41}, /* 56  16 pushes */
    {31, 2, 4, 0}, /* 57  24 pushes */
    { 1,24, 3, 0}, /* 58  26 pushes */
    {32, 4, 1, 0}, /* 59  30 pushes */
    { 4,31, 2, 0}, /* 60  25 pushes */
    {31, 0, 4, 2}, /* 61  24 pushes */
    {41, 0, 2, 3}, /* 62  28 pushes */
    { 0,12, 4, 3}, /* 63  29 pushes */
    { 0,43,21, 0}, /* 64  26 pushes */
};

static void deliver(TsCwBoard *b,TsCwAction *act)
{
    TsCwLayout *a=&b->board;
    int i=act->body;
    TsCwPiece *p=&a->piece[i];
    int n=p->y*8+p->x;
    uint64_t bit=UINT64_C(1)<<n;
    if((a->filled&bit) || a->pad[n]!=p->material+1)return;
    act->delivered=p->material+1;
    a->filled|=bit;a->groups++;award(a,250);
    if(a->extra[i]){
        p->material=ts_cw_top(a,i);p->kg=weight[p->material];
        a->extra[i]=a->upper[i][0]=0;
        act->stack_bonus=100;award(a,100);
    }else{
        act->cleared=1u<<i;
        clear_piece(a,act->cleared);
    }
    if(ts_cw_hinged(a)){a->selected=a->chute;b->slip_ms=0;}
    if(a->goals==a->filled){
        /* Pick a reachable exit away from the last push and the pads. */
        uint64_t floors=~(a->voids|a->posts);
        uint64_t start=a->chute?cw_place_bit(a->piece[0]):bit;
        uint64_t options=cw_flood(start,floors)&~a->goals&~cw_place_bit(a->piece[0]);
        a->hatch=cw_first(options?options:start);
    }
}
