#include "tapesister/counterweight.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

const char *const ts_cw_material[]={"STEEL","GLASS","WOOD","CONCRETE","WATER",
    "BRASS","COPPER","FIRE","WIND","SPACE","ROBOT","SPHERE"};
const char *const ts_cw_scale[]={"ROOT + 5","OCTAVES","MINOR","PHRYGIAN","DORIAN","MAJOR"};
static const int weight[]={80,20,30,100,55,85,90,15,10,5,35,25};
static const int dx[]={1,0,-1,0},dy[]={0,1,0,-1};

static int cell(int x,int y,int rotation)
{
    for(int i=0;i<rotation;i++){int old=x;x=7-y;y=old;}
    return y*8+x;
}

unsigned ts_cw_interval(const TsCwBoard *b)
{
    switch(b->clock_mode){
    case CW_UNTIMED:return 0;
    case CW_RUSH:return 8000;
    case CW_SLOW:return 45000;
    default:return b->stage>=10?12000:32000-2000*b->stage;
    }
}

/* Toggling the rule never edits the layout, voices, history or running clock. */
void ts_cw_match(TsCwBoard *b)
{
    b->match^=1;b->steps=0;
}

static int scramble(TsCwBoard *b,int tries);
static int verify_route(TsCwBoard *b,uint64_t *targets);
static int add_gate(TsCwBoard *b,uint64_t targets,int fire);

static void arrange(TsCwBoard *b,int attempt)
{
    static const int palette[][3]={
        {CW_STEEL,CW_GLASS,CW_WATER},{CW_BRASS,CW_COPPER,CW_WOOD},
        {CW_FIRE,CW_WIND,CW_SPACE},{CW_STONE,CW_SPACE},{CW_WATER,CW_FIRE}
    };
    static const int opening[3][2]={{4,6},{2,5},{2,4}};
    int stage=b->stage,rotation=(stage-1)%4;
    TsCwLayout *a=&b->board;
    *a=(TsCwLayout){.count=1,.selected=1,.points=b->stage_start,.hatch=cell(7,6,rotation)};
    int start=stage==1?43:a->hatch;
    a->piece[0]=(TsCwPiece){start%8,start/8,CW_ROBOT,weight[CW_ROBOT]};
    int need=ts_cw_goal(b),sets=(int)ts_cw_sets(b);
    for(int i=0;i<sets;i++){
        int m=stage<=5?palette[stage-1][i]:(stage+3*i)%CW_ROBOT;
        for(int j=0;j<need;j++){
            int x=stage==1?opening[i][j]:(8-need)/2+j,y=5-i*(sets==2?4:2);
            int pos=cell(x,y,rotation);
            a->piece[a->count++]=(TsCwPiece){pos%8,pos/8,m,weight[m]};
        }
    }
    if(stage==1){
        const int route[]={5,3,3,1};
        a->remaining=4;
        for(int k=0;k<4;k++){b->route[k].piece=route[k];b->route[k].dir=0;}
        return;
    }
    int n=stage<7?stage-1:6+stage%5;
    if(attempt>=5)n/=2;
    if(attempt>=8)n=0;
    for(int i=0;i<64 && n;i++){
        int pos=cell((i*23+stage*13+attempt*7)%8,((i*23+stage*13+attempt*7)%64)/8,rotation);
        if(!ts_cw_vacant(a,pos%8,pos/8))continue;
        a->posts|=UINT64_C(1)<<pos;n--;
    }
}

