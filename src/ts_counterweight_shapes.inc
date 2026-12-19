/* Four mobile cubes, one silhouette. A translation may cover any four
   playable cells in the orientation shown. The hatch is walkable but
   never a resting place for a cube. */
const char *const ts_cw_form[CW_FORMS]={"","LINE","SQUARE","L","T","ZIGZAG"};

static uint64_t form_origins(const TsCwLayout *a)
{
    uint64_t floor=~(a->posts|a->voids|pos_bit(a->hatch)),origins=UINT64_MAX;
    for(int j=0;j<4;j++){
        int offset=a->footprint[j];
        uint64_t valid=floor>>(offset&~7);
        for(int k=0;k<offset%8;k++)valid=cw_shift(valid,2);
        origins&=valid;
    }
    return origins;
}

/* Return the matching cells of a single best placement for the live
   diagram. A full mask is the same test used to finish the room. */
unsigned ts_cw_fit(const TsCwLayout *a)
{
    if(!a->form || a->count!=5)return 0;
    if(a->groups)return 15;
    unsigned best=0,most=0;
    for(uint64_t choices=form_origins(a);choices;choices&=choices-1){
        int n=cw_first(choices);
        unsigned fit=0,count=0;
        for(int j=0;j<4;j++){
            int cell=n+a->footprint[j],i=ts_cw_at(a,cell%8,cell/8);
            if(i>0 && (!a->labels[j] || a->labels[j]==a->piece[i].material+1)){
                fit|=1u<<j;count++;
            }
        }
        if(count>most){most=count;best=fit;}
        if(count==4)break;
    }
    return best;
}

static int complete_form(TsCwBoard *b,TsCwAction *act,int on_entry)
{
    TsCwLayout *a=&b->board;
    if(a->groups || ts_cw_fit(a)!=15)return 0;
    if(on_entry)remember(b);
    a->remaining=0;
    score_set(b,act,0x1eu);
    return 1;
}

typedef struct {
    uint64_t area;
    unsigned char pos[4],last,dir,depth,changes;
    unsigned parent;
} CwFormNode;

/* One bit per possible top-left corner. Work backwards from each allowed
   destination to discard pushes from which even an isolated crate could
   never reach a common placement. The player may stand on the hatch. */
static void form_options(const TsCwLayout *a,uint64_t target[4][64],uint64_t live[4][64])
{
    uint64_t floor=~(a->posts|a->voids),cells=floor&~pos_bit(a->hatch);
    uint64_t origins=form_origins(a);
    for(int i=0;i<4;i++){
        /* Unlabelled rooms have the same destinations for every cube. */
        if(i && !a->labels[0] && !a->labels[1] && !a->labels[2] && !a->labels[3]){
            memcpy(target[i],target[0],64*sizeof(uint64_t));
            memcpy(live[i],live[0],64*sizeof(uint64_t));
            continue;
        }
        for(uint64_t bits=origins;bits;bits&=bits-1){
            int n=cw_first(bits);
            for(int k=0;k<4;k++)if(!a->labels[k] || a->labels[k]==a->piece[i+1].material+1)
                target[i][n+a->footprint[k]]|=pos_bit(n);
        }
        memcpy(live[i],target[i],64*sizeof(uint64_t));
        int changed;
        do{
            changed=0;
            for(uint64_t bits=cells;bits;bits&=bits-1){
                int n=cw_first(bits);
                uint64_t old=live[i][n];
                for(int d=0;d<4;d++){
                    uint64_t to=cw_shift(pos_bit(n),d)&cells;
                    if(to && (cw_shift(pos_bit(n),d^2)&floor))live[i][n]|=live[i][cw_first(to)];
                }
                changed|=old!=live[i][n];
            }
        }while(changed);
    }
}

/* Breadth first by pushes, then minimize changes of crate at the same
   depth. Keep the last crate in the key. Finishing one breadth layer
   before expanding the next lets a cheaper tie replace its parent. */
