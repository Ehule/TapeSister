/* Search by pushes. Walking between pushes is free. All player positions
   in one reachable component have the same legal pushes. Only the control
   thread runs this bounded search, never the audio device. */
typedef struct {
    uint64_t boxes,access;
    unsigned parent;
    unsigned char at,dir,depth,raised;
} CwSearchNode;
enum { CW_SEARCH=16384, CW_PUSHES=120 };

static uint64_t cw_shift(uint64_t bits,int d)
{
    if(!d)return (bits&UINT64_C(0x7f7f7f7f7f7f7f7f))<<1;
    if(d==1)return bits<<8;
    if(d==2)return (bits&UINT64_C(0xfefefefefefefefe))>>1;
    return bits>>8;
}
static uint64_t cw_flood(uint64_t start,uint64_t space)
{
    uint64_t mask=start,old;
    do{
        old=mask;
        mask|=space&(cw_shift(old,0)|cw_shift(old,1)|cw_shift(old,2)|cw_shift(old,3));
    }while(old!=mask);
    return mask;
}
static int cw_first(uint64_t set)
{
    int index=0;
    if(!(set&UINT32_MAX)){index+=32;set>>=32;}
    if(!(set&65535)){index+=16;set>>=16;}
    if(!(set&255)){index+=8;set>>=8;}
    if(!(set&15)){index+=4;set>>=4;}
    if(!(set&3)){index+=2;set>>=2;}
    return index+!(set&1);
}
/* Return a reverse list of pre-push locations and directions. */
static int cw_search(uint64_t floor,uint64_t boxes,uint64_t player,uint64_t targets,
                     TsCwPassage passage,
                     unsigned char *locations,unsigned char *directions,int *visited)
{
    if(boxes==targets)return 0;
    /* Reverse dead-square pruning must allow every future bridge. The
       actual push graph below permits only spans raised on this path. */
    uint64_t all=floor|passage.span[0]|passage.span[1];
    uint64_t live=targets,old;
    do{
        old=live;
        for(int d=0;d<4;d++)
            live|=cw_shift(live,d)&all&cw_shift(all,d^2);
    }while(old!=live);
    if(boxes&~live)return -1;
    CwSearchNode *q=malloc(CW_SEARCH*sizeof(*q));
    unsigned *slots=calloc(CW_SEARCH*2,sizeof(*slots));
    int result=-1;unsigned size=1;
    if(!q || !slots){result=-2;goto done;}
    uint64_t deck[4]={floor,floor|passage.span[0],floor|passage.span[1],all};
    q[0]=(CwSearchNode){.boxes=boxes,.access=cw_flood(player,floor&~boxes)};
    for(unsigned head=0;head<size;head++){
        CwSearchNode n=q[head];
        if(n.depth>=CW_PUSHES){result=-2;continue;}
        for(int d=0;d<4;d++){
            uint64_t moves=cw_shift(n.access,d)&n.boxes&cw_shift(deck[n.raised]&live&~n.boxes,d^2);
            while(moves){
                uint64_t from=moves&(~moves+1);
                moves-=from;
                uint64_t to=cw_shift(from,d),next=(n.boxes^from)|to;
                unsigned raised=n.raised;
                if(to&passage.key[0])raised|=1;
                if(to&passage.key[1])raised|=2;
                uint64_t access=cw_flood(from,deck[raised]&~next);
                uint64_t z=next^(access*UINT64_C(0x9e3779b97f4a7c15));
                z=(z^(z>>29))*UINT64_C(0x94d049bb133111eb);
                unsigned h=(unsigned)(z>>49);
                while(slots[h] && (q[slots[h]].boxes!=next || q[slots[h]].access!=access || q[slots[h]].raised!=raised))
                    h=(h+1)%(CW_SEARCH*2);
                if(slots[h] || (!raised && next==boxes && access==q[0].access))continue;
                if(size==CW_SEARCH){result=-2;goto done;}
                unsigned k=size++;
                slots[h]=k;
                q[k]=(CwSearchNode){next,access,head,(unsigned char)cw_first(from),
                                   (unsigned char)d,(unsigned char)(n.depth+1),(unsigned char)raised};
                if(next==targets){
                    result=0;
                    for(;k;k=q[k].parent){
                        locations[result]=q[k].at;directions[result++]=q[k].dir;
                    }
                    goto done;
                }
            }
        }
    }
done:
    if(visited)*visited=q && slots?(int)size:0;
    free(q);free(slots);return result;
}