void ts_cw_stage(TsCwBoard *b,int stage,unsigned points)
{
    b->stage=stage;b->stage_start=points;
    b->history=b->turn=b->rest=b->walking=b->steps=b->arrivals=0;
    b->clock_ms=ts_cw_interval(b);b->x=2;b->y=7;b->facing=(stage-1)%4;
    memset(b->visits,0,sizeof b->visits);
    /* Build from complete sets. Accept only a deck whose pushes can be
       replayed and whose hatch can be reached. No searches during mix. */
    for(int attempt=0;attempt<10;attempt++){
        arrange(b,attempt);
        if(stage>1 && !scramble(b,attempt))continue;
        uint64_t targets=0;
        if(!verify_route(b,&targets))continue;
        int fire=stage==3 || (stage>=4 && stage%4!=1);
        int spheres=stage==2 || (stage>=4 && stage%4!=3);
        if(fire && !add_gate(b,targets,1) && attempt<9)continue;
        if(spheres && !add_gate(b,targets,0) && attempt<9)continue;
        return;
    }
    /* Deterministic fallback. Pull one end cube out of each completed row. */
    arrange(b,10);
    TsCwLayout *a=&b->board;int n=ts_cw_goal(b);
    for(int i=0;i<(int)ts_cw_sets(b);i++){
        int piece=1+i*n,dir=(b->facing+(n<=4?0:3))%4;
        a->piece[piece].x-=dx[dir];a->piece[piece].y-=dy[dir];
        b->route[i].piece=piece;b->route[i].dir=dir;a->remaining++;
    }
    a->piece[0].x=a->hatch%8;a->piece[0].y=a->hatch/8;
    verify_route(b,NULL);
}

void ts_cw_init(TsCwBoard *b)
{
    *b=(TsCwBoard){.root=2,.drop=CW_WOOD,.resonance=.64f,.level=.62f,.seed=1369};
    ts_cw_stage(b,1,0);
}

int ts_cw_at(const TsCwLayout *a,int x,int y)
{
    if((unsigned)x>=CW_SIDE || (unsigned)y>=CW_SIDE)return CW_RIM;
    int pos=8*y+x;
    if((a->posts&(UINT64_C(1)<<pos)) || a->gate==pos+1 || a->fuse==pos+1)return CW_POST;
    for(int i=0;i<a->count;i++)if(!(a->cleared&(1u<<i)) && a->piece[i].x==x && a->piece[i].y==y)return i;
    return CW_EMPTY;
}

int ts_cw_vacant(const TsCwLayout *a,int x,int y)
{
    return ts_cw_at(a,x,y)==CW_EMPTY && y*8+x!=a->hatch;
}

/* Sum moments about the pivot, including the player. Rotate into screen
   axes. Limit the combined deflection so a corner cannot sink through the mount. */
void ts_cw_balance(const TsCwLayout *a,float target[2])
{
    int x=0,y=0;
    for(int i=0;i<a->count;i++){
        if(a->cleared&(1u<<i))continue;
        TsCwPiece p=a->piece[i];
        x+=p.kg*(p.x-p.y); y+=p.kg*(p.x+p.y-7);
    }
    float length=hypotf(x,y),gain=12.5f*tanhf(length/900.f)/fmaxf(1,length);
    target[0]=x*gain;target[1]=y*gain;
}

float ts_cw_strain(const TsCwBoard *b)
{
    float x=fminf(1,fmaxf(0,(hypotf(b->tilt[0],b->tilt[1])-7.f)/4.f));
    return x*x*(3-2*x);
}

int ts_cw_tick(TsCwBoard *b,float dt)
{
    float target[2];ts_cw_balance(&b->board,target);
    /* Stable even after a long modal dialog. Never catch up missed actions. */
    if(!(dt>0))return 0;
    dt=fminf(dt,.25f);
    int changed=0;
    while(dt>0){
        float h=fminf(dt,1.f/120);dt-=h;
        for(int i=0;i<2;i++){
            float d=target[i]-b->tilt[i];
            if(fabsf(d)+fabsf(b->speed[i])<.001f) {
                b->tilt[i]=target[i];b->speed[i]=0;continue;
            }
            b->speed[i]+=(25*d-(b->floor==CW_WATER?4.2f:6.f)*b->speed[i])*h;
            b->tilt[i]+=h*b->speed[i];changed=1;
        }
        float radius=hypotf(b->tilt[0],b->tilt[1]);
        if(radius>13.5f){
            float rad=(b->tilt[0]*b->speed[0]+b->tilt[1]*b->speed[1])/(radius*radius);
            for(int i=0;i<2;i++){
                b->speed[i]-=1.12f*fmaxf(0,rad)*b->tilt[i];
                b->tilt[i]*=13.5f/radius;
            }
        }
    }
    return changed;
}