static int shapes_plan(TsCwBoard *b,int *status,int *changes)
{
    TsCwLayout *a=&b->board;
    if(a->count!=5 || a->cleared || !a->form)return 0;
    uint64_t target[4][64]={{0}},live[4][64];
    form_options(a,target,live);
    uint64_t floor=~(a->posts|a->voids),possible=UINT64_MAX;
    CwFormNode start={.area=cw_flood(cw_place_bit(a->piece[0]),floor&~cw_crates(a)),.last=4};
    for(int i=0;i<4;i++){
        start.pos[i]=8*a->piece[i+1].y+a->piece[i+1].x;
        possible&=live[i][start.pos[i]];
    }
    if(!possible){if(status)*status=CW_BLOCKED;return 0;}
    unsigned cap=changes?4096:CW_SEARCH;
    CwFormNode *q=malloc(cap*sizeof(*q));
    unsigned *table=calloc(2*cap,sizeof(*table));
    if(!q || !table){free(q);free(table);return 0;}
    unsigned size=1;
    int length=0,cutoff=0;
    CwFormNode end={0};
    q[0]=start;
    for(unsigned head=0;head<size;head++){
        CwFormNode cur=q[head];
        if(cur.depth>=CW_PUSHES){cutoff=1;break;}
        if(length && cur.depth>=length)break;
        uint64_t boxes=0;
        for(int j=0;j<4;j++)boxes|=pos_bit(cur.pos[j]);
        for(int i=0;i<4;i++){
            uint64_t from=pos_bit(cur.pos[i]),can=UINT64_MAX,goal=UINT64_MAX;
            for(int j=0;j<4;j++)if(j!=i){
                can&=live[j][cur.pos[j]];
                goal&=target[j][cur.pos[j]];
            }
            for(int d=0;d<4;d++){
                if(!(cw_shift(from,d^2)&cur.area))continue;
                uint64_t to=cw_shift(from,d)&~boxes;
                if(!to)continue;
                int n=cw_first(to);
                if(!(can&live[i][n]))continue;
                CwFormNode next=cur;
                next.parent=head;next.pos[i]=n;next.dir=d;next.depth++;
                next.changes+=cur.last!=4 && cur.last!=i;next.last=i;
                if(goal&target[i][n]){
                    if(!length || next.changes<end.changes){end=next;length=next.depth;}
                    continue;
                }
                if(length)continue;
                next.area=cw_flood(from,floor&~((boxes^from)|to));
                uint32_t key;
                memcpy(&key,next.pos,sizeof key);
                uint64_t z=(key^next.area^((uint64_t)i<<32))*UINT64_C(0x9e3779b97f4a7c15);
                unsigned h=(unsigned)(z^(z>>29))&(2*cap-1);
                while(table[h]){
                    CwFormNode *old=q+table[h];
                    if(old->area==next.area && old->last==i && !memcmp(old->pos,next.pos,4)){
                        if(old->depth==next.depth && next.changes<old->changes)*old=next;
                        break;
                    }
                    h=(h+1)&(2*cap-1);
                }
                if(table[h])continue;
                if(size==cap){cutoff=1;goto done;}
                table[h]=size;q[size++]=next;
            }
        }
    }
done:
    if(length){
        if(changes)*changes=end.changes;
        a->remaining=length;
        for(int k=0;k<length;k++){
            b->route[k]=(TsCwPush){end.last+1,end.dir};
            end=q[end.parent];
        }
    }else if(status && !cutoff)*status=CW_BLOCKED;
    free(q);free(table);
    return length;
}

/* First five rooms teach the five silhouettes. Labelled rooms use each
   material once so every assignment is unambiguous in the grid view. */
static void form_template(TsCwLayout *a,int stage,unsigned points,uint32_t *seed)
{
    static const unsigned char outline[][4]={
        {0,1,2,3},{0,1,8,9},{0,8,16,17},{0,1,2,9},{0,1,9,10}
    };
    int kind=1+(stage-1)%(CW_FORMS-1),rotation=stage<=5?0:roll_room(seed,4);
    *a=(TsCwLayout){.form=kind,.count=5,.selected=1,.points=points};
    int x0=7,y0=7;
    for(int j=0;j<4;j++){
        int k=outline[kind-1][j];
        int n=cell(k%8,k/8,rotation);
        if(n%8<x0)x0=n%8;
        if(n/8<y0)y0=n/8;
        a->footprint[j]=n;
    }
    unsigned used=0;
    int m=pick_voice(seed,&used);
    for(int j=0;j<4;j++){
        a->footprint[j]-=x0+8*y0;
        if(stage>10){
            if(j)m=pick_voice(seed,&used);
            a->labels[j]=m+1;
        }
        a->piece[j+1]=(TsCwPiece){0,0,m,weight[m]};
    }
}

static void plant_form(TsCwLayout *a,int base)
{
    for(int j=0;j<4;j++){
        int n=base+a->footprint[j];
        a->piece[j+1].x=n%8;a->piece[j+1].y=n/8;
    }
}

/* Start together and pull apart. After the first pull the actor must
   walk to the next face. A reverse move cannot pass through the hatch
   with a box, or complete a different translation prematurely. */
