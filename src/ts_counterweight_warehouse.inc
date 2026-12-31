#include "ts_counterweight_search.inc"
#include "ts_counterweight_maps.inc"
static uint64_t cw_place_bit(TsCwPiece p)
{
    return UINT64_C(1)<<(p.y*8+p.x);
}

static uint64_t cw_crates(const TsCwLayout *a)
{
    uint64_t bits=0;
    for(int i=1;i<a->count;i++)bits|=cw_place_bit(a->piece[i]);
    return bits;
}

static int warehouse_plan(TsCwBoard *b,int *status)
{
    TsCwLayout *a=&b->board;
    unsigned char from[CW_PUSHES],dir[CW_PUSHES];
    TsCwPassage passage=ts_cw_passage(b);
    for(int i=0;i<2;i++)if(!(a->voids&passage.span[i]))passage.key[i]=0;
    int len=cw_search(~(a->posts|a->voids),cw_crates(a),cw_place_bit(a->piece[0]),
                      a->goals,passage,from,dir,NULL);
    if(len<=0){
        if(status && len==-1)*status=CW_BLOCKED;
        return 0;
    }
    int positions[CW_PIECES];
    for(int i=1;i<a->count;i++)positions[i]=8*a->piece[i].y+a->piece[i].x;
    for(int k=len-1;k>=0;k--){
        int i=1;
        while(i<a->count && positions[i]!=from[k])i++;
        if(i==a->count)return 0;
        b->route[k].piece=i;b->route[k].dir=dir[k];
        positions[i]+=dx[dir[k]]+8*dy[dir[k]];
    }
    a->remaining=len;
    return len;
}

static int warehouse_solve(TsCwBoard *b){return warehouse_plan(b,NULL);}

/* Exterior stone is the void below the suspended floor. Keep an actual
   wall between neighbouring aisles. Neither kind permits an edge push. */
static int warehouse_setup(TsCwBoard *b,uint64_t floor,uint64_t boxes,
                           uint64_t goals,int start,int index)
{
    static const int voices[]={CW_COPPER,CW_GOLD,CW_ARGENT,CW_BRASS,CW_WIND,CW_GLASS,CW_STEEL};
    TsCwLayout *a=&b->board;
    *a=(TsCwLayout){.count=1,.selected=1,.points=b->stage_start,.goals=goals,.hatch=-1};
    uint64_t outside=cw_flood(~floor&UINT64_C(0xff818181818181ff),~floor);
    a->voids=outside;a->posts=~(outside|floor);
    int x0=7,x1=0,y0=7,y1=0;
    for(int n=0;n<64;n++)if(!(outside&(UINT64_C(1)<<n))){
        if(n%8<x0)x0=n%8;
        if(n%8>x1)x1=n%8;
        if(n/8<y0)y0=n/8;
        if(n/8>y1)y1=n/8;
    }
    a->center_x=.5f*(x0+x1-7);a->center_y=.5f*(y0+y1-7);
    a->piece[0]=(TsCwPiece){start%8,start/8,CW_PLAYER,weight[CW_PLAYER]};
    while(boxes){
        if(a->count>=CW_PIECES)return 0;
        int n=cw_first(boxes),m=voices[(a->count/2+b->stage)%7];
        a->piece[a->count++]=(TsCwPiece){n%8,n/8,m,weight[m]};
        boxes&=boxes-1;
    }
    a->groups=0;
    for(int i=1;i<a->count;i++)a->groups+=!!(goals&cw_place_bit(a->piece[i]));
    b->warehouse=index;b->initial_count=a->count;b->reserved=0;b->steps=0;
    TsCwPassage passage=ts_cw_passage(b);
    a->voids|=passage.span[0]|passage.span[1];
    return warehouse_solve(b);
}