static void remember(TsCwBoard *b)
{
    if(b->history==CW_HISTORY){
        memmove(b->undo,b->undo+1,(CW_HISTORY-1)*sizeof(*b->undo));
        b->history--;
    }
    b->undo[b->history++]=b->board;
}

int ts_cw_undo(TsCwBoard *b)
{
    if(!b->history)return 0;
    b->board=b->undo[--b->history];b->steps=0;return 1;
}

void ts_cw_mass(TsCwBoard *b,int delta)
{
    TsCwPiece *p=&b->board.piece[b->board.selected];
    int kg=p->kg+delta;
    if(kg<5 || kg>200)return;
    remember(b);p->kg=kg;b->steps=0;
}

/* A flood fill over like-material neighbours. Diagonals do not touch. */
static unsigned match_group(const TsCwLayout *a,int first,int need)
{
    unsigned mask=1u<<first;
    int queue[CW_PIECES]={first},n=1;
    for(int k=0;k<n;k++){
        TsCwPiece p=a->piece[queue[k]];
        for(int j=0;j<4;j++){
            int i=ts_cw_at(a,p.x+dx[j],p.y+dy[j]);
            if(i>0 && !(mask&(1u<<i)) && a->piece[i].material==p.material){
                mask|=1u<<i;queue[n++]=i;
            }
        }
    }
    return n>=need?mask:0;
}

static void clear_piece(TsCwLayout *a,unsigned mask)
{
    a->cleared|=mask;
    a->selected=0;
    for(int k=1;k<a->count;k++)if(!(a->cleared&(1u<<k))){a->selected=k;break;}
}

static int space_contact(const TsCwLayout *a,int body)
{
    TsCwPiece p=a->piece[body];
    if(p.material==CW_SPACE)return 1;
    for(int d=0;d<4;d++){
        int i=ts_cw_at(a,p.x+dx[d],p.y+dy[d]);
        if(i>0 && a->piece[i].material==CW_SPACE)return 1;
    }
    return 0;
}

int ts_cw_move(TsCwBoard *b,int x,int y,int mode,TsCwAction *act)
{
    if(!((x==0 && (y==1 || y==-1)) || (y==0 && (x==1 || x==-1))))return 0;
    TsCwLayout *a=&b->board;
    TsCwPiece *r=&a->piece[0];
    int i=ts_cw_at(a,r->x+x,r->y+y);
    b->facing=x>0?0:y>0?1:x<0?2:3;
    *act=(TsCwAction){.dx=x,.dy=y,.rub=.14f};
    if(mode==CW_PRESS){
        if(i<=0)return 0;
        a->selected=i;*act=(TsCwAction){.body=i,.hit=.055f,.rub=.43f,.space=space_contact(a,i)};
        return 1;
    }
    if(i<CW_EMPTY)return 0;
    if(mode==CW_PULL){
        if(b->push_only || i!=CW_EMPTY || r->y*8+r->x==a->hatch)return 0;
        i=ts_cw_at(a,r->x-x,r->y-y);
        if(i<=0)return 0;
    }else if(i>0){
        int nx=r->x+2*x,ny=r->y+2*y;
        if(mode!=CW_PUSH || (!ts_cw_vacant(a,nx,ny) &&
           (ts_cw_at(a,nx,ny)!=CW_RIM || a->piece[i].material==CW_ORB))){
            a->selected=i;*act=(TsCwAction){.body=i,.hit=.29f,.space=space_contact(a,i)};
            return 1;
        }
        act->over=ts_cw_at(a,nx,ny)==CW_RIM;
    }
    if(i>0){
        remember(b);
        TsCwPiece *p=&a->piece[i];
        a->selected=i;act->body=i;
        int expected=a->remaining && b->route[a->remaining-1].piece==i &&
            b->route[a->remaining-1].dir==b->facing && mode==CW_PUSH;
        a->remaining=expected?a->remaining-1:0;
        if(act->over){
            /* Keep the last on-deck coordinates for the fall and undo. */
            clear_piece(a,1u<<i);
            a->points=a->points>=100?a->points-100:0;
            a->combo=0;act->hit=.12f;b->steps=0;
        }else{
            p->x+=x;p->y+=y;
            int bump=mode!=CW_PULL && ts_cw_at(a,p->x+x,p->y+y)!=CW_EMPTY;
            act->hit=bump?.78f:.18f;act->rub=.55f+.002f*p->kg;
            act->space=space_contact(a,i);
            unsigned group=match_group(a,i,p->material==CW_ORB?2:ts_cw_goal(b));
            if(b->match && a->gate && p->material==CW_ORB && group){
                act->unlocked=a->gate;a->gate=0;
                act->cleared=group;clear_piece(a,group);a->points+=150;b->steps=0;
            }else if(b->match && a->fuse && p->material==CW_FIRE &&
                     abs(p->x-(a->fuse-1)%8)+abs(p->y-(a->fuse-1)/8)==1){
                act->blast=a->fuse;a->fuse=0;
                act->cleared=1u<<i;clear_piece(a,act->cleared);a->points+=250;b->steps=0;
            }else if(group && b->match && a->groups<ts_cw_sets(b)){
                act->cleared=group;clear_piece(a,group);a->groups++;a->combo++;
                for(unsigned bits=group;bits;bits&=bits-1)a->points+=100u*a->combo;
                b->steps=0;
            }else if(group && !b->match)a->remaining=0;
        }
    }
    r->x+=x;r->y+=y;
    act->escape=ts_cw_open(b) && r->y*8+r->x==a->hatch;
    b->visits[r->y*8+r->x]=++b->turn;
    return 1;
}