static int scatter_form(TsCwLayout *a,uint32_t *seed,int steps)
{
    unsigned moved=0;
    int last=0,prev=-1;
    uint64_t floor=~(a->posts|a->voids);
    for(int k=0;k<steps;k++){
        uint64_t empty=floor&~cw_crates(a);
        uint64_t access=k?cw_flood(cw_place_bit(a->piece[0]),empty):empty;
        int best=-1,which=0,dir=0;
        for(int i=1;i<5;i++)for(int d=0;d<4;d++){
            if(i==last && d==(prev^2))continue;
            uint64_t to=cw_shift(cw_place_bit(a->piece[i]),d)&access&~pos_bit(a->hatch);
            if(!to || !(cw_shift(to,d)&empty))continue;
            int cost=roll_room(seed,100)+(moved&(1u<<i)?0:60);
            if(last==i)cost-=20;
            if(cost>best){best=cost;which=i;dir=d;}
        }
        if(!which)return k;
        TsCwPiece *p=a->piece+which;
        p->x+=dx[dir];p->y+=dy[dir];
        a->piece[0].x=p->x+dx[dir];a->piece[0].y=p->y+dy[dir];
        if(ts_cw_fit(a)==15)return 0;
        moved|=1u<<which;last=which;prev=dir;
    }
    return steps;
}

static int form_candidate(TsCwBoard *b,uint32_t *seed)
{
    int stage=b->stage;
    TsCwLayout *a=&b->board;
    int width=6+roll_room(seed,2),height=6+roll_room(seed,2);
    int ox=roll_room(seed,9-width),oy=roll_room(seed,9-height);
    uint64_t floor=0;
    for(int y=oy;y<oy+height;y++)for(int x=ox;x<ox+width;x++)
        floor|=pos_bit(x+8*y);
    a->hatch=pick_cell(seed,floor&~(cw_shift(floor,0)&cw_shift(floor,1)&
                                       cw_shift(floor,2)&cw_shift(floor,3)));
    a->posts=0;a->voids=~floor;
    int walls=stage<=5?0:stage<=10?2:stage<=20?3:stage<=50?5:7;
    for(int k=0;k<walls;k++){
        int n=pick_cell(seed,floor&~pos_bit(a->hatch));
        uint64_t rest=floor^pos_bit(n);
        if(cw_flood(pos_bit(a->hatch),rest)==rest){a->posts|=pos_bit(n);floor=rest;}
    }
    uint64_t options=form_origins(a);
    if(!options)return 0;
    int n=pick_cell(seed,options);
    plant_form(a,n);
    a->piece[0]=(TsCwPiece){a->hatch%8,a->hatch/8,CW_PLAYER,weight[CW_PLAYER]};
    int steps=stage<=5?stage:stage<=10?6:stage<=20?8:stage<=50?12:16;
    return scatter_form(a,seed,steps);
}

/* Construct a one-push opening without allocating search storage. All
   orientations fit in the middle four rows and columns. */
static void easy_form(TsCwBoard *b)
{
    TsCwLayout *a=&b->board;
    a->hatch=63;
    plant_form(a,18);
    int i=1;
    for(int j=2;j<=4;j++)if(a->piece[j].x<a->piece[i].x)i=j;
    TsCwPiece *p=a->piece+i;
    p->x--;
    a->piece[0]=(TsCwPiece){p->x-1,p->y,CW_PLAYER,weight[CW_PLAYER]};
    b->route[0]=(TsCwPush){i,0};a->remaining=1;
}

static void shapes_stage(TsCwBoard *b)
{
    uint32_t seed=mix_room(b->puzzle_seed^((uint32_t)b->stage*UINT32_C(0xa26b8e39)));
    b->initial_count=5;b->reserved=0;
    form_template(&b->board,b->stage,b->stage_start,&seed);
    int stage=b->stage;
    int wanted=stage<=5?stage:stage<=10?5:stage<=20?7:stage<=50?9:11;
    int best=0;
    TsCwBoard trial=*b;
    for(int k=0;k<12;k++){
        trial.board=b->board;
        trial.match=1;trial.steps=0;
        int steps=form_candidate(&trial,&seed);
        if(!steps || (best && steps<3))continue;
        int changes=0;
        int pushes=shapes_plan(&trial,NULL,&changes);
        if(!pushes)continue;
        int score=pushes+(stage<=5?0:2*changes);
        if(score<=best)continue;
        TsCwBoard proof=trial;
        if(!verified(&proof))continue;
        best=score;b->board=trial.board;
        memcpy(b->route,trial.route,sizeof b->route);
        if(pushes>=wanted && (stage<=10 || changes>=(stage<=20?3:4)))break;
    }
    if(!best)easy_form(b);
}