static void warehouse_move(TsCwBoard *b,TsCwAction *act)
{
    TsCwLayout *a=&b->board;
    /* The void mask is part of the pose, so undo, rescue and score
       replay all restore the exact bridge state without extra events. */
    TsCwPassage passage=ts_cw_passage(b);
    for(int i=0;i<2;i++)if((passage.span[i]&a->voids) &&
        (cw_place_bit(a->piece[act->body])&passage.key[i])){
        a->voids&=~passage.span[i];act->unlocked=1;
    }
    unsigned was=a->groups;a->groups=0;
    for(int i=1;i<a->count;i++)a->groups+=!!(a->goals&cw_place_bit(a->piece[i]));
    unsigned target=250*a->groups;
    if(target>=a->earned)award(a,target-a->earned);
    else{
        unsigned base=target>a->credited?target:a->credited;
        if(a->earned>base)a->points-=a->earned-base;
        a->earned=target;
    }
    if(a->groups>was)act->unlocked=1;
    if(a->groups==(unsigned)a->count-1){
        uint64_t start=cw_place_bit(a->piece[0]);
        uint64_t free=cw_flood(start,~(a->posts|a->voids|a->goals))&~start;
        /* When the last push seals the player in, drop straight through. */
        a->hatch=cw_first(free?free:start);
    }else a->hatch=-1;
}

/* Read the first plain XSB room. Discard exterior whitespace, never
   truncate a playable square. Validate in a copy before changing the deck. */
int ts_cw_read_room(TsCwBoard *b,const char *text)
{
    char grid[12][12]={{0}};
    int y=1,actor=-1,boxes=0,goals=0;
    while(*text && y<11){
        const char *end=strchr(text,'\n');
        if(!end)end=text+strlen(text);
        int len=(int)(end-text);
        while(len && (text[len-1]=='\r' || text[len-1]==' '))len--;
        if(len && memchr(text,'#',len) && text[0]!=';'){
            if(len>10 || strspn(text," #+.$*@_-")<(size_t)len)return 0;
            memcpy(&grid[y++][1],text,len);
        }else if(y>1 && !len)break;
        else if(y>1 && len)return 0;
        text=*end?end+1:end;
    }
    if(y<=3 || (y==11 && *text && *text!='\n' && *text!='\r' && *text!=';'))return 0;
    for(int r=1;r<y;r++)for(int c=1;c<=10;c++){
        if(grid[r][c]=='@' || grid[r][c]=='+'){
            if(actor>=0)return 0;
            actor=r*12+c;
        }
        if(grid[r][c]=='$' || grid[r][c]=='*')boxes++;
        if(grid[r][c]=='.' || grid[r][c]=='*' || grid[r][c]=='+')goals++;
    }
    if(actor<0 || boxes!=goals || boxes<1 || boxes>=CW_PIECES)return 0;
    int stack[144]={actor},head=0,tail=1,found=0,delta[]={-1,1,-12,12};
    unsigned char seen[144]={0};seen[actor]=1;
    uint64_t floor=0,crates=0,pads=0;
    while(head<tail){
        int k=stack[head++],r=k/12,c=k%12;
        if(r<2 || r>9 || c<2 || c>9 || !grid[r][c])return 0;
        uint64_t bit=UINT64_C(1)<<((r-2)*8+c-2);
        char z=grid[r][c];floor|=bit;
        if(z=='$' || z=='*'){crates|=bit;found++;}
        if(z=='.' || z=='*' || z=='+')pads|=bit;
        for(int i=0;i<4;i++){
            int q=k+delta[i];
            if(!seen[q] && grid[q/12][q%12]!='#'){stack[tail++]=q;seen[q]=1;}
        }
    }
    if(found!=boxes || pads==crates)return 0;
    TsCwBoard room=*b;
    room.history=room.turn=room.rest=room.walking=0;
    room.stress_ms=room.trim_ms=0;
    room.stage_start=b->board.points;room.match=1;
    int start=(actor/12-2)*8+(actor%12-2);
    if(!warehouse_setup(&room,floor,crates,pads,start,-1))return 0;
    room.shape=0;room.forecast.material=-1;
    room.slip_ms=room.under_load=0;
    save_opening(&room);*b=room;return 1;
}