static int place(TsCwBoard *b,int x,int y,int mat,TsCwAction *act)
{
    TsCwLayout *a=&b->board;
    if(ts_cw_full(a) || !ts_cw_vacant(a,x,y))return 0;
    remember(b);
    int i=a->count,reused=i==CW_PIECES;
    if(reused){
        for(i=1;!(a->cleared&(1u<<i));i++){}
        a->cleared&=~(1u<<i);
    }else a->count++;
    a->piece[i]=(TsCwPiece){x,y,mat,weight[mat]};
    *act=(TsCwAction){.body=i,.hit=1,.reused=reused};
    b->steps=0;return 1;
}

int ts_cw_drop(TsCwBoard *b,TsCwAction *act)
{
    if(!place(b,b->x,b->y,b->drop,act))return 0;
    b->board.selected=act->body;
    return 1;
}

/* Prefer a replacement for an incomplete set. Otherwise the incoming
   material is a new obstacle, clearable by building another group. */
int ts_cw_incoming(const TsCwBoard *b,TsCwPiece *next)
{
    const TsCwLayout *a=&b->board;
    if(ts_cw_full(a) || ts_cw_open(b))return 0;
    int count[CW_MATERIALS]={0},need=ts_cw_goal(b);
    for(int i=1;i<a->count;i++)if(!(a->cleared&(1u<<i)))count[a->piece[i].material]++;
    int m=(b->stage+3)%CW_ROBOT,most=0;
    for(int k=0;k<CW_ROBOT;k++){
        int j=(k+b->stage+3)%CW_ROBOT;
        if(!count[j] && !most)m=j;
        if(count[j]<need && count[j]>most){most=count[j];m=j;}
    }
    if(a->fuse && !count[CW_FIRE])m=CW_FIRE;
    for(int i=0;i<64;i++){
        int n=(b->stage*17u+b->arrivals*19u+29u*i)&63;
        if(a->remaining && (b->reserved&(UINT64_C(1)<<n)))continue;
        if(!ts_cw_vacant(a,n%8,n/8))continue;
        *next=(TsCwPiece){n%8,n/8,m,weight[m]};return 1;
    }
    return 0;
}

int ts_cw_clock(TsCwBoard *b,unsigned elapsed,TsCwAction *act)
{
    if(!b->match || !elapsed || b->clock_mode==CW_UNTIMED || ts_cw_open(b))return 0;
    if(b->clock_ms>elapsed){b->clock_ms-=elapsed;return 0;}
    b->clock_ms=ts_cw_interval(b);
    TsCwPiece next;
    if(!ts_cw_incoming(b,&next) || !place(b,next.x,next.y,next.material,act))return 0;
    b->arrivals++;
    return 1;
}

static unsigned next_choice(TsCwBoard *b)
{ b->seed=1664525u*b->seed+1013904223u;return b->seed>>8; }

/* Single 64-cell flood. Negative sentinels distinguish the origin from
   unreachable cells so direction zero can be a real breadcrumb. */
static void reach(const TsCwLayout *a,int prev[64])
{
    int start=a->piece[0].y*8+a->piece[0].x,queue[64]={start},tail=1;
    for(int i=0;i<64;i++)prev[i]=-2;
    prev[start]=-1;
    for(int i=0;i<tail;i++){
        int pos=queue[i];
        for(int d=0;d<4;d++){
            int x=pos%8+dx[d],y=pos/8+dy[d];
            if(ts_cw_at(a,x,y)!=CW_EMPTY || prev[y*8+x]!=-2)continue;
            prev[y*8+x]=d;queue[tail++]=y*8+x;
        }
    }
}

static int path(TsCwBoard *b,int target,uint64_t *used)
{
    int prev[64];reach(&b->board,prev);
    if(prev[target]==-2)return 0;
    for(;;){
        if(used)*used|=UINT64_C(1)<<target;
        int d=prev[target];
        if(d<0)break;
        b->path[b->steps++]=d;
        target-=dx[d]+8*dy[d];
    }
    return 1;
}

static int route_push(TsCwBoard *b,uint64_t *used)
{
    int k=b->board.remaining-1;
    int i=b->route[k].piece,d=b->route[k].dir;
    TsCwPiece p=b->board.piece[i];
    int x=p.x-dx[d],y=p.y-dy[d];
    if((b->board.cleared&(1u<<i)) || (unsigned)x>=8 || (unsigned)y>=8 ||
       (ts_cw_at(&b->board,p.x+dx[d],p.y+dy[d])!=0 &&
        !ts_cw_vacant(&b->board,p.x+dx[d],p.y+dy[d])))return 0;
    b->path[b->steps++]=d;
    if(!path(b,y*8+x,used)){b->steps=0;return 0;}
    if(used)*used|=(UINT64_C(1)<<(p.y*8+p.x)) | (UINT64_C(1)<<((p.y+dy[d])*8+p.x+dx[d]));
    return 1;
}

static int verify_route(TsCwBoard *b,uint64_t *targets)
{
    TsCwBoard test={.stage=b->stage,.board=b->board,.match=1};
    memcpy(test.route,b->route,sizeof test.route);
    b->reserved=0;
    for(int k=test.board.remaining;k>0;k--){
        if(!route_push(&test,&b->reserved))return 0;
        while(test.steps){
            int d=test.path[--test.steps];TsCwAction act;
            if(!ts_cw_move(&test,dx[d],dy[d],CW_PUSH,&act) || act.over)return 0;
            if(targets && act.body){
                TsCwPiece p=test.board.piece[act.body];
                *targets|=UINT64_C(1)<<(p.y*8+p.x);
            }
        }
        if(test.board.remaining!=k-1)return 0;
    }
    return ts_cw_open(&test) && path(&test,test.board.hatch,&b->reserved);
}

/* A barrier must occupy a real push destination. Prepend its key move,
   then replay the entire puzzle again, including the escape walk. */
static int add_gate(TsCwBoard *b,uint64_t targets,int fire)
{
    TsCwLayout before=b->board,*a=&b->board;
    uint64_t reserved=b->reserved;
    if(a->count+(fire?1:2)>CW_PIECES)return 0;
    int trials=0;
    for(int i=0;i<64 && trials<32;i++){
        int gate=(17*i+11*b->stage)%64;
        if(!(targets&(UINT64_C(1)<<gate)) || !ts_cw_vacant(&before,gate%8,gate/8))continue;
        /* A Fire cube moves beside its fuse. The two spheres start a cell
           apart and their resting places become usable floor on release. */
        for(int j=0;j<(fire?4:256) && trials<32;j++){
            int d=(j+b->stage)%4;
            int end=fire?gate:(29*(j/4)+7*b->stage)%64;
            int x=end%8-2*dx[d],y=end/8-2*dy[d];
            int sx=x-dx[d],sy=y-dy[d];
            if((unsigned)sx>=8 || (unsigned)sy>=8)continue;
            *a=before;
            if(fire)a->fuse=gate+1;else a->gate=gate+1;
            if(!ts_cw_vacant(a,x,y) || !ts_cw_vacant(a,x+dx[d],y+dy[d]) ||
               (!fire && !ts_cw_vacant(a,end%8,end/8)))continue;
            int stand=ts_cw_at(a,sx,sy);
            if(stand!=CW_EMPTY && stand!=0)continue;
            if(b->stage<=3){a->piece[0].x=sx;a->piece[0].y=sy;}
            int mat=fire?CW_FIRE:CW_ORB;
            b->route[a->remaining].piece=a->count;
            b->route[a->remaining++].dir=d;
            a->selected=a->count;
            a->piece[a->count++]=(TsCwPiece){x,y,mat,weight[mat]};
            if(!fire)a->piece[a->count++]=(TsCwPiece){end%8,end/8,mat,weight[mat]};
            trials++;
            if(verify_route(b,NULL))return 1;
        }
    }
    *a=before;b->reserved=reserved;return 0;
}

/* Walk to the far side of a cube, then pull it into the actor's old cell.
   Every pull has a single legal forward push. Never reconnect a set during
   the scramble, or forward playback would clear it too early. */
static int scramble(TsCwBoard *b,int attempt)
{
    TsCwLayout *a=&b->board;
    unsigned seed=0x81ab9fu+197u*b->stage+31u*attempt;
    int sets=(int)ts_cw_sets(b),need=ts_cw_goal(b);
    int turns=sets+(b->stage<10?b->stage:10);
    for(int k=0;k<turns;k++){
        int prev[64],best=-1,body=0,dir=0;
        reach(a,prev);
        for(int i=1;i<a->count;i++){
            if(k<sets && (i-1)/need!=k)continue;
            TsCwPiece *p=&a->piece[i];
            for(int d=0;d<4;d++){
                int x=p->x+dx[d],y=p->y+dy[d];
                if((unsigned)x>=8 || (unsigned)y>=8 || prev[y*8+x]==-2 || y*8+x==a->hatch)continue;
                int dest=ts_cw_at(a,x+dx[d],y+dy[d]);
                if(dest!=CW_EMPTY && dest!=0)continue;
                p->x+=dx[d];p->y+=dy[d];
                int connected=match_group(a,i,need)!=0;
                p->x-=dx[d];p->y-=dy[d];
                if(connected)continue;
                seed=seed*1664525u+1013904223u;
                int cost=seed>>24;
                for(int j=0;j<a->remaining;j++)if(b->route[j].piece==i)cost-=150;
                if(cost>best){body=i;dir=d;best=cost;}
            }
        }
        if(!body)return k>=sets;
        TsCwPiece *p=&a->piece[body];
        p->x+=dx[dir];p->y+=dy[dir];
        a->piece[0].x=p->x+dx[dir];a->piece[0].y=p->y+dy[dir];
        b->route[k].piece=body;b->route[k].dir=(dir+2)%4;
        a->remaining++;
    }
    return 1;
}
/* Once a player changes the verified route, prefer keys and completed
   components, then growth and shorter distances. */
static float match_cost(const TsCwBoard *b,const TsCwLayout *a,int body)
{
    if(body<=0)return 500;
    TsCwPiece prev=b->board.piece[body],now=a->piece[body];
    if(a->fuse && now.material==CW_FIRE){
        int x=(a->fuse-1)%8,y=(a->fuse-1)/8;
        int travel=abs(now.x-x)+abs(now.y-y),old=abs(prev.x-x)+abs(prev.y-y);
        if(travel==1)return -600;
        if(travel<old)return -60+travel;
    }
    if(match_group(a,body,now.material==CW_ORB?2:ts_cw_goal(b)))return -500;
    int delta=0;
    for(int j=1;j<a->count;j++)if(!(a->cleared&(1u<<j)) && j!=body && a->piece[j].material==now.material){
        TsCwPiece q=a->piece[j];
        int d=abs(q.x-now.x)+abs(q.y-now.y),old=abs(q.x-prev.x)+abs(q.y-prev.y);
        delta+=4*(d-old)+12*((old==1)-(d==1));
    }
    return now.material==CW_ORB && delta<0?-50.f+delta:(float)delta;
}

static void plan(TsCwBoard *b)
{
    TsCwLayout a=b->board;
    TsCwPiece *r=&a.piece[0];
    int start=r->y*8+r->x,queue[64]={start},prev[64]={0},dist[64]={0},tail=1;
    int last=start,dir=-1;
    float best=1e9f;
    prev[start]=-1;
    for(int head=0;head<tail;head++){
        int at=queue[head]; r->x=at%8;r->y=at/8;
        for(int j=0;j<4;j++){
            int x=r->x+dx[j],y=r->y+dy[j],i=ts_cw_at(&a,x,y);
            if(i<CW_EMPTY)continue;
            int dest=y*8+x;
            if(i==-1 && !prev[dest]){
                queue[tail++]=dest;prev[dest]=j+1;dist[dest]=dist[at]+1;
            }
            /* If the destination is free, also consider dragging the
               load behind the robot. This can rescue a boxed-in corner. */
            for(int pull=0;pull<=1;pull++){
                if(pull && (i!=-1 || b->push_only))continue;
                int body=pull?ts_cw_at(&a,r->x-dx[j],r->y-dy[j]):i;
                if(pull && body<=0)continue;
                if(body>0){
                    if(pull?at==a.hatch:!ts_cw_vacant(&a,x+dx[j],y+dy[j]))continue;
                    a.piece[body].x+=dx[j];a.piece[body].y+=dy[j];
                }
                float tilt[2];r->x=x;r->y=y;ts_cw_balance(&a,tilt);
                float score=.35f*(tilt[0]*tilt[0]+tilt[1]*tilt[1])+.08f*dist[at];
                if(b->match)score=.01f*score+.14f*dist[at]+match_cost(b,&a,body);
                if(b->visits[dest] && b->turn-b->visits[dest]<7)score+=3;
                score+=(next_choice(b)%100)*.006f;
                if(body==-1)score+=b->walking>=6?150:1.7f;
                if(score<best){best=score;dir=j+pull*4;last=at;}
                r->x=at%8;r->y=at/8;
                if(body>0)a.piece[body]=b->board.piece[body];
            }
        }
    }
    if(dir<0)return;
    b->path[b->steps++]=dir;
    while(last!=start){
        int d=prev[last]-1;
        b->path[b->steps++]=d;
        last-=dx[d]+8*dy[d];
    }
}

int ts_cw_pilot(TsCwBoard *b,TsCwAction *act)
{
    TsCwLayout *a=&b->board;
    if(!b->steps){
        if(ts_cw_open(b)){
            path(b,a->hatch,NULL);
        }else if(b->match && a->remaining){
            route_push(b,NULL);
        }else if(!b->match){
            float t[2];ts_cw_balance(a,t);
            if(t[0]*t[0]+t[1]*t[1]<2.4f || b->rest>=12){
                b->rest=0;
                if(!ts_cw_full(a)){
                    int first=next_choice(b)%36;
                    for(int i=0;i<36;i++){
                        int n=(first+i)%36;
                        b->x=1+n%6;b->y=1+n/6;
                        if(ts_cw_drop(b,act)){
                            b->drop=next_choice(b)%CW_ROBOT;return 1;
                        }
                    }
                }
            }
        }
        if(!b->steps)plan(b);
    }
    if(!b->steps)return 0;
    int op=b->path[--b->steps],dir=op%4;b->rest++;
    if(!ts_cw_move(b,dx[dir],dy[dir],op>=4?CW_PULL:CW_PUSH,act))return 0;
    b->walking=act->body?0:b->walking+1;
    return 1;
}
